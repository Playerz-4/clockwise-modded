/* Clockwise & family (web): everything the browser has to do for the engine.
   Runs inside the Emscripten module (Module.cw). The C side is web/main_web.c. */
Module.cw = (function () {
  var M = Module;
  var host, root, cv, cx, menuEl = null, running = false, raf = 0;
  var dpr = 1, vw = 0, vh = 0;
  var pets = {}, bubs = {}, bloodCv = null, bloodCx = null, bloodImg = null, bloodOn = false;
  var sndRaw = {}, sndBuf = {}, actx = null;
  var els = [], elIds = new WeakMap(), nextId = 1, lastList = 0;
  var listeners = [];

  function on(t, ev, fn, opt) { t.addEventListener(ev, fn, opt); listeners.push([t, ev, fn, opt]); }
  function css(px) { return px / dpr; }

  /* ---------- drawing ---------- */
  function present(id, ptr, W, H, x, y, alpha) {
    var pe = pets[id];
    if (!pe) pe = pets[id] = { c: document.createElement('canvas'), x: 0, y: 0, a: 255 };
    if (pe.c.width !== W || pe.c.height !== H) { pe.c.width = W; pe.c.height = H; pe.g = pe.c.getContext('2d'); pe.img = pe.g.createImageData(W, H); }
    pe.img.data.set(new Uint8ClampedArray(M.HEAPU8.buffer, ptr, W * H * 4));     /* reuse the picture buffer: no new canvas/ImageData every frame */
    pe.g.putImageData(pe.img, 0, 0);
    pe.x = x; pe.y = y; pe.a = alpha;
  }
  function move(id, x, y, alpha) { var pe = pets[id]; if (pe) { pe.x = x; pe.y = y; pe.a = alpha; } }
  function petGone(id) { delete pets[id]; delete bubs[id]; }
  function wrapText(g, text, maxW) {
    var out = [], paras = text.split('\n');
    for (var p = 0; p < paras.length; p++) {
      var words = paras[p].split(' '), line = '';
      for (var i = 0; i < words.length; i++) {
        var w = words[i], t = line ? line + ' ' + w : w;
        if (g.measureText(t).width <= maxW || !line) {
          if (g.measureText(t).width > maxW) {                  /* one long word (or CJK text): break by character */
            var chunk = '';
            for (var k = 0; k < t.length; k++) { if (g.measureText(chunk + t[k]).width > maxW && chunk) { out.push(chunk); chunk = ''; } chunk += t[k]; }
            line = chunk;
          } else line = t;
        } else { out.push(line); line = w; }
      }
      out.push(line);
    }
    return out;
  }
  function bubble(id, text, px) {
    var c = document.createElement('canvas'), g = c.getContext('2d');
    var font = '600 ' + px + 'px system-ui,-apple-system,"Segoe UI",Roboto,"Noto Sans","Noto Sans CJK JP",sans-serif';
    g.font = font;
    var lines = wrapText(g, text, px * 15), lh = Math.round(px * 1.3), tw = 0;
    for (var i = 0; i < lines.length; i++) tw = Math.max(tw, g.measureText(lines[i]).width);
    var padx = Math.round(px * 0.8), pady = Math.round(px * 0.55), tail = Math.round(px * 0.8), r = Math.round(px * 0.8);
    var W = Math.ceil(tw) + padx * 2 + 4, H = lines.length * lh + pady * 2 + tail + 4;
    c.width = W; c.height = H; g = c.getContext('2d'); g.font = font; g.textBaseline = 'middle';
    var bw = W - 4, bh = H - tail - 4, x0 = 2, y0 = 2, cxm = W / 2;
    g.beginPath();
    g.moveTo(x0 + r, y0); g.lineTo(x0 + bw - r, y0); g.quadraticCurveTo(x0 + bw, y0, x0 + bw, y0 + r);
    g.lineTo(x0 + bw, y0 + bh - r); g.quadraticCurveTo(x0 + bw, y0 + bh, x0 + bw - r, y0 + bh);
    g.lineTo(cxm + tail * 0.5, y0 + bh); g.lineTo(cxm, y0 + bh + tail); g.lineTo(cxm - tail * 0.5, y0 + bh);
    g.lineTo(x0 + r, y0 + bh); g.quadraticCurveTo(x0, y0 + bh, x0, y0 + bh - r);
    g.lineTo(x0, y0 + r); g.quadraticCurveTo(x0, y0, x0 + r, y0); g.closePath();
    g.fillStyle = 'rgba(255,255,255,0.97)'; g.fill();
    g.lineWidth = Math.max(1.5, px * 0.12); g.strokeStyle = '#2a2230'; g.stroke();
    g.fillStyle = '#221e2a';
    for (i = 0; i < lines.length; i++) g.fillText(lines[i], x0 + padx, y0 + pady + lh * i + lh / 2);
    var b = bubs[id] || (bubs[id] = { x: 0, y: 0, a: 255, vis: false });
    b.c = c; b.vis = false;
    return (W & 0xFFFF) | ((H & 0xFFFF) << 16);
  }
  function bubbleAt(id, x, y, alpha) { var b = bubs[id]; if (b) { b.x = x; b.y = y; b.a = alpha; b.vis = true; } }
  function bubbleHide(id) { var b = bubs[id]; if (b) b.vis = false; }
  function blood(ptr, W, H, x0, y0) {
    if (!bloodCv) { bloodCv = document.createElement('canvas'); bloodCx = bloodCv.getContext('2d'); }
    if (bloodCv.width !== vw || bloodCv.height !== vh) { bloodCv.width = vw; bloodCv.height = vh; }
    if (!bloodImg || bloodImg.width !== W || bloodImg.height !== H) bloodImg = bloodCx.createImageData(W, H);
    bloodImg.data.set(new Uint8ClampedArray(M.HEAPU8.buffer, ptr, W * H * 4));
    bloodCx.putImageData(bloodImg, x0, y0);
    bloodOn = true;
  }
  function bloodClear() { if (bloodCx) bloodCx.clearRect(0, 0, bloodCv.width, bloodCv.height); bloodOn = false; }
  var ropes = {};
  function rope(id, ptr, n) {
    if (!n) { delete ropes[id]; return; }
    var a = new Int32Array(M.HEAP32.buffer, ptr, n * 2), pts = [];
    for (var i = 0; i < n; i++) pts.push([a[i * 2], a[i * 2 + 1]]);
    ropes[id] = pts;
  }
  function drawRopes() {
    for (var k in ropes) {
      var p = ropes[k], w = Math.max(2, Math.round(3 * Math.max(1, dpr)));
      if (+k >= 1002) { cx.fillStyle = '#968470'; for (var d = 0; d < p.length; d++) cx.fillRect(p[d][0] - 2, p[d][1] - 2, 4, 4); continue; }
      if (+k >= 1000) { cx.lineCap = 'round'; cx.beginPath(); cx.moveTo(p[0][0], p[0][1]); cx.lineTo(p[1][0], p[1][1]); cx.strokeStyle = '#ff1414'; cx.lineWidth = w * 2; cx.stroke(); cx.strokeStyle = '#ffe0d6'; cx.lineWidth = w * 0.7; cx.stroke(); continue; }
      cx.lineCap = 'round'; cx.lineJoin = 'round';
      cx.beginPath(); cx.moveTo(p[0][0], p[0][1]);
      for (var i = 1; i < p.length - 1; i++) { var mx = (p[i][0] + p[i + 1][0]) / 2, my = (p[i][1] + p[i + 1][1]) / 2; cx.quadraticCurveTo(p[i][0], p[i][1], mx, my); }
      cx.lineTo(p[p.length - 1][0], p[p.length - 1][1]);
      cx.strokeStyle = '#3a2a14'; cx.lineWidth = w + 2; cx.stroke();
      cx.strokeStyle = '#c79a52'; cx.lineWidth = w; cx.stroke();
      cx.beginPath(); cx.arc(p[0][0], p[0][1], w * 1.4, 0, 6.2832); cx.fillStyle = '#c79a52'; cx.fill(); cx.strokeStyle = '#3a2a14'; cx.lineWidth = 1.5; cx.stroke();
    }
  }
  function render() {
    cx.clearRect(0, 0, cv.width, cv.height);
    cx.globalAlpha = 1;
    if (bloodOn) cx.drawImage(bloodCv, 0, 0);
    var k;
    drawRopes();
    for (k in pets) { var pe = pets[k]; cx.globalAlpha = pe.a / 255; cx.drawImage(pe.c, pe.x, pe.y); }
    for (k in bubs) { var b = bubs[k]; if (b.vis && b.c) { cx.globalAlpha = b.a / 255; cx.drawImage(b.c, b.x, b.y); } }
    cx.globalAlpha = 1;
  }

  /* ---------- the page's elements are the platforms ---------- */
  var SURFACE = { IMG: 1, VIDEO: 1, CANVAS: 1, IFRAME: 1, BUTTON: 1, INPUT: 1, SELECT: 1, TEXTAREA: 1, H1: 1, H2: 1, H3: 1, H4: 1, NAV: 1, HEADER: 1, FOOTER: 1, ASIDE: 1,
                  FIGURE: 1, TABLE: 1, PRE: 1, FORM: 1, BLOCKQUOTE: 1, ARTICLE: 1, SECTION: 1, MAIN: 1 };
  function refreshList() {
    var all = document.querySelectorAll('body *'), n = Math.min(all.length, 3500), out = [];
    for (var i = 0; i < n; i++) {
      var e = all[i];
      if (e === host || e.tagName === 'SCRIPT' || e.tagName === 'STYLE' || e.tagName === 'LINK' || e.tagName === 'META') continue;
      var ok = !!SURFACE[e.tagName];
      if (!ok) {
        var cs = getComputedStyle(e);
        if (cs.display === 'none' || cs.visibility === 'hidden') continue;
        var bg = cs.backgroundColor;
        ok = (bg && bg !== 'transparent' && !/rgba\(.*,\s*0\)$/.test(bg)) || (cs.borderTopWidth !== '0px' && cs.borderTopStyle !== 'none') || cs.boxShadow !== 'none' || cs.backgroundImage !== 'none';
      }
      if (ok) out.push(e);
    }
    els = out;
  }
  function scan(outPtr, max) {
    var now = performance.now();
    if (now - lastList > 2500) { lastList = now; refreshList(); }
    var W = window.innerWidth, H = window.innerHeight, n = 0, h32 = M.HEAP32, base = outPtr >> 2;
    for (var i = els.length - 1; i >= 0 && n < max; i--) {          /* later in the page = on top: list those first */
      var e = els[i];
      if (!e.isConnected) continue;
      var r = e.getBoundingClientRect();
      if (r.width < 24 || r.height < 12 || r.bottom <= 0 || r.top >= H || r.right <= 0 || r.left >= W) continue;
      if (r.width >= W * 0.98 && r.height >= H * 0.9) continue;      /* the page itself */
      var id = elIds.get(e);
      if (!id) { id = nextId++; elIds.set(e, id); }
      var x0 = Math.max(0, r.left), x1 = Math.min(W, r.right), j = base + n * 5;
      h32[j] = id; h32[j + 1] = Math.round(x0 * dpr); h32[j + 2] = Math.round(r.top * dpr); h32[j + 3] = Math.round(x1 * dpr); h32[j + 4] = Math.round(r.bottom * dpr);
      n++;
    }
    return n;
  }

  /* the friends push the page around: shift (CSS translate) and widen an element */
  function nudge(id, dx, dy, dw, dh) {
    for (var i = 0; i < els.length; i++) {
      var e = els[i];
      if (elIds.get(e) !== id) continue;
      var o = e.cwOff || (e.cwOff = { x: 0, y: 0 });
      o.x += dx / dpr; o.y += dy / dpr; e.style.translate = o.x + 'px ' + o.y + 'px';
      if (dw) e.style.width = (e.offsetWidth + dw / dpr) + 'px';
      if (dh) e.style.height = (e.offsetHeight + dh / dpr) + 'px';
      return;
    }
  }

  /* ---------- settings ---------- */
  function store(s) { try { localStorage.setItem('clockwise-family', s); } catch (e) {} }
  function load(buf, cap) {
    var s = ''; try { s = localStorage.getItem('clockwise-family') || ''; } catch (e) {}
    if (!s) return 0;
    M.stringToUTF8(s, buf, cap);
    return Math.min(M.lengthBytesUTF8(s), cap - 1);
  }

  /* ---------- sound ---------- */
  function soundLoad(kind, ptr, len) { sndRaw[kind] = M.HEAPU8.slice(ptr, ptr + len).buffer; }
  function soundPlay(kind) {
    try {
      if (!actx) actx = new (window.AudioContext || window.webkitAudioContext)();
      if (actx.state === 'suspended') actx.resume();
      var go = function () { var s = actx.createBufferSource(); s.buffer = sndBuf[kind]; s.connect(actx.destination); s.start(); };
      if (sndBuf[kind]) go();
      else if (sndRaw[kind]) { var raw = sndRaw[kind].slice(0); actx.decodeAudioData(raw, function (b) { sndBuf[kind] = b; go(); }); }
    } catch (e) {}
  }

  /* ---------- the right-click menu ---------- */
  function closeMenu() { if (menuEl) { menuEl.remove(); menuEl = null; } }
  function buildMenu(items, who, sub) {
    var d = document.createElement('div'); d.className = 'm' + (sub ? ' sub' : '');
    items.forEach(function (it) {
      var r = document.createElement('div');
      if (it.y === 2) { r.className = 'sep'; d.appendChild(r); return; }
      r.className = it.y === 1 ? 'lbl' : 'it';
      var ck = document.createElement('span'); ck.className = 'ck'; ck.textContent = it.k ? '✓' : ''; r.appendChild(ck);
      var tx = document.createElement('span'); tx.className = 'tx'; tx.textContent = it.t; r.appendChild(tx);
      if (it.y === 3) {
        var ar = document.createElement('span'); ar.className = 'ar'; ar.textContent = '▸'; r.appendChild(ar);
        var child = buildMenu(it.s || [], who, true); r.appendChild(child);
        var open = function () {
          for (var o = d.firstChild; o; o = o.nextSibling) if (o !== r && o.lastChild && o.lastChild.className === 'm sub') o.lastChild.style.display = 'none';
          child.style.display = 'block'; child.style.left = '100%'; child.style.right = 'auto'; child.style.top = '-5px';
          var b = child.getBoundingClientRect();
          if (b.right > window.innerWidth) { child.style.left = 'auto'; child.style.right = '100%'; }
          if (b.height > window.innerHeight - 8) { child.style.maxHeight = (window.innerHeight - 20) + 'px'; child.style.overflowY = 'auto'; b = child.getBoundingClientRect(); }   /* too many friends for the screen: the list scrolls */
          if (b.bottom > window.innerHeight) child.style.top = (-5 - (b.bottom - window.innerHeight)) + 'px';
        };
        r.addEventListener('mouseenter', open); r.addEventListener('click', open);
        r.addEventListener('mouseleave', function () { if (performance.now() - touched > 1200) child.style.display = 'none'; });      /* (a tap makes the browser say the mouse came and left) */
      } else if (it.y === 0) {
        r.addEventListener('click', function (e) { e.stopPropagation(); closeMenu(); M._cw_menu_cmd(who, it.c); });
      }
      d.appendChild(r);
    });
    return d;
  }
  function menu(json, x, y, who) {
    closeMenu();
    var items; try { items = JSON.parse(json); } catch (e) { return; }
    menuEl = buildMenu(items, who, false);
    menuEl.style.display = 'block'; menuEl.style.left = css(x) + 'px'; menuEl.style.top = css(y) + 'px';
    root.appendChild(menuEl);
    var b = menuEl.getBoundingClientRect();
    if (b.right > window.innerWidth) menuEl.style.left = Math.max(0, window.innerWidth - b.width - 4) + 'px';
    if (b.bottom > window.innerHeight) menuEl.style.top = Math.max(0, window.innerHeight - b.height - 4) + 'px';
    cv.style.pointerEvents = 'none';
  }

  /* ---------- a picture picked from the user's files ---------- */
  function pickImage(who) {
    var inp = document.createElement('input'); inp.type = 'file'; inp.accept = 'image/*'; inp.style.display = 'none';
    root.appendChild(inp);
    inp.addEventListener('change', function () {
      var f = inp.files && inp.files[0]; inp.remove();
      if (!f) return;
      createImageBitmap(f).then(function (bm) {
        var k = Math.min(1, 512 / Math.max(bm.width, bm.height)), w = Math.max(1, Math.round(bm.width * k)), h = Math.max(1, Math.round(bm.height * k));
        var c = document.createElement('canvas'); c.width = w; c.height = h;
        var g = c.getContext('2d'); g.drawImage(bm, 0, 0, w, h);
        var d = g.getImageData(0, 0, w, h).data, p = M._malloc(w * h * 4);
        M.HEAPU8.set(d, p); M._cw_custom_image(who, p, w, h); M._free(p);
      }, function () { alert("Couldn't open that picture."); });
    });
    inp.click();
  }

  /* ---------- pointer ---------- */
  function cursor(kind) {
    if (menuEl) return;
    cv.style.pointerEvents = kind ? 'auto' : 'none';
    cv.style.cursor = kind === 2 ? 'grabbing' : kind === 1 ? 'grab' : 'default';
  }
  function pt(e) { return [Math.round(e.clientX * dpr), Math.round(e.clientY * dpr)]; }
  function onMove(e) { var p = pt(e); M._cw_pointer(p[0], p[1], e.buttons & 1 ? 1 : 0); }
  function onDown(e) {
    if (e.button !== 0) return;
    closeMenu();
    var p = pt(e);
    if (M._cw_down(p[0], p[1], e.timeStamp)) { e.preventDefault(); e.stopPropagation(); }
  }
  function onUp(e) { var p = pt(e); M._cw_pointer(p[0], p[1], 0); }
  function onCtx(e) {
    var p = pt(e);
    if (M._cw_hit(p[0], p[1])) { e.preventDefault(); e.stopPropagation(); M._cw_context(p[0], p[1]); }
  }

  /* ---------- fingers: drag and throw with one, tap, or hold still for the menu ---------- */
  var touch = null, touched = -1e9;
  function touchAt(e) { for (var i = 0; i < e.changedTouches.length; i++) if (touch && e.changedTouches[i].identifier === touch.id) return e.changedTouches[i]; return null; }
  function touchEnd(x, y) { clearTimeout(touch.hold); touch = null; M._cw_pointer(x, y, 0); setTimeout(function () { if (!touch && running) M._cw_pointer(-100000, -100000, 0); }, 80); }   /* (let go there first, then the finger is gone) */
  function onTouchStart(e) {
    touched = performance.now();
    if (touch) { e.preventDefault(); return; }
    var t = e.changedTouches[0], over = root.elementFromPoint(t.clientX, t.clientY), at = null;
    if (menuEl && over && menuEl.contains(over)) return;                     /* the menu gets it */
    if (box && over && box.el.contains(over)) return;
    [[0, 0], [-12, 0], [12, 0], [0, -12], [0, 12]].forEach(function (o) {   /* a finger is not that exact */
      if (!at && M._cw_hit(Math.round((t.clientX + o[0]) * dpr), Math.round((t.clientY + o[1]) * dpr))) at = o;
    });
    closeMenu();
    if (!at) return;
    var x = Math.round((t.clientX + at[0]) * dpr), y = Math.round((t.clientY + at[1]) * dpr);
    M._cw_pointer(x, y, 0);
    if (!M._cw_down(x, y, e.timeStamp)) { M._cw_pointer(-100000, -100000, 0); return; }
    e.preventDefault(); e.stopPropagation();                                 /* no scrolling, no second click made up by the browser */
    touch = { id: t.identifier, x: t.clientX, y: t.clientY, dx: at[0], dy: at[1] };
    touch.hold = setTimeout(function () { touchEnd(x, y); M._cw_context(x, y); }, 550);
  }
  function onTouchMove(e) {
    var t = touchAt(e); if (!t) return;
    e.preventDefault();
    if (Math.abs(t.clientX - touch.x) + Math.abs(t.clientY - touch.y) > 12) clearTimeout(touch.hold);
    M._cw_pointer(Math.round((t.clientX + touch.dx) * dpr), Math.round((t.clientY + touch.dy) * dpr), 1);
  }
  function onTouchEnd(e) {
    touched = performance.now();
    var t = touchAt(e); if (!t) return;
    e.preventDefault(); touchEnd(Math.round((t.clientX + touch.dx) * dpr), Math.round((t.clientY + touch.dy) * dpr));
  }

  /* ---------- Pet AI ---------- */
  /* AI services do not answer web pages (CORS), so requests go through a proxy: POST <proxy>/api/proxy with a form field "meta".
     Another one: window.CLOCKWISE_AI_PROXY = 'https://...' before loading. */
  function http(tag, url, key, body) {
    var done = false;
    function answer(status, text) {
      if (done || !running) return;
      done = true;
      var n = M.lengthBytesUTF8(text) + 1, p = M._malloc(n);
      M.stringToUTF8(text, p, n); M._cw_http_answer(tag, status, p); M._free(p);
    }
    if (navigator.onLine === false) { setTimeout(function () { answer(0, ''); }, 0); return; }
    var exa = url.indexOf('https://mcp.exa.ai/') === 0, headers = [['Accept', exa ? 'application/json, text/event-stream' : 'application/json']];
    if (key) headers.push(['Authorization', 'Bearer ' + key]);
    var stop = new AbortController(), timer = setTimeout(function () { stop.abort(); }, 70000), call;
    if (exa || /^https:\/\/(wttr\.in|en\.wikipedia\.org)\//.test(url) || /^http:\/\/(127\.0\.0\.1|localhost)[:\/]/.test(url)) {    /* the web search answers pages itself; and */               /* a model on this computer: no proxy can reach that */
      if (body !== null) headers.push(['Content-Type', 'application/json']);
      call = fetch(url, { method: body === null ? 'GET' : 'POST', headers: headers, body: body === null ? undefined : body, credentials: 'omit', signal: stop.signal })
        .then(function (r) { return r.text().then(function (t) { answer(r.status, t); }); });
    } else {
      var form = new FormData();
      form.append('meta', JSON.stringify({ url: url, method: body === null ? 'GET' : 'POST', headers: headers, bodyMode: body === null ? 'none' : 'raw', bodyText: body || '', contentType: 'application/json', timeoutMs: 60000, formFields: [] }));
      call = fetch((window.CLOCKWISE_AI_PROXY || 'https://proxi.on.websim.com').replace(/\/+$/, '') + '/api/proxy', { method: 'POST', body: form, credentials: 'omit', signal: stop.signal })
        .then(function (r) { return r.json().then(function (e) {
          if (e.error && !e.ok) answer(r.status === 429 || e.status === 429 ? 429 : 0, '');
          else answer(e.status || 0, typeof e.body === 'string' ? e.body : '');
        }); });
    }
    call.catch(function (e) { console.warn('Clockwise: the AI request did not work:', e && e.name); answer(0, ''); }).then(function () { clearTimeout(timer); });
  }
  function memSave(name, s, add) {
    var k = 'clockwise-mem-' + name;
    try {
      if (add) s = (localStorage.getItem(k) || '') + s;
      if (/-chat$/.test(name) && s.length > 60000) s = s.slice(s.indexOf('\n', s.length - 50000) + 1);
      if (s) localStorage.setItem(k, s); else localStorage.removeItem(k);
      return 1;
    } catch (e) { return 0; }
  }
  function memLoad(name) {
    var s = ''; try { s = localStorage.getItem('clockwise-mem-' + name) || ''; } catch (e) {}
    var n = M.lengthBytesUTF8(s) + 1, p = M._malloc(n); M.stringToUTF8(s, p, n);
    return p;
  }
  var box = null;                                                            /* the text box above the one who is talked to */
  function talkEnd(text) {
    if (!box) return;
    var who = box.who, n = M.lengthBytesUTF8(text) + 1, p = M._malloc(n);
    box.el.remove(); M._free(box.xy); box = null;
    M.stringToUTF8(text, p, n); M._cw_talked(who, p); M._free(p);
  }
  function talk(who, name) {
    if (box) { box.el.remove(); M._free(box.xy); box = null; }
    closeMenu();
    var el = document.createElement('form'), inp = document.createElement('input'), send = document.createElement('button');
    el.className = 'talk'; inp.placeholder = 'Say something to ' + name; inp.maxLength = 900; inp.autocomplete = 'off'; inp.setAttribute('aria-label', inp.placeholder);
    send.textContent = '\u2191'; send.setAttribute('aria-label', 'Send');
    el.appendChild(inp); el.appendChild(send); root.appendChild(el);
    el.addEventListener('submit', function (e) { e.preventDefault(); talkEnd(inp.value.trim()); });
    ['keydown', 'keyup', 'keypress'].forEach(function (ev) { el.addEventListener(ev, function (e) { e.stopPropagation(); if (ev === 'keydown' && e.key === 'Escape') talkEnd(''); }); });       /* what is typed is not for the page */
    box = { who: who, el: el, xy: M._malloc(8) };
    placeTalk();
    if (box) inp.focus();
  }
  function placeTalk() {
    if (!box) return;
    var ok = M._cw_box_at(box.who, Math.round(box.el.offsetWidth * dpr), Math.round((box.el.offsetHeight + 9) * dpr), box.xy);
    if (!ok) { box.el.remove(); M._free(box.xy); box = null; return; }
    var x = css(M.HEAP32[box.xy >> 2]), y = css(M.HEAP32[(box.xy >> 2) + 1]);
    box.el.style.left = Math.max(4, Math.min(window.innerWidth - box.el.offsetWidth - 4, x)) + 'px'; box.el.style.top = Math.max(4, y) + 'px';
  }

  /* ---------- lifecycle ---------- */
  function resize() {
    /* the engine draws every friend at full size in memory: on a 2x screen that is 4x the pixels and memory, so by default we render at CSS-pixel size
       and let the browser scale the canvas up. Set window.CLOCKWISE_RENDER_SCALE = 2 before loading for sharper (but heavier) pets. */
    dpr = Math.min(window.devicePixelRatio || 1, window.CLOCKWISE_RENDER_SCALE || 1);
    vw = Math.round(window.innerWidth * dpr); vh = Math.round(window.innerHeight * dpr);
    if (cv) { cv.width = vw; cv.height = vh; cv.style.width = window.innerWidth + 'px'; cv.style.height = window.innerHeight + 'px'; }
    M._cw_resize(vw, vh, dpr);
  }
  function loop(t) {
    if (!running) return;
    M._cw_frame(t / 1000);
    render();
    placeTalk();
    raf = requestAnimationFrame(loop);
  }
  var STYLE = '.m{position:fixed;display:none;min-width:190px;background:#fbfaf7;color:#221e2a;border:1px solid #2a2230;border-radius:8px;padding:4px 0;font:13px/1.2 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;box-shadow:0 6px 24px rgba(0,0,0,.28);pointer-events:auto;user-select:none;z-index:2}' +
    '.m.sub{position:absolute}.it,.lbl{position:relative;display:flex;align-items:center;padding:5px 12px 5px 6px;white-space:nowrap}' +
    '.it{cursor:default}.it:hover{background:#6a30b8;color:#fff}.lbl{color:#7d7589;font-weight:600}' +
    '.ck{width:16px;text-align:center}.tx{flex:1}.ar{margin-left:18px;opacity:.7}.sep{height:1px;background:#d9d4de;margin:4px 8px}' +
    '.talk{position:fixed;display:flex;width:290px;max-width:92vw;box-sizing:border-box;margin:0;padding:6px;background:#fff;border:2px solid #2a2230;border-radius:14px;box-shadow:0 6px 20px rgba(0,0,0,.25);pointer-events:auto;z-index:3}' +
    '.talk:after{content:"";position:absolute;left:50%;bottom:-8px;margin-left:-7px;width:12px;height:12px;background:#fff;border:solid #2a2230;border-width:0 2px 2px 0;transform:rotate(45deg)}' +
    '.talk input{flex:1;min-width:0;border:0;outline:0;background:none;color:#221e2a;padding:4px 6px;font:16px system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}' +
    '.talk button{margin-left:6px;position:relative;z-index:1;width:32px;height:32px;border:0;border-radius:10px;background:#6a30b8;color:#fff;font:700 17px system-ui,sans-serif;cursor:pointer}';
  function start() {
    if (running) return;
    if (!document.body) { document.addEventListener('DOMContentLoaded', start, { once: true }); return; }
    host = document.createElement('div');
    host.setAttribute('data-clockwise', '');
    host.style.cssText = 'all:initial;position:fixed;left:0;top:0;width:0;height:0;z-index:2147483647;pointer-events:none';
    root = host.attachShadow({ mode: 'closed' });
    var st = document.createElement('style'); st.textContent = STYLE; root.appendChild(st);
    cv = document.createElement('canvas');
    cv.style.cssText = 'position:fixed;left:0;top:0;pointer-events:none;z-index:1;background:transparent';
    root.appendChild(cv); cx = cv.getContext('2d');
    document.body.appendChild(host);
    resize();
    running = true;
    on(window, 'resize', resize);
    on(window, 'mousemove', onMove, true);
    on(window, 'mouseup', onUp, true);
    on(window, 'keydown', function (e) { if ((e.key === 'r' || e.key === 'R') && !e.repeat && !e.ctrlKey && !e.metaKey && !e.altKey) { M._cw_key_r(); } }, true);      /* R while holding a friend: tie him to a rope */
    on(window, 'blur', function () { M._cw_pointer(-100000, -100000, 0); });
    on(window, 'contextmenu', onCtx, true);
    on(window, 'keydown', function (e) { if (e.key === 'Escape') closeMenu(); }, true);
    on(window, 'mousedown', function (e) { if (menuEl && e.target !== host) closeMenu(); }, true);      /* clicks inside our shadow tree arrive retargeted to the host */
    on(window, 'touchstart', onTouchStart, { capture: true, passive: false });
    on(window, 'touchmove', onTouchMove, { capture: true, passive: false });
    on(window, 'touchend', onTouchEnd, { capture: true, passive: false });
    on(window, 'touchcancel', onTouchEnd, { capture: true, passive: false });
    on(cv, 'mousedown', onDown);
    on(cv, 'contextmenu', onCtx);
    for (var slot = 0; slot < 8; slot++) {                      /* characters made earlier on this site */
      var kept = null;
      try { kept = localStorage.getItem('clockwise-custom-' + slot); } catch (e) {}
      if (kept) studioCall('save ' + slot + '\n' + kept);
    }
    window.cwOpenMenu = openStudio; window.cwCloseMenu = closeStudio; window.cwBridge = studioCall;
    window.cwKeep = function (slot, b64) {
      try { if (b64) localStorage.setItem('clockwise-custom-' + slot, b64); else localStorage.removeItem('clockwise-custom-' + slot); }
      catch (e) { console.warn('Clockwise: this browser would not keep the character', e); }
    };
    M._cw_boot(vw, vh, dpr, performance.now() / 1000);
    M._cw_pointer(-100000, -100000, 0);
    raf = requestAnimationFrame(loop);
  }
  /* ---------- the settings and character creator window:  cwOpenMenu() / cwCloseMenu() ---------- */
  var studio = null;
  function studioCall(req) {
    var n = M.lengthBytesUTF8(req) + 1, p = M._malloc(n);
    M.stringToUTF8(req, p, n);
    var r = M._cw_ui(p), text = M.UTF8ToString(r);
    M._free(p); M._free(r);
    return text;
  }
  function openStudio() {
    if (studio || !running) return;
    closeMenu();
    studio = document.createElement('div');
    studio.style.cssText = 'position:fixed;left:0;top:0;right:0;bottom:0;width:100%;height:100%;z-index:2147483000;background:rgba(0,0,0,.45);display:flex;align-items:center;justify-content:center';
    var frame = document.createElement('iframe');
    frame.title = 'Clockwise settings';
    frame.allow = 'clipboard-read';
    frame.style.cssText = 'width:96vw;height:92vh;max-width:1180px;max-height:840px;border:0;border-radius:12px;background:#fff';
    frame.srcdoc = studioCall('html');
    studio.appendChild(frame);
    studio.addEventListener('mousedown', function (e) { if (e.target === studio) closeStudio(); });
    document.body.appendChild(studio);
  }
  function closeStudio() { if (studio) { studio.remove(); studio = null; } }
  function quit() {
    closeStudio();
    running = false; cancelAnimationFrame(raf); closeMenu();
    listeners.forEach(function (l) { l[0].removeEventListener(l[1], l[2], l[3]); });
    listeners = [];
    if (host) host.remove();
    window.__clockwise = null;
  }
  return { start: start, quit: quit, present: present, move: move, petGone: petGone, bubble: bubble, bubbleAt: bubbleAt, bubbleHide: bubbleHide,
           scan: scan, blood: blood, bloodClear: bloodClear, store: store, load: load, soundLoad: soundLoad, soundPlay: soundPlay,
           menu: menu, openStudio: openStudio, closeStudio: closeStudio, pickImage: pickImage, cursor: cursor, rope: rope, nudge: nudge, touch: true,
           http: http, talk: talk, memSave: memSave, memLoad: memLoad };
})();

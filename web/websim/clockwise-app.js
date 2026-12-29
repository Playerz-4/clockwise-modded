// The Clockwise app (friends, settings, character creator) as a desktop window with its own taskbar button.
(() => {
  const $ = s => document.querySelector(s);
  const make = html => { const t = document.createElement('template'); t.innerHTML = html.trim(); return t.content.firstElementChild; };
  document.head.append(make(`<style>
    #clockwise-app{left:calc(7% + 60px);top:calc(7% + 40px);width:min(900px,calc(90% - 60px));z-index:2}
    #clockwise-app .wm-body{padding:0!important;display:grid;place-items:center;background:#1b1b1b!important}
    #clockwise-app iframe{position:absolute;inset:0;width:100%;height:100%;border:0}
    .cw-face{display:block;width:28px;height:28px;border-radius:50%;box-sizing:border-box;border:3px solid #3f6aa8;background:linear-gradient(#d33,#d33) 50% 22%/2px 9px no-repeat,linear-gradient(90deg,#d33,#d33) 78% 50%/8px 2px no-repeat,#f4f4f4}
    .kde-wicon .cw-face{width:16px;height:16px;border-width:2px;background-size:1px 5px,4px 1px,auto}
    @media (max-width:700px){#clockwise-app{z-index:2}}
  </style>`));
  const win = make(`<section class="wm-win" id="clockwise-app" data-focused aria-label="Clockwise">
    <header class="wm-title kde-title"><button class="kde-wicon" title="Clockwise" aria-label="Clockwise"><span class="cw-face"></span></button><span class="kde-title-text">Clockwise</span>
    <div class="kde-wbtns"><button class="kde-wbtn" data-do="min" title="Minimize" aria-label="Minimize">⌄</button><button class="kde-wbtn" data-do="max" title="Maximize" aria-label="Maximize">⌃</button><button class="kde-wbtn" data-kind="close" data-do="close" title="Close" aria-label="Close">×</button></div></header>
    <div class="wm-body"><span>Starting Clockwise…</span></div></section>`);
  const task = make('<button class="kde-task" id="clockwise-task" title="Clockwise" aria-label="Clockwise"><span class="kde-task-icon"><span class="cw-face"></span></span></button>');
  const entry = make('<button class="application" data-name="clockwise"><span class="app-glyph cw-face"></span><span>Clockwise<small>Friends, settings, character creator</small></span></button>');
  const term = $('#terminal'), termTask = $('#terminal-task'), body = win.querySelector('.wm-body');
  term.after(win);
  termTask.before(task);
  $('#applications').prepend(entry);

  let front = win;
  const engine = () => { const m = window.__clockwise; return m && m.cw && window.cwBridge ? m : null; };
  function paint() {
    win.style.zIndex = front === win ? 2 : 1;
    term.style.zIndex = front === term ? 2 : 1;
    for (const [w, t] of [[win, task], [term, termTask]]) {
      w.toggleAttribute('data-focused', front === w);
      t.dataset.state = w.hidden ? (t.dataset.state === 'launcher' ? 'launcher' : 'minimized') : front === w ? 'focus' : 'normal';
    }
  }
  function raise(w) { front = w; paint(); }
  function fill() {
    const m = engine();
    if (!m || win.hidden || body.querySelector('iframe')) return;
    const frame = document.createElement('iframe');
    frame.title = 'Clockwise';
    frame.allow = 'clipboard-read';
    frame.srcdoc = window.cwBridge('html');
    frame.addEventListener('load', () => {
      const w = frame.contentWindow, at = () => frame.getBoundingClientRect();
      w.addEventListener('pointerdown', () => raise(win), true);
      // A pet in front of this window can still be grabbed.
      w.addEventListener('mousemove', e => {
        const r = at();
        window.dispatchEvent(new MouseEvent('mousemove', { clientX: e.clientX + r.left, clientY: e.clientY + r.top, buttons: e.buttons }));
      }, true);
      window.cwTouchFrame?.(w, at);
    });
    body.append(frame);
  }
  function open() { win.hidden = false; raise(win); fill(); }
  function hide(state) {
    win.hidden = true;
    task.dataset.state = state;
    if (state === 'launcher') body.querySelector('iframe')?.remove(); // opens fresh next time
    if (!term.hidden) front = term;
    paint();
  }

  win.addEventListener('click', e => {
    const what = e.target.closest('[data-do]')?.dataset.do;
    if (what === 'min') hide('minimized');
    if (what === 'close') hide('launcher');
    if (what === 'max') win.classList.toggle('maximized');
  });
  task.onclick = () => (win.hidden || front !== win ? open() : hide('minimized'));
  entry.onclick = () => { open(); $('#launcher').hidden = true; $('#start').setAttribute('aria-expanded', 'false'); };
  win.addEventListener('pointerdown', () => raise(win));
  term.addEventListener('pointerdown', () => raise(term));
  termTask.onclick = () => {
    if (term.hidden || front !== term) { term.hidden = false; raise(term); } else { term.hidden = true; if (!win.hidden) front = win; paint(); }
  };
  new MutationObserver(() => { if (term.hidden && front === term && !win.hidden) front = win; if (!term.hidden && win.hidden) front = term; paint(); })
    .observe(term, { attributes: true, attributeFilter: ['hidden'] });

  const bar = win.querySelector('.kde-title');
  bar.addEventListener('dblclick', e => { if (!e.target.closest('button')) win.classList.toggle('maximized'); });
  bar.addEventListener('pointerdown', e => {
    if (e.target.closest('button') || win.classList.contains('maximized')) return;
    const r = win.getBoundingClientRect(), x = e.clientX, y = e.clientY;
    bar.setPointerCapture(e.pointerId);
    bar.onpointermove = v => {
      win.style.left = Math.max(0, Math.min(innerWidth - 100, r.left + v.clientX - x)) + 'px';
      win.style.top = Math.max(0, Math.min(innerHeight - 100, r.top + v.clientY - y)) + 'px';
    };
    bar.onpointerup = bar.onpointercancel = () => { bar.onpointermove = null; };
  });

  // "Settings and character creator..." in a pet's menu opens this window, not a second copy.
  let hooked = null;
  setInterval(() => {
    const m = engine();
    if (m && hooked !== m) {
      hooked = m;
      m.cw.openStudio = window.cwOpenMenu = open;
      m.cw.closeStudio = window.cwCloseMenu = () => hide('launcher');
      fill();
    }
    if (!m && hooked) { hooked = null; body.querySelector('iframe')?.remove(); body.firstElementChild.textContent = 'Clockwise was closed. Reload the page to bring it back.'; }
  }, 250);
  paint();
})();

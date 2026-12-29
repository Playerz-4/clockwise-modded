// Touch for the pets: drag and throw with a finger, tap, or hold still for the menu.
// Clockwise 2.9 and later does this by itself (cw.touch); this file then only helps with pets in front of the Clockwise app.
(() => {
  const FAR = -100000;
  let touch = null;
  const live = () => {
    const m = window.__clockwise;
    return m && m.cw && typeof m._cw_hit === 'function' ? m : null;
  };
  const engine = () => { const m = live(); return m && !m.cw.touch ? m : null; };
  const scale = () => Math.min(devicePixelRatio || 1, window.CLOCKWISE_RENDER_SCALE || 1);
  let off = () => ({ left: 0, top: 0 });
  const mine = e => touch && Array.from(e.changedTouches).find(t => t.identifier === touch.id);
  const px = t => [Math.round((t.clientX + off().left + touch.dx) * scale()), Math.round((t.clientY + off().top + touch.dy) * scale())];
  function release(m, x, y) {
    clearTimeout(touch.hold);
    touch = null;
    m._cw_pointer(x, y, 0);
    setTimeout(() => { if (!touch && live()) m._cw_pointer(FAR, FAR, 0); }, 80);
  }
  const opt = { capture: true, passive: false };

  // The pet menu: a tap opens a sub menu and keeps it open, and long lists scroll.
  let touched = -1e9;
  const attach = Element.prototype.attachShadow;
  Element.prototype.attachShadow = function (init) {
    const root = attach.call(this, init);
    if (this.hasAttribute('data-clockwise')) menuFixes(root);
    return root;
  };
  function menuFixes(root) {
    root.addEventListener('mouseleave', e => {
      if (engine() && performance.now() - touched < 1200) e.stopImmediatePropagation();
    }, true);
    const fit = e => {
      const row = e.target.closest?.('.it'), sub = row?.querySelector(':scope > .m.sub');
      if (!engine() || !sub) return;
      for (const other of row.parentNode.querySelectorAll(':scope > .it > .m.sub')) if (other !== sub) other.style.display = 'none';
      const b = sub.getBoundingClientRect();
      if (b.height <= innerHeight - 8) return;
      sub.style.maxHeight = (innerHeight - 20) + 'px';
      sub.style.overflowY = 'auto';
      sub.style.top = (4 - row.getBoundingClientRect().top) + 'px';
    };
    root.addEventListener('mouseover', fit);
    root.addEventListener('click', fit);
  }
  for (const type of ['touchstart', 'touchend']) addEventListener(type, () => { touched = performance.now(); }, true);

  // The same for a window inside the page (the Clockwise app): at() says where it is.
  function listen(target, at) {
  const get = target === window ? engine : live;
  target.addEventListener('touchstart', e => {
    const m = get();
    if (!m) return;
    if (touch) { e.preventDefault(); return; }
    if (e.target?.hasAttribute?.('data-clockwise')) return; // the pet's own menu
    const t = e.changedTouches[0], o = at();
    const near = [[0, 0], [-12, 0], [12, 0], [0, -12], [0, 12]].find(([dx, dy]) =>
      m._cw_hit(Math.round((t.clientX + o.left + dx) * scale()), Math.round((t.clientY + o.top + dy) * scale())));
    if (!near) return;
    off = at;
    touch = { id: t.identifier, x: t.clientX, y: t.clientY, dx: near[0], dy: near[1], hold: 0 };
    const [x, y] = px(t);
    m._cw_pointer(x, y, 0);
    if (!m._cw_down(x, y, e.timeStamp)) { touch = null; m._cw_pointer(FAR, FAR, 0); return; }
    e.preventDefault(); // no scrolling while holding a pet
    e.stopPropagation();
    touch.hold = setTimeout(() => { release(m, x, y); m._cw_context(x, y); }, 550);
  }, opt);
  target.addEventListener('touchmove', e => {
    const m = get(), t = mine(e);
    if (!m || !t) return;
    e.preventDefault();
    if (Math.abs(t.clientX - touch.x) + Math.abs(t.clientY - touch.y) > 12) clearTimeout(touch.hold);
    m._cw_pointer(...px(t), 1);
  }, opt);
  for (const type of ['touchend', 'touchcancel']) target.addEventListener(type, e => {
    const m = get(), t = mine(e);
    if (!m || !t) return;
    e.preventDefault();
    release(m, ...px(t));
  }, opt);
  }
  listen(window, () => ({ left: 0, top: 0 }));
  window.cwTouchFrame = listen;
})();

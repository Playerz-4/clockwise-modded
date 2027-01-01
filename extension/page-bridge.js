// Runs in the page context. Talks to the WASM engine (window.__clockwise / Module.cw).
(() => {
  const wait = (ms) => new Promise(r => setTimeout(r, ms));

  async function waitForEngine(timeoutMs = 15000) {
    const start = Date.now();
    while (Date.now() - start < timeoutMs) {
      const m = window.__clockwise;
      if (m && m._cw_ui && m.UTF8ToString && m.stringToUTF8 && m.lengthBytesUTF8 && m._malloc && m._free) return m;
      await wait(100);
    }
    throw new Error('Clockwise engine is not ready on this page yet.');
  }

  function callUi(m, req) {
    const n = m.lengthBytesUTF8(req) + 1;
    const p = m._malloc(n);
    try {
      m.stringToUTF8(req, p, n);
      const rptr = m._cw_ui(p);
      if (!rptr) return null;
      const txt = m.UTF8ToString(rptr);
      m._free(rptr);
      return txt;
    } finally {
      m._free(p);
    }
  }

  function parseState(m) {
    const txt = callUi(m, 'state');
    return txt ? JSON.parse(txt) : null;
  }

  async function handle(action, args) {
    const m = await waitForEngine();
    if (action === 'getState') return { ok: true, state: parseState(m) };
    if (action === 'openStudio') { if (typeof window.cwOpenMenu === 'function') window.cwOpenMenu(); return { ok: true }; }
    if (action === 'cmd') { m._cw_menu_cmd(args.who ?? -1, args.cmd|0); return { ok: true, state: parseState(m) }; }
    if (action === 'bringAll') { callUi(m, 'bringall'); return { ok: true, state: parseState(m) }; }
    if (action === 'doAction') {
      const who = args.who|0;
      // UQ action ids are exposed via state.actions; the menu command IDM_ACT = 2000 + who*4 + kind is internal.
      // Use cw_do for web-native tricks, else fall back to menu commands by asking engine to perform unique action via _cw_menu_cmd is not available.
      // So we trigger via the studio-less path: call cw_ui "cmd" is for menu IDs; unique actions aren't menu IDs.
      // We implement via _cw_menu_cmd on a dedicated action bridge by using the mod/act mechanism? Instead use cw_do mapping for common ones and special-case.
      return { ok: false, error: 'Direct unique-action triggering is not exposed; use Studio or a supported command.' };
    }
    if (action === 'cwDo') { const r = m._cw_do(args.who|0, args.what|0); return { ok: true, result: r }; }
    return { ok: false, error: 'Unknown action: ' + action };
  }

  window.addEventListener('message', async (ev) => {
    if (ev.source !== window || !ev.data || !ev.data.cwExtReq) return;
    const { cwExtReq, action, args } = ev.data;
    try {
      const payload = await handle(action, args || {});
      window.postMessage({ cwExtReply: cwExtReq, payload }, '*');
    } catch (e) {
      window.postMessage({ cwExtReply: cwExtReq, payload: { ok: false, error: String(e && e.message || e) } }, '*');
    }
  });
})();

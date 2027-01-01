/* content script: inject engine + bridge into the page, relay popup messages */
(() => {
  const ENGINE_SRC = chrome.runtime.getURL('engine/clockwise.js');
  const BRIDGE_SRC = chrome.runtime.getURL('page-bridge.js');
  let injected = false;

  function inject(src, id) {
    if (document.getElementById(id)) return;
    const s = document.createElement('script');
    s.id = id;
    s.src = src;
    s.async = false;
    (document.head || document.documentElement).appendChild(s);
  }

  function ensureLoaded() {
    inject(ENGINE_SRC, 'cw-ext-engine');
    inject(BRIDGE_SRC, 'cw-ext-bridge');
    injected = true;
  }

  chrome.runtime.onMessage.addListener((msg, _sender, sendResponse) => {
    if (!msg || !msg.type) return;
    if (msg.type === 'ENSURE_LOADED') { ensureLoaded(); sendResponse({ ok: true, injected }); return; }
    if (msg.type === 'CW_QUERY') {
      ensureLoaded();
      const reqId = Math.random().toString(36).slice(2);
      const timer = setTimeout(() => {
        window.removeEventListener('message', onMsg);
        sendResponse({ ok: false, error: 'Timed out waiting for Clockwise engine on this page. Click Activate on page and make sure the site allows scripts.' });
      }, 15000);
      function onMsg(ev) {
        if (ev.source !== window || !ev.data || ev.data.cwExtReply !== reqId) return;
        window.removeEventListener('message', onMsg);
        clearTimeout(timer);
        sendResponse(ev.data.payload);
      }
      window.addEventListener('message', onMsg);
      window.postMessage({ cwExtReq: reqId, action: msg.action, args: msg.args || {} }, '*');
      return true; // async
    }
  });
})();

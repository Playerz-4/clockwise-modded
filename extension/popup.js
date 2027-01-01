
async function getActiveTab() {
  const [tab] = await chrome.tabs.query({ active: true, currentWindow: true });
  return tab;
}

function setStatus(msg, err=false) {
  const s = document.getElementById('status');
  s.textContent = msg;
  s.className = err ? 'err' : '';
}

async function ensureContentScript(tabId) {
  try { await chrome.scripting.executeScript({ target: { tabId }, files: ['content.js'] }); } catch (e) {}
  try { await chrome.tabs.sendMessage(tabId, { type: 'ENSURE_LOADED' }); } catch (e) {}
}

async function send(action, args={}) {
  const tab = await getActiveTab();
  if (!tab || !tab.id) throw new Error('No active tab.');
  if (/^(chrome|edge|about|chrome-extension|moz-extension|devtools):/i.test(tab.url || '') || tab.url === '') {
    throw new Error('Open a normal website to use Clockwise pets.');
  }
  await ensureContentScript(tab.id);
  return new Promise((resolve) => {
    chrome.tabs.sendMessage(tab.id, { type: 'CW_QUERY', action, args }, (resp) => {
      const err = chrome.runtime.lastError;
      if (err) return resolve({ ok: false, error: err.message });
      resolve(resp || { ok:false, error:'No response' });
    });
  });
}

async function activateOnPage() {
  const tab = await getActiveTab();
  if (!tab || !tab.id) { setStatus('No active tab.', true); return; }
  if (/^(chrome|edge|about|chrome-extension|moz-extension|devtools):/i.test(tab.url || '') || !tab.url) {
    setStatus('Open a normal website first.', true); return;
  }
  setStatus('Activating on page...');
  await ensureContentScript(tab.id);
  for (let i=0;i<20;i++) {
    await new Promise(r=>setTimeout(r, 500));
    const r = await send('getState');
    if (r.ok) {
      setStatus('Active on this page.');
      try { await frameReady; frame.contentWindow.send('state'); } catch(e) {}
      return true;
    }
    setStatus('Waiting for engine... ' + (i+1) + '/20');
  }
  setStatus('Could not activate (page may block scripts).', true);
  return false;
}

document.getElementById('activate').addEventListener('click', activateOnPage);

let lastStateJson = null;

async function callUi(req) {
  const r = await send('ui', { req });
  if (!r.ok) throw new Error(r.error || 'ui failed');
  return r.text;
}

const FALLBACK_STATE = JSON.stringify({
  front: 0, goto: "", size: 2, gun: 0, gunSound: 1, voice: 0, cheese: 0, zap: 0, kill: 0,
  thru: 0, thruThrow: 0, weapon: 0, winmove: 0, discord: -1, launch: 0,
  weapons: ["Pistol"], physics: [], actions: [], cats: [],
  ids: {tiny:100,medium:101,big:102,bring:200,bye:108,byeAll:109,def:702,say:100,wave:101,sit:102,follow:103,trick:902,gun:117,talkAll:713,gunSound:118,voice:712,cheese:714,zap:718,kill:720,thru:722,thruThrow:723,weapon:620,clean:119,revive:121,winmove:908,set:300,discord:703,quit:705},
  friends: [], slots: [0,0,0,0,0,0,0,0],
  ai: { on:0, key:"", model:"gpt-4o-mini", url:"https://api.openai.com/v1/chat/completions", caps:-1, names:{}, web:1 },
  up: { st:0, ver:"", has:"" },
  mods: []
});
window.__FALLBACK_STATE = FALLBACK_STATE;
window.__lastStateJson = null;
window.cwBridge = (req) => {
  const r = String(req||'');
  if (r === 'state') return window.__lastStateJson || window.__FALLBACK_STATE;
  if (r === 'faces') return '{"w":64,"h":80,"faces":{}}';
  return '{"ok":1}';
};

async function handleStudioReq(req) {
  const reqLine = String(req || '');
  if (reqLine === 'faces') {
    const r = await send('ui', { req: 'faces' });
    return r.ok ? r.text : '{"w":64,"h":80,"faces":{}}';
  }
  if (reqLine === 'state') {
    const r = await send('ui', { req: 'state' });
    if (r.ok && r.text) { lastStateJson = r.text; window.__lastStateJson = r.text; return r.text; }
    return lastStateJson || FALLBACK_STATE;
  }
  if (reqLine === 'bringall' || reqLine.startsWith('cmd ') || reqLine.startsWith('ai') || reqLine.startsWith('save ') || reqLine.startsWith('delete ') || reqLine.startsWith('get ') || reqLine.startsWith('mod') || reqLine.startsWith('up') || reqLine === 'launch' || reqLine.startsWith('perm ')) {
    const r = await send('ui', { req: reqLine });
    if (r.ok) return r.text || '{"ok":1}';
    if (reqLine.startsWith('mod') || reqLine.startsWith('up')) return JSON.stringify({ error: r.error || 'Not available in extension/web mode.' });
    return JSON.stringify({ error: r.error || 'Activate Clockwise on a web page first.' });
  }
  const r = await send('ui', { req: reqLine });
  if (r.ok) return r.text || '{"ok":1}';
  return JSON.stringify({ error: r.error || 'Not available.' });
}

const frame = document.getElementById('frame');
let frameReadyResolve;
const frameReady = new Promise(r => { frameReadyResolve = r; });

(async () => {
  try {
    const html = await (await fetch(chrome.runtime.getURL('studio.html'))).text();
    const shim = `<script>
      window.__extQueue = [];
      window.__extReady = null;
      window.__extCall = (req) => new Promise((resolve, reject) => {
        const item = { req, resolve, reject };
        if (window.__extReady) window.__extReady(item);
        else window.__extQueue.push(item);
      });
      window.__extSetHandler = (handler) => {
        window.__extReady = handler;
        const q = window.__extQueue.splice(0);
        q.forEach(handler);
      };
    <` + `/script>`;
    frame.srcdoc = shim + html;
  } catch (e) {
    document.getElementById('status').textContent = 'Failed to load menu.';
    document.getElementById('status').className = 'err';
  }
})();

frame.addEventListener('load', async () => {
  const w = frame.contentWindow;
  if (!w) return;
  if (frameReadyResolve) { frameReadyResolve(); frameReadyResolve = null; }
  try {
    const hostCall = async (req) => await handleStudioReq(req);
    if (typeof w.__extSetHandler === 'function') {
      w.__extSetHandler((item) => {
        Promise.resolve(hostCall(item.req)).then(item.resolve).catch(err => item.reject(err));
      });
    } else {
      w.__extCall = hostCall;
    }
    w.embedded = true;
    w.call = function(req) {
      return Promise.resolve((w.__extCall ? w.__extCall(req) : hostCall(req))).then((text) => {
        if (typeof text !== 'string') return text;
        try { return JSON.parse(text); } catch (e) { return { error: String(text) }; }
      });
    };
    window.cwCloseMenu = () => window.close();
    w.cwCloseMenu = () => window.close();
    w.parent.cwCloseMenu = () => window.close();
    w.parent.cwBridge = (req) => window.__lastStateJson || window.__FALLBACK_STATE;
    w.cwAndroid = null;
    try { Object.defineProperty(w.navigator, 'clipboard', { value: { writeText: async()=>false, readText: async()=>'' }, configurable: true }); } catch(e) {}
    setStatus('Connecting...');
    const tab = await getActiveTab();
    if (tab && tab.id) await ensureContentScript(tab.id);
    const st = await send('getState');
    if (st.ok) {
      setStatus('Active on this page.');
    } else {
      setStatus('Click "Activate on page" to load pets.');
    }
    if (typeof w.send === 'function') w.send('state');
  } catch (e) {
    setStatus('UI loaded; activate page to connect.', false);
  }
});

(async () => {
  const tab = await getActiveTab();
  if (!tab || !tab.id || /^(chrome|edge|about|chrome-extension|moz-extension|devtools):/i.test(tab.url || '')) {
    setStatus('Open a normal website, then Activate.');
    return;
  }
  await ensureContentScript(tab.id);
  const r = await send('getState');
  if (r.ok) setStatus('Active on this page.');
  else setStatus('Click "Activate on page" to load pets.');
})();

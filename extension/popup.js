async function getActiveTab() {
  const [tab] = await chrome.tabs.query({ active: true, currentWindow: true });
  return tab;
}

function setStatus(msg, isError = false) {
  const el = document.getElementById('status');
  el.textContent = msg;
  el.classList.toggle('error', !!isError);
}

async function send(action, args = {}) {
  const tab = await getActiveTab();
  if (!tab || !tab.id) throw new Error('No active tab.');
  if (/^(chrome|edge|about|chrome-extension|moz-extension):/i.test(tab.url || '')) {
    throw new Error('Clockwise cannot run on browser internal pages. Open a normal website.');
  }
  await ensureContentScript(tab.id);
  return new Promise((resolve) => {
    chrome.tabs.sendMessage(tab.id, { type: 'CW_QUERY', action, args }, (resp) => {
      const err = chrome.runtime.lastError;
      if (err) { resolve({ ok: false, error: err.message }); return; }
      resolve(resp || { ok: false, error: 'No response.' });
    });
  });
}

async function ensureContentScript(tabId) {
  try {
    await chrome.scripting.executeScript({ target: { tabId }, files: ['content.js'] });
  } catch (e) {
    // ignore; might already be there or blocked
  }
  await chrome.tabs.sendMessage(tabId, { type: 'ENSURE_LOADED' }).catch(() => {});
}

let selectedWho = null;
let lastState = null;

function renderCharacters(state) {
  const root = document.getElementById('chars');
  root.innerHTML = '';
  const friends = (state && state.friends) || [];
  if (!friends.length) {
    root.textContent = 'No character data yet. Click Activate on this page.';
    return;
  }
  for (const f of friends) {
    const btn = document.createElement('button');
    btn.className = 'char' + (f.out ? ' out' : '') + (selectedWho === f.who ? ' selected' : '');
    btn.title = f.out ? `${f.name} is on the page (click to select)` : `Bring ${f.name}`;
    btn.innerHTML = `<span class="dot"></span><span class="name">${escapeHtml(f.name)}</span>`;
    btn.addEventListener('click', async () => {
      selectedWho = f.who;
      document.getElementById('targetName').textContent = f.name;
      renderCharacters(lastState);
      if (!f.out) {
        setStatus(`Bringing ${f.name}...`);
        const r = await send('cmd', { who: f.who, cmd: 200 + f.who }); // IDM_BRING + who
        if (!r.ok) { setStatus(r.error || 'Failed.', true); return; }
        lastState = r.state || lastState;
        renderCharacters(lastState);
        setStatus(`${f.name} is on the page.`);
      } else {
        setStatus(`${f.name} selected.`);
      }
    });
    root.appendChild(btn);
  }
}

function escapeHtml(s) {
  return String(s).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
}

async function refresh() {
  setStatus('Loading characters...');
  const r = await send('getState');
  if (!r.ok) { setStatus(r.error || 'Could not load state. Click Activate first.', true); return; }
  lastState = r.state;
  // keep selection if still exists
  if (selectedWho != null && !(lastState.friends || []).find(f => f.who === selectedWho)) selectedWho = null;
  if (selectedWho == null) {
    const out = (lastState.friends || []).find(f => f.out);
    if (out) { selectedWho = out.who; document.getElementById('targetName').textContent = out.name; }
  } else {
    const f = (lastState.friends || []).find(x => x.who === selectedWho);
    if (f) document.getElementById('targetName').textContent = f.name;
  }
  renderCharacters(lastState);
  setStatus('Ready. Characters marked green are on the page.');
}

document.getElementById('activate').addEventListener('click', async () => {
  setStatus('Injecting Clockwise into this page...');
  const tab = await getActiveTab();
  if (!tab || !tab.id) return setStatus('No active tab.', true);
  try {
    await chrome.scripting.executeScript({ target: { tabId: tab.id }, files: ['content.js'] });
    await chrome.tabs.sendMessage(tabId, { type: 'ENSURE_LOADED' });
  } catch (e) {
    // continue; may still work if already injected
  }
  // give engine a moment to boot, then poll
  let ok = false;
  for (let i = 0; i < 20; i++) {
    await new Promise(r => setTimeout(r, 500));
    const r = await send('getState');
    if (r.ok && r.state) { lastState = r.state; ok = true; break; }
    setStatus('Waiting for engine... (' + (i+1) + '/20)');
  }
  if (!ok) { setStatus('Engine did not respond. Make sure this is a normal web page (not chrome://) and try again.', true); return; }
  renderCharacters(lastState);
  setStatus('Clockwise is active on this page.');
});

document.getElementById('openStudio').addEventListener('click', async () => {
  setStatus('Opening Studio...');
  const r = await send('openStudio');
  if (!r.ok) setStatus(r.error || 'Could not open Studio.', true);
  else setStatus('Studio opened on the page.');
});

document.getElementById('bringAll').addEventListener('click', async () => {
  setStatus('Bringing everyone...');
  const r = await send('bringAll');
  if (!r.ok) { setStatus(r.error || 'Failed.', true); return; }
  lastState = r.state || lastState;
  renderCharacters(lastState);
  setStatus('Everyone is being brought out.');
});

document.getElementById('byeAll').addEventListener('click', async () => {
  setStatus('Sending everyone home...');
  const r = await send('cmd', { who: -1, cmd: 109 }); // IDM_BYE_ALL
  if (!r.ok) { setStatus(r.error || 'Failed.', true); return; }
  lastState = r.state || lastState;
  renderCharacters(lastState);
  setStatus('Everyone sent home.');
});

document.getElementById('byeSelected').addEventListener('click', async () => {
  if (selectedWho == null) return setStatus('Select a character first.', true);
  const r = await send('cmd', { who: selectedWho, cmd: 108 }); // IDM_BYE_ONE
  if (!r.ok) { setStatus(r.error || 'Failed.', true); return; }
  lastState = r.state || lastState;
  renderCharacters(lastState);
  setStatus('Character sent home.');
});

for (const btn of document.querySelectorAll('[data-cmd]')) {
  if (btn.id === 'byeSelected') continue;
  btn.addEventListener('click', async () => {
    const cmd = parseInt(btn.getAttribute('data-cmd'), 10);
    const who = (cmd === 121 || cmd === 118) ? -1 : selectedWho; // revive/clean are global-ish
    if (who == null && cmd !== 121 && cmd !== 118) return setStatus('Select a character first.', true);
    setStatus('Running action...');
    const r = await send('cmd', { who: who ?? -1, cmd });
    if (!r.ok) { setStatus(r.error || 'Action failed.', true); return; }
    lastState = r.state || lastState;
    renderCharacters(lastState);
    setStatus('Done.');
  });
}

// Try to load state if engine already on page
(async () => {
  try {
    const tab = await getActiveTab();
    if (!tab || !tab.id || /^(chrome|edge|about|chrome-extension|moz-extension):/i.test(tab.url || '')) {
      setStatus('Open a normal web page, then click Activate.');
      return;
    }
    await ensureContentScript(tab.id);
    const r = await send('getState');
    if (r.ok && r.state) { lastState = r.state; if ((lastState.friends||[]).find(f=>f.out)) { const o=(lastState.friends||[]).find(f=>f.out); selectedWho=o.who; document.getElementById('targetName').textContent=o.name; } renderCharacters(lastState); setStatus('Connected. Characters marked green are on the page.'); }
    else { setStatus('Ready. Click "Activate on this page" to load Clockwise.'); document.getElementById('chars').textContent = 'Not active yet.'; }
  } catch (e) {
    setStatus('Ready. Click "Activate on this page" to load Clockwise.');
    document.getElementById('chars').textContent = 'Not active yet.';
  }
})();

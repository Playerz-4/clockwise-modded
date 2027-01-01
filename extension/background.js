const state = { pending: new Map() };
function uid() { return Math.random().toString(36).slice(2) + Date.now().toString(36); }

function sendToTab(tabId, msg) {
  return chrome.tabs.sendMessage(tabId, msg);
}

async function ensureInjected(tabId) {
  try {
    await chrome.scripting.executeScript({ target: { tabId }, files: ['content.js'] });
  } catch (e) {
    // may already be injected or page disallows; ignore
  }
}

chrome.runtime.onMessage.addListener((msg, sender, sendResponse) => {
  // reserved for future use
});

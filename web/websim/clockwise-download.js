// The Download tab: picks the newest build for this computer or phone, and lists the others.
// The links are GitHub's "latest release" ones, so they are always the newest.
(() => {
  const BASE = 'https://github.com/gigachadtrey/clockwise-modded/releases/latest';
  const FILE = f => BASE + '/download/' + f;
  const ALL = {
    windows: ['Windows', 'Clockwise-windows-x64.zip', 'Unzip it and run Clockwise.exe'],
    mac: ['Mac', 'Clockwise-macos-universal-intel-arm.dmg', 'Drag it into Applications, then right-click it and choose Open'],
    linux: ['Linux', 'Clockwise-linux-x64-debian-arch.AppImage', 'chmod +x it, then run it'],
    android: ['Android and DeX', 'Clockwise-android.apk', 'Allow installing from your browser, then open it'],
    winarm: ['Windows on ARM', 'Clockwise-windows-arm64.zip', 'Unzip it and run Clockwise.exe'],
    msi: ['Windows installer (x64)', 'Clockwise-windows-installer-x64.zip', 'Unzip it and run the installer'],
    msiarm: ['Windows installer (ARM)', 'Clockwise-windows-installer-arm64.zip', 'Unzip it and run the installer'],
    haiku: ['Haiku', 'Clockwise-Haiku.zip', 'Unzip it and run it'],
    wp: ['Windows Phone', 'Clockwise-windows-phone-arm.appx', 'Needs sideloading'],
  };
  function detect() {
    const ua = navigator.userAgent || '';
    if (/Windows Phone/i.test(ua)) return 'wp';
    if (/Android/i.test(ua)) return 'android';
    if (/iPhone|iPad|iPod/i.test(ua) || (/Macintosh/.test(ua) && navigator.maxTouchPoints > 1)) return 'ios';
    if (/Windows/i.test(ua)) return /ARM64|aarch64/i.test(ua) ? 'winarm' : 'windows';
    if (/Macintosh|Mac OS X/i.test(ua)) return 'mac';
    if (/Haiku/i.test(ua)) return 'haiku';
    if (/Linux|X11/i.test(ua) && !/CrOS/.test(ua)) return 'linux';
    return '';
  }
  const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text) e.textContent = text; return e; };
  const link = (href, cls, text) => { const a = el('a', cls, text); a.href = href; a.target = '_blank'; a.rel = 'noopener'; return a; };

  const css = el('style');
  css.textContent = `
  #cw-dl-tab{position:fixed;top:0;left:50%;transform:translateX(-50%);z-index:100000;font:600 14px system-ui,sans-serif;color:#fcfcfc;background:#31363b;
    border:1px solid #4d5157;border-top:0;border-radius:0 0 10px 10px;padding:7px 20px 8px;cursor:pointer}
  #cw-dl-tab b{position:absolute;right:-8px;bottom:-8px;min-width:19px;height:19px;border-radius:10px;background:#e5383b;color:#fff;font:700 12px/19px system-ui,sans-serif}
  #cw-dl{position:fixed;top:44px;left:50%;transform:translateX(-50%);z-index:100000;width:min(360px,calc(100vw - 24px));max-height:calc(100vh - 110px);overflow:auto;
    box-sizing:border-box;padding:16px;background:#202326;color:#fcfcfc;border:1px solid #4d5157;border-radius:10px;box-shadow:0 10px 30px #0009;font:14px/1.4 system-ui,sans-serif}
  #cw-dl[hidden]{display:none}
  #cw-dl h2{margin:0 0 10px;font-size:17px}
  #cw-dl h3{margin:16px 0 6px;font-size:13px;color:#a1a9b1}
  #cw-dl p{margin:6px 0 0;color:#a1a9b1;font-size:13px}
  #cw-dl a{color:#5aa9ff;text-decoration:none}
  #cw-dl a.main{display:block;text-align:center;background:#3daee9;color:#08131a;font-weight:700;border-radius:8px;padding:11px}
  #cw-dl ul{margin:0;padding:0;list-style:none}
  #cw-dl li{padding:4px 0}`;
  document.head.append(css);

  const mine = detect(), tab = el('button', '', 'Download'), box = el('div'), badge = el('b', '', '1');
  tab.id = 'cw-dl-tab'; tab.type = 'button'; tab.setAttribute('aria-expanded', 'false'); box.id = 'cw-dl'; box.hidden = true;
  const title = el('h2', '', 'Get Clockwise');
  box.append(title);
  if (ALL[mine]) {
    const [name, file, how] = ALL[mine];
    box.append(link(FILE(file), 'main', 'Download for ' + name), el('p', '', how));
  } else box.append(el('p', '', mine === 'ios' ? 'There is no app for iPhone or iPad. The pets on this page are the web version.' : 'Pick your system below.'));
  box.append(el('h3', '', ALL[mine] ? 'Other systems' : 'All downloads'));
  const list = el('ul');
  for (const k in ALL) if (k !== mine) { const li = el('li'); li.append(link(FILE(ALL[k][1]), '', ALL[k][0])); list.append(li); }
  box.append(list, el('p'));
  box.lastChild.append(link(BASE, '', 'Release notes and all files'));

  // the red 1: there until this version has been looked at
  let newest = '';
  const seen = () => { try { return localStorage.getItem('cw-dl-seen'); } catch { return null; } };
  const show = () => { if (seen() !== (newest || 'any') && box.hidden) tab.append(badge); else badge.remove(); };
  const read = () => { try { localStorage.setItem('cw-dl-seen', newest || 'any'); } catch { /* private window */ } badge.remove(); };
  tab.addEventListener('click', e => { e.stopPropagation(); box.hidden = !box.hidden; tab.setAttribute('aria-expanded', String(!box.hidden)); if (!box.hidden) read(); });
  box.addEventListener('click', e => e.stopPropagation());
  document.addEventListener('click', () => { box.hidden = true; tab.setAttribute('aria-expanded', 'false'); });
  document.body.append(tab, box);
  if (seen()) newest = seen(); else show();
  fetch('https://api.github.com/repos/gigachadtrey/clockwise-modded/releases/latest').then(r => r.ok ? r.json() : null).then(r => {
    if (!r || !r.tag_name) return;
    newest = r.tag_name; title.textContent = 'Get Clockwise ' + r.tag_name.replace(/^v/, ''); show();
  }).catch(() => { /* offline or blocked: the links still work */ });
})();

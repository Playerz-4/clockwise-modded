"""CI only (a Windows runner): lets the real Clockwise.exe out, gives it a stand-in AI, and has a pet fill in and press a button in another
program. Fails unless the press and the text arrive. python tests/try_windows.py Clockwise.exe  -> shots-windows/*.png"""
import os, re, shutil, subprocess, sys, tempfile, time, urllib.request

here = os.path.dirname(os.path.abspath(__file__))
shots = os.path.abspath("shots-windows"); os.makedirs(shots, exist_ok=True)
work = tempfile.mkdtemp()
exe = shutil.copy(sys.argv[1], os.path.join(work, "Clockwise.exe"))      # alone, so the settings open in the browser and we can see their address
result, conf = os.path.join(work, "pressed.txt"), os.path.join(os.environ["APPDATA"], "ClockwiseFamily")
os.makedirs(conf, exist_ok=True)
ini = os.path.join(conf, "settings.ini")
SW = (1 | 2 | 4 | 8 | 16 | 64 | 128 | 256 | 1024) | 2048
with open(ini, "w") as f:
    f.write("[AI]\nurl=http://127.0.0.1:8123/v1\nkey=test-key-1234\nswitches=%d\n[General]\nstudio_open=1\n" % SW)
FORM = r'''
Add-Type -AssemblyName System.Windows.Forms
$f = New-Object Windows.Forms.Form; $f.Text = 'Guest book'; $f.Size = '520,330'; $f.StartPosition = 'Manual'; $f.Location = '240,120'
$t = New-Object Windows.Forms.TextBox; $t.AccessibleName = 'Your name'; $t.Location = '30,40'; $t.Width = 300
$p = New-Object Windows.Forms.TextBox; $p.AccessibleName = 'Secret'; $p.Text = 'hunter2'; $p.UseSystemPasswordChar = $true; $p.Location = '30,90'; $p.Width = 300
$b = New-Object Windows.Forms.Button; $b.Text = 'Sign'; $b.Location = '30,150'; $b.Size = '140,44'
$b.Add_Click({ [IO.File]::WriteAllText('RESULT', $t.Text); $b.Text = 'Signed!' })
$f.Controls.AddRange(@($t, $p, $b)); [void]$f.ShowDialog()
'''.replace("RESULT", result)
form = os.path.join(work, "form.ps1"); open(form, "w").write(FORM)

def ps(cmd):
    return subprocess.run(["powershell", "-NoProfile", "-Command", cmd], capture_output=True, text=True, timeout=60).stdout

def shot(name):
    ps("Add-Type -AssemblyName System.Windows.Forms,System.Drawing; $b=[Windows.Forms.SystemInformation]::VirtualScreen; $i=New-Object Drawing.Bitmap $b.Width,$b.Height;"
       "$g=[Drawing.Graphics]::FromImage($i); $g.CopyFromScreen($b.Location,[Drawing.Point]::Empty,$b.Size); $i.Save('%s')" % os.path.join(shots, name + ".png"))

log = open(os.path.join(work, "ai.txt"), "w+", encoding="utf-8", errors="replace")
started = [subprocess.Popen([sys.executable, "-X", "utf8", os.path.join(here, "fake_ai.py"), "8123", "Sign", "Trey", "Your name"], stdout=log, stderr=log, env={**os.environ, "EYES": os.path.join(shots, "0-seen-by-the-pet.jpg")})]
ok = False
try:
    pet = subprocess.Popen([exe], cwd=work); started.append(pet)
    url = None
    for _ in range(40):
        time.sleep(1)
        m = re.search(r"http://127\.0\.0\.1:\d+/\?t=\w+", ps("(Get-CimInstance Win32_Process | Where-Object { $_.CommandLine -like '*/?t=*' }).CommandLine"))
        if m:
            url = m[0]; break
    assert url, "the settings did not open"
    def ask(req):
        base, t = url.split("/?t=")
        return urllib.request.urlopen(urllib.request.Request(base + "/call?t=" + t, req.encode()), timeout=10).read().decode()
    time.sleep(4); shot("1-settings")
    import json
    s = json.loads(ask("state"))
    assert s["ai"]["key"] == "1234", s["ai"]                                # only its end is ever shown
    assert json.loads(ask("tut 9"))["title"] and s["up"]
    subprocess.run(["taskkill", "/IM", "msedge.exe", "/F"], capture_output=True)
    started.append(subprocess.Popen(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", form], creationflags=0x08000000))
    time.sleep(8); shot("2-form")
    print(ask("aisay 0\nplease sign the guest book for me")[:200])
    for i in range(60):
        time.sleep(0.5)
        a = json.loads(ask("state"))["ai"]
        if a["phase"] == 3:
            shot("3-asks"); ask("aiyes"); break
    for i in range(80):
        time.sleep(0.5)
        if i % 4 == 0 and i < 32: shot("4-doing-%02d" % i)
        if os.path.exists(result): break
    time.sleep(1); shot("5-after")
    print("state", json.loads(ask("state"))["ai"])
    ok = os.path.exists(result) and open(result).read() == "Trey" and pet.poll() is None
    print("pressed:", open(result).read() if os.path.exists(result) else None, "alive:", pet.poll() is None)
    # a mod that fails: a notification with a button, which opens its log
    import ctypes
    u = ctypes.WinDLL("user32"); u.FindWindowW.restype = u.GetDlgItem.restype = ctypes.c_void_p; u.GetDlgItem.argtypes = [ctypes.c_void_p, ctypes.c_int]; u.PostMessageW.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_void_p, ctypes.c_void_p]
    os.makedirs(os.path.join(conf, "mods"), exist_ok=True); bad = os.path.join(conf, "mods", "hats.lua")
    with open(bad, "w") as f: f.write("cw.mod{name='Bad hats'}\nlocal function wobble() error('no hat here') end\ncw.after(1, function() wobble() end)\n")
    note = None
    for i in range(30):
        time.sleep(0.4); note = u.FindWindowW("ClockwiseNote", None)
        if note: break
    time.sleep(1); shot("6-mod-note"); print("mod notification:", bool(note))
    if note: u.PostMessageW(u.GetDlgItem(note, 1), 0x00F5, None, None); time.sleep(7); shot("6-mod-log")       # BM_CLICK on See more
    s = json.loads(ask("state")); print("mod log:", s["modlog"]); os.remove(bad)
    if not note or u.FindWindowW("ClockwiseNote", None) or not any(l["m"] == "hats" and l.get("fn") == "wobble()" for l in s["modlog"]): sys.exit("a failing mod is not told about")
    subprocess.run(["taskkill", "/IM", "msedge.exe", "/F"], capture_output=True)
    # and a house in Paint, if this Windows has it: the picture has to be on the canvas afterwards
    paint = shutil.which("mspaint")
    print("Paint:", paint)
    if ok and paint:
        started[-1].kill(); time.sleep(1)                    # the form stands in front of everything
        subprocess.Popen([paint]); time.sleep(9); shot("6-paint")
        # Elite Octagon draws it: no arms, so they stand on the pen most of the time. Nobody may be found there, or Paint gets nothing
        ask("cmd 232 0"); time.sleep(3)
        u.WindowFromPoint.restype = ctypes.c_void_p; u.WindowFromPoint.argtypes = [ctypes.c_longlong]; u.GetClassNameW.argtypes = [ctypes.c_void_p, ctypes.c_wchar_p, ctypes.c_int]
        import threading
        looked = [0, 0]; stop = threading.Event()
        def watch():
            while not stop.is_set():
                time.sleep(0.005); at = (ctypes.c_long * 2)(); name = ctypes.create_unicode_buffer(80)
                if not u.GetAsyncKeyState(1) & 0x8000: continue
                u.GetCursorPos(at); u.GetClassNameW(u.WindowFromPoint((at[1] & 0xffffffff) << 32 | (at[0] & 0xffffffff)), name, 80)
                if not u.GetAsyncKeyState(1) & 0x8000: continue
                looked[0] += 1; looked[1] += name.value.startswith("ClockwiseFamily")
        threading.Thread(target=watch, daemon=True).start()
        ask("aisay 32\ndraw a house")
        begun = None
        for i in range(100):
            time.sleep(0.4); phase = json.loads(ask("state"))["ai"]["phase"]
            if phase == 3 and begun is None: ask("aiyes"); begun = i
            if begun is not None and i in (begun + 5, begun + 9): shot("7-drawing-%d" % (i - begun))
            if begun is not None and i > begun + 3 and phase == 0: break
        print("drawing, approved:", begun is not None, "note:", json.loads(ask("state"))["ai"]["note"])
        shot("8-drawn"); pet.kill(); time.sleep(2); shot("9-picture")       # without the pet: what is dark now and was white before is ink
        ink = ps("Add-Type -AssemblyName System.Drawing; $a=[Drawing.Bitmap]::FromFile('%s'); $b=[Drawing.Bitmap]::FromFile('%s'); $n=0;"
                 "for($y=0;$y -lt $a.Height;$y+=2){for($x=0;$x -lt $a.Width;$x+=2){if($a.GetPixel($x,$y).GetBrightness() -gt 0.95 -and $b.GetPixel($x,$y).GetBrightness() -lt 0.2){$n++}}}; $n" % tuple(os.path.join(shots, n + ".png") for n in ("6-paint", "9-picture")))
        stop.set(); print("ink:", ink.strip(), "looked under the pen %d times, a pet was there %d times" % tuple(looked))
        ok = int(ink.strip() or 0) > 300 and begun is not None and looked[0] > 5 and not looked[1]
        subprocess.run(["taskkill", "/IM", "mspaint.exe", "/F"], capture_output=True)
finally:
    log.flush(); log.seek(0); seen = log.read(); print(seen[-3500:])
    for p in reversed(started): p.kill()
if "PICTURE" not in seen: sys.exit("the pet got no picture of the screen")
if "hunter2" in seen or "Secret" in seen: sys.exit("a password box was read")
sys.exit(0 if ok else "it did not work")

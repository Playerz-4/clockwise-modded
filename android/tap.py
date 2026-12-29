"""CI helper: tap the button with this label on the emulator; says what is on screen if it is not there."""
import re, subprocess, sys, time
awake = "--awake" in sys.argv               # looking switches our accessibility service off for a moment: wait until it is back, then tap
switch = "--switch" in sys.argv             # not the words next to a switch: the switch
once = "--once" in sys.argv                 # look one time only; "Talk to*" = starts with
enter = "--enter" in sys.argv               # press Enter instead of tapping it
want, seen = sys.argv[-1].lower(), []

def sh(cmd, timeout=25):
    """Run adb; never let a wedged uiautomator dump block CI forever (animating pets = never idle)."""
    try:
        return subprocess.run(cmd, shell=True, capture_output=True, text=True, timeout=timeout).stdout
    except subprocess.TimeoutExpired:
        return ""

deadline = time.time() + 240
for attempt in range(1 if once else 8):
    if time.time() > deadline:
        break
    sh("adb shell rm -f /sdcard/u.xml")
    sh("adb shell uiautomator dump /sdcard/u.xml")
    xml = sh("adb shell cat /sdcard/u.xml")
    seen = []
    for node in re.findall(r'<node (?:[^>"]|"[^"]*")*>', xml):
        label = re.search(r' text="([^"]+)"', node) or re.search(r' content-desc="([^"]+)"', node)
        box = re.search(r'bounds="\[(-?\d+),(-?\d+)\]\[(-?\d+),(-?\d+)\]"', node)
        if switch and 'checkable="true"' not in node:
            continue
        if not label or not box:         # some views come without a label or a place: they are not the button
            continue
        text, a = label.group(1), list(map(int, box.groups()))
        if text:
            seen.append(text)
        text = text.lower().rstrip(" \u25b8")
        if text == want or (want[-1] == "*" and text.startswith(want[:-1])) or (want[0] == "*" and text.endswith(want[1:])):
            for i in range(30 if awake else 0):
                time.sleep(1)
                layers = re.findall(r"layer=(\w+)", sh("adb logcat -d -s Clockwise"))
                if layers and layers[-1] == "accessibility":
                    break
                if i == 10:                  # Android forgot to start it again: switch it off and on
                    sh("adb shell settings delete secure enabled_accessibility_services")
                    time.sleep(1)
                    sh("adb shell settings put secure enabled_accessibility_services mod.clockwise/mod.clockwise.SmoothService")
            sh("adb shell input keyevent 66" if enter else "adb shell input tap %d %d" % ((a[0] + a[2]) // 2, (a[1] + a[3]) // 2))
            sys.exit(0)
    for t in seen:                       # a slow emulator likes to claim something "isn't responding"
        if t.lower() == "wait":
            try:
                subprocess.run([sys.executable, __file__, "Wait"], timeout=90)
            except subprocess.TimeoutExpired:
                pass
    if not once:
        time.sleep(4)
print("no button '%s'; on screen: %s" % (want, seen))
sys.exit(1)

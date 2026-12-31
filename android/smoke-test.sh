#!/bin/sh
# CI only: install the APK on a throwaway emulator and use it like a person would: the permissions page, the pets, the menu, and a pet
# pressing something in another app (with a stand-in AI, tests/fake_ai.py). Pictures go to shots/. Fails if the app died or a step did not work.
set -e
trap 'rc=$?; [ $rc = 0 ] || { echo "---- why"; adb exec-out screencap -p > shots/failed.png || true; cat ai.txt || true; adb logcat -d | grep -A30 -E "FATAL EXCEPTION|Fatal signal|>>> mod.clockwise" | head -60; adb logcat -d | grep -E "mod.clockwise|AndroidRuntime|Clockwise|DEBUG   |ActivityTaskManager|chromium" | tail -60; }; exit $rc' EXIT
mkdir -p shots
SDK=$ANDROID_HOME; IMG="system-images;android-34;google_apis;x86_64"
yes | "$SDK/cmdline-tools/latest/bin/sdkmanager" "$IMG" emulator platform-tools >/dev/null
export ANDROID_AVD_HOME="$HOME/avd"; mkdir -p "$ANDROID_AVD_HOME"
echo no | "$SDK/cmdline-tools/latest/bin/avdmanager" create avd -n t -k "$IMG" -d pixel_6 --force
export PATH="$SDK/platform-tools:$PATH"
"$SDK/emulator/emulator" -avd t -no-window -no-audio -no-boot-anim -gpu swiftshader_indirect -no-snapshot >emu.log 2>&1 &
timeout 300 adb wait-for-device || { cat emu.log; exit 1; }
timeout 600 sh -c 'until [ "$(adb shell getprop sys.boot_completed | tr -d "\r")" = 1 ]; do sleep 3; done' || { cat emu.log; exit 1; }
sleep 20
shot() { adb exec-out screencap -p > "shots/$1.png"; }
log() { adb logcat -d -s Clockwise; }
asks() { log | grep -c "asks first" || true; }
yes_() {       # "Do it", where the app says it is: looking for it with uiautomator would switch our accessibility service off
    at=$(log | grep -o "yes=[0-9]*,[0-9]*" | tail -1 | cut -c5- | tr , ' '); [ -n "$at" ] || { echo "no question to answer"; exit 1; }
    echo "Do it at $at"; adb shell input tap $at
}
app() { adb shell am start -W -n mod.clockwise/.MainActivity; }
adb root; sleep 3; adb wait-for-device
adb install Clockwise-android.apk
adb logcat -c
# without the permission: the Permissions page, and no pets
app; sleep 10; shot 1-permissions
adb shell pidof mod.clockwise >/dev/null || { echo "the app died without the permission"; exit 1; }
! log | grep -q "started " || { echo "started without the permission"; exit 1; }
adb shell am force-stop mod.clockwise
# with it: opening the app brings them out. The AI is a stand-in on this computer
adb shell appops set mod.clockwise SYSTEM_ALERT_WINDOW allow
adb shell pm grant mod.clockwise android.permission.POST_NOTIFICATIONS
THEN="mangoes are great" EYES=shots/4-seen-by-the-pet.jpg python3 tests/fake_ai.py 8123 "Phone|Messages|Chrome|Gmail|Photos|YouTube" > ai.txt 2>&1 &
adb reverse tcp:8123 tcp:8123
adb shell settings put secure show_ime_with_hard_keyboard 1
U=$(adb shell stat -c %u:%g /data/data/mod.clockwise | tr -d '\r')
printf 'AI.url=http://127.0.0.1:8123/v1\nAI.key=test-key-1234\nAI.switches=3551\n' > settings.txt      # everything a pet needs to press buttons, and to ask first
adb shell mkdir -p /data/data/mod.clockwise/files
adb push settings.txt /data/data/mod.clockwise/files/settings.txt >/dev/null
adb shell chown -R "$U" /data/data/mod.clockwise/files
adb shell restorecon -R /data/data/mod.clockwise/files
app; sleep 25; shot 2-friends
log | grep "started " || { echo "the pets did not start"; exit 1; }
log | grep -q "studio state" && echo "the page got an answer" || { echo "the page got no answer"; exit 1; }
adb shell dumpsys window windows | grep -A14 "Window #.*mod.clockwise" | grep -E "Window #|mAttrs|Requested" | head -20
# the accessibility service: the layer must become a solid one while they are out
# a fresh install in a slow emulator sometimes loses the setting again (nothing enabled, nothing crashed): then once more
lost() { d=$(adb shell dumpsys accessibility); echo "$d" | grep -q "Enabled services:{}" && echo "$d" | grep -q "Crashed services:{}"; }
switch_on() { adb shell settings put secure enabled_accessibility_services mod.clockwise/mod.clockwise.SmoothService; adb shell settings put secure accessibility_enabled 1; }
switch_on
for i in $(seq 20); do sleep 3; log | grep -q "layer=accessibility" && break; [ $((i % 5)) != 0 ] || ! lost || { echo "the setting was lost"; switch_on; }; done      # (this emulator can be very slow)
sleep 3
adb shell dumpsys accessibility | grep -iE "Bound services|Enabled services|Binding services|Crashed" || true
log | grep "layer="; log | grep -q "layer=accessibility" || { echo "no solid layer"; exit 1; }
# on the home screen (Android's Settings app hides everyone's overlays): press and hold a pet, Talk to, and have him open an app
adb shell input keyevent HOME; sleep 6; shot 3-home
# (he walks about and this emulator is slow: his place is read and touched on the device in one go)
cat > hold.sh <<'H'
seen() { logcat -d -s Clockwise | grep -c "touched "; }
n=$(seen)
for i in 1 2 3 4 5 6 7 8; do
    input keyevent HOME; sleep 1
    set -- $(logcat -d -s Clockwise | grep -o "at=[0-9-]*,[0-9-]*" | tail -1 | cut -c4- | tr , " ")
    input swipe $1 $2 $1 $2 1200
    [ "$(seen)" -gt "$n" ] && { echo "held him at $1 $2"; exit 0; }
    echo "missed him at $1 $2"
done
H
adb push hold.sh /data/local/tmp/hold.sh >/dev/null
menu=
for i in 1 2 3 4; do
    adb shell sh /data/local/tmp/hold.sh; sleep 1
    # a submenu, its heading (not a button), back, and then Talk to
    if python3 android/tap.py --once "Accessories"; then
        sleep 2; shot 3-submenu; python3 android/tap.py "Head"; sleep 1
        python3 android/tap.py "*back" || { echo "the submenu closed or has no way back"; exit 1; }
        sleep 2; shot 3-menu; python3 android/tap.py "Talk to*" && menu=1; break
    fi
    shot 3-no-menu-$i
    adb shell input keyevent BACK
done
log | grep -q "touched " || { echo "no touch reached a pet"; exit 1; }
[ -n "$menu" ] || { shot failed-menu; echo "the menu did not open"; exit 1; }
sleep 3; for w in open%s the%s phone; do adb shell input text "$w"; sleep 1; done;        # in one go a slow emulator loses the end of it
 shot 3-talk
python3 android/tap.py --awake --enter "open the phone"   # what was typed is in the box above the pet; Enter sends it
sleep 12; shot 4-asks; yes_
done=
for i in 1 2 3 4 5 6 7 8 9 10 11 12; do shot 5-doing-$i; sleep 1; if log | grep -q "pressed "; then done=1; break; fi; done
sleep 3; shot 6-after; cat ai.txt | tail -60
grep PICTURE ai.txt || { echo "the pet got no picture of the screen"; exit 1; }
log | grep "pressed " || { echo "nothing was pressed"; exit 1; }
adb shell dumpsys activity activities | grep -E "topResumedActivity|mResumedActivity"
adb shell dumpsys activity activities | grep -E "topResumedActivity" | grep -qviE "launcher|mod.clockwise" || { echo "no app opened"; exit 1; }
before=$(asks)
# and he goes on: a form with text boxes comes up, and he types there on the keyboard on the screen, jumping from key to key
adb shell am start -W -a android.intent.action.INSERT -t vnd.android.cursor.dir/contact || true
planned() {       # tap.py makes the pet blind for a moment, so not before the question is on the screen
    for q in $(seq 60); do grep -q "ANSWER.*$1" ai.txt && [ "$(asks)" -gt "$before" ] && { sleep 2; return 0; }; sleep 2; done
    echo "no question for the plan: $1"; shot failed-plan; tail -40 ai.txt; exit 1
}
planned '"typing"'
shot 6-asks; yes_
for i in 1 2; do for k in 1 2 3 4 5 6 7 8 9 10 11 12; do shot "6-typing-$i-$k"; done; log | grep -q "tapped a key" && break; done
sleep 4; shot 6-typed; tail -30 ai.txt | grep ANSWER || true
log | grep -E "keyboard |tapped a key" | tail -30
[ "$(log | grep -c 'tapped a key')" -gt 5 ] || { echo "he did not type on the keyboard"; exit 1; }
# a terminal has no text box: he types there like a keyboard does, and presses Enter
curl -fsSL -o termux.apk https://github.com/termux/termux-app/releases/download/v0.118.3/termux-app_v0.118.3+github-debug_x86_64.apk
adb install termux.apk; adb shell am start -W -n com.termux/.app.TermuxActivity || true; sleep 25; shot 6-termux
# (its own first start fails now and then, and it offers to try again)
for i in 1 2 3; do python3 android/tap.py --once "TRY AGAIN" || break; echo "the terminal sets itself up again"; sleep 25; shot 6-termux; done
adb shell input keyevent HOME; sleep 2
adb shell ls /data/data/com.termux/files/home || true
menu=
for i in 1 2 3 4; do adb shell sh /data/local/tmp/hold.sh; sleep 1; python3 android/tap.py --once "Talk to*" && { menu=1; break; }; adb shell input keyevent BACK; done
[ -n "$menu" ] || { echo "the menu did not open for the terminal"; exit 1; }
sleep 3; for w in run%s it; do adb shell input text "$w"; sleep 1; done
python3 android/tap.py --awake --enter "run it"; sleep 1
before=$(asks)
adb shell am start -W -n com.termux/.app.TermuxActivity || true
planned '"running it"'; shot 6-terminal-plan
ran=; yes_
for i in 1 2 3 4 5; do
    for k in 1 2 3 4 5 6 7 8; do shot "6-terminal-$i-$k"; done
    adb shell ls /data/data/com.termux/files/home | grep cw_ok && { ran=1; break; }
done
grep -E "typing area|ANSWER" ai.txt | tail -12; log | grep "keyboard " | tail -2
[ -n "$ran" ] || { echo "he could not type in the terminal"; exit 1; }
# only talking: the app stays open while he answers
adb shell input keyevent HOME; sleep 2; menu=
for i in 1 2 3 4; do adb shell sh /data/local/tmp/hold.sh; sleep 1; python3 android/tap.py --once "Talk to*" && { menu=1; break; }; adb shell input keyevent BACK; done
[ -n "$menu" ] || { echo "the menu did not open for talking"; exit 1; }
sleep 3; for w in how%s are%s you; do adb shell input text "$w"; sleep 1; done
python3 android/tap.py --awake --enter "how are you"; adb shell am start -W -n mod.clockwise/.MainActivity >/dev/null
for i in $(seq 30); do sleep 2; grep -q "fine thanks" ai.txt && break; done; sleep 4; shot 6-talked-in-app
grep -q "fine thanks" ai.txt || { echo "he did not answer"; exit 1; }
adb shell dumpsys activity activities | grep -E "topResumedActivity" | grep -q "mod.clockwise" || { echo "talking to him closed the app"; exit 1; }
# drawing: a closed shape starts and ends right under him. His own finger must not take hold of him
adb shell input keyevent HOME; sleep 2; menu=
for i in 1 2 3 4; do adb shell sh /data/local/tmp/hold.sh; sleep 1; python3 android/tap.py --once "Talk to*" && { menu=1; break; }; adb shell input keyevent BACK; done
[ -n "$menu" ] || { echo "the menu did not open for the drawing"; exit 1; }
sleep 3; for w in draw%s a%s house; do adb shell input text "$w"; sleep 1; done
python3 android/tap.py --awake --enter "draw a house"; sleep 1
before=$(asks)
adb shell am start -W -n com.termux/.app.TermuxActivity || true
planned '"a house"'; yes_; sleep 1
lines=$(log | grep -c "drew a line" || true); grabbed=$(log | grep -c "touched " || true); own=$(log | grep -c "his own finger" || true)      # (none is fine)
for i in $(seq 30); do sleep 2; [ "$i" -gt 6 ] || shot "6-drawing-$i"; [ "$(log | grep -c 'drew a line')" -ge $((lines + 4)) ] && break; done; sleep 3
log | grep -E "drew a line|his own finger|touched " | tail || true
[ "$(log | grep -c 'drew a line')" -ge $((lines + 4)) ] || { echo "he did not draw all of it"; exit 1; }
[ "$(log | grep -c 'touched ')" = "$grabbed" ] && [ "$(log | grep -c 'his own finger')" = "$own" ] || { echo "he got hold of himself while drawing"; exit 1; }
# gravity follows the device: on its left side, then upright again
app; sleep 3; python3 android/tap.py "General"; sleep 1; python3 android/tap.py --switch "Gravity follows this device"; sleep 1; shot 7-tilt-switch
adb shell input keyevent HOME; sleep 2
adb emu sensor set acceleration 6.5:7.3:0; sleep 2; shot 7-tilt-slide
adb emu sensor set acceleration 9.8:0:0; sleep 1; shot 7-tilt-turned; sleep 6; shot 7-tilt-standing
adb emu sensor set acceleration 0:9.8:0; sleep 5; shot 7-tilt-back
log | grep "floor side" || { echo "tilting did nothing"; exit 1; }
# a mod that fails: a notification with a button, which opens its log
printf "cw.mod{name='Bad hats'}\nlocal function wobble() error('no hat here') end\ncw.after(1, function() wobble() end)\n" > hats.lua
adb shell mkdir -p /data/data/mod.clockwise/files/mods; adb push hats.lua /data/data/mod.clockwise/files/mods/hats.lua >/dev/null
adb shell chown -R "$U" /data/data/mod.clockwise/files; adb shell restorecon -R /data/data/mod.clockwise/files
for i in $(seq 20); do sleep 1; adb shell dumpsys notification --noredact > notes.txt; grep -q "wobble() failed" notes.txt && break; done
grep -E "wobble|See more|Bad hats" notes.txt | head -5
grep -q "wobble() failed" notes.txt && grep -q "See more" notes.txt || { echo "no notification about the mod"; exit 1; }
adb shell am start -W -n mod.clockwise/.MainActivity --es mod hats; sleep 6; shot 7-mod-log         # (what the button does)
log | grep "studio modsee" || { echo "the log of the mod did not open"; exit 1; }
adb shell rm /data/data/mod.clockwise/files/mods/hats.lua
# an update from inside the app: it downloads, Android asks, and with the new version they are back. (The same build once more stands in for a newer one)
adb shell input keyevent HOME; sleep 2
mkdir -p serve; cp Clockwise-android.apk serve/; python3 -m http.server 8124 -d serve >/dev/null 2>&1 &
adb reverse tcp:8124 tcp:8124; adb shell appops set mod.clockwise REQUEST_INSTALL_PACKAGES allow
old=$(adb shell pidof mod.clockwise | tr -d '\r'); starts=$(log | grep -c "started ")
adb shell am broadcast -n mod.clockwise/.Updater -a get --es url http://127.0.0.1:8124/Clockwise-android.apk
for i in $(seq 40); do sleep 2; log | grep -q "install answer -1" && break; done
# no at first: nothing changes, and the second time nothing is downloaded again
sleep 4; shot 8-update-asks; python3 android/tap.py "Cancel"
for i in $(seq 15); do sleep 2; log | grep -q "install answer 3" && break; done; f=$(log | grep -c "alive frames"); sleep 6; shot 8-said-no
[ "$(adb shell pidof mod.clockwise | tr -d '\r')" = "$old" ] && [ "$(log | grep -c 'alive frames')" -gt "$f" ] || { echo "saying no to the update broke the app"; exit 1; }
asked=$(log | grep -c "install answer -1"); adb shell am broadcast -n mod.clockwise/.Updater -a get --es url http://127.0.0.1:8124/Clockwise-android.apk
for i in $(seq 40); do sleep 2; [ "$(log | grep -c 'install answer -1')" -gt "$asked" ] && break; done; log | grep "update is here already" || { echo "it was downloaded again"; exit 1; }
sleep 4; python3 android/tap.py "Update" || python3 android/tap.py "Install"
for i in $(seq 40); do sleep 2; log | grep -q "updated, they were out: true" && [ "$(log | grep -c 'started ')" -gt "$starts" ] && break; done
sleep 8; shot 8-updated; log | grep -E "update|install"; new=$(adb shell pidof mod.clockwise | tr -d '\r')
[ -n "$new" ] && [ "$new" != "$old" ] && [ "$(log | grep -c 'started ')" -gt "$starts" ] || { echo "the update did not work ($old, $new)"; exit 1; }
# Android ends the app when "install unknown apps" is switched: they come back by themselves
old=$(adb shell pidof mod.clockwise | tr -d '\r'); adb shell appops set mod.clockwise REQUEST_INSTALL_PACKAGES deny; sleep 2; adb shell appops set mod.clockwise REQUEST_INSTALL_PACKAGES allow
for i in $(seq 40); do sleep 2; new=$(adb shell pidof mod.clockwise | tr -d '\r'); [ -n "$new" ] && [ "$new" != "$old" ] && log | grep -q "they come back" && break; done; sleep 6; shot 8-back-again; echo "$old, then $new"
[ -n "$new" ] && adb shell dumpsys activity services mod.clockwise | grep -q "PetService" || { echo "they did not come back"; exit 1; }
# how fast is it with everyone out?
app; sleep 4
python3 android/tap.py "Friends"; sleep 1          # (it was left on General)
python3 android/tap.py "Bring everyone"
adb shell input keyevent HOME
sleep 45; shot 7-everyone
echo "---- speed"; log | grep fps= | tail -8
adb shell pidof mod.clockwise || { echo "the app is not running"; exit 1; }
# only our own crashes: the uiautomator tool sometimes dies with a FATAL EXCEPTION of its own
! adb logcat -d | grep -E "AndroidRuntime: Process: mod\.clockwise|>>> mod\.clockwise|Fatal signal.*clockwise|ANR in mod\.clockwise"

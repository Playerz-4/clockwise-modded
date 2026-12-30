#!/bin/sh
# CI only: access-test.sh API new.apk [released.apk]. Does the accessibility service survive being switched on, "Send everyone home" and coming back?
# Android calls it malfunctioning as soon as its process ends. The released app goes first, to see the difference; only ours has to pass.
API=$1; NEW=$2; OLD=$3; mkdir -p shots
SDK=$ANDROID_HOME; IMG="system-images;android-$API;google_apis;x86_64"
yes | "$SDK/cmdline-tools/latest/bin/sdkmanager" "$IMG" emulator platform-tools >/dev/null
export ANDROID_AVD_HOME="$HOME/avd"; mkdir -p "$ANDROID_AVD_HOME"
echo no | "$SDK/cmdline-tools/latest/bin/avdmanager" create avd -n t -k "$IMG" -d pixel_6 --force
export PATH="$SDK/platform-tools:$PATH"
"$SDK/emulator/emulator" -avd t -no-window -no-audio -no-boot-anim -gpu swiftshader_indirect -no-snapshot >emu.log 2>&1 &
timeout 300 adb wait-for-device || { cat emu.log; exit 1; }
timeout 600 sh -c 'until [ "$(adb shell getprop sys.boot_completed | tr -d "\r")" = 1 ]; do sleep 3; done' || { cat emu.log; exit 1; }
sleep 15; adb root; sleep 3; adb wait-for-device
pid() { adb shell pidof mod.clockwise | tr -d '\r'; }
# a fresh install in a slow emulator sometimes loses the setting again (nothing enabled, nothing crashed): then once more
lost() { d=$(adb shell dumpsys accessibility); echo "$d" | grep -q "Enabled services:{}" && echo "$d" | grep -q "Crashed services:{}"; }
switch_on() { adb shell settings put secure enabled_accessibility_services mod.clockwise/mod.clockwise.SmoothService; adb shell settings put secure accessibility_enabled 1; }
log() { adb logcat -d -s Clockwise; }
bad() { echo "  WRONG: $1"; ok=0; }
try() {     # name, apk
    echo "== $1 on Android API $API"; ok=1
    adb uninstall mod.clockwise >/dev/null 2>&1; adb shell settings delete secure enabled_accessibility_services
    adb install "$2"; adb logcat -c
    adb shell appops set mod.clockwise SYSTEM_ALERT_WINDOW allow
    adb shell am start -W -n mod.clockwise/.MainActivity >/dev/null; sleep 12
    switch_on; a=$(pid); sleep 10; for i in 1 2 3; do ! lost || { echo "the setting was lost"; switch_on; sleep 10; }; done; b=$(pid)
    log | grep layer=; [ -n "$a" ] && [ "$a" = "$b" ] || bad "the app died when it was switched on ($a, $b)"
    log | grep -q "layer=accessibility" || bad "no solid layer"
    adb shell input keyevent HOME; sleep 2; adb exec-out screencap -p > "shots/$API-$1-out.png"
    adb shell am startservice -n mod.clockwise/.PetService -a stop >/dev/null; sleep 5; c=$(pid)
    adb exec-out screencap -p > "shots/$API-$1-home.png"
    [ -n "$b" ] && [ "$b" = "$c" ] || bad "the service died with the pets ($b, $c)"
    adb shell dumpsys accessibility | grep -iE "crashed|bound services" || true
    n=$(log | grep -c "layer=accessibility")
    adb shell am start -W -n mod.clockwise/.MainActivity >/dev/null; sleep 8
    adb shell input keyevent HOME; sleep 4; adb exec-out screencap -p > "shots/$API-$1-back.png"
    [ "$(log | grep -c 'started ')" -ge 2 ] && log | grep "alive frames" | tail -1 | grep "pets [1-9]" || bad "they did not come back"
    [ "$(log | grep -c 'layer=accessibility')" -gt "$n" ] || bad "not solid after coming back"
    adb logcat -d | grep -A12 "FATAL EXCEPTION" | head -30
    [ $ok = 1 ] && echo "  all fine"
}
[ -z "$OLD" ] || try released "$OLD"
try this "$NEW"
[ $ok = 1 ]

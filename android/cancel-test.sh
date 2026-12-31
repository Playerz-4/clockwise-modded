#!/bin/sh
# CI only: Android asks whether to update, and the answer is no. The app must go on as before.   sh android/cancel-test.sh API APK
API=$1; APK=$2; mkdir -p shots; SDK=$ANDROID_HOME; IMG="system-images;android-$API;google_apis;x86_64"; bad=0
yes | "$SDK/cmdline-tools/latest/bin/sdkmanager" "$IMG" emulator platform-tools >/dev/null
export ANDROID_AVD_HOME="$HOME/avd"; mkdir -p "$ANDROID_AVD_HOME"
echo no | "$SDK/cmdline-tools/latest/bin/avdmanager" create avd -n t -k "$IMG" -d pixel_6 --force
export PATH="$SDK/platform-tools:$PATH"
"$SDK/emulator/emulator" -avd t -no-window -no-audio -no-boot-anim -gpu swiftshader_indirect -no-snapshot >emu.log 2>&1 &
timeout 300 adb wait-for-device || { cat emu.log; exit 1; }
timeout 600 sh -c 'until [ "$(adb shell getprop sys.boot_completed | tr -d "\r")" = 1 ]; do sleep 3; done' || { cat emu.log; exit 1; }
sleep 20; adb root; sleep 3; adb wait-for-device
shot() { adb exec-out screencap -p > "shots/$API-$1.png"; }
log() { adb logcat -d -s Clockwise; }
adb install "$APK"; adb logcat -G 8M; adb logcat -c
adb shell appops set mod.clockwise SYSTEM_ALERT_WINDOW allow
adb shell pm grant mod.clockwise android.permission.POST_NOTIFICATIONS || true
mkdir -p serve; cp "$APK" serve/a.apk; python3 -m http.server 8124 -d serve >/dev/null 2>&1 &
adb reverse tcp:8124 tcp:8124
app() { adb shell am start -W -n mod.clockwise/.MainActivity >/dev/null; }
app; sleep 25
alive() {       # $1: when. The same process, still drawing, and the page still answers
    now=$(adb shell pidof mod.clockwise | tr -d '\r'); f=$(log | grep -c "alive frames"); sleep 5; g=$(log | grep -c "alive frames")
    n=$(log | grep -c "studio "); python3 android/tap.py "General"; sleep 1; python3 android/tap.py "Updates"; sleep 2; m=$(log | grep -c "studio ")
    shot "$1"; echo "$1: process $old -> $now, frames $f -> $g, page $n -> $m"; adb shell dumpsys activity activities | grep -E "topResumedActivity|mResumedActivity"
    [ "$now" = "$old" ] && [ "$g" -gt "$f" ] && [ "$m" -gt "$n" ] || { echo "BROKEN after: $1"; bad=1; }
}
ask() {
    a=$(log | grep -c "install answer -1"); adb shell am broadcast -n mod.clockwise/.Updater -a get --es url http://127.0.0.1:8124/a.apk >/dev/null
    for i in $(seq 30); do sleep 1; [ "$(log | grep -c 'install answer -1')" -gt "$a" ] && break; done; sleep 4; shot "$1"
}
old=$(adb shell pidof mod.clockwise | tr -d '\r'); alive 0-before
for way in overlay access; do
    [ $way = overlay ] || { adb shell settings put secure enabled_accessibility_services mod.clockwise/mod.clockwise.SmoothService; adb shell settings put secure accessibility_enabled 1; sleep 10; }
    adb shell appops set mod.clockwise REQUEST_INSTALL_PACKAGES default
    app; ask $way-1-source-asks; python3 android/tap.py "Cancel"; sleep 4; shot $way-1-just-after; app; alive $way-1-source-cancelled
    adb shell appops set mod.clockwise REQUEST_INSTALL_PACKAGES allow; old=$(adb shell pidof mod.clockwise | tr -d '\r'); app; sleep 10; old=$(adb shell pidof mod.clockwise | tr -d '\r')
    ask $way-2-update-asks; python3 android/tap.py "Cancel"; sleep 4; shot $way-2-just-after; alive $way-2-update-cancelled
    app; ask $way-3-update-asks; adb shell input keyevent BACK; sleep 4; alive $way-3-back
    app; ask $way-4-update-asks; adb shell input tap 540 200; sleep 4; alive $way-4-outside
done
log | grep -vE "alive frames|sound" | tail -80; adb logcat -d > shots/$API-log.txt; adb logcat -d | grep -E "FATAL EXCEPTION|Process: mod\.|ANR in mod|Force stopping mod|Killing .*mod\.clock" | head
exit $bad

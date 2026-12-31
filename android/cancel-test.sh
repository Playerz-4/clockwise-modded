#!/bin/sh
# CI only, to look into it: an older release, its own Update button, Android's settings, and then no.   sh android/cancel-test.sh API APK
API=$1; APK=$2; mkdir -p shots; SDK=$ANDROID_HOME; IMG="system-images;android-$API;google_apis;x86_64"
yes | "$SDK/cmdline-tools/latest/bin/sdkmanager" "$IMG" emulator platform-tools >/dev/null
export ANDROID_AVD_HOME="$HOME/avd"; mkdir -p "$ANDROID_AVD_HOME"
echo no | "$SDK/cmdline-tools/latest/bin/avdmanager" create avd -n t -k "$IMG" -d pixel_6 --force
export PATH="$SDK/platform-tools:$PATH"
"$SDK/emulator/emulator" -avd t -no-window -no-audio -no-boot-anim -gpu swiftshader_indirect -no-snapshot >emu.log 2>&1 &
timeout 300 adb wait-for-device; timeout 600 sh -c 'until [ "$(adb shell getprop sys.boot_completed | tr -d "\r")" = 1 ]; do sleep 3; done'
sleep 20; adb root; sleep 3; adb wait-for-device; adb logcat -G 8M; adb logcat -c; n=10
shot() { n=$((n + 1)); adb exec-out screencap -p > "shots/$API-$n-$1.png"; echo "$n $1: process $(adb shell pidof mod.clockwise) frames $(adb logcat -d -s Clockwise | grep -c 'alive frames') $(adb shell dumpsys activity activities | grep -m1 -E 'topResumedActivity|mResumedActivity')"; }
tap() { python3 android/tap.py --once "$1" || python3 android/tap.py --once "$1"; sleep 3; }
adb install "$APK"; adb shell appops set mod.clockwise SYSTEM_ALERT_WINDOW allow; adb shell pm grant mod.clockwise android.permission.POST_NOTIFICATIONS
adb shell settings put secure enabled_accessibility_services mod.clockwise/mod.clockwise.SmoothService; adb shell settings put secure accessibility_enabled 1
adb shell am start -W -n mod.clockwise/.MainActivity >/dev/null; sleep 25; shot start
adb shell input swipe 1000 188 100 188 400; sleep 2; tap "Updates*"; shot updates; tap "Update to*"; sleep 25; shot asks-source
tap "Settings"; sleep 3; shot settings; tap "Allow from this source"; sleep 5; shot allowed; adb shell input keyevent BACK; sleep 6; shot back; tap "Cancel"; sleep 5; shot cancelled
for i in 1 2 3; do adb shell am start -W -n mod.clockwise/.MainActivity >/dev/null; sleep 12; shot opened-$i; done
adb shell input swipe 1000 188 100 188 400; sleep 2; tap "Updates*"; shot updates-after; tap "Update to*"; tap "Install"; sleep 25; shot asks-again; tap "Cancel"; sleep 5; shot cancelled-again; sleep 10; shot later
tap "Check now"; sleep 5; shot check-now; tap "Install"; sleep 12; shot third; adb shell input keyevent HOME; sleep 3; shot home; adb shell am start -W -n mod.clockwise/.MainActivity >/dev/null; sleep 8; shot opened-last; tap "Friends"; shot friends
adb logcat -d > shots/$API-log.txt; adb logcat -d | grep -v "Null child" | grep -E "FATAL EXC|Process: mod\.|ANR in mod|Killing .*mod\.clock|install answer|install:|update" | tail -40

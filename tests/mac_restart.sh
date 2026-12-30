#!/bin/bash
# "Update" and "Restart now" on a real Mac: mac_restart.sh <Clockwise.app of an older version> [quarantined]
set -u
sw_vers | tr "\n" " "; uname -m; curl -s -o /dev/null -w "GitHub answers %{http_code} in %{time_total}s\n" https://api.github.com/repos/gigachadtrey/clockwise-modded/releases/latest
APP=/Applications/Clockwise.app; BIN=$APP/Contents/MacOS/Clockwise
rm -rf $APP; ditto "$1" $APP
[ "${2:-}" = quarantined ] && xattr -w com.apple.quarantine "01c1;00000000;Safari;" $APP      # downloaded and allowed by the user
defaults write com.clockwise.desktop-pets General.studio_open -int 1
open $APP; sleep 8
P1=$(pgrep -fx "$BIN" | head -1); echo "running as $P1"; ps -axo pid,ppid,pgid,command | grep -i "[C]lockwise"
URL=$(ps eww -ax -o command | grep -o 'CLOCKWISE_URL=http[^ ]*' | head -1 | cut -d= -f2-)
[ -n "$URL" ] || { echo "no settings window"; exit 2; }
python3 - "$URL" <<'PY'
import sys,json,time,urllib.request,re
u=sys.argv[1]; m=re.match(r'(http://[^/]+)/.*?[?&#/](?:t=)?([0-9A-Za-z]+)$',u); base,tok=m[1],m[2]
def call(r):
    try: return json.loads(urllib.request.urlopen(urllib.request.Request(base+'/call?t='+tok,data=r.encode()),timeout=20).read())
    except Exception as e: return {'gone':str(e)}
call('upcheck'); t=time.time()
while time.time()-t<90:
    s=call('state').get('up') or {}
    if s.get('st') not in (0,1): break
    time.sleep(1)
print('the check took',round(time.time()-t),'s'); print({k:v for k,v in s.items() if k!='news'},len(s.get('news',[])),'news')
call('upget'); seen=[]
for i in range(150):
    s=call('state').get('up') or {}; seen.append((s.get('st'),s.get('pct')))
    if s.get('st')!=5: break
    time.sleep(.5)
print(seen[::4],seen[-1]); assert seen[-1][0]==6,'the update did not work'
print('restart:',str(call('uprestart'))[:80])
PY
[ $? = 0 ] || exit 3
for i in $(seq 30); do sleep 1; P2=$(pgrep -fx "$BIN" | head -1); [ -n "$P2" ] && [ "$P2" != "$P1" ] && break; done
ps -axo pid,ppid,pgid,command | grep -i "[C]lockwise"; xattr -l $APP
defaults read $APP/Contents/Info CFBundleShortVersionString
screencapture -x restart.png || true
if [ -n "$P2" ] && [ "$P2" != "$P1" ]; then sleep 5; kill -0 $P2 && [ "$(pgrep -fx "$BIN" | wc -l)" -eq 1 ] && { echo "OK: it came back as $P2"; exit 0; }; fi
echo "IT DID NOT COME BACK"
/usr/bin/log show --last 1m --style compact --predicate '(process == "open" OR process == "launchd" OR process == "syspolicyd" OR process == "launchservicesd" OR process == "lsd" OR process == "kernel" OR process == "Clockwise") AND eventMessage CONTAINS[c] "clockwise"' | grep -v RBS | tail -45 | cut -c1-240; ls -t ~/Library/Logs/DiagnosticReports | head -5
exit 1

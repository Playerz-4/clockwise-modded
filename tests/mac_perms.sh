#!/bin/bash
# Screen Recording and Accessibility switched on while Clockwise runs: it has to know without a restart. mac_perms.sh <Clockwise.app>
# For throwaway CI machines only: it writes into the permission database of macOS, as the switch in System Settings would.
set -u
APP=/Applications/Clockwise.app; BIN=$APP/Contents/MacOS/Clockwise; ID=com.clockwise.desktop-pets; DB="/Library/Application Support/com.apple.TCC/TCC.db"
sw_vers | tr "\n" " "; csrutil status; rm -rf $APP; ditto "$1" $APP
sudo sqlite3 "$DB" "DELETE FROM access WHERE client='$ID'"; sudo sqlite3 "$DB" ".schema access" | head -30
defaults write $ID General.studio_open -int 1
open $APP; sleep 10; P=$(pgrep -fx "$BIN" | head -1); echo "running as $P"
URL=$(ps eww -ax -o command | grep -o 'CLOCKWISE_URL=http[^ ]*' | head -1 | cut -d= -f2-); [ -n "$URL" ] || { echo "no settings window"; exit 2; }
cat > perm.py <<'PY'
import sys,json,time,urllib.request,re
m=re.match(r'(http://[^/]+)/.*?[?&#/](?:t=)?([0-9A-Za-z]+)$',sys.argv[1]); want=[int(x) for x in sys.argv[2:4]]; t=time.time()
while time.time()-t<40:
    s=json.loads(urllib.request.urlopen(urllib.request.Request(m[1]+'/call?t='+m[2],data=b'state'),timeout=20).read())['mac']
    if [s['ax'],s['rec']]==want: print('ok',s,'after',round(time.time()-t,1),'s'); sys.exit(0)
    time.sleep(1)
print('WRONG: wanted',want,'got',s); sys.exit(1)
PY
rc=0; python3 perm.py "$URL" 0 0 || rc=1; screencapture -x perms-before.png || true
grant() { codesign -d -r- $APP 2>&1 | sed -n 's/^.*designated => //p' > req.txt; csreq -r- -b req.bin < req.txt; X=$(xxd -p req.bin | tr -d '\n')
    sudo sqlite3 "$DB" "INSERT OR REPLACE INTO access(service,client,client_type,auth_value,auth_reason,auth_version,csreq,flags) VALUES('$1','$ID',0,2,4,1,X'$X',0)" || echo "could not grant $1"; }
grant kTCCServiceScreenCapture; python3 perm.py "$URL" 0 1 || rc=1
grant kTCCServiceAccessibility; sleep 2; echo "a fresh one sees Accessibility: $("$BIN" --mac-ax)"
sudo sqlite3 "$DB" "SELECT service,client,auth_value FROM access WHERE client='$ID'"
# System Settings tells every app when that switch is moved; writing the database does not, so say it here
swift -e 'import Foundation; DistributedNotificationCenter.default().postNotificationName(NSNotification.Name("com.apple.accessibility.api"), object: nil, userInfo: nil, deliverImmediately: true); RunLoop.main.run(until: Date(timeIntervalSinceNow: 1))'
python3 perm.py "$URL" 1 1 || rc=1
[ "$(pgrep -fx "$BIN" | head -1)" = "$P" ] && echo "still running as $P" || { echo "WRONG: it was restarted"; rc=1; }
"$BIN" --mac-names | head -c 300; echo; echo "picture: $("$BIN" --mac-shot "$(python3 -c 'import ctypes;print(ctypes.CDLL("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics").CGMainDisplayID())')" | wc -c) bytes"
screencapture -x perms-after.png || true
exit $rc

#!/bin/sh
# Serve the prototype and open it on the phone over adb (localhost counts as a secure page,
# so saving and sharing work). Usage: ./serve.sh [adb-serial]
# LAN=1 ./serve.sh also lets other devices on the home Wi-Fi open http://<laptop-ip>:8777/
# (there the Share button falls back to a download, since plain http is not a secure page).
cd "$(dirname "$0")"
PORT=8777
[ -n "$1" ] && export ANDROID_SERIAL="$1"
adb reverse tcp:$PORT tcp:$PORT 2>/dev/null &&
adb shell am start -a android.intent.action.VIEW -d "http://localhost:$PORT/" >/dev/null
if ss -ltn | grep -q ":$PORT\b"; then
  echo "Already serving on port $PORT; the phone is pointed at it."
  exit 0
fi
echo "Serving on port $PORT (Ctrl+C to stop)"
BIND=127.0.0.1
[ "$LAN" = 1 ] && BIND=0.0.0.0 && echo "Home network: http://$(hostname -I | cut -d" " -f1):$PORT/"
exec python3 -m http.server $PORT --bind $BIND

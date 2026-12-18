#!/bin/sh
# Serve the prototype and open it on the phone over adb (localhost counts as a secure page,
# so saving and sharing work). Usage: ./serve.sh [adb-serial]
cd "$(dirname "$0")"
PORT=8777
[ -n "$1" ] && export ANDROID_SERIAL="$1"
adb reverse tcp:$PORT tcp:$PORT
adb shell am start -a android.intent.action.VIEW -d "http://localhost:$PORT/" >/dev/null
if ss -ltn | grep -q ":$PORT\b"; then
  echo "Already serving on port $PORT; the phone is pointed at it."
  exit 0
fi
echo "Serving on port $PORT (Ctrl+C to stop)"
exec python3 -m http.server $PORT --bind 127.0.0.1

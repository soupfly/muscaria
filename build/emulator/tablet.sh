#!/bin/bash
# Runs a tablet emulator on the build machine (the Steam Deck) and reaches it from here
# with adb, through an ssh tunnel (ROADMAP T5). Make the emulators first with make-avds.sh.
#   tablet.sh start [tab10|tab11] [fresh]   start it headless and connect adb (default
#                                   tab10); "fresh" wipes it first, like a new tablet
#   tablet.sh stop                  shut it down and close the tunnel
#   tablet.sh shot NAME             save a screenshot as NAME.png
#   tablet.sh adb ARGS...           run adb on it, e.g. tablet.sh adb install -r x.apk
# Never start it during an APK build: both at once could run out of memory.
# DECK and SSH_OPTS can point it at another machine.
set -e
DECK="${DECK:-deck@steamdeck.local}"
SSH_OPTS="${SSH_OPTS:-}"
PORT="${PORT:-5557}"            # here; the emulator's own adb port on the Deck is 5555
SERIAL="localhost:$PORT"
remote() { ssh $SSH_OPTS "$DECK" "$@"; }

case "$1" in
start)
    AVD="${2:-tab10}"
    WIPE=""; [ "$3" = fresh ] && WIPE="-wipe-data"
    if remote 'systemctl --user is-active -q sk-build'; then
        echo "An APK build is running on the Deck; start the emulator after it." >&2; exit 1
    fi
    remote "systemctl --user is-active -q sk-emu" || remote "systemd-run --user --unit=sk-emu --collect \
        systemd-inhibit --what=sleep:idle --why='Muscaria tablet emulator' \
        \$HOME/Android/sdk/emulator/emulator -avd $AVD -no-window -no-audio -no-boot-anim \
        -gpu swiftshader_indirect -no-snapshot-save -port 5554 $WIPE" >/dev/null
    pgrep -f "L $PORT:127.0.0.1:5555" >/dev/null || ssh $SSH_OPTS -f -N -L "$PORT:127.0.0.1:5555" "$DECK"
    echo -n "Waiting for $AVD to start"
    for i in $(seq 1 90); do
        adb connect "$SERIAL" >/dev/null 2>&1 || true
        if [ "$(adb -s "$SERIAL" shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ]; then
            echo; echo "Ready: adb -s $SERIAL"; exit 0
        fi
        echo -n .; sleep 5
    done
    echo; echo "It didn't finish starting; see: ssh $DECK journalctl --user -u sk-emu" >&2; exit 1
    ;;
stop)
    adb -s "$SERIAL" emu kill >/dev/null 2>&1 || true
    sleep 3
    remote 'systemctl --user stop sk-emu 2>/dev/null' || true
    adb disconnect "$SERIAL" >/dev/null 2>&1 || true
    pkill -f "L $PORT:127.0.0.1:5555" || true
    echo stopped
    ;;
shot)
    adb -s "$SERIAL" exec-out screencap -p > "${2:-tablet}.png"
    echo "${2:-tablet}.png"
    ;;
adb)
    shift; adb -s "$SERIAL" "$@"
    ;;
*)
    sed -n '2,10p' "$0"; exit 1
    ;;
esac

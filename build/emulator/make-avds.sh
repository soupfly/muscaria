#!/bin/bash
# Makes the two tablet emulators used to test Muscaria (ROADMAP T3), on the build machine.
# Expects Java in ~/Android/jre and the Android SDK in ~/Android/sdk with the emulator,
# platform-tools and "system-images;android-36;google_apis_tablet;x86_64" installed.
#   tab10: 10-inch, 1200x1920 at 240 dpi (the smallest tablet we aim at)
#   tab11: 11-inch, 2560x1600 at 320 dpi (a large tablet)
# Running it again remakes both, which wipes what was installed on them.
set -e
export JAVA_HOME="${JAVA_HOME:-$HOME/Android/jre}"
export ANDROID_SDK_ROOT="${ANDROID_SDK_ROOT:-$HOME/Android/sdk}"
export ANDROID_AVD_HOME="${ANDROID_AVD_HOME:-$HOME/.android/avd}"
IMAGE="system-images;android-36;google_apis_tablet;x86_64"
AVDMANAGER="$ANDROID_SDK_ROOT/cmdline-tools/latest/bin/avdmanager"

make() { # name width height dpi
    echo no | "$AVDMANAGER" create avd --force --name "$1" --package "$IMAGE" --device "pixel_tablet" >/dev/null
    local cfg="$ANDROID_AVD_HOME/$1.avd/config.ini"
    set_key() { grep -v "^$1[ =]" "$cfg" > "$cfg.new" || true; echo "$1=$2" >> "$cfg.new"; mv "$cfg.new" "$cfg"; }
    set_key hw.lcd.width "$2"
    set_key hw.lcd.height "$3"
    set_key hw.lcd.density "$4"
    set_key hw.ramSize 4096
    set_key hw.cpu.ncore 2
    set_key disk.dataPartition.size 8G
    set_key hw.keyboard yes
    set_key hw.gpu.enabled yes
    set_key hw.gpu.mode swiftshader_indirect
    set_key showDeviceFrame no
    echo "made $1: ${2}x${3} at $4 dpi"
}

make tab10 1200 1920 240
make tab11 2560 1600 320

#!/bin/bash
# Build Muscaria (Krita for Android, arm64-v8a) in KDE's Android CI image.
# Used on the Steam Deck (podman) and by GitHub Actions (docker).
#
# It follows KDE's own CI job (build-tools/ci-scripts/android.yml in Krita)
# inside KDE's Android CI image, so the prebuilt dependencies match.
#
#   build-apk.sh [--branch krita/6.0] [--clean]
#
# Environment: ROOT (work folder, default ~/Projects/muscaria-build),
# ENGINE (podman or docker, default: podman if installed).
#
# Everything lives in $ROOT:
#   krita/     Krita source (git clone of --branch)
#   wd/        build tree and installed deps (kept, so rebuilds are quick)
#   cache/     downloaded dependency packages
#   ccache/    compiler cache
#   out/       finished APKs and logs
#   keys/      our signing key (muscaria.jks + keystore-pass.txt), never in git;
#              without it the APK is signed with a throwaway debug key
#
# The *.patch files next to this script (our changes to Krita) are applied
# to a clean checkout before every build, then overlay/ is copied over it.
set -euo pipefail

BRANCH=krita/6.0
ABI=arm64-v8a
IMAGE=invent-registry.kde.org/sysadmin/ci-images/krita-android-sdk36-2204
ROOT=${ROOT:-$HOME/Projects/muscaria-build}
ENGINE=${ENGINE:-$(command -v podman >/dev/null && echo podman || echo docker)}
if [ "$ENGINE" = podman ]; then USERNS=--userns=keep-id; else USERNS=; fi
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CLEAN=0

while [ $# -gt 0 ]; do
    case "$1" in
        --branch) BRANCH=$2; shift ;;
        --clean) CLEAN=1 ;;
        *) echo "unknown option $1" >&2; exit 1 ;;
    esac
    shift
done

mkdir -p "$ROOT"/{wd,cache,ccache,out,home}
cd "$ROOT"

if [ ! -d krita/.git ]; then
    git clone --depth 1 -b "$BRANCH" https://invent.kde.org/graphics/krita.git krita
else
    git -C krita fetch --depth 1 origin "$BRANCH"
    git -C krita checkout -q -B "$BRANCH" FETCH_HEAD
    git -C krita reset -q --hard FETCH_HEAD
    git -C krita clean -fdq
fi
for p in "$HERE"/*.patch; do
    [ -e "$p" ] || continue
    echo "Applying $(basename "$p")"
    git -C krita apply "$p"
done
# Our pictures (icons, splash), made by art/make_android_assets.py.
if [ -d "$HERE/overlay" ]; then
    echo "Copying overlay files"
    cp -r "$HERE/overlay/." krita/
fi

mkdir -p keys
if [ -f keys/muscaria.jks ]; then
    SK_KEYSTORE=/keys/muscaria.jks
    SK_KEYSTORE_PASS=$(head -1 keys/keystore-pass.txt)
else
    echo "WARNING: no signing key in $ROOT/keys, so the APK gets a throwaway debug key" >&2
    SK_KEYSTORE=
    SK_KEYSTORE_PASS=
fi
export SK_KEYSTORE SK_KEYSTORE_PASS
[ "$CLEAN" = 1 ] && rm -rf wd/krita

$ENGINE image inspect "$IMAGE" >/dev/null 2>&1 || $ENGINE pull "$IMAGE"

STAMP=$(date +%Y%m%d-%H%M)
LOG=out/build-$STAMP.log
echo "Building $BRANCH ($(git -C krita log -1 --format=%h)) for $ABI, log in $ROOT/$LOG"

cp "$HERE/ci-job.sh" home/ci-job.sh

# Never mount the source at /src: with no app bundle, Krita's build.gradle adds
# "/src" to the Java sources and every class turns up twice.
$ENGINE run --rm $USERNS --user "$(id -u):$(id -g)" \
    -v "$ROOT/krita:/work/krita:rw" \
    -v "$ROOT/wd:/tmp/wd:rw" \
    -v "$ROOT/cache:/mnt/cache:rw" \
    -v "$ROOT/ccache:/mnt/ccache:rw" \
    -v "$ROOT/home:/home/ci:rw" \
    -v "$ROOT/keys:/keys:ro" \
    -e SK_KEYSTORE \
    -e SK_KEYSTORE_PASS \
    -e HOME=/home/ci \
    -e GRADLE_USER_HOME=/home/ci/.gradle \
    -e JAVA_TOOL_OPTIONS=-Duser.home=/home/ci \
    -e BRANCH="$BRANCH" \
    -e CI_PROJECT_DIR=/work/krita \
    -e KDECI_BUILD_TYPE=Release \
    -e KDECI_GITLAB_SERVER=https://invent.kde.org/ \
    -e KDECI_REPO_METADATA_PATH=/work/krita/krita-deps-management/repo-metadata \
    -e KDECI_COMPRESS_PACKAGES_ON_DOWNLOAD=False \
    -e KDECI_SKIP_ECM_ANDROID_TOOLCHAIN=True \
    -e CMAKE_TOOLCHAIN_FILE=/work/krita/krita-deps-management/tools/android-toolchain-krita.cmake \
    -e KDECI_EXTRA_CMAKE_ARGS="-DHIDE_SAFE_ASSERTS=ON -DBUILD_TESTING=OFF" \
    -e KRITACI_ANDROID_PACKAGE_TYPE=debug \
    -e KRITACI_ARCHIVE_ARTIFACTS=False \
    -e KRITACI_SKIP_COMMON_ARTIFACTS=False \
    -e KDECI_WORKDIR_PATH=/tmp/wd \
    -e KDECI_PACKAGE_PROJECT=teams/ci-artifacts/krita-android-$ABI \
    -e KDECI_ANDROID_ABI=$ABI \
    -e KDECI_CC_CACHE=/mnt/ccache \
    -e KDECI_CACHE_PATH=/mnt/cache \
    "$IMAGE" bash /home/ci/ci-job.sh 2>&1 | tee "$LOG"
[ "${PIPESTATUS[0]}" = 0 ] || { echo "The build failed; see $ROOT/$LOG" >&2; exit 1; }

APK=$(ls -t wd/krita/_packaging/*.apk 2>/dev/null | head -1 || true)
if [ -z "$APK" ]; then echo "No APK was made; see $ROOT/$LOG" >&2; exit 1; fi
OUT=out/muscaria-$ABI-$STAMP.apk
cp "$APK" "$OUT"
# Check it is signed with our key.
$ENGINE run --rm $USERNS --user "$(id -u):$(id -g)" -v "$ROOT/out:/out:ro" "$IMAGE" bash -c \
    "/opt/android-tooling/sdk/build-tools/36.0.0/apksigner verify --print-certs /out/$(basename "$OUT")" | grep -E "Signer #1 certificate (DN|SHA-256)"
echo "APK: $ROOT/$OUT"

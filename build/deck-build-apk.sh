#!/bin/bash
# Build Krita for Android (arm64-v8a) on the Steam Deck with podman.
#
# It follows KDE's own CI job (build-tools/ci-scripts/android.yml in Krita)
# inside KDE's Android CI image, so the prebuilt dependencies match.
#
#   deck-build-apk.sh [--branch krita/6.0] [--clean]
#
# Everything lives in ~/Projects/soupflys-krita-build:
#   krita/     Krita source (git clone of --branch)
#   wd/        build tree and installed deps (kept, so rebuilds are quick)
#   cache/     downloaded dependency packages
#   ccache/    compiler cache
#   out/       finished APKs and logs
#   keys/      our signing key (soupfly-krita.jks + keystore-pass.txt), never in git
#
# The *.patch files next to this script (our changes to Krita) are applied
# to a clean checkout before every build.
set -euo pipefail

BRANCH=krita/6.0
ABI=arm64-v8a
IMAGE=invent-registry.kde.org/sysadmin/ci-images/krita-android-sdk36-2204
ROOT=$HOME/Projects/soupflys-krita-build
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

if [ ! -f keys/soupfly-krita.jks ]; then
    echo "No signing key in $ROOT/keys; see build/README.md" >&2; exit 1
fi
SK_KEYSTORE_PASS=$(head -1 keys/keystore-pass.txt)
export SK_KEYSTORE_PASS
[ "$CLEAN" = 1 ] && rm -rf wd/krita

podman image exists "$IMAGE" || podman pull "$IMAGE"

STAMP=$(date +%Y%m%d-%H%M)
LOG=out/build-$STAMP.log
echo "Building $BRANCH ($(git -C krita log -1 --format=%h)) for $ABI, log in $ROOT/$LOG"

# The CI job, as one script run inside the image.
cat > home/ci-job.sh <<'EOF'
set -eo pipefail
. /var/lib/ci-files/setup-environment.sh
cd /work/krita
rm -rf krita-deps-management
git clone -q --depth=1 -b master https://invent.kde.org/packaging/krita-deps-management.git
git clone -q --depth=1 https://invent.kde.org/packaging/krita-ci-utilities.git krita-deps-management/ci-utilities
if [ ! -d /home/ci/venv ]; then python3 -m venv /home/ci/venv --upgrade-deps; fi
. /home/ci/venv/bin/activate
pip install -q -r krita-deps-management/requirements.txt
. /home/ci/venv/bin/activate
unset VIRTUAL_ENV
git config --global --add safe.directory /work/krita
python3 -u krita-deps-management/tools/replace-branch-in-seed-file.py krita-deps-management/latest/krita-deps.yml -p -o branch-corrected-deps.yml -d master
python3 -u krita-deps-management/tools/generate-deps-file.py -s branch-corrected-deps.yml -o .kde-ci.yml
python3 -u krita-deps-management/ci-utilities/run-ci-build.py --project krita --branch "$BRANCH" --platform Android/$KDECI_ANDROID_ABI/Qt5/Shared --only-build --skip-publishing
python3 -u build-tools/ci-scripts/build-android-package.py
EOF

# Never mount the source at /src: with no app bundle, Krita's build.gradle adds
# "/src" to the Java sources and every class turns up twice.
podman run --rm --userns=keep-id --user "$(id -u):$(id -g)" \
    -v "$ROOT/krita:/work/krita:rw" \
    -v "$ROOT/wd:/tmp/wd:rw" \
    -v "$ROOT/cache:/mnt/cache:rw" \
    -v "$ROOT/ccache:/mnt/ccache:rw" \
    -v "$ROOT/home:/home/ci:rw" \
    -v "$ROOT/keys:/keys:ro" \
    -e SK_KEYSTORE=/keys/soupfly-krita.jks \
    -e SK_KEYSTORE_PASS \
    -e HOME=/home/ci \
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

APK=$(ls -t wd/krita/_packaging/*.apk 2>/dev/null | head -1 || true)
if [ -z "$APK" ]; then echo "No APK was made; see $ROOT/$LOG" >&2; exit 1; fi
OUT=out/soupflys-krita-$ABI-$STAMP.apk
cp "$APK" "$OUT"
# Check it is signed with our key.
podman run --rm --userns=keep-id --user "$(id -u):$(id -g)" -v "$ROOT/out:/out:ro" "$IMAGE" bash -c \
    "/opt/android-tooling/sdk/build-tools/36.0.0/apksigner verify --print-certs /out/$(basename "$OUT")" | grep -E "Signer #1 certificate (DN|SHA-256)"
echo "APK: $ROOT/$OUT"

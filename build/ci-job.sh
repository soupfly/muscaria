#!/bin/bash
# KDE's Android CI job for Krita (build-tools/ci-scripts/android.yml), run inside
# KDE's Android image by build-apk.sh. Expects the source at /work/krita.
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

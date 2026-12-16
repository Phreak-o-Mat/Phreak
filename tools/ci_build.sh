#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Phreak-o-Mat
# GitHub's build (.github/workflows/release.yml). The shared workflow checks out the commit only, so the hardware
# layer (firmware/bsp) is fetched here. A tag v0.9.200 builds phreak_0.9.200.fwsc; a test run by hand (no tag) builds
# the version that a build at home shows (it counts the commits, so it needs the history).
set -e
cd "$(dirname "$0")/.."
git submodule update --init --depth 1 firmware/bsp
# the icon generator needs fontTools; the shared workflow installs Pillow only (the wheel for its Python 3.12, pinned)
echo "fonttools==4.69.1 --hash=sha256:b5d90b9fac1989a85661c3e4b2a9d482f98b62b7fdc817178f117a26e7329118" > "${RUNNER_TEMP:-/tmp}/fonttools.txt"
python3 -m pip install -q --no-deps --require-hashes --only-binary=:all: -r "${RUNNER_TEMP:-/tmp}/fonttools.txt"
if [ "$GITHUB_REF_TYPE" = tag ]; then
    exec ./build.sh --release "${GITHUB_REF_NAME#v}"
fi
[ "$(git rev-parse --is-shallow-repository)" != true ] || git fetch -q --unshallow --no-tags
exec ./build.sh

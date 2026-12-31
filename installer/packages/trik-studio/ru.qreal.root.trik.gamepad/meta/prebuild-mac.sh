#!/bin/bash
set -o nounset
set -o errexit

cd "$(dirname "$0")"
source "$INSTALLER_ROOT"/utils/mac_utils.sh

mkdir -p "$BUNDLE_CONTENTS/MacOS"

rsync -a   "$BIN_DIR/gamepad" "$BUNDLE_CONTENTS/MacOS"
fix_qreal_dependencies "$BUNDLE_CONTENTS/MacOS/gamepad"

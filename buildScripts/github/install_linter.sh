#!/bin/bash
set -euxo pipefail

SCRIPT_DIR="$(dirname "$(realpath "${BASH_SOURCE[0]}")")"
source "$SCRIPT_DIR/utilities.sh"

# The Qt installer below (aqtinstall) only needs some Python 3; it must not necessarily be the
# version the project builds against. Older runners ship python3.NN, newer ones may only provide
# the default interpreter, so fall back to it instead of failing with "command not found".
if ! command -v "$TRIK_PYTHON" >/dev/null 2>&1; then
  echo "Requested $TRIK_PYTHON is not available, falling back to python3"
  TRIK_PYTHON=python3
fi

sudo apt-get update && sudo apt-get install -y --no-install-recommends vera++ python3-venv

modules=("qtscript" "qtwaylandcompositor")
archives=("qtbase" "qtmultimedia" "qtsvg" "qtscript" "qttools" "qtserialport" "qtimageformats" "icu" "qtwayland" "qtdeclarative" "qttranslations" "qtsvgwidgets" "qtxmlpatterns" "qtwebenginewidgets" "qtwebkit" "qtwebkitwidgets")
install_qt linux desktop "$TRIK_QT_VERSION" "$HOME/Qt" modules archives
QT_ROOT_DIR=$(ls -1d "$HOME"/Qt/$TRIK_QT_VERSION*/gcc_64 | head -n 1)
echo "$QT_ROOT_DIR/bin" >> $GITHUB_PATH
export PATH="$QT_ROOT_DIR/bin:$PATH"

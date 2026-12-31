#!/bin/bash
set -o nounset
set -o errexit

cd "$(dirname "$0")"

mkdir -p "$PWD"/../data/bin/

rsync -a "$BIN_DIR"/gamepad								"$PWD"/../data/bin/gamepad

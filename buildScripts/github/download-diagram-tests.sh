#!/usr/bin/env bash
set -eu

curl --fail --location --output "$1" \
    'https://dl.trikset.com/edu/.solutions20200701/testing_small_with_nxt.7z'

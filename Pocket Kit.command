#!/bin/zsh
set -eu
cd "${0:A:h}"
if [[ ! -x build/pocket ]]; then
    make simulator
fi
exec build/pocket --cache build/feed.txt </dev/null

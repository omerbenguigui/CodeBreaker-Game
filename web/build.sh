#!/bin/sh
set -eu
cd "$(dirname "$0")"
zig cc -target wasm32-wasi -mexec-model=reactor -O3 -flto -s ../game.c engine.c -Wl,--export=score -Wl,--export=start -Wl,--export=pick -Wl,--export=reduce -o play/engine.wasm
awk -F'"' '/define CB_HOST/{print "export const host=\"" $2 "\";"} /define CB_KEY/{print "export const key=\"" $2 "\";"}' ../cloud_config.h >play/config.js

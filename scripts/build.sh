#!/usr/bin/env bash
# Cross-compile ChordGen (midi_fx) for the Ableton Move and build two packages from one source:
#   build/movy/    id chordgen          (Movy: pad_layout + pad_leds)   -> build/chordgen-module.tar.gz
#   build/schwung/ id chordgen-schwung  (plain Schwung, no pad layout) -> build/chordgen-schwung-module.tar.gz
# Each directory holds module.json + dsp.so; each tarball contains <id>/{module.json,dsp.so}.
# Uses aarch64-linux-gnu-gcc (brew) if present, otherwise Docker.
#
# Install on the Move (by hand, not done by this script):
#   tar -xzf chordgen-module.tar.gz   (or chordgen-schwung-module.tar.gz)
#   scp -r chordgen ableton@move.local:/data/UserData/schwung/modules/midi_fx/
set -euo pipefail
cd "$(dirname "$0")/.."
CFLAGS="-O3 -g -shared -fPIC -Wall -Wextra -Iinclude -Isrc ${EXTRA_CFLAGS:-}"
rm -rf build/movy build/schwung build/modules build/stage
mkdir -p build/movy build/schwung
python3 scripts/gen-module-json.py --target movy -o build/movy/module.json
python3 scripts/gen-module-json.py --target schwung -o build/schwung/module.json
# stage dirs named after each package id, for the tarballs
stage() { # $1=target dir  $2=id  $3=tarball
    rm -rf "build/stage/$2"; mkdir -p "build/stage/$2"
    cp "$1/module.json" "$1/dsp.so" "build/stage/$2/"
    COPYFILE_DISABLE=1 tar ${TAR_EXTRA:-} -czf "$3" -C build/stage "$2"
}
if command -v aarch64-linux-gnu-gcc &>/dev/null; then
    aarch64-linux-gnu-gcc $CFLAGS src/chordgen.c -o build/movy/dsp.so
    aarch64-linux-gnu-gcc $CFLAGS -DCHORDGEN_STOCK_PADS src/chordgen.c -o build/schwung/dsp.so
    stage build/movy chordgen build/chordgen-module.tar.gz
    stage build/schwung chordgen-schwung build/chordgen-schwung-module.tar.gz
elif command -v docker &>/dev/null && docker info &>/dev/null; then
    IMAGE=smack-build
    docker image inspect "$IMAGE" &>/dev/null || docker build -t "$IMAGE" - <<'DOCKER'
FROM debian:bookworm
RUN apt-get update && apt-get install -y gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu file && rm -rf /var/lib/apt/lists/*
DOCKER
    docker run --rm -v "$PWD":/w -w /w "$IMAGE" bash -c "
        set -e
        aarch64-linux-gnu-gcc $CFLAGS src/chordgen.c -o build/movy/dsp.so
        aarch64-linux-gnu-gcc $CFLAGS -DCHORDGEN_STOCK_PADS src/chordgen.c -o build/schwung/dsp.so"
    TAR_EXTRA="--owner=0 --group=0"
    stage build/movy chordgen build/chordgen-module.tar.gz
    stage build/schwung chordgen-schwung build/chordgen-schwung-module.tar.gz
else
    echo "No aarch64-linux-gnu-gcc and no running Docker" >&2; exit 1
fi
rm -rf build/stage
file build/movy/dsp.so || true
tar -tzf build/chordgen-module.tar.gz
tar -tzf build/chordgen-schwung-module.tar.gz

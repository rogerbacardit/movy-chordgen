#!/usr/bin/env bash
# Cross-compile ChordGen (midi_fx) for the Ableton Move.
# Output: build/chordgen-module.tar.gz containing chordgen/{module.json,dsp.so}
# Uses aarch64-linux-gnu-gcc (brew) if present, otherwise Docker.
#
# Install on the Move (by hand, not done by this script):
#   tar -xzf chordgen-module.tar.gz
#   scp -r chordgen ableton@move.local:/data/UserData/schwung/modules/midi_fx/
set -euo pipefail
cd "$(dirname "$0")/.."
CFLAGS="-O3 -g -shared -fPIC -Wall -Wextra -Iinclude -Isrc ${EXTRA_CFLAGS:-}"
D=build/modules/midi_fx/chordgen
rm -rf "$D"; mkdir -p "$D"
cp module.json "$D/"
if command -v aarch64-linux-gnu-gcc &>/dev/null; then
    aarch64-linux-gnu-gcc $CFLAGS src/chordgen.c -o "$D/dsp.so"
    COPYFILE_DISABLE=1 tar -czf build/chordgen-module.tar.gz -C build/modules/midi_fx chordgen
elif command -v docker &>/dev/null && docker info &>/dev/null; then
    IMAGE=smack-build
    docker image inspect "$IMAGE" &>/dev/null || docker build -t "$IMAGE" - <<'DOCKER'
FROM debian:bookworm
RUN apt-get update && apt-get install -y gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu file && rm -rf /var/lib/apt/lists/*
DOCKER
    docker run --rm -v "$PWD":/w -w /w "$IMAGE" bash -c "
        set -e
        aarch64-linux-gnu-gcc $CFLAGS src/chordgen.c -o $D/dsp.so
        tar --owner=0 --group=0 -czf build/chordgen-module.tar.gz -C build/modules/midi_fx chordgen"
else
    echo "No aarch64-linux-gnu-gcc and no running Docker" >&2; exit 1
fi
file "$D/dsp.so" || true
tar -tzf build/chordgen-module.tar.gz

#!/usr/bin/env bash
# Fetches the Ardens Arduboy emulator (https://github.com/tiberiusbrown/Ardens,
# MIT licence, by Peter Brown) at a pinned commit, plus the two submodules its
# core needs, into build/deps/Ardens.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="${DEPS:-$ROOT/build/deps}/Ardens"
COMMIT=5653e15d75e61ce748699bd8f3283deac52c829f
if [ ! -d "$DEST/.git" ]; then
  git init -q "$DEST"
  git -C "$DEST" remote add origin https://github.com/tiberiusbrown/Ardens
fi
if [ "$(git -C "$DEST" rev-parse HEAD 2>/dev/null)" != "$COMMIT" ]; then
  git -C "$DEST" fetch -q --depth 1 origin "$COMMIT"
  git -C "$DEST" checkout -q "$COMMIT"
fi
git -C "$DEST" submodule update -q --init --depth 1 deps/miniz deps/fmt
echo "Ardens at $(git -C "$DEST" rev-parse --short HEAD) in $DEST"

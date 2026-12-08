#!/bin/bash

set -euo pipefail

cd "$(dirname "$(realpath "$0")")"

mkdir -p external

LIBGP_DIR="external/libgp"

if [ ! -d "$LIBGP_DIR/.git" ]; then
    git clone https://github.com/mblum/libgp.git "$LIBGP_DIR"
fi

cmake -S "$LIBGP_DIR" \
      -B "$LIBGP_DIR/build" \
      -DCMAKE_BUILD_TYPE=Release \
      -DLIBGP_BUILD_EXAMPLES=ON \
      -DLIBGP_BUILD_TESTS=OFF

cmake --build "$LIBGP_DIR/build" -j"$(nproc)"

echo "libgp successfully built."
git -C "$LIBGP_DIR" rev-parse HEAD

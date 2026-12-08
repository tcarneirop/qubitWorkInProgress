#!/bin/bash

set -euo pipefail

cd "$(dirname "$(realpath "$0")")"

LIBGP_DIR="external/libgp"
EXE="$LIBGP_DIR/build/gp_example_dense"

if [ ! -x "$EXE" ]; then
    echo "ERROR: libgp example not found."
    exit 1
fi

echo "=== LIBGP SANITY TEST ==="

"$EXE"

echo "=== SUCCESS ==="

#!/bin/sh
set -e
cd "$(dirname "$0")"

cmake -B build -S .
cmake --build build -j"$(nproc)"
cp -f editor.conf build/editor.conf

echo "Built: $(pwd)/build/simpleeditor"

#!/bin/bash
set -e

cd "$(dirname "$0")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 1
codesign --force --sign - --entitlements ../entitlements.plist build/dumper

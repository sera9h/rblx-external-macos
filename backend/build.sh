#!/bin/bash
set -e

cd "$(dirname "$0")"
git submodule update --init --recursive -- deps/httplib
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 1

codesign --force --sign - --entitlements ../entitlements.plist build/backend
codesign --verify --strict build/backend

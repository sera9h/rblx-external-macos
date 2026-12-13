#!/bin/bash
set -e

cd "$(dirname "$0")"
rbx="/Applications/Roblox.app"

pkill -9 -f '/Roblox.app/Contents/MacOS/' || true
pkill -9 -f '/RobloxMenuBar.app/Contents/' || true
defaults delete com.roblox.RobloxPlayerChannel www.roblox.com 2>/dev/null || true

test -d "$rbx"
codesign --force --deep --sign - --entitlements entitlements.plist "$rbx"
codesign --verify --deep --strict "$rbx"

if [[ -f backend/build/backend ]]; then
    codesign --force --sign - --entitlements entitlements.plist backend/build/backend
    codesign --verify --strict backend/build/backend
fi

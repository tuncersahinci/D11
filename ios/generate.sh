#!/bin/bash
# Makes D11.xcodeproj: bash ios/generate.sh [Apple team ID]      Needs XcodeGen (brew install xcodegen). The team is only needed for a real iPad or iPhone.
set -e; cd "$(dirname "$0")"; export D11_TEAM="${1:-$D11_TEAM}" D11_VERSION="$(sed -n "s/.*VERSION='\([^']*\)'.*/\1/p" ../tools/pack.py | head -1)"      # the same version as the other systems
mkdir -p build; xcodegen generate

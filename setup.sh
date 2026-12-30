#!/bin/bash
# Fetches the exact library versions WaveEQ builds against, and only the parts it needs.
set -e
cd "$(dirname "$0")"
git submodule update --init third_party/ZLEqualizer third_party/vst3sdk
git -C third_party/ZLEqualizer submodule update --init highway
git -C third_party/vst3sdk submodule update --init base pluginterfaces public.sdk
python3 -m ziglang version >/dev/null 2>&1 || echo "Zig is missing. Install it with: pip install ziglang==0.17.1"

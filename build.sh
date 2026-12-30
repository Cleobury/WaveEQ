#!/bin/bash
# Usage: ./build.sh [plugin|test|host|package]
#   plugin   build WaveEQ.vst3 for 64-bit Windows (default)
#   test     build and run the audio tests on this machine
#   host     build the Windows test mixer
#   package  build the plugin and zip it for release
set -e
cd "$(dirname "$0")"
S=third_party/vst3sdk; Z=third_party/ZLEqualizer; WIN="-target x86_64-windows-gnu -DRELEASE=1 -DNDEBUG -D_WIN32_WINNT=0x0A00 -w"
CXX="python3 -m ziglang c++"
ZL="-DHWY_COMPILE_ONLY_STATIC -I$Z/source -I$Z/highway $(echo $Z/source/dsp/filter/iir_filter/coeff/*.cpp) $(echo $Z/highway/hwy/{aligned_allocator,abort,per_target,targets}.cc)"
mkdir -p build

plugin () {
  local out="build/WaveEQ.vst3/Contents/x86_64-win"; mkdir -p "$out"
  $CXX $WIN -mcpu=x86_64_v2 -shared -O2 -std=c++20 -I$S src/plugin.cpp $ZL \
    $S/base/source/{baseiids,fbuffer,fdebug,fobject,fstreamer,fstring,updatehandler}.cpp $S/base/thread/source/flock.cpp \
    $S/pluginterfaces/base/{conststringtable,coreiids,funknown,ustring}.cpp \
    $S/public.sdk/source/common/{commoniids,pluginview}.cpp $S/public.sdk/source/main/{dllmain,moduleinit,pluginfactory}.cpp \
    $S/public.sdk/source/vst/{vstinitiids,vstsinglecomponenteffect,vstparameters,vstbus,vstcomponentbase}.cpp \
    -lgdi32 -luser32 -lole32 -lshell32 -lcomdlg32 -lgdiplus -lversion -ladvapi32 -luuid -s -o build/WaveEQ.dll
  cp build/WaveEQ.dll "$out/WaveEQ.vst3"; echo "Built $out/WaveEQ.vst3"
}
host () {
  $CXX $WIN -O1 -std=c++17 -I$S tests/host_test.cpp $S/public.sdk/source/common/{memorystream,commoniids}.cpp \
    $S/public.sdk/source/vst/vstinitiids.cpp $S/pluginterfaces/base/{coreiids,funknown}.cpp \
    -luser32 -lgdi32 -lole32 -lshell32 -luuid -ladvapi32 -s -o build/host_test.exe; echo "Built build/host_test.exe"
}
case "${1:-plugin}" in
  plugin) plugin ;;
  host) host ;;
  test) $CXX -std=c++20 -O2 -w tests/engine_test.cpp $ZL -o build/engine_test; build/engine_test ;;
  package) plugin; python3 package.py ;;
  *) echo "Unknown step: $1"; exit 1 ;;
esac

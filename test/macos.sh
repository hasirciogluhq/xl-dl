#!/usr/bin/env bash
# The macOS tests in two halves, for when the newest xlc has no macOS build: any system builds the programs, a Mac runs them.
# On a Mac with a current xlc, test/run.sh does all of it.
#   test/macos.sh build <xlc> <stdlib dir> <out dir> [aarch64|x86_64]
#   test/macos.sh run <out dir>                                          (needs clang; prints one line for each test)
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
fixtures=$root/test/fixtures

build() {  # xlc std out cpu
  local xlc=$1 std=$2 out=$3 cpu=${4:-aarch64} o
  compile() {  # source output flags...
    local src=$1 name=$2; shift 2
    "$xlc" "$root/$src" -M "std=$std" --import std -DfeatureDefaultAllocator=true -M "github.com/hasirciogluhq/xl-dl=$root/src" \
      --allow W0301 "$o" "$@" -o "$out/$o/$name"
  }
  for o in -O0 -O2; do
    mkdir -p "$out/$o"
    compile test/fixtures/plugin.xl libplugin.dylib --emit=shared --target "$cpu-apple-darwin" &&
      compile test/fixtures/plugin.xl plugin.dll --emit=shared --target "$cpu-pc-windows-msvc" || return 1
    cp "$out/$o/libplugin.dylib" "$out/$o/libplugin.macho"
    for t in library needs; do
      compile "test/unit/$t.test.xl" "$t" --target "$cpu-apple-darwin" &&
        compile "test/unit/$t.test.xl" "$t-mapped" --target "$cpu-apple-darwin" -Dmapped=true || return 1
    done
    for t in pe macho; do compile "test/unit/$t.test.xl" "$t" --target "$cpu-apple-darwin" || return 1; done
  done
}

run() {  # out
  local out=$1 o t text failed=0
  export NO_COLOR=1
  for o in -O0 -O2; do
    cd "$out/$o" || return 1
    clang -O2 -dynamiclib "$fixtures/helper.c" -install_name @rpath/libhelper.dylib -o libhelper.dylib &&
      clang++ -O2 -std=c++17 -dynamiclib "$fixtures/needs.cc" libhelper.dylib -Wl,-rpath,@loader_path -o libneeds.dylib || return 1
    for t in library library-mapped needs needs-mapped pe macho; do
      chmod +x "$t"
      if text=$("./$t" 2>&1); then echo "ok   [$t $o]"; else echo "FAIL [$t $o] exit $?"; echo "$text" | tail -40; failed=1; fi
    done
    cd - >/dev/null || return 1
  done
  return $failed
}

command=${1:?build or run}; shift
out_absolute() { mkdir -p "$1" && (cd "$1" && pwd); }
case $command in
  build) build "$1" "$2" "$(out_absolute "$3")" "${4:-aarch64}" ;;
  run) run "$(out_absolute "$1")" ;;
  *) echo "build or run" >&2; exit 2 ;;
esac

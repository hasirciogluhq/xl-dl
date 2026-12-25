#!/usr/bin/env bash
# Builds the fixtures and runs every test at -O0 and -O2, the two in parallel. What runs depends on the host:
#   everywhere      test/unit/library.test.xl, through the system's loader and through xl-dl's own; examples/host.xl
#   everywhere      test/unit/pe.test.xl and macho.test.xl, which read a Windows and a macOS library
#   everywhere      test/fixtures/freestanding.xl, built for a kernel and as a Windows driver
#   Windows         test/unit/mapped.test.xl, with a C library (needs clang)
#   Linux, macOS    test/unit/needs.test.xl, with a C++ library, both ways (needs gcc or clang)
#   Linux           the C fixtures, damaged files, processes (needs gcc), and macOS and Windows libraries run through
#                   xl-dl/kernel/library (needs clang and ld64.lld)
#   Linux x86-64    the example kernel, booted in QEMU (built only when qemu-system-x86_64 is missing)
#   test/run.sh [xlc] [stdlib dir]        (defaults: $XLC, else `xlc` on PATH; $XLANG_STD)
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
# Git Bash on Windows: xlc is a Windows program and needs `D:/a/...`, not `/d/a/...`.
command -v cygpath >/dev/null 2>&1 && root=$(cygpath -m "$root")
xlc=${1:-${XLC:-xlc}}
std=${2:-${XLANG_STD:?the stdlib directory: test/run.sh <xlc> <std> or XLANG_STD}}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
fixtures=$root/test/fixtures
package=github.com/hasirciogluhq/xl-dl
export NO_COLOR=1

exe=; plugin=libplugin.so; linux=; mac=
cpu=$(uname -m | sed s/arm64/aarch64/)
case "$(uname -s)" in
  MINGW* | MSYS* | CYGWIN*) exe=.exe; plugin=plugin.dll ;;
  Darwin) plugin=libplugin.dylib; mac=1 ;;
  Linux) linux=1 ;;
esac

build() {  # source output flags...
  local src=$1 out=$2; shift 2
  "$xlc" "$src" -M "std=$std" --import std -DfeatureDefaultAllocator=true -M "$package=$root/src" --allow W0301 "$@" -o "$out"
}

# Runs a command, keeps its output, and prints `ok` or `FAIL` with it.
check() {  # name command...
  local name=$1 out rc; shift
  if out=$("$@" 2>&1); then echo "ok   [$name]"; else rc=$?; echo "FAIL [$name] (exit $rc)"; echo "$out" | tail -40; fi
}

unit() {  # test flags...
  local name=$1; shift
  build "$root/test/unit/$name.test.xl" "./$name$exe" "$@" && timeout 120 "./$name$exe"
}

host() { build "$root/examples/host.xl" "./host$exe" "$@" && "./host$exe" "$plugin" | grep -q 'add(2, 40) = 42'; }

pe() {
  [ -n "$exe" ] || build "$fixtures/plugin.xl" plugin.dll --emit=shared --target "$cpu-pc-windows-msvc" "$@" || return 1
  unit pe "$@"
}

macho() { build "$fixtures/plugin.xl" libplugin.macho --emit=shared --target "$cpu-apple-darwin" "$@" && unit macho "$@"; }

freestanding() {
  "$xlc" "$fixtures/freestanding.xl" -M "$package=$root/src" --target "$cpu-unknown-none" --link-arg -Wl,--image-base=0x10000000 "$@" -o freestanding &&
    "$xlc" "$fixtures/freestanding.xl" -M "$package=$root/src" --target "$cpu-pc-windows-msvc" --emit=driver "$@" -o freestanding.sys
}

machoFixtures() {  # one library with each kind of fixups
  local arch=${cpu/aarch64/arm64} lld
  lld=$(command -v ld64.lld || ls /usr/lib/llvm-*/bin/ld64.lld 2>/dev/null | tail -1)
  [ -n "$lld" ] || { echo "no ld64.lld (package lld)"; return 1; }
  clang -O2 --target="$arch-apple-macos12" -c "$fixtures/macho.c" -o macho.o || return 1
  local link="$lld -dylib -arch $arch -platform_version macos 12 12 -undefined dynamic_lookup -install_name libmacho.dylib macho.o"
  $link -fixup_chains -o libmacho_chained.dylib && $link -fixup_chains -init_offsets -o libmacho_offsets.dylib &&
    $link -no_fixup_chains -o libmacho_older.dylib
}

compile() {  # the C fixtures, once for both levels
  local shared="gcc -O2 -nostdlib -fno-stack-protector -fPIC"
  for f in native missing initial_exec linked_a linked_b; do $shared -shared "$fixtures/$f.c" -o "lib$f.so" || return 1; done
  $shared -shared "$fixtures/needs_b.c" liblinked_b.so -o libneeds_b.so && $shared -shared "$fixtures/needs_b.c" -Wl,--no-as-needed libmissing.so liblinked_b.so -o libnowhere.so &&
    gcc -O2 -fPIC -shared "$fixtures/helper.c" -Wl,-soname,libhelper.so -o libhelper.so &&
    g++ -O2 -fPIC -fno-gnu-unique -shared "$fixtures/needs.cc" -Wl,-rpath,\$ORIGIN -o libneeds.so libhelper.so || return 1
  $shared -shared -Wl,-z,pack-relative-relocs "$fixtures/native.c" -o libpacked.so &&
    $shared -pie -Wl,--no-dynamic-linker -Wl,--export-dynamic "$fixtures/linked.c" liblinked_a.so liblinked_b.so -o linked &&
    gcc -O2 -static -Wl,-Ttext-segment=0x20000000 "$fixtures/static.c" -o static &&
    gcc -O2 -static-pie "$fixtures/static.c" -o static_pie &&
    gcc -O2 "$fixtures/static.c" -o dynamic && machoFixtures
}

process() { build "$root/test/e2e/process.xl" ./process "$@" && timeout 60 ./process; }

# Injects payload.dll into a running target.exe and checks it is driven like a real load (see inject.test.xl). The payload
# links the static C runtime (/MT), so it has a TLS directory yet imports only kernel32 — a target with any runtime can hold
# it. Both fixtures are built with clang-cl; where it is not at hand the check is skipped, not failed. The test itself tells
# the target when to spawn a thread and when to stop, through files in this directory.
inject() {
  local flags="$*"
  command -v clang-cl >/dev/null || { echo "no clang-cl for the fixtures: skipped"; return 0; }
  if ! clang-cl /nologo /LD /MT "$fixtures/payload.c" /Fe:payload.dll >/dev/null 2>&1; then
    echo "payload build (clang-cl /MT) failed: skipped"; return 0
  fi
  clang-cl /nologo "$fixtures/target.c" /Fe:target.exe >/dev/null 2>&1 || return 1
  build "$root/test/unit/inject.test.xl" ./inject.exe $flags || return 1
  rm -f tg.pid tg.spawned go.spawn go.stop pl.attach pl.threads pl.tls_ok pl.detach
  ./target.exe & local target=$!
  timeout 60 ./inject.exe; local r=$?
  touch go.stop; wait "$target" 2>/dev/null
  return $r
}

kernel() {
  build "$fixtures/hello.xl" ./hello "$@" &&
    "$xlc" "$root/examples/kernel/kernel.xl" -M "$package=$root/src" --target x86_64-unknown-none --link-arg -Wl,--image-base=0x10000000 "$@" -o kernel || return 1
  command -v qemu-system-x86_64 >/dev/null || { echo "no qemu-system-x86_64: built, not booted" >&2; return 0; }
  tar --format=ustar -cf files.tar hello linked liblinked_a.so liblinked_b.so
  timeout 120 qemu-system-x86_64 -m 512 -kernel kernel -initrd files.tar -display none -serial stdio -no-reboot \
    -device isa-debug-exit,iobase=0xf4,iosize=4
  [ $? = 33 ]
}

level() {  # -O0 or -O2, in its own directory
  local o=$1
  cd "$work/$o" || return
  if ! build "$fixtures/plugin.xl" "$plugin" --emit=shared "$o"; then echo "FAIL [plugin $o]"; return; fi
  check "library $o" unit library "$o"
  check "host $o" host "$o"
  check "pe $o" pe "$o"
  check "macho $o" macho "$o"
  check "freestanding $o" freestanding "$o"
  [ -n "$linux" ] || check "library, mapped $o" unit library "$o" -Dmapped=true
  if [ -n "$mac" ]; then
    check "needs $o" unit needs "$o"
    check "needs, mapped $o" unit needs "$o" -Dmapped=true
  fi
  [ -n "$exe" ] && check "mapped $o" unit mapped "$o"
  [ -n "$linux" ] || return
  check "threads $o" unit threads "$o"
  check "foreign $o" unit foreign "$o"
  check "broken $o" unit broken "$o"
  check "process $o" process "$o"
  [ "$(uname -m)" = x86_64 ] && check "kernel $o" kernel "$o"
  check "library, dlopen $o" unit library "$o" --crt=dynamic -DxlDlSystem=true
  check "threads, dlopen $o" unit threads "$o" --crt=dynamic -DxlDlSystem=true
  check "needs, dlopen $o" unit needs "$o" --crt=dynamic -DxlDlSystem=true
  for t in library threads needs; do
    check "$t, mapped with libc $o" unit $t "$o" --crt=dynamic -DxlDlSystem=true -Dmapped=true
  done
}

mkdir "$work/-O0" "$work/-O2" "$work/c"
if [ -n "$linux" ]; then
  (cd "$work/c" && compile) || { echo "FAIL [C fixtures]"; exit 1; }
  cp "$work/c"/* "$work/-O0"; cp "$work/c"/* "$work/-O2"
fi
if [ -n "$mac" ]; then
  clang -O2 -dynamiclib "$fixtures/helper.c" -install_name @rpath/libhelper.dylib -o "$work/-O0/libhelper.dylib" &&
    clang++ -O2 -std=c++17 -dynamiclib "$fixtures/needs.cc" "$work/-O0/libhelper.dylib" -Wl,-rpath,@loader_path -o "$work/-O0/libneeds.dylib" ||
    { echo "FAIL [C fixtures]"; exit 1; }
  cp "$work/-O0"/*.dylib "$work/-O2"
fi
if [ -n "$exe" ]; then
  (cd "$work/-O0" && mkdir beside && clang -O2 -shared "$fixtures/windows.c" -o native.dll && clang -O2 -shared "$fixtures/shared.c" -o shared.dll &&
    clang -O2 -shared "$fixtures/user.c" -L. -lshared -o beside/user.dll && cp shared.dll beside) || { echo "FAIL [C fixtures]"; exit 1; }
  cp -r "$work/-O0"/* "$work/-O2"
fi
for o in -O0 -O2; do level $o >"$work/$o.log" 2>&1 & done
wait
# Injection builds heavy fixtures and spawns threads in a target process; run it after the parallel tests, serially, so it
# never races the timing-sensitive in-process mapped thread tests.
if [ -n "$exe" ]; then
  for o in -O0 -O2; do ( cd "$work/$o" && check "inject $o" inject "$o" ) >>"$work/$o.log" 2>&1; done
fi
cat "$work/-O0.log" "$work/-O2.log"
passed=$(cat "$work"/-O?.log | grep -c '^ok ')
if grep -q '^FAIL' "$work"/-O?.log || [ "$passed" = 0 ]; then echo "failed"; exit 1; fi
echo "$passed passed"

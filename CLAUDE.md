# xl-dl

Loading code at run time: shared libraries into a program, programs into user space from a kernel.

## Rules

- Repo content is English. User chat is Turkish.
- Never add `Co-Authored-By` trailers or any AI attribution to commits, pull requests or files.
- Conventional Commits. release-please makes the releases; never edit `CHANGELOG.md` or
  `.release-please-manifest.json`, or push a version tag, by hand.
- `src/elf/` and `src/kernel/` import no stdlib, allocate nothing and make no system call: kernels use them.
- The file being loaded is untrusted in `src/elf/`: check every offset against the file (`inside`, `view`) and every
  relocation target against the writable segments. A new table gets its check in `parseDynamic`.
- The same holds for `src/pe/`: read a table of the copy through `bytesAt`, never by a bare offset. It makes no system call,
  so its tests run on every OS.
- `openMapped` on Windows touches no private data of the OS loader (no TEB, no ntdll lists); what needs the loader goes
  through the companion DLL.
- Scope: the program's own process, or a process the kernel creates. No code injection into other running
  processes, and no way around the signature policy of an OS.
- The README tables match `src/` in the same change.

## Test

`test/run.sh <xlc> <stdlib dir>` is what CI runs. arm64 on an x86-64 host: build with
`--target aarch64-unknown-linux-gnu`, run with `qemu-aarch64-static`. Windows: build with
`--target x86_64-pc-windows-msvc`, run with Wine; build `native.dll` for `mapped.test.xl` with
`clang --target=x86_64-w64-windows-gnu -fms-extensions -O2 -shared -fuse-ld=lld test/fixtures/windows.c`.

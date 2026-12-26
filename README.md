# xl-dl

Loading code at run time, for [xlang](https://github.com/hasirciogluhq/xlang).

- **In a program:** open a shared library (`.so`, `.dylib`, `.dll`) from a file or from memory, find its
  symbols, call them. One API on Linux, macOS and Windows.
- **In a kernel:** load a program and its libraries into the user space of a process the kernel creates:
  map, relocate, link, thread-local storage, stack, entry point. No OS, no allocator, no stdlib.

Both halves share the readers of ELF, PE and Mach-O files, written in xlang. In a program they use the memory functions of the OS, in a
kernel those of the kernel.

## Install

```bash
xl pkg install github.com/hasirciogluhq/xl-dl
```

Tested with xlc 1.0.0-rc.21 and std 1.11.0. xlc 1.0.0-rc.17 is too old for arm64.

## In a program

```xlang
from "std" import Result, println
from "github.com/hasirciogluhq/xl-dl" import open, Args, LoadError

@entry fn main() -> i32 {
    switch open("plugins/libmath.so") {
        case Result.Err(error) {
            println("cannot load it: {}", &error.message)
            return 1
        }
        case Result.Ok(library) {
            local add = library.symbol("add").unwrap()
            println("{}", add.call(2, 40) as i32)

            local x = Args()
            x.f64(2.0)
            local root = library.symbol("squareRoot").unwrap()
            println("{}", root.invokeF64(&x))
            return 0                        // the library is unloaded here
        }
    }
}
```

A plugin is an xlang file with `export(c)` functions, built with `xlc plugin.xl --emit=shared`, or a
library in C or any other language.

| Name | Content |
| --- | --- |
| `open(path) -> Result<Library, LoadError>` | Loads a file. Always a path, never a search. |
| `openMemory(bytes)` | Loads a library whose file is in memory. |
| `openSystem(name)` | Loads a library of the system by name (`user32.dll`, `libm.so.6`). |
| `openMapped(path)`, `openMappedMemory(bytes)` | Loads with xl-dl's own loader (see below). |
| `Library.symbol(name) -> Result<Symbol, LoadError>`, `has(name)` | Finds a function or a variable. |
| `Library.close()` | Unloads now; dropping the `Library` does the same. |
| `Symbol.address` | Where it is. |
| `Symbol.call(a, b, ...) -> u64` | Calls it with up to four whole numbers or pointers. |
| `Args` with `word`, `f64`, `f32`; `Symbol.invoke`, `invokeF64`, `invokeF32` | Any mix of up to eight arguments. |
| `threadDone()` | Call it at the end of a thread that used a library (see thread-local variables). |
| `fileName(name)` | `libname.so`, `libname.dylib` or `name.dll`. |
| `LoadError` | `kind`, the OS error `code`, `message`. |

Use `call` or `Args`, not a cast to `fn(...)`: such a value is called with xlang's own convention, which
differs from C's on Windows and for every float.

### Two ways to load

Both exist on every OS, give the same `Library`, and pass the same tests.

| | `open`, `openMemory` | `openMapped`, `openMappedMemory` |
| --- | --- | --- |
| Who loads | the loader of the OS | xl-dl: it maps, relocates and links the file itself |
| Windows | `LoadLibraryEx` | `VirtualAlloc` and `VirtualProtect` |
| macOS | `dlopen` | `mmap` and `mprotect` |
| Linux, `--crt=dynamic -DxlDlSystem=true` | `dlopen` | `mmap` and `mprotect` |
| Linux, default (no C library) | the same as `openMapped`: such a program has no loader | `mmap` and `mprotect` |

`openMemory` goes through a private temporary file on Windows and macOS and `memfd_create` on Linux; `openMappedMemory`
needs no file for the library.

What a library depends on is loaded by the OS in both ways, so it is shared with the rest of the program. Only a Linux
program without a C library has nobody to ask: there the dependencies are mapped too, from files beside the library, and
none of them may need libc. That covers `xlc --emit=shared`, and C built with `-nostdlib -fno-stack-protector`. For
anything else build the program with `--crt=dynamic -DxlDlSystem=true`.

### Mapping

Initializers and finalizers, thread-local variables, C++ objects per thread, and exceptions work in a mapped library, with
these differences:

| OS | What to know |
| --- | --- |
| Windows | Thread-local variables and `DllMain` calls come from a tiny companion DLL that xl-dl makes and Windows loads, so nothing depends on private parts of the OS. C++ exceptions of the Microsoft runtime cannot be caught inside a mapped library; `__try` and xlang's `try` can. A library without relocations loads only while the address it was linked for is free. |
| macOS | C++ exceptions inside a mapped library need macOS 14. Libraries with Objective-C or Swift classes, and arm64e ones, are refused. |
| Linux | A library must be compiled with `-fPIC` and without `-ftls-model=initial-exec`. |

The OS has the last word, and a refusal is a `LoadError`, not something xl-dl works around:

- **Windows:** where a policy forbids unsigned libraries, Windows refuses the companion.
- **macOS:** a program signed with the hardened runtime needs the entitlement
  `com.apple.security.cs.allow-unsigned-executable-memory`.
- **Linux:** SELinux can forbid making written memory executable (`execmod`, `execmem`).

Prefer `open` unless you need the other. The OS does not know a mapped library: `GetModuleHandle` and `dladdr` do not find it,
debuggers show no symbols, and antivirus programs may object.

### Thread-local variables

They work everywhere, both ways, with a value for each thread. Two things to know on Linux:

- Without a C library, call `threadDone()` at the end of each thread that used a library. Thread ids are
  used again, and without the call a new thread could find the values of an old one.
- With `--crt=dynamic`, start threads that enter C code with `pthread_create`. `std/thread` does not set up
  the C library's storage, so all of its threads share that of the first one.

### Into another process (Windows)

```xlang
from "github.com/hasirciogluhq/xl-dl/inject" import openInto

switch openInto(pid, "plugin.dll") {
    case Result.Ok(injected) { /* injected.base, injected.symbol("name") -> address in the target */ }
    case Result.Err(error) { /* the DLL was not loaded */ }
}
```

`openInto(pid, path)` maps a DLL into another running process the caller may open, with xl-dl's own loader over
`VirtualAllocEx`, and then has the target's own loader drive it exactly as a real load would — so thread-local variables
get a block in every thread, present and future, and `DllMain` gets every notification. It returns an `Injected`, not a
`Library`: the DLL is in another process, so `Injected.symbol(name)` gives the address **in that process**, and there is
no `call`. `Injected.close()` detaches the DLL (in every thread) and frees it.

| Name | Content |
| --- | --- |
| `openInto(pid, path) -> Result<Injected, LoadError>` | Maps the DLL into process `pid`. |
| `Injected.base`, `symbol(name) -> u64`, `has(name)` | Where it is, and the address of a symbol in the target (0 when there is none). |
| `Injected.close()` | Runs detach in every thread and frees it; dropping the `Injected` does the same. |

How, and what it does not do:

- Like `openMapped` in this program, the full behaviour of the OS loader — a thread-local block in every thread and a
  `DllMain` call for the process and for every thread — comes from a small companion DLL that the target loads in the
  usual way. The companion's entry point, called by the target's loader, drives the injected DLL's TLS callbacks and
  `DllMain`. The DLL's own imports, relocations and exception table are set up directly.
- Every library the DLL depends on must be loadable in the target. A dependency the target lacks is loaded there first,
  but names that resolve through the API set schema (`api-ms-win-crt-*`, the UCRT) are not followed, so a DLL built
  against the C runtime must be injected into a process that has the same runtime, or be linked with the static runtime.
- x86-64 only. The target is one process the caller already has the right to open; there is no way around a signature policy.

## In a kernel

```xlang
import * from "github.com/hasirciogluhq/xl-dl/kernel"

fn execute(file: *u8, size: u64, space: *ProcessSpace) -> Fault {
    local program = emptyImage()
    local fault = parse(file, size, &program)
    if fault != Fault.None { return fault }
    local images: [*Image; 1] = [&program]
    local plan = newPlan(&images[0], 1, STACK_TOP, STACK_SIZE)
    plan.random = randomBytes()
    local start = Start { }
    fault = setup(*space, &plan, &start)
    if fault == Fault.None { enterUserMode(start.entry, start.stack, start.threadPointer) }
    return fault
}
```

The kernel implements the interface `Space` over its page tables: `pageSize`, `reserve`, `write`, `read` and
`protect`. `setup` does the rest, in the way the file asks for:

- **A static program** is mapped and entered.
- **A program that names an interpreter** (`interpreterPath`, such as `ld-linux-x86-64.so.2`): the kernel parses
  that file too and sets `plan.interpreter`. Programs built against glibc run this way.
- **A program and its libraries** in `plan.images`: the kernel links them itself. A small page of code in the
  process runs the initializers in user mode, last library first, and then the program. Each new thread gets
  its thread-local block from `addThread`.

The stack holds the arguments, the environment and the auxiliary vector, as on Linux. Code and data are never
writable and executable at once, and a file that asks for that is refused. The file is not trusted: every
offset is checked, and the tests load tens of thousands of damaged files.

### Windows and macOS libraries

`xl-dl/kernel/library` maps a DLL or a dylib through the same `Space`:

```xlang
from "github.com/hasirciogluhq/xl-dl/kernel/library" import newLoad, mapPe
from "github.com/hasirciogluhq/xl-dl/pe" import emptyPe, PeFault

local load = newLoad(work, workSize)        // kernel memory for the finished image
local image = emptyPe()
local fault = mapPe(*space, file, size, &load, modules, &image)
```

`mapMach` does it for macOS. The kernel says where imports are (`Modules`, `Symbols`) and gives the thread-local slot or
function. No code of the library runs in the kernel: the process calls the entry point or the initializers itself.
The code also builds in a Windows driver (`xlc --emit=driver`). There the driver brings its own `Space` over the kernel's
memory functions, for the process that made the system call. [examples/driver](examples/driver) does this; it has run on
x86-64 Windows with test signing, with a DLL that has thread-local variables.

xlc cannot build Linux kernel modules or macOS kernel extensions, so there is no way to use xl-dl in those.

[examples/kernel/kernel.xl](examples/kernel/kernel.xl) is a complete x86-64 kernel that does this in QEMU:
page tables, user mode, system calls, and processes that end.

`Space` stands for a process that has not run yet or is stopped. On arm64 the kernel's `protect` must also
clean the data cache and drop the instruction cache of pages that become executable.

## Limits

- xl-dl loads into its own process, into a process its kernel creates, or, with `openInto` on Windows, into another
  running process the caller may open.
- x86-64 and arm64, 64-bit little-endian. `openInto` is x86-64 only.
- In a kernel, indirect functions (`STT_GNU_IFUNC`) of linked libraries are refused, since they would run code
  of the process, and the finalizers of linked libraries do not run.
- An image's own definition of a symbol wins over one of the program.
- The macOS tests pass on Apple silicon; on an Intel Mac they have not run. CI only builds the macOS part for now, and
  `test/macos.sh` runs its tests by hand.

## Layout

| Path | Content |
| --- | --- |
| `src/index.xl` | The package entry for programs |
| `src/core/` | Byte reads, the `Space` interface, `check!` |
| `src/format/` | Reads and checks files: `elf/`, `pe/`, `macho/` |
| `src/link/` | Places an image in a `Space` and relocates it |
| `src/elf/`, `src/pe/`, `src/macho/` | The public entries `xl-dl/elf`, `/pe`, `/macho` |
| `src/kernel/` | The entries for kernels: `index.xl` (programs), `library.xl` (Windows and macOS libraries) |
| `src/runtime/` | `Library`, calls with the C convention, `LoadError`; `os/` has one loader per system, `tls/` thread-local storage |
| `src/inject/` | `openInto` |
| `examples/` | `host.xl` loads a plugin, `kernel/kernel.xl` is a kernel, `driver/` a Windows driver that maps a DLL |

`core`, `format`, `link` and `kernel` use no stdlib, allocate nothing and make no system call.
| `test/` | `unit/`, `e2e/process.xl` (starts glibc programs through `setup`), `fixtures/` |

## Test

```bash
test/run.sh [xlc] [stdlib dir]
```

On Windows it needs `clang`; on Linux `gcc`, `clang` and `ld64.lld`, and `qemu-system-x86_64` to boot the kernel.

## Releases

[release-please](https://github.com/googleapis/release-please) makes the releases from the
[Conventional Commits](https://www.conventionalcommits.org/) on `main`.

## License

[Apache License, Version 2.0](LICENSE)

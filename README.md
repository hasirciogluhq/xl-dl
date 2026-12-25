# xl-dl

Loading code at run time, for [xlang](https://github.com/hasirciogluhq/xlang).

- **In a program:** open a shared library (`.so`, `.dylib`, `.dll`) from a file or from memory, find its
  symbols, call them. One API on Linux, macOS and Windows.
- **In a kernel:** load a program and its libraries into the user space of a process the kernel creates:
  map, relocate, link, thread-local storage, stack, entry point. No OS, no allocator, no stdlib.

Both halves share one ELF loader written in xlang.

## Install

```bash
xl pkg install github.com/hasirciogluhq/xl-dl
```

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
| `openMapped(path)`, `openMappedMemory(bytes)` | Loads with xl-dl's own loader, on Windows too (see below). |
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

### What does the loading

| Program | `open` | `openMemory` |
| --- | --- | --- |
| Windows | `LoadLibraryEx` | a private temporary file, removed with the library |
| macOS | `dlopen` | a private temporary file, removed at once |
| Linux, `--crt=dynamic -DxlDlSystem=true` | `dlopen` | `memfd_create` and `dlopen` |
| Linux, default (no C library) | xl-dl maps the file itself | the same |

A default Linux program has no dynamic loader, so xl-dl is one. It takes libraries that need no other
library: those of `xlc --emit=shared`, and C built with `-nostdlib -fno-stack-protector`. For anything that
needs libc, build the program with `--crt=dynamic -DxlDlSystem=true`.

### Mapping on Windows

`openMapped` and `openMappedMemory` do the work of `LoadLibrary` in xl-dl: they copy the sections, relocate, bind the
imports, register the exception table and set the access of each page. Thread-local variables and `DllMain` work as
usual, for threads old and new. For these xl-dl makes a tiny companion DLL with room for the library's variables and
lets Windows load it, so nothing depends on private parts of the OS. Where a policy forbids unsigned libraries, Windows
refuses the companion and the call fails.

Prefer `open` unless you need this. Windows does not know a mapped library: it is not in the module list,
`GetModuleHandle` does not find it, debuggers show no symbols, antivirus programs may object, and C++ exceptions
of the Microsoft runtime cannot be caught inside it (`__try` and xlang's `try` can). On Linux without a C library
the two functions are the same as `open` and `openMemory`; elsewhere they return `Unsupported`.

### Thread-local variables

They work everywhere, with a value for each thread. Two things to know on Linux:

- Without a C library, call `threadDone()` at the end of each thread that used a library. Thread ids are
  used again, and without the call a new thread could find the values of an old one.
- With `--crt=dynamic`, start threads that enter C code with `pthread_create`. `std/thread` does not set up
  the C library's storage, so all of its threads share that of the first one.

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

[examples/kernel/kernel.xl](examples/kernel/kernel.xl) is a complete x86-64 kernel that does this in QEMU:
page tables, user mode, system calls, and processes that end.

`Space` stands for a process that has not run yet or is stopped. On arm64 the kernel's `protect` must also
clean the data cache and drop the instruction cache of pages that become executable.

## Limits

- xl-dl loads into its own process, or into a process its kernel creates. It has no functions that put code
  into another running process. `open` uses the OS loader wherever there is one, and `openMapped` needs its
  consent, so signature policies apply.
- The ELF loader is for x86-64 and arm64, 64-bit little-endian.
- In a kernel, indirect functions (`STT_GNU_IFUNC`) of linked libraries are refused, since they would run code
  of the process, and the finalizers of linked libraries do not run.
- An image's own definition of a symbol wins over one of the program.
- macOS is compiled in CI but not run for now.

## Layout

| Path | Content |
| --- | --- |
| `src/index.xl` | The package entry for programs |
| `src/library.xl`, `src/call.xl`, `src/error.xl` | `Library`, calls with the C convention, `LoadError` |
| `src/system/` | One loader per system: `windows` with `mapped_windows` and `companion`, `dlopen`, `mapped` with `threads`; `private` temporary files |
| `src/pe/image.xl` | Reads and relocates Windows libraries |
| `src/elf/` | The ELF loader: `format`, `image` (parsing), `symbols`, `load`, `threads` |
| `src/kernel/index.xl` | The package entry for kernels |
| `examples/` | `host.xl` loads a plugin, `kernel/kernel.xl` is the kernel |
| `test/` | `unit/`, `e2e/process.xl` (starts glibc programs through `setup`), `fixtures/` |

## Test

```bash
test/run.sh [xlc] [stdlib dir]
```

On Windows it needs `clang`; on Linux `gcc`, and `qemu-system-x86_64` to boot the kernel.

## Releases

[release-please](https://github.com/googleapis/release-please) makes the releases from the
[Conventional Commits](https://www.conventionalcommits.org/) on `main`.

## License

[Apache License, Version 2.0](LICENSE)

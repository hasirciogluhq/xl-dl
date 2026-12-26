# Changelog

## [0.5.0](https://github.com/hasirciogluhq/xl-dl/compare/v0.4.0...v0.5.0) (2026-12-26)


### ⚠ BREAKING CHANGES

* internal import paths such as pe/image and elf/load are gone; use the elf, pe, macho, kernel, kernel/library and inject facades.

### Features

* split the sources into layers, add elf, pe and macho APIs and a driver example ([#14](https://github.com/hasirciogluhq/xl-dl/issues/14)) ([2c44f77](https://github.com/hasirciogluhq/xl-dl/commit/2c44f77a0d407904c7ff33f17acfad5c9fa9892a))

## [0.4.0](https://github.com/hasirciogluhq/xl-dl/compare/v0.3.1...v0.4.0) (2026-12-25)


### Features

* **windows:** inject a DLL into another running process ([#11](https://github.com/hasirciogluhq/xl-dl/issues/11)) ([5e43b96](https://github.com/hasirciogluhq/xl-dl/commit/5e43b968674a6e240b2e0f6649dc0b83e21d3fdb))


### Bug Fixes

* **windows:** catch panics of std 1.11 inside mapped libraries ([5e43b96](https://github.com/hasirciogluhq/xl-dl/commit/5e43b968674a6e240b2e0f6649dc0b83e21d3fdb))

## [0.3.1](https://github.com/hasirciogluhq/xl-dl/compare/v0.3.0...v0.3.1) (2026-12-25)


### Bug Fixes

* keep the arguments of a call for the next one ([9b3e5fb](https://github.com/hasirciogluhq/xl-dl/commit/9b3e5fba0bfacfc0deefebe1af108b28ec544b0f))
* **pe:** limit the work a damaged import table can cause ([808d3cc](https://github.com/hasirciogluhq/xl-dl/commit/808d3cc0814864d586cdbe35f59bed50e56a5ce4))
* **windows:** share loaded dependencies, load files without an extension or relocations, report read errors ([3834ca7](https://github.com/hasirciogluhq/xl-dl/commit/3834ca703e8833380777b0c4489a8f76f1f07298))

## [0.3.0](https://github.com/hasirciogluhq/xl-dl/compare/v0.2.0...v0.3.0) (2026-12-25)


### Features

* **linux:** map libraries that need the C library, and map in programs that have one ([9f25813](https://github.com/hasirciogluhq/xl-dl/commit/9f258139d73fe174f5026c879a9c56f678c43225))
* **macos:** map libraries with xl-dl's own Mach-O loader ([93439da](https://github.com/hasirciogluhq/xl-dl/commit/93439da0f0e7b62cc6743dad4d02d791d4a099a3))

## [0.2.0](https://github.com/hasirciogluhq/xl-dl/compare/v0.1.0...v0.2.0) (2026-12-25)


### Features

* **windows:** map libraries without LoadLibrary, with thread-local variables ([aa74e04](https://github.com/hasirciogluhq/xl-dl/commit/aa74e0449197d0b9a390bd4769ceb1802b8776db))


### Bug Fixes

* **windows:** give the companion an import, so that Windows assigns its slot ([2b052e9](https://github.com/hasirciogluhq/xl-dl/commit/2b052e9a1f61f7b3bb37149253e0b6a58e68a84b))

## 0.1.0 (2026-12-25)


### Features

* **elf:** parse, map, relocate and link ELF images without a stdlib ([2df1905](https://github.com/hasirciogluhq/xl-dl/commit/2df19058e3d636328f75a3bd63c9d75a38b67783))
* **kernel:** load programs and their libraries into user space ([60f17df](https://github.com/hasirciogluhq/xl-dl/commit/60f17df42f83d77486f6bf7dc430f40f5fbf1b86))
* load shared libraries from files and memory ([b7c14fc](https://github.com/hasirciogluhq/xl-dl/commit/b7c14fcac976c30367947bc054a79afae0a756cb))

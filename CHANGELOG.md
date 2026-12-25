# Changelog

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

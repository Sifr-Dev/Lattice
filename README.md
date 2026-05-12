# Lattice

**A study of a free-list allocator in C11, explicitly not production software.**

[![C](https://img.shields.io/badge/C-C11-00599c?style=for-the-badge&logo=c&logoColor=white&labelColor=1b1f27)](https://en.wikipedia.org/wiki/C11_(C_standard_revision))
[![CI](https://github.com/Sifr-Dev/Lattice/actions/workflows/ci.yml/badge.svg)](https://github.com/Sifr-Dev/Lattice/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/LICENSE-MIT-2ea043?style=for-the-badge&labelColor=1b1f27)](LICENSE)

[English](README.md) | [العربية](README.ar.md)

## What it is

Lattice is a teaching `malloc` in C11. It uses `sbrk(2)` and an address-ordered
free list with first-fit allocation, block splitting and merging of neighbours.
It exists to show allocator invariants, alignment, corruption detection and
sanitizer behaviour in code you can read and test.

**It is not production software** and not a drop-in replacement for your C
library. The library installs as `liblattice.a` behind the public header
`lattice.h`, and the allocation entry points are `lattice_malloc`,
`lattice_free`, `lattice_calloc` and `lattice_realloc`.

Requires a C11 compiler, GNU Make and a POSIX system (tested on Linux).

## Quick start

```sh
git clone https://github.com/Sifr-Dev/Lattice.git
cd Lattice
make
make test
```

Sanitizer builds and installing the library are in
[docs/BUILDING.md](docs/BUILDING.md).

Main limits: one global lock, O(number of blocks) per call, memory is never
returned to the OS, and `sbrk` is process-wide so do not mix it with another
allocator. Corruption checks are debugging aids, not a security boundary.

## Current capabilities

- **First-fit allocation with splitting, bidirectional coalescing and realloc
  growth into a free successor.**
- **Aligned blocks and exact requested-size tracking**, with overflow checks and
  `ENOMEM`/`ENOTSUP` failure paths.
- **Raw and synchronized invariant checks** over the whole heap.
- **Deterministic randomized differential model** against a reference model
  across three seeds and 12,000 operations each.
- **Concurrency stress test**: eight threads times 5,000 deterministic
  operations, with a thread continuously checking global invariants.
- **Corruption subprocesses** that require `SIGABRT` for double free, realloc
  after free, interior and foreign pointers, bad magic, bad size, bad link, bad
  requested size, and corruption during allocation.
- **Static library and install target**, with an installed-consumer check.
- **Sanitizer targets** for AddressSanitizer, UndefinedBehaviorSanitizer and
  optional ThreadSanitizer.

The code and test behind each item are listed in
[docs/ENGINEERING.md](docs/ENGINEERING.md).

## Verification

On my machine (Linux x86-64, GCC 16.2.1):

```sh
make clean
make CC=gcc test
```

All six test executables passed: unit tests, raw and synchronized invariants,
three deterministic model seeds with 12,000 operations each, the eight-thread
concurrency stress, nine corruption cases requiring `SIGABRT`, and the
deterministic 1,000-block stress test. `make CC=clang sanitize` also passed with
Clang 23.1.5 (AddressSanitizer with leak checking and UndefinedBehaviorSanitizer).
ThreadSanitizer was not run in this pass. The per-test detail and the
architecture are in [docs/ENGINEERING.md](docs/ENGINEERING.md).

## Benchmarks

No benchmark is published. Allocation and free are O(number of blocks); the
project makes no throughput claim and is not intended for performance work.

## Limitations

- One global mutex; allocation and free scale poorly and are O(number of blocks).
- The heap is never returned to the OS.
- `sbrk` changes process-global state. Do not mix this allocator with another
  allocator or runtime that moves the program break.
- Metadata checks are best-effort debugging aids, not a security boundary.
  Aligned interior pointers and plausible header corruption can evade them.
- Detected corruption aborts immediately; it is not recoverable.
- Not async-signal-safe, fork-safe in a multithreaded process, or
  cancellation-safe.
- No hardened free-list metadata encoding, guard pages, quarantine or
  use-after-free protection.
- The zero-size and invalid-pointer semantics are deliberate and need not match
  every libc.
- The development API and layout are `0.x`; binary stability is not promised.

## What it does not do

Lattice does not provide per-thread caches or size-class bins, guard pages,
quarantine, heap return to the OS, a reproducible benchmark against the system
allocator, or a stable ABI beyond the educational one.

## License

MIT; see [LICENSE](LICENSE).

# Building and installing

**English** | [العربية](ar/BUILDING.md)

## Requirements

- A C11 compiler. The recorded builds use GCC 16.2.1 and Clang 23.1.5.
- GNU Make.
- POSIX threads, `fork` and `waitpid` for the concurrency and corruption tests.
- A POSIX system. The heap uses `sbrk(2)`, so there is no native Windows path.

## Targets

```sh
make                 # test executables and build/liblattice.a
make test            # build and run the full suite
make example         # build and run examples/demo.c
make bench           # build and run the Lattice and libc benchmarks
make asan            # AddressSanitizer build and test run
make ubsan           # UndefinedBehaviorSanitizer build and test run
make sanitize        # asan and ubsan
make tsan            # ThreadSanitizer, where the platform supports it
```

The Makefile compiles with `-std=c11`, `-Wall -Wextra -Wpedantic -Werror`, conversion warnings, shadow warnings, strict prototypes and the other flags in `WARNINGS`. A warning fails the build.

Sanitizer binaries live under `build/asan`, `build/ubsan` and `build/tsan`. Switch compilers after `make clean`; objects from GCC and Clang are not mixed.

The AddressSanitizer run skips the address-space exhaustion case in `test_adversarial` because `RLIMIT_AS` conflicts with the sanitizer shadow mapping. The case runs in the normal and UndefinedBehaviorSanitizer builds.

## Benchmark

```sh
make bench
```

This builds `build/bench_lattice` and `build/bench_libc` from the same `src/bench.c` and runs both. The workload, the raw output and the measurement limits are in [benchmarks.md](benchmarks.md).

## Test detail

The case inventory, the sanitizer results and the install check are in [verification.md](verification.md). The allocator design is in [architecture.md](architecture.md), and the production limits are in [limits.md](limits.md).

## Install

```sh
make DESTDIR=/tmp/lattice-package PREFIX=/usr install
sh tests/install-check.sh
make uninstall
```

The installed header is `lattice.h`, the archive is `liblattice.a`, and the allocation symbols are `lattice_*`. `make uninstall` removes the archive, the header and the licence.

Consumers must link with `-pthread` because the library uses `pthread_mutex_t` internally.

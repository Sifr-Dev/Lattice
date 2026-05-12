# Engineering notes

## Layout

```text
src/malloc.c        allocator implementation and public lattice_* API
src/lattice.h       installed public header
src/test_malloc.c   unit and API-semantics tests
src/test_invariants.c  raw and synchronized heap invariants
src/test_model.c    randomized differential model
src/test_threads.c  concurrency stress and invariant observer
src/test_corruption.c  forked corruption cases
src/stress_test.c   deterministic 1,000-block stress
tests/install-check.sh  installed-header and archive consumer check
Makefile            build, test, sanitizer, install and uninstall targets
```

## Where each claim is checked

| Capability | Code | Test |
|---|---|---|
| first-fit allocation, splitting, coalescing, realloc growth | `src/malloc.c` | `build/test_malloc` |
| alignment and exact size tracking | `src/malloc.c`, `src/lattice.h` | `build/test_malloc` (`splitting and realloc NULL/zero semantics`) |
| raw and synchronized invariants | `src/test_invariants.c` | `build/test_invariants` |
| differential model | `src/test_model.c` | `build/test_model` |
| concurrency stress | `src/test_threads.c` | `build/test_threads` |
| corruption aborts | `src/test_corruption.c` | `build/test_corruption` |
| static library and install check | `Makefile`, `tests/install-check.sh` | `make`, then `sh tests/install-check.sh` |
| sanitizer targets | `Makefile` | `make asan`, `make ubsan`, `make tsan` |

## Verification run

On my machine (Linux x86-64, GCC 16.2.1):

```sh
make clean
make CC=gcc test
```

All six test executables passed: unit tests, raw and synchronized invariants,
three deterministic model seeds with 12,000 operations each, the eight-thread
concurrency stress, nine corruption cases requiring `SIGABRT`, and the
deterministic 1,000-block stress test.

`make CC=clang sanitize` also passed with Clang 23.1.5, covering
AddressSanitizer with leak checking and UndefinedBehaviorSanitizer.
ThreadSanitizer was not run in this pass.

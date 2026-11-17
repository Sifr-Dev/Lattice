# Verification

**English** | [العربية](ar/verification.md)

The suite is built by the `Makefile` and run with `make test`. Each executable returns non-zero on failure and prints one line per case. The commands below were run on the machine described in `docs/benchmarks.md`.

## Test inventory

| Executable | Cases | What it checks |
|---|---:|---|
| `build/test_malloc` | 7 | Alignment, bidirectional coalescing, zero sizes, overflow, calloc zeroing, all realloc paths, external `sbrk` discontinuity, split and NULL/zero semantics |
| `build/test_invariants` | 1 | Raw list walk and synchronized invariant check after every transition |
| `build/test_model` | 3 | Deterministic randomized differential model, three seeds, 12,000 operations per seed |
| `build/test_threads` | 1 | Eight threads times 5,000 deterministic operations, with continuous global invariant checks |
| `build/test_corruption` | 9 | Forked death tests that require `SIGABRT` |
| `build/test_adversarial` | 10 | 512-size allocation sweep, both-neighbour coalescing, 600 split boundaries, realloc grow/shrink/move, calloc and NULL semantics, size overflow, full-heap collapse, address-space exhaustion, double-free detection, stale-free limitation |
| `build/stress_test` | 1 | 1,000 blocks with deterministic reuse and payload verification |

Total: 32 named cases across seven executables. Thirty-one cases verify behavior that must hold. The tenth adversarial case records the stale-free limitation and reports `CONFIRMED undetected`; it is a documented property of the design, not a detection.

The adversarial binary performs 7,222 checks in the normal and UndefinedBehaviorSanitizer builds. The AddressSanitizer build performs 7,219 because the exhaustion case is skipped.

## Normal build

```sh
make clean all test example build/bench_lattice build/bench_libc
```

Result: all seven test executables exited successfully, the example printed `heap valid: yes`, and both benchmark binaries built without warnings. The compiler is GCC 16.2.1 with the warning set from the `Makefile`, including `-Werror`, `-Wconversion` and `-Wsign-conversion`.

Key output:

```text
==> build/test_model
model seed=0x00000001 operations=12000: PASS
model seed=0xc0ffee11 operations=12000: PASS
model seed=0xdeadbeef operations=12000: PASS
==> build/test_threads
concurrency: 8 threads x 5000 deterministic operations: PASS
==> build/test_corruption
all explicit corruption tests passed
==> build/test_adversarial
7222 checks across 10 cases passed
==> build/stress_test
1000 blocks, deterministic reuse and payload verification: PASS
```

## AddressSanitizer

```sh
make CC=gcc asan
```

Result: all seven executables passed under GCC AddressSanitizer with `detect_leaks=1:halt_on_error=1`. No sanitizer diagnostic was printed. The adversarial run reported `address-space exhaustion: SKIP under sanitizers` because `RLIMIT_AS` conflicts with the sanitizer shadow mapping.

```sh
make CC=clang sanitize
```

Result: the Clang 23.1.5 AddressSanitizer and UndefinedBehaviorSanitizer builds also passed. No diagnostic was printed.

## UndefinedBehaviorSanitizer

```sh
make CC=gcc ubsan
```

Result: all seven executables passed under GCC UndefinedBehaviorSanitizer with `halt_on_error=1:print_stacktrace=1`. No undefined behavior was reported. The exhaustion case runs in this build and reports `PASS`.

Clang UndefinedBehaviorSanitizer is covered by `make CC=clang sanitize` above and also passed.

## Cross-compiler

```sh
make CC=clang test
```

Result: all seven test executables passed with Clang 23.1.5.

## Install check

```sh
sh tests/install-check.sh
```

Result: `installed static library and external consumer: PASS`. The script installs into a staged `DESTDIR`, compiles an external consumer against the installed header and archive, runs it, uninstalls, and verifies that the archive, header and licence are removed.

## Not covered

- ThreadSanitizer was not run. The `make tsan` target exists but is optional.
- The corruption tests check selected invalid operations. They do not enumerate every possible metadata corruption.
- The model is randomized, not exhaustive.
- The address-space exhaustion case does not run under AddressSanitizer.

<p align="center"><img src="assets/brand/product.svg" alt="Lattice" width="64" height="64"></p>

# Lattice

**A study of a free-list allocator in C11. It is not production software.**

[![C](https://img.shields.io/badge/C-C11-00599c?style=for-the-badge&logo=c&logoColor=white&labelColor=1b1f27)](https://en.wikipedia.org/wiki/C11_(C_standard_revision))
[![CI](https://github.com/Sifr-Dev/Lattice/actions/workflows/ci.yml/badge.svg)](https://github.com/Sifr-Dev/Lattice/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/LICENSE-MIT-2ea043?style=for-the-badge&labelColor=1b1f27)](LICENSE)

[English](README.md) | [العربية](README.ar.md)

## What it is

Lattice is a teaching implementation of the `malloc` family. It manages a contiguous heap over `sbrk(2)`, keeps every block in one address-ordered list, allocates first fit, splits a block when the remainder is large enough to stand alone, merges both neighbours on free, and lets `realloc` shrink in place, grow into a free successor, or move the payload.

The point is visibility. The block header, the list order, the split rule, the merge rule and the validation conditions are all in one small C file with tests that exercise them. The allocator does not interpose on libc `malloc`, and it does not claim to be a replacement.

Read it if you want to see how a `malloc` family allocator is put together, how alignment and overflow are handled, how corruption is detected, and what a sanitizer does with a heap that is not libc's. It is a study: the code favors visible invariants and testability over throughput, density and hardening.

## API

The public header is `src/lattice.h`. The library is `liblattice.a`.

| Symbol | Behaviour |
|---|---|
| `void *lattice_malloc(size_t size)` | Returns a payload of at least `size` bytes, or `NULL`. `size == 0` returns `NULL`. Arithmetic overflow returns `NULL` with `errno = ENOMEM`. |
| `void lattice_free(void *pointer)` | Returns a block to the free list and coalesces with both neighbours. `NULL` is a no-op. An invalid pointer aborts. |
| `void *lattice_calloc(size_t count, size_t size)` | Checks the multiplication, allocates, and zeroes the payload. Returns `NULL` on overflow or allocation failure. |
| `void *lattice_realloc(void *pointer, size_t new_size)` | Shrinks in place, grows into a free successor, or allocates and copies. `NULL` allocates. A zero size frees and returns `NULL`. |
| `void print_heap(void)` | Prints a textual heap dump. Diagnostic only. |
| `int debug_validate_heap(void)` | Synchronized full-heap invariant check. Returns `0` for valid, `-1` for invalid. |
| `void *debug_heap_head(void)` | Raw first-block pointer. Use only in a quiescent single-threaded diagnostic. |
| `void *debug_heap_base(void)` | Raw heap base pointer. Same restriction. |

`header_t` is exposed for education and for the corruption tests. It is not a stable ABI. The exact requested size is stored in each used block, and free blocks carry the free magic value, which is what makes the direct double-free check possible.

## Build

```sh
git clone https://github.com/Sifr-Dev/Lattice.git
cd Lattice
make clean
make CC=gcc all
make CC=gcc test
```

On this machine (GCC 16.2.1, Linux x86-64), all seven test executables passed. The suite contains 32 named cases: 31 verify allocator behaviour and one records the stale-free limitation. The adversarial binary alone runs 7,222 checks across 10 cases. Details are in [docs/verification.md](docs/verification.md).

AddressSanitizer and UndefinedBehaviorSanitizer pass over the full suite with GCC 16.2.1 and Clang 23.1.5. No sanitizer reported an error. AddressSanitizer skips the address-space exhaustion case because `RLIMIT_AS` conflicts with its shadow mapping; that case runs in the normal and UBSan builds. ThreadSanitizer was not run.

## Example

`examples/demo.c` allocates three blocks, frees the last two, and grows the first into the merged space:

```c
#include "lattice.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

static header_t *header_for(void *pointer)
{
    void *address = (unsigned char *)pointer - sizeof(header_t);

    return address;
}

int main(void)
{
    char *first = lattice_malloc(64U);
    char *middle = lattice_malloc(128U);
    char *last = lattice_malloc(256U);
    char *grown;
    size_t middle_before;
    int payload_intact = 1;

    if (first == NULL || middle == NULL || last == NULL) {
        return 1;
    }
    memset(first, 'a', 64U);
    memset(middle, 'b', 128U);
    memset(last, 'c', 256U);
    printf("allocated 64, 128 and 256 byte payloads\n");

    middle_before = header_for(middle)->size;
    lattice_free(last);
    lattice_free(middle);
    printf("freed the 256 and 128 byte blocks; the middle block grew from "
           "%zu to %zu bytes\n",
           middle_before, header_for(middle)->size);

    grown = lattice_realloc(first, 512U);
    if (grown == NULL) {
        return 1;
    }
    for (size_t index = 0U; index < 64U; ++index) {
        if (grown[index] != 'a') {
            payload_intact = 0;
        }
    }
    printf("realloc 64 -> 512 %s, first 64 bytes intact: %s\n",
           grown == first ? "in place" : "moved",
           payload_intact ? "yes" : "no");
    printf("heap valid: %s\n",
           debug_validate_heap() == 0 ? "yes" : "no");

    lattice_free(grown);
    return payload_intact ? 0 : 1;
}
```

Build and run:

```sh
make example
```

Output:

```text
allocated 64, 128 and 256 byte payloads
freed the 256 and 128 byte blocks; the middle block grew from 160 to 448 bytes
realloc 64 -> 512 in place, first 64 bytes intact: yes
heap valid: yes
```

## Measured comparison

One source file, `src/bench.c`, is compiled twice: once with Lattice, once with libc. The workload and the random seed are identical. Each workload runs in five isolated processes and the table reports the median. The machine is an AMD Ryzen 7 7435HS with 16 logical CPUs, 15 GiB RAM, Linux 7.3.6-zen1, glibc 2.44 and GCC 16.2.1.

| Metric | Lattice | libc |
|---|---:|---:|
| Alloc/free throughput, 1,000,000 pairs, 256-block pool | 0.736 Mops/s | 19.988 Mops/s |
| Mixed workload live payload | 11,283,015 B | 11,283,015 B |
| Peak committed heap after mixed workload | 13,081,008 B | 12,570,624 B |
| Peak unused share of committed heap | 37.6 percent | 35.7 percent |
| Residual heap after freeing the mixed workload | 13,081,008 B | 12,570,624 B |
| RSS growth over 1,000,000-operation churn | 32 KB | 96 KB |

libc completes 27.2 times as many alloc/free pairs per second in this workload. Lattice's committed heap is 4.1 percent larger after the mixed workload, and its peak unused share is 1.9 percentage points higher. The same live payload fits in both.

The unused share includes headers, alignment padding and free space, so it is an upper bound on external fragmentation. The residual heap equals the peak heap for both allocators: neither returned the mixed workload's memory to the operating system in this run. Lattice cannot return memory by design. The churn loop keeps a fixed 256-block pool and plateaus for both allocators; the measured RSS growth is small and does not indicate a leak.

Throughput moves with host load. A repeat with load average 32.70 on 16 logical CPUs measured 0.488 Mops/s for Lattice and 17.437 Mops/s for libc. The mixed workload results and RSS growth did not change. The table records the quieter run.

The workloads, raw output and measurement limits are in [docs/benchmarks.md](docs/benchmarks.md). This is one host, one libc, one thread and one compiler; it is not a portable performance claim.

## What it does not do

- **Thread safety beyond one global mutex.** Every call serializes. There are no per-thread arenas, thread-local caches or lock-free paths.
- **Arenas, size classes or bins.** Allocation is first fit over one address-ordered list, O(number of blocks) per call.
- **Hardening.** No guard pages, canaries, red zones, metadata encoding, quarantine, use-after-free detection or pointer authentication. The corruption checks are debugging aids, not a security boundary.
- **Memory return.** The heap never shrinks, and `sbrk` is process-global.
- **Drop-in replacement.** The symbols are `lattice_*`. Lattice does not interpose on libc `malloc` and does not coexist with a component that moves the program break.
- **Aligned allocation APIs.** There is no `aligned_alloc`, `posix_memalign`, `memalign` or `malloc_usable_size`.
- **Async-signal, fork or cancellation safety.** It is not safe in a signal handler, in a `fork` child of a multithreaded process, or in a cancellation cleanup path.
- **A stable ABI.** The header and layout are `0.x` and can change.

The full list is in [docs/limits.md](docs/limits.md). The allocator design is in [docs/architecture.md](docs/architecture.md), and the build and sanitizer instructions are in [docs/BUILDING.md](docs/BUILDING.md).

The Arabic editions of these pages are under [docs/ar/](docs/ar/architecture.md).

<p align="center"><picture><source media="(prefers-color-scheme: light)" srcset="assets/brand/lockup-horizontal-light.svg"><img src="assets/brand/lockup-horizontal-dark.svg" alt="Sifr" width="240"></picture><br><sub><a href="https://sifr.is-a.dev/p/lattice/">Lattice</a> · part of <a href="https://sifr.is-a.dev">Sifr</a> · <a href="assets/brand/README.md">Brand assets</a></sub></p>

## License

MIT. See [LICENSE](LICENSE).

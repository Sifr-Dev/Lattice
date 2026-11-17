# Limits

**English** | [العربية](ar/limits.md)

Lattice is a study. It is not production software, and it is not a drop-in replacement for the C library allocator. The design choices below are deliberate; they are also the reasons not to ship it in a program that needs throughput, isolation, or hardening.

## Thread safety

Lattice has one global mutex. Every allocation, free, realloc and heap validation takes that mutex, so calls serialize across all threads. There are no per-thread arenas, no thread-local caches and no lock-free paths. Throughput falls as thread count rises, and a long first-fit scan blocks every other caller.

Lattice is not async-signal-safe. It is not safe to call from a signal handler, from a cancellation cleanup path, or from a `fork` child of a multithreaded process while other threads may hold the mutex. It does not install `pthread_atfork` handlers.

## Allocation model

- No arenas, no size classes, no bins, no segregated free lists, no per-thread caches.
- First fit over an address-ordered list of every block, used and free.
- O(number of blocks) for `lattice_malloc`, `lattice_free` and `lattice_realloc` in the worst case.
- One header per block, about 32 bytes on this platform, plus alignment padding.
- Immediate coalescing of both neighbours after every free.

## Memory return

The heap never shrinks. `sbrk` is used only to grow, and there is no `munmap`, `madvise` or trim path. Once a page is part of the heap, it remains part of the heap until the process exits. A program that allocates a large buffer once keeps that virtual span for its lifetime. The mixed workload in `docs/benchmarks.md` confirms the behavior: the residual program break after freeing every block equals the peak program break.

`sbrk` also changes process-global state. Do not mix Lattice with libc `malloc`, with a runtime that moves the program break, or with any library that assumes it owns the data segment. If another component moves the break, a later Lattice growth attempt returns `NULL` with `errno = ENOTSUP` rather than linking a block that is not adjacent.

## Hardening

The metadata checks are debugging aids, not a security boundary:

- No guard pages, canaries, red zones, or metadata encoding.
- No quarantine, no delayed reuse, no use-after-free detection.
- No pointer authentication, no double-free log, no allocation tracking beyond what the list itself contains.
- `magic` is a fixed constant. A plausible overwrite of all four header fields can pass validation.
- An aligned interior pointer that happens to equal another block's payload address is accepted as that block's owner. The allocator cannot distinguish the provenance of a pointer.
- Corruption aborts the process. There is no recovery, no exception, and no way to continue with a partially valid heap.

## Double free detection

A direct double free is detected while the block header remains in the list and still carries `MAGIC_FREE`. The second free finds the block, sees the free marker, and aborts. The same applies when the first free merged the block into a predecessor: the absorbed header is zeroed and unlinked, so the stale pointer is rejected as a foreign pointer.

The design cannot detect a stale free after the exact address has been reissued. If a block is freed, the address is returned by a later allocation, and the old pointer is used to free the live block, the call sees a valid used header at a valid payload address. It frees live memory and returns normally. The adversarial test records this case as `CONFIRMED undetected`; it is a property of an allocator without provenance metadata, not a bug that can be fixed by a stronger header check.

## Exhaustion and failure

- `sbrk` failure returns `NULL`. On Linux, `sbrk` sets `errno = ENOMEM`; Lattice does not overwrite it.
- Size arithmetic that overflows returns `NULL` with `errno = ENOMEM` before touching the heap.
- `lattice_malloc(0)` returns `NULL` by design and leaves `errno` unchanged.
- `lattice_calloc(0, n)` and `lattice_calloc(n, 0)` return `NULL`.
- `lattice_realloc(pointer, 0)` frees the block and returns `NULL`.
- A detected invalid pointer or corrupt header aborts. Invalid input is not reported through `errno`.
- There is no `aligned_alloc`, `posix_memalign`, `memalign` or `malloc_usable_size`.

## ABI and scope

The public header exposes `header_t`, `print_heap`, `debug_validate_heap`, `debug_heap_head` and `debug_heap_base` for teaching and tests. They are not a stable ABI. The project is versioned `0.x`, and layout or behavior can change between revisions.

Lattice is not a replacement for libc `malloc`. It does not interpose on the libc symbols, and linking it does not change calls to `malloc`. It is not built for production, embedded systems, real-time systems, or any environment where allocation failure must be recoverable.

## Measurement limits

The comparison in `docs/benchmarks.md` is a single-host measurement:

- One machine: AMD Ryzen 7 7435HS, 16 logical CPUs, 15 GiB RAM, Linux 7.3.6-zen1, glibc 2.44, GCC 16.2.1.
- One thread, one workload per metric, no CPU pinning, no isolation from other processes.
- Five isolated child processes per workload; the reported value is the median.
- The footprint metric is program break growth, which includes headers, alignment padding and free space. It is not pure external fragmentation.
- RSS is sampled from `/proc/self/statm` at 100,000-operation intervals and includes the binary, libc, stacks and page granularity.
- The throughput workload keeps a fixed 256-block pool, so it measures allocator overhead in a steady state, not a growing heap.
- libc is glibc 2.44 on this host. Another libc or another tuning produces different numbers.

The numbers describe this build on this machine. They are not a portable performance claim.

## Verification limits

- AddressSanitizer skips the address-space exhaustion case because `RLIMIT_AS` conflicts with the sanitizer shadow mapping. The case runs in the normal and UndefinedBehaviorSanitizer builds.
- ThreadSanitizer is an optional target and was not part of the recorded verification pass.
- The corruption tests check that selected invalid operations abort. They do not prove that every possible corruption is caught.
- The differential model uses three deterministic seeds and 12,000 operations per seed. It is a randomized check, not a proof.

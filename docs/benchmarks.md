# Benchmarks

**English** | [العربية](ar/benchmarks.md)

Lattice is compared with the system allocator on the machine that built it. The comparison uses one source file, `src/bench.c`, compiled twice: once with `-DUSE_LATTICE` and linked to `src/malloc.c`, and once without the macro and linked to libc. The workload code, random seed, sizes and repetition count are identical in both binaries.

## Measurement machine

```text
CPU      AMD Ryzen 7 7435HS, 16 logical CPUs
RAM      15 GiB
Kernel   Linux 7.3.6-zen1-1-zen
libc     glibc 2.44
Compiler GCC 16.2.1
```

The benchmark is single-threaded and is not pinned to a CPU. Each workload runs in five isolated child processes, and the reported value is the median. Isolating the process is necessary because Lattice never shrinks its heap and glibc retains its arena; running two repetitions in one process would measure reuse of the previous repetition.

## Command

```sh
make clean all test example build/bench_lattice build/bench_libc
./build/bench_lattice
./build/bench_libc
```

## Workloads

### Throughput

- Pool of 256 live blocks.
- 20,000 untimed warmup steps.
- 1,000,000 timed steps.
- Each step frees a pseudo-randomly chosen slot, allocates a block of 8 to 4095 bytes, and writes the first and last payload byte.
- The pool stays at 256 blocks, so the measurement is steady-state allocator overhead in a fixed live set.

### Mixed workload

- Allocate 20,000 blocks: 80 percent from 16 to 256 bytes, 20 percent from 1024 to 4095 bytes.
- Free every third block. The blocks are physically interleaved, so most freed blocks have live neighbours on both sides and cannot coalesce.
- Allocate 5,000 more blocks from 256 to 1023 bytes.
- Live payload after the last allocation is 11,283,015 bytes.
- Footprint is program break growth from before the first allocation to after the last allocation.
- Peak unused share is the maximum of `(footprint - live) / footprint` sampled after the initial fill, after the free phase, and after the refill.
- Residual footprint is program break growth after every block is freed.

The unused share includes block headers, alignment padding and free space. It is an upper bound on external fragmentation, not a measurement of external fragmentation alone.

### Resident growth

- Pool of 256 live blocks.
- 50,000 warmup steps.
- 1,000,000 churn steps of 8 to 4095 bytes.
- Resident set size is read from `/proc/self/statm` every 100,000 steps.
- Base RSS is sampled after warmup. End RSS is sampled after the last step. Peak is the maximum sample.

## Raw output

Lattice:

```text
allocator=lattice repeats=5
throughput: ops=1000000 pool=256 median_mops=0.736 best_mops=0.737
mixed: blocks=20000 refill=5000 live_bytes=11283015 footprint_bytes=13081008 unused_permille=376 residual_bytes=13081008
rss: ops=1000000 base_kb=1612 end_kb=1644 peak_kb=1644
rss_growth: median_kb=32 peak_median_kb=32
```

libc, glibc 2.44:

```text
allocator=libc repeats=5
throughput: ops=1000000 pool=256 median_mops=19.988 best_mops=20.783
mixed: blocks=20000 refill=5000 live_bytes=11283015 footprint_bytes=12570624 unused_permille=357 residual_bytes=12570624
rss: ops=1000000 base_kb=1896 end_kb=1992 peak_kb=1992
rss_growth: median_kb=96 peak_median_kb=96
```

## Summary

| Metric | Lattice | libc |
|---|---:|---:|
| Alloc/free throughput, median | 0.736 Mops/s | 19.988 Mops/s |
| Alloc/free throughput, best | 0.737 Mops/s | 20.783 Mops/s |
| Mixed live payload | 11,283,015 B | 11,283,015 B |
| Peak committed heap | 13,081,008 B | 12,570,624 B |
| Peak unused share | 37.6 percent | 35.7 percent |
| Residual heap after free | 13,081,008 B | 12,570,624 B |
| Churn base RSS | 1,612 KB | 1,896 KB |
| Churn end and peak RSS | 1,644 KB | 1,992 KB |
| Churn RSS growth | 32 KB | 96 KB |

libc completes 27.2 times as many alloc/free pairs per second in this workload. Lattice's committed heap is 4.1 percent larger after the mixed workload, and its peak unused share is 1.9 percentage points higher. The same live payload fits in both allocators.

The residual heap equal to the peak heap means neither allocator returned the mixed workload's memory to the operating system in this run. Lattice cannot return memory by design. glibc 2.44 retained the arena in this workload as well.

The fixed-pool churn loop plateaus for both allocators. RSS growth is 32 KB for Lattice and 96 KB for libc, measured against a process baseline that is already above 1.5 MB in both cases. The growth is small and does not indicate a leak in either allocator. It measures allocator retention during steady reuse, not a growing live set.

## Run-to-run variation

The mixed results repeated exactly. RSS growth repeated at 32 KB and 96 KB, while the process baseline moved by a few tens of kilobytes. Throughput moved with host load. A repeat of the same binaries while `/proc/loadavg` reported 32.70 on 16 logical CPUs measured 0.488 Mops/s for Lattice and 17.437 Mops/s for libc. The base RSS in that repeat was 1,596 KB for Lattice and 1,880 KB for libc. The table records the quieter run. Use the throughput ratio as an order-of-magnitude result.

## Interpretation

The throughput gap follows from the data structure. Lattice walks an address-ordered list of used and free blocks for every allocation and every free. In a 256-block pool, the first-fit scan sees hundreds of headers per call, and each header passes through the validation function. libc uses size-class bins and per-thread caches, so most calls touch a small number of chunks.

The footprint result is closer because both allocators must hold the same 11.3 MB of live payload. Lattice pays a 32-byte header per block plus alignment padding, and its first-fit placement leaves more unusable space after the free-every-third phase. The measured difference is 510,384 bytes, or 4.1 percent of libc's footprint.

## Limits

This is one host, one libc, one compiler and one thread. It does not establish behavior under concurrency, on another architecture, with transparent huge pages, under memory pressure, or with a different glibc tuning. The program break is a virtual commitment, not resident memory; RSS is resident but includes the binary, libc, stacks and page granularity. The benchmark does not use hardware performance counters and does not separate allocator time from the memory touches in each step.

The full set of measurement caveats is in `docs/limits.md`.

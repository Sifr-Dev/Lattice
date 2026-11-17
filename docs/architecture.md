# Architecture

**English** | [العربية](ar/architecture.md)

Lattice manages one contiguous heap that begins at the program break and grows only through `sbrk(2)`. Every byte from `heap_base` to `heap_end` belongs to exactly one block. Every block sits in a single address-ordered list, and that list contains used and free blocks together. The `next` field is the physical successor, not the next free block.

The implementation is `src/malloc.c`. The installed header is `src/lattice.h`.

## Block header

```c
typedef struct header_t {
    size_t size;
    size_t requested;
    struct header_t *next;
    size_t magic;
} header_t;
```

| Field | Meaning |
|---|---|
| `size` | Total block size in bytes, including this header. Always a multiple of `ALIGNMENT`. |
| `requested` | Payload size the caller asked for. Zero for a free block. |
| `next` | Physical successor, or `NULL` for the last block. |
| `magic` | `MAGIC_USED` or `MAGIC_FREE`, used to reject obvious metadata corruption. |

`ALIGNMENT` is `_Alignof(max_align_t)`. A static assertion requires `sizeof(header_t)` to be a multiple of that alignment, so a payload immediately after the header is correctly aligned for any type. `MIN_BLOCK_SIZE` is `sizeof(header_t) + ALIGNMENT`; no block is smaller, because a split must leave a remainder that can still hold a header and aligned payload.

A block occupies `size` bytes:

```text
+----------------+----------------+--------+--------+---------------------+
| size           | requested      | next   | magic  | payload ...         |
+----------------+----------------+--------+--------+---------------------+
^                                                      ^
block                                                  block + sizeof(header_t)
```

The next block starts at `(unsigned char *)block + block->size`. There is no footer and no boundary tag. The list link supplies the successor, and the address ordering makes that link identical to physical adjacency.

`block_size_for` rounds a payload request up to `ALIGNMENT`, adds the header, enforces `MIN_BLOCK_SIZE`, and rejects arithmetic that would exceed `SIZE_MAX` or `INTPTR_MAX`. A request that passes those checks can still fail at `sbrk`.

## List ordering

The list starts at `heap_base` and ends at `heap_end`. It is sorted by address because new blocks are appended at the tail and splits insert a remainder directly after the block being split. Two properties follow:

1. The block after any block is reached with `block->next`, and its address is `block + size`.
2. A free block can merge with its successor and with its predecessor without searching for either address.

The name "free list" describes the role of the structure, not a list that contains only free blocks. There are no bins, no size classes, and no separate used list. First fit therefore walks used blocks as well as free ones.

## Allocation

`lattice_malloc(size)` performs these steps:

1. A request of zero returns `NULL` without touching the heap.
2. `block_size_for` computes the rounded total size. Overflow returns `NULL` with `errno = ENOMEM`.
3. Under the global lock, first fit scans from `head` and returns the first free block whose `size` is at least the rounded request.
4. If the remainder would be at least `MIN_BLOCK_SIZE`, `split_block` creates a free remainder directly after the allocated part. The remainder inherits the old successor. If the successor is free, it is merged with the remainder immediately.
5. The chosen block is marked `MAGIC_USED`, `requested` is set to the exact caller size, and the payload address is `block + sizeof(header_t)`.
6. If no free block fits, `sbrk` extends the break by the rounded size. The new block is appended at the tail and `heap_end` advances.

The allocator records the exact requested size even when the block is larger. `realloc` uses that value when copying, so it never reads alignment padding or bytes the caller did not initialize.

### External break movement

`sbrk` is process-global. If another component moves the break between two Lattice allocations, the new region is not adjacent to `heap_end`. Lattice refuses to link a false adjacency: it returns `NULL` with `errno = ENOTSUP`. This matters when Lattice is mixed with libc `malloc`, a runtime, or any library that grows the data segment.

## Free

`lattice_free(NULL)` does nothing. For a non-null pointer:

1. The pointer must be aligned to `ALIGNMENT`.
2. `find_owner` scans the list for a block whose payload address equals the pointer exactly. A pointer into the middle of a payload is not an owner and aborts.
3. If the block is already `MAGIC_FREE`, the call aborts as a double free.
4. The block is marked free and `requested` is set to zero.
5. If the successor is free, `merge_with_next` absorbs it.
6. If `find_owner` returned a free predecessor, `merge_with_next` absorbs the current block into that predecessor.

`merge_with_next` adds the successor's size to the current block, unlinks the successor, and updates `tail` when necessary. The absorbed header is then zeroed: `size`, `requested`, `magic` and `next` are cleared. A stale payload pointer to the absorbed block no longer matches any list member, so a later use is rejected as a foreign pointer instead of being accepted as a second free.

This produces immediate, full coalescing. The invariant checker rejects two adjacent free blocks, so the list cannot retain a merge opportunity after any operation completes.

## Realloc

`lattice_realloc(pointer, new_size)` follows the libc contract with Lattice's own failure rules:

- `pointer == NULL` delegates to `lattice_malloc(new_size)`.
- `new_size == 0` frees the block and returns `NULL`.
- An arithmetic overflow returns `NULL` with `errno = ENOMEM` and leaves the original block untouched.
- If the block is already large enough, it is split when the remainder is at least `MIN_BLOCK_SIZE`, `requested` is updated, and the same pointer is returned.
- If the successor is free and the combined size is large enough, the block absorbs the successor, splits off any excess, updates `requested`, and returns the same pointer.
- Otherwise the lock is released, a new block is allocated, `min(old_requested, new_size)` bytes are copied, and the old block is freed.

The move path is not atomic with respect to another thread operating on the same pointer. That is the same caller obligation as `realloc(3)`: the caller must not race another operation on the pointer being reallocated.

## Invariants

`block_is_valid` checks one block without trusting it:

- The header lies inside `[heap_base, heap_end)` and is aligned.
- `magic` is one of the two valid values.
- `size` is at least `MIN_BLOCK_SIZE`, is a multiple of `ALIGNMENT`, and does not extend past `heap_end`.
- `requested` does not exceed the payload capacity.
- A free block has `requested == 0`.
- `next` is `NULL` only for `tail`; otherwise it lies in range and equals `block + size`.

`debug_validate_heap` walks the whole list under the global lock. It also requires `head == heap_base`, rejects adjacent free blocks, and requires the last block to end at `heap_end`. An empty heap must have `head`, `tail`, `heap_base` and `heap_end` all null.

Any failed check calls `corruption_abort`, which writes a diagnostic with `write(2)` and calls `abort()`. There is no recovery path and no allocation or stdio inside the abort path.

## Concurrency

One `pthread_mutex_t` protects the list, `head`, `tail`, `heap_base` and `heap_end`. Allocation, free, realloc, `print_heap` and `debug_validate_heap` take it. `debug_heap_head` and `debug_heap_base` are raw views without locking and are documented for quiescent single-threaded diagnostics only.

The lock is held while first fit scans and while `sbrk` runs. This serializes every allocator operation. The design has no per-thread cache and no reader-writer split.

## Cost

Allocation, free and realloc are O(number of blocks) in the worst case because they scan the address-ordered list. Splitting and merging are O(1) once the block is found. `sbrk` is O(1). Space cost is one 32-byte header per block on this platform plus alignment padding, with no boundary tags, bins or size-class metadata.

The cost model is the reason the benchmark in `docs/benchmarks.md` reports a large gap against libc. Lattice is built to expose the algorithm, not to compete on throughput.

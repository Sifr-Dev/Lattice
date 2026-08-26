#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#if defined(USE_LATTICE)
#include "lattice.h"
#define ALLOC(size) lattice_malloc(size)
#define FREE(pointer) lattice_free(pointer)
#define ALLOCATOR_NAME "lattice"
#else
#define ALLOC(size) malloc(size)
#define FREE(pointer) free(pointer)
#define ALLOCATOR_NAME "libc"
#endif

#define POOL_SIZE 256U
#define MIXED_BLOCKS 20000U
#define MIXED_REFILL 5000U
#define THROUGHPUT_OPS 1000000U
#define RSS_OPS 1000000U
#define RSS_SAMPLE_INTERVAL 100000U
#define CHURN_SMALL_MIN 8U
#define CHURN_SMALL_SPAN 4088U
#define SEED UINT64_C(0x4c41545449434553)

typedef struct {
    uint64_t ops;
    uint64_t elapsed_ns;
    uint64_t live_bytes;
    uint64_t footprint_bytes;
    uint64_t residual_bytes;
    uint32_t unused_permille;
    uint64_t rss_base_kb;
    uint64_t rss_end_kb;
    uint64_t rss_peak_kb;
} measurement_t;

typedef enum {
    WORKLOAD_THROUGHPUT = 0,
    WORKLOAD_MIXED = 1,
    WORKLOAD_RSS = 2
} workload_t;

static uint64_t next_random(uint64_t *state)
{
    uint64_t value = *state;

    value ^= value >> 12;
    value ^= value << 25;
    value ^= value >> 27;
    *state = value;
    return value * UINT64_C(2685821657736338717);
}

static size_t random_below(uint64_t *state, size_t upper)
{
    return (size_t)(next_random(state) % (uint64_t)upper);
}

static uint64_t now_ns(void)
{
    struct timespec current;

    if (clock_gettime(CLOCK_MONOTONIC, &current) != 0) {
        return 0U;
    }
    return (uint64_t)current.tv_sec * UINT64_C(1000000000) +
           (uint64_t)current.tv_nsec;
}

static uint64_t read_rss_kb(void)
{
    char buffer[256];
    int descriptor = open("/proc/self/statm", O_RDONLY);
    ssize_t length;
    size_t field = 0U;
    size_t index = 0U;
    uint64_t resident_pages = 0U;
    long page_size = sysconf(_SC_PAGESIZE);

    if (descriptor < 0 || page_size <= 0) {
        return 0U;
    }
    length = read(descriptor, buffer, sizeof(buffer) - 1U);
    if (close(descriptor) != 0 || length <= 0) {
        return 0U;
    }
    buffer[(size_t)length] = '\0';
    while (index < (size_t)length) {
        if (buffer[index] == ' ') {
            ++field;
            if (field == 1U) {
                break;
            }
        }
        ++index;
    }
    ++index;
    while (index < (size_t)length && buffer[index] >= '0' &&
           buffer[index] <= '9') {
        resident_pages = resident_pages * 10U +
                         (uint64_t)(buffer[index] - '0');
        ++index;
    }
    return resident_pages * (uint64_t)page_size / 1024U;
}

static uint64_t current_footprint(void)
{
    void *current = sbrk(0);

    if (current == (void *)-1) {
        return 0U;
    }
    return (uint64_t)(uintptr_t)current;
}

static void touch_block(void *pointer, size_t size)
{
    volatile unsigned char *bytes = pointer;

    bytes[0] = (unsigned char)(size & 0xffU);
    bytes[size - 1U] = (unsigned char)((size >> 8) & 0xffU);
}

static void churn_step(uint64_t *state, void **pool, size_t *sizes)
{
    size_t index = random_below(state, POOL_SIZE);
    size_t size = CHURN_SMALL_MIN + random_below(state, CHURN_SMALL_SPAN);
    void *pointer;

    FREE(pool[index]);
    pointer = ALLOC(size);
    if (pointer == NULL) {
        _exit(2);
    }
    touch_block(pointer, size);
    pool[index] = pointer;
    sizes[index] = size;
}

static void workload_throughput(measurement_t *result)
{
    static void *pool[POOL_SIZE];
    static size_t sizes[POOL_SIZE];
    uint64_t state = SEED;
    uint64_t start;
    uint64_t end;

    for (size_t index = 0U; index < POOL_SIZE; ++index) {
        size_t size = CHURN_SMALL_MIN + random_below(&state, CHURN_SMALL_SPAN);

        pool[index] = ALLOC(size);
        if (pool[index] == NULL) {
            _exit(2);
        }
        touch_block(pool[index], size);
        sizes[index] = size;
    }
    for (size_t index = 0U; index < 20000U; ++index) {
        churn_step(&state, pool, sizes);
    }

    start = now_ns();
    for (size_t index = 0U; index < THROUGHPUT_OPS; ++index) {
        churn_step(&state, pool, sizes);
    }
    end = now_ns();

    result->ops = THROUGHPUT_OPS;
    result->elapsed_ns = end - start;
    for (size_t index = 0U; index < POOL_SIZE; ++index) {
        FREE(pool[index]);
    }
}

static uint32_t unused_permille(uint64_t footprint, uint64_t live)
{
    uint64_t unused;

    if (footprint == 0U || live >= footprint) {
        return 0U;
    }
    unused = footprint - live;
    return (uint32_t)(unused * UINT64_C(1000) / footprint);
}

static uint32_t sample_unused(uint64_t base, uint64_t live)
{
    uint64_t footprint = current_footprint();

    if (footprint <= base) {
        return 0U;
    }
    return unused_permille(footprint - base, live);
}

static void workload_mixed(measurement_t *result)
{
    static void *blocks[MIXED_BLOCKS];
    static size_t sizes[MIXED_BLOCKS];
    static void *refill[MIXED_REFILL];
    uint64_t state = SEED;
    uint64_t base = current_footprint();
    uint64_t live = 0U;
    uint32_t peak_unused = 0U;
    uint64_t residual;

    for (size_t index = 0U; index < MIXED_BLOCKS; ++index) {
        size_t size;
        uint64_t choice = next_random(&state) % UINT64_C(100);

        if (choice < UINT64_C(80)) {
            size = 16U + random_below(&state, 241U);
        } else {
            size = 1024U + random_below(&state, 3072U);
        }
        blocks[index] = ALLOC(size);
        if (blocks[index] == NULL) {
            _exit(2);
        }
        touch_block(blocks[index], size);
        sizes[index] = size;
        live += (uint64_t)size;
    }
    peak_unused = sample_unused(base, live);

    for (size_t index = 0U; index < MIXED_BLOCKS; index += 3U) {
        uint32_t current;

        FREE(blocks[index]);
        blocks[index] = NULL;
        live -= (uint64_t)sizes[index];
        current = sample_unused(base, live);
        if (current > peak_unused) {
            peak_unused = current;
        }
    }

    for (size_t index = 0U; index < MIXED_REFILL; ++index) {
        size_t size = 256U + random_below(&state, 768U);
        void *pointer = ALLOC(size);

        if (pointer == NULL) {
            _exit(2);
        }
        touch_block(pointer, size);
        refill[index] = pointer;
        live += (uint64_t)size;
    }
    if (sample_unused(base, live) > peak_unused) {
        peak_unused = sample_unused(base, live);
    }

    result->live_bytes = live;
    {
        uint64_t current = current_footprint();

        result->footprint_bytes = current > base ? current - base : 0U;
    }
    result->unused_permille = peak_unused;
    result->ops = (uint64_t)MIXED_BLOCKS;

    for (size_t index = 0U; index < MIXED_BLOCKS; ++index) {
        if (blocks[index] != NULL) {
            FREE(blocks[index]);
        }
    }
    for (size_t index = 0U; index < MIXED_REFILL; ++index) {
        FREE(refill[index]);
    }
    residual = current_footprint();
    result->residual_bytes = residual > base ? residual - base : 0U;
}

static void workload_rss(measurement_t *result)
{
    static void *pool[POOL_SIZE];
    static size_t sizes[POOL_SIZE];
    uint64_t state = SEED;
    uint64_t peak = 0U;
    uint64_t end;

    for (size_t index = 0U; index < POOL_SIZE; ++index) {
        size_t size = CHURN_SMALL_MIN + random_below(&state, CHURN_SMALL_SPAN);

        pool[index] = ALLOC(size);
        if (pool[index] == NULL) {
            _exit(2);
        }
        touch_block(pool[index], size);
        sizes[index] = size;
    }
    for (size_t index = 0U; index < 50000U; ++index) {
        churn_step(&state, pool, sizes);
    }

    result->rss_base_kb = read_rss_kb();
    peak = result->rss_base_kb;
    for (size_t index = 0U; index < RSS_OPS; ++index) {
        uint64_t current;

        churn_step(&state, pool, sizes);
        if ((index + 1U) % RSS_SAMPLE_INTERVAL == 0U) {
            current = read_rss_kb();
            if (current > peak) {
                peak = current;
            }
        }
    }
    end = read_rss_kb();
    if (end > peak) {
        peak = end;
    }
    result->ops = RSS_OPS;
    result->rss_end_kb = end;
    result->rss_peak_kb = peak;

    for (size_t index = 0U; index < POOL_SIZE; ++index) {
        FREE(pool[index]);
    }
}

static void run_workload(workload_t workload, measurement_t *result)
{
    memset(result, 0, sizeof(*result));
    if (workload == WORKLOAD_THROUGHPUT) {
        workload_throughput(result);
    } else if (workload == WORKLOAD_MIXED) {
        workload_mixed(result);
    } else {
        workload_rss(result);
    }
}

static int run_isolated(workload_t workload, measurement_t *result)
{
    int descriptors[2];
    pid_t child;
    size_t received = 0U;
    int status = 0;

    if (pipe(descriptors) != 0) {
        return 0;
    }
    child = fork();
    if (child < 0) {
        return 0;
    }
    if (child == 0) {
        measurement_t local;

        if (close(descriptors[0]) != 0) {
            _exit(3);
        }
        run_workload(workload, &local);
        if (write(descriptors[1], &local, sizeof(local)) !=
            (ssize_t)sizeof(local)) {
            _exit(3);
        }
        if (close(descriptors[1]) != 0) {
            _exit(3);
        }
        _exit(0);
    }
    if (close(descriptors[1]) != 0) {
        return 0;
    }
    while (received < sizeof(*result)) {
        ssize_t length = read(descriptors[0],
                              (unsigned char *)result + received,
                              sizeof(*result) - received);

        if (length <= 0) {
            break;
        }
        received += (size_t)length;
    }
    if (close(descriptors[0]) != 0) {
        return 0;
    }
    if (waitpid(child, &status, 0) != child) {
        return 0;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 &&
           received == sizeof(*result);
}

static int compare_u64(const void *left, const void *right)
{
    uint64_t a = *(const uint64_t *)left;
    uint64_t b = *(const uint64_t *)right;

    if (a < b) {
        return -1;
    }
    if (a > b) {
        return 1;
    }
    return 0;
}

static uint64_t median_u64(uint64_t *values, size_t count)
{
    qsort(values, count, sizeof(values[0]), compare_u64);
    return values[count / 2U];
}

int main(void)
{
    enum { REPEATS = 5 };
    uint64_t elapsed[REPEATS];
    uint64_t unused[REPEATS];
    uint64_t footprint[REPEATS];
    uint64_t live[REPEATS];
    uint64_t residual[REPEATS];
    uint64_t growth[REPEATS];
    uint64_t peak_growth[REPEATS];
    measurement_t result;
    double best_mops;
    double median_mops;

    setvbuf(stdout, NULL, _IONBF, 0);
    printf("allocator=%s repeats=%d\n", ALLOCATOR_NAME, (int)REPEATS);

    for (size_t index = 0U; index < REPEATS; ++index) {
        if (!run_isolated(WORKLOAD_THROUGHPUT, &result)) {
            fprintf(stderr, "throughput workload failed\n");
            return 1;
        }
        elapsed[index] = result.elapsed_ns;
    }
    median_mops = (double)THROUGHPUT_OPS * 1000.0 /
                  (double)median_u64(elapsed, REPEATS);
    best_mops = (double)THROUGHPUT_OPS * 1000.0 /
                (double)elapsed[0];
    for (size_t index = 1U; index < REPEATS; ++index) {
        double candidate = (double)THROUGHPUT_OPS * 1000.0 /
                           (double)elapsed[index];

        if (candidate > best_mops) {
            best_mops = candidate;
        }
    }
    printf("throughput: ops=%u pool=%u median_mops=%.3f best_mops=%.3f\n",
           (unsigned int)THROUGHPUT_OPS, (unsigned int)POOL_SIZE,
           median_mops, best_mops);

    for (size_t index = 0U; index < REPEATS; ++index) {
        if (!run_isolated(WORKLOAD_MIXED, &result)) {
            fprintf(stderr, "mixed workload failed\n");
            return 1;
        }
        live[index] = result.live_bytes;
        footprint[index] = result.footprint_bytes;
        residual[index] = result.residual_bytes;
        unused[index] = (uint64_t)result.unused_permille;
    }
    printf("mixed: blocks=%u refill=%u live_bytes=%llu footprint_bytes=%llu "
           "unused_permille=%llu residual_bytes=%llu\n",
           (unsigned int)MIXED_BLOCKS, (unsigned int)MIXED_REFILL,
           (unsigned long long)median_u64(live, REPEATS),
           (unsigned long long)median_u64(footprint, REPEATS),
           (unsigned long long)median_u64(unused, REPEATS),
           (unsigned long long)median_u64(residual, REPEATS));

    for (size_t index = 0U; index < REPEATS; ++index) {
        if (!run_isolated(WORKLOAD_RSS, &result)) {
            fprintf(stderr, "rss workload failed\n");
            return 1;
        }
        growth[index] = result.rss_end_kb >= result.rss_base_kb
                            ? result.rss_end_kb - result.rss_base_kb
                            : 0U;
        peak_growth[index] = result.rss_peak_kb >= result.rss_base_kb
                                 ? result.rss_peak_kb - result.rss_base_kb
                                 : 0U;
        if (index == 0U) {
            printf("rss: ops=%u base_kb=%llu end_kb=%llu peak_kb=%llu\n",
                   (unsigned int)RSS_OPS,
                   (unsigned long long)result.rss_base_kb,
                   (unsigned long long)result.rss_end_kb,
                   (unsigned long long)result.rss_peak_kb);
        }
    }
    printf("rss_growth: median_kb=%llu peak_median_kb=%llu\n",
           (unsigned long long)median_u64(growth, REPEATS),
           (unsigned long long)median_u64(peak_growth, REPEATS));
    return 0;
}

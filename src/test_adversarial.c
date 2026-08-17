#include "lattice.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define ALIGNMENT ((size_t)_Alignof(max_align_t))
#define MAGIC_FREE ((size_t)UINT64_C(0x4c4154542d4601))
#define BLOCK_LIMIT 512U
#define EXHAUSTION_HEADROOM ((size_t)64U * 1024U * 1024U)
#define EXHAUSTION_BLOCK ((size_t)1U * 1024U * 1024U)
#define EXHAUSTION_LIMIT 4096U

#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define SANITIZER_BUILD 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define SANITIZER_BUILD 1
#endif
#endif

static unsigned long check_count;
static unsigned long case_count;

static void fail(const char *expression, int line)
{
    fprintf(stderr, "FAIL line %d: %s\n", line, expression);
    exit(EXIT_FAILURE);
}

#define CHECK(condition)                                                       \
    do {                                                                       \
        ++check_count;                                                         \
        if (!(condition)) {                                                    \
            fail(#condition, __LINE__);                                        \
        }                                                                      \
    } while (0)

static header_t *header_for(void *pointer)
{
    void *address = (unsigned char *)pointer - sizeof(header_t);

    return address;
}

static int pointer_is_aligned(const void *pointer)
{
    return (uintptr_t)pointer % ALIGNMENT == 0U;
}

static size_t heap_span(void)
{
    unsigned char *base = debug_heap_base();
    unsigned char *current = sbrk(0);

    CHECK(base != NULL);
    CHECK(current != NULL);
    CHECK(current >= base);
    return (size_t)(current - base);
}

static void report_case(const char *name)
{
    ++case_count;
    printf("%-44s: PASS\n", name);
}

static void test_allocation_sweep(void)
{
    void *pointers[BLOCK_LIMIT];

    for (size_t index = 0U; index < BLOCK_LIMIT; ++index) {
        size_t size = index * 7U + 1U;
        size_t requested;

        pointers[index] = lattice_malloc(size);
        CHECK(pointers[index] != NULL);
        CHECK(pointer_is_aligned(pointers[index]));
        requested = header_for(pointers[index])->requested;
        CHECK(requested == size);
        CHECK(header_for(pointers[index])->size >= size + sizeof(header_t));
        CHECK(header_for(pointers[index])->size % ALIGNMENT == 0U);
        memset(pointers[index], (int)(index & 0xffU), size);
        if (index % 64U == 0U) {
            CHECK(debug_validate_heap() == 0);
        }
    }
    CHECK(debug_validate_heap() == 0);
    for (size_t index = 0U; index < BLOCK_LIMIT; ++index) {
        size_t size = index * 7U + 1U;
        int intact = 1;

        for (size_t byte = 0U; byte < size; ++byte) {
            if (((unsigned char *)pointers[index])[byte] !=
                (unsigned char)(index & 0xffU)) {
                intact = 0;
            }
        }
        CHECK(intact);
    }
    for (size_t index = BLOCK_LIMIT; index > 0U; --index) {
        lattice_free(pointers[index - 1U]);
    }
    CHECK(debug_validate_heap() == 0);
    report_case("allocation sweep, 512 sizes");
}

static void test_coalesce_both_neighbours(void)
{
    void *left = lattice_malloc(64U);
    void *middle = lattice_malloc(96U);
    void *right = lattice_malloc(128U);
    header_t *left_header;
    header_t *middle_header;
    header_t *right_header;
    header_t *tail_block;
    size_t left_size;
    size_t middle_size;
    size_t right_size;
    size_t tail_size = 0U;
    size_t expected;

    CHECK(left != NULL && middle != NULL && right != NULL);
    left_header = header_for(left);
    middle_header = header_for(middle);
    right_header = header_for(right);
    CHECK(left_header->next == middle_header);
    CHECK(middle_header->next == right_header);
    left_size = left_header->size;
    middle_size = middle_header->size;
    right_size = right_header->size;
    tail_block = right_header->next;
    if (tail_block != NULL) {
        CHECK(tail_block->magic == MAGIC_FREE);
        tail_size = tail_block->size;
    }

    lattice_free(middle);
    CHECK(debug_validate_heap() == 0);
    lattice_free(left);
    CHECK(left_header->magic == MAGIC_FREE);
    CHECK(left_header->size == left_size + middle_size);
    CHECK(left_header->next == right_header);
    CHECK(debug_validate_heap() == 0);

    lattice_free(right);
    expected = left_size + middle_size + right_size + tail_size;
    CHECK(left_header->magic == MAGIC_FREE);
    CHECK(left_header->size == expected);
    CHECK(left_header->next == (tail_block != NULL ? tail_block->next : NULL));
    CHECK(debug_validate_heap() == 0);
    report_case("coalescing of both neighbours");
}

static void test_split_boundaries(void)
{
    for (size_t size = 1U; size <= 600U; ++size) {
        void *pointer = lattice_malloc(size);
        header_t *header;

        CHECK(pointer != NULL);
        header = header_for(pointer);
        CHECK(header->requested == size);
        CHECK(header->size >= size + sizeof(header_t));
        CHECK(header->size % ALIGNMENT == 0U);
        if (header->next != NULL) {
            CHECK(header->next->size >= sizeof(header_t) + ALIGNMENT);
        }
        memset(pointer, (int)(size & 0xffU), size);
        lattice_free(pointer);
        CHECK(debug_validate_heap() == 0);
    }
    report_case("split boundaries, 600 request sizes");
}

static void test_realloc_paths(void)
{
    unsigned char *block = lattice_malloc(2048U);
    void *shrunk;
    void *grown_in_place;
    void *moved;

    CHECK(block != NULL);
    for (size_t index = 0U; index < 2048U; ++index) {
        block[index] = (unsigned char)(index * 13U);
    }

    shrunk = lattice_realloc(block, 64U);
    CHECK(shrunk == block);
    CHECK(header_for(shrunk)->requested == 64U);
    {
        int intact = 1;

        for (size_t index = 0U; index < 64U; ++index) {
            if (block[index] != (unsigned char)(index * 13U)) {
                intact = 0;
            }
        }
        CHECK(intact);
    }
    CHECK(debug_validate_heap() == 0);

    grown_in_place = lattice_realloc(block, 1000U);
    CHECK(grown_in_place == block);
    CHECK(header_for(block)->requested == 1000U);
    {
        int intact = 1;

        for (size_t index = 0U; index < 64U; ++index) {
            if (block[index] != (unsigned char)(index * 13U)) {
                intact = 0;
            }
        }
        CHECK(intact);
    }
    CHECK(debug_validate_heap() == 0);

    for (size_t index = 0U; index < 1000U; ++index) {
        block[index] = (unsigned char)(index * 29U + 7U);
    }
    moved = lattice_realloc(block, 8U * 1024U * 1024U);
    CHECK(moved != NULL);
    CHECK(moved != block);
    {
        int intact = 1;

        for (size_t index = 0U; index < 1000U; ++index) {
            if (((unsigned char *)moved)[index] !=
                (unsigned char)(index * 29U + 7U)) {
                intact = 0;
            }
        }
        CHECK(intact);
    }
    CHECK(debug_validate_heap() == 0);

    shrunk = lattice_realloc(moved, 32U);
    CHECK(shrunk == moved);
    CHECK(header_for(moved)->requested == 32U);
    {
        int intact = 1;

        for (size_t index = 0U; index < 32U; ++index) {
            if (((unsigned char *)moved)[index] !=
                (unsigned char)(index * 29U + 7U)) {
                intact = 0;
            }
        }
        CHECK(intact);
    }
    CHECK(lattice_realloc(moved, 0U) == NULL);
    CHECK(debug_validate_heap() == 0);
    report_case("realloc growth, shrink and move");
}

static void test_calloc_and_free_semantics(void)
{
    unsigned char *zeroed = lattice_calloc(37U, 11U);
    void *fresh;

    CHECK(zeroed != NULL);
    CHECK(header_for(zeroed)->requested == 37U * 11U);
    for (size_t index = 0U; index < 37U * 11U; ++index) {
        CHECK(zeroed[index] == 0U);
    }
    memset(zeroed, 0xa5, 37U * 11U);
    lattice_free(zeroed);
    lattice_free(NULL);
    CHECK(debug_validate_heap() == 0);

    fresh = lattice_realloc(NULL, 33U);
    CHECK(fresh != NULL);
    CHECK(header_for(fresh)->requested == 33U);
    CHECK(lattice_realloc(fresh, 0U) == NULL);
    CHECK(debug_validate_heap() == 0);
    report_case("calloc zeroing and free NULL semantics");
}

static void test_size_overflow(void)
{
    void *block = lattice_malloc(64U);
    void *result;

    CHECK(block != NULL);
    memset(block, 0x5a, 64U);

    errno = 0;
    CHECK(lattice_malloc(SIZE_MAX) == NULL);
    CHECK(errno == ENOMEM);
    errno = 0;
    CHECK(lattice_malloc(SIZE_MAX - (ALIGNMENT - 1U)) == NULL);
    CHECK(errno == ENOMEM);
    errno = 0;
    CHECK(lattice_malloc(SIZE_MAX - 64U) == NULL);
    CHECK(errno == ENOMEM);
    errno = 0;
    CHECK(lattice_calloc(SIZE_MAX / 4U + 1U, 4U) == NULL);
    CHECK(errno == ENOMEM);
    errno = 0;
    CHECK(lattice_calloc(SIZE_MAX, 2U) == NULL);
    CHECK(errno == ENOMEM);
    errno = 0;
    CHECK(lattice_calloc(0U, 64U) == NULL);
    CHECK(lattice_calloc(64U, 0U) == NULL);
    errno = 0;
    CHECK(lattice_malloc(0U) == NULL);
    CHECK(errno == 0);

    errno = 0;
    result = lattice_realloc(block, SIZE_MAX);
    CHECK(result == NULL);
    CHECK(errno == ENOMEM);
    for (size_t index = 0U; index < 64U; ++index) {
        CHECK(((unsigned char *)block)[index] == 0x5aU);
    }
    lattice_free(block);
    CHECK(debug_validate_heap() == 0);
    report_case("size arithmetic overflow");
}

static void test_heap_reset(void)
{
    header_t *first = debug_heap_head();
    size_t span = heap_span();

    CHECK(first != NULL);
    CHECK(first->magic == MAGIC_FREE);
    CHECK(first->next == NULL);
    CHECK(first->size == span);
    report_case("fully freed heap collapses to one block");
}

#if !defined(SANITIZER_BUILD)
static size_t read_vm_size(void)
{
    char buffer[256];
    int descriptor = open("/proc/self/statm", O_RDONLY);
    ssize_t length;
    size_t pages = 0U;
    size_t index = 0U;
    long page_size = sysconf(_SC_PAGESIZE);

    if (descriptor < 0) {
        return 0U;
    }
    length = read(descriptor, buffer, sizeof(buffer) - 1U);
    if (close(descriptor) != 0) {
        return 0U;
    }
    if (length <= 0 || page_size <= 0) {
        return 0U;
    }
    buffer[(size_t)length] = '\0';
    while (index < (size_t)length && buffer[index] >= '0' &&
           buffer[index] <= '9') {
        pages = pages * 10U + (size_t)(buffer[index] - '0');
        ++index;
    }
    if (index == 0U) {
        return 0U;
    }
    return pages * (size_t)page_size;
}

static int exhaustion_child(void)
{
    void *blocks[EXHAUSTION_LIMIT];
    size_t count = 0U;
    size_t virtual_size = read_vm_size();
    struct rlimit limit;

    if (virtual_size == 0U || virtual_size > SIZE_MAX - EXHAUSTION_HEADROOM) {
        return 77;
    }
    limit.rlim_cur = (rlim_t)(virtual_size + EXHAUSTION_HEADROOM);
    limit.rlim_max = limit.rlim_cur;
    if (setrlimit(RLIMIT_AS, &limit) != 0) {
        return 77;
    }

    errno = 0;
    while (count < EXHAUSTION_LIMIT) {
        void *pointer = lattice_malloc(EXHAUSTION_BLOCK);

        if (pointer == NULL) {
            break;
        }
        blocks[count] = pointer;
        ++count;
    }
    if (count == 0U) {
        return 78;
    }
    if (count == EXHAUSTION_LIMIT) {
        return 79;
    }
    if (errno != ENOMEM) {
        return 80;
    }
    if (debug_validate_heap() != 0) {
        return 81;
    }
    for (size_t index = 0U; index < count; ++index) {
        lattice_free(blocks[index]);
    }
    if (debug_validate_heap() != 0) {
        return 82;
    }
    return 0;
}
#endif

static void test_exhaustion(void)
{
#if defined(SANITIZER_BUILD)
    ++case_count;
    printf("%-44s: SKIP under sanitizers\n", "address-space exhaustion");
#else
    pid_t child = fork();
    int status = 0;
    int code = 0;

    CHECK(child >= 0);
    if (child == 0) {
        _exit(exhaustion_child());
    }
    CHECK(waitpid(child, &status, 0) == child);
    if (WIFEXITED(status)) {
        code = WEXITSTATUS(status);
    }
    if (code == 77 || code == 78 || code == 79) {
        ++case_count;
        printf("%-44s: SKIP (limited address space unavailable)\n",
               "address-space exhaustion");
        return;
    }
    CHECK(code == 0);
    report_case("address-space exhaustion");
#endif
}

static int run_death_child(void (*function)(void))
{
    pid_t child = fork();
    int status = 0;

    if (child < 0) {
        return -1;
    }
    if (child == 0) {
        function();
        _exit(0);
    }
    if (waitpid(child, &status, 0) != child) {
        return -1;
    }
    if (WIFSIGNALED(status)) {
        return WTERMSIG(status);
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void child_double_free(void)
{
    void *pointer = lattice_malloc(64U);

    if (pointer == NULL) {
        _exit(90);
    }
    lattice_free(pointer);
    lattice_free(pointer);
}

static void child_double_free_after_merge(void)
{
    void *left = lattice_malloc(64U);
    void *right = lattice_malloc(64U);

    if (left == NULL || right == NULL) {
        _exit(90);
    }
    lattice_free(right);
    lattice_free(left);
    lattice_free(right);
}

static void child_stale_free_after_reissue(void)
{
    void *first = lattice_malloc(64U);
    void *second;

    if (first == NULL) {
        _exit(90);
    }
    lattice_free(first);
    second = lattice_malloc(64U);
    if (second != first) {
        _exit(77);
    }
    /* The address was reissued, so this is a free of a live block. */
    lattice_free(first);
    if (debug_validate_heap() != 0) {
        _exit(91);
    }
    _exit(0);
}

static void test_double_free_detection(void)
{
    int result = run_death_child(child_double_free);

    CHECK(result == SIGABRT);
    result = run_death_child(child_double_free_after_merge);
    CHECK(result == SIGABRT);
    report_case("double-free detection");

    result = run_death_child(child_stale_free_after_reissue);
    if (result == 77) {
        ++case_count;
        printf("%-44s: SKIP (address not reissued)\n",
               "stale free after reissue limitation");
    } else {
        CHECK(result == 0);
        ++case_count;
        printf("%-44s: CONFIRMED undetected\n",
               "stale free after reissue limitation");
    }
}

int main(void)
{
    void *libc_probe;

    setvbuf(stdout, NULL, _IONBF, 0);
    printf("Adversarial allocator tests\n");

    /* Initialise the C library allocator before lattice takes over sbrk(). */
    libc_probe = malloc(4096U);
    free(libc_probe);

    test_allocation_sweep();
    test_coalesce_both_neighbours();
    test_split_boundaries();
    test_realloc_paths();
    test_calloc_and_free_semantics();
    test_size_overflow();
    test_heap_reset();
    test_exhaustion();
    test_double_free_detection();

    printf("%lu checks across %lu cases passed\n", check_count, case_count);
    return 0;
}

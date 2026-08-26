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

// Lattice prototype entry point (the allocator).
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
    if (argc > 1 && strcmp(argv[1], "--version") == 0) puts("Lattice 0.1.0-proto");
    else puts("Lattice: prototype ready");
    return 0;
}

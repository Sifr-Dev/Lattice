# Building and installing

## Sanitizer builds

```sh
make CC=gcc asan     # AddressSanitizer with leak checking
make CC=gcc ubsan    # UndefinedBehaviorSanitizer
make CC=clang sanitize
make CC=gcc tsan     # where ThreadSanitizer is supported
```

The corruption tests fork a child and require `SIGABRT`; they need `fork` and
`waitpid`, which POSIX provides.

## Install

```sh
make DESTDIR=/tmp/lattice-package PREFIX=/usr install
sh tests/install-check.sh
make uninstall
```

The installed header is `lattice.h`, the archive is `liblattice.a`, and the
allocation symbols are `lattice_*`. `make uninstall` removes the archive, the
header and the licence.

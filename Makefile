CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

all: app

app: src/main.c
	$(CC) $(CFLAGS) src/main.c -o app

test: app
	./app --version

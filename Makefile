CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -g -O0

TARGETS = clk.out scheduler.out scheduler_memory.out \
          process.out process_generator.out test_generator.out

all: build

build: $(TARGETS)

clk.out: clk.c headers.h
	$(CC) $(CFLAGS) $< -o $@

scheduler.out: scheduler.c headers.h
	$(CC) $(CFLAGS) $< -o $@

scheduler_memory.out: scheduler_memory.c buddy_allocater.c headers.h
	$(CC) $(CFLAGS) scheduler_memory.c buddy_allocater.c -o $@

process.out: process.c headers.h
	$(CC) $(CFLAGS) $< -o $@

process_generator.out: process_generator.c headers.h
	$(CC) $(CFLAGS) $< -o $@

test_generator.out: test_generator.c headers.h
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -f $(TARGETS) *.o *.log *.perf

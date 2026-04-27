# Project 1 — Cache & Memory Hierarchy with Stream Buffer Prefetching

A flexible cache simulator that models a one- or two-level memory hierarchy. The last-level cache can optionally include a stream-buffer prefetcher.

## Features

- Configurable size, associativity, and block size per level
- LRU replacement, write-back / write-allocate
- `N` stream buffers of `M` blocks each at the last-level cache (set `N=0` to disable)

## Build

```bash
make
```

## Run

```
./sim <BLOCKSIZE> <L1_SIZE> <L1_ASSOC> <L2_SIZE> <L2_ASSOC> <PREF_N> <PREF_M> <trace_file>
```

| Argument | Meaning |
|----------|---------|
| `BLOCKSIZE` | Block size in bytes (same for all levels) |
| `L1_SIZE` / `L1_ASSOC` | L1 cache size (bytes) and associativity |
| `L2_SIZE` / `L2_ASSOC` | L2 size and associativity (`0 0` = no L2) |
| `PREF_N` / `PREF_M` | Number of stream buffers and blocks per buffer (`0 0` = no prefetching) |
| `trace_file` | Path to memory access trace |

### Example

8 KB 4-way L1, 256 KB 8-way L2, 32 B blocks, 3 stream buffers × 10 blocks at L2:

```bash
./sim 32 8192 4 262144 8 3 10 gcc_trace.txt
```

## Trace format

```
r|w <hex address>
```

`r` is a load, `w` is a store. Addresses are 32-bit hex.

## Output

Cache and stream-buffer contents (MRU → LRU) followed by counters: reads, read/write misses, writebacks, prefetches, miss rate, and total memory traffic.
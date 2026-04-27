# Project 3 — Dynamic Instruction Scheduling

A cycle-accurate simulator for an out-of-order superscalar pipeline. Models register renaming, the issue queue, ROB-based retirement, and pipelined function units. Assumes perfect caches and perfect branch prediction — the focus is on data hazards and structural hazards (IQ/ROB).

## Pipeline

```
Fetch > Decode > Rename > RegRead > Dispatch > Issue > Execute > Writeback > Retire
```

- All stages are `WIDTH` instructions wide except Writeback (unbounded).
- `WIDTH` universal pipelined function units. Op-type latencies: `0` = 1 cycle, `1` = 2 cycles, `2` = 5 cycles.

## Build

```bash
make
```

## Run

```bash
./sim <ROB_SIZE> <IQ_SIZE> <WIDTH> <tracefile>
```

| Argument | Meaning |
|----------|---------|
| `ROB_SIZE` | Reorder-buffer entries |
| `IQ_SIZE`  | Issue-queue entries |
| `WIDTH`    | Superscalar width |

### Example

```bash
./sim 128 32 4 val_trace_gcc1
```

## Trace format

```
<PC> <op_type> <dest> <src1> <src2>
```

`op_type` is `0`, `1`, or `2`. A register field of `-1` means "no register".

## Output

Per-instruction timing for every dynamic instruction:

```
<seq_no> fu{<op>} src{<s1>,<s2>} dst{<d>} FE{c,d} DE{c,d} ... RT{c,d}
```

followed by the simulator command, configuration, dynamic instruction count, total cycles, and IPC.

## Sweeping configurations

`collect_data.py` runs `./sim` across a grid of IQ/ROB/WIDTH values for one or more trace files and dumps IPC results to CSV (`simulation_results_partA.csv`, `simulation_results_partB.csv`).

```bash
python3 collect_data.py
```

Edit the constants at the top of the script (`IQ_SIZES_A`, `ROB_SIZES_B`, `WIDTHS`, `BENCHMARKS`, `OPTIMIZED_IQ`) to change the sweep.
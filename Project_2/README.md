# Project 2 — Branch Predictor

Simulates three conditional branch predictors and reports misprediction rate.

## Predictors

- **Bimodal** — table of 2-bit saturating counters indexed by PC.
- **Gshare** — index = (global history register) XOR (PC bits).
- **Hybrid** — chooser table picks bimodal or gshare per branch (ECE 563).

## Build

```bash
make
```

## Run

```bash
# Bimodal: M2 PC bits index the bimodal table
./sim bimodal <M2> <tracefile>

# Gshare: M1 PC bits, N history bits
./sim gshare <M1> <N> <tracefile>

# Hybrid: K chooser bits + gshare(M1,N) + bimodal(M2)
./sim hybrid <K> <M1> <N> <M2> <tracefile>
```

| Argument | Meaning |
|----------|---------|
| `M1`, `M2` | PC bits used to index the gshare / bimodal tables |
| `N` | Global history register width |
| `K` | PC bits used to index the chooser table |

### Example

```bash
./sim gshare 9 3 gcc_trace.txt
```

## Trace format

```
<hex branch PC> t|n
```

`t` = actually taken, `n` = actually not taken.

## Output

Simulator command, total predictions, mispredictions, misprediction rate, and final contents of the prediction tables.
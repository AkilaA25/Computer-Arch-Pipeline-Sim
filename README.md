# Computer Architecture Simulators

Three C++ simulators built for ECE 463/563 (Computer Architecture) at NC State University. Each simulator reads a trace file and reports microarchitectural statistics.

## Projects

| # | Topic | Folder |
|---|-------|--------|
| 1 | Cache & memory hierarchy with stream-buffer prefetching | [`proj1/`](./proj1) |
| 2 | Branch prediction (bimodal, gshare, hybrid) | [`proj2/`](./proj2) |
| 3 | Dynamic instruction scheduling (out-of-order pipeline) | [`proj3/`](./proj3) |

## Building

Each project ships its own `Makefile`. From inside a project directory:

```bash
make          # builds ./sim
make clean    # removes build artifacts
```

All three are written in C++ and compiled with `-O3`.

## Running

Every simulator is invoked as `./sim <args> <tracefile>` and prints results to stdout. See the README inside each project folder for the exact argument list and example invocations.

## Repo layout

```
.
├── proj1/   # cache + stream buffer
├── proj2/   # branch predictors
├── proj3/   # OOO pipeline + collect_data.py
└── README.md
```
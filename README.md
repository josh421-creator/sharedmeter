# SharedMeter

A small C++ command-line tool for splitting shared water or electricity costs from meter readings.

SharedMeter takes a CSV of unit names and readings, checks the input, and allocates a supplied bill total in proportion to each unit's usage. The result is transparent and can be reviewed before anyone pays.

## Input format

```csv
unit,previous,current
Flat A,120.5,131.0
Flat B,80,88.25
```

Build with a C++20 compiler:

```sh
cmake -S . -B build
cmake --build build
./build/sharedmeter readings.csv 1250.00
```

## Design

- Rejects negative usage, duplicate unit names, and invalid readings
- Uses integer cents for bill allocation
- Assigns any rounding remainder deterministically
- Produces a CSV breakdown suitable for review

## Rattle exploration

An experimental Rattle Rust-dialect allocation companion is in [`rattle/`](rattle/README.md). It is an educational research-preview example and does not claim a formal proof of billing correctness.

## Status

Early starter. It does not handle tariffs, taxes, fixed charges, or meter rollover. Confirm the allocation rules with the people sharing the bill.

## Next steps

- Add tariff and fixed-charge modes
- Add locale-aware CSV input and explicit currency codes
- Document accounting assumptions for mixed meters

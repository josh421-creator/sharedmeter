# SharedMeter: Rattle exploration

This folder is an experimental Rattle Rust-dialect companion to the C++ utility bill allocator.

It demonstrates a practical integer allocation routine: usage proportions are floored to cents, then leftover cents are assigned by largest fractional remainder with input order as the tie-breaker.

## Important scope

This is a research-preview example, not a deployment component. The file uses Rattle's Rust dialect, which can check memory safety, but it does not include a formal contract proving the allocation's financial invariants. The Rattle toolchain itself is not security audited and Anthropic says not to use it for production or untrusted code.

Rattle supports x86-64 Linux only. Its official toolchain bootstrap has substantial resource and setup requirements, so this source is provided as a starting point rather than a ready-to-run package.

- Language: [Anthropic Rattle](https://github.com/anthropics/rattle)
- Source: `src/lib.rt`
- Function: `allocate_cents(total_cents, usage)`

Before any real billing use, add a reviewed contract for conservation, non-negative shares, and deterministic remainder allocation, then validate it in the supported Rattle environment.

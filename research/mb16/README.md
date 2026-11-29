# MB-16 — ESF replay performance research

Research question: could stable per-beam indexing reduce repeated scans of edit-save-file (ESF) records without changing the result or slowing sparse workloads?

Upstream baseline: `dwcaress/MB-System@0b843cbdb5459d33db495a67014210640ebfbe12`. This branch is a clean research reproduction from that baseline, not a production patch. The upstream source is unchanged. The generated candidate deliberately duplicates a source-derived loop to isolate the traversal experiment; production integration should share edit semantics rather than maintain duplicated rules.

## Mechanism

`src/mbio/mb_esf.c:mb_esf_apply` identifies an edit interval for a ping. The original replay scans this interval for each beam (B beams, E records: O(BE) replay work). The experiment builds stable lists of edit indices for each beam once, preserving per-beam edit order and ascending beam processing order (O(B+E) replay work; O(B+E) temporary storage). For fewer than eight records or failed allocation, the original loop remains in use. The threshold is exploratory, not hardware-tuned. No change to matching, cursor logic, edit semantics, public API or file format is intended. Allocation failure is a source-level fallback, not fault-injection tested here.

## Clean reproduction

Run workflow **MB-16 clean ESF replay research** on this branch. It builds the original library and the generated clone/candidate inside the same CMake mbio target, with the documented Ubuntu prerequisites. The original library function is the reference; the unchanged clone is a code-layout control. The benchmark uses 4096 pings per workload, six balanced permutations after warmup, medians and ranges. 78 timing scenarios cover 128/512/1024 beams, 0/1/2/4/7/8/16/64/256 edit records (where records <= beams) and all three ESF modes. 54 additional differential cases cover versions 1–3, both head offsets, repeated and out-of-range edits, all five actions, prior use counts, mixed initial flags, and ESS stream byte comparison. State and error results must match. Timing uses synthetic input and no ESS writing; the untimed parity tests exercise stream writing.

The workflow captures compiler/CPU/build information and benchmark output as downloadable artifacts. A successful run requires both parity and the complete matrix; it is not a guarantee of zero timing regression.

## Earlier experiments (not results for this clean HEAD)

- [T2](https://github.com/Johnny-Kao/mbsystem-invariant-research/actions/runs/46183316372): original prototype, 33 parity cases, up to 29.31x; sparse regression.
- [T3](https://github.com/Johnny-Kao/mbsystem-invariant-research/actions/runs/46184401186): density dispatch, 78 parity cases, up to 44.225x; residual sparse regressions.
- [T4](https://github.com/Johnny-Kao/mbsystem-invariant-research/actions/runs/46185109408): guarded-free candidate and same-source control; 24 nonzero sparse cases 0.961–1.010x relative to clone; 64 records at 512/1024 beams 12.064x/13.725x. Compiler layout affects timing; free(NULL) alone not proven causal.
- [T5](https://github.com/Johnny-Kao/mbsystem-invariant-research/actions/runs/46186140237): **failed to obtain usable real replay evidence**, not an algorithm failure. One published M126 line downloaded (18,957,624 bytes), but its original ESF was empty; two further downloads returned HTTP 503. Three upstream survey fixtures produced header-only ESF via mbgetesf -M1. Zero valid replay cases. No end-to-end speedup claim.

## Production relevance and remaining question

The official [mbgetesf manual](https://github.com/dwcaress/MB-System/blob/0b843cbdb5459d33db495a67014210640ebfbe12/src/man/man1/mbgetesf.1) describes storing beam flags and applying them with mbprocess. [mbprocess](https://github.com/dwcaress/MB-System/blob/0b843cbdb5459d33db495a67014210640ebfbe12/src/utilities/mbprocess.cc#L4999) calls replay for each survey ping when nonempty ESF is enabled. The maintainer's [production postprocessing script](https://github.com/dwcaress/MB-System-Tutorial/blob/main/production_mode_scripts/step02_postprocess.cmd) uses mbeditviz followed by mbprocess twice. This establishes ordinary workflow reachability, not the frequency of >=8 records per ping or the fraction of runtime spent in ESF replay. The public survey used in T5 is [M126 processed bathymetry](https://doi.org/10.1594/PANGAEA.957033).

A useful maintainer discussion would ask whether edit-heavy replay is a practical bottleneck, whether representative nonempty ESFs are available, and whether a minimal density-gated implementation would be welcome. No upstream claim of a production bottleneck, measured end-to-end acceleration, or complete parity across arbitrary files. No issue or PR has been submitted. Check upstream contribution policy before external submission.

# Fixed16 page grouping research

This isolated original scalar experiment compares three immutable 64 KiB
window layouts: independent 4 KiB pages, four adjacent logical pages, and
four pages in one stable signature-ranked group. All use the unchanged
original common CPU block codec V1. Each complete price includes the manifest,
per-frame digest and offset table, sixteen-page map, and detached 192-byte
commit. Allocation is an explicit 4 KiB rounding model, not disk measurement.

The fixed invented twelve-window cohort and one deterministic single-byte
change per window were selected before codec results. The exact direct GNU
14.2 strict and ASan/UBSan correctness observations both completed 24 windows,
576 frame offers, all three modes on the designated extra fixture, and 432 cold
page restores. Full bytes and independent hashes matched. The two profiles
produced identical receipts; leak detection was disabled because the
protected environment did not support it.

For this **invented cohort only**, independent complete wire cost totaled
436391 bytes versus 337918 bytes for the selected modes (22.56 percent less).
The 4 KiB allocation model totaled 548864 versus 491520 bytes (10.45 percent
less). Four-page grouping selected adjacent layout 14 times and ranked layout
10 times. The worst selected cold logical page required decoding 16384 bytes,
reading 16976 logical bytes and at most seven modeled 4 KiB ranges. The COW
experiment constructs a complete new immutable window and preserves the exact
old body and detached commit during that operation; it is not a physical
filesystem flush, crash or power-loss result.

This is not a natural workload or benchmark victory, compression throughput
measurement, GPU result, physical allocation proof, mounted-volume format or
product default. There is no user-data path, external corpus, network lookup,
driver, installer, Store artifact or distribution authorization in this
experiment. No architecture replacement is selected.

The standalone CMake graph is deliberately default-off and separate from any
product or common research graph. It admits only the specified external Linux
GNU 14.2 development profile with an explicit opt-in and exact source roles.
It contains two direct C++ translation units, no install or package target.
The actual earlier direct compile/link/run receipt is not a CMake or Ninja
execution receipt. Windows/GPU/native runtime requires a separate qualification.

See the repository licensing index for conditional original-source scope;
independent grants and historical source rights remain intact.

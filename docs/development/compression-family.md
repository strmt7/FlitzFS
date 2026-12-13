# Flitz compression research boundary

[FlitzZip](https://github.com/strmt7/FlitzZip) makes and restores archives; it owns the FLZIP
format and its compatibility tests. [FlitzFS](https://github.com/strmt7/FlitzFS) is a separately
qualified compressed filesystem that owns its disk format, mount semantics,
and recovery. [FlitzRAM](https://github.com/strmt7/FlitzRAM) is future research into lossless,
application-owned Windows memory buffers, not a system-memory replacement.

Share research questions, independently reviewed lossless test vectors,
benchmark and provenance conventions, and hardware-neutral interfaces when
measurements justify them. Do not copy one product's implementation into
another, borrow a license by implication, or add an automatic cross-repository
fetch or a shared runtime dependency. A future shared component needs its
own ownership, license, version, tests, and explicit approval. Keep the
products buildable and testable independently.

For each research run, retain the input manifest and SHA-256, license and
exact versions, Windows build and hardware, backend and residency, unit
size, complete output bytes, elapsed time, peak resources, and independent
exact restore. Benchmark drivers must name their boundary: archive
create/restore; filesystem I/O, metadata and recovery; or owned-buffer
compression and retrieval. Archives count the full index and footer;
filesystems include recovery and read/write amplification; memory experiments
count net resident savings and tail latency under controlled pressure. RAM
staging for an archive test is not a memory-compression experiment. Do not
pool these results or transfer a claim without a matching experiment. Keep logs and
fixtures with sensitive, local or commercial-use-restricted data out of
public Git. Do not open GitHub issues unless the maintainer explicitly asks.

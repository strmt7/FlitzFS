# DirectStorage 1.4 and collective compression

## Runtime route and codec choices

Microsoft released DirectStorage 1.4 and Game Asset Conditioning Library 1.2 on
December 1, 2026. A Zstandard queue uses `CreateQueue1` and declares
`DSTORAGE_COMPRESSION_FORMAT_ZSTD`. Check `GetCompressionSupport` on the actual
adapter and driver. Microsoft reports CPU fallback for Zstandard on some GPUs.
Its developer guide specifies CPU decompression for ordinary memory destinations,
including `DSTORAGE_REQUEST_DESTINATION_MEMORY`.
[Release announcement](https://devblogs.microsoft.com/directx/directstorage-1-4-and-the-game-asset-conditioning-library-1-2-are-now-available/) ·
[SDK 1.4.0](https://www.nuget.org/packages/Microsoft.Direct3D.DirectStorage/1.4.0) ·
[Developer guidance](https://github.com/microsoft/DirectStorage/blob/main/Docs/DeveloperGuidance.md)

A FlitzFS caller normally receives bytes in ordinary memory. Treat DirectStorage
as a candidate for an explicit D3D12 resource consumer. A filesystem path that
submits to a GPU resource and then reads the result back must earn its place
through measured end-to-end latency. The comparison must include input
capture, dependency reads, submission, fence wait, GPU-to-CPU copies, and the
time at which the caller receives verified bytes. Keep the existing CPU
reader as the reference for all stored representations.

Microsoft recommends testing Zstandard requests up to 256 KiB. GDeflate splits
work into 64 KiB tiles, while DirectStorage's Zstandard GPU implementation gets
parallelism from multiple requests in flight. Compare 16, 64 and 256 KiB
restart units with fixed downstream access patterns and bounded staging. Use
the vendor benchmark to understand dispatch and transfer costs, then run the
same reads through the FlitzFS client path. AMD lists an optional December 2
retail developer driver for its new Agility SDK support. Record the supported
route and actual installed driver on each qualified system.
[Microsoft benchmark](https://github.com/microsoft/DirectStorage/blob/main/Samples/GpuDecompressionBenchmark/README.md) ·
[AMD December update](https://gpuopen.com/learn/amd-directx12-agility-sdk-december-2026/)

GACL's reversible BCn component shuffle is a reasonable asset-specific
control. Verify the exact inverse on the original bytes. Zstandard 1.6.0 is
already pinned in FlitzFS. The December 2 upstream format document describes
the distinction between raw context and a trained dictionary with entropy
tables. An upstream issue requests parallel decompression within standard
frames. Schedule independent restart units today and measure the read cost of
any longer dependency chain. Keep standard Brotli and LZMA2 as independent
size controls, and AMD Brotli-G, GDeflate and nvCOMP as GPU comparators where
equipment and CPU decode support permit them.
[GACL](https://github.com/microsoft/Game-Asset-Conditioning-Library) ·
[Zstandard 1.6.0](https://github.com/meta/zstd/releases/tag/v1.6.0) ·
[Format notes](https://github.com/meta/zstd/blob/dev/doc/zstd_compression_format.md) ·
[Zstandard upstream discussion](https://github.com/facebook/zstd/issues/4775) ·
[Brotli-G](https://gpuopen.com/brotlig-sdk/) ·
[nvCOMP](https://docs.nvidia.com/cuda/nvcomp/index.html)


### December 5 CPU follow-up

The [official Zstandard release listing](https://github.com/meta/zstd/releases)
still identifies 1.6.0 as latest on December 5. FlitzFS already
pins it. Upstream notes a data-correctness fix for multithreaded
prefix compression; the current native prefix path creates a
fresh bounded context, and the group staging path independently
decodes and compares every newly encoded member before accepting
it. Make its single-thread and content-size parameters explicit
as in the ordinary and cold encoder paths; compare exact emitted
frames before considering any parameter change.

The present prefix encoder tries levels 3 and 13 under the
same counted 2 MiB Zstandard allocation cap and 17-bit window.
A further CPU-only experiment can shadow a predeclared bounded
parser portfolio (for example levels 3/6/9/13/16/19, and adjusted
compression parameters where the pinned size estimator exceeds
the same cap). Record actual allocator peaks, frame bytes,
independent exact decode and complete protected group allocation
at both geometries. Compare the existing portfolio and strong
independent compression on frozen revision extents. A smaller
frame that does not change occupied allocation is not a complete
size improvement. This can improve the existing standard
prefixed frame without adding a decoding method.

The December 5 shadow measured all 21 fixed settings on 30
aligned and unrelated source pairs. The explicit settings preserve
the original frame bytes. 510 alternatives decode exactly within
the actual cap, 120 refuse memory. Although the best alternative
reduces 277 aligned member-frame bytes, the strong-independent
protected allocation model shows no additional aligned saving
at either geometry. The extra parser portfolio is not adopted.
[Measurement and constraints](../evidence/cloud-prefix-portfolio-2026-12-05.json)

[ZipLLM, NSDI 2026](https://www.usenix.org/conference/nsdi26/presentation/wang-zirui)
reports sparse bitwise changes within related model families and
tensor-local deduplication/XOR compression. This is specialized
model storage evidence, not a general writable filesystem result.
Use a separately fixed numerical/binary related and unrelated
cohort to measure our existing modular delta, XOR, byte-plane
and shared-base methods against ordinary independent encoding,
with full owner lifetime and read costs. Do not copy its model
or claim its results for arbitrary files.

The fixed synthetic numerical matrix now compares ordinary, strong
cold and collective orderings with actual protected image and selector
bytes. The four related cohorts save 73.25% at 4 KiB and 58.33% at
64 KiB with fixed group-then-cold over the strongest independent
arm; all unrelated controls tie. This is evidence for the existing
lossless collective path on these inputs, not a general model
compression or GPU performance claim. Quantized input reveals costly
multiple base records and increased short-range reads; measure the
base charge and nomination recall separately rather than raising
parser levels. [Complete numerical receipt](../evidence/cloud-numeric-collective-2026-12-05.json)

## What saved space in the CPU screening

The existing frozen PostgreSQL and SQLite revision corpora include short-file
variants and unrelated controls. Split files into 64 KiB restart units and
give every arm the same exact-duplicate sharing control. Compare the smallest
independent result from raw, Zstandard levels 3, 13 and 19, Brotli qualities 9
and 11, and LZMA2 preset 6 in an XZ stream. Independently decode and compare
every trial. Price all accepted outputs with FlitzFS's mirrored packed rebuild
estimator, including per-record headers, bank rounding and object index pages.
This estimator measures the proposed paged object layer. A production
qualification run must include the mounted namespace, selector, allocation
history and work needed to publish or retire dependencies.
[Frozen PostgreSQL inputs](../evidence/cloud-postgresql-held-out-packing-2026-12-02.json) ·
[Frozen SQLite inputs](../evidence/cloud-sqlite-held-out-packing-2026-12-02.json) ·
[Screening receipt](../evidence/cloud-collective-context-screening-2026-12-03.json)

| Corpus | Failure unit | Best independent | Earlier extent still live | Earlier extent with extra retention reserve |
| --- | ---: | ---: | ---: | ---: |
| PostgreSQL revisions | 4 KiB | 744 KiB | 576 KiB | 744 KiB |
| PostgreSQL revisions | 64 KiB | 1,024 KiB | 896 KiB | 1,024 KiB |
| SQLite revisions | 4 KiB | 560 KiB | 480 KiB | 560 KiB |
| SQLite revisions | 64 KiB | 896 KiB | 768 KiB | 896 KiB |
| PostgreSQL short files | 4 KiB | 56 KiB | 48 KiB | 56 KiB |
| SQLite short files | 4 KiB | 48 KiB | 48 KiB | 56 KiB |

Both short cohorts occupied 384 KiB in the three 64 KiB arms. The aligned arm
uses the corresponding earlier 64 KiB extent of the same file as a raw Zstandard
prefix and charges a 32-byte dependency envelope per selected member. The
reserve arm adds the encoded costs of the distinct referenced earlier extents
as a conservative retention charge. The strongest result depends on earlier
bytes remaining live without additional backing allocation. The one-corpus
trained dictionaries at 4 and 8 KiB failed to improve the independent
portfolio after paying for their records. Paid 8, 16 and 32 KiB projections of
earlier extents earned zero selections in this screening.

A November upstream report describes a difference between the documented and
retained content when `ZDICT_finalizeDictionary` runs out of output space. The
pinned 1.6.0 implementation shortens the content length and copies from the
original start. Future custom training comparisons should identify the actual
retained dictionary bytes after finalization and charge the complete header
and body. The experimental block-level sequence producer receives an empty
history buffer in that version. It can compare standalone parsing work while
the regular compressor supplies the context-aware reference.
[Dictionary issue](https://github.com/meta/zstd/issues/4909) ·
[Pinned dictionary source](https://github.com/meta/zstd/blob/v1.6.0/lib/dictBuilder/zdict.c) ·
[Pinned sequence producer contract](https://github.com/meta/zstd/blob/v1.6.0/lib/zstd.h)

### Earlier-file retirement

A follow-up prices the selected object image after removing the earlier files
and keeping every surviving file, exact alias and referenced context. It checks
every subset of the eligible earlier anchors. At both failure units, the
smallest post-retirement footprint ties independent encoding for all four
cohorts. Keeping all selected contexts also ties size, while retaining one to
six otherwise unowned anchor records. An equal-size choice can therefore favor
independent reads, once the rewrite costs and snapshot owners are accounted for.

The native dense retirement replay exercises the current shared-base format.
It retires the earlier files through the owning session, holds the old snapshot
across publication and independently verifies the selected result after release.
Existing materialized grouping saved 64 KiB in each 4 KiB corpus and tied
independent encoding in both 64 KiB cases. This provides a concrete baseline
for a proposal to reuse existing standalone extents as context.
[Native retirement profile](../BENCHMARK_PROTOCOL.md#dense-rewrite-with-earlier-file-retirement) ·
[Modeled and native retirement evidence](../evidence/cloud-context-retirement-review-2026-12-03.json)

Allowing cold sealing lowered the initial 4 KiB image sizes further. The next
edit and retirement erased that extra saving in both corpora. Final sizes and
fixed-range read bytes matched ordinary grouping, with the old files kept or
removed. Price the initial seal's extra writes and fences when a workload
expects to rebuild again after short edits.
[Cold sealing comparison](../evidence/cloud-cold-seal-retirement-2026-12-03.json)

Moving the same offer until after the last edit, unlink and snapshot release
saved 128 KiB beyond ordinary grouping in both 4 KiB corpora. Each final image
was 192 KiB smaller than independent compression. The added seal wrote
2.5–2.8 MB, and fixed-range backing reads rose in PostgreSQL and fell in SQLite.
All 64 KiB offers held their prior layout without extra writes or fences.
[Quiescent sealing comparison](../BENCHMARK_PROTOCOL.md#cold-sealing-after-the-last-edit)

After reopening, both deferred seals kept their smaller footprint through one
short write. Ordinary compaction after eight further edits eliminated that
footprint difference. Reopen read about 1.1 MB more on the sealed paths. Use
reopen frequency and rewrite cost when evaluating workloads for cold sealing.
[Resumed-write comparison](../BENCHMARK_PROTOCOL.md#writes-after-reopening-a-cold-image)

## Implementation and acceptance order

1. Add a shadow price for using an already live, independently decodable extent
   as context. Bind it to the checked object ID, generation and byte digest.
   Use known content candidates to find similar extents so the path also works
   for renamed files. Keep the test's filename-aligned arm as a control for
   candidate discovery. Restrict a member to one independently decodable
   context and include its bytes, lookup and decoding in the read budget.
2. Price both lifetimes before enabling publication. When the original owner
   disappears, keep the charged context if it still wins after rebuilding.
   Otherwise re-encode surviving members independently and release the context
   after every reader pin drains. Compare exact settled allocations after each
   overwrite, unlink and restart, with every acknowledged byte checked through
   the independent CPU reader.
3. Use a held-out matrix of revision trees, build outputs, small text/JSON,
   already compressed inputs and deterministic noise. Compare against strong
   independent codecs and the existing shared-base engine. Include solid
   archive size as an offline reference, plus plain and compressed NTFS on
   the qualified client. Measure first random-read and warm-read latency,
   p95 write and flush cost, temporary copy capacity and recovery time.
4. Evaluate a D3D12 consumer path only on a qualified Windows system with
   measured adapter support. Compare CPU Zstandard, the existing AMD LZ4
   route, DirectStorage Zstandard and GDeflate using identical requested bytes
   and access traces. Count queue depth, copies and fallback so decode
   throughput reflects delivered work. Promote a representation or route after
   it wins its declared workload bounds and passes the recovery and compatibility gates.
   [Release acceptance](../RELEASE_EXECUTION_PLAN.md#current-gate-ledger)

## December 5: separate discovery coverage from publication timing

The December 1 DirectStorage 1.4 release and current developer guidance
were rechecked. Zstd's GPU path is a resource-declared D3D12 decode route,
not evidence that a system-memory filesystem read is faster. Keep codec
and transform resources separately admitted and charge any future
device path through delivered, independently verified bytes.
[Microsoft release](https://devblogs.microsoft.com/directx/directstorage-1-4-and-the-game-asset-conditioning-library-1-2-are-now-available/) ·
[Developer guidance](https://github.com/microsoft/DirectStorage/blob/main/Docs/DeveloperGuidance.md)

RubikFS's immutable similarity ordering and ZipLLM's model-family
analysis motivate discovering separated related data; MedFS's writable
delta-maintenance study motivates charging the subsequent publications.
These are design inputs, not comparable FlitzFS measurements. Zstd's
dictionary training API takes sample sets, and its CLI exposes a training
memory limit. The earlier prefix portfolio did not establish
a net protected-allocation benefit for a new dictionary format.
[RubikFS, FAST 2026](https://www.usenix.org/conference/fast26/presentation/huang) ·
[ZipLLM, NSDI 2026](https://www.usenix.org/conference/nsdi26/presentation/wang-zirui) ·
[MedFS, FAST 2025](https://www.usenix.org/conference/fast25/presentation/wu) ·
[Zstd dictionary API](https://github.com/meta/zstd/blob/dev/lib/zdict.h) ·
[Zstd CLI manual](https://github.com/meta/zstd/blob/dev/programs/zstd.1.md) ·
[Prefix portfolio](../evidence/cloud-prefix-portfolio-2026-12-05.json)

Our same-file-set scale profiles establish a concrete writable tradeoff:
bounded historical ordinal observations recover 92,528,640 additional
protected bytes across 12 related comparisons, but add 741 group
publications and substantial provider work. The distinct next question
is whether a checked, memory-bounded delayed settlement can preserve
the same final allocation with fewer intermediate publications.
Test actual pair-only, triple, mixed family sizes and separated holdouts
under the same independent reader, complete allocation and read contract.
The first all-geometry trial exposed two small but actual fine-granularity
size losses despite unchanged members/bases. The initial constrained full
commit-unit automatic-codec mirror-isolation policy preserved all fine eager results
and saved another 10,092,544 protected bytes and 189,723,527 maintenance
read bytes across the coarse related matrix. The next question was actual
fine-geometry record composition, not more discovery. Actual selected
base/member attribution shows that same-base whole-group prefix selection
caused the two losses, so the new sparse member portfolio independently
prices the real outer encoding within a checked base family. It preserves
the existing representative grants, removes both losses in the isolated
reconstruction and saves 3,325,952 bytes across the 192 shipped-policy
profiles without a loss. The full fine delayed-policy matrix now qualifies actual 4 KiB mirrors
with the existing automatic-codec condition. An independent coarse
holdout identified layout-dependent price ties, recovered by one
generation-bound final retry rather than a different reference or codec.
The 240 actual profiles have no selected size losses, and fine related
pairs retain size/counts while reducing maintenance reads and writes.
The actual selected read traces now reveal a representation-dependent
partial-read cache limitation: same-size or smaller coarse selections may
leave a hot member ordinary, causing repeated provider reads. The
bounded CPU-only partial-member pool preserves the original tile and
base grants and exact descriptor/backreference lookups. No new codec,
persisted index, GPU route or altered explicit decode-route contract.
Next measure dependency-aware placement.
[Partial member cache](../evidence/cloud-partial-member-cache-2026-12-05.json)
[Scale study](../evidence/cloud-numeric-scale-2026-12-05.json) ·
[Cross-window controller](../evidence/cloud-ordinal-history-2026-12-05.json) ·
[Delayed publication](../evidence/cloud-ordinal-deferred-2026-12-05.json) ·
[Compatible member portfolio](../evidence/cloud-compatible-member-portfolio-2026-12-05.json) ·
[Qualified fine settlement](../evidence/cloud-fine-delayed-settlement-2026-12-05.json) ·
[Selected scale reads](../evidence/cloud-scale-selected-read-trace-2026-12-05.json)

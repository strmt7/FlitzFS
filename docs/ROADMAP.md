# Development gates and acceptance criteria

## Current local development

Use the [stable release execution plan](RELEASE_EXECUTION_PLAN.md) for current
priorities, the [detailed implementation tickets](IMPLEMENTATION_PLAN.md#next-implementation-tickets)
for source-level handoffs, and the [current review receipt](evidence/release-plan-refresh-2026-11-23.json)
for scope and evidence. The entries below retain implementation history.

The one-call dense allocator quote measures the mapped windows eligible for
retirement under the current paired roots, with no retained image owner.
It supplies a packed size floor for evaluating local reclamation. Dispatch
requires explicit proof of reader and range ownership plus a comparison of
reclamation cost under foreground demand.
[Live quote and next steps](development/CPU_CONTINUATION_2026-12-01.md#e05--complete-size-compression-comparison)

The live session resumes its metadata and allocation quote across bounded
turns. The WinFsp adapter accepts caller-supplied read-only turns under its
idle admission rules. An automatic policy still needs to compare live cost
and space pressure. The explicit CPU batch verifies ownership and can free
disjoint units in one directory across two fences. Mounted latency and
sustained settlement remain open.
[WinFsp quote admission](WINFSP_OWNED_CONTROLLER.md#content-events-and-bounded-work) ·
[Interior retirement evidence](evidence/cloud-dense-grouped-retirement-2026-12-04.json)

The cloud indexed comparison checks changed ownership and leaf bindings
against the full CPU recovery oracle. The next attach work needs a
persistent summary that binds branch reachability, allocation and
retained readers to the checked generation.
[Cloud ownership evidence](evidence/cloud-indexed-ownership-2026-11-30.json)

Verified LZ4 write candidates can skip CPU re-encoding when they leave
the protected append size unchanged. Qualified write routes can prepare
one worker while the CPU serves callbacks. The next AMD comparison needs
ordinary client demand, preparation costs, useful output and settled
volume size.
[Prepared write evidence](evidence/windows-prepared-foreground-write-2026-11-25.json)
[Allocation and device evidence](evidence/windows-verified-lz4-allocation-2026-11-25.json)

The decoded indexed audit now groups adjacent mirror reads. The 16,384-file
fixture used 44% fewer backing reads at writable reopen with the same byte
coverage. Incremental admission still requires the shadow ownership
differential against the complete audit.
[Current indexed reopen evidence](evidence/indexed-decoded-reopen-runs-2026-11-25.json)

Background CPU preparation can continue on disjoint discovered groups while
a full batch runs on AMD. Current host trials verified the overlap and CPU
readback. Complete-operation throughput and mounted AMD qualification remain
release work.
[Full-batch overlap evidence](evidence/windows-amd-full-batch-overlap-2026-11-21.json)

The [indexed volume-file provider](PERSISTENT_VOLUME_FILE.md) retains the
head, indexed data and funded advice together. It supports exclusive
creation, CPU inspection and checked writable reopening through the WinFsp
adapter. Model and SDK tests exercise recovery after interruption. The
helper's qualified file attachment keeps the exclusive handle during detach
and can exit after a clean join. The paired sparse provider can publish
a smaller verified image and release the old allocation after reader
retirement. Interactive Explorer qualification, incremental evacuation under
concurrent writes and physical power-failure qualification remain release work.
[Persistent reclamation validation](evidence/windows-sparse-volume-reclamation-2026-11-19.json)

The qualified Explorer build accepts explicit create and open requests for
volume files. The signed WinFsp guest exercised both backings, refused a
duplicate create, and reopened the persistent volume in a fresh helper
process. The CPU inspector recovered the bytes after clean retirement.
[Mounted volume-file validation](evidence/windows11-mounted-volume-activation-2026-11-21.json)

Paired file retirement now wakes on the last old-image reader's release.
The Windows fixture accepted a foreground write to the new image while
two readers kept the old image pinned. The final reader woke retirement
once, and an independent CPU reader recovered the later write.
[Reader release evidence](evidence/paired-range-reader-wake-2026-11-20.json)

An indexed volume with reclaimable history can now start automatic paired
reclamation after restart. The two geometry models retained the previous
reader and recovered the exact acknowledged data after releasing its range.
Carry the same restart and pin sequence into the integrated Windows workload.
[Reopen and reclamation evidence](evidence/reopened-reclamation-2026-11-21.json)

Indexed compaction now tries stronger encoding during its existing copy.
The public-derived code, documentation and mixed inputs used 5.0–7.1%
less space in the verified compacted image. Candidate writes and the
backing bytes read in whole-file checks fell on those inputs. Mounted interference
remains open.
[Cold encoding evidence](evidence/indexed-cold-encoding-2026-11-20.json)

Cold encoding coverage now survives restart through existing funded advice
checkpoints. The paired-volume test preserved replayed foreground writes
and reconsidered them for compression after reopening. It also verified
CPU readback with interrupted advice and with changed image or codec bindings.
[Cold coverage evidence](evidence/indexed-cold-coverage-2026-11-20.json)

Newly written volumes can earn a cold copy from measured record savings.
The Windows owner samples without writes and reserves the private copy
from committed input. Candidate storage grows incrementally. The tested
code, documentation and mixed images shrank by 39.5–45.8% including
compaction of their metadata and append history. Independent CPU
readback matched each input.
[Screened cold compaction evidence](evidence/screened-cold-compaction-2026-11-20.json)

The [repository overview](REPOSITORY_OVERVIEW.md) records the architecture
decisions and measured baseline. The [implementation plan](IMPLEMENTATION_PLAN.md)
defines the current work packages, dependencies and release gates. The snapshots
below retain the behavior qualified at their exact source.

The installed AMD route resolves its worker and compute module relative to
the application and accepts independently matched adapter identities on
multi-adapter systems. Three matched live GPU writes kept their source bytes
and occupied size intact. Work of this shape stays on CPU under the measured
policy. The next GPU gate is improved end-to-end cost or stored size across
finite work windows, followed by ordinary mounted integration.
[Installed AMD evidence](evidence/installed-amd-routing-2026-11-18.json)

The AMD copy matcher compares full words within verified extent bounds.
Sixteen live paired exchanges retained exact CPU reply parity, and a
foreground cancellation recovered through CPU grouping. Stream and slab
setup dominated the paired runs. Qualify finite setup reuse and measured
workload selection before preferring AMD for ordinary writes or idle work.
[Matched copy-search evidence](evidence/amd-word-copy-search-2026-11-20.json)

Approved AMD copy searches now put more extents in each admitted dispatch.
The Lucide and public code trials reduced submissions from 14 to 5 and
from 15 to 10, respectively. Their complete compacted sizes and recovered
file bytes matched. The new worker entry stays within an explicitly funded
batch. Further qualification should measure the remaining setup cost and
interference across larger natural workloads.
[Live dispatch evidence](evidence/amd-wide-copy-dispatch-2026-11-20.json)

AMD grouping now queues transfers with its low-priority kernels on the
same stream. Matched public fixtures used less peak host memory and
retained their occupied sizes and exact CPU readback. Startup still
dominates short GPU batches. Workload selection and sustained mounted
throughput remain qualification work.
[Same-stream transfer evidence](evidence/amd-same-stream-transfers-2026-11-20.json)

The [indexed native writer](INDEXED_NATIVE_VOLUME.md) now creates and mutates
paged names, inodes and extents through the existing path transaction API.
The 1,024-file Windows fixture verified byte readback, restart and simulated
interrupted publication. The indexed file session now preserves detached data
through final Close and reclaims large closed files in restartable batches.
Indexed managed-head selection now supports verified compaction and the
WinFsp SDK callbacks. The owned provider now selects indexed volumes,
processes the durable retirement queue on admitted background opportunities
and seals retained data after dispatcher join. Indexed memory volumes now
stage compaction from measured obsolete bytes, switch verified roots without
rescanning the data and reclaim resident pages after their last reader retires.
Persistent segment reclamation under concurrent edits remains a release gate.
Tracked directories use exact bounds for moves. The WinFsp owner fills missing
summaries during idle opportunities and retains completed progress across a
restart. [Automatic backfill](INDEXED_NATIVE_VOLUME.md#automatic-backfill)
[Compaction evidence](evidence/indexed-background-compaction-2026-11-18.json)
[Owned indexed evidence](evidence/indexed-owned-windows-2026-11-18.json)
[Managed indexed evidence](evidence/indexed-managed-winfsp-2026-11-18.json)

Indexed groups can reuse a protected base as a Zstandard prefix. The short-match
fixture fell from 606,208 to 450,560 occupied bytes across matched builds. On
held-out OpenZFS and SQLite revisions, both builds retained 483,328 bytes after
grouping. Read and maintenance costs across more workloads remain part of
compression qualification.
[Prefixed group evidence](evidence/indexed-prefixed-zstd-2026-11-20.json)

Complete AMD search windows now admit the same protected section and
prefix alternatives when idle memory can fund them. The short-match
fixture fell from 606,208 to 450,560 occupied bytes through the AMD route,
matching the CPU-only result. Public code with raw outer storage saved
8,192 bytes. The public compressed code, documentation and Lucide sets
retained their existing compacted sizes.
[Staged group comparison](evidence/indexed-staged-reference-choice-2026-11-20.json)

Indexed idle maintenance can now pack short related extents into one
protected base when full-image accounting shows a reduction. Forty Lucide
SVG files used 4.0% less space, with 0.9% more sampled backing traffic
through an open file session. Two further public corpora retained their
existing layouts. Expand natural small-file trials and measure mounted
read throughput and latency.
[Packed short-extent evidence](evidence/indexed-packed-small-extents-2026-11-20.json)

Direct idle packing now considers short extents left over after similarity
search. The GitHub starter workflows and LLVM MLIR sets each used 8 KiB
less in matched CPU runs. In the mixed public set, the AMD route retained
12 advised extents and saved another 8 KiB. The mixed CPU and Lucide runs
held their previous sizes. Larger populated volumes and mounted access
measurements remain open.
[Direct packing evidence](evidence/indexed-direct-short-packing-2026-11-20.json)

A short extent without a partner can reuse verified metadata from an
earlier scan window. The controlled 64-file image saved 16 KiB after
compaction. Both 64-file public controls retained their prior occupied
sizes, and the live AMD control retained its advice and CPU readback.
[Cross-window packing evidence](evidence/indexed-cross-window-packing-2026-11-21.json)

Request-scoped index verification reduced grouped sample backing reads by
72–73% through independent CPU snapshots and 2.6–2.7% through open-file
sessions on two public revision sets. Complete compacted sizes matched between
builds. Mounted read throughput and latency remain to be measured.
[Scoped read evidence](evidence/indexed-scoped-read-metadata-2026-11-20.json)

Indexed maintenance can group numeric extents with a common modular bias
and encode their signed residuals. It selects the method using the existing
size and byte-verification rules. The AMD worker scores and packs modular
deltas for the same CPU-readable format. The expanded CPU and AMD searches
both found smaller images on two controlled shifted-bias workloads. CPU had
lower elapsed and processor cost in the matched comparison. The paged catalog
retains numeric discovery keys using available write credit. Qualify catalog
yield and routing on natural numeric workloads.
[Modular-delta members](INDEXED_NATIVE_VOLUME.md#modular-delta-members) ·
[Matched AMD trials](evidence/amd-modular-delta-2026-11-19.json) ·
[Wider predictor trials](evidence/amd-sampled-bias-2026-11-19.json) ·
[Equivalent search comparison](evidence/cpu-amd-modular-parity-2026-11-19.json) ·
[Paged numeric discovery](evidence/modular-coherence-catalog-2026-11-19.json)

The indexed SDK adapter now supports controlled deferred AMD encoding.
In the live 128 KiB fixture, both mirrored copies of each accepted extent
matched the verified GPU stream after removing the indexed prefix. CPU reopen
recovered the file independently. Automatic workload selection, persistent
compression policy and end-to-end performance remain open.
[Indexed AMD evidence](evidence/indexed-lz4-deferred-2026-11-18.json)

The [shared memory factory](WINDOWS_MEMORY_VOLUME_FACTORY.md) now supplies both
the helper and owned WinFsp composition. It sizes capacity from live headroom
and locks pages as image writes require them. Stop retains backing and requires
explicit join before independent CPU inspection. The owned provider's mounted
Windows Server 2025 fixture verified external writes and CPU reopen. Broader
Windows 11 client coverage and mounted maintenance measurements remain open.
[Memory provider evidence](evidence/demand-locked-memory-2026-11-18.json)

The [owned WinFsp controller](WINFSP_OWNED_CONTROLLER.md) now ties callback events,
live Windows telemetry/priority and pacing to one start/maintenance/stop owner.
Its actual SDK tests use injected lifecycle providers. Connect the shared memory
factory and explicit native provider next, then qualify external Windows clients
and interference on a disposable paged mount. Staged reclamation, scalable
persistent coherence and useful ordinary GPU work remain required.

The [WinFsp writable paged bridge](WINFSP_PAGED_VOLUMES.md) now exposes the same
managed engine, groups and supported-format resume through real SDK callbacks.
It gates cooperative opportunities against foreground calls, deferred responses
and retirement. Disposable memory-backed mounted qualification and automatic
staged reclamation remain next.
There is no new mounted/GPU/physical or release claim.

The [Windows background integration](WINDOWS_BACKGROUND_MAINTENANCE.md) now drives
automatic groups on admitted paged helper volumes using live telemetry and
resource background mode. Foreground commands and joined shutdown share the
owned worker. Connecting this same path to the Explorer-facing WinFsp adapter,
scalable persistent coherence, useful GPU work and automatic reclamation remain.

[Automatic group maintenance](AUTOMATIC_GROUP_MAINTENANCE.md) now discovers
aligned and shifted content families, extends existing groups, reuses unchanged features
and suppresses repeated outcomes under supplied resource/foreground observations.
Measured elapsed work paces later opportunities; selected edits are reconciled.
The indexed controller verified protected anchor-copy members and published a
funded scan checkpoint through Windows SDK callbacks. Larger advisory
checkpoints preserve distant candidates across restart and unrelated writes
within the existing storage and write budget. The owned Windows memory volume
now provisions a paged sparse catalog during a funded scan, retains the exact
writer on remount and releases discarded backing in idle steps. It also
compacts stale postings after an append-space refusal and reclaims the old
reservation after verification. Scale qualification, persistent media,
mounted maintenance and useful collective AMD work remain required.
[Shifted group validation](evidence/shifted-indexed-groups-2026-11-18.json) ·
[Restart validation](evidence/indexed-representative-retention-2026-11-19.json)

The indexed writer accepted smaller frames derived from a finite AMD
cross-file search in an explicit comparison. The seeded fixture gained space.
Zstandard alone won the source-derived size comparison, and worker setup
dominated both AMD runs. Larger useful AMD batches and direct copy hints
remain product work.
[AMD collective comparison](evidence/amd-anchor-collective-2026-11-18.json)

[Managed paged volumes](MANAGED_PAGED_VOLUMES.md) now join protected shared-base
data, typed volume heads, file contexts, compaction/recompression and input-funded
advice. This removes the flat-only ownership/provenance barrier. The helper now
selects managed paged storage and live resource-aware opportunities. Mounted
integration, persistent coherence/learning and ordinary useful AMD work remain open.

The opt-in [mirrored-payload store](MIRRORED_PAYLOADS.md) now supplies a redundant
foundation for native metadata/data and future decoder dependencies. CPU reads
can use a surviving copy, and new-image rebuild restores protection. Automatic
repair/selection, device-fault and physical durability gates remain.

The explicit [shared-base representation](SHARED_BASE_GROUPS.md) now publishes
protected cross-file dependencies and independently CPU-decoded patch members
when conservative complete compacted-image bounds prove a reduction. Scalable
candidate discovery, broader models, useful AMD work and automatic yielding
publication/selection remain A04/S01/G02/L01 work.
Group preparation now advances one decoded extent per opportunity and reconciles
unrelated foreground changes at publication. The helper now adds contention
admission and scheduling; persistent restart and mounted integration remain open.
See the shared-base and Windows background contracts.

The [staged paged candidate](STAGED_PAGED_REBUILD.md) now splits complete source/
target verification, copying and post-publication checks into bounded steps.
It preserves foreground reads and invalidates on committed source changes.
Automatic resource-aware scheduling and paged selection/reclamation remain open.

[Native paged compaction/recompression](NATIVE_PAGED_MAINTENANCE.md) now preserves
all three native layouts while streaming live objects into a verified new identity.
Automatic background scheduling, paged native residency, protected payloads and
reader-safe selection/reclamation remain required.

The [paged object-storage foundation](PAGED_OBJECT_STORE.md) now implements COW
writes, incremental enumeration and streaming rebuild. S01 remains in progress:
the shared native engine can explicitly use paged object storage, while actual
paged native namespace/extent metadata, persistent similarity scans, bounded
caches and automatic reclamation are the next scale exits.

The explicit [inode-record layout](INODE_RECORD_NAMESPACE.md) now replaces whole-
blob namespace publication with a fixed root and changed inode records. Native
node/data limits remain; this persistence step does not close S01 or provide a
million-file result or bounded namespace cache. The separate
[directory-index extension](DIRECTORY_NAME_INDEX.md) now supplies persisted
ordered names and immutable-snapshot cursors. Split name pages, demand-loaded
inode/extent access and bounded caches remain scale exits.

The owner's 15 November 2026 direction deletes blanket off-host/GitHub-only and
mandatory VM-first restrictions. Use local builds, research and host-safe
CPU/GPU/GUI tests; reserve VMs for unavailable platforms and operations that
could destabilize or change the host. See [the host guide](HOST_RAM_TESTING.md).

The explicit [shared-extent primitive](SHARED_EXTENTS.md) adds exact cross-file
and same-file deduplication with independent CPU reading, transactional references
and private updates. It is not automatic learned grouping, a scalable index,
payload repair or the required deeper GPU-supported collective codec.

## Controlled write reused-dispatch candidate

[NATIVE_UNIFORM_WRITE.md](NATIVE_UNIFORM_WRITE.md) describes optional canonical
sweep dispatch through the checked native write coordinator. Ordinary version-2
replies and stored codecs are unchanged; full-window admission and exact
retirement remain required. Source 3b7a6c9 passed all 13 core jobs and full SDK qualification, including
199 controlled native-write checks. [Evidence](evidence/native-reused-dispatch-3b7a6c9.json).
These are CPU-semantic coordinator checks; no new owner/GPU execution or ordinary
automatic GPU route is claimed.
CPU fixture results must not be reported as GPU execution.

## Qualified experimental finite-sweep observations

The opt-in [finite-sweep profile](UNIFORM_LZ4_SWEEP_PROFILE.md)
separates reusable setup, accumulated work phases and the slowest kernel/quantum.
Source 11fbf07 passed all 13 core jobs, complete SDK qualification and one
bounded instrumented synthetic hardware operation. See
[evidence](evidence/uniform-sweep-profile-11fbf07.json). These are scoped experimental results,
not automatic cost qualification or ordinary GPU filesystem routing. This does not enable ordinary GPU I/O,
automatically qualify costs, prove comparative benefit or change stored codecs.
CPU fallback may use a different encoder and stored size while retaining
independent byte-exact reads of every admitted GPU representation.

## Native fast-ingestion storage candidate

The [fast-ingestion representation](NATIVE_FAST_INGESTION.md) now connects verified compressed candidates to native transactional object records and independent CPU recovery. Qualify its immutable-baseline decoder regression, raw/codec/native/sanitizer cases and every modeled commit fault before connecting asynchronous GPU results to Windows file operations. G02 and measured benefit remain open.

The [fast-ingestion storage foundation](NATIVE_FAST_INGESTION.md) passed all 13 core jobs at 0d96d903, including independent CPU recovery and transactional faults. The direct native inode candidate hook passed all 13 core jobs at 3a797a3; ordinary Windows GPU routing and useful end-to-end benefit remain unfinished.

## Compression runtime integration candidate

The separate [compression worker](HIP_LZ4_RUNTIME.md) connects protected requests, authenticated module/target coverage, typed compute and verified replies. SDK/CPU qualification and one actual AMD compression trial passed at 979cd512: 4,096 synthetic bytes became 118 payload bytes with independent CPU readback and confirmed retirement. [Exact evidence](evidence/hip-lz4-runtime-979cd512.json). Native stored-codec/CPU-reader/Windows-write/fallback composition and measured end-to-end benefit remain the next exits. Minimum total cold-data size and transparent cross-file grouping remain mandatory.


## SDK-only compression compute candidate

A typed compute implementation now spans admission, one complete slab, kernel submission, full CPU-verified readback and confirmed API resource retirement. [Its contract](HIP_LZ4_COMPUTE.md) requires current-source SDK/CPU qualification, authenticated module/coverage integration and isolated runtime/benefit evidence before ordinary file routing. No GPU execution or product completion is claimed.


The current source-bound [assessment](REPOSITORY_ASSESSMENT.md) and detailed
[execution plan](DEVELOPMENT_PLAN.md) organize the remaining full-product work.
Use [the JSON ledger](DEVELOPMENT_PLAN.json) for dependencies and exit criteria;
older checkpoints below retain their historical scope. Current priority is
adaptive GPU admission and unresolved hosted child-retirement triage.

**Product scope: Windows only, latest stable Windows 11, AMD64, with a helper
application and driver-backed filesystem integration.** Older Windows and other
OS products are outside this phase. See WINDOWS_PRODUCT.md.

This is a staged plan, not a claim that the full product is implemented.
Development stays on `main`; research, regressions and actual CI results gate
promotion. No new branches, force pushes or owner-PC operations are needed.

Optimize sustained read/write throughput and physical compression together;
minimum latency is secondary. Future codecs are not restricted to FlitzZip's
algorithms. The broad file-type corpus, compression portfolio and comparative
acceptance criteria are specified in COMPRESSION_STRATEGY.md. No superiority
claim follows from compatibility tests or one synthetic throughput comparison.

| Stage | Status / deliverable | Promotion evidence or remaining gate |
|---|---|---|
| M1: CPU chunk core | Implemented experimental v1 pack/read/verify/new-only extraction | CPU codecs, corruption/bounds tests, Linux/Windows CI; retain original data |
| M1.5: OS handles and catalog | Implemented regular-file reads, exact Zstd frames, bounded virtual tree | No-follow/special-file tests, case/path/collision tests, codec/raw/sanitizer CI |
| M1.6: concurrency and verification | Implemented per-file locks and bounded whole-catalog verification | Deterministic concurrent byte parity and corruption detection |
| M1.7: Windows virtual projection | Implemented root-relative ASCII translation and short reads | Portable tests and Windows CPU CI; no mount |
| M1.8 / release 0.2: native callback foundation | Implemented OFF-by-default WinFsp read-only backend, pre-allocation budgets and physical-path guards | Direct real-SDK Windows callback tests plus Linux/raw/sanitizers; this is NOT mounted qualification |
| M2: native compression mechanisms | Bounded CPU extent mechanisms and independent tests implemented | Native extent framing, adaptive selection, diverse-corpus ratio/throughput and CPU recovery; no archive compatibility goal |
| M3: Windows read-only mount | Native transactional image connected; lifecycle, live native reads and process-crash/remount qualified at named commits | No collisions/recursion; explicit driver provisioning; clean unmount/restart; actual ACL/mapped-I/O/cancellation/app tests; CPU export |
| M4: adaptive CPU/HIP | Bounded six-kind batch, recovery policy and Windows worker controller. ROCm 10.2.0 compile/link, installed RX 9070 XT grouping and CPU yield/reopen passed in bounded fixtures. [Qualification](evidence/windows-rocm-10.2-qualification-2026-11-20.json) | Cross-device runtime and fault coverage, transfer/kernel timing and measured workload routing |
| M5: authenticated immutable store | Not implemented: AEAD records, authenticated manifest, key handling | Vetted crypto; nonce/clone/rollback analysis; authentication-negative/fuzz tests; independent recovery |
| M6: transactional writes | Bounded native file/object COW engine, replicated current checkpoints with three barriers, integrity, exclusive fixture reopen and source-preserving compacted copy implemented | Production scaling/reclamation, public safe writable ownership, physical persistence and Windows mounted mutations remain incomplete |
| M7: limited writable preview | Not implemented: opt-in disposable mounted folder | M6 plus ACL/locking/mapped I/O/rename/app tests and independent backups; never automatic sole-copy use |

The native callback foundation first used a bounded read-only catalog to test
Windows ABI semantics. The adapter can now open the native transactional
inode/extent image directly with an explicit volume identity. Legacy catalog
fixtures remain regression coverage. This integration still exposes a read-only
snapshot; Windows mounted mutations, production scaling and authenticated
metadata remain separate unfinished gates. See NATIVE_WINDOWS_PROJECTION.md.

## Persistent catalog addition

`CATALOG_MANIFEST.md` specifies the implemented read-only 8 KiB/16-record
collection manifest and CLI operations. This advances persistence but does not
satisfy M5 authenticated metadata or M6 mutable/durable transactions.

## Immediate integration checklist

- Qualify the native-image adapter through direct callbacks and disposable
  mounted reads, forced helper termination and independent CPU reopen/remount.
- Preserve mountpoint reservation, pinned source ownership, bounded supervision
  and dispatcher retirement before source destruction.
- Retain the no-install/no-mount callback lane as a fast regression check.
- Implement the separate Windows helper application and writable engine/session
  boundary with cached I/O, flush, handle lifetime and delete-intent semantics.
- Qualify actual AMD runtime parity and recovery before routing filesystem work
  through the GPU. Ordinary CPU operations must not initialize it.
- Keep legacy collection manifests distinct from the native transactional graph
  and future authenticated metadata.

## Performance comparison matrix

Use the same data, cache state and equivalent durability. Measure actual
allocated backing bytes including metadata; logical throughput; 4 KiB random
p50/p95/p99 latency; sequential throughput; CPU/RAM/VRAM; H2D/kernel/D2H time;
GPU busy-vs-idle effects; measured power; write amplification; recovery time.
Compare raw NTFS, CPU FlitzFS, GPU FlitzFS and built-in Windows compression when
applicable. Correctness runs are not performance evidence. Heavy benchmarks,
stress tests and GPU workloads remain disabled by default.

The CPU pipeline now reuses codec contexts and chunk workspaces without changing
v1 storage bytes. Its bounded hosted comparison alternates the pinned baseline
and candidate on identical synthetic data and verifies complete container and
extraction parity. This is an initial throughput regression check, not the
cross-filesystem/compression frontier study. See CPU_PIPELINE.md.

## GPU preparation addition (0.3.2)

The immutable batch planner, independent CPU reference, allocation-free HIP
kernel candidate and result gate are described in HIP_BATCH_PLAN.md. Offline
compilation and CPU semantic tests are evidence only for their named stages;
see HIP_BATCH_VALIDATION.md. No runtime loading, kernel launch, speedup or
filesystem GPU integration is implied. The next gate must provide an explicit
supervised worker, exact adapter/module admission and end-to-end hardware tests
before changing normal CPU-only behavior.

## Executable durability gate

PERSISTENCE_MODEL.md defines a test-only commit-persistence experiment. It
evaluates recovery obligations separately from the bounded object engine;
M6 remains incomplete. Ordinary-file I/O, namespace durability, integrity, independent
recovery and fault-injected writable qualification remain required. The native
research provider may run locally with reviewed isolation, source receipts and
resource bounds, or in hosted CI when appropriate.

## Concrete transaction engine gate

OBJECT_STORE_FORMAT.md records the new bounded native object format, admission,
recovery and fault-test contract. It provides a base for compressed immutable
extents and durable namespace transactions. Capacity changes require explicit
decoded/physical/staging budgets, bounded metadata validation, no-write negative
admission and recovery tests. Production scaling and exposed application writes
still require reclaim, writable file reopen, process/OS interruptions and
physical durability qualification. Do not call the object engine a qualified mounted
filesystem or general power-loss guarantee. GPU work remains optional and must
never become a dependency of acknowledged-data recovery.

## Filesystem scope correction

Archive reader/CLI/catalog/mount routes and archive serialization tests are
removed. FlitzZip supplies mechanism inspiration and optional test-only CPU
comparisons. Its archive format/product parity is not a FlitzFS requirement.
EXTENT_CODECS.md replaces the former archive compatibility development track.

## Compression connected to transactions

The object engine admits native zero/motif/Zstandard candidates, independent
CPU round-trip checking and decoded integrity before publication. It preserves
raw-mode bytes and keeps codec failure outside the I/O-poisoned state. This
advances M6 storage primitives; native file/extent namespace, writable reopen,
reclaim and mounted mutation semantics remain required. The hosted comparison
is RAM-backed native-engine evidence, not cross-filesystem qualification.

## Continued persistent storage

Exclusive custom-backend resume, uncertain-tail preservation and missing-root
repair advance the transactional persistence foundation. The new hosted process
interruption gate must verify acknowledged history and successful continuation
on Windows and Linux before public existing-file admission or writable namespace
integration. The file adapter's existing-image mode remains an internal owned-fixture API
and confined to uniquely owned fixtures. See STORE_RESUME_AND_INTERRUPTION.md.

## Native file semantics connected to transactions

NATIVE_FILESYSTEM.md specifies the implemented directory/inode/extent layer:
atomic metadata/data updates, sparse holes, partial writes, truncate/regrow,
identity-preserving rename/replace, removal and persistent snapshots. It operates
within the current bounded object store; this does not satisfy production
capacity, mounted application semantics or full Windows metadata compatibility.
The hosted interruption gate includes a combined native namespace/data update
and continuation after recovery, alongside the original storage/repair cases.

## Bounded capacity and incremental staging

The native object envelope now admits 256 live records under an independent
16 MiB decoded live-data ceiling. The file layer admits 256 inodes and 255
nonzero 64 KiB extents, with a 63-dirty-extent transaction allowance and a proven
64 KiB metadata ceiling. Final-budget admission precedes codec work; overlap
validation sorts bounded ranges. Writer staging checks namespace and touched
records instead of rereading the full volume on each write. Public snapshot,
open and resume still fully verify reachable data. NATIVE_FILESYSTEM.md defines
the immutable-backend assumption and delayed detection of untouched corruption.
These are developmental scaling steps; multi-gigabyte allocation, reclamation,
writable mounted semantics and hardware qualification remain outstanding.

## Compacted copy and autonomous maintenance direction

COMPACTED_COPY.md supplies a source-preserving native relocation primitive:
latest-snapshot/lease checks, a new volume identity, CPU-verified copied records,
two complete separately flushed roots, interruption recovery and continuation.
It excludes obsolete history from the destination; source storage is retained.
Automatic durable handoff, reader retirement and actual reclamation remain.

AUTONOMOUS_MAINTENANCE.md records the required workload-driven learning,
automatic compression/layout/fragmentation improvement, low-priority bounded
CPU/GPU execution and verified redundant self-repair. Learning state is advisory
and cannot authorize unsafe publication or replace independent CPU recovery.
The executor/model/replica-repair mechanisms are not implemented by copying.

## Current acknowledged-metadata replication

The native file layer now uses two current roots and isolated replicated
manifests, with pre-write health fencing and independent repair. This closes
the previously identified latest-root-loss metadata gap for upgraded checkpoints;
REPLICATED_CHECKPOINTS.md specifies the exact fault envelope and costs. It does
not close file-payload redundancy, physical persistence, automatic handoff/
reclamation, resource-priority/learning or AMD-runtime/application gates.

- Asynchronous Windows transport now separates CPU-result selection from helper
  cancellation and exact process/thread retirement. Its single-slot lifetime
  and abandonment checks run as CPU-only hosted fixtures. Production recovery-
  policy/runtime identity integration, automatic private AMD component setup,
  actual HIP dispatch and hardware fault/benefit qualification remain required.

## Redundant payload writes

The native file layer elides exact unchanged bytes and ordered updates that
restore the same inode/block contents. It preserves metadata publication,
replicated barriers, source-read verification, independent recovery and all
existing limits. NATIVE_FILESYSTEM.md specifies the bounded comparison cost and
fault/regression checks. This reduces one source of encoding/write amplification;
it does not establish a throughput advantage over other filesystems or implement
background learning, writable mounts, production capacity or GPU dispatch.

## Explicit worker requests connected to recovery policy

GpuWorkerController now joins policy admission, asynchronous transport, immutable
gate validation, terminal CPU fallback and exact retirement. The integration
bounds one pending helper, permits subsequent CPU work during retirement, and
retains configuration quarantine/hysteresis across requests. Windows CPU-helper
tests exercise the integrated lifecycle and keep the strict handle baseline.
This advances supervised request orchestration; real HIP dispatch, trusted
package/discovery evidence, measured routing, automatic installer and actual
filesystem GPU operation remain separate incomplete gates.


## Windows app and driver product gates

The helper application must provide volume and mount lifecycle, readable
health/recovery/space/compression state and automatic bounded maintenance without
routine manual tuning. It must report current driver/runtime readiness and preserve
CPU access when acceleration is unavailable. A CLI or correctness harness is not
completion of this application requirement.

The filesystem engine must expose Windows read/write/rename/delete, file and
directory handles, sharing/delete disposition, byte locks, oplocks/caching,
flush/write-through, file mappings, security descriptors, attributes/timestamps,
directory enumeration/notifications and error/cancellation semantics through the
selected driver interface. Unsupported operations must return accurate Windows
status and never fabricate success. The exact supported capability matrix must
come from implementation and application tests.

The production driver must satisfy the current Windows 11 signing and security
policy, clean installation/update/rollback, stop/unmount/restart and bounded
request cancellation. Do not infer kernel/driver stability from a user-mode Job
Object or a clean Windows Server runner. Actual latest Windows 11 VMs with normal
security settings, Driver Verifier/HLK-appropriate checks, Explorer/application
workloads and recovery/fault campaigns remain separate qualification gates.
No automatic owner-PC installation, raw-device write or security-policy change
is permitted.

Comprehensive current primary-source research compares the existing WinFsp
foundation against Dokan, direct Windows FSDs, ProjFS and Cloud Files before an
architecture decision is promoted. The low-level driver transport and the
filesystem's compression/durability design are separate decisions; benchmark
evidence must justify any later custom-driver replacement.


## Native storage connected to Windows

The explicit native read-only image projection now connects the transactional
inode/extent engine to the existing Windows callback/session and live hosted
probe. It binds UUID and persisted IDs, serializes native reads, preserves
sparse bounds and reports distinct image/checkpoint/live-data metadata for the
future helper. Independent native CPU recovery/remount replaces the legacy
catalog in this probe. App/installer, writable ordinary-image ownership,
Windows mutation/cache/ACL/time/handle semantics, scale/reclamation, latest
Windows 11 client and live AMD qualification remain required.


Stable-inode engine I/O now supplies snapshot stat/list/read and durable
write/truncate with current-EOF append and constrained accepted counts.
NATIVE_INODE_IO.md tracks the exact contract and configured failure tests.
The next writable integration still needs open/unlinked-inode lifetime,
persistent delete-intent cancellation, Windows metadata/sharing and flush
semantics before callbacks can replace their current write-protected behavior.


Persistent native lifetime primitives now separate delete intent/cancellation,
retained detachment and explicit retirement. NATIVE_FILE_LIFETIME.md defines
the opt-in namespace capability, closed-session recovery contract and fault
checks. The owning Windows handle table/counts/dispositions and actual context
retirement proof are still required before writable callbacks. A library
precondition is not a substitute for that lifecycle evidence.


The native context owner now encapsulates its writer, tracks bounded per-open
tokens/dispositions, retains cleaned contexts and gates final retirement.
NATIVE_FILE_SESSION.md tracks verified range-query traffic, late-I/O/failure
cases and remaining external context/Windows ABI/security/cache/app gates.
This is the engine layer for writable integration, not completion of that
integration or the full Windows product.


The engine now has an explicit real shared-image Flush with metadata/namespace
pre/post checks and terminal failure fencing (NATIVE_FLUSH.md). This advances
the writable synchronization boundary. Actual Windows callback FileInfo/cache/
mapped/write-through/cancellation behavior and physical persistence remain
separate gates, not conclusions from CPU barrier tests.

### Persisted basic Windows tuples

NATIVE_BASIC_METADATA.md specifies canonical optional attrs/times, sticky
FLTXNS03, atomic combined namespace/data/basic publication, owning-context
attribute grants and read-only SDK/mount exposure. Keep transaction counters
separate from UTC, current hard limits and legacy formats. The new configured
fault/capacity/malformed/API tests must pass at the exact commit before
qualification. Next required work remains automatic per-open Windows timestamp
policy, secure descriptor persistence/ACL behavior, allocation/reclamation,
Create/Overwrite/write-cache/cancellation integration and the helper app.

### Metadata-specific real writer interruptions

The new basic-store-interruption Windows workflow configures separately
bounded upgrade/update/compound writer kill coverage with closure-digest and
strict union oracles; legacy cases remain intact. Inspect exact native results
before closing this test gate. Automatic FSD timestamp/attribute events,
secure descriptor and allocation persistence, writable callbacks/helper,
Windows 11 client, live AMD, scaling/reclaim/repair and learning remain required.

### Automatic Cleanup engine and VOID-ABI bridge

Requested regular-file archive/access/write/change effects can now combine
with unlink in one durable commit. Owning contexts retain first successful
duplicate stamps, latched intent and late paging lifetime. The selected SDK
user-mode bridge samples one clock and fences failure across its VOID callback;
configured native/SDK tests require executed receipts before qualification.

Complete per-open timestamp suppression/restoration, Create/Overwrite/write
metadata policy, persistent security and allocation, supervisor offlining,
writable callbacks/helper and latest Windows 11 client remain required.
No writable mount, live HIP, scale/reclaim, redundant payload repair or automatic
learning claim follows. See NATIVE_CLEANUP_METADATA.md.

### Atomic owning-session data/basic effects

The stable-inode write/truncate engine and owning session now accept trusted
requested archive/time effects in one durable transaction, preserving accepted
counts, clipped/empty writes, original tuple absence, detached late paging and
old snapshots. NATIVE_MUTATION_METADATA.md defines the configured fault/grant/
identity checks; exact executed CI remains required.

Next writable integration still needs complete per-open time policy, truthful
FileInfo/allocation, persistent security/ACLs, Create/Overwrite/cache/cancellation,
supervisor offlining and the helper app. Capacity/reclaim, verified redundant
payload repair, autonomous learning and measured live AMD benefit remain open.

### Commit-bound Windows mutation facts

The native/owning-session result path now captures inode, size, sequence,
optional tuple and lifetime facts before publication, returning them with
durable accepted counts without further backing I/O. Original APIs/layouts
remain regression paths. NATIVE_MUTATION_RESULTS.md defines configured sealed-
backend and direct result fault checks; actual exact-commit CI remains required.

Next: real allocation/security and complete Windows FileInfo translation,
qualified per-open metadata policy, Create/Overwrite/cache/cancellation,
writable callback/supervisor/helper lifecycle and Windows 11 client admission.
Live AMD, production scaling/reclaim, redundant payload repair, automatic
learning and unbiased common-filesystem benchmarks remain open.

### Truthful Windows allocation/compression reporting

The source-bound read-only mount oracle now observes standard allocation/EOF,
volume identity/geometry/flags, compression query outcomes and separate backing
image allocation across normal/crash/recovery. WINDOWS_SPACE_REPORTING.md
defines strict closure and remaining interpretation gates. Configured reporting
must pass and be inspected at the exact commit before conclusions.

Use actual results to choose persisted allocation/security and complete
Windows FileInfo/write callbacks; the selected FSD lacks native compression-
information support. Do not equate rounded logical length, sparse holes,
stored payload, committed image/history and physical host allocation.
Windows 11 client, writable helper/driver lifecycle, live AMD, scaling/reclaim,
redundant payload repair, learning and representative benchmarks remain open.

### Reduce whole-image checkpoint waste

An opt-in compact replicated catalog capability now uses persisted, explicitly
qualified failure-unit geometry while keeping 64 KiB-separated roots, complete
independent manifests and three barriers. COMPACT_CHECKPOINT_METADATA.md
defines strict compatibility, modeled failures, hosted new-file checks and
native byte profiles. Inspect executed results before claiming measured gains.
Default and mounted layouts remain fixed. Root-3 real writer termination passed all 172 cuts at 1b81473;
keep broader adoption explicit; physical power/device/client,
reclaim/scaling, Windows reporting/writable app and live AMD remain open.


### Persistent Windows descriptor foundation

NATIVE_SECURITY.md adds atomic bounded descriptor persistence, owning descriptor
grants and read-only persisted security callbacks. Configured CPU/Windows SDK
groups require exact-commit executed evidence. Next complete Windows per-part
authorization/inheritance/privilege policy, NS04 real termination, actual mounted
ACL checks and truthful allocation/FileInfo before writable helper integration.
Keep Windows 11 client/live AMD, scaling/reclaim, redundant payload repair,
autonomous learning and representative filesystem benchmarks open.


### Accelerate the independent CPU integrity path

CPU_DIGEST_ACCELERATION.md adds verified upstream runtime CPU dispatch with
portable fallback and unchanged stored digests. Inspect actual Windows/parity/
sanitizer/static results and same-source capped RAM measurements before claiming
a benefit. Continue toward writable Windows allocation/security/FileInfo/helper,
scalable indices/capacity, NS04 process/mounted ACL conformance, live AMD and
bounded automatic learning/redundant payload repair.


### Atomically create the inode and its owned context

NATIVE_CREATE_OPEN.md defines a new NEW-name creation path that admits context
capacity before publication and captures complete basic/security/lifetime facts
before the same three-barrier commit. Optional delete-on-close intent is atomic;
successful result/slot installation needs no post-commit query or allocation.
Configured denial, lifetime, admission and every-step modeled failure groups
need exact-commit hosted inspection. Existing create APIs/bytes remain.

Continue to real Windows allocation/full FileInfo, ACL/Create option/overwrite
mapping, caches/mappings/concurrency and driver/helper/client integration.
This component does not enable writable callbacks or qualify actual Create/
NS04 process kills, live AMD, production scale, repair or automatic learning.


### Atomic existing-inode overwrite and checked operation grants

NATIVE_OVERWRITE.md adds EOF reset, attribute merge/replacement, archive and
one supplied access/write/change timestamp in the same replicated event.
Original creation/security/identity and owned peer contexts remain. Separate
already-checked overwrite/supersede grants account for the actual FSD's
implicit-access removal; ordinary final GrantedAccess bits cannot substitute.

Configured exact-commit invariant/sealed/fault groups need hosted inspection.
The selected DLL closes a failed overwrite open directly without Cleanup;
provisional-open retirement/supervisor handling must be qualified together
with allocation/full FileInfo before writable callback integration.
Windows 11 client/app, live AMD, scale/reclaim, repair and learning remain open.


### Provisional overwrite ownership and actual SDK Close

NATIVE_PROVISIONAL_OPEN.md introduces prepared, overwritten and explicitly
adopted contexts, I/O-free healthy cancellation and retained poisoned ownership.
Peer deletion is excluded while preparation is unresolved. A VOID Close bridge
reports a supervisor-visible fenced outcome; configured SDK cases invoke the
actual selected Overwrite/Close/Cleanup dispatcher without a filesystem object.

Inspect exact-commit native/sanitizer/SDK/fault results before qualification.
Next: atomic initial overwrite delete intent and general Create adoption/failure,
allocation/full FileInfo and actual writable kernel/helper lifecycle. Normal
Cleanup delivery policy and stopped-queue retirement need source-bound tests.
Windows 11 client, live AMD, scale/reclaim, repair and learning remain required.


### Initial delete-on-close and general Open/Create preparation

NATIVE_INITIAL_DELETE.md adds separate prechecked initial-option authority,
general opened-phase preparation, prepared creation, Cleanup-bound atomic
intent/metadata/unlink and safe retention of nonempty directories. Fixed latch
provenance distinguishes explicit, initial and volatile authority, including
cancellation/re-arm without removing independent explicit requests.
Existing APIs/layouts/wire bytes and limits remain.

Configured engine, sealed, interruption and actual SDK groups need inspected
exact-commit execution. The future adapter must qualify callback-elision flags,
live kernel shared disposition/adoption and full allocation/FileInfo before
writable binding. Windows 11 client/app, live AMD, scalable indexing/reclaim,
redundant repair, learning and conventional-filesystem comparisons remain open.

### Native allocation capacity prerequisite

Implement explicit persisted native live-extent reservations, mixed reserved/legacy accounting, growth, atomic shrink and bounded captured results (NATIVE_ALLOCATION.md). Qualify the new matrix before passing this component. Still required: actual backing preallocation/history headroom, complete Windows FileInfo/free-space policy, atomic Create/Overwrite allocation and trusted Cleanup trim, writable callback/helper integration and Windows 11 client/live AMD qualification.

### Allocation event integration

NATIVE_ALLOCATED_EVENTS.md combines native reservations with Create/Overwrite/Cleanup and captures reservation facts for data results. Qualify the new matrix/SDK lifecycle cases before passing this component. Physical backing admission, complete Windows FileInfo/cache/space policy, actual writable helper/driver routing, Windows 11 client and live AMD qualification remain required. Apply the latest AGENTS.md RAM-only PC permission and resource-hygiene requirements; it does not make unfinished driver/GPU/fault experiments suitable for the PC.

### Windows FileInfo and synchronous data boundary

NATIVE_WINDOWS_IO.md adds strict complete FileInfo translation and owned Write/SetFileSize/query/Flush bridges with actual SDK/fault coverage gates. Qualify executed results before passing this component. The explicit native-reserved cache presentation is not physical preallocation or compressed-size reporting. Actual writable callback/helper routing still needs backing/free-space/cache policy, kernel adoption/shared disposition/security, latest Windows 11 client, scaling and AMD qualification.


## Hosted unmounted writable integration candidate

NATIVE_WRITABLE_ADAPTER.md combines actual callbacks, explicit Windows-global
deletion policy and an injected join-before-release controller. Configured
qualification adds old/new fault closure, bounded callback/concurrency/handle
checks and all partial startup rollback paths. Inspect exact executed jobs;
configuration is not passing evidence. The old read-only table/mount probe is
unchanged. Next gates are a supervised writable VM helper, kernel cancellation/
adoption/cache/Flush behavior, backing/free-space and ACL/client qualification;
then RAM-only owner tests only if every prerequisite is verified without driver
changes. SetSecurity, scale/reclaim, live AMD, adaptive maintenance and payload
replica repair remain unfinished. No superiority or full-product claim follows.


## First supervised writable VM trial

WRITABLE_MOUNT_TRIAL.md configures actual Win32 create/write/explicit Flush/
readback and orderly mounted-helper retirement, followed by a separately bounded
CPU verifier after confirmed exit. It uses a <=4 MiB backing cap and preserves
all old read-only/resource/adoption oracles. Inspect executed jobs before marking
this trial passed. Next extend real-kernel adoption/cancellation/delete/overwrite,
cache/mapped I/O, helper-kill/acknowledged-history and recovery coverage, then
client/app/backing/scale/GPU/learning/repair requirements; none is complete from
a small successful write or an unmounted test. Owner-PC testing stays deferred.


## Extended writable lifecycle and acknowledgement recovery

The fixed writable VM matrix now configures EOF shrink/regrowth with zero-tail
checking, stable-inode rename, deletion while an owned handle retains readable
data, and independent preservation of an unrelated file. A separate profile
kills a live helper after an explicit mounted Flush and records exact CPU
recovery after actual exit. Strict metadata/data/security/reservation/checkpoint
reconciliation is required; inspect exact jobs before marking these profiles
passed. Preserve all old guards and limits. Cancellation/overwrite/mapped I/O,
more fault cuts and re-entry/recovery, Windows 11 client/app, scale/reclamation,
live GPU, learning and payload self-repair remain unfinished.


## Persistent writable restart experiment

The fixed restart and crash-restart profiles now configure actual source exit,
exclusive resolved-image resume, a fresh writable remount preserving original
bytes/identity, new flushed continuation data and a separately supervised final
CPU observer after resumer exit. Exact pre-resume acknowledgement comparison and
append-only handoff/state-digest reconciliation are required. Inspect executed
jobs before promoting this checkpoint. General unresolved-state recovery,
production startup/app/installer, arbitrary failure cuts, cancellation/mapped
semantics, history reclamation/scale and live AMD/learning/repair remain open.


The opt-in hosted writable adapter now has a bounded SetSecurity candidate using
WinFsp's merge helper and original per-part granted-access checks. SDK/CPU tests
are configured; inspect exact-commit CI before claiming a pass. Live caller-authorization/privilege, inheritance propagation, client/product, scale/reclaim and GPU/learning/repair qualification remain unfinished.
See [NATIVE_SECURITY.md](NATIVE_SECURITY.md) for its contract and limits.


The hosted writable candidate now rejects all owner/group-bearing security
updates atomically before merge/adoption/storage access because the selected
WinFsp request does not carry the current requester's token. Original handle
rights and equal SIDs do not supply that authority. DACL/SACL behavior and stored
formats remain unchanged. Full owner/group support remains required through a
separately qualified authenticated request path; it is not complete. See
NATIVE_SECURITY.md and WINDOWS_OWNERSHIP_SOURCES.json for current-source
evidence, regression requirements and driver/host boundaries.


The experimental custom-backend native volume head adds a fixed 128-KiB,
replicated authority for selecting a verified compacted image while retaining
the source and a stable external volume identity. Its publication/recovery,
CPU comparison, minimum-checkpoint binding and fault-test contract are in
VOLUME_HEAD.md. Existing encodings/routes/caps remain unchanged. The CPU model tests passed at
dd388157456d0ae6ed9735c0c16a5e83826b37b7; see VOLUME_HEAD_VALIDATION.md.
This does not qualify mounted head integration. No file-provider, mounted handoff,
source deletion, automatic reclaim/worker, GPU or owner-PC operation follows.


The owner explicitly includes their PC in carefully bounded RAM-only testing.
The optional locked-RAM CPU probe and immutable real-file corpus policy are in
HOST_RAM_TESTING.md. It requires VM-qualified exact provenance, page locking,
hard process budgets and confirmed cleanup, with no WinFsp/driver/GPU invocation.
Small source/tool/report staging on the verified HDD is separately capped; it
never supplies filesystem image backing. Configuration is not a host execution
or mounted/GPU/idle-recompression qualification. Existing formats/routes stay
unchanged. Dependabot OPEN-alert access was successfully verified (0 on the
complete10-November snapshot); see DEPENDENCY_AUDIT.md for scope.

The explicit CPU post-compression primitive converts a preserved raw/fast
source into a separately verified NEW image. It preserves native state and
object generations, streams bounded objects and compares decoded source/target
bytes before replicated publication. See RECOMPRESSION.md. Automatic
idle learning/scheduling and live GPU execution remain unimplemented. The first
six-file owner-PC unmounted RAM CPU result is in HOST_RAM_VALIDATION.json;
its complete image remained larger than the tiny corpus despite compressed
payload reduction. New re-encoding tests require their own exact-commit pass.

Managed native volume sessions now connect fixed-head image handoff to the
existing context-owning I/O layer. Explicit compaction/recompression preserves
live resolved handles, access grants, Cleanup state and stable volume identity.
A failed transition retains both images and the context table for one verified
CPU recovery attempt. See VOLUME_SESSION.md. This remains custom-backend
engine work, with new exact-commit tests pending; no automatic maintenance,
mounted/GPU integration, physical reclamation or power-loss claim follows.

Incremental recompression now gives a managed session one-record work units and
generation-checked candidate cancellation. Next, qualify event-driven admission
under foreground contention and bound final verification/publication latency.
The measured host corpus result used explicit CPU recompression in locked RAM.

The hosted WinFsp maintenance trial now consumes explicit quiet opportunities,
rejects inadequate measured savings and avoids duplicate work on an
acknowledged generation. Remaining work includes trusted event delivery,
bounded final verification latency and workload-based codec selection with
qualified AMD acceleration and immediate CPU fallback.

The staged store encoder can consume bounded external match proposals and retain the smaller independently verified frame. Next, connect a source-bound AMD producer through the existing supervised worker and measure end-to-end costs and ratio on real workloads.

A bounded AMD match producer is compiled with the complete pinned SDK. It searches eight predecessors with at most 1024 byte comparisons per lane. Next, qualify transport and supervisor integration, then compare measured device and end-to-end costs on public data.

The explicit HIP worker can dispatch the compiled match entry through bounded source-bound frames. CPU fixtures now check channel-to-store publication and fallback before helper retirement. Next, connect the long-lived evidence-aware routing policy and measure qualified device behavior on real files.

The match controller now preserves recovery history across requests. It supports immediate CPU selection, late-result classification and configuration quarantine without a retry loop. Next, qualify the workload controller and actual AMD execution, including measured compression gains and CPU/GPU costs on public data.

The supervised HIP path must pass SDK-derived export inventory, typed properties/LUID tests and child compiler-environment isolation before a separate tiny hardware experiment. These CPU/PE checks do not establish GPU execution or speed; the authenticated private-runtime selection is unchanged.

Installed-driver preparation now has a shared metadata verifier and explicit no-load worker mode. Complete its matching SDK qualification before adding the separate kernel-only bundle and actual installed-runtime compute route. Preserve the current source-bound recovery and process-retirement gates.

The installed-driver route now binds the expected System32 runtime hash to a kernel-only GPU module. Qualify its complete refusal matrix and self-bounded diagnostics before the first metadata-only owner check and separately qualified tiny compute experiment. Repeated real-data CPU/GPU measurements follow hardware correctness, not compile success.

Qualify and run bounded adapter metadata before the first explicit hardware probe. The metadata helper does not initialize HIP, choose a HIP ordinal, reserve VRAM or enable default GPU routing. Hardware correctness and controlled real-data measurements remain subsequent gates.

The first tiny installed-driver owner experiment on 37aaed8 refused with
unsupported_configuration and confirmed child exit. Do not repeat that unchanged
configuration or proceed to match experiments. First qualify stage-preserving
failure diagnostics and inspect the matched DXGI budget without HIP. Resolve the
observed refusal before the next separately qualified compute attempt. No GPU
speed, real-data GPU result or production safety conclusion follows from refusal.

An incremental native profile probe now provides bounded, source-bound
measurements before a maintenance policy is chosen. Qualify its CPU/Zstandard,
raw-only, Windows and sanitizer tests, then use these observations in a bounded
learner and event-driven resource controller. Do not infer whole-volume gains
from samples or weaken the existing unchanged-image suppression and handoff
gates. Automatic workload learning and GPU execution remain separate work.

Resolve the observed installed-HIP zero node mask with the independent Windows
physical-node proof in GPU_NODE_PROOF.md. Require exact-commit portable/fake-API
and real hosted WARP metadata checks, then one bounded owner OS metadata query
before one tiny GPU decode. After byte-exact GPU correctness, qualify native
match production and controlled end-to-end compression benefit; avoid unchanged
refusal loops and never infer speed or production readiness from a tiny fixture.

The exact OS node proof now passes on the owner adapter. Diagnose the retained
later device_fault / none decode failure using specific shared memory-predicate
stages and current Microsoft memory-accounting sources. Do not weaken freshness,
reserve or residency rules based on a guessed cause; no accepted GPU result or
speed improvement is established yet.

The pinned 9028be3 tiny kernel passed internal CPU byte comparison but was
rejected at completed_nonlocal_growth. Qualify the new fixed-size worker memory
observation, collect one bounded real trace and design source-backed resource
admission before accepting GPU data or measuring native match/compression gains.
Do not equate aggregate nonlocal growth with a particular allocation eviction.

## Active G01 candidate

The shared memory envelope and physical/process-commit collector are implemented
but unqualified at publication. Next: exact-source raw/codec/sanitizer/Windows/
SDK checks, then one separately audited tiny actual-runtime acceptance trial.
See GPU_RESOURCE_ENVELOPE.md. D01 retirement triage remains independently open.

## G01 qualified; G02 native integration in progress

The shared resource envelope now has actual accepted tiny decoder/match
diagnostics at 04d884b and full matching CPU/Windows/SDK qualification.
The next required step is native locked-RAM recompression integration and honest
whole-operation benefit measurement. RECOMPRESSION_FEEDBACK.md describes new
advisory selected-encoding/baseline accounting; its implementation CI is pending.
D01 termination-root-cause investigation remains open despite green reruns.

## Native integration measured at 645a1d1

All 13 core hosted jobs and all four strict locked-RAM CPU-worker cases passed.
The explicit owner 64-KiB synthetic native trial accepted 56 GPU match proposals,
preserved source/readback/context state and retired with zero locked RAM,
unchanged handles and no owned workers. No mount or driver change occurred.

No proposal encoding was selected, payload stayed 8,316 bytes and the cold
exchange took 706.5 ms. This is correctness/integration evidence, not a
compression or speed advantage. G02 remains in progress. See
[evidence](evidence/native-gpu-ram-645a1d1.json) and the
[current plan](DEVELOPMENT_PLAN.json) for inclusive bytes and timing limits.

D01 remains open: current green crash/restart jobs do not explain prior
unconfirmed retirement. A recent upstream self-namespace-I/O report is a lead,
not a confirmed diagnosis. Investigate separate filesystem-host/client
ownership while preserving open-handle kill coverage. G03 needs that lifecycle
repair and the already demonstrated G02 integration checkpoint; it must not
require a speed benefit before it can investigate the missing benefit.

## D01 candidate: separate the crash host and its client

The current source has an external-client handshake, exact asynchronous source
supervision and an actual host-self-I/O rejection check. CPU fixtures cover
event rights/collision, actor identity, cancellation, timeout, abandonment,
failed launch and repeated handle retirement before any hosted mount gate.
See [the ownership contract](MOUNT_PROCESS_ISOLATION.md) and
[research/source binding](evidence/mount-source-isolation-research-343acaa.json).

D01 remains in progress. The full 8122bf5 matrix passed, including actual external
client/flush/self-open rejection and both affected mounted profiles. Historical
root cause is not declared proven. Additional CPU tests cover post-acknowledgement
cancellation/abandonment and early source exit; their new-source results are pending. Preserve the original child
deadlines, open-handle kill case, full acknowledged-state comparison and all
current data, driver, backing, resource and process-ownership protections.


## L01 advisory-state foundation

The new bounded custom-backend state area has two flushed copies, exact
volume/sequence binding, workload-profile and benchmark caps, peer-first repair
and an explicit per-lease write allowance. Deterministic RAM tests cover all
creation/update/repair boundaries and independent user-data readback after both
advisory copies are damaged. New-source checks are pending.
See OPTIMIZATION_STATE.md. L01 remains in progress: reserved-area provider binding,
helper transactions, persistent workload-derived write credit, safe rebuild
mapping and native-compaction integration are still required. No learner or
automatic background route is enabled.


## Managed advisory control and Windows backend contract

The next L01 implementation binds optimization transactions to the live volume
controller, preserves the area through image handoff, excludes target aliases
and isolates failed advisory state from user-data I/O. New integration tests
require exact-source qualification. Persistent write credit, provider mapping,
rebuild and the learner remain pending.

The Windows application/helper/taskbar tray must create and manage physical-disk
filesystems and memory-backed virtual volumes using the shared engine; see
WINDOWS_VOLUME_BACKENDS.md. This is a product requirement, not a statement that
the tray or physical provider is implemented.

## Native application and memory-provider implementation slice

The OFF-by-default native window/tray application now owns the actual CPU engine
through one serialized controller and a bounded locked-memory provider. NEW text
save/readback, listing, explicit staged optimization, separate Discard and
confirmed retirement passed exact-source VM and owner-host checks at f4928c2.
Three complete model cycles balanced handles and restored the working set on
both systems. The GUI exercised UTF-8 including a surrogate-pair character,
Close retaining a live owner, optimization, discard and actual clean exit.
See WINDOWS_VOLUME_APP.md and evidence/volume-app-f4928c2.json.

This is completed independent W01 preparation, not satisfaction or removal of
D01/S01/R01 dependencies or completion of W01. Mounted/physical lifecycle, full
semantics and authorization, installer/update/rollback, visual/accessibility/
client matrices, automatic low-priority learning and useful GPU routing remain.
The unchanged zero-benefit GPU experiment was not repeated. No product completion
percentage, performance superiority or universal safety follows.

## GPU cost profiling and redundant preparation

Independent G03 preparation now omits the parent's unused predecessor index/sort
while keeping byte-identical requests, planned device footprint and the child's
full independent CPU work. A separate diagnostic exposes fifteen completed host
wall phases after module/resource retirement, alongside parent exchange time.
New-source functional/equivalence, alternating CPU-construction diagnostics,
Windows transport and complete-SDK refusal checks require actual qualification.
D01 and G02's useful-benefit exit remain open. No resident worker, relaxed
verification or expanded device/process/lifetime limit is introduced.

## Measured GPU allocation preparation

Source99 passed all thirteen core jobs, CPU composition and the twenty-case SDK
admission lane. A single authorized 4-KiB actual GPU profile recorded 390.8827 ms
exchange, including 142.4385 ms device initialization and 119.9077 ms stream/
allocation in the worker; full CPU semantic comparison took 0.0844 ms.
It did not accept a compression candidate or establish a speedup.

The next substantive G03 step coalesces the match device regions and uploads,
with exhaustive bounded CPU layout checks and unchanged kernel/verification/
process gates. Qualification of this changed source is pending. D01 causal
retirement, useful G02 benefit and the full persistent filesystem exit criteria
remain open. See GPU_PHASE_PROFILE.md and evidence/gpu-profile-99be6a2.json.

## Lifecycle investigation after GPU allocation qualification

b6a9b4e passed thirteen core jobs, the full-SDK twenty-exit lane and a single tiny
owner GPU profile. The packed path verified correctly but did not establish a
throughput/compression benefit. Initialization/allocation still dominated. The
unchanged GPU workload is not repeated for test-only lifecycle edits.

D01 now advances normal mounted actor separation: basic, mutations and deletion
workloads move into the existing external controller, while their host verifies
real client origin/Flush and retires before CPU reopen. Original metadata, EOF,
rename/delete, readback and recovery checks remain. New-source qualification is
pending. Remaining restart/resumer, RAM-handoff and read-only conversion must
precede adapter-wide self-origin protection. The upstream issue still has no
maintainer confirmation; the old kernel state is unknown, so D01 stays open.

## Extended actor separation

Source6dac1f1 passed all thirteen core jobs and supplied distinct actual
host/client/verifier records for basic, mutations and deletion, with confirmed
source/supervisor exit before CPU verification. The next implementation moves
ordered restart sources, both writable resumers and read-only normal/kill/remount
client workloads to that same external controller. It keeps all old I/O/recovery
oracles and adds bounded read-only root supervision. New-source results are pending.

The isolated process-suite research is expanded to current Microsoft event,
access-rights, wait and termination contracts. Its admitted captures are needed
before the remaining RAM-handoff multi-round protocol. Adapter-wide self-origin
protection follows complete actor conversion. The historical D01 cause and
production Windows/learning/GPU-benefit gates remain open.

## Final mounted fixture actor conversion

Source9dd6a98 qualified external restart/resumer and read-only normal/kill/remount
clients across all thirteen core jobs. Its current process suite admitted eleven
native Microsoft captures. The next implementation gives RAM handoff a finite
external client too, preserving every original compression/recovery/pinned-byte/
identity/resource check and adding terminal sequence and actual CPU-peer fault/
handle tests. Its publishing-source qualification is pending.

Mandatory product adapter self-origin protection follows complete mounted actor
conversion; there will be no fake-origin escape for a live self-client fixture.
The historical termination cause remains unproven. Useful GPU benefit, Windows11
product lifecycle, persistent learning and all full-product exit criteria remain.

## Product own-open admission

Sourcefa9fe90 passed all thirteen core jobs after converting the final mounted
RAM-handoff client. The next implementation enables mandatory per-adapter host
Create/Open admission, requires an explicit origin query in callback/session
binding and adds CPU semantic/lifecycle plus actual mounted product-denial probes.
The source test wrapper delegates own opens so it cannot hide a missing product
guard. Pinned SDK header/directory-setup/TLS sources bind the implementation.

New-source qualification remains required. The historical termination cause stays
unproven, and inherited/duplicated handles, indirect backing topology and full
Windows11/kernel qualification remain separate work. The complete product,
useful GPU gains, low-impact learning and storage-resilience exits remain open.

## Controlled advisory rebuild checkpoint

L01 now prepares in-session failed-advice rebuilding with live-handle preservation,
retained failed ownership and explicit aggregate accounting. Qualification of the
publishing source remains pending; [contract](ADVISORY_REBUILD.md). The parent
origin guard passed all 13 hosted core/mounted jobs at 053ade8. D01's historical
cause remains unproven. Provider mapping/reclamation, persistent workload-derived
write credit, helper authorization and automatic learning remain required; no
package is declared complete by this checkpoint.

## Helper consumer checkpoint

The shared rebuild at 745d023 passed all 13 core/mounted jobs and 687 model
assertions. The next [Windows helper consumer](ADVISORY_HELPER.md) prepares actual
process-lifetime area ownership/accounting, one checked maintenance rebuild and
continued data access after exhaustion. Publishing-source qualification is pending.
L01 is not complete: durable provider mapping/reclamation, persistent rewrite
credit, authorization and automatic learning remain required.

At 9977674, the helper consumer passed all 13 core/mounted jobs, 461 app-model
assertions and a healthy owner GUI workflow; see
[evidence](evidence/advisory-helper-9977674.json). The next qualification closes
the separately identified post-admission allocator-failure coverage gap, including
valid-looking unpublished advice. Persistent workload-derived credit and the
remaining full-product packages still require implementation.

## Trusted workload accounting preparation

L01 now adds an explicit persistent native counter of accepted logical write
input, atomically selected with file state. This separates write provenance
from namespace generations and rebuildable learned statistics. Default legacy
formats stay unchanged; see [WORKLOAD_ACCOUNTING.md](WORKLOAD_ACCOUNTING.md).
The publishing source must pass its new interruption, continuation, saturation,
malformed-input and existing full regression gates. Persisted spending/debt,
advice-loss baselines, durable mapping, helper authorization, the governor and
automatic learning remain unfinished. No full-product package is complete.

## Managed/helper workload consumer preparation

L01's write-input foundation at 14cfb12 passed all 13 core/mounted jobs, 3,945
workload assertions per examined log, 137 Windows native groups and 118 sanitizer
groups. The next [consumer](WORKLOAD_HELPER.md) adds explicit managed activation,
scalar diagnostics and NEW helper creation wiring. Its source needs its own
integration qualification. Persistent spending/debt, advice-loss baselines,
mapping/authorization and an automatic low-priority learner remain required.

## Input-funded advisory control preparation

At5b58568, managed/helper workload integration passed all 13 core/mounted jobs,
4,645 workload assertions,590 app assertions and a healthy owner GUI check.
The next [funded journal protocol](OPTIMIZATION_BUDGET.md) adds persistent settlement,
charged repair and loss-safe fresh-input replacement. Its new-source fault/parser/
lease/raw/codec/Windows/native/sanitizer/full regression gates remain required.
Durable mapping/authorization, lifetime continuation and automatic execution/
learning/resource governance remain unfinished; L01 and the full goal stay active.


## Funded helper consumer preparation

The journal at `5db3ae7` passed all 13 core/integration jobs, 375 budget assertions
and 42 injected journal failures in each of five core configurations, plus the
application model and GUI. The next [helper consumer](ADVISORY_HELPER.md) selects
funded creation/replacement and checks eligibility before candidate allocation.
Actual-source helper funding, allocation-fault, capacity, context, no-growth,
GUI/lifecycle and complete integration qualification remain required.
Durable mapping/authorization, long-lived funding, resource governance, automatic
learning and useful GPU compression remain full-product work.


## GPU codec candidate evaluation

At `99d5365`, all 13 integration jobs, 398 budget assertions with 42 faults per
core configuration, 728 app assertions and a healthy owner GUI passed. Independent
[G02 candidate evaluation](GPU_CODEC_CANDIDATES.md) now prepares closed upstream
source navigation using current AMD references. Source-index admission and actual
query receipts require execution before kernel analysis. Windows compilation,
independent CPU format recovery, contained worker integration and measured useful
end-to-end gains remain required. This does not close D01 or its historical unknown
cause, G02's benefit exit, G03's lifecycle gates or the remaining full-product work.


## Optional LZ4 object qualification

The candidate source index at `905a4d3` passed 22 admission cases, eight default
FlitzFS queries and two upstream queries with separate source/control identity.
The next [offline gate](HIPCOMP_OFFLINE.md) prepares a byte-checked private source
copy and explicit native Windows compilation of one LZ4 entry. Its 20 new CPU
admission/staging cases and compiler invocation passed at `df51d8c`; see
[offline evidence](evidence/gpu-lz4-offline-df51d8c.json). The next
[allocation and binary-inspection gates](GPU_LZ4_LAYOUT.md) require new-source
CPU/sanitizer/Windows and compiler execution. No product codec, GPU runtime path
or performance benefit is selected.
Independent CPU decoding, checked resource admission and equivalent worker
containment remain prerequisites for runtime use; all full-product exits remain.


## CPU candidate verification and object-reader correction

At 0879cce, the allocation planner passed all five core configurations, including
Windows native and sanitizers, with 1,908,560 assertions each. Offline compilation
and AMD64 headers passed, but the SDK's advertised objdump fatbin flag printed
usage/exit 2. Exact LLVM source explains the missing action selection; that failure
is retained in [evidence](evidence/gpu-lz4-layout-0879cce.json).

The next change uses reviewed read-only bundle metadata and five closed-output
regressions, plus an [independent CPU verifier](GPU_LZ4_CPU_VERIFY.md) for bounded
raw LZ4 candidates. New metadata, CPU codec/raw, malicious-input, sanitizer and
Windows tests remain required. There is no new stored codec or runtime caller;
kernel/lifecycle review, actual GPU output and useful whole-operation gains
remain open, as do all other full-product packages.


## Executed independent CPU recovery prerequisite

At 86bc830, all five core configurations passed the independent verifier:
806 assertions with LZ4 on Linux/Windows native/sanitizers and 389 without it
on Linux/Windows. The prior df51d8c and 0879cce checkpoints each completed all
13 integration jobs. These do not establish new physical power-loss, GPU-output
interoperability or owner-device results.

The native reader command succeeded and reported gfx1100; admission rejected an
unmodeled empty host placeholder. Captured-schema/extents/digest tests now need
execution, along with the new closed current-AMD synchronization/scheduling
captures. All G02 benefit, G03 lifecycle, automatic learning and full Windows
product exits remain open.


## Offline candidate gate completed

At 1d20f40, Windows offline compilation and exact object metadata inspection
passed with all 28 cases and original worker gates. The current-AMD research
capture failed on an absent literal marker; its actual HIP 7.16 language page
was verified for scope diagnosis, without admitting kernel-semantic conclusions.
The corrected nine-case scope and three native captures remain pending.
Actual GPU output, worker lifecycle and useful end-to-end gain remain unfinished.


## Current-AMD review and capability refusal classification

At 5eaa07a, nine crawler-scope cases and all three current selected-distribution
AMD captures passed. The exact package runtime implementation was also read:
it normally writes both priority outputs. The next defensive guard uses two
bounded observations to separate incomplete/inconsistent capability from a
stable invalid range. A pinned historical-header CPU regression, all twelve
new capability cases and complete SDK/new-source checks remain pending.
It changes no kernel, codec or normal filesystem route. Useful GPU compression,
background governance, durable mapping and every full-product exit stay open.


## Historical retirement reconstruction

The manual retirement-reference workflow is isolated from product targets and
normal tests. Read [RETIREMENT_REFERENCE.md](RETIREMENT_REFERENCE.md) for exact
old-source pins, one trial per disposable VM, phase receipts and original limits.
No owner driver/mount/GPU operation or stored-format change follows. Unknown
retirement remains terminal; a green reconstruction cannot explain the old kernel
state by itself. Publishing-source execution is still required.

Priority capability corroboration qualified atb2cf989; see
[evidence](evidence/priority-capability-b2cf989.json). Full product packages remain active.

At497066c all 13 ordinary jobs and8 Linux source tests passed. Both historical
comparison variants failed preparation before driver installation or trial.
The correction binds actual directory identities and independently reconciles raw
phase/acknowledgement/result/CPU records. Windows/Linux source tests and actual
controlled trials require new-source qualification; D01 remains unresolved.


At400f74c Linux passed16 source cases and Windows passed7 record cases before
rejecting fixture bytes; no manual driver/trial was run. Canonical Git capture
with separately verified exact/CRLF checkout identity is the next18-case gate.
The source fixture failure is not a historical retirement result or GPU evidence.


At ab37c4a, all18 source cases passed on both OSes, all 13 core jobs passed, and
both historical held/closed-handle trials retired under original limits with
exact7001-byte CPU recovery. Their one-shot outcome remains inconclusive for D01.
[Raw source-bound evidence](evidence/retirement-reference-ab37c4a.json).
The separate [native synchronization API probe](HIP_WARP_SYNC_PROBE.md) now needs
its nine-case CPU and exact SDK compiler qualification. Vendor kernels, runtime
routes and stored encodings remain unchanged; useful GPU gain is unproven.


The native synchronization API probe passed its9 CPU cases, actual selected header,
compiler/dependency/object checks and original SDK/20-worker gates ataf2f714
([evidence](evidence/hip-warp-offline-af2f714.json)). Exact physical-input stability
and complete automatic trigger coverage are the next narrow qualification;
no vendor kernel, runtime or GPU-output behavior changes.


At 2fdd01c, all 13 ordinary jobs and the SDK/worker gates passed, including
physical-input stability of the native synchronization probe
([evidence](evidence/hip-warp-stable-2fdd01c.json)).
The separate [native-wave candidate](HIPCOMP_NATIVE_SYNC.md) is experimental,
OFF by default and awaiting its own hosted qualification: seven composition
cases, a compiled CPU index oracle and strict offline object inspection.
No GPU object is loaded, stored codec added or runtime path enabled. D01 remains open.


The native-wave composition passed at 09c4fca: seven source cases, the actual
compiled index oracle, both offline objects and all SDK/20-worker checks.
All 13 ordinary jobs passed; all 121 sanitizer results were reconciled.
[Evidence](evidence/hipcomp-native-sync-09c4fca.json).
The next [bounded byte entry](HIPCOMP_BOUNDED_ENTRY.md) retains the complete
256-KiB allocation cap and checks actual wave geometry before slab access.
Its new CPU/source/image/compiler gates are pending. No runtime or stored codec
is enabled; actual GPU output, useful gain and D01 remain unqualified.


The bounded entry qualified at 857d5c9: all five validator configurations,
all 13 ordinary jobs, 12 source/image cases, exact native AMDGPU symbols and the
complete SDK/20-worker checks passed
([evidence](evidence/hipcomp-bounded-entry-857d5c9.json)).
The next [private typed-module fixture](HIPCOMP_MODULE_LINK.md) adds CPU argument
forwarding and separately opted-in linking. It remains unqualified until its own
execution; no module loading, binary artifact, worker integration or GPU gain follows.


The private typed-module link qualified at c86559b, including all 13 ordinary
jobs, 122 sanitizer tests, five 144524-check validator configurations and 20
confirmed worker exits ([evidence](evidence/hipcomp-module-link-c86559b.json)).
The [LZ4 candidate frames](LZ4_WORKER_FRAMES.md) qualified at 959606a in all five
core configurations and all 13 ordinary integration jobs
([evidence](evidence/lz4-worker-frames-959606a.json)). Enabled builds reported
621 framing checks; disabled builds reported 593. Windows CPU exchanges retained
79 initial/final handles. The [checked slab layer](GPU_LZ4_SLAB.md) then passed
all five core configurations and all 13 jobs at 38229d1: 968 checks with the
decoder and 939 without it ([evidence](evidence/gpu-lz4-slab-38229d1.json)).
The live owner-host model and GUI passed, with exact retirement and complete
staging cleanup ([evidence](evidence/owner-gui-38229d1.json)).
The next [static SDK-worker CPU decoder](CPU_LZ4_WORKER.md) is explicitly opt-in.
New staging, decoder/protocol and both worker-capability configurations require
publishing-source execution. No actual GPU compressor or normal-I/O route follows.
D01 remains open.

The optional static CPU LZ4 worker qualified at 94ec882: all five core
configurations, all 13 ordinary integration jobs, ten staging cases per
configuration, the same decoder's 806/621/968 verifier/frame/slab checks and both
success/unavailable worker retirements. All original 20 admission cases remained.
[Evidence](evidence/cpu-lz4-worker-94ec882.json).
The separate source-snapshot job failed the obsolete 512-file preflight and is
retained as a failure; SOURCE_SNAPSHOT.md defines the corrected combined
file/directory accounting within the unchanged archive-byte/768-entry limits.
New snapshot execution remains pending. No actual GPU compressor is enabled.
## Native compression composition diagnostic

The separate experimental [native LZ4 composition fixture](NATIVE_LZ4_COMPOSITION.md) adds hosted CPU candidate/fallback verification and an explicit GPU-to-native-file diagnostic. It requires matching qualification before owner execution. Normal filesystem I/O does not launch this probe. Its exact-source SDK and 13-job core qualification passed at a047952. One actual GPU payload was stored and independently CPU-recovered; useful end-to-end benefit and physical durability remain unproved.

The new [asynchronous compression controller](ASYNC_LZ4_CONTROLLER.md) reuses bounded worker supervision and evidence-aware recovery while making CPU source selection terminal and independent of worker retirement. Its 13-job core matrix and full SDK qualification passed at f08e6b8; ordinary Windows I/O remains CPU-only.

The experimental [Windows LZ4 advice bridge](NATIVE_WINDOWS_LZ4_ADVICE.md) forwards optional verified candidates through owned session writes and actual SDK dispatch. Existing access, budget, metadata, count and terminal-failure rules remain; its 13-job core matrix passed at 25ea952, including 432 new advised transaction-fault cases. This does not start GPU work from normal writes.

The new [resource-adaptive execution path](ADAPTIVE_LZ4_EXECUTION.md) replaces the tiny prototype ceiling as product/development policy. Its 64-bit uniform layout and resource/time planner size work from demand, actual headroom, qualified costs and device capabilities. New source-bound qualification is pending; streaming transport/runtime integration is unfinished. No adaptive GPU execution or performance gain is claimed from CPU planning or offline compilation.


The experimental [uniform version-2 compression path](UNIFORM_LZ4_RUNTIME.md) adds owned variable-count messages, guarded slab/CPU verification, real sized-channel CPU integration and a typed SDK compute wrapper. Its publishing-source qualification is pending. Resource-sized transport at `38e1f080` passed all 13 core jobs and full SDK qualification; see evidence/adaptive-transport-38e1f080.json. Authenticated version-2 worker packaging, actual larger-window GPU dispatch, normal Windows routing and useful end-to-end benefit remain unfinished.


Uniform frames/slab and typed compute at `f8c0d05` passed all 149 native Windows groups, both Linux builds, Windows raw-only, sanitizers and full SDK qualification. Dependent mount checks remain separate. The explicit authenticated uniform worker package and its metadata-only admission tests are now added and require publishing-source qualification. This enables no ordinary GPU route or owner-device execution; configuration-qualified cost/grant/recovery and Windows write integration remain required.


The explicit resource-admitted uniform controller adds complete parent/child accounting, persistent recovery/quarantine, fresh observation after CPU validation and constant-work terminal CPU selection; see UNIFORM_LZ4_CONTROLLER.md. Its publishing-source checks are pending. The packaged worker at `c96115e` passed all 13 core jobs and SDK qualification. Real cost acquisition, controlled Windows writes and actual uniform-device benefits remain open; no normal GPU route is enabled.


The [uniform GPU/native-write calibration](UNIFORM_GPU_CALIBRATION.md) passed all 13 core jobs, 151 native Windows groups and full SDK qualification at `7e87bb4`. One explicitly admitted owner GPU trial stored 16,918 encoded bytes from 131,072 source bytes and recovered current/prior data through the independent CPU reader. The complete image remained 983,040 bytes, equal to the CPU fixture. Its 602.85 ms exchange included 419.35 ms device initialization and 4.76 ms kernel launch-and-wait. This establishes actual uniform GPU/native-store integration, not comparative speed or whole-image size gains. [Exact source, checks, phases and cleanup evidence](evidence/uniform-gpu-native-7e87bb4.json) is retained. Ordinary callbacks remain CPU-only; reusable configuration-keyed measurements, safe startup amortization, controlled application integration and useful total-cost results remain required.

The [finite uniform sweep](UNIFORM_LZ4_SWEEP.md) passed all 13 core jobs, 152 native Windows groups and full SDK qualification at `847423f`, but its first owner GPU trial failed with native exit `0xc0000409` near the 128 MiB child memory limit. No GPU result was accepted. Independent CPU fallback recovered the complete 1 MiB file and prior data, all locks retired and no FlitzFS process remained. The cause is unproven; [the failure evidence](evidence/uniform-sweep-847423f-failure.json) is retained. Do not repeat that source or hide the result by raising its cap. Reusable bounded-operation device resources and new fault/ownership qualification are next; no speed gain or normal GPU callback route is claimed.

The [reusable uniform compute scope](UNIFORM_LZ4_REUSE.md) passed all 13 core jobs, 152 native Windows groups and full SDK qualification at `d33efd6`. One bounded owner GPU operation stored 135,344 encoded bytes from 1 MiB of source exactly and passed independent current/prior CPU recovery. Worker peak commit was 88.44 MiB under the unchanged 128 MiB cap; all locks and owned processes retired. The complete image stayed equal to the CPU fixture. [Exact evidence](evidence/uniform-reuse-d33efd6.json) records the 626 ms exchange and its limits. This is no comparative speed/whole-image gain or diagnosis of the retained old abnormal exit. Ordinary callbacks remain CPU-only; useful measured costs, autonomous policy, controlled Windows integration and deep collective compression remain open.

The next write-bridge slice implements owned deferred requests in the actual SDK callback path, plus explicit CPU-only deferred writes in the existing disposable RAM-handoff mount scenario. CPU/SDK and real CPU-only pending-response qualification passed at a4ad516; [executed evidence](evidence/owned-deferred-a4ad516.json). Continue with source-bound GPU callback execution, trustworthy automatic costs and helper provisioning, finite coalescing, scalable storage and collective size-first compression. See [the ownership contract](OWNED_DEFERRED_WRITES.md).

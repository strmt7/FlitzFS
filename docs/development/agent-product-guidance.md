# Agent product and evidence guidance

[Working rules](../../AGENTS.md) still govern every task. This reference contains the
detailed product invariants and evidence rules for engineering or qualification
work. Start with the relevant section rather than reading unrelated components.
Unlinked paths in this reference are relative to the repository root.

## Product requirements and storage invariants

FlitzFS is a Windows 11 AMD64 filesystem with helper/tray and driver integration,
not ZIP software. FlitzZip provides mechanisms/inspiration, not a format or
codec constraint. Keep discovery and installation host-agnostic on the supported
OS/architecture. The product must support physical and memory-backed volumes;
the host experiment's memory backing is not a product feature limitation.

Minimum TOTAL stored bytes is the primary compression goal, including models,
dictionaries, indexes, redundancy, temporary work and retained history. Keep
practical read/write and random/cold access; minimum latency is secondary. Use
fast ingestion and stronger collective background compression. Protect immutable
versioned bases/models/dictionaries; bound dependency depth, decode scratch and
amplification. Shared content must survive mutation/deletion of any filename.
Novel/learned codecs need evidence, exact lossless decoding and fair comparisons.

Owner clarification, 15 November 2026: design storage and automatic group
discovery for thousands/millions of files and growth with available capacity.
Use paged indexes, bounded caches, incremental similarity search and persistent
scan progress; avoid whole-namespace residency and all-pairs comparisons.
Compression groups may contain one, two or thousands of files. Choose membership
and size from net stored cost and practical observed access latency. Separate
group membership from indexed decode/restart units so a small read has bounded
work. Current flat-store/64-KiB diagnostic limits are not product group limits.

GPU acceleration is required development work. CPU fallback provides continued
operation and independent reads of every admitted stored representation.
For each newly qualified cross-provider profile, fix source bytes, unit
boundaries, versioned codec and model state, and effort. Require identical
coding decisions, codec bytes and lengths across providers, then verify
independent byte-exact CPU restore. Compare at the codec boundary, not disk
placement; still count total stored bytes. Historical and explicitly distinct
profiles may differ. Preserve their recovery paths and report differences
without claiming equivalence. Record actual execution and residency; device
presence or fallback is not GPU evidence.
Keep immediate CPU selection free of driver calls/waits, terminal per-request
failure, evidence-aware recovery and confirmed retirement before a new worker.

Authoritative namespace, acknowledged writes and decoder dependencies require
CPU-readable recovery. Retain existing COW publication, exact identity/generation
bindings, independent stored/decoded integrity, barriers, terminal I/O fencing
and rollback. Checksums detect damage but do not recreate lost bytes. Define the
failure model and redundancy before claiming repair or power-loss resilience.

Persistent workload learning/optimization is advisory, rebuildable and separate
from essential decoder state. Make maintenance automatically responsive to
workload/content and fresh contention, very low priority, incremental, bounded
and promptly yielding. Mutable learned preferences never override safety gates.

Cooperative shared-base work uses cached per-data-object revisions and immutable
source ownership. Every native data publication/removal must update its guards;
test selected-content invalidation before I/O and unrelated-write reconciliation.
Preparation steps are not an automatic scheduler or a nonblocking commit.

The owner's coherence-catalog clarification requires a persistent sparse,
paged similarity/candidate index in a protected internal logical area, not a
dense all-pairs file matrix or another host partition. Final learning/inference
and all normal operation must work offline without an online model. Minimum
complete stored size remains primary; practical latency and drive wear receive
secondary consideration. Background correlation, compression, defragmentation,
repair and format migration must measure interference and write amplification,
reuse unchanged work and defer/yield under contention. Adapt to each host and
volume's actual data distribution; do not present fixed heuristics as full AI.

Multi-release compatibility and gradual automatic migration are required product
work. Preserve supported older readers/fixtures and immutable CPU decoding
dependencies. Version format semantics explicitly; never reuse identifiers.
Migrate bounded units with verified COW publication and recoverable progress,
not destructive whole-volume upgrades. The release plan specifies the proposed
minimum support window; it is not an implemented updater or a release grant.

## Component reading and current boundaries

Read the canonical contracts for the affected components before editing.
The reference index routes storage, native sessions, Windows callbacks,
worker ownership and compression. The full catalog links narrower format
and codec contracts. Compatibility readers are bounded CPU subsets, never
grounds to initialize HIP or claim full upstream interoperability.
[Reference index](../reference/README.md) · [Complete catalog](../reference/catalog.md)

Normal callbacks/tests do not install/load a driver or create a mount. Native
pending writes own copied input and opaque request identity; use one control
thread/coordinator, exactly one response, ordered CPU publication and joined
completion ownership before destruction. Never replay a committed write after
response delivery fails. Owned immutable inputs and exact worker exit/transport
quiescence remain mandatory. CPU semantic/device-body tests are not GPU execution.

Production GPU routing acquires the installed package automatically, uses
local runtime, device and workload evidence, and keeps independent CPU operation.
Diagnostic controls belong in their fixtures. Preserve old readers and wire
compatibility through verified extensions. Keep compile-only/reference oracles
test-only and exact-source pinned. Use read-only source from upstream repositories.

## Documentation and completion claims

Before changing automatic group discovery, content revision stamps or resource
opportunities, read docs/AUTOMATIC_GROUP_MAINTENANCE.md. Ordinary data mutations
must update physical and content revisions; representation-only shared-base
rewrites update physical revisions alone. Preserve stale-selection rejection,
independent CPU verification, weak session lifetime and one serialized control
context. Supplied/model observations do not prove real host telemetry, low OS
priority or bounded foreground interference. The core controller alone supplies
neither Windows scheduling nor a normal GPU route; the helper integration below
provides separately qualified Windows opportunities.

Read docs/WINDOWS_BACKGROUND_MAINTENANCE.md before changing the helper's volume
factory, PDH observation window, background thread scope or idle loop. Preserve
fresh all-processor observations, measured full-quantum pacing, foreground/stop
preemption before the next quantum, one unconsumed scalar notification and the
separate foreground content generation that protects unsaved editor text.
The helper and writable WinFsp factory now select managed mirrored paged storage.
Read docs/WINFSP_OWNED_CONTROLLER.md before changing callback activity events,
the owned WinFsp scheduler or its start/stop lifecycle. Keep signal/wait handle
ownership, deferred-publication change detection, unchanged-volume quiescence,
full-quantum pacing and one joined controlling thread. Indexed volumes also
consume the durable retirement queue. Preserve shutdown ownership and the
separate current-source mounted qualification for the linked provider.
Read docs/WINDOWS_MEMORY_VOLUME_FACTORY.md before changing shared allocation,
WinFspMemoryVolume composition or retained CPU inspection. Keep actual fresh
headroom collection, on-demand locking, distinct reserved and resident
accounting, backing lifetime through joined shutdown and explicit join before
CPU inspection. Routine maintenance checks the working-set lease without
scanning locked pages. Full page checks run in the owning control context.
Preserve exact cleanup accounting and distinguish native RNG/PDH initialization
from product-owned handles.
Background scheduling is not GPU qualification or
permission to install a driver. Preserve exact resource retirement checks;
separate native PDH cold initialization from leaks in product-owned lifecycles.

Read docs/development/documentation.md before changing documentation. Follow
FlitzZip's end-user README/navigation logic, adapted to FlitzFS. README contains
product information and links, never commit/test histories, internal budgets,
worker details or per-round updates. Preserve existing paths, notices and failure
evidence. Component contracts, current plans and source-bound receipts belong
under docs/, with links from the relevant index.

Update FORMAT, SAFETY, ROADMAP and validation records when actual behavior
changes. Keep a concise current checkpoint, separate from historical results.
Report what changed, why, executed checks, resource cleanup and material limits.

Use docs/RELEASE_EXECUTION_PLAN.md as the current release work/effort/gate plan
and docs/BENCHMARK_PROTOCOL.md for objective comparisons. Prefer recognized
DiskSpd/fio/fsbench and correctness/codec suites where suitable; custom tests
cover only explicit gaps. Preserve all trial results and measure complete
stored bytes, CPU/GPU setup, access costs and background interference. Historical
example timings, synthetic zeros or selected best runs do not establish records.
Do not claim release readiness, exceptional compression, GPU speedup or data-loss
immunity without evidence covering that specific claim. Keep the full goal active
until its required product work is actually complete; do not release autonomously.

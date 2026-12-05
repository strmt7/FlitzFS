# Release readiness

FlitzFS is in development qualification. All twelve stable release gates
require exact-candidate evidence. The owner makes the release decision.
The execution plan estimates **59–127 person-weeks** for the current scope
at low confidence. It identifies the evidence that can narrow that range.
[Current gate ledger](RELEASE_EXECUTION_PLAN.md#current-gate-ledger) ·
[Engineering estimate](RELEASE_EXECUTION_PLAN.md#remaining-engineering-effort) ·
[Whole architecture and release distance](architecture/WHOLE_ARCHITECTURE_REVIEW_2026-12-03.md)

## Current CPU and Windows checkpoint

| Area | Demonstrated coverage |
| --- | --- |
| CPU integration | The source-bound `3311a5d` Linux Release runs passed 163 raw checks with one expected Zstandard skip and all 168 pinned-codec checks. The same revision passed all 261 native Windows checks. Its separate relocated executables matched healthy extraction and salvage on Linux and Windows. [Exact test manifests and hosted receipts](evidence/cloud-cpu-integration-2026-12-05.json) |
| Writable Windows path | The `4c88118` clean-reopen checkpoint passed all 13 jobs in its hosted core workflow, including the read-only smoke test and all seven writable profiles on disposable Windows guests. The writable profiles include acknowledged recovery after interruption and a fresh writable restart. [Exact hosted workflow](https://github.com/strmt7/FlitzFS/actions/runs/47461042202) · [Reconciled mounted receipt](evidence/cloud-dense-clean-reopen-fence-reuse-2026-12-05.json) |
| Allocation retirement | The RAM model recovered the same bytes across interrupted directory publication. A hosted Windows SDK fixture with a modeled provider released the same 128 KiB using four fences in two single-unit turns and two fences in one grouped turn. Both arms preserved waiting reads and CPU recovery. [Grouped retirement evidence](evidence/cloud-dense-grouped-retirement-2026-12-04.json) · [Hosted SDK timings](evidence/cloud-winfsp-interior-retirement-timing-2026-12-04.json) |
| Mounted provider pressure | A disposable Windows guest held a 3,014,656-byte ceiling through four matched Win32 write retries. The pinned and one-unit arms refused with zero bytes. Two retired units funded the 4 KiB retry and flush. Four units also funded durable write and change timestamps through handle close while EOF stayed at the ceiling. All four arms independently reopened writable. [Mounted pressure evidence](evidence/cloud-mounted-retirement-pressure-2026-12-04.json) |
| Capacity through Cleanup and Close | Early retirement funded all eight CPU lifetimes under the original provider ceilings. Reactive retirement completed five of eight. A control that unlinked successfully needed 128 KiB more to complete writable restart. Both refused restarts retained its selected sequence and detached payload. The hosted WinFsp SDK verified the funded and fenced outcomes at one ceiling. [Lifetime capacity and SDK controls](evidence/cloud-dense-lifecycle-reserve-2026-12-04.json) |
| Deferred inode retirement | All 261 tests passed on the exact hosted native build with cooperative backlog estimates. The quote yielded to a foreground read during provider sampling. A fresh estimate funded two reaper commits inside the original EOF, and independent CPU recovery matched. [Hosted cooperative quote evidence](evidence/cloud-winfsp-reaper-yield-2026-12-04.json) |
| Allocation pricing for a refused append | The combined observation sampled the provider once and used two map run visits where the previous path used four. The sample and quote carry the same EOF. All 261 exact-source hosted native tests passed. The quote yielded during sampling and a fresh quote inspected the queued inode with zero backing writes across both calls. [Matched allocation observation](evidence/cloud-refused-append-observation-2026-12-04.json) · [Exact-source native job](https://github.com/strmt7/FlitzFS/actions/runs/47450722079/job/145451486842) |
| Packed backlog estimates | Across 72 matched CPU observations, checked packed inode-page reuse preserved the returned queue prefixes and made zero backing writes. At 128 packed inodes a complete cooperative quote read 1,213,264 bytes, down from 3,218,162 bytes at both failure units. The standalone inode results matched their controls. [Source-bound quote measurements](evidence/cloud-reaper-inode-page-reuse-2026-12-05.json) |
| Foreground arrivals during a marker read | In eight of 12 matched CPU shapes, the marker needed backing I/O and the quote now yields before checking its inode. The 128-file packed case read 58,108 bytes on yield, down from 82,020 bytes at both failure units. Complete quotes and retained bytes matched in all 12 shapes. [Matched arrival and control results](evidence/cloud-reaper-marker-arrival-2026-12-05.json) |
| Mounted deferred inode queue | Three Win32 deletes queued seven reaper commits. Two uncached reads at offsets 0 and 4,096 arrived during successive provider samples. Both quotes yielded before inspecting an inode, and each fresh quote recovered the exact batch count and price. Two fences retired 896 KiB and the backing reopened writable at the original 38,797,312-byte EOF. [Repeated arrival and recovery](evidence/cloud-mounted-reaper-repeated-arrival-2026-12-05.json) |
| Explorer bundle | The exact hosted Visual Studio Release build for `3311a5d` carried 11 configured input identities and four matched WinFsp SDK payloads. All six attachment commands and 40 independent recovery commands retired cleanly. Signed installation and update remain release gates. [Exact-source Explorer job](https://github.com/strmt7/FlitzFS/actions/runs/47452193732/job/145456537895) · [Build material checks](evidence/cloud-explorer-build-inputs-2026-12-04.json) |
| Mounted timing | Two complete disposable Windows runs each verified 1,152 scheduled reads and 18 flushed writes. The revised run overlapped eight reads with retirement, and its repeat overlapped six. The writes in those traces followed the owner turn. A separate controlled write overlapped both fences. Sustained mixed contention on installed backing remains open. [Mixed trace evidence](evidence/cloud-mounted-retirement-mixed-2026-12-04.json) · [Controlled write evidence](evidence/cloud-mounted-retirement-aligned-write-2026-12-04.json) |
| Offline CPU recovery | Relocated raw and codec-enabled Linux executables passed 84 checks each. Independent extraction returned the same 141,402 bytes from both linear and dense fixtures. The damaged-file cases also returned the expected salvage prefixes. [Exact CPU recovery receipt](evidence/cloud-portable-current-cpu-recovery-2026-12-04.json) |
| Historical writable compatibility | The CPU matrix verified 44 supported writable reopens and edits, and 20 zero-write refusals by the pre-packed-inode writer. It distinguished repair of the four pre-final-fence cuts from the later acknowledged edit. [Writable compatibility evidence](evidence/cloud-packed-inode-writable-reopen-2026-12-04.json) |
| Packed writable attach | Charging actual decoded audit allocations reduced the 131,072-name shuffled fixture's backing reads from 824.68 MB to 465.41 MB. The 39 matched reopens preserved both fences and durable digests. Elapsed results varied across repeat runs. [Audit allocation and read evidence](evidence/cloud-audit-page-charge-2026-12-04.json) |
| Dense writable reopen | The clean allocator and image checks now share a physical flush. Both CPU geometries preserved the selector and advisory flushes, exact reads and zero writes. All 24 changes injected at the remaining fences caused refusal and exact independent recovery, and the subsequent repairs still used five flushes. All 261 hosted Windows native cases passed. [Matched fence and repair evidence](evidence/cloud-dense-clean-reopen-fence-reuse-2026-12-05.json) |
| Compression and reopen | In 100 CMake arms, selected and retained contents matched. At 4 KiB, sealing after an early edit burst saved 64 KiB at the final reopen. Moving those same edits to the end erased the saving. Holding a reader delayed retirement of the old image. Automatic scheduling and comparative size and access claims remain open. [Matched CMake replay](evidence/cloud-cmake-seal-lifetime-2026-12-04.json) · [Compression and layout decisions](architecture/WHOLE_ARCHITECTURE_REVIEW_2026-12-03.md#3-group-by-similarity-and-expected-time-together) |
| Combined cold cohorts | In the modeled 64 KiB replay with retained CMake, PostgreSQL and SQLite revisions, the joint mirror occupied 2,304 KiB. The late seal saved another 192 KiB and added 3.54 MB of owner writes. The same candidate declined after the earlier revisions retired. [Cohort geometry and matched controls](evidence/cloud-seal-cohort-geometry-2026-12-04.json) |
| Paired lifetime selection | All 240 modeled arms pass exact recovery. Frozen overlap weighting is worse on the training sampled-EOF objective but improves held-out regret by 720,896 byte-samples and terminal EOF by 896 KiB versus the simple rule, with more reads and staging. Both remain diagnostic; no production scheduler change or installed-host performance claim. [Paired locality study](evidence/cloud-paired-seal-locality-2026-12-05.json) |
| Historical CPU compatibility | The current Linux 32-case matrix matches all prior input-image digests, accepts 44 supported writer cases and refuses 20 unsupported ones without writes or fences. All 16 current dense attaches use one fewer fence with unchanged remaining writer fields. The hosted Windows Server report matches all Linux layout/case fields exactly; all 224 child commands and four build trees retired. Installed Windows 11 upgrade/rollback remain open. [Historical compatibility lane](evidence/cloud-historical-cpu-lane-2026-12-05.json) |
| Application mount retirement | The disposable Windows Server WinFsp test opened the actual host junction. Windows returned access denied while held; recheck retained the blocked owner, then completed detach after absence. Two independent Win32 clients acknowledged and recovered the exact bytes at different mount paths; both clients and owner retired. Installed Windows 11 Explorer lifecycle remains open. [Actual junction evidence](evidence/cloud-mounted-application-retirement-2026-12-05.json) |
| Optional advice allocation | Explicit opt-in dense creation retains the reserved range without mapping either slot; modeled small volumes save 128 KiB before funding. Reopen uses a conservative fresh input floor, and all 60 modeled offer cuts retain exact payload and permit subsequent writes. Default unchanged. In 48 matched CPU arrival arms, all eight short-owner final sizes save 128 KiB each; longer owners tie after funding and add provider work. A 24-arm high-credit history verifies 120 selections: one-window deferred owners lose twelve scrub restores and read more; two-window owners match scrub restores while avoiding historical group credit and reducing provider traffic. The opt-in fresh dense pair now writes 128 KiB less and uses one fewer fence, with the same selected EOF. Generic advice is unchanged; actual provider interruption and installed latency remain unqualified. [Initialization evidence](evidence/cloud-direct-deferred-advice-2026-12-05.json) · [High-credit evidence](evidence/cloud-deferred-advice-high-credit-2026-12-05.json) · [Cadence evidence](evidence/cloud-deferred-advice-owner-cadence-2026-12-05.json) · [Integrated policy evidence](evidence/cloud-deferred-dense-advice-policy-2026-12-05.json) |
| Purpose-funded dense advice | Third explicit policy seeds a verified initial scrub cursor without another journal publication. Both CPU geometries preserve exact payload across 42 modeled interruptions; mapped branches retain the exact initial cursor, and stale or unfunded proof cannot choose a new owner, and current input settlement grants no historical group credit. The matched 36-arm high-credit study retains all 12 short-owner scrub restores while saving 56.0 MB of reads versus input-only and 22.9 MB versus eager. All 48 low-credit controls match by normalized receipt. Default unchanged; installed qualification remains open. [Three-policy evidence](evidence/cloud-purpose-advice-replay-2026-12-05.json) · [Verified scrub evidence](evidence/cloud-verified-scrub-advice-2026-12-05.json) |
| Catalog work attribution | Matched 36 CPU arms reconcile 95,423 group turns: 25,190 lookup turns read 48.1 MB without an additional usable nomination in these histories, while cached-only miss turns have no provider I/O. All measured storage outcomes match the reference, with one zero-work duty drift. Positive lookup controls and installed latency remain to qualify; no gating change. [Catalog turn evidence](evidence/cloud-catalog-turn-attribution-2026-12-05.json) |
| Selected ownership context | In the 256-file CPU memory profile, the integrated shadow plus the same selector read reduces matched aggregate reads by 51.7% inline and 25.9% packed; packed overwrites remain costlier than a full audit. It checks selected root, live allocator and provider revision but never changes admission. The independent 128-arm holdout confirms the frozen three-quarter dual cap reduces modeled reads including fallback by 27.9% versus full-only. Provider continuity and installed service time remain open. [Budget study](evidence/cloud-ownership-budget-admission-2026-12-05.json) · [Ownership shadow evidence](evidence/cloud-dense-selected-ownership-shadow-2026-12-05.json) |
| Paired-file seal recovery | The experimental packed layout recovered across 60 modeled publication interruptions and saved 320 KiB in each of four matched cases. The audit reuse change then reduced 64 KiB packed repair reads from 206.10 MB to 175.30 MB after a descriptor loss. Both file workspace types reopened the repaired successor. [Paired publication and loss controls](evidence/cloud-packed-file-seal-recovery-2026-12-04.json) · [Audit read comparison](evidence/cloud-descriptor-reconstruction-audit-2026-12-04.json) |

The next integration milestone uses one supported Windows 11 and backing
tuple for an exact package, a populated Win32/Explorer trace through churn,
and independent recovery of acknowledged operations followed by fresh writable
reopen. The CPU implementation steps track the verification and comparison work
that can proceed before that tuple is available. The release plan also carries
the remaining hardware-dependent gates.
[Next integrated qualification](RELEASE_EXECUTION_PLAN.md#next-integrated-qualification) ·
[CPU implementation steps](development/CPU_CONTINUATION_2026-12-01.md#work-packages-and-acceptance) ·
[Implementation work packages](IMPLEMENTATION_PLAN.md) ·
[Release critical path](RELEASE_EXECUTION_PLAN.md#critical-path)

## Historical checkpoints from November 2026

This assessment separates implemented mechanisms, executed qualification and
unmet product goals. A passing fixture or large assertion count is not a
completion percentage. There is no defensible release date yet: ordinary
accelerated operation, scalable storage and the central collective-compression
mechanism still need implementation and measurement.

## Demonstrated progress

The indexed memory controller automatically compacts measured obsolete history,
preserves open handles during the verified switch and retires unpinned backing.
The provider derives virtual capacity and page isolation from the host. A
separate Server 2025 fixture exercised mounted indexed I/O on an earlier
source revision. Windows 11 client qualification, persistent fault resilience,
automatic AMD benefit and extreme comparative compression remain release gates.
[Current compaction evidence](evidence/indexed-background-compaction-2026-11-18.json) ·
[Mounted indexed Windows evidence](evidence/indexed-owned-windows-2026-11-18.json)

The [shared adaptive memory factory](WINDOWS_MEMORY_VOLUME_FACTORY.md) now serves
both helper and WinFsp composition. It retains backing through controller stop
and admits independent CPU inspection only after an explicit join. Its tests
separate native RNG initialization and loaded-host deferral from owned-resource
leaks and actual idle publication. Native-provider/mounted qualification remains
open; this is not a release-package exit.

The [owned WinFsp controller](WINFSP_OWNED_CONTROLLER.md) now connects callback
events, live Windows resource observations/priority, pacing and serialized
start/stop ownership. Normal/ASan tests formed a two-file shared-base group and
verified independent CPU recovery. Its lifecycle provider is injected; a real
current-source mounted product, useful ordinary GPU path and release readiness
remain unqualified. This advances integration without closing a release package
or reducing the uncalibrated effort estimate above.

The [WinFsp paged bridge](WINFSP_PAGED_VOLUMES.md) now connects the shared managed
engine to writable SDK callbacks, compatible retired-owner resume and cooperative
grouping. Source-bound raw/ASan tests use the real user-mode DLL and injected
lifecycle functions. Actual mounted scheduling, interference, driver deployment
and current-source Explorer qualification remain open.

The [Windows background helper](WINDOWS_BACKGROUND_MAINTENANCE.md) now uses the
managed paged engine with live resource admission, measured pacing, automatic
groups and foreground/stop ownership. It remains unmounted. Normal Explorer
access through the driver/framework is required; its paged factory and mounted
maintenance/lifecycle integration are next, not an optional replacement by the
helper's editor. No driver installation is qualified by this checkpoint.

[Automatic shared-base discovery](AUTOMATIC_GROUP_MAINTENANCE.md) now operates
through managed paged sessions with supplied-observation resource admission,
content-feature reuse, outcome suppression and selected-edit reconciliation.
This bounded CPU baseline still needs live Windows background scheduling,
persistent scalable coherence, stronger compression and useful AMD execution.
Its source-bound checks do not close a product release gate.

[Protected shared-base groups](SHARED_BASE_GROUPS.md) add an explicit cross-file
CPU representation with immutable mirrored dependencies and conservative complete
compacted-image admission. This is a tested position-aligned baseline; automatic
learning, contention-aware scheduling, stronger models, AMD acceleration and
representative access/size comparisons remain open. The release effort range
has not been recalibrated from this small implementation slice.
Preparation now yields between decoded extents and preserves unrelated commits;
publication remains synchronous and restart progress is volatile.

The explicit [paged native backend](NATIVE_PAGED_BACKEND.md) connects native
operations and sessions to paged object storage through the shared engine.
Native metadata is still a complete bounded flat Model; scalable names/extents,
migration, automatic handoff/reclamation and Windows factory integration
remain open. Explicit [managed paged volumes](MANAGED_PAGED_VOLUMES.md) now
support context-preserving synchronous selection, typed resume and funded advice.
The separate [inode-record layout](INODE_RECORD_NAMESPACE.md) now provides
incremental metadata publication without removing those remaining limits.
Conditional owner permission for a qualified FlitzFS-related driver does not
qualify an experimental driver or authorize GPU/unrelated driver changes.

The latest qualified hardware source is d384b6c20cf686520e3a94c156e532307ca0fbf8.
All thirteen core jobs and all 53 prescribed selected-SDK commands passed before
one predeclared CPU/GPU, GPU/CPU, CPU/GPU owner comparison. Each request began
with new identical storage and the same fingerprinted 1,048,576-byte source.
All three GPU requests produced and stored verified candidates. All six requests
passed independent current/prior CPU readback, exact injected response ownership,
joined service threads, confirmed transport retirement and zero final locks.
[Complete source-bound comparison](evidence/owned-service-comparison-d384b6c.json)

Median owned request time was 24.2311 ms for CPU and 513.918 ms for GPU; ranges
were 20.0793–28.1673 ms and 505.7415–713.1048 ms respectively. All six complete
images occupied 1,310,720 bytes, with 135,648 active payload bytes each. The image
exceeded input size. This fixed case showed **no speed or stored-size benefit**.
The request scope includes enqueue/input copying through service join, excluding
volume setup and final independent readback. Three trials per backend, one
synthetic source and cold workers do not establish general filesystem performance
or reusable production costs. Memory peaks are cumulative across the shared job.
The operations were unmounted and used an injected response sink; real GPU
SendResponse/Explorer delivery remains unproven. The postflight found no named
FlitzFS processes, unchanged runtime bytes and GPU status OK; its bounded log
query does not prove absence of every possible driver fault.

The previous non-reusing sweep exited with 0xc0000409; CPU fallback and recovery
passed. The successful replacement does not establish that historical failure's
cause. Keep the failed evidence and do not claim a proven memory-cap diagnosis.
[Failure evidence](evidence/uniform-sweep-847423f-failure.json)

The new finite-sweep observation round adds source/adapter/grant-bound timing
of setup, each serialized work phase, slowest kernel/quantum and final retirement.
The instrumented source passed its complete isolated gates and one bounded
hardware operation. Setup took 423,295,500 ns of the 467,675,900-ns measured
compute scope; accumulated kernel/full-wait time was 21,927,100 ns. These are one
sample's host wall measurements, not GPU-event timing or a reusable cost bound.
The result prioritizes safe amortization and complete Windows integration over
kernel-only tuning. Automatic qualified costs and ordinary GPU activation remain
unimplemented. That earlier source-11fbf07 profiling remains useful diagnosis,
not a reusable grant or a substitute for the new service-composition evidence.

## This implementation round

The bridge, first qualified at a4ad5166d5063d820cfdd704a600ea20a23f1d93, implements one owned deferred write in the actual SDK callback
path. It owns immutable input and request identity, serializes coordinator access,
orders following callbacks through CPU publication, and joins response ownership
before filesystem destruction. All 13 core jobs, 154 native test groups and the full ROCm SDK gate passed.
The 54 deferred checks include owned input, exact response, held-worker CPU
fallback and concurrent shutdown. The real CPU-only pending-response mount
passed with independent current/prior recovery and complete cleanup.
[Executed source-bound evidence](evidence/owned-deferred-a4ad516.json)

The explicit CPU comparison mode at 94af72c passed all thirteen core jobs, all
52 prescribed SDK commands and one bounded owner CPU case, with independent
current/prior readback and complete retirement. Its coarse request clock returned
0/16 ms, so those values are not precise speed measurements. Higher-resolution
request timing and source fingerprints subsequently passed at d384b6c and were
used for the comparison above. [CPU-mode evidence](evidence/owned-deferred-cpu-94af72c.json).

Source 94aaa2a adds driver-independent control composition and optional encoded
advice receipts. Its 154 native groups include 57 deferred and 226 controlled
checks; all thirteen core jobs and all fifty prescribed SDK commands passed.
The new owned-service CPU fixture and one actual unmounted GPU case passed.
CPU-only callback/mounted tests and the injected GPU response are separate scopes.
Automatic helper/cost acquisition, cross-operation batching and ordinary GPU SDK
delivery remain unfinished. The first source 7ef0dd3 failed Windows compilation; its missing include
and SDK variable-tail initialization errors were corrected without suppressions.
[Failure record](evidence/owned-deferred-7ef0dd3-build-failure.json)

This is useful integration progress, but does not close any of the three largest
product exits: ordinary useful automatic GPU I/O, scalable populated storage and measured
collective compression. It does not justify a calendar estimate or percentage.
[Ownership and qualification contract](OWNED_DEFERRED_WRITES.md)

## Product gaps and release gates

The local implementation round adds explicit exact shared extents with private
updates, legacy-format rejection and independent CPU reads. The existing native
suite and new sharing suite pass in raw-only Release and MSVC AddressSanitizer
configurations. Two equal 64-KiB files occupy a 393,216-byte freshly compacted
image versus 458,752 bytes for the unshared control. That complete-image saving
is specific to this duplicate fixture; both images exceed the 131,072-byte input.
It does not demonstrate learned/extreme compression or a GPU benefit.
[Local scope and retained failures](evidence/local-native-shared-minimum-2026-11-15.json).

New native volume files use indexed inode, name and extent storage. The legacy
flat profile retains its 256-inode and 64 MiB image limits. The November paged
object-store experiment separately populated one million synthetic 16-byte
records. [Indexed native transactions](INDEXED_NATIVE_VOLUME.md#writable-transactions) ·
[Legacy limits](NATIVE_FILESYSTEM.md) ·
[Paged object experiment](evidence/local-paged-store-2026-11-15.json)

Matched Linux CPU reopen runs checked all names, inode bindings and payloads
for 32,768 shuffled 17-byte files across 64 directories on a RAM provider.
At both modeled 4 KiB and 64 KiB failure units, writable reopen read
90,231,667 image bytes, fenced the image and selector once each and issued
zero backing writes. Matched 4 KiB and 64 KiB RAM runs extended the workload
to 100,000 names across 50 directories. Attach took 424 and 444 ms
respectively, read 336,192,979 image bytes in each case and issued zero
writes. Both runs independently verified every name, inode and payload.
The ordered RAM profile extended the checked namespace to one million
named files at both failure units. Writable attach took 1.73 and 1.67
seconds, read 1,460,713,733 image bytes and issued zero writes in each run.
The scale gate still requires ordinary I/O and startup measurements from
representative Windows 11 mounts, including populated large-directory cases.
Collective groups also need practical access latency at varied group sizes.
[4 KiB replay](evidence/cloud-cpu-cross-revision-2026-12-01.json) ·
[64 KiB replay](evidence/cloud-packed-reopen-64k-2026-12-01.json) ·
[100,000-file CPU run](evidence/cloud-indexed-100k-reopen-2026-12-01.json) ·
[Million-file CPU run](evidence/cloud-indexed-million-reopen-2026-12-01.json) ·
[Scale plan](IMPLEMENTATION_PLAN.md#4-e01--scalable-native-inode-name-and-extent-storage)

| Area | Current position | Required exit |
|---|---|---|
| Ordinary Windows GPU I/O | Three unmounted GPU requests in a matched six-request series passed; real CPU-only mounted responses passed separately; automatic activation remains absent | Explorer/Win32 writes use admitted GPU work automatically when useful; reads and fallback work with GPU absent; cancellation and shutdown retire exactly |
| GPU benefit | Actual bounded GPU bytes and CPU recovery demonstrated | Repeated controlled comparisons on varied real data show useful complete-operation throughput and/or net stored-size benefit |
| Capacity | Native indexed writable reopen and independent readback verified one million ordered and 100,000 shuffled named files with 17-byte payloads across 50 directories at 4 KiB and 64 KiB in RAM. | Qualify bounded resident state, practical I/O and attach latency at the claimed scale tiers on representative Windows 11 mounts |
| Extreme collective compression | Protected shared-base literal-patch groups and automatic aligned discovery exist; stronger learned/multi-reference methods remain research | A lossless cross-file representation produces substantial held-out TOTAL-size gains after automatic reclamation, with practical individually addressed reads and protected dependencies |
| Resource adaptation | Live admission, resource-sized layouts/planner and terminal recovery exist | Automatic configuration/shape cost acquisition, contention-aware selection and finite low-priority work; no host-specific product defaults |
| Learning and maintenance | Persistent advisory-state, automatic volatile grouping, live Windows opportunities and explicit recompression/handoff primitives exist | Persistent scalable workload learning drives grouping/codec/layout choices and resumes after restart while promptly yielding to foreground work |
| Durability and repair | Copy-on-write checkpoints, redundancy for selected metadata and process/fault fixtures exist | Explicit acknowledged-write contract, data/dependency redundancy, recovery/repair and fault campaigns cover the promised backend failure model |
| Windows product | Native callbacks, helper/app/tray and disposable-VM writable probes exist | Complete promised Win32 semantics, Windows 11 client qualification, lifecycle, packaging, secure installation/update and supported volume-creation workflows |
| Security and comparisons | Source/dependency inventories and bounded-input checks exist | Independent review, malformed-input/fuzz campaigns, reproducible filesystem comparisons, supply-chain/installer review and exact-build acceptance |

Populated capacity counts actual named files and stored payloads. Hosted Windows
Server mount results apply to the tested guest. The release gates require
separate Windows 11 client qualification and physical power-loss evidence for
the persistent providers that claim it.

CPU fallback may encode with a different codec and produce a different size.
It must continue operations and independently decode every admitted GPU-stored
format and protected dictionary/model/base. CPU/GPU compressed-stream equality
is not a goal. Recovery compares decoded source bytes.

## Direction and revised emphasis

The ownership, transaction, containment and independent-reader foundations are
useful. Delivery has nevertheless accumulated many isolated stages while the
main user-visible GPU path and the distinctive compression engine remain absent.
Further assertion counts and documentation alone will not close that gap.

The measured small-request route must not be enabled merely because a GPU exists.
The next implementation must reduce setup per useful byte through a finite
amortized lifecycle and implement protected cross-file compression with an
independent CPU reader. Advance scalable indices and automatic Windows routing
alongside those mechanisms. Setup amortization alone cannot create a storage
gain when CPU and GPU choose equally sized representations. Acquire only the
measurements needed to choose the next implementation; avoid unchanged reruns,
indefinite LZ4 tuning or disconnected capability probes. Keep the
[implementation plan](DEVELOPMENT_PLAN.md) and its dependency ledger current.

Before a credible release estimate, demonstrate all three: useful ordinary GPU
I/O, bounded scalable populated storage, and a measured cross-file compression
advantage. After those, durability, Windows/security qualification and comparative
testing remain substantial work. Superior compression is an experimental goal,
not an established property of the current code.

No test establishes survival of arbitrary bugs or destruction of every copy.
Specify the covered fault model and retain enough independent data/dependencies
to recover under it; detection alone is not repair.

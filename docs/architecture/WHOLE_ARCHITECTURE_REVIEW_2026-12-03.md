# FlitzFS architecture and release distance

Baseline reviewed against `d3a9d470042fc46b1afd123f57c5a23b78e835b0` on
3 December 2026. Qualification findings updated on 4 December 2026.

The useful product boundary is a writable Windows volume backed by an
ordinary file, with space savings that survive normal edits and an independent
CPU recovery path. Judge the indexing, allocator, codecs, scheduler and Windows
adapter on one end-to-end file trace. The common outcome is a verified
acknowledged write and a volume whose selected bytes, space and read cost can
be measured again after restart.
[Current architecture](CURRENT.md) · [Target architecture](TARGET.md) ·
[Product scope](../REPOSITORY_OVERVIEW.md)

## Release distance

FlitzFS is in development qualification. A writable native indexed engine,
protected file images, bounded WinFsp guest runs and a portable CPU recovery
reader exist. The reviewed source passed 176 raw and 181 codec-enabled Linux
CPU tests, with one expected Zstandard-dependent skip on raw. All twelve stable
release gates still require their exit evidence on
one exact candidate and its declared support matrix. Results from older
artifacts, hosted guests and dense RAM models cover individual cases.
[Gate ledger](../RELEASE_EXECUTION_PLAN.md#current-gate-ledger) ·
[Exact CPU qualification](../evidence/cloud-whole-cpu-qualification-2026-12-03.json) ·
[Reviewed source and receipts](../development/RELEASE_CODE_REVIEW.md)

The December 4 hosted native callback suite passed all 259 tests with
the corrected dense reclamation fixture. The fixture prepares the metadata
required for writable WinFsp restart. The independent CPU model verified
the corrected metadata and exact bytes through compaction and reopen.
The dependent disposable mount job passed its four probes, and the seven
writable jobs reconciled on one probe artifact. The exact installed
Windows 11 package and physical backing remain release gates.
[Callback qualification](../evidence/cloud-winfsp-shadow-reopen-2026-12-04.json) ·
[Disposable mount qualification](../evidence/cloud-cpu-continuation-qualification-2026-12-04.json) ·
[Writable mount qualification](../evidence/hosted-winfsp-writable-mounts-2026-12-04.json)

| Decision boundary | What exists | Evidence that advances the release |
| --- | --- | --- |
| Candidate identity and delivery, S1 and S10 | Reproducible CPU checks and portable recovery tooling | Bind the source, dependencies, signed Windows helper, installer, CPU recovery package and supported backing tuples. Verify clean and offline installation, update and removal. |
| Mounted behavior and scale, S2 and S7 | Writable WinFsp paths and bounded guest traces | Run the exact package on interactive Windows 11 against a frozen Win32 and Explorer trace. Attribute attach, foreground I/O, sharing, caching and lifecycle costs at realistic sizes. |
| Reuse, durability and compatibility, S3, S8 and S9 | Model and process interruption cases, older format readers and exact independent recovery | Verify acknowledged data and selected ownership on each supported physical backing, including failure boundaries, saturated churn and interrupted upgrade or rollback. |
| Compression, scheduling and optional acceleration, S4 through S6 and S11 | Verified CPU layouts and workload-dependent grouping and sealing gains | Establish the complete protected-size, random-read and write-cost frontier. Qualify interrupted maintenance and publish matched comparisons on the declared host and backing. Each advertised accelerator route also needs installed evidence. |
| Stabilization, S12 | Source-bound test receipts | Repeat the affected checks after material changes, complete the exact-candidate soak, and provide the owner with the release decision packet. |

The broad execution plan carries a low-confidence estimate of **59–127
person-weeks**. Treat it as a scope estimate for the existing plan. Its largest
unknowns are bounded writable attach, useful fully integrated compression,
physical-provider recovery and exact installed qualification. A candidate
based on a smaller advertised support matrix would have a different critical
path and needs a separate owner decision. For the current target the next
meaningful milestone is one source-bound, signed-package trace through install,
mount, churn, independent recovery and fresh writable reopen on a declared
Windows and backing tuple.
[Engineering effort](../RELEASE_EXECUTION_PLAN.md#remaining-engineering-effort) ·
[Critical path](../RELEASE_EXECUTION_PLAN.md#critical-path)

## Keep the authorities explicit

| Layer | Authority | Failure or lifetime boundary |
| --- | --- | --- |
| App, helper and WinFsp callbacks | Mount lifetime, OS grants and delivery of client completion | Dispatcher shutdown and retired callbacks precede release of the file holder. Keep exact Win32 outcomes in the external trace. |
| `NativeFileSession` and indexed namespace | One control thread owns live handles, file lifetime and operation ordering | Index and extent edits are validated against the checked committed view. A retained snapshot still has the old view after a rename, delete or rewrite. |
| Paged storage and outer selector | Checked records and roots give the image checkpoint. The selector binds image identity, epoch and placement. | A READY private target and a published selector are distinct events. Observe their barriers separately. |
| Packed backing, sealed base and writable tail | Allocation ownership, region placement and pin-qualified reuse | Reclaim a range after the selected and recoverable roots and outstanding reader pins have released it. Report logical reuse and outer physical release separately. |
| Codec selection, candidate discovery and maintenance | Proposals and bounded work; checked input and ordinary publication govern adoption | Advice and optional acceleration can be regenerated. Preserve CPU decode and independent recovery for every selected representation. |
| Recovery executable | Independent verification of the selected state and exact export | Hold and recheck the selected source through destination flush. Track whole-image audit and selected-file recovery as distinct claims. |

These boundaries put complexity where it earns a result. The indexed engine
and CPU recovery are the reference implementation. The adapter owns filesystem
semantics and the placement provider owns durability qualifications. Codecs and
scheduler choices can evolve around those contracts. Every performance change
gets a named layer, a failure boundary and an end-to-end metric.
[WinFsp controller](../WINFSP_OWNED_CONTROLLER.md) ·
[File-session API](../NATIVE_FILE_SESSION.md) ·
[Native paged maintenance](../NATIVE_PAGED_MAINTENANCE.md) ·
[Persistent volume layout](../PERSISTENT_VOLUME_FILE.md)

## Experiments that change design decisions

### 1. One release trace with three execution adapters

Extend the existing native fault and Windows client witnesses around a shared
operation manifest. Start with create, small and cross-extent writes, resize,
rename, a cached flush, retained-reader verification, unlink, restart and
fresh writes. The CPU model executes the logical reference. The installed
Win32 client supplies ordinary results and acknowledgement timing. The
independent recovery process reopens the durable image and verifies the
acknowledged state. Use stable operation IDs, expected byte hashes, names,
inode identity where available, acknowledged commit and selector generation.
Capture allocator and selector barriers through existing observers. This can
start with a small deterministic fixture and grow to mixed named corpora and
restart cuts without changing the product interface.

Join records by source commit, binary digest, fixture digest, scenario and
operation ID. Bind a checkpoint to its image identity and selector epoch,
since the checkpoint number has meaning within its image. Keep the fixture
oracle's expected acknowledgement separate from the observed result. The
existing interruption runner already checks acknowledged generations and
state digests. Its `probe_binding` records the checkout tree and probe
executable length and digest. The Windows partition merge requires the
same binding and the same complete event trace. Reuse those records as the
first adapter and add the Windows client and independent recovery
measurements to the same report. Record build provenance separately from
the checkout tree.

Include protected backing bytes, actual provider allocation, peak and pinned
space, boundary-specific reads and writes, flushes, wall time and client
latency. Keep externally visible success, selection, and reclamation as
separate observations. A model result can explain a failure and qualify its
test. Mounted behavior and physical durability each require observations at
that boundary.
[Benchmark protocol](../BENCHMARK_PROTOCOL.md) ·
[Portable CPU qualification](../../tools/ci/check_portable_cpu.py) ·
[Interruption evidence runner](../../tools/ci/probe_store_interruptions.py) ·
[External Win32 client probe](../../tests/winfsp_write_probe.cpp)

The December 6 witness work makes the population portion of the Win32
adapter reusable on both plain and natively compressed NTFS. It keeps the
same native client functions, freezes their operation plan and previous
independent digest, and records native compression/EOF/allocation per
final file. The portable comparator can join the native pair to the
exact mounted population prefix while keeping the later interruption
and retirement cycles separate. The exact `4089a31` hosted pair
passed both modes and produced the same 4,109 operations and frozen
digest. Its seeded per-file storage sums tie; the real-host
comparative and durability campaigns remain open.
[Common population receipt](../evidence/cloud-ntfs-population-witness-2026-12-06.json) ·
[Native hosted pair](../evidence/hosted-ntfs-population-witness-2026-12-06.json)

Use the shared named-file population and readback adapter on the
same pinned revision cohorts used by the CPU protected-image
studies. The four exact local fixture rebuilds bind source paths,
logical bytes and digests; the NTFS verifier joins per-file native
compression accounting only after independent full readback.
Keep copy-only correctness separate from the seeded mutation trace
and from equivalent-protection or physical-occupancy comparisons.
[Named NTFS witness](../evidence/cloud-named-ntfs-reference-2026-12-06.json)

Keep codec capability separate from format activation in the historical
adapter. The 96-case raw/Zstandard/LZ4 replay now verifies the same
selected filesystem and an external cross-extent payload across
pre-feature/current writers, retained readers and incremental packing.
All 64 codec-dependent images refuse in the raw-only build with no
writes or fences; the previous raw case matrix is unchanged. The exact
native Windows build matches all 96 Linux case records.
[Historical codec compatibility](../evidence/cloud-historical-codec-compatibility-2026-12-06.json) ·
[Native hosted compatibility](../evidence/hosted-historical-codec-compatibility-2026-12-06.json)

### 2. Scope the reopen proof before designing a faster attach

The installed path checks the selector, namespace and backing across startup
fences. A known provider content revision already allows selected reuse.
Compare the full reference against a shadow receipt keyed by backing lease,
provider revision, selector, checkpoint, allocation map and verified scope.
Publish the receipt in the test report while full verification still decides
admission. Attribute packed map validation, namespace admission, protected
stripe verification, stored mirror recheck and fences separately. Confirm
which stage does redundant work before changing a verification boundary.

Start with bounded improvements inside existing checks, such as combining
adjacent checked stripe reads. A healthy candidate should reduce backing calls
with individually checked units, equivalent fault outcomes and the same
acknowledgement ordering. A later receipt can replace work only if it binds the
same bytes through the required fences. Unknown provider continuity keeps the
full check. For scalable attach, model a later change-closure proof over the
append and allocator logs and compare its decisions with full CPU verification.
Require exact agreement under peer loss, stale state, interrupted writes and
old readers. This is the highest-leverage release risk to measure at scale.
[Reopen implementation](../../src/volume_head.cpp) ·
[Protected stripe reader](../../src/protected_stripe_image.cpp) ·
[Incremental design](TARGET.md#3-make-reopen-and-reclamation-scale-incrementally)

The first bounded check paired adjacent stripe reads during the independent
parity audit. Sealed reopen calls fell from 661 to 563 for PostgreSQL and from
642 to 548 for SQLite, with identical byte counts, fence counts and durable
readback. This isolates backing-call overhead within the existing proof.
[Reopen pilot evidence](../evidence/cloud-paired-stripe-audit-2026-12-03.json)

The subsequent integrated dense ownership shadow binds earlier audited and
current writer snapshots to the same physical image owner and exact current
paged root. It separately reads both selector copies and samples the settled
allocator revision and provider ceiling. A known provider revision has to
remain unchanged across the observation; zero continues to mean unknown.
With both failure units and identical selector/provider costs, the 256-file
control reduces total read bytes by 51.7% for inline and 25.9% for packed
inodes across create, overwrite, move and unlink. The 48-file cases save
less, and packed overwrites still cost more than a full inventory. This is
an in-process diagnostic, not durable admission authority. Use measured
changed-record work, full-audit cost and retained-owner continuity before
building an actual faster attach decision. [Integrated ownership evidence](../evidence/cloud-dense-selected-ownership-shadow-2026-12-05.json)

New seals now pair target reads during verification before root publication.
Each unit retains its own digest, tail and byte-for-byte source checks.
The paired verification kept the original buffers and used a fixed array
of eight digests to reuse the descriptor storage for source reads. At
4 KiB, the full PostgreSQL volume replay used 49 fewer backing reads during
settlement and the SQLite replay used 47 fewer. Both had identical backing
byte counts, barriers and independent readback. Measure the same phases on
the declared provider when qualifying installed performance.
[Sealing verification evidence](../evidence/cloud-paired-seal-verification-2026-12-04.json)

The indexed ownership comparison now bounds requested backing bytes across
both already opened views. That allowance covers tree pages, decoded-record
reads and the follow-up name, inode and extent lookups. Keep the tree-step
and changed-record limits as separate controls. Match the complete result
at the observed allowance and require deferral one byte below it. Include
the initial selector, open and root reads separately when pricing the full
startup decision. The published writable path still uses the complete audit.
[Ownership budget controls](../evidence/cloud-indexed-ownership-read-budget-2026-12-04.json)

The whole-listing CPU path illustrates why a structurally simpler tree
cursor is not necessarily cheaper on this provider. Both tested direct
cursor variants returned exact entries but increased packed shuffled
read bytes; do not replace keyset pagination. The narrower existing
single inode-page reuse across internal pages removes the intermediate
result vector while retaining the same checked snapshot, name traversal
and public page checks. Six matched 1,354-entry matrices give ordered
packed reductions of 12 reads and 8,847 bytes per geometry and no
change to other provider counts. No new cache or format authority.
[Whole-listing page reuse](../evidence/cloud-indexed-listing-reuse-2026-12-06.json)

The normal WinFsp callback has a different bounded lifetime from the
whole-list API. Preserve its dynamic output budget and original
exclusive name pages, but let a single session visitor own the existing
checked paged-store scratch. The first page transfers scratch only on
continuation; subsequent pages reopen and check the current selection.
Do not expose an indefinitely retained cache object or share it with
unrelated foreground reads. The six maximum-32 profiles save 6,252,870
backing bytes and 2,397 calls in total; page-size 1 and 17 controls
also improve. The earlier public-scratch pilot produced the same
counter rows, but the visitor better expresses the lifetime.
[Callback query scope](../evidence/cloud-directory-query-scope-2026-12-06.json)
The exact hosted `a944d03` native lane passed 294 tests. The
385-entry complete wide query read 359,899 rather than 689,995 provider
bytes (47.84% lower); narrow traversal, short output and the smaller
39-entry query were unchanged. No writes were observed. This is a native
callback counter, not installed filesystem latency.
[Hosted reconciled receipt](../evidence/hosted-cpu-directory-ntfs-packages-2026-12-06.json)

### 3. Group by similarity and expected time together

Test whether extents that are likely to remain live together make better
compression groups than equally similar extents with different retirement
histories. Candidate discovery can learn from observed writes, deletes and age
at checked checkpoints. Compare byte affinity alone with affinity plus
co-retirement prediction. Keep filename or version alignment as a laboratory
control. Price a directly decodable anchor or a materialized base, the member
entry costs and whether the anchor would still be reachable after its original
owner disappears. Start with the existing format and a shadow choice among
existing encoders.

The earlier extent context arm gained while older owners held the same bytes
and tied independent packing once retirement priced the remaining dependency.
Existing materialized grouping saved 64 KiB after deletion in each tested 4 KiB
revision corpus. These results define the control. Hold out entire source
families and operation traces from tuning. Judge each choice at the initial
checkpoint, after edits and deletes, after pins drain and on a fresh CPU open.
Keep standalone records, current materialized groups and paid dependency
models in the comparison. Mix deliberately unrelated and already compressed
files into every candidate profile.
[Context retirement evidence](../evidence/cloud-context-retirement-review-2026-12-03.json) ·
[Primary comparison research](CPU_FILESYSTEM_RESEARCH_2026-12-02.md#compression-and-layout)

The December 6 copy-only cross-reference uses the exact same named
revision sets verified by the hosted NTFS runner. At 4 KiB, the best
admitted dense sizes are 960/896/1,024/1,024 KiB for CMake, Go,
PostgreSQL and SQLite; fixed control components consume 64.1–71.4%
of those files. At 64 KiB, three of the four complete-size grouping
controls tie, even when encoded payload falls. There is no cold
selection at that unit. This narrows the near-term architecture:
co-design compact allocator/control placement and the retained
history trigger before investing in a new encoding for small trees.
Measure an empty-to-populated fixed-control intercept, require exact
reopen and both failure units, and retain group and ordinary
compaction as distinct actions. No smaller allocation geometry may
be selected by an assumed physical failure unit.
[Copy-only density reference](../evidence/cloud-named-copy-density-2026-12-06.json)
The funded early/late journal timing comparison now has 192 exact
reopens including the repeated profiles. Every triple has the same
complete settled footprint. Late timing lowers the measured stage
peak in 28 of 32 cases without increasing it elsewhere, and lowers
total provider writes in 28 cases. The remaining four add no more
than 576 bytes. This confirms the benefit is temporary headroom and
traffic, not a permanently absent funded journal.
A separate first-group paired control-band hypothesis could reduce
two outer slots without changing data allocation granularity; retain
an independent failure geometry and explicit format rollout decision.
[Advice timing](../evidence/cloud-named-copy-advice-2026-12-06.json) ·
[Small dense control placement](SMALL_DENSE_CONTROL_PLACEMENT_2026-12-06.md)
The first isolated compact group candidate has now been executed.
Every 4 KiB copy arm saves two 64 KiB allocator slots, with identical
non-allocator accounting; every 64 KiB trace and interchange image
matches. Both codec profiles pass the full first-group fragmentation,
peer, creation and relocation cuts plus established publication.
Preserve its exact scratch version and older-reader refusal without
rolling a new format into production.
[Shadow receipt](../evidence/cloud-small-dense-first-group-2026-12-06.json)
The follow-up initial-base-anchor design removes the prototype's extra
read/write traffic: 1,763 compact stage/handle-I/O rows exactly match
the current format across the 72 copy and lineage profiles, with the
same 128 KiB savings. Combine with independent compact-selector
geometry only after new matched proof, not by adding theoretical
slot savings.
[Refined anchor receipt](../evidence/cloud-small-dense-base-anchor-2026-12-06.json)
The joint allocator/selector/roots experiment demonstrates the
combined 192 KiB saving for selector-only placement across 72
compact final states, and a new root-policy tradeoff for smaller
mirrored images. Do not add theoretical slot savings or promote
the speculative format. The next exact steps are larger
multi-group native histories and the explicit geometry/capacity
and physical-provider decision.
[Combined geometry receipt](../evidence/cloud-small-dense-combined-2026-12-06.json)

The paired RAM trace now prices a base held by two different checkpoints.
The first rewrite detaches one member. The second retires the last live
reference. Both retained checkpoints still share the same physical base, and
the inactive range releases only after their final close. Measure immediate
and deferred replacement under the same read lifetimes and foreground
pressure. Compare peak backing use and time to reusable bytes while preserving
the same acknowledged operations and durable selector proof.
[Shared-base footprint and I/O](../evidence/cloud-shared-base-reader-reclaim-2026-12-03.json)

The modeled capacity controls show why compaction needs two budgets. An
early copy can give the active image room for the next append while
retaining the old image consumes the backing space that append needs.
Replay each schedule from the same acknowledged checkpoint and record the
first refused operation and its exact recovery. The scheduler can use these
outcomes to test a forecast of required headroom. The provider's admission
and checked publication still determine whether an operation can proceed.
[Timing under image and backing pressure](../evidence/cloud-dense-reclaim-capacity-2026-12-03.json)

The first solid control takes 198,388 bytes for PostgreSQL and 183,876 bytes
for SQLite after the same edit and earlier-file retirement. It decodes the
entire archive and checks each member. In the corresponding sealed writable
images, the head, advice area, outer allocator and inner image controls
account for about 60% and 64% of the complete packed files. Encoded extent
objects occupy 258,963 and 240,380 bytes. That puts control placement ahead
of a new payload encoding for these small-image cases. A compact paired
selector saved one 64 KiB allocation slot in each modeled 4 KiB mirrored
and sealed replay. Both builds passed the same 534 established-volume
interruption cases. The modeled 64 KiB results tied. A follow-up shadow
persisted the exact selector width in the dense anchors and repeated the
replay. It also checked initial creation, relocation, provider changes and
interchange with the current reader. The shadow identified a difference
between damaged selector bytes and a provider read error. The independent
reader now verifies the surviving selector and its bound image after a
single read failure. Writable startup still requires successful reads of
both slots. Before enabling a writable candidate, qualify physical failure
containment and drive the same placement through the installed read path.
Broader corpus sizes still need the same attribution before selecting an
encoding investment.
[Matched solid archive reference](../BENCHMARK_PROTOCOL.md#solid-archive-density-reference) ·
[Selected footprint](../BENCHMARK_PROTOCOL.md#attribute-the-settled-packed-file-footprint) ·
[Compact paired selector](../BENCHMARK_PROTOCOL.md#measure-compact-paired-selector-placement) ·
[Persisted selector geometry](../BENCHMARK_PROTOCOL.md#replay-persisted-compact-selector-geometry)

Two frozen sizes of Go revisions now isolate deferred sealing from
grouping. At 4 KiB, the control byte count stayed at 656 KiB as logical
input grew from 376,424 to 1,763,237 bytes. Early grouping saved 64 and
320 KiB. After the earlier files and the retained reader retired,
independently encoded and grouped representations tied on complete size
both with and without sealing. In the expanded 4 KiB sealed image,
grouping retained fourteen bases and increased verified reopen traffic.
Keeping the earlier files in the selected namespace preserved 192 KiB
of sealed grouping savings and lowered verified reopen traffic. The
same fixed layout therefore sees different grouping returns as file
lifetimes change.
[Go source size and retirement comparison](../BENCHMARK_PROTOCOL.md#go-source-size-and-retirement-comparison)

The repeated Go replay separates the cost of the first seal from the
cost of later offers. The same size lead survives with zero or one edit
per reopen. Eight edits per reopen return both failure units to mirror
storage within three cycles. Additional offers preserved the same I/O
and publication counts as sealing once. Price the expected read lifetime
and complete write work alongside the layout bound before deciding when
to seal automatically.
[One-time and recurring seal controls](../BENCHMARK_PROTOCOL.md#compare-a-single-seal-with-recurring-offers)

The seal preflight now reports the write charge and remaining foreground
credit in the same observation as the layout bound. The expanded 4 KiB
Go plan priced 2.07 MB of writes and its complete settlement wrote 4.59 MB.
After the image reverted to mirrors, the new funding quote explained why
later seal offers did no work. Treat the current charge as a policy debit
when testing the benefit of a lifetime-aware schedule.
[Seal funding and provider traffic](../BENCHMARK_PROTOCOL.md#compare-seal-funding-with-counted-writes)

Action-level accounting assigns 1.05 MB of the expanded 4 KiB seal to
tail packing after selection, and 3.41 MB to preparing the image.
Preparation alone exceeded the 2.07 MB planned charge. A candidate that
reduces the final number of dense slots can still add traffic in either
phase. Include both costs in any layout comparison before changing the
funding rule.
[Seal write attribution](../BENCHMARK_PROTOCOL.md#attribute-seal-writes-by-action)

The dense preflight now prices the existing private memory offer as well
as file staging. Each quote carries its required private lease capacity,
backing footprint and foreground credit separately. The policy debit still
describes planned writes. Tail packing and backing metadata updates belong
in the measured lifetime cost. Compare each quote with execution under
the same available workspace and exact acknowledged checkpoint.
[Workspace replay](../BENCHMARK_PROTOCOL.md#compare-file-and-memory-seal-workspaces)

Reclamation can collect the adjacent selector slots together because
destructive range work requires both complete proofs. A normal recovery
still benefits from independently readable slots. The matched Go tail
controls measured four and six fewer provider reads at 4 KiB and 64 KiB.
An extended allocator anchor can combine its known header and extension
within each peer after open. These changes reduce request overhead inside
the current durability model.
[Retirement metadata request counts](../BENCHMARK_PROTOCOL.md#measure-batched-retirement-readback)

Together, the compact selector and unmapped advice range cut 192 KiB
from the small 4 KiB trials. In the revision replays, journal creation
cost the same two dense slots that sealing saved at 4 KiB. Leaving advice
unmapped tied the sealed files on total size, preserved the observed groups
and reduced reopen reads. The 64 KiB runs kept the 128 KiB saving because
sealing offered no gain. Price journal creation as part of the complete
layout before extending automatic sealing. Track future catalog and
scrub work alongside the one-lifetime size and traffic results.
The read-only estimate now supplies both staging and fully packed
bounds, including the missing journal units. Its projected size with
new advice showed no guaranteed saving in either 4 KiB revision cohort.
[Combined control comparison](../BENCHMARK_PROTOCOL.md#price-selector-and-advice-together) ·
[Seal footprint estimate](../BENCHMARK_PROTOCOL.md#compare-estimated-and-observed-seal-footprint)

### 4. Price cold sealing across an entire lifetime

F2FS separates idle cleaning from victim selection and considers age and
live occupancy together. FAST '26 DOGI and the accepted FAST '27 MINOS
paper use future invalidation as an offline reference for online placement
decisions. Apply that evaluation pattern to FlitzFS by replaying an early
seal, a delayed seal and the mirror from the same checkpoint. Use future
edits only to label the offline best opportunity. Compare bounded online
signals such as recent changed extents and reopens with the existing
funding-only decision. Measure time spent smaller, extra backing writes
and refusal under capacity pressure. The data remains CPU-readable in
every arm, so the decision can stay in scheduling while measurements
establish whether a format change is warranted.
[F2FS documentation](https://docs.kernel.org/filesystems/f2fs.html) ·
[DOGI](https://www.usenix.org/conference/fast26/presentation/kim-jeeyun) ·
[MINOS](https://www.usenix.org/conference/fast27/presentation/guo)

The matched Go traces now hold edits and final contents constant while
moving the burst between reopens. Delaying the seal past the first burst
saved 704 KiB at 4 KiB and 1 MiB at 64 KiB versus the early seal. When
edits kept arriving, some delayed seals retained 896 KiB to 1 MiB more
than the mirror while writing fewer backing bytes. The next policy replay
needs both ends of that tradeoff. Use several observation windows to
measure whether a quiet interval predicts stable allocation and report
the extra bytes and fences when it predicts incorrectly. Include ordinary
reclamation in every arm so different retirement times remain visible.
[Matched edit order replay](../BENCHMARK_PROTOCOL.md#replay-the-same-edits-with-different-seal-timing)

The PostgreSQL and SQLite traces price every offer through the fourth
reopen. At 4 KiB, a one-quiet-reopen rule saved more summed space with
fewer backing writes than the immediate offer, and matched the minimum
summed size in six of twelve cases. The packed-bound rule picked the same
timing as the immediate offer on these cases. The bound prices geometry
at one checkpoint. Add observations of repeated changes to the same
extents and measure the cost of retaining cold extents alongside active
updates before using the bound to predict lifetime benefit.
[Quiet-window replay](../BENCHMARK_PROTOCOL.md#compare-quiet-window-rules-with-every-seal-opportunity)

The next replays keep the committed input fixed and change the files it
touches. The best tested seal moved one reopen later in two Go traces
and one reopen earlier in two SQLite traces when edits spread to other
files. In another trace, the summed footprint fell
while the final extent grew. A policy candidate can observe changed
extents, current append headroom and obsolete bytes in a bounded window.
Test whether those signals predict both sustained savings and end-of-trace
capacity before choosing a cutoff. The evaluation should include a long
tail after the last edit and a control that continues rewriting.
[Edit locality comparison](../BENCHMARK_PROTOCOL.md#hold-edit-bytes-constant-while-changing-file-locality)

The eight-reopen CMake comparison separates size accumulated over time
from size at the next capacity decision. The 4 KiB seal after reopen 4
saved one 64 KiB allocation unit at the end of an early edit burst and
gave it back after a later burst with identical final contents. With
ongoing edits, the sampled sizes could fall even as the final extent
grew. Reader holds further delay the space benefit. The quiet controls
required six to seven equal time units of drained savings to repay
one unit of reader hold, before counting owner writes and range reads.
Keep funding as the admission gate. Evaluate any new timing policy in
shadow by reporting bytes saved over time, final capacity, retained
reader cost, owner write and fence cost, and a separate small-range
read cost. Include observations where a funded offer later expands and
where geometry provides no candidate.
[CMake retention and timing controls](../BENCHMARK_PROTOCOL.md#check-quiet-sealing-against-a-later-burst-and-a-retained-reader)

Make the protected candidate cross the actual size boundary before estimating
its lifetime. At 64 KiB the current descriptor layout needs a folded workspace
of at least 832 KiB to beat an equivalent mirror. Packing existing stripe
descriptors lowers the geometric floor to 768 KiB. A joint image can spread
its fixed protection and selector costs across several independent source
trees. It also ties their retirement together for as long as the selected or
pinned image depends on them. Compare a joint image with separate volumes and
with the mirror of the same joint image. Keep the dependency lifetime and
the maximum bytes and ranges read for repair in the comparison. Reprice after
retirement and batch only live cold data with a similar expected lifetime.
[Matched cohort replay](../BENCHMARK_PROTOCOL.md#find-the-smallest-cohort-that-repays-seal-protection)

ACOS batches multiple objects into large replicated containers, seals a
closed set with parity, and recomputes parity when compaction rewrites the
surviving contents. LESS measures both bytes and disjoint reads during
repair. Apply those accounting dimensions to independently retirable
FlitzFS regions on the same backing file. The papers study different fault
domains. Derive each FlitzFS recovery claim from its own failure units and
publication fences.
[ACOS, FAST 2026](https://www.usenix.org/system/files/fast26-baron-updated.pdf) ·
[LESS, FAST 2026](https://www.usenix.org/system/files/fast26-cheng.pdf)

Test warm files and stable cohorts with the same protected encoding candidates.
Replay early and deferred sealing through reopen, one edit, eight edits,
retirement and a subsequent restart. The two tested 4 KiB revision corpora
saved 128 KiB from deferring the seal, at an additional 2.5–2.8 MB of sealing
writes. One resumed write retained the space advantage in both. Eight edits
and ordinary compaction brought the settled sizes back to a tie. Sealed reopen
also read roughly 1.1 MB more. This makes lifetime and reopen frequency useful
inputs to the decision.

A four-cycle shadow comparison adds the growth of a sealed writable tail
to the one-time seal cost. A size-gated offer reduced the selected size
after one-edit cycles at the expense of additional writes. Mixed cohorts
showed a separate reason to retain advice. Scrub resumed from its durable
cursor and reduced repeated reads. With extra workload credit, the catalog
reused features. Before cached miss proofs, seven funded quiet windows
ended with group work pending. The controller now processes several
proven misses in the same opportunity while retaining one possible
provider lookup. All matched windows reached idle with the same
completed storage traffic and grouping results.

Separate the durable advisory allocation decision from the protected-image
decision. The integrated opt-in policy retains an unmapped logical range
and saves 128 KiB until a fresh idle offer can pay the 262,144-byte
input charge. An unmapped restart does not establish a history of zero
spending, so reset its funding floor to current committed input; a mapped
or partially mapped range retains the existing recovery rules. This
conservatism may delay useful advice for frequently reopened small
volumes. Compare equal input across short-lived and continuously open
owners, including time to useful advice, allocation-slot savings and
additional foreground or maintenance service. Do not move the eager
default without that evidence.
[Integrated deferred policy](../evidence/cloud-deferred-dense-advice-policy-2026-12-05.json)

The integrated 48-arm replay isolates owner cadence with identical 128 KiB
arrival windows in four named corpora and two geometries. Reopen after
every window retains the 128 KiB reduction at all 54 matched samples and
reduces provider traffic; reopen every two windows or remain continuous
and the second window funds the journal, after which matched EOFs tie.
Both delayed paid arms have extra lifetime provider writes and fences.
The small input histories did not fund any durable group/scrub progress.
The high-credit follow-up separates the two purposes of advice after a
busy owner retires. One-window deferred owners lose 12 real reopened
scrub cursor restores and read more despite smaller EOF. Two-window
owners pay from fresh input: they restore the same four scrub cursors
as eager without granting bulk input for group persistence. They
save aggregate reads/writes/fences and reduce three of four final sizes.
The current group and verification funding authorities are therefore
not interchangeable, and a single materialization rule is not an
unconditional lifetime winner.

A possible next mechanism is a purpose-funded initial advisory state.
The initial direct-creation experiment shows why the allocator is
the correct authority: removing zero writes but separating each
complete record's flush doubles the mapping work and adds two fences.
Batch both complete records only in a demonstrably unmapped reserved
dense area, because the allocator fences their payloads before
publishing either mapping. The settled result writes 128 KiB less and
uses one fewer fence than zero-prepared creation. Exact cut and
independent split-directory visibility controls retain validated
degraded or complete new records, including reused physical slots
with valid stale history. The current input charge is unchanged.

With that restricted initialization primitive, the third explicit
policy seeds an initial verified scrub cursor rather than an empty
journal. It uses fresh work on the same image and writer generation;
the verified-only route settles current input and grants no old group
credit. If fresh input can already pay creation, the same receipt
seeds the cursor without forfeiting remaining input. The matched
portable fault matrix confirms both routes, one complete sequence-one
pair, conservative interrupted reopen, exact user bytes and resumed
scrub work. Retain these separate funding accounts. The 36-arm high-credit
comparison confirms the short-owner trade: the purpose mode restores
all 12 durable scrub cursors and saves 56.0 MB of reads against
input-only at one extra 128 KiB area per case. It also reduces total
reads/writes/fences and final size against eager in aggregate. In
two-window owners, it initializes earlier and writes less, but
verifies more record bytes and reads more than input-only. All
continuous and 48 low-credit deferred arms match by normalized
receipt. These are matched CPU-provider effects, not a default
selection or industry-wide performance claim.

The next architectural distinction is catalog persistence versus
in-memory group discovery. All three policies select the same
group counts despite different persisted feature restores. The
matched group-turn trace shows 25,190 lookup-only observed event
turns reading 48.1 MB without a newly accepted catalog nomination.
For later short owners, exactly the same sampled extent count and
read bytes are observed with and without catalog lookup. Restore
turns themselves perform no provider I/O, but this partition
excludes owner attach. A positive returned posting may already
be known or fail to add a usable nomination; zero new nominations
is not evidence of universal irrelevance.

The checked receipt trace now distinguishes 2,540 actual returned
representatives from 22,650 provider queries returning none.
There are no collided alternate rows in this matrix; the primary
API cannot distinguish absence from a filtered primary collision.
A 512-entry exact shadow matches only 2,136 queries (4.05 MB of
lookup-turn reads), with smaller caches matching substantially
less. The positive modular fixture returns 21 representatives
and one useful nomination leading to a real group; a stale
nomination publishes no group. No actual query is bypassed.
Prefer testing checked absence proofs over caching entire results.
Keep live candidate and data publication independently verified.
[Receipt evidence](../evidence/cloud-catalog-receipt-shadow-2026-12-05.json)

The exact sorted object-ID primitive has now been implemented on
an immutable catalog snapshot, independent of controller policy.
A bounded 256-ID step enumerates only checked metadata, with
8 retained bytes per ID and no proof until the complete expected
count is strictly ordered. A smaller grant or failed scan
discards all partial state. Primary exact-ID and alternate
suffix tests share the existing checked range geometry; positives
still fetch and validate their posting payload.

The 12-arm isolated catalog matrix spans 641 to 20,481 live
objects, current and legacy page widths, and both provider units.
Including construction, the first query pass reads 59.6–66.6%
less than the checked four-leaf control while preserving every
positive and proving every empty query in this controlled key
set. The largest census retains 163,848 bytes; maximum observed
step traffic is 67,584 bytes. Independent generation, refusal,
partial state and positive payload tests pass.
[Exact census evidence](../evidence/cloud-catalog-key-census-2026-12-05.json)

The explicit admitted controller policy is now implemented
without changing the default. A census can own only the entire
selected ID array within the remaining existing CPU grant;
the exact ordinary member and representative grants, packing
grant and admitted preparation variants must still fit. Build
one bounded step on a fresh ordinary query opportunity only
after checked-page absence fails. Underfunded or invalid resource grants and
retired owners discard the allocation; positive posting reads
and live candidate checks are never bypassed.

The 36 named high-credit arms and 144 quiet windows now match
the previous receipt replay in all independent data, group/scrub
and nonquery categories. All 22,650 formerly empty actual queries
become exact cached absence; the 2,540 checked positive posting
returns remain. Thirty single-step censuses cost 335,872 bytes
to construct, peak at 776 retained bytes, and cut the observed
lookup lane from 48,080,416 to 1,875,488 read bytes. Net total
group-lane savings are 45,869,056 read bytes and 10,035 turns;
60 windows improve, 84 tie. No writes, fences or EOF change.
Positive, stale, pressure/rebuild, tight-grant and explicit-cap
controls preserve byte-exact live publication.
[Admitted census evidence](../evidence/cloud-catalog-controller-census-2026-12-05.json)

The held-out CMake/Go source histories use the same controller
binary with independently seeded noise and frozen publisher
revision files. Another 36 matched pairs remove all 19,307 empty
actual queries, retain all 2,274 positive returns and save
39,407,616 read bytes after 258,048 construction bytes.
Twenty-one completed single-step censuses peak at 864 retained
bytes; 40 windows improve and 104 tie. The 64 KiB held-out histories
have no actual catalog work and incur no census. Combined with
the original matrix, 72 pairs save 85,276,672 read bytes without
changing data, grouping or size.

The fixed public CMake and Go late-nomination samples tell the
other half of the story. A controlled primary or secondary shift
preserves one profitable 122,880-byte group from a live persisted
key, while a stale nomination never publishes. All 12 paired
cases return the same checked representatives and final bytes,
yet eager census construction adds 2,048 read bytes per pair.
An expanded modular fixture interrupts an incomplete census,
rejects partial proof, releases its grant and rebuilds in two
new steps before preserving the profitable live group.
[Held-out and interruption evidence](../evidence/cloud-catalog-census-heldout-2026-12-05.json)

Do not promote eager census universally. The new separate
opt-in demand threshold requires a bounded number of actual
empty results per construction step, on the exact selected
binding; zero retains the earlier eager control. Positive
postings, cached-only proofs and alternate collision rows
cannot fund it. Releasing retained census state or replacing its
binding clears demand. The existing memory/foreground/duty
checks still apply, and the next actual eligible fresh
opportunity alone can start a bounded construction step.

The frozen 2/8/16 training matrix now contains 108 complete
treatments. All preserve exact checked positive and nonquery
work, data and selected sizes, and the sparse positive controls
remain neutral. The net read savings are 45,920,256 / 45,635,584 /
45,099,008 bytes. Construction warming makes threshold 2 slightly
better than eager (51,200 bytes net), not merely more conservative.
The frozen 229,345-byte tolerance selects 2; neither larger
eligible threshold falls within it. Commit this selection
before running the CMake/Go threshold holdout, without retuning.
[Training selection](../evidence/cloud-catalog-census-demand-training-2026-12-05.json)
[Demand policy evidence](../evidence/cloud-catalog-census-demand-policy-2026-12-05.json)

The selected threshold 2 also passes the independently committed
CMake/Go holdout, without retuning: 39,458,816 read bytes saved
after 192,512 construction bytes, 51,200 better than eager.
All 36 pairs preserve the same checked positives, group/scrub
results and selected content, with no window read regression.
Combined selected training/holdout savings are 85,379,072 bytes;
the sparse public late-nomination controls remain neutral.
[Selected held-out result](../evidence/cloud-catalog-census-demand-heldout-2026-12-05.json)

The frozen prefix parser shadow now compares the current levels 3/13
with 21 variants under the same actual 2 MiB allocator and existing
frame contract. Four revision corpora produce 30 pairs, including
four exact duplicates excluded from size modeling; 510 candidate
frames decode exactly and 120 attempts refuse the memory grant.
The ordinary encoder's selected prefix bytes and digests are
identical after making its single-thread/content-size settings explicit.
Against strong independent compression, the existing group member
portfolio lowers aligned modeled 4 KiB allocation from 720,896 to
417,792 bytes and 64 KiB allocation from 1,966,080 to 1,703,936.
The larger parser oracle saves only 277 further aligned frame bytes
and zero additional protected allocation. It saves 8,192 modeled
4 KiB bytes in one unrelated SQLite group, but no 64 KiB bytes.
Do not add those trials to the product. This small pairwise model is
not a complete native filesystem image or runtime benchmark.
[Bounded prefix portfolio evidence](../evidence/cloud-prefix-portfolio-2026-12-05.json)

The indexed-memory successor factory now accepts and forwards the
same explicit CPU policy as creation. Otherwise the opt-in policy
would be lost at precisely the owner boundary where the catalog is
valuable. Its separate SDK callback regression creates a funded
catalog, confirms retirement, reopens with default or threshold 2,
and independently verifies all selected bytes after settlement.
The matching portable compact-layout preflight preserved all 64
positive query returns, one nomination and 122,880 bytes lower-bound
group saving while reducing actual empty queries from 29 to 2.
The 172 census proofs are not interchangeable with the 27 avoided
actual empty queries because the census also replaces cache-only proofs.
The first exact hosted Windows callback fixture failed its seed
catalog observation (run 47523416246, job 145684523956). The
initial fixture waited for all storage maintenance, which can
retire the catalog it intends to reopen. The correction measures
the funded group checkpoint directly, adds one fixed funding file
and prints the actual checkpoint and failure unit. The corrected
portable model reproduces the exact previous query/group result;
the corrected exact hosted SDK callback run also passes 699 checks
and reproduces every listed portable query/group result, with actual
4 KiB backing, verified readback and equal final handle count.
Next exercise memory refusal while an outer storage operation takes
precedence.
[Failed hosted and corrected model receipt](../evidence/cloud-memory-census-checkpoint-correction-2026-12-05.json)
[Successor policy and preflight](../evidence/cloud-memory-catalog-callback-policy-2026-12-05.json)
The separate binary/numerical experiment now exercises actual
complete compact-layout mirrored images, not a hypothetical pair
model. Four 1 MiB related cohorts (calibrated, sparse, quantized,
mixed) and their unrelated controls run at 4 and 64 KiB.
Fixed group-then-cold is best or tied against the alternatives
and saves 5,496,832 of 7,503,872 protected bytes (73.25%) at 4 KiB,
and 5,505,024 of 9,437,184 (58.33%) at 64 KiB against the strongest
independent arm including existing cold byte planes. All eight
unrelated arms tie the independent size without grouped members.
These are controlled synthetic numerical families, not model-weight
or installed storage claims. All 16 sanitizer profiles reproduce
exact frames, chosen record mix and provider costs.

The quantized held-out family exposes two architectural opportunities.
All 14 fixed-base delta trials produce 4,600–6,056-byte frames, yet the
4 KiB group-then-cold image has six bases costing 661,890 mirrored
stored bytes, only 14 of 16 grouped extents, and 915,601 short-range
read bytes versus 599,320 for cold-only. At 64 KiB only ten extents
group in the group-first path. The equivalent-wrapper base-plane shadow now completes that first
comparison. It makes no production format change: the current base
marker is not accepted by the existing plane decoder. Across 24
profiles and 173 bounded trials, 93 candidates decode exactly; 28
plane charges are smaller, all on the quantized related input.
The primary group-then-cold modeled total falls from 835,584 to
565,248 at 4 KiB and 1,310,720 to 1,179,648 at 64 KiB. All 33
primary bases in the four public publisher-revision text corpora
give no plane win, as do the other numerical families. All 24
instrumented shadow receipts match exactly. Do not add a persisted
feature on this specialized evidence. Reduce the number of bases
first: shadow a bounded ephemeral ordinal lane signature across
independent numerical and negative controls, measuring additional
exact profitable pairs before considering a new nomination grant.
[Exact base sizing shadow](../evidence/cloud-base-plane-shadow-2026-12-05.json)

The fixed ordinal lane shadow now tests 1,811 unordered pairs
(including four exact duplicates excluded from recall) across 18
numerical, negative and public source profiles. Each of six aligned
16-bit lanes (strides 4 and 8) supplies four 32-sample circular-order
bands; reject degenerate, low-diversity and near-threshold bands.
Freeze two matching bands within the same lane before holdout.
Against the existing modular/shifted/positional key subset, 46
additional training and 112 held-out pairs have exact modular
delta frames and positive protected pair-size cost at both units.
No extra unprofitable or cross-intent nominations were observed;
maximum extra peer fanout is seven. Public source samples give
no new nomination. All 18 sanitizer logs match exactly; the
16 previous complete numerical image profiles remain exact.
This is not a comparison against the full existing masked-XOR/
fragment controller and overlapping pair gains cannot be added.
[Exact ordinal lane shadow](../evidence/cloud-numeric-lane-shadow-2026-12-05.json)

The implementation now uses an explicit CPU current-window
grant, not a stored feature or an unbounded all-pair search:

1. Measure ordinal keys only on already-read complete extents.
   Retain bounded observations keyed by current live object and
   revision, with no extra provider reads and no checkpoint change.
2. Fund actual observation, composite-posting and candidate scratch
   from the existing allowance without reducing selected ordinary
   scan, representative, preparation or packing grants. Refuse
   or discard ephemeral hints under a smaller grant or reset.
3. Sort bounded same-lane composite postings; form deterministic
   disjoint candidate clusters and omit those already covered by
   an ordinary bucket. Price and independently decode through the
   normal native group path. Do not let a key imply equality,
   durable authority or group publication.
4. Replay complete numerical and public source images with default
   and explicit treatment, at both units. Preserve unrelated
   selection and exact readback, record group/base count, actual
   protected allocation, range reads, maintenance traffic and
   resource/refusal behavior. Avoid a new format even if this
   advisory path wins.

The 36 matched complete-image comparisons select six smaller
grouped images and 30 ties, with no regression at either geometry
or any of the three tested group/cold orderings. In the prespecified
group-then-cold order, totals fall from 51,855,360 to 44,605,440
protected bytes (7,249,920 saved). Quantized 4 KiB drops from six
bases to two (835,584 to 270,336 bytes); 64 KiB from four to two
(1,310,720 to 655,360). The distinct stride8 and crossed holdouts
each recover both full eight-member extent families. The latter
changes one independently random lane, so it incurs larger read
cost. Relative to default, the full matrix adds 6,500,339
group-maintenance read bytes, 2,375,680 write bytes and 854,279
group-then-cold short-range read bytes; this is not a latency win.
All unrelated and public controls preserve every non-timing
selected/provider field with zero new nominations. The explicit
policy retains at most 16 measured samples in the observed
63-sample, 149,184-byte conservative grant. Tight ordinary-admitted
memory refusal releases optional hints without provider work.
[Exact controller and pressure evidence](../evidence/cloud-ordinal-controller-2026-12-05.json)

The frozen selected-image traces resolve the read-cost tradeoff:
all 576 exact provider traces cover the same 24 numerical
profiles. Cold-only and unrelated controls are unchanged.
Across six related group-then-cold profiles the ordinal policy
adds 11.78–13.69 MB to the three 256-request direct traces,
but reduces retained hot reads from 85,335,230 to 1,893,260
bytes, same-block from 71,007,844 to 12,500,812 and interleaved
from 73,327,093 to 12,861,396. Retained whole-file reads drop
from 5,114,158 to 1,516,332. This is provider I/O under
a CPU byte-exact RAM model, not installed latency. Admission
is separate: the six respective resumed writer opens cost
22,741,679 versus 8,544,486 read bytes per trace.
Snapshot batches realize same-block and hot reuse, but
alternating bases costs 106,810,884 versus 93,167,566 bytes.
Improve that exact bottleneck next by sharing bounded
request-local multi-base reuse, not by reordering API results
or introducing a persistent cache or new format. Fund any
extra cache with the unused output budget; preserve the
existing single-base fallback and independent inventory
verification. Validate against full and small requests,
mixed groups, degradation, earlier generations and unrelated
controls before adopting.
[Selected read traces](../evidence/cloud-ordinal-read-trace-2026-12-05.json)

The output-funded multi-base cache now integrates that reuse
in the actual indexed snapshot batch, not merely a shadow.
Charge total requested output against the existing 4 MiB
allowance; enable the request-local verified cache only when
the remainder funds two bases and the one-tile allowance.
Reserve bounded metadata after successful group decoding, keep
the existing single-base scratch for full requests or refusal,
and clear on checkpoint degradation. No reorder, cache across
calls, or decoder/format change. The 24 matched selected-image
profiles reproduce all previous non-batch/independent/negative
fields exactly: 18 of 576 traces reduce both range bytes and
calls, 558 tie. Related batches save 142,486,504 provider bytes
and 23,439 calls in total; ordinal interleaved batch drops
106,810,884 to 12,011,988 bytes (88.8%). With the new cache the
ordinal interleaved result is also much lower than the default
72,489,973 bytes, while retaining its complete image-size gain.
Do not combine the different logical traces into an installed
performance claim. Next test family-contiguous versus spread
ingestion across multiple ordinary sample windows before
considering bounded cross-window ordinal evidence.
[Exact output-funded cache evidence](../evidence/cloud-batch-base-reuse-2026-12-05.json)

The fixed 32-profile actual scale matrix proves where discovery
loses size. In the 128-file stride8 training family corpus,
contiguous ordinal selection holds 127 members and 33 bases at
both units. Spread order holds 124/62 at 4 KiB and 64/32 at
64 KiB; the identical file set loses 4,161,536 and 7,995,392
bytes of ordinal policy saving. The 256-file crossed holdout
has 254 members/65 bases when contiguous, but zero groups
when spread, losing 15,572,992 and 15,597,568. Across the four
related matched cases, 43,327,488 bytes of eligible protected
saving are left on the table. All independent and unrelated
controls preserve their selected results and provider work.
The explicit 512 MiB fixture cap avoids the earlier checked
legacy 64 MiB append refusal; do not conflate capacity with
discovery. No mounted default changes.
[Exact scale study](../evidence/cloud-numeric-scale-2026-12-05.json)

Develop an opt-in cross-window ordinal index only after this
measured result. Retain bound observations exclusively for
existing ordinary live representatives, not an unbounded
second catalog. Charge additional observations/postings within
unused CPU allowance after the existing current-window and
census grants. At window settlement transfer only matching
object/revision/content observations; prefer exact bases under
deterministic eviction, compute new reference signatures only
from already-read verified payloads. Combine with current
observations, require a current eligible member, and allow
additional historical standalone members only in this ordinal
proposal: the existing checked preparation revalidates
every bound object/generation and decoded payload before
publication. This is necessary when a two-member group ties at
64 KiB but a larger family saves allocation. Revalidate changed bindings before use; clear on grant shrink,
reset, completed scan and outer owner pressure; no persisted keys, new format or changed
ordinary/default route. Reconcile old full profiles and a new
independent spread holdout before any adoption.

The separately opt-in representative index now implements that
design. Current-key filtering keeps identical pilot selection and
provider fields while reducing emitted postings from 1,707,624
to 971,100. The 72 complete selected-image profiles preserve all
32 earlier current/default receipts, with 12 related size wins
and 12 unrelated ties for the additional policy. Total protected
saving versus current-only is 92,528,640 bytes (79,863,808 for
spread and 12,664,832 for contiguous). New independent 384-file
crossed_alt spread recovers 384/96 members/bases at 4 KiB and
325/96 at 64 KiB, saving 22,396,928 and 17,956,864 bytes.
Actual high-resource current grant remains 63/149,184 bytes;
representative grant is 207/490,176 bytes, with observed peak
207, separately charged after earlier work. Core pressure
clears retained prior signatures on fresh refusal/owner shed,
preserves replay and foreground, and verifies a changed prior
binding and pinned data. Exact hosted Windows run passed all
278 entries, including 855 actual SDK checks with 63 retained
historical observations, 207 grant, replay preservation, fresh
shed, 64 control files, 16 members and stable handles.

This is a space improvement, not a general speed improvement:
the 12 related arms add 659,439,366 maintenance read bytes,
160,219,136 write bytes, 163,014 calls and 741 publications.
The next comparison must reduce publication count and the
remaining 64 KiB spread gap without harming pair-only families
or final protected bytes. Study a bounded deferred settlement
phase using admitted live bindings, with eviction/refusal and
exact pair/triple controls; keep eager history as comparator.
No mounted default or persisted format is promoted.
[Exact representative controller evidence](../evidence/cloud-ordinal-history-2026-12-05.json)

The initial 144-profile all-geometry delayed-publication trial
proved a separate reference-selection issue: two fine-granularity
crossed_var spread arms (triple and mixed) grew 147,456 and
114,688 protected bytes despite identical member/base counts.
Reject that admission. Coarse geometry has four size wins,
fourteen ties and no losses in that trial. The refined explicit
policy uses the existing full commit-unit mirror-isolation
capability, not a tuned data-family threshold: every finer
checkpoint keeps eager selection. A separate raw-only trial
had 16 size ties but added 686,445 reads and 187 calls, so
raw/unavailable-codec policy also keeps eager selection.

Across the final 192 complete profiles (96 pairs), all 48
fine-geometry pairs reproduce eager selected/provider fields
exactly. The 24 related coarse comparisons select seven wins,
17 ties and 10,092,544 extra protected bytes saved; all 24
unrelated coarse controls are unchanged. Maintenance reads fall
189,723,527 bytes, calls 44,731 and attempts 543; selected
publications fall 14, while 151 additional members require
3,424,256 more write bytes across this matrix. Crossed64 spread
now holds all 256 members/64 bases, publishes 64 rather than
69 groups and saves another 4,849,664 bytes at coarse geometry.
The new independently seeded pair/triple/mixed crossed_final
validation retains no losses.

Delay only cross-window standalone candidates when the ordinary
representatives and current feature count can fit the already
admitted history grant. Existing base extensions/local groups
remain eager; settle any prior-only candidate through the checked
preparation before eviction or scan completion. No fixed unseen
cohort-size assumption or additional scratch grant. On refusal
clear optional observations, not previously admitted checked
work. The exact selected-record attribution reproduced all 24 original
crossed_var receipts across pair/triple/mixed widths, orders and geometry.
In the two rejected fine spread cases, base digests and charges are
identical. For triples, 64 second members switch from modular delta to
prefixed Zstd, adding 143,680 mirrored payload bytes; metadata falls 42
and overhead rises 3,818, yielding the exact 147,456-byte growth.
For mixed widths, the same method switch adds 108,926 mirrored bytes
across second and fourth members, offset by two bytes elsewhere;
metadata rises 140 and overhead rises 5,624, yielding 114,688.
No additional retained reference, member or selector explains the loss.

The resulting compositional representation portfolio independently prices
compatible members after binding the actual base identity and applying the
real outer encoding. A prefix and modular-delta member can combine only
within one base/generation/digest family, with an identical-length rebound
root that decodes all chosen methods. Reference families or packed slices
remain separate. Selection uses the strict complete protected allocation
bound and returns the actual selected prefix IDs.

The initial full-batch candidate with an extra fixed two-extent scratch
reservation removed both fine losses, but reduced a coarse mixed spread
representative grant from 207 to 151, missed six members, and grew that
image by 262,144 bytes relative to its frozen baseline. Reject that design.
Instead retain a sparse owned list of only changed compatible records and
the root, consuming their staged payloads during pricing. Existing
per-member prefix funding covers the staged input and its possible encoded
replacement, without a cloned complete alternate mutation batch or an
additional fixed grant. Reusing an unchanged checked prepared object is
still allowed; a consumed input is never a reuse authority.

The final scratch reconstruction preserves the full coarse grant and all
192 previously grouped mixed-spread members, shrinking that arm by
131,072 bytes. Across all 24 diagnostic profiles there are 15 wins, nine
ties, no losses and 3,588,096 fewer protected bytes. Both earlier fine
loss pairs now tie exactly at complete allocation. The direct three-member
fixture selects aligned patches, modular delta and prefixed Zstandard under
one base; 417,792 independent bytes become 286,720 protected bytes, with
exact retained and current CPU readback. Across 192 actual shipped-policy
profiles there are 14 wins, 178 byte-identical receipts and no losses;
3,325,952 fewer protected bytes, 41 more selected members and 14 more bases
and publications, 4,386,191 additional read bytes and 5,488,640 additional
write bytes. All 96 unrelated profiles remain byte-identical; fine eager-fallback pairs
and peak grant controls remain exact as defined by the frozen evaluator. All eager/delayed size
pairs remain non-regressing.

The next independent all-geometry trial used the same 96 fine arms
and 48 new dual-lane holdout arms (two modular lanes, an independent
companion and conserved lane, new seed, pair/triple/mixed widths).
All 30 fine related pairs tied in protected allocation, member/base
counts, saving 332,939,746 read bytes, 33,619,968 write bytes and
678 publications. The new coarse mixed clustered case exposed a
393,216-byte loss: three complete local families had been priced
at generation 936 with before==after 26,214,400. Eager saved one
131,072-byte protected bank pair per family; later final nominations
in delayed settlement could not bypass the content-attempt key.
The actual selected-record census verifies all nine missed members.

A price tie is conditioned on the selected layout, not permanent
content. Store the actual generation in the existing bounded attempt
entry; at final scan settlement allow one retry after that generation
changes, consuming eligibility only when checked preparation starts.
The initial extra marker-key prototype recovered all nine members
with 24 additional attempts on that holdout. The final generation
map replaces duplicate FIFO digests with stable iterators, avoiding
extra marker allocations and false generation inference if the FIFO
evicts an entry. Retain strict before/after admission. A real
two-object composite-run witness also gates prior-only posting scans;
all 60 unrelated pairs are now exact, including posting counts.
Fresh owner shed clears that witness with the lane observations.

The final 240 actual profiles (120 pairs) have no relative or
previous-arm loss. Across 30 coarse related pairs, eleven wins save
10,616,832 protected bytes with 147 additional members and ten bases;
fine related size/counts remain exact. Both geometry families together
save 534,503,606 provider read bytes, 154,189 calls, 32,333,824 write
bytes and 697 publications versus eager, with 2,961,603 additional
internal postings on related data. There are 685 checked coarse price
ties and 104 final retries, including exact dual clustered recovery
of 171 members/41 bases at 22,282,240 backing bytes. Compared with the
prior shipped policy across its 192 actual arms, three coarse wins
save another 1,835,008 bytes with 234,973,686 fewer reads and
23,617,536 fewer writes. Explicit raw linked-codec and no-codec
controls, and actual intermediate isolation controls, keep eager.
The opt-in admission qualifies only the two tested mirror widths;
no mounted default, format or installed performance decision.

The actual selected scale read study replays all 60 related
pairs and four unrelated mixed dual-lane controls, 128 selected
profiles and 1,536 exact trace receipts. It reproduces every original
selected receipt and measures whole, repeated member, cyclic family
and interleaved requests through direct, batch and retained APIs.
Separate admission (including one retained-writer fence) from range
reads; no backing writes or range fences. All unrelated trace pairs
are identical.

Fine delayed selections save 5,913,429 range-read bytes across 360
related trace pairs (93 wins, 234 ties, 33 losses), with 53,708
additional admission-read bytes. Coarse selections save 41,363,563
admission-read bytes but add 117,888,713 range-read bytes across the
other 360 pairs (68 wins, 223 ties, 69 losses). The largest regressions
are repeated partial reads of the actual first mixed family in
crossed_var and crossed_dual spread. Eager retains aligned/modular
members; delayed leaves both ordinary despite a comparable or
smaller complete image. For crossed_var retained hot, range bytes
rise 376,799 to 27,506,750; for crossed_dual batch hot, 185,481 to
16,899,646. The exact selected record census proves the cause is
representation-dependent caching rather than corrupt data or a
different request. Do not promote the policy from maintenance or
size counters alone.

The verified CPU partial-frame cache has a two-tier contract. A
single generalized slot saved hot reads but displaced the former tiled
slot, causing 12 cyclic/interleaved regressions in eight pilot profiles.
Keep the original tile and base grants, and borrow only unused base
payload capacity for non-tiled members. Charge actual vector capacity
and exact metadata, evict least-recently-used optional members before
required base admission, retain payload offsets, and keep exact healthy
checkpoint/inode/block/object bindings. Explicit LZ4/group route calls
remain on their original path; a test caught ready-result retirement
bypassed by the first generalized cache.

The complete two-tier trial eliminated the hot outliers, but five
interleaved retained rows added about 124 KB each. Preserving base
recency alone left every loss unchanged. Per-request diagnostics on the
actual dual triple image reproduced both receipts: 16 base misses and
256 base lookups on each, 80 optional member hits, with additional
8192/16384-byte metadata-page reads. Preserve normal checked descriptor
and backreference lookups on cache hits and recheck health before
using decoded bytes. This resolves all five regressions in the 12-profile
pilot without adding a format or cache budget. The product test checks
output-funded admission, base/tile precedence, dependency recency,
overwrite, truncate, held readers, independent audit and routed fallback.
Do not use cached bytes as recovery evidence or claim non-tiled GPU
readiness.

The final Release replay compares 1,536 scale traces (560 wins,
976 ties) and 576 older small traces (288 wins, 288 ties), with no
read-byte or read-call losses. It saves 2,749,806,174 and
3,368,243,280 range bytes respectively; 818,310 fewer provider calls
combined. Every selected-profile, logical and admission receipt and
all independent direct reads stay exact. The resulting paired policy
comparison still finds coarse delayed range cost 28,608,793 bytes
higher (down from 117,888,713), with the same 41,363,563 admission
bytes saved; fine range saves 5,912,491. Some coarse family/retained
hot differences remain because checked metadata placement and tiled
reuse differ. Preserve those costs, not just the overall savings,
and do not promote a mounted default.
[Partial member cache evidence](../evidence/cloud-partial-member-cache-2026-12-05.json)

The effective release-volume study below now compares actual
published/pinned record lifetimes and capacity-matched region shadows.
Do not add multiple open regions from size or lifetime correlation
alone. The fixed-budget foreground metadata study rejects global
replacement changes: broad LRU loses a whole-read row, broad
two-touch increases maintenance reads in every pilot, and partial-size
LRU loses 13 interleaved rows in the full 128-profile matrix. A
narrow causal key history (last four exact partial inode/block demands)
admits recency only on repetition, without extra cached leaves.
Both eager rank LRU and lazy second-chance passed the 26-profile
pilot; the latter loses three rows under a separate 258-request
phase-changing workload. Retain packed-rank LRU; preserve full
reads, independent direct/batch, explicit prepared routes, checkpoint
and replica health contracts. No additional read authority.

The complete Release comparison has 66 improved and 1,470 tied
scale range receipts (27,230,208 bytes and 6,648 calls saved);
576 previous small receipts stay exact. The twelve actual mixed
profiles add six improved and 30 tied phase-changing rows, saving
3,530,752 bytes and 862 calls. Admission, independent reads and
selected/maintenance receipts are unchanged. These are modeled
provider counters, not installed latency or physical device savings.

The actual adaptive transform shadow priced 478 selected ordinary/base
records, 8,604 global and 119,123 local trials including exact inverse
checks, incomplete-word tails and full mirrored rebuild charge.
Twelve numerical selections and named CMake/SQLite/Go/PostgreSQL
arms offer no gain over the strongest admitted existing cold codec.
The separate GDAL 3.13.3 binary holdout has 30 improved record
prices, but only 40,960 additional complete bytes across both fine
independent/grouped arms; coarse geometry ties. Global bit planes
and 4 KiB local selection add no complete allocation savings.
Reject a new reader capability at this scale. Existing cold sizing
alone saves 1,449,984 complete bytes across the named selections.
The matched actual staged copy now verifies all 416 data records,
including 76 dependent members, against the supported cold portfolio.
Thirteen real input-funded publications realize exactly that complete
saving; three coarse cases originally wrote private copies and paid
advisory credit despite no allocation reduction.

Retain the existing rank-sample gate. On mirrored unchanged 64 KiB
geometry with at most 64 data records and complete evaluated samples,
a weighted estimate may nominate additional exact pricing, never
reject a candidate. One unsampled record is evaluated per cooperative
turn. Only an exact optimistic full-image lower bound (rebound root
charged zero) at or above the current occupied-image publication
boundary may decline early. Any incomplete trial retains the existing
verification/copy path. This avoids the three no-gain copies: 2,908,160 private target and
393,216 advisory write bytes, 1,847,296 unsettled input bytes
preserved. Across all sixteen matched receipts, source reads
including retained verification decrease by 4,024,113 bytes.
The under-estimated grouped GDAL publication remains exact at
the price of 508,400 extra source read bytes and 14 screen turns;
the other twelve successful publications retain their complete
receipts. No change
to the persisted format, reader capability, credit ceiling or final
independent publication proof.
[Actual funded allocation screen](../evidence/cloud-cold-allocation-screen-2026-12-05.json)

The larger heterogeneous study now prices 11,103 checked data
records (846 grouped members) in 96 independently read-back selected
images. Freeze actual paired publisher cohorts, 64 explicitly
generated unrelated controls, insertion order and mirrored geometry;
the secondary near-threshold sizes were derived only from training
before viewing primary holdout results. Of 57 material cases, rank
sampling admits 46 and equal protected-byte strata admit 53 with no
lost material case previously admitted by rank. Seven recovered
boundary holdout cases total 1,744,896 complete bytes. Compared with
rank, byte sampling projects 622,592 more complete selected bytes
saved and 5,718,016 fewer private target bytes with 10,619,235 more
sampled logical bytes decoded. The fifteen rank nonmaterial
admissions are avoided, but byte sampling adds three other
nonmaterial admissions. Weighted rank changes no decisions.
Hybrid mean loses three previously admitted material cases and
conservative minimum loses more; reject both.

Actual rank staging matches all 96 selected-price receipts. Of
78 funded arms, rank publishes 57, saving 9,814,016 complete
bytes. Eighteen arms have no remaining ordinary input credit;
some grouped advisory scans legitimately consume that credit.
The feasible byte shadow recovers four material cases, projects
50 publications and 9,838,592 complete bytes (+24,576), with
13,074,432 fewer private target allocation bytes. Do not infer
actual byte-sampler results from this feasibility shadow.
The third, separately frozen confirmation uses eighteen actual
Zstandard/LZ4 release-source files (2,015,985 bytes), a new control
seed and the same four sizes/orders/geometries. It preserves all
21 material rank admissions, drops one nonmaterial and adds two
others. Forty-two of its 48 actual rank arms have input credit.
The implementation uses equal protected-byte midpoint lookup for
more than 64 data records with existing checked subtree count/stored
sums.
Keep the same nominal sample count; reuse only the last interval
charge/saving for repeated positions (no payload). Use conservative
integer per-interval floor and the existing 1/32 threshold. Small
count and exact small-coarse proof remain unchanged.

The complete matched actual Release comparison has 144 arms,
120 funded in both policies, 82 rank and 76 byte publications.
Four material and four nonmaterial images newly publish; fourteen
nonmaterial rank admissions are declined. The other 122 decisions
tie; no material rank publication is lost. Complete savings rise
from 13,000,704 to 13,221,888 bytes (+221,184). Private target
writes fall by 6,299,648 bytes, target reads by 17,329,250 and
source reads by 4,873,733; advice and selector writes fall by
786,432 and 294,912. Preserve 3,579,904 input-credit bytes.
Source read bytes increase in 95 individual arms; 25 improve and
24 tie. Thus the aggregate provider benefit does not establish
per-workload or installed latency nonregression. The dedicated
dominant-record control prices three distinct records across 14
nominal intervals, with no repeated payload or private write.
[Actual protected-byte screening](../evidence/cloud-cold-protected-byte-sampling-2026-12-05.json)

The next phase isolates repeated codec work on admitted copies.
A candidate-local sorted receipt retains at most 128 source IDs
whose cold trial was fully evaluated and returned no smaller
encoding. The screened mode stays bound to the exact immutable
source checkpoint. The copy still independently reads and decodes
the record, preserves its original encoding, and keeps the original
copy quantum/cold-work grant. Incomplete and winning trials still
take the original path. No compressed payload is retained.

All 160 matched actual arms preserve every previous selected,
provider and funding receipt. The 76 large publications reduce
actual calls from 9,571 to 8,971; thirteen small publications
reduce 499 to 498. The independent price inventories predict
exactly the 601 reused decisions. Full unpaired published-stage
CPU time is about 1% slower; the separate predeclared, alternating,
vCPU-pinned confirmation (27 published repetitions) falls from
75.653680 to 72.273978 process CPU seconds, 22 of 27 faster,
median saving 51.45 ms. Keep the deterministic work reduction,
report both timing results, and do not claim universal or installed
latency improvement. No new format or publication authority.
[Exact cold trial reuse](../evidence/cloud-cold-no-gain-reuse-2026-12-06.json)

A subsequent study tests reuse of successful sampled encodings
under an explicit bounded memory grant. Reconstruct
both ordinary selected arms of 46 named fixture/geometry profiles;
1,300 unique sample records agree with prior selected prices and
identities. The 76 earlier published arms have 470 winning frames
(26,395,124 logical bytes, 8,568,355 payload bytes, but **9,534,820
actual vector capacity bytes**). With 104-byte test slot controls,
first-fit 8-slot grants of 64/128/256 KiB would retain 279/399/455
wins, versus 316/414/469 in the earlier size-only heuristic.
The actual 128 KiB test-only cache moves the frames, retains
399 wins covering 22,179,178 logical bytes in the published
cohort, charges a maximum 130,982 bytes, and independently
re-reads/decodes each retained frame and checks its digest.
Sixteen slots consume extra control and can reduce retention
under a small fixed grant.

Do not adopt a production payload cache from this shadow alone.
First specify a revocable owner-controlled heap grant distinct
from backing storage and codec-internal allocations. Denial must
leave the ordinary path unchanged; incomplete trials under
retention must shed optional buffers before any bounded retry,
and recheck source identity, generation, decoded digest and
ordinary target verification. Measure actual stage timings and
memory-pressure refusal against the no-payload baseline before
enabling it. Preserve the small-count proof and publication/credit
boundary. The lower-memory winning-recipe alternative reproduces
470 of 470 winning frames in the 76 prior published arms, including
53 byte-plane/delta-plane frames. It replaces 2,660 exhaustive
preset attempts with 470 replays (2,190 avoided). Six Zstandard
1.5.7 profiles reproduce all 57 of their own winning frames; no
cross-version byte identity is assumed. The pinned Zstandard API
specifies full session/parameter reset and a new frame from
compress2, not byte identity across builds.

The screened rewrite retains a lazily allocated sorted table of
at most 128 source IDs and checked stored-record digests with
exact winning codec, effective level, exclusive output bound,
length and encoded digest. The table is bounded below 12 KiB;
allocation refusal leaves the ordinary path unchanged. Both
single-record and mirrored batch copies independently read/decode
the source, then replay one preset, compare exact encoded digest
and length, and independently verify decoded identity. Refusal or
disagreement uses the ordinary exhaustive trial. Release the table
at the end of copying, before index construction. No persisted
format or revision, cold work quota, coverage or publication
authority changes.

All 160 matched actual arms preserve the prior selected, funding,
provider and retained-data receipts. Full portfolio calls fall from
8,971 to 8,501 in 76 large publications and 498 to 352 in thirteen
small publications. All 616 recorded winning replays succeed; the
previous 601 no-gain reuses remain exact. Full unpaired published
stage process CPU falls from 230.669419 to 207.265488 seconds for
large arms and 20.057228 to 15.555686 for small arms. The predeclared
alternating vCPU-pinned confirmation falls from 73.561764 to
69.113622 process CPU seconds across 27 published repetitions
(6.05%, 18 faster, median saving 88.073 ms); one profile is slower
in aggregate. Report both timing results, not universal or
installed latency improvement.
Keep the no-payload design; do not add a larger payload cache
without separate resource and measured benefit justification.

The same cold portfolio previously allocated a fresh exclusive-bound
vector for every preset. The revised encoder uses only the current
winning vector and one local scratch, rotates ownership when a
strictly smaller preset succeeds, and releases the unused scratch
before final independent verification. The first swap-only control
reproduces all frames but adds 228,650 aggregate returned capacity
bytes; a smaller-buffer copy variant still adds 162,250 and copies
883,962 bytes. The final variant optionally right-sizes only a
winning vector whose capacity is at or above its original winning
exclusive bound, after scratch release. Refused right-sizing retains the exact
already completed result. Both the trial and optional final copy
retain at most two output vectors; no persistent payload cache or
change to the capped Zstandard context or cold admission.

Across 20 profiles/40 actual selected arms, all 3,921 complete
trials, 20,734 preset calls, 2,326 winner digests/recipe bounds and
full mirrored prices repeat exactly. Actual positive capacity
growths fall to 6,289 (69.7% fewer); summed returned winner
capacity falls from 25,769,325 to 25,605,664 bytes; the exceptional
right-size copies total 610,082 bytes; observed simultaneous retained
output-vector capacity peaks at 120,923 bytes. This excludes
Zstandard allocations and transient allocator overhead. Full
unpaired search CPU is essentially flat; do not assert installed
latency improvement. No persisted revision change because exact
codec portfolio, eligibility, completed receipt and output bytes
remain unchanged. The 40 matched actual funded-stage arms (38
funded, 34 published) retain all source/provider/credit/selected
receipts: 3,198 full trials, 326 winning recipe replays, 152
no-gain reuses. Alternating baseline/candidate order by width
uses 98.764518→97.256280 published process CPU seconds in
aggregate, but only 15 of 34 publications are faster and median
is 24.680 ms slower. This is a memory-allocation refactor, not
a validated latency improvement.
[Exact cold output-buffer reuse](../evidence/cloud-cold-output-buffers-2026-12-06.json)

A separate collective-compression shadow revisits the synthetic
section base rather than adding another codec. The current gear
sections rank shared bytes and admit unique filler if room remains.
Compare shared-only sections with zero padding at the end or beginning
against the actual base and current synthetic heuristic, all priced
with the same supported member-method and outer cold codec portfolio.
Across 12 frozen mixed fixture/geometry profiles we inspect 96 actual
shared bases and 198 members; neither shared-only variant beats the
strongest existing control. An independent real four-release Zstandard
source inventory plus LZ4 controls (30 files, 3,242,814 logical bytes,
two ingestion orders and both geometries) adds 33 bases/113 members,
including groups of up to six. Again zero added wins. All 129 bases
and 311 members independently decode exactly; packed-slice groups
remain unchanged. Reject the unique-filler removal/padding proposal,
not the existing synthetic representation.

The stronger existing same-base/section method control does improve
80 groups, saving 54,928 stored payload bytes and 90,112 complete
mirrored bytes at 4 KiB beyond the group-only cold baseline, with no
coarse complete-size improvement. This is an allocation shadow, not
an implemented native rewrite.
The distinct same-base foreground outer-price shadow compares the
actual selected encoding and smallest inner-frame alternative with
all six existing methods, without an outer cold trial. Across the same
129 bases/311 members, 1,338 candidate outer encodes find only three
additional wins (20 stored bytes, zero complete allocation saving,
70,339 extra inner logical bytes). Reject exhaustive outer-price
selection. The stronger existing inner-method control saves 66,925
stored and 122,880 complete fine-unit bytes (coarse ties); all 82
member improvements are existing anchor-copy to prefix-Zstd.

The ordinary CPU preparation releases its partial decoded window,
while existing prefix comparison is funded on full staged windows.
The explicit ordinary CPU prefix experiment re-reads one member per
step and uses the existing optional reference grant. Direct exact
publication reduces 606,208 to 360,448 complete bytes; revocation
restores the exact ordinary result. Across 16 controller profiles,
all baseline sizes and inventories reproduce, but the extra pass
changes the candidate sequence: five wins, ten ties, one holdout
loss of 8,192 bytes; net 106,496 bytes saved, 85 additional prefix
members, two fewer grouped members, two fewer packed groups. RAM
provider reads rise 4,029,734 bytes and process CPU rises 71%.
Reject production integration and retain the exact patch. A locally
nonexpanding transaction is not globally nonexpanding when later
selection depends on its publication. Next hold the settled layout,
base, members and object identities fixed and independently price
the prefix alternative in the existing cold/compaction architecture.

The settled-prefix diagnostic changes only actual anchor-copy
member frames on a separate RAM workspace, then compacts to the
same target identity as the baseline on distinct backing. It
independently verifies every unchanged object and revision, selected
member proof (base ID/generation, base and decoded digest, native
coordinate, exact CPU decode), minimal existing capability 8 where
needed, all file bytes and complete selected price. It reproduces
82 prior wins in 89 trials and 122,880 complete fine-unit bytes.
The independent four CMake / three zlib release cohort adds 32
publisher files, 3,554,481 logical bytes, two orders and both
mirror widths. Two additional wins in six trials add 8,192 complete
bytes. Across all 20 profiles: 168 shared bases / 457 members,
17 packed bases / 56 untouched members; 95 trials, 84 wins, 70,100
stored / 131,072 complete fine-unit bytes. Six complete wins, 14
ties; no complete regression. Direct and batch changed-member
whole/short reads retain exact bytes with lower provider-byte counts;
CPU is mixed, e.g. prior direct short ranges +12.2%, batch short
-3.1%. The private transaction itself writes 638,976 bytes and
36 fences, so it is a diagnostic, not a proposed installed path.

The existing cold rebuild deliberately verifies exact source object
bodies, lengths and generations, and the indexed recovery handoff
compares the root and unchanged object bytes. Do not relax either
byte-preserving verifier. First compare exact foreground + outer
cold competitions on the settled copies, including root rebound
price, complete image price and funding. If still useful, design a
separate typed proof for only existing anchor-to-prefix recoding
inside one private output stream: independently source-bind each
member, exact native coordinate, base object/revision and dual
digests, retain source revision where verified semantics allow,
account for changed logical encoded lengths and minimal capability;
verify every alternate target and reject unrelated changes. Keep
ordinary exact checkpoint, folded, recovery and installed handoff
contracts unchanged unless individually qualified. No generic
mutation callback or second installed append. Strict complete
allocation improvement, bounded resources, stale/fault recovery
and owner compatibility remain necessary before promotion.

The exact all-data outer cold competition now reproduces all 20
settled profiles and all 84 foreground proposals. It applies the
existing cold portfolio to each baseline data object and only the
new prefix frame for each proposed replacement, independently
decodes the chosen outer encoding, and prices the same root
identity/capability. 81 prefix alternatives remain smaller, three
original anchors win by 29 total stored bytes; fixed prefix-then-cold
and competing election tie on complete allocation. The complete
ordinary cold total is 51,912,704; the combined alternative is
51,822,592, a 90,112-byte fine-unit gain (five wins, 15 ties).
Additional stored gain 55,546; no new CMake/zlib complete cold
win and no coarse win. Grouped cloud price work rises 1.86% in
aggregate, but this is not an actual funded stage or installed
latency. Defer the new semantic rewrite authority: the new held-out
gains do not justify changing strict byte-preserving recovery.

A different structural hypothesis targets common information
across numerical fields rather than another wrapper/decoder:
select each fixed-width aligned lane of a synthetic base from
actual group members using a frozen sampled modular residual
score, with actual incumbent on ties. Compare whole-lane and
bounded-block mosaics against the exact stronger existing actual
base/section/method control. Independently decode every member and
price complete protected allocation including the materialized base;
qualify unrelated and real text controls, no format change. This can
recover shared lane information scattered across different snapshots
without requiring a new dependency chain or layout metadata.

The frozen lane mosaic shadow applies the circular bit-span score
with 64 sampled 16-bit words per lane and block, actual incumbent
on ties, then selected member order and zeros. It prices all-data
cold first, exact existing actual/method/section control and both
mosaics, including the maximum required existing capability and
exact root price. Across 24 actual numerical profiles, 61 bases
/ 238 members, only the constructed fixed independent-lane case
at 4 KiB wins: four selected groups of three (of four available
family members), 65,198 stored / 131,072 complete bytes, without
a new codec. Whole and 4 KiB block mosaics tie. The coarse case
selects only one two-member group and ties; the block-rotating
case has no nominated group at either width. All six unrelated
controls have zero groups; all established related numerical
training and holdout profiles tie. Ten exact named publisher/mixed
profiles, 100 shared bases / 317 members, 13 packed bases / 39
packed members excluded, give five tiny group wins (2,607 stored)
and zero additional complete allocation saving. The score alone
proposes many zero lanes in source text, not a useful admission
heuristic for arbitrary files. Defer product integration both for
reliability and workload evidence. A future separate block-local
recall study needs real related numerical data and exact paired
price controls, rather than widening the controller for a
constructed family.
[Numerical lane mosaic shadow](../evidence/cloud-group-lane-mosaic-2026-12-06.json)
[Settled inner/outer cold competition](../evidence/cloud-group-settled-cold-2026-12-06.json)
[Actual settled-prefix recoding](../evidence/cloud-group-settled-prefix-2026-12-06.json)
[Ordinary prefix controller shadow](../evidence/cloud-ordinary-prefix-stage-shadow-2026-12-06.json)
[Exact outer-price shadow](../evidence/cloud-group-outer-price-2026-12-06.json)
[Shared-base section placement](../evidence/cloud-group-section-placement-2026-12-06.json)
[Exact winning recipe](../evidence/cloud-cold-winning-recipe-2026-12-06.json)
[Actual success capacity](../evidence/cloud-cold-success-capacity-2026-12-06.json)
[Cold sampling shadow](../evidence/cloud-cold-sampling-shadow-2026-12-05.json)
[Adaptive transform evidence](../evidence/cloud-adaptive-transform-shadow-2026-12-05.json)
[Foreground demand locality](../evidence/cloud-foreground-demand-locality-2026-12-05.json)
[Actual scale read evidence](../evidence/cloud-scale-selected-read-trace-2026-12-05.json) ·
[Qualified fine settlement and price retry](../evidence/cloud-fine-delayed-settlement-2026-12-05.json) ·
[Compatible member portfolio](../evidence/cloud-compatible-member-portfolio-2026-12-05.json) ·
[Exact delayed publication evidence](../evidence/cloud-ordinal-deferred-2026-12-05.json) ·
[Selected record attribution](../evidence/cloud-scale-layout-attribution-2026-12-05.json)






The next owner boundary now has a narrow idempotent optional
shed operation: invalidate lane observations/order and checked
catalog ID allocation/demand, not ordinary staged work or the
persisted catalog. The Windows storage admission calls it on a
fresh invalid resource observation or memory below its transaction
minimum, preserving earlier deferral precedence and refusing a
replay without mutation. Core tests retain an active eight-member
ordinary group and re-admit a partial demand-funded census after
shed with exact bytes. The new driver-free SDK fixture creates
and deletes 65 nonzero extents after retaining hints, forcing
the storage reaper ahead of the group path; its portable
preflights pass. The initial exact hosted Windows run refused
one of 273 test entries at the SDK append: the direct callback
Open did not encode FILE_OPEN, selected a staged supersede and
correctly refused ordinary adoption. Correct both direct reopen
flags and retain status diagnostics. Portable prepared-open
controls reproduce the supersede refusal and exact append and
delete/reaper path. The corrected exact driver-free Windows
run passed all 274 entries and the pressure mode's 794 actual
SDK controller checks, including fresh shed, replay preservation,
unchanged selected backing, 16 ordinal members and stable handles.
[Outer optional owner evidence](../evidence/cloud-optional-owner-shed-2026-12-05.json)
· [SDK reopen correction](../evidence/cloud-owner-pressure-open-correction-2026-12-05.json)
Then run matched
CPU range-read traces on the actual new numerical groups (whole
file, hot repeated ranges, cross-member reuse and interleaved
cold bases), and compare lifetime/maintenance cost before any
default promotion. The owner and physical/device release gates
remain unchanged. Neither changes the
mounted default.
[Exact numerical profiles](../evidence/cloud-numeric-collective-2026-12-05.json) The remaining
installed release gates still require the owner's qualified
device. Demand-funded advisory acceleration is not a data
authority or decoding dependency.

This follows the independent lesson from upstream
[RocksDB's January 2025 memory guidance](https://github.com/facebook/rocksdb/wiki/Memory-usage-in-RocksDB)
and [September 2025 unified memory tracking](https://rocksdb.org/blog/2025/09/24/unified-memory-tracking.html):
avoid pricing membership hints separately from retained indexes,
construction scratch and other memory consumers. Its
[Ribbon filter](https://rocksdb.org/blog/2021/12/29/ribbon-filter.html)
trades construction CPU and scratch for smaller probabilistic filters.
FlitzFS's immediate candidate is an exact, small-scope range proof,
not a copied persistent filter or a new decoding dependency.

[Catalog turn proof](../evidence/cloud-catalog-turn-attribution-2026-12-05.json)
[Three-policy proof](../evidence/cloud-purpose-advice-replay-2026-12-05.json)
· [Purpose-funded policy proof](../evidence/cloud-verified-scrub-advice-2026-12-05.json)

Resumable scrub itself is an established design requirement. OpenZFS
2.4 periodically persists a paused scrub's progress and resumes after
restart or export/import. Btrfs saves its starting position in a status
file; the Linux 6.19 notes (February 2026) explicitly address preserving
scrub progress across interruption and errors. These precedents support
measuring **repeated verified work**, not merely an apparent cursor
or cached percentage. FlitzFS's proposed distinction is its bounded
first useful in-volume advisory allocation, separately paid by verified
work or foreground credit; the sources do not establish comparative
speed, footprint or a unique industry first.
[OpenZFS 2.4 manual](https://openzfs.github.io/openzfs-docs/man/v2.4/8/zpool-scrub.8.html)
· [Btrfs scrub manual](https://btrfs.readthedocs.io/en/latest/btrfs-scrub.html)
· [Btrfs Linux 6.19 notes](https://btrfs.readthedocs.io/en/latest/Kernel-by-version.html)
[Direct initialization proof](../evidence/cloud-direct-deferred-advice-2026-12-05.json)
[Owner cadence proof](../evidence/cloud-deferred-advice-owner-cadence-2026-12-05.json)
· [High-credit proof](../evidence/cloud-deferred-advice-high-credit-2026-12-05.json)

The mixed Go release replay adds a 4 KiB retention gradient. With the
same memory seal, grouped images save 128 KiB when the earlier revision
stays, 64 KiB when six earlier files retire and zero when all earlier
files retire. At 64 KiB, discovery reads about 6.2 MB in each arm and
selects zero groups. Price the avoided allocation units and retained
members before starting full discovery. Shadow any early refusal against
the existing checked search, including fixtures with a known 64 KiB
positive result. Meter bytes and requests separately in the predicted
read cost. Sealing reduced the modeled request count while raising read
bytes in the matched 4 KiB partial-retirement read pass.
[Mixed Go lifetime replay](../BENCHMARK_PROTOCOL.md#compare-grouping-and-sealing-after-partial-retirement)

The next mixed replay retained checked index pages across samples of the
same checkpoint. This saved about 1.28 MB of discovery reads at each failure
unit with matching durable output. The complete packed comparison still
decides publication. Measure trial preparation and final refusals
independently from this lookup reuse when evaluating a tighter candidate
bound.
[Discovery phase comparison](../evidence/cloud-group-sampling-metadata-2026-12-04.json)

The final packed comparison also reuses the paged root it freshly verifies
at writer admission. The 64 KiB replay used 66 fewer reads across 33
refusals. For an earlier bound, start with previously independent extents
and identify which name-index pages reference insertion could rewrite or
split. Price a conservative footprint, including any page that could retire,
and shadow it against the full packed comparator before applying a refusal.
[Size decision I/O](../evidence/cloud-group-pricing-root-2026-12-04.json)

An independent group with a fresh base inserts its references after the
existing keys. The shadow estimate gave the changed data records no
encoded payload cost and allowed the old rightmost name-index pages to
retire. It ruled out 155 of 254 decisions while preserving all 69 winners
in the comparison. The first implementation experiment should target
direct short-extent packing and bind each refusal to one checkpoint. Meter
the quote against the private preparation it would avoid, including the
cost added to each profitable proposal.
[Independent group bound](../evidence/cloud-independent-group-frontier-shadow-2026-12-04.json)

The opt-in direct packing path now checks that bound before preparing
member payloads. At 64 KiB the mixed Go replay avoided 16 preparations
and saved 1.39 MB of discovery reads. SQLite and PostgreSQL also saved
reads at that failure unit. At 4 KiB the PostgreSQL quote added 9,957
bytes of reads and screened no candidate. Use those differences when
measuring the installed scheduler's maintenance window.
[Live packing comparison](../evidence/cloud-independent-pack-floor-2026-12-04.json)

Compare cumulative occupied bytes with peak capacity, writes, reopen
traffic and the amount of useful work that finishes within a quiet period.
Qualify the bounded lookup change with the installed host's foreground
trace. A longer-term layout option is independently retirable cold
regions in the same selected image. Test how much copy work local
retirement saves before introducing a format capability.
[Quiescent sealing](../evidence/cloud-quiescent-cold-seal-2026-12-03.json) ·
[Resumed writes](../evidence/cloud-cold-seal-reopen-writes-2026-12-03.json) ·
[Repeated quiet periods](../BENCHMARK_PROTOCOL.md#replay-repeated-quiet-periods) ·
[Bounded catalog lookup](../BENCHMARK_PROTOCOL.md#measure-catalog-lookups-in-a-quiet-window) ·
[Provider space accounting](TARGET.md#measure-physical-release-independently-of-cold-convergence)

### 5. Measure independently reclaimable regions in the existing trace

In ten grouped Go, PostgreSQL and SQLite replays, the two settlements
around snapshot release wrote 2.05–3.94 MB each. Preparing the image and
packing the tail accounted for 93.6–96.7% of those provider writes. These
phases include protection, copy and verification. Use their counters to
identify which bytes a placement change might avoid. [Phase totals](../evidence/cloud-local-retirement-copy-attribution-2026-12-04.json)

The checked record census found 0.42–1.00 MB of data frames at the same
primary and replica offsets in both source checkpoints. Whole-image
rotation placed them in the replacement image. They account for
85.6–95.8% of its encoded data framing. In each replay two modified data
records changed encoded length during compaction. These traces focus
writes on one file. Spread edits across multiple files before choosing
a placement policy. [Record census](../evidence/cloud-retirement-record-census-2026-12-04.json)

The three-file replay preserved the 32-write byte stream and checked all
retained and selected bytes. Frames already shared by the two source
checkpoints still accounted for 79.6–82.2% of the replacement data framing.
Settlement writes rose by 184,124 bytes in the 4 KiB partial-retirement
case and fell by 2,734–65,320 bytes in the other three. This makes the
copied-byte count a better starting metric than total settlement writes
alone. The two-source census also locates windows with no observed
references. Verify the complete recovery set and physical allocator
ownership before treating any such window as reusable.
[Spread-edit evidence](../evidence/cloud-retirement-spread-2026-12-04.json)

The paged census now expands each mirrored frame across the alternating
allocation units and walks the selected root plus any distinct published
alternate. The two-source footprint can include a range even when its
only reference belongs to the older durable root. A modeled first-root
fence verifies both inventories and reconstructs each physical replica at
4 KiB and 64 KiB. The census covers an ordinary paged image. Outer selectors,
retained images, sealed stripes and the physical allocator retain their own
reachability and ownership checks. [Published root census](../evidence/cloud-published-range-census-2026-12-04.json)

The dense allocation census reconciled those frame windows with the
outer map in all 18 replays. Before rotation, 37–112 mapped 64 KiB windows
had no reference from the two observed roots. That was 62.4–80.9% of the
active image's mapped windows. On rotation, the old range kept its full
allocation while the reader held its pin. Closing that reader released
the entire old range and left the selected image's logical windows intact.
The shadow placement experiment can use these measured ownership and
lifetime costs when comparing local retirement with whole-image rotation.
[Mapped ownership census](../evidence/cloud-retirement-map-census-2026-12-04.json)

The read-denial shadow made those 37–112 windows unavailable on each of
two independent RAM copies. Both the retained and current snapshots
reopened and returned exact bytes in all 18 replays. Denying the required
root windows refused reopen in every control. The allocator state stayed
fixed during the shadow. Before considering a writable change, repeat
the denial test across interrupted root and outer-selector transitions,
and account for unretired ranges in the allocation map.
[Read-denial shadow](../evidence/cloud-retirement-window-shadow-2026-12-04.json)

The dense census now follows both intact outer selectors through their
published paged roots and verifies all referenced windows in the allocator.
Across 534 modeled interruption cases, eight retained two distinct
published images and 32 had unsettled allocation. The diagnostic matched
independent per-slot CPU readback and range coverage in every settled case.
It refused unsettled maps before reporting any windows.
[Interrupted dense census](../evidence/cloud-dense-selector-census-2026-12-04.json)

A geometry-only comparison of the 18 steady replays found 1,227 candidate
windows in 110 contiguous logical ranges. Fixed 256 KiB groups covered
1,024 windows, and fixed 1 MiB groups covered 704. Evaluate coalesced
ranges under an explicit per-turn work budget before designing fixed bands.
Price allocation directory work, verification, boundary padding and the
physical position of the holes on the same operation trace.
[Region width comparison](../evidence/cloud-dense-retirement-region-quotes-2026-12-04.json)

#### Effective release-volume and finite region shadow

Actual ordinary paired edit traces cover CMake and SQLite training
and an independent combined Go/PostgreSQL holdout, both isolation units,
independent/grouped images and clustered/alternating four-file pairs.
The diagnostic clones the stable backing at each acknowledgement,
pin acquisition/release and settlement; checks both outer selectors
and both paged roots; verifies pinned ranges that leave the published
set and exact group-base closure. All 24 complete non-diagnostic
stdout receipts match, including provider counters, final/held bytes
and independent reopening. Across 1,344 boundaries there are 4,575
distinct observed data records, 652 left-censored and 628 right-censored.
408 released records remained protected beyond their last selected
observation, and pin-only records account for 83,179,946 protected
byte-observations. This is observed virtual-record membership, not
an actual physical SSD write or retirement stream.

The bounded 256 KiB/1 MiB/4 MiB region shadow reserves one cleaning
region and appends each acknowledged batch before crediting its
newly removed records. At equal capacity (adjacent observed
live-union peak plus explicit slack), all 288 single-stream
comparators admit. Of the 2,592 two/four/eight-stream arms, 276 fail
admission; the 2,316 comparable successes add 137,491,276 copy bytes
in aggregate. Even the fixed-bin future-known release comparator
can lose under constrained region slack. It is not an optimal allocator.

Keep one open region. Reordering only the descriptors within an
observed batch by causal effective release predicts modest savings:
131,552 bytes on training and 15,800 on holdout, but four arms lose.
Closure ordering and future-known within-batch ordering also have
regressions. No placement change is admitted. Revisit only if a
larger independent held-out trace shows material benefit at equal
space, read locality, metadata and interruption costs. The exact
census and simulation are reproducible without GPU/device access.
[Effective release placement evidence](../evidence/cloud-effective-release-placement-2026-12-05.json)

The allocator prototype retired those windows and packed the tail on
disposable RAM copies. All 18 cases reopened byte-exact. Compared with
whole-image rotation, local retirement wrote 46.4–96.6% fewer bytes and
left settled files 128 KiB to 2 MiB larger. Two representative traces
survived all 438 modeled allocation and truncation interruptions. Each
durable copy reopened and accepted a fresh write. A separate two-case
control kept both native snapshots on one allocator through successive
retirement batches and checked both readers after every batch.
[Interior retirement and restart results](../evidence/cloud-retirement-interior-replay-2026-12-04.json)

The allocator now quotes mapped retirement and the minimum packed EOF
under a shared budget for input ranges and map runs. It returns an
estimate only from settled allocator state. In the CPU replay, the quote
matched the retired slots and final packed EOF in all 18 cases. Repeating
the quote after the retirement fence charged zero mapped bytes for those
ranges. [Interior quote evidence](../evidence/cloud-dense-interior-quote-2026-12-04.json)

The serialized writer now produces the quote from paired selectors, a paired
paged checkpoint and checked metadata under a shared work budget. It defers
with an additional image owner and rejects a stale generation before reading.
An independent closed-image census and actual retirement on RAM copies matched
the mapped bytes and packed EOF at both failure units. Across 18 corpus replays,
11 finished at 512 work units and all 18 finished at 2,048. Three current-only
checkpoints released 1, 2 and 6 additional windows compared with their earlier
reader-retained controls. The original held readers deferred before backing I/O.
[Live quote contract](../PERSISTENT_VOLUME_FILE.md#data-image-compaction-and-retirement) ·
[Live quote evidence](../evidence/cloud-dense-live-interior-quote-2026-12-04.json)

The paged cursor now retains one decoded node per level and can yield
inside a mirrored record. With eight work units per turn it delivered
834 segments at 4 KiB and 340 at 64 KiB in the same order as the full walk.
Each resumed walk spent four additional backing reads to verify both roots
and their top page on completion. The one-call volume quote uses the same
traversal and coalesces protected windows as the ranges arrive. Across all
18 corpus quotes it read two fewer metadata pages and returned the same
mapped bytes and packed EOF as the earlier implementation.
[Cursor contract](../PAGED_OBJECT_STORE.md#resumable-physical-metadata-inspection) ·
[Cursor evidence](../evidence/cloud-resumable-metadata-census-2026-12-04.json)

The allocator now resumes the mapped-slot count by logical coordinate.
It uses an allocation membership revision to reject a partial count when
slots have changed owners, even if the total owned byte count matches.
The final step samples fresh EOF. With one work unit per turn, the modeled
run matched the full estimate in seven turns without provider reads.
[Resumable allocator evidence](../evidence/cloud-resumable-dense-quote-2026-12-04.json)

The live session now connects both cursors. It rejects a stale image or
reader before backing I/O, coalesces protected windows under a caller
workspace limit, and confirms both root levels after allocator accounting.
All 18 corpus quotes matched the independently retired ranges and packed
EOF at each of three turn sizes. With 32 work units per turn they completed
in 5–20 turns and used 13–21 backing reads. The read-only path is ready for
the idle scheduler to evaluate alongside rotation.
[Resumable live quote evidence](../evidence/cloud-live-resumable-quote-2026-12-04.json)

WinFsp can now accept an explicit quote turn with the same fresh resource
checks used for indexed maintenance. The caller retains the scan. The result
carries no decision to rotate the image or release ranges. Measure real
callback wait time before scheduling automatic quote work on installed
volumes. Background priority does not limit the time a waiting callback
can spend behind a synchronous read that holds its control lock.
[WinFsp admission contract](../WINFSP_OWNED_CONTROLLER.md#content-events-and-bounded-work) ·
[Windows priority inversion](https://learn.microsoft.com/en-us/windows/win32/procthread/priority-inversion)

The selected dense image reports registered readers of the current and
older checkpoints and flags unexplained backing aliases. The counters
survive ordinary publications without tracking a list of historical roots.
Candidate reuse still needs a guard that binds the reported ownership to
the exact recovery roots and keeps new admissions safe through each batch.
[Reader ownership evidence](../evidence/cloud-dense-reader-ownership-2026-12-04.json)

The explicit read-only comparison allows registered readers of the exact
paged checkpoint. A reader may join between turns while both copies of the
same selector and paged root remain authoritative. Registration uses the
full checked paged key, including root, end and layout. The experiment
continues to defer for older roots and additional owners before reading.
[Reader-aware quote evidence](../evidence/cloud-dense-current-reader-quote-2026-12-04.json)

SQLite's WAL records a read boundary per active reader. WiredTiger also
includes an active checkpoint when reporting the oldest pinned read bound.
OpenZFS explains the physical cost of snapshots in terms of blocks that
only earlier roots still reference. For FlitzFS the direct implication is
to measure pin duration alongside completed work. If older readers cause
material starvation, compare a bounded census of their protected units with
whole-image rotation under the same retention schedule. Charge its metadata
and workspace costs before expanding the admission rule.
[SQLite WAL checkpointing](https://www.sqlite.org/wal.html#concurrency) ·
[WiredTiger timestamp state](https://source.wiredtiger.com/develop/timestamp_global_api.html) ·
[OpenZFS snapshots](https://openzfs.github.io/openzfs-docs/Basic%20Concepts/Datasets/Snapshots%20and%20Clones.html)

The explicit one-unit batch binds candidate space to the writer, both
selector copies, the paired paged checkpoint and the settled allocation
revision. It excludes both root regions and the final live allocation unit.
The final owner turn confirms both root levels and the allocator holds its
exclusive lock through the affected directory pair's update and fences.
Two current readers retain their checkpoint through the update. A foreground
publication makes the earlier reader and continuation ineligible.

The closed census independently identifies the first mapped gap. Replay at
both failure units compares the recovered allocation maps, retained bytes
and a subsequent independent write. The successful batch releases one
64 KiB unit at existing EOF. The four allocation write and fence boundaries
run under three modeled failure modes for each unit.
[Live retirement batch evidence](../evidence/cloud-dense-live-retirement-batch-2026-12-04.json)

The explicit batch now groups disjoint gaps from the first mapped gap's
physical directory. It charges every inspected run and caps retained units
and ranges. At matched capacity, the modeled batch used two fences in place
of six at 4 KiB and eighteen at 64 KiB. Total backing reads fell from
543,264 and 1,629,728 bytes respectively to 181,088 bytes in each model.
The batch retained both current readers and recovered either the whole
directory update or its predecessor across all four interruption boundaries.
[Grouped retirement evidence](../evidence/cloud-dense-grouped-retirement-2026-12-04.json)

Measure several caller limits under the same installed foreground workload.
Record maximum lock hold, callback wait time, confirmed bytes released and
provider latency separately. Compare the explicit single-directory batch,
the one-unit control and whole-image rotation at the same capacity target.
Use the results to decide whether a bounded WinFsp write opportunity pays
for its interference, and whether physical directory selection should
consider useful mapped gaps beyond the first group.

The explicit SDK timing fixture first validates callback overlap with a
known directory fence. It uses the same durable seed for one-unit and
two-unit retirement, releases a foreground read at fence entry, and checks
that the read waits for the serialized controller. Separate the SDK
callback sample from mounted Win32 latency. Use an external client on a
disposable Windows guest for the latter and collect the actual provider
fence durations as a separate sample.
[WinFsp timing preflight](../evidence/cloud-winfsp-interior-retirement-timing-2026-12-04.json)

The disposable mounted pilot uses separate processes for the WinFsp owner
and Win32 client. Its first fence releases an uncached read over a retained
handle. It verifies the SDK read arrives before measuring the flush and
records the actual Win32 call duration in the client. The pilot matches
128 KiB of reclaimed capacity and checks independent recovery after owner
retirement. Its controlled request schedule establishes a timing boundary
for larger samples of foreground pressure.
[Mounted timing pilot](../evidence/cloud-mounted-dense-retirement-timing-2026-12-04.json)

The matched disposable Windows trace holds a 3,014,656-byte provider ceiling.
A pinned reader and a one-unit retirement each leave the same 4 KiB retry
refused with zero bytes. Two units fund the retry and explicit flush.
Four units also fund the timestamp commit after client CloseHandle,
confirmed by a fresh writable reopen at the same EOF.
In the CPU controls, the same data append with two pending timestamp updates
takes six units to complete at the original ceiling. The Windows SDK
control also sees the timestamp remain unchanged when a void Cleanup call
has exhausted the modeled provider. Price client-visible progress and the
remaining lifecycle obligations together.
[Mounted retries](../evidence/cloud-mounted-retirement-pressure-2026-12-04.json) ·
[Multiple live contexts](../evidence/cloud-dense-write-cleanup-reserve-2026-12-04.json) ·
[Cleanup and writable restart](../evidence/cloud-dense-lifecycle-reserve-2026-12-04.json)

At 4 KiB failure geometry, the initial census for 129 and 193 retired
extents found just one 64 KiB unit. A single offer for up to eight units
funded the first reaper commit. Two or three offers spread between commits
cleared the whole backlog. At 64 KiB geometry, one offer funded all four
commits in the 193-extent case with two retirement fences and 222,016
backing bytes read in retirement turns. Per-append funding took eight
fences and 814,656 bytes of retirement reads. A current reader preserved
the same results. After a successful commit superseded that reader,
the next retirement deferred before I/O until the reader closed.
[Backlog funding replay](../evidence/cloud-dense-reaper-reserve-2026-12-04.json)

The multi-inode replay crosses inode creation order with grouped and
interleaved writes. Each seed queues three retired inodes and seven
reaper commits. At 4 KiB, one large offer funds two to four commits.
Repricing at the next refusal completes all seven in two retirement
turns and four fences. Matching the next append each time takes eight
to ten fences. The refreshed larger offers release 64–128 KiB more at
the same EOF. At 64 KiB, one offer funds all seven with two fences
and the same 896 KiB retired as seven separate offers.
[Multiple-inode reserve evidence](../evidence/cloud-dense-reaper-backlog-2026-12-04.json)

Test a reserve that funds the next required publication and records the
bound on later work. Bind the plan to the selected image and generation,
live context obligations, mapped inventory, and a fresh provider ceiling.
At each commit, resample the inventory and retry the same blocked
operation before offering more retirement. Compare a one-directory batch
with rechecked staged turns on the same acknowledged input. Retain a
reader across the first commit, then cut after the next refusal and
before the next successful publication. Measure both time to successful
foreground completion and time to discharge the backlog. This determines
whether the provider has room for a larger early reserve or whether the
next durable operation must expose more reclaimable space first.
The checked backlog estimate uses the retirement marker order and
extent-index counts at the selected checkpoint. A caller that inspects
one inode gets a lower bound that includes the other pending inodes.
The complete estimate reproduced the modeled batch counts and the
refreshed funding results. Opening the snapshot and pricing the backlog
read 149,065–423,245 backing bytes per quote in these cases. Reusing
decoded name pages and the serialized owner's checked query scope
reduced that to 25,969–33,947 bytes across the same 67 quotes. Limit
each offer to one directory and price the
updated inventory after the selected commit changes. Measure owner hold
time and the reusable allocation that stays inside the physical EOF.
[Checked backlog estimate](../evidence/cloud-checked-reaper-backlog-2026-12-04.json) ·
[Serialized quote comparison](../evidence/cloud-owner-reaper-backlog-2026-12-04.json)

Compare the local EOF floor with the next foreground reserve and the work of
whole-image rotation. Measure how often live metadata reaches the budget while
the existing rotation is still affordable. Before scheduling reuse, bind each
range to explicit reader and recovery ownership, including new admissions during
a maintenance turn. Exercise unpaired checkpoints and an interrupted allocator
at the live boundary. Preserve rotation when its additional space savings
justify its write cost.

Run the next experiment without adding a format capability. Record the
protected size and reachability interval of each copied record and the
last retained checkpoint to reference it. Include a shared base once per
physical copy, with its lifetime ending after the last member and pinned
snapshot release. Simulate region placement over the same records with
three controls. Use the actual write order, classify by observed edit
recency, and sort by final release time in a control with future knowledge.
Charge each layout for live copy, sealed region slack, mapping and
verification, and account separately for reusable interior bytes and
physical EOF reduction. Keep groups and codecs fixed during this pilot.

Advance to a checked prototype if the predictor reduces copies on held-out
traces at matched peak capacity and read cost. Hold a snapshot of a
grouped base across two retirements and a restart cut. Require the exact
selected and retained bytes and a lower cumulative write cost after all
pins release. Run whole-image rotation as the control at both failure
units. [Placement research and acceptance](CPU_FILESYSTEM_RESEARCH_2026-12-02.md#lifetime-aware-placement)

## Use the same comparison rules across the experiments

1. Freeze input hashes, operation order, edit seeds, access offsets and the
   placement geometry before comparing variants. Separate tuning from
   held-out families. Include related revisions, database-style changes,
   small files, already compressed payloads and incompressible controls.
2. Compare existing independent and grouped CPU paths at 4 KiB and 64 KiB
   protection geometry. Report the fully settled image plus selector, catalog,
   parity or mirrors, retained dependencies and residual provider allocation.
   Keep plain and Windows-compressed NTFS as mounted controls, and a solid
   archive as a separately reported full-read space reference.
3. Run paired arms on the same initial durable bytes. Alternate execution
   order for timing, distinguish fresh and warm handles and keep failed or
   refused trials. Bind every result to exact code, inputs, tools, placement
   and the test's acknowledgement and interruption model.
4. Check every authoritative byte through the independent reader. Disqualify
   any byte mismatch, missing acknowledgement, unaccounted pin, incorrect
   failure outcome or unsafe reuse. Compare size, resource use and tail
   latency on the remaining valid results against the advertised envelopes.
5. Keep research prototypes in shadow mode until their workload improvement,
   resource bound and required recovery contract are established.
   The same trace supplies qualification for an eventual production change.

Start with the exact existing CPU and hosted witnesses and add one mixed
fixture through their shared trace. Then attribute startup and repeated reuse
at the same geometry. If physical retention dominates the final footprint,
work on allocation and placement. If the read cost comes from repeated
verification, pursue a checked proof or read batching at that boundary. If
the footprint is mainly live encoded data, compare grouping and alternate
encoders. This order gives each change a measured reason and a control.

The CPU work can implement the shared trace, scale and coverage attribution,
compatibility checks, benchmark controls and shadow decisions now. Installed
Windows behavior, physical backing interruption and hardware comparisons need
the declared environment. The owner makes the release decision.
[Detailed implementation steps](../development/CPU_CONTINUATION_2026-12-01.md) ·
[DirectStorage, Zstandard and collective design](DIRECTSTORAGE_COLLECTIVE_COMPRESSION_2026-12-03.md)

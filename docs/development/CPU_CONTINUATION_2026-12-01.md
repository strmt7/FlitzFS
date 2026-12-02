# FlitzFS CPU continuation and release implementation

This checkpoint covers the work from `85faf8437668d8925e2b16e89f273880c0e228fa`
through `2a829328abd71b5d1b335a8fd0a3ca184bfd94cc`, with tree
`5187b08488ada58309a7319676f93b295be7e330` at the published implementation
checkpoint. Follow each evidence link for its exact source and test scope.
Use a single development worker on `main`. Complete and verify
one change before starting the next. Publish verified checkpoints through
the official connector and synchronize the checkout from the confirmed
remote head. [Working rules](../../AGENTS.md) ·
[Source review](../architecture/REVIEW_2026-12-01.md) ·
[Exact state ledger](../DEVELOPMENT_STATE.json)

The stable release still depends on all twelve candidate gates. The cloud
work provides checked CPU recovery, storage behavior in modeled failure
geometries, and specific hosted Windows outcomes. Candidate qualification
also needs the installed Windows 11 client and device matrix, backed-media
interruption evidence, matched real-host comparisons, and the owner's
release decision. [Gate definitions](../RELEASE_EXECUTION_PLAN.md#current-gate-ledger)

## Verified status

| Area | Latest evidence |
| --- | --- |
| Source and tooling | The final implementation archive matched 1,267 canonical Git blobs. All 63 first-party Python files compiled and 594 JSON documents parsed without duplicate keys. The navigation tool starts with a 463-byte summary. The hosted push index used 2,071 chunks and completed the same eight questions as the full-scope baseline, whose successful run used 5,124 chunks. [Exact archive receipt](../evidence/cloud-cpu-exact-checkpoint-2026-12-01.json) · [Focused routing](../evidence/cloud-semantic-focused-push-2026-12-01.json) |
| Local CPU tests | The final implementation passed all 205 codec Release tests and all 205 local ASan and UBSan tests. The sanitizer runner reached its initial deadline after 154 passes and completed the remaining 51 on the same build. Raw Release passed 203 tests with one expected codec skip before the warning cleanup, which produced the same module object bytes. All 129 indexed transaction cuts reopened the previous or complete new checkpoint. [Exact CPU checkpoint](../evidence/cloud-cpu-exact-checkpoint-2026-12-01.json) · [Raw and interruption scope](../evidence/cloud-indexed-transaction-query-2026-12-01.json) |
| Native recovery | The relocated executable verifies, lists and extracts a selected native volume with the independent CPU reader. Hosted Windows passed 217 registered checks and 41 relocated child invocations on the packed health checkpoint. Both linear and packed test files recovered the exact 141,402-byte payload. The packed allocator health report identifies an unsettled ownership map independently of selected-image protection. [CLI qualification](../evidence/cloud-native-volume-recovery-cli-2026-12-01.json) · [Allocation health](../evidence/cloud-native-packed-allocation-health-2026-12-01.json) · [Latest checked executable](https://github.com/strmt7/FlitzFS/actions/runs/46737605149/job/142965633590) |
| Namespace scale | Both 4 KiB and 64 KiB RAM models reopened 100,000 shuffled named files in 50 directories. Attach took 424 and 444 ms. Each read 336,192,979 image bytes, made one image fence and one selector fence, and wrote zero bytes. Both independently verified every name, inode binding and 17-byte payload. Population and readback times have their own counters. [100,000-name evidence](../evidence/cloud-indexed-100k-reopen-2026-12-01.json) |
| Readback cost | The checked paged verifier is available in the scale profile. On 8,192 names, it verified the same files with 442 MB of modeled reads. Point verification used 2.68 GB. Smaller flat and sanitizer controls also passed. [Current readback evidence](../evidence/cloud-paged-readback-2026-12-01.json) |
| Population cost | The new 128-file batch and written-range RAM fences populated 100,000 names in about 23 seconds for each geometry. Both paged readbacks recovered every file. The full-copy and written-range models agreed on live and durable bytes through sparse, overlapping and interrupted writes. [Batched CPU population](../evidence/cloud-batched-indexed-population-2026-12-01.json) |
| Million-name namespace | Both failure units reopened one million ordered files across 50 directories and independently checked all 17,000,000 payload bytes. The first matched runs attached in 1.73 and 1.67 seconds, read 1.46 GB of modeled image data and issued zero writes. [Phase and memory evidence](../evidence/cloud-indexed-million-reopen-2026-12-01.json) |
| Transaction reads | Reusing four verified name records for each transaction reduced one-million-name population reads from 160.1 GB to 4.70 GB at both failure units. Population took 43.4 and 44.5 seconds. The matched runs preserved write bytes, fences and exact readback. The shuffled 100,000-name control also read fewer bytes. [Matched transaction reads](../evidence/cloud-indexed-transaction-query-2026-12-01.json) |
| Rebuild and reclamation | The 64 KiB C++ header fixture reduced verified workspace writes from 949 to 133. Paired private stripe copying reduced its base write count from 23 to 15. The prior verified image survived interrupted publication. Concentrate the next work on actual allocation settlement under churn and retained pins. [Workspace writes](../evidence/cloud-folded-workspace-batches-2026-12-01.json) · [Paired stripe writes](../evidence/cloud-paired-stripe-copies-2026-12-01.json) |
| Compression and scheduling | The same 4 KiB C++ header checkpoint settled at 344,064 bytes with automatic or oracle-selected packing. The oracle wrote 385,024 bytes and automatic wrote 401,408. At 64 KiB all branches tied on settled size and writes, while automatic used 86 modeled opportunities and cold-only used 28. Checkpoint geometry placed all 134 priced calls for that source at the 393,216-byte image floor. A separate 64 KiB group case showed useful savings above that floor. [Opportunity trace](../evidence/cloud-pack-opportunity-profile-2026-12-01.json) · [Floor controls](../evidence/cloud-packing-geometry-floor-2026-12-01.json) |
| Hosted Windows | The final implementation source passed all twelve push workflows. The core workflow passed thirteen jobs, including 255 registered Windows native checks and seven isolated writable mount cases. The Explorer helper passed exact SDK callbacks and matching, missing and modified private-DLL checks. [Final hosted core workflow](https://github.com/strmt7/FlitzFS/actions/runs/46770923664) · [Writable artifact receipt](../evidence/cloud-writable-probe-transfer-2026-12-01.json) |
| Attachment retirement | Ordinary NTFS and ReFS directories reported access denied while the extra share-delete handle remained open. The hosted ReFS controller test kept the volume retained for the held and occupied cases, then reattached at a fresh path and read acknowledged bytes after the exact absence check. [Windows retirement evidence](../evidence/cloud-windows-mount-retirement-2026-12-01.json) |
| Build provenance | The compiled Zstandard capability checks re-evaluate the selected header and library bytes after replacement. The Linux portable check binds generated CMake link and include selections, compiler inputs and final ELF bytes to the pinned codec materials. Its current hosted Linux and Windows jobs passed. [CMake cache controls](../evidence/cloud-zstd-link-probe-binding-2026-12-01.json) · [Linux provenance](../evidence/cloud-linux-codec-build-provenance-2026-12-01.json) |
| Format compatibility | The historical and current packed allocator comparison exercised 96 opens across 24 modeled images, with exact compatible reads, defined unsupported-format refusals and zero backing writes. The supported historical install, reader and rollback matrix remains to be qualified. [Allocator transition](../evidence/cloud-dense-format-transition-2026-12-01.json) |
| CPU salvage | A scoped diagnostic recovered a 135,170-byte sparse file after both copies of an unrelated payload were lost. Its checked path and touched records read 520,776 bytes where the full linear audit read 1,340,954. The current CLI uses the full audit. After a forced write failure, its linear and packed paths now report the exact retained prefix and return failure. [Scoped salvage evidence](../evidence/cloud-selected-file-recovery-review-2026-12-01.json) · [Incomplete output](../evidence/cloud-native-partial-output-2026-12-01.json) |
| Paired recovery feasibility | The scoped diagnostic recovered the exact 135,170-byte fixture from paired, packed and sealed volumes after damage outside its read dependencies. It refused irrecoverable damage to a shared sealed unit, even when the changed bytes belonged to another file. Both geometries passed all authority and payload controls in 56 comparisons. [Paired recovery matrix](../evidence/cloud-scoped-paired-recovery-2026-12-01.json) |

The earlier Windows fixture change used an undefined helper in an MSVC-only
translation unit. The correction restored Windows raw, native and portable
coverage. The full hosted semantic index later reached its 360-second
limit twice on the same source. The focused push check passed all eight
queries, and the full scope remains available through workflow dispatch.
[Windows correction](../evidence/hosted-sparse-fixture-parent-2026-12-01.json) ·
[Focused hosted check](https://github.com/strmt7/FlitzFS/actions/runs/46751168218/job/143014374292)

The first detach recheck fixture required NTFS. Its runner reproduced the
same path errors and reported a different filesystem. The corrected fixture
reports the filesystem and checks handle identity and exact path status.
The ReFS test passed held and occupied refusals and a fresh reattach after
confirmed absence.
[Windows retirement evidence](../evidence/cloud-windows-mount-retirement-2026-12-01.json)

## Work in this order

1. Carry the CPU namespace proof into the indexed ownership and attach
   work. The writer now reuses verified name records within each transaction.
   Keep population, attach and independent readback separate. Use the current
   ordered and shuffled controls for locality, then qualify mounted startup
   and ordinary I/O separately.
2. Continue storage authority and settlement. Trace indexed ownership and
   packed backing separately. Compare any incremental decision with full
   verification, then exercise reclamation across steady churn and retained
   readers.
3. Carry the checked Windows detach behavior into mounted client testing.
   Use the exact held, occupied and absent path controls with real
   Explorer or Win32 clients. Observe dispatcher and backing ownership
   through a subsequent reattach.
4. Close the next CPU compression question with a blind corpus and an
   equal-opportunity comparison. Implement a limited decision only when it
   improves settled size, access or resource cost under the same recovery
   contract.
5. Prepare the historical and independent recovery matrix and candidate
   materials. Carry the same external operation witness into the installed
   Windows client and hardware campaigns when those inputs are available.

## Work packages and acceptance

### E01 · Indexed namespace and bounded attach

1. Keep the normal path-based point verifier at smaller counts. For the
   larger verification path, check each expected directory through its
   bound inode and consume paged entries in name order. Verify each name,
   inode, size, type and payload against the independent permutation
   oracle. Require strict progress, one visit per entry, exact final count,
   and unchanged source and selector bytes.
2. Measure one matched 8,192-name comparison before changing the large
   profile. Repeat the verified path at 100,000 names. Record population,
   selector construction, writable attach and independent readback
   separately. Charge both image and selector reads around their fences
   and carry the reported RSS interval and full-process peak. The current
   million-name readback reads 72.65 GB of modeled bytes. Attribute that
   separately to inventory and selected inode reads. Consider reuse across
   a page of selected inodes only under one checked snapshot and backing pin.
3. Use the checked ordered million-name runs as the next CPU reference.
   They use the same 128-file batch and written-range fences as the shuffled
   100,000-name runs. Compare the ordered 100,000 and million-name profiles
   before tuning population or attach. Report modeled reads separately from
   live payload, occupied image bytes and process residency. A shuffled
   million-name trial should start with a separate footprint estimate from
   the observed locality penalty at 100,000 names.
   [Million-name evidence](../evidence/cloud-indexed-million-reopen-2026-12-01.json) ·
   [Transaction reuse](../evidence/cloud-indexed-transaction-query-2026-12-01.json)
4. Put any faster attach decision into shadow comparison against the
   existing complete CPU audit. Include wrong identity, stale generation,
   selected index damage, missing payload copy, detached records, old
   capabilities and allocator disagreement. On a real attached Windows
   run, follow the same shapes through create, lookup, enumeration, write,
   flush and restart. S2 requires agreement with the reference operation
   log and feasible startup and I/O behavior at the claimed tiers.
   [Indexed implementation plan](../IMPLEMENTATION_PLAN.md#4-e01--scalable-native-inode-name-and-extent-storage) ·
   [Namespace code](../../src/native_indexed_volume.cpp) ·
   [Writable admission](../../src/volume_head.cpp)

### E02 · Reclamation and dependency ownership

1. Reuse the checked packed RAM baseline of 24 sparse files across six
   compaction and reopen cycles. It exercised raw and Zstandard at both
   failure units and preserved pinned snapshots. Extend it with a repeatable
   overwrite, rename, delete, replacement and regrowth sequence on the
   ordinary mounted path. Hold a reader on the previous generation in one
   arm. Record reserved alternate capacity, file EOF, occupied backing
   bytes and retireable bytes separately.
   [Packed churn baseline](../evidence/cloud-indexed-extent-trim-2026-12-01.json)
2. Run paired frozen traces at 4 KiB and 64 KiB. Cut during copy, target
   flush, both selector writes, verification and retirement. Reopen
   through the independent CPU reader, compare the acknowledged bytes
   and namespace, and check that any live pin still returns its old data.
3. Profile stack depth, work per slice, and amplification in repair and
   spare-range retirement. Consider a durable cursor after the measured
   slices bound reuse and foreground interference. Test interrupted
   resume with the same pin and successor rules. S3 requires a steady
   or shrinking occupied footprint for a constant protected live set on
   the claimed persistent providers.
   [Reclamation plan](../RELEASE_EXECUTION_PLAN.md#3-allocation-reclamation-and-acknowledged-data) ·
   [Persistent reclaimer](../../src/native_volume_file.cpp)

### E03 · Ordinary AMD work and CPU continuity

1. Preserve deterministic CPU service and retirement coverage for no
   device, stale offers, partial replies, malformed frames, pressure,
   cancellation and response delivery failure. Correlate source identity,
   input bytes, publication generation and the application result.
2. Trace a matched Win32 workload through the ordinary controller. Verify
   real read, write and collective results at the CPU boundary, and
   record work admitted, ready, verified, consumed and retired. Include
   launch, copying, checks, storage publication and completion in time
   accounting.
3. On the intended AMD machine, bind the adapter, runtime package, driver
   and SDK identities. Capture memory and engine headroom, repeat warmed
   and cold arms, and record CPU continuation under refused or lost
   device work. S4 requires useful automatically consumed device output
   and exact CPU readability on each supported tuple.
   [AMD gates](../RELEASE_EXECUTION_PLAN.md#4-useful-amd-work-and-independent-cpu-continuity) ·
   [Controller](../../src/windows/winfsp_controller.cpp)

### E04 · Sparse coherence and candidate discovery

1. Use the existing funded catalog and the verified package identity for
   candidate nominations. Measure recall, memory, candidate preparation
   reads, write traffic and historical state retention separately.
2. Build a checkpoint-bound profitability screen using the exact geometry
   floor. Compare every decline with the existing checked oracle and
   include a 64 KiB positive case above the floor. Re-evaluate the screen
   on the verified generation after a content change.
3. Compare common anchors, individual extent candidates and cross-window
   groups on a held-out named tree. Advance the narrow screen through
   ordinary maintenance after exact selection, resource and retirement
   outcomes agree with the reference.
   [Coherence index](../../src/indexed_coherence.cpp) ·
   [Floor evidence](../evidence/cloud-packing-geometry-floor-2026-12-01.json)

### E05 · Complete-size compression comparison

1. Freeze input hashes and extent order for held-out related, unrelated,
   revision-heavy and short-fragment families. Include 4 KiB and 64 KiB
   runs with identical protection, payload access and durable barriers.
2. Retain an independent CPU baseline and an exact bounded pack oracle.
   Price chosen representations after cold publication and retirement.
   Count model, dependency and catalog bytes, retained backing history,
   temporary capacity and image and selector writes.
3. Compare first and warmed handle reads and fresh snapshots at the same
   request offsets. Record CPU time, acknowledgement cost and rejected
   candidate work. S5 requires a held-out complete settled-size gain
   within the declared access and interference budget.
   [Compression frontier](../RELEASE_EXECUTION_PLAN.md#5-strong-collective-compression-and-autonomous-learning)

### E06 · Protected representation and evolution

1. Start from the chosen complete-cost representation. Define record and
   dependency framing, version capability, payload bounds, and the exact
   CPU decode and digest rule before adding a writable format.
2. Keep native publication behind the existing checked writer. Exercise
   malformed lengths, missing dependencies, stale members, interruptions
   and both selector replicas against the expected application trace.
3. Add a new writer capability only after older valid images still mount
   using their own profiles and an intact unsupported selected format
   refuses consistently. S5 and S9 require independent readback and
   restart behavior across the promised reader matrix.
   [Variant admission](../../src/paged_store.cpp) · [Format contracts](../reference/README.md#storage-and-recovery)

### E07 · Bounded maintenance and durable advice

1. Replay one finite sequence of foreground, repair and idle opportunities
   with cold-only, automatic and the best fixed checked branch. Debit
   elapsed work, refusal, staging, publication and pin retirement.
2. Keep persistent advice rebuildable and tied to its provider, generation
   and checked source. Interrupt optimizer records separately from live
   directories and file checkpoints. Reject stale advice and exercise
   deliberate reset, low headroom and resumed operation.
3. Compare scheduler order and interference through ordinary callbacks.
   S6 requires prompt yielding, bounded and useful resumed work, and
   correct file behavior across advice loss and sampling drift.
   [Maintenance controller](../../src/native_maintenance.cpp) ·
   [Windows pacing](../../src/windows/winfsp_controller.cpp)

### E08 · Explorer, Win32 semantics and lifecycle

1. Keep the driver-free private-DLL job and exact relocated CPU recovery
   receipt alongside the isolated mounted probes.
2. Use the exact ordinary Windows delete-on-close witness. The path
   returned access denied while a second handle to that directory remained
   open, and file not found after it closed. **Check detach** requests one
   observation after confirmed dispatcher and worker retirement. The
   driver-free fixture kept the volume retained for held and occupied
   paths, then reattached and recovered exact file bytes after absence.
   The next check should use a real WinFsp mount junction.
   [Hosted directory witness](../evidence/cloud-windows-mount-retirement-2026-12-01.json)
3. Exercise attach, collisions, recovery, detach, tray shutdown, reattach
   and cleanup through the installed helper and external Win32/Explorer
   clients. Include share modes, namespace operations, mapped and cached
   flush, canceled I/O, stable IDs and ordinary error codes. S7 requires
   this trace on the current Windows 11 client for each advertised backing.
   [Attachment owner](../../src/windows/winfsp_volume_attachment.cpp) ·
   [Windows contract](../WINDOWS_PRODUCT.md)

### E09 · Historical readers and migration

1. Freeze supported old executables and artifacts with source and build
   identities. Record capabilities separately for archive, selector,
   allocator, namespace and each codec and dependency format.
2. Test exact old-image export in supported directions, intact unsupported
   refusal, paired selection during interruption, and bounded migration with
   retained readers. Count source writes and keep the old image available
   until a checked successor has published.
3. Verify upgrade, interrupted migration, resumed migration and documented
   rollback on the real install path. S9 requires reproducible historical
   fixtures and named support boundaries, including independent recovery
   for every selected format.
   [Packed allocator compatibility](../evidence/cloud-dense-format-transition-2026-12-01.json) ·
   [Format plan](../RELEASE_EXECUTION_PLAN.md#6-windows-experience-compatibility-and-installation)

### E10 · Candidate materials and delivery

1. Extend same-source build identity to the Windows staging manifest.
   Record compiler/link inputs, codec archive and header digests, WinFsp
   SDK and DLL checks, helper digest, and companion CPU recovery executable.
2. Stage a private offline bundle in a fresh directory. Recheck every row
   after relocation, including runtime absence, changed bytes, wrong
   architecture and package provenance failures. Retain the separate CPU
   and driver-free paths as qualified components.
3. Bind signing, exact install, update and removal inputs to the owner
   candidate. S1 and S10 require complete source, materials, image formats,
   dependencies, signatures, support tuples and clean and offline
   installation evidence.
   [Bundle staging](../../tools/ci/stage_volume_app.py) ·
   [Portable qualification](../../.github/workflows/portable-cpu.yml)

### E11 · Durability, repair and independent recovery

1. Bind a reference to the external application's acknowledgement and
   actual flush results. Record namespace and metadata along with bytes.
   Apply fault cuts at the protected append, root, selector and allocation
   transitions, and keep an independent reader for result comparison.
2. Keep full native verification as the reference. Start from the checked
   paired, packed and sealed feasibility matrix at both failure units.
   Bind the production reader's source lease, selected image and checkpoint
   together. Require exact ancestry, extents, holes and every compressed
   or shared dependency that the selected file touches. Repeat the refusal
   where the damaged unit contains another file's data and a selected dependency.
   Add changed-source and allocation-map controls around the dedicated
   ordinary-file pin before qualifying a command. Reuse the CLI output
   bound, exclusive creation and incomplete-output status. Relocated raw
   and codec builds reported and retained the exact 65,536-byte prefix
   after forced short writes on linear and packed fixtures.
   [Selected path feasibility](../evidence/cloud-scoped-paired-recovery-2026-12-01.json) ·
   [Output failure evidence](../evidence/cloud-native-partial-output-2026-12-01.json)
3. Qualify each physical provider under its declared failure and flush
   conditions in a disposable setting. Exercise failed writes and flushes,
   interrupted repair and interrupted publication, and preserve durable
   acknowledgements. Exercise independent restore from a separate backing
   when both copies of data are unavailable. S8 requires this end-to-end
   client witness.
   [Provider contract](../../include/flitzfs/object_store.hpp) ·
   [Durability qualification](../RELEASE_EXECUTION_PLAN.md#7-durability-and-failure-qualification)

### E12 · Matched comparative measurements

1. Prepare a reproducible external witness on the same Windows client
   with fixed tool versions, data hashes, request/query sequences, cache
   policy, concurrency and resource bounds. Verify exact readback after
   every arm.
2. Alternate plain and Windows-native-compressed NTFS, FlitzFS CPU mode,
   and the qualified AMD arm. Use the same scenarios for population,
   random and sequential access, updates, reclaim, restart and protection.
   Record foreground distributions, CPU and GPU interference, consumed
   work, and settled on-disk occupancy.
3. Publish the complete matching conditions and repeatability. S11
   requires device-backed matched comparisons for the claims made in
   release material. CPU runs can qualify the witness and report schema
   ahead of the hardware campaign.
   [Benchmark protocol](../BENCHMARK_PROTOCOL.md)

### E13 · Stabilization and the owner decision

1. Freeze the exact candidate source, build and package artifacts and
   the supported provider, client, AMD and historical reader matrix. Bind
   every accepted result to it and preserve unresolved or intermittent
   failure receipts.
2. Run the rolling and exact-candidate soak from the release plan. Carry
   acknowledged data, capacity, process and device retirement, format
   handling and installed cleanup through interruption and restart.
   Repeat affected evidence after a material source or input change.
3. Assemble one decision packet mapping each of S1–S12 to its exact
   exit evidence and any contingent decision. S12 ends with the owner
   deciding whether to release.
   [Soak and decision plan](../RELEASE_EXECUTION_PLAN.md#8-benchmarks-soak-and-the-release-decision)

## Resume a verification checkpoint

Run the context command and check the current main revision before editing.
Use the cloud guide to stage the current pinned tools and select a single
compiler worker. After the focused change, run the applicable registered
Release tests, an independent CPU replay and the appropriate sanitizer or
hosted Windows checks. Keep the complete source-bound receipt with the
result and write a short ledger entry.

```sh
git status --short --branch
python3 tools/dev/repo_context.py --package E01
python3 tools/dev/repo_context.py --evidence cloud_indexed_transaction_query
cmake --build build-cloud-raw --parallel 1
ctest --test-dir build-cloud-raw --output-on-failure --no-tests=error --parallel 1
```

[Cloud build inputs and owned fixtures](cloud.md) ·
[Validation lanes](../validation/README.md) ·
[Detailed numbered implementation contract](../IMPLEMENTATION_PLAN.md)

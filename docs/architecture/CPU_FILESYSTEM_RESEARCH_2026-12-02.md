# CPU filesystem research and design decisions

Current publisher documentation and peer-reviewed work support a focused
product direction for FlitzFS. Keep a writable, ordinary-file-backed Windows
volume with a checked native namespace, measured background optimization,
and independent CPU recovery of the selected image. Competitive qualification
should measure those properties together on the same acknowledged file trace.
The source capture records dates, native responses, reviewed paper sections,
and exact upstream versions. [Primary-source receipt](../evidence/cloud-release-primary-sources-2026-12-02.json)

The December 3 follow-up checks DirectStorage 1.4 and compares shared revision
contexts against a stronger independent codec portfolio.
[DirectStorage and collective compression](DIRECTSTORAGE_COLLECTIVE_COMPRESSION_2026-12-03.md)

## Compression and layout

The official [Python-Blosc2 4.17.0 documentation](https://blosc.org/python-blosc2/)
and [chunk filter format](https://blosc.org/c-blosc2/format/chunk_format.html)
motivate a lossless word residual followed by byte/bit transposition;
the [upstream change log](https://github.com/Blosc/c-blosc2/blob/main/ANNOUNCE.md)
also reinforces exact incomplete-tail handling. This is not an
implementation dependency or a claim about Blosc2 performance.
The independent binary holdout uses the official
[GDAL stable publisher release](https://gdal.org/en/stable/download.html)
and [autotest data statement](https://github.com/OSGeo/gdal/blob/master/autotest/README.md),
with pinned Git blobs and SHA-256 for ten exact files. The measured
full mirrored savings beyond existing cold are only 40 KiB in fine
geometry, none coarse and no incremental bit/local benefit.
Prioritize actual supported cold staging over a new format.
The current [Linux zram recompression documentation](https://docs.kernel.org/admin-guide/blockdev/zram.html)
separates idle-page selection, minimum size and an explicit bound on
recompression attempts. The current
[Btrfs pre-compression heuristics](https://btrfs.readthedocs.io/en/latest/Compression.html)
use data sampling, while
[OpenZFS compression accounting](https://openzfs.github.io/openzfs-docs/Basic%20Concepts/Data%20Storage/Compression.html)
distinguishes a smaller encoded block from an actual rounded sector
saving. These mechanisms motivate bounded additional pricing
rather than a new format or a policy copied from another filesystem.
On FlitzFS's actual funded selected images, three coarse stages
would spend private writes and advice credit without saving complete
allocation. Retain the proven rank gate, then admit only a bounded
exact no-gain proof before private writes, never a rejection from
an estimate. All thirteen smaller-image publications remain exact.
[Actual funded allocation screen](../evidence/cloud-cold-allocation-screen-2026-12-05.json)

A subsequent 96-arm heterogeneous selected-price experiment finds
that sample weighting by protected bytes reduces ratio-estimation
error and recovers seven material boundary cases; it also increases
sampled decode bytes. Neither the two primary endpoints nor exact
complete allocation alone justifies a threshold change. Confirm
actual funded staging and independent publisher data, including the
current official [Zstandard 1.6.0](https://github.com/meta/zstd/releases/tag/v1.6.0)
and [LZ4 1.11.1](https://github.com/lz4/lz4/releases/tag/v1.11.1)
publisher revisions. These versions are already part of the
dependency research; their source files are experimental data only.
The independent 48-arm confirmation and combined 144 actual funded
comparison retain every material rank admission and recover four
additional material publications. Complete allocation and aggregate
provider work improve, despite more sampled reads in many arms.
The product uses checked aggregate byte midpoints only above 64
data records, with the previous small proof and funding boundary
unchanged. The pinned [Zstandard 1.6.0 API header](https://github.com/meta/zstd/blob/916e8e70b33317d469a41ee837e47317807815c8/lib/zstd.h)
describes separate/joint context session and parameter reset and
new-frame behavior in the blocking compression call. The native
cold encoder already resets context and sets explicit bounded
parameters; reuse only a completed no-smaller decision in the
same immutable screened source, while independently decoding each
actual record during copy. The 160 matched actual stages remove
601 repeated calls without changing prior selected or provider
receipts. Paired cloud CPU timings improve, while full unpaired
timings are slightly slower; no universal speed claim. Measure
actual vector capacity before considering successful-frame reuse.
[Exact cold trial reuse](../evidence/cloud-cold-no-gain-reuse-2026-12-06.json)
[Actual protected-byte screen](../evidence/cloud-cold-protected-byte-sampling-2026-12-05.json)
[Cold sampling shadow](../evidence/cloud-cold-sampling-shadow-2026-12-05.json)
[Exact adaptive transform shadow](../evidence/cloud-adaptive-transform-shadow-2026-12-05.json)

| Source | Result relevant to FlitzFS | Implementation decision |
| --- | --- | --- |
| [RubikFS, FAST 2026](https://www.usenix.org/conference/fast26/presentation/huang) | Groups similar and similarly accessed chunks. Fixed-size chunking bounds the extra reads caused by misaligned chunk boundaries. Its comparison uses immutable images and a configured FEMU storage model. | Compare similarity groups with the same read offsets across each alternative. Include warm and cold access, relocated byte runs, per-group index bytes, and later rewrites. |
| [MedFS, FAST 2025](https://www.usenix.org/conference/fast25/presentation/wu) | Stores small compressed XOR changes inline with 4 KiB page metadata. Reads require the retained base. Compaction and eviction can reconstruct and rewrite pages. | Charge saved payload bytes against the exact base lifetime, cold reads, reconstruction, publication and eventual release. Begin with repeated changes to the same offset and then vary the data and access pattern. |
| [GogetaFS, FAST 2025](https://www.usenix.org/conference/fast25/presentation/pan) | Persists deduplication fingerprints alongside logical-to-physical mappings. Its recovery comparison includes the cost to restore auxiliary lookup structures. | Price the coherence catalog and selected extent mapping separately. Keep the candidate catalog advisory and bind each emitted candidate to a checked current extent. Count catalog reads, writes and recovery explicitly before proposing new metadata. |
| [Btrfs compression](https://btrfs.readthedocs.io/en/latest/Compression.html) | Uses 128 KiB chunks and pre-compression heuristics. The documentation identifies a tradeoff between random rewrites and the number of extent records. | Use independently compressed extents as a control and count the metadata required by smaller readable units. Measure the cost of rejected candidates. |
| [OpenZFS compression](https://openzfs.github.io/openzfs-docs/Basic%20Concepts/Data%20Storage/Compression.html) | Physical sectors round stored lengths. Both the minimum-savings policy and the sector boundary affect actual backing savings. | Evaluate the stored cost at 4 KiB and 64 KiB failure units, including format records, allocation geometry, pins and retained history. |
| [Linux EROFS](https://docs.kernel.org/filesystems/erofs.html) | Uses an immutable image and compressed physical clusters, which can serve multiple variable-sized extents. | Include a read-only reference for compression and selected extraction. Keep its build work and immutable access in their own measurement lanes. |
| [Linux F2FS](https://docs.kernel.org/filesystems/f2fs.html) | Compresses clusters under a write-once policy that limits overwrite cost, with explicit controls for compression and decompression. | Use repeated short updates and version churn in the writable trace so the test measures the cost of supporting them. |

The current FlitzFS architecture has separately checked name and inode
metadata, a charged advisory catalog, selected extent bindings and an
independent CPU reader. Preserve those boundaries while testing tuning
decisions. Inline inode payload, full extent encoding and shared extent
representations need independent complete-size and read-work measurements.
[Indexed volume](../../src/native_indexed_volume.cpp) ·
[Catalog implementation](../../src/indexed_coherence.cpp) ·
[CPU comparison steps](../development/CPU_CONTINUATION_2026-12-01.md#e05--complete-size-compression-comparison)

## Lifetime-aware placement

Song and colleagues measured Flexible Data Placement across SSDs and
found that separating writes by lifetime could reduce device copy work.
Mixing objects with different invalidation times and interference between
reclaim units could erase those gains. Wang and colleagues used
retrospective invalidation times as an oracle for log-structured storage
and compared it with a predictor using recent write history. Allison and
colleagues tested placement against production CacheLib traces. Their
device and cache results motivate a comparison inside the FlitzFS backing
file, where release also depends on the selected checkpoint, shared
compression references and reader pins. [WARP, FAST 2026](https://www.usenix.org/conference/fast26/presentation/song) ·
[SepBIT, FAST 2022](https://www.usenix.org/conference/fast22/presentation/wang) ·
[CacheLib, EuroSys 2025](https://doi.org/10.1145/3689031.3696091)

Compare logical invalidation, the last pin release and actual allocator
reuse as distinct events. Give the predictor only histories available at
write time and apply a held-out edit trace. Replay at 4 KiB and 64 KiB
with the same protection, group membership and read requests. Report
whole-file provider traffic separately from device writes. [Replay design](WHOLE_ARCHITECTURE_REVIEW_2026-12-03.md#5-measure-independently-reclaimable-regions-in-the-existing-trace)

### Fixed-budget metadata working sets

[SIEVE, NSDI 2024](https://www.usenix.org/conference/nsdi24/presentation/zhang-yazhuo)
demonstrates lazy hit marking and eviction for web-cache workloads.
That is not evidence for a four-leaf checked filesystem working set:
our actual broad LRU and two-touch pilots show different read and
maintenance regressions. A bounded second-chance policy admitted
only on repeated CPU partial demands also loses mixed-phase rows.
Use exact four-demand history and rank LRU on the actual native
trace, without additional cached pages, and retain FIFO otherwise.
[Exact foreground comparison](../evidence/cloud-foreground-demand-locality-2026-12-05.json)

### December 5 primary-source cross-check

[MINOS (FAST 2027 accepted prepublication)](https://www.usenix.org/conference/fast27/presentation/guo)
models how much spare capacity a finite number of storage streams needs
when blocks have different invalidation distances. Its authors report
lower garbage-collection traffic across 170 traces. This is a storage
stream model, not an installed FlitzFS comparison. Our adaptation is
to classify by **effective release volume**: count subsequent acknowledged
logical bytes until the final referencing member, checkpoint and pin
release the record, rather than until the first file edit. Freeze actual
write order and use a future-known release-volume comparator only as a
diagnostic (fixed bins and allocation constraints need not be optimal);
compare online edit-recency and dependency-aware
predictors at matched peak capacity, region count and read cost. Report
provider copy bytes, not device-level write amplification.
[Prepublication paper, Sections 1–3](https://www.usenix.org/system/files/conference/fast27/fast27spring_prepub-guo.pdf)

The [NVMe Base Specification 2.4](https://nvmexpress.org/specification/nvm-express-base-specification/)
was ratified July 31 and released August 4, 2026. The current ordinary
Windows backing-file route cannot assume host data-placement handles,
reclaim-unit isolation or physical discard behavior. Rechecked
[WARP](https://www.usenix.org/conference/fast26/presentation/song) at
FAST 2026: lifetime misclassification and reclaim-unit interference
can eliminate device-side savings. This argues for finite-stream
nonregression and constrained-capacity sweeps, not immediate FDP
integration. [DisCoGC, FAST 2026](https://www.usenix.org/conference/fast26/presentation/bian)
compares discard and compaction in a deployed append-only distributed
store; it reinforces separating reclaimable interior bytes from
copy cost and actual file-length reduction. The FlitzFS experiment
must independently account for both published recovery roots and
actual retained readers. Neither paper establishes provider-specific
durability, physical WAF or real Windows performance for FlitzFS.

The actual 24 paired edit traces and 3,744 matched region arms now show
that finite open-region pressure can outweigh lifetime classification.
The single-stream model admits every arm; multiple streams fail 276
admissions and increase aggregate copy bytes on successful arms.
Within-batch ordering avoids extra open regions but has small gains
and losses. This rejects a placement redesign at current scale, not
the external papers' measured device or distributed-store results.
[Exact release placement study](../evidence/cloud-effective-release-placement-2026-12-05.json)

[PolarStore (FAST 2026)](https://www.usenix.org/conference/fast26/presentation/hu)
reports a deployed database-specific combination of software and device
compression. This reinforces the need to price the complete layered
representation, not just a shorter inner frame. It is a distinct
hardware/data environment and its reported ratio is not a comparison
against FlitzFS. The CPU compatible-member portfolio uses actual outer
encoded costs with the existing checked base identities.

[WideCDC (FAST 2027 accepted prepublication)](https://www.usenix.org/conference/fast27/presentation/udayashankar)
improves vectorized content boundary discovery by considering wider byte
regions. Use it as an external discovery comparator for relocated-byte
corpora if the present independent coverage audit identifies missed runs;
do not replace the bounded readable extent representation on this evidence.
The [Zstandard format revision 0.4.6, December 2, 2026](https://github.com/meta/zstd/blob/dev/doc/zstd_compression_format.md)
clarifies the exact window boundary and when a raw dictionary ceases to be
addressable. Retain the existing explicit prefix/window/digest checks
and pinned decoder; the development specification is not a dependency
upgrade or proof of random-access support.

## Durable ownership

- Microsoft documents the file-cache boundary of `FlushFileBuffers` and
  per-file write-back caching. Keep file data, directory peers and selector
  publication visible as separate trace phases. Check the acknowledged
  selection using the independent reader after each process interruption.
  Qualify sudden device loss and power loss on the actual backed-media
  matrix. [FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers) ·
  [Windows caching](https://learn.microsoft.com/en-us/windows/win32/fileio/file-caching)
- The ordinary recovery input remains open through inspection. Windows
  read sharing excludes competing write and delete opens, and Linux
  `flock` coordinates with writers using the same advisory contract.
  Inspection rechecks the extent on the original handle and also
  reobserves Linux modification and metadata change times. Both export
  modes now retain that owner through output flush and recheck the
  selector, indexed checkpoint and packed allocation authority.
  Selected-file recovery used 56,786 fewer backing read bytes in each
  of six healthy RAM comparisons across both failure units.
  [Exact publisher sources](../evidence/cloud-recovery-input-pin-2026-12-02.json) ·
  [Export comparisons](../evidence/cloud-selected-file-recovery-2026-12-02.json)
- SQLite WAL readers retain their view of a commit boundary while later
  writes proceed. Its crash tests use a VFS that changes the fate and order
  of unsynchronized writes. Keep the old image pin through selection, run
  deterministic reordered-write cases, and require exact reclamation only
  after each relevant pin has drained. [SQLite WAL](https://www.sqlite.org/wal.html) ·
  [SQLite testing](https://www.sqlite.org/testing.html)
- F2FSJ separates data flush from metadata publication and reports recovery
  and acknowledgment costs separately. WOLVES tests persistent-memory
  ordering by replaying recorded operations at random crash points.
  FlitzFS should carry an acknowledged operation witness into each modeled
  interruption and check all published names and bytes through a cold CPU
  reader before allowing space reuse. [F2FSJ, OSDI 2025](https://www.usenix.org/conference/osdi25/presentation/cui) ·
  [WOLVES, OSDI 2025](https://www.usenix.org/conference/osdi25/presentation/pan)
- The Open CAS study found failure cases at the persistent cache layer and
  incompatibilities with some filesystem reliability features. For each
  advertised backing, record the filesystem, storage controller and write
  cache settings. Run the same acknowledged operation trace under each
  supported cache policy and compare the selected generation and
  exact files after recovery.
  [Crash Consistency in Block-Level Caching Systems, ATC 2025](https://www.usenix.org/conference/atc25/presentation/duan-shaohua)
- The Windows operations matrix should follow MS-FSA revision 42.0 and
  MS-FSCC revision 60.0 with the runtime's documented case semantics.
  Exercise the real supported Windows client and each advertised backing.
  The current Microsoft release table includes Windows 11 26H2 build
  `26300.10075` from November 19 and scopes 26H1 to new devices. Record
  each tested build and the actual storage profile with its results.
  [MS-FSA](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-fsa/) ·
  [MS-FSCC](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-fscc/) ·
  [Windows release information](https://learn.microsoft.com/en-us/windows/release-health/windows11-release-information) ·
  [WinFsp compatibility](https://winfsp.dev/doc/NTFS-Compatibility/)

## Shared extents and foreground durability

- ReFS clone admission uses same-volume, cluster-aligned ranges and matching
  integrity-stream settings. A write to a shared cluster copies the whole
  affected cluster, including for a one-byte edit. Use supported copies as
  an exact-sharing control on existing 4 KiB and 64 KiB ReFS fixtures.
  Record actual shared allocation and the first write to each affected
  cluster. Run the separate related-file trace with byte-distinct members
  and account for complete allocation and recovery work.
  [Microsoft Win32 block-cloning contract](https://learn.microsoft.com/en-us/windows/win32/fileio/block-cloning) ·
  [ReFS operating constraints](https://learn.microsoft.com/en-us/windows-server/storage/refs/block-cloning)
- OpenZFS 2.4.4 keeps explicit clone counts for shared blocks and applies
  pending references before freeing blocks. Its log records block
  pointers so replay can preserve the dependency even if a source dataset
  has already been deleted. In FlitzFS, add base rename, unlink, restart
  and delayed retirement to the same trace. Verify the independently
  selected bytes and make sure old readers keep the checked base alive.
  [Versioned OpenZFS reference-table source](https://github.com/openzfs/zfs/blob/71a9f9578616a90c3c14bb59629fb4d31bfd68d1/module/zfs/brt.c)
- RocksDB v11.14.0 counts incoming and outgoing blob records and bytes per
  file. Its leveled compaction can schedule work when the garbage fraction
  crosses a threshold within the eligible age range. For FlitzFS E02,
  measure the protected ranges that become releasable after the last reader
  and selector pin retire. Pair that outcome with checked source reads,
  target writes and fence work, so the same settled-size comparison exposes
  the cost of reaching it.
  [Versioned blob accounting](https://github.com/meta/rocksdb/blob/3f56cbf410d680da46af16e6f19ab10da52be2f5/db/blob/blob_garbage_meter.h#L52-L90) ·
  [Versioned reclamation settings](https://github.com/meta/rocksdb/blob/3f56cbf410d680da46af16e6f19ab10da52be2f5/include/rocksdb/advanced_options.h#L1151-L1179) ·
  [Publisher capture and handoff evidence](../evidence/cloud-indexed-handoff-bound-source-2026-12-03.json)
- Oxbow separates foreground durable staging from background commits.
  Recovery reconstructs each acknowledged file from staged data and a
  recorded journal prefix. Run a matched foreground flush with ordinary
  maintenance paused at preparation, publication and retirement. Record
  the exact acknowledgment, selected checkpoint and recovery result at
  each cut. The paper's results use a computational-SSD model exercised
  with a SmartNIC and shared NVMe device.
  [Oxbow, OSDI 2026](https://www.usenix.org/conference/osdi26/presentation/kim-jongyul)

[Exact source bytes and version receipt](../evidence/cloud-block-cloning-and-maintenance-2026-12-02.json)

### Tracking readers for interior retirement

Btrfs stores extent references and backreferences and retires a removed tree
in recoverable steps. Its Linux 6.13 notes also describe switching the delayed
reference tracker to a more compact structure. Use per-window accounting as
the exactness control, and count the bookkeeping and publication costs of
maintaining it. [Btrfs on-disk format](https://btrfs.readthedocs.io/en/stable/dev/On-disk-format.html) ·
[Btrfs kernel changes](https://btrfs.readthedocs.io/en/latest/Kernel-by-version.html#jan-2025)

MDB compares the reader table's oldest transaction with retirement records
before reusing pages. Try a related conservative boundary for FlitzFS using
its serialized session, paired roots and append-only logical coordinates.
Record an explicit checkpoint when each reader lease starts. Associate a
coalesced candidate window with the last publication that could reach it. A
candidate advances only after the remaining reader leases and both durable
roots have passed that publication. A still-live neighbor in the same 64 KiB
window keeps the window owned. Compare the candidate set after every fence
against the complete root census, including a newer reader held throughout
retirement and an older reader that delays it.
[MDB transaction and reader design](https://www.openldap.org/pub/hyc/20111010LDAPCon-MDB.html) ·
[FlitzFS live interior quote](../PERSISTENT_VOLUME_FILE.md#data-image-compaction-and-retirement)

SQLite 3.54.1 releases the pages of a mutable B-tree cursor when it saves
the cursor key for a later seek. A FlitzFS physical census needs exact
reachability from one immutable checkpoint, so it discards partial ranges
after a publication changes that checkpoint. Measure time lost to restarts
under sustained edits. A follow-up can reuse verified coverage for branches
that the new root still references by the exact same address and digest.
Check the entire renewed coverage against a cold census before using it.
[SQLite 3.54.1 B-tree cursor source](https://github.com/sqlite/sqlite/blob/57520227c95396ce39ba6ecaac8d475b78dd3964/src/btree.c)

Btrfs queues freed extents for asynchronous discard and batches requests
under independent I/O throttles. FlitzFS can apply the batching principle
after it establishes recovery and reader ownership. Compare contiguous
retirement batches at matched foreground latency and backing bytes. Count
directory publication and data movement separately from the work units used
by the read-only census. [Btrfs asynchronous discard](https://btrfs.readthedocs.io/en/stable/Trim.html)

## Path authority during mutation

Linux 7.3.7 documents two pathname walks. The cached RCU walk checks the
sequence of each directory entry before using its name, parent or inode.
A move can change both the name and parent. The cached walk must take
steps that the reference walk could also take, and retries with the
reference walk when it loses that assurance. [Linux VFS pathname lookup](https://github.com/gregkh/linux/blob/c75c928bb4af01748aa107d9fb254e7ac79c49a9/Documentation/filesystems/path-lookup.rst)

FlitzFS path mutations use one immutable source and a staged namespace.
A batch can reuse the checked root and up to eight checked ancestor
inodes. The staged name map and staged inode state take precedence.
Each hop still checks its name, parent and inode lifetime. The batch
discards the retained records before planning or publishing the next
checkpoint. Existing tests move, remove and recreate ancestors in the
same batch and independently verify the old reader and new image.
[Matched path staging](../evidence/cloud-indexed-ancestor-inodes-2026-12-03.json)

Ordinary writes can reuse the inode that path or handle resolution has
already checked in the immutable source. A staged edit still has priority.
The paired mixed-workload runs preserved partial and full write behavior
with an earlier reader open. Plain extents now retain their checked header
through editing and pass the same allocation into publication for the
original key. The 4,096-file controls saved 95,113,200 bytes of allocation
requests per overwrite pass with identical durable bytes and backing I/O.
Linux iomap v7.3.7 skips fetching page contents that a write
completely covers, reads untouched parts when the page is incomplete, and
revalidates mutable mappings after acquiring the folio lock. FlitzFS
should keep prior record and base verification until a matched overwrite
contract accounts for old readers, idempotent writes and missing copies.
[Linux iomap operations](https://github.com/gregkh/linux/blob/c75c928bb4af01748aa107d9fb254e7ac79c49a9/Documentation/filesystems/iomap/operations.rst) ·
[Linux buffered writes](https://github.com/gregkh/linux/blob/c75c928bb4af01748aa107d9fb254e7ac79c49a9/fs/iomap/buffered-io.c) ·
[Mixed overwrite evidence](../evidence/cloud-indexed-mixed-overwrite-2026-12-03.json) ·
[Matched allocation and recovery evidence](../evidence/cloud-indexed-overwrite-frame-reuse-2026-12-03.json)

## Implementation and acceptance order

1. Freeze a named held-out corpus and both ordered and shuffled operation
   traces. Include incompressible files, related files, shifted data,
   repeated overwrite and deletion of a selected base, and sparse tails.
   Record schema, input digests, exact read offsets and test budgets.
2. Compare independently encoded extents, checked inodes with inline and
   packed payloads, and the current shared representation at both failure
   units. Record preparation reads, writes and CPU work through publish,
   independent open and extraction, pinned-snapshot release, and settled
   reclamation. Use fresh snapshots for cold reads and the same offsets
   through warm handles. [Existing test packages](../development/CPU_CONTINUATION_2026-12-01.md#work-packages-and-acceptance)
3. Keep changes to bounded discovery and preparation until the matched
   evidence identifies a whole-volume gain that fits the existing access
   limits. Require exact old/new payloads at the first write, during copy,
   around image and selector fences, and during deferred retirement.
   Preserve the old image through a refusal and exercise a later retry.
4. Repeat with the native Windows file provider, private user-mode SDK and
   the installed client as each configuration becomes available. Track
   the WinFsp dispatcher and opened file identity through restart, detach
   and reattach. Schedule power and disconnect tests on owned disposable
   backed media with recorded filesystem and device geometry.
   [Candidate gates](../RELEASE_EXECUTION_PLAN.md#current-gate-ledger)

## Held-out CPU comparison

Two SQLite 3.54 releases provide identical pager and memory-journal files
and a changed JSON implementation. The frozen tree also includes a shifted
copy, unrelated CMake documentation and two seeded noise controls. The
ordered and shuffled profiles independently verified every path and byte.
[SQLite 3.54.0](https://github.com/sqlite/sqlite/tree/6932c59ee5c280599dfae9e7b431698a7cab9687) ·
[SQLite 3.54.1](https://github.com/sqlite/sqlite/tree/57520227c95396ce39ba6ecaac8d475b78dd3964) ·
[CMake 4.5.1](https://github.com/Kitware/CMake/tree/2803b0fd98c2b0e000d36ef834cf5c2d4992e653)

At 4 KiB, grouping before cold recompression reduced settled occupancy
from 761,856 to 720,896 bytes and modeled image stage writes from
1,531,904 to 1,196,032 bytes. In ordered runs the same 12 sampled ranges
read 296,127 backing bytes at independent level 3 and 424,279 bytes
after grouping followed by cold recompression.
Both discovery modes settled the same files at the same size, including
the additional 52 fragment nominations. The packed descriptor seal
occupied 565,248 bytes, including the selector. The matched compact seal
occupied 606,208 bytes and served the same ranges with more backing reads.
[Full-tree case costs](../evidence/cloud-sqlite-held-out-packing-2026-12-02.json)

The short-file comparison prices 57 single packs per configuration. At
4 KiB, automatic selection and the best funded single pack saved 16,384
settled bytes in both layouts. The single pack had one base and used
24,576 fewer stage-write bytes than automatic selection's two bases. Both
layouts at 64 KiB settled at 524,288 bytes, and automatic grouping wrote
zero bytes. Complete occupied cost and dependency lifetime should stay in
admission. Replay the range costs through a later rewrite and retirement
before changing tie-breaking or discovery. [Reproduction and scope](../BENCHMARK_PROTOCOL.md#sqlite-354-held-out-source-comparison)

## Independent PostgreSQL comparison

The 18.6 and 18.7 PostgreSQL publisher trees provide a second revision
family. The frozen full fixture has 11 files and 1,321,798 bytes, with
changed heap and free-space code, an unchanged storage-manager pair, a
shifted heap copy, other publisher inputs and deterministic noise.
[PostgreSQL 18.6](https://www.postgresql.org/docs/18/release-18-6.html) ·
[PostgreSQL 18.7](https://www.postgresql.org/docs/18/release-18-7.html) ·
[Frozen corpus](../evidence/cloud-postgresql-held-out-packing-2026-12-02.json)

At 4 KiB, grouping before cold recompression settled at 737,280 bytes
with the selector, compared with 770,048 bytes in the reverse order.
The corresponding image stage writes were 1,032,192 and 1,409,024
bytes. The ordered level-3 control read 326,124 backing bytes for the
fixed ranges, and the grouping-first arm read 312,310. SQLite's grouping-first
arm required more range reads than its level-3 control. Use a measured
access budget for each candidate workload. The PostgreSQL packed seal
occupied 581,632 bytes and read 386,560 bytes across those ranges. The
ordered compact seal occupied 622,592 bytes and read 446,464.
[Complete image and range comparisons](../evidence/cloud-postgresql-held-out-packing-2026-12-02.json)

The best single pack on six short files admits the two heap slices and
the two storage-manager slices. At 4 KiB it matched automatic selection's
16,384-byte settled gain in both layouts and used 24,576 fewer stage-write
bytes. Both 64 KiB layouts settled at 524,288 bytes with zero automatic
packing writes. Compare the tied 4 KiB choices through a later replacement
and retirement before changing policy. [Benchmark protocol](../BENCHMARK_PROTOCOL.md#postgresql-18-held-out-source-comparison)

## Retained reads and later writes

The dense replay moves the earlier size comparison into the ordinary volume
session, where old images remain allocated while their snapshots are held.
At 4 KiB, grouping's final allocation lead survived the next 32 writes in
both source trees. The initial cold seal saved a further 128 KiB for
PostgreSQL and 64 KiB for SQLite. After the later publication and
retirement, the grouped and cold arms settled at the same allocation.
The SQLite group also increased final sampled reads from 318,015 to
484,783 bytes and later foreground plus retirement writes from 8,913,990
to 9,328,563 bytes. At 64 KiB SQLite declined grouping after a read-only
scan, while PostgreSQL retained a 128 KiB allocation lead. [Replay results](../evidence/cloud-dense-rewrite-profile-2026-12-02.json)

The short-file replay compared the two tied 4 KiB packing choices on
both source families and layouts. Their 16 KiB initial lead fell to
8 KiB after rewriting one file and retiring the pinned image.
The best single pack saved 24,576 bytes in initial grouping writes.
Automatic grouping used 11,051 and 11,168 fewer backing bytes for the
final PostgreSQL and SQLite sample reads. Both retained three members
after the rewrite, with two bases in the automatic arm and one in the
single pack. With 64 KiB failure units, both layouts spent zero grouping
writes and the replayed arms matched. [Short-file phase data](../evidence/cloud-short-packing-rewrite-2026-12-02.json)

Keep selection anchored to the protected settled footprint. Include the
observed time a candidate remains useful, the retirement delay of a retained
reader and the backing cost of rewriting one member before spending cold
work. This follows the fixed read-unit comparison in RubikFS and accounts
for the base and rewrite costs measured in MedFS. Compare repeated edits
to a base, a dependent and an unrelated control before changing
admission. The observed read costs are backing-byte counts for fixed RAM
requests. A device access envelope still needs cold and warm handle
latency and restart measurements. [Benchmark protocol](../BENCHMARK_PROTOCOL.md#short-file-rewrite-after-selection) ·
[RubikFS](https://www.usenix.org/conference/fast26/presentation/huang) ·
[MedFS](https://www.usenix.org/conference/fast25/presentation/wu)

## Pinned baseline dependencies

The current locked versions match the latest stable publisher metadata
observed on December 2. Zstandard v1.6.0 and LZ4 v1.11.1 match the built
source commits. WinFsp v2.2 matches both the locked source and the
publisher's `winfsp-2.2.26323.msi` digest.
[Zstandard](https://github.com/meta/zstd/releases/tag/v1.6.0) ·
[LZ4](https://github.com/lz4/lz4/releases/tag/v1.11.1) ·
[WinFsp](https://github.com/winfsp/winfsp/releases/tag/v2.2)

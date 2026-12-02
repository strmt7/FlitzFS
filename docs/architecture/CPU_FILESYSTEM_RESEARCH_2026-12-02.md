# CPU filesystem research and design decisions

Current publisher documentation and peer-reviewed work support a focused
product direction for FlitzFS. Keep a writable, ordinary-file-backed Windows
volume with a checked native namespace, measured background optimization,
and independent CPU recovery of the selected image. Competitive qualification
should measure those properties together on the same acknowledged file trace.
The source capture records dates, native responses, reviewed paper sections,
and exact upstream versions. [Primary-source receipt](../evidence/cloud-release-primary-sources-2026-12-02.json)

## Compression and layout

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

## Durable ownership

- Microsoft documents the file-cache boundary of `FlushFileBuffers` and
  per-file write-back caching. Keep file data, directory peers and selector
  publication visible as separate trace phases. Check the acknowledged
  selection using the independent reader after each process interruption.
  Qualify sudden device loss and power loss on the actual backed-media
  matrix. [FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers) ·
  [Windows caching](https://learn.microsoft.com/en-us/windows/win32/fileio/file-caching)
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

The current locked versions match the latest stable publisher metadata
observed on December 2. Zstandard v1.6.0 and LZ4 v1.11.1 match the built
source commits. WinFsp v2.2 matches both the locked source and the
publisher's `winfsp-2.2.26323.msi` digest.
[Zstandard](https://github.com/meta/zstd/releases/tag/v1.6.0) ·
[LZ4](https://github.com/lz4/lz4/releases/tag/v1.11.1) ·
[WinFsp](https://github.com/winfsp/winfsp/releases/tag/v2.2)

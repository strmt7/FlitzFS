# Experimental paged object storage

The paged object store keeps versioned, independently decodable objects on a
`StoreByteIo` backing. Readers retain a checkpoint for lookup and enumeration.
Writers append object and index records before publishing a new root. Native
snapshots, writers and file sessions use the store through the inode record and
directory name indexes. [Paged C++ API](../include/flitzfs/paged_store.hpp) ·
[Inode records](INODE_RECORD_NAMESPACE.md) · [Directory names](DIRECTORY_NAME_INDEX.md) ·
[WinFsp controller](WINFSP_OWNED_CONTROLLER.md)

## Choose an operation

| Task | Entry point | What it provides |
| --- | --- | --- |
| Inspect a checkpoint | `PagedObjectStoreSnapshot::open`, `stat`, `read`, `list_page` | Open checks the roots and root page. Access checks descending pages and the selected records as needed. |
| Verify the inventory | `verify_all` | A streaming CPU scrub. Read checkpoint health afterward for observed replica degradation. |
| Publish updates | `commit` or `commit_with_write_budget` | One checkpoint for the mutation batch. A write allowance can refuse publication before backing writes and fences. |
| Resume a writer | `resume` | Check the selected image, recover the root when possible and require a streaming rebuild when descendant metadata is degraded. |
| Compact or recover | `rebuild` or `prepare_rebuild` | Verify a new target before handing it to the caller. The staged path advances in bounded steps while the source owner remains live. |

Capability 1 stores a single payload copy. The mirrored extension uses
bank-separated copies and supports CPU recovery from a verified survivor.
Native shared-base groups use mirrored backing. Packed rebuilds in both
layouts keep payload and index regions distinct and price hypothetical edits
using checked totals and object lookup paths. [Mirrored payloads](MIRRORED_PAYLOADS.md) ·
[Shared-base groups](SHARED_BASE_GROUPS.md) · [Packed layout](#packed-rebuild-accounting)

The owned Windows memory provider derives isolation geometry from the OS page
size. Persistent providers supply their own qualified failure unit. Legacy
root slots use 64 KiB spacing. Compact mirrored layouts can use the admitted
isolation unit for tighter spacing. The release plan tracks installed Windows
scale and automatic grouping qualification. The Linux CPU evidence includes a
modeled million-name inventory and independent readback.
[Memory provider](WINDOWS_MEMORY_VOLUME_FACTORY.md) ·
[Million-name evidence](evidence/cloud-indexed-million-reopen-2026-12-01.json) ·
[Release gates](RELEASE_EXECUTION_PLAN.md#current-gate-ledger)

The adaptive word/bit/locally selected transform experiment prices
complete mirrored images without persisting a new encoding. Only
40 KiB of extra fine-geometry GDAL allocation savings survive the
strongest existing cold codec; no change to record markers,
format capabilities or the decoder is made.
[Adaptive transform evidence](evidence/cloud-adaptive-transform-shadow-2026-12-05.json)

A screened native cold rewrite retains its existing rank-sample
ratio gate. For unchanged mirrored coarse geometry with at most 64
eligible data ranks, an estimated no-gain price may nominate an
exact follow-up. It reuses already evaluated sample savings, reads
at most one additional checked data record per cooperative turn and
declines only when fully evaluated cold record charges with a
zero-charge rebound root prove no smaller complete target than the
current native occupied-image boundary. The estimate cannot reject;
an incomplete trial keeps the existing verification/copy route.
No private target allocation or durable funding charge is made on
this exact decline. Actual publication still uses the independent
verified selected-image comparison.
[Actual funded allocation screen](evidence/cloud-cold-allocation-screen-2026-12-05.json)

For screened cold inventories larger than 64 data records, use
equal protected-byte intervals (payload plus record header) at the
same nominal sample count. Checked subtree count/stored aggregates
locate each interval midpoint without a whole-inventory allocation.
A single last-interval receipt avoids repeating the codec trial
when adjacent byte midpoints select the same record. Integer
represented savings are rounded down per interval; compare the
sum to the same 1/32 threshold. The original small rank and exact
small-coarse no-gain proof remain unchanged. This is still an
advisory screen, not final codec choice, durable credit or
publication authority.
During an admitted screened copy, fully evaluated no-smaller
sample decisions can be reused from a bounded sorted receipt of
up to 128 source IDs in the same immutable selected checkpoint.
Every record is still independently read and decoded, the
original encoding is preserved, and the existing copy work
quantum and coverage semantics are unchanged. No payload cache,
new format or retained cross-generation authority is introduced.
Candidate-local actual codec-call and no-gain-reuse counts are
advisory progress only.
Successful sampled payload retention remains test-only. Instead,
the screened cold copy may reuse a fully evaluated winning recipe
bound to the exact source ID and checked stored digest. The optional
sorted table holds at most 128 receipts and is bounded below 12 KiB;
no encoded payload is retained. On the ordinary independent copy
read, replay one preset with its original exclusive output bound,
compare exact encoded length/digest and independently decode. Any
refusal or disagreement runs the full ordinary trial; existing
coverage, cold-input quota and publication checks do not change.
The optional table is released before index construction.
[Exact winning recipe](evidence/cloud-cold-winning-recipe-2026-12-06.json) ·
[Actual success capacity](evidence/cloud-cold-success-capacity-2026-12-06.json) ·
[Exact cold trial reuse](evidence/cloud-cold-no-gain-reuse-2026-12-06.json) ·
[Actual protected-byte screen](evidence/cloud-cold-protected-byte-sampling-2026-12-05.json) ·
[Cold sampling shadow](evidence/cloud-cold-sampling-shadow-2026-12-05.json)

## Memory and capacity

For native foreground partial reads, the generation-bound query scope
can choose recency rather than FIFO when the exact inode/block demand
appears among the last four eligible requests. The advisory history
does not change the checked reference or payload proof. The four
lookup-leaf slots stay fixed; two-bit age ranks preserve node storage
locations. Brief query, audit, full-read and explicit decode-route
paths retain their original replacement contract.
[Exact demand locality](evidence/cloud-foreground-demand-locality-2026-12-05.json)

There is no whole-inventory vector or volume-sized in-memory key map. A lookup
visits a root-to-leaf path; pagination prunes key ranges and returns at most
4,096 entries. Full CPU verification streams bounded groups of records. Tree height
is bounded at 16 for malformed-input/depth admission. Indexed range reads can
reuse up to four verified lookup nodes during a single request. The ordered
index also reuses checked page bytes within that scope.
[Indexed read verification](INDEXED_NATIVE_VOLUME.md#shared-base-extents)

The original native paged frontend uses the bounded namespace/extent model
with 256 nodes and 255 extents. The [indexed native frontend](INDEXED_NATIVE_VOLUME.md)
stores names, inodes and extent mappings in pages and bypasses that model.

The caller must supply an explicit physical capacity and a backend that admits
growth using current resources. No host capacity, drive, GPU or RAM size is
hardcoded. The old 256-object/16-MiB live-inventory/64-MiB history limits are
unchanged for legacy stores. Paged transactions retain their independent
256-operation/4-MiB-new-input/1-MiB-per-object work limits. At most 8,721 new
metadata pages can be staged per transaction, independently of inventory size.

Indexed namespace edits transfer transaction-owned payloads to the CPU encoder
after validating the batch. Raw output keeps the same allocation through
record preparation. Compressed output retains its independent decoded-byte
check. The writer builds headers, verifies published records and applies the
same write and fence sequence. Public commits accept a read-only span.

An optional write-byte allowance charges the full planned append span and
both root writes before admitting backing growth. A refusal leaves the
writer usable and performs no writes or flushes. This lets advisory callers
account for copy-on-write index pages and padding alongside their payloads.
[Coherence catalog](OPTIMIZATION_STATE.md#paged-coherence-catalog)

The tree has 62 entries per leaf and 35 references per branch. Mutations rewrite
affected paths and split pages; empty subtrees disappear. Partially empty pages
are not merged automatically. History remains append-only while readers retain
their roots. Rebuilding copies only live objects and creates densely filled
pages with one unfinished leaf and at most 35 references per tree level in RAM.
It preserves object IDs/generations, rebinds the image identity and checks
decoded CPU bytes independently before publication.

Rebuild is an explicit synchronous API, not automatic background maintenance.
The separate [staged API](STAGED_PAGED_REBUILD.md) now splits copying and complete
CPU verification into one-object opportunities without retiring the source writer.
It does not automatically schedule work or select/reclaim a volume.
It requires a new empty target and a current quiescent source. It never changes
the source or selects/replaces a user's volume. Partial targets survive failure;
they have no valid root until the entire output has been checked. An interrupted
final publication may leave a complete readable output, never a partial catalog.

### Resumable physical metadata inspection

The paired metadata walk can yield between pages, records and replica
segments. Its cursor retains the checked path and the next range using
weak references to the original backing and writer. The serialized owner
checks the exact in-memory checkpoint and image ownership before resuming.
The first turn checks both durable paged slots. After a yield, completion
checks them again before reporting the layout. A completed cursor can
confirm the same binding after a separate allocator step. A changed checkpoint,
replacement writer or additional image owner clears the cursor. Discard
the ranges collected from an invalidated walk.

A caller receives ranges in depth-first index order and retains the
accumulated coverage separately. Payloads stay unread. The diagnostic
provides no allocation or retirement authority.
[Bounded metadata census evidence](evidence/cloud-resumable-metadata-census-2026-12-04.json)

Writers on range-reclaimable backings register the immutable snapshots they
issue. The registration compares the complete paged checkpoint key to
distinguish current readers from readers of a superseded checkpoint.
Publication needs no walk over existing readers. The first snapshot of a
different checkpoint starts a new current count. An observation after
publication classifies previous registrations as older even before a new
snapshot opens.
Each snapshot releases its registration before it releases the backing
reference. The accounting record owns neither the writer nor the backing.
[Dense ownership evidence](evidence/cloud-dense-reader-ownership-2026-12-04.json)

## Packed rebuild accounting

A rebuild writes one contiguous payload stream, then packed index pages.
Capability 2 stores each payload bank alongside its independently checkable
peer. The index always has separate mirrored banks. Padding seals the end of
each region. Both payload copies still precede the index, and every child
index page precedes its parent in the respective copy. The existing object,
index and checkpoint frames carry all the required offsets and digests.
[Packed staged rebuild](STAGED_PAGED_REBUILD.md#work-phases)

At the same isolation unit `U`, let `N` be the checked object count and
`S` the sum of stored bytes in one copy. Payload space is the aligned
size of `S + 128*N`, doubled for mirrored payloads. The number of index
pages comes from the leaf capacity and each branch level rounded up to the
branch capacity. The index occupies twice the aligned sum of its 4,096-byte
pages. The two fixed root zones complete the occupied size.

`rebuilt_size` accepts a hypothetical sorted inventory and performs no
backing I/O. `rebuilt_size_after` reads changed paths and starts from the
checked root's count and stored-byte total. It preserves untouched encodings,
subtracts replaced or removed records, and charges additions at their
raw lengths. An identity-rebound object contributes zero encoded bytes to
the lower bound and up to its decoded length to the upper bound. These
bounds apply to preserving compaction at the same failure unit. Recompression
with a different codec policy requires measurement.

Separating even/odd mirror pairs from the breadth of the packed index removes
leaf-boundary padding as a dependency between unrelated records. The
application of separate data and metadata regions is local to FlitzFS's
copy-on-write rebuild and failure-unit geometry. Current format references
also place metadata after leading data, and the 2026 CloudTS work explores
separate metadata management in a different workload.
[Apache Parquet format](https://parquet.apache.org/docs/file-format/) ·
[RocksDB table format](https://github.com/facebook/rocksdb/wiki/Rocksdb-BlockBasedTable-Format) ·
[USENIX FAST 2026 CloudTS](https://www.usenix.org/conference/fast26/presentation/zhang-kai)

## Separate on-image capability

This is a new experimental storage encoding, not a product version bump.
Existing `.flfs`, object-root formats 1–3 and native namespace formats 1–7 remain
unchanged. Use `PagedObjectStoreSnapshot::open` explicitly; legacy readers do
not interpret these bytes as their old manifests.

All integers are little-endian; reserved bytes are zero. Integrity uses unkeyed
BLAKE3, not authentication, encryption or rollback protection.

In the legacy layout, two 4 KiB roots occupy separate 64 KiB zones at
offsets 0 and 65,536. Immutable records begin at 131,072. The root magic
is `FLTXPG01`. This table also defines the fields of the compact roots.

| Offset | Bytes | Field |
| ---: | ---: | --- |
| 0 | 8 | Magic |
| 8, 12 | 4 each | Capability, parity slot |
| 16, 24, 32 | 8 each | Publication generation, checkpoint generation, sealed end |
| 40 | 16 | Image identity |
| 56, 60 | 4 each | Metadata isolation unit, index page size |
| 64 | 112 | Root-page reference |
| 176 | 4 | Required features. Bit 0 allows codec 5 and bit 1 allows codec 6. Other bits are zero. |
| 180 | 3,884 | Zero |
| 4,064 | 32 | Digest of preceding root bytes |

A reference stores first/last key, object count, decoded/stored-byte sums,
primary/peer offsets and page generation at relative offsets 0..63 (eight
uint64 fields); height at 64 (uint32), zero at 68..79 and digest at 80..111.
Parent/child height, allocation order, generation, key intervals, aggregate
sums and checked address arithmetic are validated before traversal.

Pages use `FLTXPGN1`, capability 1, height, generation, image identity and entry
count in a 64-byte header. Their final 32 bytes contain the digest. Leaves have
64-byte descriptors: object ID, generation and offset (uint64), logical/stored
lengths (uint32), stored-record digest (32 bytes). Branches contain references.
Unused bytes are zero. Object records use the existing 128-byte `FLTXDAT1`
header and independent CPU raw/zero/pattern/optional Zstd/LZ4 codec contracts.

### Experimental cold byte planes

These codecs require mirrored image records and CPU Zstandard. Both
intact roots must agree on the required features. Readers that implement
only codec 5 reject images that declare bit 1. The current reader accepts
older images, including ones that declare only bit 0.

Codec 5 begins with `01 04 18 00` and codec 6 begins with `01 04 18 01`.
Each envelope contains one canonical checksummed, dictionary-free
Zstandard frame. The decoded frame begins with the 24-byte `FLTXPE01`
native extent prefix. Its remaining 4 to 65,536 bytes hold four equal
byte planes followed by any incomplete final word.

Codec 6 stores each plane byte as its difference from the preceding
byte modulo 256. The first byte of each plane uses a zero predictor.
The CPU decoder reconstructs each plane by cumulative addition modulo
256, interleaves the planes and copies the trailing bytes in their
original order. Both codecs check the reconstructed record digest.
A range read needs at most one such extent per reference.

An explicit cold-compaction option compares both transforms with the
ordinary funded Zstandard presets. The selected bytes must independently
decode to the original record. Staged rebuild binds the feature before
writing its checked roots. Publication requires a smaller verified
image, with the prior generation preserved through the selector barriers.
Ordinary writes retain their current encoders. A full CPU reencode with
the ordinary policy can export the same file bytes in an unflagged image.
[Windows cut and size evidence](evidence/windows-native-byte-plane-2026-11-26.json) ·
[Delta-plane Windows verification](evidence/windows-cold-delta-planes-2026-11-26.json)

### Compact mirrored roots

New indexed Windows memory volumes request compact image roots alongside
their compact external selector. Each root retains its 4 KiB encoding and
occupies a separate provider-qualified failure unit. For narrower
qualified units the root magic is `FLTXPG02`, the first root starts
at zero, the second starts at the stored isolation unit, and data starts
at twice that unit. This encoding uses mirrored capabilities 2 and 3.
Supported compact isolation units are 4, 8, 16 and 32 KiB. A 64 KiB unit
uses the legacy spacing and magic.

An intact root at zero names the spacing to check for its peer. If that
root is unavailable, the reader checks the bounded set of legal second
slots. It requires an exact root marker, checksum, slot and geometry
before following the selected tree. Multiple plausible surviving
second slots cause a refusal. Both intact peers must agree on layout,
identity and the bound checkpoint history. Ordinary data at other
offsets has no authority to change the selected image.

Writable recovery requires the backing's failure unit to fit the
published isolation unit. A rebuild into a new ordinary image preserves
compact roots where the qualified target geometry permits. Rebuilding
to a 64 KiB unit or staging a folded sealed image uses the legacy
spacing required by those layouts. For a folded candidate, reserve the
additional legacy prefix before applying the workspace folding ratio.
Placement, capacity, rebuild estimates and obsolete-byte accounting
use the actual target geometry.
[Selector format](VOLUME_HEAD.md#compact-external-encoding) ·
[Mirrored storage qualification](evidence/windows-compact-paged-roots-2026-11-25.json)

### Compact coherence catalog pages

New coherence catalogs have 1,024-byte index pages under capability 1.
Existing 4,096-byte catalogs keep their geometry when reopened, appended or
rebuilt. The standalone store and file-data images create 4,096-byte index
pages. Both catalog geometries use 4,096-byte commit records, with offset 60
identifying the index page size. Both intact commit records must agree on it.
Filtered compaction of a compact catalog can choose a denser 4,096-byte
replacement using its measured retained inventory.

The compact tree uses the same page header, leaf descriptors and full digest.
Each 88-byte branch reference contains first key, last key, object count,
decoded bytes, stored bytes, primary offset and generation, in that order, as
seven uint64 values. Bytes 56–87 hold the full page digest. The reader derives
the peer offset from the primary offset plus the isolation unit and the child
height from the parent height minus one. The root-page reference in the
commit record retains its 112-byte layout. The reader verifies the resulting
references and the complete metadata checksums.

During a compact-tree update, consecutive siblings that already need
replacement contribute their entries or child references to one run. The
writer splits the run into pages before assigning its addresses. Unaffected
siblings retain their original checked references. Work is bounded by the
admitted transaction and one sibling run at each depth. A commit seals its
new banks before replacing the root pair, which keeps old snapshots readable.
[Measured catalog costs](evidence/indexed-coherence-compact-pages-2026-11-21.json)

## Publication and recovery

The qualified backend failure unit must be a supported power of two in
512..65,536 bytes with meaningful successful flushes. The persisted metadata
isolation unit is the larger of 4,096 and that declared unit. This is an explicit
backend assumption, not device attestation. Read [the failure model](PERSISTENCE_MODEL.md).

Metadata copies occupy different isolation units. For a unit larger than a page,
the allocator packs pages into a primary unit and their peers into the following
unit. A transaction seals both units; later writes never reuse acknowledged
padding. This avoids spending two entire large failure units per page during
ordinary path updates. Streaming rebuild packs consecutive pages into the same
paired banks and seals the suffix when its target tree is complete.
Page writes initialize only alignment gaps and the unused suffix of the final
replica banks with zeros. Complete page buffers initialize their own ranges.
This avoids duplicate backing writes without changing page placement, the on-image
format, occupied bytes or the flush and root publication protocol.
In the focused mirrored 4 KiB-unit fixture, backing writes fell from 32 KiB to
24 KiB for the same 16 KiB append and two 4 KiB root updates. Tests also covered
64 KiB units, multi-bank updates, exact recovery and modeled interruption.
[Source-bound checks](evidence/paged-write-accounting-2026-11-17.json).

Publication flushes appended dependencies, publishes root G+1 and flushes,
then publishes root G+2 in the other root zone and flushes. Both roots name the
same object set. A failed operation permanently fences its writer; recovery may
select complete old or new state. It never silently substitutes an older root
when a selected intact root names damaged descendants. Old snapshots retain
immutable references. The writer lease is shared with the flat store API.

Opening checks roots and the root page, then validates descendants/payloads on
access; unlike the legacy eager reader, it does not scan the whole inventory.
`verify_all()` performs an explicit full CPU scrub. Single metadata-copy loss
can recover through its bound peer and is reported as degradation. Metadata
reads check both copies. An exact match shares the first verified digest and
a differing copy receives its own check. Root-only
repair follows a fully verified, identity/generation-leased resume; orphan tails
are fenced and retained. Damaged descendant metadata refuses in-place writable
resume. A streaming rebuild can recover its surviving peers into a new image.
Mirrored payloads in capability 2 can supply verified bytes for an append-only
repair. Healthy source and snapshot references stay usable through the existing
checkpoint protocol. [Mirrored payload repair](MIRRORED_PAYLOADS.md#automatic-repair-after-a-verified-read)

The indexed shadow comparison uses the existing copy-on-write tree
difference. For two roots on the same mirrored backing, identical child
references reuse the prior audit. Changed records receive fresh checks
of both replicas and decoded bytes. Traversal and record-work grants
bound the comparison. The observation is available in memory for the
native ownership check.
[Indexed shadow comparison](INDEXED_NATIVE_VOLUME.md#compare-ownership-across-changed-generations)

Rebuild now refuses newly written degraded metadata before publication and
independently reparses/scrubs the completed root pair before returning success.
The [native maintenance regression](NATIVE_PAGED_MAINTENANCE.md) exercises both
root-slot and metadata-primary readback corruption. This is a verification fix,
not new payload redundancy or physical durability evidence.

Short object records read their header and stored payload together. Reads that
cross the replica layout's failure-unit boundary follow the same separate
bank segments. The full audit and post-fence mirror pass compare the complete
stored frames from both banks, including short single records. Identical frames
share a header and stored digest check. A mismatch falls back to independent
replica validation. The leaf traversal checks the root once, and an empty tree
verifies its root directly.

A matched Linux memory audit of 16,384 interleaved short records took a median
13.7 ms of process CPU time, down from 20.2 ms. Both arms read back every object,
reported damage on either replica, and issued zero writes and flushes.
[Short-record audit profile](evidence/cloud-paged-short-audit-2026-12-01.json)

A later comparison used 512 mirrored 64 KiB records. Bulk byte comparison
and shared metadata verification reduced median CPU time from 27.9 ms to
18.6 ms with equal backing reads and exact readback in both arms.
[Bulk replica audit profile](evidence/cloud-paged-replica-bytes-2026-12-01.json)

The 16,384-file indexed fixture used 186,089 backing reads per healthy reopen,
down from 350,772. It checked 76,462,421 backing bytes, flushed the image and
selector once each, and performed zero backing writes in both arms.
The compressed 2,640-file CPython source-tree fixture used 47,216 reads,
down from 72,529, with the same 59,863,717 bytes and exact CPU readback.
The full inventory walk still determines how startup scales.
[Matched reopen evidence](evidence/indexed-record-read-coalescing-2026-11-23.json)

## Executed scope and next integration

[Source-bound local evidence](evidence/local-paged-store-2026-11-15.json) records
raw-only Windows Release and AddressSanitizer checks, deterministic oracle,
malformed-input rejection, modeled write/barrier failures, metadata-unit loss,
streaming rebuild and a one-million-object experiment. These are memory-backed
storage tests, not mounted Windows qualification, real power cuts, a general
compression ratio or a filesystem/GPU speed claim. Tiny records intentionally
make metadata/history overhead visible.

The native backend bridge uses the existing namespace formats 1..7 and the same
Stage, mutation, metadata, sharing, session and CPU validation code. A NEW empty
paged store starts at publication generation 2; native initialization publishes
the root inode normally. Resume requires a recovered exclusive paged writer;
pending/unlinked state still requires explicit retired-context recovery. A real
`flush_checkpoint()` checks roots, backend contract and unchanged extent before
and after the barrier without publishing or rewriting records. Native Flush
retains its own pre/post namespace verification.

Flat volume-head and staged recompression APIs explicitly reject paged sources
before target writes. Generic paged rebuilding changes only store identity.
The separate [native maintenance path](NATIVE_PAGED_MAINTENANCE.md) now rebinds
the native root as well and retains layout/object generations during verified
compaction or recompression. It does not change any existing wire encoding or
implement active-volume handoff, legacy migration or an automatic scheduler.

The explicit inode-record layout is the first metadata persistence step. Finish
ordered name/extent indexes, bounded native residency and atomic multi-index
publication while preserving namespace/security/open-handle semantics;
add explicit old-format migration, resumable scan cursors and bounded caches.
Automatic reclaim/rebuild scheduling, concurrent reader retirement and data
redundancy remain required. Do not relax the flat namespace limits and call
that integration complete.

Current primary-source review used SQLite's
[12 November 2026 source revision](https://github.com/sqlite/sqlite/blob/b4b5ba2afb750999741ebd658d926af2cca3fe64/src/btreeInt.h)
for paged ordered lookup and finite cursor depth, and Linux Btrfs's
[9 November 2026 tree-checker revision](https://github.com/torvalds/linux/blob/a1250669825f96ecc7045ab1b10cdc3d8832339d/fs/btrfs/tree-checker.c)
for strict structural rejection. These informed engineering checks; they do not
prove this independent implementation correct or establish novel compression.
Exact native API/source captures and digests are retained with the evidence.

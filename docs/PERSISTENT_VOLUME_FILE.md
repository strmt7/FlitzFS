# Indexed volume files

[Managed paged volumes](MANAGED_PAGED_VOLUMES.md) · [Windows memory volumes](WINDOWS_MEMORY_VOLUME_FACTORY.md)

## File layout

A volume file carries an indexed filesystem and its durable selector and
funded advice on one exclusively owned stream. The regions are aligned to the
existing 64 KiB failure-unit ceiling.

| Offset | Region | Extent |
| --- | --- | --- |
| 0 | Paired native volume head | 128 KiB |
| 128 KiB | Paired funded optimization records | 128 KiB |
| 256 KiB | Selected indexed data image | Current file extent minus 256 KiB |

The current [logical file geometry](../src/native_volume_file_geometry.hpp)
separates actual selector extent, its fixed logical reservation, advice
offset, minimum inner image-root region, paired ranges and catalog capacity.
The [paged root geometry](../src/paged_root_geometry.hpp) independently
binds root peer offsets and extent to the persisted inner layout; folded
workspaces retain their fixed legacy root region. The current logical
offsets, capacity rules and supported serialized formats do not change.
A shorter experimental selector must not silently move advice or define
the minimum inner root extent.
[Geometry qualification](evidence/cloud-native-volume-geometry-2026-12-06.json)

The linear layout has a capability-3 head at epoch 1 and one append stream.
The head declares the volume and image identities and the indexed capacity.
Each bounded metadata region and the growing image have disjoint write
limits. File creation commits only the bytes used by initialization.
Creation publishes the image before the paired selector. Missing or
damaged advice leaves the data image usable.

### Recover files with the CPU diagnostics

The `flitzfs` executable can verify a closed indexed volume file, list a
directory, and recover a file through the independent CPU reader.

```sh
flitzfs volume-verify "work.flitzfs"
flitzfs volume-list "work.flitzfs" "docs"
flitzfs volume-extract "work.flitzfs" "docs/report.pdf" "recovered-report.pdf"
```

Verification checks the selected image and reports degraded protection when
one surviving selector or image replica makes recovery possible. The reader
recognizes linear, paired, packed and sealed selections. Use an unmounted
volume or a stable copy. Linux file locking coordinates with writers that use
the same lock.

For packed volumes, `volume-verify` reports `Packed allocation settled` or
`Packed allocation recovery pending`. A missing or older allocation metadata
peer or an unfinished relocation produces the pending status. Writable
reopen verifies and repairs the allocation metadata before admitting writes.
[Packed allocation inspection evidence](evidence/cloud-native-packed-allocation-health-2026-12-01.json)

Ordinary extraction audits the selected image before copying. If a
full-image check encounters damage outside the file you need, an
explicit selected-file recovery checks the selector, requested path and
every dependency needed to produce that file.

```sh
flitzfs volume-salvage "work.flitzfs" "docs/report.pdf" "salvaged-report.pdf"
```

To export a known readable portion, pass a zero-based byte offset and a
positive byte length. The entire requested range must fit inside the
file. Output byte zero corresponds to the requested offset.

```sh
flitzfs volume-salvage "work.flitzfs" "docs/report.pdf" "report-suffix.bin" \
  --range 4194304 65536
```

Both export commands check space before creating the destination
exclusively and copy at most 4 MiB at a time. They keep the original
input handle through the destination flush and recheck the selected
checkpoint and any packed allocation map before reporting success.
The default output limit is 256 MiB. Use `--max-mib` with a value
from 1 to 4096 to set another limit. For a range export, the limit applies
to the requested length.
[CPU recovery qualification](evidence/cloud-native-volume-recovery-cli-2026-12-01.json) ·
[Selected-file recovery evidence](evidence/cloud-selected-file-recovery-2026-12-02.json)

If a read, write, final flush or source recheck fails after opening the
new destination, the command returns failure, identifies the retained
output as incomplete and reports the bytes written before the error.
When a salvage read fails on damaged data, the command probes smaller
ranges that end at native extent boundaries. It retains the contiguous
verified prefix from the requested offset, which can include a partial
first extent. It flushes those bytes, rechecks the source and reports
failure at the unreadable range. The 4 MiB read limit bounds this search
to six additional reads.
Use a new path when retrying.
[Output failure evidence](evidence/cloud-native-partial-output-2026-12-01.json)
[Damaged-chunk prefix evidence](evidence/cloud-salvage-range-prefix-2026-12-03.json)
[Selected range evidence](evidence/cloud-selected-range-recovery-2026-12-04.json)

If the file depends on a mirrored compression base, either surviving copy
can satisfy that dependency. Loss of both copies can affect more than one
file. In the CPU replay, ordinary extraction refused before creating a
destination. Selected-file recovery retained its verified 4 MiB prefix,
reported failure at the next read, and recovered an unrelated file in full.
[Shared dependency recovery evidence](evidence/cloud-shared-file-recovery-2026-12-03.json)

Sealed bases can recover a lost data unit from the stripe's checked parity.
If the data unit and parity are both lost, any payload that shares the lost
unit can become unreadable. In the 4 KiB replay, sharing the lost unit
prevented salvage from writing even the first chunk. With the prefix in
the writable tail, salvage retained 4 MiB before encountering the lost
base. Unrelated files with readable dependencies could still be recovered.
[Sealed dependency recovery evidence](evidence/cloud-sealed-shared-file-recovery-2026-12-03.json)

### Mounted publication and process recovery

An ordinary indexed write flushes the appended image data, then writes and
flushes each of the two paged roots. The mounted publication probe pauses
an 8 KiB Windows write at three observed boundaries. The client still holds
its handle and `GetOverlappedResult` reports a pending request when the
supervisor terminates the writer. The client then receives
`ERROR_OPERATION_ABORTED`.

| Boundary reached | Independent CPU recovery in both guest trials |
| --- | --- |
| Before the appended data flush | Previous file bytes and inode |
| After the first paged root flush | Complete replacement bytes and the same inode |
| After the second paged root flush | Complete replacement bytes and the same inode |

Each case preserved the separately acknowledged witness and continued writing
after a fresh writable mount. The optional `flitzfs_write_probe`
`--run-publication-cuts` mode runs these checks in the disposable Windows
Sandbox fixture. Physical power-loss qualification remains a separate gate.
[Mounted publication evidence](evidence/windows11-inflight-publication-cuts-2026-11-21.json)

### Paired sparse image ranges

A qualified range provider can create a paired volume with two aligned
image ranges of the same declared capacity. Capability 4 contains the
image pair. Capability 5 adds reserved catalog ranges. Capabilities 6–9
bind a sealed selection within those respective range layouts. The head and advice
retain the positions above. If the image capacity is C, the first image
range begins at 256 KiB, and the second begins at 256 KiB + C. Odd epochs
select the first range and even epochs select the second. The indexed
object and file record encodings are shared by both layouts.

### Reserved coherence catalog ranges

When a new paired volume has room for a catalog, the head records capability
5. The two catalog ranges follow the two image ranges. Each is sized to
one thirty-second of C, rounded down to 64 KiB and limited by the remaining
file address space. The minimum includes two roots and room for an initial
and an incremental allocation at the largest supported failure unit.
Range providers leave unused slots unallocated until the funded scanner writes them. New readers
also support capability 4 and the linear layout.

The saved backing identity identifies the slot through its last byte's low
bit. The first eight bytes carry the advisory journal sequence checked when
the range was reserved. A paid journal publication advances that sequence
before any candidate writes. The catalog and its typed root verify the full
backing, volume and image identities on reopen.

The inactive range remains allocated while a staged writer or a reader
pins it. Retirement takes a separate idle opportunity. It checks that both
advice slots carry the cached sequence and selection, then reclaims at most
4 MiB from a single unselected catalog range. A failed retirement waits for
fresh verified journal activity. A journal awaiting repair permits file
I/O and holds both catalog ranges. The independent CPU data reader opens
the selected filesystem using its authoritative head and image.
[Catalog selector](OPTIMIZATION_STATE.md#identified-catalog-selection) ·
[Managed range validation](evidence/managed-coherence-catalog-ranges-2026-11-21.json)

### Packed allocation on ordinary files

`NativeVolumeFile::create_dense` opens a new, qualified ordinary backing with
an explicit physical limit. The existing CPU inspection and writable reopen
paths recognize its envelope. The envelope maps the same virtual head,
advice, image and catalog ranges into one file without allocating the gaps
between them. The inner head continues to bind the data image and its
checkpoint. Linear and sparse files retain their existing encodings.

The outer format uses little-endian integers and the existing 64 KiB commit
unit. Unassigned virtual units read as zero within the visible extent. Two
physical units separate the first group's data from its directory peers,
and two anchor units precede that group. Each group has room for 4,091 data
units. Physical groups start at ordinals `2 + group * 4,093`. The first two
units of each group carry its directory peers. Only the leading record of
each metadata unit is significant.

The current-format placement arithmetic is centralized in the internal
[dense allocation placement contract](../src/dense_allocation_placement.hpp).
Physical ordinals, byte offsets of the separate anchor/directory peers,
complete payload capacity, cross-group run limits and directory-pair
tail retention are now distinct operations. This is a source-only
refactor: the same 4,091-slot geometry and serialized fields are used.
The candidate compact first-group geometry remains a separate research
proposal, not a supported writer mode.
[Placement review](evidence/cloud-dense-allocation-placement-2026-12-06.json) ·
[Native 294-test placement qualification](evidence/cloud-small-dense-lineages-2026-12-06.json) ·
[Small dense control plan](architecture/SMALL_DENSE_CONTROL_PLACEMENT_2026-12-06.md)

| Record | Fields in order |
| --- | --- |
| Anchor | Eight-byte `FLTDENS1` magic, 32-bit version 1, zero 32-bit reserved field, 64-bit virtual and physical byte limits, 16-byte volume identity, 32-byte digest |
| Directory | Eight-byte `FLTDIR01` magic, 32-bit version 1, 32-bit run count, 64-bit group ordinal, 64-bit generation, 16-byte volume identity, 32-byte digest, run records |
| Directory run | 64-bit virtual unit ordinal, 32-bit offset in the group's payload units, 32-bit unit count |

The digest covers the first 48 bytes and the run records. Directory runs
sort by physical offset and merge when both coordinates are contiguous.
The reader checks the actual physical extent and the virtual limit, rejects
overlapping owners and requires the envelope identity and virtual geometry to
agree with the selected filesystem. The versioned envelope requires a reader
that implements it.

```mermaid
flowchart LR
    W[Write candidate data] --> D[Flush data]
    D --> P[Write and flush first directory peer]
    P --> M[Write and flush second directory peer]
    M --> A[Read back changed ownership]
    A --> C[Publish inner filesystem checkpoint]
    C --> R[Wait for both selectors and old readers]
    R --> T[Retire inactive virtual ranges]
    T --> F[Flush both directory peers]
    F --> V[Read back allocation peers]
    V --> U[Reuse the retired physical units]
```

Creation reads both anchors after their first flush. A newly reached group
has two flushed and verified empty directories before its first data write.
After a directory update, the owner verifies both changed copies and the
anchors before a filesystem checkpoint can acknowledge the new owners.
One valid directory can recover an interrupted peer update.
When intact peers differ by one generation, recovery follows the newer
directory. Same-generation disagreements and data groups without an intact
directory stop reopen. Writable recovery stabilizes known peers before
mapping changes or physical reuse. An uncertain storage operation fences the
writer until reopen.

A Linux memory trial changed one allocator peer when creating an empty
backing, preparing its first group or publishing a new owner. All ten
attempts refused the changed allocation. Fresh owners repaired the peers
and continued writing. On healthy controls the checks added 160 backing
read bytes during creation, 320 for the initial empty group and 384 for a
two-run directory update. Flush and write counts stayed the same.
[Allocation publication evidence](evidence/cloud-dense-allocation-publication-2026-12-01.json)

Packed writable reopen binds the physical extent, both anchors, and the
verified directory peers before the first file flush. It reads them again
after that flush before repairing any peer or changing allocation. Repaired
peers are read back before writes can use the recovered map. Each managed
startup flush checks the settled allocation against the physical records.
An allocator failure during advisory binding also prevents writable admission
because that journal shares the packed backing.

On a clean managed reopen, the allocator's first physical flush can also
serve the image fence in the same call. The backing still verifies the
settled allocation before proceeding to the selector and advisory fences.
A reopen that repairs an allocator peer keeps its repair flushes and
readback. In the 4 KiB and 64 KiB CPU models, this path reduced healthy reopen
from four physical flushes to three with the same backing reads and no
backing writes. Each remaining fence refused a changed peer, and a fresh
writer repaired it in five physical flushes after independent CPU recovery.
[Clean reopen and repair comparison](evidence/cloud-dense-clean-reopen-fence-reuse-2026-12-05.json)

The allocator reads each directory peer separately and shares the checksum
and ownership decode when the records match byte for byte. Across three
four-group RAM fixtures with different fragmentation, median CPU time for
the allocator reopen fell 15–28%. Each run kept the same backing reads and
fences and checked live bytes and holes through an independent reader.
[Matched directory reopen measurements](evidence/cloud-dense-directory-peers-2026-12-01.json)

A Linux memory-backed trial damaged each anchor and first-group directory
peer after each of four startup flushes. All 16 attempts refused writable
admission before a backing write. Independent CPU readers recovered the
acknowledged payload, and a fresh writer repaired each degraded pair.
The healthy control read 1,664 additional backing bytes and kept the same
four flushes and zero writes.
[Allocation fence evidence](evidence/cloud-dense-reopen-fences-2026-12-01.json)

After both directory fences for retirement, the owner reads the backing
extent, both anchors and the changed directory pairs before admitting reuse.
This also applies when a foreground write first has to settle a pending
release. Failure fences the owner and leaves the surviving records available
for independent CPU recovery.

A Linux memory-backed trial kept a reader on the previous image through a
selector switch. Retirement issued no writes or flushes while the reader
held the pin.
After the reader released it, a damaged directory stopped retirement and a
subsequent foreground write. Four direct allocation trials each damaged a
different anchor or directory peer and stopped before the replacement data
write. Fresh owners repaired and reused the released range with its neighbors
intact. Healthy clean retirement still used two flushes.
[Retirement fence evidence](evidence/cloud-dense-retirement-fences-2026-12-01.json)

The outer file provider replaces its growth admission on every successful
request. The packed allocator retains the latest granted physical extent.
A later write that crosses it obtains a fresh grant before modifying the
backing. This covers smaller maintenance admissions after a larger
reservation or a tail release.
[Replacement admission and reopening evidence](evidence/windows-packed-admission-and-sealing-2026-11-25.json)

Compact directory runs limit metadata traffic for contiguous allocations.
Reopen currently scans the directories and builds an in-memory run index.
Freed interior units are available to the volume after publication.
The qualified Explorer helper can create a packed file and reopen either
profile. The planner fits both image ranges, the catalog and the outer
allocation metadata to the same available physical extent. Once the file is
exclusively open, its actual sparse attribute determines which physical
allocation operation the backing can offer.
[Mounted helper and sparse compatibility evidence](evidence/windows-packed-explorer-2026-11-23.json)

The in-memory tests recovered the acknowledged filesystem through 696
interruptions spanning candidate writes, selector publication and retired
ownership. Each case reopened independently and then accepted a new
write. The ordinary NTFS guest fixture retained a file length of 1,114,112
bytes through two rotations and verified the selected data with the CPU reader.
[Dense backing evidence](evidence/dense-volume-backing-2026-11-23.json)

#### Releasing space to the outer filesystem

The session reports its confirmed file length, mapped payload, reusable
interior units and immediately releasable suffix. The Windows provider
samples allocated bytes on the same exclusive file handle. That field
stays unknown when the provider cannot confirm the sample.

The idle owner can move live tail units into a lower hole in the same
allocation group. It copies the bytes, flushes them and verifies exact
CPU readback. Each copy of the updated directory is then written and
flushed independently. The owner checks the first copy before replacing
the second, then reads both copies and the anchors before switching the
inverse index under the reader lock. Readers use the original location
until the switch. An active snapshot retains the same virtual offsets and
byte contents.
Recovery follows the valid newer directory while both physical locations
still exist.

A later admitted step checks the retired suffix against the settled
ownership map and its pinned provider. The ordinary-file provider must
explicitly qualify prefix-preserving shortening. The Windows path confirms
the new EOF and releases any remaining allocation beyond it through the
same handle. The step flushes and confirms the new file extent before
allowing fresh growth. Empty suffix directories may be dropped together.
An uncertain write, readback or shortening fences the writer and keeps
the selected bytes available for independent recovery within the provider
contract.
[Windows EOF operation](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-fsa/5555bcb6-bc29-4f8a-900c-e469b792faab) ·
[Windows allocation operation](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-fscc/0201c69b-50db-412d-bab3-dd97aeede13b)

Packed range retirement can remove directory mappings immediately after
the last successful backing flush. With no intervening writes, it
publishes the two directory copies with one flush each. Pending writes
still require a leading data flush. Reuse waits for both directory copies,
and writable reopen retains its initial backing fence. The backing model
checks these boundaries and independently verifies the retained bytes.
[Packed retirement evidence](evidence/windows-packed-retirement-flushes-2026-11-25.json)

Retirement of an unpinned packed data image can remove a whole
contiguous mapped run in one step. That run belongs to one physical
directory. The range stays inside the inactive image, and the owner
checks the current selector before each release. The ordinary byte
quantum covers short trailing runs and still governs sparse, scratch
and advisory retirement.

After a retirement, relocation or truncation exposes a free suffix,
the controller can offer a truncate-only step within the remaining
observation. It checks durable selection, settled allocation, memory,
backing time and foreground activity before doing the work. A live
copy or move recovery still needs a fresh observation.
[Handoff and mounted evidence](evidence/windows-packed-tail-handoff-2026-11-25.json)

The NTFS guest verified a reduction from 1,900,544 to 720,896 allocated
bytes. The file retained its held snapshot and independently reopened
with the CPU reader. The storage model exercised 27 interruptions across
copy, directory publication and shortening.
[Dense tail evidence](evidence/dense-tail-reclamation-2026-11-23.json)

#### Moving live data across allocation groups

An earlier free range can receive the last live units of a later group.
The owner copies and verifies up to one store transaction of bytes during
an admitted idle opportunity. It flushes and checks both anchors with the
relocation intent before changing either directory. It then settles the
destination directory pair, the source directory pair and the cleared
anchor pair. The owner checks the affected directories before clearing the
intent and again after the anchor fences.
The inverse mapping switches after readers using the old location drain.
A separate admitted operation can shorten the now-unused suffix.
[Write-ahead ordering and roll-forward recovery](https://www.postgresql.org/docs/current/wal-intro.html)

The first cross-group move upgrades the anchors to version 2. The base
record keeps the existing fields and uses the former reserved field for
the 248-byte extension length. Its original digest covers the 48-byte
prefix, so an earlier reader sees the intact new version and refuses the
file before writing. The current reader also reads original version-1
volumes. The directory geometry and lower record format are unchanged.

A matched replay ran the pre-version-2 and current allocators through 96
opens at 4 KiB and 64 KiB. It covered the first durable version-2 anchor,
an interrupted extension, settled relocation, loss of a destination copy
and loss of both copies. Each open left the fixture bytes unchanged.
[Allocator format transition evidence](evidence/cloud-dense-format-transition-2026-12-01.json)

| Extension offset | Fields |
| --- | --- |
| 0 | 64-bit sequence. Odd sequences identify a move. Even sequences identify settled ownership. |
| 8 | 64-bit source, destination and virtual unit ordinals and 64-bit unit count |
| 40 | 64-bit source and destination directory generations before the move |
| 56 | 32-byte digest of the copied bytes |
| 88 | Four 32-byte directory digests, ordered source before, source after, destination before, destination after |
| 216 | 32-byte digest over the base record and preceding extension bytes |

Reopen selects the newer valid anchor and checks both affected directories
against the recorded states. It reconstructs the resulting mappings in
memory and verifies the copied bytes. When the destination fails
verification, a checked original can serve reads and repair the
destination. Writable recovery checks repaired peers and both directories
before it clears the intent and allows reuse. Ambiguous ownership,
unrelated directory content and loss of both copies stop the operation.

The storage model passed 126 move interruptions and 90 interruptions
while repairing a damaged destination. The ordinary NTFS fixture moved a
held image back into the first group and reduced allocation from
276,037,632 to 4,915,200 bytes. It independently reopened and durably
wrote again. These byte counts measure recovery of retired history.
[Cross-group evidence](evidence/dense-cross-group-2026-11-23.json)

A Linux memory model also changed one allocator peer after a successful
flush. Four same-group moves, 24 cross-group moves and six in-progress
recoveries stopped before releasing the original location. Independent
CPU readers recovered the exact bytes, and fresh writers repaired the
peer and continued. Healthy moves kept their flush counts.
[Relocation fence evidence](evidence/cloud-dense-relocation-fences-2026-12-01.json)

### Data image compaction and retirement

The WinFsp maintenance owner stages a candidate when measured obsolete
history justifies the copy and the host admits idle work. It verifies the
packed image incrementally and reconciles later commits from immutable
index checkpoints. The owner requires a smaller candidate that has verified
the current generation before publishing the two head records. The old image remains
allocated until both durable records select the new epoch and readers
release the old backing. Each retirement opportunity rechecks the
selector and retires up to 4 MiB from the inactive range.

An ordinary WinFsp context already holds an inode ID when Create or Open
returns. The paired-file reclaimer preserves that ID and the context phase
even before its first use. Close can still retire an unused context without a
cleanup mutation. Provisional overwrite, supersede and delete-on-close
contexts still defer handoff. Manual volume replacement requires adoption
before handoff. An engine snapshot pins the old image until it retires.
[WinFsp callback contract](https://winfsp.dev/apiref/) ·
[Mounted handoff evidence](evidence/windows-mounted-packed-handoff-2026-11-23.json)

After a restart, the verified object-tree totals also provide a conservative
estimate of reclaimable committed space. The estimate compares the selected
image extent with an upper bound for the packed image, including mirrored
records, index pages, padding and rebinding the namespace root. The
controller can qualify a rewrite from prior history on its next admitted
idle opportunity without new foreground writes. It measures the actual
replacement and checks retained readers before any retirement.
An advance without a new image identity can finish existing work and leave
eligible new compaction pending.
[Reopen and reclamation evidence](evidence/reopened-reclamation-2026-11-21.json)

After grouping, backfill and scheduled scrub work have yielded, a quiet
volume can also qualify on compression gains. A read-only screen tries
the cold encoder on evenly spaced live data ranks, at most one record
per step. It uses twice the bit width of the record count as its sample
size, up to the number of available records. Together the sampled records
must save at least one byte per 32 compared bytes, including headers.
Negative screens write neither the image nor the advisory area. The
same foreground workload cannot repeatedly reopen a screen within the
session.

A positive screen still needs source verification and a fresh idle
opportunity to reserve durable input credit. The reservation covers the
candidate with both payload copies, root rewrites, the two selector
records and the two advice records. Each settled input byte can fund
up to two bytes of that write bound. Both advice records must confirm
the charge before candidate writes begin. The attempt remains charged
after interruption. Candidate storage grows one admitted quantum at a
time. A later foreground commit cancels this optional
copy. Publication requires a complete independently verified image
with a smaller occupied extent. The ordinary reclamation path can
still reconcile foreground writes.
[Screened compaction evidence](evidence/screened-cold-compaction-2026-11-20.json)

The Windows owner waits on its existing activity event when readers still
pin the old range. Shared snapshots of the same image retain one backing
pin. Releasing the final reference drops that pin before signaling the
owner. Release performs no storage I/O. The owner still requires an admitted
idle opportunity and rechecks both durable selector records before touching
the inactive range. Foreground I/O can continue on the new image during
the wait.
[Reader release and recovery evidence](evidence/paired-range-reader-wake-2026-11-20.json)

After old-range retirement, the file owner can select eligible packed
backing release while optional cold compression waits behind due scrub,
directory backfill or queued group work. Settlement and selector checks
still run before each physical step. Existing priorities for repair and
active pinned work and the admitted idle quantum still apply. The SDK
fixture verifies foreground refusal, release with scrub due and subsequent
scrub progress. A signed WinFsp 2.2 NTFS fixture crossed the allocation
group boundary with a held reader, two upgraded anchors, independent CPU
reopen and a continued write.
[Mounted retirement evidence](evidence/windows-mounted-packed-retirement-2026-11-23.json)

An explicit `release_backing` step with an empty identity source can
relocate eligible dense tail units and shorten the file after inactive
range retirement, even when the active image has enough obsolete data
for a new copy. The release step keeps the current selector and its
backing checks. Callers that supply an identity still give pending image
work priority over tail relocation.
[Matched compaction timing and release evidence](evidence/cloud-dense-reclaim-timing-2026-12-03.json)

`estimate_dense_reclaim` compares an in-place append with a preserved-encoding
copy. It reports separate peaks for a source held through the append and a
source retired before any subsequent writes. It takes a protected
append budget in bytes and combines the active append boundary, a conservative
copy size and the current dense allocation map. It reports image capacity
and the modeled backing-file ends separately. The estimate uses no provider
reads, writes, fences or capacity admission. It is available for a settled
raw indexed image with matching target geometry and an empty alternate range.
For a planned release after some writes, also estimate the protected append
through that point with the source retained. Use the larger of that peak and
the full-budget peak that allows retirement. Both calculations charge the
complete copy while the source is still allocated and use the current EOF as
a floor. Assume the foreground stays quiet during the copy. The provider
still checks its current capacity whenever an operation needs to grow the file.
[Reclamation estimate](evidence/cloud-dense-reclaim-estimate-2026-12-03.json) ·
[Fragmented backing and reader release](evidence/cloud-dense-reclaim-fragmented-2026-12-03.json)

The budgeted overload counts allocation runs against one caller-supplied
limit for the source and any deferred append range. Each query also performs
a fixed number of tree lookups and boundary probes. When either count needs
more visits, the whole estimate is empty. A complete estimate can still have
an empty backing bound for a schedule that exceeds its modeled capacity.
[Budgeted reclamation estimate evidence](evidence/cloud-dense-reclaim-budget-2026-12-03.json)

`advise_dense_reclaim` combines the estimates with a supplied current
provider ceiling and an optional protected append prefix before reader
release. It attaches the choice to the current image and generation.
An unfinished count or missing provider observation yields `unavailable`.
The shadow policy prefers appending when the burst fits in place. It
selects copying when only that schedule fits, and reports pressure when
neither modeled bound fits. The provider admits the actual write.
[Shadow reclamation decisions and replay](evidence/cloud-dense-reclaim-shadow-2026-12-03.json)

`estimate_dense_interior_reclaim` is a read-only comparison point for a
settled, ordinary mirrored dense image. It runs on the serialized session
owner and binds each observation to the image identity, outer selector epoch
and paged generation. A supplied old source is checked before backing reads.
The walk requires paired selectors and roots, an empty spare image and the
known session and writer image owners. A retained current or older snapshot
defers the walk before metadata reads.

The query inventories checked index pages and the addresses of their encoded
records. It protects both replica streams, both paged root slots and the
last window needed to preserve the published image extent. It excludes any
trailing allocation left beyond that end after reopen. Its shared budget
covers root and selector checks, visited pages, records, replica segments,
candidate ranges and allocation runs. An incomplete walk yields no estimate.
The quote merges adjacent protected windows as the index walk emits them.
It reads metadata without decoding payloads or querying free disk capacity.
It reports current EOF, mapped bytes in candidate gaps and the modeled
minimum EOF after retiring those gaps and fully packing the remaining map.
The estimate grants no write authority. A later call resamples the map even
when the source identifiers still match.
[Live quote and retirement replay](evidence/cloud-dense-live-interior-quote-2026-12-04.json)

The allocator can also count ordered, disjoint candidate ranges across
multiple turns. The cursor owns the ranges and records its next logical
address, with one work unit per range and overlapping map run. It holds no
backing reference that extends ownership. The suspended count is bound to
the current allocator instance and its in-memory membership revision. A
settled removal or claim invalidates it even when the total number of
mapped slots is unchanged. The final estimate reads current EOF, so a
physical tail truncation can change that field while the logical count
remains valid. The allocator walk issues no provider I/O.
[Resumable allocator evidence](evidence/cloud-resumable-dense-quote-2026-12-04.json)

`advance_dense_interior_reclaim` combines the checked metadata and allocator
cursors on the serialized volume owner. The caller retains a movable scan and
sets a work allowance and a live interval limit for each turn. The scan
coalesces protected windows, then charges each coalesced interval as it forms
the ordered candidate gaps. It retains neither the active image nor the
allocator. Stale source identity, a changed epoch, a replacement image owner,
a reader outside the chosen policy or a lower workspace limit can discard
partial progress.

Pending turns expose progress only. Completion reprices the current map and
confirms both paged root slots and both outer selectors in the same turn.
That final check needs nine work units. A completed scan with no mapped gaps
has an empty estimate. The synchronous one-call quote remains available.
[Resumable live quote evidence](evidence/cloud-live-resumable-quote-2026-12-04.json)

`observe_dense_reader_ownership` reports the selected image, epoch and paged
generation together with its registered current and earlier readers. It
also flags additional owners that the registered readers and managed aliases
do not explain. This observation reads no backing data. A reader of an
image previously selected by another epoch continues to hold that image
through the existing inactive-range ownership contract.
[Dense ownership evidence](evidence/cloud-dense-reader-ownership-2026-12-04.json)

The bounded quote accepts an explicit `current_checkpoint` reader policy.
The quote may continue when every reader of the selected image is registered
to the full paged checkpoint it is inspecting. A new reader of that same
checkpoint may join between turns. Earlier readers and unexplained aliases
defer the scan before backing I/O. Both root checks still apply at completion.
The one-call quote and the WinFsp adapter use reader-free admission.
[Reader-aware quote evidence](evidence/cloud-dense-current-reader-quote-2026-12-04.json)

`advance_dense_interior_retirement` is the explicit mutating operation. It
uses the same bounded scan and exact-checkpoint reader policy. In its final
turn, the serialized owner confirms both selector copies and both paged root
copies, then passes the completed census directly to the allocator. The
allocator checks ownership revision, both allocation anchors and the affected
directory pair under its exclusive lock. With the default limit it retires
the first mapped unit in a protected-window gap. With an explicit unit
limit it can include further gaps from the same physical directory. The
caller bounds retained ranges, and a changed unit limit discards partial
work. The allocator verifies both directory copies after their separate
write fences. A completed batch makes measured bytes reusable at existing
EOF. Subsequent tail work can shorten the file separately. If the allocator
needs a fresh write grant, it requests the existing EOF during preflight.
The batch defers a removal that would traverse multiple empty trailing
directories.

An old or untracked reader, a stale census, an unsettled map or a failed
preflight defers the update. Failure after the update starts fences the
session for independent recovery. The explicit batch admits readers of the
exact current checkpoint. WinFsp continues to expose the read-only quote.
[Live retirement batch evidence](evidence/cloud-dense-live-retirement-batch-2026-12-04.json)
[Same-directory comparison](evidence/cloud-dense-grouped-retirement-2026-12-04.json)

Ordinary indexed namespace and file mutations that extend the append floor
return `NativeFsCommit::indexed_append`. Its `image` identifies the image
that committed the mutation. `protected_bytes` is the published end minus
the prior append floor. The `components` fields reconcile to that span.
`record_bytes` counts encoded record frames across both copies, including
those for inodes and namespace metadata. `index_page_bytes` counts the
two copies of new paged object index pages. `padding_bytes` counts the
remainder within the new span. Records and index pages can share a bank.
The same receipt counts distinct old leaves and index pages replaced,
and the number of new paged index pages, counting each pair once.
`name_index_record_bytes` is the portion of `record_bytes` used by the
native name index. The group retirement counts identify member references
and bases removed by the mutation.
Account for the two root writes and any retained recovery tail before the
floor separately. A metadata mutation can have its own sample, while a
verified no-op has an empty field.
The receipt describes an engine commit. File callback delivery, live provider
headroom and backing allocation are measured independently. Keep write history
scoped to the image identity and include the shape of the affected records when
using a sample to price future demand.
[Append growth replays](evidence/cloud-dense-reclaim-growth-2026-12-03.json) ·
[Physical record and page reconciliation](evidence/cloud-indexed-append-components-2026-12-03.json) ·
[Index path and dependency accounting](evidence/cloud-indexed-append-paths-2026-12-03.json)

When the final staged object keys and record lengths are known,
`PagedObjectStoreSnapshot::project_append` can price them before admission.
It returns the source image, generation and supplied append floor with
exact index page counts and a raw upper bound on the physical end. The
query visits checked index pages within the caller's budget. A zero or
exhausted budget yields no projection. Recheck the checkpoint and floor
before reusing the result. A compressed write can fit even when the
raw upper bound exceeds configured capacity.
[Staged append projection evidence](evidence/cloud-paged-append-projection-2026-12-03.json)

When image capacity or provider admission refuses a fully planned append,
the indexed write error carries `append_demand()`. It reports the source
image, storage generation, append floor and exact encoded image end for
that attempt. The floor and end are offsets inside the selected image.
When capacity fails during record placement, the existing
shortfall is a lower bound and the demand field is empty. A provider can
refuse the planned image end for reasons unrelated to its byte limit.
Check the append floor even when the image and generation still match.
In the 4 KiB RAM replay, reopen advanced the floor by 32 KiB at the same
checkpoint. Use the reported end as evidence for the exact attempt.
[Refused append and retry evidence](evidence/cloud-refused-append-demand-2026-12-04.json)

`NativeFileSession::estimate_refused_dense_append` prices that evidence
against the current settled dense map. It checks the image, storage
generation and append floor before counting runs from the region's
current end through the planned end. The estimate reports whether the
configured image can fit it and, if the configured backing can fit it,
the resulting file-end bound. The query makes no provider calls and can
price the active image while another image is pinned. A caller can pass a
separately obtained provider observation to price the minimum mapped bytes
that would need to retire. Compare that amount with the funded allowance
before offering a scan. The result uses the smaller of the configured
backing limit and the sampled ceiling, accounting for directory units and
any partial allocation unit. Zero means the modeled append fits already.
An unmatched EOF or an append that would exceed the available slots even
after full retirement yields an empty retirement estimate. This calculation
grants no reclamation or write authority. Reader ownership, actual eligible
units and fresh provider admission still govern the operation.
[In-place refusal estimate evidence](evidence/cloud-dense-refused-append-2026-12-04.json) ·
[Retirement shortfall evidence](evidence/cloud-dense-retirement-shortfall-2026-12-04.json)

`NativeFileSession::observe_dense_provider_space` samples disk headroom
separately on the serialized session owner. The Windows ordinary-file
provider checks EOF on its exclusive handle, queries free bytes available
to the caller on its pinned volume, subtracts the same reserve used at
write admission and caps the result at the provider's file limit. An
unavailable sample is empty when the reserve is already short, the EOF
differs or the backing lacks the capability. A sample with equal EOF and
provider ceiling means the provider's reported growth is zero. Volume
query failures and disconnected handles can raise an I/O error.

When comparing with `estimate_refused_dense_append`, confirm both results
refer to the same EOF and use the same serialized session state. A bound
above the observed ceiling identifies disk pressure. A bound within the
ceiling still needs write admission because free bytes and memory can
change before the retry. The sample makes no changes to the backing or
published checkpoint.
[Provider headroom replay](evidence/cloud-dense-provider-space-2026-12-04.json) ·
[Microsoft free space API](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getdiskfreespaceexw)

The opt-in WinFsp maintenance query can use that same provider sampling.
An explicit ceiling overrides sampling. With an empty ceiling, an
eligible fresh opportunity samples under the callback lock and returns
the observed EOF and ceiling with the shadow choice for the entry
checkpoint. A stale opportunity, foreground work and continuation of
an existing copy skip sampling. Ordinary maintenance and write admission
still decide what runs. The populated Windows trace also records the
sampled ceiling after the helper retires and the packed file reopens
under exclusive ownership.
[WinFsp headroom trace preparation](evidence/cloud-winfsp-provider-space-2026-12-04.json)

The disposable writable probe can observe the reserve applied by the
ordinary provider inside one admitted Write callback. It binds the sample
to the exact request payload and checks the external client's WriteFile
and FlushFileBuffers results before independent CPU reopen. The runtime
trace requires the qualified Windows Sandbox. The fixture hook is built
only with the writable publication observer.
[Attached admission probe](evidence/cloud-mounted-dense-admission-2026-12-04.json)

A subsequent signed-driver guest trace mounted each backing for three
cycles with two files totaling 725,104 logical bytes after every burst.
Each cycle wrote and flushed 16 revisions. The later cycles deleted and
recreated the payload before overwriting it. The packed file settled at
2,097,152 allocated bytes each time, and its checked tail was empty. The
sparse file settled at 1,835,008 allocated bytes each time. Its EOF reached
91,226,112 bytes because the two image ranges retain their logical
positions. The fixture sampled allocation with Windows file information
for the packed backing and the sparse allocation API for the sparse
backing. Both measurements include the whole backing file.

Both fixtures verified the held reader, detached, reopened for independent
CPU verification and checked the persisted retirement debt without
advancing it. Both retirement checks were clear after each cycle and all
later mounts accepted writes. The controller produced the observed
settlement. This is a small-set correctness trace across separate attaches.
[Repeated settlement evidence](evidence/windows-mounted-repeated-reclamation-2026-11-23.json) ·
[Windows file allocation information](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_standard_info) ·
[Windows sparse file size](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getcompressedfilesizew)

After interruption, independent CPU open follows the checked head. A
writable reopen verifies and repairs the selected head before attempting
to reclaim an interrupted candidate or old image. Reclamation checks
allocation after flushing the range. A failure leaves the active data
authority available and defers more range work until reopen. The
exclusive backing lease also covers independent paired-file inspection
so a retained reader cannot race a writable reopen.

### Sealed paired images

After ordinary reclamation yields, the same maintenance owner can prepare
a sealed base and writable tail in the inactive paired range. With the
ordinary policy, a funded cold mirror is tried first. An explicit byte-plane
policy can choose a funded folded seal first and evaluate existing and
transformed Zstandard frames during the same copy. If a seal cannot start,
eligible cold mirroring remains available. The advisory journal confirms the write
charge before preparation. The charge includes the base, tail, ordered
control writes and any workspace placed in the backing file. Advisory
scans leave room for a complete image operation at the file-workspace cost.
A fresh bulk write can leave insufficient credit for preparation,
especially for weakly compressible data.

#### Estimate packed seal footprint

`NativeFileSession::estimate_dense_seal_footprint` reports the packed file's
current extent, its fully packed size and the file-backed plan's bounds
for staging and for a fully packed sealed image. Each bound has a second
arm that includes the missing advice slots. The staging estimate retains
the selected source. The sealed estimate assumes the old image retires
and the allocator moves surviving payload to the lowest slots.

The estimate counts mapped payload and allocator controls, including
directory pairs at group boundaries. An empty field means that its bound
exceeds stored capacity. An empty result means the current session has
no settled dense plan to price. The serialized owner obtains the estimate
from the plan and the allocation map without provider reads, writes,
barriers or admission. The funding quote reports the planned write
charge, the required foreground input and the unspent input in the
current advisory credit window. Unavailable credit leaves the input
field empty. Zero credit is a valid observation. `funded()` compares
available and required input at the current checkpoint. The planned
charge prices the candidate and its workspace. Measured provider
traffic also includes allocator updates, verification and retirement.
Host allocation, write funding, staging and publication still use their
existing checks.
[Measured seal bounds](BENCHMARK_PROTOCOL.md#compare-estimated-and-observed-seal-footprint)

`advance_persistent_reclamation_step` returns both a progress result and
the backing action chosen during that step. It identifies preparation,
workspace release, publication, inactive-image retirement, catalog
retirement and tail packing. A pinned step can report a retirement
action with zero provider writes. Attribute I/O counters over each call
to its returned action. Callers that only need progress can continue to
use `advance_persistent_reclamation`.
[Action-level settlement profiling](BENCHMARK_PROTOCOL.md#attribute-seal-writes-by-action)

Before a paired file releases an allocation, reclamation now requests both
complete selector slots in one read and checks each slot's digest, framing
and retained selection. Both slots must match. Independent recovery still
reads the slots separately so a surviving selector can select a verified
image. The dense allocator reads the header and extension together when
revalidating an already observed extended anchor. It verifies each peer
independently and keeps the established fence checks.
[Paired metadata read measurements](BENCHMARK_PROTOCOL.md#measure-batched-retirement-readback)

The file workspace starts at the high end of the inactive range and the
base starts at its beginning. The planner bounds the packed candidate
from the checked live object count and stored bytes and allows for the
rebound namespace root. The same bound governs workspace reservation
and write credit. The planner rounds the fitted
workspace up to the commit-unit boundary and prices that aligned region
with the projected parity base and writable tail. The full staging plan
must fit the inactive range before any optional write charge. The owner
verifies the base and
rechecks both current selector peers before releasing a file workspace in
bounded spans. The tail starts immediately after the base at a boundary
admitted by the backing's failure-unit contract. Reclamation uses the
outer provider's coarser aligned ranges. Each combined copy binds an exact
source checkpoint and independently decodes the selected representations.
The projected footprint is based on the existing records. The prepared
workspace supplies the measured final footprint before parity and tail
publication. A new foreground commit invalidates the candidate and leaves
the acknowledged image selected.
[Windows storage geometry](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_storage_info) ·
[Windows range retirement](https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ni-winioctl-fsctl_set_zero_data) ·
[Paired layout and write comparison](evidence/windows-folded-cold-placement-2026-11-26.json)

The Windows memory and file-backed owners derive their bounds from the
same paged inventory. The final builder still checks the exact workspace,
sealed footprint, source checkpoint and provider contract before selection.
[Live inventory and retained groups](evidence/windows-retained-group-placement-2026-11-26.json)

#### Physical control records

The paired owners choose control spacing from the qualified backing
contract. The base has two outer root slots. The tail has two immutable
binding slots followed by two mutable indexed root slots. A compact slot
starts at the boundary of an independently covered failure unit and holds
only the bytes that fit within that unit.

| Component | Encoding | Physical slot width |
|---|---|---:|
| Sealed parity base | `FLTXSP01` | 65,536 bytes |
| Sealed parity base | `FLTXSP02` | Base failure unit, at least 4,096 bytes |
| Writable tail | `FLTXHB01` | 65,536 bytes |
| Writable tail | `FLTXHB02` | Folded workspace unit, at least 4,096 bytes |

The 65,536-byte unit uses the original encoding. The base can use that
geometry while the tail uses narrower slots when its own contract permits
them. The selector binds the tail slot width to the base length and indexed
end. The indexed reader still sees roots at virtual offsets 0 and 65,536
and a 131,072-byte virtual prefix. The compact tail supplies the virtual
zero padding. Stripe descriptor, parity and indexed object encodings stay
the same.

Opening follows a checked first record to its peer. When the first
fails verification, a bounded search checks recognized isolated peer
offsets and requires one unambiguous survivor. Before selection the builder
flushes and verifies the parity base, copies and checks both mutable roots,
and flushes each tail binding separately. A degraded immutable root or
tail binding admits CPU reads and requires recovery before new writes.
The writable indexed root uses the ordinary checked peer repair procedure.
An insufficiently isolated writable backing refuses admission.
[Selector fields](VOLUME_HEAD.md#legacy-and-paired-file-encoding) ·
[Control-unit recovery and occupied size](evidence/windows-compact-sealed-controls-2026-11-26.json)

The Windows controller can place the workspace in locked memory when it
fits the current idle memory allowance after reserving ordinary
transaction scratch. At an eligible seal opportunity the planner prices
the aligned workspace against that memory offer, and the parity base and
writable tail against the inactive range. The controller checks each
placement against its own write charge. A funded private workspace can
start a seal when the file placement costs too much. The memory provider
rechecks physical and commit headroom and shares its process-wide lease.
A declined, undersized or incompatible memory reservation can use an
independently funded file plan. If there is no such plan, the controller
keeps the current image and spends no write credit.
Both paths use the same effective failure-unit geometry. The build
releases the workspace before tail binding. When the current memory grant
can no longer retain the workspace,
the owner abandons incomplete work and releases locked pages in bounded
steps. A verified base that has released its workspace references remains
eligible to finish later.
[Windows memory locking](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtuallock) ·
[Windows decommit and release](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree)

The Windows SDK fixture used that allocator against a sparse backing model.
Compared with the file workspace, locked memory reduced attempted backing
writes from 10,437,120 to 4,416,000 bytes at a 4 KiB failure unit and from
10,691,072 to 4,522,496 at 64 KiB. Each pair retained the same total
allocation and reopened the held client's edit. An occupied memory lease
selected the file workspace with the same write count as the file control.
The attempted byte counts include the model's writes for range zeroing.
Sixty modeled selector interruptions exercised both workspace paths and
both failure units. Retiring a partial candidate under pressure preserved
the previous image and returned its inactive allocation.
[Workspace placement evidence](evidence/volatile-paired-workspace-2026-11-23.json)

In a 6 MiB inactive slot, the previous planner declined the same source
with and without a private workspace offer. The new planner still declines
the file-only arm. With a private workspace it selects the verified parity
image, retires the old allocation and settles at 4.25 MiB. The model
preserves a pinned reader and independently recovers the complete file.
The SDK callback fixture also seals in the 6 MiB slot with locked pages,
writes through the held handle to the new tail, and independently reopens
the edited file on CPU. These fixtures exercise the existing funded
opportunity with modeled backing, including real page locking in the SDK
fixture.
[Source-bound comparison](evidence/windows-independent-seal-workspace-2026-11-26.json)

The private-credit control limits the committed input so that only the
memory placement is funded. The old planner declines both offers. The
updated planner settles at 4.25 MiB from the same 6 MiB starting image.
The file-only control stays at 6 MiB. A refused memory lease leaves the
backing and advisory settlement intact. The model also verifies the
pinned reader and independent CPU reopen.

The Windows callback owner previews available scratch using current
headroom and the same allowance used for idle admission. A busy lease
or insufficient memory can be reconsidered on a later ordinary
maintenance wake. A lock refusal for a funded memory-only quote defers
another attempt until new committed input. The callback test settled
existing advice while the lease was held, then sealed after the lease
was released. A low-memory observation issued no backing writes.
[Private credit and Windows callback evidence](evidence/windows-private-seal-credit-2026-11-26.json)

The candidate flush precedes the two independently flushed selector peers.
The CPU opener validates the selected image identity, range bounds,
protected base and tail binding. It can reopen from ordinary bytes even
when zeros left by sparse retirement extend the backing file's logical
length. Both components retain the same paired range for as long as an old
snapshot needs either one. A closed owner can rebuild a CPU-readable
degraded base into a verified mirror in the inactive range, then resume
writes. The old image survives until the new head is durable and the range
has no readers.
[Head format](VOLUME_HEAD.md#legacy-and-paired-file-encoding) ·
[Windows file flush](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers)

The in-memory sparse provider modeled 64 KiB allocation and exercised two
write-failure units. The occupied whole-file allocation after retirement was
4,456,448 bytes versus 6,291,456 bytes for the 4 KiB model. The 64 KiB model
settled at 4,521,984 bytes versus 7,995,392 bytes. Across 30 interruptions of
the candidate flush and selector operations, the CPU reader recovered the
complete previously acknowledged state. Both models rebuilt a CPU-readable
damaged base into an independently verified mirror. The Windows SDK fixture
kept the original handle open through selection, wrote to the new tail and
verified the edited file after dispatcher retirement. Real-device allocation
and power-loss behavior still require qualification.
[Paired placement evidence](evidence/paired-sealed-placement-2026-11-23.json)

#### Mounted process interruption

The three-file client trace issued a cached update and a mapped update
on separate files. The mapped edit crossed a native extent boundary.
The client flushed the mapped view, then released the two file-handle
flushes at a common barrier. Both calls succeeded with overlapping
client intervals on packed and sparse NTFS backing in all three cycles.

The fixture stopped the helper after both acknowledgements in cycle two,
with a witness read handle open. The mount was removed and independent
CPU inspection verified the exact namespace and both acknowledged
payloads. A fresh writable attach verified those edits, performed new
edits and reclaimed the occupied sizes back to their own pre-interruption
values of 2,097,152 and 1,835,008 bytes. The settled snapshots had no
eligible backing retirement or pending retired inode. The report records
the exact three-file workload and process cut.
[Mixed flush and recovery evidence](evidence/windows-mounted-mixed-flush-recovery-2026-11-23.json) ·
[Windows mapped flush contract](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-flushviewoffile) ·
[WinFsp flush contract](https://winfsp.dev/apiref/)

The signed WinFsp 2.2 probe ran the writable session and an independent
Win32 client on sparse NTFS in a disposable Windows 11 guest. The client
kept the same file handle and inode through live selection, then wrote
and flushed a change through that handle. A separate CPU reader reopened
the edited bytes. The provider observed complete release of the inactive
range after the old client retired.

Nine process cuts covered workspace retirement, the candidate flush and
both selector records. Each cut held a Win32 file handle open until the
source process retired. The CPU check read the payload and witness exactly
and verified the prepared image separately when its base and tail were
complete. Each recovered writable mount finished retirement and persisted
a new file that the independent CPU reader checked again.

| Interruption point | Expected selected image |
| --- | --- |
| Before workspace retirement through before the first selector write | Previous image |
| After the first selector write, before its flush | Either complete image. The guest exposed the successor in this run. |
| After the first selector flush through the second selector flush | Successor. Recovery verifies the selected image and reconciles the peer before reuse. |

The stale-candidate case changed the source after the replacement was
verified. The same open client wrote and flushed the edit. The source
stayed selected, the prepared range was released, and the edit survived
writable reopen. Three cuts through ordinary mirrored selection passed
under the same probe.

The opt-in probe allows up to 100 seconds for the exact sealed source
mode in the disposable guest so the normal maintenance governor can
advance between idle observations. Device power loss and removal require
separate checks of the medium and its cache policy.
[Mounted paired sealing evidence](evidence/windows11-mounted-paired-sealing-2026-11-23.json)

The locked-workspace NTFS probe also kept the original handle across
publication. Process cuts before the candidate flush and after the first
selector flush recovered the old and new image respectively. The observer
checked that the candidate passed through the inactive file range without a
file workspace. Each case verified the exact payload after a writable reopen.
[Locked workspace on mounted NTFS](evidence/volatile-paired-workspace-2026-11-23.json)

The AMD worker also served two verified LZ4 frames from a reopened
paired selection through ordinary SDK read callbacks. That fixture
replayed durable records in owned sparse memory. An unsupported worker
configuration left exact CPU reads available and stayed fenced for the
remainder of the attachment. Independent CPU inspection checked the
selected layout and file bytes after shutdown.
[Reopened paired AMD evidence](evidence/amd-reopened-paired-sealed-read-2026-11-23.json)

Physical allocation is separate from logical file length. The Windows
provider requires an explicit isolated range reclamation contract, a
sparse-capable NTFS volume and compatible live cluster geometry. It
queries allocated suffixes with a bounded binary search and uses the
Windows sparse range operation only for the checked retired region.
If the sparse preflight refuses an image, the diagnostic identifies the
filesystem, sparse support or allocation-unit check that prevented admission.
[Hosted refusal and CPU policy evidence](evidence/cloud-sparse-range-diagnostics-2026-12-01.json) ·
[Windows sparse allocation](https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ni-winioctl-fsctl_set_sparse) ·
[Allocated range query](https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ni-winioctl-fsctl_query_allocated_ranges) ·
[Range retirement](https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ni-winioctl-fsctl_set_zero_data)

## Create, inspect and resume

| Goal | API | Ownership and checks |
| --- | --- | --- |
| Start a linear or range-backed volume | `NativeVolumeFile::create` | Takes an exclusive writer lease on empty qualified backing and publishes the initial image, selector and optimization area. A qualified range provider enables paired placement. |
| Start a packed volume | `NativeVolumeFile::create_dense` | Takes the same writer lease and uses paired virtual image ranges in a packed ordinary file. `paired_image_limits` derives per-image limits from the physical capacity. |
| Return a closed volume to writable service | `NativeVolumeFile::resume` | Verifies the selected image, performs required startup repair and retires closed file-session state before returning an owning session. |
| Audit a stable backing or a closed file | `NativeVolumeFile::inspect` or `inspect_recovery` | Returns a verified read-only view. `inspect_recovery` also reports the checked outer packed allocation state when present. |
| Recover one file | `NativeVolumeFile::open_recovery_file` | Pins the selected checkpoint. Use the whole-image scope before routine extraction and the selected-file scope when auditing unrelated payloads may fail. Keep the handle through the output flush, then call `verify_source`. |

A writable session retains its exclusive lease until the owning objects release
it. A creation failure can leave initialized bytes or an incomplete file.
Inspect the retained backing before deciding how to recover it. The optional
expected volume identity binds read-only and writable reopen to one volume.
[Volume file API](../include/flitzfs/native_volume_file.hpp) ·
[CPU diagnostics](#recover-files-with-the-cpu-diagnostics)

The Windows provider opens an explicit local path. It pins the parent,
checks the normalized paths of the opened objects, and verifies a
single-link regular file. Creation uses exclusive creation. Reopen requires
an existing file and an exclusive OS handle. A pinned read-only inspection
excludes write sharing. The file's declared capacity supports paged storage
beyond the older flat-store cap. Actual growth requires a separate live
free-space check before each admitted mutation.

Store admission compares the live logical and physical sector information
and the filesystem's effective atomicity size with the independently qualified
failure-unit contract. The code uses the existing file flush for barriers.
Live geometry and successful API calls are inputs to the provider boundary.
Physical failure-unit isolation, device cache behavior and the durability
of the new directory entry require qualification for the actual storage chain.
[Windows creation and sharing](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) ·
[Windows storage geometry](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_storage_info) ·
[Windows flush contract](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers)

The opened provider retains the sector geometry and documented alignment
flags from that same Windows file. The profile includes the NTFS allocation
unit when available, the outer filesystem's maximum extent, the qualified
failure unit, whether Windows reported a removable drive and the admitted
sparse-range capability. A new exclusive file open collects a new profile.
When the helper remounts a retained handle, the new controller starts a new
I/O history under the same file lease. Seek penalty, TRIM, transport and
removal policy remain unknown through this file query.
[Windows storage geometry](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_storage_info) ·
[Windows drive type](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getdrivetypew)

Open verifies both head peers and binds the selected data to the declared layout
and epoch. A supplied expected volume identity must match. Without that identity,
the checked peers must belong to the same volume. The independent CPU reader
validates the entire image and can inspect the durable state of detached
lifetimes. After the previous provider's confirmed retirement, a writable
reopen can restore recoverable payload damage with a verified append
transaction before recovering detached lifetimes. During the initial
indexed namespace audit, the WinFsp bridge checks file information and
security descriptors from the already decoded reachable inodes. The root
supplies the persisted creation time. These checks finish before repair
or either startup barrier. Healthy attach
keeps the same image writer leased across the barriers and checks the
selected image and head again before exposing callbacks.
[Verified reopen validation](evidence/indexed-retained-reopen-2026-11-20.json)
[Startup repair validation](evidence/indexed-startup-repair-2026-11-20.json)
[Windows indexed startup evidence](evidence/winfsp-indexed-startup-audit-2026-11-20.json)

If the selected range refuses an append repair, the Windows provider can
rebuild it in the inactive range. Before reclaiming space left by an
interrupted attempt, the closed owner verifies the selected image and
checks that both head copies refer to it. Selection follows complete CPU
comparison and the existing flush protocol. The old selected range
remains available until retirement. A custom provider can supply its new
image identity through the native reopen API.
[Full startup repair validation](evidence/indexed-full-startup-repair-2026-11-20.json)

## Positioned Windows file I/O

The writable provider uses explicit offsets on its exclusive Windows handle.
Ordinary reads, writes and sparse controls share one completion event under
the serialized file owner. The owner confirms completion before proceeding,
and retains the established data, root and selector flush order.

An optional capture uses the same handle with a separate completion event.
It checks the last published file extent and the bounds of its pinned region.
Its owner can continue foreground reads, appends and publication. When
foreground activity supersedes the capture, or the controller stops, a pending
capture requests cancellation for that operation and waits for its terminal
result before releasing its buffer and image pin. Cancellation completion
depends on the Windows storage stack. A cancelled capture leaves ordinary
reads available through the existing checked CPU path.
[Windows positioned read contract](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile) ·
[Windows positioned writes](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile) ·
[Windows control completion](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-deviceiocontrol) ·
[Request cancellation](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-cancelioex) ·
[Request retirement](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getoverlappedresultex)

The Windows 11 guest verified linear reopen, reuse of both sparse ranges, and
independent CPU readback after a foreground write during a held capture. The
held lease protected the former range across publication, and releasing the
lease allowed retirement. A local overlapped request fixture verified
cancellation of a pending read and reuse of the completion event. The mounted
guest also recovered at the data flush and both root flush boundaries with
positioned I/O, then verified a new write after reopen. Persistent device
performance and physical interruption remain separate qualification.
[Positioned file verification](evidence/positioned-volume-io-2026-11-22.json)

## Windows helper ownership

A qualified caller supplies the backing and creation geometry to the same
attachment worker that manages memory volumes. The Explorer helper can
request a new file or open an existing one. It pins the selected parent
and records its volume GUID before mount preflight. Acquisition rechecks
the selected GUID, opens beneath the verified GUID path, and verifies the
exclusive handle's normalized path. A stale volume GUID is refused before
creation or reopen. The native startup audit verifies the selected image
and Windows metadata on that handle. The helper retains it after the audit
and before the write fences or repair. A supplied expected identity must
match. The NTFS sparse profile checks the pinned parent and the file handle,
including linear images reopened under that profile.
A fence, repair, or mount failure after the audit keeps the checked backing
open for recovery. Reattachment uses the retained file handle and verifies
the selected volume before starting a new dispatcher. Creation is requested
once per acquired backing.
[Volume GUID binding evidence](evidence/windows-backing-binding-2026-11-22.json) ·
[Checked open and failure evidence](evidence/release-reconciliation-attachment-2026-11-21.json)

Detach joins the dispatcher and worker before permitting another attach.
An uncertain retirement keeps the attachment blocked. Closing a detached
volume file releases its handle and preserves the file. Ordinary app exit
can close a detached file without a discard confirmation. A fresh helper can
reopen the file by its checked identity.
[Helper controls and qualification](WINDOWS_VOLUME_APP.md#persistent-volume-files) ·
[WinFsp dispatcher and mount API](https://winfsp.dev/doc/WinFsp-API-winfsp.h/)

## Validation and remaining integration

The in-memory suite recreates the backing from durable bytes, checks old and
new file contents, and injects failures across the measured write and barrier
boundaries. The Windows SDK callback suite also exercises stop and reopen
with injected lifecycle operations. The optional real file-handle test uses
a newly created disposable fixture and belongs to a separately qualified
Windows test environment. [Validation record](evidence/windows-volume-file-recovery-2026-11-19.json)

The injected lifecycle tests exercise failed attachment, joined detach,
independent CPU readback, a fresh mount target and ordinary exit. A separate
Windows 11 guest with the signed WinFsp 2.2 driver exercised ordinary Win32
writes and flushes to the mounted NTFS-backed volume. It verified exclusive
creation, fresh-process reopen and independent CPU readback.
[Mounted file activation](evidence/windows11-mounted-volume-activation-2026-11-21.json)
[Helper validation](evidence/windows-volume-file-attachment-2026-11-19.json)

The paired-range model covers interrupted replay, head publication and
reclamation, pinned old readers, late foreground edits and later reuse.
[Reconciliation validation](evidence/indexed-compaction-reconciliation-2026-11-19.json) The disposable
Windows 11 fixture verified release of actual NTFS allocation, reuse of
both image ranges and independent CPU readback after each switch.
[Reclamation validation](evidence/windows-sparse-volume-reclamation-2026-11-19.json)

The paired-range reclaimer also considers a checked append-space shortfall
from indexed compression. The current image stays selected until the
replacement has completed independent verification and selector publication.
[Append-pressure validation](evidence/amd-maintenance-parity-2026-11-19.json)

A verified payload repair that cannot append to the selected range can
stage in the unused range. The CPU verifier reconfirms the fault and
both restored copies. The owner may select the replacement at the same
occupied size for the exact generation with verified damage and a
capacity refusal. The paired-range model exercises this when the
backing rejects writes that extend the file.
[Repair rotation validation](evidence/indexed-capacity-repair-rotation-2026-11-20.json)

User-facing persistent-volume selection, migration of existing linear and
capability-4 volumes, steady-state segment evacuation during concurrent
writes, persistent catalog qualification at production scales and physical
storage-failure qualification remain release gates.

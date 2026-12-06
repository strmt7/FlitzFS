# Small dense volume control placement

Status: research and next implementation sequence. The current durable
formats, mounted defaults and owner qualification gates are unchanged.

## Problem and evidence

The frozen CMake, Go, PostgreSQL and SQLite revision trees now have an
identical copy-only native NTFS witness and a Linux RAM-provider dense
volume witness. The latter charges all protected backing bytes, not only
the encoded payload: its best admitted 4 KiB layouts use 960, 896, 1,024
and 1,024 KiB respectively. Fixed allocator, selector, advice and image
controls account for 64.1–71.4% of those images. At a 64 KiB failure unit
three of the four grouped controls tie on complete size. Neither a
payload-only ratio nor a comparison across those two accounting
boundaries establishes a competitive filesystem claim.
[Exact copy-only data](../evidence/cloud-named-copy-density-2026-12-06.json) ·
[Native NTFS witness](../evidence/hosted-cpu-directory-ntfs-packages-2026-12-06.json)

The earlier persisted compact-selector shadow saves one outer allocation
slot (64 KiB) at an independently modeled 4 KiB failure unit. The existing
opt-in funded advice policy leaves two more slots unmapped until a genuine
advisory opportunity. These results cannot simply be added: cold sealing
and advisory placement interact, and the same smaller geometry must
survive independently observed failure units.

The actual funded timing comparison has 96 matched profiles and an
additional fully accounted pass. All 64 deferred offers materialized
the journal in each pass, and each final footprint exactly matches
its eager pair. Late placement reduces the observed peak by 128 KiB
in 28 of 32 comparisons, with four ties. Counting initial construction
and every stage, late placement writes fewer bytes in 28 comparisons
(up to 131,008 bytes), and at most 576 additional bytes in the other
four. The resulting fixed final control cost does not disappear.
Keep this timing evidence separate from the proposed format geometry.
[Exact funded timing](../evidence/cloud-named-copy-advice-2026-12-06.json)
[Persisted selector shadow](../BENCHMARK_PROTOCOL.md#replay-persisted-compact-selector-geometry) ·
[Combined control evidence](../BENCHMARK_PROTOCOL.md#price-selector-and-advice-together)

## External design cues

These are independent architectural analogies, not implementations to
copy or proofs of FlitzFS behavior.

- Btrfs-progs documents mixed block groups for small volumes: sharing
  allocation capacity avoids reserving unused space by purpose. It also
  notes possible large-volume performance degradation, matching geometry
  requirements and creation-time selection. [Pinned mkfs documentation](https://github.com/kdave/btrfs-progs/blob/8586e74daffb9ca4efc2f9335dd3c50226978151/Documentation/mkfs.btrfs.rst)
- littlefs exposes the difference between metadata placement and failure
  geometry: two independent small log blocks carry metadata updates without
  shrinking the other block granularity. Its embedded erase/write model is
  not the same as an NTFS-hosted ordinary file. [Pinned design](https://github.com/littlefs-project/littlefs/blob/99b84ee3db9ff1af25fe7194079b312e3a76ca61/DESIGN.md#metadata-pairs)
- Linux ext4 flexible block groups improve metadata placement and contiguous
  file layout, while backup superblock/group descriptors remain separately
  placed. Lazy group initialization is only valid where initial contents can
  be derived without reading uninitialized storage. [Pinned kernel design](https://github.com/torvalds/linux/blob/e057b8082759e9dfed7a77ee1cadcd37810681c1/Documentation/filesystems/ext4/blockgroup.rst)

## Candidate: first-group paired control bands

The current outer dense allocator reserves two 64 KiB anchor allocations
and two 64 KiB directory allocations per group. The anchor record uses
80 bytes plus a 248-byte version-2 extension when extended; a populated
directory record uses 80 + 16 multiplied by the number of physical
mapping runs. The first group's existing payload-slot limit is 4,091.
The records are bounded independently of the logical image size.

Price a separate format candidate only for a provider whose 4 KiB
independent write-failure units are qualified. Retain two 64 KiB
control bands; put one anchor and one directory in each band, beginning
the directory at a distinct, aligned 4 KiB unit boundary. The two
anchor copies and the two directory copies remain in distinct bands.
No change to the 64 KiB payload allocation granularity or current
inner object encoding is needed. The first group's directory budget
would be (65,536 - 4,096 - 80) / 16 = 3,835 complete entries. That
also bounds the first group's payload slots under maximally fragmented
mapping, rather than adding an unbounded overflow path. Subsequent
groups can retain existing directory pairs and payload capacity.

This is a geometric upper bound on savings, not a valid durable format
yet. It removes two allocation slots only if the first-group geometry,
all generation and relocation transitions, retirement and independent
peer restoration can be preserved. A larger provider failure unit
could destroy two metadata roles at once; therefore the 64 KiB control
keeps the present layout. A read-only parser may be able to interpret
a smaller format elsewhere, but no writable downgrade or inferred
geometry is allowed.

The exact byte budget for the observed copy-only profiles is recorded
in the [advice timing and geometry receipt](../evidence/cloud-named-copy-advice-2026-12-06.json).
It deliberately bounds mapping runs by physical payload allocation
slots; the largest observed complete 4 KiB backing allows at most 28
payload slots, so the directory record is at most 528 bytes. The bound
does not claim a measured new layout.

## Isolated implementation result

The version-4 scratch layout selects the first-group geometry only with
a modeled 4 KiB provider. Both anchors carry the version, initially in
the existing extended settled form with sequence 2; current v1/v2
volumes retain their geometry. The reader chooses from persisted
identity rather than the current provider's write-unit guess. A
compact image is readable on a modeled wider unit, but writable
reopen requires exactly the qualified 4 KiB unit. The exact current
reader refuses the intact experimental version. The public
geometry-free capacity function retains its existing conservative
bound; a future explicit geometry API is still needed.

The actual 96-profile copy comparison removes precisely 131,072 bytes
from all 48 modeled 4 KiB files. Every other selected footprint
component is equal, and all 48 modeled 64 KiB transcripts match
byte-for-byte. For the eager grouped-cold representative rows:

| Frozen cohort | Current protected KiB | Shadow protected KiB |
|---|---:|---:|
| CMake | 960 | 832 |
| Go | 896 | 768 |
| PostgreSQL | 1,024 | 896 |
| SQLite | 1,024 | 896 |

The 4 KiB shadow adds 496 provider-written bytes per complete lifetime
for the initial extended anchor pair, and 8,432–25,296 read bytes,
with identical fence counts. Do not interpret this as measured
device latency. The full fragmented first group exercises all 3,835
mapping records, including both 61,440-byte directory peers,
then actual second-group growth, movement and truncation.

Each of the raw and pinned-codec builds passed 351,714 dedicated
assertions: independent small metadata-unit losses and read faults,
all 30 units of the complete first directory pair, 33 directory
publication cuts, 54 cross-group movement cuts, 249 initial creation
cuts (50 readable outcomes resumed writes; 199 refused without
changes), and an empty-group retirement/recreation control. Each also
passed the existing 534 established-volume cuts and 106,194 checks.
The final fixtures separately regenerate four exact transfer images
and twelve matching transfer transcripts. The 64 KiB current and
shadow images are identical; the old format remains readable and
writable in the shadow, and the incompatible writer refused.
AMD64 Windows source syntax passes; the shadow has not run as an
installed Windows provider.

[Source-bound shadow receipt](../evidence/cloud-small-dense-first-group-2026-12-06.json) ·
[Reproducible isolated patch](../evidence/cloud-small-dense-first-group-shadow.patch)

The longer-history comparison adds all four ordered named trees and
the exact expanded Go tree (1,763,237 logical bytes). It holds the
earlier selected reader through an edit and then retains or retires
the prior revision set. Four later reopen cycles use 0, 1, 8 and 0
edits with independent handle-range checks. All 48 pairs verified
selected and retained data. In the 24 compact pairs the initial and
final footprints differ only by the same two allocator slots, and
all 96 later checkpoint sizes keep that saving with identical seal
state. All 24 legacy 64 KiB full transcripts match. The initially
extended anchors cost 61,504–95,728 read bytes and 496 written bytes
over these longer 4 KiB lifetimes, with no fence difference. This is
a quantified remaining optimization opportunity. The separate
current-format production placement hosted lane passed all 294
native Windows tests; that is not a hosted shadow execution.
[Longer lineage and native placement receipt](../evidence/cloud-small-dense-lineages-2026-12-06.json)

### Refine the initial anchor without changing geometry

The initial version-4 header already binds the compact first-group
placement. It does not require relocation history. The preferred
second shadow writes the complete 80-byte base anchor with the
version-4 field and an empty extension while settled at sequence
zero. At the first actual move, it persists the 248-byte extension
and sequence through the existing paired publication process. The
new scratch reader accepts both version-4 forms; the earlier
extension-only prototype refuses the unextended form. Neither
research version is a supported persisted format.

The entire copy and lineage matrix was repeated: all 72 compact
profiles retain exactly 128 KiB of savings, and the 72 legacy
transcripts remain byte-identical. Across the compact cases, all
1,763 recorded read/write/fence and handle-I/O rows now match the
current format; this removes the earlier measured 496 written bytes
and extra reads without adding a new fence or changing any selected
non-allocator footprint. All 96 later compact lineage checkpoints
retain the measured size and seal state. Both CPU builds repeat
351,718 dedicated assertions and 106,194 established-publication
checks, including four direct header tests proving the base form
before relocation and the extended form afterward. The new shadow
reads and writes legacy and earlier extended scratch images, and
refuses incompatible writable geometry; older readers refuse its
new unextended candidate. The 64 KiB emitted image remains identical.

[Refinement receipt](../evidence/cloud-small-dense-base-anchor-2026-12-06.json) ·
[Delta after the isolated patch](../evidence/cloud-small-dense-base-anchor-shadow.patch)

The next format decision must explicitly price this candidate with
the earlier compact selector and image-root geometry rather than
assuming independent savings add. Keep the current explicit
geometry-free capacity bound conservative until a jointly
qualified geometry-aware API and version decision exist.


## Combined allocator, selector and image-root experiment

The next isolated shadow uses research outer version 5, which binds
the same paired first-group allocator placement and an exact 4 KiB
selector slot. The advice and image logical ranges stay fixed. The
inner image independently records its own root geometry: both shared
legacy-root and compact-root creation arms use the same outer version
and can read/write each other's images. The exact 64 KiB writer and
reader remain byte-identical. The former version-4 scratch reader
refuses the new geometry; the new reader still accepts the earlier
version-4 images and legacy production images. Wider-unit writable
reopen refuses, while exact read-only inspection remains possible.

The first compact-root fixture exposed a legacy minimum-image-extent
assumption in the volume-file opener. A complete empty compact
image can begin within one allocation slot. In this shadow only,
use the persisted compact geometry's minimum region extent, then
require exact parsing and verification of the selected inner image.
An uncut empty-image reopen now precedes the initialization-cut
matrix. Paired selector confirmation also checks its actual bound
extent rather than a fixed 128 KiB range.

Both raw and pinned-codec variants pass the exact recovery transcripts.
The selector-only and root-compact cases cover 351,719 and 351,359
dedicated assertions respectively, 534 and 444 established-volume
cuts, and four distinct selector/root loss and read-fault controls
each. The compact-root construction has fewer operations: 159 cuts
instead of 249, with 50 readable outcomes that resume writes in both
cases. All 44 transfer controls pass, including cross-root creation
policies, earlier scratch and production formats, and intentional
refusals. AMD64 Windows syntax passes, not installed execution.

### Measured complete backing and tradeoffs

Across 288 new copy/lineage executions, all selected and retained
bytes match. The 72 wider-unit four-arm comparisons are fully
byte-identical. In all 72 compact final cases, the selector-only
variant removes exactly one additional 64 KiB outer allocation
from the preceding allocator candidate, for 192 KiB total savings
against current production. It lowers lifetime read and written
bytes in every case and does not change fence counts. Initial
root placement changes more than size: it can change the cold
selection and later compaction decisions.

| Frozen eager grouped-cold cohort | Current KiB | Allocator only KiB | Plus selector KiB | Plus compact roots KiB |
|---|---:|---:|---:|---:|
| CMake | 960 | 832 | 768 | 704 |
| Go | 896 | 768 | 704 | 576 |
| PostgreSQL | 1,024 | 896 | 832 | 832 |
| SQLite | 1,024 | 896 | 832 | 832 |

For all 48 compact copy profiles, compact roots are no larger than
the selector-only arm: 27 save another 128 KiB, six save 64 KiB,
and 15 tie. Nine select an unsealed image where the selector-only
arm seals. Full-lifetime copy reads never increase and writes fall
in all cases, but six independent final reopen reads increase by
up to 1,809,703 bytes. Among 24 longer lineages, final extent falls
in 17 and ties in seven. The retained PostgreSQL independent
lineage saves another 1 MiB while reading 6,434,354 more bytes,
writing 1,775,469 more and adding 17 fences. In one retained Go
history the selector-only arm transiently consumes 64 KiB more
than the allocator-only arm (while still smaller than production).
The final result is not a universal latency or work advantage.

Prefer the combined selector-only arm as the current controlled
size/I/O reference. Keep compact initial roots an explicit policy
comparison rather than imposing them as a default. Do not promote
either persisted research format without the joint geometry API,
larger multi-group native histories, actual Windows and physical
write-failure containment, and the explicit rollout/rollback
decision. The conservative capacity and selector-work budgets
remain unchanged.

[Exact combined receipt](../evidence/cloud-small-dense-combined-2026-12-06.json) ·
[Delta after both earlier isolated patches](../evidence/cloud-small-dense-combined-shadow.patch)

## Native multi-group lifetime

An additional 2 MiB raw native-file lineage grows beyond the actual
first allocator group in current and both combined geometries. The
adaptive discovery control needs 63 overwrites at current 4 KiB,
59 in both compact 4 KiB variants, and 61 at 64 KiB. Do not
compare those unequal histories as performance. The matched matrix
uses 63 and 61 overwrites respectively in all three variants, with
the same acknowledged bytes and witness. A held selected reader
survives publication; a separate held current reader verifies data
while the predecessor allocation is retired, the second-group
payload moves, and the ordinary backing tail is shortened.
The independent CPU reader then verifies selection, a subsequent
write and a second reopen.

| Matched 4 KiB history | Current | Combined selector | Combined roots |
|---|---:|---:|---:|
| Peak occupied bytes | 275,316,736 | 275,120,128 | 274,857,984 |
| After tail retirement | 4,915,200 | 4,718,592 | 4,587,520 |
| Complete provider reads | 465,603,392 | 455,898,080 | 455,635,488 |
| Complete provider writes | 538,699,312 | 538,394,000 | 537,718,217 |
| Flushes | 458 | 458 | 456 |

All three use 68 matched retirement steps. Both compact variants
retain their exact persisted outer version across relocation and
extended anchors, and both save 245,728 independently reopened
read bytes after the subsequent write. All fixed raw and pinned
codec transcripts match within each arm; all wider-unit full
transcripts match across arms. The six adaptive and twelve fixed
executions are modeled, not physical durability or live performance.

[Exact multi-group receipt](../evidence/cloud-small-dense-multi-group-2026-12-06.json) ·
[Independent fixture patch](../evidence/cloud-small-dense-multi-group-fixture.patch)

## Implementation order and refusal criteria

1. Keep actual eager, deferred-before-settlement and deferred-after-settlement
   outcomes as the current-format controls. Record initial construction,
   exact acknowledged file input, groups, all advice and settlement
   traffic, maximum backing extent, and independently verified final
   footprint. No forced advice or cold image.
2. The current-format placement contract is now isolated from the
   allocator writer and decoder. Anchor/directory byte offsets, payload
   ordinals, count/extent and directory-pair tail retention have distinct
   operations; the 4,091-slot format is unchanged.
   [Placement review](../evidence/cloud-dense-allocation-placement-2026-12-06.json).
   The current [logical file geometry](../../src/native_volume_file_geometry.hpp)
   now separates actual selector extent from its fixed reservation,
   the independent inner root region, paired image starts and catalog
   capacity. The [paged root placement](../../src/paged_root_geometry.hpp)
   binds root slots to the persisted inner format and keeps the folded
   workspace roots fixed. This removes the selector-size proxy from
   image admission and cold workspace geometry without changing bytes.
   [Geometry qualification](../evidence/cloud-native-volume-geometry-2026-12-06.json).
   The isolated version-4 reader now binds the first-group layout by
   persisted version. Before proposing a supported format, define its
   explicit geometry/capacity API and final coordinated version policy. Derive every anchor, directory,
   payload, limit and tail offset through that immutable geometry. Version
   selection must refuse an unknown required format; old volumes remain
   readable with the exact existing geometry. Do not reuse the existing
   proposed compact-selector version identifier without a coordinated
   format decision.
3. Implement and extend the isolated shadow, not the current writer. Test
   both old and proposed geometries at the exact last first-group slot,
   growing into the next group, sparse virtual ranges, fragmented
   single-slot runs, bounded capacity, compaction with held readers,
   relocation across groups and tail retirement. Recheck all existing
   allocation and selected-image contracts rather than only the new size.
   The first boundary, fragmentation, peer-loss and move controls pass;
   the five named lineage fixtures and the >250 MiB matched native
   multi-group history also pass. Keep broader capacity/geometry
   and actual provider cases open.
4. Compare current and candidate at every modeled initialization and
   steady-state publication boundary, including the existing relocation
   intent and directory/anchor generation changes. Enumerate independent
   failure of each physical metadata unit and read failure of each peer.
   Require exact selected data and allocation ownership, or an unchanged
   refusal. An interrupted candidate cannot be chosen merely because its
   metadata looks newer; do not weaken the existing checked selection.
5. Replay all four frozen copy cohorts at both modeled units and the
   expanded Go cohorts, including later mutations and retiring whole
   revision sets. Attribute actual backing bytes to anchor, directory,
   selector, advice, image and encoded content; count provider read/write
   bytes, fences and time separately. Add larger and fragmented holdouts
   before changing any default. A gain only in the small single-group
   case is not grounds for replacing larger volume geometry.
6. Qualify bindings and cross-version reads/exports, upgrade refusal,
   independent writable recovery, retained checkpoint readability and
   actual Windows ordinary-file failure containment. This includes
   verifying the provider's claimed independent units, installed driver
   path, and power/interruption matrices on the supported client. Keep
   physical qualification open until the owner hardware is available.
   No new on-disk rollout, installer or release is authorized by the RAM
   comparison.

The immediate architectural question is whether exact control placement
beats extra payload compression *after* all selected-image and ownership
costs. The next independent decision is whether delayed advice improves
headroom and actual lifecycle traffic without losing durable useful work.
Treat a no-gain result at matched final size as a legitimate outcome.

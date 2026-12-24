# Bounded opaque carrier byte-store research

This controlled CPU/RAM fixture explores one narrow transferable storage
contract: a fixed-size opaque byte stream, independent of any guest filesystem,
provider or transport. It is not a native Windows mount, a disk driver,
a VHD/VHDX implementation, a SCSI or USB device, or a product format change.
The existing legacy and indexed filesystem readers and migrations remain
separate. No namespace or driver dependency is added by this fixture.

## Scope

- One synthetic 1 MiB stream, sixteen 64 KiB logical slabs, sparse absent slab
  objects interpreted as zeros, and an independently checked root and object
  inventory using the existing mirrored paged-store engine.
- Original opaque bytes are checked after each selected read and independent
  cold reopen. Writes validate context, signed range, fixed extent, alignment,
  capacity projections and the actual lower write budget before publication.
  Refusal must not expose partial caller output or mutate the backing.
- Each successful changed write has an exact model commit receipt. Explicit
  named fences, a same-identity healthy lease resumption and a late read
  failure are distinct controls. The latter must not expose the first slab of
  a multi-slab outward result when the later slab cannot be read.
- A separate bounded campaign traces actual ordered writes, root updates and
  barriers from a controlled healthy copy. Every observed boundary is tested
  with the three existing RAM failure modes. Separate named-barrier failure
  controls are not counted as publication boundaries.
- Complete independently recovered old/new model bytes, the full selected
  object inventory and healthy/degraded state determine the outcome of each
  cut. A failed entered operation never provides a success receipt.

The number of lower operations is measured from the selected engine, not a
fixed model promise. The first independently reviewed strict and ASan/UBSan
portable run observed 79 boundaries (74 data/metadata writes, two root
updates and three barriers), 237 cut cases and three separate barrier-fault
controls. The four complete recovered classes were 227 old healthy, two old
degraded, six new degraded and two new healthy, with no unverified case in
this specific campaign. Both profiles emitted identical complete trace bytes.
These are RAM fault-model observations; they do not prove physical power-loss
recovery, OS cache behavior, physical disk capacity or performance. Excluded
leak-sanitizer evidence is not implied by the sanitizer label. The fixture
does not itself run old-format migration tests; old format code is unchanged.

## Maintained opt-in

Set `FLITZFS_BUILD_TESTS=ON` and
`FLITZFS_BUILD_BLOCK_RESEARCH=ON` in an independently qualified portable
configuration to include `flitzfs_opaque_carrier_byte_store_tests`.
Use the exact CTest name `bounded_opaque_carrier_byte_store_v1`.
The containing research option remains default OFF; no default product build,
provider, native mount, network listener, guest or driver is enabled.

A future compressed carrier would require separate evidence of durably
acknowledged writes, actual worst-case reserve admission, bounded foreground
latency, separately staged same-generation compression and independent cold
verification before reclaiming old data. This fixture uses RAW storage only;
it does not benchmark compression, prove GPU acceleration or authorize any
commercial provider or new on-disk format.

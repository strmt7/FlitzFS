# Objective FlitzFS benchmark protocol

Benchmark protocol and measured Windows pilots through 23 November 2026.
Use existing recognized tools where they measure the required property. Custom
tests fill explicit gaps; they do not replace an available standard workload.
All host execution follows current local-development authorization and protects
existing data, driver/system state, resources and owned-process retirement.

The [revised architecture](architecture/TARGET.md#8-compare-the-whole-product)
adds independent complete-size and operation-order qualification. DiskSpd 2.3
changes default core placement and I/O buffer separation. Use the same version
and explicit affinity, cache and data controls across paired trials.
[DiskSpd 2.3 release notes](https://github.com/microsoft/diskspd/releases/tag/v2.3)

## Tools and roles

| Tool | Role | Important scope |
| --- | --- | --- |
| Microsoft DiskSpd | Sequential/random file I/O, queue depths, mixed read/write, latency and structured results | File targets only in disposable test volumes; never raw devices. Use features supported by every comparator. |
| fio | Reproducible job files, verification, mixed workloads, latency distributions and controlled data redundancy | Use a supported native Windows engine/build. Explicitly configure and disclose buffer reuse, compression and deduplication patterns. |
| WinFsp `fsbench` | Creates/opens/listing and other Windows filesystem operations | Use the current implementation against FlitzFS and baselines; preserve all results. |
| UL PCMark 10 Storage | Application trace replay as a secondary comparison | Use only a supported target and licensed runner with matched fixture size, access and repeat budget. Keep the composite score separate from the file-operation witness and protected occupation. |
| WinFsp `winfsp-tests`, `winfstest`, Windows FSX and applicable Microsoft IfsTest/HLK tests | Windows semantics, random read/write and mapped-I/O correctness | Correctness gates, not compression records. Faulty-driver/kernel campaigns use isolation, not the owner host. |
| lzbench | Matched in-memory CPU codec compression/decompression controls and exact readback | Raw codec result is separate from complete filesystem size; admit its whole-input memory requirement or partition every comparator identically. |
| Small FlitzFS-specific harness | Group discovery, protected dependencies, whole-image size, CPU/GPU fallback, migration, background interference and crash acknowledgement | These properties are not supplied by a throughput benchmark. Publish the gap, source and independent oracle. |

Current official release metadata checked on 15 November: DiskSpd **v2.3**
(4 September), fio **3.43** (23 September) and lzbench **2.4** (27 September).
The reviewed source pins and capture digests are in
[the review receipt](evidence/release-plan-review-2026-11-15.json). The Windows
pilot rechecked the DiskSpd and lzbench releases and verified their archive
hashes before running them.
[DiskSpd](https://github.com/microsoft/diskspd/tree/v2.3),
[fio](https://github.com/axboe/fio/tree/fio-3.43),
[lzbench](https://github.com/inikep/lzbench/tree/v2.4).

UL documents separate filesystem and physical-drive targets in the
Full System Drive method. Qualify a supported filesystem-targeted
variant within the available fixture budget before comparing scores.
[UL Storage benchmark methodology](https://support.benchmarks.ul.com/support/solutions/articles/44002171465-full-system-drive-benchmark)

WinFsp published stable v2.2 on 19 November 2026. Use the checksum-pinned
v2.2 package and the matched correctness tools for that qualification lane.
The maintainer documents the WinFsp tests and the roles of Windows FSX and
IfsTest. [v2.2 release](https://github.com/winfsp/winfsp/releases/tag/v2.2) ·
[Testing strategy](https://github.com/winfsp/winfsp/blob/ada6de157df4fa99f5a866b6ac7af66918d6d838/doc/WinFsp-Testing.asciidoc).

The performance guide reviewed at v2.2B5 retains results from a Windows
11 21H2/WinFsp 2022 environment. Those timings are not current evidence. Its
best-of-three aggregation and asymmetric antivirus configuration are not this
protocol: keep distributions and equal security settings, with no owner-host
security changes or global cache purges.
[Guide reviewed for this limitation](https://github.com/winfsp/winfsp/blob/v2.2B5/doc/WinFsp-Performance-Testing.asciidoc).

## Comparison matrix

For [ordinary local correctness](development/building.md#provider-free-windows-cpu-checks),
choose the affected test and its own backing and tool requirements. A
provider-free CPU check does not wait for comparison tools, a benchmark
corpus, a mounted provider, a signed package or a release soak. Keep the
applicable mounted or package checks when that is the subject of the test.

For the stable Windows product comparison (S11/E12), follow the
[release plan](RELEASE_EXECUTION_PLAN.md#8-benchmarks-soak-and-the-release-decision).
Hold the file workload, corpus bytes, comparable resources, cache and
durability semantics, and security settings fixed across arms:

- Pair plain NTFS and verified Windows built-in native-compressed NTFS with
  FlitzFS CPU-only, admitted automatic AMD, settled collective storage and
  foreground I/O during maintenance.
- Include supported ReFS or an appropriate current WinFsp reference as separate
  evidence of feature or framework cost. Record an unavailable comparator
  when it cannot be staged safely; do not treat it as a pass or omit either
  required NTFS arm from a claimed complete comparison.
- exFAT is a secondary common-feature throughput subset, not an equivalent
  durability baseline. PCMark is secondary trace evidence, not a required
  comparison arm or a substitute for the primary matrix.

Hosted or model results do not replace the exact candidate's matched Windows
comparison. A passing comparison does not close the independent packaging,
compatibility or durability gates.

Other OS filesystems can be secondary comparisons in an appropriately controlled
environment, but a different OS/cache/driver stack is a confound, not a fair
direct Windows ranking. Do not install unofficial filesystem drivers on the host.
Provisioning/formatting comparator volumes happens only in disposable isolated
test environments; it does not authorize formatting owner storage.

RAM-backed comparisons remain the development baseline. They measure engine,
namespace, memory movement and compression behavior; they do not establish SSD/
HDD performance, physical flush durability or device endurance. Physical-backend
qualification is a separate final gate, with the owner's existing storage
protected. Record unavailable comparators instead of manufacturing results.

### Plain and native-compressed NTFS

Prepare equivalent disposable targets with the same Windows build, backing,
capacity, allocation unit geometry and documented cache/flush settings. Check
that both handles identify NTFS volumes and that the compressed target supports
per-file compression. Use a freshly created fixture directory for each arm.
Use the ordinary Windows file and folder feature. Exclude CompactOS,
`compact /EXE`, archives and alternate NTFS drivers from this baseline.

1. **Plain NTFS.** Require `FSCTL_GET_COMPRESSION` to return
   `COMPRESSION_FORMAT_NONE` for the fixture directory and its completed files.
2. **Windows' built-in NTFS compression.** Apply ordinary `compact /C` to the
   empty fixture directory or set `COMPRESSION_FORMAT_DEFAULT` with
   `FSCTL_SET_COMPRESSION` on its handle. This is the built-in file and folder
   compression setting, using LZNT1. Create files underneath that directory so
   they inherit its state. For a workflow that preserves source attributes,
   verify the resulting mode before including it in the comparison.
3. **Verify both arms.** Before measurement and after all writes, flush and
   query each completed file with `FSCTL_GET_COMPRESSION`. The compressed arm
   requires `COMPRESSION_FORMAT_LZNT1`. Record the compression attribute,
   queried format, logical bytes and content digest. Reject the pair if native
   compression is unavailable or any file has an unexpected mode. Keep the
   setup and verification times distinct from measured task times.

[Microsoft compact documentation](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/compact) ·
[File and directory compression state](https://learn.microsoft.com/en-us/windows/win32/fileio/compression-state) ·
[FSCTL_SET_COMPRESSION](https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ni-winioctl-fsctl_set_compression) ·
[FSCTL_GET_COMPRESSION](https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ni-winioctl-fsctl_get_compression)

Record baseline and settled volume allocation and the sum of per-file
`GetCompressedFileSizeW` results as different measurements. Keep identical
logical files, verification and metadata workloads. Confirm the requested
DiskSpd caching and alignment options work on every included target before
running that comparison. Alternate across comparators and report cold and warm
trials separately. The 22 November host inventory found neither matched mount
available. The 23 November NTFS guest run exercised FlitzFS backing-file
reclamation and CPU recovery. The native compression comparison remains open. Build the matched benchmark
pair only after the client and candidate support the same benchmarked
operations. Create the compressed arm using the Windows directory feature and
verify completed files, even when the source copy carries attributes. Sum file
allocation and measure enclosing-volume use independently. Count FlitzFS's
protection, namespace, shared dependencies and allocator slack in its complete
cost. Report each baseline's protection and attach costs with the result.
[File storage size API](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getcompressedfilesizew) ·
[Host and image evidence](evidence/sealed-indexed-images-2026-11-22.json) ·
[Guest recovery evidence](evidence/dense-cross-group-2026-11-23.json)

## Corpus and workload design

Freeze a licensed, source-identified, SHA-256/BLAKE3-verified manifest before
testing. Use recognized compression corpora where suitable, plus held-out real
source trees, documents/PDFs, structured text/data, binaries, images/audio/video,
and bounded model/VM-data samples. Verify corpus licensing and current official
download provenance at execution. A long-established frozen corpus remains a
regression control, not sufficient proof of current desktop workloads.

Include exact duplicates, near-duplicate versions, insertions/deletions and
reordered content; dissimilar files; zeros/sparse ranges; already compressed
media; and high-entropy controls. Vary small/large files, directory skew and
file families. Separate training/tuning files from held-out files and report
per-family outcomes, weighted overall totals and adverse cases. Do not derive
weights after seeing which data wins. Stream/admit corpus sizes from current
host resources; never load the entire user filesystem or fill a drive.

Run data I/O, metadata and realistic workflows separately: small random reads,
sequential transfer, mixed read/write, create/open/list/rename/delete, sparse
growth/truncation, mapped I/O and representative application copy/open/save.
Test both single-threaded responsiveness and controlled concurrency. Directory
and extent scaling require populated named files/data, not only sparse sizes
or a million generic object keys.

fio documents that buffers may be reused unless requested otherwise and that
its compression controls synthesize mixtures of random/patterned bytes. Record
`refill_buffers`, patterns, deduplication/compression controls and seeds. Use
such patterns as labeled controls; real files determine realistic compression.
Never present zeros or repeating buffers as a typical-data compression record.
[Current fio controls](https://github.com/axboe/fio/blob/fio-3.43/HOWTO.rst).

## Public compression workloads

### 2026 AIT Data Compression Challenge

Use the complete canonical **AIT Data Compression Challenge 2026 (AITDCC 2026)**
for contemporary general-purpose lossless compression. Preserve the published
split of eight training files (A–H) and eight held-out files (I–P) in addition
to all 16 files together. The organizers publish the complete bytes, SHA-256
hashes, evaluation rules and results. Report FlitzFS results as an independent
evaluation. The challenge's codec results cover different resource limits and
accounting from a complete mirrored filesystem.
[Official benchmark](https://aitdcc.github.io/) · [Dataset and attribution](https://aitdcc.github.io/dataset.html) · [Ribeiro et al. 2026](https://arxiv.org/abs/2606.17712)

Stage the original files and three packing fixtures in a new development
directory. The script checks the size and SHA-256 of every file against the
[pinned catalog](../tools/dev/aitdcc2026-corpus.json). Run the bounded benchmark
processes through the normal Windows development runner.

```powershell
$corpus = 'aitdcc2026-corpus'
$profile = '<path to flitzfs_native_group_maintenance_tests.exe>'
python -B tools/dev/stage_aitdcc2026.py $corpus
& $profile --profile-public-files "$corpus/all.flitz-fixture"
& $profile --profile-public-files "$corpus/test.flitz-fixture"
& $profile --profile-public-files "$corpus/train.flitz-fixture"
```

The profile uses ordinary indexed file writes and runs the collective controller
with modeled idle opportunities. It compactly rebuilds both the pre-maintenance
and post-maintenance images, reopens them on CPU, and compares the complete files.
Report the image and selector sizes, including protected stored objects, index
and metadata. This fixture measures collective packing. The idle cold-codec
rewrite, persistent coherence catalog and mounted I/O have their own test paths.

Run `flitzfs_native_group_maintenance_tests --profile-indexed-pair-oracle FILE`
to price missed matches in a small, fixed cohort. The input is the same
packed corpus fixture. The profile takes the first complete 64 KiB
extent from each eligible file and admits 2–32 extents. It settles
ordinary maintenance, then uses fresh copies of that checkpoint to price
every ordered eligible pair with an ungrouped target and every ordered
merge of complete directly referenced groups. Each accepted change
rebuilds a protected image and verifies all files and a range from each
file through the independent CPU reader. Record the fixture hash, the
eligible pair and merge counts, and complete occupied bytes including
the selector. Use the complete-file profile for storage and range
costs beyond the sampled extents.
[Executed scope and results](evidence/windows-protected-pair-oracle-2026-11-25.json)

Use `--profile-indexed-named-oracle FILE` for a frozen `FLSTREE1` corpus
of up to 32 named files and 64 extents. This variant ingests the whole
tree and prices ordered ungrouped targets, eligible two-extent packs
and bounded mergers from the same selected checkpoint. Each accepted
trial settles a compacted mirror including its selector and verifies
the original paths, all file bytes and a short range from every file.
Replay `--profile-named-seal` on the same input to measure the production
controller's selected sealed footprint and rewrite and range-read costs.
[Matched Khronos and CPython evidence](evidence/windows-short-pack-affinity-2026-11-26.json)

Use `--profile-indexed-subset-reference` on the same Release build to
price a fixed staged candidate of eight related extents and one rejected
extent. The fixture verifies the rejected extent's original object and
revision, the pinned source, and all files and small ranges after
independent CPU reopen. Compare the compacted image plus selector.
The four-release CPython and AITDCC 2026 I–P profiles separately measure
the effect on ordinary automatic discovery.
[Subset and held-out results](evidence/windows-subset-reference-refinement-2026-11-26.json)

Run `flitzfs_native_group_maintenance_tests --profile-indexed-tail-oracle FILE`
to price short last extents inside their complete files. The profile
selects files larger than one extent with a partial last extent,
writes their complete content, and restricts additional trials to the
terminal extents. It prices checked reference pairs and every fitting
pair of independent tails that can share the current packed base.
Each accepted candidate must reduce actual protected occupancy and pass
a full CPU reopen and end-of-file range comparison.
[Executed tail and comparison controls](evidence/windows-shared-compaction-inventory-2026-11-25.json)

Use `--profile-public-compact-selector FILE` with the same fixture and
settings to measure compact selectors. This repeats the full-file
controls with the qualified narrower head and counts its actual length
in every arm. The WinFsp selector footprint fixture reports logical head
length and verified locked memory for matched Windows memory volumes.
[Executed comparison](evidence/windows-compact-volume-selector-2026-11-25.json)

Run `flitzfs_native_group_maintenance_tests --profile-public-reencode FILE`
for independent rebuilds at native Zstandard policy levels 3 and 9 and
three arms using the ordinary stronger staged copy. The latter measure a
cold copy alone, grouping after that copy, and the cold copy after grouping.
Each arm reopens the complete mirrored image, checks short ranges and
verifies all files. Add the selector size to the image size. Sum the stage
write counters for each order, and report private final-compaction
measurements separately from stage traffic.
[Matched order comparison](evidence/windows-collective-cold-order-2026-11-24.json) ·
[Earlier protected-size controls](evidence/windows-protected-prefix-banks-2026-11-24.json)

For standalone codec controls, pass the individual original files to
[lzbench v2.4](https://github.com/inikep/lzbench/releases/tag/v2.4) with
`-elz4,0/zstd,3,12,19/brotli,9 -t0,0 -i1,3 -o4`. Use `-elzma,6` in a
separate run with the same iteration and output settings. Keep each member
as an independent input. Alternate order and report A–H, I–P and A–P totals. Charge
filesystem protection and container overhead in their own measurements.

### Rebuild the frozen source trees

Run the builder from the repository root with a fixture directory you own.
It fetches publisher bytes at the recorded Git commits, checks the Git
blob and SHA-256, applies the recorded slices and generated controls, and
verifies the final digest before exclusively creating each `.flstree` file.
[Corpus builder](../tools/dev/build_frozen_corpus.py)

```bash
for corpus in postgresql sqlite; do
  mkdir -p "$fixture_root/$corpus"
  for layout in revisions-ordered revisions-shuffled short-records-ordered; do
    python3 tools/dev/build_frozen_corpus.py "$corpus" "$layout" "$fixture_root/$corpus/$layout.flstree"
  done
done
```

### SQLite 3.54 held-out source comparison

Rebuild the pinned Release CPU profile. The receipt gives exact publisher
commits, Git blobs, input hashes, generated controls, fixture ordering and
the little-endian `FLSTREE1` field layout. Run the builder above for the
shifted and short slices, seeded noise and three verified fixtures.
[Frozen inputs and executed comparison](evidence/cloud-sqlite-held-out-packing-2026-12-02.json)

1. Run `--profile-named-seal-existing-bands` and `--profile-named-seal`
   with both full-tree fixtures. Run `--profile-named-packed-seal` on
   the ordered tree. Each arm uses 4 KiB failure units and compares the
   same complete named tree after independent encoding, grouping and cold
   recompression, and selected sealing.
2. Run `--profile-indexed-named-pack-portfolios short-records-ordered.flstree`
   with `4096 extents`, `65536 extents`, `4096 memory` and `65536 memory`.
   The `memory` profile bundles inline small files with compact banks and
   a compact selector. Compare each automatic outcome against the frozen
   independent state and the bounded single and multi-pack alternatives
   for that exact layout.
3. Use image plus selector bytes in the selected footprint. Count base,
   tail and selector for the sealed image. Keep the two image stage-write
   totals, final compact, seal workspace writes, and seal publication costs
   on their respective lines. Sample up to 128 bytes at each file midpoint
   and then verify the entire file. Installed Windows, repeated writes after
   selection and physical power loss remain separate qualification steps.

### PostgreSQL 18 held-out source comparison

Use the PostgreSQL 18.6 and 18.7 commits and source paths recorded in the
receipt. Rebuild both full-tree orderings and the six-file short fixture
using the builder above.
Each source has an exact Git blob and SHA-256. The short heap pairs start
at offset 23,347. The unchanged storage-manager pair starts at zero.
Use the recorded prefix and SHAKE-256 seeds for the generated controls.
[Frozen PostgreSQL inputs and results](evidence/cloud-postgresql-held-out-packing-2026-12-02.json)

1. Repeat the same five full-tree and four short-file commands used for
   SQLite, with PostgreSQL's corresponding fixture digests. The benefit
   and range costs belong to the named corpus and exact profile.
2. Compare 4 KiB complete size and stage writes in both maintenance orders.
   Keep the packed and compact selector and range costs. For short records,
   compare automatic packing with the single-pack winner at the same
   settled size. Verify the zero-write outcome at 64 KiB in both layouts.
3. Use the dense and short-file rewrite profiles below to measure
   retained reads, ordinary writes and retirement.

### Dense rewrite after selection

Build the opt-in target from the same pinned CPU Release configuration as
the corpus comparisons. Use the `revisions-ordered.flstree` files from the
builder above.
Pass the PostgreSQL fixture with `postgres/v18.7/heapam.c` and the SQLite
fixture with `sqlite/v3.54.1/src/json.c`. Run these commands once per pair.

```bash
cmake --build "$codec_build" --parallel 1 --target flitzfs_dense_rewrite_profile
for unit in 4096 65536; do
  for arm in independent grouped grouped-cold; do
    "$codec_build/flitzfs_dense_rewrite_profile" "$fixture" "$edited_path" "$unit" "$arm"
  done
done
```

All three arms use a 96 MiB dense RAM backing, 32 MiB per-image admission,
inline small files and automatic CPU compression at level 3 with byte
planes enabled. The first 32 overwrites edit 3,119 bytes across the first
extent boundary and restore the original payload on the last write.
Grouping runs through ordinary CPU maintenance in the two grouped arms.
`grouped-cold` also offers ordinary cold recompression and sealing. The
profile checks initial contents through a fresh independently opened
durable copy. It then samples the same file midpoints, writes 32 further
changes, selects a replacement while holding the old snapshot, verifies
every old file, and retires the old image after the pin drains. The final
independent open checks every directory and byte with zero writes or
fences. Each phase reports backing reads, writes and fences. Extent size
is sampled at each maintenance boundary. The owner count is omitted
when private relocation temporarily has unsettled ownership.

| Source family | Failure unit | Final independent bytes | Final grouped bytes | Independent and grouped reads at the final fixed offsets |
| --- | ---: | ---: | ---: | ---: |
| PostgreSQL | 4 KiB | 1,572,864 | 1,245,184 | 342,130 and 345,491 |
| SQLite | 4 KiB | 1,507,328 | 1,245,184 | 318,015 and 484,783 |
| PostgreSQL | 64 KiB | 1,703,936 | 1,572,864 | 342,130 and 342,624 |
| SQLite | 64 KiB | 1,572,864 | 1,572,864 | 318,015 and 318,015 |

At 4 KiB the cold arm initially selected a sealed image in both families.
The next ordinary rebuild left both cold arms at their grouped arm's final
allocation. At 64 KiB both cold arms stayed on the mirrored image. SQLite
selected zero groups at that unit and spent zero grouping writes and
fences. All twelve cases verified pinned and final selected bytes.
[Phase data, fixture hashes and exact source](evidence/cloud-dense-rewrite-profile-2026-12-02.json)

### Dense rewrite with earlier-file retirement

Pass the older revision's directory prefix as a final argument to
`flitzfs_dense_rewrite_profile`. Use `postgres/v18.6/` with the PostgreSQL
pair and `sqlite/v3.54.0/` with the SQLite pair. Run `independent`, `grouped`
and `grouped-cold` at both failure units. Keep the same edited file and frozen
input as the dense rewrite profile above. Repeat with all earlier files kept.

The profile deletes the earlier files through ordinary session disposition
and close. It keeps their directories in the namespace to isolate the file
retirement. A retained pre-edit snapshot must still return every original
file after publishing the replacement. Retirement waits for the snapshot to
drain, and CPU inspection of the durable backing then checks every surviving
file and directory. `retired_sources` reports the delete work and
`retired_final` reports surviving shared bases and members.

| Source family | Failure unit | Independent final file | Grouped final file | Surviving grouped members / bases |
| --- | ---: | ---: | ---: | ---: |
| PostgreSQL | 4 KiB | 1,310,720 B | 1,245,184 B | 10 / 7 |
| SQLite | 4 KiB | 1,245,184 B | 1,179,648 B | 10 / 9 |
| PostgreSQL | 64 KiB | 1,441,792 B | 1,441,792 B | 3 / 2 |
| SQLite | 64 KiB | 1,310,720 B | 1,310,720 B | 0 / 0 |

The existing grouping engine saved 64 KiB in both 4 KiB cases. Measure
retirement I/O and backing read cost alongside that saving. These runs use the
current materialized shared bases and the dense RAM model.

At 4 KiB, enabling cold sealing saved another 128 KiB for PostgreSQL and
64 KiB for SQLite at initial settlement. It added 2,497,522 and 2,460,147
bytes of initial settlement writes and 30 and 36 fences, respectively.
After the next writes and full retirement, final file sizes and fixed-range
read bytes matched ordinary grouping in both families, with old files retained
or removed. The 64 KiB runs kept the mirrored form and matched ordinary
grouping. All 24 runs verified every retained and final file through CPU reads.
Include the next rewrite and retirement when judging an initial sealing gain.
[Retirement evidence](evidence/cloud-context-retirement-review-2026-12-03.json) ·
[Cold sealing comparison](evidence/cloud-cold-seal-retirement-2026-12-03.json)

### Cold sealing after the last edit

Run the same trace with `grouped-deferred-cold`. This arm waits until the old
snapshot has released and ordinary compacted allocation has settled. It then
offers the existing cold maintenance mode. The `quiescent_settlement` row
reports the added copy, publication and physical retirement. The profile
checks fixed ranges through the new selection and audits the durable image.

When comparing new-seal verification, use the `prepare_image` action's
read count within `quiescent_settlement`. Compare backing bytes, writes,
fences and independent readback alongside it. On the 4 KiB RAM replay,
the read count fell from 1,148 to 1,099 for PostgreSQL and from 1,128 to 1,081
for SQLite. Both 64 KiB volume offers declined and serve as controls.
[Matched sealing evidence](evidence/cloud-paired-seal-verification-2026-12-04.json)

| Source family, earlier revision removed | Failure unit | Ordinary grouping | Sealed after the last edit | Added seal writes | Final range reads, ordinary and sealed |
| --- | ---: | ---: | ---: | ---: | ---: |
| PostgreSQL | 4 KiB | 1,245,184 B | 1,114,112 B | 2,750,899 B | 272,241 B and 290,816 B |
| SQLite | 4 KiB | 1,179,648 B | 1,048,576 B | 2,512,493 B | 250,668 B and 225,280 B |
| PostgreSQL | 64 KiB | 1,441,792 B | 1,441,792 B | 0 B | 270,512 B and 270,512 B |
| SQLite | 64 KiB | 1,310,720 B | 1,310,720 B | 0 B | 249,394 B and 249,394 B |

Both 4 KiB cases with earlier files kept also saved 128 KiB from ordinary
grouping. All four 64 KiB offers made zero writes or fences. The PostgreSQL
retirement seal used 36 additional fences and SQLite used 30. The modeled
results justify testing how long the final space saving survives when writes
resume. The profile does not select a new production scheduling policy.
[Quiescent sealing evidence](evidence/cloud-quiescent-cold-seal-2026-12-03.json)

### Writes after reopening a cold image

Pass a final resumed write count from 1 through 32 after the retirement
prefix. Use an empty prefix argument to keep the older revision. The profile
closes the session after the final grouping or sealing phase, reopens it and
applies that many changes to the same 3,119-byte range across an extent
boundary. It verifies the retained pre-write snapshot, lets ordinary
reclamation settle after that pin drains, then independently audits the durable
image. Compare `resumed_start`, `resumed_writes` and `resumed_settlement` for
the `grouped` and `grouped-deferred-cold` arms.

| Source family, earlier revision removed | Resumed writes | Ordinary grouped settled bytes | Deferred seal settled bytes |
| --- | ---: | ---: | ---: |
| PostgreSQL | 1 | 1,376,256 | 1,245,184 |
| PostgreSQL | 8 | 1,245,184 | 1,245,184 |
| SQLite | 1 | 1,310,720 | 1,179,648 |
| SQLite | 8 | 1,179,648 | 1,179,648 |

At 4 KiB, a single resumed write kept both sealed bases and their 128 KiB
advantage. Eight writes triggered ordinary compaction, and the final allocation
tied in both corpora. Writable reopen of the sealed backing read an additional
1,109,466 bytes for PostgreSQL and 1,077,211 bytes for SQLite. Each arm used
four reopen fences and the write fence counts matched. These are backed byte
counts from the dense RAM model. The useful lifetime on a mounted workload
depends on its actual reopen and write pattern.
[Resumed-write comparison](evidence/cloud-cold-seal-reopen-writes-2026-12-03.json)

### Solid archive density reference

Rebuild the frozen revision fixtures. Apply the last regular profile edit at
byte 65,517 using 3,119 bytes from the fixture generator with seed 12,938.
Keep each directory from the original namespace. For the retirement arm,
remove the earlier revision's files. Serialize a deterministic USTAR and
compare lexical file order with order by the path suffix after the first two
components. Encode the entire stream with single-threaded XZ presets 6 and 9
and Zstandard level 19. Decode the whole stream and compare each member name
and payload with the prepared view. The receipt specifies the exact metadata,
tool versions and flags.

| Source family, earlier revision removed | Best solid archive bytes | Deferred sealed volume bytes at 4 KiB |
| --- | ---: | ---: |
| PostgreSQL | 198,388 | 1,114,112 |
| SQLite | 183,876 | 1,048,576 |

Keeping the earlier revision added 480 bytes to the best PostgreSQL solid
archive and 172 bytes to SQLite. Use these as offline full-read density
references. The writable volume comparison includes independent range
access, its index, selector, protection and allocator. Attribute those bytes
before drawing conclusions about the savings from another payload encoding.
[Solid archive evidence](evidence/cloud-solid-archive-reference-2026-12-03.json) ·
[Matched writable volume results](evidence/cloud-quiescent-cold-seal-2026-12-03.json)

### Measure grouped snapshot range batches

Run `flitzfs_native_indexed_volume_tests --query-pages` to read four ranges
from two files sharing one base. The last request crosses EOF. Both failure
units use one base read instead of four and read 76,343 backing bytes
instead of 273,359. A fresh batch checks the base again. A surviving copy
still serves reads, and unreadable bases or members fail the batch.

For the corpus comparison, rebuild the pinned PostgreSQL and SQLite revision
fixtures with the dense rewrite profile. Compare independent, grouped and
grouped-then-cold policies at 4 KiB and 64 KiB. From each file request up to
1,024 bytes at the start, halfway through the file, 19 bytes before the
first 64 KiB boundary, and 75 bytes before EOF. Clamp offsets to the file.
Sort the requests by path suffix after the first two components, then use
the same requests shuffled with MT19937 seed 207198. Read each order from a
fresh inspected view, then repeat against that same view. Include the first
settled selection and the final one after the profile's edits.

The paired runs kept the same complete protected file sizes and exact
payloads. Backing bytes fell in 46 of 96 batches, by up to 20.27%, and tied
in the rest. The two 4 KiB initial cold selections had sealed bases. Their
read savings ranged from zero to 20.27%, depending on the corpus and order.
These are backing reads in the RAM model. The same trace on the installed
host can measure callback latency, queueing and provider reads separately.
[Grouped range batch evidence](evidence/cloud-grouped-range-batches-2026-12-03.json)

### Measure native handle lookup

Fill the 256-context session table by alternating opens of two files
with different payloads. Verify every handle through the public read
path. On Linux Release builds, time the session's checked slot lookup
directly so namespace, codec and provider costs stay outside the sample.
Run five batches of 262,144 lookups for slots 0, 63, 64, 127 and 255.
Repeat with `(73 × index + 149) mod 256` for uniform traversal. Require
equal slot results and zero provider calls during the direct lookup.
The median CPU time was 14.773 ms for the full-table traversal before
direct addressing and 3.732 ms after it. At slot 255 the median was
25.446 ms and 3.560 ms respectively. The slot 0 medians were 3.692 ms and
3.724 ms.

Run `flitzfs_native_session_tests --invariants` for the public entry
points. Recycle a slot at capacity, open a different inode in it and
verify that the stale alias is refused before backing access. Preserve
the provisional, overwrite, Cleanup and Close fault suites for both
build variants. Use an installed callback replay for end-to-end latency.
[Handle lookup evidence](evidence/cloud-native-handle-slot-lookup-2026-12-04.json)

### Measure context and delete intent checks

Use a managed indexed volume with its selector and image in RAM. Time
five batches of 131,072 calls to the session's handoff readiness check.
Test empty ownership, 1, 16, 64 and 256 active handles, and one handle in
the last slot after closing the others. Also test a provisional open, a
retained delete latch and the empty table after final retirement.
Record provider reads and writes across each timed batch.
The last-slot case went from 34.355 ms to 1.578 ms of median CPU time.
The full table went from 45.057 ms to 33.517 ms. The provisional refusal
went from 0.920 ms to 1.027 ms. All nine cases made identical readiness
decisions and issued zero provider reads and writes.

Run the context and initial-delete suites for the public entry points.
Retain separate latches for two inodes, retire the first and create a
third latch. Check the surviving intent with both disposition policies.
Compare the complete Go seal replay at both failure units and retain
independent selected and held-view readback.
[Context and delete intent evidence](evidence/cloud-live-context-checks-2026-12-04.json)

### Measure writable attach allocations

Run `flitzfs_native_indexed_volume_tests --profile-indexed-reopen` with
packed and standalone inodes at both failure units. Include many short
directories, a few wide directories, ordered names and a fixed permutation.
Alternate baseline and candidate processes. Use the same test and core
objects for both arms except for the source file under test.

On Linux, scope allocation instrumentation to the call to
`NativeFileSession::resume_closed_indexed_volume`. Record calls and requested
bytes reaching scalar C++ `operator new`. Record reopen CPU time separately
and reconcile backing reads, both flushes, zero backing writes and durable
image and selector digests before comparing either cost. Use the independent
readback to check every file. The result measures allocation traffic in the
CPU model. Installed startup latency and peak working set need their own
measurements.
[Directory audit comparison](evidence/cloud-indexed-directory-audit-scratch-2026-12-04.json)

### Attribute writable attach reads by record and fence

Run both modes with the same layout, file count, failure unit, directory
count and optional permutation seed. Repeat for packed inodes, standalone
inline inodes and external data extents.

```sh
flitzfs_native_indexed_volume_tests --profile-indexed-reopen packed 8192 4096 16 19031
flitzfs_native_indexed_volume_tests --profile-indexed-attach-traffic packed 8192 4096 16 19031
```

The metered arm builds an independent physical census before the timed
attach. It attributes image bytes to the checkpoint region, object tree
pages, namespace root, native name and extent index, inode frames, data
extent frames and other ranges. It counts every request that touches a
category, so a request can appear in several categories. The byte counts
partition each request. Attribute work before the image fence, between
the fences and after the selector fence. Use the unmetered arm for
timing because the census and attribution add CPU work.

Compare complete provider counts, both fences, zero writes and durable
hashes before comparing record roles. Independently verify selected file
names, inode bindings and data. The packed 8,192-file arm read 9.96 MB
with ordered names and 20.64 MB with the fixed permutation at the same
failure unit. Object-tree traffic went from 2.53 MB to 13.24 MB while
inode-frame traffic stayed close to 6.05 MB.

| 32,768 files in 16 directories | Ordered attach reads | Shuffled attach reads | Ordered object-tree reads | Shuffled object-tree reads |
| --- | ---: | ---: | ---: | ---: |
| Packed inodes | 40.58 MB | 137.39 MB | 11.02 MB | 105.35 MB |
| Standalone inline inodes | 69.66 MB | 95.70 MB | 27.51 MB | 48.43 MB |
| External data extents | 113.82 MB | 188.59 MB | 46.33 MB | 116.33 MB |

The packed result shifted with locality. At 32,768 shuffled files
object-tree pages accounted for 77% of image reads. Object-tree reads
explain 97% of the increase from the ordered control. Both failure units
read identical bytes for each shape. Request counts differed. All 108
matched writable attaches reproduced the same provider traffic and
both durable digests as their unmetered controls.
[Matched attach role measurements](evidence/cloud-indexed-attach-read-roles-2026-12-04.json)

### Compare selected ownership with settled allocator context

Run the original indexed ownership comparison and the dense selected-owner
control on the same raw CPU build. The latter binds the changed-object
comparison to the current writer, selected image and epoch, actual paired
selector, settled allocation revision and one live provider capacity sample.
The prior view is independently audited and held through the mutation.
Both the shadow and complete-audit arms use the same selector and provider
observation; preparation of the two snapshots is outside the measured
image-read budget.

```sh
ctest --test-dir "$build" --no-tests=error --output-on-failure --parallel 1 \
  -R '^bounded_native_(indexed_ownership_shadow|volume_file_dense_selected_ownership)$'
flitzfs_native_volume_file_tests --profile-dense-selected-ownership
```

The bounded test uses 48 small files and a cross-extent payload; the profile
uses 256 small files. Each covers create, cross-boundary overwrite, move
and unlink, both failure units and inline or packed inodes. Compare the
following summed provider reads across eight matching operations per row:

| Population and layout | Changed ownership + selector | Full audit + selector | Cases using fewer bytes |
| --- | ---: | ---: | ---: |
| 48 inline | 2,458,224 | 2,924,394 | 6/8 |
| 48 packed | 2,580,484 | 2,811,542 | 6/8 |
| 256 inline | 2,595,860 | 5,370,274 | 8/8 |
| 256 packed | 2,717,336 | 3,664,654 | 6/8 |

Each selector observation reads 131,072 bytes and samples provider capacity
once. The same checkpoint needs zero additional image reads. A stale or
foreign current view and a selector budget one byte short refuse without
provider access. An image-read budget one byte short performs no selector
or provider sample. Unknown provider content revision is recorded as zero;
a nonzero revision must match before and after the complete observation.
Rotation, missing provider capacity and selector read failure refuse the
shadow. Every supported mutation keeps the old view exact and the selected
image independently readable. No comparison writes or fences the backing.

The full audit still owns writable admission, and neither a zero provider
revision nor this in-process observation proves cross-restart continuity.
In particular, packed overwrites at both observed populations cost more
than the full audit. Price changed-record work and the cost of a deferred
comparison before proposing a real startup decision.
[Selected ownership and allocator evidence](evidence/cloud-dense-selected-ownership-shadow-2026-12-05.json)

### Price a failed ownership comparison before fallback

Use the same dense ownership replay but cap image reads at one quarter,
one half, three quarters or all of the earlier measured full-audit bytes.
For each cap, run one arm with only the image-read cap and a second with
both the changed-record-work and image-read cap. This uses only the
completed earlier audit, not the current operation's future full-audit
measurement. Each successful comparison must reproduce the unrestricted
result; each refusal must stay within the read cap and avoid selector or
provider sampling. Add the matched full-audit and selector cost to the
actual refused reads when scoring a fallback. This is a byte-count model,
not a measurement of latency after an actual mounted fallback.

```sh
flitzfs_native_volume_file_tests --profile-dense-ownership-budget-training > "$training"
python3 tools/dev/evaluate_ownership_budget.py training "$training" "$freeze" "$train_report"
# Only after freezing on the 48- and 256-file cross-extent cases:
flitzfs_native_volume_file_tests --profile-dense-ownership-budget-holdout > "$holdout"
python3 tools/dev/evaluate_ownership_budget.py holdout "$holdout" "$freeze" "$held_report" --training-log "$training"
```

The 32 training cases (256 budget arms) select a three-quarter cap for
both read and changed-record budgets. It admits 24 cases, with 270,080
wasted read bytes in refused cases, and reduces modeled total reads from
14,770,864 (full-only) to 10,146,684. The unrestricted shadow would use
10,351,904 bytes but has no prospective read bound derived from the earlier
audit. The rule was committed before executing the independent 128-file
interior-overwrite cases. Their 128 arms pass all exact checks, and the
frozen cap uses 4,941,416 bytes including fallback, versus 6,856,208 for
full-only and 5,106,256 for unrestricted shadow. It admits 12 of 16 cases
with 135,040 wasted bytes; the larger dual cap ties it. Across the training
and held-out matrix, no rule changes startup admission. This is a candidate
read-cost bound for a future qualified provider-continuity proof; measure
actual fallback service time and audit-history validity on the installed
client before using it.
[Ownership budget training, freeze and held-out evidence](evidence/cloud-ownership-budget-admission-2026-12-05.json)

### Share packed audit scratch between frames and object-tree pages

Compare the original frame cache with one eighth and one quarter of the
remaining scratch assigned to object-tree lookups. The shared allowance
also covers the extent-owner table. Reserve the lookup share after
accounting for that table. Return the share to inode frames if the
lookup cache is unavailable. Destroy the lookup cache after the
namespace walk and verify both copies in the independent inventory.

| Shuffled packed image | Before first fence, original | Before first fence, quarter share | Image read calls, original | Image read calls, quarter share |
| --- | ---: | ---: | ---: | ---: |
| 8,192 files, 16 directories | 17.24 MB | 5.32 MB | 8,849 | 5,939 |
| 32,768 files, 16 directories | 124.44 MB | 35.09 MB | 53,272 | 45,595 |
| 131,072 files, 64 directories | 1.98 GB | 824.68 MB | 742,987 | 474,927 |

The table uses 4 KiB failure units. The high-scale case uses a second
permutation seed. The 32,768-file unmetered model took 145.4 ms of median
CPU time in the original arm and 75.8 ms with the quarter share.
The quarter share reread some inode frames more often and delivered the
smallest total byte count across the tested splits. The standalone and
external-extent controls kept their original traffic. The exact
implementation reproduced the table, preserved both fences and durable
digests, and detected a transient packed peer change in both the
independent inventory and the post-selector checks.

A held-out mix uses 513-byte files for every eighth ingest ordinal
and the original 17-byte files for the rest. In the 32,768-file shape,
pre-fence reads fell from 168.03 MB to 61.53 MB at both failure units.
Data-extent traffic stayed at 5.45 MB. Both arms used raw encoding and
recovered every file through the independent reader.
[Audit scratch split evidence](evidence/cloud-packed-attach-audit-split-2026-12-04.json)

### Charge decoded audit pages by their allocated size

Keep the same namespace audit budget and compare both builds with
`--profile-indexed-attach-traffic`. The original lookup cache reserved
the maximum decoded page size for every entry. Charge the actual
decoded entry or child vector capacity, plus the existing table
allowance. A page that exceeds the remaining allowance uses the
ordinary checked branch or leaf path.

| Shuffled model at 4 KiB | Original pre-fence reads | Pre-fence reads with actual page charges |
| --- | ---: | ---: |
| Packed, 65,536 files | 168.67 MB | 97.33 MB |
| Packed, 131,072 files | 824.68 MB | 465.41 MB |
| Standalone inline, 32,768 files | 67.96 MB | 49.82 MB |
| External extents, 32,768 files | 140.01 MB | 73.10 MB |

The 32,768-file packed control already fit the relevant pages in the
original budget and read the same bytes. Compare the complete image and
selector digests, both fences and independent recovery in every arm.
The two unmetered 131,072-file CPU comparisons gave medians of 1.02 s
versus 0.73 s and 1.14 s versus 1.16 s. Use repeated installed traces
to establish the latency effect.
[Page accounting and exact recovery](evidence/cloud-audit-page-charge-2026-12-04.json)

### Measure indexed compaction handoff

Run `flitzfs_volume_head_tests --indexed-handoff`. The fixture builds an
indexed image with 256 files and a scratch copy at each failure unit. It
compares both an exact copy and a copy that packs eligible inline inodes.
A separately built image with altered file data still passes its own
verification and is refused during byte comparison before selector writes.
The good copy advances the selector once and independently reopens with
every file intact.

Count the source and target I/O from the public `publish_compacted` call,
including the independent checks and target fence. At both failure units,
the exact copy now reads 3,903,116 bytes, down from 13,667,980. The packed
inode copy reads 3,692,155 bytes, down from 13,063,803. The target fence,
two selector fences and image extents matched in every pair.

For interruption coverage, start each run from the original durable
selector and copied target. Model failure before and after the target flush
and at each selector write and flush. Reopen through the recovered selector
and compare all 256 files. The 80 matched interruptions selected the same
image as the control in every case. The measurements use RAM backing.
[Indexed handoff evidence](evidence/cloud-indexed-handoff-query-2026-12-03.json)

### Attribute the settled packed-file footprint

The dense rewrite profile prints `initial_selected_footprint` after the
first settlement and `selected_footprint` after the edits and retirement.
Each measurement independently verifies the durable volume and counts
live encoded extent objects, native name-index objects, inode and root
objects, paged index pages, frame headers and replicas. Encoded inode totals
can include inline file contents. For a sealed image it counts folded
records once, charges current mirror copies in the writable tail and measures
the additional stripe storage. The image control area includes the root
reservation and, for sealed images, the tail control prefix.

The outer map accounts for the head, advice area, allocator controls,
reusable space, retired tail and mapped storage outside those controls and the
selected image. The selected history and alignment column accounts for the
remaining mapped space inside the selected allocation, including unused
frame space and rounding to dense allocation units. The reported byte
categories add up to the durable file size. The earlier `independent_reopen`
line records read traffic before this attribution walk.

| Final 4 KiB sealed image after revision retirement | PostgreSQL bytes | SQLite bytes |
| --- | ---: | ---: |
| Volume head, advice area and outer allocator controls | 524,288 | 524,288 |
| Inner image controls | 147,456 | 147,456 |
| Encoded extent objects, including shared bases | 258,963 | 240,380 |
| Name index, inode and root objects, paged index and record headers | 10,626 | 11,853 |
| Stripe overhead | 114,688 | 106,496 |
| Selected history and alignment | 58,091 | 18,103 |
| Complete file | 1,114,112 | 1,048,576 |

The four 64 KiB arms in each corpus all ended at the same respective file
size, even when PostgreSQL grouping lowered encoded extent bytes. At 4 KiB,
deferring the seal dropped the mirrored copy cost of the same selected
extent encoding and added stripe overhead. After one resumed write, tail
replicas and alignment grew while the older base remained sealed. The
eight-write run returned to a mirrored image. All 20 modeled footprints
match the previously verified settled sizes.
[Matched footprint evidence](evidence/cloud-selected-footprint-2026-12-03.json)

### Go source size and retirement comparison

Freeze the ordered and expanded Go trees. Each has files from Go 1.26.0
and 1.27.4 and separately generated incompressible controls. The two
trees contain 376,424 and 1,763,237 logical bytes before retirement. Use
the same write history, held reader, earlier-revision deletion and CPU
reopen for independent and grouped encoding, with and without a deferred
seal. The deferred arms offer the same cold step after reader retirement.

```sh
mkdir -p "$fixture_root/go"
for layout in revisions-ordered revisions-expanded; do
  fixture="$fixture_root/go/$layout.flstree"
  python3 tools/dev/build_frozen_corpus.py go "$layout" "$fixture"
  for unit in 4096 65536; do
    for arm in independent grouped independent-deferred-cold grouped-deferred-cold; do
      flitzfs_dense_rewrite_profile "$fixture" current/go/parser/parser.go "$unit" "$arm" prior/
    done
  done
done
```

| Corpus and failure unit | Initial grouping savings | Final mirrored | Final with deferred seal | Seal writes, independent encoding |
| --- | ---: | ---: | ---: | ---: |
| Ordered, 4 KiB | 64 KiB | 896 KiB | 896 KiB | 1,837,147 bytes |
| Ordered, 64 KiB | 0 KiB | 1,024 KiB | 1,024 KiB | 0 bytes |
| Expanded, 4 KiB | 320 KiB | 1,984 KiB | 1,536 KiB | 4,592,215 bytes |
| Expanded, 64 KiB | 0 KiB | 2,048 KiB | 1,984 KiB | 4,650,231 bytes |

Each final column ties between independent and grouped encoding. On the
expanded 4 KiB seal, independent encoding uses 1,236,992 fewer modeled
backing read bytes during independent reopen than grouping followed by
the seal. The expanded 64 KiB grouping pass wrote zero bytes and read
6,748,683 bytes. Rerun the expanded tree with no `prior/` argument to keep
the earlier files through the same edits and reader drain. At 4 KiB,
grouping then saved 320 KiB mirrored and 192 KiB after sealing. At 64 KiB,
grouping still tied and the deferred seal saved 256 KiB with either
encoding. The sealed 4 KiB control regions after retirement account for 656 KiB in
both trees, about 73% of the ordered volume and 43% of the expanded
volume. The smallest verified static archives for the same retired files
take 93,848 and 612,712 bytes. The solid archives require full-stream
decode in this benchmark, and the writable volumes include indexed
range access and protected publication.
[Frozen inputs, complete measurements and solid controls](evidence/cloud-go-held-out-packing-2026-12-04.json)

### CMake module evolution and protection geometry

The ordered fixture pairs ten CMake modules from 4.4.0 and 4.5.1 and adds
two incompressible files. Freeze both releases and the complete named tree
before comparing policies. Each arm writes the same history, retains a reader
through publication and verifies every surviving byte with an independent CPU
reader. Use the same `FindPython/Support.cmake` edit and run both with `prior/`
retired and with its files still selected.

```sh
fixture="$fixture_root/cmake-revisions.flstree"
python3 tools/dev/build_frozen_corpus.py cmake revisions-ordered "$fixture"
for prefix in '' prior/; do
  for unit in 4096 65536; do
    for arm in independent grouped independent-deferred-cold grouped-deferred-cold; do
      flitzfs_dense_rewrite_profile "$fixture" current/Modules/FindPython/Support.cmake "$unit" "$arm" "$prefix"
    done
  done
done
python3 tools/dev/measure_frozen_solid.py "$fixture" \
  --fixture-sha256 cb56f88db466ca7557c5423a9acb14d20f143b9f317e7c4258090a1750ccbc0f \
  --edit-target current/Modules/FindPython/Support.cmake --zstd "$zstd_1_6_0"
```

| Prior revision | Modeled failure unit | Independent mirror | Grouped mirror | Independent deferred seal | Grouped deferred seal |
| --- | ---: | ---: | ---: | ---: | ---: |
| Retained | 4 KiB | 1,152 KiB | 1,024 KiB | 1,024 KiB | 960 KiB |
| Retired | 4 KiB | 960 KiB | 960 KiB | 896 KiB | 896 KiB |
| Retained | 64 KiB | 1,280 KiB | 1,280 KiB | 1,280 KiB | 1,280 KiB |
| Retired | 64 KiB | 1,152 KiB | 1,152 KiB | 1,152 KiB | 1,152 KiB |

At 4 KiB, grouping the retained revisions saved 128 KiB in the mirror and
raised the sampled read traffic from 686,785 to 866,733 bytes. After the
earlier files retired, both sealed arms occupied 896 KiB. The grouped arm
read 372,736 bytes for the same sampled ranges, versus 184,320 bytes for
independent encoding. The 64 KiB grouping pass still committed one group
and issued five fences. Both complete footprints tied at that geometry.

The smallest verified full-stream archives occupied 120,808 bytes with the
earlier revision and 119,464 bytes after retirement. The archived data includes
the same foreground edit and namespace. These results price static density
alongside the checked writable footprint, including two noise files, indexes,
allocation controls and failure isolation.

For the independent-pack floor replay, use `grouped-deferred-cold` with
`"$prefix" 1,0 2 first-warm`, then repeat with `first-warm-pack-floor`.
The screen saved 939,593 discovery read bytes at the 64 KiB failure unit and
added 16,657 at 4 KiB in both lifetime arms. Each pair kept the same initial
and final footprint, writes, fences and verified payloads. The automatic
geometry comparison below measures the effect of this policy on all four
held-out source families.
[Frozen CMake inputs, complete footprints, screening and archive controls](evidence/cloud-cmake-held-out-packing-2026-12-04.json)

### Measure compact paired selector placement

The shadow arm uses two 4 KiB selector slots in one 64 KiB dense
allocation on modeled 4 KiB storage. The existing allocation reserves one
64 KiB slot per selector. Keep advice, image roots, allocation unit, selection
logic and the replay fixed. At a modeled 64 KiB failure unit both arms use
the current selector.

| Complete settled file at 4 KiB | Current bytes | Shadow bytes |
| --- | ---: | ---: |
| PostgreSQL grouped, mirrored | 1,245,184 | 1,179,648 |
| PostgreSQL grouped, sealed after retirement | 1,114,112 | 1,048,576 |
| SQLite grouped, mirrored | 1,179,648 | 1,114,112 |
| SQLite grouped, sealed after retirement | 1,048,576 | 983,040 |

One 64 KiB slot accounts for each reduction. All other footprint columns
match across the eight arms. Independent CPU reopen matches the selected
and retained file bytes and performs zero writes. With
`flitzfs_native_volume_file_tests --dense-session-cuts`, the current and
shadow builds each pass 534 modeled interruption cases and 1,664 checks.
This replay starts from an established volume. A fixed failure unit in the
test harness supplies the shadow read width. The evidence records the exact
scratch edits, build and result identities.
[Compact paired selector evidence](evidence/cloud-compact-paired-shadow-2026-12-03.json)

### Replay persisted compact selector geometry

The second shadow stores the 4 KiB slot width in each dense anchor's checked
header. The test reopens the exact selector extent from that field while
keeping the advice and image offsets fixed. Versions 1 and 2 continue to
describe 64 KiB selector slots. Version 3 always carries the existing
checked relocation extension, including at the initial generation.

| Initial creation failure unit | Boundaries | Readable after a cut | Refused after a cut |
| --- | ---: | ---: | ---: |
| 4 KiB compact | 82 | 47 | 199 |
| 64 KiB current | 144 | 47 | 385 |

Run three modeled failures per boundary. Every readable result retains an
exact initial image and accepts a subsequent write. Each refusal leaves the
backing untouched. The established-volume replay adds 534 interruption
cases, and the relocation control covers 27 cuts per format. The same
eight settled footprint comparisons retain the original one-slot saving
and exact CPU readback.

The 36 interchange checks include an identical 64 KiB fixture from both
writers, refusal of intact version 3 anchors by the current reader, a
read-only reopen of a compact volume on a modeled 64 KiB provider, and
writable refusal on that provider before any writes or fences. The shadow
also writes and reopens the persisted 4 KiB layout on a modeled 512-byte
provider. Zeroing one anchor and one selector at a time leaves the remaining
copies readable and repairable. A read exception from one anchor can use
its peer. In this experiment a read exception from one selector returned a
storage failure in both layouts. The current independent reader verifies the
surviving selector and its bound image if one selector read fails.
[Current recovery contract](VOLUME_HEAD.md#publication-and-recovery)

For reproduction, use an isolated copy of the receipt's base tree and apply
the recorded patch with `git apply --unidiff-zero`. Build
`flitzfs_native_volume_file_tests` and run `--compact-geometry`,
`--dense-session-cuts`, and `--dense-tail`. Link
`tests/peer_transfer.cpp` once against the base raw core and once against the
shadow raw core as `transfer-control` and `transfer-shadow`. Run
`tests/run-transfer.py` with the directory holding those two executables.
Use the same pinned revision inputs and codec build for the footprint
replay. Test-volume bytes stay in RAM throughout.
[Persisted geometry evidence](evidence/cloud-compact-paired-geometry-2026-12-03.json) ·
[Exact scratch patch](evidence/cloud-compact-paired-geometry-shadow.patch)

### Defer packed advice until a funded maintenance offer

The shadow leaves the advice range unmapped on a new dense volume. It keeps
the current range addresses and journal encoding. Reopen offers deferred
creation only when the checked allocation map shows an empty advice range.
An explicit maintenance offer charges the first 262,144 committed input
bytes against the existing journal initialization. Foreground operations
and underfunded offers leave the advice range empty.

| Modeled packed file | Eager complete bytes | Deferred complete bytes |
| --- | ---: | ---: |
| Empty payload, 4 KiB failure unit | 720,896 | 589,824 |
| 109-byte payload, 4 KiB failure unit | 786,432 | 655,360 |
| Empty payload, 64 KiB failure unit | 1,048,576 | 917,504 |
| 109-byte payload, 64 KiB failure unit | 1,179,648 | 1,048,576 |

These are complete file sizes. The empty shadow saved 262,368 bytes of
initial writes at each failure unit. The footprint saving held across
reopen and until the first funded offer. After the offer, both arms
occupied the same number of bytes. All 60 offer interruptions retained
exact user data and allowed further writes from a fresh owner. The 32
branches with no advice mapping retried with the exact charge. Full
backing refused the optional work without writes.

In the matched PostgreSQL and SQLite revision tests, the shadow offers
advice after the initial write history and before group discovery. All
four cases tie the control on group count, sealed state and every settled
footprint column. At 4 KiB, the later layout added about 394 kB of reads,
66 kB of writes and four barriers during quiescent settlement for each
corpus. The allocator's placement at materialization matters to this
trade-off.

Apply the exact patch to an isolated copy of the receipt's base tree with
`git apply --unidiff-zero`. Build the raw core and the codec dense rewrite
profile. Compile `tests/deferred_advice_probe.cpp` against the raw core.
Define `FLITZFS_DEFERRED_ADVICE_SHADOW=1` when building the shadow probe
and profile. The control builds use the base core and those same two
harnesses without the definition. Run the probe and the prepared revision
replays in `grouped-deferred-cold` mode at both failure units.
[Deferred advice evidence](evidence/cloud-deferred-packed-advice-2026-12-03.json) ·
[Exact scratch patch](evidence/cloud-deferred-packed-advice-shadow.patch)

The integrated opt-in successor does **not** reuse the scratch shadow's
zero-input restart assumption. An unmapped area cannot prove whether
earlier optional work was lost. For a new session the baseline is zero;
on explicit deferred reopening it is the current committed input. The
existing funded path must independently verify the charge, and only an
admitted, serialized idle owner may materialize the area. Partially mapped
areas do not enroll again. Default eager creation and default reopening
are unchanged; this is not an on-disk format change.

Run `ctest -R '^bounded_native_volume_file_deferred_dense_advice$'` in raw,
codec-enabled and sanitizer configurations. The deterministic fixture
compares complete eager/deferred physical EOF for the same 109 bytes at
each modeled failure unit, checks the one-byte-short and exact funding
boundaries, and tests 60 cuts during materialization, independent reads
and further writable recovery. On a driver-free Windows native build,
`bounded_winfsp_deferred_dense_advice` checks the callback maintenance offer,
resource refusals and independent readback. The 128 KiB result is a
pre-funding saving, not a promise to reduce mature or total lifetime
footprint. For subsequent policy evaluation, pair eager/deferred histories
on identical input, include frequent restart/quiet periods and count
provider reads, writes, fences, EOF, allocation and time to advice
availability. Keep the default until matched evidence supports a change.
[Integrated policy evidence](evidence/cloud-deferred-dense-advice-policy-2026-12-05.json)

### Compare deferred advice across owner lifetimes

Use the same prepared CMake, SQLite, Go and PostgreSQL named fixtures as
the [cohort comparison](evidence/cloud-seal-cohort-geometry-2026-12-04.json).
Build `flitzfs_dense_rewrite_profile` with the pinned CPU codecs. Give
both policies the same complete initial namespace and fill the files in
fixture order, 131,072 acknowledged input bytes per quiet window.

```text
flitzfs_dense_rewrite_profile --advice-cadence FIXTURE.flstree UNIT MODE CADENCE
```

Run all combinations of failure unit 4096 or 65536, mode `eager` or
`deferred`, and cadence 0 (continuous owner), 1 (fresh owner every
window), or 2 (fresh owner every two windows). Name the 48 logs
`COHORT-UNIT-CADENCE-MODE.log` where cohort is `cmake`, `sqlite`, `go`
or `postgresql`. Run
`python3 tools/dev/evaluate_advice_cadence.py LOG_DIRECTORY`. The
evaluator checks exact restart funding, mapping and provider totals.
The matrix settles release-backing work, permits up to 4,000 group
opportunities and offers up to eight scrub turns per window. It audits
all acknowledged bytes and names independently at every window.

| Owner lifetime | Deferred vs eager sum of sampled EOFs (byte-windows) | Deferred vs eager final EOF total | Owner read delta | Owner write delta | Fence delta |
| --- | ---: | ---: | ---: | ---: | ---: |
| Continuous | −1,048,576 | 0 | +3,947,360 | +535,168 | +44 |
| One window | −7,077,888 | −1,048,576 | −21,051,401 | −2,096,864 | −78 |
| Two windows | −1,048,576 | 0 | +4,215,120 | +535,776 | +48 |

The 48 arms verified 324 independent selections. For each matched
short-owner sample (54 samples), and all eight corresponding end sizes,
deferred saves exactly 128 KiB. Continuous and two-window owners map
advice on the second window and tie at final EOF, with extra I/O. Within
each paired owner lifetime the group and scrub results match. Neither
arm published/restored a durable group or scrub checkpoint, so this
does not quantify advice's benefit under a high-credit workload. Keep
eager as default; extend the matrix with acknowledged edits and a
fixed scrub opportunity schedule sufficient to produce persisted
checkpoints before considering a value-based policy.
[Integrated cadence results](evidence/cloud-deferred-advice-owner-cadence-2026-12-05.json)

### Cross busy-import retirement with useful advice

Use the fixed mixed PostgreSQL and SQLite fixtures from the
[earlier quiet-lifetime study](evidence/cloud-quiet-lifetime-2026-12-03.json).
For each of the same two failure units, eager/deferred policies and three
owner cadences, run:

```text
flitzfs_dense_rewrite_profile --advice-credit FIXTURE.flstree UNIT MODE CADENCE
```

The complete import includes 24 mixed-noise files of 262,144 bytes
each. Three full-file saves per member each change one byte, crediting
only real acknowledged writes. No advice offer occurs during import.
Cadence 0 retains the bulk owner; 1 and 2 retire it before the first
quiet offer. Four quiet windows each write 131,072 bytes with an actual
small edit, probe the scrub cursor before mutation, settle, offer advice,
run group work (at most 4,000 turns), settle and offer up to 96 scrub turns.
Cadence 1 reopens every quiet window; cadence 2 reopens every two.
Use the final 128 MiB image / 320 MiB outer caps for **all** arms.
The initial 32 MiB image cap rejected the 64 KiB bulk import; no earlier
4 KiB arm is included in the final comparison.

Name the 24 logs `COHORT-UNIT-CADENCE-MODE.log` with cohort `postgres`
or `sqlite`; reconcile using
`python3 tools/dev/evaluate_advice_credit.py LOG_DIRECTORY`.
Bulk and quiet reads, writes, requests and fences remain separately
attributed. A restored scrub cursor must be witnessed on an actual
reopen against the same image, with the first examined object after
the saved position.

| Owner lifetime | Deferred − eager final EOF total | Owner read delta | Owner write delta | Fence delta |
| --- | ---: | ---: | ---: | ---: |
| Continuous | 0 | −2,231,954 | −35,168 | −3 |
| One quiet window | −1,245,184 | +33,114,281 | −4,553,024 | −91 |
| Two quiet windows | −720,896 | −25,550,315 | −2,977,760 | −49 |

The 24 arms independently verified 120 selections. All three paired
cadences publish the same 17 groups in aggregate per policy. Continuous
owners retain bulk credit and tie checkpoint outcomes and final size.
One-window deferred owners never map advice: eager has 12 group restores,
four scrub checkpoints and 12 witnessed reopened cursor restores;
deferred has none. Deferred scrub reads rise by 61,168,760 bytes.
Two-window deferred owners initialize from fresh input in window two.
Both policies publish eight scrub checkpoints and restore four scrub
cursors; deferred retains no old group-scan credit and publishes no
group checkpoint, versus nine eager checkpoints and four restores.
Three of four final EOFs are smaller and one ties. Group persistence
does not repay its full modeled provider cost in this specific trace.
Do not conflate actual repeated verification with progress, and do not
generalize to stable large multi-corpus catalogs or installed time.
[High-credit results](evidence/cloud-deferred-advice-high-credit-2026-12-05.json)

### Price fresh dense advisory pair initialization

Use the same deferred policy fixture and exact 262,144-byte input
charge. The two 64 KiB slots occupy 128 KiB after every successful arm.
On the [source parent](evidence/cloud-direct-deferred-advice-2026-12-05.json),
apply only the test instrumentation from the
[separate-record experiment patch](evidence/cloud-direct-deferred-advice-separate.patch)
to measure the zero-prepared baseline:
`git apply --unidiff-zero --include=tests/test_native_volume_file.cpp PATCH`.
Apply the full patch with `git apply --unidiff-zero PATCH` instead for the direct but separated experiment.
These are isolated source snapshots, not changes to main. Build and
run `flitzfs_native_volume_file_tests --deferred-dense-advice`.
The integrated source runs the batched initial dense path, the same
small fixture and additional cross-directory tests.

| Geometry | Initialization | Provider write bytes | Offer fences | Provider cut boundaries |
| --- | --- | ---: | ---: | ---: |
| 4 KiB | Zero prepared, separated | 262,432 | 4 | 10 |
| 4 KiB | Direct, separated | 131,648 | 6 | 12 |
| 4 KiB | Direct, batched | 131,360 | 3 | 7 |
| 64 KiB | Zero prepared, separated | 262,528 | 4 | 10 |
| 64 KiB | Direct, separated | 131,840 | 6 | 12 |
| 64 KiB | Direct, batched | 131,456 | 3 | 7 |

The extra mapping fences in separated direct creation illustrate why
the upper advisory protocol must be considered with the lower allocator.
Only a new, verified-unmapped dense area can upload both complete slot
records before one upper flush. The allocator durably writes both
payloads before publishing either changed mapping, fences and checks
its directory peers, and the advisory writer checks both decoded
records. Ordinary creation, update and resume retain the historical
protocol. Batched creation saves exactly 131,072 provider write bytes
and one fence versus baseline; read totals and final EOF match.

The small batched fixture checks 42 concrete interruptions; all mapped
same-group branches recover both exact records. The cross-directory
fixture recycles two physical locations containing valid older
same-volume sequence-2 records, retires their logical mapping, and
places sequence-1 records across two directories. All 60 concrete
cuts preserve exact retained user ranges and allow a fresh write.
Four extra valid mixed-directory controls retain only one new mapping
in both orders and recover the exact degraded sequence-1 record,
never the stale physical history. This provider model does not
qualify actual disk interruption or installed latency.
[Direct initialization evidence](evidence/cloud-direct-deferred-advice-2026-12-05.json)

### Verify purpose-funded first scrub advice

The third explicit policy, `deferred_input_or_scrub`, can initialize
an unmapped dense journal directly with the first useful verified
scrub cursor. The existing input-only deferred mode and the eager
default do not change. Accumulate the existing 8 MiB of actual
verified record bytes on the same image and generation. Consume the
current resumable cursor once on the admitted idle scrub owner.
If fresh foreground input already pays the 262,144-byte charge, keep
that same input settlement and seed the cursor. Otherwise, verification
pays for the first 128 KiB complete pair; settle foreground input at
the independently checked current position, granting no historical
group credit. Never create an empty pair and then rewrite it merely
to seed that cursor.

Run `ctest -R '^bounded_native_volume_file_verified_scrub_advice$'`
in raw, codec and sanitizer builds. Both geometries use a 6 MiB
raw payload and check threshold, input-only control, stale-generation
and full-provider refusals, same-owner input-paid seeding and fresh
reopen without input credit. The first useful cursor is at sequence one.
The modeled verification reaches 8,408,560 checked record bytes in
65 objects; the resulting direct offer writes 131,360 bytes at 4 KiB
or 132,512 at 64 KiB with three fences. All 42 provider interruption
branches preserve independent exact bytes and a subsequent user write.
Unmapped branches cannot replay either earlier work receipt.

On a driver-free native Windows build, run
`bounded_winfsp_verified_scrub_advice`. Its real SDK callback owner
retires after six 1 MiB file writes and must pay from verified work
under the ordinary foreground/CPU admission. A fresh owner resumes
the persisted cursor; independently read all six files. Actual
installed-client timing and physical interruption remain separate gates.
[Verified scrub evidence](evidence/cloud-verified-scrub-advice-2026-12-05.json)

### Compare three explicit advice policies

Repeat the exact high-credit matrix above with `MODE=scrub` in
addition to `eager` and `deferred`. Use all 36 logs and
`python3 tools/dev/evaluate_advice_credit.py --include-scrub LOG_DIRECTORY`.
The evaluator checks the first useful pair's actual verified
work, sequence one, one binding and the exact fresh input floor.
The previous two-mode evaluator invocation retains its original
output format. All three arms independently check the same input
and selected namespace at bulk completion and every quiet window.

| Owner lifetime | Scrub-funded vs control | Final EOF delta | Owner reads delta | Owner writes delta | Fences delta |
| --- | --- | ---: | ---: | ---: | ---: |
| Continuous | Eager | 0 | −2,231,954 | −559,456 | −7 |
| Continuous | Input-only | 0 | 0 | 0 | 0 |
| One window | Eager | −720,896 | −22,920,643 | −4,026,400 | −67 |
| One window | Input-only | +524,288 | −56,034,924 | +526,624 | +24 |
| Two windows | Eager | −720,896 | −19,868,571 | −4,026,400 | −61 |
| Two windows | Input-only | 0 | +5,681,744 | −524,352 | −8 |

All 12 triples verify 180 selections and publish the same 17 groups
per policy at each cadence. Each of the eight restarted purpose
arms seeds from verified work in window one and settles exactly
bulk input plus 131,072. One-window purpose owners retain all 12
actual reopened scrub cursors and four scrub checkpoints, with the
same measured verification bytes as eager and 61,459,117 fewer
scrub read bytes than input-only. Two-window purpose owners
restore the same four cursors as both controls; their earlier
publication avoids an empty initial pair and records 5,386,416
more verified record bytes than input-only under the same scrub
opportunity limit. Do not infer unique coverage or installed speed
from either total alone. No old group-scan credit is granted.

Repeat `--advice-cadence` with the two deferred policies on the
four low-input named corpora and all units/cadences. These 48
additional arms independently verify 324 selections; every
matched log is byte-identical after replacing only `mode=scrub`
with `mode=deferred`, including final image digest. All four
continuous high-credit pairs also match after that normalization.
The 12 prior eager high-credit logs and four previously unmapped
input-only logs remain byte-identical. These findings support
the **explicit** purpose-aware policy, but do not select a new
product default or a universal size/speed winner.
[Three-policy evidence](evidence/cloud-purpose-advice-replay-2026-12-05.json)

### Attribute catalog work by observed controller turn

Re-run the same 36 high-credit arms with
`--advice-credit-catalog-io` in place of `--advice-credit`.
The extra rows partition full provider turns by observed restore,
publication, actual lookup, cached-only miss, sampled extent,
group action, catalog reclamation, duty-only deferral, mixed
events or residual work. They do not guess which logical range
caused an I/O. Reconcile using
`python3 tools/dev/evaluate_catalog_turn_io.py TRACE_DIR BASELINE_DIR`
against the exact uninstrumented 36-arm receipts. The only permitted
baseline difference is group turn count from wall-time pacing;
extra turns must be covered by observed zero-work duty. All
selected digests, acknowledgement, provider traffic and group/scrub
outcomes must match.

| Observed turn category | Turns | Provider read bytes | Provider written bytes | Fences |
| --- | ---: | ---: | ---: | ---: |
| Lookup | 25,190 | 48,080,416 | 0 | 0 |
| Cached-only miss | 30,235 | 0 | 0 | 0 |
| Restore | 16 | 0 | 0 | 0 |
| Publish | 45 | 23,769,978 | 14,819,904 | 204 |
| Sample | 10,890 | 602,213,258 | 0 | 0 |
| Group | 2,310 | 90,061,715 | 22,203,512 | 765 |
| Residual | 26,736 | 81,203,326 | 0 | 12 |

The final 144 windows also include one zero-work duty turn, no
mixed or catalog-reclamation events. The initial attempt found
a one-turn pacing difference with identical real work; it was
retained before adding the explicit duty witness and rerunning
all 36 arms. The final drift is one zero-work duty turn in
the SQLite 64 KiB continuous purpose arm.

In later one-window eager histories, 5,182 actual lookup turns
read 10,119,608 bytes and add no new usable nominations. Both eager
and purpose sample 1,464 extents with 83,097,099 sampled-turn
read bytes. The purpose group-turn total reads 11,923,437 fewer
bytes. Later two-window eager lookup turns read 7,965,112 bytes
and add no usable nominations; purpose reads 8,871,045 fewer group
bytes with seven more sampled extents. The entire matrix has
zero newly accepted catalog nominations, not necessarily zero
positive posting returns. The zero restore-turn I/O excludes
owner startup/attach. Distinguish actual positive returned
postings, absent results, collisions and repeated exact query
keys next. Test exact scoped reuse or checked membership against
positive nomination controls; do not suppress useful candidates
from these negative-only histories.
[Catalog turn evidence](evidence/cloud-catalog-turn-attribution-2026-12-05.json)


### Distinguish checked catalog results from useful nominations

Use `--advice-credit-catalog-receipts` with the same fixture, failure
unit, policy and owner cadence. The observer receives a checked actual
primary or alternate query, its exact immutable binding, a borrowed
representative (if any), an alternate cursor (if any), and whether
live discovery added a nomination. Cached index-only misses are not
provider queries. A primary collision filtered by the provider is
indistinguishable from a primary absence; a collided alternate row
has a cursor but no returned representative.

The profiler keeps three independent, fixed-size direct-mapped
shadows (64, 256 and 512 entries), fresh per quiet window. Every key
includes the image, catalog backing, binding, catalog generation,
live generation, band, fingerprint and optional alternate cursor.
Every repeated checked result compares the entire returned feature
and alternate cursor, not merely its hash. Real queries always run;
the measured reads on matching lookup turns are a hypothetical
upper bound before cache construction, admission, lookup and pacing
costs. No payload read or useful nomination is suppressed.

Reconcile with
`python3 tools/dev/evaluate_catalog_receipts.py RECEIPT_DIR TURN_TRACE_DIR`.
Exact prior provider and discovery work is required in every non-duty
category, as well as the independent data and selected sizes; only
observed zero-work pacing turns may differ. Shadow hits and read
bytes must be bounded by the actual queried turns and nondecreasing
across these nested capacities, with zero receipt mismatches. The
existing live, masked-only and stale modular catalog fixtures separately
exercise returned representatives, useful nominations and independent
publication validation.

| Checked outcome or shadow capacity | Count | Hypothetically reusable lookup-turn read bytes |
| --- | ---: | ---: |
| Actual query returned representative | 2,540 | — |
| No returned row or representative | 22,650 | — |
| Alternate collision with cursor | 0 | — |
| New useful nominations | 0 | — |
| 64-entry shadow | 313 | 349,024 |
| 256-entry shadow | 1,304 | 2,378,592 |
| 512-entry shadow | 2,136 | 4,047,808 |

All 36 arms and 144 windows reconcile exactly to the preceding
observed-event trace except two zero-work duty count differences
(one fewer and one more). All 180 independent selections match.
The largest shadow covers only 8.5% of queried turns and 8.4% of
their read bytes; later one-window eager histories cover 647 of
5,182 turns and 1,279,120 of 10,119,608 bytes. The positive, masked-only
and stale modular controls return 21/5/11 representatives with
1/0/1 new nominations respectively and publish 1/0/0 groups. The
stale nomination is not a live publication. No shadow result
mismatch occurs. Prefer measuring an exact checked ID census and
its build cost instead of implementing a full receipt cache.
[Checked receipt evidence](evidence/cloud-catalog-receipt-shadow-2026-12-05.json)


### Price exact checked catalog ID absence

`flitzfs_native_group_maintenance_tests --indexed-coherence-census`
runs the 512-fingerprint square; `--profile-coherence-census` and
`--profile-coherence-census-large` run 4,096 and 16,384 fingerprints.
Each square crosses 4/64 KiB provider failure units with current
1 KiB and legacy 4 KiB catalog metadata pages. The catalog contains
one primary per fingerprint and one older alternate per fourth.
Both arms execute the same primary-positive, primary-absent,
alternate-absent, alternate-positive and suffix-termination queries
twice. The baseline uses the ordinary exact cached-page proof.
The trial builds an optional sorted census of checked object IDs,
256 per step at most, with no posting payload read during construction.
The census can prove only empty ID ranges; every positive posting
still runs the existing checked provider read. Open/attach is common
and outside the build and query measurements.

| Fingerprints | Metadata page | Retained ID bytes | Steps | Baseline first-pass read bytes | Build + first-pass read bytes | Reduction |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 512 | 1 KiB | 5,128 | 3 | 6,534,144 | 2,640,896 | 59.6% |
| 512 | 4 KiB | 5,128 | 3 | 10,546,176 | 3,968,000 | 62.4% |
| 4,096 | 1 KiB | 40,968 | 21 | 88,233,984 | 32,692,224 | 63.0% |
| 4,096 | 4 KiB | 40,968 | 21 | 212,017,152 | 76,406,784 | 64.0% |
| 16,384 | 1 KiB | 163,848 | 81 | 462,299,136 | 164,573,184 | 64.4% |
| 16,384 | 4 KiB | 163,848 | 81 | 1,011,507,200 | 337,436,672 | 66.6% |

Both units have identical counters in each row. The measured maximum
single construction step is 67,584 read bytes, not a specified
physical I/O cap. Across 12 arms, each pass checks 104,960 positive
postings in both treatments, and the census proves all 251,904 empty
queries without provider I/O. The actual first-pass aggregate
including construction reads is 1,235,435,520 versus
3,582,275,584 bytes; repeating without construction costs
1,213,210,624 versus 3,582,185,472 bytes. These are RAM-provider
logical traffic counters, not installed service-time claims.

The census must be complete and strictly ordered; grant shrinkage,
an unavailable checked metadata page and incomplete construction
provide no proof. The earlier and later catalog snapshots prove
different alternate ranges after publication. Test all checked
positive results, foreign cursors and provider refusal even with
a ready census. The initial small legacy arm was corrected to
accept its actually one-level metadata tree, then the entire matrix
was rerun. This primitive is opt-in only and is not yet used by
the group controller or any mounted default.
[Exact census evidence](evidence/cloud-catalog-key-census-2026-12-05.json)


### Price the admitted CPU catalog census in actual owner histories

Use `--advice-credit-catalog-census` with the same high-credit
fixture/unit/policy/cadence arguments. The explicit
`NativeMaintenancePolicy::catalog_census_maximum_ids` remains zero
by default. In the trial it may retain only the full selected
catalog ID count within the existing memory allowance, without
changing the ordinary group member/representative, packing or
other already-admitted preparation grants. The controller builds
at most one bounded step on a fresh admitted query opportunity,
after ordinary checked-page absence fails; it does not issue an
actual lookup in that construction turn. A continued, foreground,
busy, underfunded or retired controller cannot construct new proof.
A ready census proves only empty ID ranges; positive payload
queries, live nomination validation and publication are unchanged.

Reconcile with
`python3 tools/dev/evaluate_catalog_census_controller.py CENSUS_DIR RECEIPT_DIR`.
The evaluator requires identical checked positives, collided rows,
new nominations, total evaluated query keys, all nonquery turn
categories, sampled work, group/scrub results, independent selected
digests, writes, fences and EOF. The only changed group/owner cost
fields are observed query turns and read counters. Construction
is an explicit category; cached-only proof turns must read zero
bytes. All final and per-owner read deltas must reconcile exactly.

| All 36 high-credit arms | Previous | Census trial |
| --- | ---: | ---: |
| Actual catalog lookup turns | 25,190 | 2,540 |
| Actual lookup-turn read bytes | 48,080,416 | 1,875,488 |
| Census build turns / read bytes | 0 / 0 | 30 / 335,872 |
| Checked returned representatives | 2,540 | 2,540 |
| Actual empty query results | 22,650 | 0 |
| Total group-turn read bytes | 845,328,693 | 799,459,637 |

Across 144 quiet windows, all 60 with catalog query work save
reads and the remaining 84 tie; 15 whole arms improve and 21 tie.
Including construction, exact savings are 45,869,056 read bytes,
44,794 read calls and 10,035 group opportunities. The 30 ready
censuses require one build step each, retain at most 776 bytes,
and prove 173,545 empty ranges (including misses previously
proved by the retained pages). The largest observed construction
turn reads 24,576 bytes. Later one-window eager arms alone save
9,721,856 bytes after nine actual construction turns, while
later two-window eager arms save 7,610,368 bytes after three.
All 180 independent selections, group and scrub results are
unchanged. Restored/advice-absent histories may not need a catalog
at all; no census is built for them.

Live, masked-only and stale modular controls retain their useful
1/0/1 nominations and 1/0/0 published groups. Tight ordinary grants
and an explicit too-small ID cap fall back; a retained census is
discarded on a memory refusal and controller retirement, and
continued/foreground/busy observations do not construct it.
No installed performance or default promotion is inferred from
these exact named-corpus measurements.
[Admitted census evidence](evidence/cloud-catalog-controller-census-2026-12-05.json)


### Hold out different public source distributions

The catalog census grant was selected using the PostgreSQL/SQLite
histories, not these CMake and Go revision-ordered source
distributions. Their exact previously frozen fixture digests are
recorded in the [source geometry evidence](evidence/cloud-seal-cohort-geometry-2026-12-04.json).
Build each held-out mixed fixture using
`python3 tools/dev/mix_catalog_heldout_corpus.py SOURCE SOURCE_SHA256 COHORT OUTPUT`.
The verified original file order and bytes are preserved; append
24 independent 256 KiB noise members with cohort-bound SHAKE-256
seeds in a separately reserved namespace. Do not reuse the
training noise stream. No source data is selected from the
observed treatment outcomes.

Run both `--advice-credit-catalog-receipts` and
`--advice-credit-catalog-census` on the exact same controller binary,
fixture, unit, cadence and advice policy. The evaluator
`--cohorts cmake go` uses the same strict work and provider
reconciliation as before; its original default still reproduces
the previous training report byte for byte.

| Held-out cohort | Failure unit | Baseline actual lookups | Census actual lookups | Net group read saving |
| --- | ---: | ---: | ---: | ---: |
| CMake | 4 KiB | 15,559 | 1,514 | 28,764,160 |
| CMake | 64 KiB | 0 | 0 | 0 |
| Go | 4 KiB | 6,022 | 760 | 10,643,456 |
| Go | 64 KiB | 0 | 0 | 0 |

The 36 matched pairs cover 144 windows in each treatment and
180 independently verified selections per treatment. Forty
windows improve, 104 tie; 10 whole pairs improve and 26 tie.
All 19,307 previously empty actual queries become exact absence
proofs, and all 2,274 checked representative returns remain.
Twenty-one one-step completed censuses read 258,048 construction
bytes and peak at 864 retained ID bytes. Their largest observed
construction turn reads 26,624 bytes. Net savings are 39,407,616
group read bytes, 38,484 read calls and 8,580 opportunities;
writes, fences, selected data and all nonquery work are identical.
The 64 KiB source histories have no actual catalog query work,
so the trial constructs nothing there. This is not evidence
that all 64 KiB workloads lack catalog value.

Across the original and held-out matched matrices combined,
72 pairs and 288 quiet windows per treatment preserve all
4,814 checked positive returns, replace 41,957 empty actual
queries and save 85,276,672 bytes after construction. One hundred
windows improve and 188 tie, none regresses. The named histories
still add no new useful catalog nominations; test actual
late-discovery controls separately.

For the positive held-out control, extract the first 65,536 bytes
of the declared current CMake `Modules/FindPython/Support.cmake`
and Go `go/parser/parser.go` target files, without choosing a
sample based on the result. Use
`flitzfs_native_group_maintenance_tests --profile-public-coherence-census SAMPLE`
for a controlled 67-byte shift, and
`--profile-public-secondary-coherence-census SAMPLE` for the
same shift plus a controlled 2 KiB edit that preserves an older
secondary rolling key. Each sample and variant has three paired
histories: prior catalog without rolling key, persisted live
rolling key, and persisted stale binding. Both treatments use
the same admitted memory observation with a 16 KiB spare reserve.

All 12 public positive-control pairs retain the same checked
representative returns (18/21/11), nominations (0/1/1), selected
groups (0/1/0), exact recovered bytes and complete sizes
(2,543,616 / 2,420,736 / 2,543,616). The useful late match saves
122,880 complete bytes; the stale nomination publishes nothing.
However each eager census reads exactly 2,048 additional group
bytes. Two cases have no empty actual query and the stale case
has only one. This is a real cost regression for these sparse
positive workloads, despite identical compression quality.
The synthetic secondary control has the same result.

The expanded modular control attaches 320 unrelated advisory
bindings, making the first census step necessarily incomplete.
It supplies no proof; a continued observation issues no census
step, foreground/busy observations read nothing, and low memory
discards the array. Two subsequent fresh steps rebuild the whole
census; three total steps produce one complete census and a
byte-exact profitable group. The ordinary fallback and fresh
controller release controls remain intact.

The next explicit demand-funded policy should compare fixed
minimum observed empty-provider query thresholds, per immutable
catalog binding, before the optional first construction step.
Do not count cached-only misses or returned representatives as
demand. Preserve the eager opt-in control for paired measurement;
the mounted/default policy remains unchanged.
[Held-out census evidence](evidence/cloud-catalog-census-heldout-2026-12-05.json)


### Freeze the demand-funded census threshold experiment

The explicit CPU census now has a separate
`catalog_census_minimum_empty_per_step` policy. Zero preserves
the prior eager opt-in census, and the overall maximum-ID grant
still defaults to zero. A positive threshold counts successful
actual provider queries that return neither a representative
nor an alternate row. A primary hash collision filtered by the
existing API is indistinguishable from an empty result; cached
page proofs and returned alternate collision cursors contribute
no demand. Count separately for the selected immutable binding,
cap the counter at the required demand, and clear it on a new
binding, controller reset or release of retained census memory.
A later fresh eligible query can construct one bounded step
only after the required number of actual results, without
changing the ordinary memory/duty/foreground grants.

The required count is the explicit threshold multiplied by
`ceil(checked_catalog_object_count / 256)`. Thus a two-step
census with threshold 2 needs four observed empty actual
queries; the complete census still owns only its admitted
ID allocation. A partial scan never proves absence.

**Predeclared candidates and selection rule (before the
training threshold sweep):**

* Compare threshold **2, 8 and 16** against the existing
  zero-threshold eager census and ordinary no-census receipts.
  Use the same exact 36 PostgreSQL/SQLite high-credit source
  histories and the same prior named-corpus outcome checks.
* Each candidate must preserve every selected digest, actual
  positive/alternate/nomination result, group, scrub, write,
  fence, EOF and nonquery work. The total evaluated query
  keys must match. No training window may read more than
  the ordinary baseline; the full matched training receipt
  must retain at least 95% of the eager census's net
  45,869,056-byte saving.
* All 12 sparse public late-nomination pairs must show no
  new construction or excess group read bytes; the live
  122,880-byte group and stale rejection must remain exact.
  The synthetic multi-step pressure control must prove the
  scaled actual demand before each construction step and
  clear demand on release and binding replacement.
* Among eligible candidates choose the largest threshold
  whose net read saving is within 229,345 bytes (the floor
  of 0.5% of the prior eager training saving) of the best
  eligible result. This is an explicit conservative
  engineering trade-off, not a statistical confidence
  interval. If none qualifies, retain the existing optional
  controls without selecting a new policy.
* Commit the selected threshold and its training receipt
  before running it against the separate CMake/Go held-out
  histories. Require their exact outcomes, no window read
  regression and at least 95% of the eager held-out
  39,407,616-byte saving. Do not retune from those results.

Profile using
`--advice-credit-catalog-census-demand FIXTURE UNIT ADVICE CADENCE THRESHOLD`;
the explicit receipt identifies the threshold and every actual
construction is checked against the binding's required demand.
Evaluate each directory with
`python3 tools/dev/evaluate_catalog_census_controller.py TRIAL_DIR BASELINE_DIR --minimum-empty-per-step THRESHOLD`.
The public controlled primary and secondary shift profiles
also accept the corresponding `-demand` mode with a final
threshold argument. Store each training report as
`threshold-2.json`, `threshold-8.json` or `threshold-16.json`,
then apply the frozen rule with
`python3 tools/dev/select_catalog_census_demand.py REPORT_DIR SPARSE_DIR`.
The policy remains experimental and
does not change the mounted default or format.
[Demand policy evidence](evidence/cloud-catalog-census-demand-policy-2026-12-05.json)

#### Frozen training decision

The committed rule was applied to all 108 threshold treatments
on the same 36 training histories (432 quiet windows and 540
independent selections). Every measured positive result,
nonquery category, selected data, group/scrub result, write,
fence and EOF matches its prior ordinary baseline.

| Minimum empty results per step | Actual lookup count | Lookup read bytes | Construction read bytes | Net group read saving | Eligible |
| ---: | ---: | ---: | ---: | ---: | --- |
| 0 (eager reference) | 2,540 | 1,875,488 | 335,872 | 45,869,056 | Control |
| 2 | 2,594 | 1,934,880 | 225,280 | 45,920,256 | Yes |
| 8 | 2,756 | 2,266,656 | 178,176 | 45,635,584 | Yes |
| 16 | 2,972 | 2,811,424 | 169,984 | 45,099,008 | Yes |

All three candidates retain the 30 completed one-step censuses,
peak at 776 ID bytes, preserve every 2,540 checked positive
return and have no window read regression. The sparse public
controls are neutral for all three. Waiting for two actual
empty results warms some checked metadata before construction:
construction reads fall by 110,592 bytes and additional lookup
reads total 59,392 bytes versus eager, so the measured net
saving increases by 51,200 bytes. Waiting longer costs more
actual lookup reads than it saves during construction.

The best eligible result is threshold **2**. Threshold 8 is
284,672 bytes behind it, exceeding the 229,345-byte tolerance;
threshold 16 is 821,248 bytes behind. The committed selector
therefore freezes **2 empty actual results per construction
step** for the subsequent held-out test. At the training selection commit, the CMake/Go selected
threshold replay had not yet run. This is not a mounted/default
promotion or a claim about installed read latency.
[Frozen training selection](evidence/cloud-catalog-census-demand-training-2026-12-05.json)

#### Selected threshold held-out result

Only the frozen threshold 2 was run after the selection commit.
All 36 held-out CMake/Go histories and 144 quiet windows match
their exact prior ordinary baseline, with the same independent
selected results and all checked positive, group/scrub and
nonquery work. There are no window regressions. The 64 KiB
held-out sources again have no actual catalog work.

| Held-out treatment | Actual lookup count | Lookup read bytes | Construction read bytes | Net group read saving |
| --- | ---: | ---: | ---: | ---: |
| Eager reference | 2,274 | 1,943,720 | 258,048 | 39,407,616 |
| Frozen threshold 2 | 2,310 | 1,958,056 | 192,512 | 39,458,816 |

The selected threshold passes the declared >=95% retained-saving
rule and is 51,200 bytes better than eager in this independent
matrix. It preserves all 2,274 checked positive returns,
replaces 19,271 actual empty queries, completes 21 one-step
censuses and peaks at 864 retained ID bytes. It saves 38,534 read
calls and 8,571 group opportunities. Forty windows improve and
104 tie; the two CMake and Go source distributions have no
selected-quality or size regression. No threshold is retuned.

Across the selected training and held-out treatments combined,
the net group read saving is 85,379,072 bytes, 41,867 actual
empty queries are replaced, and all 4,814 positive returns are
preserved. The sparse public late-nomination controls incurred
no construction or extra reads. This qualifies the explicit
CPU policy in these modeled provider histories, not installed
latency, a mounted default or a release.
[Selected held-out evidence](evidence/cloud-catalog-census-demand-heldout-2026-12-05.json)

### Compare a bounded prefix portfolio against strong independent encoding

For each full aligned 64 KiB prior/current source extent and the
deterministic unrelated control, run the pinned-codec test executable:

```sh
flitzfs_store_codec_tests --profile-prefix-baseline CORPUS.flstree
flitzfs_store_codec_tests --profile-prefix-portfolio CORPUS.flstree
```

The actual production encoder supplies the existing frame choice;
the automatic level-3 and bounded cold trial give the stronger
independent payload comparator. Both use exact independent decode.
The alternative grid is six ordinary levels (3, 6, 9, 13, 16, 19)
and each level except 3 with hash/chain ceilings 16, 17 and 18.
Every trial uses a fresh context, 17-bit window, zero workers,
content size, checksum, identical exclusive payload ceiling, and
the production allocator grant. Record size, refusals, actual peak,
frame digest and independent decoded equality. An estimator is
diagnostic only; actual allocations are authoritative.

Use all four source cohorts and exclude exact duplicates from
the pairwise allocation model. The modeled mirrored packer accounts
for base marker and extent headers and evaluates every group count
at 4 KiB and 64 KiB. Compare the lowest modeled protected byte total
against strong independent encoding, not only raw. This is an
optimistic pairwise record model: no namespace, history, actual
selection costs, or additional outer compression are simulated.
CMake/SQLite training gave no aligned allocation improvement;
Go/PostgreSQL holdout confirmed it. Of 630 trials, 510 decode
exactly, 120 refuse memory. The best-per-pair oracle saves 277
aligned frame bytes but zero further modeled allocated bytes.
Do not deploy the higher parser grid based on this result.
[Exact profile evidence](evidence/cloud-prefix-portfolio-2026-12-05.json)

### Price numerical families with actual group and cold ordering

Generate four fixed synthetic bit-pattern cohorts (calibrated,
sparse, quantized, mixed), each eight 128 KiB files, with independently
seeded unrelated controls. Train on calibrated/sparse and apply
the unchanged protocol to quantized/mixed. Run both allocation units:

```sh
logs=$(mktemp -d)
for cohort in calibrated sparse quantized mixed; do
  for unit in 4096 65536; do
    for relation in related unrelated; do
      flitzfs_native_group_maintenance_tests --profile-numeric-collective \
        "$cohort" "$unit" "$relation" > "$logs/$cohort-$unit-$relation.log"
    done
  done
done
python3 tools/dev/evaluate_numeric_collective.py "$logs"
```

Compare the actual complete selected compact-layout mirrored images
and selector of preserved independent, reencoded level 3/9, cold-only,
group-only and both orderings, with the existing cold byte-plane
policy explicit. The fixed first-family representative frame
diagnostic independently decodes each available method. The
selected data record mix reconciles every mirrored stored byte to
the protected image. Verify every file, retained source, short range
and idle no-I/O. Compare fixed group-then-cold against the strongest
independent arm and retain range/maintenance read and write costs;
do not mistake synthetic results for owner or GPU performance.
[Exact numerical matrix](evidence/cloud-numeric-collective-2026-12-05.json)

### Shadow the existing shared-base charge without changing the format

Run `--profile-numeric-base-plane COHORT UNIT related|unrelated`
with the same numerical matrix, and
`--profile-named-base-plane CORPUS.flstree UNIT` for the four
frozen public revision fixtures at both units. Save the named
logs as `COHORT-UNIT-named.log` and numerical logs as above;
run `python3 tools/dev/evaluate_base_plane_shadow.py LOG_DIRECTORY`.

The existing base record has an 8-byte marker, while the existing
plane decoder requires a 24-byte ordinary extent marker. Extract
the checked full shared payload and price only a synthetic
equivalent ordinary extent through the unchanged bounded cold
encoder. Independently decode the resulting wrapper. Substitute
only a smaller plane charge in the exact same record list and
recompute mirrored packed size plus selector. No equivalent
wrapper is a valid current shared-base codec; no record is written
by the shadow. Compare actual base counts and stored bytes.
Only quantized input improved the modeled total; the four public
text corpora did not. Do not introduce a new feature until its
complete compatibility and broader benefit are established.
[Exact base-charge receipt](evidence/cloud-base-plane-shadow-2026-12-05.json)

### Compare bounded ordinal lane candidates before changing discovery

Use `flitzfs_numeric_lane_tests COHORT related|unrelated` on
calibrated, sparse, quantized and mixed training, stride8/crossed
held-out related/unrelated, and degenerate/reordered unrelated only.
Use `flitzfs_numeric_lane_tests --named COHORT CORPUS.flstree`
for the four frozen public publisher revision fixtures. Save logs
as `COHORT-RELATION.log` or `COHORT-named.log`, then run
`python3 tools/dev/evaluate_numeric_lane.py LOG_DIRECTORY`.

Compute the 24 fixed ordinal-band keys (six lanes, four bands), with
balance/diversity/near-boundary screening. Freeze same-lane two-band
composites on training; no retuning in holdout. Compare existing
modular/shifted/positional keys, explicitly not all current discovery
families. Independently decode current modular delta frames, and
charge strong ordinary/cold wrapped independent records against
current base plus representative and member records using the exact
mirrored packed-size estimator at both units. Exclude exact duplicate
pairs from nomination recall. Do not add overlapping pair savings
or confuse this shadow with automatically selected whole images.
[Exact lane receipt](evidence/cloud-numeric-lane-shadow-2026-12-05.json)

### Compare the explicit ordinal current-window controller

Run the same synthetic cohort/relation matrix at both failure
units with `--profile-numeric-ordinal COHORT UNIT RELATION POLICY`,
where `POLICY` is `default` or `ordinal`. For the four named
revision corpora use `--profile-named-ordinal CORPUS.flstree UNIT
POLICY`. Save logs as `COHORT-UNIT-RELATION-POLICY.log` (use
`named` for the public corpora), then run
`python3 tools/dev/evaluate_ordinal_controller.py LOG_DIRECTORY`.

Both treatments use the same actual bounded native group/cold
paths and independent selected CPU readback. Reconcile complete
protected image plus selector, actual selected record mix, ordinary
and optional observation counts, granted scratch, maintenance
reads/writes and short-range read cost. Require unchanged independent
arms, no complete-size regression in any collective order, and
strict non-timing provider/result parity on unrelated/public arms.
The optional pressure test exercises busy/foreground refusal,
continued ordinary sample credit, an ordinary-admitted tight grant,
low memory, re-admission and cancellation. No mounted default or
new decoding feature is enabled by this result.
[Exact matched controller matrix](evidence/cloud-ordinal-controller-2026-12-05.json)

### Compare verified read reuse on selected collective images

Run `--profile-numeric-read-trace COHORT UNIT RELATION POLICY` for
quantized (training), stride8 and crossed (held-out), both units
and relations, and both policies. Use the same filenames as
the controller matrix. Run
`python3 tools/dev/evaluate_ordinal_read_trace.py LOG_DIRECTORY --baseline PRIOR_CONTROLLER_LOGS`.
The baseline option checks all previous non-timing profile fields.

For each actual selected cold-only and group-then-cold image,
use a fresh independent clone per trace/API. Freeze eight
128 KiB whole-file reads, 256 identical 128-byte hot reads,
256 cyclic same-block reads and 256 interleaved reads across
file/extent with deterministic within-extent offsets. Compare
individual snapshot calls, one bounded range batch and a
resumed writer's existing verified CPU cache. Charge open,
inode resolution and writer admission separately from range
reads. Compare actual provider bytes/calls, not timing or
physical I/O. Require every range, both backing images and
all independent/unrelated controls exact; no range writes or
fences. Retain the explicit ordinal policy until installed
measurements establish a useful operating point.
[Exact selected-image trace evidence](evidence/cloud-ordinal-read-trace-2026-12-05.json)

### Compare output-funded request-local multi-base reuse

Run `bounded_native_indexed_batch_base_reuse` at both provider
units. Alternate three actual mirrored shared bases across six
ranges: the normal batch reads each base once, a grant funding
only two bases evicts the cyclic sequence, and a full requested
output grant uses the original one-base scratch. A fresh batch
checks the bases again; retain single-copy recovery and both-copy
refusal. Also run the existing `--query-pages` and packed/native
range regressions.

Replay the 24 frozen selected-image profiles and run
`python3 tools/dev/evaluate_batch_base_reuse.py BEFORE AFTER`.
Require exact selected image profiles and unchanged direct,
retained, cold-only and unrelated traces. Compare batch bytes
and calls, including complete requested-output accounting;
do not count shortened EOF as cache funding. No ordering,
mounted compression policy, format or durability change.
[Exact batch reuse evidence](evidence/cloud-batch-base-reuse-2026-12-05.json)

### Compare collective discovery across sample windows

Run `flitzfs_numeric_scale_tests COHORT FAMILIES UNIT RELATION ORDER POLICY`.
Use stride8 with 32 families for training and crossed with 64
for held-out comparison; each family contains four unique full
64 KiB files. Run both units, relations, clustered/spread
ingestion and default/ordinal policy. The canonical path/data
mapping and digest are fixed; only insertion order differs.
The fixture uses explicit 512 MiB backing capacity: the initial
legacy 64 MiB model correctly refused an append at a 106,496-byte
shortfall, which would confound discovery. Retain those failed
and completed initial receipts separately.

For each fresh actual indexed image, compact the independent
selection, settle the ordinary group controller without a
persisted catalog, and independently compact and verify every
selected and retained byte. Report complete compacted image
plus selector, actual shared members/bases, maintenance
provider bytes/calls/writes and optional grant. Run
`python3 tools/dev/evaluate_numeric_scale.py LOG_DIRECTORY`
using `COHORT-FAMILIES-UNIT-RELATION-ORDER-POLICY.log`.
Require exact independent controls within each policy pair
and unchanged unrelated selection/provider work. Compare
order effects using the same input digest and group savings
relative to each order's own independent baseline.
[Exact scale evidence](evidence/cloud-numeric-scale-2026-12-05.json)

### Qualify separately admitted cross-window ordinal discovery

Replay all previous scale arms plus `ordinal_history`. Freeze an
additional crossed_alt holdout of 96 four-member families with
a separate seed and lane transformation before measuring.
Use both protection units, relations and ingestion orders.
Run `python3 tools/dev/evaluate_ordinal_history.py LOG_DIRECTORY --baseline PRIOR_SCALE_LOGS`.
Require exact previous current/default profiles, identical
independent controls, zero selected size regressions and
unchanged unrelated provider/selected fields. Check current
and representative grants separately. Charge actual complete
image/selector, members, bases, publications, maintenance reads,
writes and calls. Preserve the initial unfiltered posting
pilot and compare against the current-key filtered implementation.

Run `bounded_numeric_history_pressure` with actual separated
bindings, resource replay/foreground, fresh memory refusal,
idempotent owner release and a changed retained file before
the next scan window. Verify both pinned and current data.
The explicit Windows SDK
`bounded_winfsp_indexed_memory_history_pressure` seeds 64
independent files, retains prior-window observations, queues
the actual 65-extent reaper, and checks fresh shed vs replay;
verify all remaining files. No persisted signatures, mounted
default, installed performance or release claim.
[Exact cross-window evidence](evidence/cloud-ordinal-history-2026-12-05.json)

### Compare delayed publication with eager representative discovery

Run the same three four-member scale cohorts, plus independently
seeded stride8_var, crossed_var and crossed_final pair-only,
triple and mixed families. The scale command accepts an optional
`MEMBERS` argument (2, 3, 4 or 0 for 2+family%4). Match both
orders, relations, units and `ordinal_history`/ `ordinal_deferred`;
save `COHORT-FAMILIES-MEMBERS-UNIT-RELATION-ORDER-POLICY.log`.
Use `python3 tools/dev/evaluate_ordinal_deferred.py LOG_DIRECTORY --baseline PRIOR_HISTORY_LOGS --require-nonregression`.
Retain the rejected all-geometry trial separately: it reduced work
but selected two larger fine-granularity images. The historical admitted
policy required automatic Zstd-capable encoding and actual full
commit-unit mirror isolation; require all fine-geometry and raw
fallback fields exact to eager, and complete size
nonregression on coarse geometry, including independent holdout.
Count actual groups, bases, publications, attempts, provider bytes
and calls, not only decoded payload size.

Run the explicit raw controls with a trailing `raw` store argument
in a codec-disabled build, using the two frozen scopes selected
by `--raw-controls` in the evaluator. Run
`bounded_numeric_deferred_history_pressure` with a coarse
checkpoint, retained real deferred candidates and prior binding
mutation, replay/fresh refusal and owner shed. Revalidate every
selected and pinned byte. No mounted default or new frame.
[Exact delayed publication evidence](evidence/cloud-ordinal-deferred-2026-12-05.json)

### Qualify delayed settlement on actual fine and coarse mirrors

The preceding evaluator freezes the historical coarse-only policy.
The current scope adds crossed_dual (64 families, widths 2, 3 and mixed)
to the 192 prior codec arms, for 240 actual profiles. Its independent
seed and dual modular/independent lane recipe are in the fine settlement
evidence. Run both qualified isolation widths, relations, orders and
eager/delayed policies; compare every prior arm and current pair:

```sh
python3 tools/dev/evaluate_fine_delayed.py LOGS --baseline PRIOR_PORTFOLIO --require-nonregression
python3 tools/dev/evaluate_fine_delayed.py RAW_LINKED_LOGS --raw --require-nonregression
python3 tools/dev/evaluate_fine_delayed.py RAW_ONLY_LOGS --raw --baseline PRIOR_RAW --require-nonregression
python3 tools/dev/evaluate_fine_delayed.py INTERMEDIATE_LOGS --unqualified --require-nonregression
```

Raw scopes add the mixed dual family to the earlier two cohorts (48
profiles per build). Linked-codec raw and codec-disabled raw are distinct
resource environments: do not compare their grants or selected receipts
as if the builds were identical. The unsupported scope uses crossed_dual,
eight families, width three, actual 8192/16384/32768 isolation (24 profiles).
Both controls keep all paired fields exact except zero policy-only
counters. Record the checked tie and retry counts; a retry may start
only once per retained candidate entry at final settlement after the
selected generation changes. Run
`bounded_numeric_dual_price_retry`, `bounded_numeric_fine_deferred_scale`,
`bounded_numeric_unqualified_deferred_geometry`, and both coarse/fine
deferred history pressure CTests. Reconcile exact selected and retained
bytes, recovery/owner shed, and all sanitizer receipts. No mounted
default, new format or installed performance claim.
[Exact fine settlement evidence](evidence/cloud-fine-delayed-settlement-2026-12-05.json)

### Compare actual selected scale reads

Use the same qualified scale receipt scope, but select all related
pairs plus the unrelated crossed_dual mixed scope at both isolation
widths and orders (128 actual profiles). Add the trailing `trace`
argument instead of `layout`, for example:

```sh
flitzfs_numeric_scale_tests crossed_var 64 65536 related spread ordinal_deferred 0 trace
python3 tools/dev/evaluate_scale_read_trace.py TRACE_LOGS QUALIFIED_SCALE_LOGS
```

The logical requests are fixed by canonical family coordinates:
whole (first two members of up to 16 evenly spaced families,
2 MiB maximum), hot (256×128 bytes from family-zero member one),
family (cyclic all members of family zero), and interleaved
(256×128 bytes across up to 16 families and varied member ordinals
and offsets). Each direct, batch and retained API clones the actual
independently verified selected compacted backing; resolve only
requested inodes, charge admission separately, require exact logical
bytes and no backing writes or range fences. The retained admission
has its existing one ordering fence. Compare original two scale
receipt rows byte for byte before reading trace metrics. Publish all
signed range and admission differences, including regressions; the
unrelated rows must stay exact. The old small eight-file trace
retains its request and inode-resolution behavior.

The actual study identifies hot ordinary records under delayed
settlement as the largest coarse read regressions. Replacing the
existing tiled slot with a generic one-slot cache was rejected.
The revised CPU-only two-tier cache retains the dedicated tile and
original base grant. Non-tiled decoded partial frames use only
unoccupied base allowance, with exact metadata and payload charges.
Compare identical selected images before/after using
`tools/dev/evaluate_partial_cache.py BASELINE CANDIDATE`;
all non-trace rows, logical requests, admission receipts and direct
reads must remain exact. The retained interleaved regressions exposed
metadata working-set drift, not base-cache misses: preserve checked
descriptor/backreference lookups on optional hits and verify current
health before returning cached bytes. Explicit decode routes retain
their original behavior; no installed latency or GPU claim.
[Partial member cache evidence](evidence/cloud-partial-member-cache-2026-12-05.json)
[Exact scale read evidence](evidence/cloud-scale-selected-read-trace-2026-12-05.json)

#### Check phase-changing foreground demand

Run the same selected scale profile with final `mixed` instead of
`trace`. This preserves the four original trace receipts and adds
258 requests: 64 hot partials, one whole extent, 64 interleaved,
64 family-cycle, one whole extent, then the next 64 interleaved.
The logical input is 163,840 bytes; direct, batch and retained APIs
see identical requests. Compare checked receipts with the previous
FIFO implementation using `tools/dev/evaluate_partial_cache.py`
on identical named log cohorts. Require no selection, admission,
direct, batch or original whole-read change. Report any positive
or negative range deltas. The fixed four-leaf grant is not expanded.
[Foreground demand locality evidence](evidence/cloud-foreground-demand-locality-2026-12-05.json)

### Price reversible transform candidates on selected records

Use the optional final `transform` diagnostic on the same selected
numerical profile (original two receipts must remain exact). Rebuild
the independent binary holdout into a new path, then run both named
selected arms with each 4/64 KiB geometry:

```sh
python3 tools/dev/build_gdal_transform_corpus.py gdal-binary.flstree
build-cloud-codecs/flitzfs_numeric_scale_tests crossed_var 8 4096 related spread ordinal_deferred 0 transform
build-cloud-codecs/flitzfs_numeric_scale_tests --named-transform-shadow gdal-binary.flstree 4096
python3 tools/dev/evaluate_transform_shadow.py NUMERIC_LOG_DIRECTORY NAMED_LOG_DIRECTORY
```

The evaluator requires the frozen 12 numerical and eight named logs,
including numerical `.baseline` files from the original two-receipt
runs. Named text fixtures use the frozen paired-revision design;
named arms retain the earlier independent reader and verify every
file in the selected clone. Score ordinary and shared-base records
with complete marker/tail preservation, exact inverse and existing
cold preset eligibility. Charge the proposed four-byte envelope and
one selector byte per 4 KiB local block when applicable. The largest
reporting unit is the complete mirrored rebuilt image; group member
records and dependencies remain unchanged. The shadow never writes
a proposed codec and does not establish actual cold-copy benefit,
throughput, or a new default.
[Adaptive transform evidence](evidence/cloud-adaptive-transform-shadow-2026-12-05.json)

### Verify actual input-funded cold allocation screening

Run the fixed synthetic controls (coarse exact no-gain, coarse
beneficial, fine beneficial, and ordinary weak-sample decline) and
the independent/grouped named selected corpus arms:

```sh
build-cloud-codecs/flitzfs_numeric_scale_tests --cold-allocation-control
build-cloud-codecs/flitzfs_numeric_scale_tests --named-cold-stage gdal-binary.flstree 65536
python3 tools/dev/evaluate_cold_allocation.py NAMED_LOG_DIRECTORY
```

Freeze the same four paired publisher corpora and both 4/64 KiB
units used by the adaptive transform experiment. Create the budgeted
advice before genuine input, optionally settle ordinary grouping,
then publish an exact preserved checkpoint, close and resume the
selector and advisory owner. This preserves the actual input grant
without fabricated credit. Price every selected data record with
the supported cold codec and checked inverse, including grouped
members; verify the complete preserved and repriced allocation,
retained source snapshots and actual selected output. Record the
rank-stratified estimate, exact zero-root optimistic lower bound,
phase turns, provider reads/writes/fences, and settled input. The
small-coarse follow-up may reject only after exact proof; compare
all beneficial publications and any additional sample work. No
declined case may write private target, selector or advisory bytes.
These are modeled actual callback counters, not physical SSD
or installed latency results.
[Actual funded cold-stage evidence](evidence/cloud-cold-allocation-screen-2026-12-05.json)

### Compare bounded cold screening on heterogeneous selected data

Rebuild the four exact publisher fixtures used in the preceding
studies, then create the mixed control fixtures in a new directory:

```sh
python3 tools/dev/build_cold_sampling_corpus.py MIXED_DIR CMAKE.flstree SQLITE.flstree GO_POSTGRESQL.flstree GDAL.flstree
build-cloud-codecs/flitzfs_numeric_scale_tests --named-cold-sampling MIXED_DIR/holdout-16384-interleave.flstree 4096
python3 tools/dev/evaluate_cold_sampling.py PRIMARY_LOG_DIRECTORY BOUNDARY_LOG_DIRECTORY
python3 tools/dev/build_cold_sampling_corpus.py --confirmation CONFIRMATION_DIR
build-cloud-codecs/flitzfs_numeric_scale_tests --cold-byte-sampling-control
python3 tools/dev/evaluate_cold_sampling.py PRIMARY_LOG_DIRECTORY BOUNDARY_LOG_DIRECTORY --confirmation CONFIRMATION_LOG_DIRECTORY --funded-baseline RANK_STAGE_LOG_DIRECTORY --funded-candidate BYTE_STAGE_LOG_DIRECTORY
```

Primary sizes are 8/64 KiB; training-derived boundary sizes are
16/28 KiB. Each treatment retains the same 64 separate deterministic
unrelated controls (not publisher data), named files, and three
insertion orders. Run both mirrored geometries and actual
independent/grouped selections, preserving the prior readback.
Each receipt records all selected data-record charges, including
grouped members, and exact complete rebuilt price. Score existing
rank midpoints, interval-width weighted rank, equal protected-byte
strata, and two predeclared half-rank/half-byte hybrids at the same
nominal sample count. Deduplicate repeated codec work and report
unique sampled logical bytes. A material case must have actual
data protected-price saving at least 1/32 and full mirrored saving
at least one mirrored isolation-unit pair and 1/32 of complete
source allocation. Report other positive complete outcomes separately.
Equal-byte strata recover seven missed material cases but require
additional decoded work. The independent confirmation uses exact
eighteen Zstandard/LZ4 release-source files as inert data with a
separate control seed. The actual funded comparison uses the same
selected image, checked input, group advice and publication grant
for rank and protected-byte staging. Freeze baseline logs before
changing the implementation; report exact gate decisions from
integer floors, all signed selected-size and provider-work deltas,
unfunded arms and material/nonmaterial transitions. The synthetic
large-count control also checks a dominant record spanning repeated
byte midpoints. Do not infer installed throughput or physical
device writes from modeled callback counters.
[Cold sampling evidence](evidence/cloud-cold-sampling-shadow-2026-12-05.json) ·
[Actual protected-byte screen](evidence/cloud-cold-protected-byte-sampling-2026-12-05.json)

### Verify repeated cold-trial work and separate CPU timing

Use the exact same named fixtures and actual selected stages
before and after the no-gain receipt change. The timing route is
optional and emits separate timing rows; ordinary deterministic
receipts include the candidate-local counts for ready stages only:

```sh
build-cloud-codecs/flitzfs_numeric_scale_tests --named-cold-stage-timing MIXED_DIR/holdout-28672-named-first.flstree 4096
python3 tools/dev/evaluate_cold_trial_reuse.py BASELINE_STAGE_DIRECTORY CANDIDATE_STAGE_DIRECTORY
```

Each directory has the frozen large and small log subdirectories.
The [telemetry-only baseline patch](evidence/cloud-cold-no-gain-baseline-2026-12-06.patch)
reconstructs the exact instrumented source tree from the prior
protected-byte commit in a separate scratch checkout/index
(use `git apply --unidiff-zero` only on that exact parent).
The evaluator reconstructs the prior selected record/sample
identity and all provider/selection/funding fields from committed
evidence. Require unchanged old fields, exact encoder-call
difference equal to reuse count, and no complete count receipt
from a declined candidate. The timing scope is actual admission,
screen, copy and publication, excluding fixture construction,
full-price shadow and final retained verification. Compare the
separately predeclared alternating repetitions on the same allowed
virtual CPU; report the full unpaired result too. These are cloud
process CPU timings, not installed Windows/GPU latency.
[Exact cold trial reuse](evidence/cloud-cold-no-gain-reuse-2026-12-06.json)

### Measure successful sampled encoding capacity

Reconstruct the same actual mixed selected images and protected-byte
sample ordinals, not standalone payload-size estimates. The test-only
route independently verifies both closed selected arms and each
retained sampled frame, then releases its cache:

```sh
build-cloud-codecs/flitzfs_numeric_scale_tests --named-cold-success-capacity MIXED_DIR/holdout-28672-named-first.flstree 4096
python3 tools/dev/evaluate_cold_success_capacity.py CAPACITY_LOG_DIRECTORY
```

Use the exact 46 profile names in the evidence, with the previous
frozen mixed-input recipes and geometry; collect both selected arms.
The evaluator requires prior source/record/sample/price identity,
actual vector capacity, fixed control charges, first-fit order and
actual retained readback. On the 76 previously published arms,
compare 8/16-slot grants of 64/128/256 KiB; only 128 KiB/8 slots is
actually retained in the fixture. Report allocator-dependent peaks
separately across configurations. This is not product copy CPU
timing or a production memory grant.
[Actual success capacity](evidence/cloud-cold-success-capacity-2026-12-06.json)

### Verify exact winning-preset replay

Use the 46 profiles from the capacity study. This route performs
an ordinary complete cold search, captures the actual winning
preset and trial-specific output bound, then replays it in a
separate bounded context and checks exact encoded/decoded identity.
Timing rows are separate from deterministic receipts.

```sh
build-cloud-codecs/flitzfs_numeric_scale_tests --named-cold-recipe-shadow MIXED_DIR/holdout-28672-named-first.flstree 4096
python3 tools/dev/evaluate_cold_recipe.py shadow RECIPE_LOG_DIRECTORY
python3 tools/dev/evaluate_cold_recipe.py stage PRIOR_NO_GAIN_STAGE_DIRECTORY RECIPE_STAGE_DIRECTORY
```

The actual staged experiment compares all 160 frozen arms. The
evaluator binds the previous exact log hashes, independent selected
sample inventories and all old stage fields. Only actual full-search
counts and new single-preset attempts may differ for ready stages.
Require no complete receipt from a declined candidate and exact
provider, funding and selected image outcomes. Repeat the predeclared
paired timing profiles on the same virtual CPU; preserve the full
unpaired comparison separately. The [exact winning recipe study](evidence/cloud-cold-winning-recipe-2026-12-06.json)
records the shadow, actual stages, independent refusal controls and
version-specific replay, not an installed GPU or device claim.

### Compare actual synthetic shared-base section placement

Use the six frozen mixed datasets from the winning-recipe study and
rebuild the independent four-version publisher source cohort:

```sh
python3 tools/dev/build_group_section_corpus.py MULTIVERSION_DIR
build-cloud-codecs/flitzfs_numeric_scale_tests --named-group-section-placement MULTIVERSION_DIR/family-major.flstree 4096
python3 tools/dev/evaluate_group_section_placement.py MIXED_LOG_DIRECTORY MULTIVERSION_LOG_DIRECTORY
```

Each profile reconstructs both ordinary closed selected arms, compacts
and verifies the actual files, and checks each shared-base member and
stored digest. Packed-slice groups remain unchanged. The shadow price
includes the existing selected group-only outer cold baseline, actual
base and current synthetic section control, then shared-only zero-tail
and zero-head variants with the same complete supported member and
outer codec portfolio. Each candidate must independently decode every
member. Compare complete mirrored allocation, not just payload. Collect
both 4 KiB/64 KiB geometries and both multi-version ingestion orders;
validate group counts against the previous mixed selected inventory.
[Exact section placement evidence](evidence/cloud-group-section-placement-2026-12-06.json)

### Compare same-base inner and outer foreground method prices

Reuse the 16 exact selected profiles in the section-placement study.
Keep the actual base and membership; independently decode every
existing method candidate and its outer foreground frame, without a
cold outer trial or new base. Compare the actual selected encoding,
minimum inner-frame length (tie by stored size), and minimum outer
stored price. The existing control preserves the actual member if
inner-length selection would increase stored bytes.

```sh
build-cloud-codecs/flitzfs_numeric_scale_tests --named-group-outer-price MULTIVERSION_DIR/family-major.flstree 4096
python3 tools/dev/evaluate_group_outer_price.py MIXED_LOG_DIRECTORY MULTIVERSION_LOG_DIRECTORY
```

Require the exact prior group/packed inventory, no changed file bytes,
nonexpanding complete mirrored allocation and independent timing.
The [exact outer-price shadow](evidence/cloud-group-outer-price-2026-12-06.json)
reports both the negligible extra outer-price benefit and the stronger
existing prefix-method control; it does not qualify a product change.

### Reproduce rejected ordinary prefix controller candidate

The [Ordinary prefix controller shadow](evidence/cloud-ordinary-prefix-stage-shadow-2026-12-06.json) preserves an exact
patch against its recorded parent. Apply only in a disposable checkout
of that parent; the normal main build deliberately excludes it. Build
the numerical-scale and group-maintenance targets, run
`--indexed-ordinary-prefix` and `--indexed-prefix success`, then
`--named-group-prefix-stage FIXTURE GEOMETRY ordinary|prefix` for
the same eight named trees and both mirror widths. Require all prior
selected sizes and inventories, exact retained and selected readers,
provider bytes and fences and preparation CPU. One complete holdout
regression and 71% extra CPU reject the controller mechanism; do not
interpret net wins as a globally nonexpanding policy.

### Actual settled prefix recoding

Use the same eight earlier named trees and both geometries, plus
independent four-release CMake and three-release zlib records.
The diagnostic uses an isolated private workspace transaction
and final compact copy with the same target identity on separate
backing, never the selected source. Each changed anchor-copy member
gets only a strictly shorter and lower stored-price existing prefix
frame; independently verify coordinate, base/revision/digests, and
CPU decode. Check every unrelated record and revision, minimal
root capability, complete price and retained/selected readers.

```sh
python3 tools/dev/build_group_section_corpus.py HOLDOUT_DIR --cohort settled-prefix
build-cloud-codecs/flitzfs_numeric_scale_tests --named-group-settled-prefix HOLDOUT_DIR/family-major.flstree 4096
python3 tools/dev/evaluate_group_settled_prefix.py PRIOR_LOG_DIRECTORY HOLDOUT_LOG_DIRECTORY
```

Repeat both orders at each width. Match whole and eight 128-byte
ranges per changed member under direct and batch snapshot APIs;
report provider bytes/calls and process CPU separately. This
[Actual settled-prefix recoding](evidence/cloud-group-settled-prefix-2026-12-06.json) verifies exact actual private
size, not an installed rewrite or a general latency claim.

### Competing settled inner and outer cold prices

On the same 20 frozen settled-prefix profiles, use:

```sh
build-cloud-codecs/flitzfs_numeric_scale_tests --named-group-settled-cold HOLDOUT_DIR/family-major.flstree 4096
python3 tools/dev/evaluate_group_settled_cold.py PRIOR_LOG_DIRECTORY HOLDOUT_LOG_DIRECTORY
```

Bind the existing exact selected profile and prefix proposals. Run
ordinary all-data cold pricing, then the exact outer cold portfolio
for each independently checked prefix candidate. Preserve ordinary
cold prices for unchanged records; compare fixed prefix-then-cold
and strict per-member minimum (ordinary on ties), including actual
root capability price and full mirrored allocation. The
[Settled inner/outer cold competition](evidence/cloud-group-settled-cold-2026-12-06.json) is an allocation
shadow, not funded publication; do not widen the exact existing
source verifier on a marginal result.

### Coordinate-preserving numerical lane mosaic

For each already selected base, score actual and member/zero lanes
by sampled circular bit spans; choose only a strictly lower score,
then independently price every existing method and outer cold
encoding. Compare whole eight-byte rows by 16-bit lane and the
same lanes in each 4 KiB block. Include all-data cold baseline,
strongest existing actual/section method portfolio, exact root
capability price and complete mirrored allocation.

```sh
build-cloud-codecs/flitzfs_numeric_scale_tests mosaic 4 4096 related clustered ordinal_deferred 4 mosaic
build-cloud-codecs/flitzfs_numeric_scale_tests --named-group-lane-mosaic HOLDOUT_DIR/version-major.flstree 4096
python3 tools/dev/evaluate_group_lane_mosaic.py NUMERIC_LOG_DIRECTORY NAMED_LOG_DIRECTORY
```

Freeze the exact 24 numerical and ten named profile identities in
the evaluator and [Numerical lane mosaic shadow](evidence/cloud-group-lane-mosaic-2026-12-06.json).
Distinguish constructed lane-sharing headroom, actual held-out
complete gains, and missed nominations; do not infer mounted
compression improvement from a test-only allocation shadow.

### Exact cold preset output-buffer reuse

Use the same eight prior and two independent CMake/zlib named trees
with both mirror widths. The baseline diagnostic patch in the
[Exact cold output-buffer reuse](evidence/cloud-cold-output-buffers-2026-12-06.json) applies only to the recorded
parent in a disposable checkout; the ordinary main candidate has
the extra actual vector-capacity observation.

```sh
build-cloud-codecs/flitzfs_numeric_scale_tests --named-cold-output-buffers FIXTURE.flstree 4096
python3 tools/dev/evaluate_cold_output_buffers.py BASELINE_PRIOR CANDIDATE_PRIOR BASELINE_HOLDOUT CANDIDATE_HOLDOUT
```

Compare every ordered source object, original and selected stored
length, complete preset count, exact winning codec/level/limit/digest
and independent replay; full mirrored price and selected/retained
readers must match. Keep positive vector capacity growth, returned
capacity, exceptional copies and maximum simultaneous retained
output capacity separate from Zstandard allocator peaks or transient
allocator overhead. Report process CPU separately; no universal
latency claim from allocation counters.

### Whole indexed directory listing reuse

Compare the exact full listing with public keyset pages and writer
inspection on standalone and packed inodes, both RAM failure units.
The named test creates eight adjacent directories, including the
64-name boundary and a 1,025-name directory, with deterministic
shuffled and ordered input, varied child types and logical lengths.
Require each entry and retained ancestor move to match.

```sh
build-cloud-codecs/flitzfs_native_indexed_volume_tests --full-listing-matrix
```

The earlier depth-12 1,024-name control remains available with
`--full-directory-listing`. Record provider calls/bytes separately
from timing; the [Whole-listing page reuse](evidence/cloud-indexed-listing-reuse-2026-12-06.json) preserves
rejected cursor variants and the exact baseline test-only patch.
No installed latency or new cache allocation claim.

### Callback-local directory query scope

Compare the original independent session pages against one bounded
visitor consuming the same exclusive markers. The six layout/geometry
fixtures from the whole-listing study exercise page sizes 1, 17 and 32,
all returned names, inode metadata, allocation and intent fields.
Require no provider-work regression in any of the 144 directory
comparisons. Stop after the first page without further reads; also
verify an invalid continuation size, visitor unwinding and a namespace
edit/pending deletion before the next page.

```sh
build-cloud-codecs/flitzfs_native_indexed_volume_tests --directory-query-scope-matrix
```

The actual callback still caps each batch at 32 from the remaining
output budget. The visitor retains the already-bounded metadata only
while that call runs. A first completed page keeps no retained
scratch object. Compare provider calls and bytes, not installed
latency or a claimed allocator peak.
[Callback query scope](evidence/cloud-directory-query-scope-2026-12-06.json)
The exact hosted `a944d03` native lane passed 294 tests. The
385-entry complete wide query read 359,899 rather than 689,995 provider
bytes (47.84% lower); narrow traversal, short output and the smaller
39-entry query were unchanged. No writes were observed. This is a native
callback counter, not installed filesystem latency.
[Hosted reconciled receipt](evidence/hosted-cpu-directory-ntfs-packages-2026-12-06.json)

### Attribute identical-base representation differences

Run the numerical scale fixture with the optional final `layout` argument,
for example:

```sh
build-cloud-codecs/flitzfs_numeric_scale_tests crossed_var 64 4096 related spread ordinal_history 3 layout > eager.log
build-cloud-codecs/flitzfs_numeric_scale_tests crossed_var 64 4096 related spread ordinal_deferred 3 layout > delayed.log
python3 tools/dev/evaluate_scale_layout.py eager.log delayed.log
```

The diagnostic runs only on the independently verified compacted selection,
after maintenance counters have been captured. It enumerates the actual
selected store, reconciles mirrored base/member and metadata payload
charges plus allocation overhead, verifies native base ID/generation/digest
and decoded member digests, and reports family marginals. Marginals are not
additive: padding and shared dependencies can overlap. A positive signed
delta means the delayed arm is larger. Compare the original two scale rows
before accepting diagnostic results. The shipped fine policy must produce
eager-equivalent results; the earlier rejected all-geometry trial is
reproducible only in an owned scratch executable as described by the
[evidence recipe](evidence/cloud-scale-layout-attribution-2026-12-05.json).
The compatible-member portfolio now prices actual outer encoded payloads
with identical base bindings and compares full allocation, rather than
minimizing inner frame length or selecting an unrelated base by hindsight.
Run the actual direct binding control `bounded_numeric_compatible_group`
and the previous 192 codec / 32 raw scale profiles. Compare each arm to
its frozen prior result with:

```sh
python3 tools/dev/evaluate_scale_portfolio.py PRIOR_LOGS CANDIDATE_LOGS --require-nonregression
python3 tools/dev/evaluate_scale_portfolio.py PRIOR_RAW CANDIDATE_RAW --raw --require-nonregression
```

Both per-arm and relative eager/delayed losses remain visible. The initial
extra fixed scratch trial is retained because a reduced grant lost members;
the sparse owned replacement list uses existing funded prefix buffers.
[Exact compatible member evidence](evidence/cloud-compatible-member-portfolio-2026-12-05.json).
Next freeze independent fine delayed-policy families and retain losses,
actual provider counters, selected/retained bytes, resource and failure
outcomes. No default change is implied.

### Shed optional hints on the actual serialized owner boundary

Run `bounded_native_indexed_optional_owner_shed` in raw, codec
and sanitizer builds. Retain an active ordinary group and a
partial demand-funded census in separate exact fixtures.
Invoke the narrow release twice, verify unchanged provider
access, ordinary stage/counts and persisted catalog, then
resume and independently verify the selected group.

Run the driver-free Windows SDK
`bounded_winfsp_indexed_memory_hint_pressure` separately from
the existing matched census callback regression. Create a
65-extent retirement backlog after retaining optional hints.
For direct SDK interface calls encode the ordinary FILE_OPEN
disposition in CreateOptions (high byte 1) on both the append
and deletion reopen. The initial hosted fixture omitted it
and correctly failed adoption of an uncompleted supersede;
retain that failed receipt separately from the corrected run.
The actual storage owner must refuse foreground work without
dropping hints, refuse a replayed low observation without
mutation, then shed hints on a fresh low/invalid observation.
Check selected backing identity, size, locked-page accounting,
persistent catalog and group counters. Restore admitted
resources, settle ordinary work, and independently verify
all remaining callback files after owner retirement.
[Exact owner boundary receipt](evidence/cloud-optional-owner-shed-2026-12-05.json)
· [SDK fixture correction](evidence/cloud-owner-pressure-open-correction-2026-12-05.json)

### Price selector and advice together

The four combinations of selector size and advice timing were measured on
the same raw volumes. Each independent open verified the payload. Compact
selection retains the ordinary width on the 64 KiB provider.

| Complete 4 KiB packed file | Current | Compact only | Deferred only | Both |
| --- | ---: | ---: | ---: | ---: |
| Empty payload | 720,896 | 655,360 | 589,824 | 524,288 |
| 109-byte payload | 786,432 | 720,896 | 655,360 | 589,824 |

The early and later advice offers both preserve the observed group counts,
sealed state, final byte accounting and quiescent settlement traffic.
The later offer keeps the advice range empty through the first compaction
and creates the journal before the edit and retirement stages.
Suppressing the offer tests what the workload actually gained from it.

| Revision cohort | With compact selector and advice | With compact selector, advice absent | Groups in either arm |
| --- | ---: | ---: | ---: |
| PostgreSQL, 4 KiB | 1,048,576 | 1,048,576 | 7 |
| SQLite, 4 KiB | 983,040 | 983,040 | 9 |
| PostgreSQL, 64 KiB | 1,441,792 | 1,310,720 | 2 |
| SQLite, 64 KiB | 1,310,720 | 1,179,648 | 0 |

At 4 KiB the sealed image saved two allocation slots, and the advice
journal used two slots. Leaving advice unmapped kept the selected image
mirrored, removed the quiescent seal writes and reduced independent
CPU reopen reads by 756,000 bytes for PostgreSQL and 349,549 bytes for
SQLite in the compact-selector arms. At 64 KiB neither arm sealed.
All 32 revision results verified selected and retained bytes after
retirement. The comparison covers one workload lifetime per variant.
Durable catalog reuse, scheduled scrub progress and later remounts may
change the value of advice.

Apply the exact patches in the receipt's order. Compile the compact build
with and without `FLITZFS_DEFERRED_ADVICE_SHADOW=1`. For the legacy timing
controls, pair the follow-up replay harness with the core after the first
patch. For a deferred arm,
set `FLITZFS_SHADOW_ADVICE_AFTER_INITIAL_SETTLEMENT=1` for the late offer or
`FLITZFS_SHADOW_SUPPRESS_ADVICE=1` for the absent-advice control. The default
offer is before grouping.
[Combined comparison evidence](evidence/cloud-packed-control-interactions-2026-12-03.json) ·
[Follow-up scratch patch](evidence/cloud-packed-control-interactions-shadow.patch)

### Compare estimated and observed seal footprint

The `grouped-deferred-cold` profile reports `dense_seal_footprint` after
the preceding image and its readers retire. The estimate reads the
in-memory allocation map and uses the existing file-backed seal plan.
The profile checks that the estimate issues zero provider I/O. It
compares the staging bound against peak file extent and the fully
packed bound against the settled extent when no holes or tail remain.

| 4 KiB cohort with advice initially absent | Current packed bytes | Sealed bound with new advice | Observed seal with new advice |
| --- | ---: | ---: | ---: |
| PostgreSQL | 1,114,112 | 1,179,648 | 1,114,112 |
| SQLite | 1,048,576 | 1,048,576 | 1,048,576 |

Neither estimate guarantees a reduction once the journal is included.
The two accepted seals tied their starting sizes. The bounds also
covered the two seals with already mapped advice. At 64 KiB the planner
offered no file-backed seal for these inputs. All 12 replays retained
exact selected and pinned contents.

For the absent-advice replay, apply the scratch patch to a copy of the
measured source. Run the same revision profiles with and without
`FLITZFS_SHADOW_MATERIALIZE_QUOTED_ADVICE=1`. The latter offer is made
after the estimate and before the quiescent seal, so the estimate's
advice arm can be compared directly with its observed peak and settled
size.
[Seal estimate evidence](evidence/cloud-dense-seal-footprint-2026-12-03.json) ·
[Scratch advice comparison](evidence/cloud-dense-seal-footprint-shadow.patch)

### Compare seal funding with counted writes

The `dense_seal_footprint` row reports `planned_write_bytes`,
`required_input_bytes`, the optional `available_input_bytes` and
`funded` before a file-backed offer. Compare `required_input_bytes`
with the advisory journal settlement advanced when the seal reserves
credit. Compare planned writes with `quiescent_settlement written_bytes`
to price the additional provider traffic. The quote samples memory and
does not change byte counters, flushes or admissions. It remains advisory
when the source changes, the provider refuses capacity or the final seal
does not reduce the selected footprint.

| Go corpus and failure unit | Planned writes | Measured provider writes |
| --- | ---: | ---: |
| Ordered, 4 KiB | 745,472 | 1,837,147 |
| Expanded, 4 KiB | 2,072,576 | 4,592,215 |
| Expanded, 64 KiB | 2,490,368 | 4,650,231 |

The ordered 64 KiB case had no file-backed plan. The expanded 4 KiB
seal required 1,167,360 of its 1,962,853 available foreground bytes.
After the 24th resumed edit returned the image to mirrors, the same
plan had 870,349 available bytes and reported that it lacked funding.
The ordered 4 KiB plan admitted a seal and tied its original size
after retirement. Measure allocator and retirement writes separately
before interpreting the charge as a physical write forecast.
[Seal funding and provider traffic evidence](evidence/cloud-dense-seal-funding-2026-12-04.json)

### Attribute seal writes by action

The dense rewrite profile prints one `settlement_action` row for every
action attempted within a reported settlement. It samples the same RAM
provider counters around each step. Preparation includes the funding
and candidate work, publication counts the selected-image handoff, and
private workspace release is measured separately from inactive-image
retirement and tail packing. An attempted action can have zero writes.
Sum the action reads, writes and fences to reproduce the complete
settlement row. The profile checks this reconciliation during every run.

Run the ordered and expanded Go fixtures with both failure units using
`independent-deferred-cold prior/ 8 4`. Compare the first
`quiescent_settlement` and its action rows with the funding quote taken
before any of that work begins.

| Expanded Go fixture | Preparation writes | Publication writes | Workspace and inactive-image retirement writes | Tail packing writes |
| --- | ---: | ---: | ---: | ---: |
| 4 KiB | 3,411,575 | 131,072 | 480 | 1,049,088 |
| 64 KiB | 3,010,455 | 131,072 | 512 | 1,508,192 |

Tail packing used eight and twelve fences, respectively. Preparation
already exceeded the complete planned write charge at both failure
units. The ordered 64 KiB fixture had no file-backed seal and issued no
quiescent work. All four replays matched the prior whole-phase results
and verified the retained and selected bytes through CPU readback.
[Seal write attribution evidence](evidence/cloud-reclamation-action-io-2026-12-04.json)

### Measure batched retirement readback

Every `settlement_action` row also reports the provider read call count.
Use the expanded Go fixture with `independent-deferred-cold prior/ 8 4`
and compare the quiescent action rows at both failure units. Hold the
same profiling binary logic, corpus, proof, and durable write schedule
across the parent and candidate. Compare checked bytes, provider read
calls, writes and fences. Run `flitzfs_native_volume_file_tests
--dense-cross-group` for extended allocator anchors. Its moves and
interruption replay verify the original and relocated data before
compaction reuses the previous location.

| Checked operation | Parent read calls | Batched read calls | Bytes read in each arm |
| --- | ---: | ---: | ---: |
| Expanded Go tail packing, 4 KiB | 22 | 18 | 2,622,528 |
| Expanded Go tail packing, 64 KiB | 33 | 27 | 3,802,864 |
| Cross-group move control, either failure unit | 46 | 44 | 463,824 |

Each Go replay verified the same selected contents and matched the
settlement extent, writes and fences. In the paired retirement control,
both a damaged selector padding byte and an unreadable second slot
caused refusal after one read and before any backing writes. These call
counts come from the RAM provider. Installed Windows latency still
needs the same experiment.
[Retirement read batching evidence](evidence/cloud-dense-tail-read-batching-2026-12-04.json)

### Measure relocation scratch overhead

Build the parent and candidate with the same compiler and codec pins.
Use the dense RAM provider at both failure units. For each of 1, 2, 8,
32 and 64 allocation units, write three times that many units, retire a
middle run of the selected length, and advance one tail move with that
byte budget. Count allocations around the move and compare provider I/O,
the durable image digest and exact independent readback. The ten matched
moves each used one fewer allocation request at the same requested byte
count and matched all backing I/O and bytes. A linked `memset` probe
measured 8,388,606 fewer zero-filled bytes in each 4 MiB move. The
optimized Linux build uses `memcmp` for the whole-span comparison.

Run the same-group and cross-group cases with `--dense-tail` and
`--dense-cross-group`. Inject an unreadable final byte in the source or
readback, and a mismatched final destination byte. The allocator must
withhold ownership publication in each case and fence further writes.
The independent reader verifies the earlier data and allocation holes.
[Relocation scratch evidence](evidence/cloud-tail-copy-scratch-2026-12-04.json)

### Compare file and memory seal workspaces

Run the expanded Go revision fixture after retiring `prior/`. The memory
arm offers a private workspace of up to 16 MiB through the existing seal
backend interface. It requires exactly one completed workspace lease and
one published seal. `seal_workspace` reports the lease capacity, peak
logical extent, reads, writes and flush calls in memory. The
`dense_seal_footprint` row prices the chosen workspace offer. The memory
arm checks that the quote's private lease size matches the actual lease
and that its required foreground credit matches the durable journal debit.
The file arm uses the existing file-backed quote. Both report the staging
bound, the fully packed bound and the credit available before work starts.
The matched Go memory quotes priced 1,220,608 and 1,638,400 backing write
bytes at 4 KiB and 64 KiB. The journal debited 741,376 and 950,272 input
bytes respectively. Both leases were 851,968 bytes. The modeled write
charge is useful for funding comparisons. The phase traffic below measures
the full cost including the copy, verification and tail moves.
[Workspace quote evidence](evidence/cloud-private-seal-quote-2026-12-04.json)

```sh
for unit in 4096 65536; do
  for arm in independent independent-seal-once independent-memory-seal-once; do
    for edits in 0 1 8; do
      flitzfs_dense_rewrite_profile "$fixture" current/go/parser/parser.go "$unit" "$arm" prior/ "$edits" 4
    done
  done
done
```

| Failure unit | Backing writes, file → memory | Backing fences, file → memory | Peak backing extent, file → memory | Private logical peak |
| --- | ---: | ---: | ---: | ---: |
| 4 KiB | 4,592,215 → 3,274,208 B | 30 → 23 | 3,840 → 3,008 KiB | 780 KiB |
| 64 KiB | 4,650,231 → 3,278,560 B | 36 → 25 | 4,096 → 3,520 KiB | 832 KiB |

Both memory leases admitted 832 KiB. They wrote 806,912 and 860,160
bytes respectively to the volatile provider. Most of the backing write
savings came from preparation. At 64 KiB, the allocator also needed
four tail-packing steps instead of six. Both workspace modes produced
identical settled footprint breakdowns and exact selected and retained
contents across all four reopens. Zero or one edit per cycle preserved
the seal's size lead over the mirror. Eight edits erased the lead at
both units. The counters describe RAM-modeled storage traffic. Process
memory use, Windows locked-page admission and installed-device latency
need their own observations.
[Memory workspace comparison](evidence/cloud-memory-seal-workspace-2026-12-04.json)

### Replay the same edits with different seal timing

Pass two to eight comma-separated counts to place edits in specific
reopens. The counts also supply the cycle count. An explicit cycle count
must agree with the list length. The old single-count form repeats that
count per reopen. A sequence uses the same deterministic edit stream in
order, so traces with the same edit total change the same bytes. The
profile prints the final edited-file digest after independent verification.

Compare the mirror, sealing before the first reopen and offering a
memory-backed seal after the first reopen's edits have settled. The late
offer requires a priced staging bound and available credit. It reports
whether it ran, obtained a private lease and published. The profile checks
every retained view and independently opens the selected image after
every cycle. Sum the four settled extents as equally weighted samples and
keep the final extent, total provider I/O and fence counts in the report.

```sh
for unit in 4096 65536; do
  for edits in 8,0,0,0 0,8,0,0 0,0,0,8 2,2,2,2 16,16,0,0 0,0,16,16 8,8,8,8; do
    for arm in independent independent-memory-seal-once independent-memory-seal-after-reopen; do
      flitzfs_dense_rewrite_profile "$fixture" current/go/parser/parser.go "$unit" "$arm" prior/ "$edits"
    done
  done
done
```

| Failure unit | Edits per reopen | Final mirror | Final early seal | Final seal after first reopen |
| --- | --- | ---: | ---: | ---: |
| 4 KiB | 8, 0, 0, 0 | 2,624 KiB | 2,240 KiB | 1,536 KiB |
| 64 KiB | 8, 0, 0, 0 | 3,072 KiB | 3,008 KiB | 1,984 KiB |
| 4 KiB | 16, 16, 0, 0 | 1,984 KiB | 1,984 KiB | 2,880 KiB |
| 64 KiB | 8, 8, 8, 8 | 2,048 KiB | 2,048 KiB | 3,072 KiB |

Across the 42 expanded Go runs, the digests matched for each equal edit
total. With the eight-edit burst first, all four settled samples favored
the late seal, which also wrote 65,760 fewer backing bytes at 4 KiB and
192 fewer at 64 KiB than the early seal. With that burst in the last
reopen, the two seal timings tied on final size and backing writes. The
repeated-edit rows show a different tradeoff. The late seal wrote fewer
backing bytes than the mirror while retaining more allocated space at
the end. Record both effects over longer windows before choosing a timing
rule from these modeled observations. As a control, the smaller ordered
Go fixture at 64 KiB produced no quote after the first of four zero-edit
reopens. The scheduled arm skipped the offer and matched the mirror's
size, reads, writes and fences.
[Matched edit order and seal timing evidence](evidence/cloud-seal-timing-edit-order-2026-12-04.json)

### Compare quiet-window rules with every seal opportunity

Run the ordered PostgreSQL and SQLite fixtures with earlier revisions
retired. The `independent-memory-seal-at-N` arm offers a single memory
seal after reopen `N` has settled. `0` offers it before any reopen. A
missing staging quote or unavailable credit skips the offer. Use
`postgres/v18.7/heapam.c` and retire `postgres/v18.6/`. Use
`sqlite/v3.54.1/src/json.c` and retire `sqlite/v3.54.0/`.

```sh
for unit in 4096 65536; do
  for edits in 0,0,0,0 8,0,0,0 0,0,0,8 16,16,0,0 0,0,16,16 8,8,8,8; do
    flitzfs_dense_rewrite_profile "$fixture" "$target" "$unit" independent "$retired" "$edits"
    for position in 0 1 2 3 4; do
      flitzfs_dense_rewrite_profile "$fixture" "$target" "$unit" "independent-memory-seal-at-$position" "$retired" "$edits"
    done
  done
done
```

Check that each timed run matches the mirror through the point of its
offer. Compare the immediate offer with the first funded offer after
one or two consecutive zero-edit reopens. Those rules use only the
history visible at the chosen point. Also try the earliest funded offer
whose sealed packed bound is below the current packed extent. For an
offline reference, rank the mirror and five opportunities by the sum of
the four settled extents, then by written bytes, fences and read bytes.
Ties choose the mirror or
the earliest equal offer. Keep final extent and full provider traffic in
the comparison so the summed size score cannot hide later allocation.

| Rule on the twelve 4 KiB traces | Matches the lowest summed settled extent | Sum of sampled extent savings vs mirror | Added backing writes vs mirror |
| --- | ---: | ---: | ---: |
| Immediate | 6 | 2,949,120 bytes | 23,597,263 bytes |
| One quiet reopen | 6 | 4,587,520 bytes | 19,522,053 bytes |
| Two quiet reopens | 0 | 2,949,120 bytes | 19,522,053 bytes |
| Earliest smaller packed bound | 6 | 2,949,120 bytes | 23,597,263 bytes |
| Offline minimum | 12 | 5,570,560 bytes | 23,399,877 bytes |

Waiting for one quiet reopen avoided two seals on the steady-edit traces.
The offline minimum found a space improvement on those traces as well.
At 64 KiB, all sixty timed positions skipped the seal and matched their
mirror, so the table counts only the traces with a size improvement
available. All 144 runs verified exact retained and selected bytes. Use
longer traces and vary edit locality before promoting a quiet-window
threshold.
[Quiet-window evidence](evidence/cloud-seal-quiet-windows-2026-12-04.json)

### Compare paired edit locality at equal input and final contents

Use a revision-cohort fixture containing four retained files large enough
for a write crossing a native extent boundary. Arrange the target and
three additional paths as two pairs. Each active reopen writes the same
even number of edits, divided equally between the two files. The paired
variants preserve each file's ordered byte sequence and the per-cycle
input while varying the interval between visits.

```sh
python3 tools/dev/build_frozen_corpus.py cmake revision-cohorts "$fixture"
target='current/cmake/Modules/FindPython/Support.cmake'
first_peer='prior/cmake/Modules/FindPython/Support.cmake'
second='current/cmake/Modules/ExternalProject.cmake'
second_peer='prior/cmake/Modules/ExternalProject.cmake'
for order in clustered-pairs alternating-pairs; do
  flitzfs_dense_rewrite_profile "$fixture" "$target" 4096 independent '' \
    8,8,8,8,0,0,0,0 8 "$order" "$first_peer" "$second" "$second_peer"
done
```

#### Observe effective protected-record release

For the ordinary paired trace (no sealed route), append the
`record-lifetimes` argument after the third peer. Run the same command
without that suffix and compare the complete selected stdout.
The diagnostic writes its checked observations to stderr, not the
provider receipt. For example:

```sh
flitzfs_dense_rewrite_profile "$fixture" "$target" 4096 grouped '' \
  8,8,8,8,0,0,0,0 8 clustered-pairs "$first_peer" "$second" "$second_peer" \
  record-lifetimes > cmake-4096-clustered-pairs-grouped.stdout.log \
  2> cmake-4096-clustered-pairs-grouped.census.log
```

Save the uninstrumented output using the same stem and
`.baseline.log`. Repeat for independent/grouped, 4/64 KiB,
clustered/alternating and the CMake, SQLite, combined Go/PostgreSQL
cohorts. Then run
`python3 tools/dev/evaluate_release_placement.py LOG_DIRECTORY`.
The evaluator requires all 24 profiles, exact stdout, full pin/recovery
dependency closure, 56 observations per trace, and accounts for left/right
censoring. It replays 3,744 fixed-capacity region comparisons; a new
publication must fund its records before crediting effective release
from that publication. It never uses a census as allocator authority.
The model excludes actual physical placement/read latency and device WAF.
[Effective release placement evidence](evidence/cloud-effective-release-placement-2026-12-05.json)

#### Compare the paired seal policies

Each active epoch reports the edited-member bitmask alongside the existing
committed-input and obsolete-byte counters. Compare the mirror and all
nine seal positions at both failure units. During fitting, use observations
available through the offered reopen. Freeze the rule on CMake and SQLite
before scoring the combined Go and PostgreSQL fixture. Keep the eight
sampled extents, terminal extent, backing writes, fences and seal peak as
separate measurements. The complete 160-arm training set passed exact
recovery with matching final contents across each pair of orders. At the
fixed score priority (sampled EOF regret, terminal EOF, then writes), the
selected non-locality rule waits four completed reopens and requires at
least 64 KiB of projected savings. It matches the offline minimum sampled
EOF in training but not the terminal EOF. The fitted locality variant has
196,608 more byte-samples of regret. The first-funded comparator increases
sampled EOF by 1,835,008 byte-samples relative to never sealing. On the
independent combined Go/PostgreSQL fixture, the frozen overlap rule improves
sampled regret by 720,896 byte-samples and terminal EOF by 896 KiB relative
to the simple rule. It also adds 2,397,459 read bytes, 73,248 write bytes,
and a 896 KiB higher reported staging peak. The complete 240-arm matrix
passes exact recovery, with all 64 KiB offers declining. The two policies
are not interchangeable across workloads.

| Partition and rule | Sampled EOF delta (byte-samples) | Terminal EOF delta (bytes) | Provider write delta (bytes) | Sampled regret (byte-samples) |
| --- | ---: | ---: | ---: | ---: |
| Training: simple | -2,359,296 | -393,216 | 14,681,619 | 0 |
| Training: overlap | -2,162,688 | -393,216 | 14,610,720 | 196,608 |
| Holdout: simple | -2,490,368 | +524,288 | 9,340,000 | 1,507,328 |
| Holdout: overlap | -3,211,264 | -393,216 | 9,413,248 | 786,432 |

Each delta is relative to the mirror arm and summed across the matching
cases; regret is relative to the offline best for each case. Eight equal
settled samples are not elapsed time or physical usage over time. In the
held-out cases the overlap rule has twice the seal publications of the
quiet-only comparator; both show the same aggregate terminal EOF reduction.
The extra size-time benefit of overlap weighting therefore needs a separate
staging and service-cost justification. Do not promote either rule yet.

To reproduce the fixed training and held-out matrix (one worker), build the
profile with pinned CPU codecs and use a new owned work directory:

```sh
python3 tools/dev/build_frozen_corpus.py cmake revision-cohorts "$fixtures/cmake.flstree"
python3 tools/dev/build_frozen_corpus.py sqlite revision-cohorts "$fixtures/sqlite.flstree"
python3 tools/dev/build_frozen_corpus.py go revision-cohorts "$fixtures/go-postgresql.flstree" --with-corpus postgresql
python3 tools/dev/replay_seal_locality.py run training "$work" --profile "$profile" --fixtures "$fixtures"
python3 tools/dev/replay_seal_locality.py evaluate training "$work"
python3 tools/dev/replay_seal_locality.py run holdout "$work" --profile "$profile" --fixtures "$fixtures"
python3 tools/dev/replay_seal_locality.py evaluate holdout "$work"
```

The tool binds the executable and fixture design, verifies exact recovery,
refuses mismatched existing bindings and retains incomplete arm outputs.
An exclusive training-policy receipt is required before executing holdout.
Preserve the original logs and use a new work directory for changed inputs.
[Design, training, frozen policy and held-out results](evidence/cloud-paired-seal-locality-2026-12-05.json)

### Check quiet sealing against a later burst and a retained reader

Build the ordered CMake revision fixture from the frozen source manifest.
Run both failure units with no edits and with one edit per reopen. Either
keep the earlier revision by passing an empty prefix or retire `prior/`.
At 4 KiB, also retire `prior/` and move a burst of eight identical ordered
edits between the first two and last two reopens. Repeat each trace on one
file and across two files. A held arm opens the prepublication snapshot,
checks its complete contents after the offer, then releases it before
ordinary retirement finishes.

```sh
target='current/Modules/FindPython/Support.cmake'
prefix='prior/'
unit=4096
edits='4,4,0,0,0,0,0,0'
locality=spread
set -- 'current/Modules/ExternalProject.cmake'
# For repeat locality, set locality=repeat and clear the extra paths with set --.
flitzfs_dense_rewrite_profile "$fixture" "$target" "$unit" independent "$prefix" "$edits" 8 "$locality" "$@"
for reopen in 4 5; do
  for mode in "$locality" "$locality-held"; do
    flitzfs_dense_rewrite_profile "$fixture" "$target" "$unit" "independent-memory-seal-at-$reopen" "$prefix" "$edits" 8 "$mode" "$@"
  done
done
```

| After reopen 4, 4 KiB | Final EOF change vs mirror | Extra owner writes | Extent change summed over eight settled samples |
| --- | ---: | ---: | ---: |
| Quiet, earlier revision retired | −64 KiB | 1,394,144 bytes | −320 KiB |
| Quiet, earlier revision retained | −64 KiB | 1,557,984 bytes | −320 KiB |
| Early burst, one or two targets | −64 KiB | 1,390,048 bytes | −320 KiB |
| Late burst, one target | 0 | 1,521,376 bytes | −192 KiB |
| Late burst, two targets | 0 | 1,398,496 bytes | −256 KiB |

For quiet traces the mid-file range pass read an additional 22,663 bytes
per later reopen with the earlier revision retained and 99,711 bytes
with it retired. The quiet reader temporarily held 384–448 KiB above the
same-cycle mirror EOF. After release the seal saved 64 KiB, so six to
seven equal time units at the smaller EOF repay one unit of reader hold
in this byte-time model. Holding the reader added its observed open and
verification reads. It left the settled sizes, owner writes and fences
identical to the corresponding unpinned arms.

Continued edits changed the sign of the final size difference. For
example, retaining the earlier revision and offering after reopen 4
reduced the final EOF by 384 KiB for repeated edits and increased it by
192 KiB for spread edits. Both sampled extent sums improved. Across 100
arms every retained and selected view matched and independent cycle
inspection issued no writes. All 32 timed 64 KiB arms lacked a staging
quote and skipped the offer. Their unpinned arms matched the mirror
through every cycle. The observations describe a modeled backing and
logical EOF. [Frozen corpus](#cmake-module-evolution-and-protection-geometry) ·
[Quotes, matched history and byte totals](evidence/cloud-cmake-seal-lifetime-2026-12-04.json)

### Find the smallest cohort that repays seal protection

Rebuild the ordered publisher revisions under `prior/<project>/` and
`current/<project>/`. The `revision-cohorts` layout keeps the original bytes
and per-project file order. It omits unrelated files and generated controls.
Use the same recipe for individual and combined runs so each individual
tree contains exactly the same publisher files as its part of the mix.

```sh
python3 tools/dev/build_frozen_corpus.py cmake revision-cohorts "$fixture" \
  --with-corpus postgresql --with-corpus sqlite
target='current/cmake/Modules/FindPython/Support.cmake'
for unit in 4096 65536; do
  for prefix in '' 'prior/'; do
    for arm in independent independent-memory-seal-at-4; do
      flitzfs_dense_rewrite_profile "$fixture" "$target" "$unit" "$arm" "$prefix" 0,0,0,0,0,0,0,0 8 repeat
    done
  done
done
```

The offer occurs after the fourth reopen, after the sampled range pass.
Require identical pre-offer observations and exact recovery of the selected
files. Record packed image and settled backing sizes separately. Compare
each offer with its own mirror before comparing the combined tree with
the sum of separate volumes. That second comparison also captures the
effect of sharing selectors, auxiliary ranges, and allocations. Interpret the
difference as whole-volume capacity and compare encoded data separately
before attributing any of it to compression.

With sufficient staging capacity, the current file-backed seal first
beats the equivalent mirror at these protected image sizes. The folded
workspace retains both native roots. The sealed candidate adds two base
roots and four tail records. Each eight-unit data stripe adds parity and
a descriptor. Packing descriptors keeps them separate from parity and
changes how many allocation units they occupy.

| Failure unit | Descriptor layout | Folded workspace | Equivalent mirror | Sealed base plus empty tail |
| --- | --- | ---: | ---: | ---: |
| 4 KiB | Separate | 212 KiB | 296 KiB | 292 KiB |
| 4 KiB | Packed | 184 KiB | 240 KiB | 236 KiB |
| 64 KiB | Separate | 832 KiB | 1,536 KiB | 1,472 KiB |
| 64 KiB | Packed | 768 KiB | 1,408 KiB | 1,344 KiB |

The current file-backed layout uses separate descriptors. On the combined
CMake, PostgreSQL and SQLite tree it produced these settled results.

| Failure unit | Earlier revisions | Mirror EOF | Offer EOF | Extra owner writes | Change in sampled range reads after the offer |
| --- | --- | ---: | ---: | ---: | ---: |
| 4 KiB | Retained | 2,112 KiB | 1,664 KiB | 3,622,624 bytes | +460,196 bytes |
| 4 KiB | Retired | 1,472 KiB | 1,216 KiB | 2,328,032 bytes | +203,028 bytes |
| 64 KiB | Retained | 2,304 KiB | 2,112 KiB | 3,540,704 bytes | −2,095,708 bytes |
| 64 KiB | Retired | 1,536 KiB | 1,536 KiB | 0 bytes | 0 bytes |

With earlier revisions retained at 64 KiB, the three separate volumes totaled
4,096 KiB and none qualified for a seal. The combined mirror consumed 2,304 KiB
before the seal saved its next 192 KiB. The combined PostgreSQL and SQLite
geometry tied its equivalent mirror and the current file-backed offer skipped
it. The Go and SQLite holdout also fell below the 64 KiB floor. These controls
show why the planner needs actual protected geometry and the surviving live set.

The scratch packed-descriptor trial priced and prepared the same file-backed
seal with the existing packed format. At 64 KiB with earlier revisions retained,
PostgreSQL plus SQLite crossed the boundary and ended 64 KiB smaller, with
3,016,416 extra owner write bytes and 6,224,333 extra read bytes. On the
three-project image, packing descriptors saved another 64 KiB and reduced
owner writes by 131,072 bytes and reads by 4,172,480 bytes relative to its
separate-descriptor seal. Both trials recovered exact contents. Keep the
packed case in the protection and lifetime comparison before choosing a
file-backed default. [Matched results and publisher inputs](evidence/cloud-seal-cohort-geometry-2026-12-04.json)

### Hold edit bytes constant while changing file locality

Use the expanded Go fixture at both failure units and the ordered SQLite
fixture at 4 KiB. Keep the primary target and earlier-revision retirement
from the timing replay. The `repeat` option measures repeated edits to the
primary file. The `spread` option cycles through the primary and up to
three named files in argument order. Each write applies the same 3,119
generated bytes at the same extent boundary in that file. For each seal
position, construction, the initial write history and the pinned
pre-reopen view match between localities. The profile verifies every file
after each independent reopen and reports the final digest of each edit
target.

```bash
for edits in 8,0,0,0 0,0,0,8 2,2,2,2 8,8,8,8; do
  for arm in independent independent-memory-seal-at-0 independent-memory-seal-at-1 independent-memory-seal-at-2; do
    flitzfs_dense_rewrite_profile "$fixture" "$target" "$unit" "$arm" "$retired" "$edits" 4 repeat
    flitzfs_dense_rewrite_profile "$fixture" "$target" "$unit" "$arm" "$retired" "$edits" 4 spread "${other_files[@]}"
  done
done
```

For Go, set `other_files` to `current/cmd/compile/internal/ssa/rewrite.go`,
`current/cmd/compile/internal/ssa/prove.go` and
`current/cmd/compile/internal/ssa/regalloc.go`, in that order. For SQLite,
use `sqlite/v3.54.1/src/pager.c`. An `edit_locality` row reports unique
files and extents touched in each reopen, committed input bytes, obsolete
record bytes and available image bytes before settlement. Compare the
sum of the four settled extents, final extent and backing writes across
the tested seal positions. These fixtures vary both the files touched
and the contents of the rewritten extents.

| Corpus and trace | Best reopen to seal with repeated edits | Best reopen to seal with spread edits |
| --- | ---: | ---: |
| Go, 4 KiB, two edits per reopen | 1 | 2 |
| Go, 64 KiB, eight edits per reopen | 1 | 2 |
| SQLite, 4 KiB, two edits per reopen | 2 | 1 |
| SQLite, 4 KiB, eight edits per reopen | 2 | 1 |

Best means the lowest sum of the four sampled extents, with ties broken
by backing writes, fences and reads. In the 4 KiB eight-edit trace, both
localities favored reopen 1. Spreading the edits reduced the sum by
128 KiB across the four samples and increased the final file by 768 KiB.
Report both outcomes before using a timing ranking to predict settled
capacity on a longer trace.
Across all twelve matched traces, locality changed the highest-ranked
timing in four. Reusing the repeated-edit timing missed the lowest sum
for spread edits in three. All 96 runs verified exact retained and
selected bytes.
[Matched edit locality evidence](evidence/cloud-tail-edit-locality-2026-12-04.json)

### Check whether a quiet tail changes seal timing

Extend the eight-edits-per-reopen locality comparison to eight cycles.
Use the same Go and SQLite inputs. Compare the mirror and the single
private-memory offers at positions 1 and 2 with the same first four
cycles in every case. Follow them with four quiet reopens or four more
eight-edit reopens.

All 36 replays matched the previous four-cycle measurements and verified
the held and selected data. In all 18 quiet-tail replays, the file extent
stayed constant across the last four samples. On the quiet Go traces the
later offer won at two failure-unit and locality combinations.

| Go quiet-tail case | Final EOF with the four-cycle choice | Final EOF with the eight-cycle choice | Reduction in the sum of eight samples |
| --- | ---: | ---: | ---: |
| 4 KiB, spread edits | 2,752 KiB | 1,984 KiB | 3,072 KiB |
| 64 KiB, repeated edits | 3,072 KiB | 2,048 KiB | 4,096 KiB |

The later offer used about 3.3 MB more backing writes than the mirror in
both cases and tied the mirror's final EOF. A third timing change, on the
4 KiB repeated-edit Go trace with continued writes, tied on the sum of
the eight size samples. The later offer ended 640 KiB smaller and used 253 fewer
owner write bytes than the earlier offer. Keep per-cycle size, final EOF,
and owner traffic visible when comparing timing.
[Eight-cycle locality results](evidence/cloud-settled-tail-edit-locality-2026-12-04.json)

### Compare a later offer before and after the first quiet reopen

Extend the three Go cases whose preferred timing changed. Offer a single
private-memory seal at position 4, after the four shared edit cycles,
and at position 5, after observing the first quiet or busy cycle.
Compare both positions with the same early offers and mirror control.
All 12 additional runs recovered the held and selected bytes exactly.

Position 4 won on the sum of the eight size samples in all three quiet
tails. Waiting until position 5 kept the same final extents, 1,536 KiB in
both 4 KiB cases and 1,984 KiB in the 64 KiB case. Under continued edits
the later offers gave no reduction in the eight-sample size sum against
the best early offer. Staying on the mirror when edits continued saved
owner writes for repeated 4 KiB edits and used more writes for spread
4 KiB and repeated 64 KiB edits. Keep file locality and remaining
workload uncertainty in the next admission comparison.
[Later offer results](evidence/cloud-late-seal-offer-2026-12-04.json)

### Account for a reader retained through seal publication

Repeat the eight-cycle expanded Go trace with `repeat-held` or
`spread-held` in place of `repeat` or `spread`. Use the same `prior/`
retirement and offer the same private seal at cycle 4 or 5. Keep the
current snapshot alive through publication, independently verify its file
contents, then release it and finish retirement. Compare the held and
drained EOFs. Record the extra snapshot-open and verification reads
separately from the owner work of the seal.

For a quiet tail, compare time-weighted occupied bytes with the matching
mirror. If the held EOF is above the mirror and the drained EOF is below
it, divide the temporary excess by the steady saving. The result is the
minimum ratio of time after reader release to time held for the modeled
space-time gain. The three Go controls measured 16/17, 16/7 and 23 for
4 KiB repeated, 4 KiB spread and 64 KiB repeated edits respectively.
Use observed reader lifetimes and separately price backing writes before
using the ratio for scheduling.
[Retained reader and size-time evidence](evidence/cloud-cold-seal-held-reader-2026-12-04.json)

### Check the work limit for a dense seal quote

Call `estimate_dense_seal_footprint(workspace_bytes, maximum_run_visits)`
with a settled dense session. For an eligible plan, compare the result
with the full quote for the same workspace. Count the source and advice
against one allowance. A zero or exhausted allowance returns an empty
quote. For expensive fragmented maps, leave the decision pending until a
later opportunity has enough budget for a complete quote.

Run the sealed-session and `--dense-tail` controls. The latter counts a
source by its one exterior run. Counting a populated advice range needs
one more visit. An unmapped advice range needs only a tree lookup. Compare
all resulting geometry and funding fields and count provider reads,
writes, flushes and write admissions around the quote.

For scale, construct alternating allocated and empty slots and vary the
range being counted. Use a single mapped run, a large middle range and a
dominant range whose complement has two runs. Keep one mapped advice slot
outside each range. Compare the full result with the result within 64
visits and verify the first sufficient allowance independently.
In the 65,536-run map, the dominant range and its advice needed three
visits, while the middle range needed 32,801. For 512 middle-range
queries, the median CPU time was 70.782 ms for the full quote and
0.135 ms for the 64-visit refusal. The bounded dominant-range quote
matched the full result in the same model.
[Bounded seal quote evidence](evidence/cloud-bounded-seal-quote-2026-12-04.json)

### Compare both seal workspaces under one allowance

Call `compare_dense_seal_workspaces(private_workspace_bytes, maximum_run_visits)`
to price file and memory staging against the same settled allocation
map. Count the source and advice once, then compare each quote with its
individual estimate. Use a zero private allowance for the file quote
alone. Test a private allowance below one commit unit and a shared run
allowance one visit short of the complete count. The first leaves the
file quote available. The second leaves both empty.

Reuse the fragmented-map controls from the bounded quote. Compare two
individual calls with one paired call on the same map. Read and write
counters should stay steady. Record peak staging extent, fully packed
bounds and funding for each workspace separately. Actual preparation
still checks its resource lease and provider admission.
For 512 comparisons of the large middle range in the 65,536-run map,
the median CPU time was 142.160 ms for separate calls and 76.385 ms for
the paired call. Both arms returned the same complete quotes. The single
paired allowance was sufficient at 32,801 visits.
[Paired workspace quote evidence](evidence/cloud-paired-seal-quotes-2026-12-04.json)

### Compare grouping and sealing after partial retirement

The mixed fixture interleaves Go 1.26.11 and 1.27.4 source files from
both release branches. Twelve files per revision include long source
and short support files. Four upstream GIF, JPEG and PNG files and two
deterministic incompressible files remain live in every arm.
[Official Go release inputs](https://go.dev/dl/)

```sh
python3 -B tools/dev/stage_mixed_go_corpus.py \
  docs/evidence/cloud-mixed-go-retirement-2026-12-04.json "$fixture"
for unit in 4096 65536; do
  for retired in '' earlier/expire/ earlier/; do
    for arm in independent grouped independent-memory-seal-at-1 grouped-memory-seal-at-1; do
      flitzfs_dense_rewrite_profile "$fixture" current/go/parser/parser.go "$unit" \
        "$arm" "$retired" 8,0,0,0,1,0 6 first-warm
    done
  done
done
```

The middle arm retires six earlier files totaling 197,488 bytes.
Both memory-seal arms offer the same 16 MiB ceiling after the first
reopen's edits. Each reopen reads the same range twice on one newly
opened handle per retained file, near the first native extent boundary
or the end of a shorter file. Record open, first and repeated read traffic
independently. Compare fully settled file extent and peak staging with
the total backing reads, writes and fences. Verify the held view and
every selected file on each independent reopen.
At 4 KiB, grouping before the seal settled at 1,408 KiB in all three
retirement arms. The seal without grouping settled at 1,536, 1,472 and
1,408 KiB respectively. Grouping added 172,534, 401,869 and 1,013,490
backing write bytes over the matched seal-only arms. At 64 KiB all four
policies settled at the same extent within each retirement arm. Group
discovery read an additional 6,211,973 bytes in each matched replay.

On the second reopen of the 4 KiB partial-retirement trace, grouping
plus sealing used 428 backing requests and 1,753,088 bytes to open
handles and read the measured ranges twice. Grouping alone used 832
requests and 1,294,162 bytes. The two counts give different rankings.
[Mixed Go retirement evidence](evidence/cloud-mixed-go-retirement-2026-12-04.json)

### Check the compacted floor before group discovery

The opt-in screen compares the full current packed image against the
same geometry with only the required native records and zero payload
bytes. Group publication retains one record for each extent and the
namespace record. Equality proves that even an ideal candidate cannot
pass the existing strict compacted-size comparison. The proof applies
to one image generation. Foreground deferral and active or funded advice
retain their normal scheduling.

Run `flitzfs_native_group_maintenance_tests --indexed` to compare the
ordinary controller and the floor screen with two tiny files at 64 KiB.
Check the proof again after a namespace update. Add a related family
above the floor, require a published group and verify the held and selected
bytes independently. In the original controls, the ordinary controller
read 115,338 backing bytes at the floor in the codec-enabled build and
73,326 in the raw-only build. The screen read and wrote zero in both.

Use `first-warm-floor` in the mixed Go profile to compare the screen
with ordinary discovery at both failure units. The four partial-retirement
replays stayed above the floor. They matched the prior grouping traffic,
settled size and selected bytes. A tighter candidate-specific bound
needs to price the affected records, including any anchors and index
records a group could retire.
[Checkpoint floor evidence](evidence/cloud-group-geometry-screen-2026-12-04.json)

### Attribute group discovery traffic

Use the mixed Go fixture with grouping, both failure units and the
same resource observations as the lifetime replay. Read the backing
counters before and after each maintenance advance. Attribute a step
using the change in sampled extents, attempted groups, published groups
and declined groups, then its phase transition. Compare the sum with the
logged grouping total. Keep requests, bytes and writes separate.

Of the 6,211,973 bytes in the original 64 KiB control, 2,589,962
belonged to final refusals, 1,865,160 to sampling and 1,730,647
to group preparation. The remaining 26,204 belonged to the end of the
scan. Read reuse within a final decision keeps the current inode and
the name index metadata in the freshly checked snapshot. The final
comparison still validates each extent's ownership and generation.
The matched 64 KiB runs used 908 requests for final refusals, down from
1,008. The total discovery read count fell from 2,363 to 2,263 and
bytes fell by 53,550. At 4 KiB, publication and refusal together used
100 fewer requests and read 43,315 fewer bytes. Settled sizes, selected
and held bytes, writes and fences matched across the twelve replays.
[Group decision evidence](evidence/cloud-group-decision-traffic-2026-12-04.json)

Consecutive samples now reuse checked name-index and paged lookup metadata
within a discovery window. A different checkpoint starts with a fresh
lookup, and candidate preparation still reads and verifies its own inputs.
In the matched partial-retirement trace, sampling reads fell from 978 to
608 at 4 KiB and from 609 to 239 at 64 KiB. Total discovery read bytes fell
by 1,277,690 at each failure unit. The selected groups, writes, fences and
final durable image digests matched.
[Sampling evidence](evidence/cloud-group-sampling-metadata-2026-12-04.json)

### Measure group encoding after the membership check

Run the grouped partial-retirement trace at both failure units.
Record the comparator's checked current and final packed bounds and
its proposed record membership. The lower bound charges unchanged
records, headers, index geometry and the smallest mandatory native
root length among alternatives. Give encodable replacements zero
payload bytes. Equality rules out a strict saving.

On Linux Release, link counters around compacted admission and the
store encoder. Repeat five paired runs with alternating order.
Compare each refusal against the original complete encoder comparison.
Check the full replay output, including provider traffic, settled
size, group selections and independent readback. The refused path
reports the original batch's conservative raw upper bound. Candidates
that reach encoding continue to report the selected encoded bound.

At 64 KiB, the proof avoided store encoding in 32 of 33 decisions.
Codec calls fell from 224 to 6 and median combined admission CPU
time fell from 9.985 ms to 1.940 ms. At 4 KiB, codec calls fell from
160 to 136. Refusal time fell from 2.223 ms to 1.705 ms at the median,
while total time across accepted and refused cases varied across the
five pairs. All ten paired replays matched byte for byte.

Measure the size decision against a freshly verified paged root. Its checked
page now serves the delete checks and compacted inventory together. In the
partial-retirement replay, final refusals used 842 backing reads at 64 KiB,
down from 908. At 4 KiB, publication and refusal together used 46 fewer
reads. The saving was 270,336 and 188,416 backing bytes respectively.
[Size decision I/O](evidence/cloud-group-pricing-root-2026-12-04.json)

### Price independent groups before preparing them

Use the private replay patch at `2567458`. Apply it with
`git apply --unidiff-zero` inside a scratch archive of that revision. Build
the dense rewrite profile and native group tests with the pinned CPU codecs.
Run the mixed Go retirement arms, the PostgreSQL and SQLite deferred-seal
arms, and the `--indexed` and `--indexed-changes` controls. The patch also
supplies `tests/group_frontier_geometry_shadow.cpp`. Link it against the
same CPU core and codec libraries to check rightmost reference insertion
against the actual name-tree editor.
[Private replay patch](evidence/cloud-independent-group-frontier-shadow-2026-12-04.patch)

For a fresh base whose members are independent extents, require its new
reference parent to sort after every existing name-index key. Record the
old rightmost path. Price the proposed members, new base and name-index
root at zero encoded bytes, charge the mandatory native root rebound
length, and allow all old pages on that path to disappear. Extra reference
pages cost zero in the estimate. The complete comparison continues to
decide each trial. Compare the estimate with its reported after bound and
check every actual winner against the proposed refusal.

The shadow estimate ruled out 155 of 254 completed decisions. It covered
all 59 direct packing decisions at 64 KiB, and all 69 published groups
survived the screen. The geometry fixture covered 168 plans, including
44 with page splits and 88 with multi-page rightmost paths. The replays
used the full existing preparation path, so their provider traffic includes
the extra shadow reads.
[Matched estimates and geometry](evidence/cloud-independent-group-frontier-shadow-2026-12-04.json)

Run the live CPU comparison by replacing `first-warm` with
`first-warm-pack-floor` in the same profile command. The new mode enables
`skip_independent_packs_at_compacted_floor` for initial discovery. Count
`pack_floor_refusals` and record discovery reads before comparing selected
groups and the six-reopen Go results. Apply the profile patch with
`git apply --unidiff-zero` to a scratch copy of the tested sources to record
per-turn I/O and the final durable image digest.
[Profile instrumentation](evidence/cloud-independent-pack-floor-profile-2026-12-04.patch)

Run the PostgreSQL and SQLite comparisons with `grouped-deferred-cold`,
the earlier revision prefix retired and the `1,0` edit schedule across
two reopens. Use the same `first-warm` and `first-warm-pack-floor` options
at both failure units. [Held-out target files and prefixes](#compare-quiet-window-rules-with-every-seal-opportunity)

| Source family | 4 KiB reads saved | 4 KiB bytes saved | 64 KiB reads saved | 64 KiB bytes saved |
| --- | ---: | ---: | ---: | ---: |
| Mixed Go | −13 | 2,069 | 541 | 1,387,075 |
| PostgreSQL | −9 | −9,957 | 37 | 95,031 |
| SQLite | 32 | 97,825 | 125 | 280,547 |

All 16 matched volume replays kept the same selected groups, writes,
fences and final durable image bytes. The dedicated profitable 64 KiB
pack saved 131,072 compacted bytes with the screen enabled. An unrelated
write changed the size decision for two extents with the same object IDs
and revisions.
[Live packing comparison](evidence/cloud-independent-pack-floor-2026-12-04.json)
[Group encoding floor evidence](evidence/cloud-group-encoding-floor-2026-12-04.json)

For the automatic-policy comparison, run `first-warm-auto-pack-floor`
against the same `first-warm` control. Use the actual indexed mirrored
checkpoint's isolation unit to choose the floor check. The automatic route
uses the check at 64 KiB. The comparison retains `first-warm-pack-floor`
as the force-on control at both geometries. Match the durable image digest,
write and fence counts and independently recovered bytes across the two
reopens before comparing discovery traffic.

| Source family, prior versions retired | Automatic refusions at 64 KiB | Discovery read bytes saved at 64 KiB |
| --- | ---: | ---: |
| CMake | 13 | 939,593 |
| Expanded Go | 15 | 1,345,581 |
| PostgreSQL | 2 | 95,031 |
| SQLite | 7 | 280,547 |

The 16 automatic and control runs produced identical durable image digests,
payloads, selected groups, writes and fences within each pair. The 4 KiB
pairs recorded zero floor refusals and identical discovery traffic. The
64 KiB pairs saved 5.4–29.0% of modeled discovery read bytes.
[Automatic packing-floor evidence](evidence/cloud-automatic-pack-floor-2026-12-04.json)

For the retirement census, apply the separate record instrumentation patch
to the source tree named by its evidence and rerun the ten default-screen
arms. Use `grouped` across the Go retirement matrix and
`grouped-deferred-cold` for PostgreSQL and SQLite. Capture the ordinary
profile on standard output and the record inventory on standard error.
Within the old image, join the retained and current records by object ID,
primary and peer address, header bytes and stored bytes. Reconcile data
object IDs in the replacement. Count encoded bytes and headers for each
replica, and verify identical settlement totals and final durable digest
against the matched profile. Keep the extra census reads outside the
settlement windows. [Record instrumentation](evidence/cloud-retirement-record-census-profile-2026-12-04.patch) ·
[Record census](evidence/cloud-retirement-record-census-2026-12-04.json)

For the spread-edit control, apply its patch after the record instrumentation
and keep the mixed Go `grouped` arm. At each failure unit run `earlier/expire/`
and `earlier/` with `0,0 2 first-warm`, then run each again with
`0,0 2 spread current/cmd/compile/internal/ssa/prove.go current/cmd/compile/internal/ssa/regalloc.go`.
Use the same parser target. This changes which file receives each of the
32 foreground writes and holds its byte stream, offset, and length fixed.
The final durable bytes are verified against each run's own edit trace.
[Spread instrumentation](evidence/cloud-retirement-spread-profile-2026-12-04.patch) ·
[Spread results](evidence/cloud-retirement-spread-2026-12-04.json)

For byte-accurate occupancy, apply the published-root patch after the two
record and spread patches. It uses the checked paged layout to emit each
mirror's contiguous segments and any distinct alternate published root.
Count the reserved root region and the checked addresses relative to the
paged image. Compare the same 18 runs with their earlier settlement
counters and durable digests. The mirrored-payload target also tests a
first-root publication cut, where the old durable root still references a
deleted record. Keep the results scoped to the paged image until the outer
selector and physical allocation map have been reconciled.
[Published root instrumentation](evidence/cloud-published-range-census-profile-2026-12-04.patch) ·
[Published root evidence](evidence/cloud-published-range-census-2026-12-04.json)

For the outer ownership census, apply the allocation-map patch after the
published-root patch. Read each map from an independent durable copy before
rotation, after publication with an old reader held, and after the reader
releases. Require the paired outer selector to select the expected image.
Match all inner frame windows to mapped slots. Confirm the held reader's
inactive range stays allocated, its final release retires it, and the new
range preserves its logical mapping. Compare the same replays and their
durable digests. [Allocation-map instrumentation](evidence/cloud-retirement-map-census-profile-2026-12-04.patch) ·
[Mapped ownership evidence](evidence/cloud-retirement-map-census-2026-12-04.json)

For the read-denial shadow, apply its patch after the allocation-map patch
and repeat the same 18 runs. For each run, reopen independent retained and
current backing copies through a read-only provider. Refuse reads that
intersect mapped windows outside the two frame inventories. Require
zero refusals on both exact readbacks and a refusal on the control that
hides the current paged root controls. Match the baseline settlement
counters and final durable digest. This fixture covers steady paired
roots. Interrupted selectors and allocation transitions need separate
cuts. [Read-denial instrumentation](evidence/cloud-retirement-window-shadow-profile-2026-12-04.patch) ·
[Read-denial evidence](evidence/cloud-retirement-window-shadow-2026-12-04.json)

Run `bounded_native_volume_file_dense_session_cuts` for the composed census.
At each modeled interruption, the test independently decodes both outer
selector slots. For a settled map it opens each distinct selected image,
compares its bytes and bank ranges to the diagnostic, and checks for writes
during the census. For an unsettled map it requires a refusal before the
diagnostic emits ranges. Use both failure units and include the paired
ordinary control before counting distinct selector cases.
[Interrupted dense census](evidence/cloud-dense-selector-census-2026-12-04.json)

For the region quote, group mapped windows that the two steady roots leave
unreferenced into maximal contiguous ranges. Then count fully covered groups
at widths of one, two, four, eight and sixteen windows, aligned to the
image's logical start. Require the one-window case to reproduce the
read-denial counts. Compare group counts before merging adjacent groups.
The quote measures logical coverage. Cost the allocation transitions and
provider traffic before choosing a reclaim schedule.
[Region width comparison](evidence/cloud-dense-retirement-region-quotes-2026-12-04.json)

For the local retirement prototype, apply its patch after the read-denial
patch. Use the same 18 replays. On a disposable dense copy, merge present
denied windows into ranges, flush the allocation changes, pack the tail and
check independent payload reads. Record retirement and packing provider
writes and EOF separately, then compare them with the ordinary held and
released settlement phases. To repeat the interruption and shared-pin
controls, apply each additional patch separately to that prototype. Run the
4 KiB Go partial-retirement trace and the 64 KiB three-file full-retirement
trace. At each interruption verify exact bytes before and after the fresh
writable reopen. For the shared-pin control verify both readers after both
retirement batches and run the independent CPU reopen.
[Interior retirement patch](evidence/cloud-retirement-interior-replay-profile-2026-12-04.patch) ·
[Interruption patch](evidence/cloud-retirement-interior-cuts-profile-2026-12-04.patch) ·
[Shared-pin patch](evidence/cloud-retirement-shared-pin-profile-2026-12-04.patch) ·
[Prototype evidence](evidence/cloud-retirement-interior-replay-2026-12-04.json)

For the allocator quote comparison, apply the quote patch to the interior
retirement prototype. Before retiring a range, require a quote within
128 work units and count backing calls. Refuse an uncommitted allocation
map and reprice after the fence. Compare the quoted mapped retirement to
the settled map and the packed EOF floor to the measured EOF after tail
packing completes. [Quote instrumentation](evidence/cloud-dense-interior-quote-profile-2026-12-04.patch) ·
[Interior quote evidence](evidence/cloud-dense-interior-quote-2026-12-04.json)

Run `flitzfs_native_volume_file_tests --dense-session` to reproduce the live
quote comparison at 4 KiB and 64 KiB. It obtains the quote from the current
writer, then independently verifies the closed RAM copy and retires its gaps
before packing to EOF. It compares mapped bytes, packed EOF and selected file
contents, and checks selector read failure, exhaustion, retained readers and
stale generation. Capture the `dense_live_interior_reclaim` rows.
Apply the live quote patch after the allocator quote patch for the corpus
comparison. Keep the original retained reader in place while sampling the
live session for read-free deferral. Resume a durable copy of the exact
selected checkpoint and record four work budgets before any rotation.
Match each complete quote against the actual retirement and settled EOF.
[Live quote instrumentation](evidence/cloud-dense-live-interior-quote-profile-2026-12-04.patch) ·
[Live quote evidence](evidence/cloud-dense-live-interior-quote-2026-12-04.json)

Run `bounded_paged_mirrored_payloads` for the resumable census comparison.
Use the compact and shared bank layouts at 4 KiB and shared banks at 64 KiB.
Compare the ordered ranges against the full walk, then repeat with eight
work units per turn. Record incremental backing reads, zero writes and the
root, reader and stale-checkpoint controls. Repeat the 18 live volume
replays with the same corpus and controls to cross-check the streamed range
merging. [Resumable census evidence](evidence/cloud-resumable-metadata-census-2026-12-04.json)

Run `bounded_native_volume_file_dense_tail` to compare incremental mapped
counts with the one-call allocator quote. Use one work unit per turn and
match all three byte fields. Exercise an equal-cardinality map change,
allocator reopen, an uncommitted map and physical tail shortening. Verify
that reading each estimate issues no backing operation.
[Resumable allocator evidence](evidence/cloud-resumable-dense-quote-2026-12-04.json)

Run the same 18 corpus replays with the live resumable patch applied after
the live quote patch. Compare three per-turn budgets against the one-call
quote and the independently retired ranges. Capture `resumable_volume_quote`
rows, provider traffic and any repeated work. For the live fault controls
run `bounded_native_volume_file_dense_session` with the eight-work scan and
nine-work final confirmation at both failure units.
[Resumable live quote instrumentation](evidence/cloud-live-resumable-quote-profile-2026-12-04.patch) ·
[Resumable live quote evidence](evidence/cloud-live-resumable-quote-2026-12-04.json)

Run `bounded_winfsp_volume_file` for the supplied-observation SDK control.
Record `winfsp_dense_interior_idle`, compare the complete quote with the
serialized session estimate, then invalidate a paused scan through a
foreground callback write. Include fresh, stale, busy, low-memory and
reused-capture controls and hold a reader across a turn. Require zero
provider writes or admission during the read-only turns, then allow the
ordinary copy to finish and reopen the selected payload independently.
[Idle quote evidence](evidence/cloud-idle-dense-interior-2026-12-04.json)

Run `bounded_native_volume_file_dense_session` for selected image ownership
counts. Hold a snapshot while publishing an edit, acquire a second snapshot
of the current checkpoint, and require both decoded readings to stay exact.
Close them and reconcile the counts. Also open an independently constructed
snapshot on the same backing and require an unexplained-alias report without
converting it to a registered reader. Capture `dense_reader_ownership` and
`dense_untracked_reader`.
[Reader ownership evidence](evidence/cloud-dense-reader-ownership-2026-12-04.json)

Use the same dense fixture for the explicit `current_checkpoint` policy.
Hold one reader from the first turn and admit a second immediately before
the final root confirmation. Compare the returned bytes and work with the
reader-free quote. Publish between turns in a separate run and require the
reader of the earlier checkpoint to defer before backing I/O. Check the
same refusal with an independently opened alias. Capture
`dense_reader_aware_quote` and `dense_untracked_reader` in both builds.
[Reader-aware quote evidence](evidence/cloud-dense-current-reader-quote-2026-12-04.json)

Run the one-unit retirement batch on the same established dense history.
Derive the first mapped gap independently by walking the durable selectors,
paged roots and allocator. Compare every selected-image mapping after the
batch, then verify both held readers and a subsequent write through writable
reopen. At each failure unit, interrupt both directory writes and both
fences under all three modeled failure modes. Keep unreadable directory and
foreground publication controls. Count the released allocation, directory
write bytes and EOF as distinct observations.
[Live retirement batch evidence](evidence/cloud-dense-live-retirement-batch-2026-12-04.json)

For grouped retirement, freeze the selected checkpoint and identify a prefix
of the mapped gaps that contains two disjoint intervals. Release exactly
that prefix using repeated one-unit transactions and one same-directory
transaction. Use the same scan work per turn. Exclude fixture setup, reader
creation and verification outside the operation when summing backing reads.
Compare directory write bytes, total scan reads, turns and fences. Recover
all four grouped write and fence cuts with the same three interruption modes.
Compare the recovered mappings against the full prefix and require either
all or none of the proposed units to have retired. Include a candidate that
crosses a physical directory boundary and verify the later group stays live.
[Grouped retirement evidence](evidence/cloud-dense-grouped-retirement-2026-12-04.json)

### Measure dense interior reclamation

Run the Windows SDK preflight from `bounded_winfsp_volume_file`. Compare two
one-unit retirements with one two-unit retirement at the same reclaimed
capacity. Confirm a real SDK read callback is waiting at the first fence,
record the elapsed callback and controller turn and the wait lower bound
through entry into the second fence. Report the uncontended read sample and
the number of queued reads. These samples verify the timing boundary in a
controlled model. Use the mounted protocol below to qualify latency.
[WinFsp callback timing evidence](evidence/cloud-winfsp-interior-retirement-timing-2026-12-04.json)

For mounted timing, feed each arm the same timestamped foreground requests
and start from a durable copy of the same volume. Record arrival-to-owner
wait, owner hold time, provider fence time and acknowledged completion for
each operation. Report p50, p95, p99 and the maximum with sample counts.
Include periods with a long-held reader and record cancelled or abandoned
scan work. Compare releases at equal reclaimed capacity and verify the final
namespace through the independent CPU reader after each run.

The disposable writable CI profile starts with a two-unit pilot. Each arm
generates the same overwrite history on a fresh fixture and submits its
uncached read at the first provider fence. The source checks the actual SDK
read callback before beginning the fence, records provider flush durations,
and waits for the client acknowledgement before the next request. The client
records `ReadFile` time and checks the lower bound for that same turn. CI
reconciles both structured arms against the provider receipts and verifies
matched reclaimed bytes, EOF and independently recovered payload digests.
Use the pilot to validate attribution before collecting distributions from
sustained foreground arrival traces.
[Mounted pilot fixture](evidence/cloud-mounted-dense-retirement-timing-2026-12-04.json)
[Retirement report checks](evidence/cloud-mounted-retirement-reconciliation-2026-12-04.json)

In the first disposable mounted run, each arm released 128 KiB of mapped
allocation and preserved the 2,883,584-byte file extent. The single-unit
arm issued four backing flushes totaling 391.3 μs across two turns. The
grouped arm issued two flushes totaling 193.8 μs in one turn. The two arms
passed retained and independent CPU readback. Their aggregate maxima are
single-guest observations from deliberately aligned requests. Use the per-read
reports and a sustained workload to judge foreground interference.
[Hosted mounted results and binary receipts](evidence/cloud-mounted-dense-retirement-timing-2026-12-04.json)

The per-read hosted comparison independently reconciled all three queued
requests with their owning turns and flushes. Both arms released 128 KiB and
preserved the same recovered bytes. The two single-unit reads took 423.5 μs
and 326.8 μs. The grouped read took 512.6 μs. Use the scheduled trace and
repeated workloads to measure how often this additional per-turn latency
occurs while the total number of flushes falls.
[Per-read hosted timing receipts](evidence/cloud-mounted-retirement-reconciliation-2026-12-04.json)

### Replay scheduled reads during interior reclamation

The disposable basic job also runs `--run-dense-retirement-load-ci`. A single
external Win32 client submits the same 128 uncached 4 KiB reads against each
fresh mounted fixture. Their planned starts are one millisecond apart, with
offsets alternating between zero and 4 KiB. Run a foreground-only control,
two single-unit retirement turns and one grouped turn. Both retirement arms
must release the same 128 KiB and leave the same file extent and recoverable
payload as the control. The source retains a snapshot until client completion.

The client uses a high-resolution waitable timer and records actual issue and
completion using the same machine performance counter as the owner. Measure
the elapsed time from the scheduled arrival even when an earlier read or
host scheduling delays issuance. Keep issue lateness, `ReadFile` time and
scheduled-to-completion latency in separate distributions. Report nearest-rank
p50, p95, p99 and the maximum for all 128 requests in each arm. The owner
records admitted census work, busy offers, committed owner turns and both flush
intervals in each such turn. The verifier checks the schedule and those timing
boundaries, counts the requests whose `ReadFile` interval overlaps an owner
turn, and confirms exact payload agreement and mount cleanup. The earlier
aligned probe measures callback queue timing.

A foreground read can arrive after the owner lock is taken and defer the
retirement offer. Count these offers with lock-busy offers. Start a fresh
census within the same batch deadline when a foreground deferral clears it.
Keep the original arrival schedule. A failed read still fails the trial and
records its request index and the supervised source exit.
[Aborted read and admission controls](evidence/cloud-mounted-retirement-foreground-deferral-2026-12-04.json)

The first hosted run reconciled the three binary records from each arm and
verified all 384 reads. Both retirement arms released 128 KiB and recovered the
same payload as the foreground control. The longest `ReadFile` in each
retirement arm overlapped a retirement turn.

| Observed arm | Overlapping reads | `ReadFile` maximum | Scheduled-to-completion p95 | Backing flushes |
| --- | ---: | ---: | ---: | ---: |
| Foreground only | 0 | 300.4 μs | 827.6 μs | 0 |
| Single-unit retirement | 2 | 763.2 μs | 869.3 μs | 4 |
| Grouped retirement | 1 | 858.9 μs | 787.6 μs | 2 |

The three overlaps describe one short read-only trace on a disposable guest.
[Scheduled read results and binary receipts](evidence/cloud-mounted-retirement-load-2026-12-04.json)

### Replay mixed traffic across retirement epochs

Run `--run-dense-retirement-mixed-ci` in the same disposable basic job.
Run three fresh fixtures per epoch and rotate foreground-only, single-unit
and grouped retirement through each execution position across three epochs.
Use the same 128 scheduled uncached 4 KiB reads and release the same 128 KiB
in both retirement arms. Check the same image extent within an epoch before
the write burst.

At the 65th scheduled arrival, wait for the owner to finish, write two
4 KiB sectors at offsets zero and 4 KiB, and flush each write. Use a distinct
payload per epoch and keep the original schedule for the remaining 64 reads
so their response times include delays caused by the burst. Check the original
bytes through the held snapshot and the new bytes through an independent read
and a fresh writable reopen. Record the post-write extent, selected checkpoint,
namespace sequence, read overlap, write and flush durations, and burst latency.
Run `--profile dense-retirement-mixed` in the Python verifier to reconcile the
nine source receipts and their measured execution order.

The portable CPU control and revised hosted probe passed the snapshot and
fresh-reopen checks for all nine arms. The hosted receipts cover 1,152 reads
and 18 flushed writes. At equal reclaimed capacity, six reads overlapped a
single-unit turn and two overlapped a grouped turn. Both retirement arms
ended 128 KiB below the foreground-only file extent after the write burst
in every epoch. The burst begins after retirement. A sustained overlap trial
needs independently scheduled writes that can arrive during an owner turn,
followed by a replay on supported installed backing.
[Mixed replay setup and hosted receipts](evidence/cloud-mounted-retirement-mixed-2026-12-04.json)

### Queue a mounted write at the retirement fences

Run `--run-dense-retirement-write-ci` in the disposable basic job. Start a
fresh mount for each of the foreground, single-unit and grouped controls.
Keep the seed, offset, 4 KiB write and explicit flush identical. In the
retirement controls, release the client just before the first provider fence
of the final batch. Wait for its WinFsp write callback to enter and register
foreground demand before starting that fence. The first turn of the
single-unit control completes before the write is released.

Reconcile the client and source clocks with `--profile dense-retirement-write`.
Both provider fences must finish before the write callback returns. Verify the
old payload through the held snapshot and the new payload through an independent
read and a fresh writable reopen. Record post-write file extents, time spent
waiting through the fences and explicit flush time separately. This trial
controls one write per arm. A sustained replay needs independently scheduled
writes and repeated reuse on supported backing. The hosted controls ended at
3,072 KiB without retirement and 2,944 KiB in both retirement arms. The
single-unit arm used four fences, the grouped arm used two, and both
recovered the same flushed payload and namespace sequence. The six archived
actor receipts also reproduced the hosted verifier's complete output.
[Aligned write design and hosted receipts](evidence/cloud-mounted-retirement-aligned-write-2026-12-04.json)

### Replay sustained sector churn on the CPU model

Run `flitzfs_native_volume_file_tests --profile-dense-retirement-churn`.
It alternates 4 KiB sector overwrites in one fixed 8 KiB file for 24 cycles.
Compare foreground-only, single-unit and grouped retirement at 4 KiB and
64 KiB failure units. Hold the previous snapshot across each flush, check
its old bytes, and require retirement to defer without backing I/O while
that snapshot is superseded. After closing the pin, let each maintenance
arm retire up to two units. Verify the durable image after each cycle and
verify an additional write by a fresh owner at the end of each arm.

Both retirement arms kept the same file extent through all 24 cycles in
each geometry. Grouped retirement used 26 fences versus 32 at 4 KiB, and
48 versus 96 at 64 KiB, at equal retired capacity. This is a fixed-live-set
RAM replay with a maintenance opportunity after each write. Carry its
operation trace and exact recovery checks to the mounted comparison.
[Sustained CPU churn evidence](evidence/cloud-dense-retirement-sustained-2026-12-04.json)

Run the same executable with `--profile-dense-retirement-cadence` to batch
opportunities after one, two, four or eight acknowledged writes. Keep the
allowance at two units per write and the same 24-write trace. In each geometry
all four schedules retired the same capacity and ended with the same mapped
bytes. The file extent stayed at its peak when the last batch finished.

| Failure unit | Writes per opportunity | Peak EOF | Publication fences | Maintenance backing reads |
| --- | ---: | ---: | ---: | ---: |
| 4 KiB | 1 | 1,152 KiB | 26 | 6,139,424 B |
| 4 KiB | 2 | 1,152 KiB | 24 | 4,156,064 B |
| 4 KiB | 4 | 1,216 KiB | 12 | 2,168,256 B |
| 4 KiB | 8 | 1,344 KiB | 6 | 1,084,096 B |
| 64 KiB | 1 | 2,816 KiB | 48 | 4,349,344 B |
| 64 KiB | 2 | 2,944 KiB | 24 | 2,174,624 B |
| 64 KiB | 4 | 3,200 KiB | 12 | 1,087,328 B |
| 64 KiB | 8 | 3,712 KiB | 6 | 543,552 B |

Use the two-write case to measure the next point on both geometries. At
4 KiB it preserves the modeled file extent and reduces maintenance reads.
At 64 KiB it costs 128 KiB more file extent and halves the fences. Extend
the comparison to a held-out operation stream and the supported backing
before choosing when to offer retirement.
[Retirement cadence evidence](evidence/cloud-dense-retirement-cadence-2026-12-04.json)

### Replay retirement cadence under a provider ceiling

Run `flitzfs_native_volume_file_tests --profile-dense-retirement-pressure`.
Apply the two smallest distinct EOFs from the unbounded cadence replay as
provider ceilings after seeding the image. Keep the 24-write workload, the
configured volume capacity and the retirement allowance the same. Count
acknowledged writes up to the first refused write.

| Failure unit | Provider ceiling | Every write | Every 2 writes | Every 4 writes | Every 8 writes |
| --- | ---: | ---: | ---: | ---: | ---: |
| 4 KiB | 1,152 KiB | 24 | 24 | 2 | 2 |
| 4 KiB | 1,216 KiB | 24 | 24 | 24 | 4 |
| 64 KiB | 2,816 KiB | 24 | 1 | 1 | 1 |
| 64 KiB | 2,944 KiB | 24 | 24 | 2 | 2 |

For each refusal, verify that the live and independently recovered views
match the last acknowledgement. Compare the refused append's predicted EOF
with the observed provider ceiling. Each of the eight estimates exceeded
the observed ceiling without issuing backing reads or writes. Reopen under
the same ceiling, then restore room and verify the previously refused
sector.
[Provider ceiling controls](evidence/cloud-dense-retirement-provider-pressure-2026-12-04.json)

### Retry after early retirement under the original ceiling

Run `flitzfs_native_volume_file_tests --profile-dense-retirement-pressure-retry`
with the same seed, ceilings, cadences and write trace. On a typed provider
refusal, verify the last acknowledged checkpoint and move the next
retirement opportunity forward. The allowance is two units per write
acknowledged since the previous opportunity. When the backing releases
space, retry the same sector once, flush it and verify an independent
durable view with the original ceiling still enforced.

All 16 fixtures completed their 24 writes, including 94 attempts that
required early retirement. At the 1,152 KiB ceiling and 4 KiB failure unit,
the eight-write cadence used six publication fences and 903,872 bytes of
maintenance reads after one early offer. At the 2,816 KiB ceiling and
64 KiB failure unit, each cadence above one needed 23 early offers and
46 publication fences. At 2,944 KiB, the four- and eight-write cadences
each needed 11 early offers and 22 fences. Use first-attempt refusal count,
maintenance reads and both fence costs alongside completed writes when
comparing policies. The final extra write by a fresh owner is a separate
recovery control after restoring provider room.
[Early retirement replay and per-arm results](evidence/cloud-dense-retirement-provider-pressure-retry-2026-12-04.json)

Run `--dense-session` for the second-refusal control. Hold a snapshot of the
previous checkpoint and cap backing growth at the current EOF. Attempt a
256 KiB overwrite and verify the provider refusal. An interior retirement
offer while the earlier snapshot is held should perform no backing I/O.
Release the snapshot and retire one allocation unit, then retry the same
overwrite with the remaining shortfall and unchanged ceiling. Verify the
acknowledged checkpoint and an independent writable reopen after both
refusals. After freeing 64 KiB, the shortfall was 448 KiB at a 4 KiB
failure unit and 576 KiB at a 64 KiB failure unit.
[Second-refusal results](evidence/cloud-dense-retirement-retry-deferral-2026-12-04.json)

### Exercise a fixed ceiling through mounted Win32 retries

Run `--run-dense-retirement-pressure-ci` in the disposable writable job.
The external client seeds each mount and flushes a second-sector primer
while the owner holds the earlier reader. Cap the fixture provider at the
observed EOF, leaving the ordinary provider admission checks active.
Refuse the same 4 KiB write in all arms and price its 128 KiB shortfall.

Keep the reader pinned in one arm. Offer one quiet retirement unit in the
second arm and two in the third. The portable calibration preserved the
original bytes in both refused retries and accepted the last arm under the
same ceiling. The mounted guest reported Win32 error 1450 and zero bytes
for the pinned and one-unit retries. The two-unit retry acknowledged and
flushed all 4 KiB within the same 3,014,656-byte ceiling. The hosted verifier
confirmed all three actor receipt pairs and fresh writable reopens. The
fixture restores room for close-time metadata after measuring the retry.
[Mounted receipt and calibration](evidence/cloud-mounted-retirement-pressure-2026-12-04.json) ·
[Hosted mounted job](https://github.com/strmt7/FlitzFS/actions/runs/47405524649/job/145307995356)

The fourth arm uses four retirement units. It keeps the original ceiling
through the client's CloseHandle and checks
that only the expected Cleanup commit advanced the selected namespace.
Separate receipts reconcile both published timestamps after independent
read-only and writable reopening. The first three retain their
write-only pressure controls.
[Same-ceiling Cleanup evidence](evidence/cloud-mounted-retirement-pressure-2026-12-04.json)

### Reap three detached inodes at a fixed mounted EOF

Run `--run-dense-reaper-pressure-ci` in the disposable writable job.
An external Win32 client writes and flushes three sparse files with 129,
65 and 65 extents. The owner pins that selection before the client
deletes them. Once all three closes have queued seven reaper commits,
cap ordinary file growth at the observed EOF. Require a retryable
provider refusal and read the surviving file from a fresh client handle.

Price the next append and the entire queue. Require the retained reader
to block the interior offer before backing I/O and verify the old files'
last extents. Release the reader and check that the next refusal gives
the same quote. Retire the quoted units in two fences, then complete
all seven commits while keeping the original EOF. The client independently
verifies the final image and reopens it writable. Reconcile both process
receipts with `tools/ci/verify_windows_write_probe.py --profile dense-reaper-pressure`.

The matching CPU model used a 38,273,024-byte ceiling and retired
917,504 bytes to fund the seven commits. The disposable mounted job
reclaimed the same amount in two fences at a 38,797,312-byte ceiling.
The first explicit retirement offer deferred while the older reader
was held. Both provider refusals left the reaper retryable. The
independent CPU and fresh writable reopens agreed on sequence 297,
checkpoint 595 and the same EOF.
[Mounted and modeled receipts](evidence/cloud-mounted-reaper-probe-2026-12-04.json) ·
[Exact hosted job](https://github.com/strmt7/FlitzFS/actions/runs/47433906898/job/145403398263)

The foreground-arrival arm releases the client read from inside the
ordinary provider sample. Require the WinFsp callback to queue while
that sample holds the serialized owner. The interrupted estimate should
return three queued inodes, zero inspected inodes and a lower bound of
three batches. Once the client has verified the same payload, obtain a
complete estimate and recover all seven commits through the original EOF.
Reconcile both process clocks and the exact owner and client identities.
The read interval must include the queued observation and the end of the
provider sample. These timestamps establish overlap on the disposable
guest and support a later latency comparison with matched arrival schedules.
[Foreground-arrival probe](evidence/cloud-mounted-reaper-arrival-2026-12-04.json) ·
[Exact-source repetition after combining the provider and map observations](evidence/cloud-refused-append-observation-2026-12-04.json)

For repeated arrivals, keep two foreground read handles open before pricing
and issue distinct aligned uncached reads on them. Record each read's byte
range, exact comparison and timing. The same-ceiling probe releases the
first two requests during the respective provider samples and requires the
same full quote after each has drained. Its verifier requires both 4 KiB
requests at offsets 0 and 4,096 and reconciles the clock intervals in order.
Both archived intervals passed. The quote inspected zero queued inodes at
each yield and recovered all seven batches on retry. The fresh writable
reopen retained the original 38,797,312-byte EOF.
[Repeated provider-sample probe](evidence/cloud-mounted-reaper-repeated-arrival-2026-12-05.json)

For an arrival during the backlog walk, use a seed that requires an actual
marker backing read. Compare an otherwise identical capped seed without the
timed release. A raw CPU replay found an ordered 32-file control. At the
64 KiB failure unit, writing the small files before or after the three sparse
files reached the same 44,957,696-byte EOF. The first placement required two
marker reads totaling 8 KiB, while the second reused its cached marker.
A fresh writable reopen preserved both outcomes. Use each configured
seed's observed marker phase to release the reader.
Reconcile each accepted prefix against the complete retry
at the same checkpoint. Record whether an arrival preceded root verification
or followed inspected inodes. Count writes and fences separately for the
quotes and for retirement. Keep the held-snapshot bytes, independent
recovery and fresh writable reopen in all arms.

### Measure backlog queries with packed inode pages

Create 16, 64 and 128 files with 65 short sparse extents apiece. Write the
first byte of each 64 KiB extent, retain one inline file after every four
source files, and hold a reader before queuing all source files for removal.
Use standalone and packed inode layouts at both failure units. Each remaining
retiring file needs two batches. Verify exact counts and unaffected old data
with a fixed acknowledged sequence and zero backing writes.

Compare a complete quote and a cooperative quote, then yield before opening
metadata, before the first inode and after one and five inodes. At 128
queued files with packed inodes the complete cooperative quote read 3.22 MB
before page reuse and 1.21 MB afterward at both failure units. Backing read
calls at 64 KiB fell from 1,299 to 715. The standalone control read
525,366 bytes in both arms. [Backlog counts and read measurements](evidence/cloud-reaper-inode-page-reuse-2026-12-05.json)

To isolate an arrival during the marker read, record backing calls at the
poll after root verification. On the next quote signal pending foreground
work after the first read beyond that count. The 16-inode controls already
cached their first marker. In the 64- and 128-inode shapes, the first marker
needed a backing read and the quote yielded before checking its inode.
Check the complete retry, the retained payload and durable digests.
[Matched arrivals and cached-marker controls](evidence/cloud-reaper-marker-arrival-2026-12-05.json)

### Measure Cleanup allocation at a full provider ceiling

Run `--dense-session` to cap the provider at the acknowledged EOF after
12 through 15 fixed-size writes. Request archive and timestamp updates
during Cleanup. At 4 KiB, two of four requests needed one additional
64 KiB allocation unit. At 64 KiB, all four needed two units. Each
refusal left the checked checkpoint intact. After retiring the priced
units through two fences, every retry kept the original ceiling and
recovered the requested metadata and file contents independently.
[Cleanup capacity controls](evidence/cloud-dense-cleanup-pressure-2026-12-04.json)

The two-context control caps the 64 KiB provider after a flushed primer
from a second writable handle. Compare both handles on one inode with
handles in separate directories, and repeat the latter with 48 additional
names. A single early retirement of two, four or six units lets the same
4 KiB data retry succeed in every arm and permits zero, one or two Cleanup
updates respectively. The first unfunded update leaves the acknowledged
data and prior timestamp intact. Independent recovery verifies each inode
and the original ceiling.
[Combined write and close capacity controls](evidence/cloud-dense-write-cleanup-reserve-2026-12-04.json)

### Compare early and reactive funding for a full handle lifetime

Hold the provider ceiling constant after 12 flushed writes to a reserved
file. Cross 4 KiB and 64 KiB failure units with two Cleanup actions, timestamp
plus trim and delete-on-close. Run each operation stream with and without
an earlier reader. Compare retirement after each refusal with one retirement
before the same data write. Record each admitted operation, retirement fence,
pending detached inode and unchanged reader. Independently reopen at the
original ceiling, including the control that published unlink before Close
ran out of room. The writable restart of that control required two more
units. The zero- and one-unit controls retained the payload, sequence and
detached state at the original ceiling.
[Full handle lifetime capacity](evidence/cloud-dense-lifecycle-reserve-2026-12-04.json)

### Compare pressure signals for proactive retirement

Replay the pressure-retry time series. Train the maximum allocated slots
per write separately at each failure unit using the one-write cadence at
the roomier ceiling. Score the other seven arms at each failure unit.
Exclude the first write in each arm because it has no prior sample.

Compare two decisions. The first flags a write when the previous EOF
equals the provider ceiling. The second flags a write when the available
allocation slots under the ceiling are fewer than the trained write
maximum. Count mapped slots after scheduled maintenance and use actual
first-attempt refusals as the reference. Both decisions detected all
94 refusals among the 322 held-out writes. The EOF rule flagged 198
writes that fit. The allocation rule flagged six, all at the 4 KiB
failure unit. Recheck on varied operations and additional directory
groups before using the trained maximum for scheduling.
[Pressure signal comparison](evidence/cloud-dense-retirement-headroom-signal-2026-12-04.json)

The allocator's separate directory boundary control fills the first
group, removes the outer group's mappings and truncates its suffix.
Price the next append with room for the second directory pair, then with
one byte less than the first complete payload slot, and finally with the
complete slot. The first two quotes require one 64 KiB retirement. The
third requires zero and the following append reaches that exact EOF.

### Compare reclamation decision work

Use the expanded Go fixture at both failure units. Compare the ordinary,
file seal and private memory seal arms with eight edits on the first
reopen and three subsequent idle reopens. Retire the earlier files and
verify both the selected namespace and the held snapshot.

```sh
for unit in 4096 65536; do
  for arm in independent independent-seal-once independent-memory-seal-at-1; do
    flitzfs_dense_rewrite_profile "$fixture" current/go/parser/parser.go "$unit" \
      "$arm" prior/ 8,0,0,0 4 repeat
  done
done
```

In the Linux Release comparison, link the same counter wrappers around
the session's handoff readiness and indexed space queries and the hybrid
workspace capacity calculation in both builds. Compare the full profile
output byte for byte. It includes action counts, reads, writes, fences,
peak and settled sizes and independent CPU readback. The wrapper counts
cover calls across translation units. Across six matched replays,
indexed space queries fell from 365 to 304 and handoff readiness queries
fell by 61. The file seal used three workspace capacity calculations per
replay, down from four. All profile outputs matched byte for byte.
[Reclamation decision evidence](evidence/cloud-reclamation-step-decision-2026-12-04.json)

### Measure dense reclamation estimate cost

Build the Release test executable `flitzfs_native_volume_file_tests` and
run it with `--profile-dense-reclaim-estimate`. The probe constructs settled
RAM allocation maps with 256, 4,096 and 65,536 disjoint logical runs. It also
replays a held-out permutation of 16,384 runs. For each map, price a range
covering all but two runs, the middle half, and one run. Each of five timed
batches makes 2,048 estimates against the same map. Divide CPU ticks by the
clock rate and the number of queries. Keep map construction and independent
reopen outside the timed interval.

Alternate control and candidate binaries built from the same fixture. Match
the selected mapped bytes, occupied file end and provider I/O observations.
Use `--dense-allocation` for the independent slot-count comparison across
clipped runs, retired ranges, newly allocated gaps and durable reopen.
[Dense estimate timings and exact comparisons](evidence/cloud-dense-reclaim-map-cost-2026-12-03.json)

Run `--profile-dense-reclaim-estimate-bounded` on the same executable to
time a 64-run budget. Compare complete bounded results with the full results
and record the declined queries separately. The profile also checks exact
one- and two-run boundaries. Use `--dense-allocation` to check a shared
budget when an unaligned append overlaps an existing allocation run.
[Bounded timing and equivalence evidence](evidence/cloud-dense-reclaim-budget-2026-12-03.json)

Run `flitzfs_native_volume_file_tests --dense-session` to compare growth
forecasts on the frozen raw-write holdouts. The fixture takes the largest of
eight writes as the history-only forecast. It also projects the written extent
span from the old EOF and the request, adds the observed per-copy allowance,
then rounds to mirrored failure units. A third arm keeps the history charge
for a zero-filled request whose first extent starts beyond the old EOF.
Replay every holdout from the same training checkpoint. Compare protected
growth and predicted file ends with the unrestricted commit. Replay the same
operation under the history-only ceiling, then independently verify the
acknowledged data and sequence. Count byte underestimates and incorrect
admission decisions separately since an allocation unit can absorb an error.
[Extent-aware forecast trials](evidence/cloud-dense-reclaim-growth-forecast-2026-12-03.json)

Run `flitzfs_native_indexed_volume_tests --inline-small-files` to reconcile
the commit components with the checked records in an independent reopened
image. Compare inline storage, promotion, an index split, and a resumed
write beyond an existing tail. Count only records and index pages placed
after the prior append floor. Verify that their copies plus padding equal
the append span and compare total image writes with the two root writes
included. Match raw and codec-enabled controls for each bank layout.
[Append component reconciliation](evidence/cloud-indexed-append-components-2026-12-03.json)

The same command emits `indexed_append_transfer` for a shallow allowance
applied to a higher index. Fit from eight single-file writes before the
tree grows. Compare the extent forecast with a component forecast that
prices one index path from the current height. Check the batch that first
raises the populated root, a single overwrite after the split, a plain
extent write and writes that replace the first and last members of a
shared-base group. Replay the same pre-commit bytes under each forecast,
verify a refused append leaves the backing intact, and repeat at the
exact measured ceiling if the extent forecast misses. Report both the
component shortfall and the provider decision at each failure unit.
[Forecast transfer replay](evidence/cloud-indexed-append-forecast-transfer-2026-12-03.json)

Read the companion `indexed_append_paths` rows to attribute each held-out
append. Compare reachable page offsets in the old and new checkpoints.
Count old leaves and old pages that disappeared, and new pages beyond the
append floor. Count encoded bytes for new records in the native name-index
domain and compare retired member and base counts with both snapshots.
[Index path and dependency accounting](evidence/cloud-indexed-append-paths-2026-12-03.json)

Run `flitzfs_paged_store_tests` to compare each `paged_append_projection`
with the raw commit from the same checkpoint. Check the exact old-page
visit limit, a leaf split, reserved append space after an existing tail
and a compressible batch whose raw estimate exceeds the image limit.
Run the same executable with `--compact-roots` for root geometries and
`flitzfs_native_name_index_tests` for a prepared group reference removal.
Compare projected page counts, physical end and provider calls before
using the bound on a second workload.
[Staged append projection evidence](evidence/cloud-paged-append-projection-2026-12-03.json)

Use `paged_append_demand` to distinguish a refusal during record placement
from an image limit reached after the full plan. Compare the latter with
the successful commit from the same image and generation. The compressed
control compares a raw projection with the exact provider refusal and
retry. The `dense_append_demand` rows verify the same evidence through
the ordinary indexed file-session write.
[Refused append and retry evidence](evidence/cloud-refused-append-demand-2026-12-04.json)

Use `dense_refused_append` to pair a real modeled refusal with the in-place
estimate and a retry capped at its predicted backing end. Across each
failure unit, compare the admitted end, check the stale receipt after
reopen or publication and verify no provider calls during estimation.
The capacity-pressure rows include an inactive image pinned by a reader.
The automatic codec control uses the exact plan returned in each build.
[In-place estimate cases](evidence/cloud-dense-refused-append-2026-12-04.json)

Read `dense_provider_space` from the same volume-file replay to compare
the original EOF, the restored provider ceiling and the actual EOF after
retry. At both failure units, the fixture samples zero growth, removes
the available reserve, checks a mismatched EOF and restores just enough
capacity for retry. On a qualified Windows file, record the sample and
estimate under the same serialized owner, then record admission and
acknowledgement separately. Repeat across provider-space changes with
the admitted failure-unit and filesystem geometry recorded.
[Ordinary-file headroom controls](evidence/cloud-dense-provider-space-2026-12-04.json)

Use the SDK `--volume-file` fixture to compare an opted-in provider sample
with a supplied ceiling at a fresh idle opportunity. The fixture checks
foreground deferral, stale observations and staged continuations, then
compares callback acknowledgement with independent CPU reopen. The packed
operation trace reports `provider_sampled`, `provider_eof` and
`provider_file_end` in `mounted_reclaim_checkpoint` after a normal helper
retirement and exclusive reopen. That row describes the detached
checkpoint. Capture attached provider admission and acknowledgement
separately when comparing a refusal and retry.
[WinFsp callback and mounted checkpoint coverage](evidence/cloud-winfsp-provider-space-2026-12-04.json)

In the qualified Windows Sandbox, run the exact-source writable probe
with `--run-dense-admission-sandbox`. It uses the existing disposable
fixture and supervision contract. The separate Win32 client sends one
8 KiB unbuffered write with write-through enabled, flushes the file, and
checks the bytes through a fresh mounted handle. The source binds the
ordinary provider's EOF, available growth after reserve and admitted end
to the callback with the same offset, length and payload. After the
exact source retires, the supervisor checks the physical EOF and reopens
the selected image on CPU before emitting `mounted_dense_admission`.
The row identifies the commit, both processes, the admission and final
EOFs, the admission peak and the acknowledged byte count.
[Mounted admission probe and RAM calibration](evidence/cloud-mounted-dense-admission-2026-12-04.json)

### Replay repeated quiet periods

Append an edit count and a reopen cycle count to the dense rewrite
command. Each cycle closes the writer, opens the selected volume,
checks the same file ranges, applies the requested number of edits at
the same extent boundary and settles reclamation. A zero count issues
no foreground write. Each cycle verifies the retained view and uses a
fresh CPU reader to verify the complete selected contents. The deferred
cold arms can offer cold work after each cycle. `independent-seal-once`
offers it only after the initial retirement phase.

```bash
flitzfs_dense_rewrite_profile "$fixture" "$target" "$unit" grouped-deferred-cold "$retired" 1 4
flitzfs_dense_rewrite_profile "$fixture" "$target" "$unit" grouped "$retired" 8 4
flitzfs_dense_rewrite_profile "$mixed_fixture" "$target" "$unit" grouped "$retired" 1 3 learning
```

The `learning` trace admits bounded group discovery and scrub in each
cycle. It reports whether group work reached idle, any durable catalog
observations and whether the first scrub read after reopen advanced
beyond a saved cursor. Sum the four settled extents as equally weighted
observations. The provider counters include the retained-view checks
performed inside the replay. Independent reader traffic is reported
separately. These observations measure modeled bytes and operations.

On the small revision fixtures, four one-edit 4 KiB cycles kept the eager
cold base sealed and added 128 KiB to the complete file per cycle. The
size-gated advice offer ended one 128 KiB allocation pair below the
no-advice control in both corpora and wrote about 3.1–4.3 MB more across
the trace. With eight edits per cycle, the size-gated and no-advice arms
tied on final size and provider traffic in both corpora.

The mixed learning trace adds 24 unrelated 256 KiB files to each frozen
revision fixture. Name them `mixed-noise/00.bin` through
`mixed-noise/23.bin`. For each decimal index without zero padding,
generate 262,144 bytes with SHAKE-256 over the UTF-8 string
`FlitzFS quiet lifetime noise INDEX`. Append the records in index order
and update the FLSTREE1 record count. The evidence records all four input
digests.

With the advice journal, each mixed control wrote a scrub cursor and
resumed beyond it on the next two opens. Eager advice lowered total
modeled owner reads by about 27 MB in all four mixed corpus and provider
pairs. No durable catalog attached in those observed windows. The
funded variation explicitly acknowledges three additional writes of the
same 6 MiB of noise per cycle. With advice, a catalog then attached and
the scan reused features and restored checkpoints. Seven of the twelve
funded advice windows still had group work pending at the 4,000-offer
limit. Exact selected and retained data survived all closes.

For comparison policies, apply the three core-file changes from the
prior advice shadow, excluding its profile edit. Apply the policy patch
to the lifetime profile and set `FLITZFS_SHADOW_ADVICE_OFFER` to
`paid`, `value` or `none`. The value arm requires a positive whole-file
seal bound or enough acknowledged input to fund a group scan. The funding
patch adds the unchanged-byte writes when `FLITZFS_SHADOW_FUND_CATALOG=1`.
[Prior advice shadow](evidence/cloud-dense-seal-footprint-shadow.patch) ·
[Policy patch](evidence/cloud-quiet-lifetime-policy-shadow.patch) ·
[Funding patch](evidence/cloud-quiet-lifetime-funding-shadow.patch) ·
[Lifetime replay evidence](evidence/cloud-quiet-lifetime-2026-12-03.json)

### Compare a single seal with recurring offers

Use the expanded Go fixture and retire the earlier files. Compare the
mirror, a single seal and recurring seal offers at both failure units.
`lifetime_baseline` records settled size before the first reopen.
`lifetime_selected` records final size, sealed state and independent CPU
read traffic alongside the owner reads, writes and fences for that cycle.

```sh
for unit in 4096 65536; do
  for edits in 0 1 8; do
    for arm in independent independent-seal-once independent-deferred-cold; do
      flitzfs_dense_rewrite_profile "$fixture" current/go/parser/parser.go "$unit" "$arm" prior/ "$edits" 4
    done
  done
done
```

| Failure unit | Edits per reopen | Space saved after four reopens | Additional seal-path writes |
| --- | ---: | ---: | ---: |
| 4 KiB | 0 | 448 KiB | 4,592,215 bytes |
| 4 KiB | 1 | 448 KiB | 4,608,727 bytes |
| 4 KiB | 8 | 0 KiB | 4,789,335 bytes |
| 64 KiB | 0 | 64 KiB | 4,650,231 bytes |
| 64 KiB | 1 | 64 KiB | 4,650,359 bytes |
| 64 KiB | 8 | 0 KiB | 4,650,233 bytes |

The recurring offers produced zero additional publications and matched
the one-time seal's provider bytes and fences. With eight edits per
cycle, the seal gave way to a mirror in the third 4 KiB cycle and the
second 64 KiB cycle. In the eight-cycle no-edit extension, each 64 KiB
sealed cycle read 4,212,192 fewer owner bytes. Giving a read and write
byte equal weight, cumulative owner traffic crossed below the mirror
in the fifth 64 KiB cycle. The 4 KiB seal still used 867,164 more owner
bytes after the eighth cycle. Independent CPU verification traffic is
reported separately. Installed latency and write endurance require
device-specific measurements.
[Go seal lifetime and traffic evidence](evidence/cloud-go-seal-lifetime-2026-12-04.json)

### Measure catalog lookups in a quiet window

Use the funded mixed replays from the lifetime benchmark. The lookup
probe counts maintenance opportunities, ordinary catalog lookups,
cached misses, nominations and provider reads during catalog lookup.
The no-advice arms provide a control for a scan without a catalog.
At 4,000 offers, compare how much group work each build completes.
Run both builds again with 16,000 offers per quiet cycle so that
provider work can be compared after both finish the same scan.

A cached miss requires checked index pages from the selected snapshot.
An unresolved range or any possible posting uses the ordinary lookup.
Each opportunity handles up to four probes, with at most one that can
read the backing. Group candidates still follow the live-extent and
payload checks before publication.

All 12 funded windows completed within 4,000 offers with cached miss
proofs. Seven had work pending in the control. Across the ten windows
that used a catalog, the extended replays completed the same logical
lookups with 59–67% fewer maintenance opportunities. Provider reads,
writes, flushes, group results and selected footprints matched at
completion.

The opportunity count measures scheduler work in the CPU model. Apply
the probe patch after the lifetime policy and funding patches. The
16,000-offer control changes only the bound for measured quiet cycles.
Compile the base controller body with the same progress declaration
when swapping controller objects for the matched replay.
[Matched evidence](evidence/cloud-catalog-quiet-lookups-2026-12-03.json) ·
[Probe patch](evidence/cloud-catalog-quiet-lookups-shadow.patch)

### Short-file rewrite after selection

Use the `short-records-ordered.flstree` inputs from the builder above.
Pair PostgreSQL with `postgres/v18.7/heapam-window.c` and SQLite with
`sqlite/v3.54.1/src/json-window.c`. Run each pair with pinned Zstandard.

```bash
cmake --build "$codec_build" --parallel 1 --target flitzfs_native_group_maintenance_tests
for unit in 4096 65536; do
  for layout in extents memory; do
    "$codec_build/flitzfs_native_group_maintenance_tests" --profile-indexed-named-pack-rewrite \
      "$fixture" "$unit" "$layout" "$edited_path"
  done
done
```

The profile replays independent encoding, automatic grouping and the
verified best single pack on external RAM images. Each accepted arm holds
the initial view through 32 acknowledged overwrites of 509 bytes at
offset 2,041 and an ordinary compact replacement. It checks every old byte
while the predecessor is pinned and verifies retirement when its last
owner drains. An independent CPU reader opens copied durable bytes and
verifies the entire selected view with zero writes or fences.

At 4 KiB the two grouped arms saved 16 KiB initially and 8 KiB after
retirement. With the selector included, the final extent layout used
327,680 bytes for the independent arm and 319,488 for either grouped arm.
The compact memory layout used 81,920 and 73,728 bytes. Every arm wrote
1,048,576 backing bytes during the acknowledged writes. Grouping and the
best single pack had the same final footprint and different range costs.

| Source family | Independent reads | Automatic reads | Best single-pack reads |
| --- | ---: | ---: | ---: |
| PostgreSQL | 80,004 | 80,817 | 91,868 |
| SQLite | 79,634 | 80,391 | 91,559 |

Each column reports backing bytes read for the same final file midpoints.
Both modeled layouts agreed on these counts. At 64 KiB the oracle selected
no pack, automatic grouping made zero grouping writes, and both replayed
arms matched on the 524,288-byte settled footprint and all backing counters.
[Replay phase data and exact fixtures](evidence/cloud-short-packing-rewrite-2026-12-02.json)

### Short-file edits across related members

Reuse the same command with the older release file and with
`controls/short-noise.bin`. The matrix records the edited path in each
family, layout and failure unit. It repeated all eight
newer-release controls with identical reported counters.

At 4 KiB, automatic grouping and the best single pack each settled
8 KiB below independently encoded files after editing either related
release. An edit to the unrelated control preserved the initial 16 KiB
gain. The two grouped arms retained three and four members, respectively.
Automatic grouping read 10,770–15,292 fewer bytes than the best
single pack at the final fixed offsets and 757–1,277 more than
independent encoding. All 64 KiB arms agreed at 524,288 bytes and
automatic grouping wrote zero bytes. The independent reader checked
all 60 admitted replay arms.
[Complete matrix and input digests](evidence/cloud-short-rewrite-role-matrix-2026-12-02.json)

### Short-file selection across repeated edits

Use the same fixture, geometry, layout and path with
`--profile-indexed-named-pack-evolution`. The test writes 33 bytes once,
509 bytes eight times and 137 bytes 32 times at fixed offsets. It releases
the first snapshot before replacement, holds the next two through
selection, and resumes the writable session after the second replacement.
It verifies every retained and selected file and uses the same fixed
offsets for the independent snapshot and live handle comparisons.

Both 4 KiB grouped arms kept their 8 KiB settled gain after either related
file edit and their 16 KiB gain after the unrelated edit through all three
replacements. The first related edit dropped one group member. The older
related sample was the automatic arm's verified base witness before its
first rewrite. All 64 KiB arms stayed at the same occupied sizes.

| Access at 4 KiB | Automatic compared with independent encoding | Automatic compared with the best single pack |
| --- | ---: | ---: |
| Independent snapshot | 757–1,277 more bytes | 10,770–15,292 fewer bytes |
| First handle pass | 3,632–7,543 fewer bytes | 483–806 more bytes |
| Warmed handle pass | 12,280–16,200 fewer bytes | 29–366 more bytes |

Across 180 publications, all 360 handle passes and 60 owner resumes
matched the expected bytes and selection. Use the actual installed
client's access mix when pricing these representations.
[Schedule, data and exact checked source](evidence/cloud-short-rewrite-evolution-2026-12-02.json)

### Revision and wider workload coverage

The 26 November named fragment comparison pins the Khronos sample
asset tree at `e124e8d8d7330a5372bc2b4d00d39a4a9d7997ea`. Each
complete asset family goes into one partition. The manifest freezes
the split, eligible sizes, original paths, attribution and hashes before
comparison. Run `--profile-named-seal-existing-bands` and
`--profile-named-seal` on the same named fixture. Record both settled
sizes, retained dependencies, sampled reads, total maintenance writes,
and exact independent CPU reconstruction.
[Khronos pinned sample tree](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/e124e8d8d7330a5372bc2b4d00d39a4a9d7997ea/Models) ·
[Measured cohorts and manifest](evidence/windows-shifted-fragment-discovery-2026-11-26.json)

- Keep paired **CPython 3.15.0 and 3.15.2** files intact to test regrouping
  across versions, and use the larger single-release tree for namespace scale
  and build workflows. The receipt pins the two releases, deterministic
  selection, file order and hashes. Compare repeated CPU and AMD trials
  before trusting automatic GPU admission for the observed class.
  [CPython 3.15.0](https://www.python.org/downloads/release/python-3150/) ·
  [CPython 3.15.2](https://www.python.org/downloads/release/python-3152/)
- Keep **Silesia** as a historical continuity control. lzbench 2.4 publishes
  results using the same tar corpus. A recent tool release does not change the
  age or coverage of its example inputs.
  [lzbench published comparisons](https://github.com/inikep/lzbench/tree/v2.4)
- Consider **Squishy-2026** for a wider codec study. Its checked edition lists
  26 scored entries and 11.17 GB of scored bytes, with per-file hashes.
  The pinned citation file has a placeholder for the archival DOI. Pin the
  exact inventory and confirm attribution per source before using individual
  entries. Reserve any full-edition score for the complete roster.
  [Pinned Squishy-2026 inventory](https://github.com/JackDanger/squishy-corpus/blob/64313dfa884da4654d423462f538770dcbf04247/build/meta/edition.json) ·
  [Pinned citation file](https://github.com/JackDanger/squishy-corpus/blob/64313dfa884da4654d423462f538770dcbf04247/CITATION.cff)
- Add recognized workload traces after native DiskSpd comparisons. UL's
  **3DMark Storage Benchmark** replays Windows game and recording traces.
  **MLPerf Storage v3.0** supplies AI training, checkpoint, vector database
  and KV-cache lanes. Its reference harness generates synthetic training
  files. Use that lane for storage behavior and separately test compressibility
  with verified public checkpoint bytes.
  [UL storage traces](https://support.benchmarks.ul.com/support/solutions/articles/44002277782-storage-benchmark-tests) ·
  [MLPerf Storage v3.0](https://mlcommons.org/benchmarks/storage/) ·
  [MLCommons reference harness](https://github.com/mlcommons/storage)
- SPECworkstation 4.0's **WPCstorage** replays captured application I/O.
  Evaluate it after the primary Windows file-target comparison, with the
  official workload and supported test settings. Use its measurements for
  access performance and continue to price real protected bytes with the
  sealed corpus. Record availability and eligibility for the target type.
  [SPEC workstation benchmark](https://gwpg.spec.org/benchmarks/benchmark/specworkstation-4_0/) ·
  [Official workload description](https://github.com/SPEC-GWPG-Dev/SPECgwpg-Docs/blob/main/SPECworkstation4/SPECworkstation4-Workload-Documentation.md#223-wpcstorage)

### First Windows observations

On the complete AIT input of 38,289,319 bytes, the standalone lzbench controls
ranged from 23,663,675 bytes (LZMA 6) to 31,204,855 bytes (LZ4). Zstandard 19
used 24,294,750 bytes. The compacted FlitzFS image and selector used 51,617,792
bytes. The collective scan
published zero groups and wrote zero bytes. Independent CPU opens recovered
all files exactly, including the separate training and held-out runs.

On 24 complete CPython files (12 changed paths, each at both revisions), both
CPU and the AMD copy-advice walk reduced the compacted image from 1,302,528 to
770,048 bytes and recovered every byte. The AMD trials launched HIP and used
validated advice. Both routes reached the same image size in three pairs.
Median process time, including startup and readback, was 0.25 seconds on CPU
and 3.25 seconds with the explicit AMD route.

DiskSpd 2.3 ran system inventory on this Windows host. Mounted FlitzFS and NTFS
I/O measurements remain a separate test with equivalent cache, allocation and
backing settings.
[Measured runs and source receipts](evidence/aitdcc2026-compression-baseline-2026-11-22.json)

### Measuring the two checkpoint layers

On the same Windows fixture, run the four-release CPython test with
`--profile-public-compact-selector` and then
`--profile-public-compact-checkpoints`. Both arms use the same compact
external selector, verified file bytes and mirrored objects. The
second arm uses compact image roots. Record occupied selector and image
bytes, required object copies, record and index overhead, and independently
checked live locked pages. The settled best arm measured 573,440 and
450,560 bytes. Use the result to attribute fixed placement cost in memory.
DiskSpd and native compressed NTFS comparisons require their own mounted
and matched evidence. [Matched public-input fixture and controls](evidence/windows-compact-paged-roots-2026-11-25.json)

For the 192-file short-content cohort, use `--profile-public-reencode`,
`--profile-public-inline`, `--profile-public-compact-checkpoints` and
`--profile-public-compact-inline` with the same frozen input. The four
arms price removing separate data records and shortening both
checkpoint layers independently. The combined current memory layout
settled at 176 KiB compared with 512 KiB for the legacy configuration.
The count is image plus selector. Keep advisory space, staging capacity
and provider allocation in separate columns when moving to a mounted
workload. [Four-arm footprint and CPU checks](evidence/windows-small-file-layout-frontier-2026-11-25.json)

### Sealed image pilot

The [sealed format report](SEALED_INDEXED_IMAGE.md#verification-on-windows)
records complete-image and small-read costs for the AIT 2026 split on Windows.
The cold-packing pilot isolates backing-byte changes in the native engine.
Use mounted DiskSpd and ordinary file operations for comparative latency and
throughput.

Use `--profile-named-seal` and `--profile-named-packed-seal` on the same
frozen named tree to compare compact roots with separate descriptors and
compact roots with packed descriptors. Hold the live object set,
protection unit, selector, tail and range sample constant. Record
complete occupied bytes, the temporary workspace and its writes,
backing writes, and sampled backing reads. Recover and verify CPU
content independently before comparing sizes. Use
`--profile-indexed-named-merge-seal` to price a prospective whole-group
merge through base retirement, ordinary settlement and the same compact
seal. The two merge arms tied on final size on the Khronos holdout.
[Matched profiles and input digests](evidence/windows-packed-stripe-descriptors-2026-11-26.json)

### Idle cold compression and unit size

Run the same staged fixtures through the WinFsp SDK controller test with
`--screened-cold-packed <fixture>` to exercise automatic cold recompression.

The Windows callback fixture uses the ordinary idle controller with a paired
memory provider. Its compact-only reference for A–P
used 51,486,720 bytes in the image. About 51.09 MB were stored mirrored
payload records, including encoded metadata objects. About 0.40 MB covered
the rest of the image. The selector, advisory area and catalog occupy their
own ranges.

When cold work could keep its write allowance, the training split's selected
image used 15,441,920 bytes, against 15,998,976 bytes for compaction alone.
The held-out and complete corpora received a read-only cold screen and kept
their previous image. All cases passed independent CPU readback. The receipt
records catalog writes, simultaneous old and new allocation, and zeroing done
by the memory retirement model.
[Cold rewrite and allocation evidence](evidence/aitdcc2026-cold-rewrite-2026-11-22.json)

Standalone lzbench 2.4 with Zstandard 19 used these amounts on the same input
files. Each column uses independent blocks of the stated maximum size.

| Input | 64 KiB | 256 KiB | 1 MiB |
| --- | ---: | ---: | ---: |
| A–H training | 7,604,575 | 7,492,766 | 7,395,790 |
| I–P held out | 17,357,411 | 17,194,158 | 17,060,974 |

The 256 KiB and 1 MiB blocks cut held-out codec bytes by 0.94% and 1.71%.
Before adopting either size, compare whole selected images and small-range
read costs with equivalent protection. Current research on compressed file
layouts also treats grouping and read amplification as coupled decisions.
[FAST 2026 RubikFS](https://www.usenix.org/conference/fast26/presentation/huang) ·
[EROFS compression design](https://erofs.docs.kernel.org/en/latest/design.html)

### Memory-backed native write diagnostics

On the real Windows host, compare like data through the indexed native
write path with locked backing and an independent CPU reopen. The CPU size
sweep varies aligned request size using generated input. It records ordinary
file-policy service time and complete occupied bytes. The paired 1 MiB
write trial holds input, policy and protection constant across CPU and AMD.
The separate Radeon timeline reports setup, transfer, wait and retirement
on the same generated 1 MiB at two admitted quantum widths. The CPU sweep
verified three trials each at seven sizes from 64 KiB through 3.94 MiB.
Representative median native service times were 0.389 ms, 2.75 ms and
9.81 ms at 64 KiB, 1 MiB and 3.94 MiB respectively.

The three paired writes settled at 2 MiB each. CPU took 2.21–2.48 ms and AMD
took 1.67–3.40 seconds for the tested fast-ingestion mode. Five accepted
timeline traces measured 1.16–2.46 seconds of setup and 14–26 ms of total
host kernel wait. One readback phase took 432 ms. The sixth worker stopped
at the elapsed-event timing stage and retired. An independent CPU write and
readback passed afterward. Use measured setup, transfer and completion costs
when deciding whether to qualify a route.

These runs attribute costs inside the engine and worker envelope. Mounted
client throughput, cold filesystem caching, physical storage and held-out
data get their own qualification. [Source-bound profiles](evidence/windows-ordinary-amd-write-demand-2026-11-23.json)

### Cold and prepared CPU and Radeon trials

Use the same private memory-backed layout to characterize CPU and Radeon on the
real host before testing the mounted path. Hold bytes, transaction boundaries,
protection and operation order constant. Sweep request size and batch width
under fresh host and adapter budgets. Increase concurrency only after the
single-exchange cost is understood. Keep foreground codec performance and
later collective reduction as distinct measurements. Sweep small random reads
and sequential reads on the verified output, including CPU decoding of each
encoding. When the mounted RAM disk is ready, repeat the matched operations
through ordinary Windows handles to measure the complete filesystem path.

Record fresh-process startup and discovery, initialized worker setup, host and
device transfers, device execution, CPU verification, filesystem publication
and retirement. A prepared run may reuse resources only within one finite,
supervised scope. Measure the complete request and report setup amortized
over the actual number of completed requests. Record the file cache state
independently of worker readiness. Include occupied size, read amplification
and background interference alongside throughput and latency.

The controller can verify the CPU arm from a group of completed ordinary
writes. Metadata-only Cleanup and closed handles can precede capture, and
superseded older writes are discarded. The detached comparison uses the same
mirrored writer for CPU, immediate
Radeon and prepared Radeon arms. It records worker readiness, total exchange
and native write cost, actual occupied size and exact CPU readback. A Windows host trial replayed a 128 KiB group from two public source files.
CPU took 0.748 ms and occupied 304 KiB in the protected image. Immediate Radeon
took 2.727 s. Prepared Radeon took 1.789 s, including 1.721 s to readiness.
Both Radeon images occupied 328 KiB and stored two independently verified
device-produced extents. CPU is preferred for this tested shape.

A separate synthetic control passed two 512 KiB writes through the same
protected paths on the host RX 9070 XT. Each image occupied 680 KiB. CPU
took 2.92 ms. Immediate Radeon took 3.681 s and prepared Radeon took 2.271 s,
of which 1.740 s was the readiness interval. The remaining measured 530 ms
includes parent verification and private native writes. Both device arms
stored and independently recovered all 16 device-produced extents. These
are finite one-exchange observations. Compare repeated eligible groups
through the mounted path for sustained throughput.
[Grouped CPU capture and 1 MiB trial](evidence/windows-ordinary-amd-capture-groups-2026-11-23.json)

Measure context reuse across real admitted bursts. In each arm record readiness,
host-to-device transfer, kernel/queue wait, device-to-host transfer, parent
validation, transaction publication and retirement. Reusing a ready stream
changes setup frequency. Larger adaptive quanta and buffer reuse address the
cost within each exchange. Keep separate cold measurements and apply the same
admission and scoring to complete results for both paths.

[Grouped Radeon evidence](evidence/windows-amd-grouped-write-replay-2026-11-23.json) ·
[Trial evidence](evidence/windows-amd-detached-write-trials-2026-11-23.json) ·
[Finite Radeon traces](evidence/windows-ordinary-amd-write-demand-2026-11-23.json)

## Populated Windows operation trace

The disposable guest modes `--gui-mounted-packed-operation-trace-sandbox`
and `--gui-mounted-sparse-operation-trace-sandbox` use the same Win32 client
and fixed corpus. Both run three helper lifecycles with 1,024 short and
multi-extent files. They replace an existing rename target, probe sharing,
enumerate and read the files, and interleave cached and mapped flushes with
delete/regrow and a held reader. One lifecycle terminates the owned helper
after the flushes, then independently reopens the volume on CPU. The last
lifecycle verifies the recovered state and continues writing.
[Client fixture](../tests/windows_volume_app_tests.cpp)

The client exclusively creates `client-trace.jsonl` in the private guest
fixture outside the mounted namespace. Schema 1 records consecutive IDs,
cycle, operation, fixture-relative path, client status, byte range and
available byte digests. The independent CPU verification closes each cycle.
The overlapping handle flush outcomes have a stable record order after
both calls return. The fixture checks their actual overlap separately.
Use `tools/dev/verify_mounted_client_trace.py` on the exported transcripts to
validate their operation order, file lengths and matched content witnesses.
Each CPU checkpoint closes a cycle with its own operation witnesses. Each
cycle has one enumeration, range read, retained-handle read, and cached and
mapped flush pair. The first cycle also has the population's mapped flush and
sharing and replacement checks. Each later cycle has its own deletion and
missing-name check.
The verifier pairs each file-handle flush with the preceding view flush on
the same file. It checks that the cached handle flush follows a patch to
the seeded cached file, that the missing-name check follows deletion of the
churn payload, and that the retained handle reads the complete witness file.
The selected range must fall inside the flushed payload view. The verifier
compares byte digests when the read and last witnessed write cover the same
range. The Win32 fixture checks the actual bytes of smaller reads before
recording them. A replace rename carries the source witness to the
destination. A view-flush row without range information clears the file's
preceding byte witness.
The separate checkpoint rows report backing EOF, allocated bytes, indexed
generation, namespace sequence and active payload bytes. Reclamation rows
report obsolete image bytes and pending retirement separately from recovered
data. [Transcript verifier](../tools/dev/verify_mounted_client_trace.py)
· [Packed and sparse run evidence](evidence/windows-populated-client-trace-2026-11-24.json)

For mapped data, record the view flush separately from the following file
handle flush. The combined trace is a correctness and space-accounting
fixture. Real-host timing and comparisons use the same external workload
semantics under matched cache, backing and resource conditions.
[Windows mapped flush contract](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-flushviewoffile)

### Common native NTFS population witness

The driver-free application qualification runs the exact same population
client, with 1,024 files and 4,109 ordered operations, on two new sibling
directories on the same NTFS volume. It explicitly sets NONE versus DEFAULT
on those directories, checks the inherited LZNT1 state (and NONE for plain)
and flushes before reading every final file. A missing native compression
capability reports unavailable without creating either arm. The verifier
requires identical client transcripts and the frozen independent November 24
population digest. It joins each file's queried compression format,
attribute, EOF, standard allocation and `GetCompressedFileSizeW` result to
its final read witness. Standard allocation and reported stored bytes
are separate per-file sums, not complete enclosing-volume occupancy.

```powershell
python -B tools/ci/test_check_ntfs_population.py
python -B tools/ci/check_ntfs_population.py --harness build-portable/Release/flitzfs_volume_app_tests.exe
```

Set `RUNNER_TEMP` to an admitted disposable test parent. The runner
creates a private child, supervises the exact executable, retains its
process and per-file receipts and never removes trial files. Supply
`--mounted-transcript <client-trace.jsonl>` to match the first 4,109
operations of a populated mounted trace byte for byte. Verify the full
mounted lifecycle separately. This fixture qualifies operation order
and accounting; its seeded corpus is not a representative compression
cohort. No elapsed time or installed performance claim is produced.
The hosted `4089a31` native result passed both arms on 4 KiB NTFS:
1,435,541 logical bytes, 1,503,336 standard allocation bytes and
1,435,541 reported stored bytes in each arm. The 688,707-byte
transcripts matched exactly; all 2,048 final file compression
observations matched their intended modes. This is a tied seeded
correctness control, not a ranking.
[Local qualification](evidence/cloud-ntfs-population-witness-2026-12-06.json) ·
[Verified hosted receipt](evidence/hosted-ntfs-population-witness-2026-12-06.json)

### Frozen named NTFS accounting witness

The same driver-free runner accepts the existing checksum-pinned
`FLSTREE1` CMake, Go, PostgreSQL and SQLite corpora. The native
client shares the named-file creation, explicit flush, exact readback
and enumeration used by the mounted named fixture. The portable
runner independently checks every source manifest record and final
file SHA-256, including the full directory inventory, before joining
the queried compression mode, logical length and separate allocation
amounts. The copy-only workload does not include the earlier inline
rename/resize mutation or imply a mounted lifecycle result.

```powershell
$fixture = Join-Path $env:RUNNER_TEMP ('flitzfs-named-' + [guid]::NewGuid().ToString('N') + '.flstree')
python -B tools/dev/build_frozen_corpus.py cmake revisions-ordered $fixture
python -B tools/ci/check_ntfs_population.py --harness build-portable/Release/flitzfs_volume_app_tests.exe --named-corpus cmake --named-fixture $fixture
```

The four frozen revision fixtures currently contain 55 files, 32
directories and 3,998,193 logical bytes. All four were reconstructed
and independently decoded against their exact publisher receipts in
the cloud. The native hosted lane now runs both NTFS modes for each;
retain the source fixture and output identities. Match those same
fixtures on the real host, and charge complete protected FlitzFS
images separately from per-file NTFS amounts. No guest result is a
real-host compression or latency ranking.
[Local named witness](evidence/cloud-named-ntfs-reference-2026-12-06.json)
The exact hosted `c1dce4c` driver-free guest passed all four named pairs
and the seeded 4,109-operation pair. Both modes retained the exact
55-file/32-directory named inventories; all downloaded allocation rows
match the independently reconstructed fixture hashes and lengths. The
guest reported 4 KiB NTFS allocation units. These are per-file values,
not physical-volume occupancy or comparative throughput.

| Frozen revision cohort | Logical bytes | Plain allocation | Native-compressed allocation |
|---|---:|---:|---:|
| CMake | 1,029,792 | 1,073,152 | 503,808 |
| Go | 376,424 | 397,312 | 258,048 |
| PostgreSQL | 1,321,798 | 1,347,584 | 823,296 |
| SQLite | 1,270,179 | 1,306,624 | 733,184 |

The independently reconciled per-file standard-allocation sum includes
the file rounding reported by NTFS; it excludes filesystem metadata and
protection costs.
[Hosted reconciled receipt](evidence/hosted-cpu-directory-ntfs-packages-2026-12-06.json)

### Copy-only protected dense backing reference

Replay exactly the four named NTFS inputs into the actual CPU dense
volume using the RAM durability provider. The copy-only mode creates the
directories and writes and flushes each original file once. It must not
manufacture edit history or additional foreground credit. Compare
independently encoded and grouped data, each with ordinary settlement
and with the existing cold offer. Report the actual selected layout,
not an assumed seal. Verify all selected file bytes and names through an
independent reopen without writing.

```sh
for unit in 4096 65536; do
  for arm in independent grouped independent-cold grouped-cold; do
    flitzfs_dense_rewrite_profile --named-copy-reference "$fixture" "$unit" "$arm"
  done
done
```

All 32 initial profiles and their exact transcript repeats passed.
The four paired historical edit controls also remained byte-identical.

| Cohort | Unit | Independent ordinary | Grouped ordinary | Independent cold | Grouped cold |
|---|---:|---:|---:|---:|---:|
| CMake | 4 KiB | 1,152 | 1,024 | 1,024 | 960 |
| Go | 4 KiB | 960 | 896 | 960 | 896 |
| PostgreSQL | 4 KiB | 1,984 | 1,152 | 1,216 | 1,024 |
| SQLite | 4 KiB | 2,048 | 1,088 | 1,216 | 1,024 |
| CMake | 64 KiB | 1,280 | 1,280 | 1,280 | 1,280 |
| Go | 64 KiB | 1,152 | 1,152 | 1,152 | 1,152 |
| PostgreSQL | 64 KiB | 1,664 | 1,536 | 1,664 | 1,536 |
| SQLite | 64 KiB | 1,536 | 1,536 | 1,536 | 1,536 |

Amounts are complete modeled protected backing KiB. The cold offer
selects sealing only for CMake, PostgreSQL and SQLite at 4 KiB. The
ordinary independent PostgreSQL/SQLite arms do not trigger reclamation,
so their initial history remains in the total; those differences are
not attributable to grouping alone. Fixed image, volume head, advice
and allocator controls account for 64.1–71.4% of the four 4 KiB
grouped-cold files. Keep the selected object, fixed control, stripe,
retained history and all provider I/O rows separate. The adjacent NTFS
table contains guest per-file allocations, not complete protected-volume
occupancy; these results cannot establish comparative speed or size
superiority.
[Exact copy-only receipt](evidence/cloud-named-copy-density-2026-12-06.json)

Add `deferred-early` or `deferred-late` after the arm to test the
integrated funded journal policy at the same acknowledged checkpoint.
The former offers it before grouping, the latter after actual
settlement and then offers additional ordinary settlement. Count
creation and every phase to closure. All 96 initial profiles and
their 96 normalized repeats verified identical selected data; the
final footprint matches across every triple. The 64 funded offers
materialized in each pass. Late placement lowered the observed stage
peak 128 KiB in 28 pairs (four ties) and lowered lifecycle provider
writes in 28 pairs, with at most 576 additional bytes in the other
four. Early placement tied the peak in all pairs. These are CPU
model results, not an installed default change.
[Exact advice timing](evidence/cloud-named-copy-advice-2026-12-06.json) ·
[Small dense control placement](architecture/SMALL_DENSE_CONTROL_PLACEMENT_2026-12-06.md)

### Isolated first-group paired control-band candidate

Apply the [exact shadow patch](evidence/cloud-small-dense-first-group-shadow.patch)
with `git apply --unidiff-zero` in a separate
owned source copy of the receipt's base, never to a selected product
checkout. Build the pinned CPU profile and repeat all 96 copy reference
arms. The shadow labels its compact 4 KiB scratch format version 4;
the legacy 64 KiB layout is unchanged. `tests/shadow_first_group.cpp`
is a separate fixture entry using the existing native test/provider
helpers; compile with the source/include/tests paths and link the
same CPU core, BLAKE3 and selected codecs. Without any argument it
exercises the compact-only controls; `--dense-session-cuts` runs the
unchanged established-volume matrix. Run both the codec and raw
builds. Use its explicit `--transfer-emit-4096`,
`--transfer-emit-65536` and `--transfer-read` modes in separate fresh
directories for old/new interchange.

All 48 compact copy arms saved exactly 128 KiB in allocator controls
only. The other 48 full traces match. Complete-lifetime provider writes
increase by 496 bytes and reads by 8,432–25,296 bytes per compact
arm, with no added fence. The 3,835-run group occupies a complete
61,440-byte directory per peer; verify loss of each of the 30
modeled units and independent recovery. Both builds passed the same
351,714 dedicated checks and 106,194 existing recovery checks.
The actual 64 KiB interchange files match bytes. Retain the physical
unit, explicit format and supported-host gates; this shadow does not
change the production writer.
[Exact shadow receipt](evidence/cloud-small-dense-first-group-2026-12-06.json)

For the longer history, rebuild Go's `revisions-expanded` layout and
use the four original ordered fixtures. Pass the pinned edited file,
unit, arm, empty or earlier-revision retirement prefix, edit sequence
`0,1,8,0`, four cycles and `first-warm`. The source receipt records the
exact target and prefix for every family. Compare independent and
grouped-deferred-cold in all five families, also grouped and
independent-deferred-cold for expanded Go. All 48 pairs verify the
earlier held and current selected bytes. Each compact arm retains
128 KiB at the initial, four later and final selected checkpoints;
all 24 wider-unit transcripts match. Keep the longer-life read/write
deltas separate from complete size.
[Lineage receipt](evidence/cloud-small-dense-lineages-2026-12-06.json)

Apply the [37-line base-anchor delta](evidence/cloud-small-dense-base-anchor-shadow.patch)
after the first scratch patch, using the exact base and
`git apply --unidiff-zero`. Rebuild and rerun the 96 copy and
48 lineage profiles and the raw/codec recovery and transfer
fixtures. The persisted version binds the same compact geometry
in the initial 80-byte base and later extended relocation
record. All 1,763 measured provider and handle-I/O rows in 72
compact cases match the current format now, while maintaining
the same 128 KiB saving; all 72 wider-unit traces match exactly.
The original extended-only prototype refuses the new base form,
and the refined scratch reader accepts and writes the earlier
extended form. Nothing in this research promotes a format.
[Refined anchor receipt](evidence/cloud-small-dense-base-anchor-2026-12-06.json)

### Combined compact selector and root placement

Apply the [combined shadow delta](evidence/cloud-small-dense-combined-shadow.patch) after the
two earlier patches in the same isolated source copy. Build the
selector-only arm and the compact-root arm (define
`FLITZFS_SHADOW_COMPACT_ROOTS=1` for native_volume_file.cpp only).
Version 5 persists the outer allocator and 4 KiB selector geometry;
the selected inner image persists root geometry separately.
Repeat all 96 copy and 48 lineage profiles per arm, plus
`--combined-peer-selector` or `--combined-peer-roots`,
the dedicated and established-cut fixtures, and cross-arm transfer
controls on both raw and pinned-codec builds.

The 288 runs preserve exact selected/retained bytes. All 72
64 KiB full transcripts match the current and allocator-only
controls. For compact final images the selector-only arm saves
192 KiB against current production, lowering provider reads and
writes with identical fences in every case. Compact roots can
lower occupied size further, but compare the actual cold choice,
independent reopen bytes, per-cycle footprints, total read/write
traffic and fences separately. Six compact-copy reopens incur
extra reads, and the retained PostgreSQL independent lineage
trades an additional 1 MiB savings for increased work. No
experimental format or automatic root policy is promoted.
[Combined geometry receipt](evidence/cloud-small-dense-combined-2026-12-06.json)

For the native cross-group lifetime, apply the
[separate fixture instrumentation](evidence/cloud-small-dense-multi-group-fixture.patch) to an independent
current test-source copy (not the already patched compact test
source). Compile the same multicase fixture object and link against
current, combined selector and combined root cores. Pass failure
unit, legacy/compact geometry, and zero for adaptive discovery
or the fixed overwrite count. The matched counts are 63 at
4 KiB and 61 at 64 KiB. The fixed fixture moves the selected
native payload out of the second group, preserves the held readers,
shortens the tail, verifies the persisted geometry and two
independent reopens, and measures complete actual provider bytes
including one subsequent write. All raw and codec fixed transcripts
match; the wider-unit controls are identical across variants.
[Multi-group receipt](evidence/cloud-small-dense-multi-group-2026-12-06.json)


## Measurements and anti-bias rules

1. Pin source, binary/tool/runtime hashes, parameters, seeds, corpus, Windows
   build and driver/adapter identities. Discover actual resources and record
   background contention; never assume one machine's specs.
2. Use identical source bytes and fresh uniquely owned outputs. Alternate or
   randomize comparator order, retain failed/slow trials, and repeat paired
   measurements. Start with a pilot and at least seven balanced pairs; increase
   samples when uncertainty can change the conclusion. Report median, tail
   latency and confidence intervals, not the best run. Do not call a difference
   inside host noise a win.
3. Distinguish decoder/model-cold, warm and filesystem/cache state. A RAM image
   does not simulate a cold physical device. Do not label caches purged when
   they were not. Keep comparable durability and supported I/O modes; for
   example, an NTFS-only bypass feature is not a cross-filesystem baseline.
4. Charge end-to-end GPU cost: setup, transfer, allocation, encoding/decoding,
   independent validation, publication and retirement. Show kernel-only timing
   separately. Use fresh per-trial owned process accounting; cumulative job
   peaks are not independent CPU/GPU memory comparisons.
5. Primary size is the complete storage footprint: data, metadata, coherence
   index, dictionaries/models, restart points, recovery protection, retained
   history and migration scratch. Also show compacted steady state and peak
   temporary space. A payload-only ratio is a secondary diagnostic.
6. Report read/write throughput, complete optimization time, small/random and
   whole-file p50/p95/p99 latency, read amplification, CPU/GPU time, RAM/VRAM,
   background interference and logical bytes rewritten per input/saved byte.
   RAM write counters do not measure actual SSD wear.
7. Verify every output byte through the independent CPU reader, including with
   GPU unavailable. Exercise corruption, interrupted regrouping/migration and
   restart separately from speed trials. Never trade integrity for a benchmark.
8. Publish all corpus families and configurations, including losses and skipped
   tools, exact manifests and raw structured logs. Compare strong high-ratio
   CPU codecs/solid grouping at practical settings as well as fast baselines.
   A record claim must name the exact dataset, rules, resources, access cost and
   accounting scope; one win cannot establish superiority on arbitrary files.

The methodology supports the primary objective of maximum net compression.
Latency and rewrite cost describe practical operating points rather than being
used to hide smaller representations. Background admission controls when work
can run; they do not permanently cap group scope or eliminate ambitious codecs.

## Standalone Go revision read-trace QA (opt-in)

This direct C++ QA program runs 18 read-trace comparisons on an externally
prepared, exact Go revision fixture. It uses the indexed RAM model, not an
OS-mounted volume, and emits provider byte/call counters, not elapsed time,
physical I/O, queue depths, or official fio/DiskSpd scores. No production
default, codec selection, or build-system target is changed.

### External fixture

Use the eight source records below from the immutable publisher commits
recorded in `docs/evidence/cloud-go-held-out-packing-2026-12-04.json`.
SHA-256 of that maintained metadata document: `e43912699da6ed86fae2d883c54a7d65d1daa50eeb77be86249698eb3ffb1037`.
Retain each revision's LICENSE and PATENTS and the original source notices;
this repository does not supply or redistribute the corpus. Obtain it
separately under its applicable terms. Read the downloaded bytes as data,
never execute them. The file order is required.

| Path in fixture | Bytes | SHA-256 |
| --- | ---: | --- |
| `prior/go/parser/parser.go` | 75256 | `fd4e1b8ca182b035e6ef0ce986ef7d3974f73749c15a7607d60df41d826587f0` |
| `current/go/parser/parser.go` | 74811 | `8cdd62681def6a016c69df417ffd8120eaeab5a4e62ede28b350f47b7381604d` |
| `prior/go/types/decl.go` | 29561 | `5d94e4a7df9371ed25da11266e830064633e1210ec6f92bb93de965d3e172d3f` |
| `current/go/types/decl.go` | 27844 | `ec65fef5559c28ffb62f874f086e75bb39b3f551448b288e9634dc1ef3f13cbb` |
| `prior/go/types/resolver.go` | 25913 | `8a6c38325d5d4d89c66787cf580fd59955e411cd5cc803a016407806fdc56916` |
| `current/go/types/resolver.go` | 25627 | `7c419b0161a73e57065e334a1a6fa186f782a7b7c616d635818ee93faa8d0bbf` |
| `prior/text/template/exec.go` | 34130 | `ca14feb551ec536deeddfd46efdfa60d1c328e6d1b00cd5aa6ca944e379c282a` |
| `current/text/template/exec.go` | 34130 | `ca14feb551ec536deeddfd46efdfa60d1c328e6d1b00cd5aa6ca944e379c282a` |
| `noise-small/00.bin` | 24576 | `8d6b44ef81f2f9bdac6f5fb97402ab1151bbe09649aa62f736419b972e821aab` |
| `noise-small/01.bin` | 24576 | `612b63352128315578735c5b8cf78915e802bc462218c4392df351a7923a4372` |

The first eight files correspond to:
- Prior Go commit `d90b98e65320778f3b1f99a6951ab20f04d218b3`.
- Current Go commit `7b2881024c95a11ddb86663a616340aa3a88b67f`.
- In each revision, the relative publisher path is the part after
  `prior/` or `current/`, prefixed by `src/`. Keep exact binary bytes.

Generate the two noise files as 24,576 bytes each from SHAKE-256 applied
to ASCII text `FlitzFS Go revision footprint control ` followed by their
exact table path (no final newline).

The little-endian fixture format is ASCII `FLSTREE1`, uint32 file count 10,
then for every row in table order: uint32 path byte length, uint32 file
extent, ASCII relative path, then exact binary payload. No terminators,
padding, or trailing bytes. The entire fixture must be exactly 376,760
bytes, SHA-256 `c12116e343ff51d69b4ecebd072160643ff9429313d1362a71dea7b9594e483b`. The QA driver checks its canonical
digest, exact geometry and held read-only pin before the first RAM image.

### Direct build and run

Compile the existing profile_numeric_scale.cpp with the exact test-only macro
FLITZFS_NAMED_GO_READ_TRACE_QA_R0=1. The original source is unchanged in the
macro-absent branch. No product translation unit receives this macro.
Use a separately qualified same-mode static FlitzFS core with only
`FLITZFS_STORE_HAS_ZSTD=1` for the maintained store codec TU, Zstd 1.6.0,
and its matching portable BLAKE3 archive. Do not select legacy Zstd,
LZ4, experimental sequence matching, or either opt-in CRC macro.
The driver checks the store provider/version and sequence/LZ4 state.
For a GNU 14.2 direct optimized build from the repository root with
these three previously built archives, for example:

```sh
g++-14 -pipe -Isrc -Iinclude -O3 -DNDEBUG -std=gnu++20 \
  -MMD -MF named-go.d -MT named-go.o \
  -DFLITZFS_NAMED_GO_READ_TRACE_QA_R0=1 -c tests/profile_numeric_scale.cpp -o named-go.o
g++-14 -fno-lto -pthread -O2 named-go.o "$CORE_ARCHIVE" \
  "$BLAKE3_ARCHIVE" "$ZSTD160_ARCHIVE" -o named-go
./named-go /absolute/path/to/corpus.flstree
```

This standalone macro-selected executable is deliberately not a CMake or CTest target. An ordinary product
core with different provider macros is not equivalent to this isolated
test core. No automatic download, installation or activation is performed.
The final success line contains `NAMED_TRACE_MODEL PASS` and
`receipts=18`. Any failure is nonzero. Each arm uses the same fixed
64-KiB sequential, 4-KiB scattered, and short/tail trace vectors across
direct, batch and retained APIs. Range writes and fences must be zero.
Healthy retained-writer recovery admits exactly one separately counted
opening fence; direct and batch admit zero. The test verifies complete
logical bytes and held fixture contents independently of the counters.

# Continue FlitzFS in Codex Cloud

Select `strmt7/FlitzFS` on `main` in the cloud environment. Read
[AGENTS.md](../../AGENTS.md) and independently verify the full current
official main commit. From the task checkout run
`python -B tools/dev/repo_context.py --check-checkout EXPECTED_FULL_COMMIT`
with that commit ID. A clean detached checkout at the exact commit is valid
for a disposable runner or a specifically admitted read-only source task;
it is not a second persistent primary checkout. The check reports only the
result, does not fetch or update the index, and ignores Git-ignored development
outputs. Follow the [canonical checkout lifecycle](../../AGENTS.md#canonical-checkout-lifecycle):
reuse the registered primary, preserve divergent or dirty state and prefer
admitted immutable source access or separate build/output directories.
Do not automatically create another clone or linked worktree. This preflight
does not replace changed-source checks or prove remote freshness, canonical
host ownership, or full retirement safety (including ignored data).
[Codex Cloud setup](https://help.openai.com/en/articles/20001545-using-codex-cloud)

## Choose the next change

Run `python tools/dev/repo_context.py` to locate the current review and
gate ledger. Choose a work package with `--package` to find its exact
section and dependencies. Use [bounded evidence navigation](README.md#bounded-evidence-navigation)
to view only the required receipt fields or exact commit paths. Good first cloud tasks are proving incremental ownership
checks against full indexed recovery and comparing compression
candidates by protected bytes and exact CPU readback.
[Developer guide](README.md) · [Current architecture decisions](../architecture/REVIEW_2026-12-01.md)

Use the agent workflow in AGENTS.md. Provision the required tools
in task-owned locations during environment setup when network access
is needed. The [semantic runner](../../tools/dev/semantic_search.py)
accepts explicit provider and model paths. The
[research workflow](../../.github/workflows/hosted-research.yml)
records the reviewed source and dependency setup. Its runner commands
apply to its disposable environment.

A hosted semantic timeout keeps the partial output, command deadline and
daemon stop result in the workflow artifact. The job reports the original
index failure when cleanup also reports a problem.
[Timeout and recovery evidence](../evidence/cloud-semantic-timeout-2026-12-01.json)

Hosted Windows sparse-file tests qualify the backing directory before they
create a fixture. They check the build directory, runner temporary directory
and local application data using the native volume probe. The relocated CPU
workflow also exercises fallback from a missing build directory.
[Hosted NTFS fixture evidence](../evidence/hosted-sparse-fixture-parent-2026-12-01.json)

## Run the portable baseline

From the repository root on Linux, use CMake 3.22 or newer, a C and
C++20 toolchain, and a build tool. Size parallelism from available
resources. These checks use generated data and memory-backed fixtures.

```sh
cmake -S . -B build-cloud-raw -DCMAKE_BUILD_TYPE=Release \
  -DFLITZFS_WITH_ZSTD=OFF -DFLITZFS_WITH_LZ4=OFF
cmake --build build-cloud-raw --parallel 2 \
  --target flitzfs_native_filesystem_tests flitzfs_native_shared_extent_tests
ctest --test-dir build-cloud-raw --no-tests=error --output-on-failure \
  --timeout 60 --parallel 1 -R '^bounded_native_(filesystem|shared_extents)$'
```

Run the complete relocated CPU CLI check on Linux with at least 2 GiB
free in the RAM-backed fixture directory. The private test working
directory uses relative output leaves for the legacy archive commands.
The CLI still refuses absolute device and virtual-system destinations
and opens every output exclusively.

```sh
cmake -S . -B build-cloud-static -DCMAKE_BUILD_TYPE=Release \
  -DFLITZFS_PORTABLE_CPU=ON -DFLITZFS_WITH_ZSTD=OFF -DFLITZFS_WITH_LZ4=OFF
cmake --build build-cloud-static --parallel 2 \
  --target flitzfs flitzfs_native_volume_file_tests
RUNNER_TEMP=/dev/shm python3 tools/ci/check_portable_cpu.py \
  build-cloud-static/flitzfs --codecs raw \
  --native-fixture-generator build-cloud-static/flitzfs_native_volume_file_tests
```

The check also covers linear and packed native volume recovery, sparse
files and Unicode paths. [Static raw and native codec results](../evidence/cloud-ram-portable-cli-2026-12-01.json)

After the portable runner creates its private fixture, a failed check
prints the path to `portability-failure.json`. The receipt identifies the
staged binary digest, retained fixture directory, completed commands and
the last invocation. Check its phase and reported exit before replaying
the failure. A command in the completed phase can still be followed by
a failed fixture comparison. The hosted workflow retains this receipt
alongside the normal success report.
[Failure receipt controls](../evidence/cloud-portable-failure-receipts-2026-12-04.json)

For the full Linux CTest suite, set `TMPDIR` to an owned RAM-backed
fixture directory with an ordinary absolute path. A private alias from
task scratch to a fresh `/dev/shm` directory supplies that path. Verify
the temporary filesystem type before running tests. The legacy archive
fixtures use `TMPDIR` in their output names, and the manifest fixture
checks the absolute sibling path.

For compression work, stage clean pinned Zstandard and LZ4 checkouts
at `.ci-deps/zstd` and `.ci-deps/lz4` during cloud setup. The
[portable CPU workflow](../../.github/workflows/portable-cpu.yml) gives
the repository URLs and commits. The
[codec builder](../../tools/ci/build_linux_codecs.py) verifies both pins
and prepares a fresh CMake cache and build receipt.

```sh
python3 tools/ci/build_linux_codecs.py
cmake -C .ci-deps/linux-codecs/codec-cache.cmake -S . -B build-cloud-codecs \
  -DCMAKE_BUILD_TYPE=Release -DFLITZFS_REQUIRE_ZSTD=ON -DFLITZFS_REQUIRE_LZ4=ON
cmake --build build-cloud-codecs --parallel 2 --target flitzfs_native_group_maintenance_tests
ctest --test-dir build-cloud-codecs --no-tests=error --output-on-failure \
  --timeout 60 --parallel 1 -R '^bounded_native_indexed_(packed_short_extents|pack_distinct_short_extents|cross_window_pack)$'
```

For the ownership comparison, build `flitzfs_native_indexed_volume_tests`
and run `bounded_native_indexed_ownership_shadow`. It compares live churn
and modeled commit interruptions with a full CPU audit. Build
`flitzfs_native_volume_file_tests` and run
`bounded_native_volume_file_dense_selected_ownership` to add the live
selected-image, allocator, paired selector and provider sample binding.
The optional `--profile-dense-selected-ownership` mode uses 256 small files
and a cross-boundary payload within a 128 MiB model. It does not change
writable admission. [Matched ownership protocol](../BENCHMARK_PROTOCOL.md#compare-selected-ownership-with-settled-allocator-context)

For the packing oracle, pass `--profile-indexed-named-pack-oracle` and a `FLSTREE1` fixture to
`flitzfs_native_group_maintenance_tests`. It enumerates the fitting subsets
of two to eight eligible short extents on a frozen checkpoint and verifies
every admitted pack after compaction. The evidence identifies the two
source-pinned inputs and their whole-image results.
[Profile inputs and results](../evidence/cloud-release-validation-2026-11-30.json)

For ordered packs, run `flitzfs_native_group_maintenance_tests
--profile-indexed-named-pack-portfolios <fixture.flstree>` with the same
codec configuration. The profile admits up to eight eligible short extents.
It explores every fitting order of disjoint packs through the ordinary
writer, then independently reopens each admitted branch after a cold copy.
It reports protected bytes and cumulative image and selector writes.
[Input manifests and verified results](../evidence/cloud-pack-portfolios-2026-12-01.json)

Optional `4096|65536` and `extents|memory` arguments select the modeled
failure unit and layout, in that order. The `memory` layout uses inline
small files, compact paged roots and a compact selector. The profile also
records candidate bytes and writes when live selection declines a prepared
sealed image. [Geometry matrix](../evidence/cloud-pack-geometry-2026-12-01.json)

Pass `--profile-indexed-named-pack-opportunities` with the same fixture,
geometry and layout arguments to compare cold-only, automatic and
preselected pack choices under a bounded CPU opportunity trace. The
profile records reads, writes and time by stage, independently reopens
each selected image, and checks short reads through both a snapshot and
open file handles. [Matched opportunity results](../evidence/cloud-pack-opportunity-profile-2026-12-01.json)

The indexed test executable accepts `--profile-packed-reopen-order 32768
permuted` for the cache pressure regression. The owned memory image has a
320 MiB limit. The fixture records both writable fences and checks exact CPU
readback and a 90 MiB image read budget during reopen.
[Cache pressure evidence](../evidence/cloud-packed-inode-pressure-2026-11-30.json)

Use `--profile-packed-reopen-order 8192 permuted 5 16` for five attaches of an
image whose files are spread evenly across sixteen child directories. The
profile records image and selector reads on each side of the fences, occupied
image bytes and independent path, inode and payload readback. The last two
arguments set the attach count and the number of file-containing directories.
[Directory fan-out and selector evidence](../evidence/cloud-packed-reopen-fanout-2026-12-01.json)

Run the same indexed test executable to repeat the seeded standalone
reopen comparison.

```bash
flitzfs_native_indexed_volume_tests --profile-indexed-reopen standalone 131072 4096 64 19391
```

The arguments select the layout, file count, modeled failure unit, directory
count and optional positive permutation seed. Use `packed` or `extents` as
layout controls and `65536` for the wider failure unit. Omit the seed for
ordered names. The directory count must divide the file count. Each run
uses the one-buffer RAM model, performs three writable attaches and checks
every name, inode binding and 17-byte payload through an independent reader.
It prints the layout, seed, separate phase costs and durable image and
selector digests. The 131,072-file comparison used up to about 4 GiB of
process RSS. [Held-out replay](../evidence/cloud-indexed-namespace-heldout-2026-12-03.json)

Use `--profile-indexed-attach-traffic` with the same arguments to break
image reads down by protected record type before and after the fences.
Compare each metered pass with its ordinary attach control.
[Read attribution protocol](../BENCHMARK_PROTOCOL.md#attribute-writable-attach-reads-by-record-and-fence)

Use `--profile-indexed-compaction` with the same arguments to measure the
protected image at population, after exact compaction and after releasing
the retained reader.

```bash
flitzfs_native_indexed_volume_tests --profile-indexed-compaction standalone 131072 4096 64 19391
```

The command counts live mirrored tree pages and stored records separately
from the root reservation and the remaining history and padding. It
publishes the compacted image through the selector, verifies all names and
bytes on the retained source and then independently reopens the target
after releasing the source. The occupancy report describes modeled RAM
backings and includes the selector. The publication counters cover source
reads, target reads and selector I/O separately.
[Compaction and retirement evidence](../evidence/cloud-indexed-compaction-settlement-2026-12-03.json)

Run `flitzfs_native_indexed_volume_tests --profile-packed-reopen-scale 100000 4096`
to measure the larger named fixture. Use `65536` for the matched failure
geometry. The profile holds both live and durable model bytes in RAM, uses
one worker and prints population, selector setup, writable attach and
independent readback separately. With a 7 GiB address space cap, the 4 KiB
run used 3.04 GB peak process RSS and took about 15 minutes. The 64 KiB run
used 3.64 GB and took about 19 minutes.
[100,000-file scope and measured resources](../evidence/cloud-indexed-100k-reopen-2026-12-01.json)

Append `paged` to the scale command to verify the root, every directory
page and every named inode and payload. The default point lookups remain
available for comparison. Use explicit `point` and `paged` arguments with
`--profile-packed-reopen-order 8192 permuted 1 16` to reproduce the measured
readback difference on the smaller fixture.
[Paged verification and sanitizer checks](../evidence/cloud-paged-readback-2026-12-01.json)

Add `batched` after `paged` to populate 128 files per transaction and copy
written ranges at each simulated fence. Both 100,000-name runs took about
23 seconds to populate and independently verified every file. The full-image
fence and 32-file batch remain the default for historical comparisons.
[Batched population and modeled cut controls](../evidence/cloud-batched-indexed-population-2026-12-01.json)

Run `flitzfs_native_indexed_volume_tests --profile-packed-reopen-scale 1000000 4096 paged batched ordered`
for the ordered million-name profile. Use `65536` for the matching failure
unit. The profile reserves 4 GiB of address space for each of the two
RAM-image buffers to avoid vector growth peaks. Its 100,000-name sizing
control takes the same flags. Size the run against the host or cgroup headroom
and run one profile at a time. The recorded million-name runs used an
11 GiB address-space cap, a 2 GiB memory reserve and a 30 minute deadline.
[Million-name commands and measured resources](../evidence/cloud-indexed-million-reopen-2026-12-01.json)

The same commands measure transaction-local reuse of verified name records.
Use the phase counters to distinguish lower population reads from writable
attach and independent readback. The ordered and shuffled 100,000-name
controls preserve the same feature settings and verify every filename and byte.
[Matched transaction reads](../evidence/cloud-indexed-transaction-query-2026-12-01.json)

Replace `paged` with `paged_batch` to use bounded selected inode range
reads for each directory page. The profile reports leaf inventory and
selected payload read counts separately. Run `paged` for the individual
read path on the same fixtures. The 4 KiB and 64 KiB ordered million runs
with `paged_batch` use the same buffer and deadline bounds.
[Readback commands and matched measurements](../evidence/cloud-indexed-inode-readback-2026-12-02.json)

For shuffled million-name profiles, use a single live buffer and the
undo journal. The 4 KiB command is
`flitzfs_native_indexed_volume_tests --profile-packed-reopen-scale 1000000 4096 paged_batch batched permuted journaled`.
Use `65536` for the other modeled failure unit. The profile reserves one
9 GiB buffer. Use the same 11 GiB address cap, 2 GiB cgroup memory reserve
and 30 minute deadline with one profile at a time. At 100,000 names,
repeat each arm with and without `journaled` to compare durable image
and head digests, exact readback and phase counts.
[Matched RAM model and shuffled million-file evidence](../evidence/cloud-journaled-ram-namespace-2026-12-02.json)

Compare path staging across revisions with the same shuffled commands
and an ordered 100,000-file control. Keep the durable image and selector
digests alongside population, writable attach and independent readback.
The decoded name-page receipt also separates ancestor and target binding
reads from the rest of staging and publication.
[Matched path staging](../evidence/cloud-indexed-checked-name-pages-2026-12-02.json)

## Compare historical packed-inode readers

Run the compatibility matrix from the repository root on Linux. It uses
the last pre-packed-inode source, the checked-out raw CPU build and its
`volume-extract` command. Record the current revision and tree with the
report. The historical GCC build uses the two compiler fixes already
present in the cloud-portability commit.

```bash
compat_dir=$(mktemp -d)
compat_old=566026560a3bb804d758539866a9972a2695da70
compat_gcc=6ea1b1c63b1b1e31571bb645b53e41732df7f8f6
mkdir "$compat_dir/old-source"
git archive "$compat_old" | tar -xf - -C "$compat_dir/old-source"
git show --format= "$compat_gcc" -- src/paged_store.cpp |
  patch --batch -d "$compat_dir/old-source" -p1
cmake -S tools/dev/compatibility -B "$compat_dir/old-build" \
  -DCMAKE_BUILD_TYPE=Release -DFLITZFS_COMPAT_SOURCE="$compat_dir/old-source"
cmake --build "$compat_dir/old-build" --parallel 1 --target flitzfs_compat_fixture
cmake -S tools/dev/compatibility -B "$compat_dir/current-build" \
  -DCMAKE_BUILD_TYPE=Release -DFLITZFS_COMPAT_SOURCE="$PWD" -DFLITZFS_COMPAT_MIGRATE=ON
cmake --build "$compat_dir/current-build" --parallel 1 --target flitzfs_compat_fixture flitzfs
python3 tools/dev/run_packed_inode_compatibility.py "$compat_dir/old-build/flitzfs_compat_fixture" \
  "$compat_dir/current-build/flitzfs_compat_fixture" \
  "$compat_dir/current-build/native/flitzfs" "$compat_dir/report.json"
```

Build both fixture executables from the same harness revision. The runner
uses private RAM volume images at both failure units. It checks the selected
payload checkpoint across activation cuts, then extracts the sparse fixture
through the ordinary-file CPU command. Add `--check-range` to also recover
a 96-byte slice across the boundary between the sparse hole and written
data. Add `--check-writable` to exercise both writers after each activation
cut. Each supported writer acknowledges an edit on a private RAM copy,
keeps the previous snapshot exact and delivers the new bytes to an
independent reopen. The runner records writes and fences for degraded
checkpoint repair separately from the edit. The historical writer's refusal
requires zero writes and fences. All ordinary input files retain their
original digests. The report records each source digest, reader outcome and
export digest. When a case fails, the runner prints the retained RAM directory and
writes `compatibility-failure.json` there. The receipt records the executable
digests, failing fixture, last invocation and retained files. Copy the
receipt out before the tmpfs is cleared.

### Add codec-dependent compatibility profiles

The default raw profile remains byte-compatible with the prior report.
To exercise actual Zstandard and LZ4 dependencies, build both historical
and current sources from the same harness with
`FLITZFS_COMPAT_CODECS=ON`. Supply the same pinned static archives and
headers used for the ordinary CPU build; the wrapper requires both
codecs rather than permitting a silent raw fallback.
Keep the raw current fixture from the preceding command for refusal
checks.

```bash
codec_args=(-DFLITZFS_COMPAT_CODECS=ON
  -DFLITZFS_ZSTD_INCLUDE="$zstd_include" -DFLITZFS_ZSTD_LIBRARY="$zstd_library"
  -DFLITZFS_LZ4_INCLUDE="$lz4_include" -DFLITZFS_LZ4_LIBRARY="$lz4_library")
cmake -S tools/dev/compatibility -B "$compat_dir/old-codecs" \
  -DCMAKE_BUILD_TYPE=Release -DFLITZFS_COMPAT_SOURCE="$compat_dir/old-source" "${codec_args[@]}"
cmake --build "$compat_dir/old-codecs" --parallel 1 --target flitzfs_compat_fixture
cmake -S tools/dev/compatibility -B "$compat_dir/current-codecs" \
  -DCMAKE_BUILD_TYPE=Release -DFLITZFS_COMPAT_SOURCE="$PWD" \
  -DFLITZFS_COMPAT_MIGRATE=ON "${codec_args[@]}"
cmake --build "$compat_dir/current-codecs" --parallel 1 --target flitzfs_compat_fixture flitzfs
for profile in zstd lz4; do
  python3 tools/dev/run_packed_inode_compatibility.py \
    "$compat_dir/old-codecs/flitzfs_compat_fixture" "$compat_dir/current-codecs/flitzfs_compat_fixture" \
    "$compat_dir/current-codecs/native/flitzfs" "$compat_dir/$profile.json" \
    --profile "$profile" --raw-reader "$compat_dir/current-build/flitzfs_compat_fixture" \
    --check-range --check-writable
done
```

Each added profile creates a nonuniform file crossing two complete
extents and a tail. Verify full extraction, range recovery and an eight-byte
write spanning the extent boundary, plus the original sparse and packed
inode checks. Both enabled readers verify the applicable images; the
same-source codec-disabled reader and writer must refuse every compressed
fixture without writes or fences. Keep the previous raw image hashes and
record each actual archive/header digest. The expanded driver-free Windows
workflow builds the pinned archives once and reuses them across both
native sources. The hosted `785c9ac` reports match every Linux case
field exactly. [Local 96-case evidence](../evidence/cloud-historical-codec-compatibility-2026-12-06.json) ·
[Native hosted compatibility](../evidence/hosted-historical-codec-compatibility-2026-12-06.json)

The [hosted historical CPU workflow](../../.github/workflows/historical-cpu-compatibility.yml)
uses the same wrapper and harness to build the exact pre-packed and current
sources in an isolated Windows Server guest. It uses binary fixture output,
checks every child admission and retirement, then verifies the complete
read/write and range extraction matrix without an SDK or driver. Its explicit
`--disposable-root` lane is for the workflow's new, qualified guest directory
only: serialized fixture files hold generated model images, while writable
reopen and migration use private memory copies. Do not use this lane on the
owner's PC. The historical Windows source is not patched with the GCC-only
build fixes. Repeat the trace on the installed Windows client when qualifying
supported upgrade and rollback.
[Compatibility evidence](../evidence/cloud-packed-inode-reader-compatibility-2026-12-02.json) ·
[Range and failure receipt evidence](../evidence/cloud-packed-inode-range-receipts-2026-12-04.json) ·
[Writable reopen and refusal evidence](../evidence/cloud-packed-inode-writable-reopen-2026-12-04.json)

For the restart comparison, create one inline image with the historical
producer. Give the current `advance_packed_inode_migration` calls a 2 MiB
write budget. Compare one open through all four publications with a
fresh durable copy reopened after each publication. For fresh opens,
compare a carried cursor with a scan from zero through the next
publication. The fixture sequence stays 52 and publishes 5, 8, 8 and
3 packed rows. Record the inner committed end, the outer image extent
and the container size at each step. Audit the selected checkpoint and
the held prior snapshot.

On the dense arms, use the existing logical reclaim and release-backing
steps with the `DenseTailRam` provider. Hold the source snapshot until a
verified successor has published and the first retirement attempt
reports the pin. Release it and run the bounded retirement steps, then
reopen an independent copy and extract the sparse payload. For tight
capacity controls, pass 29, 30 or 31 times `kStoreCommitUnit` as the
historical producer's outer limit and keep its 8 MiB inner limit. Check
bytes and fences around the refused migration call itself. Compare
reclaim at 31 and 32 units after continuous migration and at 34 and 35
after the cold run. After an incomplete private copy, record physical
extent and selected epoch, release the private allocation and then
read ownership counters. Verify exact payload and selection again.
[Restart and allocation evidence](../evidence/cloud-packed-inode-restart-settlement-2026-12-02.json)

## Carry the evidence forward

Record the revision, build options, dependencies and actual results.
Recreate historical public fixtures from their receipts where possible.
For unavailable fixtures, use fresh matched inputs and record the
difference. Follow the [validation guide](../validation/README.md) for
Windows SDK, Explorer, driver-backed mount and AMD qualification.
Reserve Windows performance claims for the
[matched Windows benchmarks](../BENCHMARK_PROTOCOL.md).

Publish verified changes to `main` through the official connector as
described in AGENTS.md. If that connector is unavailable in the selected
environment, retain the patch and test evidence for authorized
publication. The owner controls release.

# Bounded legacy codec continuity research

This optional, CPU-only fixture exercises the existing flat and paged native
legacy formats. It does not enable any application, driver, mounted provider,
native Windows filesystem, block transport, new format, or recovery API.

## Explicit build profiles

The independent option `FLITZFS_BUILD_LEGACY_CODEC_RESEARCH` defaults to OFF.
Existing migration research, block research and normal build profiles are
unchanged. Select tests and explicitly disable the optional external LZ4 codec.
Use separate build trees:

- Raw-only: `FLITZFS_BUILD_TESTS=ON`, `FLITZFS_WITH_LZ4=OFF`,
  `FLITZFS_WITH_ZSTD=OFF`, `FLITZFS_BUILD_LEGACY_CODEC_RESEARCH=ON`.
  Run the named CTest `bounded_legacy_codec_continuity_raw_off`.
- Safe reference codec: the same test and LZ4 selections, plus
  `FLITZFS_WITH_ZSTD=ON` and `FLITZFS_REQUIRE_ZSTD=ON`. Supply the independently
  verified Zstandard 1.6.0 headers and library to the existing CMake discovery
  inputs. Select only the normal transactional codec API; the fixture itself
  requires the actual runtime version to be 1.6.0. Run the named CTests
  `bounded_legacy_codec_continuity_raw_on` and
  `bounded_legacy_codec_continuity_automatic_on`.

All three tests use target `flitzfs_legacy_migration_compressed_tests`; the
source is `test_legacy_migration_compressed.cpp`. The current exact-version
reference is not an upper bound or a new restriction on the production codec
floor. An unqualified different runtime is a refusal for this reference
fixture, not a result of a new comparison. No codec is installed or fetched
by this option.

## Evidence boundary

The authored logical panel is 262,167 bytes, with a structured extent, an
opaque extent, a uniform extent, an absent zero-filled extent, and a short
tail. It is not a collected external corpus. Each mode writes the old
same-format fixture using the current stock writer, checks independent typed
physical-record inventory and decoded content, performs actual same-format
compaction with new destination identities, and independently reopens both
source and target without changing the held originals. It checks allocator
continuity and unchanged nonroot record generations and encoded frame bytes.
The safe automatic arm requires a genuinely selected Zstandard record and a
uniform-pattern record. The raw arms require actual raw records. The output
contains the complete independently verified cold panel for exact comparison
between separate raw/codec-enabled and ordinary/sanitized runs.

This is evidence about the controlled RAM-backed current implementation of
the existing old format, not every historical encoder binary or old image;
it does not establish a selected-codec-missing recovery policy, format
conversion, arbitrary workload behavior, physical durability, SSD allocation,
mounted NTFS or Windows compatibility, GPU behavior, throughput or latency.
The observed counters are modeled backing extents and actual lower calls in
these controlled fixtures, not a device performance or compression benchmark.

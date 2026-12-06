# FlitzFS release code review

The review starts at `defff036c992a01c840292df7a0f4313a77fcf72`.
The inventory covers 490 tracked source, test, build and operational files
with 153,975 lines. It includes the application manifest, assembler and
include fragments, and configuration used by development and release
tools. The reviewed ranges below refer to canonical Git blobs. Keep the
review and implementation in one development thread on `main`.
[Baseline and research receipt](../evidence/cloud-initial-release-code-review-2026-12-02.json) ·
[Release gate ledger](../RELEASE_EXECUTION_PLAN.md#current-gate-ledger)

## Completed source ranges

All 490 baseline files and all 153,975 baseline lines have complete review
coverage. The current inventory has 504 files and 170,703 lines with no pending
source ranges. Add a row after reading the canonical source and examining relevant
callers, failure paths and tests. When a blob changes, inspect its changed
ranges and recheck affected calls before carrying coverage to the new blob.
All 226 baseline and 228 current files under `src` and `include` have
complete review coverage. The 19 baseline GitHub workflow definitions and
76 baseline developer-tooling files also have complete coverage. The
vendored source and vectors have publisher, static and native parity evidence.
The qualification fixture review covers the driver-free SDK routes, the
disposable Windows mount probes and the compiled installed-device fixtures.

Run `python3 tools/dev/repo_context.py --review-summary` for baseline counts
by path. A file counts as complete after its exact ranges cover the canonical
blob. Line totals also include checked ranges within pending files. Use
`python3 tools/dev/repo_context.py --review-next src` for one pending
baseline source window. Pass the reported position, such as
`--review-next src/native_session.cpp:121`, to continue an exact file.
Record partial review ranges to resume at the first unchecked line of an
exact blob on the next call without a position. Omit the path to start at
the first pending file in the baseline inventory.
To revisit a completed file, pass its exact path followed by `:1`.
Each window prints at most 120 numbered lines and 12 KiB of numbered
source. It includes the source digest, next position and baseline commit.
Verification compared 1,537 windows with all 153,975 canonical lines.

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Volume-file interface](../../include/flitzfs/native_volume_file.hpp) | `0426b3259d4832fae9e504f4763294f692421d96` | 1–114 | Range ownership, create and reopen inputs, and read-only recovery entry points |
| [Volume-file implementation](../../src/native_volume_file.cpp) | `3dc7cfdb15671e3ff6d9c87be9bcbc9d2d1e6b89` | 1–878 | Provider leases, bounded regions, selected and spare images, catalog ownership, recovery and reclaimer transitions |
| [Reclaimer interface](../../src/native_volume_file_reclaimer.hpp) | `7fba13d6a8c81f60a124403f43cdf3cb42990be8` | 1–84 | Reader wake, private workspace, selector adoption and inactive-image retirement |
| [Dense allocator interface](../../src/dense_volume_backing.hpp) | `1b5fd9dda41d03619f08193a8c20a9d5cef1fc2d` | 1–55 | Read-only allocation health, extent admission, mapped ownership and tail release |
| [Dense allocator](../../src/dense_volume_backing.cpp) | `5edb62b317fdaba771e1942e50802311095be9e2` | 1–1,254 | Geometry, inverse ownership, peer repair, recovery intent, relocation and tail shortening |
| [Native session interface](../../include/flitzfs/native_session.hpp) | `f6e1eb4bb78a8a16dea2cb3614128c72c10172da` | 1–569 | Context adoption, selected-volume ownership, publication and maintenance admission |
| [Native session](../../src/native_session.cpp) | `508d1897b00f4f3e57bc44f2084c5c984d4206be` | 1–2,235 | Reopen and replacement authority, funded advice, retained contexts, Cleanup and Close |
| [Native filesystem interface](../../include/flitzfs/native_filesystem.hpp) | `a7d4e05549e0e996866c8d15712b6c5b55f189f4` | 1–786 | Immutable cursors, checked extent results, file ownership and storage layout contracts |
| [Native filesystem](../../src/native_filesystem.cpp) | `d23d0151472d6dbdd44a4ae7d6140617f188ac37` | 1–3,138 | Legacy graph and indexed root validation, verified reads, private mutations, staged copy and flush |
| [Native store dispatch](../../src/native_object_storage.hpp) | `16b9493f82cfe244bb353d38729a16795dd5acc4` | 1–169 | Flat and paged storage dispatch, inventory bounds and durability evidence |
| [Indexed volume interface](../../src/native_indexed_volume.hpp) | `21b8520da37cd70a942ad504e352975fc016af64` | 1–339 | Namespace, inode page, lifetime, group preparation and checked read authority |
| [Indexed volume](../../src/native_indexed_volume.cpp) | `11daff0223aee7806bacea176001659541d0fe30` | 1–3,567 | Transaction and encoded root changes, packed inode authority, shared-base preparation, range reads and independent ownership audit |
| [Indexed volume tests](../../tests/test_native_indexed_volume.cpp) | `cf95448c089ccb729f8fd52d6f122016c0e8a31a` | 1–2,987 | Historical writable formats, path bounds, packed transitions, retained readers, exact scale and publication cuts |
| [Shared-base codec interface](../../src/native_group_codec.hpp) | `16fed215c24ff17a5fbe993c113720e3606b07ca` | 1–142 | Versioned methods, body verification, immutable base identity and bounded candidate contracts |
| [Shared-base codec](../../src/native_group_codec.cpp) | `75e91eb1e3e068896829ab2b68e6b1660d07d3b0` | 1–1,099 | Canonical patch, shifted copy, XOR, modular delta and prefixed frames with CPU reconstruction and digest verification |
| [Prepared group read interface](../../src/native_group_read.hpp) | `df9ee3d13b7c30d8a0ea181090857e530ed64b5e` | 1–101 | Verified member and base identities and bounded ready-read ownership |
| [Prepared group reads](../../src/native_group_read.cpp) | `683e0be8ec99c8c61cfc2d42110552743bccef98` | 1–87 | Digest-checked CPU replies, sequential reuse, discard accounting and independent fallback |
| [Native LZ4 capture interface](../../src/native_lz4_read.hpp) | `edaf681cf04782ea4e2c052f4df045ff9118f7a8` | 1–47 | Image, object generation, verified encoded bytes and advisory result lifetime |
| [Sparse extent length](../../src/extent_size.hpp) | `5b4e0f0fa61a23510ca886f380cac012e3c31700` | 1–19 | Preserves interior zeros while removing the zero suffix |
| [Native name index interface](../../src/native_name_index.hpp) | `dca02c1001adda2c395237d83b6e71ffb70b8862` | 1–113 | Scoped keys, child references, fixed query cache and checked editing |
| [Native name index](../../src/native_name_index.cpp) | `658bdebde7d7df1faae44ce2c4b0902a424f9c73` | 1–782 | Checked tree routing, cursor bounds, private edits, and independent verification |
| [Indexed name interface](../../src/indexed_names.hpp) | `8d0b4e2f2aaef3f6cb3b9e0aced1fbb0593b4484` | 1–27 | Persisted key profile and component validation |
| [Indexed names](../../src/indexed_names.cpp) | `013ad25861f96213ea55d48bfce0e7fb5945fb42` | 1–117 | Canonical UTF-8, UTF-16 length, reserved names and ordinal mapping |
| [Ordinal ranges](../../src/indexed_ordinal_ranges.inc) | `fda46209ed43705e0732fcefb3bcc9483a97587e` | 1–138 | Stable, nonoverlapping canonical mappings |
| [Name index tests](../../tests/test_native_name_index.cpp) | `c88f081f82c617ade1d9330b8ceb2733b8fd4a69` | 1–312 | Deep splits, ordered pagination, held snapshots and write interruption controls |
| [Hybrid backing interface](../../include/flitzfs/native_hybrid_backing.hpp) | `0c29b31c9078fc254dbc83a61905c80a7099c35e` | 1–109 | Qualified backing, bounded migration, replacement admission and progress |
| [Hybrid backing](../../src/native_hybrid_backing.cpp) | `05e0aa41b31571b89aff7e2813819a2242669ea5` | 1–706 | A selected private target, leased copy steps and exact handoff readback |
| [File-provider interface](../../src/store_file.hpp) | `8cfa76644b91b584e7b9de615338f7355c8891a1` | 1–75 | Exact growth check, file extent qualifications, and observed fixture I/O |
| [File provider](../../src/store_file.cpp) | `ccccb0204f5a25c97446fe041dd173865454cd92` | 1–740 | Exclusive file lifetime, capacity and allocation limits, positioned I/O and backing fences |
| [Read-only file interface](../../include/flitzfs/read_only_file.hpp) | `4c2df6e3643569ca3000d881604cf4987355f7a4` | 1–40 | Ownership, exact range reads and a shared store pin |
| [Read-only file](../../src/read_only_file.cpp) | `3a366b94f911e454c5c35f405b053a58baca0bb0` | 1–141 | Windows shared handle and POSIX pinned file extent with exact reads |
| [Recovery CLI](../../src/cli.cpp) | `0d9e9c3f2fcadb307bae9a78e24cfc994d019498` | 1–310 | Portable argument decoding, independent recovery, bounded listing and extraction |
| [New-file writer interface](../../src/new_file_writer.hpp) | `0ce5be424ef7af7c7da87ddac9e726930a38637a` | 1–31 | Exclusive destination ownership, complete writes and byte accounting |
| [New-file writer](../../src/new_file_writer.cpp) | `afdd1573a437cea8dc506838a8d81e1eeace8758` | 1–118 | Ordinary destination admission, capacity check and exact write and flush reporting |
| [Portable CLI qualification](../../tools/ci/check_portable_cpu.py) | `5deae4b7f612c1a5cd60cd3a0fed026f4c888d67` | 1–469 | Loader metadata, relocated child limits, source preservation and exact recovery |
| [Windows path interface](../../include/flitzfs/windows_path.hpp) | `194ee4249d15a8c84174970da0fc6b61568b3aed` | 1–9 | Lexical host path admission and handle qualification boundary |
| [Windows path validation](../../src/windows_path.cpp) | `5ed71596126937c1f1012296916f21f8d30055d9` | 1–57 | Drive paths, disallowed device components and component limits |
| [Capture scope](../../src/store_read_scope.hpp) | `eb860f6a70e8732d4d7ca67b1d019bff8c9fbcf9` | 1–38 | Thread-local interruption and bounded private reads |
| [Flat store interface](../../include/flitzfs/object_store.hpp) | `34575491e9721434f407d639ec35388d53b9ff47` | 1–282 | Backing admission, exclusive lease, bounded transactions and rewrite ownership |
| [Flat store](../../src/object_store.cpp) | `06940a4eff4fbe9b6b8ede4f8025e638e6f21b8f` | 1–872 | Root selection, replica-aware fence, verified manifests, recovery and private recompression |
| [Paged store interface](../../include/flitzfs/paged_store.hpp) | `6b7e1afcdd0ecf127cb92ec57f6ce2c80eb967d3` | 1–433 | Range reads, write budgets, on-backing protection, scrub and staged publication |
| [Paged store](../../src/paged_store.cpp) | `77f5e0da420416b649dacf70105bef13ddfc95ae` | 1–3,520 | Root framing and peer health, extent and index planning, comparison and repair, recovery fences |
| [Volume selector interface](../../include/flitzfs/volume_head.hpp) | `577e95034265ba91e7830b0d52ae4055d4e351e7` | 1–104 | Checked image identity, epoch lease, layout and protected handoff |
| [Volume selector](../../src/volume_head.cpp) | `9166f97008d0322c90f1fab68c2f7ed80edbf4e3` | 1–486 | Replica selection, exact binding, retained audit and rechecks through head publication |
| [Protected stripe format](../../src/protected_stripe_image.hpp) | `d3509eaf7cbf318bf524f4c56f4bb7aa6bd3fc98` | 1–91 | Immutable mapped stream, bounded caches and private sealing states |
| [Protected stripe implementation](../../src/protected_stripe_image.cpp) | `21588bfaaee931be332be91ac4da24fe67463e3f` | 1–520 | Exact physical layout, packed descriptors, parity recovery and one-stripe publication work |
| [Folded workspace format](../../src/folded_checkpoint.hpp) | `83d7a723828881b2e5243038fdff0998f9d04f25` | 1–27 | Paired-unit mapping and checkpoint root digest |
| [Record digest](../../src/record_digest.cpp) | `a526d4b1444c6f44e9e64c71ca7dedb81e9aa1f6` | 1–14 | BLAKE3 binding across header and payload spans |
| [Record digest interface](../../src/record_digest.hpp) | `7533d2d546569143ca851e616a65b658b1c06ac8` | 1–11 | Fixed digest size and ordered span input |
| [Positioned I/O](../../src/windows/positioned_file_io.hpp) | `8d5e626c8e55ce0cea5f843f312a671ce11c07a7` | 1–89 | Overlapped buffer and event ownership through completion and cancellation |
| [Backing lifetime](../../src/windows/volume_file_lifetime.hpp) | `3b3ab9bf3e19745e17bdaa99bc3f91a0e5afe533` | 1–38 | Shared device-loss observation and persistent failure for that handle |
| [Maintenance I/O accounting](../../src/windows/maintenance_backing.hpp) | `e4444deced2899cb6eb6e896c0d8a2eec3bbb028` | 1–108 | Scoped backing counters and latency observations |
| [Coherence catalog interface](../../include/flitzfs/indexed_coherence.hpp) | `6f37f91509c64ad21189f0d5a248609d87f2605e` | 1–123 | Advisory bindings, paged alternate cursor and selected catalog owner |
| [Coherence catalog](../../src/indexed_coherence.cpp) | `74e73bf2a63e6949160596e906bdc356f646aec3` | 1–372 | Versioned postings, selection, funded publication and filtered compaction |
| [Codec interface](../../src/store_codec.hpp) | `cc23a0861a7a8a9bd9326953c9c1b32bf7d61b68` | 1–92 | Encoding identities, bounded contexts, supported capabilities and cold trial results |
| [Codec implementation](../../src/store_codec.cpp) | `dd6866bacc624850aef223bd8632ba11bbe0c709` | 1–636 | Framing, exact repeat validation, codec allocation and independent encoding verification |
| [Repeat expansion](../../src/repeat_bytes.hpp) | `8f879c38e0933cced06154569b8689ac5d5f59f4` | 1–20 | Disjoint motif expansion using initialized bytes |
| [Byte-plane transforms](../../src/byte_planes.hpp) | `c5c8ba0a1e7bc50ad1e4b5c2bef0142bd2c6b950` | 1–51 | Disjoint transpose and reversible per-plane deltas with partial words |
| [Zstandard frame identity](../../src/zstd_frame.hpp) | `1aead9f403bcb70b6e8e444eb00ee14af5708bdf` | 1–11 | Canonical frame magic before optional library parsing |
| [Codec tests](../../tests/test_store_codec.cpp) | `c667977d46c12ee752326af7990d95312fdc3707` | 1–331 | External library frame oracle, strict bounds, CPU fallback and allocator caps |
| [Paged store and catalog tests](../../tests/test_paged_store.cpp) | `7a668c81516b9a0374cc10d175e876b74fa0928b` | 1–815 | Bounded lookup and enumeration, typed catalog promotion, verified codec paths and recovery after write cuts |
| [Windows locked RAM workflow](../../.github/workflows/ram-host.yml) | `17f8ba831938ea1ecad35bd029069c8fcd0b7b96` | 1–205 | Pinned build, source corpus, bounded process results and retained qualification receipts |
| [Windows locked RAM probe](../../tests/windows_ram_probe.cpp) | `195d2546fe20bde471a0e80f2b43915ec68b4259` | 1–219 | Ordinary source admission, capped CPU tests, independent selected bytes, report and handle retirement |
| [Native session tests](../../tests/test_native_session.cpp) | `8ecfa23e268aca70cc4424f4bf28a0320479a2b8` | 1–419 | Context capacity, identity, lifetime transitions and durable continuation |
| [Initial delete tests](../../tests/test_native_initial_delete.cpp) | `1a9e8f4bfabdca41a98fca05d9778c2cc992b9ca` | 1–322 | Prepared context cancellation, nonempty directory intent, restart and interruption controls |
| [Native RAM fixtures](../../tests/native_fs_fixture.hpp) | `5d3c85d5ac69c76c1a0a33b27d3362df2e2af082` | 1–255 | Exact byte oracle, bounded writes, durable range and undo journal models |
| [Named corpus fixture](../../tests/native_corpus_fixture.hpp) | `6247632d6409c0dd4075cf3515eace4c16ff00e2` | 1–118 | Read-only source, checked record lengths and reproducible path and data spans |
| [Independent LZ4 fixture](../../tests/native_lz4_fixture.hpp) | `2ea576cdecf1a2308964b3ca0e0da2c4c15d4d7b` | 1–37 | Seeded repeated payload and alternate literal and match encoding |
| [Official dependency audit](../../tools/ci/dependency_audit.py) | `add0403aab7031405e05051d321f545354c9db45` | 1–166 | Stable release and tag checks, pinned artifact reconciliation, bounded receipts |
| [Build-tool provisioning](../../tools/ci/prepare_hosted_tools.py) | `035b39dde9eb75f652e16d10098b6d0b6f3a3022` | 1–342 | Publisher checksums, two-pass extraction, selected tools and version execution |
| [Dependency workflow](../../.github/workflows/dependency-audit.yml) | `99ba1b7c77b94e26ead53d6b46715338121e8de8` | 1–57 | Hosted tool guards, exact current release check and retention of evidence |
| [Windows app](../../src/windows/volume_app.cpp) | `20b755e0a40c579d0b6d41f02efd486e2ed976bc` | 1–421 | Startup and file chooser, independent window and tray lifecycle, status, editor routing and shutdown |
| [App manifest](../../src/windows/volume_app.manifest) | `6ff695446d7b0338eca8fde5813c9be4a4f18bda` | 1–14 | Application identity, compatibility declaration, DPI and long-path settings |
| [Controller interface](../../src/windows/volume_controller.hpp) | `baece8c8906adad4781c95e92cf6227b35cf3e89` | 1–75 | One queued command, ownership checks and scalar completion |
| [Controller](../../src/windows/volume_controller.cpp) | `374b719125345dea0750a3193656c25e4f7f85ad` | 1–255 | Command admission, window notifications, maintenance and retirement |
| [Volume model interface](../../src/windows/volume_model.hpp) | `f64fb8f8b139ab01116274e822a16a850a7c05ca` | 1–56 | Serialized temporary-volume owner and bounded editor |
| [Volume model](../../src/windows/volume_model.cpp) | `ef9548d3d0caf4f3db3590237f365747ae7a31b8` | 1–161 | Session lifetime, file verification and optimization-area adoption |
| [Attachment interface](../../src/windows/volume_attachment.hpp) | `8f9cfe857809b578295ff0d5287d4ea18f0aa995` | 1–44 | Mount and retained-volume state transitions |
| [WinFsp attachment interface](../../src/windows/winfsp_volume_attachment.hpp) | `b40c16d6bd160c4191929f903c2a6213323410eb` | 1–37 | File selection and creation authority |
| [WinFsp attachment](../../src/windows/winfsp_volume_attachment.cpp) | `839e890432fbd8f69a39c2ab3bbb8fbaa49ab082` | 1–206 | Preflight, checked file adoption, dispatcher retirement and path observation |
| [App SDK interface](../../src/windows/volume_app_winfsp.hpp) | `26f13c5a64511e8555a1d40bd867ffd910bf9e62` | 1–14 | Separate bundled and registered runtime entry points |
| [App SDK binding](../../src/windows/volume_app_winfsp.cpp) | `afc33fda4597e07ff5796e59f9650cfea55fa74c` | 1–217 | Exact DLL binding, side-by-side driver observation and checked file placement |
| [Directory pins](../../src/windows/volume_directory_pin.hpp) | `f910e160b378bcf197add6bd65b64a1b5a7d66ff` | 1–45 | Resolved parent handles through creation and mount retirement |
| [Context lookup tool](../../tools/dev/repo_context.py) | `21bc100a086e130081d6a18e3186a9043f6791a5` | 1–98 | Bounded navigation from package, evidence key and commit prefix |
| [Hosted semantic routing](../../tools/ci/hosted_semantic.py) | `93c8d3d19d25cf203026d393e982edfcd7ec5cbb` | 1–540 | Pinned CPU provider, bounded process and source mirror, validated search results and diagnostic retention |
| [Semantic routing tests](../../tools/ci/test_hosted_semantic.py) | `ef5fb5bdc97af50c734eefcd9ff78147361268db` | 1–324 | Source groups, exact checkout and publisher provenance, and command timeout controls |
| [Native hosted research adapter](../../tools/ci/hosted_research.py) | `c9a7c534d48f2eb662e059ad7157cb1fb279d57f` | 1–467 | Pinned provider, resource and location guard, reviewed primary source groups, scope checks and retained receipts |
| [Hosted source review checks](../../tools/ci/test_hosted_research_scope.py) | `dd15a089174128300e51e96ff7bd040bcb344716` | 1–174 | Retired notices, wrong version and URL, incomplete content and preserved native access denials |
| [Hosted routing workflow](../../.github/workflows/semantic-routing.yml) | `96d835c2e93ef01a693faec0c4bd131d865fd801` | 1–97 | Curated path triggers, resource containment and native log artifacts |
| [Main build graph](../../CMakeLists.txt) | `a164510281fb12ade84d288bc4632a1160502b0b` | 1–1,483 | Portable recovery build, codec capability, test isolation and optional Windows app and SDK variants |
| [Core verification workflow](../../.github/workflows/ci.yml) | `64f3ff7590e237fbc794d089fe51544db9b2b438` | 1–656 | CPU and native build profiles, sanitizer control, artifact transfer and disposable mount matrix |
| [Native Windows build runner](../../tools/ci/build_windows_native.ps1) | `d8de453d592f19bdae556426605069c47bfd26f1` | 1–95 | Exact source and codec pins, explicit build profiles and compile-only mounts |
| [SDK download regression](../../tools/ci/test_winfsp_sdk_download.ps1) | `1a7e4d01472448eacd8f63be07134a7382a625ce` | 1–94 | Pinned endpoint retries, shared cancellation and disposal of earlier replies |
| [WinFsp SDK staging](../../tools/ci/prepare_winfsp_sdk.ps1) | `820dcd2bdcdb80724d98b517843e11f9199e303c` | 1–226 | Pinned MSI identity, read-only cabinet extraction, exclusive copies and component provenance |
| [Actions diagnostics](../../tools/ci/workflow_diagnostics.py) | `f62a3c2172da5b112080216caf482b8b70ed05ad` | 1–144 | Bounded source-bound workflow, job and annotation observations |
| [Disposable SDK driver fixture](../../tools/ci/provision_disposable_winfsp.ps1) | `4fb2efeeca049010ed675562adc20174ea28d10d` | 1–105 | Hosted-only admission, exact MSI and driver evidence, installer lifetime and result |
| [Writable probe transfer](../../tools/ci/write_probe_artifact.py) | `d1c41a900a31644a58633728e5cbf6c212eb54a6` | 1–170 | Checked build profile, private artifact staging, exact run and payload binding |
| [MSVC sanitizer build binding](../../cmake/WindowsAsanRuntime.cmake) | `9d44b0a1bcb21618245861127a5ae9647ac59012` | 1–82 | Selected compiler and architecture, one staging owner and per-configuration preflight |
| [MSVC sanitizer runtime staging](../../cmake/StageWindowsAsanRuntime.cmake) | `ed312a539358fdbca2a2a1fdd1f4f8a5c4ba4d38` | 1–92 | Verified copy, exclusive preflight publication and readback after staging |
| [Filesystem scope check](../../tools/ci/verify_filesystem_scope.py) | `9c5105792cc838fe7ea026dd795d76ccacd39f3e` | 1–31 | Source, build and executable guards for the removal of the earlier archive prototype |
| [Native store comparison runner](../../tools/ci/compare_native_store.py) | `4279ee4814e4bc11195d8004dab88a845d99c495` | 1–140 | Alternating codec controls, finite stream and process budgets, cross-version data and image identity |
| [AITDCC corpus staging](../../tools/dev/stage_aitdcc2026.py) | `8038908858eb89f376a4b3ac8534b2a84a4f07b6` | 1–62 | Pinned member bytes, ordered split framing and exact fixture digests |
| [AITDCC corpus manifest](../../tools/dev/aitdcc2026-corpus.json) | `ad8b6a0e50c837770dc43bf9e9de1be37bdffe11` | 1–106 | Publisher URLs, member sizes and hashes, frozen training and test partitions |
| [Read-only Windows space evidence](../../tools/ci/verify_windows_space_reports.py) | `409b6b98fada7ddae4db0cc7a71fe21aff8d6ab3` | 1–199 | Strict report schemas, exact selected volume and file observations, remount reconciliation |
| [Windows app workflow](../../.github/workflows/volume-app.yml) | `642535ce1d8164f65be09f3d1d1c9ac1e86708f2` | 1–194 | Portable and Explorer profiles, provider and GUI checks, exact artifacts and driver state observation |
| [Windows bundle stage](../../tools/ci/stage_volume_app.py) | `4283896f68c602167f1cc9c76e7950b6563b5e10` | 1–117 | Exact application and runtime imports, private output, manifests and optional AMD package data |
| [Explorer helper qualification](../../tools/ci/check_explorer_app.py) | `83ae2b20185d1b0bc8c1fa79dd881c58e745c309` | 1–148 | Relocation, exact runtime binding, in-memory callback observations and process retirement |
| [Volume app qualification](../../tools/ci/check_volume_app.py) | `69a25fe092260d445b7a5b0aece7765afd9a6bdd` | 1–108 | Executable imports and format, source notices, exclusive artifacts and source identity |
| [Linux codec build and evidence](../../tools/ci/build_linux_codecs.py) | `f6bb6b87e6d8e302884efee437e9be5a057320ff` | 1–228 | Pinned clean inputs, static build options, toolchain and digest-bound portability |
| [Anchor search fixtures](../../tests/anchor_search_fixture.hpp) | `f8b3b9b955662e7b0a7e55d0bf272b9510b966ff` | 1–245 | Distinguishes alignment, sparse XOR, modular delta and retained prefix behavior |
| [Digest source verification](../../tools/ci/verify_blake3_sources.py) | `5dc9db4e4de457483e2ccc5beea53737e508f493` | 1–28 | Exact publisher tree inventory and reconstruction of the checked answer vectors |
| [Native extent sharing tests](../../tests/test_native_shared_extents.cpp) | `f18c31d64a5b8be3c8289824affe9bc0dc4b19a1` | 1–250 | Coalescing, held readers, private mutation and complete old or new recovery |
| [Inode I/O tests](../../tests/test_native_inode_io.cpp) | `17784ae51b310047cb31c6cfe3cd18e088a91717` | 1–195 | Stable identity, clipped writes, sparse size and independently resumed append |
| [Native lifetime tests](../../tests/test_native_lifetime.cpp) | `7d259d2cdfa39461a7db86aae344154f6395d90f` | 1–381 | Delete intent, detached writes, closed-session completion and fault cohorts |
| [Vendored BLAKE3 manifest](../../third_party/blake3/provenance.json) | `deb3dae87b61a1a7584a2abe1da9f078f4506371` | 1–94 | Publisher tag and commit, compiled source, notices and test vectors |
| [Windows space report tests](../../tools/ci/test_windows_space_reports.py) | `31bc07217ee3ca77597539ba8bfbe4f3eecfaa0b` | 1–110 | Exact typed reports, stable states and retained secondary API observations |
| [Interruption report tests](../../tools/ci/test_store_interruption_reports.py) | `4d7b8b467d80c94ebf6a160fda4e3707bdc0d8fc` | 1–208 | Complete campaign partitions, named barriers, native state and failure geometry |
| [Source archive inventory](../../tools/ci/source_inventory.py) | `4894ce54a501e3aaf909dbffb14685430f91cd6a` | 1–126 | Canonical Git blob reconciliation, ZIP size bound and streamed readback |
| [Source archive tests](../../tools/ci/test_source_inventory.py) | `e94ca39c9d17f830b58854ae5fc9062eeaea9ae2` | 1–111 | Tracked closure, byte-exact archive, duplicate and corruption controls |
| [Staged paged rebuild tests](../../tests/test_staged_paged_rebuild.cpp) | `e207a9fd2cd20a5443ea145d0e11862839c0044e` | 1–511 | Scoped copy I/O, source lease, old history, both failure units and checked roots |
| [Mirrored payload tests](../../tests/test_mirrored_payloads.cpp) | `f7da1283048af3c973e3f04be2cebcfd86537199` | 1–1,095 | Packed record boundaries, repair admission, replica fallback and exact scrub evidence |
| [Compression probe](../../src/compression_probe.cpp) | `c5fa538c0d35ff13ca9cd9f7d781cd69be49add7` | 1–89 | Bounded profile work, exact sample binding and the existing CPU fallback |
| [Compression probe interface](../../include/flitzfs/compression_probe.hpp) | `2a361bb88d3b590b1d06bfe251424bb683401151` | 1–55 | Owned sample, finite observed profiles and CPU policy advice |
| [Compression probe tests](../../tests/test_compression_probe.cpp) | `abade72f12ba8f3dd6a1835aaa8df564acdc0176` | 1–160 | Measured choices, stale input and budget refusal, checked integration |
| [Native LZ4 decode layout and readback](../../src/native_lz4_decode.cpp) | `87d13bf4b229791612cba08b5de6d5a121f3600e` | 1–78 | Fixed bounded frames, guards and verified results |
| [Native LZ4 decode batch interface](../../src/native_lz4_decode.hpp) | `5d39bf68703d1c9dab8633b3d5967703e2a28098` | 1–38 | Checked source and grant ownership, slab size and exact outputs |
| [Shared LZ4 slab layout](../../src/gpu/native_lz4_decode_layout.hpp) | `864afb607b2805c7acfffc9486c7fe69a0d388cb` | 1–80 | Fixed descriptor extents and bounded standalone blocks |
| [LZ4 anchor preparation](../../src/native_group_lz4.cpp) | `b76c17bcf928eb4b7d29b9608e04dec6685ccefd` | 1–105 | Four checked half-extent pairings, bounded range advice and ordering |
| [LZ4 anchor interface](../../src/native_group_lz4.hpp) | `82e3f6a40f38a918ca1f07c242f27088ff8c0057` | 1–20 | Expanded source grant and CPU-verified copy advice |
| [LZ4 read exchange](../../src/native_lz4_decode_wire.cpp) | `eeea7e046cc3fe83a9e341f24059af03dc64d82b` | 1–280 | Exact request and reply identity, bounded dispatch and consumed CPU fallback |
| [LZ4 read exchange interface](../../src/native_lz4_decode_wire.hpp) | `d8627ac92311d158b028800ecfa2054bb66db358` | 1–76 | Owned request and ready decode lifetime, selected metadata and callback binding |
| [Uniform LZ4 wire](../../src/uniform_lz4_wire.cpp) | `c8933023dd73a56083c9ec471814550e72ab32be` | 1–268 | Immutable request ownership, exact channel extents, candidate comparison and readback verification |
| [Uniform LZ4 wire interface](../../include/flitzfs/uniform_lz4_wire.hpp) | `e80b4f92629af46852b12b8e8092b96a97687aa3` | 1–72 | Prepared batch ownership, shared transport capacity and complete checked reply |
| [Legacy LZ4 slab](../../src/gpu_lz4_slab.cpp) | `7d9b5eadfdcf781145f46a5f0c1f92cd268f4a25` | 1–89 | Canonical upload, protected byte comparison and independently decoded candidate copies |
| [Legacy LZ4 slab interface](../../include/flitzfs/gpu_lz4_slab.hpp) | `707d0a4e371d98850fe79124d070c4f81a51fe24` | 1–19 | Exact admitted buffer and complete readback ownership |
| [Uniform LZ4 batches](../../src/uniform_lz4_batch.cpp) | `1ecd8e141838c6ae7ffd8907f085469e532d517f` | 1–152 | Complete-request admission, per-member verification, combined digest and request binding |
| [Uniform LZ4 batch interface](../../include/flitzfs/uniform_lz4_batch.hpp) | `7045ee6ad1fa2d1c59114956bd9e471c8cfc90fd` | 1–80 | Bounded submission order, owned input, and verified result views |
| [Uniform LZ4 slab layout](../../include/flitzfs/gpu_lz4_uniform.hpp) | `fa3f1fe0f5ce75b316d33474693ab7e09e6ab209` | 1–90 | Canonical alignment, checked sizes, host and device layout symmetry |
| [Uniform LZ4 sweep](../../include/flitzfs/uniform_lz4_sweep.hpp) | `ae81f3ce908a473c254157eeed5ebcc146e04e40` | 1–88 | Funded serial quantum selection and all-or-nothing verified delivery |
| [Uniform LZ4 wire tests](../../tests/test_uniform_lz4_wire.cpp) | `95fd1e1de795b6d6475779fafde7432a099770e2` | 1–135 | Move lifetime, exact request and reply byte counts and modeled slab readback |
| [Uniform LZ4 sweep tests](../../tests/test_uniform_lz4_sweep.cpp) | `1a61b38ffb34af3f0a70051f69061d3a2c87f1be` | 1–178 | Complete member boundaries, withheld partial results and measured geometry controls |
| [Legacy LZ4 slab tests](../../tests/test_gpu_lz4_slab.cpp) | `f9ec78558f71617a86777379066fdbb5e3be8cff` | 1–184 | Exact initialization, pointer fixture, independent CPU candidate ownership and geometry limits |
| [Uniform LZ4 window planner](../../src/gpu_lz4_window.cpp) | `7fffc83f15a627cf12e862172bea268090789e87` | 1–133 | Live headroom, bounded search, complete measured launch geometry and resource grants |
| [Uniform LZ4 window interface](../../include/flitzfs/gpu_lz4_window.hpp) | `bb38eb5351ce75bd8f60b052a266c3db799a57a7` | 1–58 | Configuration-qualified measured costs and separate device and host envelopes |
| [Uniform LZ4 window tests](../../tests/test_gpu_lz4_window.cpp) | `d7eb76ff509d632015860d82ac139e02f0565a57` | 1–262 | Exact field layout, partial chunks, launch geometry, memory pressure and elapsed cost |
| [Independent LZ4 verification](../../src/gpu_lz4_verify.cpp) | `b3c4fb7c9c486cab503b7e7665a2bb3684ffb8ed` | 1–47 | Bounded disjoint output, decoded length and immutable byte comparison |
| [LZ4 verification interface](../../include/flitzfs/gpu_lz4_verify.hpp) | `ed67ce5c5703371d73f4b28f23c648f162685344` | 1–13 | Private scratch ownership and optional decoder result states |
| [Independent LZ4 verification tests](../../tests/test_gpu_lz4_verify.cpp) | `da89b9b3391da50bc33e5e4c32c3499c9fd90fab` | 1–119 | Boundary blocks, exact scratch ownership and built-in fallback expectations |
| [Read-only catalog](../../src/catalog.cpp) | `e1d4185f4d10d104236ae4d87b4501e65f7986f7` | 1–165 | Canonical names, directory ownership, typed errors, and per-reader locking |
| [Read-only catalog interface](../../include/flitzfs/catalog.hpp) | `ac3b619e4a4662fed5374ac446de921d7d768ec4` | 1–71 | Immutable in-memory namespace and bounded file-handle and index ownership |
| [Catalog diagnostic types](../../include/flitzfs/catalog_error.hpp) | `85ed844cc3519eb4cda757e3e66634831493686e` | 1–14 | Typed path, lookup, node-kind and resource errors |
| [Catalog manifest](../../src/catalog_manifest.cpp) | `5b0b7565beff34832ab8f1bc9766fb4ec782429a` | 1–101 | Bounded framing, filename admission and exact sibling resolution |
| [Catalog manifest interface](../../include/flitzfs/catalog_manifest.hpp) | `aa7cf4d563aabe20c5cfb5d79eb7a7d9784bd7c1` | 1–20 | Strict bounded text codec and ordinary sibling-file ownership |
| [Read-only mount plan](../../src/mount_plan.cpp) | `4f9c7e5840828a2eeb46f98cdd27d290b66bcacc` | 1–25 | Lexical absolute directory, lifetime and consent validation |
| [Mount plan interface](../../include/flitzfs/mount_plan.hpp) | `3bf401c84bba1c24d24dd0b58d83395e18f9fbf6` | 1–21 | Portable plan data and dispatcher budget |
| [Directory ordering](../../include/flitzfs/directory_order.hpp) | `f852e36e36663cdae549e76da0c452482b22039b` | 1–21 | Special dot-entry position and stable ASCII comparisons |
| [Standalone container](../../src/container.cpp) | `e7f963b22b4d9f59c9a0dfc68584c9b9d2b0d7a5` | 1–372 | Independent frame writing, checked footer and index, private decoded cache and recovery |
| [Standalone container interface](../../include/flitzfs/container.hpp) | `f18867afd22ca7c8e34787c5d65eb93bd499e598` | 1–92 | Version-one chunk framing limits and explicit reader ownership |
| [Read-only catalog tests](../../tests/test_catalog.cpp) | `cd60da4518f107308e212816aec0bd83a5d6a8c8` | 1–201 | Case and directory behavior, concurrent reads, budget admission and payload verification |
| [Catalog manifest tests](../../tests/test_catalog_manifest.cpp) | `95ee39d68825357d1edd1e81da5cd71c4ad7e108` | 1–122 | Terminal framing, canonical round trips, complete namespace and sibling ownership |
| [Read-only mount plan tests](../../tests/test_mount_plan.cpp) | `fd26531721d42c8c277184cfc80107d523d04041` | 1–42 | Ordinary lexical admission, explicit configuration and path boundary cases |
| [Standalone container tests](../../tests/test_container.cpp) | `02aa17b4114ddeb9813cd37606ffe9c42e084b72` | 1–404 | Byte-identical historical encoding, cold reopen, bounded ranges and recovery checks |
| [Read-only projection](../../src/projection.cpp) | `10a01a764ab0353f61b2d981e61ffee49ea3cf06` | 1–156 | Backend dispatch, range clipping and serialized native snapshot ownership |
| [Read-only projection interface](../../include/flitzfs/projection.hpp) | `3dab748bdcfd2c1ed353c173cc4380d68501565d` | 1–61 | CPU-verifiable catalog, pinned image and selected volume access |
| [Read-only projection tests](../../tests/test_projection.cpp) | `ce4d430c05b8452138dfb63ff90a7a9c05bb0726` | 1–102 | Case-insensitive path and short read behavior through virtual Windows names |
| [GPU recovery state machine](../../src/gpu_recovery.cpp) | `f2314d2b2d215713d8c67f3fefc908419aacf040` | 1–178 | Qualified binding, evidence hysteresis, worker retirement and independent CPU fallback |
| [GPU recovery interface](../../include/flitzfs/gpu_recovery.hpp) | `4a248ab94578465b6a8c9cb257b7c0a19212bb9e` | 1–109 | Ticket ownership, resource evidence and bounded configuration quarantine |
| [GPU recovery state tests](../../tests/test_gpu_recovery.cpp) | `215b04b834afe29a111a9e7361f6319c4dc55505` | 1–299 | Independent observations, rollback, outstanding tickets and exact CPU fallback |
| [Experimental extent decoder](../../src/extent_codec.cpp) | `1e35a07831ad08a5ec0e10de804b2805a439fb6c` | 1–230 | Segment tables, bounded transforms and independent optional LZ4 stages |
| [Extent decoder interface](../../src/extent_codec.hpp) | `88b9d21697091251fa63c95df8bb4c54891dc615` | 1–25 | Borrowed disjoint blocks and bounded private intermediate storage |
| [Native group maintenance](../../src/native_maintenance.cpp) | `4290fc8239c854ca47ae73c6af511111205c75fd` | 1–1,754 | Candidate and copy lifetimes, bounded ranking, live binding, publication and duty accounting |
| [Native maintenance interface](../../include/flitzfs/native_maintenance.hpp) | `6cd228bc2a70daea1633da9318a1f9a2f248a94f` | 1–83 | Observation bounds, progress and advisory ownership contract |
| [Maintenance session binding](../../src/native_maintenance_source.hpp) | `869f81451842665a1481a0c00cdd1125cac3fafd` | 1–76 | Weak writer ownership, verified relocation and advisory reclaimer state |
| [Process budget and command encoding](../../src/process_budget.cpp) | `6aad50d29389d0abcb8dffcdc0634c80e40e36bb` | 1–56 | Adaptive memory arithmetic and CRT command string bounds |
| [Process budget interface](../../include/flitzfs/process_budget.hpp) | `4fa3c1b96d5c177941f6d6fb571dae4c6c78d2b8` | 1–33 | Fixed fixture and measured headroom-based budgets |
| [Process budget tests](../../tests/test_process_budget.cpp) | `8e06908b5f2a0c9463397139a6219380f5c837eb` | 1–86 | Exact resource arithmetic and ordinary CRT quoting |
| [Base worker wire](../../src/worker_wire.cpp) | `33f29baac68e6ec62d5c2cf005936d8e48f0f8e9` | 1–120 | Bounded request assembly, typed task framing and independent CPU result comparison |
| [Base worker wire interface](../../include/flitzfs/worker_wire.hpp) | `44968ad3d6b68116b4803b95ce42f8eeb296fecb` | 1–50 | Immutable request ownership and typed bounded exchange |
| [Read-only WinFsp callbacks](../../src/windows/winfsp_readonly.cpp) | `fb5c5f368b9e9c542c805591dff346419c6e1289` | 1–416 | Bounded preview tree, file-context ownership, path status and verified read delivery |
| [Read-only WinFsp adapter interface](../../src/windows/winfsp_readonly.hpp) | `8b279fff735a0c5b2663f834460c414a1c0cb2b6` | 1–36 | Explicit SDK binding, callback retirement and preview handle budget |
| [WinFsp sessions](../../src/windows/winfsp_session.cpp) | `20495d64e99ab362dcac15ce4782dab987123a0b` | 1–215 | Explicit provider calls, dispatcher start and stop order, and retired state |
| [WinFsp lifecycle interface](../../src/windows/winfsp_session.hpp) | `c10e86749a406d8e4b8eefb6e8231711d25ce5f4` | 1–123 | Ordinary and writable session authority, supplied provider and ownership flags |
| [Native Cleanup bridge](../../src/windows/native_cleanup.cpp) | `a77e2f850754182b6b529cb7ebb33cc2238715d2` | 1–51 | Declared filesystem effects, clock admission and separate context lifetime |
| [Native Cleanup interface](../../src/windows/native_cleanup.hpp) | `e48d06ffc23e94ef7078b49648a99a5bda2d0fe0` | 1–20 | Nonthrowing result and offlining contract for the void SDK callback |
| [Native Close bridge](../../src/windows/native_close.cpp) | `b18675dc1dd25ed3d4ba5bf332d389f15666b5e4` | 1–7 | Retires the checked session handle or reports a fenced engine |
| [Native Close interface](../../src/windows/native_close.hpp) | `7ac0191d68284880642428ea281f5acf6d2e2e40` | 1–9 | Serialized checked context retirement and supervisor notification |
| [WinFsp callback origin](../../src/windows/winfsp_origin.hpp) | `b95cf29f781341d7c4a8f061fe39f141bdfffcae` | 1–30 | Supplied SDK query and owned-process callback handling |
| [WinFsp read delivery counters](../../src/windows/winfsp_read_delivery.hpp) | `ce9e79287ff3a4552c795285aada5883efa6c946` | 1–13 | Published, used and still available data by CPU or AMD path |
| [Native Windows file information](../../src/windows/native_file_info.cpp) | `ee104629f975e8db899ecb2e830d1bc38e6e0a41` | 1–163 | Exact SDK ABI fields, allocation profile, committed write receipt and flush ordering |
| [Windows file information interface](../../src/windows/native_file_info.hpp) | `a2a217366f8220163979ab018ac59cb0c02b5822` | 1–39 | Mode-specific limits and nonthrowing callback storage translation |
| [Native callback status translation](../../src/windows/native_windows_boundary.hpp) | `f2d4549e6dc315dc65c77602ba421c87492564a2` | 1–39 | Typed session/storage errors, fencing and NTSTATUS response |
| [WinFsp memory volume](../../src/windows/winfsp_memory_volume.cpp) | `e9e8823dcfba10db737cb3c8a88c07cb69a70495` | 1–76 | Controller and backing ownership, checked remount, and retired read-only sealing |
| [WinFsp memory volume interface](../../src/windows/winfsp_memory_volume.hpp) | `c4d94eb8a4815f680b4268fd27a683668a54aba2` | 1–41 | Retained RAM backing and explicit retirement or restart |
| [Windows maintenance observations](../../src/windows/maintenance_host.cpp) | `84f1fbbd712f11784897e5462a3ac49ef1cd9254` | 1–177 | Topology-aware CPU counters, capture freshness, memory headroom and background priority |
| [Windows maintenance host interface](../../src/windows/maintenance_host.hpp) | `c85318b92d171640726f10403c0547561dbcc519` | 1–88 | Measured follow-up budget, sampling cadence and owner-scoped priority |
| [Windows locked memory backing](../../src/windows/memory_volume.cpp) | `a0b9f9ead8d4e71860eb02023455a2e8b8c9ecef` | 1–309 | Exclusive domain lease, actual residency and bounded private-store retirement |
| [Memory backing interface](../../src/windows/memory_volume.hpp) | `aa45b443aa288242db74c8013508933d8fefd766` | 1–54 | Shared provider accounting, read lease and sealed writer admission |
| [Memory volume construction and reclamation](../../src/windows/memory_volume_factory.cpp) | `a1dcad7c6337cb53f372f6b6b5090c1e645f76e4` | 1–316 | Checked RAM layout, funded side catalogs, staged selection and retirement |
| [Memory volume factory interface](../../src/windows/memory_volume_factory.hpp) | `4b379bf3e97b59bc3e986d2fa124b679359431af` | 1–73 | Provider ownership, checked lookup, alternate selection and seal workflow |
| [WinFsp volume controller](../../src/windows/winfsp_controller.cpp) | `6a8d59718c54adfbbedbbea7163c52541cde5298` | 1–1,288 | Owned lifecycle thread, checked wakeups, finite maintenance grants and retired worker evidence |
| [WinFsp volume controller interface](../../src/windows/winfsp_controller.hpp) | `f7492174973c9197351556495f92284ac6636685` | 1–94 | Session state, qualified offers and observed provider work |
| [Verified GPU batch implementation](../../src/gpu_batch.cpp) | `1d93d84c9b3b267607ce71e06665bb2ca208469d` | 1–180 | Immutable input preparation, disjoint ranges, CPU reference and exact completion binding |
| [Verified GPU batch interface](../../include/flitzfs/gpu_batch.hpp) | `5740606af6378f903f9e69422929d39f610d9cf9` | 1–115 | Checked views, execution replies and bounded caller ownership |
| [Native advisory capture](../../src/native_capture.hpp) | `046482c6c8a2acc0a5a6be72a001e4d436d33209` | 1–63 | Read lifetime and bounded selected snapshot work |
| [GPU task protocol](../../include/flitzfs/gpu_protocol.hpp) | `eb05a21c86623b19bacf4008c6c7b78b6e3bcb66` | 1–20 | Fixed limits, operation tags and bounded completion statuses |
| [GPU request identity](../../src/gpu_request_id.hpp) | `da5b6176eee93cfcf07ccaca39974090ab2f34c7` | 1–7 | Atomic monotonic request identity across advisory operations |
| [LZ4 worker wire implementation](../../src/lz4_worker_wire.cpp) | `c19617492a91f0a229fbdbd5a690d1fc999faf9f` | 1–199 | Canonical bytes, bounded preparation, source-bound replies and independent CPU verification |
| [LZ4 worker wire interface](../../include/flitzfs/lz4_worker_wire.hpp) | `56960b7f45aa043e6528f4ab3d2b843a902e982c` | 1–55 | Immutable and move-aware prepared batches and execution bindings |
| [GPU LZ4 device geometry](../../include/flitzfs/gpu_lz4_layout.hpp) | `ac4402b3f434a4574c7b3a47e8186b6fbc231301` | 1–81 | Checked aligned segments, worst-case output and explicit per-batch scratch cap |
| [LZ4 wire tests](../../tests/test_lz4_worker_wire.cpp) | `71855c1ae1e3816936c62a387c7e83b3caae4f47` | 1–198 | Independent frame builder, exact owned data, codec availability and record limits |
| [General worker wire tests](../../tests/test_worker_wire.cpp) | `23a52f9ac68d8370639cf02a9c1e3ba6c6193668` | 1–122 | Independent CPU execution, canonical transport and bounded completion rejection |
| [Windows native read worker](../../src/windows/native_lz4_read_worker.cpp) | `f2a4d25808985c1581835fd93d98c65948bbe7f5` | 1–572 | Bounded observations, private worker flight, retirement and range-checked delivery |
| [Windows native read worker interface](../../src/windows/native_lz4_read_worker.hpp) | `2fada43e8aadda27fe10bc3951b6bac1720421df` | 1–130 | Fixed profile, readiness timing, advisory status and controller ownership |
| [WinFsp writable adapter](../../src/windows/winfsp_native.cpp) | `9c8709974baebed20f7773f09dfed278672438b4` | 1–2,137 | Callback buffers and contexts, recovery admission, storage accounting and verified prefetch |
| [WinFsp writable adapter interface](../../src/windows/winfsp_native.hpp) | `9f9a796c53be026f5efa3f1f17d86d47948da2d2` | 1–278 | Explicit provider composition, mounted callback contracts and checked readiness |
| [WinFsp read-only lifecycle tests](../../tests/test_winfsp_session.cpp) | `302c6a8fc39152a8248e3e8597dcf3d4c2e64b74` | 1–267 | Provider refusal, callback lifetime, independent readback and ordered rollback |
| [WinFsp writable lifecycle tests](../../tests/test_winfsp_native_session.cpp) | `077a47bea270abd87694b13edf659948c88f05a8` | 1–268 | Context retirement, missing confirmation, failed cleanup and foreground contention |
| [Windows deferred write service](../../src/windows/native_deferred_write.cpp) | `1515f3a0ab23cbafe48db995377b81d56e3996f5` | 1–516 | Owned request and response, bounded preparation, CPU fallback, and retirement |
| [Windows deferred write interface](../../src/windows/native_deferred_write.hpp) | `2136bb5e47a3caf74bb29c641ac4de39a59da656` | 1–146 | Transport ownership, measured grants, result reporting and pending state |
| [Windows verified uniform writes](../../src/windows/native_uniform_write.cpp) | `8cd6d96c297e0c027964179b2fe8391e7a5af323` | 1–246 | Immutable ownership, exact route admission, whole-write CPU fallback and publication result |
| [Windows uniform write interface](../../src/windows/native_uniform_write.hpp) | `6a56712297b982a85b7c2ead45a31759ef7a9933` | 1–122 | Prepared dispatch binding, retained operation and checked completion receipt |
| [AMD write qualification](../../src/windows/native_amd_write_policy.cpp) | `ecaedff69f341fb6b623b9581b448e07e7c7b0f2` | 1–613 | Fixed-shape CPU and device comparisons, backed CPU replay and bounded exchange |
| [AMD write qualification interface](../../src/windows/native_amd_write_policy.hpp) | `1870ae24d8b6f61b3a71db9cb50f693e954a436d` | 1–125 | Measured route and work grants, group replay and ordered burst boundaries |
| [Anchor matching interface](../../include/flitzfs/gpu_anchor_match.hpp) | `acb5cad0d83c8e8a92ad6541bb5b64d7034556f5` | 1–263 | Fixed transfer units, sparse arena sizing and bytewise source matches |
| [Anchor matching CPU tests](../../tests/test_gpu_anchor_match.cpp) | `c48018877f269ff972706b556cf67a62c659349d` | 1–861 | Canonical sweep and arena bytes, independent reconstruction and verified size refusals |
| [Dense RAM file model](../../tests/dense_file_fixture.hpp) | `fb5557f4d4f3fdd22138098db5806e8cf8248acf` | 1–76 | Checked write admission, durable clones and owned tail shortening |
| [Digest dispatch test wrapper](../../tests/blake3_masked_dispatch.c) | `c82b7c87febbf9bb08e14b8cc3d32298c7b25f3f` | 1–20 | Exact publisher dispatcher compiled in the fixture, with host feature masking |
| [Digest dispatch parity](../../tests/test_digest_dispatch.cpp) | `ea5008f68b0decd250ec9224176dd98308a02876` | 1–218 | Publisher vectors, guarded addresses and concurrent first use |
| [HIP kernel entry points](../../src/gpu/decode_kernel.hip) | `167f132f8f165083333c873a2b814c1d806afb4c` | 1–631 | Ordered shared scratch, lane bounds, arena reservations and typed bindings |
| [Independent decode task](../../src/gpu/decode_kernel.hpp) | `7abf94912c27e582762040a855d8920bcddff2cb` | 1–116 | Subtraction-first ranges, segment tables and exact output spans |
| [Decode kernel API](../../include/flitzfs/gpu_kernel_api.hpp) | `8697e665270a3fcda97a0393d32fd23967f37e69` | 1–37 | Typed in-process entry, task size and explicit batch limits |
| [Match kernel API](../../include/flitzfs/gpu_match_kernel_api.hpp) | `d8e13ab08f9e3b6ced4770bcafe5a76a1d3d7a67` | 1–23 | Input and lane geometry, typed search and strict ABI compatibility |
| [Anchor kernel APIs](../../include/flitzfs/gpu_anchor_kernel_api.hpp) | `d0a89968e6e12380f91874195eef8045cc9b69c1` | 1–76 | Distinct fixed, window, arena and reference pricing contracts |
| [Compile-only ROCm module](../../tests/rocm_compile/kernel_module.cpp) | `66a175dc0443962f957a395f333d71b2bf505d06` | 1–180 | Immutable source-bound tables and typed SDK host stubs |
| [Native decode kernels](../../src/gpu/native_lz4_decode.hip) | `b6d8bc320ff68287355591bd5e338b6546167054` | 1–74 | Wave shape, checked slab layout, group tiles and completion markers |
| [Shared group decode](../../src/gpu/native_group_decode.hpp) | `1e3c62b6ccea00918bb8bab226b29db953568d20` | 1–167 | Independent tiled XOR and modular reconstruction with bounded descriptors |
| [Native LZ4 kernel interface](../../src/gpu/native_lz4_decode_api.hpp) | `c03266c30ea2edf5052880f54dc73242b04959e0` | 1–18 | Versioned layout and record sizes with typed wave entries |
| [CPU GPU-batch contracts](../../tests/test_gpu_batch.cpp) | `4a42c022b4f0db7caa7d3c61da48fd2dd44f3c01` | 1–255 | Independent CPU output, admission transitions and finite buffer accounting |
| [HIP decode and anchor worker](../../src/windows/hip_decode_worker.cpp) | `7ebbbd132d12335323058d86072e2e07296b4ec7` | 1–589 | Owned stream work, exact adapter and buffers, CPU validation and retirement |
| [Windows display readiness](../../src/windows/gpu_device_readiness.cpp) | `d7eae03bf82fe9b31edb3527b01a58b56e050214` | 1–116 | Present AMD instance and exact PCI binding, complete enumeration and fail-closed devnode status |
| [Windows display readiness interface](../../src/windows/gpu_device_readiness.hpp) | `bc695d0eabf4a5b2f469f139a1bdc1e420e0820b` | 1–34 | Four observation states, full PCI signature matching and duplicate-card readiness |
| [Windows GPU engine sampling](../../src/windows/gpu_engine_activity.cpp) | `d48cf445bfeb37d86e672d94f2eb100e0d00b26b` | 1–180 | Engine-instance parsing, per-adapter aggregation, memory allowance and bounded counter freshness |
| [Windows GPU engine interface](../../src/windows/gpu_engine_activity.hpp) | `a1c7c50227e1f80bbd29bb35798a662e96de68e2` | 1–57 | Immutable samples, scheduling reserve calculation and owner-thread telemetry |
| [Windows GPU budget tests](../../tests/test_windows_gpu_budget.cpp) | `681cad1e775545d9ca09a6c0c6b6cac94223aafd` | 1–236 | CPU fixtures for adapter matching and admission, with separate read-only DXGI and PDH measurements |
| [Windows GPU topology](../../src/windows/gpu_topology.cpp) | `d103ae4534e1ed1276ece5e973a371b80f39dc6c` | 1–224 | Adapter identity, system D3D12 module provenance, budget observation, topology checks and terminal retirement |
| [Windows GPU topology interface](../../src/windows/gpu_topology.hpp) | `7c6abda40b8c2a3283ac30163ea0de90789a5167` | 1–58 | One-thread sampling, precise terminal phases and a separate software fixture |
| [HIP identity wire](../../src/windows/hip_identity_wire.hpp) | `492b9775da0acaadcd9d187b9f08c931b5a22cab` | 1–78 | Fixed identity frames, exact request and ordinal binding, and distinct request and observation constraints |
| [HIP route binding](../../src/windows/hip_route_binding.hpp) | `1a2b92a23684081309bb7e5806c8352107ce3f92` | 1–49 | Exact runtime, helper, configuration, node and device pin certificate scoped to one role |
| [Windows GPU topology tests](../../tests/test_gpu_topology.cpp) | `754918eb1403f1be05c6b3820b8d5e00fe6ebd0f` | 1–41 | CPU-only identity, topology, phase, error and software refusal matrix |
| [HIP LZ4 compression worker](../../src/windows/hip_lz4_compute.cpp) | `904c29c368f78aaa77ab03cb0e71d968556f690f` | 1–50 | Worker job membership, live memory admission and exact architecture/runtime binding |
| [HIP LZ4 compression implementation](../../src/windows/hip_lz4_compute.hpp) | `23fe97034f9742d7a54d50ff862fb0d1afaa214a` | 1–202 | Typed launch admission, bounded coverage, complete CPU verification and confirmed resource retirement |
| [HIP system module verification](../../src/windows/hip_module_verification.cpp) | `352246d47b85cb6dff5d7c1aca30b88871fbe390` | 1–138 | Bounded system module identification, cached trust lifecycle and SHA-256 over the pinned file |
| [HIP module verification interface](../../src/windows/hip_module_verification.hpp) | `4632e029720b1b942faa9342070001a318980686` | 1–70 | Directory and file handle ownership, typed trust tests and metadata-only observation |
| [HIP system module probe](../../tests/rocm_compile/system_module_probe.cpp) | `7db6aa60d1e5fa6d83bfb7daec9a37799bec2f98` | 1–115 | Trust callback status, signed metadata, exact digest, handle lifetime and no subject execution |
| [HIP route discovery](../../src/windows/hip_route_discovery.cpp) | `5c990b6f41160f303727c9c37d04b97655d0d5c9` | 1–662 | Device and package admission, verified helper lifetime, bounded identity transport and rediscovery conditions |
| [HIP route discovery interface](../../src/windows/hip_route_discovery.hpp) | `967dc1f2f5214b6b96e8f5547530970f2c5d5117` | 1–127 | Role-specific profiles, exact configuration and resource proof, input observations and cancellation |
| [HIP route probe](../../tests/win_hip_route_probe.cpp) | `2c282fc33ce2fd7dc3e93baab92c2cbebc655348` | 1–232 | Pressure-recovery oracle, cancellation and request refusals, controlled device observation modes |
| [HIP uniform and native decode workers](../../src/windows/hip_uniform_lz4_compute.cpp) | `2c6a0276ee8c2aadcec1f1672b9758337e320be6` | 1–375 | Job limits, same-device admission, readback banks, grouped decode and retirement |
| [HIP uniform device interface](../../src/windows/hip_uniform_lz4_compute.hpp) | `9ddb959c65006339f7ba1e1c6587e53f2a850685` | 1–172 | Typed dispatch geometry, per-quantum grants, independent verification and phase accounting |
| [HIP reusable sweep](../../src/windows/hip_uniform_lz4_reuse.hpp) | `8da2baaef8efd076bf89b1cc2af0416fcee816b8` | 1–255 | Canonical peak slab, exact guard lifetime, scoped event timings and bounded short continuation |
| [HIP worker entry point](../../src/windows/hip_worker_main.cpp) | `b1a52b32aaf911fee6400d3fe241fe40b0f80ff4` | 1–1,029 | Job and channel admission, exact module and ABI binding, prepared continuation and result publication after retirement |
| [Native anchor launch interface](../../src/windows/native_anchor_launch.hpp) | `faee73871da623cef6c087205d646e447b4856eb` | 1–42 | Complete-group planning, calibrated geometry and measured launch limits |
| [Native anchor controller interface](../../src/windows/native_anchor_search.hpp) | `e697c80858d9ba5b7581c261481f5e621507a58b` | 1–122 | Owned routes, pending and verified work, and incident-specific recovery proof |
| [Native anchor controller](../../src/windows/native_anchor_search.cpp) | `64bdc46ef0dd2aaa6ba6cffdf6060412d263bc4b` | 1–764 | Funded batch selection, foreground yield, idle verification, exact retirement and relearning after rebind |
| [HIP uniform profile wire](../../src/windows/uniform_lz4_profile.hpp) | `feda68b665caa8ec2c244a727f3cf11c6acae614` | 1–81 | Bounded trace, full input/device binding and ordinary verified reply |
| [HIP sweep profile wire](../../src/windows/uniform_lz4_sweep_profile.hpp) | `e66a382dac043b0302ca34e7d4e25a201dd47f60` | 1–131 | Verified sweep geometry, aggregate and timeline framing, exact wall-time calculus |
| [HIP sweep trace](../../src/windows/uniform_lz4_sweep_trace.hpp) | `6e669a8df1e2d439443fd19dd66a9fe7d6524d8c` | 1–106 | Ordered per-quantum phase measurement and sticky clock or state errors |
| [Windows uniform worker controller](../../src/windows/uniform_lz4_worker_controller.cpp) | `e463d8a933f8ea509b3c2054b725edba8e7ed9d1` | 1–219 | Complete process and host budgeting, CPU fallback, post-verification admission and eventual retirement |
| [Windows uniform worker interface](../../src/windows/uniform_lz4_worker_controller.hpp) | `82e326231b80135f82596c4b4ad1bd25a08b459e` | 1–85 | One retiring request, bounded replacement ownership and separate verification, acceptance and retirement |
| [HIP worker compute interface](../../src/windows/hip_decode_worker.hpp) | `a15dd2a7fcba34db622aa5189298a1e2497bb06a` | 1–34 | Borrowed qualified modules, explicit resource inputs and reply ownership |
| [HIP resource retirement](../../src/windows/hip_device_resources.hpp) | `dd9a11b523f14e56271cc858f1ac2aba3a231a88` | 1–41 | Stream and four device buffers, sticky termination evidence |
| [Typed HIP runtime calls](../../src/windows/hip_api.hpp) | `af558c3708b02f0bb051427b62da9f83269b01cc` | 1–162 | Versioned properties, exact adapter/node proof and optional stream priorities |
| [Worker memory policy](../../src/windows/hip_worker_budget.hpp) | `2cb297ed0c1a3d143d5c400114f0367939091449` | 1–85 | Immediate bounds, original-baseline transitions and one age-only renewal |
| [Anchor phase receipt](../../src/windows/anchor_batch_profile.hpp) | `e558ce6efffda3b79ddb34792a01777d9d593c2c` | 1–128 | Exact transfer binding, setup timing and readback accounting |
| [Memory observation frame](../../src/windows/hip_memory_wire.hpp) | `6550037c349037a4468d8bc17f8d9722490a7fd5` | 1–105 | Exact request and adapter binding, phase flags and finite observation records |
| [Worker phase recording](../../src/windows/hip_phase_profile.hpp) | `95289d5a89f7ee0b2a4edbe85bf083f5130d47e9` | 1–216 | Ordered and cumulative serial timing, poisoned partial state and bound frames |
| [Memory observation tests](../../tests/test_hip_memory_wire.cpp) | `ab0aee3c1865f31ebe6ea1a97d09023e2430b828` | 1–98 | Golden frame, outcome flags, exact bindings and separate protocol oracles |
| [Worker phase tests](../../tests/test_hip_phase_profile.cpp) | `5e40a33f26c8cfb0f1c240451a3d567e2ae663ec` | 1–284 | Serial clocks, cumulative windows, packed readback and phase binding |
| [Worker memory policy tests](../../tests/test_hip_worker_budget.cpp) | `afe1a68e7371efa9391b568fdc38a914dcc244f5` | 1–139 | Freshness, prior observation ownership and typed bounded refusal |
| [Worker exit contract](../../src/windows/hip_worker_exit.hpp) | `70a387f9b7fbf961b668edd08a2c9af056191eae` | 1–105 | Typed stages and stable category encoding across process ownership |
| [Prepared match search](../../src/gpu_match.cpp) | `84a5f9ab4022b93f02b7758dbb9649a189d8ab45` | 1–76 | Owned input, position-sorted predecessor lookup and exact checked proposals |
| [Prepared match interface](../../include/flitzfs/gpu_match.hpp) | `0e842fd2919701cdf7ad2b99dc7cdcec57295a7a` | 1–27 | Input-only transport and explicit CPU index ownership |
| [Match slab layout](../../include/flitzfs/gpu_match_layout.hpp) | `0a73628dbf11943653b3837e3a74208c01edf05d` | 1–39 | Exact aligned offsets, initialized result markers and bounded upload |
| [Match search protocol](../../include/flitzfs/gpu_match_protocol.hpp) | `558b0178bb6f3238439f29f0ac8c763cfd1d1dc8` | 1–67 | Backward predecessor traversal and fixed candidate and comparison effort |
| [Shared-base advice transport](../../src/native_group_anchor.cpp) | `a892fae360e7710104f40db1dbe8c6330df19526` | 1–806 | Checked ownership and launch accounting, exact source comparison and validated arena bodies |
| [Shared-base advice interface](../../src/native_group_anchor.hpp) | `c69ca5b9185eb860a90e41ff5d495277715e258c` | 1–162 | Owned immutable snapshots, scoped result views and explicit transfer plans |
| [Anchor sweep phase record](../../src/windows/anchor_sweep_profile.hpp) | `38c7896c4920c076cfa808af88d439d5cb3f7720` | 1–62 | Bound scope, validated fixed metadata and exact launch budget |
| [Match request and result transport](../../src/match_worker_wire.cpp) | `1c5e77c6e881b2ab63c2a0ede8852d91805afde3` | 1–98 | Exact headers, verification against owned input and independent worker indexing |
| [Match transport interface](../../include/flitzfs/match_worker_wire.hpp) | `3cfc4f377f8d2d7bf6ae2406b8c8e3ece4cd65e1` | 1–20 | Distinct request and reply fields with shared bounded channel limits |
| [CPU match transport tests](../../tests/test_gpu_match.cpp) | `5933e05888d831f96daa3cbf8b773c6a1a8669fa` | 1–155 | Independent index oracle, exact frame bytes and checked lane proposals |
| [Match worker ownership](../../src/windows/gpu_match_worker_controller.cpp) | `af0e3dc1ad8b3a91f8755b8f6f98958cf7db4686` | 1–137 | CPU choice, late result verification and confirmed retirement before reusing a ticket |
| [Match worker controller interface](../../src/windows/gpu_match_worker_controller.hpp) | `ccce9c58a720ca748fd50892dea0c758d7be9254` | 1–49 | One active span owner, bounded deadline and explicit cancellation |
| [Match layout tests](../../tests/test_gpu_match_layout.cpp) | `82e6a9ae091c104cf5359f853a579d61853c31e8` | 1–75 | Every input size, independent upload pages and exact CPU reads and writes |
| [Match recovery tests](../../tests/test_gpu_match_recovery.cpp) | `6a859cf6977b4b55982851eff567459b7b1f660b` | 1–57 | Shared ticket, qualified telemetry and confirmed retirement |
| [Build-tool provisioning tests](../../tools/ci/test_hosted_tools.py) | `cd10d08f6ccc43e85f2431eff5666d32fb7803b2` | 1–113 | Publisher identity, archive scopes, decoder windows and exclusive output controls |
| [CPU input admission tests](../../tests/test_admission.cpp) | `ff614dbaa76b8dc7b83610bacd876edc33855afd` | 1–100 | Exact archive budgets, ordinary paths and typed projection controls |
| [Volume selector tests](../../tests/test_volume_head.cpp) | `c15a84b67fc27fb446e028c486a1aa6de4b549d3` | 1–432 | Authority, pinned history, five compact geometries, interrupted publication and independent continued writes |
| [Sparse volume RAM fixture](../../tests/volume_range_fixture.hpp) | `55d71d28a5159ee6f61de26f8a1c65e1b4b21a0f` | 1–87 | Independent modeled allocation, replay and owned range retirement |
| [Ordinary object-store file tests](../../tests/test_object_store_file.cpp) | `668e97108dfcbefe1dd6d6a0de892b0600b1eb8c` | 1–196 | OS lease exclusion, independent compact readback, typed geometry and exclusive output |
| [Local semantic routing](../../tools/dev/semantic_search.py) | `9f0f53adef2914ccc35ec9eee5f3d7cc58c322c1` | 1–200 | Private cache, exact source replay, bounded output and daemon retirement |
| [Paused capture fixture](../../tests/paused_capture_backing.hpp) | `16e9db338e0e3e68f69eb3e864056dad3ea858da` | 1–71 | Separate provider lock and five-second captured-read rendezvous |
| [Protected image tests](../../tests/test_protected_indexed_image.cpp) | `dfab5c263eb4833ea96fdc236ed5ba7dc15b495d` | 1–1,341 | Compact and packed stripe placement, fault cuts, cooperative seal guards and exact CPU readback |
| [LZ4 worker selection](../../src/windows/gpu_lz4_worker_controller.cpp) | `4d9c30c635bf0ae04bef514490f3a29f3d88bfce` | 1–148 | Terminal CPU choice, late verification, immutable owned batch and confirmed retirement |
| [LZ4 worker controller interface](../../src/windows/gpu_lz4_worker_controller.hpp) | `e0d5362ccceefb9b38c60b1be878724f8ff58fdc` | 1–52 | Bound spans, explicit fallback, cancellation and ownership accounting |
| [Advisory state interface](../../include/flitzfs/optimization_state.hpp) | `6afa1b59f27655b98e2c85e7386fc19ce92e65a1` | 1–137 | Rebuildable profile, group samples, durable scrub cursor and independently funded publication |
| [Advisory publication](../../src/optimization_state.cpp) | `8596df7d9b80ca7076106751955ac59fdaada1a6` | 1–609 | Capability decoding, two-peer selection, funded write settlement and verified readback |
| [Advisory publication tests](../../tests/test_optimization_state.cpp) | `436b3808c0921ac2275aa34306e5a5b1e2cce6ae` | 1–724 | Exact slot decoding, all creation, update and repair cuts, ownership retirement and storage isolation |
| [Funded advisory tests](../../tests/test_optimization_budget.cpp) | `b51c03f4ba2e2a436a206c592b99160b44c07ebc` | 1–377 | Workload credit, independent authority, resumed funding, provider interruption and write settlement |
| [Advisory feature framing](../../src/optimization_feature_wire.hpp) | `1930e744fe5e9ee801b26ceceb583f56857bf308` | 1–13 | Fixed 168-byte feature bounds shared by on-disk optimization state and catalog maintenance |
| [Base worker controller](../../src/windows/gpu_worker_controller.cpp) | `04e56509305bfce08c166f2abec2fb0ff0b8a898` | 1–141 | CPU result ownership, late integrity evidence, deadline and confirmed supervisor retirement |
| [Base worker controller interface](../../src/windows/gpu_worker_controller.hpp) | `d0a5a2d0abb4f45f2a699f798dd6030b57d8ba1c` | 1–54 | Single-threaded gate ownership, expiring selected views and separate cancellation |
| [Managed paged volume tests](../../tests/test_paged_volume.cpp) | `e0deaf00f057572b80663adc6b5a139fdf965cb4` | 1–210 | Both failure units, held contexts, budget continuity, damaged peers and handoff cuts |
| [Uniform compression device ABI](../../tests/rocm_compile/hipcomp_uniform_lz4_api.hpp) | `9b0cbc018990c6daca33807bfef4378c90cbe53e` | 1–20 | Versioned host module layout and two checked wave entry points |
| [Uniform compression profiling tests](../../tests/test_uniform_lz4_profile.cpp) | `e80cb54be259a728d0ea158bdc7c3f8846cbb772` | 1–58 | Separate profiled frame identity, complete source bytes, bounded phases and absent CPU-decoder branch |
| [Uniform sweep profiling tests](../../tests/test_uniform_lz4_sweep_profile.cpp) | `3a27b33ca8a15dedcb9432cb93682bb74c099bf9` | 1–176 | Serial window accounting, interval ownership, exact payload and malformed timeline rejection |
| [Legacy paged native backend tests](../../tests/test_native_paged_backend.cpp) | `6b466f8262948482c789e5404459432965ac7b75` | 1–770 | Historical layout equivalence, scoped live reads, atomic full inventory recovery and copied-image ownership |
| [Bounded Windows process launcher](../../src/windows/bounded_process.cpp) | `4da569b38248e32aaa9f99be9060747c2222366e` | 1–174 | Creation-time job ownership, child budgets, cancellation, exit confirmation and accounting |
| [Bounded Windows process interface](../../src/windows/bounded_process.hpp) | `491950e77d45977be39b9d13085a05178f9575f7` | 1–58 | Exact handle lifetime, single-use observer and isolated publication entry point |
| [Windows worker exchange interface](../../src/windows/worker_exchange.hpp) | `66316acfcc27e83d534a0b941804a6e030e0942d` | 1–217 | Prepared channel capacities, immutable results, child and supervisor retirement and request ownership |
| [Worker result classification](../../src/windows/gpu_worker_common.cpp) | `36276729e80b17c120f6b48fca8e8c1f619355f7` | 1–63 | Explicit process, resource, integrity and adapter outcomes for the existing recovery policy |
| [Worker controller common interface](../../src/windows/gpu_worker_common.hpp) | `d52981a1aeb376cb8a1ca79b8cefb5598c14eacb` | 1–15 | Shared admission result, terminal state and typed failure inputs |
| [Bounded process and handoff tests](../../tests/test_bounded_process.cpp) | `49e75c28293e2c204ef7079bcd04710f02a1b183` | 1–348 | Exact launch bounds, source actor protocol, cancellation and repeated handle retirement |
| [Match wire fixtures](../../tests/test_match_worker_wire.cpp) | `3fda2b0c7647c1a9a1859047bd2db820121f3721` | 1–63 | Independent predecessor search, canonical frame lengths, source binding and full-size controls |
| [Controlled source helper](../../tests/supervised_source_fixture.hpp) | `6d7ae40bb327c0ab1315308dd534a20520f44637` | 1–221 | Role-specific events, one process identity, supervisor ownership and terminal quarantine |
| [RAM client channel model](../../tests/ram_client_channel.hpp) | `fb64af5de3ffac04eb8ae353a94965c3250d0baf` | 1–79 | Strict request and acknowledgement rights, exact peer result priority and terminal failures |
| [RAM client sequence](../../tests/ram_client_protocol.hpp) | `0367e040c4c824b74d8958fb980dc45925cfb8ab` | 1–50 | Finite step transitions, byte-free command binding and bounded copy acknowledgments |

| [Worker transport](../../src/windows/worker_exchange.cpp) | `84cbfc27dcb1480afbe0c84703cab033db69b64a` | 1–1,019 | Mapped frame bounds, prepared sequence ownership, immutable completion and confirmed retirement |
| [Windows worker exchange tests](../../tests/test_worker_exchange.cpp) | `4cd2c5da2b59f6d5c0ed44497505e3c1d8088804` | 1–2,019 | Real child and mapping retirement, bounded and staged request ownership, late CPU fallback and exact reply checks. The HIP declarations model policy through CPU fixtures. |
| [BLAKE3 known-answer fixture](../../tests/blake3_vectors.hpp) | `d28efb341b600fd10362efe8e5757153e51c303b` | 1–43 | All 35 unkeyed 32-byte outputs match the pinned publisher data, SHA-256 `dcb91ea8accc77e6d6e632af7cdc1a99a9f3ae78cf648da595c7d064db32f624`. Both digest callers generate the required repeating 251-byte input. [BLAKE3 1.8.9 vectors](https://raw.githubusercontent.com/BLAKE3-team/BLAKE3/3d2992d47ca48a023da9f20dd458d1dadc3ab895/test_vectors/test_vectors.json) |
| [Extent codec fixtures](../../tests/extent_codec_fixture.hpp) | `8142d12ac16c1816853a9f76b5a489f37a424077` | 1–193 | Independently assembled segmented prefix, Huffman, sparse and compound streams, byte-plane tails and the optional pinned LZ4 encoder |
| [Extent codec oracle adapter](../../tests/extent_codec_oracle_tail.inc) | `0199e17d435cd97bb5091be264361511a69d43cc` | 1–55 | Exact test-only primitive dispatch, bounded composition and staged output check |
| [Extent codec oracle extractor](../../tools/ci/extract_extent_codec_oracle.py) | `fef53a481a55b3bd330e458e51c75f7e7b230f78` | 1–93 | Exact pinned blob identity, complete unique function bodies and a bounded test-only adapter |
| [Windows hardware probe budget fixture](../../tests/gpu_probe_budget.hpp) | `f9977680a38b5c6a707dac77d9442e0459cad19c` | 1–59 | Checked parent and child commitment, physical reserve, CPU cap and exact job accounting |
| [Windows digest benchmark limits](../../tests/hosted_digest_limits.hpp) | `cacfe5d9c4dcc10daf61510afffb184527db9e5b` | 1–35 | Job admission, one process, fixed commitment and an intentionally process-lifetime job handle |
| [Windows locked RAM fixture](../../tests/locked_ram_fixture.hpp) | `3bee4476cedab99c13c5a78ab2e71e9c4ca9f9f4` | 1–122 | Headroom and working-set lease, aggregate locked allocations, residency, volatile checkpoint replay and cleanup |
| [Native security descriptor fixture](../../tests/native_security_fixture.hpp) | `a18003c3d425e8091e7643524a5928cd4998f374` | 1–33 | Independent self-relative descriptor offsets and distinct absent, null and empty DACL fixtures |
| [Native group read wire](../../src/native_group_read_wire.cpp) | `d235e0ac64afd2ca07c5f6202e14e4e149e55dcb` | 1–227 | Bounded slab, exact method and tile coverage, request binding, and resumable CPU verification |
| [Native group read wire interface](../../src/native_group_read_wire.hpp) | `08ae3ce0bbfb4cee2398327d7e72b2cf6dd544f1` | 1–63 | Prepared grant, retained request identity and borrowed immutable reply lifetime |
| [Windows native image fixture](../../tests/native_windows_fixture.hpp) | `fa6ad31afd481befb92c7abb6d3e99b2861eaa25` | 1–125 | Owned hosted backing, bounded sparse and metadata workloads, and explicit fixture cleanup |
| [Native security descriptor framing](../../src/native_security.cpp) | `ede78a6acc295389265566d8c53edbd988284fd1` | 1–44 | Bounded self-relative owner, group and ACL framing with opaque ACE content |
| [ROCm qualification build](../../tests/rocm_compile/CMakeLists.txt) | `317f88c9efb426e60bac1f5349ea037d7c79e840` | 1–330 | Exact SDK and CPU decoder inputs, separate worker bundles, opt-in device fixtures and sanitizer staging |
| [Windows GPU budget sampler](../../src/windows/gpu_budget.cpp) | `2f654fd270ca32413be13feb995183e82a8bd5e6` | 1–91 | Exact LUID and node, topology checks, bounded observation lifetime and terminal sampler retirement |
| [Windows GPU budget interface](../../src/windows/gpu_budget.hpp) | `98c35251d3dd4f3572feac905f6a2794428f8b7d` | 1–43 | Thread-owned adapter binding, read-only telemetry and typed failure phase |
| [Packed inode compatibility fixture](../../tools/dev/packed_inode_compatibility.cpp) | `023c4c6109b96070c673cd8cdee1b76fb98fdbc6` | 1–206 | Bounded historical and current readers, migration cursor and interruption, exact metadata, sparse bytes and durable output |
| [Packed inode compatibility runner](../../tools/dev/run_packed_inode_compatibility.py) | `8fd7576654c47ad67f4b3f047f2cf3119b493cc1` | 1–151 | Exclusive RAM fixtures, historical and current reader invariants, extraction and cleanup after each verified layout |
| [Installed AMD package binding](../../tools/ci/bind_installed_amd_package.py) | `7abc26dce2ab1421dba9bf314ffafcfd04756f84` | 1–279 | Manifest pin, typed hardware grants, checked PE imports and exports, and generated package inputs |
| [Windows digest comparison build](../../tools/ci/build_digest_comparison.ps1) | `04e532dc595bee5c1aea5928d6f233bcb9cc40cc` | 1–33 | Pinned private Zstandard, identical scalar and automatic builds, fresh paths and bounded digest parity |
| [HIP API qualification probe](../../tests/rocm_compile/api_probe.cpp) | `665720f1184b37821fbccb6d5e1d955f807bb24f` | 1–333 | Typed CPU runtime substitutes, exact adapter and node checks, stream fallback and owned error handles |
| [Windows metadata interruption workflow](../../.github/workflows/basic-store-interruption.yml) | `81186cc38f67c210e2f4b2f97cdd30cc09939f3d` | 1–81 | Pinned build inputs, two disjoint native campaigns, checked merge and exact report retention |
| [Interruption probe build](../../tools/ci/build_store_crash_probe.py) | `497cf483d9db1aface979cf3dde564a73e0169b4` | 1–37 | Private static codec, explicit target and independent build timeout |
| [Store interruption campaign](../../tools/ci/probe_store_interruptions.py) | `469cc805a3771d721fa31731bca9aed304c3ffde` | 1–470 | Owned child and fixture lifetimes, complete ordered fault traces, independent recovery continuity and disjoint merge |
| [Compact metadata interruption workflow](../../.github/workflows/compact-store-interruption.yml) | `68ff6dcb245395a54efed7cd2f667a6f6f9aaf0c` | 1–81 | Exact pinned tools, separate root-3 and 4 KiB process harness and merged evidence |
| [CPU pipeline comparison](../../tools/ci/compare_cpu_pipeline.py) | `8b522693dc2009cdd215b13926b5c3fd2252c0d1` | 1–137 | Bounded synthetic inputs, alternating lanes, byte-exact archive and restored digest comparisons |
| [CPU pipeline workflow](../../.github/workflows/cpu-pipeline.yml) | `c04d904b4d2a51976c9dc23e6c21964d041297f3` | 1–77 | Pinned CPU codecs, common build options and bounded matched-run receipts |
| [Windows digest workflow](../../.github/workflows/digest-acceleration.yml) | `796294d53c3da0cfda4f49ff8698b11ca158792b` | 1–81 | Same-source scalar and SIMD lanes, known-answer checks and bounded native RAM comparison |
| [Compression mechanism reference workflow](../../.github/workflows/extent-reference.yml) | `69d2256810426e301883cff108ea9ee7f7f654f5` | 1–69 | Pinned external source is limited to the test oracle. Codecs are source-pinned and tests run serially. |
| [Recovery policy regression workflow](../../.github/workflows/recovery-regression.yml) | `0fd5fb3736f16aebfd5b326cae25c6f58e0ad5fb` | 1–51 | Historical ABI, required matching refusal and exact current CTest registration |
| [Native store comparison workflow](../../.github/workflows/native-store-comparison.yml) | `1950f8ae2aeecd661f4766d68b61f1b5ff458da5` | 1–104 | Two pinned historical storage references, current owned RAM probe and independently retained output |
| [Commit-bound source workflow](../../.github/workflows/source-evidence.yml) | `0d6e6df1d003a37101d3a1536f2d51285d035f6f` | 1–59 | Read-only startup diagnostics and exact source archive with an independent digest |
| [Durability model and source workflow](../../.github/workflows/durability-evidence.yml) | `95344bab22340303d2c816f8d97be94674ab5c14` | 1–44 | Standalone model with a separate historical native capture replay whose artifact has a finite lifetime |
| [Native process interruption workflow](../../.github/workflows/store-interruption.yml) | `1cbd95d03c6050af4cec0a669b1a7cbcbca26c9a` | 1–88 | Bounded Linux probe, disjoint Windows campaigns, strict merge and exact report retention |
| [Relocated CPU workflow](../../.github/workflows/portable-cpu.yml) | `42db2d99a917c12e2b6a0e107efc4b6cb0bcefa7` | 1–113 | Pinned static codec builds, relocatable diagnostics, native process retirement and source receipts |
| [Hosted source research workflow](../../.github/workflows/hosted-research.yml) | `1e24b23d22d37cf484587e51cc24258326d3732a` | 1–108 | Explicit admitted source groups, bounded Crawl4AI instance and native capture retention |
| [Native research body replay](../../tools/ci/review_crawl_capture.py) | `161686056a7041055f22a6976f68e8089fcd3023` | 1–70 | Bound captured raw and Markdown bytes, exact publisher URLs and substantive section anchors |
| [RAM durability model](../../tests/test_durability_model.cpp) | `ad6e508dd72e9e4d594ae3f1969557829451b7ac` | 1–267 | Reordered writes, torn prefixes and suffixes, unit loss and four deliberately broken protocol controls |
| [Offline ROCm workflow](../../.github/workflows/hip-compile.yml) | `1deaf84e8f9a9cb74c344a1503b72ed1ac12206a` | 1–178 | Pinned compile inputs, explicit dependencies between optional GPU compile variants and retained receipts |
| [Historical retirement workflow](../../.github/workflows/retirement-reference.yml) | `8747b2516d1e193faa48f6bd54b1b001fc170df4` | 1–300 | Exact thirteen-job admission, source-only reference comparison, explicitly dispatched Windows trial and bounded retirement observation |
| [Empty catalog fixture](../../tests/fixtures/empty.flcatalog) | `1c76a12142c9eaca919531a1772e8c6d5352423b` | 1–1 | Exact zero-entry catalog |
| [Catalog traversal fixture](../../tests/fixtures/traversal.flcatalog) | `fdfbf1a9592151243c437124b9652437cddaad0d` | 1–2 | Parent-traversal path in the archive mapping |
| [Uniform LZ4 module fixture](../../tests/rocm_compile/hipcomp_uniform_lz4_module.cpp) | `523af810343025119614b3a0e07e52f755a36c57` | 1–13 | Separate adaptive-layout export and immutable initialized API |
| [Candidate LZ4 module fixture](../../tests/rocm_compile/hipcomp_lz4_module.cpp) | `2bf2cc5344f188b4865e362ee4b5a0d885ea4540` | 1–14 | Separate candidate export and bound kernel entry table |
| [Historical store reference build](../../tests/store_reference/CMakeLists.txt) | `b49bc984e8f3ac195822a1b9fdc455f8a8e6b5db` | 1–26 | Exact historical checkouts, clean source gate and linked CPU oracle |
| [ROCm API header probe](../../tests/rocm_compile/header_probe.cpp) | `f7385ce09863f909a2631e0e7e900f399cc58366` | 1–29 | SDK-derived callable types and required symbols with no loaded runtime |
| [Candidate LZ4 private API](../../tests/rocm_compile/hipcomp_lz4_api.hpp) | `86d7509852454d2e4fec2001c8d9d0ddbfe2734f` | 1–34 | Fixed binary layout, exact resource fields and authenticated wave selection |
| [Native LZ4 decode module fixture](../../tests/rocm_compile/native_lz4_decode_module.cpp) | `e38efe49ac256d43f94c8a47c98e14a423bf8e87` | 1–36 | Versioned plain, grouped and mixed decoding API exports |
| [HIP diagnostic exit tests](../../tests/test_hip_worker_exit.cpp) | `7fa3e69aec76fa4e567e87ab05bc67e30032f832` | 1–44 | Preserve wire categories and stages, refuse invented evidence on foreign exits |
| [Windows path tests](../../tests/test_windows_path.cpp) | `e15f412bdca48beba94585b31c191a6ecd1e3428` | 1–45 | Lexical path admission, aliases, path limits and directory marker order |
| [ROCm warp sync compile probe](../../tests/rocm_compile/warp_sync_probe.hip) | `0705e743dcf9bec07f1e250b042edc84162d9d8c` | 1–47 | Bounded wave geometry and explicitly typed synchronization masks |
| [CocoIndex provider lock](../../tools/cocoindex-code-lock.json) | `0a6b20b52ef9f7b58c0b0a0fb31e0398d9f6fbfc` | 1–9 | Exact source revision, wheel size and publisher digest |
| [WinFsp retirement lock](../../tools/winfsp-retirement-sdk-lock.json) | `0025dc6f9faedc910680b268ddf8b2fe36c09fc8` | 1–13 | Distinct historical retirement candidate and limited qualification scope |
| [WinFsp SDK lock](../../tools/winfsp-sdk-lock.json) | `56f532cb2ab9fa51fe1ef25ac4d90e9ec1052af0` | 1–13 | Exact current stable Windows SDK and signed hosted diagnostic input |
| [WinFsp compatibility lock](../../tools/winfsp-stable-sdk-lock.json) | `0394b2b13540d4801cdb8c4b462919163f59742a` | 1–13 | Historical SDK identity for user-mode compatibility checks |
| [ROCm distribution lock](../../tools/rocm-sdk-lock.json) | `f2e046fe408556e2496524f77b0be096ddfc3618` | 1–15 | Publisher URL, observed archive limits and independently scoped digest provenance |
| [Digest report tests](../../tools/ci/test_digest_comparison_reports.py) | `3dc97d526f6a8b024a1881dc41d71dbba7890a6b` | 1–52 | CRT transport parity and hostile microbenchmark coverage records |
| [Portable private job tests](../../tools/ci/test_portable_job_lifecycle.py) | `6d63d7cc0f459d3dd09e868a5ada7857264d1b95` | 1–55 | Controlled two-process contention, confirmed retirement and one admitted continuation |
| [Native LZ4 source stager](../../tools/dev/stage_native_lz4_decode.py) | `38a71274b447f8c57edc4fcc476e61319a02d0ad` | 1–56 | Pinned AMD inputs, private staged source and exact normalized byte receipts |
| [Windows digest comparison runner](../../tools/ci/compare_digest_acceleration.py) | `f83db46d980e8fb49511eef3050a07a1838702ca` | 1–180 | Bound private process output, compare complete RAM images and reconcile same-source timings |
| [RAM-store comparison fixture](../../tests/store_comparison.cpp) | `ca0f3d325fe06ae3c948bcc349f0d466b285ecfe` | 1–127 | Six deterministic corpora, bounded writes and full object readback in both timing and image lanes |
| [Offline HIP candidate compiler](../../tools/ci/compile_hip_candidate.py) | `975941d44db2753788d6fcc9b6a64803bce0dcfd` | 1–117 | Bound compiler subprocesses, audit exact source bytes and verify relocatable plus linked AMDGPU identities |
| [RAM client protocol tests](../../tests/test_ram_client_protocol.cpp) | `611f60eb1f07b37517417b0fe69958378cb036d7` | 1–65 | All bounded copy counts, exact acknowledgement and fail-closed abort or overlap |
| [HIP identity wire tests](../../tests/test_hip_identity_wire.cpp) | `389a78633df683b874b073a7cf12dac408bae1df` | 1–86 | Exact layout, unreported metadata, malformed frames and separation from worker replies |
| [Windows development runner tests](../../tools/dev/test_windows_run.py) | `c4115d937ba6e4f1363201b59842906ace1432de` | 1–79 | Unattended CTest options through nested wrappers and preserved forwarded arguments |
| [Mounted client trace verifier](../../tools/dev/verify_mounted_client_trace.py) | `d42c87cefa7dde8aadb487c44e4572503b5bf1c2` | 1–129 | Exact file identity, matching write witnesses and independent CPU closure |
| [Mounted client trace tests](../../tools/dev/test_verify_mounted_client_trace.py) | `44098b20c71852ed898bb70e7eaa2a17c540da57` | 1–80 | Preserve renamed contents and detect old bytes after a mapped write |
| [Historical LZ4 baseline qualifier](../../tools/ci/qualify_lz4_store_baseline.py) | `a1e0526de91e6156d5605507e4dc5ee133589bc5` | 1–72 | Pinned pristine core, pinned independent decoder oracle and precise historical refusal |
| [CPU LZ4 source stager](../../tools/ci/stage_lz4_worker_decoder.py) | `c6099a9a29612317e73f3dec32e75e65d7170119` | 1–82 | Canonical official inputs, fresh targets, license retention and exact pre/post identity |
| [AMD64 PE export inspector](../../tools/ci/hip_runtime_exports.py) | `812d46c47bec475b247d73d7aec1b007f343d439` | 1–92 | Section and RVA bounds, unique names, direct code exports and callable-file backing |
| [AMD64 export inspection tests](../../tools/ci/test_hip_runtime_exports.py) | `12858092564bcc98b4d7e5004607c78940ece1dd` | 1–96 | Direct functions, variables and forwarders, malformed geometry and truncated input |
| [CPU LZ4 stager tests](../../tools/ci/test_lz4_worker_decoder.py) | `8988a7763a492f3b636f00df09f9a5f0522ba62e` | 1–183 | Canonical LF and CRLF, pinned asset identity and source preservation through failures |
| [Native-wave source transformation tests](../../tools/ci/test_hipcomp_native_sync.py) | `f41fe2e200d71210ee4df59edbd2551591e31008` | 1–95 | Exact transformations, guard ordering, source identity and safe refusal |
| [LZ4 runtime bundle tests](../../tools/ci/test_lz4_runtime_bundle.py) | `51f510eb95d72585d55706a38494df252c39bbc0` | 1–106 | Matched artifact evidence, separate API layouts, imports and exclusive staging |
| [Candidate LZ4 geometry contract](../../tests/rocm_compile/hipcomp_lz4_contract.hpp) | `08907da5c497e2f5cd5e5e4d41e85409f460f884` | 1–69 | Checked sizes, canonical aligned regions, scratch partition, exact wave shape |
| [Candidate LZ4 entry fixture](../../tests/rocm_compile/hipcomp_lz4_entry.hip) | `23cdc3d524a5ac5ac98629f9d8074c5170d2ef9e` | 1–75 | Uniform geometry and slab guards precede access, distinct plug-in bindings |
| [Extent codec tests](../../tests/test_extent_codec.cpp) | `86a6fb7dc30af9d78207d1b7a5495be9cd3df15a` | 1–139 | Independent whole-extent checks, decoder guard bytes and precise malformed and unsupported cases |
| [GPU LZ4 planner tests](../../tests/test_gpu_lz4_layout.cpp) | `4356b591c03e465996373218f2040145a264dbe4` | 1–128 | Every single chunk size, batch resource admission, exact fits and independent region accounting |
| [Historical HIP ABI fixture](../../tests/rocm_compile/previous_hip_api.hpp) | `e8f78c76a1b6b44759a1ea5ed6d236bdafd3384e` | 1–115 | Pinned named functions and types, explicit device identity and bounded fallback selector |
| [GPU LZ4 entry admission tests](../../tests/test_gpu_lz4_entry.cpp) | `768d040e4414df2c8fdf33873383eb893445958f` | 1–133 | Canonical field mutation refusal, one-wave geometry and typed CPU stub identity |
| [HIP worker bundle stager](../../tools/ci/stage_hip_worker_bundle.py) | `3a8164fcd041363f066a208f01449005211d5c7d` | 1–117 | Closed normal and delay imports, deterministic files and private output identity |
| [LZ4 runtime bundle stager](../../tools/ci/stage_lz4_runtime_bundle.py) | `1233308ae6a13445514459257282056d84cc634f` | 1–135 | Exact per-target compilation receipt, direct getter, complete source and output binding |
| [Offline wave probe admission tests](../../tools/ci/test_warp_sync_probe.py) | `47861fbf970c3121b026162d2b070ef18d469dd7` | 1–114 | Canonical and physical source representations, bounded file access and exact dependency paths |
| [Offline wave probe qualifier](../../tools/ci/qualify_warp_sync.py) | `07858dbcd43611d1efc97315a6ea3cb289aef5a0` | 1–157 | Exact SDK header and dependency witness, bounded offline compiler and output inspection |
| [Native-wave source transformation](../../tools/ci/hipcomp_native_sync.py) | `c82fe2fc76e7482e559280f0adb7cce629963c6c` | 1–202 | Closed canonical replacements, retained source, guarded index reads and independently compiled integer oracle |
| [Windows writable report verifier](../../tools/ci/verify_windows_write_probe.py) | `cc2a3a660fd63bfd8ce9525be47acb8f3524aeb4` | 1–236 | Exact profile schemas, external-client identity, independent continuation and retained mode compatibility |
| [Windows writable report tests](../../tools/ci/test_windows_write_probe.py) | `8c8144bf4c23c6b9b8e152ca7addbecefd26bc55` | 1–241 | Exact ordinary, external, RAM and restart contracts, strict types and digest reconciliation |
| [CPU LZ4 worker probe](../../tests/rocm_compile/cpu_lz4_probe.cpp) | `916f658c58f440d61de5a2026886de7fdbfeab6e` | 1–29 | Process identity, exact CPU capability and bounded retirement observations |
| [Offline compression entry staging](../../tools/ci/hipcomp_lz4_entry.py) | `3e20f8e04ad6af6802a0946e83f96a05a74efd77` | 1–146 | Pinned source controls, exclusive staging, compiler image extraction and independent symbol and target checks |
| [Offline compression entry checks](../../tools/ci/test_hipcomp_lz4_entry.py) | `fd669617876697ced3eb233e82d6e1efedf6bb99` | 1–157 | Exact staging and provenance, failure retention, device geometry, target and native symbol refusals |
| [Offline hipCOMP compiler qualification](../../tools/ci/qualify_hipcomp_candidate.py) | `77f2ef6847ed5bf2316ea6bf23863ade2117ec1c` | 1–326 | Exact source inventory, private compiler inputs, observed headers, output identity and final retirement checks |
| [Offline hipCOMP qualification fixtures](../../tools/ci/test_hipcomp_candidate.py) | `49078f4f12da0044a994024fb3357a558aa79805` | 1–261 | Pinned manifests and notices, case aliases, exact source objects, bounds and native offload metadata |
| [Windows ROCm SDK qualification](../../tools/ci/qualify_rocm_sdk.py) | `fcc47479b7a04fc426fef298beb697d884f67c37` | 1–1,189 | Exact toolchain and fixture custody, static AMDGPU builds, Windows refusal and retirement attestations, private diagnostic artifacts |
| [Windows development supervisor](../../tools/dev/windows_run.py) | `73dc7edd90b8dbe582b25655d1b529c7701b65dd` | 1–368 | Whole-tree job admission at suspended creation, inherited error mode, exact handles, finite deadline and retirement receipt |
| [Windows sanitizer staging checks](../../tools/dev/test_windows_asan_staging.py) | `9f42d909ca12a4e7d39c2cc297fb312992db0f3c` | 1–152 | Exact runtime and toolset checks, restoration, and CTest setup refusal before dependent launch |
| [AMD package binding checks](../../tools/ci/test_bind_installed_amd_package.py) | `d8dc59b7a627c783d278a687fb43963329dfa858` | 1–361 | Closed per-route approvals, launch and work limits, distinct exports and dependency refusal |
| [Historical retirement source preparation](../../tools/ci/retirement_reference.py) | `2187bb689d9967d83f7a884f104fe3d2f5ac37bd` | 1–425 | Exact reference transformation, shared SDK custody, owned process lease and retained acknowledgement reconciliation |
| [Historical retirement checks](../../tools/ci/test_retirement_reference.py) | `d92c811ee0d2e1993fe00d75783ed4bbe4309a79` | 1–238 | Matched held and closed variants, native line endings, checked retirement before backing access, exact FILETIME integers |
| [WinFsp request origin checks](../../tests/test_winfsp_origin.cpp) | `7d7a9f057e48a40d64759f7e8e374cd551006e07` | 1–142 | Synthetic origin refusal without backing reads, foreign and kernel opens, retained cleanup authority |
| [Windows application budget fixture](../../tests/windows_app_budget.hpp) | `87041f7bbb4d11af4fa01947483a173826e05291` | 1–142 | Physical and commit budgets, Windows job limits and supervised process telemetry |
| [Initial delete SDK callbacks](../../tests/test_native_initial_delete_sdk.cpp) | `0969014350bb10ff12b4f79ad8da258c610bfc0b` | 1–139 | Direct Cleanup and Close dispatch, early delete ownership and retained handles |
| [Global delete disposition](../../tests/test_native_global_disposition.cpp) | `3e9ab9ded71d40d30466e1f8f597e152494bbcb8` | 1–145 | Global cancellation preserves aggregate intent, failure atomicity and reopened namespace |
| [Provisional SDK callbacks](../../tests/test_native_provisional_sdk.cpp) | `48941a237c53388c5b9c65d918f94d9846256fbd` | 1–146 | Direct Overwrite, Cleanup and Close across success, replacement and cancellation |
| [Cleanup SDK callbacks](../../tests/test_native_cleanup_sdk.cpp) | `df4d252279eba0f1a739d9f2027aabc1fff77330` | 1–158 | Timestamp mapping, void callback outcomes and delayed final ownership |
| [Windows native security](../../tests/test_native_security_windows.cpp) | `ebc5cad5c2fa0b7b6d85e92c1e59e8e18a212a99` | 1–161 | Self-relative descriptor sizing, exact copies, unchanged backing on refusal and read-only sessions |
| [Allocated event SDK callbacks](../../tests/test_native_allocated_events_sdk.cpp) | `2e2e8f54774af849d5a73e02f386b2d55c1f9d3d` | 1–182 | Trim effects, access-time publication and OS handle retirement |
| [Native mutation result](../../tests/test_native_mutation_result.cpp) | `b8130fc68bc4511fcd5dc8f1a102db0685a41ddc` | 1–184 | Confirmed results take no subsequent backing I/O, failure leaves output untouched, retained readers stay independent |
| [Persistent workload](../../tests/test_native_workload.cpp) | `55c199f4be62c34204de6c8d35fe64b2f7d31905` | 1–194 | Historical compatibility, counter saturation, interrupted activation and maintenance after durable reopen |
| [Native LZ4 storage fixture](../../tests/rocm_compile/lz4_native_storage_fixture.hpp) | `f15bf2aa6cc3bbf0caffaae3ceead4a2601d4bf9` | 1–136 | Commit-bound stored candidate, independent current and retained CPU readback, exact payload inspection and RAM release |
| [HIP worker retirement fixture](../../tests/rocm_compile/worker_probe.cpp) | `2c965848af62b3f09309057480e2cb6b85dabbd1` | 1–169 | Relocated bundle and dependency refusal, compiler environment isolation, strict publication refusal and exact process exits |
| [Windows native image projection](../../tests/test_native_projection.cpp) | `a8bee0e7a0a3516f199b4b7a95a865e3d46b0fea` | 1–203 | Native metadata oracle, inode identity, concurrent sparse reads, source sharing, one-copy recovery and lifetime refusal |
| [Portable native overwrite](../../tests/test_native_overwrite.cpp) | `2bfb0fa000702e2a84adca4ada500e290928c5fa` | 1–227 | Separate overwrite grants, regrow without stale bytes, sealed results and exact recovery and continuation after faults |
| [Portable native Cleanup](../../tests/test_native_cleanup.cpp) | `f0810bb65d89d35d47ac3b67159faae12b11e64e` | 1–237 | All metadata masks, retained handles, duplicate and post-unlink operations, interruption and verified continuation |
| [Native LZ4 decoding](../../tests/test_native_lz4_decode.cpp) | `e35a779f71cfef1a8d86980c4ffcfabfe30fc932` | 1–238 | Bounded framing and CPU verification, retained capture identity, independent image and mirror-damage controls |
| [Uniform write SDK fixture](../../tests/test_native_uniform_write_sdk.cpp) | `8afaac3247567c05e3f9085c43411e02c0cc1f55` | 1–236 | Resource-derived sweep geometry, owned requests, exact candidate receipts, CPU fallback, committed results and independent reopen |
| [Portable provisional overwrite](../../tests/test_native_provisional.cpp) | `34d8a2b5ed768cf2c5e02c4b700aaf205f2a07e2` | 1–242 | Ownership phases, I/O refusal before adoption, no-I/O cancellation and durable continuation |
| [Portable allocated events](../../tests/test_native_allocated_events.cpp) | `346abd4369d14d0faef62e3f1bf26896dfd302b0` | 1–270 | Atomic reservation, EOF and metadata, initial-delete lifecycle, trim and checked publication boundaries |
| [Portable native creation](../../tests/test_native_create.cpp) | `8edaeb8eb49b6e83574b50716e29337463750d31` | 1–275 | Atomic metadata and delete intent, owned contexts, sealed commit results, closed-session recovery and interruption checks |
| [Portable native allocation](../../tests/test_native_allocation.cpp) | `d3c7af33a4aab9e026a360258e9cf2fb83047b4a` | 1–304 | Versioned reservation promotion, capacity admission, zero-fill regrowth and exact interrupted allocation recovery |
| [WinFsp file information fixture](../../tests/test_native_file_info_sdk.cpp) | `562bd48487f56fb8b26235692062685a17c72828` | 1–471 | Native SDK dispatch and returned metadata, write advice, sealed success, Flush verification, handle balance and CPU recovery |
| [Compact checkpoint fixture](../../tests/test_compact_checkpoints.cpp) | `81aac3f8e11f36ee62f883b4e1f826774c7cab57` | 1–249 | Aligned replicas, unsupported authority, single-copy replay, interrupted repair and independent compact copy. [CPU evidence](../evidence/cloud-checkpoint-metadata-review-2026-12-03.json) |
| [Native mutation metadata fixture](../../tests/test_native_mutation_metadata.cpp) | `e83fb8f03936f55bd5b363bc9c8bd65bb767cafa` | 1–263 | Metadata masks, explicit zero times, detached grants, late paging writes and atomic data and metadata recovery. [CPU evidence](../evidence/cloud-checkpoint-metadata-review-2026-12-03.json) |
| [Deferred storage composition fixture](../../tests/rocm_compile/deferred_native_fixture.hpp) | `a8b82ce85e060b8adb08a3b875f5faa9fc4d2037` | 1–276 | Owned request bytes, finite comparison admission, response identity, independent snapshot reads, stored advice digest and resource retirement |
| [Native basic metadata fixture](../../tests/test_native_basic.cpp) | `62364b6b056442305744a8d650e0c4b98d7082c8` | 1–339 | Legacy capability transition, canonical times, fixed limits, independent checkpoint repair and atomic continuation |
| [Native descriptor fixture](../../tests/test_native_security.cpp) | `28928e8c5b6499609bef22db5f28be669df8f469` | 1–285 | Typed descriptor framing, distinct per-handle grants, atomic capacity limits and fixed and compact recovery |
| [Native checkpoint Flush fixture](../../tests/test_native_flush.cpp) | `7ce83d8b4c6dce3156c859e2001eba1e39e6f2fe` | 1–342 | Exact acknowledgement, root and namespace rereads, failure phases, retained contexts and uncertain tails |
| [Read-only WinFsp callback fixture](../../tests/test_winfsp_callbacks.cpp) | `67d59f4d3f8ce0d1620cdca63073b49c46495e7d` | 1–336 | File-backed projection, owner-only descriptor, bounded paging and handles, concurrent read parity and safe treatment of a pre-existing view. [Hosted evidence](../evidence/cloud-basic-security-flush-review-2026-12-03.json) |
| [Native LZ4 read probe](../../tests/rocm_compile/native_lz4_decode_probe.cpp) | `1587de9f270f27d665715da4dd39ad31765c21aa` | 1–294 | Leased frames, prepared child retirement, exact binding, transfer accounting and verified CPU fallback after consuming results |
| [LZ4 compute API fixture](../../tests/rocm_compile/lz4_compute_probe.cpp) | `d6bb8307a9a1fe382130e4db57338ff8de3f2473` | 1–343 | Independent literal outputs, geometry and refusal categories, memory observations and process/resource retirement |
| [Windows hardware probe](../../tests/rocm_compile/hardware_probe.cpp) | `992737cdff22fc38f2c5ab4b0c922f14bb8fd6a0` | 1–398 | Explicit diagnostic modes, bounded adapter metadata, ownership, frame validation and independent CPU readback |
| [Fast native ingestion fixture](../../tests/test_store_fast.cpp) | `d9ecccc8e9375c4913e568add2d3b58fe9310863` | 1–367 | Standalone decoding, prefixed advice admission, allocator limits, retained readers and late detached writes |
| [Staged shared-base fixture](../../tests/test_staged_shared_base.cpp) | `9b67d3c41c15c7df25117fc9428171544093d66f` | 1–461 | Private staging, leased advice, per-item verification, foreground continuity, retirement and recovery |
| [Ordinary-file interruption fixture](../../tests/store_crash_probe.cpp) | `610ba6cbea4b5c14773f04582fb471f695754d4f` | 1–471 | Caps before owned I/O, traced writes and barriers, digest-bound acknowledgement floors, compact layout and independent continuation. [Hosted campaigns](../evidence/cloud-interruption-hosted-witnesses-2026-12-03.json) |
| [Windows GPU/RAM composition fixture](../../tests/windows_gpu_ram_probe.cpp) | `446e54c6c9b18b034bf2553c74882c4e7d04ebf6` | 1–402 | Exclusive report ownership, controlled CPU transport, one optional worker attempt, retained reference and independent selected-image reads |
| [Managed volume session fixture](../../tests/test_volume_session.cpp) | `83c95b6d80e81608e0f3133df6689534c5352883` | 1–556 | Holder lifetime across image handoff, feedback ownership, staged publication and repair at both failure units |
| [Native filesystem fixture](../../tests/test_native_filesystem.cpp) | `0243baa68668eb11231ba2d8cc3e62752beebf7a` | 1–572 | Sparse and bounded writes, exact extent reuse, repaired peer recovery, historical upgrades and independent byte-vector oracle |
| [Writable WinFsp fixture](../../tests/test_winfsp_native.cpp) | `d64b1baf6427ad5718a9daa236e53a7356ac1d48` | 1–492 | Native dispatch, provisional disposition, handle capacity, ACL merge oracle, image cap and retired restart. [Hosted evidence](../evidence/cloud-volume-session-fixture-review-2026-12-03.json) |
| [hipCOMP source and notice lock](../../tests/rocm_compile/hipcomp_lz4_source.json) | `16efb7b0e7b74a0923144a52acdcf4e62150c609` | 1–730 | Canonical manifest digest, all file and notice records verified against publisher blobs, case-fold uniqueness and exact staged compiler inputs |
| [Uniform LZ4 compute fixture](../../tests/rocm_compile/uniform_lz4_compute_probe.cpp) | `cda71ecaeeafbf667ab607a7ec7e6f430f59afb9` | 1–780 | Fake API memory, launch and stream lifetimes, prepared continuation, timing intervals, bounded retries and refusal without partial results |
| [Supervised WinFsp mount fixture](../../tests/winfsp_mount_probe.cpp) | `3049bc59dd2af32e0b091c38cabeba8c5b33dd82` | 1–797 | Pinned roots, exact child ownership, external data actor, read and mapped parity, independent recovery and sealed and indexed RAM paths |
| [Transactional object-store fixture](../../tests/test_object_store.cpp) | `8e64be74ee7c99e1a350ea3ab0c223af2a93f044` | 1–977 | Admission before I/O, torn roots, payload and decoded integrity, replica repair, copy leases and sparse history ceiling |
| [Windows volume attachment fixture](../../tests/windows_volume_attachment_tests.cpp) | `8ab4705154180307bb48ebd242ff3eb2ca783e35` | 1–809 | Provider ownership, retirement witnesses, retained file choice and exact CPU audit before writable fencing. [Archived Windows evidence](../evidence/cloud-object-store-and-attachment-review-2026-12-03.json) |
| [Native shared-base fixture](../../tests/test_native_shared_base.cpp) | `5468489cf7a5e1d66cddfcae6e174f7c96beadb0` | 1–1,700 | Anchor ownership, checked codec frames and arithmetic, protected price bounds, publication faults and independent group recovery |
| [BLAKE3 publisher vectors](../../third_party/blake3/test_vectors/test_vectors.json) | `f6da91792c6cdf5c6a0f6dad01803045bb204a68` | 1–217 | Exact publisher bytes, 35 input lengths and all 105 complete unkeyed, keyed and derive-key outputs including stream and seek checks. [Native fixture and digest evidence](../evidence/cloud-native-fixture-and-digest-review-2026-12-03.json) |
| [BLAKE3 tree implementation](../../third_party/blake3/c/blake3.c) | `00f91f444922df7c8e7b5ff69343852cbbf4c613` | 1–651 | Streaming and lazy tree merge, root flags, extensible output and reset |
| [BLAKE3 public C API](../../third_party/blake3/c/blake3.h) | `23fa48463583d37efae8fb7bbdc73298f88bdf0c` | 1–86 | Exact checked 1.8.9 ABI, bounded chaining-value stack and exported operations |
| [BLAKE3 scalar implementation](../../third_party/blake3/c/blake3_portable.c) | `062dd1b47fb6424f4d3db4c6edd2f90efcb92973` | 1–160 | Portable block mixing, explicit byte order and counter and flag propagation |
| [BLAKE3 CPU dispatch](../../third_party/blake3/c/blake3_dispatch.c) | `14dfbbe0c8f385296adf691643481b87e8768522` | 1–332 | OS and CPU feature agreement, atomic feature cache and scalar fallback |
| [BLAKE3 implementation interface](../../third_party/blake3/c/blake3_impl.h) | `88e71e41e90f3f3cca4d39f19d50e74325fb5ce2` | 1–333 | Hash domains, architecture selection, safe byte loads and dispatch signatures |
| [BLAKE3 SSE2 intrinsics](../../third_party/blake3/c/blake3_sse2.c) | `691e1c6806cce42be54c0e4c03b79c25797550c5` | 1–566 | Four-input packing, round permutations, unsigned counter carry and single-input tail |
| [BLAKE3 SSE4.1 intrinsics](../../third_party/blake3/c/blake3_sse41.c) | `4653a856fe6c44de291387cdd24ecd76fec1a0ae` | 1–560 | SSE2 comparison with explicit byte shuffles and native message blending |
| [BLAKE3 AVX2 intrinsics](../../third_party/blake3/c/blake3_avx2.c) | `381e7c422f33c75c3a8aeb06e4e2e7e6be56e396` | 1–326 | Eight-input transposition, lane-local rotations and narrower or scalar tail dispatch |
| [BLAKE3 AVX-512 intrinsics](../../third_party/blake3/c/blake3_avx512.c) | `f88a32d312b106ee975336751367bbd6cba4ce5c` | 1–1,388 | Lane-width round equivalence, transposes, unsigned counter carry, chaining and XOF tails. [Direct CPU parity](../evidence/cloud-avx512-and-mounted-cycle-2026-12-03.json) |
| [Windows BLAKE3 SSE2 assembly](../../third_party/blake3/c/blake3_sse2_x86-64_windows_msvc.asm) | `507502f11a80b3b05eb50a55e1535ecf3c96ed58` | 1–2,350 | Publisher byte match, local branches, four-lane counter and mask operations and native scalar parity. [Assembly evidence](../evidence/cloud-windows-digest-assembly-2026-12-03.json) |
| [Windows BLAKE3 SSE4.1 assembly](../../third_party/blake3/c/blake3_sse41_x86-64_windows_msvc.asm) | `8966c7b84406e98792af7e63d53d9bb49a7ad8ef` | 1–2,089 | Publisher byte match, local branches, four-lane blends and shuffles and native scalar parity. [Assembly evidence](../evidence/cloud-windows-digest-assembly-2026-12-03.json) |
| [Windows BLAKE3 AVX2 assembly](../../third_party/blake3/c/blake3_avx2_x86-64_windows_msvc.asm) | `ee4051c889176d82704dbf1bd2a54263d3cbc6af` | 1–1,828 | Publisher byte match, local branches, eight-lane carry and narrower tails and native scalar parity. [Assembly evidence](../evidence/cloud-windows-digest-assembly-2026-12-03.json) |
| [Windows BLAKE3 AVX-512 assembly](../../third_party/blake3/c/blake3_avx512_x86-64_windows_msvc.asm) | `20a43e2208cba03dd4ddbbd50ee2483b37f85248` | 1–2,634 | Publisher byte match, local branches, masked sixteen-lane carry and transposes and native scalar parity. [Assembly evidence](../evidence/cloud-windows-digest-assembly-2026-12-03.json) |
| [Native group maintenance fixtures](../../tests/test_native_group_maintenance.cpp) | `c2fc97776d3de621c315eeb06520be37bad424bb` | 1–5,278 | Cold batches, reference pricing, packing, catalog credit and rotation, cursor recovery, foreground admission and independent byte readback |
| [Native volume file fixtures](../../tests/test_native_volume_file.cpp) | `90e911828e55e7432c6d326246f7f382bd2ce71b` | 1–3,877 | Ownership and geometry, inline and mapped writes, allocation peers, fenced reclamation, selector recovery and positioned Windows reads |
| [Paged WinFsp callback fixtures](../../tests/test_winfsp_paged.cpp) | `bdf8a0b5fa757c2fd5c81dc510a2634efebc154c` | 1–1,865 | Context retirement, group read publication, partial delivery, directory continuation, indexed restart and callback failure isolation |
| [Deferred WinFsp write fixtures](../../tests/test_native_deferred_write_sdk.cpp) | `4d4d3d48b753847982d8e74e6b145daba312f65d` | 1–2,060 | Owned callback input and response transport, CPU and worker advice, bounded planning, retirement and optional measured AMD modes |
| [ROCm runtime probe](../../tests/rocm_compile/lz4_runtime_probe.cpp) | `ad2aa4ac546048f483ea371c73851836143a75fc` | 1–1,676 | Exact worker bindings, bounded transport, CPU fallback, independently checked replies, profiled device work and retirement |

### Reviewed work after the baseline

The current source lookup accepts these exact path and blob pairs alongside
unchanged files from the baseline table. Run
`python3 tools/dev/repo_context.py --review-current src` to find the next
unreviewed committed source in that tree. A path followed by `:LINE`
reopens that file at the requested line. Use `--review-next` to stay on the
original baseline.

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [ROCm runtime probe](../../tests/rocm_compile/lz4_runtime_probe.cpp) | `290a14eada015b18a7fce115bfbc5afec3c4ad33` | 1–1,672 | One ordinary read-only handle supplies file length and bytes for worker, module and corpus fixtures. [Platform compile and Linux file evidence](../evidence/cloud-rocm-runtime-probe-review-2026-12-03.json) |
| [Deferred WinFsp write fixtures](../../tests/test_native_deferred_write_sdk.cpp) | `8c443fd3baa0311bd6246840a308f6d40f4d3792` | 1–2,063 | Require the scheduled failure to fire and reject an overfull or out-of-range response fixture. Type-check both ordinary and optional AMD compilations. [Windows compile and prior runtime evidence](../evidence/cloud-native-deferred-sdk-review-2026-12-03.json) |
| [Paged WinFsp callback fixtures](../../tests/test_winfsp_paged.cpp) | `a5b7a0bd439bb60bf2db7790ee58ca01d6c3d2a9` | 1–1,869 | Preserve all grouped read widths with explicit arguments. Check that the selected edit interrupts staged work and each fault reaches its scheduled operation. [AMD64 compile and prior Windows runtime evidence](../evidence/cloud-winfsp-paged-callback-review-2026-12-03.json) |
| [Native volume file fixtures](../../tests/test_native_volume_file.cpp) | `03adf938ae665917759424c0ffff37f8d47b7eb6` | 1–4,010 | Exact volume, inline and selector interruption witnesses. Account only injected attempts in the selector histogram. Verify selected-file and sealed recovery on the independent reader. [CPU and hosted evidence](../evidence/cloud-native-volume-file-review-2026-12-03.json) |
| [Native group maintenance fixtures](../../tests/test_native_group_maintenance.cpp) | `c5c5311cf1882bebffba3914e3644f67163ae435` | 1–5,476 | Bounded record enumeration shared by packing and catalog reclamation. Exact interruption witnesses and checked durable credit. [CPU and recovery evidence](../evidence/cloud-native-maintenance-review-complete-2026-12-03.json) · [Large catalog measurements](../evidence/cloud-catalog-profile-pagination-2026-12-03.json) |
| [Exact source coverage accounting](../../tools/dev/repo_context.py) | `33f28248c5e8a37382f9f57a25680cef2c7cb9b0` | 1–286 | Check ledger bounds against canonical Git objects, merge overlapping ranges and resume at the first uncovered line. [Tool evidence](../evidence/cloud-line-review-accounting-2026-12-03.json) |
| [Exact coverage regression tests](../../tools/dev/test_repo_context.py) | `8e83189d8d3daef655d7191eed64591f232dd5f4` | 1–95 | Overlap, short full-looking rows and unique checked lines by path and blob |
| [Bounded shared-base progress](../../tests/test_native_shared_base.cpp) | `eab8cbed2dff6c873479a29ebab069edf4ac367c` | 1–1,753 | Limits for preparation, advice fallback and section staging. All six modes retained exact output in both profiles. [CPU and hosted evidence](../evidence/cloud-shared-base-progress-review-2026-12-03.json) |
| [Bounded history progression](../../tests/test_object_store.cpp) | `e9ef0a3b7a99b90fb1ae7f26c7c9eba2d63556c5` | 1–984 | Commit receipts prove each aligned advance. Independent CPU reopen checks the exact ceiling and the admitted object. [CPU evidence](../evidence/cloud-object-store-and-attachment-review-2026-12-03.json) |
| [Mounted-path disappearance verification](../../tests/winfsp_mount_probe.cpp) | `62fb2860fe2aa6c9dbddab19d78e67b861ded3b9` | 1–795 | All five teardown checks validate the Win32 path query and reject failures that cannot establish absence. [CPU and hosted evidence](../evidence/cloud-mount-and-hipcomp-fixture-review-2026-12-03.json) |
| [Mounted report commit encoding](../../tests/winfsp_mount_probe.cpp) | `068b5e3d98c63f521677fd63391ad70f6f6ef1f2` | 1–797 | The report encodes only the admitted lowercase hexadecimal commit characters as single-byte text. The full fixture cross-compiled for Windows. [Compile and mount evidence](../evidence/cloud-dec03-cpu-source-closeout-2026-12-03.json) |
| [Volume session publication fault verification](../../tests/test_volume_session.cpp) | `5e16a20d5d46fc20ae9a92ea7a3c38ec05000055` | 1–562 | Copy count determines ready state, and the publication must consume the exact backing fault. [Positive and negative controls](../evidence/cloud-volume-session-fixture-review-2026-12-03.json) |
| [Staged search progress bounds](../../tests/test_staged_shared_base.cpp) | `16e10073a3707341e77319752742d2bed3f92ad0` | 1–467 | Four advice loops use the existing bounded advance helper. Single-extent retirement has a bounded loop. [CPU and hosted evidence](../evidence/cloud-staged-group-fixture-review-2026-12-03.json) |
| [Shared adapter diagnostic parsing](../../tests/rocm_compile/hardware_probe.cpp) | `b94e149d0971a367833205db9b414d16bfc6f772` | 1–391 | Budget and topology inspect the same validated Windows adapter identifier. [Parser parity and cross-compile evidence](../evidence/cloud-windows-adapter-probe-review-2026-12-03.json) |
| [Flush advice-counter fixture](../../tests/test_native_flush.cpp) | `871c7554b8994fbdfa0d7bde2760a5783054047c` | 1–367 | Complete receipt comparison and an actually stored CPU-generated LZ4 candidate followed by an ordinary checkpoint Flush and independent reopen. [CPU evidence](../evidence/cloud-basic-security-flush-review-2026-12-03.json) |
| [Catalog path processing](../../src/catalog.cpp) | `330ca12323b1f05d72dda90dd718346b8c251d06` | 1–155 | One canonical key, ownership of parent keys and borrowed listing comparisons |
| [Catalog manifests](../../src/catalog_manifest.cpp) | `4e51c1130b5812c68301cc1492b7ea74c0fe3d5f` | 1–101 | Checked leaf and complete namespace admission with matched wire bytes |
| [Archive reader](../../src/container.cpp) | `2f5f71de4444eeb790f07f84d808649ab69e3fae` | 1–384 | Finite index workspace and complete checksum before reader publication |
| [Archive test](../../tests/test_container.cpp) | `a9bacc9cc408b07cfe9116d3fab9e17d84b1b951` | 1–445 | Retained compatibility coverage and exact boundary read in a later index window |
| [Native maintenance](../../src/native_maintenance.cpp) | `20617d60d15bfce133347e303dc6adb5d0f2781b` | 1–1,762 | Same-allocator sample transfer, bounded candidate reservation and preserved trial identity bytes |
| [WinFsp controller](../../src/windows/winfsp_controller.cpp) | `728b72ee6429c60d3ed12f9c81ad4b0259135bbb` | 1–1,289 | Start result governs adapter use during retirement |
| [WinFsp RAM volume](../../src/windows/winfsp_memory_volume.cpp) | `12b566ded1641cbc8c6c97118e983fb5aa2a503f` | 1–77 | Provider validation before backing admission |
| [Windows volume application](../../src/windows/volume_app.cpp) | `2da86baf1418ae71e3930b4e5a5378ef0f4bca0d` | 1–430 | App ownership and checked tray and file-list transitions |
| [Windows tray helper](../../src/windows/volume_app_tray.hpp) | `89e8d9ad419c1b7632ab6d06c737efd708e36b7e` | 1–32 | Notification icon addition, callback version and cleanup |
| [Windows file-list helper](../../src/windows/volume_app_file_list.hpp) | `f292e2bc8177833caaafaaa11e151d35e8b13a5f` | 1–40 | Displayed row and bound file identity |
| [Source navigation tool](../../tools/dev/repo_context.py) | `c73d3ab769d03e28486893bb906d660e0cdbe6c6` | 1–189 | Exact Git HEAD or baseline blob with bounded continuation |
| [WinFsp writable adapter](../../src/windows/winfsp_native.cpp) | `6a60dddd963d14abfcd427eec3abc808487b3588` | 1–2,136 | The checked path lookup remains within the serialized Open callback |
| [Native session](../../src/native_session.cpp) | `61e615f12c35d72170158a826ae749007cf79035` | 1–2,250 | One delete-intent scan per page and private checked Open metadata reuse |
| [Native session interface](../../include/flitzfs/native_session.hpp) | `3f2dc6671a9e445e0de562a5e86835791b0f2268` | 1–569 | Checked lookup is optional at the private context admission boundary |
| [Hybrid backing](../../src/native_hybrid_backing.cpp) | `ed02751c4363e5c7f2c5399b91f9834f0736d697` | 1–706 | Clear root-preparation state and explicit unchanged constructor inputs |
| [Native volume file](../../src/native_volume_file.cpp) | `879ed38546413e2dd14552b0f3185391c3a3fb5e` | 1–937 | Retain the provider through recovery and recheck allocation, selector and image authority |
| [Anchor matching interface](../../include/flitzfs/gpu_anchor_match.hpp) | `4cc13c5426a68240393187b4ec3afab67cd616bf` | 1–264 | The arena word ceiling uses its fixed-width device operand |
| [Dense rewrite profile](../../tests/profile_dense_rewrite.cpp) | `1db7f677b626cdebc0e1d165d06d53a0ec8e3855` | 1–278 | Independent selected and pinned readback, publication and phase-separated modeled allocation |
| [Main build graph](../../CMakeLists.txt) | `a520824f4458c5e8f037ef73edcc95ff62076d69` | 1–1,508 | Native selected-file recovery registration alongside existing volume checks |
| [Recovery CLI](../../src/cli.cpp) | `ffc3a0f5428fc0aa5360184c5b15821329407be1` | 1–318 | Explicit selected-file recovery through bounded exclusive export and final source checks |
| [Portable CLI qualification](../../tools/ci/check_portable_cpu.py) | `7afe0b19901d016e556c917d6a20f6bf707f7ee7` | 1–513 | Exact selected bytes, existing destination refusal and retained prefix on output failure |
| [Shared-base codec](../../src/native_group_codec.cpp) | `42cb525f7999da9a96a83f43f1438d91526ef107` | 1–1,102 | Explicit integer decode and final result validation control flow |
| [Indexed volume interface](../../src/native_indexed_volume.hpp) | `7d5c57d592095571c55011538bf98cf1a536cfa1` | 1–339 | Explicit empty backfill, inode and prepared member state |
| [Paged store interface](../../include/flitzfs/paged_store.hpp) | `29653ae38169d176b21a2cbc769061198c81ba3c` | 1–433 | Empty private metadata audit windows and verified ID list |
| [Digest dispatch parity](../../tests/test_digest_dispatch.cpp) | `12fd6090d47315cd4a85e9622749406147219573` | 1–220 | Caller and one admitted worker start together without a second creation dependency |
| [Memory observation frame](../../src/windows/hip_memory_wire.hpp) | `5f750f663d5fcfc5a83610fe71a5664d9102ee0b` | 1–108 | Total decode buffer accounting with the same exact request binding |
| [Memory observation tests](../../tests/test_hip_memory_wire.cpp) | `6b676778dd164293765fb4f232efab1c357993a7` | 1–113 | Full legal decode footprint, retained golden bytes and over-limit refusal |
| [Match request and result transport](../../src/match_worker_wire.cpp) | `eab6ea15ef007052547e64b19ac4ac762208b685` | 1–112 | One checked parser and separate proposal retention |
| [Frozen corpus builder](../../tools/dev/build_frozen_corpus.py) | `5818eac8d422d300c051ff584dee25da2c92e7b7` | 1–109 | Pinned publisher bytes, deterministic controls and exclusive hash-verified fixture creation |
| [Match search interface](../../include/flitzfs/gpu_match.hpp) | `7b3e41a0e111490547bb4bb9d1cbbfbb57065329` | 1–30 | Shared lane checks for verification and optional proposal collection |
| [Prepared match search](../../src/gpu_match.cpp) | `79c38bcc0e4edb7e79b2d250e3805efe2e045acc` | 1–83 | Independent byte validation and optional greedy selection |
| [HIP decode and anchor worker](../../src/windows/hip_decode_worker.cpp) | `48cac7c651aa0445fb80fb03553a058712f0db3d` | 1–589 | Qualification verifies all lane bytes and CPU results with no temporary proposals |
| [CPU match transport tests](../../tests/test_gpu_match.cpp) | `5cb95bf24a952d07903467c6190fcc4206ef647b` | 1–157 | Reject an invalid overlapping lane through both verification and reply encoding |
| [Build-tool provisioning](../../tools/ci/prepare_hosted_tools.py) | `f58859f8be866a263c7cfd8479d70cc2f668f5bc` | 1–381 | Pinned publisher identity with exclusive restart files and one transport budget |
| [Build-tool provisioning tests](../../tools/ci/test_hosted_tools.py) | `a1d4f4401e029f0177344fa8df2eb973cd704225` | 1–182 | Bounded retries, retained partial bytes, digest refusal and preserved existing destination |
| [Read-only file interface](../../include/flitzfs/read_only_file.hpp) | `699258e652e9f236ab797841725a360e926c824a` | 1–52 | Retained shared state follows move ownership |
| [Read-only file](../../src/read_only_file.cpp) | `789a1d6ff5a9e615b52611f1cb99a76c5597ed11` | 1–162 | Same-handle extent and POSIX modification time checks |
| [File provider](../../src/store_file.cpp) | `2a802c4c98523600c9d23b81e70f3f722f16009f` | 1–743 | Ordinary read-only backing reports its pinned file-state observation |
| [CPU input admission tests](../../tests/test_admission.cpp) | `f830f2fe61c489b77a872ee7bca45de94b113050` | 1–117 | Moved pin, Windows write sharing refusal and POSIX modification observation |
| [Native filesystem interface](../../include/flitzfs/native_filesystem.hpp) | `3e071970f998984966c2df4077a7691df6df9da2` | 1–787 | Matched native root checkpoint comparison at the recovery boundary |
| [Volume-file interface](../../include/flitzfs/native_volume_file.hpp) | `3e4b0b16618b92ac4bf1d185d6c4f4f9fc785a39` | 1–140 | Move-owned recovery file, requested extent access and final authority check |
| [Volume selector interface](../../include/flitzfs/volume_head.hpp) | `05ec79eb7b520322e2e289a02fa1c31172d447f8` | 1–107 | Shared checked image binding for full and scoped recovery |
| [Volume selector](../../src/volume_head.cpp) | `00bfda915abd41c9bcf6146459a6417b4b9d7a63` | 1–493 | Sealed descriptor, image identity, exact minimum checkpoint and namespace sequence |
| [Dense allocator interface](../../src/dense_volume_backing.hpp) | `a8bbe2b1f079a60b6df042c3bede22690932a657` | 1–57 | Reuse retained allocation observation for read-only qualification |
| [Dense allocator](../../src/dense_volume_backing.cpp) | `91af9c77745f349a290b94fd81e43ced6e0ad192` | 1–1,259 | Read-only checked anchor and directory comparison on the original provider |
| [Paged store](../../src/paged_store.cpp) | `49b3b9ab1e168269225f1a60a3ef6f155d605687` | 1–3,528 | Explicit empty plan pages, rewrite capacity naming and checked snapshot guards |
| [Uniform LZ4 slab layout](../../include/flitzfs/gpu_lz4_uniform.hpp) | `2976a8631e0ad0107ad8cda3dc586e8203a45845` | 1–94 | Explicit checked arithmetic branches with matched host layout results |
| [Advisory publication](../../src/optimization_state.cpp) | `fdca5ca8fb4ec75ac335be07a3001ac62dedfbff` | 1–618 | Prepared peer digests and one owned frame with exact publication cuts |
| [LZ4 worker wire interface](../../include/flitzfs/lz4_worker_wire.hpp) | `3e3959e101a5a68a823801039cf69c81659cd34d` | 1–56 | Independent verification entry for late frames |
| [Match transport interface](../../include/flitzfs/match_worker_wire.hpp) | `9e8c1d0044f3bef5370e57a28473d6ede5d0a641` | 1–23 | Proposal-free complete match checks |
| [Base worker wire interface](../../include/flitzfs/worker_wire.hpp) | `176a8fea2fb240d3a58590a2f15f7f637480ecdf` | 1–54 | Exact verification without allocating a received reply |
| [LZ4 worker wire implementation](../../src/lz4_worker_wire.cpp) | `18d2ba5618b9cd2b1d4712f7cb9de60558be806e` | 1–210 | Shared framed spans and bounded CPU decode before owning output |
| [LZ4 worker controller](../../src/windows/gpu_lz4_worker_controller.cpp) | `a7e8cd6cbc816b5d3e67eec0b61ab6089a8f027a` | 1–148 | Late validation and unchanged CPU selection through retirement |
| [Match worker controller](../../src/windows/gpu_match_worker_controller.cpp) | `3e93ae96eadb6654833d7d27f4d29b8966d22cf4` | 1–137 | Late validation avoids a temporary proposal vector |
| [Base worker controller](../../src/windows/gpu_worker_controller.cpp) | `ac6e2d8f9fb34d7dee8223c0e2b49cdbc8eba4b2` | 1–141 | Late validation shares the owned CPU reference without copying results |
| [Base worker wire](../../src/worker_wire.cpp) | `5f28bd81f75322630459bd2072de6142387e283f` | 1–132 | Shared result checks and borrowed validated payload |
| [LZ4 wire tests](../../tests/test_lz4_worker_wire.cpp) | `9c1eaeb45829fff415b0ce252ef7e49f1d5e08cd` | 1–200 | Independent valid verifier and unavailable decoder coverage |
| [Match wire fixtures](../../tests/test_match_worker_wire.cpp) | `6e80fb177fb1dfa792a0672db5a796ec64f86663` | 1–65 | Valid and corrupt checks without proposed output ownership |
| [General worker wire tests](../../tests/test_worker_wire.cpp) | `4f665e877de2879eaaabbaf18e887c50ebf14af9` | 1–124 | Valid and corrupt reply checks on both verification paths |
| [Worker transport](../../src/windows/worker_exchange.cpp) | `b1be459e568e6db46f43d10c0ed9154419e9dd1a` | 1–1,019 | Exact publication and ownership transfer in the private synchronous adapters |
| [Worker transport interface](../../src/windows/worker_exchange.hpp) | `477d999454fb765e3a9b755518353858c4e98e83` | 1–217 | One-shot synchronous result ownership and retained asynchronous views |
| [Context lookup tool](../../tools/dev/repo_context.py) | `1cf8ab5c312969b2ac4bbddb33ec993b2e5653bd` | 1–224 | Full and partial ledger coverage by exact path and blob, gaps and explicit revisits with unchanged window caps |
| [Source review range tests](../../tools/dev/test_repo_context.py) | `d37fa2941a4a2b9940aec73a4542d2a4241143d6` | 1–50 | Review range identity, coverage gaps, overlaps, explicit revisits and refusal of invalid bounds |
| [Compression probe](../../src/compression_probe.cpp) | `20060985c28fd898b9a2da655366d8726c728382` | 1–89 | Bounded timed encode, validated match input and exact source binding for recommendations |
| [Coherence catalog](../../src/indexed_coherence.cpp) | `01e98afe30f63979608c3c243439c3978cbb2952` | 1–377 | Owned encoded rows through a clean admission refusal, with a primary-only retry and one reservation authority |
| [Indexed volume transactions](../../src/native_indexed_volume.cpp) | `4e3f43b812b420ca16e03a1edb45e182ac56a783` | 1–3,590 | Bounded source ancestor retention during path staging with staged names and inode states taking precedence |
| [Indexed volume transaction control](../../src/native_indexed_volume.cpp) | `d26965d68a0352f5c823388afa0a617184226076` | 1–3,572 | Prior source with validated path spelling, name query reuse and page-scoped inode publication |
| [Native filesystem](../../src/native_filesystem.cpp) | `37089fe24816797ee8658d822c1d3df19717472d` | 1–3,141 | Legacy namespace reservation and exact continuation |
| [Name index](../../src/native_name_index.cpp) | `fc45d2d58479543cb05075f0ca182e8869016c6a` | 1–785 | Staged page ownership with separate sibling checks |
| [Store codec](../../src/store_codec.cpp) | `41829b898f56673cba36a68e8a5e724a8b753293` | 1–633 | Borrowed proposal baseline input and checked CPU selection |
| [Store codec interface](../../src/store_codec.hpp) | `083aac49996f61b975c668dbaf4960d0db96bee5` | 1–95 | Explicit borrowed encoding contract, checked codec admission and bounded allocation caps |
| [Initial delete tests](../../tests/test_native_initial_delete.cpp) | `8ea6607a641ba7ab32f81d68a3438fbe51613a14` | 1–332 | Linked directory pages, pending runtime intent and persistence controls |
| [Paged store tests](../../tests/test_paged_store.cpp) | `ba4319062f413919edbc275b9d517a6d25169ac9` | 1–849 | Recovery fence observations, refusal and later readback |
| [Core CI workflow](../../.github/workflows/ci.yml) | `365d3bd0f8862024440ea6afcaebbe34ee785ef9` | 1–658 | Native SDK refresh checks and separate real SDK staging |
| [RAM qualification workflow](../../.github/workflows/ram-host.yml) | `edbc1269c730c2854f288f39eea87e2c3ee3e67c` | 1–214 | Bounded qualification inputs and report reconciliation |
| [Volume application workflow](../../.github/workflows/volume-app.yml) | `ce2fdce642097d7f9267037d02e18d916b093b38` | 1–198 | Application staging, portable notices and qualification |
| [Volume application notice check](../../tools/ci/check_volume_app.py) | `80a51aa1c329280b7a0b377565055a8aab38fb42` | 1–111 | Exact publisher versions and staged notice validation |
| [BLAKE3 source verifier](../../tools/ci/verify_blake3_sources.py) | `109d872943dc2182667dd98426945ec8f80bf2e4` | 1–31 | Compact manifest identity and complete vendored verification |
| [WinFsp SDK selection tests](../../tools/ci/test_winfsp_sdk_selection.py) | `947cde2498c33f56a47f210d08141dfabb61aaba` | 1–81 | Same-tree cache replacement and missing SDK fixture |
| [Semantic routing runner](../../tools/ci/hosted_semantic.py) | `47b9d61e33e1f0decf2a1b2b0c0e58fc4cefdc5f` | 1–552 | Bounded native error evidence and daemon retirement |
| [Semantic routing tests](../../tools/ci/test_hosted_semantic.py) | `a801ac1c9aab0b94b27adeb6a35c72880876234e` | 1–349 | Partial and failed indexing, bounded logs and isolated cleanup |
| [Dependency audit](../../tools/ci/dependency_audit.py) | `bb53e9f78e40af4fa0f5dd8e0da967aad2e47214` | 1–169 | Exact official versions and affected publisher on drift |
| [Native group read wire](../../src/native_group_read_wire.cpp) | `4ead6c1a14843368d6aab737c0a82a32bcd7cf1a` | 1–229 | Independent verification before retention and bounded resumable reply consumption |
| [Prepared group reads](../../src/native_group_read.cpp) | `bdce521ef15fc9709cdc19a2443b8208854c8067` | 1–96 | Full extent digest, one checked prefix and unchanged logical accounting |
| [Prepared group read interface](../../src/native_group_read.hpp) | `6b5bc18bb5c117960626c2c7aca36ec37d4a22b1` | 1–103 | Shared private verification and retention for borrowed and owned reply bytes |
| [Indexed extent retirement](../../src/native_indexed_volume.cpp) | `5a93abe7124f3305b0f1acfe9ff4dbfea71f927a` | 1–3,593 | Carry checked extent bindings from enumeration into staged clear and bounded retirement, with independent commit checks |
| [Indexed inline payload transfer](../../src/native_indexed_volume.cpp) | `f872ac03573a7b11ef3083d88c0daed65aeda387` | 1–3,602 | Transfer bounded staging allocations into inline inodes, release large truncated buffers and account for each moved extent once |
| [Packed inode compatibility runner](../../tools/dev/run_packed_inode_compatibility.py) | `348645a558559cc4a653b1567999f251213df844` | 1–180 | Bound each child output against live tmpfs headroom, release verified intermediates and retain the failing output |
| [Packed inode range and failure receipts](../../tools/dev/run_packed_inode_compatibility.py) | `4ae3f877299f7e8c069f51d54af203fdaec8daa9` | 1–225 | Verify selected sparse bytes across historical and migrated images, and record executable identities and partial fixtures when a run fails. [Matched evidence](../evidence/cloud-packed-inode-range-receipts-2026-12-04.json) |
| [Resolved inode edit staging](../../src/native_indexed_volume.cpp) | `5af5d9bb8920a54788e399e5357a57789b5c9736` | 1–3,607 | Seed data and metadata edits with the checked inode from the same immutable transaction and prefer staged state |
| [Retired extent payload staging](../../src/native_indexed_volume.cpp) | `c37af2089e295039245701bf92cceae4aa51997b` | 1–3,616 | Verify removed records and preserve dependencies while avoiding payload compaction for enumerated removals |
| [Indexed overwrite frame ownership](../../src/native_indexed_volume.cpp) | `2f750359b5750136ef6195b0d82d2da7267ce004` | 1–3,641 | Carry the checked plain frame through staging and commit for its original key. Retain the old allocation budget on growth and the normal encoder for decoded shared members and new extents. |
| [Indexed overwrite regression](../../tests/test_native_indexed_volume.cpp) | `359c0cc539d50e79ee8e09ba99ea98da3445a05e` | 1–3,028 | Check ordinary replacement, growth beyond a retained frame, old-reader bytes, and refusal of a whole replacement after losing both old copies. [Matched evidence](../evidence/cloud-indexed-overwrite-frame-reuse-2026-12-03.json) |
| [Owned paged commit interface](../../include/flitzfs/paged_store.hpp) | `737bd28647c3fba6b9d2932f8d678b98a0028bb9` | 1–436 | Private entry for the indexed name editor to transfer transaction-owned mutation storage. |
| [Prepared paged records](../../src/paged_store.cpp) | `1cefd03c3cc6412391304b85a66e31be59704d8b` | 1–3,544 | Move authorized input after batch and checkpoint checks. Keep size accounting ahead of the move and comparison input live through alternative selection. |
| [Indexed name commit](../../src/native_name_index.cpp) | `73b72154dcccc21692212f2cc85cd714ac8b989c` | 1–786 | Prepare edits against the checked name tree and transfer the private record batch to publication. |
| [Indexed name commit contract](../../src/native_name_index.hpp) | `c8d9b48321efe1954210b4154a86f122cc4a32a4` | 1–114 | Document the existing record-only publication path at its unified entry. |
| [Indexed transaction and import ownership](../../src/native_indexed_volume.cpp) | `cd2a570b83fe52af194f91e9db31c8fa56c55ed2` | 1–3,639 | Route foreground edits and staged import through the owned record entry with the existing transaction limits. [Matched evidence](../evidence/cloud-indexed-owned-record-commit-2026-12-03.json) |
| [Backing and object store API](../../include/flitzfs/object_store.hpp) | `52d45f78f27fcd39140e98b26b35c13e6566fa58` | 1–357 | Document caller buffers, backing leases, extent and generation units, publication results and failure behavior. |
| [Read-only file API](../../include/flitzfs/read_only_file.hpp) | `40b6696c3da51ef969db96c19ac5d9113eab4062` | 1–68 | Document file ownership, exact reads into caller storage, partial output on failure and the shared pin. |
| [Volume selector API](../../include/flitzfs/volume_head.hpp) | `0fe93d71a42616cd8573a9814e766102b6b644f7` | 1–153 | Document selector identities, image ownership, missing or degraded output and provider requirements. |
| [Object store backing accessor](../../src/object_store.cpp) | `6fe43ff29d69f66b651697db7121ad088d6f55fd` | 1–873 | Put moved-from rejection and the successful backing return on separate lines. [API and documentation checks](../evidence/cloud-api-contract-review-2026-12-03.json) |
| [Paged store and staged rebuild API](../../include/flitzfs/paged_store.hpp) | `4f362e74d35d190e6f927fe41a4e28de7f8a2d1a` | 1–539 | Document snapshot lifetime and access verification, write admission, rebuild ownership and the exact source checkpoint required to finish. [Paged API review](../evidence/cloud-paged-api-contract-review-2026-12-03.json) |
| [Native filesystem API](../../include/flitzfs/native_filesystem.hpp) | `ed060d80d6240351e5ea0d37f2ecc27d83ecfc33` | 1–867 | Document snapshot admission, copying, inode queries, cursor ownership, writer initialization, recovery and write limits. |
| [Dense retirement profile](../../tests/profile_dense_rewrite.cpp) | `c5fd3611f76c26b91458b98c0e61a6ff8be8875e` | 1–310 | Retire an earlier file prefix through file sessions, verify retained snapshots and check the selected image through an independent read-only reopen. [Retirement evidence](../evidence/cloud-context-retirement-review-2026-12-03.json) |
| [Native file-session API](../../include/flitzfs/native_session.hpp) | `a323605954c0d812b40c2ad08af83ccc6ee0de32` | 1–670 | Document admission and recovery, caller grants, current-view enumeration, handle-bound I/O and Cleanup, Close and Flush results. [Session review](../evidence/cloud-file-session-api-review-2026-12-03.json) |
| [Indexed directory enumeration](../../src/native_indexed_volume.cpp) | `986aec1a009c8cf3f243308088b1214ca91fd9b0` | 1–3,651 | Reuse a checked directory binding and bounded metadata scope during a full listing. Verify every returned child's inode and name binding. |
| [Indexed directory binding](../../src/native_indexed_volume.hpp) | `166a8bc69e9772165f07710171a8bab7a7c8b6d0` | 1–347 | Keep the checked directory identity, path spelling and length local to the listing operation. |
| [Indexed directory regression](../../tests/test_native_indexed_volume.cpp) | `4e4486fb8e9168c431e894137a481d6444b7d88e` | 1–3,085 | Compare every row with independent public pages, retain both sides of an ancestor rename and bound the full listing's backing reads. [CPU evidence](../evidence/cloud-full-directory-listing-2026-12-03.json) |
| [Persistent volume file API](../../include/flitzfs/native_volume_file.hpp) | `79ba4cd6bd36400ea50fba8285b08a4c4c0e27b5` | 1–251 | Range admission, creation leases, backed and packed layouts, writable recovery, and selected-file ownership. |
| [Persistent volume reader wake](../../src/native_volume_file.cpp) | `85814243c552f5a9cdfa85e3adfa865b1d5508dd` | 1–950 | Guard the weak callback reference with a local lock. Drop the image pin and release the lock before signalling the controller. [Portability and CPU evidence](../evidence/cloud-persistent-volume-api-and-wake-2026-12-03.json) |
| [Overlapping compression candidate fixture](../../tests/test_native_group_maintenance.cpp) | `fe080b5dc4d1a3bb755fc6a1f732f1ae081327c5` | 1–5,491 | Budget selection steps separately from synthetic idle observations. Every successive duty deferral must pay down the wait. Retain the candidate and independent readback invariants. [Pacing evidence](../evidence/cloud-overlap-pacing-2026-12-03.json) |
| [Deferred cold sealing profile](../../tests/profile_dense_rewrite.cpp) | `de58502a3edcc3e74a65ae3bf9438d1ead8dc76d` | 1–318 | Offer bounded cold maintenance after writes and reader retirement. Verify the selected layout and every surviving byte with the independent CPU reader. [Quiescent sealing evidence](../evidence/cloud-quiescent-cold-seal-2026-12-03.json) |
| [Native rebuild API](../../include/flitzfs/native_filesystem.hpp) | `30ca4d67ac8b476ea9593f91e431a49f16f3a92c` | 1–899 | Describe empty target ownership, checked source identity, target publication during advance and adoption after exact verification. [Native rebuild API review](../evidence/cloud-native-rebuild-api-2026-12-03.json) |
| [Resumed cold-image edit profile](../../tests/profile_dense_rewrite.cpp) | `292391871a35bbe17b62b581bf4e94f2ce7a93d2` | 1–355 | Reopen the selected image, apply bounded edits through an ordinary handle, and compare retained and final durable bytes. Preserve legacy command forms. [Reopen and write evidence](../evidence/cloud-cold-seal-reopen-writes-2026-12-03.json) |
| [Protected stripe audit](../../src/protected_stripe_image.cpp) | `4ec921d3637a9d89c6d7d3fb9ebf31f4293a0750` | 1–554 | Pair independent data reads, verify both units, recover a single damaged member, and preserve the source comparison during sealing. |
| [Protected stripe audit fixture](../../tests/test_protected_indexed_image.cpp) | `8780a225333810b7fe2573010518b9c3e1eb556c` | 1–1,357 | Bound healthy audit reads and require exact CPU recovery and degraded reporting after a corrupted paired read. [Matched reopen and fallback evidence](../evidence/cloud-paired-stripe-audit-2026-12-03.json) |
| [Private seal verification](../../src/protected_stripe_image.cpp) | `1307f9c013742a442c2230adbc3bdcddcac48142` | 1–582 | Pair target units within one stripe, retain independent exact comparisons with the source, and keep recovery and new-seal publication decisions separate. [Matched sealing evidence](../evidence/cloud-paired-seal-verification-2026-12-04.json) |
| [Private seal verification fixture](../../tests/test_protected_indexed_image.cpp) | `14188012b6432a8c5280cdb79d50c0d7e3fca1d2` | 1–1,383 | Count target reads before root publication, keep single-unit read compatibility, and refuse a changed target or source without selecting a root. |
| [Native snapshot inspection access](../../include/flitzfs/native_filesystem.hpp) | `f35066e7d1fb299921047f95c038b2b8c65c9946` | 1–900 | Give the internal footprint observer access to the already reopened indexed snapshot. |
| [Paged snapshot inspection access](../../include/flitzfs/paged_store.hpp) | `b765cc2432e05a6d157399a357e68b115a41cac9` | 1–541 | Declare the private observer access at the paged format boundary. |
| [Paged physical inspection contract](../../src/paged_physical_inspection.hpp) | `5bf7b5842fb2379bc6a4b6183f8897bfd2a8e5ec` | 1–31 | Report primary and peer addresses and the record byte extents for accounting. |
| [Paged physical inspection](../../src/paged_store.cpp) | `c434eef12ec759779682fbb55ce09c8ab5760c73` | 1–3,560 | Use checked index pages and record descriptors to visit reachable layout components. |
| [Published paged root census contract](../../src/paged_physical_inspection.hpp) | `7c14012712c87a0a15b0de4421c1d8a20c52ea75` | 1–54 | Visit distinct durable root inventories and expand mirrored frames into their exact byte intervals. |
| [Published paged root census](../../src/paged_store.cpp) | `057a568add2da8843833d0bbf9f8e1c74d3c5683` | 1–3,813 | Reuse ordinary root admission, verify each reachable paged inventory and recheck the selected and alternate roots after visiting. |
| [Native root census route](../../src/native_filesystem.cpp) | `f28947a2724b5ac6ee770d83dab7cd76c4037e31` | 1–3,195 | Forward the census from the current ordinary indexed snapshot and refuse non-indexed or sealed volumes. |
| [Published root census controls](../../tests/test_mirrored_payloads.cpp) | `c1bfb55010fdf907f8b1bd743a718a68f808da23` | 1–1,163 | Check decoded data against every mirrored segment at 4 KiB and 64 KiB. Cover compact slots, the first root fence, independent fallback and refusal of obsolete or damaged input. |
| [Dense selector inspection access](../../include/flitzfs/native_volume_file.hpp) | `1fca309d3aaa811cbb8423a61aaa193ea4900f1a` | 1–252 | Keep the composed diagnostic inside the volume owner's bounded read-only region opener. |
| [Alternate selector access](../../include/flitzfs/volume_head.hpp) | `9401c042c6a29b3f5bff3ca1534771e5008bf508` | 1–164 | Expose a distinct alternate only through the private validated selector route. |
| [Bound alternate selector](../../src/volume_head.cpp) | `15e56cde459fa2efb9d45f963cfb352b815f4fea` | 1–536 | Return the older intact selection after the existing successor constraints pass. |
| [Dense published image visitor](../../src/paged_physical_inspection.hpp) | `02efa27ca1d270b72da180627b41bb95f7d7b08d` | 1–69 | Bind each paged record to its checked enclosing image and logical offset in the dense file. |
| [Dense volume root composition](../../src/native_volume_file.cpp) | `fbe1234431573ca3c693127f61d9f061de013c86` | 1–1,066 | Walk both validated selectors, check mapping of every required window and recheck selectors and allocation metadata under the read lease. |
| [Dense interrupted selector census](../../tests/test_native_volume_file.cpp) | `9faa876d1cdb4491dc2f2a5fb7e678222f175ef5` | 1–5,652 | Compare both images against independently decoded selector slots and replica geometry at each settled cut. Require an early refusal when allocation is unsettled. |
| [Interior allocation quote contract](../../src/dense_volume_backing.hpp) | `4df6aa00403ecf1c18bcc585e79f5b93336621a1` | 1–115 | Return mapped retirement and a packed geometry floor from ordered logical ranges under an explicit work budget. |
| [Bounded interior allocation quote](../../src/dense_volume_backing.cpp) | `3f2692b690e44753667efba94de00d8d97baebbc` | 1–1,470 | Reuse the settled map and bounded run counter. Refuse overlapping ranges, exhausted work and pending allocation changes without provider I/O. |
| [Interior quote controls](../../tests/test_native_volume_file.cpp) | `d1b87791a746db053cfbd1c7c5e7c540d0e324db` | 1–5,661 | Check a mapped range and a hole, budget exhaustion, overlaps and refusal before the allocation fence. |
| [Indexed footprint dispatch](../../src/native_filesystem.cpp) | `d6a0d83c68f582236270ccb8c9fd4e739409d514` | 1–3,148 | Route the internal indexed observer to the selected paged snapshot. |
| [Dense mapped byte contract](../../src/dense_volume_backing.hpp) | `c6c1d06a9c348e2c20ed7faab3897b43ee9570d5` | 1–59 | Expose read-only accounting for a bounded aligned range. |
| [Dense mapped byte accounting](../../src/dense_volume_backing.cpp) | `9bdf2c959815f6c8d778b283012742b1bed7de3b` | 1–1,269 | Sum occupied logical slots on a settled map using the existing gap count on the selected range. |
| [Selected footprint profile](../../tests/profile_dense_rewrite.cpp) | `55319545946e4701b99b8a5e12b8806a973d1b0c` | 1–417 | Reconcile native objects, copy protection, dense mappings and file extent after independently verified retirement. [Matched footprint evidence](../evidence/cloud-selected-footprint-2026-12-03.json) |
| [Volume selector read contract](../../include/flitzfs/volume_head.hpp) | `cd90b93fa14cd415b83a0a891269c0d8fdb8b7ae` | 1–159 | Expose degraded independent reads while retaining strict writable admission. |
| [Volume selector peer reads](../../src/volume_head.cpp) | `c649ebc6fe403168c2c68c47aca1191e41b8efda` | 1–510 | Isolate provider errors by slot on read-only opens and verify the image selected by the survivor. |
| [Volume file selector admission](../../src/native_volume_file.cpp) | `1592207ce3ed033518b1c9e7f700e9ae611ac0ac` | 1–950 | Keep writable range selection strict and permit confirmed read-only selection through one unreadable slot. |
| [Session writable selector audit](../../src/native_session.cpp) | `8eda31a26ea622066d05ad2f5fd5d7ae1908f025` | 1–2,250 | Require both selector reads before any selected-image recovery or writable admission. |
| [Native RAM read fault model](../../tests/native_fs_fixture.hpp) | `89251e47c621b97ed95c03625430bb97d0090816` | 1–258 | Model a provider read error at selected offsets without modifying stable bytes. |
| [Volume head unreadable peers](../../tests/test_volume_head.cpp) | `d082f4843a0c22ec1a317e5240ca76bf31c655ca` | 1–475 | Check legacy and compact selection, exact image retention, missing selected images and writable refusal. |
| [Volume file unreadable selector](../../tests/test_native_volume_file.cpp) | `2ab01d7277355edd33a1475e973153050a9b3b63` | 1–4,022 | Exercise both selector slots through the combined volume-file inspector and resume entry points. |
| [Dense seal diagnostic contract](../../include/flitzfs/native_session.hpp) | `dec10d152ffd6c9a2cfe36331e8ea15505e11016` | 1–685 | Expose scoped estimates and distinguish fully packed size from temporary file extent. |
| [Dense seal allocation estimates](../../src/dense_volume_backing.cpp) | `93ca16e59dc1dd797de26dc26dde0bf16089627a` | 1–1,304 | Count remaining ownership, missing advice slots and geometric staging with checked directory placement. |
| [Dense seal allocation inputs](../../src/dense_volume_backing.hpp) | `3bd557bc19bec409464545cc2a513558008f9094` | 1–71 | Bind the source and advice ranges to the two candidate bounds in bytes. |
| [Session seal footprint entry](../../src/native_session.cpp) | `103d657aff5e2aa25edfdb88eb2438e2a04cc71f` | 1–2,254 | Expose the same diagnostic under the serialized session owner. |
| [File reclaimer seal footprint](../../src/native_volume_file.cpp) | `de8e1862dcb485eecadd3e5cb576e250df5bc56e` | 1–962 | Reuse the actual file-backed plan and read the earlier image allocation only when eligible. |
| [File reclaimer planned allocation](../../src/native_volume_file_reclaimer.hpp) | `ac560ebdd05541b9dc86c27449daf4b0c7132916` | 1–85 | Keep sealed allocation and staged footprint in the existing plan. |
| [Revision seal bound witness](../../tests/profile_dense_rewrite.cpp) | `fa17689cbe7044082be5214bfede29adabb6dbfc` | 1–440 | Check zero-I/O estimates against observed staging and settled extents in the matched profiles. |
| [Dense seal footprint fixtures](../../tests/test_native_volume_file.cpp) | `ad3bff7274a3c5c070b0d9382ab8773775e7ec9f` | 1–4,048 | Cover unmapped and unsettled sources, missing advice, holes and directory boundaries. |
| [Repeated dense volume lifetime](../../tests/profile_dense_rewrite.cpp) | `5e12410687daab8b28a0e6e478c529e658b74b09` | 1–540 | Repeat exact selected and retained checks around quiet-period reopen, edit, grouping and scrub. |
| [Matched grouping and sealing profile](../../tests/profile_dense_rewrite.cpp) | `cad71f2e39b6890d4af74f640221cc452a0a4f60` | 1–545 | Attribute complete bytes at the initial and final checkpoints, and compare deferred sealing with independent encoding under the same reader lifetimes. |
| [Replay a single or recurring seal](../../tests/profile_dense_rewrite.cpp) | `2fe2ce8c904c353d6318c92440c337034070da9a` | 1–553 | Match zero, one and multiple edits through repeated opens. Record settled size and owner byte and fence work while checking retained and selected bytes independently. |
| [Dense seal funding contract](../../include/flitzfs/native_session.hpp) | `cfe5b8b679cc22ce3676476c2a936acb9d4fab88` | 1–784 | Offer the planner charge and read-only input-credit snapshot with the relevant packed extent bounds. |
| [Shared seal funding calculation](../../src/native_session.cpp) | `a7caaa59bc569c92fc92db84c0f16c0e46508c61` | 1–2,319 | Use the same settled-credit calculation for the quote and actual admission. Preserve the saved settlement, local screen floor and positive-charge check. |
| [Bind seal funding to the file-backed plan](../../src/native_volume_file.cpp) | `5e0b9b0bfffc369df936f746cbcbbbcde9b197c7` | 1–989 | Compute funding from the same workspace and backing plan used to price the settled dense footprint. |
| [Seal funding and provider write profile](../../tests/profile_dense_rewrite.cpp) | `eba6d7f8f1f71565462e32c4145e7e7359bf4973` | 1–561 | Compare before-work quote and actual settlement traffic. Check no provider I/O or admission occurred while quoting. |
| [Seal funding and durable journal reservation](../../tests/test_native_volume_file.cpp) | `5d6e6d15e8d586c3f9401f6501438284d7c5da95` | 1–5,501 | Match the quoted required input with the actual advisory settlement increment at seal start, then confirm sealed CPU recovery. |
| [Reclamation step action contract](../../include/flitzfs/native_session.hpp) | `7bdc6a4a184caf7dc3884534a8940ab09138a3a3` | 1–800 | Report the backing action from the same serialized operation that supplies progress. |
| [Reclamation action session route](../../src/native_session.cpp) | `9280f4935b5998e39479e0d2f22d5d24b41fde53` | 1–2,322 | Forward the typed result and preserve both progress-only entry points. |
| [Classify actual reclamation steps](../../src/native_volume_file.cpp) | `268f452adf069e42b769227a1cb4466322673f13` | 1–993 | Record preparation, workspace release, publication, inactive retirement, catalog release and tail work at their dispatch sites. |
| [Reclaimer step result](../../src/native_volume_file_reclaimer.hpp) | `1f1ad36b86ace4c69b069e867b1f23dd8c42326c` | 1–91 | Carry action and progress for the shared advance and sealing routes. |
| [Reconcile provider traffic by reclamation action](../../tests/profile_dense_rewrite.cpp) | `60794ccc57ba6b546067ea56b591d22bc18aa057` | 1–588 | Measure bytes and fences per serialized step. Check that the action totals reproduce every settlement. |
| [Sealed reclamation action witness](../../tests/test_native_volume_file.cpp) | `fa68079bf7a232eba1dbd044b1432e2b2f5f2669` | 1–5,508 | Check action labels during the matched durable reservation, publication and physical settlement before independent CPU reopen. |
| [Paired selector verification route](../../include/flitzfs/volume_head.hpp) | `90f8b6474301d90fda4cf2662e8e040e6dac763d` | 1–163 | Expose the full paired proof only to the file reclaimer while retaining the independent reader entry points. |
| [Batched paired selector readback](../../src/volume_head.cpp) | `b84dde440d8d3e420dea76ce0dc67d6e88aefc4e` | 1–533 | Collect the full contiguous slots together and validate each slot before accepting the retained selection. |
| [Require both slots before range release](../../src/native_volume_file.cpp) | `84031a69ab62a92ac38d2859ab8f093a6822a28c` | 1–992 | Keep the selected range binding and forbid release when either complete selector verification fails. |
| [Coalesce known extended anchor readback](../../src/dense_volume_backing.cpp) | `f05f5099be78aeaba6292a730e24345de54f0e49` | 1–1,423 | Use the observed extension geometry for a single read of each known version-2 peer and retain the header-derived path for initial open. |
| [Fill relocation scratch through exact reads](../../src/dense_volume_backing.cpp) | `a9c27834ff75b00e1da88815ce6c490c9b4408de` | 1–1,429 | Use two disjoint spans of one scratch allocation. Read each span fully before copying or comparing bytes with `memcmp` and keep the comparison before publication. |
| [Refuse incomplete relocation payloads](../../tests/test_native_volume_file.cpp) | `241da6f3fc1674d60fa040714f2c71fde1228bef` | 1–5,560 | Exercise unreadable source and destination bytes and a last-byte readback mismatch. Confirm the allocator fences before metadata publication and independently reopen the retained mapping. |
| [Selector refusal and relocation request controls](../../tests/test_native_volume_file.cpp) | `472bd4e41d5c9e7c9ea90a3ff494c2319375a455` | 1–5,538 | Verify single-read refusal with corrupt padding or unreadable bytes at both units, and count cross-group reads over the existing interruption fixtures. |
| [Reclamation provider read-call accounting](../../tests/profile_dense_rewrite.cpp) | `550871aa0a5d045f42409e55dfc6905074347e53` | 1–593 | Reconcile provider read requests alongside byte reads, writes and fences by selected backing action. |
| [Paired seal workspace comparison](../../tests/profile_dense_rewrite.cpp) | `9d91080a0097ab9b790b22ae2eff802b00e352d7` | 1–646 | Offer bounded private memory only in the explicit profiling arm. Reconcile backing work separately from volatile lease traffic, require successful release and verify exact selected bytes across reopens. |
| [Seal workspace quote contract](../../include/flitzfs/native_session.hpp) | `c07172e67cb0267906c618f339ce904bbb51830d` | 1–807 | Document workspace-specific estimates and separate the private lease capacity from the backing write quote. |
| [Session workspace quote entry](../../src/native_session.cpp) | `af92a5539ff67034625c1b0f0585f2ad718f4143` | 1–2,326 | Route both quote forms through the serialized reclaimer and keep the no-argument file quote. |
| [Workspace quote planner interface](../../src/native_volume_file_reclaimer.hpp) | `28d5f0c745000a3d22c20ba2cd6f276c7d22361e` | 1–92 | Carry an explicit allowance into the read-only footprint calculation. |
| [Workspace-specific footprint and funding](../../src/native_volume_file.cpp) | `619a48033b1ff4f9a5d69f4010c30bcf50272e3d` | 1–995 | Price the same workspace and backing plan used for staging and retain the settled-source and spare-range checks. |
| [Workspace quote calibration](../../tests/profile_dense_rewrite.cpp) | `5c03d74bc16ed70efd9aac712235acbb8f6a66e4` | 1–656 | Match the required lease and durable journal debit to observed work. Check the quoted peak and settled file bounds. |
| [Seal timing and ordered edit replay](../../tests/profile_dense_rewrite.cpp) | `4bc37f93552fa90646bc943efe4b61dea0056c1e` | 1–708 | Honor scalar and bounded per-reopen edit counts. Keep edit bytes fixed across burst order and compare one early seal with a priced offer after the first reopen. Verify retained and independently opened bytes before reporting the outcome. |
| [Price every timed seal opportunity](../../tests/profile_dense_rewrite.cpp) | `3d83644b72bda458d77e187e4336cdf9a617c1a1` | 1–718 | Offer one priced seal at a validated point before or during the reopen sequence. Preserve the established timing aliases and ordinary observations around the offer. |
| [Control edit locality during seal replay](../../tests/profile_dense_rewrite.cpp) | `ca3283a386c61d7ade0e25ece9ccd34c0e1c5dba` | 1–764 | Distribute equal edit input across explicit retained files, hold the previous contents through writes, and verify exact namespace and payloads after independent reopen. |
| [Group and seal the same retained cohort](../../tests/profile_dense_rewrite.cpp) | `5d225e2a5e36642ef1c16752a179426bfea316b5` | 1–807 | Offer the same timed memory seal after grouping and attribute first and warm handle backing traffic with exact range readback. |
| [Stage the mixed Go revision fixture](../../tools/dev/stage_mixed_go_corpus.py) | `ecc3c6a31747562d675b711fe99519e87f6b420a` | 1–82 | Rebuild the recorded corpus from commit-pinned publisher bytes and deterministic controls. Verify each member and the complete named fixture before exclusive output. |
| [Native floor query declaration](../../include/flitzfs/native_filesystem.hpp) | `1efec5e1546e1018b94e3c3fd0e1a4c47a90b8f4` | 1–922 | Expose the private geometry check to indexed maintenance. |
| [Opt-in grouping floor contract](../../include/flitzfs/native_maintenance.hpp) | `8d63a53932fd24e1972db308067814ceaf0882c9` | 1–94 | Admit explicit floor screening and report the count of screened checkpoints. |
| [Paged record floor interface](../../include/flitzfs/paged_store.hpp) | `a5eac1573bc25e7b2df99be3a47858d82f403b0b` | 1–586 | Keep the packed geometry comparison within the native writer and paged store. |
| [Preserved native record floor](../../src/native_filesystem.cpp) | `9220929ed54483205adf6c819abf78ce1cc523a6` | 1–3,178 | Derive the minimum from retained extent records and the namespace record. |
| [Refuse only the current checkpoint](../../src/native_maintenance.cpp) | `0636f4288b8d0900a20cc28cac1d62259f91ccf0` | 1–1,783 | Respect normal admission, keep advice service eligible and discard the proof after generation or image changes. |
| [Compare upper and lower packed bounds](../../src/paged_store.cpp) | `b7da6064278931fadd38bd6c03a744438275e49c` | 1–3,731 | Use the same packed geometry as publication pricing and fall back to discovery if the proof is unavailable. |
| [Matched floor screening profile](../../tests/profile_dense_rewrite.cpp) | `704733d2069d2d397a7fe82b90f870768ec4383d` | 1–811 | Expose the opt-in screen in the mixed replay while preserving the original profile. |
| [Checked floor and above-floor controls](../../tests/test_native_group_maintenance.cpp) | `f8984fd600650a77fc3052f1b793d00993d91e4e` | 1–5,710 | Compare read traffic, verify foreground deferral and recheck after a new checkpoint. Preserve a profitable 64 KiB group and independently verify selected and held bytes. |
| [Scoped group decision metadata](../../src/native_filesystem.cpp) | `05669e7b99c97688cc8b7c5b0445a73379b50eb1` | 1–3,179 | Use checked metadata scratch on the fresh snapshot for one group publication decision. |
| [Indexed sampling interface](../../include/flitzfs/native_filesystem.hpp) | `1d922f4820d928514e4e6701afdd017f9ffc1228` | 1–923 | Offer the caller's checked query state for a bounded maintenance sample. |
| [Indexed sampling query scope](../../src/native_filesystem.cpp) | `d289cfdacc8da24eb58f2769f9f5384970566cdf` | 1–3,185 | Reuse caller-owned metadata on a checked snapshot and clear it on allocation or integrity failure. |
| [Indexed sampling window](../../src/native_maintenance.cpp) | `9d56355d04376a75e93b1ab408810dfe7f4b7337` | 1–1,789 | Keep one bounded query state through successive samples, and release it before ranking or batch preparation. [Matched evidence](../evidence/cloud-group-sampling-metadata-2026-12-04.json) |
| [Indexed sampling checkpoint regression](../../tests/test_native_group_maintenance.cpp) | `502bbc5036d7a8ac6b3e16f0dcbb182aea93f06b` | 1–5,739 | Check warm samples on both failure units and force a fresh lookup after a namespace update before confirming the profitable group and bytes. |
| [Group encoding floor for the checked change set](../../src/paged_store.cpp) | `07fb3dc40c1dbceb9e0d0a585c20a6dd1e2d3b16` | 1–3,761 | Price shared membership before encoding, retain the smallest rebound length across alternatives and preserve strict checked publication. |
| [Paged root in compacted admission](../../src/paged_store.cpp) | `8c599fef921ea42653dce20e1f0a368943ca41b4` | 1–3,765 | Retain the freshly verified root and lookup paths through delete validation and packed inventory. [Matched evidence](../evidence/cloud-group-pricing-root-2026-12-04.json) |
| [Independent packing policy](../../include/flitzfs/native_maintenance.hpp) | `1ce51e8a1153a1d49ffd9632fab316297649d948` | 1–98 | Expose the opt-in screen and count pre-preparation refusals independently. |
| [Independent packing writer entry](../../include/flitzfs/native_filesystem.hpp) | `eeff8ae6489c4c949bd3401c01febbb2eaa96b4b` | 1–924 | Keep the packed quote internal to the serialized maintenance writer. |
| [Independent packing writer dispatch](../../src/native_filesystem.cpp) | `be136ca2e55c34894f4cb027b3e69bdd5e20832f` | 1–3,189 | Route the candidate through the checked indexed snapshot with ordinary error handling. |
| [Independent packing view contract](../../src/native_indexed_volume.hpp) | `514b8aafbe8acca6ecf24d46fe872076e9fff2fa` | 1–355 | Offer the packed floor check on the selected indexed checkpoint. |
| [Independent packing bound](../../src/native_indexed_volume.cpp) | `0906f61d911fd58f64f65a967deb275f883c5bbb` | 1–3,727 | Bind every member and price optimistic rightmost page retirement and the mandatory namespace rebound. [Matched evidence](../evidence/cloud-independent-pack-floor-2026-12-04.json) |
| [Append frontier declaration](../../src/native_name_index.hpp) | `659b94f67bcf932389842257d0eae4e34f707dc3` | 1–119 | Expose the old pages an insertion after all existing parents may replace. |
| [Append frontier traversal](../../src/native_name_index.cpp) | `9b6488d4d601bc26f22dd8f248dee84dd6f36e23` | 1–807 | Validate the key ordering through the checked rightmost route. |
| [Checkpoint-bound pack refusal](../../src/native_maintenance.cpp) | `ac6b03e52956238d97c8cf3a41f4d2daae3684b1` | 1–1,803 | Keep the ordinary selector and charge an opt-in refusal to one candidate opportunity and one generation. |
| [Snapshot pricing lookup reuse](../../src/paged_store.cpp) | `a65b6abcd150be11ea35508a23f05a1f9c13a36b` | 1–3,767 | Reuse the active query's checked paged paths for the optimistic packed estimate. |
| [Live pack-floor replay](../../tests/profile_dense_rewrite.cpp) | `b84ada5ee0dac419104f19a7e3aaf898dd88b348` | 1–815 | Compare opt-in direct packing with ordinary discovery under the same edit schedule. |
| [Live pack-floor regressions](../../tests/test_native_group_maintenance.cpp) | `86989ca41c230f7027f3c3dac25cfcdd3ad6306f` | 1–5,822 | Verify exact refusal, stale revisions, changed geometry with the same member IDs, and a profitable 64 KiB direct pack. |
| [Reuse the current group member inode](../../src/native_indexed_volume.cpp) | `7240d43864a636870086eeb8cf5fda3a9fb44d25` | 1–3,701 | Reuse an inode check across consecutive member extents. Verify each member mapping and revision and retain the compacted-size comparison. |
| [Workspace quote controls](../../tests/test_native_volume_file.cpp) | `0a1897bd927aa28ebc7d77b84e99a404fb55ac76` | 1–5,550 | Refuse a sub-unit allowance without I/O or fallback. Compare both quote amounts on the same source and retain the file path's journal and independent reopen checks. |
| [Frozen Go corpus reconstruction](../../tools/dev/build_frozen_corpus.py) | `b4774ee3f47401b183841ab959554bf177883a49` | 1–111 | Keep both nested Go sizes under the same byte cap and verify exact publisher blobs, generated bytes and final fixture digests. |
| [Catalog absence proof contract](../../include/flitzfs/indexed_coherence.hpp) | `4361524f2f60c1d1c77f1596f1cdf360f1d38ac9` | 1–132 | Expose a no-I/O proof for exact and bounded alternate queries within one checked snapshot. |
| [Catalog query accounting](../../include/flitzfs/native_maintenance.hpp) | `de675ff3f1c6107c772739dfc354dc80160e0646` | 1–86 | Report checked probes and read-free absence proofs separately. |
| [Paged cached range query](../../include/flitzfs/paged_store.hpp) | `754f93b80187593a74964267c3708206c267e31c` | 1–542 | Keep cached absence internal to coherence lookup and revalidate every positive object. |
| [Catalog absence binding](../../src/indexed_coherence.cpp) | `1f11812a41f9ed9966b633a185fb4c8ed0cae341` | 1–391 | Keep primary and alternate key derivations distinct, and validate an alternate cursor before checking absence. |
| [Bounded catalog dispatch](../../src/native_maintenance.cpp) | `6169165a7aa127eda270a779fe9e139d89c10d26` | 1–1,771 | Consume cached misses in sequence while retaining one possible provider lookup and the ordinary live candidate checks. |
| [Shared paged successor walk](../../src/paged_store.cpp) | `04047998fcf3133b9ffeb203725f9aa06e9d2138` | 1–3,591 | Share successor navigation across full reads and no-I/O absence proofs with an explicit unresolved state. |
| [Catalog absence and ordering fixtures](../../tests/test_native_group_maintenance.cpp) | `0d6fc1684359ed033183bbb6a6ec390586b61ef5` | 1–5,516 | Verify reserved bounds, old and new snapshots, ordered alternates, unreadable payloads and per-opportunity limits. |
| [Foreground and catalog rebinding replay](../../tests/test_native_group_maintenance.cpp) | `9fcfb945e2d387c32706ad2dc81cf3b8690f623b` | 1–5,566 | Verify that foreground deferral preserves both lookup budgets, a newly bound generation yields a live alternate, and independent reopen preserves every file. |
| [Funded catalog generation replay](../../tests/test_native_group_maintenance.cpp) | `dea9390c7172228357c11205677c77783cdee7c0` | 1–5,657 | Reuse the same writer and controller through a paid generation update, verify its input charge and older snapshot, and recover the newly nominated group and sparse credit files. |
| [Indexed batch read contract](../../include/flitzfs/native_filesystem.hpp) | `8f7f666ab5fef5bcfa4672c2318689b049228467` | 1–901 | Document base reuse within the existing request and its original verification rules. |
| [Indexed batch read implementation](../../src/native_indexed_volume.cpp) | `9103468eb98f2958d41947b12a11c98265dcb33e` | 1–3,657 | Keep one verified base for the batch, share ordinary read logic, and retain every member and backreference check. |
| [Indexed batch read inputs](../../src/native_indexed_volume.hpp) | `a096be9c5d7a1e6e9a396ef2fcc74f4a52588dc9` | 1–349 | Pass caller-owned checked base storage to the common read implementation. |
| [Indexed grouped batch fixtures](../../tests/test_native_indexed_volume.cpp) | `cd322738cdbf6d3d67c51e3f51a11482e206b05c` | 1–3,126 | Compare exact ranges and EOF, scoped anchor reuse, both failure units and independent verification of surviving and unreadable copies. |
| [Indexed handoff query scope](../../src/native_indexed_volume.cpp) | `02ab7a335be449daf5a1ddf6756d9700d5ab2fe1` | 1–3,661 | Retain checked index pages separately through exact and projected inode comparisons, then release them before publication. |
| [Indexed handoff regressions](../../tests/test_volume_head.cpp) | `c6b1cfd03e6057a0a81d9b82f3e5f5ac0da2f511` | 1–551 | Compare ordinary and packed inode copies through public selection, reject a valid but different file, and verify the independently reopened namespace and data. |
| [Shared dependency recovery fixtures](../../tests/test_native_volume_file.cpp) | `ed01633fbd62c1b9abe71c77c23063d212ad9225` | 1–4,148 | Verify whole-image and selected-file recovery with a surviving shared base, scope failures to its members after losing both copies, and preserve the independent prefix, suffix and witness. |
| [Sealed dependency recovery fixtures](../../tests/test_native_volume_file.cpp) | `cf55829a027171b2b85c01414fa1c7fbad5036f1` | 1–4,237 | Recover both members through surviving stripe parity, refuse a lost data unit when parity also fails, and distinguish co-located and tail-owned ranges. |
| [Damaged-chunk salvage](../../src/cli.cpp) | `e11e809a2c3e9424bd6c92fa5f7ee6adcd5cfc06` | 1–363 | Use bounded extent probes, retain their verified contiguous bytes after a source recheck, and preserve the failed-export status. |
| [Damaged-chunk recovery fixture](../../tests/test_native_volume_file.cpp) | `02fc0b90ecd1a86c954dd68a93261874f08e21ba` | 1–4,277 | Build a compact RAM fixture with mirrored faults at the first, interior and final extents. |
| [Portable salvage prefix qualification](../../tools/ci/check_portable_cpu.py) | `db69aa189374a6f25ad9c1816e7f58734a2a4768` | 1–547 | Check exact prefixes, whole-image refusal, source preservation and a destination write failure within the fallback. |
| [Windows CPU loader and degraded recovery checks](../../tools/ci/check_portable_cpu.py) | `a9532e6ed79a951a9ef13a731ef2dd59b20a72a2` | 1–555 | Reuse the portable Windows dependency inspection for staging. Verify exact extraction with one unreadable packed directory peer and release the verified temporary output. |
| [Preserve portable qualification failures](../../tools/ci/check_portable_cpu.py) | `b8e3a24d25d1f34ca41c98fb727edc1b72bfd044` | 1–609 | Bind failure evidence to the exact staged bytes, last command and completed checks. Keep the original error and preserve existing receipts. |
| [Bounded range salvage](../../src/cli.cpp) | `5d0cccc4f64999830276f24b1221aa350a258894` | 1–399 | Check offset and length before exclusive output, align read boundaries and recover the verified prefix relative to the requested start. |
| [Portable selected range recovery](../../tools/ci/check_portable_cpu.py) | `20c31fafd8a2ba41ebd47db4f43114a2df20826a` | 1–660 | Check sparse ranges in both layouts, a suffix beyond damage, failed unaligned reads and writes, and refusal without source or destination changes. |
| [Retain failed portable qualification reports](../../.github/workflows/portable-cpu.yml) | `a679fc010a2ce7f193dd4da4cf11d50fdb8ef6d1` | 1–114 | Upload the failure receipt when the qualification exits before its normal report. |
| [Recovery companion staging](../../tools/ci/stage_volume_app.py) | `b307fd144bb0431c6563f210de9038f957bae70f` | 1–131 | Accept the optional console executable, validate CPU dependencies and preserve its exact staged bytes and manifest entry. |
| [Same-build recovery target](../../CMakeLists.txt) | `ebb85d87b5f510769c8561ec109f24fed69c429d` | 1–1,509 | Build the portable CLI before staging the Windows GUI bundle and pass the exact target file to the stager. |
| [Build recovery fixtures with Explorer](../../tools/ci/build_windows_native.ps1) | `39279aca8b8e4c312ce345780b740f1937ee8a0f` | 1–95 | Build the recovery fixture generator alongside the helper and callback harness. |
| [Standalone recovery qualification](../../tools/ci/check_explorer_app.py) | `c070ce5a0093e464e3a28ff00ef5cbfb8877f2fe` | 1–181 | Recheck companion manifest rows and build bytes, then isolate the recovery executable and retain process and exact export evidence. |
| [Stage and build-binding models](../../tools/ci/test_stage_volume_app.py) | `e1bf872c47a8056cf73ca7cce12c37c6351b7db1` | 1–100 | Check the old standalone stager form, companion role and dependency refusals, exact bundle contents and build mismatch. |
| [Explorer companion qualification workflow](../../.github/workflows/volume-app.yml) | `42b9f4e6434e8cd4dc795a4160d91299e8a90f61` | 1–201 | Include the recovery stage tests in the existing CPU Explorer build and qualification. |
| [Indexed inode frame decoder](../../src/native_filesystem.cpp) | `8f7e445ec69385de1d63ca23de7e1313668340c7` | 1–3,156 | Validate inline data in its original frame and materialize owned bytes for normal readers and edits. |
| [Packed inode audit input](../../src/native_indexed_volume.hpp) | `a5c9be00bb892ed6013a486f06c5668ac01c21fc` | 1–356 | Bind borrowed inline data to the caller's frame and carry explicit inline membership into audit accounting. |
| [Packed inode audit accounting](../../src/native_indexed_volume.cpp) | `3c9b8870d10a7b56ec6ba3083f3b459878900661` | 1–3,686 | Validate packed rows during namespace and replica walks, and account for each inline file without an owning copy. |
| [Packed inline validation fixture](../../tests/test_native_indexed_volume.cpp) | `0ae66b41c91436fd605f133ea86fad98828d3757` | 1–3,129 | Refuse an untrimmed inline suffix even when the enclosing object and inode page framing are valid. |
| [Shared indexed inode frame decoder](../../src/native_filesystem.cpp) | `e3bfb52af11ce55646f23c6fc21b51487d4d10ce` | 1–3,152 | Keep one checked decoder and one explicit operation for owning the inline suffix. |
| [Indexed inode frame contract](../../src/native_indexed_volume.hpp) | `df36848204faa5bfd0cad1bc13a2830dde4c438b` | 1–354 | Keep the borrow tied to the input frame and route owning readers through the same validation. |
| [Standalone inode audit](../../src/native_indexed_volume.cpp) | `45e4b2cc2cb63e9924e0a9925b0dcfc68c5b5a0c` | 1–3,691 | Check the lifetime markers before passing owned metadata and inline membership into the namespace and inventory audits. |
| [Standalone inline validation fixture](../../tests/test_native_indexed_volume.cpp) | `df1f88f4c1fd1099dc632f5224db691859a8481c` | 1–3,142 | Refuse an untrimmed inline suffix inside an otherwise valid mirrored object. |
| [Namespace object lookup scope](../../include/flitzfs/paged_store.hpp) | `cecd73a06bed88bb2e74be26e265585af0509dad` | 1–547 | Own optional checked lookup storage within one namespace audit and release it before the physical inventory. |
| [Checked paged tree lookups](../../src/paged_store.cpp) | `0718d97071a9092d55520faf5fa10dcb6fda184a` | 1–3,641 | Bound retained parsed pages, match every full reference and fall back to ordinary branch and leaf lookups when retention is unavailable. |
| [Indexed namespace scratch allowance](../../src/native_indexed_volume.cpp) | `ed78f68058eb5d67936f9dc78fd3f4d759c8ca2b` | 1–3,693 | Share the namespace scratch allowance with the extent-owner list and reserve the independent inventory pass for fresh observations. |
| [Cached metadata replica fixture](../../tests/test_native_indexed_volume.cpp) | `9f4ca88b38d32ce8411676e41efaff9deac8dd86` | 1–3,181 | Inject a transient read fault on the independent observation of each leaf replica and verify degradation and exact surviving bytes. |
| [Seeded indexed reopen profile](../../tests/test_native_indexed_volume.cpp) | `127f0b530bd1788bd4d65a965ac19eadd96e10ab` | 1–3,214 | Run the three index layouts under ordered or reproducibly shuffled names, preserving prior packed profiles and independent byte readback. |
| [Indexed compaction settlement profile](../../tests/test_native_indexed_volume.cpp) | `c6bc46300408a30b53e2fef1732bb4f5dd7d69fb` | 1–3,294 | Count live replicated frames, publish the exact compacted image, verify the reader on the old checkpoint and reopen again after modeled retirement. |
| [Audited indexed handoff contract](../../include/flitzfs/native_filesystem.hpp) | `08096033b4da1023f0f81e6eb69a0dc5b4ba6c64` | 1–903 | Keep independent audit and already-audited byte comparison available at their existing ownership boundaries. |
| [Indexed compaction comparison](../../src/native_filesystem.cpp) | `ec40f97da2cba42190b899c000ed8fa651b5591f` | 1–3,159 | Apply the same layout, file-context and logical byte requirements to audited snapshots. |
| [Direct indexed handoff](../../src/volume_head.cpp) | `dfc30e1a44a1db5f931b6c48f3c7f6adf7d52ea1` | 1–514 | Compare the verified pair under both leases, recheck observations and reread source and target after the target fence. |
| [Fence-scoped replica fault](../../tests/native_fs_fixture.hpp) | `35ba814ad2c733189e21789c39dd434b799ea14a` | 1–260 | Allow an in-memory read fault only after its selected flush count. |
| [Post-fence handoff witness](../../tests/test_volume_head.cpp) | `3789415b27ce519bbef58c92d78a4ae35fa85814` | 1–580 | Reject a target peer fault after its fence and preserve the earlier selector for both modeled failure units and both handoff layouts. |
| [Fenced compaction target contract](../../include/flitzfs/native_filesystem.hpp) | `2889d58133b62a7d8436356b5ce30bc84a1fd5cf` | 1–904 | Pass the audited checkpoint into the independently reopened target's post-fence check. |
| [Fenced native target verification](../../src/native_filesystem.cpp) | `b6104e2402bc88735c37d163a51ef778ce8c57e8` | 1–3,165 | Reuse the decoded audit for an exact mirrored indexed target and retain the full native audit for other paged images. |
| [Direct handoff target proof](../../src/volume_head.cpp) | `4e4759f4f3adda54092873627aae941cd7619e28` | 1–516 | Reopen and verify the target before auditing the source and publishing either selector slot. |
| [Fence-scoped unreadable ranges](../../tests/native_fs_fixture.hpp) | `d3a213d8d0bff207e733950274f2e4801b4d670f` | 1–261 | Activate both transient corruption and persistent read refusal at the selected flush count. |
| [Fenced target data replica failures](../../tests/test_volume_head.cpp) | `dd67bb86ab1bd7acd65c9058e9b7c03ec8997c5d` | 1–588 | Refuse a corrupt peer or two unreadable payload replicas after the target fence and independently recover the earlier data. |
| [Fenced compaction checkpoint contract](../../include/flitzfs/native_filesystem.hpp) | `fd68f240becb1975cbc8fad6e07dc27b664a496e` | 1–904 | Reopen either side of compaction with its matching native audit evidence. |
| [Healthy source and degraded repair proofs](../../src/native_filesystem.cpp) | `5e06ab0a762eb47012e51738a079150cff28f2b2` | 1–3,167 | Verify stored replicas for an exact healthy audited checkpoint and fully audit degraded and other paged images. |
| [Fenced source recheck](../../src/volume_head.cpp) | `1d68ecb5e11ece712aef161b41cd123e471e3c48` | 1–517 | Reopen the source after the target fence, prove its protection and match the bound source before selector writes. |
| [Cross-backing fence fault fixture](../../tests/native_fs_fixture.hpp) | `24fb4be0c06fec79732a47be721175385ca99dfb` | 1–263 | Enable source faults at the target's selected fence count. |
| [Read size ceiling fixture](../../tests/native_fs_fixture.hpp) | `dbd7256526075454c2c5a0cda7bc5709e91f3356` | 1–265 | Model a provider that accepts single-unit reads and refuses the wider pair. |
| [Fenced source, target and repair witnesses](../../tests/test_volume_head.cpp) | `6431e7f32df4a149147bd3b0e05524286d42c4aa` | 1–615 | Refuse late source or target loss, preserve the earlier selection and publish a verified replacement for an already degraded source. |
| [Compaction publication source counters](../../tests/test_native_indexed_volume.cpp) | `134d75312b952c27bdb7063027f44a6db6ddb4ed` | 1–3,296 | Record source reads independently of target and selector traffic during the existing publication profile. |
| [Reopened compaction checkpoint contract](../../include/flitzfs/native_filesystem.hpp) | `0ade6e7cd1400f90e015370a2095ae9e6733fa10` | 1–904 | Recheck a newly opened compaction checkpoint using the matching native inventory audit. |
| [Reusable compaction proof](../../src/native_filesystem.cpp) | `7a791f53026aa32ca0e178ae741ea4aa15c22eaf` | 1–3,167 | Keep exact healthy mirror proof and the full paged fallback at both sides of the target fence. |
| [Reclamation coverage fixtures](../../tests/test_native_volume_file.cpp) | `826159973f57e076910316e8e5db3336cd98c40f` | 1–4,411 | Verify each surviving selector's image, exclude the other replica's bank when walking a frame, retain reader ownership through publication, and reconcile independently mapped dense ownership with retirement and file length. |
| [Shared base reader retirement fixture](../../tests/test_native_volume_file.cpp) | `40cfd60aae359f93f50bd278d123c0b6cd298b10` | 1–4,545 | Exercise both reader close orders at both failure units. Match the raw base record across held checkpoints, count shared units once and reconcile final range release with independently verified live files. |
| [Dense release-only scheduling](../../src/native_volume_file.cpp) | `7fd9c18043ee00ef4ade6f3a33fbebd8d56231ce` | 1–963 | Advance settled dense tail work in explicit release mode when the call cannot start an image. Preserve phase, selector and provider checks. |
| [Persistent reclamation API](../../include/flitzfs/native_session.hpp) | `b851c374f97212ebb01e34b84822c027abc32cc0` | 1–690 | Describe identity acquisition, supported work, failure outcomes and the return value for one serialized reclamation opportunity. |
| [Matched dense reclamation timing](../../tests/test_native_volume_file.cpp) | `c5130e0dae3f93d3792b5b4efb51a5fdb71395fd` | 1–4,647 | Replay the same writes before or after replacement. Verify held and recovered data, compare active free space and dense EOF, and check that release-only mode drains the eligible tail. |
| [Dense backing admission peak](../../tests/dense_file_fixture.hpp) | `1e31d75bff695cc55f21fa9397e0dd15d4927bc4` | 1–83 | Measure admitted growth under the same fixture lock as the live file extent and reset the observation at durable replay. |
| [Matched dense capacity pressure](../../tests/test_native_volume_file.cpp) | `8d0ffd3bd24bf2e01121ebb304bd12ff247ebaab` | 1–4,757 | Calibrate both limits from the same bytes. Verify refusal at the intended layer, unchanged durable state, reader retention and successful retry under the original limit. |
| [Dense reclamation estimate contract](../../include/flitzfs/native_session.hpp) | `02e30dcd6f10d78bef91f131207eed7bf7f39975` | 1–707 | Expose image feasibility and optional backing ends for both schedules under a protected append budget. |
| [Dense reclamation estimate admission](../../src/native_session.cpp) | `4641309feea2cd59166e496b2b92598ff0dacef3` | 1–2,263 | Restrict the cached estimate to raw, unsealed indexed sessions with resolved contexts and no staged copy or repair. |
| [Indexed compact copy bound declaration](../../include/flitzfs/native_filesystem.hpp) | `2fed31a32d50a7d1a1342a4a2fef5c6673118436` | 1–906 | Define the same-layout preserved-encoding bound and its unavailable value. |
| [Indexed compact copy bound](../../src/native_filesystem.cpp) | `53d418ce9ed7cd2f1b730668511be6fd5d68f1f3` | 1–3,173 | Reuse the existing compacted-size bound from the paged object's cached aggregate. |
| [Dense estimate ownership declaration](../../src/native_volume_file_reclaimer.hpp) | `c114ff71959583e11f99b541b312918cce0663fb` | 1–87 | Route cached image geometry and append demand through the paired range owner. |
| [Dense estimate geometry](../../src/native_volume_file.cpp) | `fcfe9f4b3231b8c3c8379f49edf8374be388ad31` | 1–972 | Check the empty alternate range, matched failure units and settled source extent before estimation. |
| [Dense reclamation allocation query](../../src/dense_volume_backing.hpp) | `a57a4a4cfaa356feaa8aa89b08d14762f9f5e708` | 1–79 | Document aligned range, copy bytes, protected growth and unsettled behavior. |
| [Dense reclamation allocation arithmetic](../../src/dense_volume_backing.cpp) | `99537310e080375cb947585fc0e9a47a16f5fa97` | 1–1,334 | Count missing allocator slots under a shared lock. Charge the source to both schedules and keep configured capacity and logical limits independent. |
| [Dense model admission calls](../../tests/dense_file_fixture.hpp) | `bd68b879a0bc1b2885694609aca2cda33c19c6f3` | 1–89 | Count provider admission calls separately from reads, writes and fences. |
| [Dense reclamation estimate trials](../../tests/test_native_volume_file.cpp) | `96d3cb017630cd07357e53c826a55b374db097d2` | 1–4,813 | Compare admitted ends and refused writes under distinct image, allocator and provider limits. Hold out a longer burst and verify no estimate I/O or allocation admission. |
| [Release-aware reclamation estimate contract](../../include/flitzfs/native_session.hpp) | `0925eccd88050e160a5b8bce02eb568c0048ebbf` | 1–711 | Report the peak with a source held during the copy and retired before the append, with existing EOF as a lower bound. |
| [Dense reclamation estimate declaration](../../src/dense_volume_backing.hpp) | `dcb8fcf03d9bc4c074dd2ba866398d3569579144` | 1–79 | Describe the supported append schedules and settled allocator dependency. |
| [Release-aware dense allocation arithmetic](../../src/dense_volume_backing.cpp) | `6d373ff145ae0317307b1cbb77bb6b1cc0e49c06` | 1–1,339 | Compute the maximum of the copy peak and append peak, and credit source bytes only after the copy fits. |
| [Fragmented reclamation estimate trials](../../tests/test_native_volume_file.cpp) | `9fa15e07723f5024a8c6ddc627d7dd3e77388402` | 1–4,959 | Verify fragmented ownership, distinct reader lifetimes, provider refusal and exact reopen after retry. Exercise directory slots and a copy that cannot fit while both images are allocated. |
| [Dense mapped range accounting](../../src/dense_volume_backing.cpp) | `2378080edd7883f88667f46a82fe8835d2f4c2dc` | 1–1,367 | Price an aligned range from a single intersecting run, a bounded count of its complement, or the exact interior. Preserve short-range write admission and clip both boundary runs. |
| [Dense mapped range cost and oracle](../../tests/test_native_volume_file.cpp) | `cc26cfa92230a07892aec2ca7ef61fc22aac4cf5` | 1–5,065 | Compare all aligned ranges against a slot oracle before and after retirement and reopen. Time dominant, narrow and balanced ranges on ordered and permuted maps. |
| [Budgeted reclamation query](../../include/flitzfs/native_session.hpp) | `653b92c151e3c6885eb0e93e8b11b53d3e3a506a` | 1–721 | Expose one visit budget and a distinct empty result for unavailable work. |
| [Reclamation query admission](../../src/native_session.cpp) | `dace5c1d95ed0943042603158147a588c7b0c1b2` | 1–2,272 | Share eligibility and current append geometry between full and budgeted queries. |
| [Paired reclamation query budget](../../src/native_volume_file_reclaimer.hpp) | `df720210f016f166503553843dfbe148c3a4ce60` | 1–88 | Route the optional visit budget with the source and target geometry. |
| [Dense backing reclamation query forwarding](../../src/native_volume_file.cpp) | `3e22156945aff2b0ff939fc9aae7d806bd3bc01f` | 1–974 | Preserve the paired range checks and pass the budget to the dense allocator. |
| [Dense allocation query budget contract](../../src/dense_volume_backing.hpp) | `62b449dc706149d78f656f1cb3bc5642c71d0858` | 1–80 | Define complete estimate, unsettled input and exhausted query outcomes. |
| [Bounded seal quote contract](../../include/flitzfs/native_session.hpp) | `c4f29007b8f41b5af883672d6f994337408178af` | 1–817 | Expose a complete or empty footprint quote for a specified workspace under a shared allocation run allowance. |
| [Bounded seal query geometry](../../src/dense_volume_backing.hpp) | `7d05b5db7e6ea2207042a3b731e3687c1a0c5ec5` | 1–91 | Document the common allowance across source and advice. |
| [Charge both seal allocation counts](../../src/dense_volume_backing.cpp) | `4518d0ffc6d4e61dc2fa36d2146411e0b98dcf94` | 1–1,434 | Reuse the settled map count for both ranges and return a quote only once neither count has exhausted the allowance. |
| [Forward the session seal budget](../../src/native_session.cpp) | `752ea1938b7ebb9c4f9ce7c5821ef06b0e19e335` | 1–2,334 | Preserve the full quote overloads and stop before planning when the caller provides zero visits. |
| [Reclaimer seal quote forwarding](../../src/native_volume_file_reclaimer.hpp) | `a8a71d20069c2d99285fea8918d63842919cf9a3` | 1–92 | Carry the optional visit allowance to the paired range owner. |
| [Bind the seal budget to the priced plan](../../src/native_volume_file.cpp) | `6add515683198e69e4c00dd93992e82ae5121642` | 1–996 | Pass the same budget to both footprint ranges and attach the existing funding quote after both counts succeed. |
| [Seal visit-budget fixture checks](../../tests/test_native_volume_file.cpp) | `dbe46e382658a496af43d2c321f097c125f03a9a` | 1–5,572 | Verify the exact shared boundary, the empty advice lookup, public file and private quote parity, and zero provider traffic. |
| [Same-observation workspace comparison](../../include/flitzfs/native_session.hpp) | `71b9a741da7111cda5da6497ac8bdb2357cc3ea6` | 1–827 | Expose complete file and memory quotes under one allocation allowance. |
| [Two explicit candidate geometries](../../src/dense_volume_backing.hpp) | `856aecdce78bfd6f0328d17f870e01d55c161288` | 1–104 | Pass each representation's sealed and staging bytes alongside the shared source and advice ranges. |
| [Price two workspaces from one count](../../src/dense_volume_backing.cpp) | `30f53ad7733ad2d46b68c619d629e72f426f4b0d` | 1–1,449 | Reuse the settled source and advice counts while calculating each candidate's separate extent bounds. |
| [Public paired workspace quote](../../src/native_session.cpp) | `9f3b73045e7b28c02257634b599735e6fc39352b` | 1–2,341 | Route the single and paired forms through the serialized file reclaimer. |
| [Shared seal plan construction](../../src/native_volume_file_reclaimer.hpp) | `2cb284685d8243eaec00c02232a81db488d22af9` | 1–93 | Declare one geometry planner for read-only quotes and funded admission. |
| [Bind each workspace quote to its funding](../../src/native_volume_file.cpp) | `e054a86baaacdc6ec5ffe29d96883196e80fb9ff` | 1–1,002 | Reuse plan geometry across the comparison and admission, and retain the established funding and workspace rules. |
| [Paired quote parity and budget controls](../../tests/test_native_volume_file.cpp) | `3c3b5e42fcc47adacc17afbb301893584a49c762` | 1–5,590 | Match each individual quote and require both geometries to fit within the exact two-visit allowance. |
| [Reclamation step classification](../../src/native_volume_file_reclaimer.hpp) | `082e57796da79b6737fe8d06f6a9977d814a8be1` | 1–100 | Carry the current repair generation, obsolete bytes or funded workspace geometry within one serialized advance. |
| [Reuse the current reclamation decision](../../src/native_volume_file.cpp) | `895b2fe0a77bf79427a234f155e7f8e4edba3e24` | 1–1,014 | Check image work once per advance and preserve catalog precedence, tail packing, repair, scratch admission, funding and selection checks. |
| [Native context lookup and capacity](../../src/native_session.cpp) | `1b72bcc8e340a29c4142546c60f1fbd2431eadae` | 1–2,364 | Address slots through transient tokens, check the owning session and full serial, and update the occupancy words at install and final release. |
| [Context recycling across occupancy words](../../tests/test_native_session.cpp) | `8e4fc6f43ab54099dd8ae56b995d0bfe4770b755` | 1–431 | At capacity, recycle slots across word boundaries and verify live bindings, stale alias refusal and zero backing reads for rejection. |
| [Live context and delete intent checks](../../src/native_session.cpp) | `a23fc10521adc77c3a9cce7c77ae4ef6f15b49db` | 1–2,377 | Visit occupied slots, keep pending inodes in a dense latch prefix and retain the publication boundary for runtime changes. |
| [Independent pending inode lifetimes](../../tests/test_native_session.cpp) | `cfcbf13af58766d3a82e79b6abfa15252aa9f6d4` | 1–466 | Retire and recycle separate delete latches under aggregate and Windows global disposition. |
| [Dense allocation query visit accounting](../../src/dense_volume_backing.cpp) | `6b27f9c6f22a665c3c69f08f684c0e3d1a5c01f0` | 1–1,388 | Charge probe and fallback scans against one limit, round the deferred append range and preserve full estimates. |
| [Budgeted reclamation query tests and profile](../../tests/test_native_volume_file.cpp) | `0243d72d14e5deda737c4e807f155c6cc0fceff4` | 1–5,100 | Match all fields when a budget fits. Check exact exhaustion, shared append budget and large fragmented maps. |
| [Dense shadow opportunity input](../../include/flitzfs/native_maintenance.hpp) | `f698a3e71cbb1ecea92e41bbcd0813cd056f348f` | 1–89 | Carry an optional borrowed shadow query on a synchronous maintenance opportunity. |
| [Dense shadow advisory contract](../../include/flitzfs/native_session.hpp) | `5d63c78ab34edab315d7f1af727c505aefacbd94` | 1–742 | Define the observed provider end, protected write horizon, reader release point and checkpoint-bound result. |
| [Dense shadow decision](../../src/native_session.cpp) | `de78d0f4b135eda46ca088da408fad80240b6893` | 1–2,295 | Share the bounded work across full and partial-release estimates. Compare available schedules against the supplied provider end. |
| [WinFsp shadow result](../../src/windows/winfsp_native.hpp) | `d7f09306fd38e37da12194e8cbe7f702e60450c9` | 1–279 | Report the optional advisory observation with the real maintenance outcome. |
| [WinFsp shadow admission](../../src/windows/winfsp_native.cpp) | `7046993756f4fad9e21896918fda9d64e05efc9e` | 1–2,148 | Collect advice after the existing gates and before staging. Carry it through fallback results and leave publication to the regular step. |
| [Shadow decision pressure replay](../../tests/test_native_volume_file.cpp) | `8689483368672db5c6e2b5d636cd2466da5c3add` | 1–5,136 | Compare choices and bounds against the full estimates and both write schedules, including missing capacity and optimistic demand. |
| [Indexed append result](../../include/flitzfs/native_filesystem.hpp) | `672b6d36582637559abeb691657b65806fddc144` | 1–913 | Define the optional image and protected append span on a successful indexed commit. |
| [Name index commit contract](../../src/native_name_index.hpp) | `27e5578fc43c3748be77c6e66841f4d7e9401310` | 1–115 | Expose the append span only on successful publication and preserve existing callers. |
| [Checked append accounting](../../src/native_name_index.cpp) | `6cc07e658bb4a773ba4cc00c61cca38b772fb84e` | 1–789 | Read the private append floor before commit and report the consumed span after publication. |
| [Indexed commit append binding](../../src/native_indexed_volume.cpp) | `4ff7d2c225598c967d63744769bb5f0d288c5e9d` | 1–3,695 | Bind growth to the validated image and sequence. Preserve no-op and failure paths. |
| [Append growth calibration and holdouts](../../tests/test_native_volume_file.cpp) | `d8c95689667bc8f15e1b807cd3b0129d2d91b6a6` | 1–5,225 | Check three write result routes, refused capacity, shorter writes on a wider extent, old reader retention and exact reopen across the image handoff. |
| [Growth forecast and provider admission replay](../../tests/test_native_volume_file.cpp) | `0e6cef24b522b6aeb34abfcc1eb565843f8e47e0` | 1–5,359 | Freeze the training state and score three advisory forecasts. Replay each holdout under the derived provider ceiling and verify the retained, acknowledged and independently reopened contents. |
| [Append component contract](../../include/flitzfs/paged_store.hpp) | `84b0395948614304c242eb5997c55d3047dffff0` | 1–552 | Define the protected record, index and padding bytes returned by internal staged publication. |
| [Append component accounting](../../src/paged_store.cpp) | `698f62d501e2ba7deec27b26dee060c83f141b40` | 1–3,656 | Count final encoded records and page copies against the checked append floor. Validate before admission and assign the receipt after publication. |
| [Name index staging contract](../../src/native_name_index.hpp) | `07df5de479b51960561ee8066b876ff911881363` | 1–115 | Define when the staged namespace transaction exposes its component output. |
| [Name index staging route](../../src/native_name_index.cpp) | `32583022467e74cd565b1bdf6e591a4f5e9bef14` | 1–786 | Forward component accounting to the layer that places the records and pages. |
| [Native append receipt](../../include/flitzfs/native_filesystem.hpp) | `1adf14cb521b224c560c5fe417061d82b0b1338e` | 1–914 | Carry the protected total and its components on the same image-bound result. |
| [Indexed mutation receipt binding](../../src/native_indexed_volume.cpp) | `3c8cf5b153c326f1aed8febcb95d3fc00e7af943` | 1–3,696 | Bind the component result to the successful indexed transaction and preserve no-op and failure handling. |
| [Physical append reconciliation](../../tests/test_native_indexed_volume.cpp) | `9090f27f32b9567255aa9203060dea4e8d36b603` | 1–3,381 | Reopen durable copies and check appended frames, index pages, padding and root writes across both units, bank layouts, capacity refusal and trailing recovery bytes. |
| [Append forecast transfer](../../tests/test_native_indexed_volume.cpp) | `5b9bad8c78602b154dee3343617b07d05f0fee20` | 1–3,505 | Hold out a deeper root split and shared-base replacements. Compare both predicted ceilings with exact byte-for-byte admitted and refused replays. |
| [Paged append observations](../../include/flitzfs/paged_store.hpp) | `47beb032b0982149f4741b6ad9e5aec040a83f0f` | 1–561 | Define the page counts and the private object-domain accounting input. |
| [Paged rewrite path counts](../../src/paged_store.cpp) | `37e52550f735e4a4cce10fb89725082920cf6698` | 1–3,670 | Count the distinct replaced pages during the existing rewrite and assign exact frame bytes after publication. |
| [Native append observations](../../include/flitzfs/native_filesystem.hpp) | `b4aa3a842e93f80e22b48f6a7300ae3b0c0f74f6` | 1–917 | Expose native name-index record bytes and actual member and base retirements. |
| [Native name-index observation contract](../../src/native_name_index.hpp) | `2d2d24bf9dd3534dbf5bfc67c36ff5f943b79fe6` | 1–117 | Receive optional accounting on the successful staged commit. |
| [Name-index byte attribution](../../src/native_name_index.cpp) | `0eac254a05bc38fc116b3dbf6929f3e70e8bc86f` | 1–791 | Select the native name-index object domain and carry staged accounting to the commit result. |
| [Dependency retirement receipt](../../src/native_indexed_volume.cpp) | `63c86f7af78ec7db68e4521f6f04fc42082fd94d` | 1–3,699 | Bind the observed retirements to the prior and newly published namespace counters. |
| [Independent index path checks](../../tests/test_native_indexed_volume.cpp) | `cb42191aeb3836c7af0d4debea92d387f2e35cf9` | 1–3,536 | Compare old and new page addresses, appended native name-index frames and shared-base inventories across forecast holdouts. |
| [Staged append projection contract](../../include/flitzfs/paged_store.hpp) | `2c04e913af140ac79763e836ac1ab9f356e5377f` | 1–576 | Bind a raw upper end and index page counts to the source image, generation and append floor. |
| [Bounded paged projection](../../src/paged_store.cpp) | `a7bf83896b5c6c7623d0940e722d0e018a84e84d` | 1–3,713 | Reuse mutation admission and index rewriting without materializing new pages. Check the visit limit before each old page. |
| [Projection capacity and split controls](../../tests/test_paged_store.cpp) | `6dc3f39c7568a7e246a4ba32e87528fc79787fe7` | 1–936 | Compare raw ends, retained tails, exact visit limits, compression and invalid changes. Verify compact-root and degraded-source behavior. |
| [Projected native dependency edits](../../tests/test_native_name_index.cpp) | `4e07914acfeadd8179bc33ad85dd4e8411ca1cb9` | 1–346 | Project the staged reference removal and match real paged placement and counts through an independent reopen. |
| [Paged append refusal evidence](../../include/flitzfs/paged_store.hpp) | `51aecc77f15c35d484ccf4f8b1d7803f696ddd0d` | 1–585 | Carry the original image, generation, floor and exact planned end only when available. |
| [Native append refusal contract](../../include/flitzfs/native_filesystem.hpp) | `444093885f778bda653c1220751715df31905c86` | 1–921 | Preserve optional complete planning evidence on the ordinary indexed capacity error. |
| [Paged admission boundaries](../../src/paged_store.cpp) | `a5bc6106535e084aef590c2c273f331c3975e8b9` | 1–3,717 | Complete geometry separately from capacity, preserve checks at each writing entry point and attach the existing plan to refusals. |
| [Indexed capacity translation](../../src/native_indexed_volume.cpp) | `dabf3afaf9107e39e1dc45ff37989eae12fecfa9` | 1–3,699 | Forward complete demand through a recoverable failure and retain the terminal writer check. |
| [Refusal demand controls](../../tests/test_paged_store.cpp) | `0aaa31416ed9d346928b2fd4e96fad3b444e1aab` | 1–989 | Distinguish early and complete image limits, write budgets and encoded provider refusals without altering durable data. |
| [File-session demand replay](../../tests/test_native_volume_file.cpp) | `85023013ce750cf9ec38ab9852028c861594ce3e` | 1–5,381 | Observe the floor at reopen, then match the provider refusal and retry on the same writer. |
| [Dense in-place append contract](../../include/flitzfs/native_session.hpp) | `d319a6cb32360d6aa2fd53331bf38959707f3e13` | 1–756 | Report configured image and backing capacity for a bound refusal observation. |
| [Dense append range contract](../../src/dense_volume_backing.hpp) | `796e513c3917942e62472dbf2c2e887ed1eb9664` | 1–88 | Price the active region interval within the supplied run budget. |
| [Shared dense append accounting](../../src/dense_volume_backing.cpp) | `87089e14890d1672de8435b21c1845e3b2f1ddde` | 1–1,409 | Check settled ownership and count mapped slots for both in-place query routes. Preserve the copy and retained-reader estimates. |
| [Native refusal checkpoint binding](../../src/native_session.cpp) | `d889d4bf0453f3315920e156cfbadba8ac9fdcf0` | 1–2,304 | Compare the source image, generation and floor before reading the allocator map. |
| [In-place reclaimer route](../../src/native_volume_file_reclaimer.hpp) | `f85cfd4a75d66beffd96ee75a630c70c1c5bb14d` | 1–90 | Forward complete demand to the current active image range. |
| [In-place region pricing](../../src/native_volume_file.cpp) | `fc7ef753bc1f4ee0543023112fd3ca163d8db457` | 1–982 | Use the active extent for the allocation count while preserving pinned ranges. |
| [Bound in-place refusal controls](../../tests/test_native_volume_file.cpp) | `2d4fdca0c770f70aabe8ce6c8d9102366e540bfc` | 1–5,463 | Replay exact bounds and pressure limits with stale floor, image and generation controls and separate codec builds. |
| [Dense provider observation contract](../../include/flitzfs/native_session.hpp) | `9a413a3b445b5acd8d27254e16330f3e6b46fc80` | 1–769 | Express point-in-time ordinary-file growth as an absolute end separately from configured-capacity estimates. |
| [Dense provider observation](../../src/dense_volume_backing.cpp) | `a0d02fe516123ee6e0a197865b9a20a71f730221` | 1–1,418 | Check settled ownership under the allocation map lock and match the provider observation to the current physical EOF. |
| [Dense provider observation route](../../src/dense_volume_backing.hpp) | `0fe98d6794d89aee9a2e197b6c8cebcdf2711aee` | 1–89 | Keep provider telemetry separate from allocation map pricing. |
| [Session provider observation](../../src/native_session.cpp) | `174449df23b16fe1fe91d40084a187a0e4670f20` | 1–2,308 | Sample only from a managed session that can use persistent reclamation. |
| [Reclaimer provider observation](../../src/native_volume_file.cpp) | `6b6bc44062c166f8126638c923863d512ffb38d9` | 1–987 | Reject failed or uncertain handoffs and retain the pinned reader while sampling the active backing. |
| [Reclaimer provider observation route](../../src/native_volume_file_reclaimer.hpp) | `4aebe55d852b52c63048c194a36d806f66e31083` | 1–91 | Forward the optional whole-file observation to the dense backing. |
| [Ordinary provider growth observation](../../src/store_file.cpp) | `e983baae04849a3b83b9d51805d32cfebcbda1b0` | 1–755 | Match the exclusive opened EOF, reuse admission reserve on the pinned volume and bound the absolute end without admitting a write. |
| [Optional provider growth capability](../../src/store_file.hpp) | `f2a827e6d745bf694f6a8c8db32782a6e723598d` | 1–81 | Report an absolute ceiling for a matching EOF, with no observation by default. |
| [RAM provider observations](../../tests/dense_file_fixture.hpp) | `86c7242309daed9eb92fe5d71be43ede63894b8a` | 1–100 | Sample the current provider ceiling under the fixture lock and count these calls independently of admission. |
| [Provider space replay](../../tests/test_native_volume_file.cpp) | `02cf97553147d83fbf5ad70bbddd4a57c6cfe1e1` | 1–5,483 | Compare zero growth, short reserve and mismatched EOF, then admit the retry at the newly observed ceiling. Cover both failure units and pinned readers. |
| [Shadow opportunity SDK fixture](../../tests/test_winfsp_controller.cpp) | `7ad0691b6d4454e7f9800aa9859279d8bb17850a` | 1–5,824 | Check stale and foreground refusal, attach a fresh observation and replay the existing compaction and reopen. |
| [Provider query in a maintenance opportunity](../../include/flitzfs/native_maintenance.hpp) | `a22d4566161aa31e556abc5b4e6456f9d4dbbb05` | 1–90 | Let an optional synchronous query request a sample from the selected ordinary file. |
| [WinFsp provider sample under the callback lock](../../src/windows/winfsp_native.cpp) | `39c80fa52ae601d1d0c4239cfe39941b5ab1bed5` | 1–2,158 | Sample only after ordinary opportunity admission. Keep the caller's explicit ceiling and carry observation through the fallback branches without changing the reclamation step. |
| [WinFsp provider sample result](../../src/windows/winfsp_native.hpp) | `2d21999516d57ca87892e6fd661c97e75f0a453c` | 1–281 | Expose optional live provider bytes with the shadow advice for the same opportunity. |
| [WinFsp provider observation controls](../../tests/test_winfsp_controller.cpp) | `1522f33531318b2a6e5d47791be177da0221fe66` | 1–5,850 | Compare explicit and sampled ceilings, gate foreground and stale requests, avoid resampling during a copy, admit and acknowledge an SDK write, and check CPU reopen. |
| [Windows-qualified dense shadow fixture](../../tests/test_winfsp_controller.cpp) | `6f53726ee00134ef321f065003974704b321956d` | 1–5,858 | Initialize durable root and file metadata for WinFsp restart. Check creation time, EOF and storage reservation after shadow-observed compaction and verify the updated bytes on independent reopen. |
| [Provider checkpoint in the populated Windows trace](../../tests/windows_volume_app_tests.cpp) | `c8b61eeb6b05ff1695aa4bfc0d3eac7c749e0f84` | 1–2,621 | Sample the exclusively reopened packed writer following client acknowledgement and independent recovery checks. Match EOF to the detached file. |
| [Observe ordinary admission](../../src/store_file.cpp) | `16bef733fe6b31d99d354e00dffc2b272959b47b` | 1–759 | Report pinned-volume growth after reserve from the existing successful admission check. Keep the observer off sparse and unobserved backings. |
| [Ordinary growth admission observation](../../src/store_file.hpp) | `94a8e9fd38edb8ccf93768857d3134e80880cfe0` | 1–86 | Pass EOF, successful projected end and caller-available growth to the optional mounted observer under the backing lock. |
| [Bounded mounted dense admission probe](../../tests/winfsp_write_probe.cpp) | `bb2cf737770e9ab1472b10b449a1bac176897310` | 1–2,482 | Bind provider observations to the exact SDK Write callback, require external client write and flush acknowledgement, retire the source and verify EOF and contents on independent CPU reopen. |
| [Bound source reopening](../../src/volume_head.cpp) | `44be9c477a50b151a8626dab49e0b3bf9051ce2b` | 1–522 | Fully audit source binding and the new target, reread the bound source replicas and compare canonical bytes before fencing. |
| [Pre-fence source replica witness](../../tests/test_volume_head.cpp) | `63c7a1ff437eb0e5306ae55419022b7374719383` | 1–637 | Refuse a fault on the reopened source before the target fence and verify the earlier selection. |
| [Interruption fixture retention](../../tools/ci/probe_store_interruptions.py) | `0834642f4bc212e77bc5170e9505e0ce7fc11a46` | 1–473 | Retain the active fixture on failed recovery or trace comparison, and remove verified cases |
| [Interruption fixture retention tests](../../tools/ci/test_store_interruption_reports.py) | `ad623579e700b7eebdb8b602777a07844351a9b3` | 1–279 | Failed campaign report, preserved mismatched trace and cleanup after verification |
| [Source review summary tool](../../tools/dev/repo_context.py) | `665f27328aa4bd5b506ffdc4c2bdd91907f558b3` | 1–276 | Canonical Git counts by path, exact full-review matching and the same bounded source windows |
| [Source review summary tests](../../tools/dev/test_repo_context.py) | `e4bcc7bc4e424b4fc01e0e906292d94fc2a552b0` | 1–82 | Duplicate blob reads, stale path/blob pairs, partial coverage and malformed Git object data |
| [Hosted semantic worker limits](../../tools/ci/hosted_semantic.py) | `4e990a255f973bfc319b0cae6024b8353d408179` | 1–574 | CPU count binding in the private Python environment and retained cgroup task and memory counters |
| [Hosted semantic resource tests](../../tools/ci/test_hosted_semantic.py) | `d520f0aa34d72c41d4eb046b3f2803f570165662` | 1–362 | Preserve available kernel counters alongside existing source, result and worker lifecycle tests |
| [Hosted semantic line witnesses](../../tools/ci/hosted_semantic.py) | `a01689a539abde8fc2da69ce322a85833e5cb21a` | 1–575 | Require nonempty excerpt inside the actual reported source lines before recording one search |
| [Hosted semantic line regressions](../../tools/ci/test_hosted_semantic.py) | `9e2e624d12532b447c1874e877475499417686b9` | 1–390 | Preserve genuine multiline content and refuse same-file excerpts at a different line and empty excerpts |
| [Hosted semantic native CPU affinity](../../tools/ci/hosted_semantic.py) | `73d9c281833e0083ede3f8f5d6cf2466f095c8b4` | 1–590 | Apply and confirm the quota-derived inherited CPU mask and align the native and Python pool settings |
| [Hosted semantic affinity checks](../../tools/ci/test_hosted_semantic.py) | `0afe852fbdb08b89078aec45083fe88e7c6dfa70` | 1–428 | Sparse and reduced CPU sets, rejected affinity confirmation and real private subprocess inheritance |
| [Same-source compression entry staging](../../tools/ci/hipcomp_lz4_entry.py) | `0359d35279ebd1e7268bd7416eb8fac80be40162` | 1–155 | Bind the active layout to the exact Git checkout, keep six independent control pins and bound copied-image verification |
| [Same-source compression entry regressions](../../tools/ci/test_hipcomp_lz4_entry.py) | `8d8131ae869fe410bb77ad7aef53934d5b06ec8d` | 1–220 | Refuse working-copy drift and enforce exact read requests for staged source and selected images |
| [ROCm compile workflow preflight](../../.github/workflows/hip-compile.yml) | `7c18d8528661875adc99c4c09144eaec2dca0cc6` | 1–182 | Run standalone entry admission in the default SDK lane and rerun it when the production layout changes |
| [Shared offload image admission](../../tools/ci/qualify_hipcomp_candidate.py) | `a425253274d680381fbc30efcfa962ad2c1b4712` | 1–341 | Admit the exact target set and extents once, preserve reported IDs and pass the checked ranges to extraction |
| [Admitted offload image extraction](../../tools/ci/hipcomp_lz4_entry.py) | `0d21bb3e2c6f49d3c3f0203d6cafcf6d01f2499c` | 1–143 | Read the admitted extent and independently verify ELF architecture, symbols and retained bytes |
| [Shared offload map regressions](../../tools/ci/test_hipcomp_candidate.py) | `0d326509d9f25126f940a640841999bd1bc9dd93` | 1–265 | Preserve accepted ID ordering and bind both architectures to their exact extents |
| [Admitted image extraction regressions](../../tools/ci/test_hipcomp_lz4_entry.py) | `c511b91ecbb06ad63bddc173356deda20b982d28` | 1–232 | Follow feature-qualified IDs through shared admission and verify the exact selected image bytes |
| [Native research capture verification](../../tools/ci/hosted_research.py) | `14d3ec241de96ebfddc5d0f6f50eb0a035f790c7` | 1–565 | Verify the provider envelope, bounded native bytes and analyzed Markdown before recording acceptance |
| [Native research capture regressions](../../tools/ci/test_hosted_research_scope.py) | `71417e53597dbe3ee5e8793036182127c125d06a` | 1–298 | Source scope contracts, retained native denial, bounded reads and no Markdown publication after capture drift |
| [ROCm compiler input verification](../../tools/ci/qualify_rocm_sdk.py) | `f568e4daabe75253a7c33d114106c655e7de8fb0` | 1–1,215 | Record the bytes supplied to the compiler, require the checked source and revalidate both source and fixture before packaging |
| [ROCm compiler input regressions](../../tools/ci/test_rocm_kernel_inputs.py) | `2cfa3abe38bc9605657081566704df415cc8e476` | 1–74 | Staged hashes survive a source edit after the read, while final validation refuses changed source or staged headers |
| [ROCm compiler input workflow](../../.github/workflows/hip-compile.yml) | `2d87db18fd78db8de8ecf79d0c5974a2069dc77f` | 1–183 | Include compiler input regressions in the ROCm qualification trigger |
| [Windows supervisor output admission](../../tools/dev/windows_run.py) | `28eb133d39c73e2e017014fe6317456dd76b44eb` | 1–378 | Measure file length during execution and recheck log and disk limits after whole-tree retirement |
| [Windows supervisor output checks](../../tools/dev/test_windows_run.py) | `01e95468a7a68223d6157688b0656368258f393b` | 1–105 | Observe growth through a separate file handle and refuse the exact disk reserve boundary |
| [Shared sealed RAM fixture](../../tests/native_sealed_fixture.hpp) | `784fc7fe45df4302f702dc9979169ab76eb96c0a` | 1–40 | Retain exact durable bytes and prohibit every fallible backing operation after the selected successful flush |
| [Allocated event fixture reuse](../../tests/test_native_allocated_events.cpp) | `1db0402b96d2275937e6aca6721115bd629d4d3b` | 1–258 | Use the shared sealed backing for allocation, trim and data result checks |
| [Allocation fixture reuse](../../tests/test_native_allocation.cpp) | `e7243e110efb0bed25e2e659e4ccd8b1445d2ad7` | 1–292 | Use the shared backing to verify the captured reservation after the final flush |
| [Creation fixture reuse](../../tests/test_native_create.cpp) | `e8d50706742154b769c3d6fb4335fb8ada362fd1` | 1–261 | Apply the common seal to creation results and context ownership |
| [SDK file information fixture reuse](../../tests/test_native_file_info_sdk.cpp) | `60f49a53c7aef83a60c127f6abd08d3f61924e3b` | 1–459 | Keep single-flush verification and three-flush commit checks distinct using the same backing |
| [Initial delete fixture reuse](../../tests/test_native_initial_delete.cpp) | `f7a11b716e8edbc6beaaf5e485bdc51504a704d0` | 1–320 | Keep initial delete Cleanup's captured state and independent image checks |
| [Mutation result fixture reuse](../../tests/test_native_mutation_result.cpp) | `70205e24a007dabfe5447036d08a78e0703d98ea` | 1–169 | Retain the same backing prohibition and post-commit result checks |
| [Overwrite fixture reuse](../../tests/test_native_overwrite.cpp) | `c9c6a6ea3d79d6b160cfbe66917a58806d70dc7e` | 1–215 | Use the shared seal for proven overwrite results and a later typed refusal |
| [Provisional fixture reuse](../../tests/test_native_provisional.cpp) | `403f4c4ddd242910a8f792ee1c132b9d4f096d66` | 1–230 | Keep adoption and cancellation checks after storage retirement |
| [CPU pipeline retained comparisons](../../tools/ci/compare_cpu_pipeline.py) | `f5d82e6c86425b658fbc630875aeef2ee54ecb0a` | 1–170 | Stream exact comparisons, pin child deadlines, retain failed output and publish only complete reports |
| [CPU pipeline failure tests](../../tools/ci/test_cpu_pipeline.py) | `473dc6264b8e56213d8527c83026e0f24235002b` | 1–76 | Equal-size archive mismatch and excessive child output preserve actual witness files and suppress success |
| [CPU pipeline artifact retention](../../.github/workflows/cpu-pipeline.yml) | `1461706ebff6bf727a80268f7cdfb874f789ad17` | 1–86 | Run failure checks and upload either the complete timing report or owned synthetic failure files |
| [Standalone RAM durability workflow](../../.github/workflows/durability-evidence.yml) | `bf663d767f0c5bffc6e0a104ca03c9f1cb9e1110` | 1–24 | Preserve the executable persistence oracle independently of expiring research artifacts |
| [Release source research workflow](../../.github/workflows/hosted-research.yml) | `8b9c4c4f4c5875d2b0634d0943b05c8fe543bb14` | 1–112 | Bind the release shell, storage and CPU research groups to the existing isolated capture provider |
| [Hosted interruption witnesses](../../tools/ci/probe_store_interruptions.py) | `842d288339ea68b91c50cf2678819b205d56f48b` | 1–505 | Copy named synthetic witnesses with size and digest checks while preserving failure and original fixture |
| [Interruption probe binding](../../tools/ci/probe_store_interruptions.py) | `719ca7a6e328a9b17cd90009cfe00cc75f6c135a` | 1–542 | Record checkout and executable identities, recheck both before completion, and require matching identities at partition merge. [Matched evidence](../evidence/cloud-interruption-probe-binding-2026-12-04.json) |
| [Interruption binding regressions](../../tools/ci/test_store_interruption_reports.py) | `86f6922d0b96a87a7a545216d0cf48aa55ef84a0` | 1–378 | Keep historical merges readable and reject divergent, malformed or changed probe identities. |
| [Hosted interruption witness tests](../../tools/ci/test_store_interruption_reports.py) | `e38766152afd0e7b1758649b253c093887110090` | 1–310 | Bind copied contents to original failure, exclude the admission marker and refuse oversized witnesses |
| [Native interruption artifact capture](../../.github/workflows/store-interruption.yml) | `6e1e813872d80c422014e4e458612d6312f1f13a` | 1–90 | Upload bounded native failure witnesses alongside disjoint campaign reports |
| [Basic interruption artifact capture](../../.github/workflows/basic-store-interruption.yml) | `02a1215fda8d5a43e539ccd9f4a6ed82cde3aa46` | 1–83 | Upload failed fixed-layout campaign witnesses by partition |
| [Compact interruption artifact capture](../../.github/workflows/compact-store-interruption.yml) | `3393407c421515c5f39dbbe0cf8124300bfb4de7` | 1–83 | Upload failed root-3 campaign witnesses by partition |
| [Windows digest reader and transaction contracts](../../tools/ci/compare_digest_acceleration.py) | `80dfd4e7885d80d91ad079b0317b1846e2d6c899` | 1–186 | Retire children on partial reader startup and validate integer transaction bytes against the exact image |
| [Digest contract regressions](../../tools/ci/test_digest_comparison_reports.py) | `164c5ee01570e9a786ce2845742d277bc42cca18` | 1–102 | Confirm partial startup cleanup and reject malformed measurement bytes |
| [Shared RAM measurement contract](../../tools/ci/store_comparison_reports.py) | `61994ab9865162c0604f62672d20ab31dec6fc49` | 1–29 | Common corpus sizes, timing validation and explicit older raw compatibility |
| [Shared contract regressions](../../tools/ci/test_digest_comparison_reports.py) | `6c53cd14d39839476c0589fbbd484b3683089d81` | 1–113 | Allow the exact historical raw byte omission and require current reports to supply the bytes |
| [Native store shared reports](../../tools/ci/compare_native_store.py) | `06f59a3aabb774e1ed0336babd2b8e8e0751c085` | 1–139 | Shared byte and timing checks, campaign child deadline and matched raw image geometry |
| [Digest shared reports](../../tools/ci/compare_digest_acceleration.py) | `638d57806b690c63525145b78dda15c5d1ceed74` | 1–170 | Match the Linux measurement protocol and retain Windows-specific digest checks |
| [Native-store shared check workflow](../../.github/workflows/native-store-comparison.yml) | `d52b09696266e13a7f11e42c9e2552ff452d4f0e` | 1–108 | Exercise the shared checks on Linux and trigger comparison on contract changes |
| [Digest shared check workflow](../../.github/workflows/digest-acceleration.yml) | `7d43975e27ddf91524942035bebceb34cff7ff77` | 1–82 | Trigger Windows comparison when the common report validator changes |
| [Mounted client cycle verification](../../tools/dev/verify_mounted_client_trace.py) | `3b7ae6adabb1fe44ef417cc3a59742bc5ce460e4` | 1–139 | Require exact typed client records and complete per-cycle operation witnesses before CPU closure |
| [Mounted client cycle regressions](../../tools/dev/test_verify_mounted_client_trace.py) | `4b0b43a09bb03a371ba9980948638f635f2992d2` | 1–99 | Refuse duplicate later witnesses and non-integer ordinals and statuses |
| [Mounted client witness binding](../../tools/dev/verify_mounted_client_trace.py) | `b82d2b322424484639a1c1fb4f479f42b8c93e32` | 1–173 | Require view and handle flushes on the same file, a cached patch before its flush, a matching deletion and in-range reads. [Matched evidence](../evidence/cloud-mounted-client-witnesses-2026-12-04.json) |
| [Mounted client witness regressions](../../tools/dev/test_verify_mounted_client_trace.py) | `20336d6009eded53c77226ec6bbddca4f6494162` | 1–147 | Cover mismatched file identities, reordered flushes, shifted and partial reads, and a missing cached patch. |
| [Linux offline HIP qualification](../../tools/ci/compile_hip_candidate.py) | `9729bb378a1c03199022d5116c26fac293f551e1` | 1–152 | Explicit HIP and device-library inputs, bounded compiler logs, unchanged source materials and gfx1201 link closure |
| [HIP worker bundle read bounds](../../tools/ci/stage_hip_worker_bundle.py) | `5fedf635379ace4514d1132f08371fab482d3828` | 1–123 | Admit only the inspected DLL bytes during reads and staged copies |
| [LZ4 runtime bundle read bounds](../../tools/ci/stage_lz4_runtime_bundle.py) | `f321f87f1021e969367077e40bf97674edb3bd31` | 1–136 | Bound source reads to the inspected byte count and reject growth before staging |
| [Bundle source mutation tests](../../tools/ci/test_lz4_runtime_bundle.py) | `3e510cf74ed66f5924ef1e12406f949d90b5125d` | 1–150 | Prove bounded source reads and inspect the retained copy after growth during staging |
| [Bounded writable report reads](../../tools/ci/verify_windows_write_probe.py) | `354c311081033fde83bd81c91e091177ddb19f94` | 1–236 | Share bounded single and restart reads while keeping exact JSON and lifecycle verification |
| [Writable report growth tests](../../tools/ci/test_windows_write_probe.py) | `5e752e706dad729efe8885f48812824b55bff587` | 1–265 | Preserve valid JSON and stop file growth at the inspected size plus one detection byte |

Coverage of the app changes extends through `449e68d`. The reviewed app
blob is `2da86baf1418ae71e3930b4e5a5378ef0f4bca0d`, lines 1–430.
The new [tray helper](../../src/windows/volume_app_tray.hpp), blob
`89e8d9ad419c1b7632ab6d06c737efd708e36b7e`, lines 1–32, and
[file-list helper](../../src/windows/volume_app_file_list.hpp), blob
`f292e2bc8177833caaafaaa11e151d35e8b13a5f`, lines 1–40, have also
been read in full. The baseline count remains tied to its original tree.

The source window implementation at `e5fd46e` is blob
`b4ade2ed5953e4cc83f92c4d3fe83ddf231e444f`, lines 1–184.
The partial-range update preserves the output of every explicit baseline
window and stops before the next checked interval during a pending review.
Run `python3 -B -m unittest discover -s tools/dev -p test_repo_context.py`
for the range checks.

The standalone catalog now validates into the canonical key and compares
directory parents as views. Manifest leaves use that same validator before
the namespace is checked. At `1cf58ba`, the updated catalog blob is
`330ca12323b1f05d72dda90dd718346b8c251d06`, lines 1–155, and the
manifest blob is `4e51c1130b5812c68301cc1492b7ea74c0fe3d5f`, lines 1–101.
Matching manifest bytes, listing order, file metadata and independent reads
were checked against both Linux controls.
[Matched catalog checks](../evidence/cloud-catalog-path-allocations-2026-12-02.json)

WinFsp controller teardown uses the adapter for read-worker cancellation
after a successful start. The session owns adapter retirement after a
failed start. RAM volume construction validates the provider before
observing headroom or creating backing. At `0ce24d3`, the current controller
blob is `728b72ee6429c60d3ed12f9c81ad4b0259135bbb`, lines 1–1,289,
and the memory-volume blob is `12b566ded1641cbc8c6c97118e983fb5aa2a503f`,
lines 1–77. The user-mode lifecycle fixture checks incomplete provider
admission while a retained volume owns the RAM domain.
[Startup ownership change](https://github.com/strmt7/FlitzFS/commit/0ce24d368eb1cc69095e6066fdeea4b5318e5dc7)

The Open callback and the session use the same validated path binding under
the callback owner. The session still checks access kind, initial delete,
available contexts and provisional overwrite or supersede grants. The Linux
model checked both paged layouts and failure units. The corresponding hosted
Windows callback and application jobs passed. [Open evidence](../evidence/cloud-winfsp-open-lookup-2026-12-02.json)

The storage walkthrough follows the provider lease into the selected
region, the checked selector and the independent CPU reader. A reader pin
keeps its region alive across selector adoption. The reclaimer confirms
the durable selection before releasing the old region. The dense capacity
check uses the verified stored-byte total and rebound root when the size
of the private copy is exact. The previous behavior copied into the
inactive region before discovering the capacity refusal. Three matched
limits now refuse without copy writes, and the fitting cases match the
previous durable bytes. [Capacity and recovery evidence](../evidence/cloud-dense-rebuild-capacity-2026-12-02.json)

The dense allocator verifies relocated data and the directory peers before
adopting a new physical position. The shared read lock keeps the old
position live until active reads drain. Tail shortening follows confirmed
directory ownership and verifies the resulting extent. Track provider
process interruptions and physical-media interruption as separate release
evidence. The coherence catalog selects nominations by immutable
checkpoint, while current extent bindings are rechecked before a selected
representation can change. [Storage contracts and CPU filesystem research](../architecture/CPU_FILESYSTEM_RESEARCH_2026-12-02.md)

The reviewed coherence update blob is
`01e98afe30f63979608c3c243439c3978cbb2952` at `2e0d9eb`.
The catalog already keeps a bounded lookup cache for its immutable
snapshot. The publication plan now owns the encoded rows through a
possible primary-only retry. A clean capacity refusal discards the
private alternate mutations and builds the proper primary root before
retrying. The matched runs preserved publication I/O and exact selected
bindings, including fallback with a required schema change.
[Publication allocation evidence](../evidence/cloud-coherence-publish-buffers-2026-12-02.json)

The codec walkthrough follows the stored framing, decoded digest and
allocator budget through the independent reader. The `85418cb` update
creates Zstandard state on its first admitted frame. Fresh built-in and
LZ4 decoding now saves one C++ allocation and preserves exact bytes.
A valid Zstandard frame still refuses a zero budget, and the same reader
then recovers raw bytes. The changed implementation blob is
`63d3dbb96e63507e7a24aa93761d779a981ec95e`, lines 1–630, and
its header is `f6739b4d5b2b809350751866bd4a68e37383f0e9`, lines 1–93.
[Decoder allocation evidence](../evidence/cloud-decoder-allocation-2026-12-02.json)

The flat store confirms replica health through its writable recovery
fence. The paged writer now also checks newly degraded roots and metadata
after the fence, before returning a writer. Its commit path already
revalidates authority before writes. The old reopen accepted a newly
failed peer when the selected checkpoint still matched. Six modeled
observations now refuse after one fence and zero writes. A fresh reopen
publishes and independently verifies a subsequent change. The changed
store blob is `f1c7a25f2026e97b7ba9d5521698232ee7c3ab6b`, lines 1–3,521.
[Paged reopen evidence](../evidence/cloud-paged-resume-confirmation-2026-12-02.json) ·
[Durability package](CPU_CONTINUATION_2026-12-01.md#e11--durability-repair-and-independent-recovery)

The native session retains a healthy closed-indexed writer through the
checked image and selector reopen. The repair path verifies the selected
checkpoint before updating ownership. A prepared context holds its inode
binding through adoption or cancellation. Cleanup applies the operation's
intent, and Close retires a detached inode after the last owned context.
The directory page change checks whether any runtime delete intent exists
once per multi-entry page. It still fences a linked entry with unexpected
persisted intent and retains the per-inode checks when a request or latch
exists. Ten CPU samples per arm found 42% lower median CPU time for the
flat fixture and 22–23% lower for the indexed fixtures, with exact results
and matching reads. The updated session blob is
`5c72ff8aa22af3e51c494dae073e3086ac0190c1`, lines 1–2,244.
[Directory enumeration evidence](../evidence/cloud-directory-intent-scan-2026-12-02.json)

The legacy namespace walk now verifies the one-to-one name mapping
through the existing map and a count. Each linked nonroot inode must
match its exact parent, canonical key and ID. Matching the count to map
size also detects extra rows. Across six matched fixtures, one flat
rename avoided 960 allocation requests and one paged legacy rename
avoided 1,200. The durable image digests, backing I/O and independently
reopened bindings matched. The revised file is blob
`79750b26c60e069c4f45eec2ba0f38bb90fb68c8`, lines 1–3,140.
[Legacy name validation evidence](../evidence/cloud-legacy-name-bindings-2026-12-02.json)

Legacy snapshot and session pages now reserve no more entries than the
available namespace. The 48 matched cases kept exact continuation and
backing behavior. The public header's current layout limits are in blob
`ea90c56df2de4c49b0523a8a78afa1c714f7eb06`, lines 1–786.
[Legacy reservation evidence](../evidence/cloud-legacy-directory-reserve-2026-12-02.json)

Both name tree point readers and page cursors verify expected child
shape and bounds. Private edits carry the checked staged page directly
into mutation while sibling inspection retains its own view. Across 12
matched cases, every independent reopen and durable image matched, with
49,238 allocation requests in the ordered insertion plan compared with
155,551 in the control.
[Allocation and recovery evidence](../evidence/cloud-staged-name-editor-2026-12-02.json)

Microsoft defines case-insensitive ordinal comparison through uppercase
tables in the running operating system. FlitzFS stores a specific
canonical key profile. Its 133 ranges and ASCII handling give 973
nonidentity mappings, and all 65,536 BMP inputs map idempotently.
Preserve the profile across OS updates and qualify any replacement as
an explicit index migration with reopen and collision checks.
[Persisted name profiles](../INDEXED_NATIVE_VOLUME.md#name-profiles) ·
[Ordinal comparison](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-comparestringordinal) ·
[Windows naming](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file) ·
[Publisher provenance](../evidence/cloud-staged-name-editor-2026-12-02.json)

The indexed volume joins namespace edits, inode and extent ownership,
shared-base references and root counts in one transaction. Prepared group
reads carry the exact object versions and backing coordinates. The CPU
reader checks the complete decoded member and independently confirms the
record and base before using a prepared reply. The ordered and shuffled
fixtures keep attachment, allocation, readback and interruption evidence
separate through final selection and retirement.
[Indexed volume regressions](../../tests/test_native_indexed_volume.cpp) ·
[Storage and recovery research](../architecture/CPU_FILESYSTEM_RESEARCH_2026-12-02.md)

Indexed creates and renames reuse the canonical key and UTF-16 length
produced by path validation. At the root, the private editor can take
ownership of the validated key directly. The nested destination retains
only its final component. All 12 matched cases preserved names, inode
identity, payloads, durable images and backing I/O. The updated indexed
volume is blob `6d8cc240dfc5afc104b9edd8b66ea82fafe9921f`, lines 1–3,567.
[Matched path work](../evidence/cloud-indexed-validated-paths-2026-12-02.json)

Packed inode staging keeps one checked immutable source page and owns only
replacement rows. The edited page takes its canonical bytes from both
sources before the enclosing transaction commits. Two geometries and two
layouts matched all six edit phases. Packed cases avoided 83,079–143,205
requested bytes per phase. Inline controls matched their allocation
counts. The updated indexed volume is blob
`d26965d68a0352f5c823388afa0a617184226076`, lines 1–3,572.
[Matched packed row and recovery evidence](../evidence/cloud-packed-inode-row-storage-2026-12-02.json)

Native directory listings now check each redirected write and confirm
the final buffered output before returning success. Both old fixtures
returned success after only eight of 17 bytes reached the output. The
updated CLI reports the failure and preserves the same prefix. Exact
working executables passed 55 relocated checks each, including ordinary
listing and 141,402-byte extraction on both native layouts. The current
CLI is blob `fae136a0cca101eae3095162f88c6defbe5238e7`, lines 1–311.
The qualification script is blob `98b1737a045ba0b225aba272fbd72caa02f15e2b`,
lines 1–480. [Portable output evidence](../evidence/cloud-native-list-output-2026-12-02.json)

The WinFsp build refreshes the selected ABI headers, library and DLL
when opening an existing CMake build tree. The old tree stayed on the
first SDK when asked for a complete second SDK and an incomplete third
one. The Linux configure model passed eight same-tree controls. The
Windows native workflow runs the same regression before staging the
real SDK. The updated build graph is blob
`7c0cc2ffda4c30ed8b0ab1e97228fd2c3a03dce7`, lines 1–1,493.
[Publisher and configure evidence](../evidence/cloud-winfsp-sdk-selection-2026-12-02.json)

The prefixed shared-base tests retain the combined diagnostic command and
give each modeled failure its own 45-second CTest process. The previous
single test reached that limit on hosted CI and again locally. The three
local sanitizer runs replayed the same 189 cuts and recovered the same
two atomic states in the same counts. The current build graph is blob
`7aff3b8e9690b25ecf71edb339e474b740f62aa5`, lines 1–1,503. The test file
is blob `2d2c75d705582bc238119c8f78dfed0af78e1ac3`. Its prefixed reference
fixture and command dispatch were reviewed for this change.
[Matched prefix recovery evidence](../evidence/cloud-prefix-fault-partitions-2026-12-02.json)

The portable Windows notice check now reconciles the three BLAKE3 source
revisions with the checked vendored manifest. The previous receipt named
1.8.7 while its license files matched the pinned 1.8.9 publication. The
same eight files were copied from both source trees. The compact manifest
pin preserved all 17 file and 35 known-answer checks and refused altered
identity records. [Publisher and notice check](../evidence/cloud-blake3-app-notices-2026-12-02.json)

The paged writer shares one on-disk framing function across append and
rebuild. Rebuilds can encode the checked decoded span before taking
ownership of the output. The 96 matched phases preserved hashes,
generations, lengths, backing operations and decoded bytes. Compacted
reencoded cases avoided 38,108 requested bytes with built-in compression
and 103,644 with the pinned codecs. The paged writer is blob
`e218472a94e89a55f19dbc36fcaee80178475ab4`, lines 1–3,516. The codec
implementation and interface are `9cdeee0736e0c33eaf2904aa7e5d3e7e41eb13b9`
and `083aac49996f61b975c668dbaf4960d0db96bee5`, with 633 and 95 lines.
[Matched framing and recovery checks](../evidence/cloud-paged-record-framing-2026-12-02.json)

After the framing refactor, mirrored copy reuses descriptors and framed
bytes across bounded quanta. Its decoded records are released after each
comparison. The focused runs verified all read and write counts and
durable images. Other staged paths used 72 more bytes per rewrite for
the empty workspace descriptors. Borrowed probe and proposal-baseline
input preserved the exact CPU selections and memory caps. The store
blob was `3a543321ca13f2eb12f52be11bb37f6df8ef25ee`, lines 1–3,524.
[Matched workspace and probe evidence](../evidence/cloud-paged-copy-buffers-2026-12-02.json)

The semantic check refuses an incomplete native index even when its
process returns success. The bounded diagnostic change prints the native
summary, attempts daemon retirement and retains the last 64 KiB of the
private daemon log when routing fails.
The named retry indexed all 31 files. The original file error did not
recur during the retry. [Hosted routing evidence](../evidence/cloud-semantic-failure-diagnostics-2026-12-02.json)

The Windows RAM probe's bounded child refused the growing development
ledger before creating locked backing. With checkout line endings, that
file grew from 262,001 bytes in the preceding pass to 262,220 bytes against
the 262,144-byte input limit. The `0f49abf` workflow uses a small
RAM qualification JSON with the original README and CMake sources.
It checks the observed sizes and reconciles the report with the input
total. The corrected hosted run read 120,521 source bytes and
confirmed zero locked bytes after child retirement.
[Windows corpus evidence](../evidence/cloud-windows-locked-ram-inputs-2026-12-02.json)

The official build-tool gate detected LLVM 23.1.7. The updated Linux
provisioner matches the publisher's exact archive and the extracted
compiler reports the source commit resolved from the official tag.
The inventory diagnostic now names the affected repository, platform
and versions. The current provisioner blob is
`ef25087c8aaed4ffec00e20b0e4ea88a83c2e2b8`, lines 1–342.
[LLVM qualification](../evidence/cloud-llvm-23-1-7-2026-12-02.json)

### Partial source ranges

Record checked ranges against the exact path and blob. Baseline line totals
include partial ranges. Use `Ranges` followed by inclusive line pairs joined by
` · ` in this table. A position such as `:1875` explicitly revisits a range.

| File | Git blob | Lines | Review |
| --- | --- | --- | --- |
| [Short-file replay](../../tests/test_native_group_maintenance.cpp) | `a5cd505db84012c375c1beb4e4dbed15617d9875` | Ranges 1875–1960 · 5304–5310 | Compact replacement identity, checked corpus selection, held snapshot ownership, durable reopen and dispatch |
| [Repeated short-file replay](../../tests/test_native_group_maintenance.cpp) | `4aae4819aaaa0ee3d45de31d53e4bc4a695bb882` | Ranges 1405–1407 · 1875–2035 · 5379–5387 | Shared replay checks, three edits, retirement and independent snapshot and warmed-handle checks across a resume. [Matched evolution](../evidence/cloud-short-rewrite-evolution-2026-12-02.json) |
| [Volume recovery tests](../../tests/test_native_volume_file.cpp) | `c46fcd2a1aaaa7aa864f700757a2331bbef36ddc` | Ranges 2313–2423 · 2897–2904 · 2927–2930 · 3828–3832 | Selected recovery, sealed readback, refusal behavior and dispatch |
| [Native group read tests](../../tests/test_native_shared_base.cpp) | `5468489cf7a5e1d66cddfcae6e174f7c96beadb0` | Ranges 1–425 · 1634–1668 | Packed and mixed reply verification, stale backing refusal, resumable member checks and CPU readback |
| [Native group zero-tail regression](../../tests/test_native_shared_base.cpp) | `fa34bf72214e3cf8847ad1c91bb410ad4a4ac801` | Ranges 1–471 · 1680–1715 | Full reply verification, omitted padding rebuilt on demand, delivery accounting and independent CPU readback |
| [Group maintenance interruption dispatch](../../tests/test_native_group_maintenance.cpp) | `4aae4819aaaa0ee3d45de31d53e4bc4a695bb882` | Ranges 1–704 | Separately selectable prefix interruption modes. [CPU and hosted evidence](../evidence/cloud-shared-base-progress-review-2026-12-03.json) |
| [Current group maintenance fixtures through packed publication](../../tests/test_native_group_maintenance.cpp) | `a70a383600242cd38a1414fd7cadc6a11c131212` | Ranges 1–2570 · 5383–5391 | Packed layout accounting checks the declared object count and strictly advancing IDs. Four matched modes preserved reported image sizes, I/O counts and 51 modeled recovery outcomes. [CPU and pagination evidence](../evidence/cloud-packed-profile-review-2026-12-03.json) |
| [Current group maintenance fixtures through persisted discovery](../../tests/test_native_group_maintenance.cpp) | `75a95f7d811ef81ace07f52c61158ebd08828543` | Ranges 1–3781 · 5387–5395 | Packing fault checks now require the exact write or flush to fire, and declines count backing writes. Raw and codec profiles verified batch retirement, capacity resume, reference selection and independent recovery. [CPU and interruption evidence](../evidence/cloud-packed-interruption-review-2026-12-03.json) |
| [Windows advice allocation fixture](../../tests/windows_volume_app_tests.cpp) | `40e81808d2f1da93d918c4e9a1254e253a33ddae` | Ranges 125–128 · 393–467 | Three actual allocation boundaries, independently decoded backing and retained application ownership |
| [Baseline controller fixture through payload scrub](../../tests/test_winfsp_controller.cpp) | `35a67895957fbea42f8a2ff230792b679cc6e89e` | Ranges 1–1,639 | Backing admission, SDK callbacks, pinned capture, installed route checks, retirement and reopen of a saved scrub cursor |
| [Current controller fixture through payload scrub](../../tests/test_winfsp_controller.cpp) | `85bb15a7616297f089409bd9fb61de62f7f59e1c` | Ranges 1–1,644 | Reject invalid callback write geometry before SDK calls, bound capture retirement and print a missing installed-route result safely. [Hosted and modeled evidence](../evidence/cloud-winfsp-controller-fixture-prefix-2026-12-03.json) |
| [Baseline controller fixture through the optional anchor trials](../../tests/test_winfsp_controller.cpp) | `35a67895957fbea42f8a2ff230792b679cc6e89e` | Ranges 1–3,604 | Windows reopen and repair, cold compaction, paired-range ownership, exact public samples, alternate AMD route comparisons and packed reply measurements |
| [Current controller fixture through the optional anchor trials](../../tests/test_winfsp_controller.cpp) | `de73e07a4ee98c74f0fb9f54c9f091eae8be1818` | Ranges 1–3,618 | Admit public bank bytes through one handle, check repair and diagnostic lengths and use an overflow-safe upper midpoint for limited-memory comparisons. [Backing and archive evidence](../evidence/cloud-winfsp-controller-backing-review-2026-12-03.json) |

## Windows app and primary sources

Microsoft documents that each successful notification icon addition needs
its own callback version setting. A failed version setting followed by a
failed deletion used to leave the app's single readiness flag set. The
`01a7197` change separates shell registration from usable callbacks, keeps
the window available through that failure, and reestablishes the version
after a shell restart. It also posts the documented benign message after
the popup menu is dismissed. Hosted Windows passed 848 model checks and
40 GUI checks on that exact source.
[Shell notification reference](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyiconw) ·
[TrackPopupMenu](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-trackpopupmenu) ·
[App qualification](../evidence/cloud-windows-file-list-tray-2026-12-02.json)

The list-box insertion result identifies the actual row and can report
failure. Publishing a parallel path array before checking the result
could select the wrong file. The `449e68d` change keeps the controller's
ordered file records and makes them selectable after every row is
confirmed. It clears partial rows and allows the same generation to
retry. Hosted Windows passed 857 model checks and 52 GUI checks, including
selecting two distinct filenames and verifying both payloads.
[List-box insertion contract](https://learn.microsoft.com/en-us/windows/win32/controls/lb-addstring) ·
[App qualification](../evidence/cloud-windows-file-list-tray-2026-12-02.json)

The Win32 message procedure should keep shell and controller lifetimes
independent. Review the worker notifications through create, close,
Explorer restart and final retirement, including notifications queued
during window creation. The embedded manifest declares PerMonitorV2.
Carry keyboard focus, accessible control names and reported status through
the app test before moving to installed client qualification.
[Window procedure](https://learn.microsoft.com/en-us/windows/win32/learnwin32/writing-the-window-procedure) ·
[Process DPI](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setprocessdpiawarenesscontext) ·
[UI Automation clients](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-clientsoverview) ·
[UI Automation controls](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-uiautomationoverview)

The initial capture retrieved seven Microsoft pages. The follow-up
captures verified four shell references, nine storage references and
nine CPU filesystem sources. The recent CocoIndex run routed six
relevant questions to live namespace, storage, codec and Windows
lifecycle code. Verify routed symbols directly before editing that path.
[Crawl4AI capture](https://github.com/strmt7/FlitzFS/actions/runs/46852816758) ·
[Source-bound CocoIndex run](https://github.com/strmt7/FlitzFS/actions/runs/46858891301) ·
[Follow-up research receipt](../evidence/cloud-release-primary-sources-2026-12-02.json)

## Review sequence and acceptance

1. Follow the storage interfaces through the paged store, selector,
   dense allocator and recovery command. Check capacity arithmetic and
   each durable authority transition against the existing interrupted
   write fixtures. Trace the boundary from an acknowledged application
   operation to independent CPU readback.
2. Read the indexed namespace, transaction staging, name tree and
   extent paths. Match file identity, directory enumeration, retained
   readers and allocation under ordered and shuffled workloads. Extend
   the review through C++ tests and generated fixtures that are used to
   establish each behavior.
3. Check CPU codec encoding, decoding and compression selection
   against the pinned format documentation and recent systems work.
   Record protected bytes, decoder work, transient storage and recovery
   behavior for the same corpus. Evaluate the packed inode, shared
   extent and independent CPU recovery design as one product.
4. Follow Win32 and WinFsp operations through the app model, controller,
   attachment and lifecycle adapters. Bind decisions to current Microsoft
   and WinFsp documentation. Exercise real application clients using
   the supported Windows and provider combinations.
5. Review the build graph, exact dependency inputs, relocatable CPU
   reader, installer behavior and CI evidence scripts. Connect each
   confirmed issue to a reproducing check or an actual qualification
   dependency. Record review coverage and test evidence separately.

Use the [CPU continuation plan](CPU_CONTINUATION_2026-12-01.md) for the
current package dependencies and the [implementation plan](../IMPLEMENTATION_PLAN.md)
for the full product criteria.

### Windows application qualification fixture

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Baseline application fixture](../../tests/windows_volume_app_tests.cpp) | `8cf8d2dfb6d04b4d004b0cf30901c196c25becdc` | 1–2,507 | Locked memory ownership, allocation failures, message handling, GUI controls, mounted writes, report receipts and independent recovery |
| [Current application fixture](../../tests/windows_volume_app_tests.cpp) | `0cd24ce19870e93e54f874cd9b195fb2a3c8d555` | 1–2,611 | Waits recheck progress after bounded dispatch, and named mount retirement requires the expected missing-leaf status. Both Windows AMD64 variants compiled. [Modeled and hosted evidence](../evidence/cloud-windows-app-fixture-review-2026-12-03.json) |
| [Baseline writable mount probe](../../tests/winfsp_write_probe.cpp) | `8e04663cccfdc72e0bcba9f9f78121330698d0ab` | 1–2,346 | Parent path pins, external Win32 clients, explicit flush and termination, fresh mounts, paired selectors and independent image receipts |
| [Current writable mount probe](../../tests/winfsp_write_probe.cpp) | `07bd1662055c906c1da2e3b0a1bcec722a115197` | 1–2,339 | Four receipt paths share one admission and read contract, and selector preparation stops issuing work when the deadline expires. [Compile and replay evidence](../evidence/cloud-writable-probe-source-review-2026-12-03.json) |
| [Baseline WinFsp controller fixture](../../tests/test_winfsp_controller.cpp) | `35a67895957fbea42f8a2ff230792b679cc6e89e` | 1–5,720 | SDK setup and callback ownership, backing and reclamation, retained handles, independent reopen, installed worker fixtures and explicit dispatch |
| [Current WinFsp controller fixture](../../tests/test_winfsp_controller.cpp) | `11333e3c155673aff9f14cf2a9de264cdab0f0a4` | 1–5,756 | Check event close, bound catalog retirement, validate callback telemetry and require the decoder for explicit replay. [Final fixture evidence](../evidence/cloud-winfsp-controller-final-review-2026-12-03.json) |

### Live dense interior quote

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Native writer inspection access](../../include/flitzfs/native_filesystem.hpp) | `fc65160f3dd49393f870f5b7c1228b4bc9d32315` | 1–925 | Keep the checked metadata bridge internal and limit access to the existing inspector. |
| [Live interior quote API](../../include/flitzfs/native_session.hpp) | `ef7d941a8089849967e94dda9b660b0fef0618b3` | 1–852 | Document source identity, epoch, generation, work and the modeled EOF floor. |
| [Paged writer inspection access](../../include/flitzfs/paged_store.hpp) | `33f3dd4223d3c88eba71b0559d4b3e93d4b88f7a` | 1–587 | Limit access to the existing physical inspector. |
| [Indexed writer bridge](../../src/native_filesystem.cpp) | `9ca6c8db60749609a2d1ae976ea9708e414680f8` | 1–3,201 | Reject terminal and non-indexed sources before accessing the paged writer. |
| [Live quote source and dispatch](../../src/native_session.cpp) | `d8f802e3c51f369116ccd50c5ac4943cdce1bc77` | 1–2,389 | Check the serialized session, incomplete maintenance, repair and expected checkpoint before provider reads. |
| [Active image and gap accounting](../../src/native_volume_file.cpp) | `0f208fdc9cd1cce52727dd4b42f1b8262927d39d` | 1–1,104 | Check region ownership and extent, round protected ranges to windows, and reconcile gaps with settled allocation and both selectors. |
| [Reclaimer quote route](../../src/native_volume_file_reclaimer.hpp) | `c0b5cdf23924a23f048e9947087c859655adfd9f` | 1–102 | Pass the live writer, managed image, selector and shared budget without owning another image alias. |
| [Bounded metadata inspection contract](../../src/paged_physical_inspection.hpp) | `b7993f46518bcbfc75d85827eaeef0c0f33696b2` | 1–85 | Expose complete-only observations and propagate early visitor stop. |
| [Paired metadata census](../../src/paged_store.cpp) | `bca57eb8dde9178bca35843e3b38b431ab927ff0` | 1–3,850 | Check exact root and pin bindings, both metadata mirrors, and stop before spending work outside the budget. |
| [Live quote parity and deferral](../../tests/test_native_volume_file.cpp) | `7c57dd692fb0380e876db22fe2391a8d65b32845` | 1–5,754 | Match an independent closed-image census and actual packed EOF, then exercise pinned, stale and unreadable inputs. |

### Resumable paged metadata census

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Native indexed cursor bridge](../../src/native_filesystem.cpp) | `47b4a427db93018cc18e5e769a0b6e0da7646b17` | 1–3,204 | Clear progress for terminal or non-indexed sources and borrow the live paged writer. |
| [Coalesced retirement coverage](../../src/native_volume_file.cpp) | `d649b27165407b677f313e1c5318a645ad60f15b` | 1–1,117 | Join protected windows in range order as segments arrive and quote only gaps inside the published image. |
| [Resumable inspection contract](../../src/paged_physical_inspection.hpp) | `c8e6cc9c690a5960dd6bfb7298729726b2b59083` | 1–108 | Define continuation ownership, progress, visitor limits and discard behavior for partial ranges. |
| [Paired metadata continuation](../../src/paged_store.cpp) | `152e6c075edc2056b4d623e0e2a1a8ae65dac886` | 1–3,931 | Keep the decoded path and partial replica segment, check exact source and weak ownership per turn and recheck both roots at completion. |
| [Cursor bounds and lifecycle fixtures](../../tests/test_mirrored_payloads.cpp) | `216f1be6f9f9d7b3648c1b4e77a48d81eee1cad7` | 1–1,251 | Compare ordered range parity, page reads and work with one-shot traversal, then exercise pins, stale publications, root damage and replacement writers. |

### Hosted semantic task recovery

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Retry a partial semantic index](../../tools/ci/hosted_semantic.py) | `621aadecdd44c78104bf0616981e92ecfbc5cfed` | 1–627 | Require new task refusals, retain the first failure, confirm private daemon retirement and apply the existing complete-index and source checks. |
| [Semantic index recovery controls](../../tools/ci/test_hosted_semantic.py) | `61778df16cbe6a07653fa34a10684831e74535b8` | 1–485 | Exercise recovery, repeat failure, missing or unchanged counters and unconfirmed retirement before allowing searches. |

### Resumable dense allocator quote

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Owned allocation quote cursor](../../src/dense_volume_backing.hpp) | `010096c9986fa4e1d2a3e31d9ed2d3916ddd675b` | 1–143 | Document the logical range and work contracts, weak owner binding and completed-only result. |
| [Resumable mapped-run accounting](../../src/dense_volume_backing.cpp) | `da7bdc7badd2fc8df52c86900f7fe84d754fd9d4` | 1–1,524 | Charge ranges and overlaps, remember the next logical slot, invalidate changed membership or backing and price against the current EOF. |
| [Allocator cursor parity and invalidation](../../tests/test_native_volume_file.cpp) | `6053aa911ceada4ad38c95a8865fb27c96ef02cd` | 1–5,831 | Match the one-call quote, exercise equal-cardinality remapping, complete the barrier after an in-place write, refresh a shortened EOF and reject reuse after reopen. |

### Combined live interior quote

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Live resumable quote interface](../../include/flitzfs/native_session.hpp) | `96eb5847ceb5beb14c43fb2369d9bcb755b2eeea` | 1–882 | Document movable scan ownership, per-turn work and interval limits, and completed-only results. |
| [Indexed confirmation bridge](../../src/native_filesystem.cpp) | `b03aa95b8831917cc54b18baecc0830b7c6e6c93` | 1–3,210 | Confirm the exact completed paged walk on an ordinary indexed writer. |
| [Live scan admission](../../src/native_session.cpp) | `8baa654ff45fd3968b4e7dc7712bcb60ee961887` | 1–2,408 | Share the serialized session and exact expected checkpoint gates with the one-call estimate. |
| [Combined volume continuation](../../src/native_volume_file.cpp) | `d6c11aa7012661a2c1553cfd7fcbb2d9f8aae3c0` | 1–1,224 | Coalesce coverage, bound interval conversion, advance the settled map and confirm both durable root levels before returning bytes. |
| [Volume maintenance handoff](../../src/native_volume_file_reclaimer.hpp) | `bb6858f34ab70f9878fa8719e71e14d1e1887c7e` | 1–106 | Declare combined scan advancement and reuse the exact active-region eligibility gate. |
| [Completed inspector binding](../../src/paged_physical_inspection.hpp) | `d1725e7ce635aa3eb2e31c3df66d4ac4fa8edf7c` | 1–123 | Document explicit confirmation and the fixed paired-root allowance. |
| [Paired metadata confirmation](../../src/paged_store.cpp) | `9442bfb892c69a1ef05b4ade5300f44b72330be6` | 1–3,949 | Use the same exact owner and root checks whenever a later stage confirms a completed scan. |
| [Resumable volume quote parity](../../tests/test_native_volume_file.cpp) | `7c5ef850ba94be5aa6cde96dffbf2272be6f0d6a` | 1–5,892 | Check split budgets, live interval limits, weak ownership, stale publication and final root loss against the one-call estimate. |

### Idle WinFsp interior quote

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Borrowed idle quote request](../../include/flitzfs/native_maintenance.hpp) | `8cb587f2abf002aa96c0836cf97a41de3f9392f0` | 1–101 | Carry an optional read-only interior offer for one synchronous fresh observation. |
| [Caller-controlled quote workspace](../../include/flitzfs/native_session.hpp) | `23b2178a8a14322a910378d1a71f4b0e87c57693` | 1–893 | Carry the owned scan, work budget, retained interval limit and expected source into the idle adapter. |
| [Idle file quote admission](../../src/windows/winfsp_native.cpp) | `ffd404c2ef95a18386e52008f3864d07a3415ce7` | 1–2,198 | Reuse the indexed resource and foreground checks, give competing maintenance priority and expose one read-only result. |
| [Read-only maintenance result](../../src/windows/winfsp_native.hpp) | `75ce7fd12b86ad98832d99e42d997dcc387354ba` | 1–283 | Carry optional scan progress independently of mutation and compaction status. |
| [Idle quote callback controls](../../tests/test_winfsp_controller.cpp) | `e8e540f62576c6a8a288bde65fa92502f985a192` | 1–5,957 | Check fresh admission, CPU, memory, capture and reader refusal, foreground invalidation and priority for a staged copy. |

### Selected dense image reader ownership

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Reader ownership report](../../include/flitzfs/native_session.hpp) | `b696613725059e427293369106b2ee1c910a132a` | 1–905 | State the selected checkpoint, current and superseded counts, and unexplained owners. |
| [Indexed ownership forwarding](../../src/native_filesystem.cpp) | `af34ce18b5ac29459e27ae9eb56d18dce5a41b50` | 1–3,215 | Admit observation on a healthy indexed writer with the caller's exact managed image. |
| [Session ownership admission](../../src/native_session.cpp) | `d849ef02712138cb514f57a908cbc4318a8a1ce7` | 1–2,417 | Bind the report to the selected ordinary image and its current generation without provider reads. |
| [Dense region ownership](../../src/native_volume_file.cpp) | `a97402dd4cacbc96c4d3d7f3f6cbc20796c3ff70` | 1–1,231 | Detect direct Region aliases separately from reader aliases to the paged writer. |
| [Reclaimer observation](../../src/native_volume_file_reclaimer.hpp) | `e6b1c10ceeeca9d42baf4b55beeefaf8bef3f3ec` | 1–108 | Declare the diagnostic on the serialized volume reclaimer. |
| [Paged ownership inspection](../../src/paged_physical_inspection.hpp) | `6d39fa43d492a6c64ea105c0b55720078e54ebb0` | 1–136 | Separate exact owned-image matching, diagnostic counts and the existing paired-census gate. |
| [Snapshot registration and release](../../src/paged_store.cpp) | `26be45eab22109dc9c696f85be3a4e0bb234fae5` | 1–4,009 | Register writer-issued snapshots on range-capable backings and release their counts before the image pin drops. |
| [Retained and independent readers](../../tests/test_native_volume_file.cpp) | `e4b2ccd68a3f42faf83ea0cf2f5e307b9080dd99` | 1–5,937 | Distinguish current, earlier and independent owners, preserve the quote gate and verify reader bytes and provider calls. |

### Checkpoint-bound reader admission for read-only quotes

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Reader policy](../../include/flitzfs/native_session.hpp) | `dd0b35c82d76a8de45020e161e70b7322122a50d` | 1–908 | Expose the explicit current-checkpoint policy on the bounded read-only quote. |
| [Paged policy forwarding](../../src/native_filesystem.cpp) | `9ae77958e4f0556f57fc6782fd1919a5498db824` | 1–3,215 | Forward the same admission policy through both the census and its final confirmation. |
| [Session policy forwarding](../../src/native_session.cpp) | `d6df54585179cb2802ba20e96214290342f91103` | 1–2,418 | Keep the stale and owner checks ahead of the reclaimer and grant the exception only for the explicit policy. |
| [Reader-aware volume quote](../../src/native_volume_file.cpp) | `d6a4f3785da87569c55f1489b559097f258502de` | 1–1,237 | Recheck reader ownership even after the metadata walk, and preserve the separate Region and selector gates. |
| [Reclaimer policy parameter](../../src/native_volume_file_reclaimer.hpp) | `46944419049ce3e456821bc1bdec18a92a3d43a8` | 1–108 | Pass the reader policy into the serialized quote. |
| [Paged census admission](../../src/paged_physical_inspection.hpp) | `7efa5033903f798e371be348219b191bc60c404d` | 1–141 | Document exact-checkpoint registration and the default reader-free census. |
| [Exact checkpoint registration](../../src/paged_store.cpp) | `e2d4466a5cb457a87f600a7135b048711093ac01` | 1–4,015 | Match the full paged key, distinguish previous registrations, and apply the same ownership gate at final confirmation. |
| [Held reader quote controls](../../tests/test_native_volume_file.cpp) | `6bb12bed2fb195a949e3f0de1f4f3307d09b9dda` | 1–5,962 | Compare work and bytes, admit a new current reader between turns and reject older or untracked readers before I/O. |

### One-unit live interior retirement

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Explicit retirement contract](../../include/flitzfs/native_session.hpp) | `ee2d0223af1f4cb09a31b1b857018685a65526cc` | 1–923 | Define a bounded caller-owned scan, progress, retired bytes and fenced failure. |
| [Allocator fence](../../src/dense_volume_backing.cpp) | `2575ca7eacd5af4c7d69855d8d2d23219d39b739` | 1–1,564 | Verify the census revision and affected directory, preflight within EOF, retire one slot and publish both peers under the allocator lock. |
| [Completed allocator census](../../src/dense_volume_backing.hpp) | `3db520bdf3be677e64051f4f09abe586b5ea0f54` | 1–147 | Bind the first mapped candidate to the counted ranges and the serialized owner contract. |
| [Session retirement and fencing](../../src/native_session.cpp) | `c1dcd05be9ce23bd2f59cc7f182458937bb39559` | 1–2,431 | Reuse exact selection admission and fence the session after uncertain allocator publication. |
| [Confirmed live handoff](../../src/native_volume_file.cpp) | `8c77f558db779ecc159a14cfc291a9410933b7f4` | 1–1,253 | Carry the fully confirmed scan directly into mutation while the serialized owner still holds the exact selection. |
| [Reclaimer batch entry point](../../src/native_volume_file_reclaimer.hpp) | `bb9c447356268f07195524dd38b7c785ab25f4b5` | 1–112 | Keep the explicit mutation separate from the advisory return path. |
| [Live directory interruption](../../tests/test_native_volume_file.cpp) | `5f7f8795f1e982705c92cb7d336783522a4fead5` | 1–6,103 | Compare the allocation oracle and held readers, interrupt four write and fence operations, and resume with a subsequent independent write. |

### Same-directory interior retirement

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Retirement unit limit](../../include/flitzfs/native_session.hpp) | `7784492eecf04316ce584b18b8f5087849d03ced` | 1–925 | Keep the one-unit default and document the caller limit and scan invalidation. |
| [Single-directory update](../../src/dense_volume_backing.cpp) | `7168243ed74f258c4d5dbaf59e82d6899b8f28b9` | 1–1,583 | Gather bounded mapped slices from one physical directory, verify the revision, and publish all removals through one pair of fences. |
| [Retirement cursor workspace](../../src/dense_volume_backing.hpp) | `8ceaf517e8931186910624f8495cb3420eed6520` | 1–156 | Keep the first slice inline and expose the additional range count for interval admission. |
| [Session batch admission](../../src/native_session.cpp) | `fab75bc4179c06abf4d28de417148d519d150e72` | 1–2,432 | Refuse a zero unit limit before I/O and preserve terminal fencing. |
| [Bounded volume confirmation](../../src/native_volume_file.cpp) | `333c6e467014b1c9e948a669ba7b5ab117068241` | 1–1,267 | Bind the unit limit to the continuation and account for retained slices before final confirmation. |
| [Private completed scan handoff](../../src/native_volume_file_reclaimer.hpp) | `b15025b3bf87cc79ad371fc86b67eb01f31229b4` | 1–115 | Keep confirmed retirement work private while sharing the read-only scanner. |
| [Matched capacity and atomic recovery](../../tests/test_native_volume_file.cpp) | `ce4012db3e10bd2140eb3708378866d1139f5202` | 1–6,159 | Compare repeated one-unit and grouped updates, reject exhausted workspace, and test cross-directory and interrupted recovery. |

### WinFsp interior retirement timing preflight

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Borrowed idle observation](../../include/flitzfs/native_maintenance.hpp) | `29d516a88db3124872873c29f0ee4251a7fde70f` | 1–101 | Bind the synchronous interior offer to the fresh resource observation. |
| [Explicit retirement request](../../include/flitzfs/native_session.hpp) | `7d302a4de7144da35de50fd9b474cd933c657074` | 1–927 | Keep the read-only default and expose a caller-supplied retirement bound. |
| [WinFsp controller handoff](../../src/windows/winfsp_native.cpp) | `c21e4c2686934ce6fd2e54c985717bf77e9640ca` | 1–2,217 | Apply resource, foreground and maintenance priority checks, report the retirement result, and signal a fenced session. |
| [Retirement result](../../src/windows/winfsp_native.hpp) | `c4ebe4012546e4052e4291b73abdfcba1762a3a2` | 1–285 | Report the explicit operation separately from a quote or copy. |
| [Memory fence hook](../../tests/dense_file_fixture.hpp) | `87c023ff6f49e4b3dcaa572cfc2cc900bf9a53b6` | 1–103 | Let the owner release a waiting callback before the modeled fence. |
| [SDK timing fixture](../../tests/test_winfsp_controller.cpp) | `3b971422f8938552c58bb9047a8098f1ee7ceb5d` | 1–6,100 | Match capacity, prove foreground overlap, preserve declined offers, and verify offline fencing and independent bytes. |

### Mounted retirement timing pilot

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Disposable writable workflow](../../.github/workflows/ci.yml) | `a1e965ac1b3b2bfabd677111899ff1f0b835f78f` | 1–663 | Invoke the matched pilot in the existing basic job with the same per-trial deadlines, and retain its isolated reports. |
| [Mounted retirement probe](../../tests/winfsp_write_probe.cpp) | `43c4b5c89625674fc27b4914c1ecaa2692ecca26` | 1–2,759 | Bind the source and client processes, align an uncached read with the first real flush, and independently verify the durable namespace. |

### Per-turn mounted retirement evidence

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Hosted reconciliation](../../.github/workflows/ci.yml) | `aa2be8481b8129cc0f76f8220dac6c179b0fccbb` | 1–668 | Require both timing arms in the disposable basic job and retain each JSON and source receipt. |
| [Mounted retirement receipts](../../tests/winfsp_write_probe.cpp) | `b5e1d4850a05f32720f7ed0b2172eec8b53d00d0` | 1–2,788 | Bind each client read to the corresponding owner turn and two provider fences, and hash the independently verified payload. |
| [Reconciliation controls](../../tools/ci/test_windows_write_probe.py) | `412d612972b0d4f1f7c0a54cc62e5cb60298de31` | 1–337 | Exercise missing arms, actor/source mismatch, mispaired timing, binary mismatch and incomplete mount cleanup. |
| [Paired retirement validator](../../tools/ci/verify_windows_write_probe.py) | `09ca6f373015ac21953cfa993a0ae9b3ac8f1813` | 1–316 | Check per-turn timing bounds and the exact binary and JSON receipts against the two owned fixture extents. |

### Hosted SDK configuration supervision

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Windows SDK supervision](../../.github/workflows/ci.yml) | `c2cd3ffd75ac4ca01ef342ff9a0139a888b4133a` | 1–683 | Invoke the pinned tools through the Windows process supervisor and retain its output and retirement receipt with the existing evidence. |
| [Windows SDK preflight](../../.github/workflows/ci.yml) | `366acde1b1066d9407030cbf3df65d88db81b797` | 1–683 | Select the first interpreter through PowerShell command discovery, invoke the pinned tools through the supervisor and retain its output and retirement receipt. |
| [SDK configuration fixture](../../tools/ci/test_winfsp_sdk_selection.py) | `2eb2639941bbc2eb6a32fa8750746cdcbf9316bd` | 1–90 | Budget first-time toolchain discovery separately and preserve the current configuration phase and partial output on timeout. |

### Scheduled foreground retirement trace

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Windows scheduled trace workflow](../../.github/workflows/ci.yml) | `d9d6eb12afaf8945e28bfa71308f4987a2193d41` | 1–692 | Run and retain the three-arm trace in the existing basic disposable job. |
| [Mounted client and owner](../../tests/winfsp_write_probe.cpp) | `49ff7f556345e21bbb77fc8f85422e5a97599113` | 1–2,958 | Freeze arrivals, preserve client backlog, record owner and flush windows and verify retained and reopened bytes before reporting. |
| [Trace reconciliation](../../tools/ci/verify_windows_write_probe.py) | `f0d1125eb027eb1d8b4e45c2ad1a5ae17ae96dd6` | 1–406 | Bind the source and client measurements, check each scheduled read and its owner timing, and derive latency distributions. |
| [Trace controls](../../tools/ci/test_windows_write_probe.py) | `91e082e86c50c6dc7a568b1e3ea91f51da305320` | 1–404 | Verify separate lateness and read time, overlap, timing mismatches, truncated receipts and a missing control. |

### Held-out CMake corpus and verified archives

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Frozen corpus registry](../../tools/dev/build_frozen_corpus.py) | `ddea5355bfbed3c4042e94de424e46f740ab3948` | 1–112 | Rebuild the CMake revision fixture from its pinned publisher tree and verified record bytes. |
| [Static archive comparator](../../tools/dev/measure_frozen_solid.py) | `dbc08a67fc81ad1526229f1c46cfb92a4fd698f4` | 1–131 | Reproduce the final cross-boundary edit, preserve directory metadata and verify all three full-stream decodes before reporting size. |

### Automatic packing floor at coarse mirrored geometry

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Native writer maintenance contract](../../include/flitzfs/native_filesystem.hpp) | `867aa6990f4a8ed2d98a99c53cea86483e83e395` | 1–927 | Describe the private query for the selected checkpoint's isolation geometry. |
| [Controller policy](../../include/flitzfs/native_maintenance.hpp) | `b9d9be0bb2418cd2e62cc3c2d70c68dd5ae6ad6a` | 1–103 | Keep explicit floor admission and provide a separate default geometry policy. |
| [Selected writer geometry](../../src/native_filesystem.cpp) | `23dbb647ff651e3c4c26388e390c99d451e67fb1` | 1–3,220 | Use the current mirrored checkpoint's isolation without additional provider reads. |
| [Packing admission](../../src/native_maintenance.cpp) | `9d4a897632351a7bd1f276c4c5091d1e37562a42` | 1–1,804 | Choose the existing bound by geometry while preserving its checkpoint-scoped refusal and preparation path. |
| [Matched corpus profile](../../tests/profile_dense_rewrite.cpp) | `ef07f90ee340dcd7847817412ec8574f52a2eb7c` | 1–824 | Compare explicit and automatic admission and report the full durable image digest after recovery. |
| [Packing-floor controls](../../tests/test_native_group_maintenance.cpp) | `7fc36a8c607a415f380b946261a06371d68e7331` | 1–5,826 | Check the explicit unscreened path, the ordinary controller's refusal and a profitable pack at 64 KiB. |

### Historical writable reopen and acknowledged recovery

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Compatibility fixture](../../tools/dev/packed_inode_compatibility.cpp) | `2ef92872e54d976e398033fb5e65b8ff331e9c97` | 1–276 | Compare old and current writable admission, degraded checkpoint repair, a held snapshot and independent recovery of the new edit. |
| [Compatibility runner](../../tools/dev/run_packed_inode_compatibility.py) | `a599cf2d7b96f46abd72fff1111fec19779bd8d9` | 1–252 | Preserve read-only results and optionally bind writable outcomes to the same image, checkpoint and independently verified export. |

### Repeated mixed retirement trace

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Windows mixed trace workflow](../../.github/workflows/ci.yml) | `f542655101e79b6a43554276a192d680d15c0393` | 1–697 | Use the existing basic job and retain each mixed arm’s four binary receipts. |
| [Mixed mounted client and owner](../../tests/winfsp_write_probe.cpp) | `5e27d56a7ddc7ac500f8ded90f182ae497e210eb` | 1–3,038 | Rotate the matched trials, record acknowledged writes against the read schedule, and verify both a held snapshot and a fresh writer. |
| [Mixed trace reconciliation](../../tools/ci/verify_windows_write_probe.py) | `bef9fb070a4d8d559f9b41eac4fec04a7fb8f03e` | 1–464 | Check write and flush intervals, observed arm order, within-epoch agreement and distinct epoch payloads. |
| [Mixed trace controls](../../tools/ci/test_windows_write_probe.py) | `7126a2eca0d6928e03a1db63a18900c6581cb2f5` | 1–451 | Validate a complete rotated replay and reject invalid position, missing writable recovery and phase inversions. |

### Indexed directory audit scratch

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Indexed name audit](../../src/native_name_index.cpp) | `94ac9b3ecb9f071feb8f9a851e5fd0e4063a96df` | 1–819 | Reuse the initial directory batch within the audit scope and lend a distinct batch to each nested walk. Keep the existing lookahead, ordered traversal and consecutive inode read windows. |
| [Name audit controls](../../tests/test_native_name_index.cpp) | `6b4e64856efd8556aaef02348b4464eece5f3cb3` | 1–381 | Read a multi-page sibling from the first outer callback and verify the outer name, order and read window after returning. |

### Foreground deferral during mounted retirement

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Mounted retirement probe](../../tests/winfsp_write_probe.cpp) | `cb6c6febefa008e517bb1874aa75cf97504b373c` | 1–3,067 | Rebuild a cleared census within one bounded batch and preserve the original read error with the source exit stage. |
| [WinFsp callback control](../../tests/test_winfsp_controller.cpp) | `4c1d44cf46828ab6433efd36bf26d03832fbaa31` | 1–6,119 | Defer a prepared retirement before backing I/O, require renewed census work, and recheck both fences and the queued read. |

### Backing read allowance for indexed ownership comparison

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Paged comparison budget contract](../../include/flitzfs/paged_store.hpp) | `40f5b3746d75b9518d2e0b089d04fafba12e8d29` | 1–609 | Bind both serialized views to one scoped allowance and report the backing requests alongside existing work. |
| [Paged read accounting](../../src/paged_store.cpp) | `484234a98e33b9a18149edc97acd491c83b07b99` | 1–4,055 | Charge before requesting metadata and records, propagate a budget refusal across replica fallback, and restore both views on exit. |
| [Indexed comparison contract](../../src/native_indexed_volume.hpp) | `854d909afdbe5061cafb5368f40d332cdc185367` | 1–363 | Require independently audited input and separate limits for tree steps, record work and backing bytes. |
| [Indexed ownership scope](../../src/native_indexed_volume.cpp) | `da268d76a31260bb2100610809dc80954162f998` | 1–3,742 | Cover changed-object verification and subsequent namespace accounting. Return a complete comparison only after successful validation under the allowance. |
| [Indexed ownership controls](../../tests/test_native_indexed_volume.cpp) | `5fc12d64887ea83300514a621e40bef103fe10a5` | 1–3,557 | Compare independently observed reads with the budget, exercise exact and shorter allowances, and repeat the existing recovery and link controls. |

### Write queued at mounted retirement fences

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Windows workflow](../../.github/workflows/ci.yml) | `bff58a990e1ea5775ac183add4408c8ccf70f2ab` | 1–702 | Run the three new controls in the existing basic job and retain both source and client receipts. |
| [Mounted client and owner](../../tests/winfsp_write_probe.cpp) | `532bfb5e1f1e53b7aa679a7a27df7e3b20aa9e3c` | 1–3,224 | Align the write with the final batch, check its callback and explicit flush, and reuse independent recovery and source-exit handling. |
| [Aligned write reconciliation](../../tools/ci/verify_windows_write_probe.py) | `15da94637c9ba784432a1c14ab49583e1240c137` | 1–524 | Require matched actors and payloads, a write outstanding through both fences, and independent reopen in all three arms. |
| [Aligned write regression controls](../../tools/ci/test_windows_write_probe.py) | `a87c42ba70dad27d09900e041e9b6fc4a7f1d1ab` | 1–505 | Check the complete comparison and reject incomplete or misordered callbacks, actor binding and flush receipt. |

### Sustained fixed-payload CPU retirement replay

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Native volume file profile](../../tests/test_native_volume_file.cpp) | `5e43d9fa78e7d7a5c2fa0154fd3c8e3b85e345e0` | 1–6,281 | Measure both failure units and three retirement choices, refuse the superseded reader before backing I/O, and check the durable payload after every edit and after fresh writable recovery. |
| [Retirement cadence controls](../../tests/test_native_volume_file.cpp) | `8dc75b33783cb45a769e92c8fcb25c8008fadae4` | 1–6,293 | Use the same write trace and retirement allowance across four opportunity intervals, preserving the original per-write controls. |
| [Retirement provider pressure](../../tests/test_native_volume_file.cpp) | `086cf70221b6439b11a3f64bc1178574ca807f07` | 1–6,344 | Apply independent provider ceilings after seeding, check the refused append without backing I/O, and recover the last acknowledged state before retrying with room restored. |
| [Early retirement under provider pressure](../../tests/test_native_volume_file.cpp) | `2fb9e9bb93381a56b04a18469cd75be515486185` | 1–6,382 | Spend the existing allowance early after a refusal, retry the identical write once, preserve the provider ceiling and independently reopen each acknowledgement. |

### Retirement shortfall for a refused append

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Refused append contract](../../include/flitzfs/native_session.hpp) | `308cb92aeb7afa72b17d1e1ada87891e35cae839` | 1–931 | Define an optional provider observation and publish its retirement lower bound alongside the existing configured-capacity estimate. |
| [Settled allocator shortfall](../../src/dense_volume_backing.cpp) | `b2371f79eee41e841b6f48e0d640597cc3eceafe` | 1–1,592 | Reuse the counted append runs and price occupied slots against the smaller ceiling while checking the sampled EOF. |
| [Allocator quote contract](../../src/dense_volume_backing.hpp) | `4eafd8f37056e9e78897d30c7620644a07101249` | 1–158 | Document the additional optional sample and the lower-bound result. |
| [Session forwarding](../../src/native_session.cpp) | `4d9317a882acb9b760ebb631422db6f3cc8b28f3` | 1–2,433 | Preserve the writer, plan and append floor checks before using the sample. |
| [Active-region quote](../../src/native_volume_file.cpp) | `ca7ce44c504fded44fa5ca38aee8f4dffc50178c` | 1–1,269 | Pass the optional sample only through the existing guarded dense quote. |
| [Reclaimer quote contract](../../src/native_volume_file_reclaimer.hpp) | `543ba7fe2ec4959b3f867c0ebaefd6565c467eaa` | 1–120 | Document the prevalidated plan, run allowance and sample for the active region. |
| [Shortfall and retry controls](../../tests/test_native_volume_file.cpp) | `d6ab66b02e3c21b8945f90920d0b58212f74abec` | 1–6,418 | Check geometry exhaustion and invalid samples, straddle an exact provider threshold by one byte and reprice after every early retirement without backing I/O. |
| [Pinned retirement and second refusal](../../tests/test_native_volume_file.cpp) | `74274d8a38a7e70dc47e1eaee271cd3906c2b76c` | 1–6,483 | Verify no backing access while a superseded checkpoint blocks retirement. Retire one unit after release, check the unchanged request and remaining shortfall, then reopen writable at the same ceiling. |

### WinFsp refused append bridge

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Write bridge implementation](../../src/windows/native_file_info.cpp) | `b4b0fea635c8113b1343252639d046773ebc8a3c` | 1–166 | Reset the optional receipt before validation and pass its destination to the existing exception boundary. |
| [Write bridge contract](../../src/windows/native_file_info.hpp) | `bf31b0c8d6c803b5107c719778ff7f0871c9b135` | 1–56 | Describe the borrowed input, output ownership and optional prepublication receipt with existing callers using the default. |
| [Windows exception boundary](../../src/windows/native_windows_boundary.hpp) | `15cfbefce77bbb607449f720d01ffbd065ede211` | 1–43 | Copy the supplied encoded demand only for an unfenced provider limit and preserve the original status mapping. |
| [WinFsp write controls](../../tests/test_native_file_info_sdk.cpp) | `b85df6903081cb3a92b275906e7ed0c545c9e1dc` | 1–515 | Distinguish provider refusal from image capacity, clear the previous receipt on invalid input and verify a separately recovered successful retry. |

### WinFsp idle append observation

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Idle observation allowance](../../include/flitzfs/native_maintenance.hpp) | `121ee51eb9457cd5987b7294e527dba77716d183` | 1–105 | Make the new explicit run allowance optional on the existing fresh CPU capture. |
| [WinFsp capture and pricing](../../src/windows/winfsp_native.cpp) | `910508d5bcd2521494d11b1bcdc2dfc4212388f9` | 1–2,263 | Hold one scalar refusal, apply the existing idle gates and reject stale plans before sampling once with split work. |
| [WinFsp observation contract](../../src/windows/winfsp_native.hpp) | `d6ec65991ffa285aea932d1a8e3cfa0dcbf053ea` | 1–290 | Expose the prebinding opt-in and pair a priced append with its provider sample. |
| [WinFsp scheduler controls](../../tests/test_winfsp_controller.cpp) | `d5638fffbc4e1453b77a44f8546d05c2ea2766a4` | 1–6,203 | Check deferral, single consumption, stale checkpoint rejection and a successful independent reopen through the writable callback fixture. |
| [Paired fixture selection](../../tests/test_winfsp_controller.cpp) | `4b34eb2e085477f8a25673550937fa39c67eb6e0` | 1–6,205 | Assert that a linear file declines the pressure observer and supply the outer backing limit when creating the dense paired positive control. |

### Append shortfall across allocation directories

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Directory boundary control](../../tests/test_native_volume_file.cpp) | `0d11015cf23de6ae7d9c99518ce4824718b81e9a` | 1–6,494 | Compare a complete directory pair, a partial payload slot and a complete slot. Require the exact lower bound without backing I/O and independently reopen the subsequent allocation. |

### Mounted retirement with a fixed provider ceiling

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Disposable Windows workflow](../../.github/workflows/ci.yml) | `5218e4b4ceba5045a24002ba2a62dcf398b04a84` | 1–707 | Run and reconcile the three new controls in the existing writable fixture and retain the actor receipts. |
| [Mounted capacity control](../../tests/winfsp_write_probe.cpp) | `ac120e1ea26c02fc44e42e2a09efeab9c0670eb7` | 1–3,500 | Bound admitted growth while retaining the real provider, then compare pinned, partially funded and fully funded retries under the same ceiling. |
| [Mounted pressure receipt verifier](../../tools/ci/verify_windows_write_probe.py) | `e0705c0d90bba8da05449259ac11cf639840862c` | 1–572 | Reconcile both actors, errors, retired bytes, fences and independent recovery across all arms. |
| [Mounted pressure receipt controls](../../tools/ci/test_windows_write_probe.py) | `29c8b2d6ebd9a893c85b4088817f9a0579400e37` | 1–554 | Exercise the complete comparison and reject mismatched capacity, actor or recovery records. |

### Cleanup at a fixed provider ceiling

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Cleanup capacity controls](../../tests/test_native_volume_file.cpp) | `fc0e21d603ee5e6df7be901aa925601e7caf76d5` | 1–6,573 | Verify exact metadata admission, two-fence retirement and independent recovery under the same ceiling across four append alignments and both failure units. |
| [Combined write and Cleanup reserve](../../tests/test_native_volume_file.cpp) | `7d703195a47cb46dd638cd331cdc93f86398d1c8` | 1–6,664 | Replay one acknowledged write and two separate Cleanup obligations under a fixed provider ceiling. Compare exact recovery after one retirement of two, four or six units. |
| [Hosted pressure provider](../../src/store_file.cpp) | `1c8df67fa4813d7e607bdb89a8b8b9143cad779a` | 1–779 | Keep the ordinary file's writer lease and live reserve checks. Apply the observer ceiling before admission and clamp the checked provider observation. |
| [Mounted fixture observer contract](../../src/store_file.hpp) | `c15fd60a9527af61843a83022dee2960160548b3` | 1–91 | Declare the test-only capability and capture-thread read ownership. |
| [Mounted pressure owner correction](../../tests/winfsp_write_probe.cpp) | `93d519ff55b6ff4ed8ae154a0ad7300712a5358c` | 1–3,481 | Verify headroom with and without the actual writer lease and classify provider observation versus quote failures. |
| [Close capacity contract](../../include/flitzfs/native_session.hpp) | `580077e3aa08064e9434536817a5868241bb97e3` | 1–932 | Document context retention and the Windows bridge's fencing after a void callback failure. |
| [Full lifetime capacity controls](../../tests/test_native_volume_file.cpp) | `c7a3fa379185971473604e53cfe8e5e31f918aa1` | 1–6,787 | Compare early and reactive funding of writes, timestamp and trim, unlink and final Close. Reconcile the capacity required to resolve a detached inode at writable restart. |
| [Retained reader during cold seal](../../tests/profile_dense_rewrite.cpp) | `cda406a44d667cf0e6cb35656d29732580ea061a` | 1–855 | Preserve the ordinary replay and add a retained reader during scheduled seal publication. Meter the reader separately and check the same peak bound after release. |
| [WinFsp Cleanup pressure bridge](../../tests/test_winfsp_controller.cpp) | `39a21307bc4d57cbfc899c73d9dd5bbb4e0bf7c0` | 1–6,271 | Compare a fenced void Cleanup with a funded Cleanup at the same provider ceiling. Confirm dispatcher teardown and independent recovery. |
| [Distinct-inode Cleanup reserve](../../tests/test_native_volume_file.cpp) | `ec40f390de0636d71fef188a52be37433c7575e4` | 1–6,811 | Transfer the two-context reserve to separate inodes and directories. Recheck the original measured geometry and both durable timestamps. |
| [Mounted Cleanup under the original ceiling](../../tests/winfsp_write_probe.cpp) | `7531de59a2c68f03d0c509f22153f1a45b87fe63` | 1–3,547 | Extend matched pressure through client CloseHandle, confirm the Cleanup commit, and compare both durable timestamps after independent reopen. |
| [Mounted Cleanup receipt verifier](../../tools/ci/verify_windows_write_probe.py) | `79dbd7fd6724de4349e6b7ea35cb65f1716c700c` | 1–598 | Require the new arm in live runs. Retain the three-arm receipt reader for archived checkpoints and bind both timestamp witnesses to the ceiling and actor pair. |
| [Mounted Cleanup receipt controls](../../tools/ci/test_windows_write_probe.py) | `04222280b6e5a50be87302fcaac6df54648d96e8` | 1–594 | Check both receipt schemas, missing Cleanup coverage, changed actors or timestamps, and EOF growth after Close. |
| [Background inode retirement deferral](../../src/windows/winfsp_native.cpp) | `e527823919b5dd73bec29147243d6fe365fd3ab1` | 1–2,269 | Defer only a classified prepublication provider refusal. Preserve exception handling for failures with uncertain state. |
| [WinFsp background capacity regression](../../tests/test_winfsp_controller.cpp) | `c17206c0024ad88f1ac406f7966306b0652d69b7` | 1–6,349 | Check that a queued retired inode survives the refusal, the surviving file remains available, and a fresh turn resumes reaping. |
| [Indexed session maintenance contracts](../../include/flitzfs/native_session.hpp) | `0490b0423d5e375b232b88baa6e18a2ee213bcc0` | 1–961 | Document indexed repair, durable scrub cursors, backfill, migration and safe retry. Compare optimized before and after call-site objects on Linux and Windows. |
| [Refused checkpoint and interior offer](../../src/windows/winfsp_native.cpp) | `bfdf30d030c4c453abe92a78ed8814e17c23e868` | 1–2,284 | Bind explicit space retirement to the reaper's refused checkpoint. Restore inode retirement priority when the offer completes. |
| [Original-ceiling inode retirement test](../../tests/test_winfsp_controller.cpp) | `17e842cb57f229dd9dca12302742ca6a0ca077ae` | 1–6,375 | Compare restored provider room and one explicit interior retirement. Check no extra work before the refusal or after the bounded offer. |
| [Idle retirement offer contract](../../include/flitzfs/native_maintenance.hpp) | `4386454f3a62e2a20056c7c3bd3be0f57df68a39` | 1–106 | State when a blocked inode reaper admits an explicit interior offer. |
| [Native reaper reserve matrix](../../tests/test_native_volume_file.cpp) | `5b3dd450e5180da468bd5cd7103113c8ccad2efc` | 1–6,941 | Compare staged and single-offer recovery, read-only funding inventory, held and superseded readers, and exact independent writable restart at both failure units. |
| [Reserve matrix registration](../../CMakeLists.txt) | `a1612b7de4af4271e27176e01e522f6db5f44f3f` | 1–1,512 | Run the backlog funding matrix as an independently timed portable test. |
| [Explorer staging source option](../../CMakeLists.txt) | `37fe3dfa060bdc7092ee90e75123a4192503a89c` | 1–1,517 | Pass the selected source root and expected commit to the portable packaging target. |
| [Fresh Explorer build selection](../../tools/ci/build_windows_native.ps1) | `0e15f58abcdf070469a1812c15bb18b3a2250eab` | 1–96 | Use the already checked source commit for the fresh hosted Explorer configuration. |
| [Exact checkout binding during staging](../../tools/ci/stage_volume_app.py) | `449771bdd1950e53ead5506de26851cfb78ccb7c` | 1–160 | Resolve the Git root, check tracked bytes before staging, and record the commit and tree. |
| [Explorer bundle requalification](../../tools/ci/check_explorer_app.py) | `e9ccae774069609be1a72fab0edf19ca553a0ccb` | 1–185 | Reconcile the manifest with the checkout, exact executables, actual helper imports and pinned WinFsp image. |
| [Source-binding controls](../../tools/ci/test_stage_volume_app.py) | `d88077cbf6d1a14a409f50e8e89aa7d36e3dc080` | 1–151 | Exercise clean and modified Git checkouts, fallback staging, altered imports and exact companion bytes. |
| [Writable seed for the reaper fixture](../../tests/test_winfsp_controller.cpp) | `a50ee9d1457a59350b6736bb0870b1e2e07ba4cc` | 1–6,385 | Supply ordinary persisted file allocation at creation and verify the surviving inode before writable WinFsp admission. |
| [Configured Explorer materials](../../CMakeLists.txt) | `005ba6df9a06c502baab8f2f73262c5841397050` | 1–1,547 | Bind the selected toolchain, dependency archives and headers to the staging command at configure time. |
| [Build input verification in the stager](../../tools/ci/stage_volume_app.py) | `c9d5bcf01cfc04b38fe7014e60cda42deb2d6893` | 1–189 | Recheck file digests before bundle creation and record the effective configuration and material roles. |
| [Explorer input reconciliation](../../tools/ci/check_explorer_app.py) | `a9041899f806c2c1bc2421a5bce9f0bb5283e5b4` | 1–211 | Require the full Visual Studio Release inventory and verify its SDK archive and headers against the pinned payloads. |
| [Build material controls](../../tools/ci/test_stage_volume_app.py) | `163c20f3668377b7567e94d567f3a2ad6e8a1960` | 1–190 | Verify role and configuration checks, changed codec input, preserved standalone staging and independent SDK identity reconciliation. |
| [Backlog funding test registration](../../CMakeLists.txt) | `bbcc9a9d6816ec61a0ca3eae1212574133f3c00f` | 1–1,550 | Keep single-inode and multiple-inode pressure controls separately bounded in CTest. |
| [Multiple-inode pressure controls](../../tests/test_native_volume_file.cpp) | `75d0f79d6bbde60611b0b50834cf22797d146610` | 1–7,064 | Share the verified refusal and restart assertions. Compare early, staged and refreshed funding with three queued inodes at both failure units. |
| [Backlog estimate contract](../../include/flitzfs/native_filesystem.hpp) | `2dac29795e44a1549233a1e91c2302da846e5036` | 1–940 | Document the read-only checkpoint binding and lower-bound semantics for a bounded marker prefix. |
| [Immutable backlog entry point](../../src/native_filesystem.cpp) | `41862f6aeb01f03c4317b449a5e6f0f9d5909064` | 1–3,224 | Access the selected indexed snapshot and preserve the legacy snapshot result. |
| [Indexed backlog view](../../src/native_indexed_volume.hpp) | `0f8417c5216a16ab57fcc0652d40d6c679241a6f` | 1–364 | Expose the bounded quote on the checked indexed view. |
| [Retired inode and extent census](../../src/native_indexed_volume.cpp) | `afc89bbeae9176ca08e9571ec2c647300e4a652f` | 1–3,779 | Verify each marker and inode, count remaining reaper batches and reconcile the marker boundary when the caller covers the queue. |
| [Checked backlog replays](../../tests/test_native_volume_file.cpp) | `5f333ed18f878ff4a9715d5e62df56b90f830ca5` | 1–7,085 | Compare cached, prefix and complete quotes with the independent extent and transaction counts. Fund the next offer using the live checkpoint estimate. |
| [Owner backlog query on the writer](../../include/flitzfs/native_filesystem.hpp) | `2b54f20153027e4d6cb33571a141c2d7580f16c1` | 1–941 | Declare the session's private query on the checked writer. |
| [Serialized backlog query contract](../../include/flitzfs/native_session.hpp) | `09712e615da68a16840a8e481c98347f5f5d0c09` | 1–966 | Describe the bounded live quote and its unsupported and failed results. |
| [Owner query scope](../../src/native_filesystem.cpp) | `9b03555d135f37f9cf498b927a04849f5919d87f` | 1–3,231 | Reuse the verified namespace metadata scope and return cached queue counts without reopening the image. |
| [Local decoded rank pages](../../src/native_indexed_volume.cpp) | `1f51ef699cabb2f5bf9c342fa45e8528d08bb38b` | 1–3,781 | Share decoded pages across extent counts within the quote, scoped to a local index copy. |
| [Live session dispatch](../../src/native_session.cpp) | `15c3fb56151fc6c561e270734d771dafeb3fe75b` | 1–2,436 | Admit the quote through the serialized session and preserve unavailable-state handling. |
| [Matched live backlog controls](../../tests/test_native_volume_file.cpp) | `56dd8ba04c18196a31275e5e1ea830636cab3599` | 1–7,088 | Compare live and immutable quotes and measure read bytes over the unchanged recovery trace. |
| [Reaper quote allowance](../../include/flitzfs/native_maintenance.hpp) | `1807c8244096261b345bd6c2590fc75255613639` | 1–108 | Expose the bounded, opt-in estimate through the existing idle observation inputs. |
| [Refused reaper quote](../../src/windows/winfsp_native.cpp) | `7d63ef3658f0a5ba594ef95b6e91a29ec0c9974c` | 1–2,294 | Retain the typed plan until its checkpoint or offer changes and pair the provider quote with the checked queue size. |
| [Reaper estimate receipt](../../src/windows/winfsp_native.hpp) | `ae982bcc96b5437e5748092e64809bfdd80d7ba6` | 1–291 | Include a checked backlog in the synchronous diagnostic result. |
| [Quote-driven SDK funding case](../../tests/test_winfsp_controller.cpp) | `3554b322c6e3e6a8a86ac5042df27d2b09587d09` | 1–6,415 | Price the refused reaper before offering units. Verify zero I/O for unqualified observations and unchanged provider admission through the diagnostic turn. |
| [Owner query poll](../../include/flitzfs/native_filesystem.hpp) | `5253317f4fce4182226d91925b29bdc4e3d6ab28` | 1–942 | Forward the cooperative budget to the serialized writer. |
| [Backlog yield contract](../../include/flitzfs/native_session.hpp) | `b89c34557335eb46b515ce2e3c641b1c320e1095` | 1–974 | Keep the existing entry point and describe the checked lower bound and poll contract. |
| [Cached backlog refusal](../../src/native_filesystem.cpp) | `7c6e1def5ac9ba170997b0973a4116897bc959d6` | 1–3,233 | Yield before touching the backing and keep the existing verified owner-query scope. |
| [Cooperative reaper marker walk](../../src/native_indexed_volume.cpp) | `95b9d26e4e4e29abfff51830f1d78003cdaf3a49` | 1–3,784 | Poll before each cooperative marker fetch and return the checked prefix. |
| [Scoped backlog query](../../src/native_indexed_volume.hpp) | `7e936bbc00e502b0d86e544c2698d6d7401d828b` | 1–365 | Keep the immutable diagnostic on the unpolled default path. |
| [Cooperative owner session dispatch](../../src/native_session.cpp) | `c7740548f5dbcd3ddbf627394d5379e829ff32f4` | 1–2,440 | Preserve unavailable-state handling and the noncooperative entry point. |
| [Yield a reaper quote to a queued callback](../../src/windows/winfsp_native.cpp) | `0fc322063dc2b338aa9c31f041b576a562262ee0` | 1–2,301 | Preserve the current refusal and provider sample while returning a foreground deferral. |
| [Modeled growth sample boundary](../../tests/dense_file_fixture.hpp) | `8cf2f49bf92229c4024cd517da2c693baff0a21b` | 1–105 | Trigger a controlled foreground request while the idle controller holds the owner. |
| [Backlog prefix replay](../../tests/test_native_volume_file.cpp) | `4f03d46aa5e9ba82f36e8f47cfd56643da56fc53` | 1–7,109 | Measure bytes when stopping before the first and second inodes then complete an exact read-only quote. |
| [SDK foreground backlog control](../../tests/test_winfsp_controller.cpp) | `5178b4391e606698610f6019f1b10b7521d4f723` | 1–6,445 | Queue a real SDK Open and Read after the provider sample starts, then complete the quote and recover at the same ceiling. |
| [Mounted reaper CI lane](../../.github/workflows/ci.yml) | `4f04e2db89b148e280ea22f68dc29e5c6f1b9faa` | 1–711 | Run the bounded control, reconcile both reports and retain the exact-source records. |
| [Bounded fixture seeding wait](../../tests/supervised_source_fixture.hpp) | `8c6c4b8d8e63c9a88f5028b49f9f054bd39c4670` | 1–221 | Preserve existing timeouts and give the populated mounted probe an explicit finite seeding interval. |
| [Mounted multi-inode reaper probe](../../tests/winfsp_write_probe.cpp) | `c700aecd426742363b8c1dbb21df05c99120a6f2` | 1–3,783 | Create and delete three sparse files through Win32, verify old and current views under provider pressure and reopen at the original EOF. |
| [Mounted reaper report reconciliation](../../tools/ci/verify_windows_write_probe.py) | `8f55d91f647ef0c222abe2fb87a29d1b04674c0d` | 1–634 | Reconcile process identity, cap, pinned deferral, queue counts and independent recovery using bounded existing report readers. |
| [Mounted reaper report controls](../../tools/ci/test_windows_write_probe.py) | `bb57a50f698763ec4e840da22dae9fbc9a5daee6` | 1–623 | Reject a mismatched queue, append quote, recovered file extent and selected namespace sequence. |
| [Indexed attach provider accounting](../../tests/test_native_indexed_volume.cpp) | `a2f2973c92547837164b5177b3a06b0b265b6435` | 1–3,669 | Map physical record roles before the attach, partition each successful request by image and selector fences, and reconcile counted bytes with the unmetered writable and independent readback paths. |
| [Audit-scoped frame lookup](../../include/flitzfs/paged_store.hpp) | `6a9f0dd34e677bcfe3156663901d05085fec0730` | 1–613 | Keep the checked lookup route internal and leave replica verification to the complete inventory. |
| [Scoped object index reuse](../../src/paged_store.cpp) | `a8f38b94d37eae05ac8371816b35736c82da7bb0` | 1–4,062 | Bind lookup scratch to its audited snapshot and read the frame through the existing checked object path. |
| [Packed audit memory sharing](../../src/native_indexed_volume.cpp) | `69fb7db794801b95b87e1f9a8a2fa20d625e2f68` | 1–3,794 | Reserve a measured share of existing scratch for lookup pages and preserve the full frame allowance when the lookup cache is unavailable. |
| [Packed peer verification controls](../../tests/test_native_indexed_volume.cpp) | `34337b8c3b4d1e5b77e40554f744ef13865b048e` | 1–3,729 | Check the retained payload and refuse a post-selector peer change before admitting writable use. |
| [Mounted provider-sample arrival](../../tests/winfsp_write_probe.cpp) | `59cde24977eb22c1c201e258019b9f346c1baba8` | 1–3,858 | Release the independent foreground read only during the provider sample and verify the yielded prefix, full quote and both retained and recovered contents. |
| [Mounted reaper arrival reconciliation](../../tools/ci/verify_windows_write_probe.py) | `2c11af65f851687ab0130342a4209c3ae1e6f695` | 1–656 | Bind both process clocks and identities, require the client interval to contain the provider sample, and keep the earlier pressure-only receipt readable. |
| [Reaper clock and prefix controls](../../tools/ci/test_windows_write_probe.py) | `334f704b5e3e657f9090163562b7f18fa8502b1b` | 1–645 | Reject missing timing receipts, a checked inode after the yield, and conflicting intervals or counter frequencies. |
| [Decoded audit lookup page accounting](../../src/paged_store.cpp) | `5c47ddbbb0ea11e9e9fb8beb91767ba62d20502d` | 1–4,064 | Charge decoded vectors and table allowance before retaining a checked page. Carry an already read node into the ordinary fallback when the audit allowance is unavailable. |
| [Frozen revision-cohort composition](../../tools/dev/build_frozen_corpus.py) | `73e011b05134b05bb50c94a9abce3fc019da2f2f` | 1–160 | Verify pinned publisher inputs and preserve order and bytes when rebasing distinct prior and current source cohorts. Reject invalid layout combinations before publishing a fixture. |
| [Sealed layout projection](../../include/flitzfs/native_hybrid_backing.hpp) | `b79f015faf62a8e998ce4267968416ad0bc804e9` | 1–113 | Make the layout choice explicit in workspace sizing and document the folded input and protected base-plus-tail result. |
| [Protected base and tail projection](../../src/native_hybrid_backing.cpp) | `4ea82d17e4347bf05b82b63dd569ac0e6b00285c` | 1–712 | Run staging admission and mirror profitability through the same checked projection, preserving the private workspace and partial stripe bounds. |
| [File-backed seal layout](../../src/native_volume_file.cpp) | `30bca2f81c1e822a545515fc28cf82b1728db789` | 1–1,266 | Use one layout choice for candidate fitting, rounded workspace admission and preparation of the staged seal. |
| [Paired sealed descriptor recovery](../../tests/test_native_volume_file.cpp) | `7070f171aebecab9a7fbbc646202dd5272a0f8ad` | 1–7,142 | Recover one lost descriptor allocation through selected extraction and staged writable repair, alongside the existing data failure and selector interruption cases. |
| [Reconstruction audit observations](../../src/protected_stripe_image.cpp) | `8175b4f9a34feb5525e63bb868fc1196b9804e75` | 1–597 | Validate the captured data against its recovered descriptor and recheck parity before returning degraded audit authority. |
| [Descriptor reconstruction parity confirmation](../../tests/test_protected_indexed_image.cpp) | `2d4ada9a362d367af57da31e17359e7a62271286` | 1–1,392 | Model loss of a descriptor allocation followed by a changed second parity observation and require an unchanged backing on refusal. |
| [Append observation interface](../../include/flitzfs/native_session.hpp) | `8af7dbceb49611a4dd963ae05e8346c7059827ec` | 1–984 | Keep the provider sample and retirement estimate paired and use the existing serialized Windows owner. |
| [Append allocation scan and provider sample](../../src/dense_volume_backing.cpp) | `b1e55b2b3e65a979833a7d371261ea012dccd003` | 1–1,620 | Count overlapping mappings once, sample the provider conditionally under the same lock, and attach the ceiling to the checked allocation price. |
| [Dense allocation observation contract](../../src/dense_volume_backing.hpp) | `77dc3228657b495f8fb5326de15f914154a32fd8` | 1–161 | Accept the scan budget and sampling predicate for the active image range. |
| [Refused append checkpoint authority](../../src/native_session.cpp) | `d6def0adf930b4d18f2a7fe1572d3feeb90748fc` | 1–2,453 | Reuse the selected writer and append floor validation for both supplied and live observations. |
| [Active-region append observation](../../src/native_volume_file.cpp) | `ff27d93523f4df1c4ba3b39e56ff524dbf62e87f` | 1–1,278 | Check the active image extent before using either the supplied provider ceiling or the combined observation. |
| [Reclaimer append observation](../../src/native_volume_file_reclaimer.hpp) | `6a58898efb613814a053d99cbaa4c8790bd5da28` | 1–123 | Route the combined observation through the active ordinary dense Region. |
| [Mounted refused append sample](../../src/windows/winfsp_native.cpp) | `c0bebb7de2ac79edfe70f3dc7732cbd117731892` | 1–2,305 | Keep the bounded quote and foreground deferral while carrying one checked allocation count through provider sampling. |
| [Append sampling and bounded map scans](../../tests/test_native_volume_file.cpp) | `27a485230246cf7ebe9c08f131dd6c4dfbf7da7b` | 1–7,168 | Exercise complement-scan exhaustion, an explicit sampling deferral and a matched capacity quote with unchanged backing ownership. |
| [Backlog packed inode page reuse](../../src/native_indexed_volume.cpp) | `c07ec226a466f97a7a4bf092fd4b2b49b1443c94` | 1–3,795 | Reuse one checked packed page per quote while validating each retiring inode and its exact extent count. |
| [Retirement quote yield point](../../src/native_indexed_volume.cpp) | `7e6e0902eef2cab30a03327a61f12c652e01e96e` | 1–3,797 | Validate the marker before checking for a waiting foreground request. Yield with the already inspected prefix before reading the next inode. |
| [Retirement quote callback contract](../../include/flitzfs/native_session.hpp) | `bf8ab5a22f8704eb63e5bc95b64d84f81745a1ac` | 1–984 | Specify when the serialized owner invokes the prompt, nonreentrant yield check and what the returned bound covers. |
| [Retirement quote phase controls](../../tests/test_native_volume_file.cpp) | `810dca4588eb236ed585080629434161ca58e8bf` | 1–7,174 | Check deferral before verification, after the first marker and after the first inode at both failure units. Preserve full quotes, independent recovery and retained data. |
| [Repeated mounted backlog arrivals](../../tests/winfsp_write_probe.cpp) | `a2693fe9e5935fdb72d674f7dc2bdc6e810b0e8e` | 1–3,899 | Bind two pre-opened Win32 read handles and two provider-sample yield points to exact replay, retirement fences and independent writable reopen. |
| [Mounted repeated arrival receipt reader](../../tools/ci/verify_windows_write_probe.py) | `c6d5b5829f19b9ea5f6cca1ac31c511367421ab8` | 1–678 | Check source and client identities, both intervals, the ordered read ranges and recovery. Preserve single-arrival archive decoding. |
| [Mounted repeated arrival receipt controls](../../tools/ci/test_windows_write_probe.py) | `184c5e1b1a1796e9657b56845f3b0ee91ba7e592` | 1–668 | Check backward decoding, missing repeat records, overlapping intervals and repeated or short ranges. |
| [Clean dense reopen fence reuse](../../src/dense_volume_backing.cpp) | `99b9a2d0bb926dbb1908b7bb4e3aebf3c9f5ed76` | 1–1,623 | Credit the just-completed initial fence only for an already-settled managed reopen. Continue verifying settlement and preserve publication fences for repairs and ownership changes. |
| [Dense reopen fault controls](../../tests/test_native_volume_file.cpp) | `25a3587d8c9fa75812fc69e7c64bd9c888fb4997` | 1–7,175 | Check all three healthy fences at both failure units. Recover selected data independently before checking the fresh repair's five flushes and exact peer bytes. |
| [Paired edit locality replay](../../tests/profile_dense_rewrite.cpp) | `4ebdc1987c86b86ec1e559bb63bf5cce77ec6fc1` | 1–887 | Preserve each file's ordered mutations while varying pair reuse. Validate balanced active cycles and distinct targets, and retain exact selected and held CPU recovery. |

| [Paired locality runner and evaluator](../../tools/dev/replay_seal_locality.py) | `ab1c39e596e5ec6ba459084e91ca6ee1797187df` | 1–345 | Verify input and executable binding and all exact-recovery arm comparisons. Fit only training observations, freeze before holdout, and retain metric deltas and raw log digests. |
| [Paired locality regressions](../../tools/dev/test_replay_seal_locality.py) | `c131c8fe0dc6f9cf653d3116668a5de583f474b2` | 1–78 | Exercise causal decision inputs, overlap weighting, immutable bindings and malformed or incomplete trace rejection. |

| [Binary compatibility fixture](../../tools/dev/packed_inode_compatibility.cpp) | `c3e9316b0f21542227562af6445545f4dbf0b1d9` | 1–285 | Emit exact durable bytes through binary Windows standard output; both Linux builds and Windows syntax checks pass. |
| [Compatibility platform admission](../../tools/dev/run_packed_inode_compatibility.py) | `9db751f37e32f3eefae845c3808d72fd9208a6d4` | 1–316 | Keep Linux file limits and introduce the explicit disposable Windows job admission, whole-model output budget, confirmed retirement and original failure receipt. |
| [Shared compatibility build](../../tools/dev/compatibility/CMakeLists.txt) | `218280e81a7e69f4793f243b24055d67c5431781` | 1–28 | Use the same raw CMake fixture for both exact native sources, with static MSVC runtime and the migration feature only in the current build. |
| [Disposable fixture regression](../../tools/dev/test_run_packed_inode_compatibility.py) | `d4a8e00418c01a3355a25351f72765763f6938b6` | 1–57 | Check refusal before creation, retained partial output and original timeout, and model-cap overflow. |
| [Hosted historical CPU workflow](../../.github/workflows/historical-cpu-compatibility.yml) | `26ad979d48132e145a355e1b104413af4ab75322` | 1–96 | Pin the earlier source, stage CMake, supervise both serial builds, and retain exact source and compatibility receipts without a driver. |

| [Actual junction retirement](../../tests/windows_volume_attachment_tests.cpp) | `906388b558768de63d19477a2385d57ae1258317` | 1–906 | Reuse fixture handle ownership, require the genuine mount-point tag and exact Win32 payload at a fresh path; preserve old directory witness and gate actual mount to the isolated lane. |
| [Mounted attachment build profile](../../tools/ci/build_windows_native.ps1) | `91eb540ec207960060ec7b494024e53e69aa599e` | 1–102 | Admit the app attachment probe only within the existing mounted CPU configuration and build both targets serially. |
| [Actual application attachment qualification](../../.github/workflows/ci.yml) | `a871afd18f02ecf19c32cfb53bef0d260eff1333` | 1–730 | Run the optional mounted test only after disposable WinFsp provisioning and existing mounted profiles; retain the bounded supervisor output and receipt. |

| [Independent mounted attachment client](../../tests/windows_volume_attachment_tests.cpp) | `2f9852b0c5da953702ee310143d5e3a877434413` | 1–955 | Retain the actual junction witness and use bounded independent Win32 children so the production self-origin guard remains unchanged. Check generated path, reparse identity, exact bytes and child exit. |
| [Attachment client supervisor linkage](../../CMakeLists.txt) | `233fb1117d6ff4a3c6d2992daac8523dfe06e78b` | 1–1,550 | Link the existing bounded CPU process supervisor into the actual attachment fixture; no change to production application or storage format. |

| [Selected ownership test registration](../../CMakeLists.txt) | `4d27a520e57a1f6d897a286e6d7721f54e1e2379` | 1–1,553 | Register the bounded 48-file, four-geometry ownership diagnostic. |
| [Native ownership comparison helpers](../../include/flitzfs/native_filesystem.hpp) | `1ffc700e15b50f081e151dc43a3309023402c9be` | 1–945 | Keep snapshot comparison and current-writer matching private to the existing ownership layer. |
| [Selected ownership diagnostic contract](../../include/flitzfs/native_session.hpp) | `16479cbe9b9126286eb7cded30aa733ee0b10e57` | 1–1,022 | Document separate image and selector budgets, current and baseline bindings, local allocator and provider revisions, and no admission authority. |
| [Writer checkpoint binding](../../src/native_filesystem.cpp) | `0df0a1dc26b6e99718dae6b185f1184cdfda3cbe` | 1–3,248 | Match the current cached namespace root, exact paged checkpoint and same backing before forwarding to the existing changed-object verifier. |
| [Serialized selected ownership shadow](../../src/native_session.cpp) | `3d6c80affec79391aa8ff75c49ab28867a664e94` | 1–2,469 | Validate current owner and budgets before work; carry changed-root observation and current allocation binding through one read-only call. |
| [Paired selector and allocation binding](../../src/native_volume_file.cpp) | `ade40297219c6ce6059bded15102b1f79fa4034d` | 1–1,295 | Require same active region, settled phase and exact selected identity before sampling; recheck provider and allocator binding after the paired selector read. |
| [Selected owner observation interface](../../src/native_volume_file_reclaimer.hpp) | `cddf7dbe4cd101a55146c31d73fd84a64bab3b7a` | 1–127 | Expose the private reclaimer binding and combined sampling only to the owner. |
| [Settled allocation and provider observation](../../src/dense_volume_backing.cpp) | `7cc08e7f22ff88cdc5e0d530f80f2911893067e0` | 1–1,639 | Sample capacity and allocation under the same shared lock; require the captured local revision and any available content revision to remain unchanged. |
| [Settled ownership binding contract](../../src/dense_volume_backing.hpp) | `091434367a2adc7dd2f14039442866eca8d544fe` | 1–165 | Keep the observation explicitly advisory and scoped to the live allocator. |
| [Modeled provider revision](../../tests/dense_file_fixture.hpp) | `695020ceaeecb583f204717c006d11b57d3ccc15` | 1–118 | Optionally report a revision and advance it on all mutating operations, including failures; allow a bounded read/sample observation hook. |
| [Matched selected ownership profile](../../tests/test_native_volume_file.cpp) | `aad71ef9acba389dbf48366ffc00ee53e13ff0a7` | 1–7,360 | Check exact image and selector budgets, stale and foreign observations, two revision changes, unavailable capacity, retained data, rotation and full-audit comparison across both geometries and layouts. |

| [Prospective ownership budget profiles](../../tests/test_native_volume_file.cpp) | `7ab1d70583c7e9de5b64a905f0083f36e08f90b4` | 1–7,410 | Use only the prior measured audit for fixed budget caps; reconcile every admitted result, refusal and matched fallback; preserve the ordinary bounded fixture. |
| [Prospective ownership evaluator](../../tools/dev/evaluate_ownership_budget.py) | `e70419be6d093a7a37c2f42b210c16e752bf5c51` | 1–142 | Validate fixed case and policy coverage, prior-audit dependence, exact fallback arithmetic and immutable training binding before held-out scoring. |
| [Ownership scoring regressions](../../tools/dev/test_evaluate_ownership_budget.py) | `76b5c550a28eaee8d7087d39135fe0b476d3f09a` | 1–55 | Verify the fixed matrix and refusal cost; reject incomplete, repeated and noncausal rows. |

| [Deferred advice test registration](../../CMakeLists.txt) | `15e42e8ae50921ceff9a2262cd5aef5b6bfe9ab6` | 1–1,558 | Register the core two-geometry fault matrix and the independent driver-free callback test with bounded timeouts. |
| [Deferred advice API](../../include/flitzfs/native_session.hpp) | `aebc71e72e053424d0bf1dfc5877b4606c50c594` | 1–1,032 | Distinguish an unmapped reserved area from an attempted owned binding; document cached eligibility and the admitted serialized operation. |
| [Dense materialization policy contract](../../include/flitzfs/native_volume_file.hpp) | `3be13b4c90bc0d57734370fa317dea41d83eb999` | 1–257 | Add explicit eager/default and deferred parameters to both backing and ordinary-file overloads, including conservative reopen semantics. |
| [Funded advisory ownership](../../src/native_session.cpp) | `c400454418ddf7c5090522d1e258807ef1d96658` | 1–2,512 | Reserve the exact area, deny alternate binding, require cached and independently checked input, retain an attempted owner and prevent repeat creation. |
| [Dense creation and reopen policy](../../src/native_volume_file.cpp) | `e2aa30f7807827d08744865dda2b1c772d619fb3` | 1–1,306 | Detect actual dense placement and fully unmapped advice using allocation authority; preserve default and mapped recovery paths. |
| [Admitted deferred CPU maintenance](../../src/windows/winfsp_native.cpp) | `f7f4466a9992b22d053790de87f7f0147e194a07` | 1–2,327 | Keep storage and active-group priorities, use fresh resource admission plus a second foreground check, and publish a diagnostic only after the admitted offer. |
| [Callback advisory contract](../../src/windows/winfsp_native.hpp) | `6a977febd2ec72b557aaac899912519220c0df8f` | 1–294 | Forward the opt-in without changing default callers and append the maintenance receipt without changing older result field positions. |
| [Deferred advice fault matrix](../../tests/test_native_volume_file.cpp) | `2740481a1b5a8110ddfdcaa2e52b2b9e460de034` | 1–7,562 | Compare exact complete EOF, new and restarted funding, one-byte-short refusal, full provider, every interruption and fresh writer readback at both failure units. |
| [Deferred advice callback owner](../../tests/test_winfsp_controller.cpp) | `8441ada53773172bd0dfdebaaad88be22dae72bd` | 1–6,509 | Exercise new and restarted synthetic SDK owners, four resource refusals, one exact settlement and independent recovery, using a separate test mode. |

| [Matched advisory owner cadence](../../tests/profile_dense_rewrite.cpp) | `7496688ef4a16c2fccaecbf310c8f6b13fb83418` | 1–1,042 | Fill the same named corpus in fixed acknowledged input windows, retain the CPU group controller within each owner, separate offers and bounded scrub opportunities, and independently audit every selected namespace and mapped extent. |
| [Advice cadence reconciliation](../../tools/dev/evaluate_advice_cadence.py) | `b1ab8e88d9d8b532cf5931ff53c517d9826360f3` | 1–154 | Verify fixed arm coverage, matched input and owner counts, exact restart flooring and funding transitions, no repeated/unfunded I/O, separate sampled allocation and provider totals. |
| [Advice cadence scoring controls](../../tools/dev/test_evaluate_advice_cadence.py) | `1ecfc43e39f0f7e228be26a994b22011664f8205` | 1–62 | Reject repeated fields/windows, historical input reuse, spurious writes or reads, incorrect mapping and unreconciled provider counters. |

| [High-credit advice lifecycle](../../tests/profile_dense_rewrite.cpp) | `24b01de0580e7db0f2e3884782400d3a4ab3494f` | 1–1,175 | Reuse matched offer/group/scrub/audit helpers with byte-identical low-credit and legacy controls; cross real full-file saves, bulk retirement, fresh input, bounded scrub probes and exact recovery. |
| [High-credit advice reconciliation](../../tools/dev/evaluate_advice_credit.py) | `6f50b06f90bc99737b14574752d05ea692414304` | 1–140 | Bind fixed initial import, owner cadence, exact new funding and mapped state, separate bulk/quiet traffic, and count only actual reopened cursor witnesses. |
| [High-credit evaluator controls](../../tools/dev/test_evaluate_advice_credit.py) | `559888450719a38d425168dd0b1756aa860b7752` | 1–83 | Refuse reused old input and incorrect fresh settlement, require real reopen cursor evidence, reconcile totals and bound scrub offers. |

| [Explicit advisory binding modes](../../include/flitzfs/native_session.hpp) | `3a56980a3caca942df7cfdc9d72f4ae1ac592f0c` | 1–1,034 | Replace positional create/rebuild/budget booleans with seven closed owner modes; isolate dense materialization. |
| [Fresh dense initialization contract](../../include/flitzfs/optimization_state.hpp) | `226098549e44a94f87aa7b08380f098fb5237160` | 1–140 | Private-only slot preparation policy; generic creation retains its default. |
| [Dense funded bind](../../src/native_session.cpp) | `32e76c421894031a2898c1bf67ddccbc4f70e5a8` | 1–2,519 | Select direct initial creation only for the private reserved empty dense area, preserve every legacy/funded binding guard and checked input settlement. |
| [Initial paired publication timing](../../src/optimization_state.cpp) | `de44248bfcceca805054ef6cfe6cce36b9c0c38b` | 1–631 | Pre-encode both peer digests and admit full empty area before writes; only the new dense pair batches its initial fence, with exact complete readback and unchanged separate fences for updates. |
| [Direct initialization and stale reused slots](../../tests/test_native_volume_file.cpp) | `97d66b4291f49a4fe6905619ed528e1ba952814e` | 1–7,716 | Measure matched offer provider bytes/fences and recovered settlement; split physical directory groups, retain stale valid bytes, check every cut and both valid one-directory visibility controls, and prove fresh user writes. |

| [Verified scrub policy test registration](../../CMakeLists.txt) | `394c6314bd92a7f287d9fd60d25a397e163d7485` | 1–1,563 | Register the bounded portable and driver-free native callback cases separately. |
| [Purpose-funded advisory contract](../../include/flitzfs/native_session.hpp) | `5b754900e079f2d4701cffd5313df2ffbc8fc3f1` | 1–1,042 | Document three explicit modes, reserved scrub diagnostic, and private receipt/materialization ownership. |
| [Dense policy API documentation](../../include/flitzfs/native_volume_file.hpp) | `f015151e614ef080f9af0978a3a6c43bdc6dcc3c` | 1–257 | Describe default and optional verified cursor founding and conservative unmapped reopen. |
| [Initial scrub state construction](../../include/flitzfs/optimization_state.hpp) | `d957e45ae8d73b9379cdf64def435144176df074` | 1–141 | Allow a private initial scrub/cold state only at the fresh dense pair constructor. |
| [Verified initial advisory funding](../../src/native_session.cpp) | `2791df634ec72fe7f6718e40796ab36860909500` | 1–2,559 | Keep unmapped proof on exact image/generation, consume it once, choose existing checked input funding when available or settle all current input when paid by verification; retain attempted owner on failure. |
| [Purpose-funded dense factory and reopen](../../src/native_volume_file.cpp) | `28be33e3cbc8bfa1ef467e7680683c8a118eccbb` | 1–1,306 | Pass the explicit mode only for true dense unmapped reservation; preserve mapped recovery and eager creation. |
| [Initial useful verified cursor](../../src/optimization_state.cpp) | `9abd77d183abb1c6118080ee4dee44f5b54b14ed` | 1–635 | Encode the actual scrub and current cold coverage only in the direct fresh dense pair, with the existing readback and validation. |
| [Admitted scrub owner receipt](../../src/windows/winfsp_native.cpp) | `c9d40bf200a8a276aa91d97ac4861e5c8bac68a0` | 1–2,329 | Report initial materialization only from the existing CPU scrub checkpoint after foreground recheck; leave ordinary callback flow unchanged. |
| [Verified scrub fault matrix](../../tests/test_native_volume_file.cpp) | `9889424ee2e8ff26d4b34f6bf9fa1b8c3b89b63d` | 1–7,880 | Test both funding routes, same-generation threshold and stale refusal, existing input-only control, full provider and exact independent recovery across all cuts and both geometries. |
| [Driver-free verified scrub owner](../../tests/test_winfsp_controller.cpp) | `81f80c40b632213650482ccfd7049b74d73e9388` | 1–6,596 | Exercise actual indexed callback producer, retirement, resource refusal, initial cursor and fresh resume through the existing maintenance owner, and independent exact reads. |

| [Three-policy advice replay](../../tests/profile_dense_rewrite.cpp) | `545e557c2a227b3e930a21f54278e9fd6cb2a968` | 1–1,196 | Add the explicit scrub mode, report a cached exact first materialization only when it occurs, keep prior profile output and independently verified workload identical. |
| [Purpose-funded replay reconciliation](../../tools/dev/evaluate_advice_credit.py) | `0a277a9bf0fa39c4adac7f600c0b9ecf1c849672` | 1–178 | Preserve two-arm evaluator output; require an exact one-time verified receipt, current input settlement, matched three-arm history and separate useful-work/provider comparisons. |
| [Purpose replay evaluator controls](../../tools/dev/test_evaluate_advice_credit.py) | `b91c0f183467a074263a23e81360e384b333b501` | 1–103 | Reject missing initial receipt, old-input settlement and below-threshold verified work; preserve earlier input and counter controls. |

| [Observed catalog turn attribution](../../tests/profile_dense_rewrite.cpp) | `1deecfd721b60205e679dd74a616becd8de78ca3` | 1–1,270 | Add a separate CPU profiling mode; partition actual provider counters by controller event, retain mixed and residual traffic, and require zero-work duty deferrals and complete reconciliation. |
| [Matched catalog traffic evaluator](../../tools/dev/evaluate_catalog_turn_io.py) | `4b91234886fbd4addc507c5fe20452fdce9c2e17` | 1–144 | Require exact baseline data and provider outcome, allow only witnessed pacing-count variation, reconcile each window and aggregate actual lookup/sample/publication categories. |
| [Catalog attribution controls](../../tools/dev/test_evaluate_catalog_turn_io.py) | `0a8a4658e378b5cc2ef4ca6172780f62d86b7040` | 1–52 | Reject missing or repeated categories, counter mismatches, unproven lookup and duty work, and any nonpacing difference from the reference; verify generator aggregation. |

| [Borrowed checked catalog receipt](../../include/flitzfs/native_maintenance.hpp) | `bb004245098fee3236ce52151c57e6d872677528` | 1–128 | Document exact scoped provider results, distinct alternate cursor, synchronous non-owning observer and opt-in observation pointer. |
| [Actual query receipt transport](../../src/native_maintenance.cpp) | `4ae3055c56adfa9f2efee16b4474d3492d274d13` | 1–1,813 | Pass one optional observer through the admitted indexed step; retain exact alternate input and output before cursor mutation, report nomination after acceptance, never skip provider work or cached-miss bounds. |
| [Bounded exact receipt shadow](../../tests/profile_dense_rewrite.cpp) | `c683e75bb79eb05b88bcf2aad29eb682f21a25fb` | 1–1,353 | Compare full returned records and cursor under complete immutable binding across fixed direct-mapped capacities; attribute actual whole-turn reads and never use a cached result. |
| [Live and stale receipt controls](../../tests/test_native_group_maintenance.cpp) | `3cc9973781244250b67ee69bfb348461f6d6eb80` | 1–5,844 | Observe existing positive, masked-only and stale modular queries; reconcile all actual successful queries and nominations to controller results, retain exact independent data and publication controls. |
| [Receipt replay evaluator](../../tools/dev/evaluate_catalog_receipts.py) | `f1b154ba3ea79fbf77d852e3b66ae596a410619c` | 1–108 | Reconcile all checked query outcomes, exact non-duty categories and immutable repeated results; check monotonic bounded shadow counts and report segmented matched totals. |
| [Checked receipt evaluator controls](../../tools/dev/test_evaluate_catalog_receipts.py) | `195a7564ca7452f85c13821bcfc578424038cf10` | 1–36 | Reject lost query or nomination, missing capacity, out-of-range or nonmonotonic shadow results and mismatched receipts. |

| [Bounded exact census regression](../../CMakeLists.txt) | `30a9370e07d6f63db6d4db709958675b1b0fae14` | 1–1,566 | Register a single small four-geometry census control; leave existing range and scale profiles unchanged. |
| [Exact catalog census interface](../../include/flitzfs/indexed_coherence.hpp) | `4ad0766c0f1d149365feec4a8bd2b4f5c2c7107e` | 1–160 | Document bounded whole-ID grant, per-step enumeration, complete-only proof, retained allocation and explicit discard; no automatic use. |
| [Private checked ID pagination](../../include/flitzfs/paged_store.hpp) | `a33e461209caaa9fc3cadc691d10091ad8838490` | 1–615 | Expose bounded metadata-only object ID enumeration solely to the existing catalog friend. |
| [Complete checked sorted ID proof](../../src/indexed_coherence.cpp) | `e54d8e3b4132230d5a7b9864851f7f512a0aac7a` | 1–444 | Unify the exact primary/alternate range geometry, validate complete ordered scan and grant, discard on failure, return only absence proof from the full immutable census. |
| [Checked metadata ID walk](../../src/paged_store.cpp) | `b55796ad227d62c272fb0a503a8470986abbf5f1` | 1–4,074 | Enumerate at most the output span via the existing immutable checked metadata walk, with no record payload reads or extra result inventory. |
| [Exact range census and scale controls](../../tests/test_native_group_maintenance.cpp) | `0607f913eaca57260fe7710fe81655fdd8c1b448` | 1–5,975 | Run checked positive, absent, suffix, old/new generation, partial, memory refusal and read-failure controls; compare first and repeated actual read traffic over all three scales and both geometries. |

| [Budgeted census controller regression](../../CMakeLists.txt) | `b076f16aebd487465fe9dbbdf5f2916452d453ac` | 1–1,569 | Register admitted positive, stale, pressure and fallback controls separately from isolated census range tests. |
| [Explicit CPU census policy and progress](../../include/flitzfs/native_maintenance.hpp) | `1b5b468907b2ee3a0f76db5d43e6f506a6dc7be3` | 1–137 | Keep default zero; document bounded maximum complete ID count and actual build/proof/retained allocation counters. |
| [Hard retained census cap](../../src/indexed_coherence.cpp) | `7548a76d25ff0425ba7e26fd6b7f2aaf82c53b7b` | 1–445 | Clamp every caller grant to the hard census maximum before allocation/capacity checks. |
| [Admitted CPU census lifecycle](../../src/native_maintenance.cpp) | `bde8cec83302331bc101be04bb372b2f3277d8c0` | 1–1,876 | Charge exact retained ID bytes only if existing selected scan and preparation grants still fit; one fresh bounded step before undispatched query, no continued build, discard on release/cancel/refusal, use only checked absence; preserve positive provider and live candidate path. |
| [Actual census versus prior receipt profile](../../tests/profile_dense_rewrite.cpp) | `8af6b8e44089359d061383b54e86c5fadf954bd6` | 1–1,402 | Use an explicit trace enum; share receipt counters without shadow allocation, isolate census build turns, enforce one build or actual query, report exact owner memory and actual outcomes. |
| [Census controller lifecycle and positive quality](../../tests/test_native_group_maintenance.cpp) | `dd062e277766776ff2078c80263faa2fcc68edeb` | 1–6,033 | Exercise live, masked and stale modular discovery, invalid cap, tight grant and small cap fallback, fresh/continued/foreground/busy/low-memory pressure and cancel/destructor cleanup; exact independent publication remains required. |
| [Extend observed category validation](../../tools/dev/evaluate_catalog_turn_io.py) | `cb99c8ad2a2781a58779a796cbf6399b102bdab4` | 1–144 | Allow caller-specified categories while keeping the prior default and exact existing reconciliation. |
| [Matched actual census evaluator](../../tools/dev/evaluate_catalog_census_controller.py) | `c658be565f4b35d01f9392a9c70237bcf736c73c` | 1–165 | Match all positive, collision, nomination, query-key and nonquery work; reconcile provider and owner read/turn deltas, census construction and zero-I/O proofs, retained grant and ready per owner. |
| [Actual census evaluator controls](../../tools/dev/test_evaluate_catalog_census_controller.py) | `b7dfacc8f7088f4f1e914c615a03909c3a9cdefb` | 1–63 | Reject changed positive results, query work, unaccounted construction/retained grant, and independent selected data or read counter drift. |

| [Public late-nomination and partial controller census controls](../../tests/test_native_group_maintenance.cpp) | `0f280a5d3b0c4f911487f87fee499a880c69cd04` | 1–6,100 | Pair exact publisher-source primary and secondary shift controls under same ordinary spare allowance; verify positive/collision/nomination and full selected sizes, measure group reads, exercise incomplete census interruption, ordinary continued lookup, memory discard and complete rebuild. |
| [Explicit held-out cohort selection](../../tools/dev/evaluate_catalog_census_controller.py) | `15f0e8bce77e9924668ba56308b3b5456de2bbd6` | 1–169 | Keep exact original default report; accept distinct supported public source cohorts under identical work, byte and lifecycle reconciliation. |
| [Held-out evaluator scope controls](../../tools/dev/test_evaluate_catalog_census_controller.py) | `a6b450eed253af01d343901466f9b8d1de20e322` | 1–68 | Reject absent, duplicate or unsupported cohort selection while preserving exact work and cost tests. |
| [Reproducible independent held-out noise fixture](../../tools/dev/mix_catalog_heldout_corpus.py) | `a40c3f47c8a1fa95c3753d69da6e1a2ba6e2f2ad` | 1–48 | Verify frozen source digest and preserve source order and bytes; reserve new noise namespace and append twenty-four cohort-seeded fixed-size members within the explicit output limit. |
| [Independent fixture generator controls](../../tools/dev/test_mix_catalog_heldout_corpus.py) | `54b6bb36f55770cd7ca9f0e3c143c4ea531dd841` | 1–41 | Verify exact original records, deterministic cohort-bound distinct noise, source digest refusal and reserved namespace collision. |

| [Binding-scoped CPU census demand interface](../../include/flitzfs/native_maintenance.hpp) | `c6d23fbd7aaed450cbc6a8f837c15f20f30486a4` | 1–142 | Separate explicit actual-empty per-step threshold; zero keeps earlier eager opt-in and overall maximum-ID default remains zero; document current capped demand diagnostics. |
| [Exact observed census demand gate](../../src/native_maintenance.cpp) | `48ac51645be9f637b41a31985fc9b4043a30771d` | 1–1,895 | Scale threshold by bounded ID construction steps; count only successful actual empty result without alternate row, reset on exact binding replacement/controller reset/retained allocation release; existing admission and one-step positive check paths remain. |
| [Explicit demand-controlled profile treatment](../../tests/profile_dense_rewrite.cpp) | `172938e78e504bae77a6f9019dad711ba07f8294` | 1–1,421 | Add separately named threshold mode and canonical receipt; require every observed build step has the exact scaled capped binding demand, retain older output and exact default/eager paths. |
| [Sparse positive and multi-step demand lifecycle](../../tests/test_native_group_maintenance.cpp) | `b50ba896ae5b57873d37ff432af7f79e810f2272` | 1–6,153 | Prove sparse public and synthetic positive/stale queries do not build or add reads; exact identical binding replacement clears demand; multi-step pressure requires four new actual empty queries per two-step attempt, rejects invalid grants and preserves independent group. |
| [Bound demand treatment receipt](../../tools/dev/evaluate_catalog_census_controller.py) | `e1db5c85e899ff6b9fd65b4fecb41e33b556d179` | 1–183 | Validate explicit threshold canonical receipt, keep previous default output, preserve strict same positive and query work/selected results and measured cost reconciliation. |
| [Demand treatment receipt controls](../../tools/dev/test_evaluate_catalog_census_controller.py) | `855a4dd15cceee1235173653ddf838275dc4501d` | 1–79 | Reject missing, repeated, unexpected or wrong threshold and invalid threshold value. |
| [Frozen training selection rule](../../tools/dev/select_catalog_census_demand.py) | `b02ab671bde6dbb7335735dece23d59c7e2b51a8` | 1–98 | Require exact 36 training arms and identical baseline bindings, reconciled window costs, sparse positive-neutral controls and fixed 95%/229345-byte criteria; select largest eligible threshold within frozen tolerance. |
| [Threshold choice controls](../../tools/dev/test_select_catalog_census_demand.py) | `6667454318a46fa789a7f53cefbbed821d19968e` | 1–48 | Exercise exact tolerance, exclusion for individual window regression or sparse overhead/insufficient saving, and reject changed baseline or unreconciled aggregate. |

| [Shared counted Zstandard allocation budget](../../src/store_zstd_budget.hpp) | `7b25bc6d30bc15f5bd9003987bfad5bdc1032610` | 1–32 | Preserve the checked header-inclusive allocation/release accounting; the context must outlive its allocations. Both production and shadow exercise the identical cap. |
| [Explicit prefix frame settings](../../src/store_codec.cpp) | `f8b768fc5842948a10bd26271363cfdefe4237cb` | 1–614 | Reuse the unchanged allocator, force single-thread and explicit content-size settings; original production outputs remain exact. No modified decoder or format. |
| [Frozen prefix portfolio and strong comparator](../../tests/test_store_codec.cpp) | `af1bb8c8aa4ba4f51a01f4ccdc6fa70c2012002c` | 1–572 | Independently decode current and candidate frames, count actual bounded workspace, reject duplicate pairs from group-size modeling and price all group counts using the existing mirrored estimator. No expensive alternative added to production. |

| [Successor policy contract](../../src/windows/winfsp_native.hpp) | `a8a993df79a7da477e1902dba5d10da9b6bfa23c` | 1–300 | Explicit optional CPU policy on retired memory reopen, default unchanged; document owner and selected image input. |
| [Successor policy forwarding](../../src/windows/winfsp_native.cpp) | `38897806686567611e9256dbfc2cb567820a3acd` | 1–2,329 | Forward the exact caller policy into the existing grouped adapter factory before rebinding memory ownership; no new worker, data authority or cache persistence. |
| [Owned memory census callback comparison](../../tests/test_winfsp_controller.cpp) | `2f8c732d48e490fd695d8b7a13d7d9609738fc6d` | 1–6,704 | Seed and retire one callback owner, reopen explicit/default policy, compare checked positive results and actual empty reduction; independent selected-head verification of every file. Windows execution pending. |
| [Separate Windows native regression](../../CMakeLists.txt) | `acc2167964d0b1b9b8dc1dc32471602e112fbd9d` | 1–1,571 | Register the independent driver-free callback test with a finite timeout; no changes to other lanes. |

| [Numerical group/cold ordering and actual transform attribution](../../tests/test_native_group_maintenance.cpp) | `eb2ccb0fd3b89f4f6dc460438a9e4f27cb5254cf` | 1–6,247 | Parameterize only the existing profile geometry; frozen deterministic related and independent numerical inputs, complete original/selected/read-range comparisons and diagnostics with independently decoded frames and actual record mix. Existing callers retain prior output and geometry. |
| [Exact numerical receipt comparison](../../tools/dev/evaluate_numeric_collective.py) | `8313a6d1a5f9145197765f23696599992b8a34d7` | 1–111 | Require frozen complete matrix, each protected allocation/checksum report, method/object/byte reconciliation and verified grouping outcome; do not silently merge repeated rows. |
| [Numerical receipt parser controls](../../tools/dev/test_evaluate_numeric_collective.py) | `7b5e4695fb94a4f3340600eff8d01e758433f51b` | 1–56 | Reconciled synthetic report and eight malformed/inconsistent controls, no measurement claims. |

| [Corrected census ownership-checkpoint fixture](../../tests/test_winfsp_controller.cpp) | `9a84dcd9c1dbb2ae1252813cdf39b6ce9ee5681d` | 1–6,718 | Retain first hosted failure, measure actual completed group checkpoint instead of possible unrelated storage handoff, add and verify funding input and detailed checkpoint diagnostics. Strict positive/query/group/content invariants are preserved. Correction hosted execution pending. |

| [Checked shared-base charge shadow](../../tests/test_native_group_maintenance.cpp) | `05edae1e417fd7e5d0e01f3542a265e8096d9f88` | 1–6,314 | Reuse actual selected protected records, construct only a synthetic equivalent wrapper and use existing bounded exact codecs; reprice the same record list without any data or decoder change. |
| [Base charge receipt reconciliation](../../tools/dev/evaluate_base_plane_shadow.py) | `f0892061e8dd64edbd22395542b9e4d27e95d927` | 1–72 | Bind exact trial scope and geometry; accept only independently verified plane charge, reconcile actual base bytes and modeled full allocation. |
| [Base sizing receipt controls](../../tools/dev/test_evaluate_base_plane_shadow.py) | `57cd95553ddd7aa4eb89e950e73b7157468a06d6` | 1–44 | Reconciled synthetic row and seven wrong-codec, decode, charge, size and result controls. |

| [Bounded ordinal nomination shadow target](../../CMakeLists.txt) | `cd0474221fc63b60425e58dc09f539c5d8f36e4f` | 1–1,575 | Separate CPU-only profile/control executable, finite CTest control timeout and same prior build targets. |
| [Shared numerical fixture use](../../tests/test_native_group_maintenance.cpp) | `932ecc100ef9d1a794e2831470ae12ac66209be4` | 1–6,283 | Extract unchanged frozen input generator; all sixteen existing complete-image profiles reproduce exact non-timing fields. |
| [Frozen reusable numerical fixture](../../tests/native_numeric_fixture.hpp) | `0acaf88637077d50bd69fc87167dba6836f2d493` | 1–50 | Fixed integer/byte-only source seeds and family transforms, no duplicate file inputs, no runtime dependency. |
| [Exact bounded lane and pair-cost shadow](../../tests/profile_numeric_lane.cpp) | `82e085edab9d06dc5ed4b3f61bf95ba6d8818bcd` | 1–240 | Six aligned lanes, deterministic circular-order samples and conservative composite candidate; verify actual modular delta and strong current wrapped record charges, compare same protected estimator. No product policy. |
| [Complete lane receipt evaluator](../../tools/dev/evaluate_numeric_lane.py) | `322a75f8a97f91f71bb14d05e352acd0ef6e4e9b` | 1–95 | Require each unordered pair, exact geometry, bounded features, checked frame and signed protected prices; exclude exact duplicate pairs and preserve held-out/negative results. |
| [Lane receipt parser controls](../../tools/dev/test_evaluate_numeric_lane.py) | `33995450eedb56956351048e07219c43c31eaf0b` | 1–38 | New profitable/duplicate synthetic controls and seven malformed receipt cases. |

| [Explicit ordinal policy and progress fields](../../include/flitzfs/native_maintenance.hpp) | `081f95abe088ad6ad89345dfa3a0d4652475eea6` | 1–149 | Default off, no stored keys; annotate current observations, postings, cluster and conservative grant diagnostics. |
| [Ordinal bounded controller integration](../../src/native_maintenance.cpp) | `7f95b922c97773917f9cba7cbf9cc569d2f0eb97` | 1–2,047 | Preserve ordinary admission, exact live revision/content scope, deterministic disjoint bounded clusters, separate optional candidate order and window/grant/reset retirement. Reuse ordinary exact group path and preserve default/census behavior. |
| [Shared frozen ordinal composite primitive](../../src/native_group_ordinal.hpp) | `537086c3587252d0ab524707b6452a0e4d04251f` | 1–57 | Same bit-exact frozen 24 bands and 36 same-lane composites, short input returns zero and no source or decoding dependency. |
| [Shared independent held-out numerical fixtures](../../tests/native_numeric_fixture.hpp) | `738a8a3eb65b9d2f27eb09ed323cf92944e79734` | 1–84 | Move the exact existing holdout generator; no seed or input change. |
| [Current shared ordinal primitive shadow](../../tests/profile_numeric_lane.cpp) | `8b0d5e91f07434acd0d372d7757955bd5cf9d3ed` | 1–176 | Use the product candidate primitive and exact composite enumerator; all prior shadow receipts match and partial extent is refused. |
| [Complete ordinal controller profiles and pressure](../../tests/test_native_group_maintenance.cpp) | `f90a3323e5aef8c09aba36343af970395831db32` | 1–6,397 | Explicit matched policy/geometry modes, actual grant peaks and selected complete images, ordinary-admitted tight refusal, continuation bound and independent reset readback. |
| [Ordinal admission CTest](../../CMakeLists.txt) | `6f02ed1ffd3cf2b724445f197a1d50bee0405f59` | 1–1,577 | Register finite CPU group pressure regression, preserve existing lanes. |
| [Matched ordinal receipt evaluator](../../tools/dev/evaluate_ordinal_controller.py) | `f69cd516937a0416dd0e16e49f8e3f562846a24c` | 1–121 | Reconcile actual complete protected arms, exact controls, measured grant and provider deltas; reject any collective size regression. |
| [Ordinal controller receipt controls](../../tools/dev/test_evaluate_ordinal_controller.py) | `ec661abe1570d4313374f09ebba8965cc31c5e52` | 1–56 | Complete synthetic positive and independent/negative drift, grant and readback refusal controls. |

| [Serialized optional hint shed API](../../include/flitzfs/native_maintenance.hpp) | `8beba69bcb6a63fdeed22b4025330103b978e9b3` | 1–153 | Idempotent narrow owner-side release, preserve active ordinary work; correct existing continuation comment to match bounded nonpublication behavior. |
| [Core optional hint retirement](../../src/native_maintenance.cpp) | `76897f05a3f3a1e2fd0e845fe93b7b1e0b149487` | 1–2,054 | Share existing reset cleanup with API; release lane and census/demand allocations without changing persisted catalog or active ordinary trial. |
| [Fresh outer storage resource refusal](../../src/windows/winfsp_native.cpp) | `6952000584a4b584b45ba027ba904898ac9cec28` | 1–2,335 | Refuse replay before any mutation, shed only optional hints on fresh invalid resource or low storage grant, retain deferral precedence. |
| [Core owner shed and exact re-admission](../../tests/test_native_group_maintenance.cpp) | `8ee0294e8a0ef2beecec3b9946c79900ad8a466e` | 1–6,445 | Active ordinary group survives idempotent lane release, partial demand census release preserves provider/catalog and re-admits exact group. Existing regressions kept. |
| [Actual SDK outer pressure fixture](../../tests/test_winfsp_controller.cpp) | `45d4c42d989afb29ab7ef3d32874279f965eda96` | 1–6,871 | Real 65-extent callback deletion creates storage reaper priority after hints retained; foreground/replay preserve, fresh low/invalid sheds; high recovery, independent file and owner cleanup checks. Exact hosted execution pending. |
| [Separate owner pressure CTests](../../CMakeLists.txt) | `029d549929e26d1e702e46606706da29cb6ae2aa` | 1–1,581 | Register finite CPU core and separate Windows driver-free owner pressure cases; do not change previous matched callback mode. |

| [Frozen actual selected-image read traces](../../tests/native_read_trace_fixture.hpp) | `648a124760d075ff299cc48b3010351873463e1d` | 1–98 | Independent image clone, fixed logical sequences, separate admission and range counters, all results and both backing copies exact; no writes or fences during reads. |
| [Selected numeric image read-trace routing](../../tests/test_native_group_maintenance.cpp) | `c1d4d9702d607163879c4047705397ce75c9a778` | 1–6,452 | Explicit profile flag runs diagnostics on selected cold images only, leaves all existing measurements and other modes unchanged. |
| [Matched read trace reconciliation](../../tools/dev/evaluate_ordinal_read_trace.py) | `72f3cdc8c546b4d8830fbb8ceba7ce14ef1ae0e6` | 1–84 | Exact complete matrix with scope/counter checks, read-only and control parity, previous non-timing image comparison, related aggregate deltas. |
| [Read trace evaluator controls](../../tools/dev/test_evaluate_ordinal_read_trace.py) | `87b19f6ee1f49f955906bbdeb88ffa337c2f6012` | 1–43 | Complete matrix, missing/duplicate traces, wrong scope/bytes, invalid counters and write/fence/exactness refusals. |

| [Output-funded verified batch base reuse](../../src/native_indexed_volume.cpp) | `3fefdd754aef0df53cef2f6af6ec8457dff45554` | 1–3,811 | Conservative requested bytes charge, healthy checkpoint admission, explicit two-base minimum, retained capacity allocation bound, preserved single-frame scratch and exact existing decoder. |
| [Bounded shared-base cache declaration](../../src/native_indexed_volume.hpp) | `8bc61e7b02373b21f0a039c364f02d85c5d3b6f0` | 1–369 | Explicit budget constructor, minimum useful capacity, existing cache identity/generation, tiled member and clear semantics preserved. |
| [Actual alternating shared-base range fixture](../../tests/test_native_indexed_volume.cpp) | `a617ead58ab3067916015ec5ee26a3a13a82d2cc` | 1–3,805 | Three actual replicated bases at both units, one read each under full cache allowance, two under constrained cyclic eviction or full requested-output refusal; fresh batches, surviving replica and both-copy refusal. |
| [Bounded batch-cache CTest](../../CMakeLists.txt) | `b39dff02b8e8c542fb66201242d0de376b06fa82` | 1–1,583 | Independent finite two-unit actual-image fixture, prior query and group tests unchanged. |
| [Matched batch cache replay evaluator](../../tools/dev/evaluate_batch_base_reuse.py) | `a9176bd7d7a4eaa4a6fd2f1b81669ec4bc5af9f5` | 1–69 | Exact selected image/profile and all non-batch/independent/negative controls; no provider range regressions; aggregate actual range bytes and calls. |
| [Batch cache evaluator controls](../../tools/dev/test_evaluate_batch_base_reuse.py) | `c96728184c2744797b78782852c69cdfc02d76a0` | 1–47 | Positive related-batch reduction, control drift, unmatched admission and regression refusal. |

| [Corrected direct SDK pressure reopen](../../tests/test_winfsp_controller.cpp) | `a64fec4dd8401d18d594b1ed0ea899918f29fd8b` | 1–6,879 | Encode ordinary FILE_OPEN disposition for the two direct callback contexts, not the staged supersede path; preserve exact outer retirement pressure and add failure diagnostics. Portable adapter-state preflight and exact corrected 274-entry driver-free hosted Windows lane pass. |

| [Actual scan-window collective size profile](../../tests/profile_numeric_scale.cpp) | `d9127d08d15e350a350df8814f8ec8d02724ef54` | 1–198 | Independent canonical family/order inputs, explicit 512MiB fixture, actual mirrored compact source and selected image, exact retained/readback, bounded controller and no idle provider work. |
| [Bounded numerical scale seed](../../CMakeLists.txt) | `0a5d16df3556384c65eba92dc8c42d675816dde2` | 1–1,588 | Compile independent profiling target; finite 4-family pinned-codec seed with explicit raw skip. |
| [Matched scale receipt evaluator](../../tools/dev/evaluate_numeric_scale.py) | `ef5592314d33139d506befa6df9bc050e8c12216` | 1–104 | Exact scope/digest, physical geometry, grant/inventory, independent and negative-control parity, policy and ordering effects separated. |
| [Scale evaluator controls](../../tools/dev/test_evaluate_numeric_scale.py) | `58955131e6d2ae239ada09db5caf769d57c73d39` | 1–58 | Exact paired and order effects, invalid scope/geometry/grant/authority and file-set/control refusal. |

| [Explicit cross-window advisory grant](../../include/flitzfs/native_maintenance.hpp) | `5cc10979ee8014165f46b1784781abc44f0dbd58` | 1–162 | Separate opt-in maximum, cumulative history counters and retained/granted bytes; existing defaults and narrow owner release semantics preserved. |
| [Bounded live representative ordinal index](../../src/native_maintenance.cpp) | `0666795c4819e268d0665d16bdda9233dad846e8` | 1–2,154 | Current and historical grants funded separately after ordinary and census, exact bound transfer/prune/refresh, current-key postings, checked historical standalone group preparation, deterministic eviction, reset/refusal/complete release. |
| [Actual history scale and stale-binding pressure](../../tests/profile_numeric_scale.cpp) | `bfad001cc737d0f006f684a937f9ccba0af58dfd` | 1–311 | Independent 96-family alternate holdout, exact current/default receipts, retained/granted history bounds, real replay/foreground/low/narrow release, changed prior file and pinned exact data. |
| [Actual serialized SDK history pressure](../../tests/test_winfsp_controller.cpp) | `1913638bf1b3ad98652f026778e15b9198cbaef7` | 1–6,903 | Separate 64-independent-file seed and normal related group, real 65-extent reaper, preserve history on replay/foreground, shed on fresh refusal, verify all files and cleanup. Exact hosted 278-entry Windows lane and 855 SDK checks pass. |
| [History scale and owner pressure CTests](../../CMakeLists.txt) | `3bd62dd4905fafa22584bd588d124872459c498b` | 1–1,595 | Bounded actual codec history profile, raw-capable history pressure and independent Windows SDK mode, earlier test cases unchanged. |
| [Matched representative controller receipts](../../tools/dev/evaluate_ordinal_history.py) | `cef46e30f51ddd2db2da41ca0cbee013f8bed509` | 1–72 | Exact prior scale arms, independent and unrelated controls, separate scratch charge, complete size nonregression and real maintenance work. |
| [Representative receipt validation controls](../../tools/dev/test_evaluate_ordinal_history.py) | `ba7e02c94fc620d8b2cef3926d059b59891d33a5` | 1–39 | Valid saving, invalid grant/size/authority and negative-control drift refusals. |

| [Explicit geometry-gated deferred proposal policy](../../include/flitzfs/native_maintenance.hpp) | `48993b2b3b8e4e8df5b03202d4502dab1e817288` | 1–169 | Requires history, automatic Zstd-capable encoding and full commit-unit isolation; separate deferred/prior-only telemetry, no default or format change. |
| [Checked delayed cross-window settlement](../../src/native_maintenance.cpp) | `d250c0891ab68c9c1e57620f9c12ed1a03031e91` | 1–2,181 | Actual selected mirror capability and codec gate, conservative existing representative headroom, local/exact-base eager, prior-only checked settlement before pressure/scan end, no additional persistent/decoded state. |
| [Variable-size, raw and deferred pressure scale fixture](../../tests/profile_numeric_scale.cpp) | `7d1b0ed260aaa627f33d4da3177b89d9925a3f1e` | 1–375 | Same canonical order/data for old profiles, new independent pair/triple/mixed seeds, explicit raw mode, actual matched complete images and retained deferred-candidate resource/replay/foreground/stale-binding checks. |
| [Coarse delayed publication and pressure CTests](../../CMakeLists.txt) | `5a253ac57e79da85ce050e33a41480139d477786` | 1–1,600 | Actual 256-member coarse spread regression and separately bounded deferred pressure; raw fallback remains testable. |
| [Explicit variable family/store receipt scope](../../tools/dev/evaluate_numeric_scale.py) | `7def6f3570d5190c2d1ed6fe6164852b079dce8c` | 1–106 | Validate canonical file count and logical bytes for fixed or mixed family width and explicit raw control. Existing fixed codec scope unchanged. |
| [Measured delayed-publication comparison](../../tools/dev/evaluate_ordinal_deferred.py) | `ea95e1b155046f0a7a9e69948435db2aad49d31e` | 1–86 | Preserve all initial losses, strict final nonregression, exact prior eager/fine/raw/negative controls, separate selected size and maintenance cost plus grant checks. |
| [Delayed receipt validation controls](../../tools/dev/test_evaluate_ordinal_deferred.py) | `f5236ab41624277331a83998893c3c3cffabac76` | 1–67 | Positive/negative size deltas, exact scope/raw/fine fallback, invalid binding/grant/prior-only and unrelated drift refusals. |


### December 5 selected-image layout attribution

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Selected-image layout fixture CTests](../../CMakeLists.txt) | `599d2b826c5a5a64c18ad71963d28d7fa1a7dee1` | 1–1,604 | Related and unrelated diagnostic cases use exact independently decoded compacted images; codec absence explicitly skips. |
| [Read-only selected layout census](../../tests/native_scale_layout_fixture.hpp) | `eacb06009cddcb1c8f9b5b96a9be54c5e7e156e5` | 1–124 | Inventory bounds and ordering, actual stored mirrored charge, checked base identity and member digests, non-additive marginal accounting, no mutation. |
| [Optional selected layout output](../../tests/profile_numeric_scale.cpp) | `0a9187db9d5b00dcdd7486c25fe1325383b1faeb` | 1–378 | Only compacted verified result emits diagnostics after counters; prior two-row output preserved when off and exact filtered rows when on. |
| [Exact selected-record attribution](../../tools/dev/evaluate_scale_layout.py) | `acf38da8f61f70bccc634552d986ee8aa5516758` | 1–115 | Strict canonical scope, coordinate and object uniqueness, dependencies, digests and full allocation; signed base/member and selector differences. |
| [Layout evaluation validation controls](../../tools/dev/test_evaluate_scale_layout.py) | `ac608795d8d00140a78607c08ad8cf70cbe53101` | 1–58 | Same-base method delta, signed loss and digest difference, invalid inventory, charge and scope rejection. |


### December 5 sparse compatible member portfolio

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Private compatible-family contract](../../include/flitzfs/paged_store.hpp) | `05e432ab8cfa4ca51cd333c5ca6d88afa663cd38` | 1–628 | Sparse owned independent replacements, unchanged membership/root charge, explicit old tie precedence and exact selected IDs; no format or public API. |
| [Prepared family pricing and ownership](../../src/paged_store.cpp) | `31fc66f9d274b5033ac10ae370dddfa772a58919` | 1–4,188 | Validate all sorted family shapes before provider reads; consume funded compatible input, check actual outer entry cost, keep original on tie; exact root/ID selection and no reuse of consumed input; strict existing compacted admission. |
| [Shared-base compatible composition](../../src/native_indexed_volume.cpp) | `81745841aa541ddffb01dba75aa500b4d7ba0313` | 1–3,826 | Verify native extent/base generation/digest and decoded member digest before sparse selection, never mix packed or different reference families; correct prefix/advice counts and root capability. |
| [Existing prefix grant accounting](../../src/native_maintenance.cpp) | `2800208b2d1b8985decbd84ce85f646ec156bb8c` | 1–2,184 | No new fixed grant; sparse candidate consumes staged funded input and its potential encoded replacement. |
| [Actual mixed-method direct cohort](../../tests/profile_numeric_scale.cpp) | `3ffdc5db63e5c6a3fa480711a58d6b2166db3a1e` | 1–449 | Bounded checked three-member proposal, selected methods and exact base identities/decoded digests, release writer before compaction, retained/current verification and complete allocation. |
| [Mixed-method CTest](../../CMakeLists.txt) | `c40c4fbbdcdc85e4d52f542797c8ef4dec74cbf6` | 1–1,607 | Direct exact selected prefix/member telemetry; codec-unavailable skip. |
| [Per-arm physical comparison](../../tools/dev/evaluate_scale_portfolio.py) | `06581aba47a1f81629fae588e88e96e6801d3531` | 1–91 | Require frozen scope/independent and unrelated control; retain signed selected/provider/grant deltas and relative policy losses. |
| [Portfolio evaluator checks](../../tools/dev/test_evaluate_scale_portfolio.py) | `90a1e050516f7fd3b8dd7d557c1c77800abc6cbe` | 1–47 | Signed losses and aggregate exact ties, independent/unrelated mismatch refusal, separate size and work. |


### December 5 qualified fine settlement and layout price retry

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Selected mirror geometry contract](../../include/flitzfs/native_filesystem.hpp) | `551c442db3a43fca412aefb06b531d37b279d662` | 1–947 | Explicit zero sentinel for unmirrored/nonindexed and preserved full-unit pack-floor predicate. |
| [Actual native mirror qualification](../../src/native_filesystem.cpp) | `329fb5db9dd826a6ae7e8da15d67e5503850f022` | 1–3,251 | Read selected paged mirrored layout, no inferred requested geometry; unchanged pack-floor behavior. |
| [Qualified delayed policy and retry telemetry](../../include/flitzfs/native_maintenance.hpp) | `c9c141e08d685174442035d2c20c209525e3b1d4` | 1–171 | Actual 4/64 KiB automatic Zstd mirrors only, explicit opt-in, bounded checked price-tie and retry counters. |
| [Generation-aware final retry and match witness](../../src/native_maintenance.cpp) | `b5e7bb1f09d9833c542032baa01adf1a2d339e10` | 1–2,227 | Existing bounded attempt key now holds exact price generation, stable FIFO iterators avoid duplicate key storage, consume once after preparation starts, no same-generation or non-tie retries, match witness reset with optional grants; unchanged strict publication. |
| [Independent dual-lane and fine-pressure fixture](../../tests/profile_numeric_scale.cpp) | `c5bfd1d8e5707944e1242ecadd1fcd7a145b5c07` | 1–471 | New frozen seed/two modular lanes, exact selected dual recovery and fine 192/64 regression, actual intermediate isolation and raw fallback; retry bound and owner/replay/retained checks. |
| [Qualified fine and dual/unsupported CTests](../../CMakeLists.txt) | `41fa28676779b15ae4f4ff1304b45abec88b3529` | 1–1,614 | Register exact fine settlement, dual price retry, intermediate fallback and fine pressure, explicit codec-unavailable skips. |
| [Qualified actual matrix evaluator](../../tools/dev/evaluate_fine_delayed.py) | `26144c28cb97cbc5bd40ddd1c6c162b136fc283e` | 1–124 | Complete 240 codec / 48 raw / 24 intermediate scopes, per-arm and paired strict selected nonregression, exact grant/negative/fallback and bounded retry checks. |
| [Fine-policy evaluator controls](../../tools/dev/test_evaluate_fine_delayed.py) | `ef5b01d736bf0bef380f622c3ae697e9f43f3ff6` | 1–51 | Fine work/size separation, price retry bound, raw/intermediate and unrelated posting drift refusal. |


### December 5 actual selected scale read traces

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Reusable checked selected-read fixture](../../tests/native_read_trace_fixture.hpp) | `9b17007c2fe79ee956fcdf5be5ed8ec535c4804b` | 1–116 | Exact provider clone capacity and storage limits, frozen logical range validation, requested/all inode resolution, read-only data/backing checks; separate admission from range counters. |
| [Canonical scale trace selection](../../tests/profile_numeric_scale.cpp) | `219c42180ce3a26ce8939aa7eb33315e1e1f6e7b` | 1–503 | Whole/hot/family/interleaved fixed coordinates, bounded output, actual verified compacted backing and unchanged two-row selected receipt. |
| [Actual scale read CTests](../../CMakeLists.txt) | `11dcbc367c3f605df5f0da0375bc50cacbae533d` | 1–1,618 | Related/unrelated exact CPU read-only controls with explicit codec-unavailable skip. |
| [Selected-image read comparison](../../tools/dev/evaluate_scale_read_trace.py) | `7adc6816e5cc6b41e71cbc7ed17aeeb9d56b628b` | 1–95 | Complete 128 profiles/1536 rows, exact source-selected receipt before data interpretation, checked logical/fence/write scope, signed admission/range costs and unrelated equality. |
| [Read receipt negative controls](../../tools/dev/test_evaluate_scale_read_trace.py) | `cd47c1436516ac9550c3200abff16524d4307432` | 1–51 | Reject missing/duplicate/wrong-scope, write/fence/data mismatch and unrelated drift; preserve both admission and range regression signs. |

### December 5 bounded verified partial-member retention

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Shared-base/optional member read cache](../../src/native_indexed_volume.cpp) | `6162407600bbef030222ff20efea7467fb7aedbf` | 1–3,903 | Charge actual retained frame/metadata capacities from spare base payload, evict before required base, preserve original tile; exact group dependency recency and descriptor/backreference lookup, health recheck, explicit decoder route excluded. No reuse by mutation or audit. |
| [Bounded cache contract](../../src/native_indexed_volume.hpp) | `9832d23bcd7130ea1c8fa6700c804bd349c77ed8` | 1–398 | Checked payload offset, owner/object/dependency binding, private spare grant/LRU, scoped view and parameter contracts. |
| [Partial member fixture and route control](../../tests/test_native_indexed_volume.cpp) | `095a20cb56c89621b7c030af0bbf3cd666445111` | 1–3,922 | Actual independent and grouped ranges at both mirror units, output cap, base/tile priority and base recency, overwrite/truncate/held-reader and audit, routed ready result after a CPU cache warm. |
| [Partial member CTest](../../CMakeLists.txt) | `cdce9f86c6bb933ffacf2b251e8fc13e37dd6501` | 1–1,619 | New explicit bounded test, no codec-required skip; prior base and route tests preserved. |
| [Read-cache comparison](../../tools/dev/evaluate_partial_cache.py) | `48932f637bbe0772af938cd40f837c6e6241594c` | 1–85 | Exact non-read and logical/admission rows, unchanged direct controls, signed range provider deltas and inventory matching. |
| [Receipt comparator tests](../../tools/dev/test_evaluate_partial_cache.py) | `3e3cd6732025a81c4eba1d80f0c8a10caa8c89c6` | 1–33 | Reject selection/admission/direct mismatch, retain losses. |

### December 5 independently observed effective release placement

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Dense paired trace observation boundaries](../../tests/profile_dense_rewrite.cpp) | `3aa1a8eb9a124640c9d3b54ac3515377a2be531c` | 1–1,438 | Explicit ordinary paired trace suffix only; clone at actual pin/acknowledgement/release/settlement; existing provider and selected/retained receipts unchanged. |
| [Checked release census fixture](../../tests/dense_release_census_fixture.hpp) | `3bfb00c7ebc16b572a475b3af8f99a5b86063b7f` | 1–196 | Full image/virtual record identity, independently checked roots/ranges and data role, actual reader generation binding and pinned byte proof, exact mirrored charges; read-only adapter and clone, no allocator authority. |
| [Finite-region placement shadow](../../tools/dev/evaluate_release_placement.py) | `a7da0f62eb06556c65dfa41c96ea5aaa0db131d4` | 1–307 | Fixed 24-profile/56-event inventory, exact stdout, release/dependency closure and censoring, allocate before same-publication release, common capacity/reserved scratch, causal and explicitly future-known policies, all failures retained. |
| [Placement shadow controls](../../tools/dev/test_evaluate_release_placement.py) | `3e5d2c1358bceebc434c8ff763b95feadd359670` | 1–62 | Fixed reserve and live copy, no early publication-release credit, missing dependency refusal and full identity parsing. |

### December 5 exact recurring foreground demand

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Fixed-leaf checked lookup replacement](../../src/paged_store.cpp) | `ad680d1c0b4ef1bf3793b0decbc773c37a30e501` | 1–4,242 | Packed unique ranks and stable Node locations, same four leaves and branch/inventory grants; exact four-demand advisory history bound to existing checked metadata scope, no new authority, FIFO for other shared-scope queries and independent paths. |
| [Foreground query scope contract](../../include/flitzfs/paged_store.hpp) | `54d6651afd1778aebc73cb7e60fb73ce324fc094` | 1–633 | Explicit exact owner/block hint, zero sentinel and scoped metadata ownership; no persisted/API capability change. |
| [Native demand eligibility](../../src/native_filesystem.cpp) | `f12954b4d75d077292f40c2fd899eab121954f89` | 1–3,256 | CPU-only sub-extent request wholly within one logical extent, preserved separate prepared-route metadata and existing generation/health/exception behavior. |
| [Frozen phase-changing read diagnostic](../../tests/profile_numeric_scale.cpp) | `d28596b3de02e4ef5cac1aa33372d86f585874b3` | 1–515 | Optional fifth trace with hot/full/interleaved/family/full/interleaved, same original receipts and exact logical bytes. |
| [Mixed metadata control registration](../../CMakeLists.txt) | `0c93747a60e3a41693984029874a9db981c4a4b6` | 1–1,620 | Exact selected mixed trace CTest and codec-unavailable skip; existing route, read and metadata controls preserved. |

### December 5 adaptive transform sizing

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Test registration](../../CMakeLists.txt) | `7e6ae66d0550715ef58bfd531f363ce7068c132d` | 1–1,621 | Bounded transform control, prior diagnostics and raw codec skip retained. |
| [Selected record transform fixture](../../tests/native_transform_shadow_fixture.hpp) | `ddb4a9964929217fbe08df5419f355b199e7e3d2` | 1–320 | Exact marker, word and incomplete-tail inverse; full cold encoder/selector charge; checked selected dependency closure and retained file verification. Test-only; no persisted decoder feature. |
| [Scale diagnostic](../../tests/profile_numeric_scale.cpp) | `6c2558f4c977117dd028a0602b526dc12e7e3b9b` | 1–524 | Typed mutually exclusive diagnostic modes and named holdout route, unchanged baseline selection receipts. |
| [GDAL rebuild](../../tools/dev/build_gdal_transform_corpus.py) | `5477fafc146af336e16f2ac759ebe18b6e5c76a3` | 1–46 | Exact published blob, byte, record inventory and fixture digest verification; new output only. |
| [GDAL rebuild controls](../../tools/dev/test_build_gdal_transform_corpus.py) | `fe19e29ef98f13f69250daedd9252a685ed79535` | 1–33 | Offline exact reconstruction and mismatched fixture refusal. |
| [Shadow evaluator](../../tools/dev/evaluate_transform_shadow.py) | `769ff3b0d084dc9b9cffebea142eba5fccaa4e09` | 1–130 | Reconciles complete selected costs, all candidate minima, owner and base closure, unchanged original numeric receipt. |
| [Evaluator controls](../../tools/dev/test_evaluate_transform_shadow.py) | `e2e54c94f608454be1e6dcbad33244dfabdf8037` | 1–44 | Exact and inconsistent candidate, dependency and subtotal controls. |

### December 5 actual funded cold allocation screening

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Screen state and exact proof](../../src/paged_store.cpp) | `f583f85bef2afd03fb58fd4b9cd533250e2639e6` | 1–4,289 | Existing disjoint midpoint ratio remains; bounded small/coarse follow-up skips sampled ranks, fails open on incomplete codec trials, and declines only on an exact optimistic whole-image lower bound. Checked root price fetched only if needed; no private writes or charge on decline. |
| [Private cold screen contract](../../include/flitzfs/paged_store.hpp) | `0ac3b594df7a3b04c1a659d0ec4d48e7ccffce66` | 1–636 | Explicit occupied-boundary value, zero disables optional proof; no persisted format or public selection authority. |
| [Native session boundary](../../src/native_session.cpp) | `d8ff82ae370c99716f88aa2530d6a3aa12bfc697` | 1–2,562 | Same existing occupied-image comparison at staging and final independent publication; screened mode only, no funding reservation change, exact checkpoint staleness retained. |
| [Native rebuild forwarding](../../src/native_filesystem.cpp) | `bc451b35ee60571395b9d2b9858da5abc2c09b46` | 1–3,257 | Bound only when applicable, preserve other preparation modes and byte codecs. |
| [Native private signature](../../include/flitzfs/native_filesystem.hpp) | `7a3d87da67e07c12b85fe6d33c2f20731e2550c7` | 1–947 | Default-disabled private bound, existing callers unchanged. |
| [Actual cold-stage fixture](../../tests/native_cold_stage_fixture.hpp) | `aff20986f366d7635d631e3c790b16eb5360e1a8` | 1–245 | All-data checked price, sample and exact lower bounds, genuine input-funded closed/resume lifecycle, retained and current bytes, no immediate reoffer, four deterministic controls. |
| [Shared selected corpus helpers](../../tests/native_named_selection_fixture.hpp) | `059214dc6c6f8c67d072730764f2f4b8327c6290` | 1–59 | Common bounded RAM construction, named ingestion, grouping settlement and exact retained/selected verification. |
| [Transform diagnostic refactor](../../tests/native_transform_shadow_fixture.hpp) | `f11483e30ae7e6dd768d1e14cb06c34ce88155df` | 1–285 | Same selected image, supported and proposed price path; shared fixture machinery, no output change. |
| [Diagnostic routing](../../tests/profile_numeric_scale.cpp) | `5b88b25693b575e94845eb1f53a4eace9a4d8305` | 1–531 | Explicit named cold and synthetic control routes; original selected profiles intact. |
| [Cold allocation control registration](../../CMakeLists.txt) | `9895a98809f3bcc3af4b7d24daecbc27c5345f21` | 1–1,624 | Bounded deterministic control, explicit both-codec unavailable skip. |
| [Cold receipt evaluator](../../tools/dev/evaluate_cold_allocation.py) | `529e7d1efaf51359a8867230af6f2f567e9eae68` | 1–70 | Reconciles exact inventory/sample math, actual published selection and no-go write/settlement boundaries for all named arms. |
| [Receipt controls](../../tools/dev/test_evaluate_cold_allocation.py) | `8a4995227f3da580089e2c59baf9bf3c5e9f5842` | 1–46 | Exact no-op, estimate-only rejection, inappropriate write and publication checks. |

### December 5 heterogeneous cold sampling shadow

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Selected data sampling fixture](../../tests/native_cold_sampling_fixture.hpp) | `b65f94fb9f9c9a48a025c7724816293d15a40b65` | 1–51 | Actual preserved compacted independent/grouped selected data, exact file and prior verification, complete all-data cold prices and role/identity receipts. No product authority. |
| [Named diagnostic route](../../tests/profile_numeric_scale.cpp) | `c407d833375f686536e9078f1d93a26ef782fcf9` | 1–534 | Explicit selected cold sample shadow route and raw capability skip. Existing tests unchanged. |
| [Frozen heterogeneous corpus builder](../../tools/dev/build_cold_sampling_corpus.py) | `bb41b0053be23dc297d4e61a9f2afd7a84a1cb00` | 1–99 | Exact prior fixture SHA, bounded record parsing, independently labeled deterministic controls, insertion-order variants, fresh bounded output only. |
| [Cold sample evaluator](../../tools/dev/evaluate_cold_sampling.py) | `9005cdcbc8b68d672840c0523123e345b1e6e23e` | 1–101 | Exact charge and rank receipt reconciliation, disjoint ordinal/protected strata, exact fractional thresholds, unique decode work, separate material and complete price. |
| [Sampling arithmetic controls](../../tools/dev/test_cold_sampling.py) | `37c14d78846f08c32228723a8180d385754a277e` | 1–56 | Stratification boundaries, tied prices, duplicate byte midpoints, exact source digest refusal and order-invariant payload controls. |

### December 5 checked protected-byte cold screening

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Checked aggregate sample traversal](../../src/paged_store.cpp) | `503d6d578ef9f3ec8aae11ced8351b1002b552a2` | 1–4,365 | Fuses rank and stored prefix sums from checked refs, descends exact payload-plus-header charge, preserves the small rank/complete-price proof, and represents equal byte intervals at the old nominal count for larger inventories. Reuses the last exact interval saving for repeated positions, splits integer products before division, no new payload or publication authority. |
| [Independent vector price and actual controls](../../tests/native_cold_stage_fixture.hpp) | `c916c48cb6a1516174f00f91e2ace94ebe82d60e` | 1–314 | Independent cumulative-price benchmark, exact integer gate and unique sampled bytes, genuine funded stage and retained/selected readback, large heterogeneous success and dominant-record repeated midpoint controls; original small receipts unchanged. |
| [Diagnostic dispatch](../../tests/profile_numeric_scale.cpp) | `db8b1f8408e5ab194066bc60dd674d63d9fe6743` | 1–537 | Explicit large-count control, original diagnostic routes retained. |
| [Control registration](../../CMakeLists.txt) | `0e919b1a465572cb0882960b08b56f1d45ae83a1` | 1–1,627 | Separate bounded codec-dependent large sample control and exact skip. |
| [Independent confirmation fixture](../../tools/dev/build_cold_sampling_corpus.py) | `1aa28130a78f65271b1f93014a911c1afe7fb0b0` | 1–148 | Common bounded matrix encoder, frozen official source blob and SHA verification, separate confirmation seed and full fixture digest, no executable source or overwrite. |
| [Actual stage comparator](../../tools/dev/evaluate_cold_sampling.py) | `31326f1fc7575c3cd8ebe55a3128d1c71cd90de6` | 1–175 | Preserves original primary/boundary scoring, separate confirmation, reconciles every raw integer byte sample and actual funded publication, write/settlement boundaries and signed work deltas. |
| [Publisher and stage receipt controls](../../tools/dev/test_cold_sampling.py) | `5b3656dfaa430b15fd14a040bab1ea0a036d83fd` | 1–92 | Exact independent publisher binding, repeated sample arithmetic and actual stage gate/charge refusal controls. |

### December 6 exact no-gain cold trial receipts

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Candidate-local cold counters and no-gain reuse](../../src/paged_store.cpp) | `33f14cd938ed6084bb2d91ae1e1695fad7c60b11` | 1–4,398 | Fixed sorted receipt of at most 128 fully evaluated no-smaller source IDs; exact immutable screened source only. Batch/single copy still independently decode and preserve actual record encoding, same cold work quantum and coverage semantics; incomplete/winning trials retain original route. |
| [Advisory progress counters](../../include/flitzfs/paged_store.hpp) | `015636d81feed7ae74e9367490d6577a39bfb491` | 1–640 | Candidate-local actual cold encoder calls/reuse counts, no persisted meaning or publication authority. |
| [Real trial and timing fixture](../../tests/native_cold_stage_fixture.hpp) | `75b57f5ee764d27fbeb23a32154b42eb189a53c8` | 1–340 | Collect complete counters only at ready; independent selected-price no-gain control, unchanged provider receipts and explicit optional stage-only timing. |
| [Timing diagnostic dispatch](../../tests/profile_numeric_scale.cpp) | `09c9a0e73c8c56d9fa74111fe91107bb911a7500` | 1–538 | Named timing route shares exact selected fixture; all ordinary diagnostics remain deterministic. |
| [Exact reuse evaluator](../../tools/dev/evaluate_cold_trial_reuse.py) | `e41e5850a320150f917dd28a28bd6199fdbcf504` | 1–104 | Reconstructs independent sample no-gain counts from frozen exact data rows, checks all selected/provider/funding fields without relaxing them, reconciles actual call reductions and separates timing. |
| [Receipt controls](../../tools/dev/test_evaluate_cold_trial_reuse.py) | `d3b040a89c98ad609c5d1ac031289d037f5fdb04` | 1–36 | Exact ready, incorrect count, provider drift, incomplete decline and frozen matrix controls. |

### December 6 successful-frame capacity shadow

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Named sampling fixture](../../tests/native_cold_sampling_fixture.hpp) | `bab8da7fb66f08106ba8877b3074c72fd4f98d8a` | 1–39 | One ordinary closed selection workflow; existing selected source and sample pricing unchanged. |
| [Test-only capacity and retention](../../tests/native_cold_success_capacity_fixture.hpp) | `058a06bc385dd102387d7599b10eb24ce9f1b4ae` | 1–91 | Exact fresh bounded trials on frozen selected records; charge actual vector capacity and fixed controls, move ownership, re-read/decode/digest each retained sample before release. |
| [Shared named selection lifecycle](../../tests/native_named_selection_fixture.hpp) | `1d7068a85022f26235f5e7d22a05baad90d6d79f` | 1–79 | Shared selected independent/grouped closed-reader lifetime and retained verification, no live-owner alias. |
| [Named transform shadow](../../tests/native_transform_shadow_fixture.hpp) | `1e6026c4f104030b2b850e27f210fbfa36ed615f` | 1–273 | Reuses ordinary selected lifecycle without changing price trials or independently verified data. |
| [Capacity diagnostic dispatch](../../tests/profile_numeric_scale.cpp) | `a39db673b2f7f55b2c5ff2e792ecfc80a3893172` | 1–542 | New opt-in test-only command, no product runtime dependency; previous deterministic routes unchanged. |
| [Capacity receipt evaluator](../../tools/dev/evaluate_cold_success_capacity.py) | `cc3752f685b18b1f2f40eee89c5b743e6a7e1d47` | 1–111 | Exact frozen selected IDs, prices and order, actual bound and readback, metadata and vector capacities; finite models with complete log inventory. |
| [Frozen sample receipt reconstruction](../../tools/dev/evaluate_cold_trial_reuse.py) | `f24512e0841cb809115c7097e002bf0c5676d920` | 1–115 | One source of selected record identity for both evaluators; prior no-win counts independently reconstructed unchanged. |
| [Capacity model checks](../../tools/dev/test_evaluate_cold_success_capacity.py) | `bb430b5ece7ee8e558214ad00d8224cc95e4f076` | 1–46 | Actual capacity rather than length, fixed controls, slot limit, identity/capacity/retention refusal and frozen winning inventory. |

### December 6 exact successful cold-preset replay

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Advisory full search and recipe progress](../../include/flitzfs/paged_store.hpp) | `40a9352ddce4a4cd76fbfa3c800de19ca12ad729` | 1–640 | Two candidate-local recipe counters; no persisted interpretation or publication authority. |
| [Checked candidate winning recipe reuse](../../src/paged_store.cpp) | `92ec8917738fff79ef282955ef5dc522d6497042` | 1–4,453 | Optional <=12 KiB sorted table, current selected source ID and stored-record digest; shared ordinary/mirrored copy trial, independent source decode, complete fallback, unchanged quota/coverage and release before index. |
| [One exact winning-preset replay](../../src/store_codec.cpp) | `75e91c7009657bbe1fe6d6c42e21feb0153110c6` | 1–676 | Shared bounded preset and reversible plane preparation; optional complete observation, exact upper bound/encoded length/digest, independent CPU verification and ordinary refusal fallback. |
| [Ephemeral cold recipe contract](../../src/store_codec.hpp) | `bb2bf465a59e918aabfb36b0a347b7c96d213f99` | 1–115 | Documented input/output, no payload or persisted codec meaning; observation only for complete successful trial. |
| [Exact named recipe shadow](../../tests/native_cold_recipe_fixture.hpp) | `92d1ba1640ee68fb4984ca062ee7232b82202897` | 1–68 | Independent closed selected arms and separately bounded replay context, exact frame/digest, preset counts and separate timing. |
| [Actual staged recipe receipts](../../tests/native_cold_stage_fixture.hpp) | `7af0f706514e291a6195281fb4b439351daaadeb` | 1–365 | Shared distinct byte midpoint fixture visitor; ready-only counts, exact synthetic closure and preserved existing deterministic provider receipts. |
| [Retained capacity fixture reuse](../../tests/native_cold_success_capacity_fixture.hpp) | `27e418c1ad88d1d75fe46f4cdb77a1409034c14f` | 1–82 | Shared selected byte midpoint visitor; existing actual vector capacity/charge and readback unchanged. |
| [Winning recipe diagnostic dispatch](../../tests/profile_numeric_scale.cpp) | `c1751445c449874ae514c1b8e7623cb1525817d8` | 1–546 | Explicit diagnostic only, no runtime product dependencies. |
| [Winning recipe refusal and exact replay checks](../../tests/test_store_codec.cpp) | `5e017d3c477f1d72f891707ec72cfed4660a72ac` | 1–605 | Intervening independent trial, rejected codec/level/bound/size/digest, changed source, allocation refusal, raw and plane-feature scope, ordinary fallback. |
| [Recipe evidence evaluator](../../tools/dev/evaluate_cold_recipe.py) | `8b5974db1cff1bbc58f470d15e6b1d4a571bcec9` | 1–162 | Exact frozen source/sample/preset receipt, bound and stage hash, independent winner counts, unchanged selected/provider/funding outcome, separate timing. |
| [Recipe evidence negative controls](../../tools/dev/test_evaluate_cold_recipe.py) | `ebd38321fb5b9581a2efd2b932861a863ce39b99` | 1–33 | Ready/declined field closure and exact frozen large/small winning counts. |

### December 6 isolated semantic daemon supervision

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Private official supervised daemon](../../tools/ci/hosted_semantic.py) | `3985c14d51f28e192fa1a789ca1048cde3d4b0f5` | 1–715 | Explicit documented Torch intra/inter-op CPU setters before provider/model work; actual affinity/PID receipt, private PID ownership, confirmed CLI stop and owned child reap; one confirmed task-pressure retry even for zero chunks/nonzero command. No cap change or incomplete source route promotion. |
| [Supervision and retry controls](../../tools/ci/test_hosted_semantic.py) | `096e24652cf58165e5a8badf6b4a142e8e2ba301` | 1–600 | Synthetic inert provider/CPU module and actual owned child lifecycle; exact restart, wrong thread and mismatched PID refusal, forced owned cleanup, zero-chunk/nonzero command retry only on increased task counter; existing source-binding and hostile-wheel checks. |

### December 6 collective section-base placement shadow

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Actual selected synthetic base alternatives](../../tests/native_group_section_placement_fixture.hpp) | `025b9f4e3d6b9bb9f2923a86961fb0d364ceafb7` | 1–181 | Independent current section reproduction, shared-only placements, actual base/member inventory and digest, complete supported member/outer codec comparison, whole mirrored price and retained readback; no production write. |
| [Section placement diagnostic dispatch](../../tests/profile_numeric_scale.cpp) | `933a25942a8cf9419d28dc2c0d734300edeb46a3` | 1–550 | Explicit named test route, unchanged original diagnostics and raw refusal. |
| [Four-release frozen source builder](../../tools/dev/build_group_section_corpus.py) | `f94b5d5a2853bd41a843301d483557bd4976905f` | 1–59 | Reuses exact publisher blob and named fixture framing, allowed source inventory, complete SHA-256 of both ingest orders. |
| [Group and complete allocation receipt evaluator](../../tools/dev/evaluate_group_section_placement.py) | `e128f3ba6f7fefdd5d9fe89229dfb771374a7d9c` | 1–95 | Exact prior mixed selected inventory, unique ordered groups, every per-base choice and aggregate cost, complete nonexpanding image and separate timing. |
| [Group cost and source reconstruction controls](../../tools/dev/test_evaluate_group_section_placement.py) | `d0dc677fed4ac52c9f0eb0ea85d1a120445e63de` | 1–45 | Exact strongest control and variant minima, invalid/changed inventory or price refusal, deterministic alternate order and drift rejection. |

### December 6 same-base foreground outer-price shadow

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Exact selected member inner/outer pricing](../../tests/native_group_outer_price_fixture.hpp) | `a1cce370f09558460631cdd3960d11991281750f` | 1–76 | Actual base and membership retained, six existing method candidates, independently checked member and foreground outer decode, strongest actual/minimum-inner control, complete mirrored price; no production writes. |
| [Shared diagnostic group inventory and method portfolio](../../tests/native_group_section_placement_fixture.hpp) | `7c875b3d123486c808e213bbcb54c45b0ddc06f2` | 1–193 | Single checked selected group collection and deterministic six-method visitor; previous section variant measurements unchanged. |
| [Outer-price diagnostic dispatch](../../tests/profile_numeric_scale.cpp) | `35cf2bacad29741711f432eb2ca809ca4d345a21` | 1–554 | Explicit named test route and raw skip, no product runtime dependencies. |
| [Exact prior selected inventory and price closure](../../tools/dev/evaluate_group_outer_price.py) | `481fccb186e30549d158b67270b6641704f46c20` | 1–87 | Binds base/member count and complete selected image, actual/inner/outer cost, extra larger-frame logical work and separate timing. |
| [Outer-price negative controls](../../tools/dev/test_evaluate_group_outer_price.py) | `2e9eafd6944fbb961d4ed63f5bb35ec9c93549a5` | 1–21 | Exact inner-control minimum and larger-frame requirement, invalid method/price and changed group identity refusal. |

### December 6 fixed-membership prefix recoding diagnostic

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Actual private selected member recoding](../../tests/native_group_settled_prefix_fixture.hpp) | `488ca3f5b3e1cf323c0607ec4959b6233717cde9` | 1–197 | Only selected anchor-copy members, exact independent base/member/source proofs, strict inner and foreground price, actual private checkpoint/rebuild, same final identity, all unrelated object bytes/revisions and native root checked; matched direct/batch reads; no installed authority. |
| [Settled prefix diagnostic dispatch](../../tests/profile_numeric_scale.cpp) | `e2f73862a27cb1233fce998e1fb5f12d0f9e4b7a` | 1–558 | Explicit named test route, raw refusal and unchanged existing diagnostics. |
| [Frozen multi-release publisher fixture builder](../../tools/dev/build_group_section_corpus.py) | `b1cca15a1f8b634680627e252f90d8c27e2f0d89` | 1–66 | Cohort-specific publisher allowlist and exact count, commit-pinned Git blob and SHA-256, unchanged original default and both fixture orders. |
| [Actual price and paired read evaluator](../../tools/dev/evaluate_group_settled_prefix.py) | `117ccff466b6c16d04a044291f9c9a366affe625` | 1–91 | Prior complete prices and selected inventories, exact capability and private write closure, paired provider and timing receipts; new holdout exact nonexpansion. |
| [Negative receipt controls](../../tools/dev/test_evaluate_group_settled_prefix.py) | `135aa2dac48fee033b2a6546c8c587948bb7e6cd` | 1–28 | Regression, capability/count/inventory mismatch and incomplete read pairs refused. |

### December 6 fixed-membership inner/outer cold competition

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Shared verified prefix proposals](../../tests/native_group_settled_prefix_fixture.hpp) | `741662535a896496fe4f2d302b9b842a11352ad4` | 1–221 | Extract single immutable checked proposal function with identical source, base, member, foreground price and root proof; four earlier private recoding/read profiles reproduce. |
| [Exact competing cold member price](../../tests/native_group_settled_cold_fixture.hpp) | `82afa42d5825a23f148b748641ac8d6afe8507f3` | 1–82 | Existing all-data cold baseline; only qualified prefix body outer trials; independent decode and unchanged data/metadata/root inventory, exact full mirrored price; no publication. |
| [Settled cold diagnostic dispatch](../../tests/profile_numeric_scale.cpp) | `de343eb128338784c7b30f0834432219f9739d0b` | 1–562 | Explicit named route and unchanged prior options, raw refusal. |
| [Prior actual and exact cold cost evaluator](../../tools/dev/evaluate_group_settled_cold.py) | `4ac1c75a7694392a14705480d274f166d775d544` | 1–86 | Exact prior profile/inventory, individual strict price competition, capability and whole allocation, separate timings. |
| [Competing price negative controls](../../tools/dev/test_evaluate_group_settled_cold.py) | `3a08f51e8579763164941290fcab955acdc335e6` | 1–25 | Invalid member cost, capability, actual inventory or selection rejected. |

### December 6 coordinate-preserving numerical lane mosaic shadow

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Exact sampled lane mosaic and complete pricing](../../tests/native_group_lane_mosaic_fixture.hpp) | `295d8dc3f204995e487f8c6b6d71b11f5aa91a8c` | 1–183 | Fixed coordinate, circular span and deterministic incumbent tie, checked materialized normal base, existing all-method portfolio, all-data cold and root capability price, no production write. |
| [Shared existing method pricing with capability receipt](../../tests/native_group_section_placement_fixture.hpp) | `130988e2bd05f77117dd1353339a3adbee2329db` | 1–196 | Existing portfolio unchanged; report minimum required supported method capability per selected price, exact earlier section and cold controls. |
| [Mosaic synthetic cohorts and actual selected diagnostic](../../tests/profile_numeric_scale.cpp) | `088a500a12e8551cba534bbc4f21e19b681b079c` | 1–571 | New fixed/rotating independent lane fixtures, preserve old source recipes, actual ordinary settled groups and verified retained readers, named route and raw refusal. |
| [Frozen profile and group price evaluator](../../tools/dev/evaluate_group_lane_mosaic.py) | `5f744ebc8f395a80fbc4d43fe468c29a436897ae` | 1–110 | Actual numerical selected and prior exact named cold inventory, strict cost/capability and lane receipt aggregates, unrelated controls, complete price fallback. |
| [Lane mosaic evaluator controls](../../tools/dev/test_evaluate_group_lane_mosaic.py) | `e2cade18b4f89d4193d77da23399b418036c9da1` | 1–26 | Refuse unpriced method, incorrect capability, invalid lane receipts, complete or inventory drift. |

### December 6 bounded exact evidence navigation

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Bounded exact receipt resolver and JSON Pointer views](../../tools/dev/repo_evidence.py) | `b783a7247eb4d6036f65f959ce3c2f0f48ccfd0f` | 1–180 | Maintained state/history routes, exact first-parent Git diff and explicit receipt path; shallow refusal, strict JSON and safe relative paths, exact pointer parsing, bounded child/value output. |
| [Context tool CLI](../../tools/dev/repo_context.py) | `431c63c61eb6dd86485c2368b8928ae5c69b31e5` | 1–301 | Preserves prior package/source review behavior, new bounded exclusive evidence modes, explicit offset and error handling. |
| [Receipt navigation tests](../../tools/dev/test_repo_evidence.py) | `dc3f013c2014e0bce15f8fd16983caa6b5b91232` | 1–130 | Mapped and exact commit paths, multiple/root/shallow and invalid paths, strict JSON, pointer escaping, pagination, exact bounded refusal and maintained symlink confinement. |
| [Commit-bound source workflow](../../.github/workflows/source-evidence.yml) | `f30b27a9197683167ed2402f102fb33bb7fd45c4` | 1–60 | Adds only bounded developer-context unit checks before existing exact source archive; existing read-only permissions and pinned actions unchanged. |

### December 6 cold preset output-buffer reuse

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Store codec exact local cold output reuse](../../src/store_codec.cpp) | `e26f19350a0da493b48ee15f262f88359880e619` | 1–708 | Same bounded preset order, output limit and evaluator completeness; one local scratch/current winner, optional final right-sizing after scratch release, independently verified exact outputs and recipe binding; no new persistent codec or resource grant. |
| [Optional internal cold trial observations](../../src/store_codec.hpp) | `17c8c6a172bcaecc469c62da87c4e545c3706ac0` | 1–120 | Separate vector growth, simultaneously retained capacity and exceptional copy fields, no persisted layout or public interface revision. |
| [Cold output-buffer diagnostic dispatch](../../tests/profile_numeric_scale.cpp) | `59ca9505e420f51ddc12c98efad85df568cef088` | 1–575 | Explicit fixture route and unchanged existing named/numerical diagnostics. |
| [Codec and allocation bound controls](../../tests/test_store_codec.cpp) | `2ea5bc1249ee718d4457ab327ec4091340702721` | 1–611 | Exact completed no-gain and winner/replay, raw/invalid/refused paths, local output growth bound. |
| [Actual all-record cold digest/capacity diagnostic](../../tests/native_cold_output_buffers_fixture.hpp) | `b1557364c9a5d4f2cd002489261aaaa6cee4e2ac` | 1–76 | Exact every selected source/recipe/digest and independent CPU replay, complete protected cost and retained readers, separate vector-capacity/copy/timing metrics. |
| [Exact baseline and candidate evaluator](../../tools/dev/evaluate_cold_output_buffers.py) | `e0fa2b6844f9d762b4229b3b0f037ff357ec1b9b` | 1–108 | Prior complete price and source inventory, ordered exact record digest, actual capacity bounds, separate timing/aggregate receipts. |
| [Buffer receipt negative controls](../../tools/dev/test_evaluate_cold_output_buffers.py) | `f0dbcd3bb5a7d6f7be5965eba04a0236f33c1d98` | 1–25 | Refuse changed recipe, capacity/growth, or unsupported codec receipt. |

### December 6 developer navigator minimum-Python compatibility

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Deferred annotations for the bounded exact resolver](../../tools/dev/repo_evidence.py) | `0fd24303acf0348e83fb6fe12db056b75ad98978` | 1–183 | Preserve the declared developer Python 3.9 minimum without eager union evaluation; exact actual 3.9.25, 3.12.14 and 3.13.5 unit/commit-view results; no runtime codec change. |

### December 6 whole indexed listing page reuse

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Whole and bounded directory reads](../../src/native_indexed_volume.cpp) | `9464bfe483df17e459790147b4f10f24b9121399` | 1–3905 | One shared append helper retains original keyset pagination, directory ancestry, child identity/name/path checks and query-scoped single inode page; whole output avoids intermediate vectors. |
| [Private indexed view interface](../../src/native_indexed_volume.hpp) | `667158cf31f3137dc3d55332b7e2625c86f5fa01` | 1–399 | Caller-owned checked inode-page scratch/output and exclusive continuation; no public or persisted ABI change. |
| [Listing boundary and layout matrix](../../tests/test_native_indexed_volume.cpp) | `94b7902a2edf9b180d5cc8c65264ff1b21b2ed76` | 1–4004 | Six exact RAM profiles over adjacent directory sizes, shuffled/ordered and standalone/packed layouts, all public fields, writer inspection and retained rename; original deep listing control unchanged. |
| [Register bounded directory matrix](../../CMakeLists.txt) | `39985b43e1314fb227041b8cad635cf091a3fb01` | 1–1629 | Adds one CPU-only test to the existing indexed target with finite timeout. |

### December 6 common NTFS population witness

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Shared native population client](../../tests/windows_volume_app_tests.cpp) | `1c017885fc0cf29722459649e2d1e551322acf34` | 1–2729 | Keep the original mounted population generator and exact byte oracle; new driver-free mode creates exclusively owned NTFS sibling directories, queries compression/length/allocation and emits the same client transcript. No changes to product callbacks. |
| [Matched receipt runner](../../tools/ci/check_ntfs_population.py) | `f9a5b302d15d14cdfba6b4b3d6d9b266ac0120cd` | 1–241 | Source and executable identity, bounded supervised execution, exact operation sequence, matched digest, per-file allocation joins, explicit unavailability and optional mounted prefix. |
| [Portable comparator controls](../../tools/ci/test_check_ntfs_population.py) | `ea25396b28529a1b562c802fa496a4273691ab45` | 1–96 | Exact pair and negative controls for operation order, content, mode, lengths, inventory, mounted prefix and frozen population summary. |
| [Driver-free application qualification](../../.github/workflows/volume-app.yml) | `3d7ee870cf2da1a95e98cc45201891c540153e82` | 1–218 | Runs the common witness in the existing portable Windows application job and retains its process and per-file receipts independently of GUI outcomes. |

### December 6 historical codec-dependent compatibility

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Historical/current fixture](../../tools/dev/packed_inode_compatibility.cpp) | `d67bf6fa354b40c8900b238fc0c7e5213f1a0077` | 1–370 | Preserve raw fixture bytes; add explicit codec policy, two-extent-and-tail payload, cross-boundary acknowledged edit, retained readers and same-source raw-only read/attach refusal without writes or fences. |
| [Compatibility runner](../../tools/dev/run_packed_inode_compatibility.py) | `38a4ff2ec0d4fdc42c82d296f37dde83c6abc1b5` | 1–356 | Reuse independent extract/range check, stream fixture digests, require raw refusal for codec profiles, retain exact raw output and Python 3.9 minimum. |
| [Runner admission controls](../../tools/dev/test_run_packed_inode_compatibility.py) | `4eddf28c47cd78d88ae16264ccb82755002e4338` | 1–76 | Preserve bounded output/failure ownership and check explicit codec profile and required raw-reader route. |
| [Same-source fixture build](../../tools/dev/compatibility/CMakeLists.txt) | `1953c223ef5a5502da98a8a40ea3998e5fa98bbc` | 1–31 | Keep raw default and require both pinned codecs in the explicit codec build; independent current and historical sources. |
| [Historical native Windows workflow](../../.github/workflows/historical-cpu-compatibility.yml) | `03b387c81d3c744f2ae395db59ed5b6d20416a74` | 1–159 | Pin and build one pair of CPU codec archives for both sources, record exact source and input materials, run raw then both codec profiles with bounded children and retain separate reports. |

### December 6 callback-local directory query scope

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Native session directory API](../../include/flitzfs/native_session.hpp) | `8a301b497cfde5620ab77928a18110e3825363f2` | 1–1055 | One borrowed-page visitor owns scratch through completion, stop or unwind; original standalone page API remains. |
| [Private writer directory query](../../include/flitzfs/native_filesystem.hpp) | `20ef460628aa5ea2574ef84a6c6c71ec6cabac28` | 1–948 | Optional checked paged metadata transfer only on the session's private writer path. |
| [Writer selection and scratch](../../src/native_filesystem.cpp) | `83b373ef8f60960a38cb0b9a80228557e2454980` | 1–3262 | Capture existing scratch only when the first page has a continuation; reuse through existing checkpoint and provider match; flat path unchanged. |
| [Indexed view metadata transfer](../../src/native_indexed_volume.hpp) | `929c5ede71cbb55f19a76c2a42bff9c5e0382740` | 1–401 | Forward the existing active query metadata transfer; no new cache authority or format. |
| [Session visitor and independent pages](../../src/native_session.cpp) | `4c0336cdd7ceaf40dafdb1f7c0f0880ad99690ee` | 1–2584 | Keep per-page ownership and persisted/runtime delete checks, run the consumer outside the writer query, stop without another read and destroy scratch on exception. |
| [WinFsp directory callback](../../src/windows/winfsp_native.cpp) | `579607a7def514467bb03ff8181a1300abbd4a43` | 1–2337 | Same remaining-buffer page limit, dot entries, exclusive marker, complete entry append and EOF/overflow status; scratch scope is one callback. |
| [Indexed query matrix](../../tests/test_native_indexed_volume.cpp) | `2b2a9925a56ac39a4b5f02e388fab684bbe364fe` | 1–4112 | Match all entry fields and provider work for every directory at three page sizes, early stop, invalid next budget, consumer unwind and committed edit/intent between pages. |
| [Flat session control](../../tests/test_native_session.cpp) | `5d05c10976ef6fa669d88f49a063da4370fc1322` | 1–473 | Preserve the single flat entry, inode and EOF in the same visitor used by the callback. |
| [Bounded query test registration](../../CMakeLists.txt) | `0d236c90e79fc10490b7408141dba422f9db64a9` | 1–1631 | Register one deterministic CPU matrix with finite timeout. |

### December 6 named NTFS reference

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Named native client and NTFS arms](../../tests/windows_volume_app_tests.cpp) | `2314ba6640f03f18f445b73d7a4e75af7330df3b` | 1–2794 | Share exclusive named creation, flush and exact readback with the mounted fixture; retain its separate mutation phase; reuse the existing NTFS mode and allocation checks, bounded named inputs and ordinary indexed names. |
| [Independent named accounting runner](../../tools/ci/check_ntfs_population.py) | `1e3fcf8f071552f544c345d559ad26cc293e1e49` | 1–334 | Bind exact frozen fixture bytes and source records, independently verify every output SHA and directory, reuse per-file mode/length/accounting reconciliation and preserve seeded transcript behavior. |
| [Portable named receipt controls](../../tools/ci/test_check_ntfs_population.py) | `e7529d371c9bf71e169190a0c15994f221c30b59` | 1–153 | Exercise correct named pair, changed fixture, native summary, inventory and exact readback; exclusive initial output and explicit owned cleanup. |
| [Four named native qualification arms](../../.github/workflows/volume-app.yml) | `76f1b0c0506b10b71f95e2c55516668cfca2bcc3` | 1–233 | Reconstruct each pinned source fixture and run both native NTFS modes in the existing driver-free application lane, with exact per-file receipts. |

### December 6 Explorer package lifecycle

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Reusable Explorer capture and owned lifecycle](../../tools/ci/check_explorer_app.py) | `c51e48822d48af29e0fe96587f216d3049329fba` | 1–276 | Share exact bundle readback before and after relocation. Publish the manifest last; model partial refusal, explicit side-by-side reselection, process retirement and owned exact-copy removal. No system installation or driver action. |
| [Package lifecycle controls](../../tools/ci/test_stage_volume_app.py) | `715cae7d4bb5f660c88cdcc2a9ae51ad1b384c3b` | 1–240 | Existing-path refusal, interrupted copy without manifest, foreign-file refusal, exact previous/source copies and modeled loader selection. |

### December 6 source-bound Explorer notices

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [.github/workflows/volume-app.yml](../../.github/workflows/volume-app.yml) | `977ff26cac747786260a1d2f8a4502729ea331d5` | 1–235 | Include the shared source collector as a workflow input and retain the exact staged notice artifacts. |
| [CMakeLists.txt](../../CMakeLists.txt) | `c2eb0102f0609212924478d13d607ffeeb524eb9` | 1–1635 | Pass an explicit notice staging switch with the existing private source-bound CPU target. |
| [src/windows/volume_app.cpp](../../src/windows/volume_app.cpp) | `cd8aa81f6fa56222503eee88d4d45dfa3091e463` | 1–445 | Attach Credits only to the Explorer UI; open the exact link only on selection, with window-owned menu lifetime. |
| [src/windows/volume_app_credits.hpp](../../src/windows/volume_app_credits.hpp) | `fa52f72134fdad54b3342c9ecbc9c36c1dac60fb` | 1–29 | Create and transfer the owner menu with exact notice and source link; destroy partial native menus on failure. |
| [tests/windows_volume_app_tests.cpp](../../tests/windows_volume_app_tests.cpp) | `79b63296cb6d531145577fba819933ca0cea7658` | 1–2817 | Inspect actual menu labels, state and command in the driver-free CPU model. |
| [tools/ci/build_windows_native.ps1](../../tools/ci/build_windows_native.ps1) | `400092a733de458380f2413966f01671a5895466` | 1–103 | Enable notice capture only for the existing hosted Explorer profile. |
| [tools/ci/check_explorer_app.py](../../tools/ci/check_explorer_app.py) | `ec384529f01c1a6761cad12f562b0b5d2077bcca` | 1–316 | Reconcile notice names, bytes and source records before native selection; preserve exact relocation and owned retirement. |
| [tools/ci/check_volume_app.py](../../tools/ci/check_volume_app.py) | `9a0ade3cd036a7e248a3375d64e3fddae4dd9029` | 1–76 | Reuse source capture while retaining the exact prior CPU notice output and exclusive file creation. |
| [tools/ci/stage_volume_app.py](../../tools/ci/stage_volume_app.py) | `4a1f5bc50350c0383cfd0e3725bc7280dfceb2ae` | 1–200 | Gather notices before staging, require source binding and CPU profile, then include them in the complete manifest. |
| [tools/ci/test_stage_volume_app.py](../../tools/ci/test_stage_volume_app.py) | `0fa24245180ace0973273211d496c21ae79eea9f` | 1–291 | Verify license bytes, closed notice inventory, exact copy and retirement, and reject drift or foreign files. |
| [tools/ci/volume_app_notices.py](../../tools/ci/volume_app_notices.py) | `0d2536732f5d1a4778da93373c2c6e1cc08d88d7` | 1–77 | Share ordered bounded notice capture, pin WinFsp source and license bytes, and preserve old CPU output. |

The [WinFsp license](../../third_party/winfsp-license.txt) is preserved byte-for-byte; [publisher and qualification receipt](../evidence/cloud-winfsp-notices-2026-12-06.json). The actual native package and menu and final distribution review remain open.

### December 6 named copy-only density reference

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Dense rewrite and named copy profiler](../../tests/profile_dense_rewrite.cpp) | `7e7b25a900ac069e58302e58df77a83078c5a071` | 1–1508 | Share the exact tree ingestion; keep the previous edit schedule byte-for-byte. Explicit per-file flush, one copy-only workload, independent/grouped and ordinary/cold settlement, exact acknowledged bytes and independent CPU reopen. Attribute actual selected footprint and backing work without forcing layout or funding. |

[Copy-only density evidence](../evidence/cloud-named-copy-density-2026-12-06.json)

### December 6 funded copy-only advice timing

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Dense rewrite and advice timing profiler](../../tests/profile_dense_rewrite.cpp) | `82465245b9dc12871b02c1bae3a59860fb85a05a` | 1–1541 | Reuse the integrated funded policy without changing eager defaults. Compare offers before and after actual settlement, independently recheck the selected image, and include initial construction and end-to-end provider counters. |

[Copy-only advice receipt](../evidence/cloud-named-copy-advice-2026-12-06.json) · [Small dense control placement](../architecture/SMALL_DENSE_CONTROL_PLACEMENT_2026-12-06.md)

### December 6 dense allocation placement

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [src/dense_allocation_placement.hpp](../../src/dense_allocation_placement.hpp) | `585987363b4c4759779b2450618b7d71b7af9b26` | 1–76 | Current-format capacity, physical ordinal/byte coordinates, peer placement and tail retention as one internal arithmetic contract. The layout constants and serialized format are unchanged. |
| [src/dense_volume_backing.cpp](../../src/dense_volume_backing.cpp) | `499d82cf2c5a3cee496a2168a5696b45735f802a` | 1–1600 | Route record reads, writes, retirement and accounting through the common placement operations without changing pair order or payload bounds. |
| [tests/test_native_volume_file.cpp](../../tests/test_native_volume_file.cpp) | `106a6efc585e568393bf81657dfea34fa073a418` | 1–7928 | Independently assert existing offsets, group and tail boundaries, complete capacity/extent inverses and the maximum supported physical limit. Keep established allocation and recovery fixtures. |

[Placement review](../evidence/cloud-dense-allocation-placement-2026-12-06.json)

### December 6 distinct-source CPU package lineage

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Historical package workflow](../../.github/workflows/explorer-package-lineage.yml) | `01f844318eec204edb0844bdac56a438e9e1118b` | 1–109 | Separate exact historical/current checkouts, codec pins and independently sourced SDKs; sequential supervised native builds and evidence only. No driver changes or release. |
| [Package build orchestrator](../../tools/ci/build_explorer_lineage.ps1) | `f8a7fdd58aa648ac9b3e39b6225750d5517b7411` | 1–56 | Scope source/SDK environment to each build, verify pins, freshness and bounded native process result; restore previous environment. |
| [Shared Explorer qualification](../../tools/ci/check_explorer_app.py) | `fbf3af78c40bd68cc62bb867878ebc35a05fb330` | 1–315 | Resolve notices and SDK lock against the selected source; reuse captured recovery bytes for exact standalone relocation. |
| [Distinct-source lineage qualification](../../tools/ci/check_explorer_package_lineage.py) | `106795eab611127d826cdf273b584925c7238af8` | 1–164 | Bind both independent sources and build inputs, select exact distinct helpers, preserve historical/partial/user data, verify cross-source recovery binary and fixture identities. |
| [Portable stage tests](../../tools/ci/test_stage_volume_app.py) | `052d2a71c9365a5f77fb31185e72cb5471e04193` | 1–383 | Two real fixture checkouts, source-specific notices, distinct PE models, SDK parity, modeled five selections and bidirectional recovery call binding. Actual native qualification pending. |

[Package-lineage qualification](../evidence/cloud-explorer-package-lineage-2026-12-06.json)

### December 6 historical SDK transport correction

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [Package build orchestrator](../../tools/ci/build_explorer_lineage.ps1) | `71b89e04b6cd466149418a825c7b2e91460e8b93` | 1–60 | The first hosted attempt staged the SDK but found a null pipeline entry before its JSON receipt. Require one structured string record and preserve the same provenance and environment scope. |

[Hosted setup receipt](../evidence/hosted-explorer-lineage-sdk-transport-2026-12-06.json)

### December 6 independent logical file and inner root geometry

| Source | Git blob | Reviewed lines | Findings and disposition |
|---|---|---|---|
| [src/native_volume_file_geometry.hpp](../../src/native_volume_file_geometry.hpp) | `2049a3e8caea906a9621bddc5e95d6ba6e895bbf` | 1–61 | Exact current logical reservation, advice offset, root minimum, capacity limits, paired image starts and catalog rounding. Selector extent is not the inner root region or the fixed advice-placement reservation. |
| [src/paged_root_geometry.hpp](../../src/paged_root_geometry.hpp) | `36800e30016164e6b5917140adc7ba669ec2a502` | 1–32 | Derive independently bound root slot extent and peer coordinates from the persisted image layout. Fixed and compact root behavior is unchanged. |
| [src/folded_checkpoint.hpp](../../src/folded_checkpoint.hpp) | `f700261577a285692de2ae0a90e94cb4e0721ab6` | 1–27 | Retain fixed legacy paged-root region in folded workspace geometry. |
| [src/native_volume_file.cpp](../../src/native_volume_file.cpp) | `d1752dcd147ea55ee6912d156918fc982ec79c3c` | 1–1294 | Creation, reopen, admission, capacity and reclamation quote use the same current geometry. Replace misleading selector-size proxies in inner capacity and workspace checks; preserve conservative selector charging. |
| [src/paged_store.cpp](../../src/paged_store.cpp) | `4687b63bfd7db853c7aab9822bf5227d93c77f61` | 1–4454 | Root decode, publication and data start share the exact root geometry. Legacy folded workspace arithmetic stays fixed. |
| [src/volume_head.cpp](../../src/volume_head.cpp) | `7075f7987b4b889ff924b560ba1215801974578a` | 1–537 | Validate sealed base minimum against fixed folded-root geometry rather than selecting record extent; same numeric rule. |
| [tests/test_native_volume_file.cpp](../../tests/test_native_volume_file.cpp) | `a56c14d1635b7313db5f204c630fdadab09f7b53` | 1–7954 | Independent fixed offsets, exact admission, catalog threshold, selected epoch parity and positive/negative capacity boundaries. Retain existing lifecycle fixtures. |
| [tests/test_paged_store.cpp](../../tests/test_paged_store.cpp) | `f9c5d09acfca8da869b4883f932364f2ee97abe1` | 1–996 | All five isolation units check exact compact and fixed root-peer coordinates and existing native root-layout tests. |

[Geometry qualification](../evidence/cloud-native-volume-geometry-2026-12-06.json).
The [historical package hosted receipt](../evidence/hosted-explorer-package-lineage-2026-12-06.json)
also verifies both source-bound native builds and 85 loader/recovery operations.

### Verification after review

Recheck changed blobs against the corresponding hosted workflow and retain
the exact candidate's results. The owner hardware matrix still needs an
interactive Windows 11 session, installed AMD execution, physical-backed
interruption and matched real-host measurements. Close gates only with the
evidence in the [release execution plan](../RELEASE_EXECUTION_PLAN.md#current-gate-ledger).

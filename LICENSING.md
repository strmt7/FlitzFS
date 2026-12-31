# Licensing

Efstratios Mitridis makes only the copyrightable original material that he owns
in the files expressly listed below available under the [Flitz Noncommercial
Source License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt).

The grant does not cover third-party or derived material, the built application
and its dependencies, SDKs, drivers, data, evidence or other material outside
the listed paths. No terms are changed for material outside this scope. The
[GNU Affero General Public License text](LICENSES/AGPL-3.0.txt) is retained verbatim wherever
that license applies. Third-party components and notices retain their terms;
see the [dependency guide](docs/DEPENDENCY_AUDIT.md).

Official source archives may include the listed files under this notice.
Inclusion does not change rights independently granted under applicable terms
or relicense other files in the archive.

For commercial permission under the Flitz Noncommercial Source License,
contact mitridisefstratios@gmail.com. Section 3 applies.

A separate commercial grant for the listed material does not by itself clear
redistribution of a compiled package or its bundled dependencies.

## Covered development source

- [`tools/dev/evaluate_catalog_turn_io.py`](tools/dev/evaluate_catalog_turn_io.py)
- [`tools/dev/evaluate_cold_output_buffers.py`](tools/dev/evaluate_cold_output_buffers.py)
- [`tools/dev/evaluate_numeric_collective.py`](tools/dev/evaluate_numeric_collective.py)
- [`tools/dev/evaluate_scale_layout.py`](tools/dev/evaluate_scale_layout.py)
- [`tools/dev/evaluate_transform_shadow.py`](tools/dev/evaluate_transform_shadow.py)

## Covered standalone research source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following files is included. This does not grant rights over published protocol
constants, standard test-vector data, citations, or any third-party material.

- [`src/block_iscsi_frame_v1.hpp`](src/block_iscsi_frame_v1.hpp)
- [`tests/test_block_iscsi_frame_v1.cpp`](tests/test_block_iscsi_frame_v1.cpp)

## Covered additive migration research source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files is included. This does not relicense pre-existing or derived
material, linked components, historical grants, test data or evidence, or the
combined executable. All applicable third-party and AGPL obligations remain.

- [`src/legacy_migration_packet.hpp`](src/legacy_migration_packet.hpp)
- [`src/legacy_migration_transport.hpp`](src/legacy_migration_transport.hpp)
- [`tests/test_legacy_migration_packet.cpp`](tests/test_legacy_migration_packet.cpp)
- [`tests/test_legacy_migration_transport.cpp`](tests/test_legacy_migration_transport.cpp)
- [`tests/test_legacy_migration_formats.cpp`](tests/test_legacy_migration_formats.cpp)
- [`tests/test_legacy_migration_compressed.cpp`](tests/test_legacy_migration_compressed.cpp)
- [`tests/legacy_migration_compressed.md`](tests/legacy_migration_compressed.md)
- [`tests/native_legacy_migration_fixture.hpp`](tests/native_legacy_migration_fixture.hpp)
- [`tests/native_legacy_migration_indexed_fixture.hpp`](tests/native_legacy_migration_indexed_fixture.hpp)

The shared fixture header contains material moved from the previously listed
migration formats test. The applicable historical grants and scope are unchanged.
The indexed fixture header also contains material moved and refactored from
that migration formats test. The relocation and fixture-only refactoring do
not change the applicable historical grants or scope of any moved or derived
expression. Only newly authored copyrightable original expression owned by
Efstratios Mitridis is additionally covered; format facts, model inputs, data,
evidence, prior grants, linked and combined works, and third-party material
remain excluded. All applicable third-party and AGPL obligations remain.

## Covered additive block protocol research source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files is included. This does not relicense pre-existing or derived
material, linked components, historical grants, published protocol constants,
standard test-vector data, citations, third-party material, test data or evidence,
or the combined executable. All applicable third-party and AGPL obligations remain.

- [`src/block_iscsi_controlled_authority_v1.hpp`](src/block_iscsi_controlled_authority_v1.hpp)
- [`src/block_iscsi_controlled_login_v1.hpp`](src/block_iscsi_controlled_login_v1.hpp)
- [`src/block_iscsi_terminal_v1.hpp`](src/block_iscsi_terminal_v1.hpp)
- [`src/block_iscsi_write_bridge_v1.hpp`](src/block_iscsi_write_bridge_v1.hpp)
- [`src/block_scsi_v1.hpp`](src/block_scsi_v1.hpp)
- [`tests/test_block_iscsi_cache_query_terminal_v1.cpp`](tests/test_block_iscsi_cache_query_terminal_v1.cpp)
- [`tests/test_block_iscsi_cache_select_terminal_v1.cpp`](tests/test_block_iscsi_cache_select_terminal_v1.cpp)
- [`tests/test_block_iscsi_controlled_authority_v1.cpp`](tests/test_block_iscsi_controlled_authority_v1.cpp)
- [`tests/test_block_iscsi_controlled_login_v1.cpp`](tests/test_block_iscsi_controlled_login_v1.cpp)
- [`tests/test_block_iscsi_discovery_terminal_v1.cpp`](tests/test_block_iscsi_discovery_terminal_v1.cpp)
- [`tests/test_block_iscsi_fixed_read_terminal_v1.cpp`](tests/test_block_iscsi_fixed_read_terminal_v1.cpp)
- [`tests/test_block_iscsi_local_reopen_v1.cpp`](tests/test_block_iscsi_local_reopen_v1.cpp)
- [`tests/test_block_iscsi_synchronize_terminal_v1.cpp`](tests/test_block_iscsi_synchronize_terminal_v1.cpp)
- [`tests/test_block_iscsi_terminal_v1.cpp`](tests/test_block_iscsi_terminal_v1.cpp)
- [`tests/test_block_iscsi_write_bridge_v1.cpp`](tests/test_block_iscsi_write_bridge_v1.cpp)
- [`tests/test_block_scsi_v1.cpp`](tests/test_block_scsi_v1.cpp)
- [`tests/test_block_capacity_budget_v1.cpp`](tests/test_block_capacity_budget_v1.cpp)

## Covered additive opaque carrier research source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files is included. This does not relicense pre-existing or derived
material, storage format facts, model inputs, test vectors, data or evidence,
historical grants, linked or combined works, or any third-party material.
All applicable third-party and AGPL obligations remain.

- [`tests/test_opaque_carrier_byte_store_v1.cpp`](tests/test_opaque_carrier_byte_store_v1.cpp)
- [`tests/opaque_carrier_byte_store_v1.md`](tests/opaque_carrier_byte_store_v1.md)

## Covered additive analyzer calibration source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files is included. This does not relicense pre-existing or
derived material, publisher source, tools, binaries, notices, protocol or format
facts, historical grants, test data or evidence. All applicable third-party
and AGPL obligations remain.

- [`.github/workflows/clang-known-calibration.yml`](.github/workflows/clang-known-calibration.yml)
- [`tools/ci/clang_known_calibration.py`](tools/ci/clang_known_calibration.py)
- [`tools/ci/clang_sarif_observation.py`](tools/ci/clang_sarif_observation.py)
- [`tools/ci/test_clang_known_calibration.py`](tools/ci/test_clang_known_calibration.py)

## Covered additive analyzer configuration source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files is included. This does not relicense pre-existing or
derived material, publisher source, tools, binaries, notices, protocol or format
facts, historical grants, source identities, data or evidence. All applicable third-party
and AGPL obligations remain.

- [`.github/workflows/clang-fs-l0-configuration.yml`](.github/workflows/clang-fs-l0-configuration.yml)
- [`tools/ci/clang_cmake_roster.py`](tools/ci/clang_cmake_roster.py)
- [`tools/ci/clang_compile_admission.py`](tools/ci/clang_compile_admission.py)
- [`tools/ci/clang_configuration_capture.py`](tools/ci/clang_configuration_capture.py)
- [`tools/ci/clang_fs_l0_configure.py`](tools/ci/clang_fs_l0_configure.py)
- [`tools/ci/clang_fs_l0_policy.json`](tools/ci/clang_fs_l0_policy.json)
- [`tools/ci/clang_fs_l0_profile.py`](tools/ci/clang_fs_l0_profile.py)
- [`tools/ci/test_clang_fs_l0_profile.py`](tools/ci/test_clang_fs_l0_profile.py)

## Covered additive frozen corpus transport test source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new test file is included. This does not relicense pre-existing or
derived material, publisher source, manifests, source identities, notices, protocol
or format facts, test data or evidence, historical grants, linked or combined
works, or any third-party material. All applicable third-party and AGPL obligations
remain.

- [`tools/dev/test_build_frozen_corpus_transport.py`](tools/dev/test_build_frozen_corpus_transport.py)

The original first-party selected portable analyzer, dependency/report
geometry and exact-source push admission work identified below is authored
for FlitzFS. The additional original expression in
`tools/ci/clang_fs_l0_analyzer.py`,
`tools/ci/test_clang_fs_l0_analyzer.py`,
`tools/ci/clang_l0_dependency_report.py`,
`tools/ci/test_clang_l0_dependency_report.py`,
`tools/ci/clang_public_push_gate.py`,
`tools/ci/test_clang_public_push_gate.py`, and the newly authored
selected-analyzer/public-push-specific portions of the existing Clang
calibration, configuration, policy, synthetic tests and two workflow
files are available under the project's existing licensing terms.
This notice applies only to original owner-controlled expression. It
does not change or establish title to pre-existing work, historical
grants, third-party/publisher source or binaries, dependencies,
notices, attestations, source evidence, reports or test data; their
separate terms continue to apply. No combined distribution right or
commercial eligibility is inferred from this private/hosted tool use.

The additional original first-party bounded diagnostic-observation and
synthetic test portions of the selected Clang pilot and its exact-source
push admission are covered by the same original-only terms stated above.
They do not grant rights to publisher diagnostics, source excerpts,
reports, third-party material, or earlier independent grants. Raw
diagnostic data is not licensed or published by this addition.

The further original first-party TextMinimal and SARIF consistency join,
its inert controls, exact source custody and presentation-only workflow
changes are covered only by the same original-owner terms above. This
addition does not change rights to LLVM, its source, binaries, diagnostics,
reports, third-party material, prior work or historical grants. No report
content, combined distribution right or repository coverage is conferred.

The subsequent exact include-context diagnostic join, nested authored known-case controls, and corresponding current source-policy and workflow verification changes are covered only to the extent of original expression owned by Efstratios Mitridis in the same explicitly listed Clang development roles. LLVM publisher code, third-party notices, historical and prior independent grants, diagnostic text, analyzer outputs and source-data evidence are excluded. This does not grant combined distribution rights.

## Covered additive hosted metadata qualification source

Only copyrightable original expression owned by Efstratios Mitridis in the
following new files is included. This does not grant rights over GitHub runner
images or infrastructure, Windows, PowerShell, .NET, Microsoft SDK or tool
binaries, public API or version facts, prior grants, test data or evidence,
linked components, third-party material, or combined works. All applicable
third-party obligations and prior AGPL grants remain unchanged.

- [`.github/workflows/p0-hosted-metadata-only.yml`](.github/workflows/p0-hosted-metadata-only.yml)
- [`tools/ci/p0_hosted_metadata_only.ps1`](tools/ci/p0_hosted_metadata_only.ps1)

## Original shared native current-main source receipt

The newly authored, copyrightable original expression owned by Efstratios
Mitridis in the following exact shared development files is covered by the
project's existing original-owner licensing terms:

- `.github/workflows/flitz-security-coverage-receipt.yml`
- `tools/ci/flitz_native_coverage_hosted.py`
- `tools/ci/flitz_security_coverage.py`
- `tools/ci/test_flitz_security_coverage.py`
- `tools/ci/test_flitz_native_coverage_hosted.py`

This addition does not relicense pre-existing or derived material, Git or
GitHub publisher source, tools, binaries, Actions or runner services, standard
or protocol facts, source identities, notices, test data, evidence, historical
or independent grants, linked or combined works, or any third-party material.
Existing independently applicable AGPL and other third-party terms remain.
No title, combined distribution, commercial tool eligibility, scanner coverage
or right to distribute third-party artifacts is implied by this source receipt.

## Covered additive CPU codec admission source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files is included. This does not grant rights over published
version numbers, API or format facts, upstream source or notices, historical
scripts or derived expression, prior grants, test data or evidence, linked
components, or combined works. All applicable third-party and AGPL obligations
remain unchanged.

- [`src/lz4_version.hpp`](src/lz4_version.hpp)
- [`tools/ci/historical_codec_build.py`](tools/ci/historical_codec_build.py)
- [`tools/ci/test_historical_codec_build.py`](tools/ci/test_historical_codec_build.py)

## Covered additive legacy codec cross-transfer qualification source

Only copyrightable original expression owned by Efstratios Mitridis in the
following new files is included. This does not grant new rights over historical
or derived source, formats, protocol or codec facts, prior grants, test data
or evidence, publisher components, linked components, third-party material,
or combined works. All applicable third-party obligations and prior AGPL
grants remain unchanged.

- [`tools/ci/run_legacy_codec_cross_transfer.py`](tools/ci/run_legacy_codec_cross_transfer.py)
- [`tools/ci/legacy_codec_cross_observer.py`](tools/ci/legacy_codec_cross_observer.py)
- [`tools/ci/test_legacy_codec_cross_observer.py`](tools/ci/test_legacy_codec_cross_observer.py)
- [`tools/dev/legacy_codec_cross/CMakeLists.txt`](tools/dev/legacy_codec_cross/CMakeLists.txt)
- [`tools/dev/legacy_codec_cross/README.md`](tools/dev/legacy_codec_cross/README.md)

## Covered standalone fixed-file carrier source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files is included under the notice above. This does not relicense
existing or derived native filesystem and object-store code, published format
facts or trailer data, historical grants, linked or third-party components, or
the combined application. All applicable third-party and AGPL obligations remain.

- [`src/fixed_file_carrier.hpp`](src/fixed_file_carrier.hpp)
- [`src/fixed_file_carrier_seed.cpp`](src/fixed_file_carrier_seed.cpp)
- [`tests/test_fixed_file_carrier.cpp`](tests/test_fixed_file_carrier.cpp)

Only the new original detached-carrier constructor clauses in
`include/flitzfs/native_maintenance.hpp` and `src/native_maintenance.cpp`, and the
new opt-in CMake registration, have the same limited original-expression
scope. No existing maintenance code, combined work, supplier, or prior grant
is relicensed.

## Covered standalone hosted fixed-VHD baseline source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files is included under the notice above. This does not relicense
Windows APIs or format facts, GitHub-hosted infrastructure/actions, supplied
software, generated VHD/data/evidence, historical grants, linked or third-party
components, or the combined application. All applicable third-party and AGPL
obligations remain.

- [`tools/ci/p0_fixed_vhd_baseline.ps1`](tools/ci/p0_fixed_vhd_baseline.ps1)
- [`.github/workflows/p0-fixed-vhd-baseline.yml`](.github/workflows/p0-fixed-vhd-baseline.yml)

## Covered standalone hosted Dokan fixed-carrier qualification source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files is included under the notice above. The original newly
added opt-in hosted carrier clauses in the existing CMake and Windows native
build scripts have the same scope; all other existing terms remain unchanged.
This does not relicense Dokany LGPL/MIT SDK headers, ABI, unmodified installer,
driver or library, Windows APIs or format facts, GitHub-hosted infrastructure,
supplied software, synthetic data/evidence, historical grants, linked or
third-party components, or the combined application. All applicable third-party
and AGPL obligations remain. The isolated development qualification does not
grant redistribution, Windows retail signing, or commercial clearance.

- [`src/windows/fixed_carrier_dokan.hpp`](src/windows/fixed_carrier_dokan.hpp)
- [`src/windows/fixed_carrier_vhd.hpp`](src/windows/fixed_carrier_vhd.hpp)
- [`tests/hosted_fixed_vhd_dokan.cpp`](tests/hosted_fixed_vhd_dokan.cpp)
- [`tools/ci/p0_dokan_fixed_vhd.ps1`](tools/ci/p0_dokan_fixed_vhd.ps1)
- [`.github/workflows/p0-dokan-fixed-vhd.yml`](.github/workflows/p0-dokan-fixed-vhd.yml)
- [`tests/hosted_fixed_vhd_matrix.hpp`](tests/hosted_fixed_vhd_matrix.hpp)
- [`tools/ci/p0_dokan_fixed_vhd_arm64.ps1`](tools/ci/p0_dokan_fixed_vhd_arm64.ps1)
- [`tools/ci/build_windows_arm64_dokan.ps1`](tools/ci/build_windows_arm64_dokan.ps1)
- [`tools/ci/prepare_hosted_arm64_cmake.py`](tools/ci/prepare_hosted_arm64_cmake.py)
- [`.github/workflows/p0-dokan-fixed-vhd-arm64.yml`](.github/workflows/p0-dokan-fixed-vhd-arm64.yml)

## Covered standalone selected first-party Clang SARIF projection source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files and the newly added selected SARIF workflow clauses is
included under the notice above. This does not relicense SARIF or Git formats,
LLVM/Clang, the MIT GitHub third-party upload action, GitHub-hosted
infrastructure, publisher components, historical or derived source, prior grants,
test data or observed findings, linked components, or combined works. All
applicable third-party obligations and prior AGPL grants remain unchanged.
The selected pilot qualification does not represent whole repository coverage,
CodeQL equivalence, a clean repository, or third-party distribution rights.

- [`tools/ci/flitz_selected_sarif.py`](tools/ci/flitz_selected_sarif.py)
- [`tools/ci/test_flitz_selected_sarif.py`](tools/ci/test_flitz_selected_sarif.py)
- [`.github/workflows/clang-fs-l0-configuration.yml`](.github/workflows/clang-fs-l0-configuration.yml) (new selected SARIF clauses only)

## Covered standalone current native Clang material qualification source

Only the copyrightable original expression owned by Efstratios Mitridis in the
following new files and the newly added current-material clauses in the existing
Clang qualification and selected SARIF source is included under the notice
above. All other existing terms and applicable prior grants remain unchanged.
This does not relicense Git or SARIF format facts, tracked source or its
third-party components, LLVM/Clang, publisher tools, GitHub-hosted infrastructure,
observed identities or findings, linked components, or combined works. The
qualification makes no claim of repository-wide coverage, CodeQL equivalence,
clean results, title to third-party source, or distribution rights.

- [`tools/ci/clang_fs_l0_material.py`](tools/ci/clang_fs_l0_material.py)
- [`tools/ci/clang_fs_l0_material_current.py`](tools/ci/clang_fs_l0_material_current.py)
- [`tools/ci/clang_fs_l0_material_enrollment.json`](tools/ci/clang_fs_l0_material_enrollment.json)
- [`tools/ci/test_clang_fs_l0_material.py`](tools/ci/test_clang_fs_l0_material.py)

### Selected Clang owner-push route enrollment

The copyright notice above also covers only the original Flitz-authored
expression in the explicitly enrolled owner-push route classifier,
its route-policy data and authored controls:

- `tools/ci/clang_public_push_route.py`
- `tools/ci/clang_public_push_route_policy.json`
- `tools/ci/test_clang_public_push_route.py`

This scope also covers only the new original-expression route binding in
`tools/ci/clang_public_push_gate.py`, its maintained authored controls,
and `.github/workflows/clang-fs-l0-configuration.yml`. The existing
selected-material, compiler, diagnostic and optional SARIF gates remain
separate. No additional grant, title claim or restriction applies to Git,
Python, LLVM, SARIF specifications, actions, runner software, original
third-party components, or any separate or historic rights and grants.
The reviewed no-op route is not permission or evidence for a whole-repository
clean claim.

## Planned Store binary licensing distinction

No current release or license change is announced by this notice. A future
official Microsoft Store binary, if released, must be separately identified
by its exact package and accompanied by its applicable end-user license.
Any such separate grant would apply only to the material and uses expressly
identified in that binary license, and would not by itself grant rights to
redistribute the source or binaries, offer the software as a service, or use
material for other commercial purposes. The source license's separate written
commercial-authorization terms continue to apply to the original material
expressly covered by that source license.

The planned binary licensing route does not change any current applicable
application license, prior valid grants, third-party terms or required notices.
It remains subject to verification of rights in the exact shipping source,
dependencies, linked runtime material, packaging and distribution requirements.
No Store package is presently designated by this notice, and no price,
commercial-use authorization or downstream distribution entitlement is granted
or proposed here.

## Covered original fixed-carrier application observer clauses

Only the new copyrightable original expression owned by Efstratios Mitridis
in the fixed-carrier request and resident-observer clauses of
`src/windows/volume_attachment.hpp`, `src/windows/volume_controller.hpp`,
`src/windows/volume_controller.cpp`, and the corresponding authored controls
in `tests/windows_volume_app_tests.cpp` has the limited notice scope above.
This does not relicense existing application or native provider code, historical
grants, Windows APIs, third-party components, transport or linked and combined
works. All other applicable terms and prior AGPL grants remain unchanged.
The observer route controls are not qualification of a resident process,
native filesystem mount, installer, retail or Store distribution rights.

## Covered detached carrier Windows CPU model qualification

Only the newly authored original expression owned by Efstratios Mitridis in
`tools/ci/qualify_hosted_detached_group.py` and
`.github/workflows/p0-fixed-carrier-detached-group.yml` is within the existing
limited original-expression notice. Reused first-party provisioning and PE
observer expressions retain all previous terms and historical grants.
Windows, stock SDK/compiler and CMake, BLAKE3, Zstandard, LZ4, runner/actions,
format facts, supplier software, linked or combined works and prior licenses
remain separate. This explicitly owner-manual Windows x64/ARM64 CPU model
does not qualify a mounted filesystem, provider, physical allocation,
GPU/device route, retail signing, Store package or commercial distribution.

## Original Store entitlement state control

Under the [Flitz Noncommercial Source License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt),
Efstratios Mitridis makes available only the newly authored copyrightable
original expression he owns in these exact files:

- `include/flitz/commerce/store_entitlement_gate.hpp`
- `tests/store_entitlement_gate_tests.cpp`
- `tests/commerce/CMakeLists.txt`
- `tests/commerce/README.md`

The scope is limited to this original standalone state control, its synthetic
fixture and local test registration/documentation. It does not designate a
Store package, active premium feature, product SKU or purchase provider. It
does not grant rights to the compiler, standard library, Windows or Microsoft
Store services, or change any other current or historical application/source
grants, third-party terms or required notices. The corresponding source
control result alone is not product release qualification.

## Original isolated resident-worker transport substrate

Under the [Flitz Noncommercial Source License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt),
Efstratios Mitridis makes available only the newly authored copyrightable
original expression he owns in these exact files:

- `src/windows/fixed_carrier_worker_transport.hpp`
- The new isolated worker transport controls in `tests/windows_volume_app_tests.cpp`

The scope is limited to the authored fixed anonymous mapping and event
transport, constrained process-observation fixture, and its directed controls.
It does not designate a shipping worker, backing-file owner, native mount,
driver, product activation or Store package. It does not grant rights to the
compiler, standard library, Windows APIs, BLAKE3 supplier or any other
third-party component, or change any other current or historical application
or source grant or required notice.

## First publication of the Store privacy-readiness engineering document

Under the [Flitz Noncommercial Source License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt),
Efstratios Mitridis makes available only the newly authored, copyrightable
original expression he owns in this exact documentation file:

- [`docs/STORE_PRIVACY_READINESS.md`](docs/STORE_PRIVACY_READINESS.md)

This designation is confined to that original expression. It grants no rights
over cited laws, policies, documentation, trademarks, platform services or
other third-party material, and does not change any existing application,
source, dependency or historical license or independently granted right.
The engineering document is not a consumer privacy policy, a statement of
legal compliance, or an authorization to distribute, sign, publish or release
an application or activate commerce.

## Original detached free seed export research

Only copyrightable original expression owned by the licensor in the
detached raw seed export additions to `src/fixed_file_carrier.hpp`,
`src/fixed_file_carrier_seed.cpp`, `include/flitzfs/object_store.hpp`,
`tests/test_fixed_file_carrier.cpp`, the opt-in CMake registration and the
corresponding owner-manual detached CPU qualification source and workflow
pin changes is covered by the existing Flitz Noncommercial Source License.
The research contract keeps data recovery and verified export independent
of a premium entitlement; it is not a production feature activation or a
commercial distribution grant. Existing independent rights, source and
supplier notices, prior grants and release decisions remain unchanged.
No native file retirement, physical identity or power-loss claim is made by
the portable model, and no stock tools, codec sources or generated outputs
are relicensed.

## Original detached seed export automatic qualification

Only copyrightable original expression owned by the licensor in the
fixed owner-push detached seed export qualification handling in
`tools/ci/qualify_hosted_detached_group.py`,
`.github/workflows/p0-fixed-carrier-seed-export-push.yml` and the
corresponding original manual workflow source pin is covered by the
existing Flitz Noncommercial Source License. Prior source and historical
grants, supplier notices and independent rights remain unchanged. The
automatic authored synthetic CPU model does not activate a product,
provider, native mount, owner host, distribution or retail entitlement;
no supplier, operating system or generated output is relicensed.

## Original optional authenticated-envelope structural preflight

- `include/flitz/research/aead_envelope_preflight.hpp`
- `tests/aead_envelope_preflight_tests.cpp`
- `tests/aead/CMakeLists.txt`
- `tests/aead/README.md`

Only copyrightable original expression owned by the licensor is included.
The scope is limited to this neutral bounded structural parser, synthetic
fixture and local test-only registration/documentation. It does not
designate an authentication or encryption implementation, shipping
format, product feature, user-data operation, provider, key or nonce
policy, package, release, commercial authorization or distribution
entitlement. Prior grants, third-party terms and required notices remain
intact. No compiler, standard library, Windows API, cryptographic provider
or other supplier rights are granted.

## Original raw Store manifest eligibility evidence

Under the [Flitz Noncommercial Source License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt),
Efstratios Mitridis makes available only the newly authored copyrightable original
expression he owns in `tools/store_manifest_eligibility.py`,
`tools/test_store_manifest_eligibility.py`, `docs/STORE_MANIFEST_ELIGIBILITY.md`,
and the corresponding original offline test routing changes.

This scope excludes Microsoft, Python, Windows, MSIX, Store terms, referenced
schemas, supplier code, generated binaries and any real package or manifest.
Existing independent grants, notices, title, commercial authorization and
release decisions are unchanged. The source control does not grant Store
eligibility, runtime rights, package readiness or certification.

- The original internal fixed-carrier local bridge in `src/windows/fixed_carrier_bridge.hpp` and corresponding hosted fixture integration compose the previously authored fixed-carrier store, Dokany v2 callback adapter and stock Windows VHD/NTFS operations. Its source adds explicit one-attempt lifetime ownership, exact native detach/close and provider drain, healthy/fault retirement gates, read-only privilege and lower-file observations, and a single otherwise-unused local-drive letter witness on a disposable standard hosted synthetic volume. It does not redistribute the stock provider, grant rights over the Dokany LGPL or other dependencies, change any driver/security policy, qualify future v3 binaries, claim physical power-loss safety, or establish Store, signing, SAC-on or commercial eligibility. No owner disk, default GUI/CLI mount, network path, automatic backing selection, deletion or unknown-retirement release is admitted. Historical attribution and grants remain unchanged.

### Standalone H10 synthetic exclusive backing transfer qualification

The original first-party Stage A fixture in
`tests/h10_transfer_stage_a.hpp`,
`tests/h10_transfer_stage_a_fixture.cpp`, its standalone
`tests/h10/CMakeLists.txt`, and the corresponding bounded
`tools/ci/qualify_hosted_transfer_stage_a.py` / hosted workflow are
engineering-only. They exercise a newly created synthetic ordinary local
file, a same-granted-access exclusive inherited file object, explicit known
close and independent cold read; they do not activate any app, provider,
driver, virtual disk, mounted filesystem or product feature. They reuse the
existing first-party worker transport and record-integrity wrapper, the
already attributed and pinned BLAKE3 portable sources, and stock Windows
CNG/MSVC facilities. Existing BLAKE3 and all historical first-party/
third-party notices and grants remain unchanged. No retail, package,
signing, fee-free entitlement or new commercial-rights claim follows.

## Covered original private fixed carrier Output transfer source

Only newly authored copyrightable original expression owned by Efstratios
Mitridis in the following distinct Stage B1 source and synthetic qualification
files is included under the existing Flitz Noncommercial Source License 1.0:

- `src/windows/fixed_carrier_output_transfer.hpp`
- `tests/h10_transfer_output_stage_b1.hpp`
- `tests/h10_transfer_output_stage_b1_fixture.cpp`
- `tests/h10b/CMakeLists.txt`
- `tools/ci/qualify_hosted_output_transfer_stage_b1.py`
- `.github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml`

This designation does not change rights in the pre-existing or adapted Stage A
helpers, core store and positioned-I/O implementations, standard interfaces,
BLAKE3, stock operating-system and compiler components, test data, evidence
or the combined application. Modified existing source files retain their
prior applicable terms pending separate title and combined-work review.
All historical grants and required notices remain intact. This is bounded
internal engineering source, not a retail, driver, signing, distribution,
Store eligibility or commercial release qualification.

## Original shared OSV input-visibility development source

Only the copyrightable original expression owned by Efstratios Mitridis in `tools/ci/release_osv_inputs.py` is designated under the existing Flitz Noncommercial Source License 1.0. The exact same authored body appears in FlitzRAM as `tools/release_osv_inputs.py`, introduced at `f72a5c8df19006db02848b0d050ce15fb4afbf88555a4f15107c1df396c0b224`, and later in FlitzFS at `1a0314b84bca11af1d2cbf7756731f04c90a373b`. The shared lineage and distinct repository histories remain preserved; this notice does not claim independent creation of the second copy or title based solely on account authorship. It excludes third-party or derived portions, system APIs, tools, data and dependencies. Prior grants, applicable upstream terms, and independently granted rights remain unchanged. No product binary, external tool, OSV coverage, redistribution right or commercial release is qualified by this notice.

## Covered original private resident local bridge qualification

Only newly authored copyrightable original expression owned by Efstratios
Mitridis in the following distinct Stage B2 source and synthetic qualification
files is included under the existing Flitz Noncommercial Source License 1.0:

- New Stage B2 declarations in `src/windows/fixed_carrier_output_transfer.hpp`
- `tests/h10_transfer_stage_b2_trace.hpp`
- `tests/h10_transfer_stage_b2_trace_controls.hpp`
- `tests/h10_transfer_stage_b2_transport.hpp`
- `tests/h10_transfer_stage_b2_backing.hpp`
- `tests/h10_transfer_stage_b2_fixture.cpp`
- `tests/h10b2/CMakeLists.txt`
- `tools/ci/p0_h10_local_bridge_stage_b2_x64.ps1`
- `tools/ci/p0_h10_local_bridge_stage_b2_arm64.ps1`
- `tools/ci/build_windows_h10_local_bridge_stage_b2.ps1`
- `tools/ci/prepare_hosted_h10_b2_arm64_cmake.py`
- `.github/workflows/p0-h10-local-bridge-stage-b2-x64.yml`
- `.github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml`

This designation does not change rights in earlier or adapted code and
interfaces, the existing mixed store implementation, stock Dokany components
and their separate license and signing conditions, Windows and compiler
facilities, BLAKE3, Zstandard or LZ4, test data, evidence or the combined
application. Existing modified source and independently derived expressions
retain their applicable terms pending separate title and combined-work
review. All historical grants and required notices remain intact. This is
bounded hosted synthetic engineering, not authorisation to ship a third-party
driver, alter app defaults, remove legacy recovery, or claim retail, Store
eligibility, fee-free signing, title or commercial release.

## H10 Stage C1 controlled controller and held supervisor qualification

Only copyrightable newly authored original expression owned by Efstratios Mitridis in the C1 local controller relay, held supervisor transport and authored control headers, standalone test CMake configuration, new hosted C1 compiler and stock qualification actors, ARM64 CMake preparation and paired C1 workflow definitions, and the narrowly added C1-specific original fixture hooks, is designated under [Flitz Noncommercial License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt). Existing or derived material, standard interfaces, third-party tools and libraries, upstream Dokany and Microsoft components, earlier source and historical grants remain under their independently applicable terms. This designation does not extend to an entire mixed file or combined application, establish title or revoke any earlier permission.

The C1 qualification is an explicit synthetic same-privilege hosted engineering route only. It does not activate a production GUI, authorize owner data or a distribution, qualify retail signing, Smart App Control enabled, Store driver exceptions, or grant commercial rights in third-party material. Free recovery/export and historical lawful rights remain unaffected.

## H10 Stage C2 maintained application image engineering qualification

Only copyrightable newly authored original expression owned by Efstratios Mitridis in the explicit C2 engineering application-entry and closed role-dispatch additions, the standalone `tests/h10c2/CMakeLists.txt`, C2 hosted compiler and stock qualification actors, ARM64 CMake preparation, and paired C2 workflow definitions is designated under [Flitz Noncommercial License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt). Existing or derived material, earlier code in any mixed file, standard interfaces, third-party tools and libraries, upstream Dokany and Microsoft components, and all historical grants retain their independently applicable terms. This designation does not extend to an entire mixed file or combined application, establish title or revoke earlier permissions.

The C2 route is an expressly opted-in, bounded synthetic engineering build of the maintained application executable and its held controller/supervisor/worker chain. It does not activate a production GUI or default mount, authorize user data or distribution, qualify retail signing, Smart App Control enabled, Store driver exceptions, or grant commercial rights in third-party material. Free data recovery/export and historical lawful rights remain unaffected.

## H10 Stage C3 existing healthy carrier and selected local-root qualification

Only copyrightable newly authored original expression owned by Efstratios Mitridis in the C3-specific existing healthy carrier admission and selected local-root additions, synthetic fixture hooks and standalone `tests/h10c3/CMakeLists.txt`, new hosted C3 compiler and stock qualification actors, ARM64 CMake preparation and paired C3 workflow definitions is designated under [Flitz Noncommercial License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt). Existing or derived material, prior implementation in every mixed file, standard interfaces, third-party tools and libraries, upstream Dokany and Microsoft components, and all historical grants retain their independently applicable terms. This designation does not extend to an entire mixed file or combined application, establish title or revoke earlier permissions.

The C3 route is a bounded synthetic engineering qualification of known healthy close, independently admitted existing file, explicit local drive selection, held worker retirement and free cold recovery/export. It does not activate a production mount or GUI, authorize owner data or distribution, qualify retail signing, Smart App Control enabled, Store driver exceptions, or grant commercial rights in third-party material. Previous free recovery/export and lawful rights remain unaffected.

## H10 Stage C4 durable fixed-carrier receipt and nonprovider restart

Only the copyrightable, newly authored original expression owned by Efstratios
Mitridis in the private H10 C4a canonical durable-receipt codec and its pure
controls, H10 C4b native journal owner, bounded authority transport, synthetic
nonprovider restart fixture and corresponding first-party standalone build and
qualification control expression is designated under
[Flitz Noncommercial License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt).

This limited designation does not change rights in previously existing or
adapted H10 Stage A/B1/B2/C1/C2/C3 helpers, carrier/store implementations,
interfaces, protocols, standard algorithms such as SHA-256, Microsoft APIs,
third-party dependencies, historical grants or any combined product. Each
remains subject to its independently applicable terms. The receipt is
unkeyed integrity evidence, not authentication or coherent rollback
protection. The synthetic engineering tests do not establish physical
power-loss atomicity, production user authority, mounted C4 operation,
commercial title, signing, Store acceptance or distribution rights. Prior
free recovery/export and lawful rights remain unaffected.

## H10 Stage C4c durable maintained application engineering source

Only newly authored, copyrightable original expression owned by Efstratios Mitridis in the following distinct synthetic engineering roles is designated under [Flitz-Noncommercial-1.0](LICENSES/Flitz-Noncommercial-1.0.txt):

- `tests/h10_c4c_initial_cold.hpp`, `tests/h10_c4c_final_cold.hpp`, `tests/h10_c4c_mounted_journal.hpp`, `tests/h10_c4c_journal_transport.hpp`, `tests/h10_c4c_journal_roles.hpp`, `tests/h10_c4c_journal_process.hpp`, `tests/h10_c4c_controller_side.hpp`, `tests/h10_c4c_controller_transport.hpp`, and `tests/h10c4c/CMakeLists.txt`.
- `tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1`, `tools/ci/p0_h10_local_bridge_stage_c4c_x64.ps1`, `tools/ci/p0_h10_local_bridge_stage_c4c_arm64.ps1`, `tools/ci/prepare_hosted_h10_c4c_arm64_cmake.py`, and `.github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml` and `.github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml`.

This designation excludes existing or derived Stage A/B1/B2/C1/C2/C3/C4b code, interfaces and fixture material, standard algorithms and APIs, dependencies and data, third-party and historical grants, and any combined application or distribution. Modifications to existing maintained mixed-source roles do not independently relicense underlying material or revoke prior grants. Stock Windows, Dokany, SDK, codec and tool rights remain separate; no title, commercial distribution, WHCP, signing, Store approval, physical durability or retail readiness is established by this engineering scope.

## H10 Stage C4d external durable witness and protected synthetic restart

Only copyrightable newly authored original expression owned by Efstratios Mitridis in the C4d external-witness model and portable controls, the separate bounded native protected-witness owner, scenario, transport and synthetic restart fixture, and their newly authored first-party standalone CMake, hosted qualification actor and workflow expression is designated under [Flitz Noncommercial License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt).

This limited designation excludes preexisting or derived Stage A/B1/C4a/C4b/C4c material, prior implementation and interfaces, standard algorithms and protocols, Microsoft DPAPI, Windows APIs and SDK, dependencies, data, third-party and historical grants, and any combined product. It does not create title in these exclusions or revoke earlier permissions. The synthetic current-user DPAPI route protects independent receipt bytes in private fixture files; it does not authorize an actual backing, writable mount, owner data or distribution, and does not establish physical durability, authentication of arbitrary content, coherent rollback prevention, signing, WHCP, Store acceptance or commercial release rights. Previous free recovery/export and lawful rights remain unaffected.

## H10 Stage C4e independent persisted anchor portable model

Only copyrightable newly authored original expression owned by Efstratios Mitridis in the separate `tests/h10_c4e_anchor_model.hpp` and `tests/hosted_h10_c4e_anchor_model_controls.cpp` is designated under [Flitz Noncommercial License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt).

This designation excludes existing or derived C4/C4d implementation and fixture material, standard algorithms and fields, interfaces, Microsoft Windows or DPAPI terms, dependencies, data, third-party and historical grants, and any combined product. The independent-anchor model checks canonical authored bytes, held-identity assumptions and interruption states only. It does not create title in its exclusions or revoke earlier permissions, authenticate arbitrary content, establish actual owner custody, native protection or physical durability, prevent coherent rollback, authorize a backing or writable mount, or qualify commercial distribution, signing, WHCP, Store acceptance or release. Existing free recovery and export remain unaffected.

## H10 Stage C4e independent persisted anchor native custody fixture

Only copyrightable newly authored original expression owned by Efstratios Mitridis in the separate `tests/h10_c4e_native_anchor.hpp`, `tests/h10_c4e_native_anchor_scenario.hpp`, `tests/h10_c4e_anchor_transport.hpp`, `tests/hosted_h10_c4e_native_anchor.cpp`, `tests/h10c4e/CMakeLists.txt`, `tools/ci/qualify_hosted_independent_anchor_stage_c4e.py` and `.github/workflows/p0-fixed-carrier-independent-anchor-stage-c4e.yml` is designated under [Flitz Noncommercial License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt).

This designation excludes existing or derived H10 Stage A, B1, C4, C4d and C4e portable implementation and fixture material, maintained code, standard algorithms and fields, interfaces, Microsoft Windows or DPAPI terms, dependencies, data, third-party and historical grants, and any combined product. It does not assert new title for the separate mechanical warning corrections in existing sources or revoke earlier permissions. The standalone fixture is scoped to independently selected synthetic anchor and slot identities, creation-time private access descriptors and current-user protection; it is not actual owner or carrier custody, arbitrary content authentication, prior native retirement, physical durability or coherent rollback protection. It does not authorize writable restart, provider, mount, production defaults, signing, WHCP, commercial distribution, Store acceptance or release. Existing free recovery and export remain unaffected.

## Original shared security shadow route planning source

Only the newly authored, copyrightable original expression owned by Efstratios
Mitridis in the exact `tools/ci/flitz_security_route.py` and
`tools/ci/test_flitz_security_route.py` paths is designated under the existing
[Flitz Noncommercial Source License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt),
to the extent he holds those rights. Existing or derived material, independently
applicable terms, standard interfaces, Git/GitHub materials and services,
technical facts, test data, evidence, historical grants, third-party notices
and combined works remain unaffected. The shadow planner does not authorize
scanner execution, new supplier acquisition, security-event publication,
product redistribution, commercial title, or security coverage claims.

### Original common native event route and terminal evidence intent

Only the newly authored, copyrightable original expression owned by Efstratios Mitridis in `tools/ci/flitz_security_event_route.py` and `tools/ci/test_flitz_security_event_route.py` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, technical standards and interfaces, scanner and tool licenses, dependencies, external service terms, data and notices remain unchanged. The pure source receipt and method intent controls do not establish native provider authority, invoke scanners, authorize uploads, change existing analysis scope, suppress findings, establish repository security coverage, create combined-work title, or qualify commercial or retail distribution.

## Original provider-free private MSIX fixture controls

Only the newly authored, copyrightable original expression owned by Efstratios
Mitridis in the exact `tools/flitzfs_private_msix_fixture.py` and
`tools/test_flitzfs_private_msix_fixture.py` paths is designated under the existing
[Flitz Noncommercial Source License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt),
to the extent he holds those rights. Existing or derived material, independently
applicable grants, PE/MSIX/PNG standards and interfaces, Microsoft tools and
services, third-party notices, data, assets, and combined works remain unaffected.
These inert authored fixture controls do not establish actual binary, asset,
package, installation, signing, mounted-driver, commercial title, Store
eligibility, certification, or retail distribution authority.

### Original common same-job current native receipt relation

Only the newly authored, copyrightable original expression owned by Efstratios Mitridis in `tools/ci/flitz_security_current_receipt.py` and `tools/ci/test_flitz_security_current_receipt.py` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, technical standards and interfaces, scanner and tool licenses, dependencies, external service terms, data and notices remain unchanged. The pure current-receipt relation controls do not establish native provider or source authority, invoke scanners, authorize uploads, change existing analysis scope, suppress findings, establish repository security coverage, create combined-work title, or qualify commercial or retail distribution.

### Original common private Store audit controls (source only)

Only newly authored, copyrightable original expression owned by Efstratios Mitridis in the exact paths `tools/ci/flitz_private_store_evidence.py`, `tools/ci/test_flitz_private_store_evidence.py`, `tools/ci/flitz_store_audit_matrix.json`, `tools/ci/flitz_store_audit_contract.py`, `tools/ci/flitz_store_audit_policy.py`, `tools/ci/flitz_store_audit_security.py`, `tools/ci/test_flitz_store_audit_policy.py` and `tools/ci/test_flitz_store_audit_security.py` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, technical standards and referenced Microsoft policy, third-party notices, tool and service terms, dependencies and data remain unchanged. The common synthetic shadow and audit receipts do not authorize actual build, package, signing, install, scanner execution, upload, submission or release, establish a Store entitlement or certification, determine combined-work title, or qualify commercial or retail distribution.

### Original common configured graph route adapter

Only the newly authored, copyrightable original expression owned by Efstratios Mitridis in `tools/ci/flitz_configured_route_adapter.py` and `tools/ci/test_flitz_configured_route_adapter.py` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, technical standards and interfaces, scanner and tool licenses, dependencies, external service terms, data and notices remain unchanged. The pure configured graph relation and directed controls do not establish native source, compiler, graph or provider authority; invoke scanners; authorize uploads; suppress findings; change existing analysis scope or skip authority; establish repository security coverage; create combined-work title; or qualify commercial or retail distribution.

## Original FLITZ same-job current native held-snapshot relation (R2c)

The original files `tools/ci/flitz_security_current_held.py`,
`tools/ci/test_flitz_security_current_held.py` and
`tools/ci/flitz_security_current_held_bootstrap.py`, and the original
held-snapshot launcher additions to
`.github/workflows/flitz-security-coverage-receipt.yml`, are maintained by
the FLITZ project. They remain subject to the existing FLITZ copyright and
licensing terms in this repository, including existing permission and
commercial-use conditions. This entry is a source inventory notice, not an
additional grant.

The pure relation checks declared same-job native receipt, source, stream,
directory and tool snapshots against closed roles and the existing pure
current-source relation. The separate stock-only launcher may qualify
ordinary static imports from exact sealed original source. Current-only
admission remains held until separately qualified; no actual analysis
coverage, scanner, download, upload, skip authority, third-party tool rights
or Store rights follow from these source roles. All pre-existing licensing
entries and grants are unchanged.

### Shared Store source-preflight contract (26 December 2026)

Only newly authored, copyrightable original expression owned by Efstratios Mitridis in the exact separate paths below is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights:

- `tools/ci/flitz_store_preflight_native_route.py`
- `tools/ci/test_flitz_store_preflight_native_route.py`
- `tools/ci/flitz_store_preflight.py`
- `tools/ci/test_flitz_store_preflight.py`
- `tools/ci/flitz_store_preflight_hosted.py`
- `tools/ci/test_flitz_store_preflight_hosted.py`
- `.github/workflows/flitz-store-preflight.yml`

This designation is limited to the specified original expression. It does not assert exclusive title or alter prior AGPL or other grants, third-party notices, standards, interfaces, external action or tool terms, or separately applicable compiler/runtime rights. The shared source-only metadata relation and its fixture validation are additive. They do not execute or qualify a scanner, establish actual coverage or a new skip, authenticate a real product, provide Store entitlement or certification, create, sign or install a package, submit to a Store, authorize distribution, or establish commercial distribution rights. Existing specialized methods and product launch gates remain separate.

### Original fixed hosted x64 packaging-tool metadata observation

Only the newly authored, copyrightable original expression owned by Efstratios Mitridis in `.github/workflows/private-msix-stock-x64-metadata.yml` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, technical interfaces, Microsoft SDK and Visual Studio terms, CMake and third-party notices, and provider terms remain unchanged. The fixed two-image metadata observation does not execute or qualify a tool, establish effective access, publisher verification, native loader or compiler closure, authorize new acquisition or redistribution, create, sign or install a package, submit to a Store, establish combined-work title, or confer commercial or retail distribution rights.

### Original fixed hosted native preparation-tool metadata observation

Only the newly authored, copyrightable original expression owned by Efstratios Mitridis in `.github/workflows/p0-fixed-carrier-preparation-stock-metadata-c4e-b2a.yml` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, technical interfaces, Microsoft PowerShell, Windows SDK and Visual Studio terms, Python, CMake and third-party notices, and provider terms remain unchanged. The fixed two-architecture synthetic preparation-tool metadata observation does not execute or qualify a target tool, establish effective access, publisher verification, native loader or compiler closure, authorize new acquisition or redistribution, create, sign or install a package, change owner data or mount a volume, submit to a Store, establish combined-work title, or confer commercial or retail distribution rights.

### Original shared Store UI selector and apartment evidence relation

Only the newly authored, copyrightable original expression owned by Efstratios Mitridis in `tools/ci/flitz_store_ui_selector.py` and `tools/ci/test_flitz_store_ui_selector.py` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, Microsoft UI Automation and COM interfaces, technical standards, external tools and notices remain unchanged. The bounded synthetic selector and lifecycle relation does not perform UI Automation, drive keyboard or Narrator, establish actual accessibility or runtime evidence, create or install a package, submit to a Store, establish commercial distribution rights or combined-work title, or qualify a real product. Existing Store source-preflight and specialized product gates remain separate pending explicit selected enrollment.

### Original shared canonical source policy V2 shadow relation

Only the newly authored, copyrightable original expression owned by Efstratios Mitridis in `tools/ci/flitz_source_policy_v2.py` and `tools/ci/test_flitz_source_policy_v2.py` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, Git object format and interfaces, technical standards, external tools and notices remain unchanged. The bounded source policy and append-only enrollment shadow do not activate or replace any existing gate, authorize scanning, change coverage or skipping, create rights or combined-work title, authorize distribution, qualify a product or confer Store or publishing authority.

### Original private provider-free MSIX structural relations

Only the newly authored, copyrightable original expression owned by Efstratios Mitridis in `tools/flitzfs_private_msix_assets.py`, `tools/flitzfs_private_msix_prepack.py`, `tools/flitzfs_private_msix_readback.py`, `tools/test_flitzfs_private_msix_prepack.py` and `tools/test_flitzfs_private_msix_readback.py` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, Windows SDK, Microsoft packaging and Store terms, OPC, ZIP, PNG and PE technical specifications/interfaces and third-party notices remain unchanged. These fixed private structural relations and synthetic tests do not establish native build, loader, package maker, installation, signing, Store certification, product identity, independent rights, combined-work title or commercial distribution authority, and do not activate a workflow, provider or local drive.

### Original fixed managed compiler stock metadata and literal transport

Only the newly authored, copyrightable original expression owned by Efstratios Mitridis in `.github/workflows/p0-fixed-carrier-preparation-managed-stock-c4e-b2a.yml` and the bounded two-path label relation additions to `.github/workflows/flitz-workflow-lint.yml` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, PowerShell, .NET, Roslyn, Windows, GitHub-hosted runner and Actionlint terms, external tools, technical interfaces and third-party notices remain unchanged. The fixed inert metadata and exact literal transport are not managed compilation, a product build, driver/provider execution, security or rights qualification, Store acceptance or distribution authority. The additional exact hosted label is fully linted and is not a diagnostic exclusion.

### Original fixed managed compiler loaded-stock and diagnostic-only relation

Only the newly authored, copyrightable original expression owned by Efstratios Mitridis in `.github/workflows/p0-fixed-carrier-preparation-roslyn-diagnostics-c4e-b2a.yml`, including its original closed stock/diagnostic relation, literal transport and original synthetic control source, is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent the project owner holds the applicable rights. Existing or derived expression, independently applicable grants, PowerShell, .NET, Roslyn, Windows, GitHub-hosted runner terms, stock binaries, data, technical interfaces and third-party notices remain unchanged. The fixed inert loaded-stock observations and any separately admitted diagnostic-only compiler check do not establish native build or target execution, runtime loader or effective-access authority, product security, driver/provider execution, combined-work title, commercial distribution, Store acceptance or publishing authority.

## Common current-source license-provenance relation

Under the existing Flitz Noncommercial Source License 1.0 referenced in this notice, Efstratios Mitridis makes available only the copyrightable original expression he owns in these exact development files:

- `tools/ci/flitz_license_provenance.py`
- `tools/ci/test_flitz_license_provenance.py`

This designation excludes third-party works, source and binary inputs, prior independent grants, licensing texts and notices, upstream tools, datasets and assets. The relation checks exact current source evidence only and does not determine ownership, recipient terms, commercial eligibility, fees, runtime or distribution rights. Existing application and historical terms remain unchanged. No source archive, binary distribution, product activation, package signing or Store submission is authorized by this designation.

## Disposable Cloud Files local compressed read experiment

Only copyrightable newly authored original expression owned by Efstratios Mitridis in the inline fixture and workflow at `.github/workflows/p0-cfapi-local-compressed-read.yml` and the newly authored corresponding explanatory README section is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`. Existing or derived material, Microsoft Cloud Files API definitions and Windows inbox components, toolchain and SDK materials, dependencies, data, historical grants, and combined products remain under their independently applicable terms. The fixture invokes installed Windows facilities in an isolated hosted environment; it does not redistribute SDK or driver bodies. This section does not assert title, Microsoft Store eligibility, commercial release or redistribution approval, a separate mounted volume, production writeback or data-recovery guarantees. Existing recovery/export rights and prior notices are unaffected.

### Bounded embedded-source consistency source (original-only contribution)

Only newly authored, copyrightable original expression owned by Efstratios Mitridis in the exact development files `tools/ci/flitz_nested_source_consistency.py` and `tools/ci/test_flitz_nested_source_consistency.py` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. All prior source and grants, reused original expression, published interface and format facts, Python, YAML, Git, PowerShell and third-party rights remain unaffected. The bounded pure relation and directed source fixtures establish no interpreter, provider/runner, tool, distribution, signing, Store or commercial authority; they alter no scanner scope, defaults, product behavior or historical terms.

Original local desktop MSIX source-profile fixtures (conditional owner-only original expression)

The original new common files tools/ci/flitz_store_local_msix_profile.py and tools/ci/test_flitz_store_local_msix_profile.py describe a narrow synthetic local desktop package manifest and CFAPI declaration relation. The bounded XML helper lineage comes from the existing FlitzFS tools/store_manifest_eligibility.py and its prior terms are preserved. To the extent the copyright holder owns the new original expression, its existing project-license terms apply to that original expression only. No Microsoft sample, executable, package, dependency, driver, signing certificate, codec, publisher mark, Store entitlement, user data or third-party rights are granted or relicensed by this notice. No runtime, package validation, compliance, redistribution title, free certification or Store approval is asserted.

Original historical source-reference registry (tools/ci/flitz_source_historical_authority.json): only newly authored copyrightable original expression owned by Efstratios Mitridis in the registry and new source-reference regression logic is designated under LICENSES/Flitz-Noncommercial-1.0.txt. It records exact historical source identifiers and preserved original license prefix; it neither changes previous grants nor certifies current invocation, title, external dependencies, distribution or commercial approval. Pre-existing or derived material and interfaces remain under their independently applicable terms. The historical workflow and helper bodies are not relicensed or rearmed by this record.


## Original private native compressed-core projection research

Only newly authored copyrightable original expression owned by Efstratios Mitridis in the exact development files `src/cfapi_projection_source.hpp`, `src/cfapi_projection_source.cpp`, and `tests/test_cfapi_projection_source.cpp`, and separately in the newly added optional local-projection research target clauses of `CMakeLists.txt`, is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The existing native volume, recovery, object store, shared-base compression, fixture helper, build source and prior grants remain under their independently applicable terms. This designation does not grant, incorporate or relicense third-party BLAKE3 source, toolchains, operating system components, dependencies, datasets or existing works. The bounded original CPU source fixture is not authorization for a product default, Windows provider, driver, native storage guarantee, commercial distribution, signing, Store submission or release; prior recovery and export terms remain unchanged.

## Original-only source enrollment (conditional)

The following newly enrolled original source paths are subject to the existing original-only terms, only to the extent the applicable copyright holder owns and may grant those rights:
- tools/ci/flitz_source_policy_v2.json

No prior grant, third-party material, service, supplier binary, title, combined work, release, Store, commercial distribution, or execution authority is changed by this enrollment.

## Current licensing index and preserved historical application grant

The root `LICENSE` is now a licensing index. The complete AGPL-3.0 license text is retained at
[`LICENSES/AGPL-3.0.txt`](LICENSES/AGPL-3.0.txt). Historical references in the
notices above to the former root application's AGPL terms refer to the
retained application license and the exact former root copy identified below. The earlier license notices
and grants are retained, not replaced. The retained legacy application and
its applicable source, linked, or combined-work AGPL obligations continue
wherever those terms apply.

The [Flitz Noncommercial Source License 1.0](LICENSES/Flitz-Noncommercial-1.0.txt)
continues to apply only to the copyrightable original expression expressly
designated in the preceding scope notices and only to the extent its actual
copyright holder owns and may grant those rights. This index migration
grants no new rights in historical, previously licensed, independently
licensed, combined, or third-party material, tools, data, notices, services,
supplier binaries, drivers, or runtime components. Rights granted under
other terms or applicable law are unchanged. Neither a source path nor this
documentation proves legal title, zero-fee or commercial distribution
eligibility, signing, Store approval, submission or release.

For FlitzFS the exact former root LICENSE is byte-identical to the complete
license at `LICENSES/AGPL-3.0.txt`.


### Isolated original generation and framed-prefix research source

Only newly authored copyrightable original expression owned by Efstratios Mitridis in the exact development files `src/framed_prefix_block_research.hpp`, `tests/test_framed_prefix_block_research.cpp`, `src/clean_generation.hpp`, `tests/test_clean_generation.cpp`, `tests/clean_generation/CMakeLists.txt`, and the separately new "Isolated original-generation backing research" README section, is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The independently authored generic frame, generation manifest, SHA-256 implementation and tests do not incorporate a historical production codec or link the legacy FlitzFS core. No claim is made to ownership of standard SHA-256 mathematical facts or independently applicable standard-library, compiler, operating-system, supplier, dataset or other rights. The prior native-shaped research encoding is not activated as an existing data-format feature or default. The existing native recovery, legacy formats, source, prior grants and separately applicable third-party notices remain unchanged. These isolated portable source fixtures do not establish commercial distribution entitlement, native storage durability, a driver/mount, signing, Store approval, submission or release authority.

## Private raw history exact parent preview

The newly authored original proof transport and independent closed projection
expression in `.github/workflows/flitz-private-history-identity-proof.yml`
is designated under the existing root `LICENSE` only to the extent
Efstratios Mitridis holds the applicable rights. Earlier and independent
source grants, author and committer provenance, signed historical objects,
toolchain, runtime, third-party notices and provider stock retain their
existing terms. This isolated standard public hosted proof reads only the
exact admitted public current-parent commit closure into transient private
storage, with no remote mutation, source checkout, retained backup, raw
identity export or credential transfer. It proves an exact same-tree
reversible identity preview only under separately verified role authority,
and neither determines legal title nor changes earlier licenses, creates
release rights, authorizes a later ref rewrite, product distribution,
signing, installation or Store submission.


### Isolated original append-only generation recovery control

Only newly authored copyrightable original expression owned by Efstratios Mitridis in the exact development files `src/clean_generation_recovery.hpp`, `tests/test_clean_generation_recovery.cpp`, the separately added third-test clauses of `tests/clean_generation/CMakeLists.txt`, and the separately new "Isolated append-only recovery controls" README section, is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The earlier exact original clean generation and framed-prefix source dependencies remain under their independently stated terms; no duplicate implementation or existing format, root configuration, legacy recovery, previous grant, third-party work or supplier right is newly designated. These bounded synthetic evidence and commit-recovery controls do not establish actual file-system flush or directory persistence, physical power-loss durability, a native mount or driver, commercial distribution, signing, Store approval, submission or release authority.

### Original bounded Cloud Files transfer geometry research

The newly authored original expression in `src/clean_cfapi_range_plan.hpp`, `tests/test_clean_cfapi_range_plan.cpp`, and the corresponding original standalone test-target additions is subject to the Flitz-Noncommercial-1.0 terms in `LICENSES/Flitz-Noncommercial-1.0.txt` only to the extent that the rights holder owns or may grant it. Existing AGPL grants, third-party notices, Microsoft inbox Cloud Files API and stock SDK/toolchain terms are unchanged. This portable research checks finite aligned transfer geometry against documented Microsoft API behavior, not a Windows provider, driver, product mount, independent volume, durable data recovery, Store package, or commercial title/redistribution approval. The tests use synthetic original bytes only; no external supplier implementation or owner data is included.

The separately new "Isolated Cloud Files transfer range controls" README section
is designated under the same conditional original-expression terms only to
the extent that the rights holder owns or may grant that expression.


### Isolated original cold reopen and bounded logical digest source

Only newly authored copyrightable original expression owned by Efstratios Mitridis in the exact development files `src/clean_logical_digest.hpp`, `src/clean_cold_reopen.hpp`, `tests/test_clean_cold_reopen.cpp`, the separately added fifth-test clauses of `tests/clean_generation/CMakeLists.txt`, and the separately new "Isolated cold reopen and authority-ticket controls" README section to the extent it describes the cold reopen test, is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The earlier exact original generation, recovery and framed-prefix dependencies remain under their independently stated terms; prior grants and separately applicable third-party, standard-library, compiler, Windows SDK and inbox driver terms remain unchanged. The bounded logical SHA-256 stream reuses original mathematical implementation work; no claim is made to ownership of standard SHA-256 mathematical facts or independently applicable rights. This isolated cold evidence relation does not recreate prior writer-flush or writer-close evidence and does not establish a native filesystem, restart, physical durability, commercial title, packaging, signing, Store approval, submission or release.

### Isolated original cold-reopen authority-ticket research source

The newly authored original expression in `src/clean_cold_ticket.hpp`, `tests/test_clean_cold_ticket.cpp`, the separately added sixth-test clauses of `tests/clean_generation/CMakeLists.txt`, and the separately new "Isolated cold reopen and authority-ticket controls" README section to the extent it describes the authority-ticket test, is designated under `LICENSES/Flitz-Noncommercial-1.0.txt` only to the extent Efstratios Mitridis owns or may grant it. It defines a fixed synthetic byte representation and independent expected authority relation; it does not authenticate production data, establish actual native custody or restart, incorporate external supplier code or owner data, prove title or commercial distribution eligibility, or authorize a new driver, mount, signing, Store submission or release. Earlier grants and separately applicable terms are unchanged.

### Current license-document path clarification

The historical opening section's "GNU Affero General Public License text" link
formerly pointed to the root `LICENSE` mixed-scope index. The exact retained
verbatim AGPL text is [LICENSES/AGPL-3.0.txt](LICENSES/AGPL-3.0.txt). The
historical "Private raw history exact parent preview" section's reference to
the root `LICENSE` is clarified by the actual conditional original-expression
terms in [LICENSES/Flitz-Noncommercial-1.0.txt](LICENSES/Flitz-Noncommercial-1.0.txt).
The root index is not itself a separate grant. This clarification preserves
the historical notice bytes, existing grants, independent third-party terms
and actual ownership/authority limits; it does not retroactively relicense
any material or establish commercial distribution eligibility.

### Standalone native CFAPI transport evidence workflow

The newly authored original expression in `.github/workflows/p0-cfapi-standalone-native-transport.yml`, including the bounded original transport extraction, synthetic read/writeback/held-body controls, immutable own-commit path admission and fixed hosted source/stock/direct custody logic, is covered by the repository's [Flitz Noncommercial 1.0 terms](LICENSES/Flitz-Noncommercial-1.0.txt) only to the extent the copyright holder owns the relevant rights. This path-specific designation does not supersede any earlier grant, including the preserved AGPL text, or purport to change third-party terms. Existing original CFAPI notices and historical workflow receipts remain separately preserved. Microsoft Windows inbox CFAPI and NTFS, SDK/toolchain binaries and headers, PowerShell and managed HTTP/JSON/runtime components remain subject to their own terms; their use or observation is not a redistribution grant or a title determination. The synthetic hosted fixture is not a product mount, independent-volume, Store, package, driver-signing, commercial-runtime or distribution qualification. No owner data, external driver installation or security-policy change is included.

### Maintained standalone native CFAPI transport extraction (original-only)

Under the Flitz Noncommercial Source License 1.0 at
`LICENSES/Flitz-Noncommercial-1.0.txt`, Efstratios Mitridis designates only the
original copyrightable expression that he owns and may license in these exact
maintained source files:

- `src/cfapi_standalone_transport.hpp`
- `src/cfapi_standalone_transport.cpp`
- `tests/test_cfapi_standalone_read.cpp`
- `tests/test_cfapi_standalone_writeback.cpp`
- `tests/test_cfapi_standalone_held_body.cpp`

These paths preserve the exact original native transport and private synthetic
fixture source qualified from the standalone workflow, including the measured
byte-type correction. The designation does not change any earlier grant, title,
third-party material, independently applicable license or legacy application
obligation. It does not grant rights to the Windows SDK, compiler, runtime,
Microsoft APIs or services, establish physical power-loss durability, a distinct
mounted volume, ordinary-medium or Store eligibility, or authorize distribution,
installation, signing, release or submission. Historical workflow evidence
remains separately identified.

### Maintained native clean-generation vault transaction (original-only)

Under the Flitz Noncommercial Source License 1.0 at
`LICENSES/Flitz-Noncommercial-1.0.txt`, Efstratios Mitridis designates only the
original copyrightable expression that he owns and may license in these exact
maintained source files:

- `src/clean_native_vault_transaction.hpp`
- `src/clean_native_vault_transaction.cpp`
- `tests/test_clean_native_vault_transaction.cpp`

This is original same-held append-only vault transaction and bounded synthetic
fixture source. It does not change prior grants, title, third-party terms,
legacy recovery formats or independently applicable licenses. Separate native
qualification of the exact vault transaction remains pending. It does not
establish actual process restart, physical power-loss durability, a provider
or independent mounted volume, ordinary-medium Windows, commercial rights or
Store eligibility. Microsoft Windows, inbox CFAPI, SDK and runtime rights
remain subject to their own terms.

### Standalone Cloud Files request ledger (original-only)

Under the same Flitz Noncommercial Source License 1.0, the original
copyrightable expression that Efstratios Mitridis owns and may license in
`src/clean_cfapi_request_ledger.hpp`, `tests/test_clean_cfapi_request_ledger.cpp`
and the corresponding original standalone test addition in
`tests/clean_generation/CMakeLists.txt` is designated under those terms.
This portable bounded request/cancellation research does not change any prior
grant or independent third-party material, establish native callback authority,
actual restart or physical recovery, a driver, a mounted independent local
volume, commercial distribution rights or Store eligibility. It does not
authorize installation, signing, packaging, submission or release.

### Shared proposed Store feature-admission controls

The original source in `include/flitz/commerce/store_feature_policy.hpp`
and `tests/store_feature_policy_tests.cpp`, and the newly appended original
standalone control target in `tests/commerce/CMakeLists.txt`, are within the
Flitz noncommercial source-license scope only to the extent the applicable
copyright owner controls the relevant original expression. This does not
replace or revoke any earlier grant, change any third-party terms, or assert
title to any other incorporated work. The controls classify proposed new
feature initiation and keep existing-data access, integrity, recovery, export,
cancellation and safe retirement free of entitlement checks. They use synthetic
fixture identifiers only; they do not activate any feature, implement a Store
catalog or customer license, confer commercial/binary/distribution rights,
permit system-wide RAM or unqualified volume/driver access, perform a purchase,
or qualify a package/Store submission. A separate reviewed product and customer
rights decision is required.

### Maintained original native CFAPI engineering host controls

The original source in `tools/ci/flitz_cfapi_native_host.ps1` and
`tools/ci/flitz_cfapi_native_vault.ps1`, including the explicitly reviewed
adaptations of earlier original standalone CFAPI transport and native
fixture-control expression, is covered by the designated Flitz
noncommercial source terms only to the extent the applicable copyright
owner controls that original expression. This does not alter any earlier
grant, third-party terms, Windows inbox driver or SDK licenses, stock
compiler/runtime rights, or any separate artifact/customer terms. These
are private bounded engineering custody and fixture controls, not active
product integration, an installer, independent local-volume qualification,
physical durability assurance, title or commercial/redistribution
permission, a Store package or certification, or permission to access
owner data or alter host/security/power settings.

### Original C2 continuation shadow and current source controls

The newly authored original continuation extensions and synthetic tests in `tools/ci/flitz_source_policy_v2.py` and `tools/ci/test_flitz_source_policy_v2.py`, and the newly authored exact current three-role pure-test step in `.github/workflows/flitz-security-coverage-receipt.yml`, are covered by the applicable owner-original source terms only to the extent those rights are held. The existing source-policy shadow, historical registry, prior source licence grants, exact historical C1 and formatter event records, and third-party terms remain unchanged as evidence or grants. Tests check finite synthetic relations only. They neither re-arm a historical event nor activate V2, establish actual current continuation/source custody, modify a grant, authorize a scanner or publication, or establish commercial title or binary distribution rights.

### Shared retail source-evidence boundary and component-notice controls

The newly authored original adaptations and controls in `tools/ci/flitz_license_provenance.py`, `tools/ci/test_flitz_license_provenance.py`, `tools/ci/flitz_retail_source_map.py`, `tools/ci/test_flitz_retail_source_map.py`, `tools/ci/flitz_retail_artifact_evidence.py`, and `tools/ci/test_flitz_retail_artifact_evidence.py` remain subject to the applicable owner-original source terms only to the extent those rights are held. These controls distinguish the exact earlier and mixed source-grant layouts, retain applicable historical grants, and require the separately reviewed LZ4 and Zstandard component-notice roles where applicable. The vendor notice text and vendor rights are not owner-original expressions. No ownership, commercial right, fee clearance, customer licence, source or binary distribution, tool invocation, activation or release authority follows from this evidence.

### Bounded original compressed-generation transfer adapter

The original source in `src/clean_cfapi_emit.hpp` and
`tests/test_clean_cfapi_emit.cpp`, and the corresponding standalone test-only
target in `tests/clean_generation/CMakeLists.txt`, is designated under the
applicable Flitz owner-original noncommercial source terms only to the extent
the applicable rights holder controls that original expression. This does
not change any earlier grant, third-party terms or separate customer or
binary rights. These portable synthetic controls bind an immutable verified
generation to bounded range preparation and explicitly distinguish full,
partial, refused and unknown sink outcomes. They do not establish native
callback authority, a Windows operation, a mounted independent local volume,
driver, physical durability, commercial title, packaging, Store eligibility
or permission to access owner data, sign, install, submit or release.

### Maintained persistent external vault authority (original-only)

Under the Flitz Noncommercial Source License 1.0 at
`LICENSES/Flitz-Noncommercial-1.0.txt`, Efstratios Mitridis designates only the
original copyrightable expression that he owns and may license in these
exact maintained source files:

- `src/clean_persistent_vault_authority.hpp`
- `tests/test_clean_persistent_vault_authority.cpp`

The same conditional scope applies to the corresponding original standalone
research target addition in `tests/clean_generation/CMakeLists.txt`. These
source roles implement a bounded portable authority record and explicit
integrity-only read selection. The designation does not change any earlier
grant, title, third-party material, independently applicable license or
legacy application obligation. It does not establish authentication, native
custody, mounted-volume, physical-durability, packaging, signing, Store,
commercial-distribution or release authority.

### Maintained original native cold-process and ordinary-ingest fixtures

Under the Flitz Noncommercial Source License 1.0 at
`LICENSES/Flitz-Noncommercial-1.0.txt`, Efstratios Mitridis designates only the
original copyrightable expression that he owns and may license in these
exact maintained source files:

- `src/clean_native_cold_process.hpp`
- `src/clean_native_cold_process.cpp`
- `tests/test_clean_native_cold_process.cpp`
- `src/clean_ordinary_ingest.hpp`
- `src/clean_ordinary_ingest.cpp`
- `tests/test_cfapi_clean_ordinary_ingest.cpp`

The corresponding original standalone target additions in
`tests/clean_generation/CMakeLists.txt` have the same conditional scope.
Prior grants, applicable third-party licenses and legacy obligations remain
unchanged. These synthetic native fixtures and portable claim-bridge controls
do not establish rights to the Windows SDK, compiler, runtime or APIs,
deployment, a separate mounted volume, physical durability, commercial
clearance, signing, Store eligibility or release authority.


### Original clean CFAPI claim bridge and maintained native continuation controls

The original portable claim/emit bridge `src/clean_cfapi_emit_claim_bridge.hpp` and its original synthetic test `tests/test_clean_cfapi_emit_claim_bridge.cpp`, and the newly authored maintained native continuation control expressions in `tools/ci/flitz_cfapi_native_host.ps1`, `tools/ci/flitz_cfapi_native_vault.ps1`, `tools/ci/flitz_cfapi_native_cold_ingest.ps1`, `tools/ci/flitz_cfapi_native_ordinary_bootstrap.ps1` and `.github/workflows/flitz-clean-native-continuations.yml` are covered by the repository's [Flitz Noncommercial 1.0 terms](LICENSES/Flitz-Noncommercial-1.0.txt) only to the extent the repository rightsholder owns or may grant rights in those original contributions. This conditional notice does not modify any historical grant or third-party component, SDK, stock tool, runtime, header, library or notice; no ownership of Windows API behavior, redistribution permission, commercial clearance, Store certification or driver qualification is asserted.

The portable bridge and automatic hosted native fixtures are bounded engineering controls. Their observed synthetic local NTFS behavior, direct-owner closure and controlled concurrency do not qualify an independent volume, broader filesystem or user workload, physical power-loss durability, or a Store product.

### Maintained scoped automatic SARIF projection research and synthetic tests

Under the Flitz Noncommercial Source License 1.0 at
`LICENSES/Flitz-Noncommercial-1.0.txt`, Efstratios Mitridis designates only the
original copyrightable expression that he owns and may license in the
following exact maintained source paths:

- `tools/ci/flitz_automatic_scoped_sarif.py`
- `tools/ci/test_flitz_automatic_scoped_sarif.py`
- `tools/ci/flitz_unreaped_direct_child.py`
- `tools/ci/test_flitz_unreaped_direct_child.py`
- `tools/ci/flitz_selected_sarif.py` (new original scoped projection logic only)
- `tools/ci/test_flitz_fs_automatic_scoped_sarif.py`

This designation covers the bounded original projection, direct-child
retirement and synthetic controls, not SARIF, Git, Python, compiler,
formatter, analyzer, runner or other third-party software and specifications.
It preserves prior grants, title, independently applicable licenses and
legacy obligations. Synthetic and exact formatter evidence is not a scanner
assessment, repository-wide clean result, authorization to upload findings,
commercial clearance, Store eligibility, distribution or release authority.

### Original persistent external vault native bootstrap and one-event workflow

Under the Flitz Noncommercial Source License 1.0 at
`LICENSES/Flitz-Noncommercial-1.0.txt`, Efstratios Mitridis designates only the
original copyrightable expression that he owns and may license in these
exact maintained source paths:

- `.github/workflows/p0-cfapi-persistent-native-vault.yml`
- `tools/ci/flitz_cfapi_native_persistent_bootstrap.ps1`

This designation applies to the original bounded bootstrap and synthetic
native engineering controls. It preserves any earlier grant, title,
third-party material, independently applicable license or legacy obligation.
It does not grant rights to the Windows SDK, compiler, runtime, stock
components or Microsoft APIs and services. The associated native fixture
bodies remain separately identified original research candidates until
maintained source enrollment; this notice does not establish authentication,
owner-data permission, physical durability, an independent mounted
volume, commercial clearance, Store eligibility, installation, signing,
distribution, release or submission authority.

### Maintained persistent native vault, metadata writeback and local capacity (original-only)

Under the Flitz Noncommercial Source License 1.0 at
`LICENSES/Flitz-Noncommercial-1.0.txt`, Efstratios Mitridis designates only the
original copyrightable expression that he owns and may license in these
exact maintained source paths:

- `src/clean_native_persistent_vault.hpp`
- `src/clean_native_persistent_vault.cpp`
- `tests/test_clean_native_persistent_vault.cpp`
- `tests/test_cfapi_standalone_writeback_metadata.cpp`
- `src/clean_local_capacity.hpp`
- `tests/test_clean_local_capacity.cpp`

The corresponding new isolated research target definitions and descriptive
original documentation in `tests/clean_generation/CMakeLists.txt` and
`README.md` are covered only to the same extent. This designation preserves
any previous grant, title, third-party material, independently applicable
license and legacy obligation. It does not grant rights to the Windows SDK,
compiler, runtime, Microsoft APIs, services or any supplier component.
The measured hosted synthetic native phases and portable capacity controls
do not establish physical durability, actual disk reservation or savings,
an independent mounted volume, ordinary-medium or Store approval, owner-data
permission, commercial clearance, signing, release, installation,
redistribution or submission authorization.

The original maintained synthetic native-continuation orchestration sources in tools/ci/flitz_cfapi_native_host.ps1, tools/ci/flitz_cfapi_native_vault.ps1, tools/ci/flitz_cfapi_native_cold_ingest.ps1, tools/ci/flitz_cfapi_native_persistent_receipt.ps1 and tools/ci/flitz_cfapi_native_ordinary_bootstrap.ps1, and its .github/workflows/flitz-clean-native-continuations.yml source, are covered by the same Flitz original-code terms only to the extent authored and licensable by the Flitz copyright holder. This does not relicense any Windows API, stock compiler, SDK, library, action, runtime, third-party material, independently held data or previously licensed content; all applicable prior notices, grants and obligations remain unchanged. The fixed hosted synthetic proof is not a software release, commercial permission, Store certification or vendor redistribution grant.

### Bounded dirty-rescan writeback journal (original-only)

Under the Flitz Noncommercial Source License 1.0 at
`LICENSES/Flitz-Noncommercial-1.0.txt`, Efstratios Mitridis designates only the
original copyrightable expression that he owns and may license in
`src/clean_dirty_writeback_journal.hpp`,
`tests/test_clean_dirty_writeback_journal.cpp`, and the corresponding newly
authored standalone research target and documentation. This designation
does not alter earlier grants, title, third-party notices, independently
applicable licenses or any legacy application obligations. It is not a grant
of rights in a Windows API, SDK, runtime or supplier, nor a claim of native
metadata authority, physical durability, independent mounted-volume behavior,
commercial distribution, certification or Store submission.

### Original bounded native callback emit bootstrap and one-event workflow

Under the Flitz Noncommercial Source License 1.0 at
`LICENSES/Flitz-Noncommercial-1.0.txt`, Efstratios Mitridis designates only the
original copyrightable expression that he owns and may license in these
exact maintained source paths:

- `.github/workflows/p0-cfapi-native-emit.yml`
- `tools/ci/flitz_cfapi_native_emit_bootstrap.ps1`

This designation applies to the original bounded bootstrap and synthetic
native callback engineering controls. It preserves any earlier grant, title,
third-party material, independently applicable license or legacy obligation.
It does not grant rights to the Windows SDK, compiler, runtime, stock
components or Microsoft APIs and services. The associated native fixture
and helper bodies remain separately identified original research candidates
until maintained source enrollment; this notice does not establish
authentication, owner-data permission, physical durability, an independent
mounted volume, commercial clearance, Store eligibility, installation,
signing, distribution, release or submission authority.

## Dedicated common mandatory development-tool source style qualification

Only the newly authored, copyrightable original expression owned by Efstratios
Mitridis in the dedicated fixed common mandatory development-tool source style
qualification workflow, including its original event binding and source
transport arrangement, is designated under the existing owner-original Flitz
noncommercial terms, to the extent the project owner holds the applicable rights.
Existing historical grants and prior actor provenance, third-party Ruff source,
release artifact, signature and license terms, and stock runtime rights remain
unchanged. This is a separate development-only qualification of two exact
original Python source roles, not an actual mandatory development-tool runtime
or commercial-rights clearance. Any exact tool acquisition and use requires its
separately qualified source, artifact and rights receipt; no user-system
installation, paid API, product embedding or redistribution is authorized by
this workflow, and no existing scanner or Store gate is changed or removed.


### Independent clean-core development target

Only the newly authored copyrightable original expression owned by Efstratios Mitridis in `clean_product/CMakeLists.txt`, `src/clean_file_core.hpp`, `src/clean_file_core.cpp`, `src/clean_file_dev_linux.cpp` and `tests/test_clean_file_core.cpp` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The retained isolated original clean-generation and framed-prefix research sources and fixed synthetic fixture lineage are not relicensed, and their existing and independently applicable grants remain unchanged. The static development core has an explicit independent expected-generation anchor; the separate Linux-only file fixture does not establish a general product file API, physical durability, native Windows mount, third-party/runtime distribution rights, legal title, Microsoft Store eligibility, installation, signing, release or submission authority. The historical FlitzFS application, its dependencies, earlier grants and third-party notices remain unchanged.

### Shared Gitleaks count-only policy source boundary (2026-12-27)

Only newly introduced copyrightable original Flitz-authored expression in
`tools/ci/flitz_gitleaks_boundary.py`,
`tools/ci/test_flitz_gitleaks_boundary.py`, and, where newly added,
`.github/gitleaks.toml`, together with the new fixed synthetic-only step in
`.github/workflows/flitz-security-coverage-receipt.yml`, is covered by the
current Flitz noncommercial source boundary to the extent its copyright is
held by Flitz. Existing grants and historical material remain unchanged. The existing
FlitzZip public-checksum policy is retained byte-for-byte; neither that policy
nor any third-party source, notice, identifier or integrity fact is relicensed.
Gitleaks' MIT-licensed source and the selected image's separate components,
terms and provenance remain independent. This source-only policy and synthetic
test boundary grants no supplier acquisition, execution, redistribution,
commercial title or complete scan coverage.

## Shared mandatory development-tool source profile

Only the newly authored, copyrightable original expression owned by Efstratios
Mitridis in the shared mandatory development-tool provenance profile, pure route
intent helper, its synthetic test and shared source-intent workflow is designated under the existing
owner-original Flitz noncommercial terms, to the extent the project owner holds
the applicable rights. Existing historical grants, adapted prompt notices,
third-party licenses, trademarks, model, source and binary rights, external tool
terms and actual source/runtime receipts remain unchanged. The profile is
development-only, source provenance and mandatory routing intent; it neither
installs nor invokes any development tool (the workflow checks out the admitted
revision and runs only the fixed source controls), authorizes distribution or
paid APIs, proves an
actual tool qualification, nor changes or removes any existing security scanner,
Store gate, product component or commercial eligibility condition.

### Original bounded compression research and synthetic portable fixtures

Only the copyrightable original expression owned by Efstratios Mitridis in
`src/clean_pair_residual_research.hpp`, `src/clean_shift_edit_research.hpp`,
`src/clean_shift_edit_envelope.hpp`, `tests/clean_shift_edit_research_oracle.hpp`,
`tests/test_clean_pair_residual_research.cpp`,
`tests/test_clean_shift_edit_research.cpp`, and
`tests/test_clean_shift_edit_envelope.cpp`, and the corresponding newly
authored standalone research test registration in
`tests/clean_generation/CMakeLists.txt`, is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt` only to the extent that he holds the
applicable rights. Earlier original-code terms, third-party grants, notices,
runtime dependencies, retained historical formats and independently held
material are unchanged. The private comparison driver and corpus are not
included. No legal title, redistribution right, released default, native
filesystem, physical durability, installation, signing, commercial
permission or Microsoft Store certification follows from this research.

### Original standalone clean-product generated-build observation

Only the copyrightable original expression owned by Efstratios Mitridis in
`tools/ci/flitz_clean_product_cmake_observation.py` and
`tools/ci/test_flitz_clean_product_cmake_observation.py`, and the corresponding
newly authored source-only verification hook in
`.github/workflows/flitz-security-coverage-receipt.yml`, is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt` only to the extent that he holds the
applicable rights. The prior clean-product and legacy grants and third-party
notices remain unchanged. No CMake, CTest, LLVM, Python, compiler, stock tool,
operating-system or other third-party code or binary is relicensed, acquired or
distributed by these inert checks, and no release, native operation,
installation, signing, commercial permission or Microsoft Store eligibility is
established.

The original isolated committed-vault read-only snapshot facade in
`src/clean_committed_readonly_snapshot.hpp` and its original bounded portable
fixture `tests/test_clean_committed_readonly_snapshot.cpp`, together with the
corresponding original standalone test target and material-enrollment source
additions, are covered by the same Flitz original-code terms only to the
extent authored and licensable by the Flitz copyright holder. This does not
relicense Windows APIs, stock compilers or SDKs, libraries, dependencies,
independently held data or previously licensed content. All applicable prior
notices, grants and obligations remain unchanged. The portable engineering
fixture is not a release, commercial permission, packaged product, physical
durability proof, Microsoft Store certification or vendor redistribution grant.

### Shared Store entitlement readiness provenance

The existing FlitzRAM engineering document from commit `473c34c10278e45281c9fa51f8690c49267f099fa87b8eabe720dc70fded2947` is shared without changing its prior grants or citations.

### Shared Store entitlement readiness plan

The newly authored original text in `docs/STORE_ENTITLEMENT_READINESS.md` is subject to the applicable owner-original source terms only to the extent those rights are held. The cited Microsoft platform documentation and API identifiers are references, not imported implementation or a redistributed licence grant. This scope notice does not change any earlier grant or third-party terms and does not create a retail customer licence, Store catalogue, submission, sale, entitlement, or authorization to perform any of those actions.

### Shared Store engineering index and formatting preservation

Only the newly authored copyrightable original link-section expression owned by Efstratios Mitridis in `docs/README.md` is subject to the applicable owner-original source terms, to the extent those rights are held. The formatting-only changes to the existing shared feature-admission controls preserve their earlier notices, provenance and independently applicable grants. No third-party terms, customer licence, product entitlement, commercial or binary rights, eligibility, purchase, distribution, submission or release authority is changed.

The original maintained synthetic private committed-snapshot relay parser in
`tools/ci/flitz_cfapi_native_snapshot_receipt.ps1` and its original dormant
fixed hosted source-only qualification workflow
`.github/workflows/p0-cfapi-snapshot-relay-pure.yml` are covered by the same Flitz
original-code terms only to the extent authored and licensable by the Flitz
copyright holder. The prior PERSIST parser and all applicable prior notices,
grants and obligations remain unchanged. This does not relicense PowerShell,
Windows APIs, stock engine/runtime files, compilers, SDKs, libraries, dependencies,
independently held data or previously licensed content. The fixed synthetic
receipt grammar is not a native filesystem operation, full runtime qualification,
release, commercial permission, packaged product, physical-durability proof,
Microsoft Store certification or vendor redistribution grant.

The newly authored original native committed-snapshot observation interface
in `src/clean_native_committed_snapshot.hpp`, original private journal-token
grammar in `src/clean_snapshot_journal_token.hpp`, and corresponding original
changes in `src/clean_native_persistent_vault.cpp`,
`tools/ci/flitz_cfapi_native_vault.ps1`,
`tools/ci/flitz_cfapi_native_persistent_receipt.ps1`,
`tools/ci/flitz_cfapi_native_ordinary_bootstrap.ps1` and
`.github/workflows/flitz-clean-native-continuations.yml` are covered by the same
Flitz original-code terms only to the extent authored and licensable by the
Flitz copyright holder. All earlier rights and notices remain unchanged; no
Windows API, SDK, stock tool, library, dependency, supplier binary,
independently held data or previously licensed content is relicensed. This
fixed old-path synthetic engineering regression is not product or native
snapshot qualification, commercial permission, Store certification or vendor
redistribution authority.

The newly authored original portable cancellation-owner model in
`src/clean_native_cancel_model.hpp`, its independent synthetic directed tests in
`tests/test_clean_native_cancel_model.cpp`, and the corresponding standalone
opt-in test registration in `tests/clean_generation/CMakeLists.txt` are covered
by the same Flitz original-code terms only to the extent authored and licensable
by the Flitz copyright holder. All earlier rights and notices remain unchanged;
no Windows API, SDK, stock tool, library, dependency, supplier binary,
independently held data or previously licensed content is relicensed. This
portable engineering model and test result is not native execution or product
qualification, commercial permission, Store certification or vendor
redistribution authority.

The original dedicated synthetic committed-snapshot continuation source paths
`.github/workflows/p0-cfapi-snapshot-combined-native.yml`, `tests/test_clean_native_committed_snapshot.cpp`, `tests/test_clean_native_snapshot_journal_producer.cpp`, `tools/ci/flitz_cfapi_native_snapshot_combined_bootstrap.ps1`, `tools/ci/flitz_cfapi_native_snapshot_combined_driver.ps1`, `tools/ci/flitz_cfapi_native_snapshot_combined_host.ps1`, `tools/ci/flitz_cfapi_native_snapshot_combined_vault.ps1` are subject to the same Flitz original-code terms only to the extent authored and licensable by the Flitz copyright holder. This does not relicense any existing Windows API, stock compiler, SDK, library, external action, runtime, third-party material, independently held data or previously licensed content. Preserve every applicable prior notice, grant and obligation. Dormant synthetic source enrollment and a portable inert receipt are not native, independent-volume, Store certification, vendor redistribution or commercial-title authority.

### Shared typed Store license observation provenance controls

Only the newly authored copyrightable original expression owned by Efstratios Mitridis in the exact typed observation and directed synthetic control changes to `include/flitz/commerce/store_entitlement_gate.hpp`, `tests/store_entitlement_gate_tests.cpp` and `tests/store_feature_policy_tests.cpp` is subject to the applicable owner-original source terms, to the extent those rights are held. Previously authored expression, notices, provenance and independently applicable grants remain unchanged. The typed controls distinguish observation origin, freshness and stale callbacks from purchase-completion signals and preserve ordinary and safe-retirement operations. No actual Store provider, customer licence, catalogue, offline retail policy, independent freshness evidence, eligibility, commercial or binary rights, purchase, distribution, submission or release authority is established or changed.

### Shared provider-owner lifecycle and standalone correctness controls

Only newly authored copyrightable original expression owned by Efstratios Mitridis in the exact portable provider-owner model and synthetic tests `include/flitz/commerce/store_provider_owner_model.hpp` and `tests/store_provider_owner_model_tests.cpp`, the additional independent third correctness target and accompanying original documentation in `tests/commerce/CMakeLists.txt`, `tests/commerce/README.md` and `docs/STORE_ENTITLEMENT_READINESS.md`, including the typed observation and historical stock-evidence clarification, is subject to the applicable owner-original source terms, to the extent those rights are held. Previously authored expression, citations, notices, provenance and independently applicable grants remain unchanged. The CMake thread target is a test-only build dependency; no ownership of CMake, compiler or platform components is asserted. Synthetic callback and policy controls do not establish an actual Store provider, user licence, purchase, independent freshness evidence, offline retail terms, commercial binary rights, eligibility, distribution, submission or release authority.

## Original measured driver-evidence development documentation

`docs/STORE_ZERO_FEE_DRIVER_EVIDENCE.md` is newly authored evidence and
planning documentation shared by FlitzFS and FlitzRAM. The
applicable owner-original designation covers only original expression
controlled by its copyright holder. Publisher names, identifiers,
measurements and primary-reference links do not change the terms of any
third-party component or earlier grant. No external driver software is
included, adopted or approved for distribution by this documentation.

## Original read-only caller-token metadata diagnostic development source

The original fixed read-only diagnostic in `tests/test_cfapi_caller_token_metadata.cpp`
and its exact dormant hosted source paths
`.github/workflows/p0-cfapi-caller-token-metadata.yml`,
`tools/ci/flitz_cfapi_caller_token_bootstrap.ps1`,
`tools/ci/flitz_cfapi_caller_token_driver.ps1`,
`tools/ci/flitz_cfapi_caller_token_host.ps1`,
`tools/ci/flitz_cfapi_caller_token_receipt.ps1` and
`tools/ci/flitz_cfapi_caller_token_vault.ps1` are subject to the applicable
owner-original terms only to the extent original expression is authored and
licensable by the Flitz copyright holder. All earlier rights and notices
remain unchanged. No Windows API, SDK, stock tool, runtime, third-party
material, external action or independently held content is relicensed.
The diagnostic is designed to observe a bounded caller-token shape without
explicit token creation, impersonation, account changes or owner data. It
does not establish an ordinary-account provenance, a local-drive alias
admission, a CFAPI action, independent volume, native execution, product
qualification, Store certification, commercial permission or redistribution
authority.

### Original isolated Windows clean-file development executable

Only the newly authored copyrightable original expression owned by Efstratios Mitridis in `clean_product/windows_file_cli.cpp` and the additional explicit default-off Windows target in `clean_product/CMakeLists.txt` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The retained original clean-generation, framed-prefix, recovery and static-core source grants, earlier history, third-party notices and independently applicable terms remain unchanged. The source declares a bounded Win32 create/inspect/restore development route for Windows 11 24H2 or later without legacy application, WinFSP or driver linkage. No native build, execution, physical durability, mounted filesystem, commercial or binary rights, supported-API or WACK result, customer entitlement, installation, distribution, release or Microsoft Store submission is established by this source enrollment. No ownership or adoption of Windows SDK, compiler or runtime components is asserted.

### Original protected clean Windows CLI compile-only qualification source

Only the newly authored copyrightable original expression owned by Efstratios Mitridis in `.github/workflows/flitz-clean-win32-compile-only.yml` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The retained original CFAPI development helper lineage, its prior grants and notices, and the independently applicable terms of all prior source and third-party components remain unchanged. The separate one-event development workflow has a dormant parent gate and a fixed stock compiler and SDK role profile; it does not link, run or distribute the clean product executable, install a tool, or establish platform SDK/runtime redistribution rights. Source enrollment alone does not establish a native build, caller identity, physical durability, mounted filesystem, commercial permission, WACK, release or Microsoft Store eligibility or submission.

### Original isolated native cancellation fixture development source

Only the newly authored copyrightable original expression owned by
Efstratios Mitridis in `src/clean_native_cancel_fixture_protocol.hpp`,
`src/clean_native_cancel_fixture_win32.hpp`,
`tests/test_clean_native_cancel_fixture_protocol.cpp`,
`tests/test_clean_native_cancel_fixture_win32.cpp`, and the added explicit
default-off development options in `tests/clean_generation/CMakeLists.txt`
is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent
he holds the applicable rights. The retained original cancellation model,
persistent-vault and standalone transport grants, earlier history, and
independently applicable third-party notices and terms remain unchanged.
The source describes a bounded synthetic cancellation protocol and a separate
private-root read-only Win32 fixture. No Windows API, SDK, stock compiler,
runtime or third-party component is relicensed, adopted or approved for
distribution. Source enrollment alone does not establish a native build or
execution, cancellation completion, physical durability, mounted filesystem,
commercial or binary rights, supported-API or WACK result, customer
entitlement, installation, release or Microsoft Store eligibility or submission.

### Original common completed-producer automatic SARIF projection source

Only the original copyrightable expression owned by Efstratios Mitridis in the exact files `tools/ci/flitz_completed_producer_projection.py` and `tools/ci/test_flitz_completed_producer_projection.py` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The separately qualified original common projection source and tests at `tools/ci/flitz_automatic_scoped_sarif.py` and `tools/ci/test_flitz_automatic_scoped_sarif.py` are likewise designated only as to the original expression he owns and may license; their established source lineage, prior grants and independently applicable terms remain intact. This designation does not cover third-party works or portions, SARIF/Git specifications, Python, analyzer, compiler, formatter, runner, uploader, SDK or runtime software, nor does it establish title or commercial redistribution rights. Source enrollment is inert: exact fixed synthetic unit, path, command, report, native-object, rights-scope and count checks do not run a scanner, upload a result, qualify tool acquisition, establish current configured/native graph coverage or enable a historical workflow. Whole-repository analysis, any new supplier, and automatic upload remain separately qualified.

### Original fixed read-only clean Windows /MD link stock metadata workflow

Only the original copyrightable expression owned by Efstratios Mitridis in the exact file `.github/workflows/flitz-clean-win32-link-stock-metadata.yml` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. Earlier grants, source lineage and independently applicable terms remain intact. This designation does not cover Microsoft, GitHub, stock PowerShell, SDK, compiler, linker, import-library or runtime software, PE/COFF specifications or any third-party expression. Dormant source enrollment does not acquire or execute a tool, inspect stock archives, link an executable, establish commercial or binary rights, authorize installation or redistribution, prove Windows native execution or Microsoft Store eligibility, or rearm any previous workflow. A separately authorized one-event read-only bounded stock observation is required before an exact link route can be considered.

### Original current private full-configured Clang coverage control additions

Only the newly authored original copyrightable expression owned by Efstratios Mitridis in the exact files `tools/ci/flitz_full_configured_sarif.py`, `tools/ci/test_flitz_full_configured_sarif.py`, `tools/ci/clang_fs_l0_analyzer.py`, `tools/ci/test_clang_fs_l0_analyzer.py`, `tools/ci/test_clang_public_push_gate.py`, and `.github/workflows/clang-fs-l0-configuration.yml` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The historical complete-configured profiles, original source lineage, prior grants and separately applicable terms remain intact. This designation does not cover third-party works or portions, LLVM, compilers, SDKs, runner services, Git/SARIF specifications, reports, source evidence or other tools, and does not establish title or commercial redistribution rights. Source enrollment is dormant: the current private eight-shard profile and synthetic receipt/geometry controls do not establish current analyzer results, whole-repository coverage, independently proved source rights or operating-system containment. The new private merge has no upload admission or security-events write permission; existing automatic and historical upload authorities are separate and unchanged.

### Original fixed clean Windows CLI compile-and-link-only source

Only the original copyrightable expression owned by Efstratios Mitridis in the exact files `tools/ci/flitz_clean_win32_link_only.ps1` and `.github/workflows/flitz-clean-win32-link-only.yml` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. Earlier grants, source lineage and independently applicable terms remain intact. This designation does not cover Microsoft, GitHub, stock PowerShell, SDK, compiler, linker, import-library or runtime software, PE/COFF specifications, or any third-party expression. The separately observed fixed same-image stock metadata establishes only bounded archive layout and held digest observations, not publisher, symbol-directory, loader, redistribution or commercial rights. Dormant source enrollment does not acquire or execute tools, compile or link a program, execute an image, authorize installation or redistribution, prove standard-user Windows native execution or Microsoft Store eligibility, or rearm any previous workflow. The exact one-event compile-and-link-only route and subsequent executable custody, standard-caller admission and package qualification are separate gates.

### Original advisory heavy workflow trigger shadow development source

Only the newly authored copyrightable original expression owned by Efstratios Mitridis in the exact files `tools/ci/flitz_fs_heavy_trigger_shadow.py`, `tools/ci/flitz_fs_heavy_trigger_shadow_probe.py`, `tools/ci/test_flitz_fs_heavy_trigger_shadow.py`, `tools/ci/test_flitz_fs_heavy_trigger_shadow_probe.py`, and the additional advisory observer step in `.github/workflows/source-evidence.yml`, is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. Earlier source lineage, prior grants and independently applicable terms remain intact. This designation does not cover Git, GitHub Actions, Python, compiler, analyzer, formatter, runner, SDK or runtime software, historical source or measured reports, specifications, or any third-party expression. The original source-only shadow always preserves all heavy and required workflow execution; an exact candidate advisory receipt is not a skip authorization, current native evidence, historically inherited actual, full runtime dependency closure, analysis/upload or product/Store qualification. Existing source evidence, automatic scoped SARIF, security and native receipt authority remain separately applicable.

### Original fixed P1 runtime ownership and directory-roster development models

Only the newly authored copyrightable original expression owned by Efstratios Mitridis in the exact files `clean_product/p1_fixed18_owner_model.hpp`, `clean_product/p1_fixed18_owner_model_tests.cpp`, `clean_product/directory_roster_model.hpp`, `clean_product/directory_roster_model_tests.cpp`, and the corresponding explicit default-off portable development targets in `clean_product/CMakeLists.txt` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The narrow sticky-unknown retirement correction in `clean_product/windows_file_cli.cpp` is subject to the same existing owner-original designation only for copyrightable expression he owns. Earlier source lineage, grants and independently applicable terms remain intact. The portable models and directed synthetic controls do not establish native directory enumeration, retained Windows object identity, standard-caller admission, physical write durability, mounted filesystem or execution of the corrected Windows CLI. The separate prior clean CLI compile-and-link-only evidence remains limited to its exact earlier source and stock; it is not inherited as native evidence for changed source. No Windows API, SDK, compiler, runtime, Microsoft Store service or third-party expression is relicensed, adopted or approved for distribution. No commercial or binary rights, installation, release, packaging, WACK or Store eligibility or submission is established by this source enrollment.

### Shared original common CPU block V1 research source (existing grants retained)

The following exact independently authored source roles are shared from immutable FlitzRAM revision `54cca3e51fc0e81ab2aa7283401d4b864b83269a1442d6c8c503189ade4a986f`. Only original copyrightable expression owned by Efstratios Mitridis is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds and may grant those rights. The prior source lineage, notices and independently applicable grants remain intact; this designation does not revoke or narrow historical rights or relicense third-party material.

- `research/common_cpu_block/block_codec_v1.cpp`
- `research/common_cpu_block/block_codec_v1.hpp`
- `research/common_cpu_block/block_codec_v1_fast_nomatch.hpp`
- `research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp`
- `research/common_cpu_block/block_codec_v1_public_consumer.cpp`
- `research/common_cpu_block/block_codec_v1_test_fixtures.hpp`
- `research/common_cpu_block/block_codec_v1_tests.cpp`
- `research/common_cpu_block/block_codec_v1_wire.hpp`
- `research/decimal_lane/adaptive_context/adaptive_context_frame.hpp`
- `research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp`
- `research/decimal_lane/adaptive_context/adaptive_context_reference.hpp`
- `research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp`
- `research/decimal_lane/context_rank/context_rank_frame.hpp`
- `research/decimal_lane/context_rank/context_rank_frame_oracle.hpp`
- `research/decimal_lane/context_rank/context_rank_oracle.hpp`
- `research/decimal_lane/context_rank/context_rank_reference.hpp`
- `research/decimal_lane/context_rank/cr_jl_oracle.hpp`
- `research/decimal_lane/context_rank/cr_jl_reference.hpp`
- `research/decimal_lane/context_rank/cr_jl_types.hpp`
- `research/decimal_lane/context_rank/cr_joint_literal_frame.hpp`
- `research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp`
- `research/decimal_lane/context_rank/cr_joint_residual_frame.hpp`
- `research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp`
- `research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp`
- `research/decimal_lane/context_rank/cr_joint_residual_reference.hpp`
- `research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp`
- `research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp`
- `research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp`
- `research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp`
- `research/decimal_lane/context_rank/cr_joint_tail_frame.hpp`
- `research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp`
- `research/decimal_lane/context_rank/cr_jt_oracle.hpp`
- `research/decimal_lane/context_rank/cr_jt_reference.hpp`
- `research/decimal_lane/context_rank/cr_jt_types.hpp`
- `research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp`
- `research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp`
- `research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp`

The newly authored standalone research-only CMake and README adaptation in `research/common_cpu_block/CMakeLists.txt` and `research/common_cpu_block/README.md` is subject to the same owner-original conditional terms. The forced exact clean compatibility profile selects no historical external application donor or third-party implementation. Standard libraries, compiler, linker, archive tools, SDK, platform, external tools, generated or supplier material and any other independent terms are outside this source scope. The shared source, explicit default-off correctness-only graph and exact role pins are not commercial binary title, current native execution, product/default integration, GPU or physical-memory proof, runtime/driver qualification, retail readiness or Store release/submission authority.

### Original common Store WACK stock/session preflight source

Only the original copyrightable expression owned by Efstratios Mitridis in the exact files `tools/ci/flitz_store_wack_preflight.py`, `tools/ci/test_flitz_store_wack_preflight.py`, `tools/ci/flitz_store_wack_metadata.ps1` and `docs/STORE_WACK_READINESS.md` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. Established source lineage, prior grants and independently applicable terms remain intact. This designation does not cover third-party works or portions, Microsoft documentation, Windows APIs, SDK or WACK binaries, PowerShell, Python, compiler, formatter, runner or runtime software, nor does it establish title or commercial redistribution rights. Source enrollment is inert: the fixed read-only stock/session metadata observer requires an explicit metadata-only request and the separate closed-value preflight grants no authority. No WACK invocation, package installation, system setting change, signing, Store submission or clean-image dependency qualification is enabled by this source.

### Original isolated fixed16 page grouping research source

Only the original copyrightable expression owned by Efstratios Mitridis in the exact files `research/fs_page_grouping/fixed16_grouping_r0.hpp`, `research/fs_page_grouping/fixed16_grouping_r0_tests.cpp`, `research/fs_page_grouping/CMakeLists.txt` and `research/fs_page_grouping/README.md` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable rights. The prior source lineage, historical grants, notices and independently applicable terms remain intact. The linked original common CPU block V1 source roles remain unchanged under their established conditional terms; this designation does not extend to third-party works, standard libraries, compilers, SDKs, tools, runtimes, platform APIs, publications or external corpora. The isolated default-off graph is synthetic correctness research only, not a product format, default dispatch, physical allocation or durability, native mounted filesystem, commercial binary title, packaging, distribution, driver, signing or Store authority.

### Shared workflow YAML security audit

The original Flitz workflow `.github/workflows/flitz-workflow-security.yml` and its
original admission and synthetic-test sources `tools/ci/flitz_zizmor_scope.py`
and `tools/ci/test_flitz_zizmor_scope.py` are covered by the same conditional
first-party Flitz terms as the other original project files, to the extent
that the contributors own the necessary rights. This statement does not
replace or expand any third-party grant or claim ownership of supplier code.

The unchanged `.github/requirements/requirements-zizmor-linux.txt` is the
shared pinned supplier requirement used by original Flitz CI. zizmor 1.33.1
is developed independently and licensed under its upstream MIT license:
<https://github.com/zizmorcore/zizmor/blob/v1.33.1/LICENSE>. The workflow
admits only the pinned public Linux x86-64 wheel and retains its exact MIT
notice in the wheel; the installed executable must match the admitted wheel
member before the isolated hosted workflow audit. No zizmor source, executable,
wheel, dependencies, or notices are incorporated into a Flitz product or
redistributed by this enrollment. The exact upstream grants remain intact.

The workflow uses the public-repository GitHub code-scanning upload action
only to publish the scanner's unchanged, admitted workflow-YAML SARIF.
It does not run CodeQL, suppress or dismiss findings, or assert whole-product
coverage. Hosted tool execution, publisher acceptance and actual scan coverage
are independently evidenced; source enrollment alone is not that evidence.

### Original private P1 READY/GO test-only qualification

The original test-only sources

- `clean_product/p1_ready_go_fixture_paths.hpp`,
- `clean_product/p1_ready_go_fixture_paths_tests.cpp`,
- `clean_product/p1_ready_go_native_token.hpp`, and
- `clean_product/windows_file_cli_ready_go_test.cpp`,

together with the distinct dormant workflow
`.github/workflows/flitz-clean-win32-ready-go-compile-only.yml`,
are subject to the same conditional first-party Flitz terms as the other
original project files, to the extent that their contributors own the
necessary rights. This enrollment does not incorporate or authorize
redistribution of Microsoft SDK, compiler, runtime, or other supplier code.

The private entry adapter is a separate test-only compile profile. Its
original product source donor remains unchanged; the new roles are not a
CMake/default product target. The prospective carrier admits only compilation
of its two fixed translation units and owned object metadata; no link,
candidate execution, token or account change, mounted drive, driver,
installation, package, or Store certification is claimed or authorized by
this source enrollment. Genuine standard-caller and loader authority remain
separate. Existing third-party grants remain intact.

### Original common CMake lint developer verification route

Only the newly authored copyrightable original expression owned by Efstratios Mitridis in the exact source `tools/ci/flitz_cmake_lint_route.py`, `tools/ci/test_flitz_cmake_lint_route.py`, and `.github/workflows/flitz-cmake-lint.yml` is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent he holds the applicable rights. The hash-only `.github/requirements/requirements-cmake-lint-linux.txt` records the separately licensed cmakelang 0.6.13 GPLv3 development tool and six 1.17.0 MIT dependency, not a relicensing, incorporation, supplier redistribution or commercial product grant. Their original notices, all earlier source attribution, independent grants, tool and service terms, and third-party rights remain unchanged. The source route uses explicit default lint configuration and an immutable tracked source roster, with conservative full scope when a push base cannot be proved; no new finding suppression or removal of existing developer tooling is authorized. Dormant source enrollment is not actual linter installation or execution, source style qualification, whole-repository security or native build coverage, product or Store qualification, signing, release, commercial distribution, or paid service authority. A later exact standard public hosted qualification must be authorized separately.

### Original private P1 parent/capture compile-only qualification

The original test-only sources

- `clean_product/p1_ready_go_capture_lifecycle.hpp`;
- `clean_product/p1_ready_go_capture_lifecycle_tests.cpp`;
- `clean_product/p1_ready_go_capture_pipe_shape.hpp`;
- `clean_product/p1_ready_go_capture_pipe_shape_tests.cpp`;
- `clean_product/p1_ready_go_parent_contract.hpp`;
- `clean_product/p1_ready_go_parent_contract_tests.cpp`;
- `clean_product/p1_ready_go_parent_native_capture.hpp`;
- `clean_product/p1_ready_go_parent_native_capture_compile_only.cpp`;
- `clean_product/p1_ready_go_parent_native_launch.hpp`;
- `clean_product/p1_ready_go_parent_native_launch_compile_only.cpp`;

and distinct dormant workflow
`.github/workflows/flitz-clean-win32-parent-capture-compile-only.yml`
are separately scoped first-party qualification material under the existing
Flitz owner-authorization terms. Their exact potential-TU/header enrollment does
not include any default product, root CMake graph, runtime launch or READY/GO
approval. The hosted compile-only carrier can qualify only its exact first-party
objects under the separately evidenced tool/source/custody gates. The three
portable fixtures do not prove any Windows token, native pipe, process creation,
link, mount, driver, product execution, package, Store or zero-fee route.
No vendor SDK/tool/runtime bytes, third-party work or redistribution/signing
rights are conveyed or relicensed; all existing third-party terms remain.

### Original clean-file UI integration qualification

The original presenter and integrated core fixture sources

- `clean_product/p1_clean_file_ui_presenter.hpp`;
- `clean_product/p1_clean_file_ui_presenter_tests.cpp`.

and the exact default-disabled standalone clean CMake test target are
first-party qualification material under the existing Flitz owner-authorization
terms. The fixture verifies original clean core bundle creation, explicit
expected-commit verification and no-replace memory restoration, including
refusals and unknown retirement. It neither launches a native GUI nor reads or
writes a host file, and does not qualify a mounted volume, driver, runtime token,
physical durability, MSIX, Store package, signer or zero-fee distribution route.
No third-party stock/tool/runtime bytes or rights are acquired or relicensed.
Existing legacy application history and third-party terms remain unchanged.

### Original clean-file UI typed CLI receipt bridge

The exact original paths:

- `clean_product/p1_clean_file_ui_cli_receipt.hpp`;
- `clean_product/p1_clean_file_ui_cli_receipt_tests.cpp`.

and the explicit independent default-disabled standalone receipt-bridge test
target are first-party qualification material under the existing Flitz owner-
authorization terms. The fixture verifies bounded typed CLI stream grammar,
external expected-commit comparison, stale ticket refusal and sticky unknown
receipt fencing using invented stream bytes and supplied custody premises. It
does not execute the CLI or any child process, verify physical publication,
residual output, durability, a native caller token, a mounted volume, driver,
GUI toolkit, MSIX, Store package, signer or zero-fee distribution route. No
third-party stock/tool/runtime bytes or rights are acquired or relicensed.
Existing legacy application history and third-party terms remain unchanged.

### Original fixed16 immutable frame reuse research source

Only the original copyrightable expression owned by Efstratios Mitridis in
the exact files `research/fs_page_grouping/fixed16_cow_reuse_r0.hpp` and
`research/fs_page_grouping/fixed16_cow_reuse_r0_tests.cpp`, plus the exact optional COW test
addition to `research/fs_page_grouping/CMakeLists.txt`, is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable
rights. Prior fixed16 and common block source terms, third-party notices,
rights and grants remain unchanged. The synthetic fixture compares complete
modeled retained-generation, write, cold-read and external index costs, and
reassembles exact original bodies. No external corpus, supplier code or tool
rights are acquired or relicensed. This default-disabled research target
does not implement a storage format, publication, reclamation, persistence,
physical allocation, native local drive, product dispatch, commercial binary
title, packaging, distribution, driver, signing or Store authority.

### Original P1 borrow-aware known-no-child source

Only the original copyrightable expression of Stratos Mitridis in the exact
new files listed below, the two conditional friend additions to
`clean_product/p1_ready_go_parent_native_capture.hpp`, the standalone
default-disabled portable test addition to `clean_product/CMakeLists.txt`,
and the new exact compile-only workflow is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable
rights. Prior owner-model and capture source terms, third-party notices,
rights and grants remain unchanged.

- `clean_product/p1_ready_go_borrow_aware_parent_owners.hpp`
- `clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp`
- `clean_product/p1_ready_go_capture_owner_join.hpp`
- `clean_product/p1_ready_go_capture_owner_join_tests.cpp`
- `clean_product/p1_ready_go_native_borrow_no_child_controller.hpp`
- `clean_product/p1_ready_go_native_borrow_no_child_controller_compile_only.cpp`
- `clean_product/p1_ready_go_native_borrow_parent_preparation.hpp`
- `clean_product/p1_ready_go_no_child_retirement.hpp`
- `clean_product/p1_ready_go_no_child_retirement_tests.cpp`
- `.github/workflows/flitz-clean-win32-borrow-no-child-compile-only.yml`

The three portable fixtures operate on original inert state models only. The
separate native-shaped compilation source is test-only and does not authorize
native execution, child creation, GO, token or account changes, live pipe or
file access, product dispatch, Windows mount, driver, installation, signing,
distribution, commercial binary title or Microsoft Store acceptance. No
external code, data, tool, SDK or supplier rights are acquired or relicensed.

### Original clean-file UI independent confirmation source

The original bounded independent file-confirmation model and its portable
fixture below are first-party FlitzFS development expression, subject to the
project's existing commercial-use terms to the extent the project owner holds
the applicable rights. The small additive exact retained-ticket observer in
the already governed CLI receipt bridge is also original new expression;
nothing in this addition replaces any earlier grant, attribution, or
third-party notice. Existing core, recovery, classifier and rights boundaries
remain unchanged.

- `clean_product/p1_clean_file_ui_independent_confirmation.hpp`
- `clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp`
- Additive retained-ticket observer in `clean_product/p1_clean_file_ui_cli_receipt.hpp`
- Explicit default-OFF standalone fixture enrollment and exact development
  source-custody policy/test receipts for the above.

The source is a model of independent before/after ownership, exact ticket
and data confirmation using an existing clean-file core. It neither claims
native file publication or durability, nor authorizes process launch, cleanup,
retry, overwriting existing files, mounted volumes, kernel drivers, a Store
package, payment, or Store certification.

### Original shared Python Ruff route and synthetic controls

Only the newly authored copyrightable original expression owned by Efstratios Mitridis in the exact
`tools/ci/flitz_ruff_route.py`, `tools/ci/test_flitz_ruff_route.py` and
`.github/workflows/flitz-ruff.yml` paths is designated under the existing
`LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent he holds the applicable rights.
The identical existing `.ruff.toml` policy retains its prior attribution, grants and
applicable terms when used by the shared route. The hash-only
`.github/requirements/requirements-ruff-linux.txt` records separately licensed Ruff 0.17.8
publisher artifact metadata, not a relicensing, incorporation or redistribution of Ruff.
Ruff's upstream MIT license and retained contributor and other applicable notices remain independent:
<https://github.com/astral-sh/ruff/tree/9c57bfb5156c57d704518ceee4fbbc39545a5ace> and
<https://pypi.org/project/ruff/0.17.8/>. All earlier source attribution, independent grants,
third-party rights, tool and service terms remain unaffected.

The source route uses an exact tracked Python roster, a verified push ancestor or conservative full
scope, a fixed baseline for synthetic qualification, and the same explicit policy on all three suites.
No existing development tool is removed and no new finding suppression is authorized. Dormant source
enrollment does not establish supplier acquisition, installation, binary or dependency rights, actual
Ruff execution, source style or whole-repository security qualification, native build or product
qualification, Store, commercial distribution, signing, submission, release or paid service authority.
A later exact public hosted supplier and runtime qualification must be authorized separately.

### Original portable fake publication and independent native-evidence fixtures

The newly authored original expression by Stratos Mitridis in the exact paths
`clean_product/p1_clean_file_ui_fake_native_confirmation.hpp`,
`clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp`,
`clean_product/restore_publication_r0.hpp` and
`clean_product/restore_publication_r0_tests.cpp`, and the corresponding new optional
fixture declarations in `clean_product/CMakeLists.txt`, is designated under the existing
`LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent he holds the applicable rights.
All earlier source attribution, independent grants, third-party rights, tool and service terms
remain unaffected.

These two distinct standalone portable fixtures are explicit default-OFF source research.
Their synthetic evidence models neither perform nor establish actual native publication,
Windows I/O, durability, cleanup, retry, mount or driver authority, commercial distribution,
Store acceptance, signing, release or paid service rights. No previous default, production
dispatch, source grant or supported-system promise is changed.

### Original read-only code scanning count lane

Only the newly authored copyrightable original expression owned by
Efstratios Mitridis in the separately introduced
`.github/workflows/flitz-code-alert-counts.yml`,
`tools/ci/flitz_code_alert_counts.py` and
`tools/ci/test_flitz_code_alert_counts.py` is designated under the existing
`LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent that the
project owner holds the applicable rights. All prior source, attribution,
independently applicable grants, notices, technical standards and interfaces,
third-party material, scanner and tool terms and external service terms
remain unchanged. The separately dormant read-only count lane is limited to
open main-branch code scanning alerts and requires matching repeated alert
identity sets; the observation is not an atomic snapshot. It does not assess
Dependabot alerts, execute scanners, alter analysis scope, suppress, dismiss
or write alerts, publish raw alert detail or credentials, establish repository
security coverage, prove third-party title, or grant commercial distribution,
native or Store qualification, signing, release or fee-free deployment rights.

### Original clean-generation local Cloud Files R0 test-only source

Only newly authored copyrightable original expression owned by Efstratios Mitridis
in the separately introduced
`clean_product/p1_cfapi_local_projection_r0_callback.hpp`,
`clean_product/p1_cfapi_local_projection_r0_compile_only.cpp`,
`clean_product/p1_cfapi_local_projection_r0_fixture.hpp`,
`clean_product/p1_cfapi_local_projection_r0_owners.hpp`, and
`.github/workflows/flitz-clean-cfapi-generation-r0-compile-only.yml` is designated under
the existing `LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent that the
project owner holds the applicable rights. All earlier rights, independently
applicable grants, system interfaces, third-party notices and tools remain
unaffected. This exact unconfigured native-shaped source and ordinary parser
contract do not establish native compilation, provider registration, callback
execution, recovery, local allocation savings, independent-volume semantics,
driver signing, Store approval, commercial distribution, release, or fee-free
deployment. The separate hosted one-role compile-only event is dormant until
explicitly authorized; no default CMake, product build, driver or mount path
is changed.

### Original optional common paid record-lane controls

Only newly authored copyrightable original expression owned by Efstratios
Mitridis in the exact `research/common_cpu_block/owned_paid_record_lane_v1.hpp`,
`research/common_cpu_block/owned_paid_record_lane_v1.cpp` and
`research/common_cpu_block/test_owned_paid_record_lane_v1.cpp` roles, and
corresponding new original opt-in CMake registration, documentation and
source-enrollment changes, is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt`, to the extent he holds the applicable
rights. Existing common V1, no-match, private phrase primitives, provenance,
authors and independent grants remain unchanged. The fixed controls use
invented fixtures without external code, corpus, model, runtime, SDK or
tool binaries. Protected portable checks do not qualify a native Windows
toolchain, GPU/device, product/default, Store or commercial distribution.

### Original portable Store entitlement adapter and clean source shipping relations

Only the newly authored copyrightable original expression owned by
Efstratios Mitridis in the separately introduced
`include/flitz/commerce/store_entitlement_adapter_r0.hpp`,
`tests/store_entitlement_adapter_r0_tests.cpp`,
`tools/ci/flitz_clean_shipping_closure.py` and
`tools/ci/test_flitz_clean_shipping_closure.py`, together with the original
source-observation and test-only enrollment additions in
`tools/ci/flitz_store_preflight_hosted.py`,
`tools/ci/test_flitz_store_preflight_hosted.py`,
`.github/workflows/flitz-store-preflight.yml`,
`tests/commerce/CMakeLists.txt` and `tests/commerce/README.md`, is designated
under the existing `LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the
extent that the project owner holds the applicable rights. The earlier
entitlement, feature-policy, provider-owner, source-provenance, source
preflight, legacy source, notices and independent grants remain
unaffected. The original source relation observes first-party public
development roles; it does not license historical AGPL or third-party
components for a different use or establish exclusive title. The portable
adapter uses invented transport and consent controls, not actual Store
licensing, purchasing or a native provider. No supplier body, compiler
runtime, SDK, driver, product installation, package, signing, Store
submission, commercial release or fee-free deployment is granted.

### Clarification of independently applicable AGPL rights

Nothing in any original-expression designation in this file limits any rights
available under applicable AGPL terms in a covered modified or combined work.
Where AGPL applies, the work as a whole, including these changes, remains
available under those terms. No fee, separate agreement or other restriction
is imposed by these designations on the exercise of rights under the AGPL.
This clarification establishes no separate proprietary shipping entitlement
and preserves independently applicable grants and third-party notices.

### Original optional product-operation admission controls

Only newly authored copyrightable original expression owned by Efstratios
Mitridis in `include/flitz/commerce/store_product_operation_policy_r0.hpp`,
`tests/store_product_operation_policy_r0_tests.cpp`, and the separately new
default-off test registration and explanatory section in
`tests/commerce/CMakeLists.txt` and `tests/commerce/README.md`, is designated
under `LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent he holds the
applicable rights. Earlier source lineage, grants and third-party terms are
unchanged. Nothing in this designation limits any rights available under
applicable AGPL terms in a combined legacy work; where AGPL applies, the
work as a whole, including these changes, remains available under those
terms. No separate proprietary shipping entitlement is established.

The test-only pure policy preserves free existing-data access, recovery, basic
new work and safe already-owned continuation, and models only explicit opt-in
for prospective advanced new work through the existing original injectable
adapter. It does not activate a product feature, grant ownership, implement
Microsoft Store APIs, acquire an entitlement, charge a customer or establish
native runtime, signing, packaging, distribution, legal title or Store
approval. Independently applicable standard-library, compiler, Windows SDK,
Store service and third-party rights remain unaffected.

### Original tracked same-held Cloud Files object/archive relation controls

Only the newly authored copyrightable original expression owned by Efstratios
Mitridis in the exact new
`tools/ci/flitz_clean_cfapi_same_held_archive_relation_r0.ps1` path and
corresponding new original source-only carrier and route/profile fixture
enrollment in the existing development workflow and source qualification tools
is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the
extent that he holds the applicable rights. Earlier source lineage, attribution,
independently applicable grants and third-party terms are unchanged. Where
AGPL applies to a covered modified or combined work, the work as a whole,
including these changes, remains available under its applicable AGPL terms;
this designation imposes no fee or restriction on exercise of those rights and
establishes no separate proprietary shipping entitlement.

The tracked actor and carrier are dormant source qualification controls for
private same-run object and import-archive relation evidence. They incorporate
no SDK, compiler, Windows system library or driver body; all applicable stock,
system-interface, tool and service terms remain independent. Source enrollment
does not authorize stock execution, linking, loading a candidate, provider
registration, a mount, native product functionality, independent-volume
semantics, Store approval, signing, release, commercial distribution or
fee-free deployment. No product/default build path is changed.

### Original pure Cloud Files full link-input neutral controls

Only newly authored copyrightable original expression owned by Efstratios
Mitridis in the exact new
`tools/ci/flitz_clean_cfapi_full_link_input_metadata_r0.ps1`,
`tools/ci/flitz_clean_cfapi_full_link_input_metadata_r0_contract.ps1`,
`tools/ci/testdata/flitz_clean_cfapi_full_link_input_metadata_r0_wire.json`,
`tools/ci/testdata/flitz_clean_cfapi_full_link_input_metadata_r0_graph.json`,
and `.github/workflows/flitz-cfapi-link-input-neutral-r0.yml` paths, and
corresponding new original source-only qualification enrollment, is designated
under `LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent that he
holds those rights. Existing source lineage, attribution, independently
applicable grants and third-party terms are unchanged. Where AGPL applies to
a covered modified or combined work, the work as a whole, including these
changes, remains available under its applicable AGPL terms; this designation
imposes no fee or restriction on exercise of those rights and establishes
no separate proprietary shipping entitlement.

These source-only controls use invented bytes and abstract dependency
records, not SDK, compiler, Windows system library or driver bodies. The
parser performs no candidate execution; a separately guarded pure managed
qualification cannot grant link admission even for complete neutral metadata.
No stock acquisition or execution, compiler, linker, loader, provider,
mount, product runtime, customer data, independent-volume capability,
installation, packaging, signing, Store approval, commercial distribution,
legal title or fee-free deployment is established. No product/default build
path or independently applicable stock, system-interface, tool or service
rights are changed.

### Original caller-token trace refusal diagnostic clarification

Only newly authored copyrightable original expression owned by Efstratios
Mitridis in the narrow trace-refusal diagnostic changes to
`tools/ci/flitz_cfapi_caller_token_vault.ps1`,
`tools/ci/flitz_cfapi_caller_token_bootstrap.ps1`, and the corresponding
original source pin in `.github/workflows/p0-cfapi-caller-token-metadata.yml`
is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the
extent he holds those rights. Prior source lineage, attribution and grants
are unchanged. Where AGPL applies to a covered modified or combined work,
the work as a whole remains available under those terms; no fee or restriction
is imposed on exercise of applicable AGPL rights and no separate proprietary
shipping entitlement is established.

The change records a closed refusal diagnostic only. It does not relax trace
admission, rearm the expired caller-token guard, grant native execution,
authorize linking or loading, collect customer or token contents, establish
alias or independent-volume support, install a driver, or establish legal
title, commercial distribution, Store approval or fee-free deployment.
Independently applicable stock and system-interface rights remain unaffected.

### Original CFAPI class-only link-input census and owned-name controls

Only the newly authored copyrightable original expression owned by Efstratios
Mitridis in the following exact paths is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent that he holds
the applicable rights:

- `tools/ci/flitz_clean_cfapi_full_link_class_census_r0.ps1`
- `tools/ci/flitz_clean_cfapi_full_link_class_census_r0_contract.ps1`
- `tools/ci/testdata/flitz_clean_cfapi_full_link_class_census_r0_fixtures.json`
- `tools/ci/testdata/flitz_clean_cfapi_full_link_class_census_r0_name_class_fixtures.json`
- `.github/workflows/flitz-cfapi-link-class-census-r0.yml`

Earlier source lineage, attribution, independently applicable grants and
third-party notices and terms remain unchanged. Where AGPL applies to a covered
modified or combined work, that work as a whole remains governed by the
applicable AGPL terms; this designation imposes no fee or restriction on
exercise of those rights and establishes no separate proprietary shipping
entitlement.

The tracked source is a dormant, bounded, class-only metadata and invented
fixture control. Its parser and pure tests establish no stock acquisition,
compiler or LINK invocation, candidate execution, provider registration,
loading, device or driver operation, mount, user-data access, commercial
release, legal title, Store approval or fee-free deployment. Independent
publisher, system-interface and third-party terms are unaffected. No upstream
rights, separate service license or link admission is granted.

### Original class-census variable-binding and closed diagnostic correction

The newly authored original expression by Efstratios Mitridis in the exact
variable-binding correction and bounded failure-only diagnostic addition in
the following existing paths is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent that he holds
the applicable rights:

- `tools/ci/flitz_clean_cfapi_full_link_class_census_r0.ps1`
- `.github/workflows/flitz-cfapi-link-class-census-r0.yml`

This designation is limited to the newly authored correction and diagnostic
expression. Earlier source lineage, attribution, independently applicable
grants, fixture bodies and third-party notices and terms remain unchanged.
Where AGPL applies to a covered modified or combined work, that work as a
whole remains governed by the applicable AGPL terms; this designation imposes
no fee or restriction on exercise of those rights and establishes no separate
proprietary shipping entitlement.

The correction retains the bounded class-only metadata and invented fixture
contract. The diagnostic reports only closed typed failure classifications,
not raw names, exception text, paths or source. It grants no stock acquisition,
compiler or LINK invocation, candidate execution, provider registration,
loading, device or driver operation, mount, user-data access, commercial
release, legal title, Store approval, fee-free deployment or link admission.

### Original portable shared-generation failed-completion owner research

The newly authored original expression by Efstratios Mitridis in the following
exact paths, and exclusively the added standalone optional failed-completion
test target block in the existing CMake path, is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent that he holds
the applicable rights:

- `src/clean_cfapi_failed_completion_r0.hpp`
- `tests/test_clean_cfapi_failed_completion_r0.cpp`
- `tests/clean_generation/CMakeLists.txt` (new standalone opt-in block only)

Earlier source lineage, attribution, independently applicable grants and
third-party notices and terms remain unchanged. Where AGPL applies to a covered
modified or combined work, that work as a whole remains governed by the
applicable AGPL terms; this designation imposes no fee or restriction on
exercise of those rights and establishes no separate proprietary shipping
entitlement.

The independent bounded model and tests use only invented portable fixtures.
The standalone test target is explicitly OFF by default and does not change
the existing product, callback, ledger, bridge, root build or native provider
default. Prior strict and sanitizer model tests do not establish native
Windows API behavior, data durability, driver or mount operation, owner data
access, commercial release, legal title, Store approval or fee-free deployment.
Independent publisher, system-interface and third-party terms are unaffected.
No upstream rights or separate service license is granted.

### Original distinct new17 fixture authority and Phase A test-only gateway

The newly authored original expression by Efstratios Mitridis in the following
exact paths, including exclusively the new macro-conditioned gateway additions
in the existing controller and the new standalone optional CMake test block,
is designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent
that he holds the applicable rights:

- `clean_product/p1_ready_go_fixture17_authority_r0.hpp`
- `clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp`
- `clean_product/p1_ready_go_native_borrow_no_child_controller.hpp` (new gateway additions only)
- `clean_product/p1_ready_go_native_borrow_gateway_r0_compile_only.cpp`
- `tests/clean_generation/CMakeLists.txt` (new standalone opt-in new17 block only)
- `tools/ci/flitz_clean_win32_ready_go_gateway_compile_only_r0.ps1`
- `.github/workflows/flitz-clean-win32-ready-go-gateway-compile-only.yml`

Earlier source lineage, attribution, independently applicable grants and
third-party notices and terms remain unchanged. Where AGPL applies to a covered
modified or combined work, that work as a whole remains governed by the
applicable AGPL terms; this designation imposes no fee or restriction on
exercise of those rights and establishes no separate proprietary shipping
entitlement.

The distinct invented new17 fixture authority does not reconstruct the earlier
fixed18 fixture bytes or change their historical authority. The isolated
portable test target is explicitly OFF by default. The native-shaped Phase A
gateway is macro-conditioned and test-only; the new tracked source carrier
performs parser-only admission with a separate dormant compile-only guard.
This establishes no native runtime, token admission, child launch, READY/GO,
loader or LINK, provider registration, owner-data access, device or driver
operation, mount, commercial release, legal title, Store approval or fee-free
deployment. Independent compiler, SDK and system-interface terms and rights
are unaffected; no upstream rights or separate service license is granted.

### Original test-only no-child entry and neutral ordinary COFF root-pair source

The newly authored original expression in the following exact paths is part of the first-party FlitzFS project, subject to the applicable project licensing terms and AGPL-3.0 covered-work rights stated above:

- clean_product/p1_ready_go_native_borrow_gateway_r0_entry_test.cpp
- tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0.ps1
- tools/ci/test_flitz_clean_win32_ready_go_root_pair_coff_r0.ps1
- tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0_fixtures.json
- .github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml

This private engineering cohort adds only a distinct test-only no-child entry, bounded invented ordinary COFF metadata fixtures and neutral source/fixture checking. The entry is not a configured product target. The workflow source contract parses exact tracked source without invocation; its separate pure test is dormant. It neither ships nor executes stock compiler/linker binaries, loads a candidate, creates a filesystem volume or provider, nor authorizes token, child or GO operations. The earlier source-only and compile-only records retain their exact separate scopes. This designation applies only to original expression contributed here; it does not relicense or remove third-party copyrights, notices, Microsoft SDK/runtime terms, AGPL rights or obligations, or infer commercial title, signing, Store approval, or redistribution rights for external components.

### Original bounded new17 two-root compiler-metadata source and neutral fixtures

The newly authored original expression in the following exact paths is part of the first-party FlitzFS project, subject to the applicable project licensing terms and AGPL-3.0 covered-work rights stated above:

- .github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml
- tools/ci/flitz_clean_win32_ready_go_root_pair_metadata_actor_r0.ps1
- tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1
- tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0_fixtures.json
- tools/ci/test_flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1

This private engineering cohort adds exact source custody, invented bounded ordinary AMD64 COFF/directive/owner fixtures, and a separate dormant metadata-only prerequisite for two fresh test-only compiler objects. Neither the existing no-child entry nor the current product target is changed or executed here. The ordinary source contract parses exact tracked source without invocation; both independent pure and compiler metadata guards are dormant. Any future qualified compiler attempt requires separate exact source, stock, owner and event authority, never reuse of prior emitted objects. Header-only archive observations and symbol/directive incidence do not establish link resolution, loading, token, child or GO admission, provider, a filesystem volume, or product/Store acceptance. No stock binaries, runtime libraries, SDK bodies or archive payloads are added. This designation covers only newly contributed original expression; it preserves all earlier source rights, third-party copyrights, notices, Microsoft SDK/runtime terms and applicable AGPL rights and obligations. It confers no external component title, commercial redistribution rights, signing or certification authority, and does not add a fee-bearing dependency.

### Original fixed GitHub read-only transport ownership controls

Only newly authored copyrightable original expression owned by Efstratios
Mitridis in the following existing source and source-contract changes is
designated under `LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent
that he holds the applicable rights. The designation is confined to the new
original changes, not their previously granted bodies:

- `.github/workflows/flitz-code-alert-counts.yml`.
- `tools/ci/flitz_code_alert_counts.py`.
- `tools/ci/test_flitz_code_alert_counts.py`.

The changes harden the fixed GitHub API transport admission before any
request, retaining the exact returned owner through independently checked
TLS, HTTP object and known terminal close-state predicates. Unknown
ownership admits no request successor, retry, fallback or inferred cleanup.
The existing read-only scope, historical observation guards, receipt
schemas, permissions and all prior review records remain intact. The
retained test evidence concerns invented fixed transport and authority
controls; it does not establish a live API request, real token, network
connection or successful dashboard observation. No scanner alert is
dismissed, reapproved or suppressed by this designation.

Earlier source lineage, attribution, independently applicable grants,
historic licences and third-party notices and terms remain unchanged. Where
the AGPL applies to a covered modified or combined work, that work as a
whole, including these changes, remains governed by applicable AGPL terms.
This separate designation adds no fee or restriction to exercise of those
rights and establishes no separate proprietary shipping entitlement. No
ownership or new grant is asserted for system interfaces, network and
TLS implementations, external tools, scanner rules, services, their
notices or licences.

There is no claim of exclusive legal title, redistribution rights, current
security coverage, product release, Store approval, Smart App Control
acceptance, signing or fee-free deployment. Independent runtime, provider,
tool, publisher and service terms and admission remain applicable.

### Original opt-in existing-group foreground overwrite retention

The newly authored original expression by Efstratios Mitridis in the exact
foreground-retention, complete-price projection, replica verification and
bounded regression additions in these existing paths is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent that he holds
the applicable rights:

- `include/flitzfs/native_filesystem.hpp`
- `include/flitzfs/paged_store.hpp`
- `src/paged_store.cpp`
- `src/native_name_index.hpp`
- `src/native_name_index.cpp`
- `src/native_indexed_volume.cpp`
- `tests/test_native_indexed_volume.cpp`
- `CMakeLists.txt` (new bounded test enrollment only)

Earlier source lineage, attribution, independently applicable grants and
third-party notices and terms remain unchanged. Where AGPL applies to a
covered modified or combined work, that work as a whole remains governed by
the applicable AGPL terms; this designation imposes no fee or restriction on
exercise of those rights and establishes no separate proprietary shipping
entitlement.

The engineering option is explicitly disabled by default. It reuses the
existing format-3 group member representation, exact referenced base and
unchanged durable commit fences; it does not migrate or change an existing
on-disk format. The added test uses only invented in-memory image fixtures,
including exact write and flush fault injection, with no external corpus,
physical mount, native provider, device or driver operation, or owner-data
access. Independent publisher and system-interface terms remain unaffected.
No external component rights, commercial release, legal title, Store
approval, signing or fee-free deployment are established.

### Original optional fixed grouped mixed1024 workload

Only the newly authored copyrightable original expression owned by
Efstratios Mitridis in the optional paired model and its narrow build
enrollment listed below is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent that he holds
the applicable rights:

- `tests/test_grouped_mixed1024_continuity_r2.cpp`
- `CMakeLists.txt` (new optional test enrollment only)

The shared first-party logical schedule and existing fixture and core
helpers retain their earlier rights and attribution. All payloads and
expected streams are generated in memory from invented fixed seeds and
independently frozen checks; no raw dataset or external corpus is shipped.
Earlier source lineage, independently applicable grants and third-party
notices and terms remain unchanged. Where the AGPL applies to a covered
modified or combined work, that work as a whole remains governed by the
applicable AGPL terms. This designation adds no fee or restriction to
exercise of those rights and establishes no separate proprietary shipping
entitlement.

The separate developer test is disabled by default and exercises the
existing explicitly selected retention option using matched CPU models.
It is not a physical mount, actual device operation, official storage
benchmark, timing rank, security certification or product activation.
No external component rights, exclusive title, commercial release,
platform approval, signing or fee-free deployment are established.

### Original explicit matched 100,000-file compaction model command

Only the newly authored copyrightable original expression owned by
Efstratios Mitridis in the explicit matched scale-compaction command
addition to `tests/test_native_indexed_volume.cpp` is designated under
`LICENSES/Flitz-Noncommercial-1.0.txt`, solely to the extent that he holds
the applicable rights. The pre-existing test, compaction, ownership,
selector and recovery implementations retain their prior lineage,
attribution, independently applicable grants and third-party notices.
Where AGPL applies to a covered modified or combined work, that work as a
whole remains governed by those terms, with no restriction or fee added
for exercising those rights. No separate proprietary shipping entitlement
is established.

This explicit developer command exercises a fixed invented in-memory image
with the existing verified retirement path; it is not an automatic CTest,
default compaction, physical drive, native provider or official benchmark.
No external component rights, exclusive title, Store approval, signing,
commercial deployment or fee-free deployment are established.

### Forward engineering-source provenance record (31 December 2026)

Commit `ef9803a8bbac8c783cab8c49fefba5d82ababa57` introduced this separate
shared first-party coverage engineering cohort:

- `.github/workflows/flitz-coverage.yml`
- `tools/ci/flitz_coverage_config.json`
- `tools/ci/flitz_coverage_produce.py`
- `tools/ci/flitz_coverage_validate.py`
- `tools/ci/test_flitz_coverage_produce.py`
- `tools/ci/test_flitz_coverage_validate.py`

The source, configuration, validator and synthetic test roles are development
and analysis infrastructure, not a product payload or a dependency grant.
Shared-source provenance and repository-specific configuration lineage remain
separate from any external reporting service or uploader.

This appendix is a forward source-provenance record, not a title or relicensing
assertion. The existing Flitz Noncommercial Source License 1.0 designation is
limited to newly contributed copyrightable original expression, if and only to
the extent the licensor owns and may grant those rights. It does not designate
existing or derived expression under different terms, replace a license, or
revoke, narrow or burden any independently applicable earlier grant. Prior
copies, authorship, notices, rights and obligations remain unchanged.

This record does not extend to standards, interface definitions, generated
facts, comparison data, external actions, compilers, SDKs, runtimes, drivers,
services, their licenses or notices, or separately licensed material. It
establishes no third-party, combined-work, patent, binary redistribution,
commercial-builder, Store certification, signing or release permission.

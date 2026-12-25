# Dependency and alert qualification

Owner requirement: keep dependencies, packages and tools on latest compatible
stable versions and check Dependabot alerts. Builds, research and safe private
user-mode tool/dependency setup use the host under current AGENTS.md. Preserve
system packages/drivers and other applications; no blanket off-host rule applies.
The dated alert/dependency observations below are historical and require a fresh
check before release acceptance.

## 2 December 2026 LLVM pin

The official inventory found LLVM 23.1.7. The Linux pin now matches the
publisher's 1,201,033,408-byte archive and SHA-256. The downloaded archive
passed the repository's bounded provisioner. The extracted compiler and
linker report the commit selected by the publisher's annotated tag.
Seven provisioning guard tests and twelve Clang-built CPU tests passed
locally. An inventory run against the exact published FlitzFS commit
confirmed the current pins, including CMake 4.5.1.
[LLVM 23.1.7](https://github.com/llvm/llvm-project/releases/tag/llvmorg-23.1.7) ·
[Tool qualification](evidence/cloud-llvm-23-1-7-2026-12-02.json)

## 30 November 2026 pin refresh

The dependency inventory passed after updating CocoIndex Code to 0.2.44 and
BLAKE3 to 1.8.8. The CocoIndex wheel uses the release asset's exact SHA-256.
An offline CPU search verified indexed excerpts against the local source.
Within FlitzFS's vendored BLAKE3 set, the release changes the version header.
The C implementation, assembly, license files and known-answer vectors match
the previous release byte for byte. Runtime digest parity passed in Linux.
[CocoIndex release](https://github.com/cocoindex-io/cocoindex-code/releases/tag/v0.2.44) ·
[BLAKE3 release](https://github.com/BLAKE3-team/BLAKE3/releases/tag/1.8.8) ·
[Cloud tool and dependency evidence](evidence/cloud-dependency-validation-2026-11-30.json)

## 21 November 2026 Linux tool refresh

The official inventory check refused staged CMake 4.5.0 and LLVM 23.1.5
because the current Linux releases were newer. The provisioner now pins
CMake 4.5.1 and LLVM 23.1.6 to their published asset sizes and SHA-256 digests.
The CMake digest also matches Kitware's checksum file. The Windows run passed
six provisioning regressions on Python 3.15. The Linux-only extraction
test and actual Linux package execution belong to the native audit job.
[Inventory failure](https://github.com/strmt7/FlitzFS/actions/runs/44890338822) ·
[CMake 4.5.1](https://github.com/Kitware/CMake/releases/tag/v4.5.1) ·
[LLVM 23.1.6](https://github.com/llvm/llvm-project/releases/tag/llvmorg-23.1.6)

## Verified Dependabot result

On 20 November 2026, the authenticated GitHub REST endpoint returned HTTP 200
and zero open alerts with complete cursor pagination. The connector fetch
allowlist declined the alert endpoint, so the read used the existing
authenticated GitHub CLI.
[Executed dependency review](evidence/indexed-reopen-single-pass-audit-2026-11-20.json)

The 17 November review and its initial unsupported `page` request are retained
in the [historical receipt](evidence/repository-review-2026-11-17.json).
The [current overview](REPOSITORY_OVERVIEW.md#previous-dependency-and-alert-check)
records fresh upstream release metadata and distinguishes selected pins from
the older VS-bundled CMake actually used locally. Zero alerts is not a complete
C++ dependency, runtime or security audit. The following UI/API observations
are dated historical evidence.

The owner's authenticated GitHub Security page was inspected directly on
9 November 2026 at https://github.com/strmt7/FlitzFS/security/dependabot.
It showed the default is:open filter, Open (0), Closed (0), and:
There are no open Dependabot alerts for this repository.
Dependency files had been checked five minutes before that inspection.
This is a real UI check, not an inference from an API failure or dependency pin.

The connector rejected the alerts endpoint, and the first hosted workflow token
attempt at f2d749c0e53ad4866de9983ac05fc2229c7e2daa returned HTTP 403.
That limited workflow-token access, not the owner's signed-in UI access.
No extra token or repository secret is required for the completed UI check.
The release-inventory workflow does not claim to query Dependabot. Future alert
checks can use the authenticated Security UI; preserve any service-access
failure rather than claiming it means zero alerts.

## Original 9 November native dependency and Action audit

Official native GitHub release/tag API captures confirmed Zstandard v1.5.7
(f8745da6ff1ad1e7bab384bd1f9d742439278e99), LZ4 v1.11.0
(c72c7c0ec132ad2ce2fe9fad7b0c728d9faee2fc), BLAKE3 1.8.7
(f3149ec5bb5449af877ba20377a11008ff499fa2) and WinFsp v2.1 as latest stable.
Windows/interruption source pins match those identities. Linux distribution
codec packages and toolchains are not thereby proved latest upstream.

The ten existing workflows now pin official checkout v7.0.1, setup-python
v7.1.0 and upload-artifact v7.0.2 to exact release commits, using Node 24.
Historical comparator/reference commits remain immutable evidence, not runtime
dependency update candidates. Do not advance a comparison baseline silently.

The release-inventory workflow captures release/tag identities, installed tool
versions, native response bytes, URL, HTTP status, timestamp and SHA-256 receipts.
Its check covers the explicit pins; it is not a comprehensive vulnerability scan.

## Remaining freshness work

The current hosted toolchain now stages verified CMake 4.4.5, Linux LLVM
23.1.5 and Python 3.15.2. Linux native codec lanes build exact latest reviewed
Zstandard/LZ4 source pins; sanitizer lanes instrument those libraries too.
The corrected release audit passed at e356a4a7b5e35fae836d3380e140b00a9d7e80df.
Portable CPU relocation, raw/codec, sanitizer, Windows callback and offline HIP
checks passed at that commit; mounted qualification is recorded separately.

The reviewed isolated research provider still uses pinned Python 3.13 and a
95-package explicit lock; its current wrapper admits Python 3.13..3.14 only.
Changing that guard requires source/lock compatibility qualification, not a
suppression. Full transitive tooling and broader Windows compiler inventory
remain open. No owner-PC tool is installed or changed.

The shared CocoIndex registration belongs to another repository and must not be
used or altered. This audit reads exact known build/workflow/dependency scopes;
restore an isolated source-bound provider before new broad/fuzzy searches.
Local provider execution is authorized; never change the shared registration.

## Current build-tool/source-codec upgrade

The hosted provisioning implementation and limits are in HOST_INDEPENDENCE.md.
Build qualification now stages official CMake 4.4.5, Linux LLVM 23.1.5 and stable
Python 3.15 in private job locations. Default Linux C/C++ tools come from the
verified LLVM directory; Windows retains its explicitly qualified MSVC target.
Linux codec-enabled/reference/comparison jobs use the exact latest source pins,
including sanitizer-instrumented dependencies in the sanitizer lane.
Official release inventory checks archive version/size/SHA-256 metadata against
the provisioning pins and prints actual installed tool versions.

Inspect executed exact-commit results before calling the migration compatible.
Research-provider Python/locked packages and broader end-user runtime portability
remain open qualification work; old reference commits are intentional immutable
comparison evidence. This upgrade performs no owner-PC installation.

## Isolated semantic-tool qualification

CocoIndex Code 0.2.43 is now qualified off-host with real source-bound searches;
HOSTED_ROUTING.md records the binary-only private CPU environment and source/
model/package receipts. Its released commit and official wheel URL, size and
SHA-256 join the native latest-release audit, using the actual provisioning
constants. The semantic lane uses qualified Python 3.14 because its complete
binary-only package graph was unavailable on 3.15; normal build tooling remains
3.15. This is a development provider, not a filesystem runtime or learning model.
The separate Crawl4AI provider's older locked graph remains an explicit review
item, so this does not claim universal transitive freshness.


## ROCm and HIP selection correction

The installable ROCm distribution controls its included HIP/compiler/library
versions. The legacy HIP repository's latest-release pointer was insufficient
current evidence and must not determine this toolchain independently.
The selected whole-package lock matches current FlitzZip reference source
113ca5f30655f0d373c17d1448e35ce1b69f2819: ROCm 10.1.0, observed HIP
7.16.26385-7da43026e4, observed AMD Clang 24.0.0git. Its download checksum is an
observed official-HTTPS digest, not an independently published AMD checksum.
Fresh official release/install captures and actual package/compiler checks
remain required; a repository lock alone does not prove "latest compatible".


## Driver stable/prerelease inventory correction, 9 November 2026

A native API review of the complete current WinFsp release list found v2.2B5
(13 October 2026) beyond releases/latest's v2.1. Its official notes list multiple
security/deadlock fixes. Select it as an explicit disposable-VM DEVELOPMENT
candidate, not a stable product release or owner installation. Its verified
source tag, official asset digest/length and prerelease status are centralized
in tools/winfsp-sdk-lock.json and consumed by both staging and installation.
The audit must inspect the full bounded release inventory for this dependency;
a stable-only green result is insufficient. See WINDOWS_ARCHITECTURE.md.
The authenticated zero-Dependabot observation covers repository alerts only,
not a proof that every external SDK/driver has no upstream security fixes.


## LZ4 1.11.1 follow-through, 10 November 2026

The current native release inventory failed at 6574049cb0e7534eba83b5560cacb7b6741c38e6
after LZ4 published v1.11.1 at 05:49:08 UTC. The strict current-release gate
correctly rejected the old pin; it was not a filesystem test failure.
Job 129661802483 retained native responses and audit rows in artifact
13739905382, SHA256
3cb422eecb834ab629728912fff9ed317dc3033e8295b3cfb14eef96a8ac814b.
The console now identifies each outdated repository/tag/commit directly.

The official release/tag API resolves v1.11.1 to immutable commit
aa4647fad575d01a874aaaadcdbe8e6a40e072f5. Current Windows/Linux codec
provisioning, SDK/portable qualification and mechanism-comparison dependency
checkouts now select that source. The audit declares the same identity.
No owner-PC tool/package is installed or modified.

- [Official release and fix scope](https://github.com/lz4/lz4/releases/tag/v1.11.1)
- [Actual source delta](https://github.com/lz4/lz4/compare/c72c7c0ec132ad2ce2fe9fad7b0c728d9faee2fc...aa4647fad575d01a874aaaadcdbe8e6a40e072f5)
- [Fixed HC reset implementation](https://github.com/lz4/lz4/blob/aa4647fad575d01a874aaaadcdbe8e6a40e072f5/lib/lz4hc.c)

The primary fix initializes the deprecated LZ4_resetStreamHC state at its
declared size rather than trusting dirty memory's extension marker; upstream
reported out-of-bounds writes at HC levels >=10 under that usage. Exact native
repository code search found no FlitzFS call to this symbol. Do not claim an
executed FlitzFS exploit, generic security immunity or an AMD64 speed gain from
upstream's separate ppc64 measurements. Source/build fixes are reviewed; actual
compatibility still requires exact-commit Windows, portable, sanitizer and
decoder-reference results.

Historical codec/benchmark results and immutable FlitzFS/FlitzZip comparator
source commits remain unchanged. Zstandard stays at the same reviewed identity.
The CPU and native-store timing configurations disable LZ4; their shared
provisioning changes do not replace those timed codecs. The extent differential
oracle now uses the same new LZ4 library for both current and pinned reference
mechanisms, explicitly changing that dependency while retaining reference
source/cases. No archived result is relabelled as measured with 1.11.1.

This release audit remains distinct from Dependabot: the 9 November authenticated
zero-alert observation is historical, and a failed API never establishes zero
current alerts. Research-provider transitive freshness, broader Windows tools,
end-user installation/rollback and live AMD runtime remain separate gates.


## LZ4 v1.12.0 source follow-through, 25 December 2026

The [publisher release](https://github.com/lz4/lz4/releases/tag/v1.12.0)
resolves to immutable commit `36f36d0f3e59668936da3d2b3a48e85cd1613062`.
The publisher announced forthcoming advisory details affecting older releases and
recommended upgrading. The source selection and version gates require at least
1.12.0 with matching headers and linked runtime for the native store, legacy
dictionary extent and GPU-candidate CPU verifier. Raw-only builds still
explicitly disable LZ4. An ordinary selected library/header pair is compile/link
checked without execution; the private SDK source target instead validates the
exact pinned source and must link and execute its own qualified tests.

The [component notices](../third_party/codec-component-notices/LZ4-Component-Notices.txt)
retain all eleven library C/header notice blocks and the unchanged BSD-2-Clause
library license. These are not notices for the GPL command-line application,
programs, examples or tests; no such code is integrated into the product.
The independent historical Explorer and retirement source recipes retain the
original tracked historical source and use only exact generated supplier-pin
variants. The retirement variant also aligns its historical Zstandard build
guard to the already-selected current Zstandard 1.6.0 source. The generated
variant and original source are separately identified in receipts.

Current source pins, version refusal controls and a selected component notice
inventory do not by themselves establish a built artifact, a mounted provider,
GPU execution, product distribution rights or advisory closure. Historical
comparator commits, archived binary evidence and historical supplier identities
remain unchanged. Do not relabel an earlier artifact or measured result as
using the new library. Newly built compatibility cohorts require their own
observed exact codec source, header/archive and selected runtime evidence.

## Current owner-authenticated Dependabot snapshot

On10 November2026 the installed GitHub CLI successfully read the native REST
endpoint repos/strmt7/FlitzFS/dependabot/alerts?state=open&per_page=100 using its
existing authentication, with prompts/update notifications disabled. Page1
contained0 alerts (below the100-item page limit), completing the OPEN-alert
inventory. The exact owned CLI process exited successfully and was disposed;
no token, authentication setting or driver was changed. This supersedes earlier
unknown-access snapshots for this read; retain their failures as history.
It is not proof of zero vulnerabilities, dismissed/closed alerts or future state.

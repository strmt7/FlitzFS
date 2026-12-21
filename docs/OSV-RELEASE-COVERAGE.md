# OSV release evidence scope

This repository's source-input reader is not a scanner or a runtime SBOM. Run it
only against the exact named release candidate to prepare evidence. It does not
contact a registry, activate a workflow, use credentials, upload a report, or
make a release decision. Existing source/tool alert workflows and any native
build or distribution checks remain unchanged. No response, exit 128 (no packages found), unsupported
input, stale database, missing corpus, and incomplete output all leave findings
unassessed; they never become a count of zero.

A Package URL (PURL) here names a source lineage, not an installed package or a
guarantee that OSV indexes its advisories. Git-derived C/C++ dependencies need
a verified public repository and exact commit and a validated OSV Git range or
appropriate publisher advisory. Do not assign a Rust/PyPI/NuGet ecosystem by
package name similarity. The [GitHub PURL
type](https://github.com/package-url/purl-spec/blob/main/types/github-definition.json)
requires lowercased owner and repository names and accepts a commit or tag.
A GitHub PURL establishes a provenance label, not a directly supported OSV
package ecosystem. For a separately authorized exact Git advisory lookup, bind
an independently verified upstream repository to the actual dependency commit,
use the documented [OSV commit parameter](https://google.github.io/osv.dev/post-v1-query/),
and validate returned affected Git ranges against that same upstream.

For any later real scan, bind source and recipient identity independently from
extractor findings. Record exact package bytes or selected native link members,
developer vs shipped vs host-platform role, publisher origin, actual scanner
artifact digest, extractable package roster and expected ecosystem. Separately
record advisory data source, database digest and publisher snapshot time,
execution time, freshness policy, exact identities and complete response
scope. A local file timestamp, compile-time version macro, release tag alone,
or provider status badge is not proof of installed contents or current
vulnerability coverage. Preserve findings and track root causes; do not inherit
other repositories' suppression or scanner-skipping configuration.

For future usable offline manifest scope, the official
[OSV offline mode](https://google.github.io/osv-scanner/usage/offline-mode/) is
distinct from offline-vulnerability-only mode, which can still contact other
services. Full offline mode does not support Git-commit scans; it is not a
substitute for the separate Git advisory lane. Require a separately qualified
local database and executable; this reader never sends source or SBOM bytes. The
[OSV result contract](https://google.github.io/osv-scanner/output/#return-codes)
distinguishes no packages, errors, findings, and no known match for a selected
package set. These are not interchangeable. This guide adds no workflow.

## FlitzFS candidate input map

From the exact candidate checkout root on a POSIX review host with `/usr/bin/git`,
run `python3 tools/ci/release_osv_inputs.py --project FlitzFS --expected-source FULL_SHA`.
The reader binds the immutable commit and tree, reads only tracked tree metadata
within fixed byte and time limits, and does not follow tracked symlinks or
inspect generated build trees. It does not test the Windows product.
The supported-manifest profile is not applicable to the currently observed
tracked inputs. This is not a vulnerability result. The source has real vendor
and build inputs, including the separately maintained native dependency audit.

| Role | Authoritative source identity | Not covered by this capture |
| --- | --- | --- |
| Vendored BLAKE3 C code | [Source provenance](../third_party/blake3/provenance.json), publisher 1.8.9, `pkg:github/blake3-team/blake3@3d2992d47ca48a023da9f20dd458d1dadc3ab895`. | Vendored source descendants or patches require retained byte proof; this is not the Rust crate. Current Git-range advisories, actual static linked membership and delivered binary have not been scanned. |
| Selected Zstandard library | [Reviewed hosted source recipe](../tools/ci/dependency_audit.py), publisher v1.6.0, `pkg:github/meta/zstd@916e8e70b33317d469a41ee837e47317807815c8`. | CMake can select a local library and headers. Prove the final link and exact installed bytes before assigning this candidate PURL to a recipient. No advisory result or coverage for renamed/alternate publisher identifiers. |
| Selected LZ4 library | Same hosted declaration: publisher v1.11.1, `pkg:github/lz4/lz4@aa4647fad575d01a874aaaadcdbe8e6a40e072f5`. | No assumption that the found CMake library is this source release or fully represented in an OSV ecosystem feed. |
| WinFsp, ROCm and optional development tooling | Separate project lockfiles and qualified versions for the chosen role. | Custom JSON locks are not directly recognized native ecosystem locks. SDK, driver, runtime, CLI dependencies, symbol provenance and recipient rights are distinct; none is clear here. |
| Microsoft runtime and resident OS APIs | Distinguish toolchain/archive membership, PE imports (including delay imports), and resident Windows DLLs. | No fabricated NuGet/Conan or OSV package for Windows imports. Use actual PE/link evidence and Microsoft's update applicability for an exact Windows build. |

The build declares an MSVC static CRT option and references some Windows system
libraries. A compiler flag and a DLL basename are not an SBOM. Consult
[Microsoft's deployment guidance](https://learn.microsoft.com/en-us/cpp/windows/universal-crt-deployment)
and [Security Update Guide](https://msrc.microsoft.com/update-guide/) separately
for Windows-serviced modules. App-local or static runtime code must instead be
qualified as part of the actual product bytes. This guide makes no statement of
commercial clearance or supported Windows install scope.

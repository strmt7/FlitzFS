<p align="left">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/flitzfs-cover-dark.svg">
    <img src="docs/brand/flitzfs-cover-light.svg" alt="FlitzFS logo" width="760">
  </picture>
</p>

<!-- BEGIN FLITZ BADGES -->
[![License scope: see applicable terms](https://img.shields.io/static/v1?label=License&message=Scope&color=orange&style=flat)](LICENSING.md)
[![Windows checks](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzFS/ci.yml?branch=main&event=push&label=Windows%20checks&style=flat)](https://github.com/strmt7/FlitzFS/actions/workflows/ci.yml)
[![Workflow security](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzFS/flitz-workflow-security.yml?branch=main&label=Workflow%20security&style=flat)](https://github.com/strmt7/FlitzFS/actions/workflows/flitz-workflow-security.yml)
[![Lint](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzFS/flitz-workflow-lint.yml?branch=main&event=push&label=Lint&style=flat)](https://github.com/strmt7/FlitzFS/actions/workflows/flitz-workflow-lint.yml)
[![Commits](https://img.shields.io/github/commit-activity/m/strmt7/FlitzFS?label=Commits&style=flat)](https://github.com/strmt7/FlitzFS/commits/main)
<!-- END FLITZ BADGES -->

[README](README.md) · [License](LICENSING.md) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md) · [Documentation](docs/README.md)

Workflow badges show the latest matching run on `main`, not coverage of every
commit. The Workflow security badge tracks the shared workflow-YAML audit, which
runs for relevant pushes to `main`, weekly, and on demand. It is not a
whole-product scan or a finding-count indicator.

Workflow lint runs on pushes to `main`, weekly, and on demand. The separate
[Clang FS L0 workflow](https://github.com/strmt7/FlitzFS/actions/workflows/clang-fs-l0-configuration.yml)
has selected first-party SARIF scope, not whole-product coverage.
[CodeQL](https://github.com/strmt7/FlitzFS/actions/workflows/flitz-codeql-source.yml)
is on demand and remains subject to its existing license eligibility gate.

# FlitzFS

An experimental compressed filesystem for **Windows 11 x64**, designed for AMD
HIP acceleration, CPU fallback and automatic background optimization.

FlitzFS aims to combine fast everyday file access with strong lossless
compression, while keeping a familiar file-and-folder view in Windows. The
project includes an experimental Windows helper and taskbar tray.

**Under development.** FlitzFS is not ready for everyday use or valuable data.
Automatic GPU operation, collective background compression and self-learning
remain unfinished. See [project readiness](docs/RELEASE_READINESS.md) for the
current scope and limitations.

## What it does

Experimental builds provide:

- A Windows application for creating a temporary test volume and working with text files.
- Lossless compressed storage, snapshots and independent CPU recovery tools.
- Explicit recompression and experimental AMD GPU compression paths.

The complete Explorer integration and physical-disk management workflows are
still being developed. See [features and limitations](docs/users/features.md).

## Compression and background optimization

The intended workflow uses fast compression when files are written, then
analyzes related files together to find smaller representations in the
background. The priority is minimum total stored size with practical file access.

This collective, self-adjusting behavior is still under development. See the
[feature overview](docs/users/features.md#compression-and-optimization).

## Get FlitzFS

There is currently no public release or supported installer. The intended
end-user distribution is a free Microsoft Store application with optional
premium features purchased through the Store. Filesystem integration, Store
package and premium entitlement are not yet qualified.

The [source repository](https://github.com/strmt7/FlitzFS) is available for
development. Build instructions are in the [developer guide](docs/development/README.md).

## Requirements

FlitzFS targets **Windows 11 x64**. AMD HIP acceleration requires compatible
hardware and runtime support; CPU access must remain available independently
of the GPU.

See [getting started](docs/users/getting-started.md) for the current experimental
application and its limitations.

## Quick start

Start with the [experimental application guide](docs/users/getting-started.md)
for the available create, save, read, optimize and discard workflow.

A supported installation and Explorer workflow will be documented when ready.

## Documentation

Start with the [documentation index](docs/README.md).

| Task | Guide |
| --- | --- |
| Try the experimental application | [Getting started](docs/users/getting-started.md) |
| Understand available and planned features | [Features and limitations](docs/users/features.md) |
| Recover a file from a saved volume | [CPU volume recovery](docs/users/troubleshooting.md#recover-a-file-from-a-saved-volume) |
| Resolve a problem | [Troubleshooting](docs/users/troubleshooting.md) |
| Check readiness and performance claims | [Readiness and validation](docs/validation/README.md) |

## Development and contributing

Report problems with the exact action, expected result, observed result and a
small reproducible example through [GitHub Issues](https://github.com/strmt7/FlitzFS/issues).

See [CONTRIBUTING.md](CONTRIBUTING.md), the
[developer guide](docs/development/README.md) and [AGENTS.md](AGENTS.md) for
contributor and AI-agent instructions.

## License

See the [mixed license index](LICENSE) and [Licensing](LICENSING.md) for the
exact scope of the original-only noncommercial source grant and retained
prior rights. The [AGPL-3.0 license text](LICENSES/AGPL-3.0.txt) remains
verbatim for material and builds to which it applies. Dependencies retain
their own licenses and notices; see the [dependency guide](docs/DEPENDENCY_AUDIT.md).
No repository-level notice establishes commercial redistribution rights for a
compiled package or changes the terms of third-party material.

The experimental Explorer attachment uses [WinFsp - Windows File System Proxy, Copyright (C) Bill Zissimopoulos](https://github.com/winfsp/winfsp).
[WinFsp 2.2 license](third_party/winfsp-license.txt).

## No-upfront-fee Windows Store candidate: local Cloud Files backing

This is an experimental alternative to a separately signed custom filesystem
driver, not a released feature. Microsoft documents the built-in Windows
[Cloud Files API](https://learn.microsoft.com/windows/win32/cfapi/build-a-cloud-file-sync-engine)
and NTFS minifilter, and its [packaged CloudMirror sample](https://learn.microsoft.com/samples/microsoft/windows-classic-samples/cloudmirror-sample/)
uses two local folders to demonstrate placeholders and hydration. FlitzFS can
investigate a wholly local compressed backing store with a bounded Windows
hydration cache; no cloud service, network share, third-party driver or paid
API is a dependency of this candidate. An optional [per-user drive-letter
alias](https://learn.microsoft.com/windows/win32/api/fileapi/nf-fileapi-definedosdevicew)
would address that NTFS folder, not create a new mounted volume or filesystem.
Dirty-write recovery, clean-only dehydration, space accounting, normal-user
access, crash handling and compatibility require independent native tests.

Dropbox's [Windows update documentation](https://help.dropbox.com/installs/windows-support-for-expected-changes)
and [Microsoft Store distribution documentation](https://help.dropbox.com/installs/dropbox-microsoft-app)
show a commercial sync-provider precedent, not a license to its code, proof of
our certification, or a Dropbox dependency. Microsoft's current [Store
policies](https://learn.microsoft.com/windows/apps/publish/store-policies)
generally restrict non-Microsoft drivers/services to case-by-case WHCP review;
[new driver signing](https://learn.microsoft.com/windows-hardware/drivers/dashboard/code-signing-reqs)
requires an EV-associated dashboard account. Store app signing does not sign a
new kernel driver.

The intended Store route is a free MSIX app with optional premium features
through Microsoft's commerce engine: [free developer registration](https://learn.microsoft.com/windows/apps/publish/partner-center/open-a-developer-account),
[Store signing and binary hosting](https://learn.microsoft.com/windows/apps/package-and-deploy/choose-distribution-path),
and the current [15% share of net receipts for non-game apps](https://learn.microsoft.com/legal/windows/agreements/app-developer-agreement).
These are current Microsoft terms, not guarantees of future policy, company
verification, business-domain or statutory costs, tax, bank or refund
obligations. No paid certificate or driver prerequisite is authorized. Any
private hosted smoke result is engineering evidence only; normal-user Windows 11,
Smart App Control, actual packaging, source rights, entitlement and Store
certification remain unqualified. Existing formats and prior rights are
unchanged.


## Isolated original-generation backing research

The separately configured [clean-generation research project](tests/clean_generation/CMakeLists.txt)
defines seven isolated newly authored CPU test executables and their original headers.
It does not configure or link the historical FlitzFS core or any optional
compression supplier. It does not activate a production format or mount provider.

To build and test in a disposable build directory with a qualified C++20 toolchain:

```sh
cmake -S tests/clean_generation -B build-clean-generation
cmake --build build-clean-generation --config Release
ctest --test-dir build-clean-generation -C Release --output-on-failure
```

The independent portable generation experiment stores up to 16 MiB in bounded
64 KiB records. It uses a strict complete-price generic frame or exact raw
fallback, an externally expected SHA-256 manifest and generation tuple, and
private cold-verified reads including cross-record ranges and non-aligned EOF.
The original native-shaped framed-prefix research test remains separate.

Direct strict C++20 and ASan/UBSan tests passed for the exact generation fixture
(12 hash known-answer controls, five complete generation vectors, 66 refusals,
483,382 compared bytes, maximum 256 records). The fixed synthetic 135,173-byte
initial generation used 416 manifest and 65,829 payload bytes; its edited
successor used 416 and 66,073 bytes. These are complete synthetic wire sizes,
not general compression ratios or physical-storage, native-provider, restart,
power-loss, Microsoft Store or commercial-rights qualification. The existing
legacy recovery and data formats remain unchanged. See [licensing scope](LICENSING.md).


### Isolated append-only recovery controls

The third standalone research test exercises a newly authored 192-byte commit
record binding the exact generation number, logical extent, manifest and payload
sizes and SHA-256 digests, and preceding commit and manifest digests. Both bodies
must satisfy the explicit externally supplied custody and durability-evidence
premises before a new record can be issued. Recovery uses externally expected
commit digests: a freshly observed absent next record can select the verified
prior generation, while a visible malformed, contradictory or unknown next
record returns a hold with no selected current generation. It never deletes
or overwrites either generation.

Direct strict C++20 and ASan/UBSan tests passed for the exact isolated source:
two complete 192-byte commit vectors, nine modeled interruption cuts
(five prior selections, three holds, one successor selection), 32 directed
refusals and 22 hold observations. The tests use synthetic evidence flags;
they do not establish native flush, directory persistence, physical power-loss
recovery, user-mode mount, package, driver or commercial-rights qualification.
The existing legacy recovery mechanism remains unchanged.


### Isolated Cloud Files transfer range controls

The fourth standalone research test checks the original bounded transfer
planner against documented Windows Cloud Files range alignment: a maximum
16 MiB logical extent, aligned 4 KiB starts, transfers no larger than 64 KiB,
and a short final transfer only at exact EOF. A finite required range is
covered without gaps or overrun; the documented -1 length means to EOF.
Rejected plans do not publish partial output.

Direct strict C++20 and ASan/UBSan tests passed for the exact isolated source:
3,150 synthetic requests (440 accepted, 2,710 refused), 8,671 planned segments,
an exact 256-segment maximum and directed geometry and transfer refusals.
The 135,173-byte fixture includes cross-record alignment and a 4,101-byte
final transfer. These are portable geometry checks, not native callback,
placeholder hydration, writeback, durability, independent-volume or Store
qualification. Existing legacy and root build targets remain unchanged.


### Isolated cold reopen and authority-ticket controls

The fifth standalone research test checks read-only selection from independently
expected vault and file identities, exact current cold evidence and externally
authorized generation anchors. It does not reconstruct prior writer-flush or
writer-close evidence from a cold read. A known absent next commit can select the
verified prior generation while retaining bounded unselected orphan bodies. A
visible malformed or unauthorized next commit, or an externally required but
missing next commit, holds without selecting a current generation. A selected
private compressed Reader is moved out only once and holds no complete raw
plaintext image.

Direct strict C++20 and ASan/UBSan tests passed for the exact isolated source:
three complete 192-byte commit vectors, 11 logical-stream digest vectors and
11 stream refusals, eight selected reads (six prior, two next), 150 holds with
no selected Reader, 21 bounded fragments and 946,211 compared logical bytes,
seven cross-record checks and one exact empty generation.

The sixth standalone research test checks a fixed 1,024-byte synthetic
authority-ticket wire for five independently named cold-reopen fixtures. It
binds the external expected ticket digest and directory identities, an exact
24-present/6-absent role mask, 31 distinct identities and both authorized commit
digests. The fixture decision labels do not authorize actual cold data. Direct
strict C++20 and ASan/UBSan tests passed with 129 ticket refusals, four selected
cold-reopen relations, three holds, 12 fragments, 540,692 compared logical
bytes and 132 total refusals. The ticket is not a product authentication or
identity-enrollment mechanism.

These are isolated portable source and synthetic custody-relation proofs.
They do not establish native directory/file custody, actual process restart,
physical power-loss recovery, a driver or mount, an independent local volume,
normal-user/retail operation, commercial title, packaging, signing, Store
approval, submission or release authority. The historical filesystem core,
root configuration and legacy recovery formats remain unchanged.


### Maintained original Cloud Files transport and request controls

The seventh standalone portable research test exercises the original bounded
request ledger. Each request binds the exact external generation and connection
epoch plus opaque transfer/request key. Partial cancellations subtract only its
own required byte intervals, leave independently keyed overlapping requests
unchanged, and invalidate an unsent prepared claim until its private owner
retires. An already-submitting cancellation can race the native call; the
model does not promise that cancelled edge bytes cannot be transferred.
A known failed or unknown result fences the epoch without automatic retry,
and exact already-issued owners can retire without creating stale successors.
An externally authorized cold recovery starts a fresh request, not a replay of
an uncertain old transfer.

Direct strict C++20 and ASan/UBSan tests passed: 4,845 single and 10,791 ordered
double interval cuts against independent byte oracles, 107 directed refusals,
one known failure, three unknown-owner observations, five capacity fences and
an exact 256-range maximum. The fixed synthetic limits are eight active
requests, 64 births/tombstones, 32 intervals per request, 32,768 claims and
4,096 changes from cancellation per epoch. This is portable state and geometry
evidence, not a native callback, race-prevention, process-restart, provider
throughput, driver, mount or Store qualification.

The separate maintained Windows-only original native transport source
preserves the exact hosted x64 private synthetic workflow proof: four stock
compiler, three linker and three native fixture processes completed normally
with bounded dual-stream EOF and process disposal. The local NTFS fixtures
checked compressed backing read, reclaim and rehydrate, exclusive-lease
writeback including writable-mapping dirty geometry, and five same-held
generation bodies (22 refusals, ten identities, maximum 16 MiB).
That historical receipt did not independently establish disposal of both
caller-exposed process pipe-reader objects; future direct custody must prove
those owners separately. The source does not link the legacy FlitzFS core.

The separate maintained native vault transaction passed an exact disposable
high-integrity hosted Windows qualification: three compiled source roles,
one linked image and one native fixture all retired with known direct process
and caller-reader closure. The two private NTFS vaults qualified 12 new file
roles with file flush/close and independent cold reads, eight sharing denials,
four prior selections, one next selection and one deliberate hold, and
946,211 exact logical bytes over seven comparisons. This was not a provider
connection, process restart, physical power-loss or mounted-volume test.
Native tests are not enabled by the portable research CMake project or the
default repository product build. The historical filesystem core, prior
grants and existing formats remain separately preserved. An independent
mounted local volume, ordinary-medium Windows, commercial rights, packaging,
signing and Microsoft Store eligibility remain separate unqualified gates.

### Isolated immutable Reader-to-range emit control

The eighth standalone portable research test binds an already verified
immutable compressed Reader to an independently expected generation and
logical extent, then emits only the exact bounded aligned transfer ranges.
Each range is fully decoded and checked before one sink call. A known
accepted prefix is counted without rollback; a known refusal stops, and
an ambiguous or throwing sink retains the exact owning pending payload and
range without crediting its bytes or attempting a successor. Session lifetime
and native retirement remain separate caller responsibilities.

Direct strict C++20 and ASan/UBSan tests passed for the exact isolated
source: five successful synthetic requests, nine ranges and 286,735 accepted
bytes, four bind refusals, five authority refusals, seven request refusals,
two known sink refusals, four unknown sink results, 23 repeat refusals and
one independent owning unknown-payload handoff. This is portable source,
geometry and memory-ownership evidence only. It does not qualify actual
Windows callbacks, CFAPI transport retirement, durability, a mounted volume,
ordinary-medium operation, commercial rights, packaging or Microsoft Store
eligibility. There is no default product or legacy-core link.

### Isolated persistent external vault authority

The ninth standalone portable research test validates immutable 432-byte
authority records for up to 64 generations of one bounded logical object.
An independently retained exact current anchor is distinct from an explicitly
reviewed, integrity-only recovery selection. Both require the exact closed
record chain, root and file identity observations, metadata-only unselected
data roles and full independently verified selected payload, manifest and
commit. Integrity-only selection exposes bounded read access but cannot hand
off a current Reader. No automatic latest-generation inference, prior
fallback, repair, deletion, overwrite or write permission is provided.

Direct strict C++20 and ASan/UBSan tests passed for the exact isolated source:
three full record and generation KATs, 21 synthetic selections, 47 selection
refusals, 25 record refusals and five maximum-history controls. A bounded
uncommitted next-prefix orphan may remain untouched only during explicit
read-only recovery; the current relation refuses it. This is portable
integrity, geometry and memory-ownership evidence only. Native user-selected
path/ACL/identity custody, process restart, physical durability, actual
uninstall/reinstall, a distinct mounted volume, ordinary-medium and Store
eligibility remain separately unqualified. No owner data was used.

### Isolated native cold restart, ordinary ingestion and concurrent claim bridge

The tenth standalone portable research test exercises the original bounded
request ledger, immutable generation Reader and retained claim bridge through
deterministic separate-thread fatal, partial-cancel and EOF cases. Exact strict
C++20 and ASan/UBSan tests passed; the portable fixture does not establish
Windows callback execution, arbitrary concurrency safety or driver behavior.

Two separately maintained, opt-in Windows x64 MSVC fixture executables share
the original standalone native transport. They do not link the legacy core.
The historical hosted cold-process fixture completed four selected Readers
and one deliberate, fail-closed HOLD across separate producer/consumer
processes. The ordinary-ingest fixture completed five separate phases:
prepare, ordinary write, conversion, ordinary read and finish. The corrected
conversion did not request the optional API USN output; it required a
positive monotonic observation on the same held file, along with exact
placeholder state, metadata, ACL and full logical bytes before handoff.
The finish retained the verified compressed vault and same-identity ordinary
survivor. These are private synthetic elevated-host Windows NTFS results, not
provider recall, dehydration, disk-space savings, physical durability,
independent mounted-volume, ordinary-medium or Store evidence.

The native executable targets can be built separately by configuring the
isolated research project on Windows x64 MSVC with
`-DFLITZ_CLEAN_NATIVE_COLD_INGEST=ON`. The option is OFF by default and the
native executables are not raw CTest entries: their fixed hosted runner owns
the exact source, private synthetic roots, independent process phases and
private bounded authority handoff. No owner data, deployment, license or
commercial permission follows from these controls.

### Isolated native persistent vault, metadata writeback and local capacity

The eleventh standalone portable research test accounts for the complete
bounded compressed payload, manifest, commit, retained authority and
rounded named allocations of a prospective fixed local image and external
vault. Direct strict C++20 and ASan/UBSan tests passed seven admission cases,
two comparisons and 60 refusals. The two-generation maximum is 33,605,088
complete wire bytes, or 33,628,160 named bytes at a 4 KiB allocation unit.
A modeled guest gain of 139,264 bytes while host named allocation increased
by 81,920 bytes is not a physical storage saving. The test does not reserve
disk space or observe a real attached image.

The original native persistent vault fixture completed four independent
hosted Windows x64 process phases: generation production, retained-current
read, explicitly reviewed prior read-only recovery, and a deliberate invalid
external anchor HOLD. The two generations used 11 distinct identities and
eight new file bodies, known file flush/close and 16 separate cold reads.
The current and prior selected logical objects were each 135,173 exact bytes
over three bounded fragments; the invalid anchor yielded no Reader or
fallback. The exact metadata writeback fixture also completed its separate
attribute-only child event and 15 selected timestamp comparisons, retained
both verified payloads and an ordinary survivor. Share-none data custody
does not exclude attribute-only operations; equality of USN observations is
not metadata authority, and neither fixture claims physical power-loss
durability or a distinct mounted volume.

These exact original source fixtures now have independent Windows x64 MSVC
opt-in targets, `FLITZ_CLEAN_NATIVE_PERSISTENT_VAULT` and
`FLITZ_CLEAN_NATIVE_WRITEBACK_METADATA`, both OFF by default. The existing
cold/ingest option remains separate. Only the eleven portable tests are
registered with CTest; the native targets require the fixed synthetic hosted
mode, exact source and owner-specific private roots, process/receipt custody
and independent authority handoff. No legacy-core link, arbitrary owner
file, provider relocation, normal-medium Windows package, storage release,
driver installation, production or Microsoft Store eligibility is implied.

### Bounded dirty-writeback journal research

The independent clean-generation research target
`flitzfs_clean_dirty_writeback_journal_tests` exercises the original
`FLTZWBJ1` portable 384-byte record and full externally anchored writeback
history (up to 252 immutable records for 64 generations). Every admitted
restart classification remains dirty and requires fresh independent
revalidation; a missing, mismatched, uncertain or saturated history holds
without selecting a generation or authorizing mark, reclaim, repair, deletion
or automatic promotion. The synthetic fixture checks five complete record
answers, ten prior/next cut classifications, private decoded ownership,
malformed record/chain/anchor refusals and the maximum history geometry.
Journal allocation must be accounted separately from the capacity model.

This standalone C++20 CTest is research-only. It does not open a filesystem
path, invoke CFAPI, observe native metadata, write a durable journal or establish
physical-power-loss durability, a mounted independent volume, customer-data
readiness or Microsoft Store eligibility. The root FlitzFS project and native
fixture opt-in remain unchanged.

### Bounded paired residual and shifted-substring edit research

The isolated clean-generation research project now registers three additional
portable synthetic CTests for the original paired-residual, shifted-substring
edit mechanism and complete shifted-edit envelope. The root FlitzFS project
and the independent clean-product static core do not select these candidates
by default. The prior clean-generation wire remains unchanged. Each new format
candidate is admitted only when its complete price (manifest, body and detached
digest) is strictly smaller than the exact earlier incumbent; a tie retains the
earlier bytes. The complete shifted-edit envelope bounds the pair graph,
suffix/interval work and independently revalidates the selected plan, script,
hashes and logical data before a private Reader is admitted.

Direct strict C++20 and ASan/UBSan tests passed the separate synthetic
mechanisms (paired residual 12 cases; shifted edit 81 cases; complete shifted
edit 10 cases). A private, nonblind comparison of the same three previously
measured first-party engineering-text inputs reduced the complete encoded
total from 579,986 to 441,944 bytes (138,042 bytes, 23.8% smaller), with all
three strict wins. The exact previously matched 40 range requests still
returned all 660,763 requested logical bytes per arm; logical stored-record
touches increased from 44 to 62 (40.9%), with per-request maximum increasing
from two to four. These are record-touch counts, not measured physical reads,
latency or throughput. The comparison does not establish a held-out result,
generalization, performance, native mount, owner-data readiness, or product or
Microsoft Store eligibility. No private comparison driver or corpus is
enrolled or distributed by these three tests.

### Standalone clean-product generated-build observation

The original source-only Python verifier in `tools/ci/flitz_clean_product_cmake_observation.py`
and its fixed synthetic unit test check the prospective Linux CMake 4.5.2
standalone clean-product shape: a closed File API graph, three exact C++ source
roles, compile database, cache and generated link/test definitions. It requires a
static exact test definition before build and a separate resolved one-test CTest
listing after the expected artifact exists, plus repeated artifact and generated
source observations. The protected synthetic seven-method test exercised 125
finite refusal controls and one complete staged shape. No CMake, compiler or
CTest executable was run by this test, and no supplier or native code was
acquired. Actual standalone CMake configuration, compilation, CTest execution,
stock-tool identity and whole-descendant process containment remain unassessed.
This source-only observation does not select a released product, enable legacy
FlitzFS, mount a drive, certify a Store package or confer commercial rights.

### Original committed-vault read-only snapshot facade

The isolated original C++20 interface in
`src/clean_committed_readonly_snapshot.hpp` joins an independently expected
bounded writeback-journal prefix to the exact retained persistent-vault
authority chain before exposing a move-only immutable snapshot. The caller
must retain its own expectations. Retained-current, explicitly reviewed prior,
and explicitly reviewed tail selections have distinct provenance; all remain
DIRTY and read-only, needing fresh revalidation. The interface does not expose
a bare Reader or provide write, mark, reclaim, delete, repair or fallback.

The separately qualified selected portable fixture
`tests/test_clean_committed_readonly_snapshot.cpp` passed direct strict and
ASan/UBSan tests after exact formatting, exercising nine cuts, 40 holds, 49
verified ranges, four foreign-chain join refusals and six range refusals.
These are bounded source/portable checks, not native filesystem, physical
durability, authentication, user-data readiness, or Store certification.
The standalone clean-generation test target is explicitly opt-in; no deployed
product default, legacy linkage or on-disk format change is introduced.

### Native persistent-vault compatibility regression enrollment

The existing opt-in native PERSIST qualification now has a prospective fixed
source closure that includes the original read-only committed snapshot adapter
and portable private journal-token grammar. This source enrollment preserves the
old four-phase PERSIST fixture and its exact authority, range, explicit prior
selection, refusal and known-closure checks. The fixed host profile retains the
2 GiB cumulative hash budget and rejects a non-fixed, non-NTFS or unobserved
runner root without an alternate drive or fallback. Two new headers and the
existing native implementation derivative are enrolled; no new target or
production default is introduced. This is a compatibility regression gate for
the old synthetic path. It does not qualify the new native snapshot observer or
journal producer, an independent mounted filesystem, hostile-replacement
atomicity, physical durability, owner data or Microsoft Store eligibility.

### Bounded portable cancellation owner research

The original cancellation state model now has a distinct standalone, opt-in
research fixture. Configure only the isolated clean-generation test project
with `-DFLITZ_CLEAN_NATIVE_CANCEL_MODEL=ON` to include its synthetic CTest;
the option is OFF by default and adds no root-product target. The separately
qualified fixed two-source fixture preserved all 105 directed cases after
formatting, including late-cancel veto, distinct terminal evidence, sticky
unknown, one attempt per independent owner and exact known retirement. The
ordinary portable strict compiler and ASan/UBSan result is a model check, not
a native `CancelIoEx`, overlapped buffer-disposal, Windows filesystem, mounted
drive, durability or Store qualification. Unknown outcomes remain HOLD and no
operation, fallback, retry or publication is authorized by this model.

### Dedicated committed snapshot native continuation (pending qualification)

The dedicated `SNAPSHOT_COMBINED` source route is dormant until an explicitly
admitted single-owner push. It preserves the maintained four ordinary native
continuations and their existing two-GiB holder-read cap. The separate
fixed 17-source, 18-direct-process profile has a checked four-GiB holder-read
cap and an eight-output metadata-only budget gate before its first writer.
The existing legacy PERSIST phases were observed in a separate synthetic
hosted job on its known fixed NTFS runner root; the new journal producer,
read-only committed snapshot observers and deliberate final wrong-authority
HOLD have not undergone native execution through this combined profile.
No fallback, retry, overwrite, delete, mount, format, owner data, independent
volume, physical-power-loss, provider, commercial title or Store approval is
established by this source-only enrollment.

### Isolated native read-only cancellation fixture development

The separate original portable cancellation-fixture protocol and its directed
synthetic tests define bounded private state and terminal-evidence grammar.
The separately formatted portable fixture preserved all 22 parse and nine
encode refusals, 26 raw outcome classes and 12 composed checks in both
strict C++20 and ASan/UBSan execution. This is not a native I/O test.
To include only that portable contract in the isolated clean-generation test
project, explicitly configure
`-DFLITZ_CLEAN_NATIVE_CANCEL_FIXTURE_PROTOCOL=ON`; the option is OFF by
default. The separate Windows object development target
`-DFLITZ_CLEAN_NATIVE_CANCEL_FIXTURE_COMPILE=ON` is also OFF by default,
excluded from ordinary builds, and does not link an executable or register a
CTest. Exact admitted SDK and compiler stock roles remain a separate gate.

The native fixture source is limited to its own synthetic regular file and
private fixed root. It binds a directly returned directory owner before
metadata, retains exact read request and completion evidence, and requires
known terminal and owner retirement before publication. A cancellation request
does not by itself establish I/O completion; late or unknown results remain
HOLD, with no successor, retry, fallback or success inference. No provider,
owner data, mounted drive, format, driver, native execution, product default,
physical durability or Store qualification is established by this source
enrollment.

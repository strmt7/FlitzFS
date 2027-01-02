# Agent instructions for FlitzFS development

## Local development

Use the owner's connected Windows PCs for editing, builds, debugging, research,
GUI tests, bounded GPU work and benchmarks only when their actual resource
headroom and safe containment permit. Dynamically choose the cloud or an idle
host; never reserve fixed heavy loads on the owner's PCs. During owner-reported
high usage, keep desktop work light and read-only unless a measured resource
gap permits a bounded heavy task. Do not wake an offline PC or change power,
security or driver settings merely to obtain a test. Use a disposable,
separately authorized environment for destructive fault injection and
unqualified driver provisioning. Historical test paths do not decide where
new work runs.

When the owner chooses cloud development, use the selected environment's
checkout and the [cloud handoff](docs/development/cloud.md). Bind evidence
to the actual environment and use the corresponding Windows or hardware
lane for platform qualification.

Use disposable Windows guests for driver, mount and recovery correctness
checks. Run performance and compression benchmarks on the real Windows host.

Evaluate a restriction against its technical purpose. Remove obsolete
location checks, duplicated qualification rules and fixed prototype ceilings.
Use live capability and resource checks when the restriction covers a real
dependency. Keep specific protection and ownership requirements below.

Use GitHub for synchronization, repository security information and checks
that complement local validation. Publish at meaningful checkpoints. Reuse
valid unchanged evidence and prioritize product integration over another
isolated probe.

Current licensing and operational policy supersedes earlier unattended driver
setup instructions. No payment, paid signing, future mandatory fee or
commercial-use cap is acceptable. WinFsp remains only a historical experimental
and compatibility dependency, not the intended commercial filesystem provider.
Retain its original notices and evidence. Existing free driver and Microsoft
inbox routes require exact commercial rights, kernel trust, local-drive
behavior and Store qualification, not an inference from free availability.
Do not install or update kernel drivers, enable test signing, disable security
features, change host security policies or perform mounted tests on owner data
without separately authorized, isolated and verified safe conditions. Continue
independent development when such qualification is pending.

## Flitz research family

Follow the [compression research boundary](docs/development/compression-family.md).
FlitzFS retains its independent filesystem, mount and recovery claims; archive
and owned-memory results are not substitutes for them. Development and
benchmark tools must not fetch or execute code from sibling repositories.
AMD HIP is the preferred and currently approved product GPU compute route.
A future non-HIP compatibility route for older hardware requires separate
authorization, exact output-equivalence, runtime and platform qualification.
Independent CPU access, recovery and hardware capability reporting remain
distinct; CPU or software rendering is not GPU execution.

- Target future end-user distribution through the Microsoft Store only: a
  free base application and separately approved premium features purchased
  through the Store. No alternative payment integration or direct owner/user
  development-build delivery. Keep new-work premium admission separate from
  existing-data access, integrity, recovery, cancellation and safe completion.
  A customer purchase requires an explicit user action in the official Store
  UI. Development agents must not make purchases, submit or publish without
  explicit maintainer authorization. Historical and engineering package checks
  are not product
  release authorization. Qualification includes exact shipped code, dependency
  rights, package identity/signing and supported Windows with Smart App Control
  enabled; unresolved rights or paid prerequisites remain blocking.

## Legal and licensing research

Before making a legal recommendation or changing licensing, notices,
distribution, or other compliance-sensitive behavior, research the question
against current primary sources. Read the applicable statutes and regulations,
court decisions, regulator guidance, exact license text, or platform terms
as appropriate. Do not rely on remembered rules, summaries, or license
labels as the authority.

For public software and cross-border decisions, check the relevant European
and U.S. rules and compare other materially relevant jurisdictions. Scope
the comparison to where the project, parties, or distribution are affected.
Record the sources, versions or effective dates, and why they apply.
Distinguish verified facts from interpretation and identify material gaps.
Do not declare worldwide compliance. Obtain qualified review before acting
on a consequential unresolved legal question.

## Data and host protection

- Preserve all existing user files and changes. Never format, repartition,
  initialize or clean drives, write raw devices, change boot/security policy,
  or run destructive drive/volume commands.
- Treat pre-existing packages, runtimes, drivers, and service configuration
  as read-only inputs. Discover compatibility through live observations.
  Provision missing user-mode dependencies in a FlitzFS-owned location with
  a verified manifest and an owned rollback path. Use the existing compatible
  kernel component where available. A new component installation must meet
  the signed-artifact stability requirement and preserve existing components.
- Filesystem test-volume/image backing on this host remains in memory. Source,
  build, dependency, cache, corpus and report files are ordinary development
  artifacts and may use a scoped development directory with verified free space.
  An in-memory model does not prove that Windows performs zero storage I/O.
- The owner's later 15 November instruction permits installing a FlitzFS-related
  driver on this host only after its stability has been established. Preserve
  this conditional permission; older blanket driver-install prohibitions do not
  override it. No current experimental driver is thereby qualified. Before any
  install, bind the exact signed artifact to current Windows 11 client, integrity,
  filesystem/lifecycle, resource, recovery and isolated driver-fault evidence;
  verify installation/rollback and compatibility with existing driver state.
  Do not claim perfection or qualification from a clean build or a short test.
- Never modify, replace or reconfigure the GPU driver, unrelated drivers or GPU
  clocks/power/voltage. Never weaken boot/security policy or mount over an existing
  directory/drive letter. Unqualified installation and destabilizing driver/kernel/
  power tests remain isolated. No current install action is authorized by tests
  that did not establish the owner's driver-stability condition.
- Do not exhaust RAM, VRAM, CPU or storage. Discover actual capabilities, load
  and available physical/commit/device headroom. Size build concurrency and test
  envelopes from that evidence; do not assume one host's specifications or turn
  a diagnostic cap into a permanent product allocation/group limit.
- Use bounded process trees, finite deadlines, below-normal background priority,
  bounded queues and confirmed shutdown. Stop only owned processes/handles.
  Leave no unintended workers, compiler helpers, services, scheduled tasks,
  registry changes or reboot persistence. Never clean unrelated applications.
- Use new uniquely owned fixtures. Creation of output files must be exclusive
  at the OS create operation. Preserve source data and partial failed outputs;
  do not use recursive removal or remove_all in tests.
- Local GPU work has standing owner authorization. Audit the changed path, use
  fresh resource/runtime/adapter evidence, independent CPU comparison, finite
  quanta and confirmed retirement. Do not induce driver faults or stress WDDM.
  Unknown headroom or integrity evidence refuses that work and selects CPU.
- Run only host-safe tests. A memory fixture, process kill or callback test does
  not prove physical power-loss durability, complete Windows compatibility,
  arbitrary-failure survival, universal compression gains or no-freeze safety.

## Source navigation and research tools

Read the relevant source directly. Use exact searches such as `rg` for paths,
symbols and counts. Keep context bounded, use clear public prose and preserve
safety and technical detail. The mandatory shared development tool roles below govern navigation and research.
They are not product runtime prerequisites. Do not install or start unqualified
profiles automatically.

[Choose a local check](docs/development/building.md#choose-a-local-check).
For review, plan or gate links, use [repo_context.py](tools/dev/repo_context.py)
as needed. [Index large receipts and read selected values](docs/development/README.md#bounded-evidence-navigation)
before opening full JSON. Keep full logs in the task directory.

For semantic search, bind a reviewed local provider and private cache to the
current source. Use `--limit`, retain the search receipt and confirm matches
against the source. Never overwrite another repository's MCP registration,
credentials or index.

Local research is authorized. Read primary sources directly or through a
permitted reader. Search snippets are not evidence. For Crawl4AI keep the
reviewed isolated provider, robots checks, finite timeouts, no external LLM,
profile, stealth or challenge bypass, and native URL/status/text/version/digest
receipts. Use native transports for exact API, package and source bytes.
Record failures; continue independent work without claiming missing results.

For a private Windows build of an unmodified official commit, prefer its
successful first-party source artifact if a checkout is unavailable and
the selected build needs no Git metadata. Verify the workflow run, digest
and archive paths. Match each admitted source input to the canonical Git
tree and verify tool and external dependency identities separately. Build in
a fresh owned directory. This is source intake only, not a Git checkout,
history backup, release qualification or exception to required checks.

Use current official documentation and the relevant upstream release source
for important API, dependency, algorithm or feature decisions, and before
choosing an architecture, replacement, or other medium or large technical
change. Read the exact license text for any candidate code or dependency.
Corroborate important claims with maintainer discussions or reputable tested
reports where available. Record baselines, exact versions, Windows and
hardware applicability, and unresolved assumptions. Compare the shortlist
with existing behavior on a representative Windows filesystem workload,
including storage, mount, or recovery semantics as applicable, before calling
a choice qualified. Record unrun checks. Model recollection, a success flag or
an undated page is not evidence. Low-risk edits outside this threshold keep
the existing scoped checks without a fresh alternatives review.

Pin and audit dependencies and support safe private installation of missing
user-mode tools where appropriate. Dependency setup never changes GPU or
unrelated drivers; qualified FlitzFS driver deployment follows the condition above.

## Canonical checkout lifecycle

Maintain one canonical checkout per Flitz repository per host, with durable Windows data
on E:. Prefer read-only access or isolated build directories; use short-lived, explicitly
owned linked worktrees only when genuinely needed for concurrent changes. Do not create
redundant clones or backup repositories by default. Before cleanup, prove identity,
ownership, inactivity, commit reachability, and preservation of staged, untracked, ignored
and recovery data. Use non-force Git operations; never blindly delete or prune unique or
active work. Keep main protected; retire merged topic branches after verification,
preserve open PRs and provenance. Base decisions on current official sources and actual
repository evidence.

On Windows, reserve NVMe for genuinely necessary bounded temporary performance
scratch. Record the canonical checkout's root, common Git directory, SHA-1
object format, origin, exact main identity and active task/host lease. An
exact immutable source artifact is not a checkout or a history backup.
Disposable hosted CI checkouts are separate from persistent-host development.

Retirement requires a fresh exact inventory of worktrees, refs, reflogs,
staged and unstaged changes, untracked and ignored data, and alternate object
dependencies. Preserve any unique or unclassified item; no blanket force,
prune, GC, reset or clean. Use an explicitly authorized exact non-force
operation only after known terminal ownership and verification.

## Shared development tools (mandatory)

FlitzZip, FlitzFS and FlitzRAM use the same mandatory development tool roles.
These are development requirements, not product runtime dependencies.

- Caveman and CocoIndex are mandatory. Apply the Caveman concise internal
  communication method on every task; preserve exact evidence, negation,
  safety and technical detail, and use normal clear public prose. A reviewed
  prompt-only profile does not require a hook, external service or runtime.
- Use the latest independently qualified, pinned local CocoIndex Code profile
  first for broad conceptual code navigation. Bind its reviewed provider and
  private cache to the current source, limit results, retain actual-use and
  freshness evidence, and confirm matches against the source. Direct source
  reads and exact searches such as `rg` remain authoritative for identifiers,
  paths, counts and technical claims. Never overwrite another repository's
  registration, credentials or index.
- Use an independently qualified, pinned self-hosted Crawl4AI profile first
  for supported web-page reading and crawling. Use documented upstream
  configuration, robots checks, finite limits and URL, status, text, version and
  digest evidence. Search remains available for discovery; use exact native
  transports for API, package, source and license bytes. Search snippets are
  not evidence. Do not use an external LLM, personal account or
  browser profile, stealth, challenge or access-control bypass to obtain research content.
- Missing, blocked, unqualified or unsupported tools must be recorded as
  a specific HOLD, not a successful invocation, waiver or removal. Use a
  permitted direct primary-source or exact-search alternative after a
  measured unavailable or unsupported result, retain the failed evidence
  and continue unaffected work. Do not rerun endlessly or infer authority
  from an unavailable tool.
- Where a required profile is absent, establish the exact latest publisher
  candidate, its dependency closure, license and zero-fee eligibility before
  proposing the repository-local integration. Keep the currently qualified
  version distinct from a newer unqualified candidate. Provisioning,
  acquisition, automatic hooks and shared caches require their own authorized
  scope; no implicit install, paid prerequisite, product redistribution,
  license bypass or deletion of an existing development tool is authorized
  by this rule. Preserve prior source grants and independent build/test lanes.

## Local source and Git workflow

Default to one development worker and one active implementation thread. A
maintainer-authorized exception is limited to the assigned task and worker
count. Keep work disjoint, with one writer per changed scope and one owner per
shared host job. Work and publish on `main`. Review and run the relevant checks
before closing or publishing a change; a blocked lane does not stop independent
work.

For forward product work, use the current review, the repository overview and
the scoped steps in the implementation plan. The context tool resolves their
current locations and the numbered package dependencies from the ledgers.
Do not mistake a completed foundation/fixture for a closed product requirement.
Prioritize complete native Windows paths, scalable native metadata, automatic
reclamation and useful ordinary GPU/collective operation. Honor the
owner's pause and resume decisions.

1. Inspect Git history and status before editing. Preserve existing changes and
   select verified paths for publication. When selecting a clean baseline, verify
   the full current official main commit independently and run
   `python -B tools/dev/repo_context.py --check-checkout EXPECTED_FULL_COMMIT`.
   Reuse the registered primary checkout. Keep the preflight read-only and
   preserve divergent, dirty or uncertain state; do not automatically clone,
   fetch, reset, stash or clean it. Continue unaffected work from an admitted
   immutable source export or an existing disposable runner when suitable.
   A verified clean older primary may be advanced only with separately
   authorized exact canonical-origin fetch without tags, prune or automatic
   maintenance, followed by verified ancestry and a fast-forward-only merge.
   Continue relevant checks on an intentional task-owned diff.
2. Review the diff locally and validate the actual changed source with the
   smallest applicable isolated local build and relevant tests as soon as the
   authorized checkout, required tool versions and host checks are ready.
   Release-only qualification belongs to release work, not routine development;
   required local, publication and final checks still apply. Stop only a lane
   whose own prerequisite is missing. Bind actual results to exact tool versions,
   platform and commit plus dirty-diff/source digests when not yet committed.
   Batch small, validated changes into meaningful publication checkpoints.
3. Run deterministic byte-exact and malformed-input tests, raw-only controls
   and appropriate sanitizer/Windows checks. Run hardware-specific tests on the
   owner's PC within their resource and ownership envelope. Use a disposable
   environment for unavailable configurations or unsafe fault scenarios.
   Report the tested platform and scope.
   Use `tools/dev/windows_run.py` for unattended Windows launches. It selects
   non-interactive CTest mode for direct launches and nested CMake `env`,
   `time`, and `chdir` commands. Pass `--interactive-debug-mode 0` when running
   CTest directly outside the supervisor.
   MSVC AddressSanitizer builds stage the selected toolset's runtime alongside
   binaries in both the main and AMD SDK builds. Before starting tests, CTest
   verifies the staged runtime and can restore a missing copy from the exact
   configured toolset.
   Reconfigure and rebuild an older sanitizer fixture before running it.
4. Review lifecycle/resource cleanup and retain failures as well as successes.
   Repeat checks only after a change or unresolved failure justifies them.
   For a reporting-only handoff, reference the owner's existing result only
   when source, tool, platform and check scope still match. Keep failures and
   unrun checks explicit. Required local, publication and final checks still apply.
5. Do not add/bump product numbering, tags/releases, publish packages or call a
   development commit a release. The owner alone decides when to release.

### GitHub access, attribution, and publication

- Use the authenticated official GitHub connector for ordinary published
  development commits and other remote writes, including branch updates. Verify
  the official current head, intended paths, and applicable checks first. Let
  the connector set author and committer. Verify both on the actual commit against the
  maintainer's approved GitHub identity, as well as the exact parent and tree,
  before advancing the ref. Use an expected-head update with force disabled
  and read the resulting ref back. Do not substitute an AI or automation identity
  for the maintainer, fabricate attribution, or reassign a genuine contributor,
  coauthor, provider-owned bot, or signature. Stop on an unexpected identity.
- Prefer the connector for GitHub reads. Use an official, current, qualified
  authenticated GitHub CLI read only when the connector cannot provide the
  specific necessary evidence and the read is authorized. Do not use another
  route to bypass an access denial, missing authorization, or hosted gate.
  Report the specific missing capability. Keep credentials, private paths,
  and account data out of repository files, Git configuration, and logs.
- Local Git inspection, offline source and graph verification, builds, tests,
  and required scanners remain part of the ordinary workflow. Verify-only
  synthetic Git graphs and fixture commits stay local and do not move a public
  ref. Connector publication does not replace local verification. If a
  necessary operation is blocked, stop that operation while independent
  authorized work continues.
- History rewrites, ref deletions, tag or release changes, and exceptional
  publication paths require separate explicit maintainer approval. Explain
  why the ordinary connector path cannot perform the exact operation without
  loss. Before any authorized rewrite, retain a verified recovery copy and
  commit map; check every intended tree, parent order, message, timestamp,
  and attribution; use an expected-head lease. Keep historical test evidence
  bound to its original commits. A ref or identity change does not change
  prior license grants.

For a specifically authorized identity check, an empty connector commit may use the exact current tree and parent solely as an unreferenced verification object; do not advance a ref just to establish identity. Keep changes and unrelated index entries intact when synchronizing after publication. Pull requests still require explicit maintainer approval.
[Identity migration evidence](docs/evidence/git-identity-migration-2026-11-20.json)

## Product requirements and storage invariants

Read the linked rules and component contracts before editing the affected areas.

FlitzFS is a Windows 11 AMD64 filesystem, not an archive tool. Keep physical and
memory-backed volumes supported, protect acknowledged data, preserve older
readers and independent CPU restore, and measure complete stored bytes.
Before changing storage, compression, metadata, or migration, read the
[product invariants](docs/development/agent-product-guidance.md#product-requirements-and-storage-invariants)
and the affected [component contract](docs/reference/README.md).

## Component reading and current boundaries

Use the [component overview](docs/development/agent-product-guidance.md#component-reading-and-current-boundaries)
for callback ownership, worker shutdown, GPU routing, and compatibility surfaces.
Read only the affected contract, not the entire reference catalog. No test
result alone authorizes a driver installation or a mounted qualification run.

## Documentation and completion claims

Start with the exact guide for the work in front of you:

| Work | Read |
| --- | --- |
| Group discovery, revisions, or maintenance opportunities | [Automatic group maintenance](docs/AUTOMATIC_GROUP_MAINTENANCE.md) |
| Helper allocator, PDH, or idle scheduling | [Windows background maintenance](docs/WINDOWS_BACKGROUND_MAINTENANCE.md) |
| Callback activity, ownership, or retirement | [WinFsp controller](docs/WINFSP_OWNED_CONTROLLER.md) |
| Memory volume layout or backing lifetime | [Memory-volume factory](docs/WINDOWS_MEMORY_VOLUME_FACTORY.md) |
| Documentation, measurement, or completion claims | [Evidence and completion](docs/development/agent-product-guidance.md#documentation-and-completion-claims) |

Report only executed, source-bound evidence and its limits. Keep required
product work active; only the owner decides to release.

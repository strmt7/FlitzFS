# Agent instructions for FlitzFS development

## Local development

Use the owner's Windows PC for routine editing, builds, debugging, research,
GUI tests, bounded GPU work and benchmarks. Run work locally when the host
can safely provide the required backing, devices and containment. Use a
disposable environment for destructive fault injection and unqualified driver
provisioning. Historical test locations and fixture names do not control
where new work can run.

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

The owner authorized unattended 7-Zip and FlitzFS driver setup where needed.
The WinFsp SDK can be staged with the read-only MSI and cabinet extractor.
Driver installation remains conditional on the exact artifact meeting the
stability requirement below. Continue independent development during setup
or qualification work.

## Flitz research family

Follow the [compression research boundary](docs/development/compression-family.md).
FlitzFS retains its independent filesystem, mount and recovery claims; archive
and owned-memory results are not substitutes for them. Development and
benchmark tools must not fetch or execute code from sibling repositories.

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
safety and technical detail. Optional aids are not prerequisites for building,
testing or review. Do not install or start them automatically.

Start from `python tools/dev/repo_context.py` for current review and gate links.
Use `--package E01` for one plan section. For evidence, use `--evidence-index
KEY [POINTER]` and `--evidence-value KEY POINTER` before opening large JSON
receipts. `--evidence KEY` locates the path; `--evidence-paths COMMIT` lists
exact changed receipts. Open only relevant source symbols and measured results;
keep full logs in the task directory. See the [bounded navigation guide](docs/development/README.md#bounded-evidence-navigation).

Use Caveman, CocoIndex or Crawl4AI only when explicitly selected for the task.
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

Use recent reputable primary sources and current official documentation for
important API, dependency, algorithm or feature decisions. Verify current facts;
do not substitute model recollection, a success flag or an undated page for
source review. Pin/audit dependencies and support safe private installation of
missing user-mode tools where appropriate. Dependency setup never changes GPU or
unrelated drivers; qualified FlitzFS driver deployment follows the condition above.

## Local source and Git workflow

Use one development worker and one active implementation thread. Work and
publish on `main`. Carry each change through review and the relevant checks
before moving to the next work package.

For forward product work, use the current review, the repository overview and
the scoped steps in the implementation plan. The context tool resolves their
current locations and the numbered package dependencies from the ledgers.
Do not mistake a completed foundation/fixture for a closed product requirement.
Prioritize complete native Windows paths, scalable native metadata, automatic
reclamation and useful ordinary GPU/collective operation. Honor the
owner's pause and resume decisions.

1. Inspect Git history and status in the main checkout. Preserve existing
   changes before editing and select verified paths for publication.
2. Edit, review diffs, build and test locally. Validate the actual changed source;
   bind reports to commit plus dirty-diff/source digests when not yet committed.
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
5. Do not add/bump product numbering, tags/releases, publish packages or call a
   development commit a release. The owner alone decides when to release.

### GitHub publication

Use the authenticated official GitHub connector to create development commits.
Let the connector assign the author and committer. Inspect the real commit
metadata to verify both fields before advancing the branch. When establishing
the identity, create an empty connector commit using the exact current tree
and parent and read back that commit. Keep credentials out of Git configuration,
remotes, logs, and tracked files.

Review the worktree, select only verified files, and record the exact remote
parent and tree. Create blobs for the intended changes, construct the new tree
from that base, and independently compare its paths and hashes. Create the
commit with the connector, then verify the parent, tree, and attribution.
Advance `main` through the connector with the expected old head and force
disabled. Fetch and synchronize local metadata after GitHub confirms the new
head. Preserve unrelated index entries and working files.

Pull requests and published-history rewrites require explicit owner
authorization. Before an authorized rewrite, preserve a verified
recovery bundle and check every tree, parent relationship, commit message, and
timestamp. Use an expected-head lease. Report a specific connector limitation
before choosing an exceptional publication method. Keep original commit IDs in
historical test receipts and retain the migration map for future verification.
[Identity migration evidence](docs/evidence/git-identity-migration-2026-11-20.json)

## Product requirements and storage invariants

FlitzFS is a Windows 11 AMD64 filesystem with helper/tray and driver integration,
not ZIP software. FlitzZip provides mechanisms/inspiration, not a format or
codec constraint. Keep discovery and installation host-agnostic on the supported
OS/architecture. The product must support physical and memory-backed volumes;
the host experiment's memory backing is not a product feature limitation.

Minimum TOTAL stored bytes is the primary compression goal, including models,
dictionaries, indexes, redundancy, temporary work and retained history. Keep
practical read/write and random/cold access; minimum latency is secondary. Use
fast ingestion and stronger collective background compression. Protect immutable
versioned bases/models/dictionaries; bound dependency depth, decode scratch and
amplification. Shared content must survive mutation/deletion of any filename.
Novel/learned codecs need evidence, exact lossless decoding and fair comparisons.

Owner clarification, 15 November 2026: design storage and automatic group
discovery for thousands/millions of files and growth with available capacity.
Use paged indexes, bounded caches, incremental similarity search and persistent
scan progress; avoid whole-namespace residency and all-pairs comparisons.
Compression groups may contain one, two or thousands of files. Choose membership
and size from net stored cost and practical observed access latency. Separate
group membership from indexed decode/restart units so a small read has bounded
work. Current flat-store/64-KiB diagnostic limits are not product group limits.

GPU acceleration is required development work. CPU fallback provides continued
operation and independent reads of every admitted stored representation.
For each newly qualified cross-provider profile, fix source bytes, unit
boundaries, versioned codec and model state, and effort. Require identical
coding decisions, codec bytes and lengths across providers, then verify
independent byte-exact CPU restore. Compare at the codec boundary, not disk
placement; still count total stored bytes. Historical and explicitly distinct
profiles may differ. Preserve their recovery paths and report differences
without claiming equivalence. Record actual execution and residency; device
presence or fallback is not GPU evidence.
Keep immediate CPU selection free of driver calls/waits, terminal per-request
failure, evidence-aware recovery and confirmed retirement before a new worker.

Authoritative namespace, acknowledged writes and decoder dependencies require
CPU-readable recovery. Retain existing COW publication, exact identity/generation
bindings, independent stored/decoded integrity, barriers, terminal I/O fencing
and rollback. Checksums detect damage but do not recreate lost bytes. Define the
failure model and redundancy before claiming repair or power-loss resilience.

Persistent workload learning/optimization is advisory, rebuildable and separate
from essential decoder state. Make maintenance automatically responsive to
workload/content and fresh contention, very low priority, incremental, bounded
and promptly yielding. Mutable learned preferences never override safety gates.

Cooperative shared-base work uses cached per-data-object revisions and immutable
source ownership. Every native data publication/removal must update its guards;
test selected-content invalidation before I/O and unrelated-write reconciliation.
Preparation steps are not an automatic scheduler or a nonblocking commit.

The owner's coherence-catalog clarification requires a persistent sparse,
paged similarity/candidate index in a protected internal logical area, not a
dense all-pairs file matrix or another host partition. Final learning/inference
and all normal operation must work offline without an online model. Minimum
complete stored size remains primary; practical latency and drive wear receive
secondary consideration. Background correlation, compression, defragmentation,
repair and format migration must measure interference and write amplification,
reuse unchanged work and defer/yield under contention. Adapt to each host and
volume's actual data distribution; do not present fixed heuristics as full AI.

Multi-release compatibility and gradual automatic migration are required product
work. Preserve supported older readers/fixtures and immutable CPU decoding
dependencies. Version format semantics explicitly; never reuse identifiers.
Migrate bounded units with verified COW publication and recoverable progress,
not destructive whole-volume upgrades. The release plan specifies the proposed
minimum support window; it is not an implemented updater or a release grant.

## Component reading and current boundaries

Read the canonical contracts for the affected components before editing.
The reference index routes storage, native sessions, Windows callbacks,
worker ownership and compression. The full catalog links narrower format
and codec contracts. Compatibility readers are bounded CPU subsets, never
grounds to initialize HIP or claim full upstream interoperability.
[Reference index](docs/reference/README.md) · [Complete catalog](docs/reference/catalog.md)

Normal callbacks/tests do not install/load a driver or create a mount. Native
pending writes own copied input and opaque request identity; use one control
thread/coordinator, exactly one response, ordered CPU publication and joined
completion ownership before destruction. Never replay a committed write after
response delivery fails. Owned immutable inputs and exact worker exit/transport
quiescence remain mandatory. CPU semantic/device-body tests are not GPU execution.

Production GPU routing acquires the installed package automatically, uses
local runtime, device and workload evidence, and keeps independent CPU operation.
Diagnostic controls belong in their fixtures. Preserve old readers and wire
compatibility through verified extensions. Keep compile-only/reference oracles
test-only and exact-source pinned. Use read-only source from upstream repositories.

## Documentation and completion claims

Before changing automatic group discovery, content revision stamps or resource
opportunities, read docs/AUTOMATIC_GROUP_MAINTENANCE.md. Ordinary data mutations
must update physical and content revisions; representation-only shared-base
rewrites update physical revisions alone. Preserve stale-selection rejection,
independent CPU verification, weak session lifetime and one serialized control
context. Supplied/model observations do not prove real host telemetry, low OS
priority or bounded foreground interference. The core controller alone supplies
neither Windows scheduling nor a normal GPU route; the helper integration below
provides separately qualified Windows opportunities.

Read docs/WINDOWS_BACKGROUND_MAINTENANCE.md before changing the helper's volume
factory, PDH observation window, background thread scope or idle loop. Preserve
fresh all-processor observations, measured full-quantum pacing, foreground/stop
preemption before the next quantum, one unconsumed scalar notification and the
separate foreground content generation that protects unsaved editor text.
The helper and writable WinFsp factory now select managed mirrored paged storage.
Read docs/WINFSP_OWNED_CONTROLLER.md before changing callback activity events,
the owned WinFsp scheduler or its start/stop lifecycle. Keep signal/wait handle
ownership, deferred-publication change detection, unchanged-volume quiescence,
full-quantum pacing and one joined controlling thread. Indexed volumes also
consume the durable retirement queue. Preserve shutdown ownership and the
separate current-source mounted qualification for the linked provider.
Read docs/WINDOWS_MEMORY_VOLUME_FACTORY.md before changing shared allocation,
WinFspMemoryVolume composition or retained CPU inspection. Keep actual fresh
headroom collection, on-demand locking, distinct reserved and resident
accounting, backing lifetime through joined shutdown and explicit join before
CPU inspection. Routine maintenance checks the working-set lease without
scanning locked pages. Full page checks run in the owning control context.
Preserve exact cleanup accounting and distinguish native RNG/PDH initialization
from product-owned handles.
Background scheduling is not GPU qualification or
permission to install a driver. Preserve exact resource retirement checks;
separate native PDH cold initialization from leaks in product-owned lifecycles.

Read docs/development/documentation.md before changing documentation. Follow
FlitzZip's end-user README/navigation logic, adapted to FlitzFS. README contains
product information and links, never commit/test histories, internal budgets,
worker details or per-round updates. Preserve existing paths, notices and failure
evidence. Component contracts, current plans and source-bound receipts belong
under docs/, with links from the relevant index.

Update FORMAT, SAFETY, ROADMAP and validation records when actual behavior
changes. Keep a concise current checkpoint, separate from historical results.
Report what changed, why, executed checks, resource cleanup and material limits.

Use docs/RELEASE_EXECUTION_PLAN.md as the current release work/effort/gate plan
and docs/BENCHMARK_PROTOCOL.md for objective comparisons. Prefer recognized
DiskSpd/fio/fsbench and correctness/codec suites where suitable; custom tests
cover only explicit gaps. Preserve all trial results and measure complete
stored bytes, CPU/GPU setup, access costs and background interference. Historical
example timings, synthetic zeros or selected best runs do not establish records.
Do not claim release readiness, exceptional compression, GPU speedup or data-loss
immunity without evidence covering that specific claim. Keep the full goal active
until its required product work is actually complete; do not release autonomously.

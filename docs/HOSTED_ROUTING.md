# Isolated source routing and AMD deployment research

The owner requires CocoIndex Code before broad repository navigation and reviewed
Crawl4AI captures for web-page content. These development tools execute only on
disposable hosted VMs. They are never dependencies of the filesystem executable,
its CPU recovery path, mounted callbacks or an end-user installer.

## Source-bound semantic routing

The CocoIndex lock binds the provider used by hosted provisioning, the
local source runner and the dependency
inventory. Version 0.2.44 passed a private offline CPU search with exact
source excerpt checks in the cloud.
[Provider lock](../tools/cocoindex-code-lock.json) ·
[Provider evidence](evidence/cloud-dependency-validation-2026-11-30.json)

`hosted_semantic.py` provisions the official CocoIndex Code 0.2.44 wheel with exact
size/SHA-256 verification into a fresh private venv. Native pip resolver reports
select compatible binary wheels; each selected wheel is separately downloaded,
hashed and inspected before an offline hash-required installation. CPU Torch is
selected from its official CPU index and constrained during the full resolution.
NVIDIA/CUDA/ROCm/Triton packages are rejected. Runtime metadata must show that
Torch was built without CUDA or HIP. A successful pip dependency check is required.

The Snowflake arctic-xs model is resolved to an exact repository commit using
native model metadata. Only bounded JSON/text/safetensors data is downloaded;
each file must match its LFS SHA-256 or Git blob identity. A small explicit list
of standard sentence-transformer modules is admitted. Global settings reference
that local verified snapshot with device=cpu. There are no external model/API
credentials, user profile, usage tracking or product AI service.

A fresh mirror holds at most 512 tracked source files/16 MiB, at most 1 MiB per
file. Tests and third-party source are excluded, and HIP files are explicitly
routed as C++. Source inventory, path, complete file digest, configuration,
provider artifact and model revision bind every actual search receipt.
Candidates must refer to that inventory and contain text present in live source;
the complete inventory is verified again after each search. The original
checkout remains unchanged. Neither an install log nor an index marker proves
search use: actual successful provider JSON and native response hashes are kept.

The job emits bounded routes for filesystem namespace/extent mutations,
transactional integrity/publication, GPU supervision/recovery, compression
selection and safe relocation. These are navigation hints, not findings or
permission to change a file without inspecting current source. A later commit
needs fresh binding or a refreshed job before another broad search.

The shared MCP registration, its configuration, index secrets and other tasks
are untouched. No local daemon or local embedding process is started.

## Resource and ownership bounds

The Linux process tree has a 3 GiB memory ceiling, no swap, two CPU equivalents,
256 tasks, nice 19, no core dumps and a 1200-second lifetime. Every subprocess
also has an explicit deadline. A fresh output below RUNNER_TEMP is required with
12 GiB initial free space and a 4 GiB reserve. Package downloads total at most
2 GiB; inspected wheel expansion totals at most 4 GiB. A wheel has at most
20,000 entries, all wheels together 100,000, a member at most 1 GiB, and no
traversal/link/special entries. Model data totals at most 256 MiB/24 files.
Failures preserve native diagnostics and stop dependent routing.

December 6: two hosted attempts exhausted the 256-task cap (40 and
56 refusals), with 3 GiB peak and no OOM kill. The latter returned zero
chunks; the retained daemon traceback reached the sentence-transformer
embedding runner's thread executor. The candidate uses CocoIndex Code's
existing externally supervised daemon mode instead of allowing CLI
commands to spawn an uncontrolled replacement. Launch the single private
owned child, set PyTorch intra-op and inter-op CPU threads to one before
provider/model work, and verify its actual getter values, CPU-only wheel,
affinity and PID against both the child process and private provider PID
file. The official provider's own daemon and search code remain unchanged.
Confirm CLI retirement and reap the owned child; never request another
PID's stop. On unconfirmed retirement, clean up only the owned child
and fail the routing receipt. No task, memory, CPU or time cap is raised.

A partial/empty index or nonzero index command may retry once only when
the same service reports newly increased task-limit refusals in
`pids.events`. Keep the original command and daemon log tail. Restart
only after the owned child has retired; queries still require zero
errors and positive chunks. A failed retry emits no routing receipt.
All 38 local controlled tests pass. The changed-source hosted run
indexed all 31 files into 2,378 chunks in 302.359 seconds and completed
eight searches with 40 independently rechecked ranges. The same owned
daemon reported one intra-op and one inter-op Torch thread, exited
cleanly, and used 212 of 256 tasks with zero refusals. Memory still
reached the 3 GiB cap (530 max events, no OOM kill); continue monitoring
without raising the limits. This qualifies the scoped hosted smoke route,
not all full-corpus or installed behavior. [Supervised daemon evidence](evidence/cloud-semantic-supervision-2026-12-06.json)
[Task-pressure recovery evidence](evidence/cloud-semantic-task-retry-2026-12-04.json)

No wheel, model, venv or index database is published. Only bounded native
resolver/download/model/source/search receipts and logs are retained. All
installation and storage activity is confined to the disposable VM.

## AMD runtime deployment research

The reviewed hosted Crawl4AI lane now has a separate AMD source group for
current official Windows deployment, installation, requirements and component
support pages. Native URLs, statuses, failures, content/digests and provider
identity are retained. Every AMD capture must pass before dependent deployment
decisions. Search snippets only discover URLs and are not source evidence.

This does not implement private AMD runtime distribution, a protected driver
installer, live HIP dispatch or GPU benefit. Deployment must follow verified
vendor component-distribution rules rather than assuming every SDK/runtime
component may be bundled or installed privately. CPU operation and the owner's
no-host-execution boundary remain controlling.

Exact-commit execution and actual-search receipts are required before declaring
the routing restoration complete. Compiler/codec qualification and filesystem
feature completeness are separate.

The first isolated resolver attempt found a current Python 3.15 CPU Torch wheel
but could not resolve general dependencies using the CPU-only vendor index.
Candidate discovery therefore uses --no-deps; the separate complete resolution
uses the approved PyPI/CPU indexes and still verifies every selected wheel before
installation. No package was installed by that failed attempt.

The first AMD deployment URL under latest redirected into a 429 Cloudflare
challenge. Its failure capture is retained and is not evidence of deployment
permission. The published docs-7.2.0 URL is a separate normal public-source
attempt with the same robots/timeout/no-bypass controls; inspect the resulting
native capture before using its contents or claiming current-policy agreement.

The complete binary resolver then found no qualifying PyYAML wheel for Python
3.15. This is a binary-distribution limitation of this reviewed provider policy,
not proof that PyYAML source cannot run there. The semantic provider therefore
qualifies Python 3.14 separately; normal filesystem build tooling remains on
3.15. No source-build bypass, downgraded package pin or global installation is
used to conceal the failed compatibility attempt.

The docs-7.2.0 deployment URL returned HTTP 404 and was rejected despite matching
navigation text. Native AMD repository branch metadata identifies docs/7.2;
the corresponding public docs-7.2 route is the next source candidate. Earlier
challenge/404 captures remain evidence of those failures, never policy evidence.

The binary-compatible resolver completed on Python 3.14.10. Its next admission
failure exposed a missing digest field in pip dry-run metadata. The verified
local CocoIndex wheel uses its independent official release pin; remote wheels
use available report digests or require a matching native PyPI/CPU-index digest.
A candidate's own computed digest never substitutes for an expected identity.
Hostile-wheel, conflicting/absent-authority and mutated-download regressions
are executed before provisioning.

CPU candidate selection now yields a hash-qualified direct Torch requirement.
The complete resolver uses PyPI for general dependencies and that exact official
CPU artifact, rather than treating the CPU vendor's mirror as a second general
package registry. CPU-index fallback must find one matching digest for the exact
candidate path, and its origin/ambiguity checks have dedicated regressions.
Unresolved package authority remains a hard failure before installation.

## Workflow startup investigation

A terminal workflow with no created job is not a failed source test or a passed
check. On 9 November, runs at 69aca1c9a09c7f684694ee9498b500fb9594a223
and d9e0b712e9e3af783db9b6e8615e92f2612d4f3b had missing jobs, and the native
retry API returned HTTP 403 with "This workflow run cannot be retried".
The successful 976-case Windows process probe is retained separately; the missing
Linux matrix job is not covered by it. Current-head routing is unqualified until
an actual provider job succeeds with native source-bound search receipts.

workflow_diagnostics.py is a hosted-Linux-only, read-only native GitHub API
collector for exact commit IDs. It retains Actions runs/jobs, check outputs,
annotations, HTTP/access/transport failures, native bytes and SHA-256 receipts
in a NEW RUNNER_TEMP fixture. It never retries jobs, edits configuration or
changes account settings. Capture success only means evidence was written;
incomplete/paginated/denied reads are explicit and do not mean zero findings.

The collector has 40 requests, 1 MiB per response, 70 seconds of request budget,
an 80-second total alarm, 512 MiB address space, 15 CPU seconds, no core files,
a 64 MiB individual file ceiling, 16 MiB report cap and 4 GiB free-space reserve.
Its token is scoped to the repository's read permissions, sent only to the fixed
official native API origin, never redirected or stored in receipts. The source
evidence workflow uploads these diagnostics separately before source packaging.
No owner-PC process, shared provider registration or product dependency changes
follow from this development investigation.

## Source scope on pushes

Pushes use `filesystem-smoke`, a fixed set of tracked implementation,
runtime, and build paths. It runs all eight filesystem queries against
this exact source inventory. Console output contains ranked paths and
line ranges. The job retains complete matches and hashes in its artifacts.
Choose `filesystem` when dispatching the workflow to index the full code
inventory. Both scopes use the same pinned CPU model and process limits.

## Documentation scopes

The same isolated provider supports two closed Markdown-only query groups:

| Group | Source |
| --- | --- |
| documentation | The workflow's exact FlitzFS checkout |
| flitzzip-documentation | The read-only FlitzZip revision pinned in both the workflow and provider |

These groups index admitted tracked Markdown, including documentation entry
points, instead of mixing documentation searches with C/C++ source results.
They keep the existing file/count/aggregate limits, checked source paths,
CPU-only model, cgroup limits, immutable source binding, native search receipts
and explicit daemon retirement. The manual filesystem, maintenance and
hipCOMP groups use their corresponding code inventories.

Use workflow dispatch with the required query group. The reference checkout is
public source read only; it does not change FlitzZip, another checkout's shared
MCP registration or the owner's installed tools. A stale shared index remains
stale until independently repaired; an isolated result must identify its own
repository, revision, inventory digest and actual searches.

For a different reference revision, update the provider pin and workflow
checkout together, verify the Git root/commit and relevant live files, and
repeat qualification. Do not generalize this closed reference into an arbitrary
repository or path input. A source inventory is not a semantic search receipt;
both remain required.

See [documentation conventions](development/documentation.md) for how the
navigation review uses these scopes.

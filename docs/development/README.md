# Developer guide

Start with [CONTRIBUTING.md](../../CONTRIBUTING.md), then read the guide for the
affected component. [End-user documentation](../README.md) is separate.

Run `python tools/dev/repo_context.py` from the checkout for the current
review, release gates, and component index. Use `--packages` to list the
work packages, `--package E01` for its exact plan heading and dependencies,
or `--evidence KEY` for a single evidence path. The ledgers hold the full
history behind these views.

### Bounded evidence navigation

Use state keys or a Git commit prefix (at least seven hexadecimal characters).
Existing state/historical-map entries identify maintained receipts; a new
commit with one added or modified JSON receipt resolves automatically against
its exact Git blob. For multiple receipts or to explicitly bind a historical
receipt to an exact commit, list paths then use `COMMIT:PATH`.

```sh
python tools/dev/repo_context.py --evidence-index cloud_group_lane_mosaic
python tools/dev/repo_context.py --evidence-index cloud_group_lane_mosaic /report/numeric
python tools/dev/repo_context.py --evidence-value cloud_group_lane_mosaic /totals/numeric
python tools/dev/repo_context.py --evidence-paths 6f8e165
python tools/dev/repo_context.py --evidence-index 6f8e165:docs/evidence/cloud-semantic-supervision-2026-12-06.json
```

JSON Pointer uses `/key/0` for object keys/array indexes, `~1` for a slash
in a key and `~0` for a tilde. An omitted index pointer or the empty string
selects the root. Index pages show at most 32 direct children with counts
and small scalar values. A page may end earlier to fit the 120-line,
12 KiB UTF-8 budget, including the heading and continuation. Resume at
the printed `--offset`, not at a fixed stride. If even one complete child
and any required continuation cannot fit, the index refuses that page.
Exact value output is complete pretty JSON, not raw source formatting; it
refuses above the same limits instead of truncating. Inspect a narrower
pointer or the exact source file range when needed. The index names the maintained
working-tree receipt or exact committed source. Commit-path listing compares
the first parent (or true root); a shallow checkout missing its parent
refuses instead of reporting all existing receipts as additions. The
[actual navigation measurements](../evidence/cloud-bounded-evidence-navigation-2026-12-06.json)
show the bounded output on six recent large receipts; the full data remains
available for deliberate source review. The navigator keeps the CMake
developer-tool Python 3.9 minimum: the 3.9.25, 3.12.14 and 3.13.5
interpreters reproduce the same exact commit views and unit tests. Use
a supported current Python for normal development; the 3.9 interpreter
was isolated for compatibility qualification.
[Compatibility evidence](../evidence/cloud-context-python-compatibility-2026-12-06.json)

For a scoped semantic search, pass `--limit 2` to
`tools/dev/semantic_search.py`. The runner keeps source and match receipts in
the task directory and prints the ranked paths with verified line ranges.

| Work | Canonical guide |
| --- | --- |
| Set up and build | [Building and testing](building.md), [host independence](../HOST_INDEPENDENCE.md) |
| Continue in the cloud | [CPU status and implementation steps](CPU_CONTINUATION_2026-12-01.md), [cloud builds and portable checks](cloud.md) |
| Choose checks and interpret results | [Validation](../validation/README.md), [validation details](../VALIDATION.md) |
| Understand architecture | [Current diagrams](../architecture/CURRENT.md), [source review](../architecture/REVIEW.md), [revised architecture](../architecture/TARGET.md) |
| Plan implementation | [Current repository overview](../REPOSITORY_OVERVIEW.md), [detailed implementation plan](../IMPLEMENTATION_PLAN.md), [execution ledger](../DEVELOPMENT_PLAN.json), [current state](../DEVELOPMENT_STATE.json) |
| Change the storage format or recovery | [Storage references](../reference/README.md#storage-and-recovery) |
| Compact or re-encode a paged native image | [Paged maintenance](../NATIVE_PAGED_MAINTENANCE.md), [bounded staging](../STAGED_PAGED_REBUILD.md) |
| Protect payload copies and recover a damaged bank | [Mirrored paged payloads](../MIRRORED_PAYLOADS.md) |
| Develop protected collective representations | [Shared-base groups](../SHARED_BASE_GROUPS.md) |
| Integrate paged sessions, handoff and advice | [Managed paged volumes](../MANAGED_PAGED_VOLUMES.md) |
| Develop automatic collective discovery and admission | [Automatic group maintenance](../AUTOMATIC_GROUP_MAINTENANCE.md) |
| Connect Windows resource observations and idle work | [Windows background maintenance](../WINDOWS_BACKGROUND_MAINTENANCE.md) |
| Connect paged storage to writable WinFsp callbacks | [Paged callback integration](../WINFSP_PAGED_VOLUMES.md) |
| Own WinFsp events, background work and shutdown | [Owned controller](../WINFSP_OWNED_CONTROLLER.md) |
| Create shared helper/WinFsp memory backing | [Adaptive factory and retained ownership](../WINDOWS_MEMORY_VOLUME_FACTORY.md) |
| Scale object storage and enumeration | [Paged object store](../PAGED_OBJECT_STORE.md), [native backend integration](../NATIVE_PAGED_BACKEND.md), [inode records](../INODE_RECORD_NAMESPACE.md), [directory indices](../DIRECTORY_NAME_INDEX.md) |
| Change Windows file operations | [Windows references](../reference/README.md#windows-integration) |
| Change GPU compression or fallback | [GPU references](../reference/README.md#gpu-compression-and-worker-lifecycle) |
| Change compression or maintenance | [Compression references](../reference/README.md#compression-and-learning), [research](../research/README.md) |
| Change the application | [Application contract](../WINDOWS_VOLUME_APP.md), [shared backends](../WINDOWS_VOLUME_BACKENDS.md) |
| Review dependencies | [Dependency audit](../DEPENDENCY_AUDIT.md) |
| Review product invariants or qualification claims | [Agent product guidance](agent-product-guidance.md) |
| Write or reorganize documentation | [Documentation conventions](documentation.md) |

The [complete reference catalog](../reference/README.md#complete-component-catalog)
keeps existing technical documents discoverable without moving their paths.

AI agents follow [AGENTS.md](../../AGENTS.md). Its safety and domain rules remain
controlling. Keep commands and requirements in their canonical guide and link
to them from navigation pages.

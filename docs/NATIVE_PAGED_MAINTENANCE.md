# Native paged compaction and recompression

A maintenance copy writes a new image from live records and rebinds its image
identity. It preserves inode identities, namespace sequence, file bytes, sparse
ranges, metadata, sharing and workload provenance. Both bounded paged namespaces
and the current indexed layout support CPU copies. A managed volume selects a
verified target through its own head publication and retirement protocol.
[Indexed volume layout](INDEXED_NATIVE_VOLUME.md) ·
[Managed paged volumes](MANAGED_PAGED_VOLUMES.md)

| Operation | Entry point | Result |
| --- | --- | --- |
| Compact a closed, quiescent source | `NativeFilesystemWriter::compact` | Owning writer of a new verified image with existing live payload encodings preserved. |
| Re-encode a closed, quiescent source | `NativeFilesystemWriter::recompress` | Owning writer of a new verified image with live records encoded under the supplied CPU policy. |
| Build a target in bounded steps | `prepare_paged_recompression`, `advance_paged_recompression`, `paged_recompression_ready`, `finish_paged_recompression` | Candidate bound to an exact source writer or eligible indexed evolution mode, then a verified target writer. |
| Maintain a selected managed image | `NativeFileSession` staged maintenance | Compare selected and target use, publish the checked handoff, and retain prior ranges while older readers hold them. |

## Admission and ownership

A synchronous copy uses the latest quiescent source, with durable file lifetimes
resolved and the source lease available to the verifier. Give it empty qualified
backing and a fresh nonzero image identity. A custom provider must prove that
separate source and target adapters address disjoint backing. The target must
admit its projected growth under the current provider contract. Its paged
capacity limit comes from the source image, while the metadata isolation
requirements come from the target contract. `compact_metadata` is an explicit
flat-store option.
[Backing contract](PAGED_OBJECT_STORE.md) ·
[Mirrored payloads](MIRRORED_PAYLOADS.md)

The staged path keeps the candidate bound to the owning source writer. An exact
checkpoint candidate becomes stale after a source commit. An indexed candidate
prepared for foreground reconciliation can incorporate newer acknowledged edits
within its bounded workflow. Finish requires a candidate verified against the
latest source checkpoint. A failed advance can discard the candidate. Keep
any partially written target available for inspection and recover from the last
acknowledged selection before retrying uncertain publication.
[Staged paged rebuild](STAGED_PAGED_REBUILD.md)

## Copy and publication

Compaction preserves live payload frames and replaces the native root with the
new image identity under the same namespace layout. Recompression independently
decodes and re-encodes live records with the supplied CPU codec policy. Both use a
streaming paged builder and omit retired object history. Indexed sources verify
native references and payloads, then use bounded paged storage for the copy.
The older bounded layouts retain their eagerly admitted namespace graph.

The target builder compares decoded records before including them, flushes
copied dependencies, then validates the complete target and the applicable
source checkpoint. It publishes the target roots with separate barriers and
reopens the result before returning a writer. In a staged copy, `advance` does
this work and `finish` adopts the checked target writer. A managed handoff then
publishes the selector against the target's verified identity and checkpoint.
The prior image remains readable through its pins. Retirement can reclaim it
when the last applicable pin drains.
[Persistent volume retirement](PERSISTENT_VOLUME_FILE.md#data-image-compaction-and-retirement)

## Validation and limits

The historical memory-backed suite covers the original paged, inode-record and
bounded name-index layouts. It exercises same-identity, aliased backing, stale
source, pending-context and layout-option refusals, exact metadata and payload
parity, and the observed destination write and barrier interruptions at 4 KiB
and 64 KiB. Independent reads check both selected and recoverable target images.
[Historical CPU evidence](evidence/native-paged-maintenance-2026-11-15.json)

Current indexed cases check foreground edits during staged copies, held
snapshot readback, managed selection and retirement, cold-seal write costs and
exact reopening. Physical durability, installed-client behavior and comparative
performance use the corresponding release gates and provider measurements.
[Dense rewrite protocol](BENCHMARK_PROTOCOL.md#dense-rewrite-after-selection) ·
[Release gates](RELEASE_EXECUTION_PLAN.md#current-gate-ledger)

The November 15 source review used SQLite's separate-output and nonempty-output
checks as comparative references for copy ownership. It recorded upstream file
blob `70e62e1ef1b71693a193e915a50dd19e31fc648c`.
[SQLite VACUUM source](https://github.com/sqlite/sqlite/blob/master/src/vacuum.c)

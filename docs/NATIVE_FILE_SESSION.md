# Owning native file-context session

`NativeFileSession` owns the native writer and the file contexts that use it.
The writable Windows controller drives the session. Provider and controller
code own the mount, dispatcher and shutdown sequence.
[File session API](../include/flitzfs/native_session.hpp) ·
[Writable controller](WINFSP_OWNED_CONTROLLER.md) ·
[Release gates](RELEASE_EXECUTION_PLAN.md#current-gate-ledger)

## Ownership and handle identity

`create` takes ownership of an admitted `NativeFilesystemWriter` with
file-context support. The session controls pathname removal and replacement
while contexts hold inode data. The fixed table records up to 256 open
contexts. A `NativeFileHandle` is a copyable alias to one context, and
successful Close invalidates every alias. The FSD owns Win32 handle and
`FILE_OBJECT` reference accounting.

A token identifies one session and one descriptor serial. The session rejects
closed and foreign tokens before backing I/O. Move construction transfers
ownership while preserving tokens. The controller retires its dispatcher and
file contexts before releasing the session or invoking closed-session recovery.
The session table, counters, latches and owner fields fit in 16 KiB under the
compile-time bound. Caller tokens and WinFsp context allocations belong to the
owning caller and adapter.

| Task | Entry point | Result or lifetime |
| --- | --- | --- |
| Open an entry | `open` | An active context for the selected inode with caller-provided grants. |
| Read a range | `read` | Verified bytes from that inode, shortened at EOF, with zeros for holes. |
| List children | `list_page` | Ordered entries and an exclusive continuation marker for the next current view. |
| Commit bytes or EOF | `write` or `truncate` | A transaction on the owned inode, with the accepted byte count for writes. |
| Arm or clear deletion | `set_delete` | Durable disposition interpreted under the session policy. |
| Finish an open | `cleanup`, then `close` | Cleanup retains the context for late paging. Final Close releases the context and retires detached data when applicable. |
| Fence or verify | `flush`, `snapshot`, then snapshot `verify_all` as needed | A backing checkpoint barrier, a retained view, or a full inventory audit, respectively. |

## Metadata and range I/O

Calls are serialized under one owner. Bounded legacy layouts check the native
namespace against the last acknowledged model. Indexed layouts verify touched
records on lookup and read. The 4 MiB range cap applies before allocating
output. A session read checks backing data before returning it, and named
lookups can observe a later generation after an intervening write.

Use the immutable snapshot API when a caller needs stable directory pagination
across calls. To scrub the whole inventory, call `verify_all` on the snapshot.
Writable recovery checks on-disk state before assigning new file contexts.
Publication retains the checkpoint-health checks and backing barriers.
[Snapshot validation](NATIVE_FILESYSTEM.md) ·
[Indexed verification](INDEXED_NATIVE_VOLUME.md)

The session uses these verified calls instead of constructing a full public
snapshot on every callback. Its tests count backing reads for a two-MiB file,
bound metadata/open and a 128-byte cross-extent read, and separately require
full payload verification by a public snapshot. These are synthetic traffic
counts, not timing, storage throughput or GPU performance benchmarks.

## Permissions and namespace operations

The caller supplies granted access when it opens a context. The session checks
the corresponding read, write or delete grant before operating on that context.
Rename follows the source inode across name changes. Replacement requires the
target's contexts to retire, including cleaned contexts that can still receive
paging I/O. Directory replacement also follows the native namespace rules.
[Native namespace operations](NATIVE_FILESYSTEM.md) ·
[Windows file operation boundary](NATIVE_WINDOWS_IO.md)

## Aggregated delete intent and Cleanup

With the aggregate policy, `set_delete` persists the combined requests and
latches for an inode. Cancelling one request preserves another open's intent.
With the Windows-global policy, cancelling clears the inode-wide intent, while
initial options that have yet to reach Cleanup can re-arm deletion. A new open
of a delete-pending name fails. The in-memory request state advances after the
durable intent commit.

Cleanup is distinct from Close. A requesting instance cleaned without deletion
latches its already durable request before it can close, so another context
cannot cancel that departed owner's request. A later trusted FSD deletion flag
requires known persisted authorization and atomically detaches the inode.
All contexts retain their IDs and data access after detachment and Cleanup.

Duplicate identical Cleanup is idempotent. Conflicting duplicate flags fail.
Cleanup deletion without persisted owned intent fences the session without
deleting data. Close without Cleanup fails before changes. A final Close
that still has pending intent but never received required deletion Cleanup
fences rather than guessing an unlink from elapsed time or context count.

Existing contexts may perform verified reads/writes/truncation after Cleanup,
including on detached data. Only the last actual owned Close calls
`retire_inode`. A failure retains the context. The native owner can retry a
capacity refusal before publication. The Windows void callback instead fences
the session and requires confirmed teardown. The context table clears ownership
only after durable success. Retained CPU snapshots keep their immutable records
after logical retirement.

The adapter contract defines per-node and per-open contexts, Cleanup, Close,
late paging I/O, SetDelete and flush ordering. Native model evidence and
installed-client qualification are tracked in the controller and release guides.
[Stable WinFsp contract](https://github.com/winfsp/winfsp/blob/ada6de157df4fa99f5a866b6ac7af66918d6d838/inc/winfsp/winfsp.h#L348-L421) ·
[Controller lifecycle](WINFSP_OWNED_CONTROLLER.md) ·
[Release gates](RELEASE_EXECUTION_PLAN.md#current-gate-ledger)

## Idle storage operations

The serialized owner advances payload scrub and repair, directory shape
backfill, and retirement of already-closed inodes in bounded steps. A scrub
cursor belongs to that writer and retains the index range captured at the
start of its pass. A nonzero UTC sample allows the session to track an advisory
checkpoint. Publication of that advisory position is a separate idle operation.

Large closed inodes retain a durable retirement marker and a prefix of data
references until bounded reaping completes. A classified provider refusal
before publication preserves those references. A later idle opportunity can
retry when capacity returns. Directory backfill can scan without publishing,
and canceling its cursor preserves committed directory shapes. Packed inode
migration takes an exclusive resume inode and an explicit write budget.
[Directory and inode formats](INDEXED_NATIVE_VOLUME.md) ·
[Payload maintenance](NATIVE_PAGED_MAINTENANCE.md) ·
[Retirement capacity evidence](evidence/cloud-dense-lifecycle-reserve-2026-12-04.json)

## Failure and retirement evidence

stats reports bounded in-memory context, cleaned/request/latch counts and a
fence flag without I/O. It is diagnostic, not an independent driver/retirement
attestation or authoritative report of an indeterminate failed commit.

Core I/O/integrity failure retains terminal writer semantics. Table changes
that acknowledge intent, Cleanup or retirement happen only after durable
success. After an indeterminate failure, the helper must quiesce the old
driver/session, independently inspect/recover and create a new owner.
The new owner cannot import unexplained old pending/detached state.

The context table proves counts for contexts it created and still owns.
It does NOT prove that a crashed external process/dispatcher or old kernel
file object is gone. resume_closed_session retains its separate qualified
caller precondition. A timer, fresh telemetry or token from another owner
cannot discharge that obligation.

## Configured tests and bounds

The dedicated session suite covers multi-open rename/path reuse, protected
replacement, permission and kind rejection, stale/foreign/default tokens,
move/destruction, all 256 slots, disposition cancellation and latching,
authorized Cleanup through a different read-only context, late paging I/O,
last-Close retirement, protocol fencing and refusal of old-session state.

It separately corrupts requested data and cached namespace backing, requires
private before-exposure failure and zero retries after fencing, and distinguishes
untouched-record detection from full-snapshot verification.

After acknowledged detachment, a later acknowledged orphan append AND unrelated
overwrite are tested against loss of either current root or either manifest
unit. Recovery must retain both exact latest contents before qualified
closed-session completion, preserve the unrelated data, and continue CPU writes.
This adds no payload replication or whole-device-loss guarantee.

For intent, Cleanup unlink and final Close retirement, fixed tests fault every
observed write/flush under all three existing failure modes, raw and automatic
compression. They require the context/request/Cleanup counts to remain at the
last acknowledged state on failure, complete old/new persistent state, retained
bytes, unrelated data and independent continued CPU writes. Each phase/mode
prints its actual completed case counts for reconciliation.

All context tests run in explicit sequential groups with the existing
45-second per-process limit. Separately, native lifetime tests now use one
phase per process after a passing combined sanitizer group took 43.91 seconds
of its 45-second budget. They retain both modes and all 2,064 cases. The
explicit ceilings are seven lifetime processes (315 seconds) plus four
session processes (180 seconds), within the unchanged hosted job budget.
Actual total work is unchanged by splitting; no fault points are dropped.

Apply the namespace, object, dirty-buffer, input, read and backing limits for
the selected layout. Bind qualification to the exact source and fixture
receipts. Installed-client handle and cache behavior and physical power-loss
coverage belong to the release qualification matrix.
[Release verification matrix](RELEASE_EXECUTION_PLAN.md#current-gate-ledger)


## Path admission before ownership copies

The context layer validates each virtual path against the selected image format
before backing lookup or copying the caller's view into a mutation. The legacy
validator checks a 240-byte path cap. Indexed volumes validate UTF-8 and use
the on-media profile's bounds. Open and lookup accept the root. Regression
cases exercise traversal, reserved names, empty mutation paths and each
format's length boundary. Directory enumeration checks the identity of the
owned context.
[Indexed name profile](INDEXED_NATIVE_VOLUME.md#name-profiles)


## Real synchronized Flush addition

File-context and volume Flush both run a shared-image checkpoint barrier with
metadata and namespace checks before and after the flush. The handle form can
use a cleaned context up to Close. Stale contexts reject before I/O. Validate
cached, mapped and write-through behavior through the installed client.
[Flush contract](NATIVE_FLUSH.md)

## Explicit Windows basic metadata ownership

NATIVE_BASIC_METADATA.md adds stamped creation and per-context full tuple
query/update. The new open overload accepts a separate already-authorized
NativeBasicAccess; the old overload grants no attribute-write permission.
Data-write and basic-metadata-write grants cannot imply one another.
Contexts remain owned through Cleanup until Close; update failure retains
them and fences. These APIs do not implement ACL authorization or automatic
Windows write/cleanup timestamp policy and do not expose the raw writer.

## Requested automatic Cleanup metadata

Cleanup can now combine requested archive/time effects with unlink atomically.
Duplicate request booleans retain the first successful stamp; conflicting
actions reject. Latches/cleaned state advance only after durable success,
without post-commit allocation. Implicit FSD effects are separate from explicit
attribute grants. Contexts and late paging remain valid until Close.
The Cleanup metadata contract defines clocks, missing tuples and failure tests.
The Windows callback bridge reports lifecycle failure to the owning controller
through its fence. The owner retains context until the dispatcher can retire.
[Cleanup metadata](NATIVE_CLEANUP_METADATA.md) ·
[Owned controller](WINFSP_OWNED_CONTROLLER.md)

## Owning data and requested metadata together

write_with_metadata and truncate_with_metadata require the owned context's
data-write grant and route trusted effects through one native transaction.
Explicit full-tuple setters still require separate attribute-write permission.
Rename/path reuse and detached late paging retain stable identity; storage
failure retains contexts and fences. See NATIVE_MUTATION_METADATA.md for
accepted-zero, clocks, tuple absence, fault oracles and remaining adapter gates.

## Owned mutation results without post-commit I/O

write_result and truncate_result return staged inode/size/basic/lifetime facts
together with the acknowledged transaction and accepted counts. They preserve
the same context grants and late paging/retirement rules; failures retain
contexts and return no success. NATIVE_MUTATION_RESULTS.md specifies the
nonthrowing output and active post-barrier storage-denial tests. These facts
are not a complete Windows allocation/security/FileInfo implementation.


## Owned descriptor access

NATIVE_SECURITY.md adds distinct already-authorized descriptor read and FULL
replacement grants through a new open overload; original signatures/layouts
remain. Data/basic grants do not confer those rights. A trusted creation overload
publishes file/basic/descriptor together. Stable contexts retain descriptors
through rename/unlink until final Close, with existing fencing and no raw writer
access. Full replacement is not a substitute for Windows per-part checks.


## Explicit provisional overwrite protocol

The historical open/create methods above still create active contexts with
real Cleanup requirements. The separate prepare_overwrite path now admits
unresolved Open/Overwrite ownership, blocks ordinary I/O/deletion, and permits
healthy cancellation Close without storage I/O or fabricated Cleanup.
Successful overwrite waits for an explicit trusted adoption declaration;
poisoned ownership is retained. NATIVE_PROVISIONAL_OPEN.md specifies the
phase/peer/capacity rules, actual SDK dispatch tests and remaining adapter gates.


## General preparation and initial option

prepare_open and create_prepared now use the same healthy-cancellation protocol
without requiring overwrite. NativeInitialDeleteAccess is separately checked
initial authority, not ordinary DELETE access or immediate durable intent.
Cleanup combines effective pending/metadata/unlink; fixed latch provenance
tracks safe nonempty-directory runtime state and cancellation independently
of older explicit requests. NATIVE_INITIAL_DELETE.md specifies this behavior
and the source-qualified adapter/delivery gates still required.

### Owned native reservations

allocation_info and allocation_usage expose verified native capacity facts; reserve_result requires data-write ownership and uses the same terminal/context-retention rules. Provisional mutation remains denied, and detached ownership retains reservations until final retirement. NATIVE_ALLOCATION.md distinguishes these units from disk/Windows AllocationSize. Captured reservation results need no post-publication query. No writable callback or host permission is added.

### Storage-aware events

NATIVE_ALLOCATED_EVENTS.md adds prepared storage creation, separately granted storage-aware overwrite, captured write/truncate reservation facts and cleanup_event. Old APIs/layouts remain. Initial delete is still volatile until real Cleanup; healthy provisional cancellation preserves complete created/overwritten state with no I/O. A duplicate successful Cleanup also matches its trim bit. Trim metadata/latches/ownership update only after durable success; failure keeps contexts/fencing. No new worker, thread, service, callback table, mount or automatic PC test is introduced.

### Data-output preflight

mutation_info checks active context/data-write ownership before backing reads and returns verified bounded storage facts for the Windows bridge's output preflight. It does not grant data/basic/security access, adopt provisional contexts or mutate a reservation. NATIVE_WINDOWS_IO.md preserves serialized ownership, late paging, no post-publication query and terminal no-retry/context-retention behavior. Actual writable driver/helper and physical allocation remain separate gates.

## Optional compressed-extent advice

The separate [Windows LZ4 advice bridge](NATIVE_WINDOWS_LZ4_ADVICE.md) adds explicit forwarding without changing original APIs, ownership, output preflight, publication or recovery. Its new source-bound cases are pending; normal writes start no GPU work.

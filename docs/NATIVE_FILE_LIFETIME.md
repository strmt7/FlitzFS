# Persistent native delete intent and detached inodes

The native session owns per-open file contexts and the writable WinFsp adapter
maps Cleanup and Close to this lifetime protocol. The same native engine can
verify and recover the selected image independently of the Windows adapter.
[Native session](NATIVE_FILE_SESSION.md) · [Writable adapter](NATIVE_WRITABLE_ADAPTER.md)

Indexed native capability 2 uses the same owning session and records lifetime
state directly in the paged store. Large already-closed files enter a durable
retirement queue. The indexed format page specifies its wire fields, restart
semantics and bounded reclamation. The legacy layout retains the transactions
described below. [Indexed file lifetimes](INDEXED_NATIVE_VOLUME.md#indexed-file-lifetimes)

## State transitions and data ownership

A linked inode normally has a nonzero parent and a visible name. The following
operations use the same native private staging and replicated three-barrier
commit path as file writes:

| Operation | Required state | Durable result |
|---|---|---|
| set_delete_pending(id, true) | Linked non-root inode; directory empty | Name/data retained; pending intent recorded |
| set_delete_pending(id, false) | Linked inode | Intent canceled; name/data retained |
| unlink_inode(id) | Persisted pending intent | Name/parent removed; all extents retained under the same ID |
| write_inode / truncate_inode | Existing regular inode, including detached | Verified atomic mutation under that ID |
| retire_inode(id) | Detached inode AND all caller file contexts retired | Remove live references; retain old physical records/snapshots |

A repeated mark/cancel with the same value and repeated unlink of an already
detached inode are no-ops. A missing/retired inode remains not_found and can
never redirect to a replacement using its former name. Unlink without intent,
retiring a linked inode, canceling an already detached inode and root lifecycle
mutation fail before backing writes. A pending directory cannot receive new
children. Ordinary rename/remove or replacing a pending inode cannot bypass
the lifetime protocol.

The detached node has parent zero, an empty name and an empty stat path. Its
non-root inode ID plus inode_state.unlinked distinguish it from the root.
There is no invented hidden path. Pathname enumeration cannot find it, while
inode I/O and retained snapshots still read its verified bytes. Data changes
through that ID cannot affect a newly created file at its old name.

Retirement is COW reference removal, not physical trimming, secure erasure,
reclamation or destruction of retained snapshot data. The existing history cap
and source-preserving compaction rules still apply. No actual Windows open
context count is inferred by the persistence library.

## Caller responsibilities and Windows integration

The stable WinFsp v2.2 interface distinguishes deletion eligibility from
Cleanup and permits repeated disposition changes. Further I/O can arrive
after Cleanup, including after an unlink. Final Close releases the context
after the kernel's last reference to it. These boundaries determine when the
filesystem can record intent, remove the name and retire the detached payload.
[WinFsp v2.2 interface](https://github.com/winfsp/winfsp/blob/ada6de157df4fa99f5a866b6ac7af66918d6d838/inc/winfsp/winfsp.h) ·
[Close request](https://github.com/winfsp/winfsp/blob/ada6de157df4fa99f5a866b6ac7af66918d6d838/src/sys/close.c#L62-L92)

The session retains per-open identity and counts, applies the selected
disposition policy and keeps a cleaned handle available for later paging I/O.
The writable adapter serializes native transactions and resolves both Cleanup
and Close against its owned context table. A durability failure during either
void callback fences the session and leads to offline handling. Budgeting
capacity before the callback is an open qualification requirement.
[Cleanup capacity and failure handling](NATIVE_CLEANUP_METADATA.md#capacity-before-cleanup)

## Closed-session recovery

NativeFilesystemSnapshot::inode_state reports pending/detached state and the
ordinary inode metadata. needs_session_recovery reports whether any such state
exists. Public snapshot/open still verify ALL live records, including detached
payloads. Independent CPU inspection remains possible without a GPU or driver.

Ordinary NativeFilesystemWriter::resume rejects unresolved lifetime state
before any native deletion/publication. It does not guess that an old handle
is gone because a name disappeared or enough time elapsed.

`resume_closed_session` is the entry point for exclusive recovered backend
ownership after all previous file contexts have retired. A Windows owner must
confirm dispatcher and worker teardown before calling it.

The legacy layout resolves its pending and detached deletion set in one native
transaction. Indexed recovery processes one old owner per commit and can queue
large closed files for bounded retirement. A durable step leaves either its
previous or complete new state. Earlier snapshots retain their immutable
records, and independent CPU inspection can report unresolved lifetimes before
a writable restart. [Indexed restart semantics](INDEXED_NATIVE_VOLUME.md#indexed-file-lifetimes)

Once Close queues an already-retired inode, background reclamation can defer
on a prepublication provider capacity refusal. The volume stays available,
and a later admitted turn can retry when the provider has room. The selected
checkpoint and outstanding work survive the refusal. A caller can also offer
one bounded interior retirement against the same refused image and generation.
The usual inode retirement priority resumes after that offer completes.
The hosted WinFsp SDK fixture and the CPU control drained both batches
of a 65-extent inode at the original ceiling after releasing four mapped
units in one turn.
[Background retirement capacity](evidence/cloud-dense-lifecycle-reserve-2026-12-04.json)

A CPU snapshot can estimate the pending reaper work at its checked
checkpoint. A zero-inode request returns the cached queue count. A
larger request reads up to the supplied number of retirement markers
and counts their indexed extents. If the request covers the queue, the
estimate is the number of remaining commits. A partial request gives a
lower bound by counting at least one required commit per uninspected
inode. The serialized file session offers the same estimate for its
active checkpoint and shares checked metadata reads within the quote.
[Checked backlog estimate](evidence/cloud-checked-reaper-backlog-2026-12-04.json) ·
[Serialized quote comparison](evidence/cloud-owner-reaper-backlog-2026-12-04.json)

## Internal namespace capability and compatibility

The ordinary format remains FLTXNS01 with format field 1 and zero flags.
Ordinary path/inode I/O that never needs lifecycle state retains those bytes.
The first actual intent/retention transition selects FLTXNS02 and format field 2.
The selection is sticky even after all flags are cleared or retired.

All existing header sizes, inode sizes, extent encodings and limits remain.
The only new inode field is the previously reserved u32 at inode offset 20:

| Bit | Meaning |
|---:|---|
| 0 / value 1 | Linked inode has persistent delete intent |
| 1 / value 2 | Detached inode; no parent/name, payloads remain live |

Unknown bits, both bits together, root flags, flags under format 1, a magic/
format mismatch, named/parented detached nodes and linked children of pending/
detached directories are rejected. All remaining reserved bytes stay zero.
Format 2 requires replicated current checkpoints; a digest-valid downgrade to
historical single-root publication is rejected.

Namespace-format capability is distinct from object root format 2 and is not a
product version/release. Object records/codecs/root publication are unchanged.
Older namespace-v1-only readers reject FLTXNS02 explicitly; use the matching
CPU recovery library. The new reader retains v1 support. Historical
NativeFileInfo, NativeFileMutation and NativeFsCommit layouts remain unchanged.

## Legacy bounds and configured qualification

Detached/pending nodes and their extents count against the SAME 256-inode,
255-nonzero-extent and 16 MiB decoded-live ceilings. The 64 KiB namespace limit,
46,128-byte worst-case encoding proof, 63 dirty buffers, 1 MiB per-write,
4 MiB transaction and 64 MiB physical-history limits remain. The capability
uses existing reserved bytes and adds no per-node stored allocation.

Closed-session completion visits at most 256 nodes, stages metadata and erases
at most 255 payload references plus the one namespace put. It has no data
payload copy, unbounded queue, scan of sparse holes, timer or background worker.
Every actual lifecycle change retains all three persistence barriers.
Advisory learning/GPU work cannot change any of these safety decisions.

The dedicated raw/automatic-codec suite configures tests for intent/no-op/
cancellation, directory eligibility, rename/remove bypass rejection, detached
I/O through pathname reuse, zeroed shrink/regrow, retained snapshots, explicit
closed-session admission, unrelated-data preservation and continued CPU writes.
Digest-valid malformed flags/graphs/capabilities and publication downgrade are
negative cases.

For mark, cancel, detach, detached append, retirement and closed-session finish,
the suite observes every write/flush and injects every boundary under each of
the three existing persistence-failure modes. Recovery must match the complete
old or new state and retain unrelated acknowledged bytes before continuing.
Windows projection tests create separate NEW pending/detached images, verify
them with the CPU reader, and require read-only admission rejection without
altering either source. Existing native, 976-case hosted process, codec,
sanitizer, relocated CPU and mounted read/recovery checks remain required.

These are configured checks until exact-commit hosted results are inspected.
They are not physical power-cut, full Windows handle lifetime, writable app,
latest Windows 11 client or live AMD acceleration qualification.


## Bounded campaign correction

At 40ea0774a5484d3b18f4cca947b0093862104cd2, native Windows and CPU lanes
passed, but ASan/UBSan stopped the combined lifetime test at its 45-second
process limit. No sanitizer error was reported before the timeout; that is
not a complete sanitizer qualification. The gated mount job was skipped.

The same cases now run as four explicit, sequential CTest processes:
invariants/metadata/capacity, mark+cancel faults, detach+write faults, and
retire+closed-session faults. Every fault group still covers raw and automatic
mode, every observed I/O boundary and all three failure modes. Each process
retains the 45-second limit; the explicit suite ceiling is four times 45 seconds,
inside the existing job budget. No production or child-process limit changes.

Each completed phase/mode prints its actual I/O-step and fault-case counts,
requiring exactly three cases per step. The twelve distinct phase/mode receipts
plus the invariants completion must be inspected in the exact-commit CI logs.
There is no skip, timeout widening, dropped data case or unsanitized substitute.


## Owning context layer addition

NATIVE_FILE_SESSION.md now specifies an exclusive native context owner,
per-open delete aggregation/latching, retained post-Cleanup I/O and last-owned-
Close retirement. It does not attest old external/kernel context retirement
or enable mounted writes. Core closed-session admission still requires the
future helper's independent dispatcher/process retirement evidence.

The passing two-phase sanitizer group at a30af8a3ad0d36f506ca302f0e2b60817a45f5ff
reached 43.91 seconds under its 45-second cap. The next configuration gives
each of the SIX phases its own sequential process, retaining raw/automatic
modes and all 2,064 cases. With invariants there are seven processes, each
still limited to 45 seconds; explicit suite ceiling 315 seconds. No production,
child-process or per-test limit widens and no covered case is omitted.

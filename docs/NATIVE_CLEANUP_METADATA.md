# Native automatic Cleanup metadata

The writable WinFsp adapter applies automatic metadata and deletion requests
through the native session at Cleanup. The read-only adapter has its own
callback table. The section below records the ABI used to build the bridge.

## Current primary source and callback contract

The hosted workflow pins stable WinFsp v2.2 to
`ada6de157df4fa99f5a866b6ac7af66918d6d838`. Its dispatcher calls Cleanup and
Close through void callbacks and returns `STATUS_SUCCESS` for each. The
Cleanup dispatch forwards Delete (0x01),
SetAllocationSize (0x02), SetArchiveBit (0x10), SetLastAccessTime (0x20),
SetLastWriteTime (0x40) and SetChangeTime (0x80). FSD per-descriptor state
determines the requested automatic effects. Cleanup is best effort during
shutdown; the engine cannot promise a stamp for a callback never delivered.
[ABI and flags](https://github.com/winfsp/winfsp/blob/ada6de157df4fa99f5a866b6ac7af66918d6d838/inc/winfsp/winfsp.h#L348-L421) ·
[Dispatcher](https://github.com/winfsp/winfsp/blob/ada6de157df4fa99f5a866b6ac7af66918d6d838/src/dll/fsop.c#L985-L1009) ·
[Cleanup request](https://github.com/winfsp/winfsp/blob/ada6de157df4fa99f5a866b6ac7af66918d6d838/src/sys/cleanup.c#L107-L144) ·
[Close request](https://github.com/winfsp/winfsp/blob/ada6de157df4fa99f5a866b6ac7af66918d6d838/src/sys/close.c#L62-L92)

Qualification covers the exact FSD effects exercised by each Windows fixture.
Track per-open `SetFileTime` suppression and restoration, cached or mapped
writes, and delivery during cancellation or shutdown against the selected
client and WinFsp build. [Windows metadata coverage](WINDOWS_NATIVE_METADATA.md)

## One durable operation

NativeCleanupMetadata carries requested archive/access/write/change booleans
and one nonnegative 100-nanosecond UTC value. Time must fit INT64_MAX. If no time
is requested, utc_time must be zero. Zero is an actual requested time, never a
preserve sentinel. Pure invalid clocks reject before backing I/O.

NativeFilesystemWriter::cleanup_inode selects the stable inode, copies its
existing optional tuple, applies only requested times and ORs ARCHIVE only
for a regular file. Creation and all other fields remain unchanged. Directory
archive requests are ignored, matching the selected reference behavior.
A meaningful effect requires a present tuple; missing original times/attributes
are not fabricated. Directory archive alone does not upgrade a legacy image.

Requested metadata and optional unlink share one private Stage and the normal
replicated three-barrier transaction. No name/data/basic intermediate state is
published. Identical final values without unlink do not publish. Existing
namespace encodings, legacy bytes, sticky FLTXNS03, resource ceilings, data
integrity, retained snapshots and terminal I/O behavior are unchanged.

## Owning contexts and duplicate delivery

The owning session exposes an overload of cleanup(handle, delete, effects).
The original overload supplies no effects. The session verifies ownership and
authorized persisted delete intent, reserves any latch before publication,
then performs the combined durable operation. Only after success does it
change cleaned/latch state. These updates allocate nothing and cannot throw.

A duplicate with the same delete/request booleans is idempotent even if a
later valid event time is supplied: the first successful stamp is retained.
Conflicting duplicate actions reject. Invalid clocks reject first. Contexts
remain owned through late paging reads/writes/truncates until Close; ordinary
late data I/O preserves the tuple. Final Close retains its existing exclusive
retirement rules. Earlier snapshots remain valid.

Trusted FSD effects apply to the adapter's resolved open context independently
of the explicit `WRITE_ATTRIBUTES` grant. Explicit user `SetBasicInfo` uses
its metadata-write grant.

## Windows user-mode failure bridge

The bridge reads `GetSystemTimeAsFileTime` once when the flags request a
timestamp. Archive-only work skips the clock. The original SDK entry rejects
allocation flags. The writable adapter uses `dispatch_native_allocated_cleanup`
to apply tracked reservation trimming and to coalesce access-time-only updates
within one hour. Both entries reject unknown flags before clock or storage
access. The allocated entry also rejects simultaneous trim and deletion.

`NativeCleanupOutcome` reports application, unsupported flags, clock rejection
or engine failure. On engine failure the bridge fences the owning session before
returning. The adapter marks the volume for offline handling, and the controller
handles the dispatcher outside the callback. Windows still receives success
from the vendor dispatcher for a delivered Cleanup. Durable state and the
volume's offline result determine whether the requested effects were applied.
[Allocated event bridge](NATIVE_ALLOCATED_EVENTS.md)

### Capacity before Cleanup

The data append and each later Cleanup can need independent physical space.
At the same modeled 64 KiB failure unit and provider ceiling, retiring two,
four or six allocation units funded a data write followed by zero, one or two
metadata updates from separate open contexts. Every arm recovered the newly
acknowledged bytes and the last published timestamp from the same ceiling.
The current writable parameters request Cleanup for unmodified opens too.
Include access-time-only requests that survive the one-hour coalescing rule
when pricing the live contexts.

For a future admission policy, budget the effects of every live context that
can still request a durable update. Bind the accounting to the selected image,
allocation map and context lifetime, and reprice it after intervening commits
or an image switch. Verify repeated writes on one context, overlapping contexts
on an inode, different inodes, delete and trim requests, and writes that arrive
after Cleanup. Compare first-attempt status, peak EOF, fences and independent
recovery before enabling an automatic policy. [Capacity replay](BENCHMARK_PROTOCOL.md#measure-cleanup-allocation-at-a-full-provider-ceiling)

### Funding a full handle lifetime

Delete-on-close can publish two distinct transitions. Cleanup durably removes
the name, then the last Close retires the detached inode. A recoverable
provider refusal between those transitions leaves a detached inode for
closed-session recovery. Allocation trim can publish alongside timestamps in
one Cleanup, while ordinary Close can then release the context without a write.

Compare two designs on the same acknowledgement trace. One reserves confirmed
reusable units inside EOF and debits them as ordinary mutations and required
Cleanup operations publish. Its owner must keep reserved units out of other
allocation and tail retirement until the obligation ends. The other uses the
durable detached marker to defer final inode retirement after the last paging
context leaves. It still funds unlink and trim before acknowledgement. Bound
the retirement backlog and test a crash between context release and the next
maintenance turn. In both designs, charge any existing owners and held readers
against the same map, then verify the selected namespace, detached state and
independent writable recovery after every admitted boundary.
The modeled detached restart needed two additional units, so a deferred
retirement design also needs a funded restart path.
[Full handle lifetime capacity](evidence/cloud-dense-lifecycle-reserve-2026-12-04.json)

The hosted driver-free SDK fixture passed both paths at the same ceiling.
The SDK returned success in both cases. The unfunded session went offline
and retained its prior timestamps. The funded session closed normally and
recovered the new timestamps with the same acknowledged data.
[SDK bridge evidence](evidence/cloud-dense-lifecycle-reserve-2026-12-04.json) ·
[Hosted native job](https://github.com/strmt7/FlitzFS/actions/runs/47409546966/job/145309056034)

The disposable mounted Win32 trace used four retired allocation units to
fund a 4 KiB write, its explicit flush and subsequent timestamp updates
through CloseHandle. The provider stayed at a 3,014,656-byte ceiling.
Independent CPU inspection and a fresh writable reopen agreed on both
timestamps, the acknowledged payload and the original EOF.
[Mounted Cleanup evidence](evidence/cloud-mounted-retirement-pressure-2026-12-04.json) ·
[Hosted mounted job](https://github.com/strmt7/FlitzFS/actions/runs/47412538162/job/145343821703)

## Bounded qualification

Four sequential CPU CTest groups cover raw and automatic compression:
all sixteen request masks, untouched/creation fields, zero/invalid clocks,
legacy absence, duplicates, cross-context deletion/latches, late paging and
every observed write/barrier fault in retain, latch and unlink phases.
Independent CPU recovery checks complete old/new metadata and lifetime state,
acknowledged unrelated bytes, retained snapshots and combined continuation.

The Windows-only SDK test calls the actual FspFileSystemOpCleanup export with
stack request/response/interface structures and real per-open context mapping.
It creates no filesystem object, volume, mount, dispatcher or driver.
Nine cases cover one-clock effects without attribute grant, archive-only work,
atomic delete, unsupported allocation/flags, missing/invalid clock, backend
failure, terminal retry prevention and the real Windows clock.

Each test process keeps the existing 45-second limit; no data, namespace,
queue, memory or mount limit is increased. Configured tests require exact-commit
executed receipts before they count as passing evidence. Windows Server VM
results are not latest Windows 11 client qualification. Physical power loss,
full Windows policy/security/allocation, writable mount/app, live AMD benefit,
scaling/reclamation, redundant payload repair and automatic learning remain
separate required work. Nothing runs on the owner's PC.

## Executed hosted checkpoint

The engine checkpoint 63c9caa1cb65616f6ee98ddd8e095a36ca0ceefc passed 209
Cleanup invariants and 1,026 modeled Cleanup write/barrier failures on Windows
and under sanitizers. Every raw/automatic retain/latch/unlink trace contained
57 I/O steps, with 171 failures per trace. Its actual Windows writer campaigns
retained all 712 metadata and 976 legacy termination cases. This commit's
overall CPU run failed while compiling the new SDK test: MSVC C2466 rejects
aggregate initialization of the vendor flexible Buffer[] structs.

Commit 7dfd92ddda38980b2971c96c62c80aea8d97de2e changes only that test's
fixed-header initialization, with trivial-copyability assertions. Windows
native job 129548757829 passed all 50 entries, including all nine actual SDK
Cleanup cases and the existing Windows basic API oracle. Worker handle totals
were 94 before and after. Sanitizer job 129548758105 passed all 43 entries,
retaining 209 Cleanup invariants, 1,026 Cleanup faults, 400 basic invariants,
1,038 basic faults, 2,064 lifetime faults, 1,026 context faults and 271 Flush
checks. The process campaign sources remain byte-identical to 63c9caa.

Windows metadata job 129546823785 executed two 356-case partitions in
46.646/47.127 seconds. Legacy job 129546820382 executed two 488-case partitions
in 68.743/68.805 seconds. Their results remain bound to the executed 63c9caa
commit; source parity is not a claim that untriggered jobs reran at 7dfd92d.
No owner-PC operation, writable mount or live GPU was performed.

The corrected checkpoint's read-only mount job 129550973558 passed actual
native image reads/mapping/enumeration/write rejection, persisted inode/basic
metadata, source parity, confirmed helper termination and independent CPU
recovery/remount. Normal/recovery exit codes were zero; intentional kill
reported 1460 with confirmed exit. Peaks were 6,197,248 / 6,201,344 /
5,226,496 bytes. All three triggered workflows at 7dfd92d succeeded.
The selected candidate's driver signature remained valid Microsoft WHCP;
its provenance explicitly reports windows11_policy_qualified=false. These
Server results add no client, writable-mount, live GPU or owner-PC permission.

## Tracked allocation evidence

The allocated bridge applies tracked native reservation trimming in the same
transaction as metadata. The SDK lifecycle checks measure repeated owner
release and handle counts. Backing admission, physical allocation and Windows
11 client behavior have separate qualification evidence.
[Native allocated events](NATIVE_ALLOCATED_EVENTS.md)

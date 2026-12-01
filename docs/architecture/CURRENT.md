# Current FlitzFS architecture

The diagrams trace the implementation reconciled on 26 November. An owned
Windows memory backing can carry its checked replicas through both
writable reopen fences with an unchanged content revision. The Windows
controller can resume checking an interrupted AMD reply and publishes only a complete verified
window. Fresh indexed memory volumes use inline short data and both compact
checkpoint layers. The persistent factory declares a different failure contract.
The subsequent paired-volume planner gives a qualified private workspace
its own memory allowance at a funded cold-seal opportunity. It retains
the checked inactive range for the protected base and writable tail.
[Cold-seal flow and current reconciliation](../RELEASE_RECONCILIATION_2026-11-26.md#protected-placement-evidence) ·
[Layout and verification evidence](../evidence/windows-owned-packed-reclaim-2026-11-25.json) ·
[Revised architecture](TARGET.md) ·
[December source review](REVIEW_2026-12-01.md)

## 1. Process and build boundaries

Windows applications reach a mounted volume through the WinFsp driver and its
user-mode dispatcher. The experimental helper currently hosts the writable
adapter and its controller in the same process as the window and tray. The
standalone CPU CLI exposes archive, catalog, and native volume recovery.

```mermaid
flowchart TD
    App["Explorer / Win32 applications"] --> FSD["WinFsp filesystem driver"]
    subgraph Helper["Experimental FlitzFS volume app process"]
        SDK["WinFsp DLL and dispatcher"]
        UI["Window and tray"] --> Control["VolumeController command owner"]
        Control --> Preview["Unmounted memory preview"]
        Control --> Attachment["WinFspVolumeAttachment"]
        Attachment --> Owner["WinFspVolumeController and session"]
        SDK <--> Adapter["WinFspNativeWritable"]
        Owner --> Adapter
        Adapter --> IO["NativeFileSession and indexed engine"]
        Preview --> IO
        Owner --> Maintenance["Maintenance host and route acquisition"]
        Maintenance --> IO
    end
    FSD <--> SDK
    IO --> Provider["Memory or qualified ordinary volume-file provider"]
    Maintenance -. "qualified request" .-> AMD["Separately supervised optional AMD worker"]
    CLI["CPU CLI"] --> Stream["Legacy single-stream / catalog tools"]
    CLI --> Inspect
    Inspect["Independent native CPU inspection API"]
    Inspect --> Provider
```

The portable core and CLI can build independently of the Windows app, the WinFsp
SDK and the ROCm worker. Explorer attachment, persistent file controls and
installed AMD acquisition have separate build inputs. The read-only catalog
callback adapter also remains a separate path. [Build options](../../CMakeLists.txt#L34)
· [app targets](../../CMakeLists.txt#L1397) · [Windows backings](../WINDOWS_VOLUME_BACKENDS.md)
· [Native CPU commands](../PERSISTENT_VOLUME_FILE.md#recover-files-with-the-cpu-diagnostics)

## 2. Attach, stop and keep ownership

The file path uses an exclusive operating-system handle and an indexed audit
before a writable reopen. The memory path keeps its backing while detached so
the same volume can be attached again. An unconfirmed stop retains ownership and
blocks another attach.

```mermaid
stateDiagram-v2
    [*] --> Empty
    Empty --> Starting: Attach with qualified runtime and fresh mount location
    Starting --> Attached: Preflight, create, bind, start dispatcher, set mount point
    Starting --> Detached: Failure with retained backing and confirmed retirement
    Starting --> Blocked: Retirement or mount removal uncertain
    Attached --> Stopping: Detach or fault
    Stopping --> Detached: Deferred work drained, dispatcher stopped, mount absent
    Stopping --> Blocked: Retirement or mount removal uncertain
    Detached --> Starting: Reopen retained backing and start a new session
    Detached --> Empty: Explicit close releases backing
```

Fresh adapter creation can fail before any backing is retained. A user-mode
runtime DLL is checked beside the application, and the mount lifecycle holds
the adapter until after dispatcher stop and deletion. The persistent file
backing in the Explorer helper is a local NTFS file under the qualified
contract. New files use packed placement when capacity covers both virtual
image ranges, the reserved catalog and the packed directories. The exclusive
open selects the effective contract for existing packed or sparse files.
New volumes in either placement initialize the checked inline-file feature.
Reopen preserves the selected namespace capabilities.
[Runtime and backing selection](../../src/windows/volume_app_winfsp.cpp#L67)
· [attachment and retirement](../../src/windows/winfsp_volume_attachment.cpp#L55)
· [dispatcher lifecycle](../../src/windows/winfsp_session.cpp#L101)
· [file-selection evidence](../evidence/helper-file-selection-2026-11-21.json)

## 3. Windows foreground write, with or without a GPU candidate

All native callbacks enter through the adapter's foreground accounting and
control lock. The current deferred service accepts at most one pending native
write. A conflicting entry can force CPU completion while the optional
worker is retiring. The independent storage commit determines status, transferred
bytes and file information in either route.
The SDK drives the deferred-write activation used in this diagram. The
ordinary helper has automatic installed acquisition entry points for
eligible read-ahead and collective work.
[Route activation](../../src/windows/winfsp_controller.cpp) ·
[SDK activation tests](../../tests/test_native_deferred_write_sdk.cpp)

```mermaid
sequenceDiagram
    participant W as WinFsp dispatcher
    participant A as Writable callback adapter
    participant D as Optional deferred-write owner
    participant G as Bounded AMD worker
    participant S as NativeFileSession and indexed writer
    participant P as PagedObjectStoreWriter
    W->>A: Write with context, range and flags
    A->>A: Account foreground, enter control, drain pending if needed
    alt Eligible, offered route and admitted request
        A->>D: Validate handle, copy immutable source, save request hint
        A-->>W: STATUS_PENDING
        D->>G: Optional candidate computation
        alt Admitted fresh result
            G-->>D: Framed LZ4 candidates
            D->>D: Independent CPU decode and byte check
        else Declined, stale, failed, canceled or foreground drains
            D->>D: Select CPU and request worker cancellation
        end
        D->>S: Dispatch native write with usable candidates or CPU input
        S->>P: Publish affected records and roots
        P-->>S: Committed result or failure
        D-->>W: Attempt one matched native response
        D->>G: Confirm retirement before reuse
    else Ordinary synchronous dispatch
        A->>S: Resolve context and write with CPU path
        S->>P: Publish affected records and roots
        P-->>S: Committed result or failure
        A-->>W: Status, byte count and file information
    end
```

An explicit Flush goes through the same callback boundary and invokes the native
file/volume flush. Its effect on Windows-cached and mapped writes is a client
qualification question. The controller implements a foreground route offer.
At this baseline its callers are SDK tests. The separate live indexed write
fixture exercises real AMD through the native write bridge.
[Callback entry and drain](../../src/windows/winfsp_native.cpp#L418)
· [read, write and flush callbacks](../../src/windows/winfsp_native.cpp#L581)
· [deferred completion and response](../../src/windows/native_deferred_write.cpp#L157)
· [foreground route offer](../../src/windows/winfsp_controller.cpp#L443)
· [hardware write evidence](../evidence/amd-fresh-completion-observation-2026-11-21.json)

### Overlapping client flushes

The external Win32 client ran a cached write and a mapped write on separate
files. It flushed the mapped view and then called `FlushFileBuffers` on that
file. Both file-handle flush calls overlapped in the client. The mount owner's
serialized publication protocol still governs which generation becomes visible.

```mermaid
flowchart TD
    Cached["Cached client edit"] --> CachedFlush["Flush cached file handle"]
    Mapped["Mapped client edit"] --> View["Flush mapped view"]
    View --> MappedFlush["Flush mapped file handle"]
    CachedFlush --> Owner["WinFsp and serialized native publication"]
    MappedFlush --> Owner
    Owner --> Ack["Client records both successful file flushes"]
    Ack --> Cut["Terminate the owned helper"]
    Cut --> Verify["Independent CPU reader checks both edits and untouched bytes"]
    Verify --> Resume["Fresh writable mount and allocation settle"]
```

The packed and sparse guest traces each exercised three cycles. The process
cut after both acknowledgements occurred in cycle two. The durable-media gate
uses a separate failure campaign. [Mounted flush receipt](../evidence/windows-mounted-mixed-flush-recovery-2026-11-23.json)

## 4. Durable authority and advisory storage

The volume selector chooses one image identity and carries a minimum checkpoint
and namespace sequence. The paged image root selects its own object tree. Inode,
name, extent and lifetime records share that tree through typed key domains.
The image must hold the bytes required for decoding. Optimization state and
coherence postings can be rebuilt from the selected image.

```mermaid
flowchart LR
    V["Two outer selector slots, legacy or compact"] --> Image["Selected indexed paged image"]
    V -. "staged publication can select" .-> Alternate["Alternate image when provider supports it"]
    Image --> R["Paired image checkpoint slots, legacy or compact"]
    R --> Tree["Checked paged object tree and mirrored metadata references"]
    Tree --> Names["Directory-name and ordinal records"]
    Tree --> Inodes["Inode, attributes and lifetime records"]
    Tree --> Extents["Sparse extent mappings"]
    Extents --> Bank["Mirrored authoritative payload records"]
    Extents --> Base["Protected immutable bases / packed objects"]
    Advisory["Reserved optimization state (governance and progress)"] -. "may pin catalog identity" .-> Coh["Independent coherence catalog"]
    Coh -. "nominates candidates" .-> Extents
```

The memory provider reserves address space and commits pages on demand under a
shared resource domain. New indexed memory volumes can use compact selector
and image-root slots, with each pair spaced by the provider's qualified
failure unit. A folded sealed replacement preserves its legacy image
prefix and reserves workspace for that geometry before building. Paired
volume files use legacy selector slots and can hold image and catalog
regions with independent lifetime pins. A linear file placement is also
readable under its narrower contract. [Memory allocation](../../src/windows/memory_volume.cpp#L79)
· [file regions](../../src/native_volume_file.cpp#L376)
· [selector binding](../VOLUME_HEAD.md#compact-external-encoding)
· [paged-root binding and recovery](../PAGED_OBJECT_STORE.md#compact-mirrored-roots)
· [typed records](../../src/native_indexed_volume.cpp#L22)
· [coherence backing](../../include/flitzfs/indexed_coherence.hpp#L92)

## 5. Indexed transaction and failure boundaries

Path updates layer an indexed transaction over the paged writer. The writer
stages append records and changed tree paths, validates newly written payload
replicas and publishes a root pair. The store updates its logical state only
after publication. This sequence illustrates a modifying, mirrored commit.

```mermaid
sequenceDiagram
    participant N as IndexedVolumeTransaction
    participant P as PagedObjectStoreWriter
    participant I as Qualified StoreByteIo
    N->>P: Checked mutations and optional name edits
    P->>P: Place frames and changed pages in fresh bank pairs
    P->>I: Admit range and reserve write allowance if applicable
    P->>I: Append contiguous primary and peer runs within each bank
    P->>I: Seal padding and append metadata pages
    P->>I: Read both banks and CPU-check each new record
    P->>I: Flush newly reachable objects
    P->>I: Write first new checkpoint slot and flush
    P->>I: Write peer checkpoint slot and flush
    alt All publication calls succeeded
        P->>P: Advance in-memory generation and append floor
        P-->>N: Return committed transaction
    else Write, readback or publication failed after mutation
        P->>P: Poison writer
        P-->>N: Return failure and require verified recovery
    end
```

The foreground writer and staged reconciliation assemble adjacent prepared
frames from the same allocated replica stream. The shared mapper stops
each I/O at the bank boundary. Foreground verification independently
reads both banks, checks each frame against its descriptor and decodes
encoded data on the CPU. A degraded read prevents publication even if
later diagnostic reads pass. Sparse gaps, oversized records and refused
scratch allocation use the scalar writer. Staged reconciliation checks
the candidate in its existing verification phase.
[Packed transaction evidence](../evidence/windows-mirrored-transaction-runs-2026-11-25.json) ·
[Frame assembly and verification](../../src/paged_store.cpp)

Fresh indexed images can put new index pages after the payload in the
same mirrored pair when the qualified bank is wider than a page.
Each payload stream stays below its corresponding leaf offset. An
earlier selected root and retained readers still use immutable pairs.
The recorded root capability controls parsing and persists through
reopen and rebuild. [Mirrored storage format](../MIRRORED_PAYLOADS.md)

The outer selector changes during image handoff, with its own publication steps.
Moving short data between an inode and external extents changes the inode,
extent mappings and allocation counts through the same inner root. The
selected root determines whether the CPU reader reads inline bytes or follows
external extent keys. The dense and range file models verified both complete
states across interrupted growth and shrink.
[Short-file wire layout](../INDEXED_NATIVE_VOLUME.md#inline-short-file-data) ·
[Volume-file interruption evidence](../evidence/windows-persistent-inline-reconciliation-2026-11-25.json)

The same logical application operation can have more than one observable step
when Windows supplies a sequence of callbacks. Generation choice and recovered
bytes matter independently of whether a client already received success.
[Indexed commit](../../src/native_indexed_volume.cpp#L690)
· [physical commit and checkpoint slots](../../src/paged_store.cpp)
· [outer selector publication](../../src/volume_head.cpp#L233)

### Packing standalone short inodes

An explicit writer or session call receives an advisory inode cursor and
a write grant. The caller can retain the cursor across idle opportunities.
The storage engine validates the current selected root and name index
before reading one eligible page of standalone rows. Its storage write
bound includes the append span and both root writes.

```mermaid
flowchart TD
    Owner["Writer or session call with cursor and write grant"] --> Scan["Checked indexed snapshot and next live standalone IDs"]
    Scan --> Eligible{"At least two eligible inodes in the page?"}
    Eligible -->|No| Advance["Return next cursor"]
    Eligible -->|Yes| Stage["Preserve canonical rows and stage standalone removals"]
    Stage --> Price{"Paged transaction fits the grant?"}
    Price -->|No| Refuse["Refuse before writes or flushes"]
    Price -->|Yes| Verify["Write protected rows and verify independent copies"]
    Verify --> Publish["Publish page, removals and required capability together"]
    Publish --> New["Current decoder serves packed or direct inode"]
    Publish --> Old["Pinned reader retains original direct inode"]
```

The current writable controller can explicitly invoke this quantum. Fresh
volume defaults and autonomous activation await settled-size, compatibility
and ordinary client qualification.
[Migration and failure model](../INDEXED_NATIVE_VOLUME.md#incremental-packing-of-existing-inodes)

### Packing during owned-range reclamation

The explicit file-owned mode is admitted through the normal logical
reclaim test. It excludes sealed sources and capacity repair. The
projected target uses the same provider geometry and protected
selector as the ordinary copy.

```mermaid
flowchart TD
    Admit["Funded reclaim on compatible inline source"] --> Capture["Capture exact checkpoint and owned spare"]
    Capture --> Price["Price ordinary and packed copies at identical geometry"]
    Price --> Copy["Copy and verify the chosen protected image"]
    Copy --> Current{"Selected checkpoint still current?"}
    Current -->|Stale| Abandon["Retire candidate, preserve foreground source"]
    Abandon --> Reconcile["Next funded copy reconciles foreground mutations"]
    Current -->|Current| Select["Verify and publish paired selector"]
    Select --> CPURestart["Independent CPU reopen verifies selected image"]
    Select --> Pin["Keep old range until the last reader releases it"]
    Pin --> Retire["Revalidate selector and retire inactive range"]
```

The named 64 KiB trial measured the footprint and read cost. The
paired-range model covered pinned retirement, the stale-candidate
fallback and interruption during selector publication.
[Layout and recovery evidence](../evidence/windows-owned-packed-reclaim-2026-11-25.json)

## 6. CPU range reads and recoverable damage

The writable adapter resolves an open context to a native file handle. The
indexed view looks up the requested extents and reconstructs only the requested
ranges. A group member can use a protected base or a packed object. The CPU path
validates identities, lengths and digests before returning bytes.

```mermaid
flowchart TD
    Read["WinFsp Read / independent CPU reader"] --> Token["Validate context or open checked snapshot"]
    Token --> Inode["Read selected inode and touched extent records"]
    Inode --> Kind{"Extent representation"}
    Kind -->|Hole| Z["Return logical zero bytes"]
    Kind -->|Standalone| Decode["Checked CPU raw / LZ4 / Zstd decode"]
    Kind -->|Group member| Member["Check base generation and bound member range"]
    Member --> DecodeGroup["CPU patch / copy / XOR / delta / prefix / packed slice"]
    Decode --> Check["Validate expected logical bytes and output range"]
    DecodeGroup --> Check
    Z --> Output["Return caller's available byte range"]
    Check --> Output
    Decode -. "unreadable primary" .-> Peer["Try independently valid mirror"]
    Member -. "unreadable primary" .-> Peer
    Peer -->|Valid| Check
    Peer -->|Both copies invalid| Err["Report error / preserve evidence"]
```

Query and decoded dependency caches, plus range limits, reduce ordinary read
work. Full audits and scrub cover different ranges. A healthy peer is an input to recovery or
repair, with replacement subject to ownership and publication checks.
[Callback range read](../../src/windows/winfsp_native.cpp#L581)
· [indexed extent decoding](../../src/native_indexed_volume.cpp#L213)
· [group methods](../../src/native_group_codec.hpp#L14)
· [paged peer reads](../../src/paged_store.cpp#L380)
· [mirrored payload behavior](../MIRRORED_PAYLOADS.md)

## 7. Reopen, repair and image switch

Read-only inspection and writable resume first establish the selected image
and check the full CPU inventory. Windows admission finishes before any
write fence. First file selection can retain the verified backing detached
if writing cannot proceed. Writable resume then acquires both leases,
fences the image and selector in order, and checks exact identity and extent.

```mermaid
flowchart TD
    Open["Open from CPU"] --> Head["Validate outer selector pair and choose checked epoch"]
    Head --> Image["Resolve exact image and checkpoint / namespace floors"]
    Image --> Audit["Audit both replicas and the complete CPU inventory"]
    Audit -->|Read-only| Reader["Return verified CPU view"]
    Audit -->|First file selection| Retain["Retain audited backing while detached"]
    Retain -->|Healthy| Fence
    Audit -->|Healthy closed indexed reopen| Fence["Acquire both leases and flush image then selector"]
    Fence --> Exact["Reopen and compare exact checkpoint and selector"]
    Exact --> Revision{"Same nonzero backing revision from before the audit?"}
    Revision -->|No| Mirrors["Recheck checked object tree and stored replicas"]
    Revision -->|Yes| Ready["Construct authorized writable session"]
    Mirrors -->|Healthy| Ready
    Exact -->|Changed checkpoint| Refusal["Refuse writable exposure"]
    Mirrors -->|Unverified protection| Refusal
    Audit -->|Verified degradation or unresolved lifetime| Repair["Check surviving protection and old lifetime records"]
    Retain -->|Previously verified damaged state| Repair
    Repair --> Candidate["Repair selected state or prepare verified replacement image"]
    Candidate --> Publish["Fence and verify recovery authority and publish selector when needed"]
    Publish --> Ready
```

The owned memory provider serializes a revision change with writes and
retirement. A matching revision brackets the full decoded audit and the
two fences on the same backing. That proof avoids the stored replica
reread. File and hybrid backings supply no such proof and reread their
replicas. A newly degraded fence check refuses the current open before any
repair. The next open independently audits the selected source. The full
inventory remains proportional to volume population.
[Fenced inventory evidence](../evidence/windows-fenced-indexed-reopen-audit-2026-11-26.json) ·
[Selector and image fences](../../src/volume_head.cpp#L371) ·
[Closed indexed resume](../../src/native_session.cpp#L719) ·
[Mounted post-flush restart](../evidence/windows11-mounted-post-flush-recovery-2026-11-21.json)

### Background payload verification

The active Windows controller performs small replica checks during admitted
maintenance. It closes an observation only after verifying one unchanged
checkpoint from the beginning. Restored advisory positions can resume work.
Damage, repair or a change in selected state requires fresh complete coverage.

```mermaid
flowchart TD
    Work["Controller admits low-priority scrub work"] --> Start["Capture exact active checkpoint and cursor"]
    Start --> Batch["Read a funded record batch and verify both replicas"]
    Batch -->|Valid and more remain| Yield["Yield or continue while foreground and budgets permit"]
    Yield --> Batch
    Batch -->|Valid complete unchanged checkpoint| Observation["Record current in-process verification observation"]
    Batch -->|Bad peer| Repair["Queue repair under ordinary COW ownership"]
    Batch -->|State changed or checks failed| Reset["Restart verification or report damage"]
    Resume["Restore advisory cursor"] --> Batch
    Resume -. "needs a fresh complete pass" .-> Start
    Observation -. "telemetry only" .-> Full["Writable admission independently verifies its authority"]
```

[Current scrub evidence](../evidence/indexed-scrub-checkpoint-2026-11-23.json) ·
[Scrub contract](../MIRRORED_PAYLOADS.md) · [Owned controller](../WINFSP_OWNED_CONTROLLER.md)

### Packed backing relocation

The ordinary packed reclaimer may relocate live units into an earlier
allocation group. The anchor intent records the checked transition of both
directories. Readers continue to use the old mapping until both directory
pairs and the cleared anchor pair have settled. Subsequent physical writes
use the backing provider's latest admitted extent. Optional sealing reserves
and prices the whole aligned workspace that contains the fitted image.
[Packed admission and cold-sealing evidence](../evidence/windows-packed-admission-and-sealing-2026-11-25.json) ·
[Corrected signed replay and retained-peer evidence](../evidence/windows-retained-short-peer-2026-11-25.json)

```mermaid
sequenceDiagram
    participant Owner as Dense backing owner
    participant Data as Source and destination units
    participant Head as Mirrored outer anchors
    participant Maps as Both allocation directories
    participant Read as Mapping readers
    Owner->>Data: Copy to earlier hole, flush and verify bytes
    Owner->>Head: Commit intent with source, destination and directory digests
    Owner->>Maps: Commit destination pair, then source pair
    Owner->>Head: Commit cleared intent pair
    Owner->>Read: Drain old physical reads and switch logical mapping
    Owner->>Data: Release empty suffix on a later admitted step
```

Reopen with a pending intent validates both directories and the destination
bytes. A verified original can supply read-only recovery and repair of a
damaged destination. The same evidence binds version-1 access and refusal
when neither copy verifies.
[Format and recovery](../PERSISTENT_VOLUME_FILE.md#moving-live-data-across-allocation-groups) ·
[Cross-group test evidence](../evidence/dense-cross-group-2026-11-23.json)

### Sealed base and writable tail

The volume owner can publish a parity-protected cold base with a small
writable tail. The published selector names both ranges and binds the
physical tail layout. The indexed layer uses one virtual address space.
Root positions and folded frame addresses retain their previous offsets.

```mermaid
flowchart TD
    V["Paired selector with identity, epoch and sealed range"] --> B["Sealed base range"]
    V --> T["Writable tail range"]
    B --> R["Two isolated base roots"]
    B --> P["Checked data and separate parity per stripe"]
    B --> D["Checked descriptors in isolated units or packed runs"]
    T --> C["Two isolated immutable tail bindings"]
    T --> M["Two isolated mutable indexed roots"]
    T --> A["Appended indexed records"]
    R --> H["Checked hybrid CPU reader"]
    P --> H
    D --> H
    C --> H
    M --> H
    A --> H
    H --> I["Virtual root pair, folded objects and writable append"]
```

At a qualified 4 KiB failure unit the six control slots occupy 24 KiB.
The 64 KiB unit keeps the historical 384 KiB total. A provider can require
different units for the base and the tail. Each new source is verified
with both bindings and roots before selector publication. An immutable
control survivor permits independent CPU reads and fences writes until
recovery. The current allocation, repair and unsupported-feature rules
still govern writability.
Owned Windows memory seals pack several 352-byte descriptors into one
failure unit. The independent CPU reader checks the requested descriptor
and recovers it with the corresponding data and parity if needed. A
shared descriptor unit touches more stripes during full repair. Other
writers keep their prior placement. The reader accepts both earlier
sealed versions.
[Physical layout and publication](../PERSISTENT_VOLUME_FILE.md#physical-control-records) ·
[Selector binding](../VOLUME_HEAD.md#legacy-and-paired-file-encoding) ·
[Packed descriptor recovery and named workloads](../evidence/windows-packed-stripe-descriptors-2026-11-26.json)

## 8. Background learning, grouping and reclamation

The Windows controller uses live resource samples and foreground activity to fund
an opportunity, plus elapsed-work pacing and host priority. The native scheduler
can advance a continuation or choose among independent kinds of work. Persistent
catalog entries include banded and projected keys and bounded alternatives.
Generation checks, CPU decoding and physical-size admission determine which
nominations change protected data.

```mermaid
flowchart TD
    Wake["Foreground changes / wait or due maintenance"] --> Budget["Refresh host observations for idle, memory, CPU and write allowance"]
    Budget -->|Declined| Yield["Yield / keep a bounded continuation"]
    Budget -->|Admitted| Decide["Controller and native maintenance choose a quantum"]
    Decide --> Scan["Advance content cursor and sample extents"]
    Scan --> Postings["Read or update sparse coherence postings"]
    Postings --> Plan["Nominate bases and candidate extents"]
    Plan --> Short["Try a funded pair of related standalone short extents"]
    Short --> Compare
    Short -->|Declined| Fill["Keep both extents eligible for regular packing"]
    Fill --> Compare
    Decide --> Repair["Scrub, repair and directory backfill"]
    Decide --> Reclaim["Stage alternate image or retire old logical range"]
    Decide --> Tail["Select eligible packed backing release"]
    Decide --> Screen["Cold codec screening if the optional work gate permits"]
    Plan --> Search["CPU matching or qualified AMD advice"]
    Search --> Compare["Check tokens, bytes and complete compacted cost"]
    Compare -->|Smaller and current| Publish["Publish protected group by normal transaction"]
    Compare -->|Stale or no net improvement| Yield
    Repair --> Yield
    Reclaim --> Commit["Verify target and publish selector before old range retirement"]
    Tail --> Allocator["Recheck selector and ownership then release a bounded suffix"]
    Allocator --> Yield
    Screen --> Yield
    Commit --> Yield
    Publish --> Yield
```

Existing grouping includes exact sharing, shared-base members and packed slices.
The sparse catalog can nominate a prior extent after it leaves the
resident window. An extent first checks the preceding key families,
then its preferred and remaining distinct rolling keys against the same
catalog snapshot. The existing live extent, exact-byte and complete-size
checks govern candidate publication.
[Secondary rolling lookup](../evidence/release-reconciliation-rolling-lookups-2026-11-25.json)

When fresh headroom funds the working index, the same scan also keeps
sixteen rolling minima per measured extent. A sorted posting list covers
the current window and its resident representatives. Two different
rare keys are required to nominate a peer. The controller retains the
best eligible peer per current extent and reserves pairs that fit a
complete packed base for the existing packing pass. Exact revision
checks, independent reconstruction and compacted-size admission govern
the resulting shared-base trial. Declining this scratch grant leaves the
normal discovery path available. The fine keys are resident advisory data.
[Shifted-fragment evidence](../evidence/windows-shifted-fragment-discovery-2026-11-26.json)

Before the regular pack fill, the scheduler can use at least two shared minima
to nominate a pair of short standalone extents in the funded current
window. The pair must fit one restart extent. A declined candidate
keeps both inputs available. A separate cursor bounds the new trials
to one nomination per seed in the current window. Publication uses the
existing protected-size comparison and exact CPU reconstruction.
[Short-extent placement evidence](../evidence/windows-short-pack-affinity-2026-11-26.json)

### Prefix encoding in a staged group

```mermaid
flowchart TD
    G["Admitted staged group and immutable checked base"] --> P["Trial level 3 within the member encoding bound"]
    P --> O["Trial level 13 within any smaller existing frame bound"]
    O --> R["Keep strictly smaller valid prefix or retain level 3"]
    R --> V["Independent CPU decoded bytes match the staged extent"]
    V --> C["Compare complete protected transaction with the other representations"]
    C -->|Smaller and source current| T["Publish protected base and member through the normal write protocol"]
    C -->|No gain or stale input| K["Keep the selected live layout"]
```

The two parser contexts run in sequence under the same allocator bound.
Admission charges the extra output buffer. Either parser can produce the
same existing versioned prefix frame. The group can keep other member
methods and share the selected checked base.
[Encoder](../../src/store_codec.cpp#L113) ·
[Publication](../../src/native_indexed_volume.cpp)

### Packing a verified subset

```mermaid
flowchart TD
    W["Complete staged window and fresh grant"] --> E["Check ordinary encodings and retain useful members"]
    E --> S["Skipped extents keep their exact bindings"]
    E --> P["Copy retained canonical slices into one checked base when they fit"]
    P --> V["CPU verifies each slice against the staged extent"]
    V --> C["Price packed, ordinary, assembled and prefix candidates"]
    C -->|Strict protected gain and current| T["Publish chosen base and retained members through COW"]
    C -->|No gain or stale source| K["Keep current image"]
```

Packing uses the existing slice format and protected transaction. It preserves
the original extent order for binding checks even when a member contributes
zero bytes. One checked base serves independently addressed slices. CPU
verification, source revision checks and the complete-size gate determine
what the owner can publish.
[Format](../INDEXED_NATIVE_VOLUME.md#packed-slices) ·
[Live Windows CPU evidence](../evidence/windows-packed-shared-subsets-2026-11-26.json)

### Indexed maintenance sample

```mermaid
flowchart LR
    Entry["Next coordinate, changed coordinate or base refresh"] --> Scope["Open one scoped checked view"]
    Scope --> Token["Check coordinate, linked inode and record revision"]
    Token -->|Extent gone or detached| Continue["Advance the cursor"]
    Token -->|Matching retained feature| Reuse["Carry feature with current stored size"]
    Token -->|Payload required| Decode["CPU decode and check group witnesses in this view"]
    Decode --> Close["Release the checked view"]
    Close --> Measure["Extract features from owned bytes"]
    Measure --> Continue
    Reuse --> Continue
```

The CPU authority for publication remains a fresh source check followed by
the normal verified transaction. Each sample starts with a new checked
view. No retained feature owns store pages or keeps a selector pinned
across a maintenance yield.
[Sample implementation](../../src/native_indexed_volume.cpp) ·
[Indexed sample evidence](../evidence/windows-indexed-sample-scope-2026-11-25.json)

### Staged reclaim

The current append layout reclaims normal churn by staged image replacement or
provider-supported tail/region release. It can reconcile unrelated commits
under bounds. Rebuild still requires alternate capacity and full passes.
Adjacent mirrored records share preserved copy and independent
verification work within one checked leaf. The mapper splits each
replica's stream at physical bank boundaries. Both target audits retain
record-level CPU comparisons before the new image can be selected.
[Staged copy evidence](../evidence/windows-bank-spanning-rebuild-2026-11-25.json) ·
[Independent verification evidence](../evidence/windows-bank-spanning-verification-2026-11-25.json)
[Windows scheduling and pacing](../../src/windows/winfsp_controller.cpp#L205)
· [native group advancement](../../src/native_maintenance.cpp#L1132)
· [persistent postings](../../src/indexed_coherence.cpp#L258)
· [shifted discovery](../evidence/indexed-shifted-coherence-2026-11-25.json)
· [file reclaimer](../../src/native_volume_file.cpp#L227)
· [staged rebuild](../STAGED_PAGED_REBUILD.md)

### Packed inode projection during reclaim

The explicit packed reclaim mode uses the same staging and selection
path as an exact checkpoint copy. It examines bounded groups in the
immutable source. Reusing verified source metadata pages limits repeated
reads during projection planning. The source and target verification
walks still validate their physical metadata and record copies.

```mermaid
flowchart TD
    Start["Explicit packed reclaim of a mirrored inline image"] --> Price["Verify source and price both protected layouts"]
    Price --> Compare{"Packed allocation smaller than ordinary reclaim and source?"}
    Compare -->|No| Plain["Build ordinary compacted image"]
    Compare -->|Yes| Packed["Stream retained objects, then generate packed inode pages"]
    Packed --> Witness["Reconcile exact inventories and verify both copies"]
    Plain --> Witness
    Witness --> Private["Publish and verify private roots"]
    Private --> Selector["Switch selector while both image owners are held"]
    Selector --> Prior["Prior pinned readers"]
    Selector --> New["Current native lookup and writable session"]
```

Interrupted selection can recover either complete root using the
independent CPU comparison. Automatic offer and media qualification
remain part of the staged release work.
[Packed reclaim contract](../INDEXED_NATIVE_VOLUME.md#packing-during-staged-reclaim)

### Mounted reclaim admission and the native control

```mermaid
flowchart TD
    App["Helper-owned WinFsp dispatcher"] --> Event["Callback activity and retained-reader events"]
    Event --> Scheduler["Controller refreshes host resources and checks pacing"]
    Scheduler --> Slot{"Indexed maintenance slot admitted?"}
    Slot -->|Deferred| Event
    Slot -->|Admitted| Native["Native maintenance evaluates repairs, groups and reclamation"]
    Native --> Phase{"What can safely advance?"}
    Phase -->|Logical reclaim| Advance["Stage, select, or retire a range"]
    Advance -.-> Observe["Observe candidate phase at step entry"]
    Advance --> Copy["Private batches of preserved and short cold frames"]
    Copy --> VerifyCandidate["Check both replicas and compare CPU bytes"]
    Phase -->|Packed move or recovery| Move["Use fresh observation and verified allocation intent"]
    Phase -->|Settled packed suffix| Tail["Recheck selectors and shorten a bounded suffix"]
    Phase -->|Cold work permitted| Screen["Screen and fund cold image work"]
    Phase -->|Deferred| Idle["Another eligible task or wait for evidence"]
    Advance --> Ownership["Recheck both durable selectors and reader pins"]
    Ownership --> Chunk["Retire one checked range and barrier"]
    Chunk --> More{"Same idle window, current memory and more unpinned work?"}
    More -->|Yes| Ownership
    More -->|Wait or finished| Event
    Detach["Detached fixture with independent native writer"] --> Direct["Explicit native admission and step"]
    Direct --> Advance
    Move --> Event
    Tail --> Follow{"Same idle window and more settled suffix?"}
    Follow -->|Admitted| Tail
    Follow -->|Foreground, deferral or finished| Event
    Tail --> Verify["Independent CPU reopen and physical accounting"]
```

The earlier mounted trace completed inactive-range retirement, then withheld
eligible physical tail work behind the optional cold-work gate. File-backed
maintenance now admits eligible backing release through the ordinary idle
policy. The signed WinFsp guest crossed the packed group boundary and verified
both version-2 anchors, the held reader, independent CPU reopen and a continued
write. On the populated trace, the observer begins with a separately selected
compact image. Sparse backing completed old-range retirement while attached.
Packed backing progressed without reducing provider allocation in the
observation. All four observations verified the selected image and retired the
guest. The packed controller now has a separate continuation for confirmed
EOF shortening. Every step revalidates both selectors and ownership. The same
idle window can fund another shorten after the previous extent is checked.
Foreground activity, expiry or any transition away from confirmed shortening
ends that continuation. The observer counts its admitted steps separately.
It now also records each persistent-reclaimer outcome. The controller's
idle observation indicates that no work is eligible at that decision.
Each admitted reclaimer step can also report the phase of an existing
paged candidate at entry, its candidate identity, and its object cursor.
Backing calls, completed bytes and flushes accumulate against that phase
in a fixed-size array. During a long debt wait with pending work, the
controller can refresh the CPU reference once under background priority.
The refresh is charged to the existing deadline. Reclamation still needs
a valid window and current headroom at the paid step. Optional read-ahead
follows the reclaimer measurement scope and is included in the overall totals.
[Windows scheduling and live reference check](../WINDOWS_BACKGROUND_MAINTENANCE.md#trusted-opportunities-and-resource-priority)
Cold-eligible short frames share the mirrored
payload batch within a separate cold-input budget. The writer checks both
replicas and independent CPU bytes before index construction continues.
The fixture checks remaining work independently after detach.
[Matched cold rewrite](../evidence/windows-indexed-cold-batched-copy-2026-11-25.json)
[Ordinary mount observation](../evidence/windows-ordinary-reclamation-progress-2026-11-25.json)
[Populated retirement](../evidence/windows-mounted-range-retirement-2026-11-24.json) ·
[Packed continuation](../evidence/windows-packed-tail-continuation-2026-11-25.json) ·
[Next implementation slice](../RELEASE_RECONCILIATION_2026-11-25.md#ordered-implementation-and-decision-points)

## 9. AMD work and immediate CPU continuity

Package-enabled controllers can acquire installed AMD anchor and read-ahead
routes from eligible opportunities. The ordinary owner records bounded service-cost windows on eligible CPU
writes when a uniform package is configured. That observation records the
admitted geometry and policy for later calibration. The foreground write
interface accepts an independently qualified offer in SDK fixtures, and a
uniform acquisition can be cancelled through its supervised exchange.
[CPU write measurement](../OWNED_DEFERRED_WRITES.md#cpu-service-cost-from-ordinary-writes)

```mermaid
flowchart LR
    B["Installed read, shared-base or write-trial opportunity"] --> Discover["Match package, runtime, adapter LUID and node"]
    P["Maintenance observation of adapter engine load"] --> Discover
    Discover --> Retained["Retained route checks exact adapter before staging and dispatch"]
    P --> Retained
    Retained -->|Fresh allowance| Admit["Check fresh budgets and supported work"]
    Retained -->|Expired or refused| CPU
    F["SDK-controlled measured foreground offer"] --> Admit
    Admit -->|Admitted| Worker["Bounded process with owned immutable input"]
    Admit -->|Refused| CPU["Select independent CPU service"]
    Worker -->|Deadline or cancellation| CPU
    Worker --> End["Confirm process and transport retirement"]
    End -->|Successful exchange| Validate["Check job, bytes and live completion evidence on CPU"]
    Validate -->|Accepted| Publish["Native owner revalidates before delivery or publication"]
    Validate -->|Rejected| CPU
    End -->|Unconfirmed retirement| Quarantine["Fence later accelerator work"]
    Quarantine --> CPU
```

An unused read preparation can retire after a fresh engine refusal. Pending
admitted reads still follow the same result and retirement checks. The
installed write trial uses a freshly checked snapshot for continuations.
[Retained AMD admission](../OWNED_DEFERRED_WRITES.md#windows-engine-activity-for-installed-automatic-routes)

The uniform worker allows one qualifying replacement sample
after compute if its first sample has aged out. The same allocation baseline and
headroom checks apply. An invalid or still-stale result is discarded without an
additional launch. Current ROCm product, HIP API and loaded runtime ABI identities
are separately recorded. [Runtime discovery](../../src/windows/hip_route_discovery.cpp#L129)
· [GPU health policy](../../src/gpu_recovery.cpp#L61)
· [freshness checks](../../src/windows/hip_worker_budget.hpp)
· [selected-SDK and physical AMD results](../evidence/amd-fresh-completion-observation-2026-11-21.json)

The sweep worker can identify slab, transfer, launch, wait, verification and
retirement failures separately. Its explicit stream-copy comparison keeps
the same independent CPU verification and retirement boundary. The
ordinary helper still needs a measured foreground route for the admitted
write shape. [Stream copy and stage evidence](../evidence/windows-amd-stream-copy-2026-11-23.json)


### Matching the active write layout

Ordinary eligible CPU writes record a demand shape and captured range.
The exact measured layout comes from the validated indexed writer and
mirrored checkpoint. The controller compares detached CPU and Radeon
writes on that layout. The installed trial capability records evidence.
A separately qualified live route must pass the shape check at activation
and before each deferred request.

```mermaid
flowchart TD
    Commit["CPU write completes on indexed volume"] --> Observe["Record request range, timing and active layout"]
    Observe --> Copy["Capture an unchanged range from a pinned CPU snapshot"]
    Copy --> Cpu["Replay CPU writes in a private protected image"]
    Copy --> Device["Replay checked Radeon output in the same layout"]
    Cpu --> Compare["Match request bytes, protection, codec policy and readback"]
    Device --> Compare
    Compare --> Settle["Check live layout and record detached comparison"]
    Offer["Independently qualified measured route"] --> Current["Confirm active layout before each deferred write"]
    Current -->|Match and fresh headroom| Worker["Supervised optional device work"]
    Current -->|Layout changed or route refused| CpuNow["Ordinary CPU write"]
```

[Implementation](../../src/windows/native_amd_write_policy.cpp) ·
[Current evidence](../evidence/windows-foreground-write-layout-2026-11-25.json)

### Foreground completion and retirement

The deferred writer owns an unnamed event and the admitted source.
It waits on that event, the exact child supervisor or the paid deadline.
A parked preparation can retire on supervisor exit even without a new
write. Callbacks that require ordered CPU progress signal the writer
and wait for publication. The response and worker retirement have
distinct lifetimes. The completion budget request is published after CPU
validation and carries the validation counter. The controller collects
the matching observation without a coarse-clock delay.

```mermaid
flowchart TD
    Work["Write, control activity or deadline"] --> Wake["Owned writer wakes"]
    Exit["Exact supervisor exits"] --> Wake
    Wake --> Active{"Request still admitted?"}
    Active -->|GPU reply| Check["Independently verify returned bytes"]
    Check --> Fresh["Request fresh budget after validation"]
    Fresh -->|Admitted| Write["Commit one checked representation"]
    Active -->|CPU demand or expiry| CPU["Commit from the original CPU source"]
    Fresh -->|Refused| CPU
    CPU --> Reply["Publish outcome and send one response"]
    Write --> Reply
    Reply --> Retire["Reap exact owned transport within its allowance"]
    Wake -->|Unused preparation ended| Retire
```

[Owned writer](../../src/windows/native_deferred_write.cpp) ·
[Event-driven write evidence](../evidence/windows-deferred-write-events-2026-11-26.json) ·
[Ordered completion evidence](../evidence/windows-ordered-write-budget-2026-11-26.json)

### Prepared grouped read-ahead

The installed read controller retains its evidence sequence and quarantine
when it releases a failed route. It checks the bound Windows device before
launch or prepared submission. A terminal result releases the old pins
only after confirmed retirement. Later relevant evidence can qualify another
binding without interrupting independent CPU reads.
[Installed read recovery](../GPU_RECOVERY.md#installed-native-read-bindings)

The controller can prepare a demanded read when pending group work has
deferred for duty. The read uses the remaining measured host window and
its own backing and memory admission. An active anchor acquisition
or anchor batch retains its grant. Read capture and delivery still bind
to a checked checkpoint and stream revision.
[Controller and device evidence](../evidence/windows-read-ahead-group-duty-2026-11-25.json)

An approved nonzero submission-lead profile lets the controller reserve a
single packed or mixed group before pulling the protected payload. It keeps
the forecast's exact snapshot and range identity. The checked capture can
queue a shorter immutable request inside the reserved maximum while the child
prepares HIP. A foreground operation interrupts capture or submission.
For a stable aligned stream, the controller can reserve a later request
window if observed device startup would miss the next request.
An already submitted grouped request can outlast unrelated callbacks and
commits on the same image.
The same sequential handle may also read an early extent on CPU while
the worker runs. A verified reply can still supply the unread extents
while their live records still match. A seek, image change or completely
served range invalidates the capture. The native read path remains
independently decodable on CPU.

A callback may request only part of a prepared group member. The reader
copies the requested bytes and retains the rest of the verified buffer
within the same admitted window. The next adjacent callback checks the
current file mapping, logical extent length, supported method and both
protected records. After an intervening checkpoint the reader also
verifies the current shared-base reference. Current lookup state supplies
those checks. Passing a member's logical end releases its storage even
when the CPU served a changed extent. A seek or stale proof uses the
normal CPU read path.
[WinFsp file-system interface](https://winfsp.dev/doc/WinFsp-API-winfsp.h/) ·
[Grouped reads across commits](../evidence/windows-prepared-group-checkpoints-2026-11-26.json) ·
[Segmented CPU and Radeon evidence](../evidence/windows-group-segmented-reads-2026-11-25.json)

An adjacent stream can build its forecast from smaller callbacks. Only the
contiguous grouped suffix of each verified read extends the coverage. A
stream that observes a full grouped extent can forecast its next extent.
When two consecutive extent intervals have been observed, the planner can
use their shorter interval to price the distance to a later window. It
counts the lead before the next callback separately. The observed grouped
distance, current memory grant and worker profile bound the shifted window.
[Windows tick-count resolution](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-gettickcount64) ·
[Sustained small-read evidence](../evidence/windows-small-group-stream-2026-11-25.json)

```mermaid
sequenceDiagram
    participant C as WinFsp controller
    participant S as Native protected snapshot
    participant W as Supervised HIP worker
    participant R as Foreground reader
    C->>S: Ask for forecast and protected identity
    opt Startup exceeds the next request gap
        C->>C: Select a later complete request within observed demand
    end
    opt Funded prepared group with valid submission lead
        C->>W: Reserve one bounded request and begin setup
        par Prepare device context and arena
            W->>W: Bind device and check live budget
        and Capture immutable group bytes
            C->>S: Recheck snapshot and capture range
            S-->>C: Verified fragments and references
            C->>W: Queue exact bounded payload
        end
    end
    opt Unrelated read while submitted work is active
        R->>S: Complete the unrelated read on CPU
    end
    opt First extents requested before the worker returns
        R->>S: Read available demand on CPU
    end
    alt No unread extents or captured target invalidated
        R->>S: Read requested range with independent CPU decoder
        C->>W: Cancel owned preparation if active
    else Exact worker reply and confirmed retirement
        W-->>C: Exact reply and terminal exit
        loop Each checked member in the same reply
            C->>S: Verify complete member against its committed digest
            opt A callback interrupts validation
                C->>C: Keep checked members and yield to foreground
            end
        end
        C->>S: Recheck capture identity and unread range
        C-->>R: Make the verified unread extents available
    end
```

Windows transport and CPU-backed callback tests verify capture, refusal and
cancellation. Later admitted physical-host SDK trials consumed the exact
device-produced packed and mixed frames and verified each through the CPU
reader. The route uses separate models for a full startup and for dispatch
after confirmed readiness. Ordinary mounted read acceleration still needs a
matched CPU comparison with delivered bytes under real demand.
[Prepared worker evidence](../evidence/windows-prepared-group-worker-2026-11-24.json) ·
[Interleaved callback evidence](../evidence/windows-group-read-stream-binding-2026-11-25.json) ·
[Sequential CPU prefix evidence](../evidence/windows-group-read-cpu-prefix-2026-11-25.json) ·
[Learned startup evidence](../evidence/windows-amd-later-group-window-2026-11-25.json) ·
[Live grouped evidence](../evidence/windows-amd-group-supervisor-comparison-2026-11-24.json) ·
[Native LZ4 device evidence](../NATIVE_AMD_LZ4_READ.md) ·
[Resumed verification](../evidence/windows-resumable-group-replies-2026-11-25.json)

If consecutive reads exhaust the group on the same image, the
controller records the missed delivery before retiring the work. It
raises the applicable cold or ready timing estimate only when the owned
exchange is still running. An invalidated stream provides no timing
evidence. The next valid forecast can use the stronger timing estimate.
[Read-demand expiry evidence](../evidence/windows-grouped-demand-expiry-2026-11-25.json)

The WinFsp controller's grouped-read view tracks published, returned and
pending logical bytes per execution path. The paced worker contributes to
these totals when a verified member answers an actual range read. The view
survives controller teardown with zero pending bytes.
[Read-ahead delivery contract](../NATIVE_AMD_LZ4_READ.md#measuring-bytes-delivered-by-grouped-read-ahead)

### Retaining one CPU-decoded group tile

The serialized writer can retain the final partially read tiled member
within its existing read budget. The current read checks the indexed
extent mapping, image identity and healthy generation before reuse.
An already verified prepared result has priority. A matching retained tile
keeps grouped stream coverage but contributes no CPU decode sample.
Generation change or observed degradation clears the cache. The independent
CPU audit reads and checks storage with its own state.
[Retention and overwrite checks](../evidence/windows-cpu-tile-and-ordinary-settlement-2026-11-25.json)

```mermaid
flowchart TD
    Read["Indexed range read"] --> Map["Resolve inode and extent at selected checkpoint"]
    Map --> Ready{"Prepared result still matches?"}
    Ready -->|Yes| Reply["Return requested bytes and advance stream coverage"]
    Ready -->|No| Tile{"One extent and matching retained tile?"}
    Tile -->|Yes| Reply
    Tile -->|No| Decode["Check backing, base and exact CPU decode"]
    Decode --> Partial{"Read stops inside final tiled member?"}
    Partial -->|Yes| Save["Retain one decoded tile under read budget"]
    Partial -->|No| Reply
    Save --> Reply
```

## 10. Verification and remaining integration

```mermaid
flowchart TD
    Source["Pinned source and private dependencies"] --> CPU["Windows unit / SDK builds and raw-only CPU control"]
    Source --> ASan["Selected-toolset sanitizer runtime staging and preflight"]
    Source --> AMD["Selected AMD package / mock faults / real host batches"]
    Source --> Guest["Signed WinFsp external client / crash-cut guest qualification"]
    CPU --> Evidence["Source, artifact, backing and scope-linked evidence"]
    ASan --> Evidence
    AMD --> Evidence
    Guest --> Evidence
    Evidence --> Open["Open gates for client scale, GPU, persistent recovery and comparison"]
```

The scoped regression and signed mounted guest both verified the new retirement
scheduling. The validation receipt records the Windows, raw and sanitizer
suites and binds their terminal status to the changed source. Earlier installed
AMD read and fallback runs have separate receipts. The
[release gate ledger](../RELEASE_EXECUTION_PLAN.md#current-gate-ledger)
specifies the remaining Windows, storage and benchmark qualification.
[Validation guide](../validation/README.md)
· [sanitizer preflight](../../cmake/WindowsAsanRuntime.cmake)
· [installed AMD read evidence](../evidence/amd-reopened-paired-sealed-read-2026-11-23.json)

## 11. Compression over an assembled base

```mermaid
flowchart TD
    Extents["Checked extent generations and protected CPU bytes"] --> Stage["One staged group"]
    Stage --> Nominated["Nominated base with exact patches or prefix frames"]
    Stage --> Sections["Assemble sections shared by the selected members"]
    Sections --> Copies["Verified copy and patch frames"]
    Copies --> Grant{"Current budget covers extra prefix comparison?"}
    Grant -->|Yes| Prefix["Try a Zstandard prefix for one member per idle step"]
    Prefix --> Mixed["Mix smaller prefix frames with unchanged copy frames"]
    Nominated --> Price["Price all surviving proposals using actual protected layout"]
    Copies --> Price
    Mixed --> Price
    Price -->|Strict occupied gain| Publish["Verify live bindings, write both copies and publish root"]
    Price -->|No gain| Keep["Keep selected representation"]
    Publish --> CPU["Standalone CPU readback, protected base and retained snapshot"]
```

The extra budget includes both staged frames and the proposal used by the
compacted-size comparator. The ordinary scan and its existing candidates
retain their budgets. If the device previously advised a different
reference, the selected assembled variant replaces that advice. The
committed dependency is the assembled base bound to its checked generation.
This uses the existing prefix and shared-base records.
[Source and size evidence](../evidence/windows-assembled-prefix-2026-11-25.json)

## 12. Experimental cold byte planes

```mermaid
flowchart TD
    Source["Checked standalone native extent"] --> Ordinary["Try funded ordinary Zstandard presets"]
    Source --> Opt{"Explicit byte-plane policy and eligible extent?"}
    Opt -->|Yes| Planes["Transpose four byte lanes and try the same presets"]
    Ordinary --> Pick["Choose the strict smaller private encoding"]
    Planes --> Pick
    Pick --> Verify["Independently decode and compare the original extent"]
    Verify --> Copy["Build mirrored target and bind required codec in both roots"]
    Copy --> Publish["Verify smaller image and publish selector"]
    Publish --> Old["Hold old source for pinned readers and interrupted publication"]
    Publish --> Read["CPU reads bounded frame, restores lanes and checks decoded digest"]
    Read --> Export["Full CPU reencode can export the ordinary capability"]
```

The new codec is selected only by an explicit staged cold rewrite. Both
roots bind decoder admission before a reference can traverse its frame.
The same range reader handles ordinary and byte-plane extents.
[Paged format](../PAGED_OBJECT_STORE.md#experimental-cold-byte-planes) ·
[Checked readback and cut evidence](../evidence/windows-native-byte-plane-2026-11-26.json)

# FlitzFS release code review

The review starts at `defff036c992a01c840292df7a0f4313a77fcf72`.
The inventory covers 490 tracked source, test, build and operational files
with 153,975 lines. It includes the application manifest, assembler and
include fragments, and configuration used by development and release
tools. The reviewed ranges below refer to canonical Git blobs. Keep the
review and implementation in one development thread on `main`.
[Baseline and research receipt](../evidence/cloud-initial-release-code-review-2026-12-02.json) ·
[Release gate ledger](../RELEASE_EXECUTION_PLAN.md#current-gate-ledger)

## Completed source ranges

These seven files account for 1,641 reviewed lines on the baseline. Add a
range after reading its canonical source and examining relevant callers,
failure paths and tests. When a blob changes, inspect its changed ranges
and recheck the affected calls before carrying coverage to the new blob.

| File | Git blob | Lines | Review |
| --- | --- | ---: | --- |
| [Volume-file interface](../../include/flitzfs/native_volume_file.hpp) | `0426b3259d4832fae9e504f4763294f692421d96` | 1–114 | Range ownership, create and reopen inputs, and read-only recovery entry points |
| [Volume-file implementation](../../src/native_volume_file.cpp) | `3dc7cfdb15671e3ff6d9c87be9bcbc9d2d1e6b89` | 1–878 | Provider leases, bounded regions, selected and spare images, catalog ownership, recovery and reclaimer transitions |
| [Reclaimer interface](../../src/native_volume_file_reclaimer.hpp) | `7fba13d6a8c81f60a124403f43cdf3cb42990be8` | 1–84 | Reader wake, private workspace, selector adoption and inactive-image retirement |
| [Dense allocator interface](../../src/dense_volume_backing.hpp) | `1b5fd9dda41d03619f08193a8c20a9d5cef1fc2d` | 1–55 | Read-only allocation health, extent admission, mapped ownership and tail release |
| [File-provider interface](../../src/store_file.hpp) | `8cfa76644b91b584e7b9de615338f7355c8891a1` | 1–75 | Exact growth check, file extent qualifications, and observed fixture I/O |
| [Windows app](../../src/windows/volume_app.cpp) | `20b755e0a40c579d0b6d41f02efd486e2ed976bc` | 1–421 | Startup and file chooser, independent window and tray lifecycle, status, editor routing and shutdown |
| [App manifest](../../src/windows/volume_app.manifest) | `6ff695446d7b0338eca8fde5813c9be4a4f18bda` | 1–14 | Application identity, compatibility declaration, DPI and long-path settings |

The storage walkthrough follows the provider lease into the selected
region, the checked selector and the independent CPU reader. A reader pin
keeps its region alive across selector adoption. The reclaimer confirms
the durable selection before releasing the old region. The dense capacity
check uses the verified stored-byte total and rebound root when the size
of the private copy is exact. The previous behavior copied into the
inactive region before discovering the capacity refusal. Three matched
limits now refuse without copy writes, and the fitting cases match the
previous durable bytes. [Capacity and recovery evidence](../evidence/cloud-dense-rebuild-capacity-2026-12-02.json)

## Windows app and primary sources

Microsoft documents that each successful notification icon addition needs
its own callback version setting. The app combines icon registration and
readiness in one flag. After Explorer restarts, a failed version setting
followed by a failed icon deletion can leave that flag set. Closing the
window can then hide an active volume behind a callback the app cannot
rely on. Separate successful registration from usable callbacks, keep the
window visible when version setup fails, and make closing with an active
volume depend on usability. Exercise the failure and recovery transitions
alongside the normal hosted Windows app test.
[Shell notification reference](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyiconw) ·
[Notification area design](https://learn.microsoft.com/en-us/windows/win32/shell/notification-area)

The Win32 message procedure should keep shell and controller lifetimes
independent. Review the worker notifications through create, close,
Explorer restart and final retirement, including notifications queued
during window creation. The embedded manifest declares PerMonitorV2.
Carry keyboard focus, accessible control names and reported status through
the app test before moving to installed client qualification.
[Window procedure](https://learn.microsoft.com/en-us/windows/win32/learnwin32/writing-the-window-procedure) ·
[Process DPI](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setprocessdpiawarenesscontext) ·
[UI Automation clients](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-clientsoverview) ·
[UI Automation controls](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-uiautomationoverview)

The source capture retrieved seven substantive Microsoft pages. Their
publisher dates and crawl digests are recorded. The CocoIndex run on the
same commit routed six relevant questions to live namespace, storage,
codec and Windows lifecycle code. Verify routed symbols directly before
recording a finding or editing that path.
[Crawl4AI capture](https://github.com/strmt7/FlitzFS/actions/runs/46852816758) ·
[Source-bound CocoIndex run](https://github.com/strmt7/FlitzFS/actions/runs/46852621997) ·
[Exact receipt](../evidence/cloud-initial-release-code-review-2026-12-02.json)

## Review sequence and acceptance

1. Follow the storage interfaces through the paged store, selector,
   dense allocator and recovery command. Check capacity arithmetic and
   each durable authority transition against the existing interrupted
   write fixtures. Trace the boundary from an acknowledged application
   operation to independent CPU readback.
2. Read the indexed namespace, transaction staging, name tree and
   extent paths. Match file identity, directory enumeration, retained
   readers and allocation under ordered and shuffled workloads. Extend
   the review through C++ tests and generated fixtures that are used to
   establish each behavior.
3. Check CPU codec encoding, decoding and compression selection
   against the pinned format documentation and recent systems work.
   Record protected bytes, decoder work, transient storage and recovery
   behavior for the same corpus. Evaluate the packed inode, shared
   extent and independent CPU recovery design as one product.
4. Follow Win32 and WinFsp operations through the app model, controller,
   attachment and lifecycle adapters. Bind decisions to current Microsoft
   and WinFsp documentation. Exercise real application clients using
   the supported Windows and provider combinations.
5. Review the build graph, exact dependency inputs, relocatable CPU
   reader, installer behavior and CI evidence scripts. Connect each
   confirmed issue to a reproducing check or an actual qualification
   dependency. Record review coverage and test evidence separately.

Use the [CPU continuation plan](CPU_CONTINUATION_2026-12-01.md) for the
current package dependencies and the [implementation plan](../IMPLEMENTATION_PLAN.md)
for the full product criteria.

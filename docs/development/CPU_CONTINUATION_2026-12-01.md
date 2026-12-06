# FlitzFS CPU continuation and release implementation

Use the whole-system review to choose the next experiment across packages.
It prioritizes one replay from acknowledgement to recovery, then attributes
verified reopen, space reuse and compression lifetime on that same trace.
[Whole architecture and release distance](../architecture/WHOLE_ARCHITECTURE_REVIEW_2026-12-03.md)

The December 1 baseline spans `85faf8437668d8925e2b16e89f273880c0e228fa`
through `2a829328abd71b5d1b335a8fd0a3ca184bfd94cc`. The December 2
checkpoints add scoped packed inode reuse and a six-cycle packed
reclamation regression. A one-buffer RAM model qualified the shuffled
million-file profile. Name-index planning shares checked object-tree
pages, and staged edits carry their first checked binding into the
editor. Multi-operation batches reuse decoded name pages during staging.
Historical packed-inode compatibility now has a repeatable CPU
matrix that includes publication cuts and ordinary-file extraction.
Ordinary dense reclaim uses the exact preserved-encoding copy size to
refuse a target that cannot hold it before writing.
The native Windows preview keeps its volume window available through tray
setup failures and binds selected filenames to rows only after rendering
succeeds. The release review now traces the dense allocator, file provider,
coherence catalog and app ownership through their current CPU paths.
The evidence links bind each result to its source commit, tree
and test scope.
Use a single development worker on `main`. Complete and verify
one change before starting the next. Publish verified checkpoints through
the official connector and synchronize the checkout from the confirmed
remote head. [Working rules](../../AGENTS.md) ·
[Source review](../architecture/REVIEW_2026-12-01.md) ·
[Line-by-line release review](RELEASE_CODE_REVIEW.md) ·
[Exact state ledger](../DEVELOPMENT_STATE.json)

The stable release still depends on all twelve candidate gates. The cloud
work provides checked CPU recovery, storage behavior in modeled failure
geometries, and specific hosted Windows outcomes. Candidate qualification
also needs the installed Windows 11 client and device matrix, backed-media
interruption evidence, matched real-host comparisons, and the owner's
release decision. [Gate definitions](../RELEASE_EXECUTION_PLAN.md#current-gate-ledger)

For the current checkpoint, start with the exact hosted mount results, the
packed attach read counts, the cohort seal comparisons and the descriptor
loss recovery measurements. The signed installed candidate runs the same
acknowledged trace through Explorer, Win32, interruption, independent recovery
and a fresh writable reopen on one declared backing. Use the release plan's
ordered checks to prepare the candidate and collect the evidence.
[Current readiness](../RELEASE_READINESS.md#current-cpu-and-windows-checkpoint) ·
[Integrated qualification steps](../RELEASE_EXECUTION_PLAN.md#next-integrated-qualification)

## Verified status

A December 4 Linux CPU sweep passed 186 raw tests and 191 codec-enabled
tests. The raw configuration skipped the expected Zstandard-dependent
cold-copy test. Seven raw harness reruns recovered two test-launch failures
and five temporary-path refusals. The hosted Windows application and
Explorer jobs also passed after the fixture correction.
[Exact qualification receipt](../evidence/cloud-cpu-continuation-qualification-2026-12-04.json)

The dependent disposable Windows mount job passed on the same source.
It checked sparse and mapped reads, passed a termination and same-path
remount, and verified sealed reads and writable indexed operations with
independent CPU reopen. All seven dedicated writable scenarios also
passed, including process termination, restart and RAM handoff. Their
reconciliation receipts use the same source-bound probe.
[Hosted mount job](https://github.com/strmt7/FlitzFS/actions/runs/47313263732/job/144987222135) ·
[Writable scenario receipts](../evidence/hosted-winfsp-writable-mounts-2026-12-04.json)

Three hosted Windows runs on `92fac87`, `c07da30` and `9924f40` passed 258
of 259 native callback tests. `bounded_winfsp_volume_file` reached the dense
reclamation shadow fixture and refused its restart metadata. The fixture's
portable producer supplied neither the required root and file metadata nor a
file allocation reservation. Its producer now writes the Windows tuples,
descriptor and reservation. Raw and codec-enabled Linux models reached both
expected advice choices, compacted in 14 steps and verified the reservation and
exact bytes after the next write and reopen. The exact corrected source passed
all 259 tests in the hosted Windows native callback job. The volume-file test
passed in 7.02 seconds with the pinned WinFsp 2.2 SDK.
[Failure and qualification receipts](../evidence/cloud-winfsp-shadow-reopen-2026-12-04.json)

| Area | Verification receipts |
| --- | --- |
| December 5 integration | The exact `3311a5d` Linux Release runs passed 163 raw cases with one expected Zstandard skip and 168 pinned-codec cases. Native Windows passed all 261 registered tests. The source-bound Explorer artifact reconciled 46 qualified commands and complete retirement of its build process tree. The separate portable builds passed 84 Linux and 61 Windows commands with matching recovered bytes and salvage prefixes. [Exact manifests and artifacts](../evidence/cloud-cpu-integration-2026-12-05.json) |
| Source and tooling | The December 1 archive matched 1,267 canonical Git blobs. All 63 first-party Python files compiled and 594 JSON documents parsed without duplicate keys. The navigation tool starts with a 463-byte summary. The hosted push index used 2,071 chunks and completed the same eight questions as the full-scope baseline, whose successful run used 5,124 chunks. [Exact archive receipt](../evidence/cloud-cpu-exact-checkpoint-2026-12-01.json) · [Focused routing](../evidence/cloud-semantic-focused-push-2026-12-01.json) |
| Local CPU tests | Fresh Release builds passed 204 raw Linux tests with the expected Zstandard-dependent skip and all 209 tests with pinned codecs. The outer deadline stopped the codec command after 142 passes. A second invocation ran cases 143–209 and passed all 67. The combined test names exactly match the registered suite. The 22 developer-tool tests passed with CMake staging enabled. [Fresh CPU evidence](../evidence/cloud-dec03-cpu-source-closeout-2026-12-03.json) · [Earlier timing evidence](../evidence/cloud-paged-copy-buffers-2026-12-02.json) |
| Native recovery | The relocated executable verifies, lists and extracts a selected native volume with the independent CPU reader. Hosted Windows passed 217 registered checks and 41 relocated child invocations on the packed health checkpoint. Both linear and packed test files recovered the exact 141,402-byte payload. The packed allocator health report identifies an unsettled ownership map independently of selected-image protection. [CLI qualification](../evidence/cloud-native-volume-recovery-cli-2026-12-01.json) · [Allocation health](../evidence/cloud-native-packed-allocation-health-2026-12-01.json) · [Latest checked executable](https://github.com/strmt7/FlitzFS/actions/runs/46737605149/job/142965633590) |
| Recovery source pin | Native inspection rechecks the ordinary file through the retained handle. Both Linux profiles flagged changed metadata and changed extent, excluded a cooperating writer and passed nine focused tests. Matched linear and packed commands preserved the input digests, reports and all 141,402 recovered bytes. [Source lease and exact recovery](../evidence/cloud-recovery-input-pin-2026-12-02.json) |
| Selected file recovery | Both native export modes recheck the selected source after the output flush. The explicit salvage command extracted all 131,773 bytes from linear and packed fixtures after unrelated dual-copy loss. It returned failure with an empty retained output after loss of both required copies. Each local profile passed 10 focused checks and 66 relocated commands. The hosted Windows SDK suite passed 259 checks and the disposable mount probe passed independent CPU reopen. The hosted commit passed 45 Windows and 66 Linux portable commands with exact recovered bytes. [Exact recovery evidence](../evidence/cloud-selected-file-recovery-2026-12-02.json) · [Command reference](../PERSISTENT_VOLUME_FILE.md#recover-files-with-the-cpu-diagnostics) |
| Redirected CLI output | Successful commands check that stdout has completed. Both local profiles matched 14 redirected failure cases. Normal report bytes, retained prefixes and completed files matched. The hosted commit passed all thirteen core jobs and 60 relocated Linux and 41 relocated Windows commands, including two exact 141,402-byte native recoveries on each host. [CLI completion](../evidence/cloud-portable-output-completion-2026-12-02.json) · [Directory-specific output](../evidence/cloud-native-list-output-2026-12-02.json) |
| Paged storage and uniform layout | Both Linux profiles matched 48 durable frame and backing-cost rows, and checked 80 host layout cases. Strict compilation and fifteen focused tests passed for each profile. The exact hosted diagnostic commit passed 259 Windows SDK checks and portable qualification on both platforms. [Matched diagnostics](../evidence/cloud-paged-uniform-diagnostics-2026-12-02.json) |
| Advisory publication | Each paired operation prepares a single 64 KiB record and both slot digests before writing. Both profiles matched every durable and live digest across 65 cases and saved one allocation and 65,536 allocated bytes at each of the 52 paired operations. The two crash suites and the resumed maintenance and volume checks passed. [Matched publication evidence](../evidence/cloud-advisory-paired-publication-2026-12-02.json) |
| Namespace scale | Both 4 KiB and 64 KiB RAM models reopened 100,000 shuffled named files in 50 directories. Attach took 424 and 444 ms. Each read 336,192,979 image bytes, made one image fence and one selector fence, and wrote zero bytes. Both independently verified every name, inode binding and 17-byte payload. Population and readback times have their own counters. [100,000-name evidence](../evidence/cloud-indexed-100k-reopen-2026-12-01.json) |
| Readback cost | Directory pages and bounded selected range reads now reuse checked packed inode pages within each call. The ordered million-file verifier read 2.15 GB at both modeled failure units and checked all 17,000,000 payload bytes. The matched 4 KiB control read 72.65 GB. At 100,000 shuffled files, reads fell from 5.45 GB to 3.60 GB and wall time stayed near 5.2 seconds. [Readback evidence](../evidence/cloud-indexed-inode-readback-2026-12-02.json) |
| Population cost | The new 128-file batch and written-range RAM fences populated 100,000 names in about 23 seconds for each geometry. Both paged readbacks recovered every file. The full-copy and written-range models agreed on live and durable bytes through sparse, overlapping and interrupted writes. [Batched CPU population](../evidence/cloud-batched-indexed-population-2026-12-01.json) |
| Million-name namespace | Both failure units reopened one million ordered files across 50 directories and independently checked all 17,000,000 payload bytes. The first matched runs attached in 1.73 and 1.67 seconds, read 1.46 GB of modeled image data and issued zero writes. [Phase and memory evidence](../evidence/cloud-indexed-million-reopen-2026-12-01.json) |
| Shuffled million-name namespace | The single-buffer model reached one million shuffled files at both failure units and independently verified all 17,000,000 payload bytes. Attach read 4.43 GB and issued zero writes. The images occupied 8.35 GB and 8.83 GB, with full-process RSS peaks of 7.78 GiB and 8.23 GiB. [Matched RAM model and shuffled scale evidence](../evidence/cloud-journaled-ram-namespace-2026-12-02.json) |
| Transaction reads | Reusing four verified name records for each transaction reduced one-million-name population reads from 160.1 GB to 4.70 GB at both failure units. Population took 43.4 and 44.5 seconds. The matched runs preserved write bytes, fences and exact readback. The shuffled 100,000-name control also read fewer bytes. [Matched transaction reads](../evidence/cloud-indexed-transaction-query-2026-12-01.json) |
| Name-index planning | Reusing checked object-tree pages during planning reduced shuffled million-file population reads from 154.10 GB to 140.16 GB. At 100,000 shuffled files, reads fell from 9.65 GB to 8.21 GB at both failure units. [Matched planning runs](../evidence/cloud-name-plan-query-2026-12-02.json) |
| Staged name bindings | Transactions retain the first checked binding and latest replacement for each staged name. The editor still checks the committed leaf. At one million shuffled files, modeled population reads fell from 140.16 GB to 117.38 GB. At 100,000 shuffled files, reads fell from 8.21 GB to 7.13 GB at both failure units. Ordered population counts and durable digests matched. [Staging attribution](../evidence/cloud-indexed-staged-name-bindings-2026-12-02.json) |
| Decoded name pages | At 4 KiB and 64 KiB, matched shuffled million-file profiles read 67.03 GB during population, down from 117.38 GB. The 100,000-file profiles read 4.55 GB, down from 7.13 GB at both failure units. Ordered population reads, write and fence counts, attach and readback, and the durable image and selector digests matched their controls. [Matched decoded page scope](../evidence/cloud-indexed-checked-name-pages-2026-12-02.json) |
| Staged name editor | The private editor takes ownership of a checked staged page as it edits it. Across ordered and shuffled insertion, rebinding and removal of 2,048 names, allocation requests fell by 25–78% and requested bytes fell by 22–79%. Durable images, I/O counts, independent reopen and retained reads matched. [Matched allocation and image results](../evidence/cloud-staged-name-editor-2026-12-02.json) |
| Indexed paths | One validated path supplies the canonical key and UTF-16 length. The 1,024-file create-and-write fixture avoided 1,280 allocation requests at both failure units. Two name profiles and three edit phases matched their control images, backing I/O and independent reopen. [Indexed path qualification](../evidence/cloud-indexed-validated-paths-2026-12-02.json) |
| Packed reclamation | Six mixed replacement and deletion cycles at each failure unit preserved held snapshots and independently reopened every acknowledged file. Settled owned allocation held at 448 KiB and 640 KiB. Modeled EOF held at 704 KiB and 896 KiB after three retirement steps in each cycle. [Mixed reclaim evidence](../evidence/cloud-dense-mixed-reclaim-2026-12-02.json) |
| Packed inode staging | Unchanged rows share the checked source page during a private edit. The six packed edit phases avoided 181–312 allocation requests across 256 files per fixture. All 24 matched runs preserved backing I/O, durable image bytes, active inode placement and retained checkpoints. [Packed row qualification](../evidence/cloud-packed-inode-row-storage-2026-12-02.json) |
| Dense copy admission | Three matched capacity refusals now make zero copy writes or fences and preserve the original container bytes. The two 4 KiB cases each avoided 320,112 bytes including cleanup, and the 64 KiB case avoided 777,536. The three fitting copies matched the previous durable selected bytes. [Capacity and recovery evidence](../evidence/cloud-dense-rebuild-capacity-2026-12-02.json) |
| Windows preview | Both Windows application jobs passed at `0bca4f9`. The portable job completed 857 model checks and 50 GUI checks. The tray and file-list fixture selects two distinct entries and verifies their editor contents. The Explorer job observed the same empty WinFsp driver state before and after the private SDK checks. [Latest app evidence](../evidence/cloud-winfsp-sdk-selection-2026-12-02.json) · [Tray and list regressions](../evidence/cloud-windows-file-list-tray-2026-12-02.json) |
| Windows SDK selection | Every configure resolves headers, library and DLL from the selected root. Eight checks switch roots in place, refuse missing components and retain the header-only write-control build. The same regression and the native callback build passed on hosted Windows. [SDK evidence](../evidence/cloud-winfsp-sdk-selection-2026-12-02.json) |
| Application notices | The three BLAKE3 notices cite the exact upstream commit for the 1.8.9 build. The notice-copy check verified all eight files, and both Windows application jobs passed on the updated source. The compact verifier checks all 17 vendored files and 35 known-answer vectors. [Notice and publisher evidence](../evidence/cloud-blake3-app-notices-2026-12-02.json) |
| Application advice checks | The app run at `2effdcd` expected a fourth allocation that paired-record reuse had removed. The corrected Windows app run at `2cbe98b` passed 818 model checks and 52 GUI checks, including independent backing readback at all three remaining cuts. Model process handles held at 138. The separate metadata recovery campaign timed out on its first attempt and passed all 712 cases on the same-source retry using the original deadline. [App and metadata evidence](../evidence/cloud-advisory-app-cut-2026-12-03.json) |
| Inline payload staging | Small-file writes transfer the private payload allocation into the inode when its capacity is at most 512 bytes. In four matched RAM runs, this removed one allocation per 17-byte file, including 100,000 requests and 1.7 MB of cumulative requested bytes in each large run. Independent readback, image and selector digests, and backing I/O matched. [Inline allocation evidence](../evidence/cloud-indexed-inline-payload-2026-12-03.json) |
| Mixed overwrites | First write and truncate edits reuse the inode already validated by path or handle resolution. At 4,096 mixed files, whole-file and interior-range overwrite passes read 44.44–45.17 MB less at two path depths and both failure units. Writes, fences, the earlier reader and independently reopened bytes matched. [Mixed overwrite evidence](../evidence/cloud-indexed-mixed-overwrite-2026-12-03.json) |
| Overwrite frame reuse | Whole-file and interior-range edits reuse the checked plain record for its original key. At 4,096 files, each pass avoided 2,730 allocation requests and 95,113,200 requested bytes. Population and repeated identical range writes had identical allocation counts and requested bytes. All eight pairs matched backing I/O, durable image and selector digests, and exact independent readback. [Frame reuse evidence](../evidence/cloud-indexed-overwrite-frame-reuse-2026-12-03.json) |
| Owned paged records | Indexed commits pass transaction-owned bytes to the encoder. At 4,096 files, this avoided another 95.11–95.66 MB of allocation requests per overwrite pass across raw and automatic encoding. The model verified the same durable image, selector, backing I/O and independently reopened files. [Commit staging evidence](../evidence/cloud-indexed-owned-record-commit-2026-12-03.json) |
| Release review | All 490 files and 153,975 lines in the tracked source, test, build and operational baseline have been reviewed. `--review-summary` measures the baseline and `--review-current .` checks the current tree against the review ledger. [Review ledger](RELEASE_CODE_REVIEW.md) · [Tool evidence](../evidence/cloud-line-review-accounting-2026-12-03.json) · [Storage and compression research](../architecture/CPU_FILESYSTEM_RESEARCH_2026-12-02.md) |
| Protected packing reports | Object pages advance a checked cursor within the declared count. Four matched fixture modes preserved reports and recovered bytes. The codec build ran 3,524 assertions, 51 publication cuts and 14 accounting reports over 236 objects. The isolated pagination checks covered multi-page reads, early termination, repeated or reversed IDs and count overflow. [Packing evidence](../evidence/cloud-packed-profile-review-2026-12-03.json) |
| Packing interruption witnesses | Each of the 51 packing interruption cases reached its scheduled write or flush and stopped there. An injected write of an existing byte without growth failed the declined-pack check. Across 25 raw and codec mode runs, 23 exercised assertions, two omitted codec-dependent bodies, and 795 modeled interruptions verified recovery. [Interruption evidence](../evidence/cloud-packed-interruption-review-2026-12-03.json) |
| Native maintenance review | The complete fixture was reviewed. Each Linux CPU profile verified the exact scheduled interruption in 348 automatic publications, 24 scan checkpoints and 1,248 catalog promotions. The run counted 86,232 assertions in the raw profile and 87,210 with codecs. Forced preparation stalling hit the eight-turn bound. [Catalog and maintenance evidence](../evidence/cloud-native-maintenance-review-complete-2026-12-03.json) |
| Large catalog reclaim | Packing and reclaim now share checked record enumeration. Both CPU profiles verified all 19,686 records in the priced catalog. The selected catalog was 8,970,240 bytes after reclaim, down from 67,096,576. The interrupted trial stopped at final flush 40,067 and independently reopened the earlier selection. All matched output fields held except elapsed time, opportunities and assertion counts. [Matched catalog evidence](../evidence/cloud-catalog-profile-pagination-2026-12-03.json) |
| Native volume-file review | Both Linux profiles verified 318 exact ordinary, inline and packed selector interruptions. The codec profile also verified the cold journal cut. The negative control rejected an early exception before the modeled fault. The prior fixture passed 22 related hosted Windows tests, including positioned reads, exclusive leases and independent sparse reopen. [Linux and hosted Windows evidence](../evidence/cloud-native-volume-file-review-2026-12-03.json) |
| Paged WinFsp callback review | The prior fixture passed 9,620 assertions and 348 modeled publication failures across ten hosted Windows cases. The new fixture cross-compiled for Windows AMD64 using the pinned SDK headers and a private MinGW compatibility header. It checks the exact interruption and preserves all 27 grouped read widths. Native execution of the changes is pending hosted CI. [Callback evidence](../evidence/cloud-winfsp-paged-callback-review-2026-12-03.json) |
| Deferred WinFsp write review | The prior hosted fixture passed 428 assertions, including four indexed dispatch modes, five prepared-worker cases and two completion budget refusals. The new bounds and interruption witness cross-compiled in both ordinary and optional AMD builds. Native execution of the changes is pending hosted CI. [Deferred callback evidence](../evidence/cloud-native-deferred-sdk-review-2026-12-03.json) |
| ROCm runtime probe review | The probe now checks length and reads through the same ordinary file handle. The Linux reader matched 65,537 byte assertions and rejected six invalid inputs. The updated probe cross-compiled for Windows AMD64. The prior pinned Windows SDK worker suite confirmed 20 CPU-only exits. The optional full probe and installed-device runs still require separate evidence. [ROCm probe evidence](../evidence/cloud-rocm-runtime-probe-review-2026-12-03.json) |
| Windows application fixture review | The test message pump checks progress every 32 messages and recognizes only the expected missing-leaf status after the named mount retires. Five portable wait scenarios passed, and both updated Windows AMD64 variants compiled. The prior hosted app job passed 818 model and 53 GUI checks, with three exact handle balances. The new named-mount check requires a separate disposable mounted run. [Application fixture evidence](../evidence/cloud-windows-app-fixture-review-2026-12-03.json) |
| Windows writable probe review | The same pinned handle now supplies the length, attributes and exact receipt bytes across the four evidence paths. The portable check replayed 11,937 bytes from seven preserved Windows profiles and refused 14 modeled invalid results. The selector deadline blocked a fourth continuation that the control started after expiry. The exact updated probe cross-compiled for Windows AMD64. [Probe evidence](../evidence/cloud-writable-probe-source-review-2026-12-03.json) |
| WinFsp controller fixture progress | The shared callback writer checks the requested geometry before issuing SDK calls, and capture retirement is limited by the eight allocated capacity quanta. Ten portable geometry and retirement cases passed. Both updated AMD64 variants compiled. The archived prior fixture passed 15,287 checks across seven Windows controller modes, with balanced handles in each. [Controller evidence](../evidence/cloud-winfsp-controller-fixture-prefix-2026-12-03.json) |
| WinFsp controller backing review | The sample bank uses the same sized file handle for admission and readback. The fixture checks retained repair bounds and packed reply geometry. Local CPU checks matched 393,216 file bytes and 49,152 modular cases, verified 65,536 budget searches and compiled both Windows variants. The earlier hosted 4,096-file owned reopen read 10,173,959 bytes with two completed fences and zero writes. [Backing evidence](../evidence/cloud-winfsp-controller-backing-review-2026-12-03.json) |
| WinFsp controller review completion | Checked event closure, bounded catalog retirement and rejected explicit CPU replay when its LZ4 oracle is unavailable. Nine portable model outcomes passed and both final Windows AMD64 controller variants compiled. The hosted app and Explorer jobs passed on the updated message-pump commit, with 818 model and 48 GUI checks, plus exact handle balances. [Final review evidence](../evidence/cloud-winfsp-controller-final-review-2026-12-03.json) |
| Hosted project checks | The read-only WinFsp mount job exercised the updated teardown check through startup, forced exit and reopen. All nine archived observations reconciled. The current commit-report conversion passed 65,539 portable admission cases and cross-compiled for Windows AMD64. The pinned Windows ROCm 10.2.0 build also passed its default qualification with 20 confirmed CPU-only worker exits. [Mounted and SDK evidence](../evidence/cloud-dec03-cpu-source-closeout-2026-12-03.json) |
| Native directory pages | The ordinary multi-entry page checks for any runtime delete intent once and still validates persisted intent for every linked result. Median process CPU time fell by 42% on the 241-entry flat fixture and 22–23% on the 1,001-entry indexed fixtures. Backing read calls and bytes matched. [Directory enumeration evidence](../evidence/cloud-directory-intent-scan-2026-12-02.json) |
| Legacy directory allocation | Reserving at most the available namespace count avoided 128 KiB of allocation on an empty legacy session page requesting 1,024 entries. Across 48 cases, flat and older paged formats preserved exact results, continuation and backing reads. [Reservation evidence](../evidence/cloud-legacy-directory-reserve-2026-12-02.json) |
| Legacy namespace validation | Exact bindings and the map size replace the extra validation set. Across six matched 240-name fixtures, each flat rename avoided 960 allocation requests and each older paged rename avoided 1,200. Image digests and independent readback matched. [Name validation evidence](../evidence/cloud-legacy-name-bindings-2026-12-02.json) |
| Writable paged recovery | Six observations across 4 KiB separate and compact roots and 64 KiB separate roots now refuse when a peer first fails during confirmation. Each refusal made one fence and zero writes, and a fresh reopen independently recovered the subsequent commit. [Recovery confirmation evidence](../evidence/cloud-paged-resume-confirmation-2026-12-02.json) |
| Paged object framing | Appends and rebuilds use the same record writer. Rebuild encoding can read existing decoded bytes directly. All 96 matched phases preserved exact durable digests, backing I/O and object generations. Automatic and fast rebuilds avoided nine allocation requests in the codec-free build and 13 with pinned codecs. [Matched framing evidence](../evidence/cloud-paged-record-framing-2026-12-02.json) |
| Staged copy and probe memory | At 385 objects, mirrored preservation avoided 94–95 allocation requests and 118,492–208,809 requested bytes at both failure units. Borrowed probe inputs saved 196,608 requested bytes for a related sample. The matched results preserved all durable bytes, I/O and advice. [Matched allocation evidence](../evidence/cloud-paged-copy-buffers-2026-12-02.json) |
| Standalone catalog paths | Opening the 16-file manifests avoided 862 allocations for shared directories and 1,200 for independent paths in both builds. All 42 matched cases preserved canonical paths, exact serialized manifests, listing order and byte readback. Eight focused tests passed per build. [Catalog evidence](../evidence/cloud-catalog-path-allocations-2026-12-02.json) |
| Maintenance scan storage | The 129-file independent scan avoided 129 allocations and 319,920 requested bytes in both builds and at both failure units. The related indexed and flat cases also used fewer allocations. All 16 matched runs retained the same durable images, scheduled work, backing traffic and CPU readback. [Maintenance evidence](../evidence/cloud-maintenance-representatives-2026-12-02.json) |
| Archive index memory | Opening the maximum-size legacy index used a 256 KiB serialized workspace and requested 31.75 MiB less memory. Eighteen matched cases covered both builds, exact range reads, empty and maximum indexes, and the same checksum, malformed-record and budget diagnoses. [Archive evidence](../evidence/cloud-archive-index-window-2026-12-02.json) |
| Windows startup | The read worker uses the adapter after successful startup. New RAM volumes check their provider before preparing backing. At `0ce24d3`, all 258 user-mode tests passed, including the retained remount test. Both application jobs passed, and Explorer observed an empty WinFsp driver state before and after the checks. [Hosted Windows evidence](../evidence/cloud-winfsp-startup-admission-2026-12-02.json) |
| Windows Open | The serialized callback reuses its own checked lookup. In the matched CPU model, deep file Open used 18 and 14 backing reads in the paged and indexed layouts, down from 36 and 28. The hosted source passed all thirteen core jobs, including 258 SDK tests and both disposable mount checks, and both application jobs. [Matched reads and hosted evidence](../evidence/cloud-winfsp-open-lookup-2026-12-02.json) |
| Storage compilation | GCC compiled five touched units with `-Werror` under both local Release profiles across two commits. The first commit passed all 45 focused tests and matched sixteen maintenance phases on backing traffic, durable bytes and allocations. The second commit passed both full local suites. [First compiler and test evidence](../evidence/cloud-focused-storage-build-2026-12-02.json) · [Indexed read and audit defaults](../evidence/cloud-cpu-runtime-diagnostics-2026-12-02.json) |
| Runtime diagnostics | Digest parity can complete with one admitted background thread. The HIP observation accepts the full 526,592-byte decode buffer set in the host-side regression. A four-byte match request and reply now reserve 68 and 72 bytes. Two builds passed eleven focused tests each with exact accepted frames. [Thread, diagnostics and capacity measurements](../evidence/cloud-cpu-runtime-diagnostics-2026-12-02.json) |
| Match verification | Verifying lanes for reply encoding and device qualification avoids collecting proposals that neither caller uses. Each 64 KiB case avoided a 49,152-byte allocation. Both profiles matched accepted frames, selected proposals and 48 typed refusal cases. The exact source passed the hosted ROCm compile and link and all thirteen core jobs, including 209 sanitizer cases. [Allocation and hosted evidence](../evidence/cloud-match-validation-2026-12-02.json) |
| Late worker verification | The decode, match and LZ4 controllers verify completed late replies without collecting unused results. Both Linux profiles matched 184 frame cases and the modeled controllers preserved a later CPU selection through retirement. Full-batch decode verification avoided 262,400 allocated bytes. The two focused suites passed all 28 checks. [Exact verification and allocation evidence](../evidence/cloud-late-worker-verification-2026-12-02.json) |
| Synchronous worker results | The local synchronous adapters take the published reply directly. All 45 modeled cases kept the same return bytes, errors and retirement checks. The largest successful fixture avoided two allocations and 262,276 allocated bytes. The exact Windows transport compiled and linked with the pinned cross toolchain. [Result transfer and scope](../evidence/cloud-synchronous-worker-result-2026-12-02.json) |
| Dense rewrite | Twelve full-tree cases verified every retained and selected file across two failure units and three encoding arms. Both grouped 4 KiB gains survived the later writes. The extra initial cold seal gain ended at the next replacement, and SQLite grouping increased sampled range and later write traffic. [Repeatable profile](../BENCHMARK_PROTOCOL.md#dense-rewrite-after-selection) · [Phase counters](../evidence/cloud-dense-rewrite-profile-2026-12-02.json) |
| Short-file rewrite | Twenty admitted cases checked the held snapshot and final CPU recovery, and four 64 KiB oracle arms declined. At 4 KiB both packing arms retained 8 KiB of their original 16 KiB lead. Automatic packing read about 11 KB fewer backing bytes at the final fixed offsets in each corpus. [Replay commands](../BENCHMARK_PROTOCOL.md#short-file-rewrite-after-selection) · [Phase counters and fixture hashes](../evidence/cloud-short-packing-rewrite-2026-12-02.json) |
| Frozen fixtures | All six PostgreSQL and SQLite fixture files rebuilt twice with identical digests through the tracked builder. A repeat at an existing target refused and preserved its bytes. [Builder and replay evidence](../evidence/cloud-cpu-runtime-diagnostics-2026-12-02.json) |
| PostgreSQL compression | Grouping before cold recompression used 32,768 fewer settled bytes and 376,832 fewer image stage-write bytes than the reverse order at 4 KiB. Both short-file layouts saved 16,384 bytes at 4 KiB. The matched 64 KiB profiles retained their original footprint with zero automatic packing writes. [Held-out PostgreSQL evidence](../evidence/cloud-postgresql-held-out-packing-2026-12-02.json) |
| Held-out CPU compression | Five full-tree and four short-file profiles used pinned SQLite and CMake sources. Grouping before cold recompression saved 40,960 settled bytes over the reverse order. Both short-file layouts saved 16,384 bytes at 4 KiB and declined all 57 candidates at 64 KiB. [Corpus and cost evidence](../evidence/cloud-sqlite-held-out-packing-2026-12-02.json) |
| Full Linux Release | Exact source `5d1745b` passed 203 raw-profile cases with one expected Zstandard-dependent skip and all 208 codec-enabled cases. [Suite logs and archive identities](../evidence/cloud-sqlite-held-out-packing-2026-12-02.json) |
| Prefix interruption coverage | The combined sanitizer fixture exceeded 45 seconds. Separate processes retained all 189 cuts and the same 181 old states and eight new states. All 209 hosted sanitizer tests passed. Each split failure mode took 14.24–14.38 seconds on that runner. [Matched recovery evidence](../evidence/cloud-prefix-fault-partitions-2026-12-02.json) |
| Windows locked RAM corpus | The rolling development ledger crossed the 256 KiB source cap after checkout line ending conversion. The corrected hosted workflow verified 120,521 bytes across its three bounded sources and zero locked bytes after child retirement. [Corpus qualification](../evidence/cloud-windows-locked-ram-inputs-2026-12-02.json) |
| Linux build tools | The LLVM 23.1.7 pin matches the official archive size, SHA-256 and annotated tag. The extracted tools report that source commit, the exact published inventory passes, and all twelve selected Clang-built regressions passed locally. [LLVM qualification](../evidence/cloud-llvm-23-1-7-2026-12-02.json) |
| Hosted semantic routing | A December 3 daemon artifact shows a Python file-reader thread-creation failure. The private interpreter now sees two CPUs, matching the existing quota. Local CPython 3.14.10 reduced the default executor from nine workers to six and passed 28 tests. The hosted confirmation indexed all 31 files and returned eight searches with 40 independently verified source ranges. Task use peaked at 209 of 256 with zero task-cap events. The job reached the 3 GiB memory cap with no OOM kill. [Worker budget evidence](../evidence/cloud-semantic-worker-budget-2026-12-03.json) · [Hosted run](https://github.com/strmt7/FlitzFS/actions/runs/47082382519) |
| Native routing CPU affinity | Hosted `acca698` reached 256 tasks and recorded 22 task admission events. Its file reader reported a thread-creation failure and indexed 30 of 31 files. The private process tree now inherits an affinity mask sized to the quota, with matching worker limits for Python, Tokio and numeric libraries. All 32 local checks passed. Hosted `bbfa2ac` indexed all 31 files and 2,100 chunks, and all 40 results across eight searches matched their exact Git lines. Task use peaked at 184 with zero task admission events. [Hosted confirmation and primary sources](../evidence/cloud-semantic-native-affinity-2026-12-03.json) |
| Offline compression layout | The optional compression fixture follows the production header from the exact Git checkout. An obsolete pin had blocked staging after the December 2 layout cleanup. All 15 local admission checks passed, and the default SDK workflow runs them before SDK setup. The Linux diagnostic used a private device `min` include and checked four AMDGPU images across `gfx1100`, `gfx1201` and both wave widths. No AMD runtime or kernel was loaded. [Staging, compiler inputs and device functions](../evidence/cloud-hipcomp-entry-layout-2026-12-03.json) |
| Offload image selection | Metadata admission provides the exact checked image ranges to extraction. A feature-qualified ID passed the earlier admission check and then failed the extraction parser. The shared path passed 56 local checks, replayed archived Windows compiler metadata, and extracted four byte-identical linked images from two private carriers with reversed metadata order. [Parser and native replay evidence](../evidence/cloud-hipcomp-offload-admission-2026-12-03.json) |
| Research capture integrity | The browser adapter verifies the bounded native JSON, provider diagnosis and Markdown bytes before accepting a source. The prior adapter accepted a capture whose bytes had changed. All 22 local checks passed, and 22 archived official pages from three real browser runs reproduced their exact Markdown. [Native capture replay](../evidence/cloud-native-research-integrity-2026-12-03.json) |
| ROCm compiler input identity | The compiler receipt now hashes the staged bytes. The old code could record a replacement source hash after staging the earlier bytes. All four local and hosted regressions passed. The hosted compile receipt matched all eight Git inputs and confirmed 20 worker exits. The Linux `gfx1201` image contained all 15 kernel functions and matched the earlier direct compile's instructions and read-only data. [Source and static link evidence](../evidence/cloud-rocm-kernel-inputs-2026-12-03.json) |
| Windows launcher output budget | The supervisor checks the actual log size during execution and after whole-tree retirement. The previous immediate-exit path accepted an 8,388,609-byte log against the 8 MiB limit. All ten local launcher checks passed. Another 61 passed across historical source retirement, AMD package binding and inert CMake sanitizer staging. [Developer tooling evidence](../evidence/cloud-developer-tooling-review-2026-12-03.json) |
| Native fixtures and BLAKE3 | All seven Linux Cleanup and overwrite checks passed in each profile, covering 1,854 modeled interruption cases per profile. Archived Windows results confirm the independent image projection and all 259 registered native tests. All 105 full publisher digest outputs matched, including streamed updates and 525 seeked slices. [Fixture and full digest replay](../evidence/cloud-native-fixture-and-digest-review-2026-12-03.json) |
| Windows digest assembly | All four vendored x64 assembly files matched the publisher and assembled unchanged. Ten linked entry points matched the scalar implementation in 51,730 direct CPU comparisons under the Windows x64 calling convention. The separately hosted Windows digest dispatch passed 3,081 checks. Both application jobs passed on the updated launcher and the Explorer archive confirms seven owned job-tree retirements. [Assembly and hosted evidence](../evidence/cloud-windows-digest-assembly-2026-12-03.json) |
| Shared publication fixture | Eight test files use one fixture to deny backing I/O after the selected successful flush, removing 61 net lines. All 54 matched Linux cases preserved their complete output, including 8,328 modeled interruption cases in the raw build and 8,322 with codecs. The WinFsp test compiled for Windows AMD64 using verified 2.2 source headers and a private MinGW barrier include. [Matched fixture and SDK evidence](../evidence/cloud-native-sealed-fixture-2026-12-03.json) |
| Checkpoint and metadata fixtures | Three fixture blobs were reviewed. Both Linux profiles passed all ten selected tests, each covering 548 compact-checkpoint assertions and 1,929 modeled interruption cases across checkpoints and native metadata. The Windows deferred fixture review covers owned input, exact retirement, CPU readback and the stored compression-advice digest. [Fixture and test evidence](../evidence/cloud-checkpoint-metadata-review-2026-12-03.json) |
| Basic metadata, descriptors and Flush | Both Linux profiles passed nine cases covering 2,304 modeled interruptions per profile. The updated Flush test passed all 313 assertions in both builds. A CPU-generated LZ4 candidate was stored in the codec build, its commit-only counter reset on Flush, and a negative control caught a leaked count. Archived Windows results confirm both unchanged read-only callback modes. [Fixture and test evidence](../evidence/cloud-basic-security-flush-review-2026-12-03.json) |
| Windows diagnostic probes | Three probe fixtures were reviewed. Budget inspection shares the adapter parser used by topology and identity. The previous and updated parsers matched across 1,048,644 cases. Both changed hardware and existing native-read probes compiled to Windows AMD64, and the earlier hosted archive independently confirms four hardware metadata modes and seven deliberate worker refusals. [Parser and cross-compile evidence](../evidence/cloud-windows-adapter-probe-review-2026-12-03.json) |
| Staged search and RAM fixtures | Four fixture blobs were reviewed. Staged search advice and retirement now have explicit iteration limits. A forced stall failed at the limit. Both Linux builds preserved 696 interruption cases and 10,208 staged-group checks, and completed 151 search checks. The archived Windows RAM run verified one accepted CPU result, two invalid replies, one deliberate timeout and four worker retirements. [Fixture and hosted evidence](../evidence/cloud-staged-group-fixture-review-2026-12-03.json) |
| Volume session and writable callbacks | The session fixture now requires exact copy progress and proves publication reached the scheduled backing failure. Cancelling just before publication demonstrated that early rejection fails the check. Both Linux builds preserved all 549 maintenance and recovery cases and passed 5,003 native filesystem assertions. The archived writable WinFsp fixture completed 1,703 checks and 1,079 SDK dispatches with 136 handles before and after. [CPU and hosted evidence](../evidence/cloud-volume-session-fixture-review-2026-12-03.json) |
| Mount retirement and hipCOMP inputs | A failed path query now establishes disappearance only for Windows file- or path-not-found errors. The portable check refused 65,534 other codes and the updated fixture cross-compiled for Windows. The earlier mounted archive reconciled all nine observations across normal use, termination and remount. All 142 hipCOMP records and two separately pinned notice records matched the publisher tree. The updated adapter probe completed hosted ROCm SDK checks without GPU use. [Code and retained evidence](../evidence/cloud-mount-and-hipcomp-fixture-review-2026-12-03.json) |
| Object-store history and app attachment | Both Linux profiles proved 1,021 aligned receipt advances to the exact 64 MiB history ceiling, where a further write was refused before I/O. A stalled progress control failed immediately. Archived Windows attachment tests confirmed held and occupied path refusal, reattach and CPU readback. The selected-file helper and direct adapter each read 1,261,048 bytes, with three startup flushes and zero startup writes in the helper. [CPU and hosted evidence](../evidence/cloud-object-store-and-attachment-review-2026-12-03.json) |
| Shared-base progress and Windows sealed callbacks | The six shared-base modes retained exact output in both Linux profiles, including 2,121 modeled write and barrier cases per profile. The portable guard stopped an incomplete step sequence after 512 calls. Exact hosted native Windows output verified all 259 cases on the earlier shared publication fixture change, including 28 sealed callback cases and 189 prefix interruption cases. [Matched and hosted evidence](../evidence/cloud-shared-base-progress-review-2026-12-03.json) |
| Source line verification | Search receipts now require nonempty content inside each reported line range. The earlier verifier recorded valid text from a different line and blank excerpts. All 29 regressions passed on pinned CPython, and replaying the eight real hosted responses preserved all 40 exact results. [CPU and routing evidence](../evidence/cloud-dec03-main-cpu-2026-12-03.json) |
| Complete Linux CPU regression | Exact `eac410b` produced 204 raw-profile passes with the expected Zstandard cold-copy skip, plus 209 passes with both source-pinned codecs enabled. The receipt binds the tested tree, binaries and logs. [CPU profiles](../evidence/cloud-dec03-main-cpu-2026-12-03.json) |
| Native lifecycle fixtures | Ten fixture files were read against their Git blobs. Both Linux profiles passed 22 selected checks for workload, disposition, allocation, initial delete, provisional state, security and mutation results. The C++ and build inputs still matched the full CPU run. All thirteen jobs in the exact hosted core workflow passed, including Windows SDK and disposable mount checks. [Fixture review and test evidence](../evidence/cloud-native-lifecycle-review-2026-12-03.json) |
| CPU comparison evidence | The bounded comparison retains failed archive pairs, partial output and command logs in the private fixture. All 84 real historical and current lane executions matched byte for byte with the updated harness. Parent peak RSS in the paired cloud check fell from 66,336 to 41,148 KiB. An owned timeout trial confirmed child exit and preserved the partial archive. [Comparison evidence](../evidence/cloud-cpu-pipeline-witnesses-2026-12-03.json) |
| Durability research retention | The push-triggered RAM model now runs without the November Crawl4AI artifact that expires December 9. The original archive and five publisher captures were digest-checked before expiry, and all three substantive body checks were replayed. A fresh standalone model passed 42,183 positive cases and detected all four broken controls. [Retained research and model receipt](../evidence/cloud-durability-research-retention-2026-12-03.json) |
| Hosted interruption witnesses | The native, fixed-layout and root-3 campaigns now upload bounded copies of failed synthetic images and their unrelated-data witness. The report retains the original failure, copied filenames, checksums and byte counts. Local tests covered successful cleanup, trace mismatch and oversized witness refusal. An actual native admission refusal retained and exported the exact 256-byte witness. [Interruption evidence](../evidence/cloud-interruption-hosted-witnesses-2026-12-03.json) |
| Windows digest reporting | The digest benchmark now retires its child and closes its pipes if the second output reader cannot start. RAM transactions require integer byte counts and exact image geometry. The stronger check accepted 72 actual transaction measurements from 12 byte-verified Windows image pairs. [Windows digest comparison evidence](../evidence/cloud-windows-digest-contract-2026-12-03.json) |
| Shared CPU measurement contract | The Linux native-store and Windows digest benchmarks apply the same byte and timing checks. Only the pinned raw reference may omit its active payload count. The Linux recheck preserved 108 real samples and both byte-exact historical raw images, with both readers independently reopening each image. [RAM comparison evidence](../evidence/cloud-shared-store-report-2026-12-03.json) |
| AVX-512 and client trace checks | A direct CPU check matched the portable BLAKE3 implementation across 28,512 cases covering all 16-, 8-, 4- and single-lane combinations, counter carries and unaligned buffers. The Windows client transcript verifier now enforces integer IDs and statuses and checks required operations before each independent CPU checkpoint. Five portable tests passed, including a moved range-read witness that the old verifier accepted. [CPU and trace evidence](../evidence/cloud-avx512-and-mounted-cycle-2026-12-03.json) |
| Offline Linux HIP | The CPU-only qualifier builds the current translation unit with explicit AMD HIP headers and device libraries. LLVM 23.1.7 linked a `gfx1201` AMDGPU code object with 15 verified kernel functions. The AMD package index authenticated the staged inputs. Missing bitcode retained diagnostics and refused a success receipt. [Offline SDK and decoder evidence](../evidence/cloud-linux-offline-hip-sdk-2026-12-03.json) |
| Windows bundle staging | Both bundle stagers cap reads at the inspected DLL size with one extra byte to detect growth. The worker copy writes only the admitted bytes. Eighteen tests passed, including a growing-source case that previously added extra bytes to the private output. The pinned native-wave integer oracle also accepted 131,046 valid reads and refused 196,569 invalid positions before reading. [Bundle and index evidence](../evidence/cloud-hip-bundle-read-bounds-2026-12-03.json) |
| Windows writable evidence | Single and restart report readers share the same bounded input read. Ten tests passed locally. Replaying all seven preserved hosted Windows profiles produced identical verification reports from 15 source, continuation and observer records. [Writable report evidence](../evidence/cloud-writable-report-read-bounds-2026-12-03.json) |
| Advisory publication | Reusing encoded coherence rows avoided 256 heap allocation requests and 74,168 requested bytes per 127-row extended publication at both failure units. The masked-schema fallback avoided 257 requests. The ten matched cases had identical backing reads, writes, fences, charge and durable digests. [Publication allocation evidence](../evidence/cloud-coherence-publish-buffers-2026-12-02.json) |
| Rebuild and reclamation | The 64 KiB C++ header fixture reduced verified workspace writes from 949 to 133. Paired private stripe copying reduced its base write count from 23 to 15. The prior verified image survived interrupted publication. Concentrate the next work on actual allocation settlement under churn and retained pins. [Workspace writes](../evidence/cloud-folded-workspace-batches-2026-12-01.json) · [Paired stripe writes](../evidence/cloud-paired-stripe-copies-2026-12-01.json) |
| Compression and scheduling | The same 4 KiB C++ header checkpoint settled at 344,064 bytes with automatic or oracle-selected packing. The oracle wrote 385,024 bytes and automatic wrote 401,408. At 64 KiB all branches tied on settled size and writes, while automatic used 86 modeled opportunities and cold-only used 28. Checkpoint geometry placed all 134 priced calls for that source at the 393,216-byte image floor. A separate 64 KiB group case showed useful savings above that floor. [Opportunity trace](../evidence/cloud-pack-opportunity-profile-2026-12-01.json) · [Floor controls](../evidence/cloud-packing-geometry-floor-2026-12-01.json) |
| Hosted checks | The decoded name-page source passed all twelve triggered workflows and all thirteen core jobs. The compatibility checkpoint also passed its four workflows and thirteen core jobs. [Decoded pages workflow](https://github.com/strmt7/FlitzFS/actions/runs/46844452388) · [Compatibility workflow](https://github.com/strmt7/FlitzFS/actions/runs/46842520316) · [Exact workflow ledger](../DEVELOPMENT_STATE.json) |
| Attachment retirement | Ordinary NTFS and ReFS directories reported access denied while the extra share-delete handle remained open. The hosted ReFS controller test kept the volume retained for the held and occupied cases, then reattached at a fresh path and read acknowledged bytes after the exact absence check. [Windows retirement evidence](../evidence/cloud-windows-mount-retirement-2026-12-01.json) |
| Build provenance | The compiled Zstandard capability checks re-evaluate the selected header and library bytes after replacement. The Linux portable check binds generated CMake link and include selections, compiler inputs and final ELF bytes to the pinned codec materials. Its current hosted Linux and Windows jobs passed. [CMake cache controls](../evidence/cloud-zstd-link-probe-binding-2026-12-01.json) · [Linux provenance](../evidence/cloud-linux-codec-build-provenance-2026-12-01.json) |
| Hosted tool downloads | The provisioner retries a reset or another admitted transport interruption within one shared budget. Interrupted bytes are retained in an exclusively created file. A modeled reset followed by the live publisher transfer kept the exact 22-byte prefix and verified all 67,009,694 CMake bytes. Eleven local tests and the hosted compression reference job passed. [Transfer and exact pin evidence](../evidence/cloud-hosted-tool-retry-2026-12-02.json) |
| Format compatibility | The historical and current packed allocator comparison exercised 96 opens across 24 modeled images, with exact compatible reads, defined unsupported-format refusals and zero backing writes. The supported historical install, reader and rollback matrix remains to be qualified. [Allocator transition](../evidence/cloud-dense-format-transition-2026-12-01.json) |
| Packed inode activation | Across 32 modeled images, the current reader recovered all 25 files in each case and the historical Linux reader opened twelve inline images and refused twenty packed images. The current ordinary-file CPU command recovered the exact 131,156-byte sparse file from every image. Independent opens made zero writes and fences. [Reader and migration evidence](../evidence/cloud-packed-inode-reader-compatibility-2026-12-02.json) |
| Packed inode restart and settlement | The dense 4 KiB fixture used three extra 64 KiB units when it reopened after every publication. Ordinary verified reclaim settled both arms at 832 KiB with exact files. With a 29-unit outer capacity, uninterrupted migration packed all 24 inodes. Reopening packed 21 before a safe capacity refusal that preserved the previous checkpoint. [Restart, reclaim and capacity evidence](../evidence/cloud-packed-inode-restart-settlement-2026-12-02.json) |
| CPU salvage | A scoped diagnostic recovered a 135,170-byte sparse file after both copies of an unrelated payload were lost. Its checked path and touched records read 520,776 bytes where the full linear audit read 1,340,954. That prototype established the scoped-read baseline. The linear and packed export paths report the exact retained prefix after a write failure. [Scoped salvage evidence](../evidence/cloud-selected-file-recovery-review-2026-12-01.json) · [Incomplete output](../evidence/cloud-native-partial-output-2026-12-01.json) |
| Paired recovery feasibility | The scoped diagnostic recovered the exact 135,170-byte fixture from paired, packed and sealed volumes after damage outside its read dependencies. It refused irrecoverable damage to a shared sealed unit, even when the changed bytes belonged to another file. Both geometries passed all authority and payload controls in 56 comparisons. [Paired recovery matrix](../evidence/cloud-scoped-paired-recovery-2026-12-01.json) |

The earlier Windows fixture change used an undefined helper in an MSVC-only
translation unit. The correction restored Windows raw, native and portable
coverage. The full hosted semantic index later reached its 360-second
limit twice on the same source. The focused push check passed all eight
queries, and the full scope remains available through workflow dispatch.
[Windows correction](../evidence/hosted-sparse-fixture-parent-2026-12-01.json) ·
[Focused hosted check](https://github.com/strmt7/FlitzFS/actions/runs/46751168218/job/143014374292)

The first detach recheck fixture required NTFS. Its runner reproduced the
same path errors and reported a different filesystem. The corrected fixture
reports the filesystem and checks handle identity and exact path status.
The ReFS test passed held and occupied refusals and a fresh reattach after
confirmed absence.
[Windows retirement evidence](../evidence/cloud-windows-mount-retirement-2026-12-01.json)

## Repeat the offline HIP compile

Extract the signed AMD `hip-dev`, `hsa-rocr-dev` and `rocm-device-libs`
packages into an owned directory. Point to the extracted SDK include
directory and its `amdgcn/bitcode` directory. Choose a fresh output path
so the previous qualification remains available.

```bash
python3 tools/ci/compile_hip_candidate.py \
  --clang "$llvm_bin/clang" --lld "$llvm_bin/ld.lld" \
  --hip-include "$sdk_include" --device-libs "$sdk_bitcode" \
  --output "$new_output"
```

Inspect `qualification.json` and the `compile` and `link` logs, then verify
the AMDGPU ELF and kernel symbols independently. Qualify installed AMD
execution and mounted client behavior in the Windows hardware run.

## Work in this order

1. Carry the CPU namespace proof into the indexed ownership and attach
   work. The writer now reuses verified name records within each transaction.
   Keep population, attach and independent readback separate. Use the current
   ordered and shuffled controls for locality, then qualify mounted startup
   and ordinary I/O separately.
2. Continue storage authority and settlement. Trace indexed ownership and
   packed backing separately. Compare any incremental decision with full
   verification, then exercise reclamation across steady churn and retained
   readers.
3. Carry the checked Windows detach behavior into mounted client testing.
   Use the exact held, occupied and absent path controls with real
   Explorer or Win32 clients. Observe dispatcher and backing ownership
   through a subsequent reattach.
4. Close the next CPU compression question with a blind corpus and an
   equal-opportunity comparison. Implement a limited decision only when it
   improves settled size, access or resource cost under the same recovery
   contract.
5. Prepare the historical and independent recovery matrix and candidate
   materials. Carry the same external operation witness into the installed
   Windows client and hardware campaigns when those inputs are available.

## Work packages and acceptance

### E01 · Indexed namespace and bounded attach

1. Keep the normal path-based point verifier at smaller counts. For the
   larger verification path, check each expected directory through its
   bound inode and consume paged entries in name order. Verify each name,
   inode, size, type and payload against the independent permutation
   oracle. Require strict progress, one visit per entry, exact final count,
   and unchanged source and selector bytes.
   On the native session path, include an ordinary directory page, an
   explicit pending request, a retained latch after Close, and an initial
   nonempty directory intent. Compare the client-visible flags with
   persisted lifetime state and measure process CPU time independently
   from backing reads. Retain the empty, seven-entry and 240-entry fixtures
   for legacy snapshot and session reservations at page sizes 1 and 1,024.
   [Directory page controls](../evidence/cloud-directory-intent-scan-2026-12-02.json) ·
   [Legacy reservation matrix](../evidence/cloud-legacy-directory-reserve-2026-12-02.json)
   A full indexed listing now reuses the checked directory path within the
   call. A 1,024-name, depth-12 fixture reduced read calls from 1,350 to
   1,182 and bytes from 713,520 to 507,104. Every row matched public pages,
   including the original spelling in the snapshot held across an ancestor move.
   [Full listing evidence](../evidence/cloud-full-directory-listing-2026-12-03.json)
   December 6: keep the existing keyset traversal. A two-variant
   cursor replacement retains exact listing results but increases
   packed read traffic; reject it. Append checked name pages directly
   to the whole-list output and retain the existing single decoded
   inode-page cache across internal pages. Six matched 1,354-entry
   matrices cover empty/1/63/64/65/129/1,025/7-entry neighboring
   directories, both failure units and shuffled/ordered layouts.
   Ordered packed whole reads fall by 12 calls and 8,847 bytes per
   geometry, all other provider receipts and every public page exact.
   No new cache budget or persisted representation.
   [Whole-listing page reuse](../evidence/cloud-indexed-listing-reuse-2026-12-06.json)
   The ordinary WinFsp directory callback now visits its existing
   bounded pages through one session-owned operation. All 18 RAM
   profiles match independently checked pages; aggregate maximum-32
   backing bytes fall by 10.99%, and the six size-1 controls by
   67.93%. Per-directory provider work never increases in the 144
   comparisons. Capture existing scratch only when a page has
   continuation; destroy it on stop, completion or exception.
   Test a foreground edit and pending deletion between pages, and
   retain exact flat and first-page behavior. Scope these counters
   to RAM rather than installed callback timing.
   [Callback query scope](../evidence/cloud-directory-query-scope-2026-12-06.json)
   The exact hosted native callback arm passed 294 tests; wide 385-entry
   provider bytes dropped 47.84%, with narrow and short controls equal.
   [Hosted reconciled receipt](../evidence/hosted-cpu-directory-ntfs-packages-2026-12-06.json)
   Pair adjacent data reads within the protected stripe audit while preserving
   per-unit verification and recovery. The matched sealed reopen uses about
   15% fewer backing calls at the same byte count and retains the full audit
   before and after the provider's fences.
   [Paired stripe and reopen evidence](../evidence/cloud-paired-stripe-audit-2026-12-03.json)
   Keep both read paths in the sealing comparison. The private probe pairs
   adjacent target reads and falls back to one unit per read when necessary.
   Every unit still has its own checksum, zero-tail and exact source-byte
   comparisons. In 48 matched Linux RAM cases, new-seal verification reduced
   aggregate target reads from 5,322 to 3,234. Keep the one-unit control, the
   two-unit read refusal, and the changed target and source readback cases.
   [Paired sealing verification](../evidence/cloud-paired-seal-verification-2026-12-04.json)
   Native open contexts now address their slots directly and retain a serial
   for each issuance. Verify stale aliases after reuse, provisional adoption
   and Close after a failed retirement. Compare mounted callback costs with
   the full table and with sparse occupancy. Keep context admission and
   per-inode delete intent accounting separately observable.
   [Handle lookup replay](../BENCHMARK_PROTOCOL.md#measure-native-handle-lookup)
   The handoff and intent queries now visit occupied slots and pending
   inodes. Keep the empty, sparse, full, provisional and retained latch
   cases in CPU replay. Verify pending metadata and final retirement with
   several different inodes whenever latch storage or disposition changes.
   [Lifetime query replay](../BENCHMARK_PROTOCOL.md#measure-context-and-delete-intent-checks)
2. Keep the matched 8,192-name, 100,000-name and ordered million-name
   readback receipts as CPU references. The 4 KiB million-name control
   attributed 38.70 GB to leaf inventory and 33.95 GB to selected reads.
   Reusing the last checked packed page reduced them to 1.70 GB and
   0.45 GB respectively. Reuse is scoped to one call and its existing
   snapshot and backing pin. Carry the independent oracle, separate phase
   counters, fence splits and RSS samples into any change to this path.
   [Matched readback and phase data](../evidence/cloud-indexed-inode-readback-2026-12-02.json)
   During writable attach, use the checked inline suffix in each packed
   frame to verify its layout and account for its allocation. The 32,768-file
   replay removed 65,536 allocation requests per attach with identical
   backing traffic and durable hashes. Bring the same allocation and I/O
   counters to the installed-client runs.
   [Packed inline audit evidence](../evidence/cloud-packed-inline-audit-2026-12-03.json)
   Apply the same checked frame to standalone inline inodes. Ordered
   8,192-file runs avoided 10,975 requests per attach because the namespace
   walk already proves both replicas for some records. Shuffled runs
   avoided 16,384 requests at 8,192 files and 65,536 at 32,768 files. The
   latter saved 1,114,112 requested bytes at both failure units. Packed and
   extent-only controls matched their allocation counts. Preserve both the
   lifetime-marker check and the independent replica proof in future changes.
   [Standalone inline audit evidence](../evidence/cloud-standalone-inline-audit-2026-12-03.json)
   Keep the checked branches and leaves of the paged tree within the
   standalone namespace audit's scratch allowance. The shuffled 32,768-file
   fixture traced 417.2 MB of attach traffic to those pages. Expanding only
   the rotating leaf cache saved about 1.4 MB. Retaining branches and leaves
   during the namespace walk removed 368.1 MB of pre-fence reads at both failure
   units. The post-fence reads and independent recovery matched. Carry separate
   namespace and inventory counters into larger and installed-client runs.
   [Scoped namespace lookup evidence](../evidence/cloud-indexed-namespace-lookup-2026-12-03.json)
   Reuse the seeded 32,768-file and 131,072-file controls when comparing
   attach policies near and beyond the checked-page allowance. The larger
   replay saved 2.24 GB of reads before the first fence at both failure units.
   Preserve the same file order, directory split and backing geometry. For
   E02, the shuffled and ordered standalone populations compact to about
   95 MB at both failure units. The shuffled packed layout compacts to about
   48 MB with the same raw encoding. The retained reader accounts for its
   full earlier image until retirement. Compare follow-on mixed edits using
   the same physical frame categories and record source copy, target copy
   and selector publication separately. At 4 KiB publication read 2.49 GB
   from the shuffled standalone target and 5.69 GB from the packed target.
   The phase trace attributed 0.81 GB and 1.89 GB of target reads to the
   repeated full audits inside equivalence. The direct indexed handoff
   compares the already audited pair. After the target fence, an exact
   mirrored indexed checkpoint rereads and verifies both stored replicas
   using the decoded proof from before the fence. Standalone and packed
   target reads reached 0.96 GB and 1.96 GB at 131,072 shuffled files. The
   healthy mirrored source uses the same exact-checkpoint proof after the
   target fence. Shuffled source reads reached 2.35 GB and 4.04 GB. A
   degraded source receives a full audit and can still publish its verified
   repair. The initial source binding completes the decoded audit and the
   fresh healthy source checks both stored replicas before equivalence.
   Shuffled source publication reads reached 1.38 GB and 2.11 GB respectively.
   Preserve the pre-fence source fault witness as well as the post-fence
   fault and degraded repair cases when measuring mixed edits and pin-qualified
   retirement. The sparse RAM witness now accounts for both replicas and
   each retained image. Four interrupted publications covered 14.875 MiB
   across two different valid selectors. The held source referenced 14.5 MiB
   and retained 28.375 MiB of allocation until its reader closed. The dense
   witness reconciles retired ownership with EOF changes and separately
   measures retirement reads, writes and fences. The follow-up shared-base
   trace retains two generations after sequential member rewrites. Their
   union counts the same stored base once, and either reader can close first.
   The old range becomes reusable only after the last reader closes.
   A matched dense trace now compares publication before four identical
   rewrites with publication after the reader closes. Early publication gives
   the selected image more foreground space. Deferred publication lowers
   held and settled EOF. Release-only work can finish qualified dense tail
   maintenance when a new copy is pending and no identity source was supplied.
   A second trace now calibrates each limit independently. Tight image
   capacity favors early publication. Tight backing capacity favors deferral
   while the old image is pinned. Every refused write preserves its prior
   sequence and can retry after reader release under the same cap.
   The read-only dense estimate now prices both schedules using the active
   append floor, the preserved copy size, retained source ownership and a
   supplied protected append budget. It keeps the configured dense ceiling
   separate from the live provider's admission. A fragmented holdout varies
   payload length and reader close time. The release-aware estimate prices
   the complete copy while the source remains allocated, then credits its
   retired slots. It matched the measured peaks for immediate and mid-burst
   release. The larger-map profile now measures up to 65,536 runs and a
   held-out permutation. Exact accounting uses the shorter complement when
   it fits a bounded probe. The budgeted query now counts both source and
   deferred append runs under one limit. With 64 visits, the costly middle
   range yielded an empty estimate and the smaller queries matched all
   fields in the full estimate. The opt-in WinFsp shadow now runs after idle
   admission and returns the pre-step image and generation. Paired CPU
   replays agreed with the full estimate and acknowledged write results.
   Indexed commits now measure protected append growth against their image.
   The steady RAM holdout matched the recent maximum. A shorter write that
   expanded the stored extent exceeded it at both protection units. Measure
   the retained payload span and metadata fanout before conditioning a growth
   forecast on write history. The trace with an extent-length estimate and a
   narrow zero-extension case matched all 16 RAM provider decisions. Carry
   observations only within the active image. Commit receipts now reconcile
   encoded records, index page copies and padding at both failure units,
   through inline promotion, a paged index split and a retained recovery
   tail. The larger split and shared-base holdouts found shortfalls even
   when the forecast priced one path at the current height. At 4 KiB, that
   budget covered both ordinary overwrites. Group retirement added record
   bytes while the root split increased index pages as well. The receipt
   now counts replaced leaves, replaced pages and written pages, and
   measures native name-index bytes separately. The split replaced three
   pages and wrote seven. The paged projection now reuses the writer's
   split and merge rules for a known staged batch and returns an end
   bound without encoding records or writing. Bind it to the image,
   checkpoint and append floor. Measure how often the mount has a known
   batch at a reclamation opportunity and how much extra index work the
   query adds. Price unseen shapes with a conservative bound or make the
   advisory choice unavailable.
   A fully planned refusal now carries the exact encoded end without a
   second planning pass. The in-place query checks the image, generation
   and append floor before using it. Match the in-place retry against the
   bounded allocation estimate and record partial placement refusals as
   lower bounds. Measure copy-first replay independently and keep the
   provider's current capacity observation separate.
   Compare demand misses, copy cost and peak space with measured reader releases.
   Sample the provider reserve from the opened file before the opportunity
   and check client acknowledgement in the separate mounted trace.
   Use qualified provider observations for physical gains.
   [Held-out replay and invocation](../evidence/cloud-indexed-namespace-heldout-2026-12-03.json)
   [Compaction and retirement evidence](../evidence/cloud-indexed-compaction-settlement-2026-12-03.json)
   [Handoff audit evidence](../evidence/cloud-indexed-handoff-audit-reuse-2026-12-03.json)
   [Fenced replica evidence](../evidence/cloud-indexed-handoff-fenced-replicas-2026-12-03.json)
   [Source replica and repair evidence](../evidence/cloud-indexed-handoff-source-replicas-2026-12-03.json)
   [Bound source evidence](../evidence/cloud-indexed-handoff-bound-source-2026-12-03.json)
   [Protected units and released allocation](../evidence/cloud-reclamation-unit-coverage-2026-12-03.json)
   [Shared base across retained generations](../evidence/cloud-shared-base-reader-reclaim-2026-12-03.json)
   [Dense reclamation timing and release eligibility](../evidence/cloud-dense-reclaim-timing-2026-12-03.json)
   [Image and backing capacity controls](../evidence/cloud-dense-reclaim-capacity-2026-12-03.json)
   [Read-only reclamation estimates](../evidence/cloud-dense-reclaim-estimate-2026-12-03.json)
   [Fragmented reclamation and reader release](../evidence/cloud-dense-reclaim-fragmented-2026-12-03.json)
   [Dense estimate cost profile](../BENCHMARK_PROTOCOL.md#measure-dense-reclamation-estimate-cost)
   [Budgeted estimate and exact outcomes](../evidence/cloud-dense-reclaim-budget-2026-12-03.json)
   [Shadow maintenance choices and replays](../evidence/cloud-dense-reclaim-shadow-2026-12-03.json)
   [Commit-bound append growth](../evidence/cloud-dense-reclaim-growth-2026-12-03.json)
   [Extent-aware growth heldouts](../evidence/cloud-dense-reclaim-growth-forecast-2026-12-03.json)
   [Append component reconciliation](../evidence/cloud-indexed-append-components-2026-12-03.json)
   [Forecast transfer holdouts](../evidence/cloud-indexed-append-forecast-transfer-2026-12-03.json)
   [Index paths and dependency attribution](../evidence/cloud-indexed-append-paths-2026-12-03.json)
   [Staged append projection](../evidence/cloud-paged-append-projection-2026-12-03.json)
   [Exact refused append demand](../evidence/cloud-refused-append-demand-2026-12-04.json)
   [Bound in-place refusal estimates](../evidence/cloud-dense-refused-append-2026-12-04.json)
   [Ordinary-file provider observations](../evidence/cloud-dense-provider-space-2026-12-04.json)
   [WinFsp shadow query and detached checkpoint](../evidence/cloud-winfsp-provider-space-2026-12-04.json)
   [Exact mounted write admission probe and calibration](../evidence/cloud-mounted-dense-admission-2026-12-04.json)
3. Keep the one-buffer model and the existing full-buffer model as a
   matched pair at 8,192 and 100,000 names. Compare live and durable bytes
   after sparse appends, overlapping writes and intercepted fences. The
   bulk undo journal keeps overwritten durable bytes until a fence and
   restores overlaps in reverse order on replay. The large runs used
   one 9 GiB buffer under an 11 GiB address cap. They established the
   shuffled million-file reference at 154.10 GB of modeled population
   reads, 4.43 GB for writable attach and 52.77 GB for independent
   readback. The name-index query scope reduced population reads to
   140.16 GB at 4 KiB. Carrying the checked original binding into edit
   planning removed 22.66 GB of staging rereads and reduced overall
   population reads to 117.38 GB. The mixed batch covers replacement,
   case-only rename, movement of a staged name, recreation and a dropped
   name.
   The existing pending-inode cases still pass. The subsequent path scope
   reused one decoded branch per name-index level and four decoded leaves.
   The staged binding map takes precedence during resolution. A failed
   lookup through a moved ancestor made zero writes or fences. The
   successful batch exercised cross-directory and case-only rename,
   deletion and recreation, exact inode IDs and preserved earlier readers.
   At one million shuffled files in both geometries, ancestor binding reads fell
   from 30.82 GB to 7.36 GB, target binding reads fell from 31.82 GB to
   18.91 GB, and other staging reads fell from 31.32 GB to 17.35 GB.
   Name planning and object publication matched their control counts.
   A follow-up split the staging reads among root and inode loads, extent
   staging and inode page selection. Reusing the checked root and up to
   eight ancestors reduced modeled population reads by 3.4–48.6% across
   twelve 8,192-file samples at two depths. In two 100,000-file shuffled
   comparisons, reads fell from 4.66 GB to 3.13 GB with 4 KiB and 64 KiB
   failure units. Images, selectors, writes, fences and independent
   readback matched. Transferring bounded payload buffers removed one
   allocation per file in the 17-byte population case. The large-truncate
   path keeps only a bounded copy before releasing the full staging buffer.
   [Matched ancestor staging](../evidence/cloud-indexed-ancestor-inodes-2026-12-03.json)
   · [Matched inline transfers](../evidence/cloud-indexed-inline-payload-2026-12-03.json)
   A 16-directory fixture with 17-byte, 4 KiB and 64 KiB files compared
   whole-file and interior-range overwrite passes at depths two and six.
   Passing the already checked inode into its first edit removed the
   second inode load. At 4,096 files, verified extent staging still read
   about 160 MB per pass. The writes, fences, old reader, independently
   opened inventory and durable image and selector digests matched.
   Keep the checked plain frame while editing its original key. A growing
   extent uses the original payload-only resize when the frame would
   require a larger allocation. Both overwrite phases matched backing I/O
   and durable bytes. A repeated range used the same metadata transaction
   and fences as the control. With both previous replicas damaged, the writer
   refused the whole batch before writing or fencing. Retained readers
   preserved their bytes across healthy replacement and growth. Run both
   the 1,024- and 4,096-file controls through the Windows provider. Attribute transient
   memory and committed work separately before considering a different
   prior-record read contract.
   [Mixed overwrite evidence](../evidence/cloud-indexed-mixed-overwrite-2026-12-03.json)
   · [Frame reuse and fault checks](../evidence/cloud-indexed-overwrite-frame-reuse-2026-12-03.json)
   The store now consumes staged records after the batch limit and current
   checkpoint checks. Keep a phase-local allocation counter to measure
   transient traffic. Test admission refusal, retained snapshots and
   interruption recovery through the existing owned and caller-input routes.
   [Owned commit evidence](../evidence/cloud-indexed-owned-record-commit-2026-12-03.json)
   The staged page ownership control covers 64 edits per batch and verifies
   every name after insertion, rebinding and deletion. Keep a retained
   pre-edit reader through the final tree collapse.
   For path edits, carry the canonical key and UTF-16 length from the
   validated input to destination resolution. Verify both original spelling
   and folded lookup, including names with differently sized UTF-8 mappings.
   Include file and subtree moves and the historical unmeasured directory
   fallback. [Validated path controls](../evidence/cloud-indexed-validated-paths-2026-12-02.json)
   [Staged page ownership](../evidence/cloud-staged-name-editor-2026-12-02.json) ·
   [Fault and digest controls](../evidence/cloud-journaled-ram-namespace-2026-12-02.json) ·
   [Matched planning runs](../evidence/cloud-name-plan-query-2026-12-02.json) ·
   [Staging attribution](../evidence/cloud-indexed-staged-name-bindings-2026-12-02.json) ·
   [Decoded name-page scope](../evidence/cloud-indexed-checked-name-pages-2026-12-02.json) ·
   [Million-name evidence](../evidence/cloud-indexed-million-reopen-2026-12-01.json) ·
   [Transaction reuse](../evidence/cloud-indexed-transaction-query-2026-12-01.json)
4. Put any faster attach decision into shadow comparison against the
   existing complete CPU audit. Include wrong identity, stale generation,
   selected index damage, missing payload copy, detached records, old
   capabilities and allocator disagreement. On a real attached Windows
   run, follow the same shapes through create, lookup, enumeration, write,
   flush and restart. S2 requires agreement with the reference operation
   log and feasible startup and I/O behavior at the claimed tiers.
   The existing audit now reuses the bounded first directory batch between
   sibling walks. Nested visitors retain their outer batch. Match backing
   reads, both fences and durable digests before comparing allocations and
   CPU time. The startup path still checks the full inventory. The next
   admission prototype must bind its authority to the selected generation
   and continue comparing against that complete audit.
   Bound that comparison independently by tree steps, changed-record work
   and combined backing requests from the two opened views. Exercise the
   exact read allowance and an allowance one byte lower. Include selector
   and open reads separately in startup figures. Keep the full audit as the
   oracle while adding allocator and provider observations to the comparison.
   That integrated shadow now checks the current writer's exact root and
   backing identity; it separately reads both selector slots and samples
   the settled allocation revision and provider ceiling. It retains the
   audited prior view through create, overwrite, move and unlink. Both
   failure units and inode layouts match independent recovery, and the
   256-file profile reduces summed matched reads by 51.7% for inline and
   25.9% for packed inodes. The packed overwrite cases still cost more
   than full verification. Before changing admission, measure the cost of
   a deferred comparison under a prospective full-audit budget. The
   training replay of 256 bounded arms selects three quarters of the
   earlier full-audit bytes as both read and changed-record caps. That
   exact rule was frozen before the 128-file interior-overwrite holdout,
   where it reduces total modeled read cost including fallback by 27.9%
   versus full-only and beats unrestricted shadow by 164,840 bytes.
   Preserve both baselines, the prior-audit cost and same selected owner.
   Measure actual fallback service time and the history lifetime on the
   qualified provider. Qualify continuity across the required fences and
   extend the retained source binding to a real installed-client trace. Unknown continuity or
   rotation keeps full verification. No startup decision uses the shadow.
   [Selected ownership evidence](../evidence/cloud-dense-selected-ownership-shadow-2026-12-05.json) ·
   [Prospective budget training](../evidence/cloud-ownership-budget-admission-2026-12-05.json) ·
   [Indexed implementation plan](../IMPLEMENTATION_PLAN.md#4-e01--scalable-native-inode-name-and-extent-storage) ·
   [Namespace code](../../src/native_indexed_volume.cpp) ·
   [Writable admission](../../src/volume_head.cpp) ·
   [Matched directory audit measurements](../evidence/cloud-indexed-directory-audit-scratch-2026-12-04.json) ·
   [Ownership budget controls](../evidence/cloud-indexed-ownership-read-budget-2026-12-04.json)

### E02 · Reclamation and dependency ownership

1. Replay the six-cycle mixed RAM trace through a mounted Windows client.
   Write a replacement at a sparse offset. Shrink and regrow it, rename it
   over the existing file, delete a disposable file and overwrite part of
   the replacement. Alternate a reader that pins the previous image and
   one that releases it before publication. Verify both visible paths and
   payloads after an independent restart. Record the reserved alternate
   capacity, file EOF, occupied backing bytes and retireable bytes.
   At each settled checkpoint, record the selected file identity and provider.
   Sample EOF and standard allocation from the live backing handle. On a
   sparse or compressed host file, also sample disk allocation and allocated
   ranges using the provider APIs. Record unavailable and partial range
   results explicitly. Remote mapped writes can make range observations
   unreliable, so verify acknowledged payloads through the independent reader.
   [Windows sparse allocation](https://learn.microsoft.com/en-us/windows/win32/fileio/obtaining-the-size-of-a-sparse-file) ·
   [Allocated-range semantics](https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ni-winioctl-fsctl_query_allocated_ranges) ·
   [Linux extent comparison](https://docs.kernel.org/filesystems/fiemap.html) ·
   [Mixed trace and per-slice counters](../evidence/cloud-dense-mixed-reclaim-2026-12-02.json) ·
   [Selector and pin coverage with retirement counters](../evidence/cloud-reclamation-unit-coverage-2026-12-03.json) ·
   [Earlier 24-file packed baseline](../evidence/cloud-indexed-extent-trim-2026-12-01.json)
2. Run paired frozen traces at 4 KiB and 64 KiB. Cut during copy, target
   flush, both selector writes, verification and retirement. Reopen
   through the independent CPU reader, compare the acknowledged bytes
   and namespace, and check that any live pin still returns its old data.
3. Profile stack depth, work per slice, and amplification in repair and
   spare-range retirement. Consider a durable cursor after the measured
   slices bound reuse and foreground interference. Test interrupted
   resume with the same pin and successor rules. S3 requires a steady
   or shrinking occupied footprint for a constant protected live set on
   the claimed persistent providers.
   [Reclamation plan](../RELEASE_EXECUTION_PLAN.md#3-allocation-reclamation-and-acknowledged-data) ·
   [Persistent reclaimer](../../src/native_volume_file.cpp)
4. Keep the exact-capacity controls for ordinary copies that preserve
   record encodings. Source verification binds the compacted base size.
   At each tested threshold, the fitting branch preserves publication
   and retirement behavior, and the refused branch keeps the original
   container bytes. Extend the proof to observed allocation on a
   qualified ordinary Windows file. Price variable-size cold work and
   later foreground reconciliation with their own measured growth.
   [Dense rebuild capacity](../evidence/cloud-dense-rebuild-capacity-2026-12-02.json)
5. Attribute packed inode-page staging separately from extent and index
   edits. Measure a single modified row, a full replacement, removal of
   the last row, and inline promotion and demotion. Check exact generations,
   retained readers, allocation and image bytes across both failure units.
   The matched 256-file fixtures now cover these edits and include inline
   controls. Repeat them when changing inode encoding or packed page bounds.
   Keep the same independent inventory and interruption checks through
   private rebuild and packed migration.
   [Packed row qualification](../evidence/cloud-packed-inode-row-storage-2026-12-02.json) ·
   [Indexed volume regressions](../../tests/test_native_indexed_volume.cpp)
6. Preserve the checked extent binding from enumeration through staged
   truncation and retirement. In each geometry, the 273-extent replay
   removed 878,770 modeled read bytes across five retirement quanta.
   Both write and fence counts and the durable image digest matched.
   Truncate and ordinary removal matched their existing read counts.
   Enumerated removals now preserve the checked binding and dependency
   without shifting the verified old payload into an edit buffer. The
   ordinary 96-extent truncate shifted 131,072 bytes, down from
   6,094,847. The remaining bytes came from the staged overwrite and the
   partially retained extent. Ordinary removal and bounded reaping
   shifted zero bytes in the same profile. Keep both geometries, the
   retained old reader and all 264 modeled interruption cuts as controls.
   [Matched extent retirement](../evidence/cloud-indexed-retirement-bindings-2026-12-03.json) ·
   [Matched extent payload movement](../evidence/cloud-indexed-retirement-payload-2026-12-03.json)
7. Count relocation scratch allocation and initialization separately from
   backing traffic. The same-group RAM controls removed one allocation
   and almost 8 MiB of measured zero-fill at a 4 MiB move. The exact
   comparison, write and fence sequence, and durable bytes matched.
   Preserve the source and readback refusal tests when measuring the effect
   on installed CPU time and foreground latency.
   [Tail scratch and interruption evidence](../evidence/cloud-tail-copy-scratch-2026-12-04.json)
8. Reconcile one mounted pilot before increasing load. The single-unit arm
   retires two units in two turns, and the grouped arm retires the same units
   in one turn. Check the client identity and source-bound artifacts for both
   arms. For each read, compare its Win32 completion with the controller
   hold, queued wait lower bound and both provider flushes. Require matched
   recovered bytes and selected image size. Preserve the modeled interruption
   controls for allocator publication and retain the failing operation if the
   mounted observations diverge.
   [Mounted receipt reconciliation](../evidence/cloud-mounted-retirement-reconciliation-2026-12-04.json) ·
   [Mounted comparison protocol](../BENCHMARK_PROTOCOL.md#measure-dense-interior-reclamation)
9. Extend the external client to replay a frozen arrival trace from the same
   durable seed with three schedules. Run foreground requests alone, with
   explicit single-unit retirement, and with explicit grouped retirement.
   Use identical request IDs, offsets, client concurrency and held-reader
   lifetimes. End the retirement arms at equal reclaimed capacity. Publish
   ordinary completion distributions and sample counts alongside maintenance
   time, yields, incomplete scans and the occupied-space curve. Verify each
   acknowledged name and byte through the independent reader after closing
   the mounted client, then check a new write after reopening. Use the paired
   evidence to choose a mounted policy and repeat on the proposed supported
   backing before accepting S3.
   The initial read-only trace passed all 128 scheduled uncached requests
   per arm. Independent replay of its receipts found two overlapping reads
   for single-unit retirement and one for grouped retirement. The follow-up
   probe rotates the three arms over three fresh epochs, inserts two flushed
   writes after the first 64 reads and the owner turn, then checks the exact
   bytes through a fresh writable reopen. All nine portable and revised
   hosted arms passed. The hosted receipts bind 1,152 reads, 18 flushed
   writes and eight overlapping reads to the exact source. Follow with
   sustained allocation cycles and independently scheduled writes that can
   overlap retirement on installed backing. The controlled write at the
   final batch passed all three hosted arms. Its mounted callback started
   before the first fence and returned after the second in both retirement
   arms. Explicit flush, fresh writable reopen and held-snapshot checks
   passed, and the archived receipt pairs matched the hosted verifier.
   Replay the new 24-cycle CPU profile on the supported backing. Both
   retirement arms held the same modeled file extent and retired the same
   capacity. Preserve the refusal while an earlier snapshot is alive, and
   compare the write and read distributions under independently timed demand.
   Include per-write and two-write opportunities at the same retired
   capacity. Compare backing reads, fences and peak EOF at each failure
   unit. Use the existing headroom observation to price any larger batch
   with the same acknowledged operation stream and an independent reopen.
   The provider-ceiling replay verifies eight early refusals and prices
   the rejected appends from the live checkpoint. Its paired early-offer
   replay completed 384 writes within the original ceilings, of which
   94 required one bounded retry. The tight 64 KiB case still needed an
   early offer before 23 of 24 writes at cadences above one. Next vary the
   write sizes and the duration of held snapshots. For proactive offers,
   count allocator slots within the provider ceiling and include an
   allowance for the planned write. On 322 held-out fixture writes, both
   this signal and EOF alone caught 94 refusals, with six and 198 false
   alerts respectively. Compare proactive offers and the early-offer
   recovery on matched operation streams and larger allocation maps.
   Keep the first-attempt refusal, acknowledged bytes, peak EOF, fences
   and scanned bytes visible. Replay the pinned-reader and second-refusal
   controls on the disposable mounted provider. Preserve the Win32 failure
   and zero transferred bytes when retirement cannot fund an append. The
   opt-in paired-file adapter now carries a single synchronous write
   refusal into an admitted idle observation. It confirms the image,
   generation and append floor before sampling the provider and delivers
   the quote under the caller's run budget. Next pair the read-only result
   with an explicit retirement offer that has sufficient earned work.
   Let the client submit a later retry through ordinary admission.
   The disposable mounted capacity control holds the seeded snapshot
   across a flushed primer, then adds a fixture ceiling at the ordinary
   provider's current EOF. The test observer retains the provider's own
   admission checks. Compare a pinned reader, one retirement unit and two units
   against the same refused append and ceiling. Restore provider room
   after the measured retry so handle cleanup has its ordinary admission.
   The corrected hosted run bound the ceiling inside the admitted ordinary
   file owner and reconciled all three owner/client receipt pairs. The pinned
   and one-unit retries returned zero bytes and error 1450. The two-unit
   retry published and flushed 4 KiB at the same ceiling, with an exact
   independent writable reopen. The four-unit mounted control held the
   same cap through CloseHandle. Both published timestamps agreed with the
   independent readers and the reopened EOF matched the cap. Extend the
   trace to multiple live contexts, trim, unlink and subsequent writable
   restart before testing automatic scheduling.
   [Mounted capacity control](../evidence/cloud-mounted-retirement-pressure-2026-12-04.json)
   Account separately for metadata needed when the client closes a handle.
   The CPU model priced six prepublication Cleanup refusals at one or two
   allocation units. It recovered each request at the original ceiling
   once those units retired. The WinFsp Cleanup callback returns void.
   Two writable contexts owed separate updates on the same file and on
   different files, including a holdout with 48 additional names in the
   second directory. A single retirement funded the retried data write
   plus zero, one or two updates at two, four or six units respectively
   in the 64 KiB controls. Compare a mounted reserve with and without a
   later reader. Include outstanding access-time, trim and unlink work.
   [Cleanup capacity controls](../evidence/cloud-dense-cleanup-pressure-2026-12-04.json)
   · [Two-context reserve](../evidence/cloud-dense-write-cleanup-reserve-2026-12-04.json)
   Compare a protected pool of reusable units inside EOF with bounded
   asynchronous retirement after a durable unlink and the last context
   release. Charge trim and unlink to the foreground obligation in both
   arms. Retain the detached state and restart after unlink before final
   retirement in the Windows qualification trace.
   [Full lifetime capacity](../evidence/cloud-dense-lifecycle-reserve-2026-12-04.json) ·
   [Admission design](../NATIVE_CLEANUP_METADATA.md#funding-a-full-handle-lifetime)
   The background reaper now treats a prepublication provider refusal as
   a capacity deferral. Keep a foreground read between the refused and
   admitted reaper turns, and check the published inode counters after
   the provider can admit the remaining work.
   The initial hosted adapter fixture stopped at writable restart because
   its surviving file lacked allocation metadata. The corrected fixture
   creates both files with the ordinary Windows allocation contract and
   checks the persisted FileInfo inputs before restart. The supported
   Windows build passed both funding paths and all 260 native tests.
   A single explicit interior offer can now precede a retry at the same
   refused checkpoint. The 65-extent CPU holdout required two units per
   batch. Four units funded both commits under the original ceiling.
   The 65-, 129- and 193-extent controls at 4 KiB and 64 KiB now compare
   a single eight-unit offer with one exact offer per refused append.
   Every staged arm completed under the original ceiling. The larger
   4 KiB backlogs exposed one initial mapped unit and needed later
   offers after the reaper advanced. An older reader delayed the next
   turn before backing I/O. Verify this cadence on mounted churn with
   multiple detached inodes and competing Cleanup work.
   [Backlog funding replay](../evidence/cloud-dense-reaper-reserve-2026-12-04.json)
   The multi-inode replay keeps seven expected reaper batches, crosses
   inode order and write placement, and reprices the next refused append
   after progress. Compare its two-turn 4 KiB funding with the four or
   five turns that fund only the next append. The snapshot now supplies
   the exact remaining batches from the checked marker and extent state
   when the scan covers the queue, or a lower bound after a partial scan.
   The serialized owner now reuses checked metadata within each quote.
   The 67 matched quotes read 2.03 MB compared with 20.70 MB through
   fresh snapshots. Repeat the mounted trace across a restart and charge both the
   time spent in retirement and the extra space reused inside EOF.
   [Multiple-inode reserve evidence](../evidence/cloud-dense-reaper-backlog-2026-12-04.json)
   · [Checked backlog estimate](../evidence/cloud-checked-reaper-backlog-2026-12-04.json)
   · [Serialized quote comparison](../evidence/cloud-owner-reaper-backlog-2026-12-04.json)
   The opted-in WinFsp observer now pairs the exact refused background
   append with the current provider ceiling and the checked backlog.
   The exact hosted SDK test derived four units for the 65-extent queue
   and funded both reaper turns inside the original EOF. The next
   iteration lets the owner return a checked backlog prefix when a
   foreground callback queues. Repeat the quote after the callback
   drains and use the same source checkpoint when it remains current.
   Collect quote time and callback wait on the mounted multi-inode
   trace and distinguish full quotes from cooperative yields.
   [Reaper quote controls](../evidence/cloud-winfsp-reaper-quote-2026-12-04.json)
   The mounted probe created three sparse files through an independent
   Win32 client and checked the retained selection after delete and
   close. Its quote funded seven commits after the old reader released.
   Independent CPU and fresh writable open confirmed the same EOF.
   The foreground-arrival variant releases the read from inside the
   provider sample. Its archived disposable Windows receipts bind the queued
   callback, deferred prefix, full retry and independent recovery to the same
   source. Retain one admitted observation for each refused append and record
   any intervening publication before comparing its retry. For the next trace,
   repeat the arrival at successive refusals with two live foreground contexts.
   Check exact queued, inspected and remaining batch counts at each yield.
   Confirm the same acknowledged bytes and writable recovery at the original
   ceiling. Keep the read-only observation and retirement writes in the receipt.
   [Mounted recovery](../evidence/cloud-mounted-reaper-probe-2026-12-04.json) ·
   [Foreground-arrival probe](../evidence/cloud-mounted-reaper-arrival-2026-12-04.json)
   The repeated-provider probe opens two independent uncached read handles
   before the volume reaches its ceiling. It schedules a 4 KiB read on each
   successive refusal, validates the two yielded lower bounds and checks a
   fresh complete quote after each read. Its local receipt tests preserve
   older single-arrival captures and require both new process records with
   ordered intervals and distinct ranges. The exact disposable Windows pilot
   reconciled all six binary records and recovered the seven-batch queue at the
   original ceiling. Carry those checks into a marker-read release using the
   matched 32-file CPU seed. Price the extra metadata and retain the warmed
   marker control at the same 64 KiB EOF.
   [Repeated mounted trace and marker-read seed](../evidence/cloud-mounted-reaper-repeated-arrival-2026-12-05.json)
   Two initial scheduled mixed runs each aborted a read. The revised probe
   and its hosted repetition each completed all nine arms. Both runs retained
   their archived read and write records. Keep any later failed client I/O and
   the source exit phase in the receipt. During repeated arrivals, record
   whether each quote yielded before root verification, after the marker read
   or after a checked prefix. The 64- and 128-file CPU controls now verify a
   marker-read yield before the first inode. The smaller controls already have
   the marker cached, and its inode check finishes before the next yield poll.
   Track reads already incurred as well as writes and fences. A fresh
   quote at the same valid checkpoint should recover the exact remaining batch
   count before the owner admits a retirement turn.
   [Marker-read CPU evidence](../evidence/cloud-reaper-marker-arrival-2026-12-05.json) ·
   [Scheduled read protocol](../BENCHMARK_PROTOCOL.md#replay-scheduled-reads-during-interior-reclamation) ·
   [Hosted scheduled read evidence](../evidence/cloud-mounted-retirement-load-2026-12-04.json) ·
   [Mixed replay source and local checks](../evidence/cloud-mounted-retirement-mixed-2026-12-04.json) ·
   [Foreground deferral controls](../evidence/cloud-mounted-retirement-foreground-deferral-2026-12-04.json) ·
   [Aligned write controls](../evidence/cloud-mounted-retirement-aligned-write-2026-12-04.json) ·
   [Sustained CPU replay](../evidence/cloud-dense-retirement-sustained-2026-12-04.json) ·
   [Cadence controls](../evidence/cloud-dense-retirement-cadence-2026-12-04.json) ·
   [Provider ceiling controls](../evidence/cloud-dense-retirement-provider-pressure-2026-12-04.json) ·
   [Early retirement replay](../evidence/cloud-dense-retirement-provider-pressure-retry-2026-12-04.json) ·
   [Shortfall estimate](../evidence/cloud-dense-retirement-shortfall-2026-12-04.json) ·
   [Pinned retirement and second-refusal controls](../evidence/cloud-dense-retirement-retry-deferral-2026-12-04.json) ·
   [Pressure signal comparison](../evidence/cloud-dense-retirement-headroom-signal-2026-12-04.json)

### E03 · Ordinary AMD work and CPU continuity

1. Preserve deterministic CPU service and retirement coverage for no
   device, stale offers, partial replies, malformed frames, pressure,
   cancellation and response delivery failure. Correlate source identity,
   input bytes, publication generation and the application result.
   [Late reply checks](../evidence/cloud-late-worker-verification-2026-12-02.json)
   The synchronous adapters transfer their published result. Hosted
   Windows passed 259 native cases and 1,909 CPU worker assertions on
   the transfer commit. The grouped read verifier now checks the full
   extent before retaining its nonzero prefix. Seven short replies
   reduced payload allocation from 458,752 to 114,695 bytes while
   preserving complete logical delivery and rejection of changed padding.
   The exact grouped-read commit passed all 259 hosted Windows native
   tests, including prepared packed and mixed replies. All 12 push
   workflows eventually passed, including the 13-job CPU and callback
   workflow with the disposable mount cases. Recheck ordinary device
   service at the next exact candidate.
   [Synchronous result ownership](../evidence/cloud-synchronous-worker-result-2026-12-02.json) ·
   [Hosted core runs](../evidence/cloud-advisory-app-cut-2026-12-03.json) ·
   [Grouped reply coverage](../evidence/cloud-native-group-reply-prefix-2026-12-03.json) ·
   [Native Windows run](https://github.com/strmt7/FlitzFS/actions/runs/47069843717/job/144126138408)
2. Trace a matched Win32 workload through the ordinary controller. Verify
   real read, write and collective results at the CPU boundary, and
   record work admitted, ready, verified, consumed and retired. Include
   launch, copying, checks, storage publication and completion in time
   accounting.
3. On the intended AMD machine, bind the adapter, runtime package, driver
   and SDK identities. Capture memory and engine headroom, repeat warmed
   and cold arms, and record CPU continuation under refused or lost
   device work. S4 requires useful automatically consumed device output
   and exact CPU readability on each supported tuple.
   PDH rate counters require two observations. Keep the one-second
   freshness assertion and require safe CPU continuation when a growing
   counter or device enumeration exceeds the measured capacity. Run the
   two-sample and long-gap checks with the intended adapter and confirm
   that stale readings and a changed PCI binding block background work.
   [AMD gates](../RELEASE_EXECUTION_PLAN.md#4-useful-amd-work-and-independent-cpu-continuity) ·
   [Controller](../../src/windows/winfsp_controller.cpp) ·
   [PDH sample collection](https://learn.microsoft.com/en-us/windows/win32/api/pdh/nf-pdh-pdhcollectquerydata) ·
   [PDH counter arrays](https://learn.microsoft.com/en-us/windows/win32/api/pdh/nf-pdh-pdhgetformattedcounterarrayw)

### E04 · Sparse coherence and candidate discovery

1. Use the existing funded catalog and the verified package identity for
   candidate nominations. Measure recall, memory, candidate preparation
   reads, write traffic and historical state retention separately.
   Keep the matched catalog publication cases for replay, expanded
   admission, primary-only credit, schema promotion and refusal. Require
   every pinned and independently reopened binding to match its expected
   state. [Catalog publication evidence](../evidence/cloud-coherence-publish-buffers-2026-12-02.json)
2. The opt-in profitability screen uses the exact compacted geometry and
   expires on a different image or generation. The 64 KiB control at the
   floor matched checked refusal with zero provider access. A later write
   raised the same image above the floor and one profitable group published.
   Keep the mixed Go trace as a control for geometry with room to improve.
   [Checkpoint floor screen](../BENCHMARK_PROTOCOL.md#check-the-compacted-floor-before-group-discovery)
3. Compare common anchors, individual extent candidates and cross-window
   groups on a held-out named tree. Advance the narrow screen through
   ordinary maintenance after exact selection, resource and retirement
   outcomes agree with the reference.
   [Coherence index](../../src/indexed_coherence.cpp) ·
   [Floor evidence](../evidence/cloud-packing-geometry-floor-2026-12-01.json)
4. Attribute discovery traffic to sampling, preparation and final
   decisions. In the 64 KiB Go trace, final refusals contributed
   approximately 2.59 MB. Reusing verified metadata within that
   decision cuts part of the read work. Keep the 4 KiB publication arm
   and price candidate-specific rejection before preparation against
   the full publication comparator.
   Keep the same-checkpoint sampling comparison and the control that
   creates a new checkpoint between samples. The controller releases the
   lookup state when ranking begins. The mixed Go samples saved 370 reads
   at each failure unit, and the 4 KiB arm still published twelve groups.
   [Group decision traffic](../BENCHMARK_PROTOCOL.md#attribute-group-discovery-traffic) ·
   [Sampling evidence](../evidence/cloud-group-sampling-metadata-2026-12-04.json)
5. After the candidate's record membership is known, compare the current
   packed bound with zero bytes for encodable replacements and the
   smallest mandatory rebound length. The 64 KiB mixed trace ruled out
   32 of 33 decisions before store encoding. Keep the 4 KiB publications
   and above-floor refusals in the same replay. The remaining work is
   to determine which proposals can be refused before membership is
   materialized, including every record they might retire.
   Reuse the freshly verified paged root within the size decision. In the
   partial-retirement trace this removed two reads per decision, including
   all 33 refusals at 64 KiB and all 12 publications at 4 KiB.
   [Encoding floor comparison](../BENCHMARK_PROTOCOL.md#measure-group-encoding-after-the-membership-check) ·
   [Size decision I/O](../evidence/cloud-group-pricing-root-2026-12-04.json)
6. Apply the append-only bound first for independent short-extent
   packing. The shadow arms ruled out 155 completed decisions across the
   Go, PostgreSQL, SQLite and targeted controls. All 69 profitable groups
   reached the full comparator. The variant that allowed every old
   rightmost page to retire reached the same decisions as the tighter
   variant that retained the old record count.
   - Revalidate sampled extent identities and revisions on the selected
     checkpoint. Check that the selected records are independent and the
     fresh base's reference parent follows the existing name tree.
   - Quote the conservative packed floor through the existing paged size
     function. Allow the affected old pages to retire and charge the
     mandatory native root rebound length. Continue through the existing
     preparation when the quote is inconclusive.
   - Use `first-warm-pack-floor` to enable the live opt-in comparison.
     Memoize refusals only for the selected image and checkpoint. Keep the
     unrelated-write regression that changes the floor with the same member
     revisions, and the profitable 64 KiB direct pack.
   - Use the indexed mirrored checkpoint's isolation unit for automatic
     selection. The CPU measurements support the floor check at 64 KiB.
     At 4 KiB the measured costs vary by corpus. Use the same inputs to
     compare the quote and preparation on the installed client and measure
     their effect on the time the owner holds a maintenance window.
   [Independent group comparison](../BENCHMARK_PROTOCOL.md#price-independent-groups-before-preparing-them) ·
   [Live packing comparison](../evidence/cloud-independent-pack-floor-2026-12-04.json)

### E05 · Complete-size compression comparison

The first dense profile census now records exact object addresses for
the retained, current and replacement checkpoints. The published-root walk
adds exact replica intervals and includes a distinct paged root left after
the first publication fence. Bind those intervals to the enclosing selector,
all reachable image ranges, and the checkpoint interval that retains each
physical copy. Join those records to operation IDs and keep foreground
writes, selector and allocator controls, and
copy traffic in the phase totals. Validate that the observed-order
simulation reproduces peak backing space, reusable bytes and copied bytes
before testing placement by edit recency. Carry one deliberately long-held
reader and alternate early and late member replacement on the held-out
traces. Compare results by failure unit, and stop before format work if
region slack or cross-region dependencies use the recovered capacity.
[Record census](../evidence/cloud-retirement-record-census-2026-12-04.json) ·
[Spread-edit control](../evidence/cloud-retirement-spread-2026-12-04.json) ·
[Published root census](../evidence/cloud-published-range-census-2026-12-04.json) ·
[Mapped ownership census](../evidence/cloud-retirement-map-census-2026-12-04.json) ·
[Read-denial shadow](../evidence/cloud-retirement-window-shadow-2026-12-04.json) ·
[Interrupted dense census](../evidence/cloud-dense-selector-census-2026-12-04.json) ·
[Region width comparison](../evidence/cloud-dense-retirement-region-quotes-2026-12-04.json) ·
[Interior retirement and restart](../evidence/cloud-retirement-interior-replay-2026-12-04.json) ·
[Architecture experiment](../architecture/WHOLE_ARCHITECTURE_REVIEW_2026-12-03.md#5-measure-independently-reclaimable-regions-in-the-existing-trace)

The allocator-side quote for coalesced ranges matches the complete packing
floor in the controlled replays.
[Allocator quote evidence](../evidence/cloud-dense-interior-quote-2026-12-04.json)

The serialized live quote requires the known writer and active image
owners, paired selectors and roots, and one shared metadata and allocation
budget. The reader-free policy refuses a retained reader before backing I/O.
It matched a closed-image census and actual retirement at both failure units.
The paged metadata cursor can now resume between turns and rejects stale
generations, replacement writers and additional readers before reads. The
one-call volume quote merges window coverage as the cursor emits it.
The allocator cursor also resumes under a per-turn budget, with partial
counts invalidated by changes to logical membership or allocator ownership.
The session now connects them and checks both durable root levels when it
completes a quote. A caller supplies the live interval and turn limits.
Before enabling automatic retirement, implement these steps.

1. Measure completed, pinned and budget-exhausted quotes on the same
   protected append traces used to compare whole-image rotation. Record
   metadata read bytes, map run visits, peak file size and settled EOF.
2. The WinFsp adapter admits an explicit read-only quote turn under its
   existing callback and idle resource checks. Retained intervals count
   against available memory, and admission deferrals release the scan.
   Use this entry point for a matched scheduler experiment. Count abandoned
   work on publication and compare the full quote with rotation before
   choosing a storage action. Keep the one-call quote as an independent
   comparison for fragmented replays. Measure repeat work and callback wait
   time under ongoing foreground edits on the installed client.
3. Use the explicit one-unit batch as the durability control. It checks
   the full recovery and reader bindings and confirms the allocator revision
   within the same owner turn. Keep the independent complete-census oracle
   when testing any change to how many units a batch can retire.
4. The same-directory batch reduces directory writes and scan reads at
   matched capacity in the CPU model. Use both the batch and the single-unit
   control when measuring installed callback wait. Preserve the directory
   cut oracle, stable current readers, prior-reader refusal and sparse
   ownership across a physical directory boundary.
5. Compare matched workloads and require a reduction in total work at the
   same capacity and foreground service targets before enabling dispatch.
   Keep whole-image rotation in the comparison and in the recovery plan.
   Use the explicit SDK timing preflight and the disposable mounted pilot
   to validate attribution. The mounted pilot aligns independent Win32 reads
   with the real provider fences, verifies the retained snapshot, and
   inspects the acknowledged namespace after owner retirement. Carry those
   markers into the sustained foreground workload before selecting a limit.

[Live quote and retirement replay](../evidence/cloud-dense-live-interior-quote-2026-12-04.json)
[Bounded metadata census evidence](../evidence/cloud-resumable-metadata-census-2026-12-04.json)
[Resumable allocator evidence](../evidence/cloud-resumable-dense-quote-2026-12-04.json)
[Resumable live quote evidence](../evidence/cloud-live-resumable-quote-2026-12-04.json)
[Idle quote evidence](../evidence/cloud-idle-dense-interior-2026-12-04.json)
[Reader ownership evidence](../evidence/cloud-dense-reader-ownership-2026-12-04.json)
[Reader-aware quote evidence](../evidence/cloud-dense-current-reader-quote-2026-12-04.json)
[One-unit retirement evidence](../evidence/cloud-dense-live-retirement-batch-2026-12-04.json)
[Grouped retirement evidence](../evidence/cloud-dense-grouped-retirement-2026-12-04.json)
[Callback timing preflight](../evidence/cloud-winfsp-interior-retirement-timing-2026-12-04.json)
[Mounted retirement timing pilot](../evidence/cloud-mounted-dense-retirement-timing-2026-12-04.json)

#### Matched compression experiments

1. Freeze input hashes and extent order for held-out related, unrelated,
   revision-heavy and short-fragment families. Include 4 KiB and 64 KiB
   runs with identical protection, payload access and durable barriers.
2. Retain an independent CPU baseline and an exact bounded pack oracle.
   Price chosen representations after cold publication and retirement.
   Count model, dependency and catalog bytes, retained backing history,
   temporary capacity and image and selector writes.
3. Compare first and warmed handle reads and fresh snapshots at the same
   request offsets. Record CPU time, acknowledgement cost and rejected
   candidate work. S5 requires a held-out complete settled-size gain
   within the declared access and interference budget.
   [Compression frontier](../RELEASE_EXECUTION_PLAN.md#5-strong-collective-compression-and-autonomous-learning) ·
   [Current CPU filesystem comparisons and controls](../architecture/CPU_FILESYSTEM_RESEARCH_2026-12-02.md#implementation-and-acceptance-order)
4. Keep both 4 KiB short-file choices in the replay when occupied bytes
   tie. The frozen SQLite and PostgreSQL profiles now cover one pinned
   rewrite and retirement, with zero grouping writes at 64 KiB. Next
   freeze edit schedules for a base member, a dependent member and an
   unrelated control. Vary update frequency, edit offsets and pin
   lifetime across several replacements. Restart after selection in
   one arm and measure first and warmed handle reads at the same offsets.
   Record the full phase costs and when each saved image unit repays
   staging writes before adjusting automatic admission.
   [Short-file replay](../BENCHMARK_PROTOCOL.md#short-file-rewrite-after-selection) ·
   [Dense rewrite replay](../BENCHMARK_PROTOCOL.md#dense-rewrite-after-selection)
   The same one-replacement profile now covers older and newer related
   members and an unrelated control. The matched 4 KiB settled savings
   are 8 KiB for either related edit and 16 KiB for the unrelated edit.
   The three-replacement trace preserved those savings through varied
   edit lengths, both pin lifetimes and resumed operation. At fixed
   offsets, snapshots and live handles give different read costs. Keep
   both arms until an installed-client trace prices the actual mix.
   [Repeated selection and read costs](../evidence/cloud-short-rewrite-evolution-2026-12-02.json)
   [Edit matrix](../evidence/cloud-short-rewrite-role-matrix-2026-12-02.json)
5. Add an exact-sharing control on existing ReFS fixtures when the host
   confirms eligible same-volume copies. Record cluster size and actual
   sharing before the first short write. Repeat the related-file trace
   separately, with base unlink and delayed snapshot retirement, and
   verify both current and held bytes through independent reads.
   [Clone and retirement research](../architecture/CPU_FILESYSTEM_RESEARCH_2026-12-02.md#shared-extents-and-foreground-durability)
6. Shadow-price one already live, independently decodable earlier extent
   as context before creating a new shared base. The 4 KiB mirrored model
   gained 168 KiB on the PostgreSQL revisions and 80 KiB on SQLite against
   the best independent portfolio. The extra retention reserve consumed
   both gains. Replay old-owner retirement and re-encoding with the native
   namespace, selector, write amplification and first-read costs included.
   [DirectStorage and collective design](../architecture/DIRECTSTORAGE_COLLECTIVE_COMPRESSION_2026-12-03.md) ·
   [Matched CPU screening](../evidence/cloud-collective-context-screening-2026-12-03.json)
7. Retire the earlier files in each revision fixture and compare every eligible
   context subset after dropping the earlier owners. In each cohort, the modeled
   full-context and minimum-size results tied independent packing. The existing native grouping engine
   retained a 64 KiB saving at 4 KiB and tied at 64 KiB after actual session
   deletes, snapshot drain and selected-image readback on dense RAM. Use those
   settled sizes and measured I/O to price any shadow candidate that reuses a
   standalone extent.
   [Retirement evidence](../evidence/cloud-context-retirement-review-2026-12-03.json)
8. Use the existing cold-sealing arm as a control for write-heavy cohorts. At
   4 KiB it improved initial size by 64 to 128 KiB and added roughly 2.5 MB
   of settlement writes. The final allocations and fixed-range reads tied
   ordinary grouping with the earlier revision kept or removed. The quiescent
   arm waits for retirement before offering cold sealing. It saves another
   128 KiB at 4 KiB, with about 2.5–2.8 MB of added writes and no gain at 64 KiB.
   Reopening and writing once preserves the 128 KiB lead. Eight writes and
   ordinary compaction erase it. The sealed reopens read roughly 1.1 MB
   more. Next compare idle intervals, mixed short and large files, and the
   cold and warm random-read costs. Use an unchanged workload control before
   adjusting automatic scheduling.
   [Cold sealing comparison](../evidence/cloud-cold-seal-retirement-2026-12-03.json) ·
   [Quiescent sealing comparison](../evidence/cloud-quiescent-cold-seal-2026-12-03.json) ·
   [Resumed-write comparison](../evidence/cloud-cold-seal-reopen-writes-2026-12-03.json)
9. Measure the live extent records and fixed controls in the same settled
   packed image. The two 4 KiB sealed controls spent 671,744 bytes each on
   control regions and around 240–259 kB on encoded extent objects. Retain
   the matched footprint output when varying corpus size. The compact paired
   selector shadow saved 64 KiB in all four 4 KiB cases and tied in all four
   64 KiB cases. Both arms passed the 534 modeled established-volume
   interruptions.
   [Packed footprint evidence](../evidence/cloud-selected-footprint-2026-12-03.json)
   · [Compact selector evidence](../evidence/cloud-compact-paired-shadow-2026-12-03.json)
10. The durable-width shadow binds the existing dense anchor versions to
    64 KiB slots and stores the 4 KiB width in checked immutable geometry.
    It verifies peer agreement, including after relocation, and tests
    interrupted creation, zeroed peers, current-reader refusal and read-only
    reopen on a larger failure unit. Writable reopen checks the provider
    before the first write. The settled size reductions repeat after revision
    retirement. [Persisted geometry evidence](../evidence/cloud-compact-paired-geometry-2026-12-03.json)
11. Use the verified surviving selector for read-only inspection after one
    slot read failure. Verify its complete bound image. A selected image
    that is unavailable causes refusal. Writable startup still requires
    successful reads of both slots. Test writable repair after a transient
    read fault clears, and confirm the selected allocation remains owned
    across interruption and retirement. Qualify physical failure containment
    for both copies within a dense allocation before enabling compact paired
    creation.
    [Selector peer read recovery evidence](../evidence/cloud-selector-peer-read-recovery-2026-12-03.json)
12. The deferred advice shadow saves 128 KiB while the range is unmapped.
    It verifies the first charge, ownership across reopen, a full backing
    and 60 interrupted initialization attempts. Late placement raised the
    4 KiB quiescent settlement cost in both mature corpora.
    Moving the explicit offer past the first compaction kept the same
    settled grouping and quiescent costs. Combining compact placement and
    deferred advice saved 192 KiB before the first offer at 4 KiB. Without
    advice, the 4 KiB revision files matched the sealed size and reopened
    with fewer reads. The 64 KiB revision files retained the full 128 KiB
    advice saving.
    The integrated opt-in dense policy now reserves the same logical range
    without mapping either slot. The serialized CPU maintenance owner may
    materialize it only after checked 262,144-byte input funding; a fresh
    owner of an unmapped range sets its floor to current committed input,
    not zero. A partially mapped range follows the existing recovery path.
    Default creation and default reopening remain unchanged. The integrated
    48-arm named-corpus replay now shows 128 KiB savings at every short-owner
    sample (54 matched samples) and all eight end sizes, with equal matched
    group/scrub counts. Continuous and two-window owners map advice in the
    second window, tie at final EOF and use additional reads/writes/fences.
    None of these low-input arms published a durable advice checkpoint.
    A separate 24-arm high-credit replay now crosses busy-import retirement
    with real full-file saves and four quiet windows. One-window owners
    trade smaller EOF for 33.1 MB more aggregate reads and lose 12 durable
    scrub cursor restores. Two-window owners materialize from fresh input,
    match eight scrub checkpoints and four restores, avoid historical
    group credit and save 25.6 MB of reads. Continuous owners tie final
    sizes and checkpoint counts. All 120 selections independently match.
    The matched initialization comparison now separates zero-prepared,
    direct separated, and direct batched records. The opt-in verified empty
    dense path batches both complete records under the allocator's existing
    payload-before-mapping publication. This saves exactly 128 KiB of
    provider writes and one fence, with the same reads, EOF and funding
    charge. All 42 small-area and 60 split-directory concrete cuts, plus
    four valid one-directory visibility controls, preserve exact data and
    permit a fresh user write. Generic creation and updates remain unchanged.
    [Initialization evidence](../evidence/cloud-direct-deferred-advice-2026-12-05.json)

    The third explicit `deferred_input_or_scrub` mode now seeds a first
    useful cursor with the complete direct pair, either on existing fresh
    input funding or from 8 MiB of verified current-generation work.
    The latter settles all current input rather than granting old group
    credit. It consumes the verification receipt once; stale generation,
    unresolved ownership and lost proof cannot fund another first pair.
    The portable fixture verifies both routes, input-only control, stale
    and full-provider refusals and all 42 initial publication cuts with
    exact independent recovery and actual cursor restore. The driver-free
    native SDK test uses the ordinary admitted scrub checkpoint owner.
    [Verified scrub evidence](../evidence/cloud-verified-scrub-advice-2026-12-05.json)
    The fixed three-policy replay now verifies 36 high-credit arms and
    48 additional low-credit controls (504 independent selections total).
    Short restarted purpose owners retain all 12 reopened scrub cursors
    and save 56.0 MB of reads versus input-only at 128 KiB extra per
    volume; versus eager they save 22.9 MB of reads and 720,896 aggregate
    final bytes. Two-window purpose owners tie input-only final size,
    restore the same four scrub cursors, save writes/fences and verify
    more record bytes. The continuous and low-credit deferred pairs
    produce byte-identical logs after mode-label normalization.
    [Three-policy evidence](../evidence/cloud-purpose-advice-replay-2026-12-05.json)
    The read-only group-turn trace now reconciles 95,423 actual
    opportunities across 144 windows. The 25,190 actual lookup turns
    read 48.1 MB with zero newly accepted nominations; 30,235
    cached-only miss turns issue no backing I/O. Later short-owner
    eager sampling exactly matches the purpose control despite
    10.1 MB of additional lookup reads. A single timing-dependent
    extra duty turn has zero work; all data, provider and outcome
    fields remain identical.
    [Catalog turn evidence](../evidence/cloud-catalog-turn-attribution-2026-12-05.json)
    The checked receipt trace accounts for all 25,190 actual
    queries: 2,540 return a representative, 22,650 return none
    (including any filtered primary collision), zero alternate
    collisions and zero new nominations in the named corpus.
    Exact 64/256/512-entry shadows match 313/1,304/2,136 queries,
    representing only 0.35/2.38/4.05 MB of observed read traffic;
    every actual query still runs. Three positive/masked/stale
    modular controls account for 1/0/1 nominations and 1/0/0
    published groups.
    [Checked receipt proof](../evidence/cloud-catalog-receipt-shadow-2026-12-05.json)
    The exact census primitive now enumerates checked object IDs
    in bounded steps, retaining only a sorted 8-byte ID array,
    with no proof until the complete expected count is verified.
    Twelve isolated catalog controls cover 641/5,121/20,481
    objects, both failure units and both legacy/current page widths.
    Including first construction, read traffic is 59.6–66.6%
    smaller than ordinary cached pages on these exact queries.
    Each pass retains 104,960 checked positives across the matrix;
    a shrunken grant, read refusal or partial scan supplies no proof.
    [Exact key census proof](../evidence/cloud-catalog-key-census-2026-12-05.json)
    The explicit CPU controller census grant now retains the
    whole ID allocation only when the existing scan, packing and
    preparation grants remain unchanged. One fresh query
    opportunity may construct a bounded page; continued,
    foreground or busy observations cannot construct it. Invalid resource
    observations or insufficient memory, cancellation or owner retirement
    discard the array. Ordinary positive checks are still live.
    The 36 exact named-corpus controls retain all 2,540 checked
    representatives, replace all 22,650 empty actual lookups,
    and save 45,869,056 read bytes net after 335,872 construction
    bytes. Thirty one-step censuses peak at 776 bytes; all 180
    independent selections, nonquery work, writes, fences and
    group/scrub outcomes match. Sixty windows save reads and 84 tie.
    [Admitted census proof](../evidence/cloud-catalog-controller-census-2026-12-05.json)
    The held-out CMake/Go matrix uses separately seeded noise
    and the existing frozen publisher revisions on the exact
    same binary. All 36 pairs preserve data and checked positives,
    replace 19,307 empty actual queries and save 39,407,616
    additional read bytes; 40 windows improve, 104 tie. The
    64 KiB held-out histories have no actual catalog work.
    Four fixed public source/shift cases each have three paired
    prior/live/stale catalog arms. The actual useful late group
    saves 122,880 complete bytes in both treatments, but the
    eager census costs 2,048 extra read bytes in every sparse
    positive-control pair. The multi-step interruption control
    proves no partial membership, releases on memory refusal
    and rebuilds complete in two new steps.
    [Held-out census proof](../evidence/cloud-catalog-census-heldout-2026-12-05.json)
    The separate opt-in demand-funded policy is now implemented:
    it counts actual successful empty provider results per
    immutable binding, excluding cached-only proofs and
    returned alternate rows, and scales required demand by
    the number of bounded construction steps. Zero preserves
    the explicit eager census control; overall default remains
    disabled. It clears demand on controller reset, retained
    census release or replacement binding.
    [Demand policy proof](../evidence/cloud-catalog-census-demand-policy-2026-12-05.json)
    The frozen 2/8/16 training sweep passed all 108 treatments,
    preserving all selected content and group/positive results.
    Net group read savings are 45,920,256 / 45,635,584 /
    45,099,008 bytes; all are eligible, including sparse positive
    neutrality and no per-window regression. Threshold 2 is the
    exact selected result under the fixed tolerance, and warm
    checked metadata makes it 51,200 bytes better than eager.
    [Frozen threshold selection](../evidence/cloud-catalog-census-demand-training-2026-12-05.json)
    The frozen selected threshold 2 then passed all 36 held-out
    CMake/Go histories without retuning: 39,458,816 read bytes
    saved, 51,200 more than eager, with no window regression.
    The combined selected training/holdout net saving is
    85,379,072 bytes, with all 4,814 actual positive returns
    and exact selected content preserved. Sparse public pairs
    are neutral, not merely byte-exact.
    [Selected held-out proof](../evidence/cloud-catalog-census-demand-heldout-2026-12-05.json)
    Next exercise the explicit selected policy on the actual
    driver-free WinFsp memory owner under serialized resource
    observations, pressure and retirement, with independent CPU
    readback. Advance the bounded prefix parameter shadow
    under the existing 2 MiB allocation cap and frame format
    to address actual compression size, not only discovery cost.
    The prefix shadow is complete: explicit single-thread/content-size
    options reproduce all four original baseline outputs exactly.
    In 630 trials the shared 2 MiB allocator admits 510 byte-exact
    frames and refuses 120; peak counted allocation is 2,053,631
    bytes. Across 11 nonduplicate aligned pairs, the oracle improves
    frames by 277 bytes but adds no modeled physical saving at
    either failure unit. No extra parser is adopted. Preserve the
    strong independent baseline and move to the separate binary/
    numerical cohort before any new compression policy.
    [Prefix portfolio result](../evidence/cloud-prefix-portfolio-2026-12-05.json)
    The indexed memory reopen factory now forwards explicit CPU
    group policy, preserving existing default behavior. A driver-free
    paired SDK callback test is registered; its portable compact
    layout preflight preserves 64 checked positive returns and the
    same 122,880-byte lower-bound group saving while reducing actual
    empty returns from 29 to 2. Await the exact hosted callback run,
    then test optional census retirement when an outer storage
    admission refuses memory. The earlier demand-policy source
    passed all 13 hosted jobs (run 47519736956).
    [Memory successor policy evidence](../evidence/cloud-memory-catalog-callback-policy-2026-12-05.json)
    The first hosted callback regression failed its seed catalog
    check. Preserve that failure: the corrected fixture stops at
    the exact funded group checkpoint rather than all storage
    quiescence, adds a fourth sparse funding input, and retains
    phase/deferral/catalog/owner geometry diagnostics. Its corrected
    portable model is exact. The corrected exact Windows SDK callback
    run also passed 699 checks, with 93 to 66 actual queries, 64
    positives preserved, 29 to 2 empty queries, one 122,880-byte
    group and verified readback; process handles return to 166.
    All 13 exact hosted core jobs passed. The callback test itself
    does not establish owner-device installation.
    [Correction and failed hosted receipt](../evidence/cloud-memory-census-checkpoint-correction-2026-12-05.json)
    The fixed numerical cohort is complete: actual group-then-cold
    saves 5,496,832 of 7,503,872 complete protected bytes at 4 KiB
    and 5,505,024 of 9,437,184 at 64 KiB relative to the best
    independent control. Eight unrelated arms select zero group
    members and tie. All sixteen instrumented profiles match exact
    frame sizes, selected record mixes, occupied bytes and provider
    costs. The quantized held-out result identifies two next tasks:
    price the existing base payload through an equivalent wrapped
    byte-plane trial without extending the current capability, and
    shadow robust ephemeral ordinal lane nominations with held-out
    high-entropy and degenerate controls before any policy change.
    [Numerical group/cold proof](../evidence/cloud-numeric-collective-2026-12-05.json)
    The base-charge shadow is complete on all 16 numerical and
    eight public source profile arms: 173 trials, 93 exact
    candidates, 28 smaller plane charges. Primary group-then-cold
    quantized modeled savings total 401,408 bytes at the two
    geometries; every named source and other numerical family
    ties. All 24 instrumented shadow receipts match. Do not
    extend the on-disk plane feature; next measure the ephemeral
    lane nomination recall and exact protected pair cost.
    [Base charge shadow proof](../evidence/cloud-base-plane-shadow-2026-12-05.json)
    The frozen lane shadow measures 1,807 nonduplicate pairs:
    158 new profitable modular-delta pairs at both units (46
    training and 112 held out), zero extra unprofitable or
    nonintent matches, maximum extra fanout seven. All 18
    sanitizer logs are exact and the shared numerical fixture
    refactor reproduces all 16 prior complete-image results.
    Next implement the explicit CPU current-window nomination
    grant with bounded same-lane composite postings, existing
    exact group pricing, memory/refusal/reset lifecycle, no
    additional catalog format and no enabled default. Require
    actual complete-image benefit beyond the full current
    controller, not additive overlapping pair savings.
    [Ordinal lane shadow evidence](../evidence/cloud-numeric-lane-shadow-2026-12-05.json)
    The explicit current-window controller now converts this
    discovery candidate into actual complete-image benefit:
    36 matched pairs, six wins/30 ties, no size regression in
    any collective order. Fixed group-then-cold saves 7,249,920
    protected bytes; the quantized 4 KiB case reduces six bases
    to two and both independent numerical holdouts benefit.
    All unrelated/public provider and selected results remain
    exact, zero new nominations. Total group-maintenance reads
    rise 6,500,339 bytes and writes 2,375,680; short-range reads
    rise 854,279 in the group-first order. Keep the explicit
    policy and measure actual reuse/read economics before any
    default. Tight ordinary-admitted pressure sheds the extra
    hints, and resumed group work verifies every byte.
    [Actual ordinal controller evidence](../evidence/cloud-ordinal-controller-2026-12-05.json)
    The explicit optional owner shed now releases retained
    census IDs/demand and ordinal hints without cancelling
    active ordinary work or retiring the catalog. The Windows
    outer storage admission applies it on fresh invalid
    observation or memory refusal, not replay. The core
    active-group/partial-census tests and identical portable
    reaper preflights pass. The exact initial hosted Windows
    callback run failed one of 273 entries at the pressure
    append. Both direct reopen calls omitted FILE_OPEN and
    selected the staged supersede path; the uncompleted stage
    correctly refused adoption. Correct both SDK fixture flags.
    Portable adapter-state preflights now explicitly reproduce
    that refusal and prove normal prepared append/deletion,
    reaping, shed and exact data. Corrected exact driver-free
    Windows run passed all 274 entries; the pressure mode
    checked 794 real SDK controller operations, stable handles,
    unchanged selected image, fresh shed and replay preservation,
    one 122,880-byte census group saving and 16 ordinal members.
    This is not installed-owner qualification.
    [Outer owner shed evidence](../evidence/cloud-optional-owner-shed-2026-12-05.json)
    · [SDK reopen correction](../evidence/cloud-owner-pressure-open-correction-2026-12-05.json)
    The exact matched selected-image traces now compare direct
    snapshot, bounded batch and the existing retained writer
    cache over whole-file, hot, same-block and interleaved
    workloads. All 576 traces are verified against original
    inputs without writes/fences; previous selected profiles
    and independent/unrelated controls remain exact. For six
    related group-then-cold profiles, ordinal retained hot
    provider bytes drop 85.34 MB to 1.89 MB, while uncached
    direct and alternating-base batch costs rise. To address
    that exact bottleneck, the indexed batch now uses available
    requested-output credit for request-local multi-base reuse;
    18 of 576 exact paired traces save 142,486,504 bytes and
    23,439 calls with zero regressions. Ordinal interleaved batch
    traffic falls 106.81 MB to 12.01 MB. Direct and writer
    behavior, selected data and all unrelated controls are exact.
    The matched same-file-set scale study now shows that
    family separation loses 43,327,488 bytes of protected
    savings: 128-file training spread creates extra bases or
    loses members, and 256-file held-out spread finds zero
    groups versus 254 members/65 bases when contiguous.
    The separate opt-in bounded ordinal representative index
    now recovers 92,528,640 protected bytes over current-only
    in 12 related comparisons (72 exact profiles); all 12
    unrelated comparisons and all previous current/default
    receipts are unchanged. New 384-file spread holdout
    recovers 384 members at 4 KiB and 325 at 64 KiB.
    Exact hosted driver-free history pressure passes all 278
    entries, including 855 SDK checks and stable handles.
    The additional 659,439,366 read and 160,219,136 write bytes
    and 741 publications make publication timing the next
    bottleneck. The full delayed-publication comparison
    rejected two smaller-granularity size regressions and now
    admits delays only on automatic Zstd-capable full commit-unit
    isolated mirrors; raw fallback stays eager.
    The 192 final profiles have no size regressions; all finer
    fields exactly preserve eager, and seven coarse related
    wins save 10,092,544 bytes, 189,723,527 provider read
    bytes and 543 attempts, with 151 additional members and
    3,424,256 additional write bytes. The actual selected
    record attribution replays all 24 original crossed_var receipts;
    both fine losses preserve base digests and member counts.
    The 143,680 and 108,924 mirrored member payload increases,
    plus measured metadata and allocation overhead, explain the
    entire 262,144-byte regression. The sparse compatible
    per-member portfolio uses actual outer costs and exact
    selected IDs within a checked base family, with complete
    protected-size admission. The initial extra fixed scratch
    grant lost six members; consuming sparse staged alternatives
    instead retains the full existing grant. The final 24
    reconstructed profiles give 15 wins, nine ties, no losses,
    and 3,588,096 fewer protected bytes. The 192 shipped-policy
    profiles have 14 wins, 178 exact ties and no losses,
    saving 3,325,952 bytes with 41 additional members and
    14 additional publications. The independent dual-lane
    delayed holdout found three complete coarse families whose
    price tied at generation 936, then was suppressed by the
    immutable-content attempt key. A bounded generation-aware
    final retry restores all nine members; use a direct generation
    value in the existing map and stable FIFO iterators. A match
    witness removes unrelated prior-only posting work. Across 240
    final profiles no relative or prior-arm size losses remain.
    Fine related pairs retain allocation/counts while saving
    332,939,746 reads and 33,619,968 writes; coarse 11 wins save
    10,616,832 bytes versus eager. Qualify only actual 4/64 KiB
    indexed mirrored automatic Zstd-capable isolation; raw and
    intermediate widths stay eager. Actual selected-scale read
    traces now reproduce all 128 selected receipts and 1,536
    read rows. Fine saves 5,913,429 range bytes; coarse adds
    117,888,713 range bytes while reducing admission reads by
    41,363,563. Actual mixed spread hot outliers switch family
    zero from checked grouped to ordinary records. The CPU-only
    partial-frame pool now preserves the original tile/base grants
    and borrows unused base payload capacity. The rejected one-slot
    trial displaced tiled retention, while the first two-tier trial
    disturbed retained metadata locality. Exact descriptor/backreference
    lookups and health rechecks on optional hits preserve the existing
    metadata path; explicit decoder routes, recovery and scrub remain
    separate. The full 2,112-row comparison saves 6,118,049,454
    range bytes and 818,310 provider calls, without byte/call losses
    or changed admission and selected receipts. Coarse delayed policy
    still adds 28,608,793 range bytes while saving 41,363,563 admission
    bytes; retain that tradeoff. The 24 actual paired dense traces
    now establish effective release-volume membership (1,344 events,
    4,575 observed data records). A 3,744-arm fixed-capacity shadow
    rejects multiple open placement streams: 276 admissions fail,
    and successful multi-stream arms add 137.49 MB of copy bytes
    versus one stream. In-batch ordering shows small held-out gains
    with losses; do not change allocation policy. The four-leaf
    metadata study rejects broad LRU/two-touch and partial-size-only
    admission; exact recurring partial inode/block demands select
    rank LRU within the existing leaf grant. Second-chance is rejected
    on mixed transitions. Explicit decode routes, full/independent
    reads, recovery and selected bytes retain their contracts. Across
    2,148 scale, small and new phase-changing rows, 72 improve and
    2,076 tie; 30,760,960 range bytes and 7,510 calls are saved,
    including mixed transitions, with no byte/call losses. The next
    actual transform shadow covers 478 ordinary/base records with
    8,604 global and 119,123 local trials, exact inverses and complete
    reprice. Existing supported cold sizing saves 1,449,984 bytes;
    proposed global byte residuals add only 40,960 fine GDAL bytes,
    no numeric/text or coarse savings. Additional bit/local modes
    yield no complete savings. Retain the diagnostic, reject the
    new representation. Actual supported cold copy matches all 416
    data-record prices (including 76 grouped dependencies), and
    thirteen funded publications realize the 1,449,984 complete bytes.
    Three coarse no-gain copies previously consumed 2,908,160 private
    target bytes and 393,216 advisory write bytes. Keep rank sampling
    unchanged; an estimate can only trigger exact pricing of at most
    64 data records in unchanged mirrored 64 KiB geometry. Use a
    zero-charge rebound root and exact occupied publication boundary
    to prove no smaller target, with no private writes or charge.
    A misestimated grouped GDAL winner still publishes (extra
    508,400 source read bytes and 14 screen turns); the other
    twelve winners remain receipt-exact. Net source reads fall by
    4,024,113 bytes and 1,847,296 input credit bytes remain unspent.
    The larger heterogeneous shadow covers 96 verified selections
    and 11,103 data records, including 846 grouped members. Equal
    protected-byte strata recover seven missed material cases
    (1,744,896 complete bytes), retain all previous material
    admissions, avoid fifteen nonmaterial rank admissions but add
    three others. Net projected complete savings +622,592 and
    private target bytes -5,718,016; sampled decoded bytes
    +10,619,235. Weighted rank decisions tie; reject hybrids with
    material losses. Real rank staging on all 96 matched arms admits
    78 by funding, publishes 57 and saves 9,814,016 bytes; 18 lack
    credit. The feasible byte shadow projects +24,576 complete bytes
    and -13,074,432 private target allocation, four recovered
    material cases. The separate pinned Zstandard/LZ4 confirmation
    (48 arms, 21 material) loses none; one nonmaterial removed,
    two others admitted. Across 144 real matched arms, 120 have
    identical funding; rank publishes 82 and protected-byte 76.
    Four material and four nonmaterial gains, fourteen nonmaterial
    losses, 122 ties. Complete savings +221,184, target writes
    -6,299,648, target reads -17,329,250, source reads -4,873,733
    aggregate (95 individual source-read increases), advice writes
    -786,432, selector -294,912, settled input -3,579,904.
    Keep small rank/price proof and final authority unchanged.
    The exact no-gain receipt now removes the predicted 600 large
    and one small actual repeated cold call. All 160 matched arms
    remain exact on selected data, provider counters, charge and
    retained snapshots. Large calls 9,571→8,971; small 499→498.
    Fixed 128 source IDs, no payload slots, complete trial only,
    exact immutable cold mode, unchanged copy quantum/coverage.
    Separate pinned paired cloud timing 75.65→72.27 CPU seconds
    across 27 published repetitions (22 faster); full unpaired
    published timings ~1% slower. Actual successful-frame study:
    46 named profiles/92 arms, 1,300 unique samples, published
    cohort 470 wins, 8,568,355 payload versus 9,534,820 allocation
    capacity bytes. Test-only 128 KiB/8-slot cache retains 399
    wins (22,179,178 logical bytes), peak charge 130,982, exact
    independent re-read and decode. 64/256 KiB retain 279/455
    with eight slots. Payload retention would require a revocable
    separately accounted heap grant, unchanged fallback on
    denial and resource/CPU qualification before enablement.
    The competing no-payload winning recipe reproduces all 470
    published-cohort winning frames; 2,660 exhaustive preset
    attempts become 470 exact replays. Six alternate Zstd 1.5.7
    profiles reproduce 57 own frames. The staged path uses an
    optional <=12 KiB table bound to the checked source digest,
    no retained payload and ordinary fallback. All 160 actual
    stages exact: large full searches 8,971→8,501, small 498→352;
    616 exact winning replays, no failed attempts, previous 601
    no-gain reuses unchanged. Unpaired published CPU large
    230.669419→207.265488 seconds, small 20.057228→15.555686.
    Paired vCPU-pinned published repetitions 73.561764→69.113622s
    (6.05%, 18/27 faster, median 88.073 ms, one profile slower).
    Keep the no-payload design and reject a new payload cache
    without a distinct demonstrated benefit.
    Local cold preset output-vector reuse then preserves 3,921
    complete trials, 20,734 calls and 2,326 winner recipe/digests
    across 40 actual arms. Growths 20,734→6,289; aggregate returned
    winner capacity 25,769,325→25,605,664; exceptional copy only
    after scratch release, 610,082 bytes; peak simultaneously
    retained output vectors 120,923. Both earlier swap alternatives
    retained extra capacity; final exact right-sizing is optional
    and refusal preserves completed output. No persistent buffer,
    format, funding, preset or eligibility change. All 40 actual
    stage arms exactly reproduce (38 funded, 34 published,
    3,198 full trials, 326 recipe/152 no-gain reuses). Published
    CPU aggregate improves 1.53%, but only 15/34 faster and
    median 24.680 ms slower; no latency claim.
    [Exact cold output-buffer reuse](../evidence/cloud-cold-output-buffers-2026-12-06.json)
    The separate hosted semantic provider used all 256 permitted
    tasks on two attempts (40/56 task refusals, 3 GiB peak,
    no OOM kill); all thirteen safe CPU/native jobs succeeded.
    The locally qualified candidate launches the official private
    supervised daemon, sets and validates PyTorch intra/inter-op
    thread counts of one before model work, binds the owned process
    and provider PID file, and confirms/reaps that child before a
    bounded confirmed-pressure retry. Keep exact source and native
    search checks; no cap change. Thirty-eight controlled unit tests
    pass; the exact hosted source indexed 31 files/2,378 chunks,
    verified eight searches and 40 source ranges, and reaped the
    owned daemon cleanly. Task peak 212/256, zero refusals; memory
    still reaches 3 GiB with no OOM kill. Qualify broader inventories
    separately; compare bounded incremental admission if refused.
    [Supervised daemon evidence](../evidence/cloud-semantic-supervision-2026-12-06.json)
    Actual synthetic section-base shadow: six mixed datasets and
    both geometries, 96 bases/198 members; independent four-release
    Zstd plus LZ4 corpus, 30 exact publisher files/3,242,814 bytes,
    two ingest orders, 33 bases/113 members. Neither shared-only
    padding placement wins against the stronger existing control
    in any of 129 groups (sizes up to six). Do not adopt. The same
    existing base/section portfolio improves 80 groups, 54,928
    stored and 90,112 complete 4 KiB mirrored bytes beyond the
    group-only cold baseline; coarse ties. Separate foreground
    same-base method shadow: 1,338 actual candidate outer encodes,
    311 members, three added outer-score wins totaling only 20
    stored bytes and no complete allocation saving, with 70,339
    extra inner bytes. Reject exhaustive outer scoring. Stronger
    existing inner control: all 82 gains anchor→prefix-Zstd,
    66,925 stored/122,880 complete fine-unit bytes, coarse ties.
    Actual opt-in ordinary CPU prefix pass direct control passes
    (606,208→360,448 bytes; revoke restores ordinary exactly). All
    16 baseline selected images reproduce, all retained/selected
    readers exact. Five wins, ten ties, one 8,192-byte holdout loss,
    net 106,496 complete bytes; CPU +71%, provider reads +4,029,734
    bytes. Reject production integration; exact patch retained.
    Next isolate existing prefix recoding on the already-settled
    immutable same-base membership rather than perturb discovery.
    Actual isolated compact copies reproduce 82 gains and add two
    in a separate 32-file four-CMake/three-zlib release cohort:
    95 trials, 84 prefix members, 70,100 stored / 131,072 complete
    fine-unit bytes, six wins and 14 ties over 20 profiles. Source,
    all unchanged object bytes/revisions, root capability, exact
    changed-member bindings and retained readers checked. Direct
    and batch changed-member reads lower provider bytes; CPU mixed.
    No production integration or default change. Next compare
    full outer cold competition; preserve strict byte-preserving
    handoff/recovery, add only separately typed semantic proof if
    actual one-stream integration is justified.
    Exact full cold competition: 81 of 84 candidates still win,
    three original anchor alternatives 29 bytes cheaper in total;
    no new complete election win. 55,546 stored / 90,112 complete
    bytes beyond ordinary cold across 20 profiles; five fine wins,
    no coarse or new publisher holdout complete win. +1.86% grouped
    cloud pricing CPU, not installed. Defer semantic rewrite
    integration; retain strict byte-preserving verifier. Next
    test coordinate-preserving synthetic numerical lane mosaics
    with existing member/outer methods and exact complete price.
    Frozen 34-profile mosaic matrix: 61 actual numerical bases /
    238 members; four synthetic fixed-lane group wins, 65,198
    stored / 131,072 complete 4 KiB bytes. Established numerical
    holdouts tie; block-rotating has no nominations, unrelated
    controls zero groups. Ten named profiles: 100 bases / 317
    members, five tiny group wins (2,607 stored), zero complete
    added bytes. Defer product variant; actual related numerical
    holdouts and bounded block-local recall are separate questions.
    [Numerical lane mosaic shadow](../evidence/cloud-group-lane-mosaic-2026-12-06.json)
    [Settled inner/outer cold competition](../evidence/cloud-group-settled-cold-2026-12-06.json)
    [Actual settled-prefix recoding](../evidence/cloud-group-settled-prefix-2026-12-06.json)
    [Ordinary prefix controller shadow](../evidence/cloud-ordinary-prefix-stage-shadow-2026-12-06.json)
    [Exact outer-price shadow](../evidence/cloud-group-outer-price-2026-12-06.json)
    [Shared-base section placement](../evidence/cloud-group-section-placement-2026-12-06.json)
    [Exact winning recipe](../evidence/cloud-cold-winning-recipe-2026-12-06.json)
    [Actual success capacity](../evidence/cloud-cold-success-capacity-2026-12-06.json)
    [Exact cold trial reuse](../evidence/cloud-cold-no-gain-reuse-2026-12-06.json)
    [Actual protected-byte screen](../evidence/cloud-cold-protected-byte-sampling-2026-12-05.json)
    [Cold sampling shadow](../evidence/cloud-cold-sampling-shadow-2026-12-05.json)
    [Actual cold allocation screen](../evidence/cloud-cold-allocation-screen-2026-12-05.json)
    [Adaptive transform evidence](../evidence/cloud-adaptive-transform-shadow-2026-12-05.json)
    [Foreground demand locality](../evidence/cloud-foreground-demand-locality-2026-12-05.json)
    No new format/default or installed lifetime claim.
    [Effective release placement](../evidence/cloud-effective-release-placement-2026-12-05.json)
    [Partial member cache evidence](../evidence/cloud-partial-member-cache-2026-12-05.json)
    Keep the mounted ordinal default off and owner gates open.
    [Selected read traces](../evidence/cloud-ordinal-read-trace-2026-12-05.json)
    · [Exact batch reuse evidence](../evidence/cloud-batch-base-reuse-2026-12-05.json)
    · [Scale study](../evidence/cloud-numeric-scale-2026-12-05.json)
    · [Representative controller](../evidence/cloud-ordinal-history-2026-12-05.json)
    · [Delayed publication](../evidence/cloud-ordinal-deferred-2026-12-05.json)
    · [Selected record attribution](../evidence/cloud-scale-layout-attribution-2026-12-05.json)
    · [Compatible member portfolio](../evidence/cloud-compatible-member-portfolio-2026-12-05.json)
    · [Qualified fine settlement](../evidence/cloud-fine-delayed-settlement-2026-12-05.json)
    · [Actual scale read traces](../evidence/cloud-scale-selected-read-trace-2026-12-05.json)
    [High-credit evidence](../evidence/cloud-deferred-advice-high-credit-2026-12-05.json)
    · [Owner cadence evidence](../evidence/cloud-deferred-advice-owner-cadence-2026-12-05.json)
    [Integrated policy evidence](../evidence/cloud-deferred-dense-advice-policy-2026-12-05.json)
    · [Deferred advice evidence](../evidence/cloud-deferred-packed-advice-2026-12-03.json)
    · [Combined comparison](../evidence/cloud-packed-control-interactions-2026-12-03.json)
13. The read-only dense estimate now prices staging and fully packed
    outcomes both with existing advice and with its missing slots filled.
    Compare the estimated settled size against the current fully packed
    size to isolate changes that save actual allocation slots. Give no size
    credit for sealing if the journal consumes the entire reduction.
    Retain the current funded path for already mapped advice.
    The repeated quiet traces compare eager, paid, size-gated and absent
    advice. The mixed trace also isolates persisted scrub progress and
    catalog reuse under acknowledged workload funding.
    [Estimate and replay evidence](../evidence/cloud-dense-seal-footprint-2026-12-03.json)
    · [Repeated quiet-period evidence](../evidence/cloud-quiet-lifetime-2026-12-03.json)
14. The controller now consumes up to four catalog probes per
    opportunity. Only one can read the provider. The others require
    checked absence in the same index snapshot. The matched replays
    finished every 4,000-offer window. Extended controls verified
    equal logical lookups, provider traffic and selected bytes.
    [Bounded catalog lookup evidence](../evidence/cloud-catalog-quiet-lookups-2026-12-03.json)
15. The CPU replay now interrupts a stale nomination lookup with a foreground
    read, rebinds the running controller to a newer catalog and admits another
    foreground read before maintenance resumes. Both deferrals leave lookup
    and backing activity unchanged. The live alternate yields one group, and
    an independent reopen verifies all 14 files. A second replay uses funded
    maintenance to publish two catalog generations on the same binding. The
    running controller finds a nomination from the new checkpoint, and the
    independent reader verifies all 20 files, including sparse funding input.
    Measure scheduling delay and callback latency on the installed host before
    tuning the per-opportunity probe cap.
    [Foreground and catalog rebinding evidence](../evidence/cloud-catalog-foreground-transition-2026-12-03.json)
    · [Funded generation evidence](../evidence/cloud-catalog-funded-generation-2026-12-03.json)
16. Retain the Go two-size matrix and its expanded control that keeps both
    file revisions live. Grouping saves 192 KiB after sealing when the
    earlier files remain at 4 KiB. The savings disappear after earlier-file
    deletion and reader drain. At expanded scale, the deferred seal after
    retirement needs about 4.6 MB of added writes. Zero or one edit per
    reopen preserved the size lead for four cycles. Eight edits per
    reopen erased it at both failure units. The eight-cycle idle trace
    found an equal-byte owner traffic crossover at the fifth 64 KiB
    reopen. Use installed read and write weights to judge that crossover
    and compare it with forecast seal lifetimes from foreground activity.
    [Go phase and footprint comparison](../BENCHMARK_PROTOCOL.md#go-source-size-and-retirement-comparison)
    · [Repeated Go seal and reopen comparison](../BENCHMARK_PROTOCOL.md#compare-a-single-seal-with-recurring-offers)
17. The dense seal preflight exposes planned backing writes, required
    foreground bytes and unspent input on the same settled plan. Keep
    these fields paired with the actual journal charge and provider
    traffic when evaluating a lifetime-aware admission policy.
    [Seal funding and provider traffic](../BENCHMARK_PROTOCOL.md#compare-seal-funding-with-counted-writes)
18. Use the action-aware Go profiles to price changes to seal preparation
    and tail packing independently. Preparation exceeded the planner's
    full charge at both failure units. Tail packing added about 1.05 MB
    at 4 KiB and 1.51 MB at 64 KiB. Preserve publication and retirement
    proof when comparing changes, and verify provider reads, byte writes,
    fences and settled size against the matched CPU control.
    [Action-level seal traffic](../BENCHMARK_PROTOCOL.md#attribute-seal-writes-by-action)
19. Batched selector verification reduces modeled provider requests
    during tail packing and refuses retirement if either full slot
    differs or cannot be read. Known extended anchor verification
    reduces requests across the relocation fence. Keep those controls
    when measuring mounted request cost or changing preparation writes.
    [Batched metadata read evidence](../BENCHMARK_PROTOCOL.md#measure-batched-retirement-readback)
20. The private memory workspace cut modeled seal backing writes by
    1.32–1.37 MB and peak file extent by 576–832 KiB in the expanded Go
    trace. The lease capacity was 832 KiB in each case. Keep backing
    traffic, workspace bytes and final protected footprint as separate
    measurements in the installed replay. Compare accepted, declined and
    revoked memory offers under foreground pressure. Use the same warm
    edits, quiet intervals and independent readback to check whether a
    measured benefit survives the workspace lease and avoids repeated
    short-lived seals.
    [Workspace replay and commands](../BENCHMARK_PROTOCOL.md#compare-file-and-memory-seal-workspaces)
21. Quote the memory offer with `estimate_dense_seal_footprint(bytes)` and
    the file workspace with the existing no-argument call. Match the private
    lease capacity, priced backing extent and input debit to the actual arm.
    Treat a missing quote as a missing candidate in the replay. Keep peak
    extent, live provider admission and measured write amplification
    separate from the modeled quote when comparing early and delayed sealing.
    [Lifetime evaluation design](../architecture/WHOLE_ARCHITECTURE_REVIEW_2026-12-03.md#4-price-cold-sealing-across-an-entire-lifetime)
22. Use the ordered edit replay to compare several quiet-window lengths.
    For each candidate, record prior foreground input, touched extents,
    reclaimable bytes and projected staging demand before reading the next
    part of the trace. Compare its offer with the best offline timing on
    a held-out corpus. Price every additional backing write and fence,
    and measure the complete occupied-file trajectory after the last edit
    burst. Verify the earlier view and independently open each selection.
    [Matched timing replay](../BENCHMARK_PROTOCOL.md#replay-the-same-edits-with-different-seal-timing)
23. The all-opportunity PostgreSQL and SQLite comparison found no fixed
    quiet window that consistently picked the best four-cycle outcome.
    For the next candidate, keep the same total edited bytes and move the
    edits between a single extent pair and several files. Log committed
    input, touched extents, settled footprint, future append headroom and
    extra backing writes. Compare longer read-only tails with sustained
    rewrites. Use the minimum over the same tested opportunities as a
    reference and verify that each candidate can price an offer from the
    information available at that point.
    [Quiet-window and footprint comparison](../BENCHMARK_PROTOCOL.md#compare-quiet-window-rules-with-every-seal-opportunity)
24. Keep the matched locality arms when testing a bounded history of
    distinct edited extents. At 4 KiB, spreading eight edits per reopen
    across the Go targets reduced the sum of four size samples by 128 KiB
    under the tested best timing and increased final size by 768 KiB.
    The eight-cycle replay retained the 768 KiB difference on the quiet
    tail when using the four-cycle choice. A later offer removed the
    difference in that Go case and improved the eight-sample size sum.
    The offers at reopens 4 and 5 gave the same final sealed sizes in
    the three quiet Go tails. None improved the eight-sample size sum
    against the best early offer when edits continued. Use the observed
    locality and measured owner write cost with any quiet-period trigger.
    The matched late offers also published with an earlier reader still
    holding the mirrored image. Retirement finished after it released.
    The retained file charged 1,472–2,752 KiB above the drained EOF across
    the 12 trials, with identical seal writes and fences. Use the duration
    of that excess when estimating the benefit of the next quiet interval.
    [Per-reopen locality and backing work](../BENCHMARK_PROTOCOL.md#hold-edit-bytes-constant-while-changing-file-locality)
    · [Eight-cycle results](../evidence/cloud-settled-tail-edit-locality-2026-12-04.json)
    · [Later offer results](../evidence/cloud-late-seal-offer-2026-12-04.json)
    · [Retained reader and size-time evidence](../evidence/cloud-cold-seal-held-reader-2026-12-04.json)

    The CMake replay completes this comparison with early and late edits
    over eight reopens, at the same final file digests. In the next
    shadow, test the mirror, a funded offer gated by observed local
    changes, and an offline minimum over the same offer positions.
    Record occupied-byte samples and terminal EOF separately. Charge
    held-reader EOF over measured residence and count small-range I/O,
    writes and fences independently. Include quote refusals and the
    same byte checks on each stable selection. Derive any thresholds
    from training paths and evaluate them on a different frozen source
    family before changing the production scheduler.
    [CMake seal lifetime](../evidence/cloud-cmake-seal-lifetime-2026-12-04.json)

25. Use bounded seal footprint quotes in future timing trials when the
    caller owns a limited opportunity. Apply one visit allowance to the
    source and advice counts. Record when a quote cannot finish and
    retain the full quote as the reference for that allocation geometry.
    Require zero provider I/O and match any returned quote's funding and
    staging fields to the full result before using it as a policy input.
    [Seal quote work limits](../BENCHMARK_PROTOCOL.md#check-the-work-limit-for-a-dense-seal-quote)
26. Price file and private staging together when a timing shadow has both
    resources available. `compare_dense_seal_workspaces` uses one
    allocation observation and separates workspace-specific funding and
    extent bounds. Match it to both independent quotes before scoring
    the decision. Measure actual reserved memory and backing writes
    through publication and tail retirement before promoting a policy.
    [Workspace comparison](../BENCHMARK_PROTOCOL.md#compare-both-seal-workspaces-under-one-allowance)
27. Replay recent long and short Go revisions with precompressed images
    and incompressible controls on the same volume. Keep, partially retire,
    and fully retire the earlier revision. Cross grouping with a private
    seal at the first reopen and measure the same first and warm handle
    ranges across six reopens. Use the retained-cohort size benefit and
    measured write and access costs as inputs to a lifetime-aware screen.
    [Mixed revision replay](../BENCHMARK_PROTOCOL.md#compare-grouping-and-sealing-after-partial-retirement)
28. Add the frozen CMake modules to the packing decision replay. Attribute
    native selected bytes and outer allocation independently. The 64 KiB
    model accepted one group and settled at the same complete footprint as
    independent encoding. Compare a geometry-conditioned early bound with the
    full decision using the same write trace and retained-reader lifetimes.
    At 4 KiB, use the pre-retirement gain and post-retirement tie to check
    whether a forecast can account for the disappearance of shared copies.
    Before changing defaults, measure discovery I/O and backing publication
    together and retain any missed size wins in the report.
    [CMake protection geometry and retirement](../BENCHMARK_PROTOCOL.md#cmake-module-evolution-and-protection-geometry)
29. Hold the write counts and final contents fixed across two interleavings
    of edits to the same four files. Track reuse between reopens alongside
    pre-settlement obsolete bytes and settled physical extent. Select any
    threshold from the development cases and freeze it before evaluating the
    held-out project cohort. Attribute the final capacity, sampled extent,
    publication traffic and repair properties before changing the scheduler.
    The existing in-memory extent change history also needs an explicit
    restart rule before a cross-reopen signal can inform production advice.
    The 160 exact training arms select a simple four-reopen, 64 KiB margin
    rule for the non-locality candidate. The overlap-weighted rule is worse
    on the primary training objective; all 64 KiB cases decline the seal.
    Both rules were frozen before the 80 held-out Go/PostgreSQL arms, all
    of which passed exact recovery. The overlap rule reduces held-out
    sampled regret and terminal EOF versus the simple rule, at the cost of
    additional reads, writes and peak staging. Its training regret is worse.
    Keep both policies diagnostic. For a further independent validation,
    change pair cardinality, hot-member recurrence and quiet-window length
    without fitting on the held-out cohort. Compare against the quiet-only
    baseline and measure full provider traffic and retained-reader release.
    A production signal must explicitly expire with the writer's indexed
    change sequence (or carry qualified restart identity), stay bounded,
    and share existing seal funding and idle admission. Installed-client
    service and staging-cost bounds remain required before promotion.
    [Paired locality replay](../BENCHMARK_PROTOCOL.md#compare-paired-edit-locality-at-equal-input-and-final-contents)

### E06 · Protected representation and evolution

1. Start from the chosen complete-cost representation. Define record and
   dependency framing, version capability, payload bounds, and the exact
   CPU decode and digest rule before adding a writable format.
2. Keep native publication behind the existing checked writer. Exercise
   malformed lengths, missing dependencies, stale members, interruptions
   and both selector replicas against the expected application trace.
   Keep the image, object identity, generation, codec, lengths and digests
   under the shared paged record writer. Compare ordinary append, staged
   preservation and reencoding, and synchronous rebuild at both failure
   units. Admit reencoding memory savings only after exact retained and
   fresh CPU readback and matching provider I/O.
   The mirrored copy keeps its bounded descriptor and frame workspace
   across copy quanta, drops decoded records after comparison and releases
   the workspace before indexing. Exercise both ordinary and folded copies.
   [Record framing](../evidence/cloud-paged-record-framing-2026-12-02.json) ·
   [Copy and probe allocations](../evidence/cloud-paged-copy-buffers-2026-12-02.json)
   Keep fresh and retained CPU decoding controls. Built-in and LZ4 frames
   use the decoded output allocation, and an empty raw frame allocates
   no heap storage. The pinned Zstandard sample retains its 96,016-byte
   library peak. [Decoder evidence](../evidence/cloud-decoder-allocation-2026-12-02.json)
3. Add a new writer capability only after older valid images still mount
   using their own profiles and an intact unsupported selected format
   refuses consistently. S5 and S9 require independent readback and
   restart behavior across the promised reader matrix.
   [Variant admission](../../src/paged_store.cpp) · [Format contracts](../reference/README.md#storage-and-recovery)
4. Batch immutable snapshot reads when adjacent requests share a compression
   base. A batch retains one verified base and checks each member separately.
   Keep both path-local and shuffled traces through mirrored and sealed images.
   Attribute backing traffic and complete occupied size before tuning packing
   around access locality. Measure mounted callback latency separately.
   [Grouped range replay](../BENCHMARK_PROTOCOL.md#measure-grouped-snapshot-range-batches)

### E07 · Bounded maintenance and durable advice

1. Replay one finite sequence of foreground, repair and idle opportunities
   with cold-only, automatic and the best fixed checked branch. Debit
   elapsed work, refusal, staging, publication and pin retirement. Pause
   optional work before and after each backing fence and issue the same
   foreground flush against each arm. Bind the acknowledgment to its
   independently reopened checkpoint and verify the held snapshot.
   [Foreground and background research](../architecture/CPU_FILESYSTEM_RESEARCH_2026-12-02.md#shared-extents-and-foreground-durability)
   Keep the grouping fixture's admitted work budget independent of its
   synthetic idle observations. Each consecutive duty refusal must reduce
   the scheduled wait. The reduced-credit replay proves that the batch still
   retains its independent candidate and preserves every file.
   [Overlap pacing comparison](../evidence/cloud-overlap-pacing-2026-12-03.json)
2. Keep persistent advice rebuildable and tied to its provider, generation
   and checked source. Interrupt optimizer records separately from live
   directories and file checkpoints. Reject stale advice and exercise
   deliberate reset, low headroom and resumed operation. At window rollover,
   check durable bytes, allocation requests and work counts for fresh and
   replaced representatives on independent and related workloads. Keep the
   pass that measures an updated extent after a complete scan.
   [Matched rollover behavior](../evidence/cloud-maintenance-representatives-2026-12-02.json)
   Retain the single encoded advisory record through both slot writes.
   The matched crash matrix covers both survivor directions and all
   modeled creation, update and resume steps. Track the actual mounted
   publication time separately during the foreground interference replay.
   [Paired publication](../evidence/cloud-advisory-paired-publication-2026-12-02.json)
3. Compare scheduler order and interference through ordinary callbacks.
   S6 requires prompt yielding, bounded and useful resumed work, and
   correct file behavior across advice loss and sampling drift.
   [Maintenance controller](../../src/native_maintenance.cpp) ·
   [Windows pacing](../../src/windows/winfsp_controller.cpp)
4. Reuse the image-work decision within each serialized reclamation
   advance. Keep repair priority, tail packing, scratch admission, actual
   funding and checked publication in the matched replay. Compare the
   remaining context and space query counts with mounted callback costs
   before changing how the controller schedules successive opportunities.
   [Reclamation decision replay](../BENCHMARK_PROTOCOL.md#compare-reclamation-decision-work)

### E08 · Explorer, Win32 semantics and lifecycle

1. Keep the driver-free private-DLL job and exact relocated CPU recovery
   receipt alongside the isolated mounted probes. Keep the app model's
   denied tray and rejected row tests, and exercise two distinct displayed
   filenames in the native GUI. The installed client runs should include
   Explorer restart during active ownership and a subsequent clean exit.
   [Tray and file-list qualification](../evidence/cloud-windows-file-list-tray-2026-12-02.json)
   Reconfigure one native build tree across two staged SDKs. Check that the
   selected include directory and library change together with the DLL used
   for bundling. Remove a selected header and DLL in the private fixture and
   require generation to refuse incomplete builds. Record the native build
   result with the exact source and SDK payload digests.
   [Configure regression](../evidence/cloud-winfsp-sdk-selection-2026-12-02.json)
   Keep startup status and adapter lifetime aligned through cancellation and
   worker retirement. The retained-volume fixture verifies that an incomplete
   provider is refused before new RAM admission. Keep the ordinary controller,
   rollback and remount traces on the exact candidate source.
   [Startup and remount evidence](../evidence/cloud-winfsp-startup-admission-2026-12-02.json)
   Preserve the checked Open lookup only within the serialized callback.
   Compare the same deep names on the installed client with cold and warm
   handles, a pending delete, separate overwrite and supersede grants,
   and already-full context admission.
   [Open qualification](../evidence/cloud-winfsp-open-lookup-2026-12-02.json)
2. Use the exact ordinary Windows delete-on-close witness. The path
   returned access denied while a second handle to that directory remained
   open, and file not found after it closed. **Check detach** requests one
   observation after confirmed dispatcher and worker retirement. The
   driver-free fixture kept the volume retained for held and occupied
   paths, then reattached and recovered exact file bytes after absence.
   The new actual WinFsp junction check runs in the existing isolated
   Windows mount job. It uses the application controller, an exclusive
   Win32 write and flush, a share-delete observer on the underlying host
   junction, explicit recheck, and an exact read after a fresh remount.
   The first native build and existing three mounted probes passed. The
   new check stopped at a same-process mounted file open before observing
   the junction. The production origin guard excludes such opens. The
   revised test runs separate creation-time-job clients for write and read,
   records their exact exits, and keeps the junction observer in the owner
   process. The native retry passed: the genuine mount-point tag was
   observed, Windows returned access denied while the observer remained,
   the owner stayed blocked and rejected discard/remount, and an explicit
   path recheck completed detach only after absence. A fresh mount returned
   the acknowledged bytes; both paths, clients and owner retired. Keep the
   separate driver-free six attachment and 40 recovery checks. The installed
   Windows 11 Explorer restart and exact supported provider lifecycle still
   require the owner-device trace.
   [Hosted directory witness](../evidence/cloud-windows-mount-retirement-2026-12-01.json) ·
   [Actual junction check](../evidence/cloud-mounted-application-retirement-2026-12-05.json)
3. Exercise attach, collisions, recovery, detach, tray shutdown, reattach
   and cleanup through the installed helper and external Win32/Explorer
   clients. Include share modes, namespace operations, mapped and cached
   flush, canceled I/O, stable IDs and ordinary error codes. S7 requires
   this trace on the current Windows 11 client for each advertised backing.
   Preserve both raw client transcripts, the independent checkpoint results
   and the exact installed artifact identity. The portable verifier requires
   matching flush, deletion and read witnesses within each helper lifecycle.
   [Transcript checks](../BENCHMARK_PROTOCOL.md#populated-windows-operation-trace) ·
   [Portable witness checks](../evidence/cloud-mounted-client-witnesses-2026-12-04.json) ·
   [Attachment owner](../../src/windows/winfsp_volume_attachment.cpp) ·
   [Windows contract](../WINDOWS_PRODUCT.md)

### E09 · Historical readers and migration

1. Keep the four-geometry CPU compatibility matrix. The last source
   before packed inodes required two existing compiler fixes for the
   historical Linux rebuild. At 4 KiB and 64 KiB failure units, both
   producers wrote identical inline images for linear and dense backing.
   The matrix verifies names, IDs, metadata and data, and exercises the
   current CPU extractor against the same source images.
   Run `python3 tools/dev/run_packed_inode_compatibility.py PREPACKED CURRENT CLI REPORT`
   on Linux. Use `--ram-root` when the disposable tmpfs directory differs
   from `/dev/shm`. The runner bounds new files against live free space and
   releases verified intermediates after their last use. The full 32-case
   report was byte-identical with 64 MiB of modeled available tmpfs and
   peaked at 22.88 MiB of real tmpfs allocation across four files. The
   insufficient-space control retained its partial image for diagnosis.
   Build both fixture executables from the same harness revision and repeat
   with `--check-range` to exercise a sparse hole and written bytes in one
   96-byte export. Keep the report and its executable hashes. When a run
   fails, save `compatibility-failure.json` from the printed tmpfs directory
   with the partial images needed to reproduce the case.
   [Compatibility fixture resource evidence](../evidence/cloud-packed-inode-ram-budget-2026-12-03.json) ·
   [Range and failure receipt evidence](../evidence/cloud-packed-inode-range-receipts-2026-12-04.json)
2. Keep the first write and both sides of the final fence as activation
   cuts. The first cut recovered the inline checkpoint and both final
   fence cuts recovered the packed checkpoint. The checkpoint sequence
   remained 52, and the snapshot held by the migration process retained
   all 25 files. The historical reader returned the expected refusal once
   packing was selected. A first step converted five inodes. Cold resume
   converted the other nineteen and reached the same checkpoint and
   namespace as continuous migration.
3. Keep the twelve-case repeated-restart comparison. Carrying the cursor
   reduced seven scan calls to four at fixed namespace sequence 52.
   The dense 4 KiB restart used 192 KiB more outer backing after three
   reopens. Ordinary verified reclaim used an additional 320 KiB of
   temporary allocation in each 4 KiB arm before settling both at 832
   KiB. At 64 KiB the dense arms matched at 1 MiB after reclaim. Each
   previous reader stayed valid through publication and blocked release
   until its pin was dropped.
4. Keep the 29-, 30- and 31-unit migration controls. A cold run refused
   its final call at 29 units and completed at 30 and 31. The 4 KiB
   reclaim copy needed 32 units after continuous migration and 35 after
   cold migration. One unit below each threshold, the refused copy
   wrote 319,856 backing bytes before release restored the original
   footprint and independently reopened the same selected epoch.
   The exact base-copy check now refuses those limits before writing.
   Carry the same comparison into Windows provider allocation and
   price the next append and private copy separately from the selected
   image and retained history. Recheck after a foreground mutation or
   a change in reusable allocation.
5. Freeze the supported historical Windows executables and media with
   source and build identities. Record archive, selector, allocator,
   namespace, codec and dependency capabilities for each artifact.
   Run exact export and defined refusal, then exercise install, upgrade,
   interrupted migration, resume and the documented rollback on the
   real client. Count source writes and verify that the old image
   remains available until the checked successor is published. S9 requires
   reproducible historical fixtures, named support boundaries and
   independent recovery for every selected format.
   [Reproduce the CPU matrix](cloud.md#compare-historical-packed-inode-readers) ·
   [Packed inode reader evidence](../evidence/cloud-packed-inode-reader-compatibility-2026-12-02.json) ·
   [Packed inode restart and settlement](../evidence/cloud-packed-inode-restart-settlement-2026-12-02.json) ·
   [Packed allocator compatibility](../evidence/cloud-dense-format-transition-2026-12-01.json) ·
   [Format plan](../RELEASE_EXECUTION_PLAN.md#6-windows-experience-compatibility-and-installation)
6. Keep bounded metadata scopes during indexed handoff comparison. Compare
   actual payloads for both exact copies and packed inode conversion. The
   matched 256-file replays cut backing bytes by 71.44% and 71.74%,
   respectively. Repeat the selector and fence trace on the supported client
   and confirm the provider reports the expected writes and flushes.
   [Indexed handoff comparison](../BENCHMARK_PROTOCOL.md#measure-indexed-compaction-handoff)
7. Reopen each compatibility case through the ordinary writer on a private
   RAM copy. Keep the historical writer's packed refusal at zero writes and
   fences. For supported images, confirm the selected image and logical
   sequence after attach, verify the held reader and independently recover
   the newly acknowledged edit. Record repairs to the pre-final-fence cuts
   before counting mutation costs. Carry the same acceptance and refusal
   trace into installed Windows qualification.
   The same-source CMake wrapper now rebuilds the historical raw reader and
   current raw reader without hand-linking libraries. All 32 Linux cases
   recover identical source-image digests to the prior matrix. Every dense
   current writer attaches with one fewer fence (14 healthy 4→3 and two
   pre-final-cut 9→8); all other writer fields remain identical. The new
   driver-free hosted Windows lane uses the exact historical source rather
   than the GCC-patched Linux copy. Its native report matches every Linux
   layout and case field exactly, including all image and extraction hashes,
   source checkpoint and writer counters. All 224 children retired with
   one process in the private job at each admission boundary; the four
   build command trees also retired (one owned residual helper each).
   Preserve these separate executable identities. Installed Windows 11
   upgrade and rollback are still open.
   [Writable compatibility evidence](../evidence/cloud-packed-inode-writable-reopen-2026-12-04.json) ·
   [Historical CPU lane](../evidence/cloud-historical-cpu-lane-2026-12-05.json)
8. Extend the same historical matrix beyond raw-only builds. The
   December 6 Linux replay has 32 raw, 32 Zstandard and 32 LZ4 cases.
   The raw layout report matches the earlier reference exactly.
   Both compressed profiles add a file crossing two complete extents
   and a tail, check full and range extraction and acknowledge an
   eight-byte cross-extent edit while preserving the held reader.
   Every historical/current inline producer pair is byte-identical.
   A same-source raw reader and writer refuse all 64 compressed
   cases with zero writes and fences. All 24 short inodes migrate
   continuously or after restart; the first and final fence cuts
   retain the expected activation. The native Windows lane now
   builds both sources with the same pinned static CPU codecs and
   records their input identities. The exact native `785c9ac` job
   passed all 96 cases, matching every Linux layout and case field.
   All 864 compatibility children and 12 build command trees retired;
   preserve the distinct native executable and codec archive digests.
   Installed upgrade and rollback still need the owner client.
   [Codec compatibility](../evidence/cloud-historical-codec-compatibility-2026-12-06.json) ·
   [Native hosted compatibility](../evidence/hosted-historical-codec-compatibility-2026-12-06.json)

### E10 · Candidate materials and delivery

1. Extend same-source build identity to the Windows staging manifest.
   The Explorer build now binds its clean checkout commit and tree to the
   staged manifest. Requalification checks the exact helper, recovery
   executable, WinFsp SDK payload and all three import inventories.
   The archived `5e29047` bundle carried its exact Git tree and matched
   the qualification receipt. All 46 attachment and recovery commands
   retired with no residual children.
   [Explorer source binding controls](../evidence/cloud-explorer-source-binding-2026-12-04.json)
   CMake records its selected compiler, linker, codec archives and
   headers, and WinFsp import library and headers. Staging checks the
   configured bytes before writing the bundle, and the Explorer check
   matches the WinFsp material to the pinned SDK. The hosted Visual Studio
   Release receipt reconciled the 11 input identities, and all 46
   attachment and standalone recovery commands retired cleanly. Retain
   that build configuration alongside the eventual signing and
   installation records.
   [Configured material checks](../evidence/cloud-explorer-build-inputs-2026-12-04.json)
   Keep the Linux dependency inventory tied to the publisher release,
   verified archive, and extracted compiler identity. Carry the same
   pinned tools through the relocated CPU build.
   [Build-tool qualification](../evidence/cloud-llvm-23-1-7-2026-12-02.json)
   Reconcile each staged notice with the corresponding dependency identity
   and publisher bytes. For BLAKE3, verify the canonical schema, repository,
   tag, commit and file list before checking the captured blob bytes and
   emitted notice revisions. Repeat both checks when updating the pin.
   [Notice provenance](../evidence/cloud-blake3-app-notices-2026-12-02.json)
2. Stage a private offline bundle in a fresh directory. Recheck every row
   after relocation, including runtime absence, changed bytes, wrong
   architecture and package provenance failures. Retain the separate CPU
   and driver-free paths as qualified components.
   The portable Windows staging target now includes the `flitzfs.exe`
   recovery CLI alongside the helper. The Explorer qualification compares
   the bundled copy with the exact build, then moves that executable into
   its own directory. It verifies and extracts healthy linear and packed
   volumes, checks degraded selectors and allocator peers, and verifies
   the prefix salvaged from a damaged extent. The receipt records the
   companion and fixture generator digests plus each retired process.
   On `126d276`, the hosted Explorer job passed all 31 recovery commands
   and confirmed retirement for all 37 process trees in the complete job.
   On `c07da30`, the expanded job passed 40 recovery commands and six
   attachment commands. All 46 command trees retired without residual
   children. The build supervisor separately confirmed retirement after
   one build child outlived its parent.
   [Explorer qualification](../../tools/ci/check_explorer_app.py) ·
   [PE stage models and isolated CPU recovery](../evidence/cloud-explorer-cpu-recovery-package-2026-12-04.json) ·
   [Hosted companion receipt](../evidence/hosted-cpu-selected-ranges-2026-12-04.json)
   The December 6 package lifecycle reuses the full captured CPU
   Explorer bundle reader for each relocation. It writes the manifest
   last, rejects incomplete output, explicitly reselects the prior
   same-source copy and retires only an exact unchanged disposable
   replacement. A foreign file in the replacement refuses retirement;
   the prior package, partial output and separate data fixture remain.
   The six portable tests pass on Python 3.9 and 3.12. Both exact native
   loader cases passed; all 48 command trees retired. Distinct installed upgrades, signed
   delivery and owner-device removal remain open.
   [Package lifecycle](../evidence/cloud-explorer-package-lifecycle-2026-12-06.json) ·
   [Hosted reconciled receipt](../evidence/hosted-cpu-directory-ntfs-packages-2026-12-06.json)
   The distinct historical/current lineage independently builds both
   exact source trees with identical locked CPU codec/SDK inputs.
   Five selected loader launches recheck the precise package bytes;
   the final historical selection follows current-copy retirement.
   The two cross-source CPU recovery arms use independent fixture
   generators and recovery CLI bytes. The eight model tests pass on
   Python 3.9 and 3.12. Exact hosted native loader and recovery passed:
   five selections and 80 cross-source commands, all 85 command trees
   retired without residual children; the two build trees also retired.
   The driver state was unchanged. No historical binaries are
   distributed, and no installed upgrade,
   rollback or removal gate is closed.
   [Distinct-source package lineage](../evidence/cloud-explorer-package-lineage-2026-12-06.json) ·
   [Hosted native lineage](../evidence/hosted-explorer-package-lineage-2026-12-06.json)
   The independent Linux static CPU builds now pass both cross-source
   directions and both same-source controls: 200 direct recovery commands
   match output hashes and 336 full portable commands pass. Exact sparse
   and selected-range recovery, partial output and source bytes match
   across all four arms. Windows loader and installed package remain
   distinct gates.
   [Linux recovery lineage](../evidence/cloud-historical-cpu-package-recovery-2026-12-06.json)
   The source-bound CPU Explorer profile now includes nine exact notice
   and source files. The pinned publisher WinFsp license is byte-exact,
   the existing CPU app notices remain identical, and the Credits menu
   provides the exact attribution and an explicit source link. Seven
   portable tests pass on Python 3.9 and 3.12; the native menu and
   nine-file package receipts passed, with all 48 process trees retired.
   Do not infer permission to distribute a
   detached DLL from the installer exception.
   [Notice qualification](../evidence/cloud-winfsp-notices-2026-12-06.json) ·
   [Native notices](../evidence/hosted-winfsp-notices-2026-12-06.json)
3. Bind signing, exact install, update and removal inputs to the owner
   candidate. S1 and S10 require complete source, materials, image formats,
   dependencies, signatures, support tuples and clean and offline
   installation evidence.
   [Bundle staging](../../tools/ci/stage_volume_app.py) ·
   [Portable qualification](../../.github/workflows/portable-cpu.yml)
4. Preserve portable qualification failures as separate receipts bound
   to the staged executable. Use the retained fixture and last command
   phase to distinguish launch refusal, timeout, unexpected exit and a
   failed comparison after successful execution. Keep the existing
   failure status and verify each retry against the exact artifact.
   [Portable failure evidence](../evidence/cloud-portable-failure-receipts-2026-12-04.json)

### E11 · Durability, repair and independent recovery

1. Bind a reference to the external application's acknowledgement and
   actual flush results. Record namespace and metadata along with bytes.
   Apply fault cuts at the protected append, root, selector and allocation
   transitions, and keep an independent reader for result comparison.
   The paged writer now checks replica health through its reopen fence.
   Carry the same before-and-after checks into the startup session trace.
   Exercise stale provider extent, newly degraded payload or allocation
   views, and failed fences at the appropriate verification boundary.
   Confirm the session either refuses before writes or repairs the
   independently verified selected checkpoint.
   [Paged reopen fixture](../evidence/cloud-paged-resume-confirmation-2026-12-02.json)
   Keep the prefixed shared-base publication checks separated by the
   three modeled interruption modes. Each independently replays every
   measured write and fence boundary and verifies all selected file bytes.
   Retain the combined profile for signature and coverage comparisons.
   [Full prefix interruption trace](../evidence/cloud-prefix-fault-partitions-2026-12-02.json)
   For a failed ordinary-file process campaign, read the operation, policy,
   phase, cut and `retained_fixture_directory` from `active_case` in the
   JSON report. That directory belongs to the failing runner and may
   contain the interrupted image or its recovery output. Preserve those
   files until the case is understood. The runner releases a successful
   case only after comparing its event prefix with the complete trace.
   Compare the `probe_binding` before joining any new split campaign. Its
   checkout tree, executable length and SHA-256 must agree. Keep the
   separate build materials receipt when binding the executable to source.
   Earlier reports without the field still merge when both are from the
   earlier format.
   At `094bcef`, the archived Windows reports covered 976 legacy, 712
   basic metadata and 172 compact-root cuts. The independently recomputed
   partition unions matched the archived results and their probe bindings.
   The Linux legacy campaign verified all 976 cuts with writable
   continuation. Use these receipts for ordinary-file process recovery in
   the declared hosted profiles.
   [Interruption fixture evidence](../evidence/cloud-interruption-fixture-retention-2026-12-03.json) ·
   [Probe binding evidence](../evidence/cloud-interruption-probe-binding-2026-12-04.json)
2. Keep whole-image verification as the reference. The two export modes
   now retain the input handle through output flush and recheck the
   selector, indexed checkpoint and packed allocation authority. Local
   controls verified a changed selector or checkpoint, changed packed
   directory, unrelated dual-copy loss and selected-copy refusal. The
   sealed fixture covered healthy reads and surviving parity. The CLI
   matrix now exercises one- and two-copy loss of a mirrored base shared
   by two files. After dual loss the salvage command preserves the exact
   4 MiB prefix, reports failure and still recovers an unrelated file.
   The sealed fixture also verifies recovery from parity and refusal after
   losing the base's data unit and parity together. Compare the 4 KiB case
   with the prefix and suffix in the lost unit against the same group with
   those ranges in the writable tail. Read every exported extent through
   an independent byte oracle. Extend the trace to partial failures on real
   client copies. The relocated hosted Windows
   executable has verified both modes on the linear and packed fixtures.
   Qualify the supported installed client and backed media next.
   Relocated Linux profiles preserved the exact 65,536-byte prefix
   after a forced short output in both modes.
   When a salvage read fails, probe the bounded range for complete verified
   extents before the fault. Recheck the selected source before appending
   the extra prefix and after flushing it. The portable fixtures cover
   failure in the first, interior and final extents. A destination write
   failure during this fallback still reports the exact retained prefix.
   Keep the redirected directory listing check. Force the output file to
   stop after eight bytes and require both exit status 1 and the exact
   output prefix. Verify the input digest again after the failed command.
   The range export uses the same source checks. Keep the known suffix
   after a lost extent, the verified prefix after an unaligned start,
   and a sealed range longer than 4 MiB in the portable comparison.
   Reject invalid ranges before creating the destination.
   The relocated Linux checks recovered the 701-byte writable-tail
   suffix beyond a lost shared base at both failure units. The same
   command refused the range inside the unreadable shared extent.
   At `92fac87`, hosted portable qualification passed 61 Windows and 84
   Linux commands. Both recovered the same 666-byte suffix beyond a lost
   extent and preserved the same 131,091-byte unaligned prefix. The Linux
   output-limit control kept 65,536 bytes from that prefix.
   [Selected range commands](../PERSISTENT_VOLUME_FILE.md#recover-files-with-the-cpu-diagnostics) ·
   [Range recovery evidence](../evidence/cloud-selected-range-recovery-2026-12-04.json) ·
   [Hosted portable receipts](../evidence/hosted-cpu-selected-ranges-2026-12-04.json) ·
   [Selected path feasibility](../evidence/cloud-scoped-paired-recovery-2026-12-01.json) ·
   [Selected export evidence](../evidence/cloud-selected-file-recovery-2026-12-02.json) ·
   [Shared dependency export evidence](../evidence/cloud-shared-file-recovery-2026-12-03.json) ·
   [Sealed dependency export evidence](../evidence/cloud-sealed-shared-file-recovery-2026-12-03.json) ·
   [Damaged-chunk prefix evidence](../evidence/cloud-salvage-range-prefix-2026-12-03.json) ·
   [Same-handle source controls](../evidence/cloud-recovery-input-pin-2026-12-02.json) ·
   [Extraction output evidence](../evidence/cloud-native-partial-output-2026-12-01.json) ·
   [Listing output evidence](../evidence/cloud-native-list-output-2026-12-02.json)
3. Qualify each physical provider under its declared failure and flush
   conditions in a disposable setting. Exercise failed writes and flushes,
   interrupted repair and interrupted publication, and preserve durable
   acknowledgements. Exercise independent restore from a separate backing
   when both copies of data are unavailable. S8 requires this end-to-end
   client witness.
   [Provider contract](../../include/flitzfs/object_store.hpp) ·
   [Durability qualification](../RELEASE_EXECUTION_PLAN.md#7-durability-and-failure-qualification)

### E12 · Matched comparative measurements

The common Win32 population witness now has an explicit driver-free NTFS
pair runner in the existing Windows application qualification. Both arms
use the existing 1,024-file population client, not a new workload. The
portable verifier fixes the 4,109-operation sequence, checks the earlier
independent population digest, reconciles each final file's queried
compression mode and length, and can match the first population cycle of
a complete mounted transcript. The exact hosted `4089a31` build
verified both arms on 4 KiB NTFS and retired its process. Downloaded
transcripts and all per-file length/mode inventories revalidated
against the frozen independent digest; the seeded per-file storage
sums tie. Keep unavailability if another runner lacks the capability;
do not interpret the sums as protected volume occupancy or real-host
performance.
[Common NTFS witness](../evidence/cloud-ntfs-population-witness-2026-12-06.json) ·
[Native hosted pair](../evidence/hosted-ntfs-population-witness-2026-12-06.json)

The next E12 witness reuses named Win32 copy/flush/readback for the
frozen CMake, Go, PostgreSQL and SQLite revision corpora. The exact
local rebuild matched all four manifests (55 files, 32 directories,
3,998,193 logical bytes). The portable comparator checks the complete
native output inventory and each file digest independently, then
joins separate allocation totals for plain and compressed NTFS.
The exact native hosted run matched all four named pairs and the
seeded pair, with all raw allocation rows independently reconciled.
Keep this named copy-only
accounting separate from the seeded mutation trace, mounted recovery
and installed real-host compression measurements.
[Named NTFS witness](../evidence/cloud-named-ntfs-reference-2026-12-06.json) ·
[Hosted reconciled receipt](../evidence/hosted-cpu-directory-ntfs-packages-2026-12-06.json)

The same named cohort now has copy-only CPU dense references at both
modeled failure units, without the earlier edit schedule. All 32 arms
and their repeated transcripts match exact reopened names and bytes.
Four paired historical schedules remain byte-identical. Fixed controls
account for 64.1–71.4% of the 4 KiB grouped-cold settled backing. Prioritize
small-image control/allocator placement and history admission against
these frozen controls; do not treat guest NTFS file allocation as
equivalent physical-volume occupancy.
[Copy-only density reference](../evidence/cloud-named-copy-density-2026-12-06.json)

The actual funded advice timing matrix has two passes of 96 exact
profiles and all 32 previous eager transcripts unchanged apart from
the two new lifecycle receipt rows. Every funded offer succeeds and
all settled footprints match. Late placement lowers observed peak
128 KiB in 28 cases, and lifecycle write bytes in 28 cases; the four
remaining write increases are at most 576 bytes. Keep the next
first-group paired control-band idea isolated until the fixed
geometry, cross-version and physical provider gates are met.
[Advice timing](../evidence/cloud-named-copy-advice-2026-12-06.json) ·
[Control placement plan](../architecture/SMALL_DENSE_CONTROL_PLACEMENT_2026-12-06.md)
The current-format allocator now shares its placement arithmetic across
decode, allocation, retirement and footprint checks. Anchor and directory
record byte offsets are separated from group payload ordinals. This is
a refactor, not the proposed smaller format.
[Placement review](../evidence/cloud-dense-allocation-placement-2026-12-06.json)
The separate first-group compact shadow now proves the predicted two
allocator-slot saving in all 48 4 KiB copy profiles, while the complete
64 KiB transcripts and transfer images match. Its raw and codec
fixtures verify full fragmented-directory peer recovery, initial
creation, cross-group relocation and the unchanged publication cuts.
Retain the existing production format; next compare larger histories,
make the geometry API explicit and obtain actual provider evidence.
[Shadow receipt](../evidence/cloud-small-dense-first-group-2026-12-06.json)
The follow-up five-cohort lineage matrix includes the pinned expanded
Go tree, earlier retained and retired revisions, and four later
reopen cycles. All 48 pairs retain exact selected/held bytes, and
the 24 compact pairs retain the same 128 KiB saving at every later
checkpoint. The exact current-format Windows lane passed 294 tests.
[Lineage receipt](../evidence/cloud-small-dense-lineages-2026-12-06.json)
The initial-base-anchor refinement removes the first prototype's
measured read/write overhead without changing the candidate geometry.
All 144 copy and lineage profiles retain the correct selected footprint;
the 1,763 compact I/O rows are exact, and all 72 legacy traces match.
Both raw and codec recovery matrices pass, with explicit base-to-
extended header transitions. Next price combined selector and control
geometry in shadow; no production format change.
[Refined anchor receipt](../evidence/cloud-small-dense-base-anchor-2026-12-06.json)
The combined version-5 shadow now has 288 matched workload runs
and exact raw/codec recovery and transfer controls. Selector-only
placement saves 192 KiB in every final compact case against current
production and reduces provider reads/writes. Compact inner roots
can further reduce extent, but retained reopens and lifecycle
work differ; keep the choice explicit.
[Combined geometry receipt](../evidence/cloud-small-dense-combined-2026-12-06.json)
The >250 MiB native-image history now has equal 63/61-overwrite
controls across all three layouts. It retains held readers through
selection and relocation, retires the second-group tail, and resumes
a subsequent exact write. The fixed raw and codec transcripts
match, with the same control-allocation savings at 4 KiB.
[Multi-group receipt](../evidence/cloud-small-dense-multi-group-2026-12-06.json)

The current-format logical file and paged-root geometry contracts now
separate selector extent, fixed selector reservation, advice placement,
inner-root region, paired image starts and catalog capacity. Root I/O
uses the same persisted inner geometry as the extent check, and folded
workspaces retain fixed roots. The 39 raw and 39 pinned-codec target
tests pass; four complete multi-group provider transcripts and all six
recovery-image digests match their respective baselines. Existing bytes,
logical limits, layout and conservative
maintenance charging remain unchanged. This is a production source
refactor in preparation for the joint format decision, not promotion
of the compact shadow.
[Geometry qualification](../evidence/cloud-native-volume-geometry-2026-12-06.json)

1. Prepare a reproducible external witness on the same Windows client
   with fixed tool versions, data hashes, request/query sequences, cache
   policy, concurrency and resource bounds. Verify exact readback after
   every arm.
2. Alternate plain and Windows-native-compressed NTFS, FlitzFS CPU mode,
   and the qualified AMD arm. Use the same scenarios for population,
   random and sequential access, updates, reclaim, restart and protection.
   Record foreground distributions, CPU and GPU interference, consumed
   work, and settled on-disk occupancy.
3. Publish the complete matching conditions and repeatability. S11
   requires device-backed matched comparisons for the claims made in
   release material. CPU runs can qualify the witness and report schema
   ahead of the hardware campaign.
   [Benchmark protocol](../BENCHMARK_PROTOCOL.md)

### E13 · Stabilization and the owner decision

1. Freeze the exact candidate source, build and package artifacts and
   the supported provider, client, AMD and historical reader matrix. Bind
   every accepted result to it and preserve unresolved or intermittent
   failure receipts.
2. Run the rolling and exact-candidate soak from the release plan. Carry
   acknowledged data, capacity, process and device retirement, format
   handling and installed cleanup through interruption and restart.
   Repeat affected evidence after a material source or input change.
3. Assemble one decision packet mapping each of S1–S12 to its exact
   exit evidence and any contingent decision. S12 ends with the owner
   deciding whether to release.
   [Soak and decision plan](../RELEASE_EXECUTION_PLAN.md#8-benchmarks-soak-and-the-release-decision)

## API and documentation review

1. Apply the same function contract form to public entry points. Match parameter
   names with the declaration, state input and output directions, and record
   ownership, units, sentinel values and failure effects. The first pass covers
   `ReadOnlyFile`, `StoreByteIo`, the object store reader and writer, and the
   native volume selector. It also checks the selector guide against the
   implementation and the getting-started steps against the application controls.
   Paged snapshots, writers and staged rebuilds now use the same contract form.
   The paged guide maps open, read, scrub, publication, resume and rebuild to
   their entry points.
   [Contract conventions](documentation.md#describe-function-contracts-at-the-declaration) ·
   [First review receipt](../evidence/cloud-api-contract-review-2026-12-03.json) ·
   [Paged API review](../evidence/cloud-paged-api-contract-review-2026-12-03.json)
2. The native filesystem review now covers snapshot open and copying,
   enumeration, stable inode reads, initial writer ownership, recovery and
   ordinary writes. The native component guide maps current layouts to their
   verification and lifetime rules.
   [Native filesystem review](../NATIVE_FILESYSTEM.md) ·
   [API and retirement receipt](../evidence/cloud-context-retirement-review-2026-12-03.json)
3. The file-session review now covers ordinary ownership, volume creation and
   recovery, open, current-view enumeration, read, write, disposition, flush,
   and the idle indexed storage operations for scrub, repair, backfill, migration
   and retirement.
   The file-session guide states how WinFsp uses these operations and where
   snapshot verification and installed-client qualification apply.
   [File session guide](../NATIVE_FILE_SESSION.md) ·
   [Session API receipt](../evidence/cloud-file-session-api-review-2026-12-03.json)
4. The persistent volume API now records range admission, regular and packed
   creation, provider leases and selected-file recovery. The reader release
   callback uses a guarded weak reference for standard-library portability.
   [Persistent volume file guide](../PERSISTENT_VOLUME_FILE.md#create-inspect-and-resume) ·
   [API and portability evidence](../evidence/cloud-persistent-volume-api-and-wake-2026-12-03.json)
5. The native writer review now covers synchronous compaction, CPU
   recompression, staged candidate ownership, verification and adoption.
   The guide relates candidate root publication to managed selector handoff
   and documents which source checkpoints invalidate an exact rebuild.
   [Native paged maintenance](../NATIVE_PAGED_MAINTENANCE.md) ·
   [Rebuild API review](../evidence/cloud-native-rebuild-api-2026-12-03.json)
6. Continue through the remaining native writer and file session operations,
   persistent backing internals, CPU maintenance and the application.
   Read the declaration, implementation, ordinary callers and failure tests
   together. Record who owns a returned view, when the caller can retry, and
   whether recovery keeps the last acknowledged state. Use the same contract
   form for internal boundaries that transfer ownership or change persistent state.
7. Check each current guide against its source and registered tests. Rewrite
   user pages as workflows using the application's control names. Keep callable
   behavior in headers, provider and wire requirements in their component guides,
   and qualification results in the evidence ledger. Preserve existing inbound
   links when headings change. Recheck local targets and anchors across the
   documentation tree after each batch, and compile changed declarations with
   documentation diagnostics enabled.

## Resume a verification checkpoint

Run the context command and check the current main revision before editing.
Use the cloud guide to stage the current pinned tools and select a single
compiler worker. After the focused change, run the applicable registered
Release tests, an independent CPU replay and the appropriate sanitizer or
hosted Windows checks. Keep the complete source-bound receipt with the
result and write a short ledger entry.

```sh
git status --short --branch
python3 tools/dev/repo_context.py --review-summary
python3 tools/dev/repo_context.py --review-current .
python3 tools/dev/repo_context.py --package E01
python3 tools/dev/repo_context.py --evidence cloud_indexed_transaction_query
python3 tools/dev/repo_context.py --evidence-index cloud_group_lane_mosaic
python3 tools/dev/repo_context.py --evidence-value cloud_group_lane_mosaic /totals/numeric
cmake --build build-cloud-raw --parallel 1
ctest --test-dir build-cloud-raw --output-on-failure --no-tests=error --parallel 1
```

To repeat the December 5 scoped integration runs, configure the matching
Release build from the cloud guide. Select `raw` or `codecs` in Bash.
The evidence supplies the required build targets and exact CTest names.

```sh
mode=raw
receipt_dir=$(mktemp -d)
python3 - "$mode" "$receipt_dir" <<'PY'
import json
from pathlib import Path
import sys

mode, directory = sys.argv[1:]
report = json.loads(Path("docs/evidence/cloud-cpu-integration-2026-12-05.json").read_text())
selection = report["test_selection"]
specific = {"raw": "raw_only", "codecs": "codec_only"}[mode]
for name, lines in {
    "selected-tests.txt": selection["common"] + selection[specific],
    "build-targets.txt": report[mode]["build_targets"],
}.items():
    with (Path(directory) / name).open("x", encoding="utf-8") as out:
        out.write("\n".join(lines) + "\n")
PY
mapfile -t build_targets < "$receipt_dir/build-targets.txt"
cmake --build "build-cloud-$mode" --parallel 1 --target "${build_targets[@]}"
ctest --test-dir "build-cloud-$mode" --parallel 1 --output-on-failure \
  --no-tests=error --tests-from-file "$receipt_dir/selected-tests.txt" \
  --output-junit "$receipt_dir/integration-results.xml"
```

Compare the JUnit case names and result counts with the report. The raw
profile skips the indexed cold-copy case because it requires Zstandard.
The pinned-codec profile runs that case and four additional group cases.
[Exact integration and hosted artifacts](../evidence/cloud-cpu-integration-2026-12-05.json)

[Cloud build inputs and owned fixtures](cloud.md) ·
[Validation lanes](../validation/README.md) ·
[Detailed numbered implementation contract](../IMPLEMENTATION_PLAN.md)

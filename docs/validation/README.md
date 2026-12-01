# Readiness and validation

[Documentation](../README.md) · [Developer guide](../development/README.md)

## Current product status

FlitzFS is experimental and substantially short of a release candidate.
Start with [release readiness](../RELEASE_READINESS.md) for implemented behavior,
major gaps and claim boundaries. No release date or completion percentage is
established.

The [current repository overview](../REPOSITORY_OVERVIEW.md) and
[detailed implementation plan](../IMPLEMENTATION_PLAN.md) connect actual
mechanisms/evidence to the remaining release gates. The plan is not a release
date or a claim that its steps have already been implemented.

## What evidence means

CPU tests, SDK compilation, real GPU execution, Windows mounted integration and
physical power-loss tests cover different properties. A successful isolated
case does not establish full Windows compatibility, automatic GPU operation,
comparative performance or universal data safety.

Performance must account for complete stored bytes and whole-operation costs.
Synthetic payload results are not filesystem benchmarks. Current evidence does
not establish speed or size superiority over other filesystems.

## Developer evidence

The cloud indexed lane records matched backing I/O, a changed-generation
ownership comparison and the independent CPU recovery results.
[Linux indexed evidence](../evidence/cloud-indexed-ownership-2026-11-30.json)

The hosted Linux sanitizer job allows 30 minutes for provisioning, builds,
serial tests and evidence upload. CTest gives each case 45 seconds by default.
The per-test limits in [CMakeLists.txt](../../CMakeLists.txt) take precedence.
CTest runs the directory index's maximum-size recovery matrix separately
and reports the managed paged-volume checks for each failure-unit size.
The volume-file suite reports lifecycle, repair and range-publication cases
individually. These executables run their complete suites without arguments.

One complete run passed 202 cases in 879 seconds of testing. A later run
reached the previous 20-minute job limit after 173 passing cases.
[Complete run](https://github.com/strmt7/FlitzFS/actions/runs/46497636384/job/142126710475) ·
[Interrupted run](https://github.com/strmt7/FlitzFS/actions/runs/46502216132/job/142142961762)

The first run with the 30-minute budget passed all 202 cases in 1,051 seconds
of testing and completed the job.
[Verified 30-minute run](https://github.com/strmt7/FlitzFS/actions/runs/46506967791/job/142159706615)

| Question | Source |
| --- | --- |
| What was executed? | [Validation records](../VALIDATION.md) |
| Which source is currently qualified? | [Current development state](../DEVELOPMENT_STATE.json) |
| What remains? | [Release readiness](../RELEASE_READINESS.md), [implementation plan](../DEVELOPMENT_PLAN.md) |
| Where are immutable receipts? | [Evidence directory](../evidence/) |
| What verifies a source ZIP? | [Git-derived archive verification](../evidence/source-archive-2026-11-17.json) |
| What qualifies automatic group discovery? | [Controller contract](../AUTOMATIC_GROUP_MAINTENANCE.md), [source-bound CPU/model evidence](../evidence/automatic-group-maintenance-2026-11-15.json) |
| What qualifies live helper idle work? | [Windows background contract](../WINDOWS_BACKGROUND_MAINTENANCE.md), [source-bound live/GUI evidence](../evidence/windows-background-maintenance-2026-11-15.json) |
| What qualifies paged writable SDK callbacks? | [Paged adapter contract](../WINFSP_PAGED_VOLUMES.md), [runtime/model evidence](../evidence/paged-winfsp-2026-11-15.json) |
| What qualifies the sealed memory read-only path? | [Contract](../WINFSP_READONLY_MEMORY.md), [source-bound checks](../evidence/winfsp-readonly-memory-2026-11-17.json) |
| What qualifies grouped range reads with reused index pages? | [Scoped read evidence](../evidence/indexed-scoped-read-metadata-2026-11-20.json) |
| What does the native store measurement cover? | [Native measurements](../NATIVE_STORE_MEASUREMENTS.md) |
| What failure model is promised? | [Persistence model](../PERSISTENCE_MODEL.md), [resilient store design](../RESILIENT_STORE_DESIGN.md) |

Retain historical failures and source identities. Earlier green cases do not
explain an old failure or qualify later changed code.

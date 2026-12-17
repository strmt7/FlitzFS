# Building and testing

[Developer guide](README.md) · [Safety contract](../SAFETY.md)

Develop, build and run safe tests locally. The owner deleted the blanket
off-host and VM-first restrictions on 15 November 2026. Use disposable VMs for
operations that could destabilize or change the host, and CI for complementary
platform checks. Read the safety/component contracts before optional integrations;
preserve existing data, drivers, system configuration and other applications.

## Choose a local check

Start with the target that exercises the change, then cover affected shared
paths. For [benchmarks](../BENCHMARK_PROTOCOL.md) on the real Windows host,
fix inputs, comparators, trial order, repetitions and stop conditions first.
Keep every outcome. Neither task waits for unrelated CI or release checks.

Verify selected tool versions and hashes against trusted sources, including
relevant CMake modules. Reuse unchanged verified inputs. If staging is
uncertain, inspect the expected owned files read-only. Do not execute or
overwrite unverified files.

Read-only verification and planned trials are not retries. On failure,
timeout or uncertain shutdown, stop affected work and retain partial results.
Retry only where permitted, after a change or to resolve a specific failure.
Start a new series with its own stated purpose and fresh fixtures only after
confirmed retirement, fresh headroom checks and resolution of any stop.

## Provider-free Windows CPU checks

Use a fresh build of exact owned source. A verified source export is enough for
these tests; it is not a Git checkout, source-archive or pre-push receipt.
Use already verified Windows x64 compiler/linker and SDK/CRT inputs, Python,
CMake, CTest and Ninja. Start with the selected toolchain's clean process-local
include, library and tool paths, not a reused cache, sanitizer or injected
project/toolchain configuration. Configure itself can run compiler checks; it is
not a tool-discovery or provenance check. This profile needs neither WinFsp nor
Dokany, HIP, portable packaging or external codec libraries. Do not start it
through the hosted `tools/ci/build_windows_native.ps1` helper: that helper builds
both pinned codecs even in portable CPU mode, and its ordinary native profile
also selects WinFsp and HIP. Preserve that helper for its hosted profiles.
Follow the [local host guide](../HOST_RAM_TESTING.md) for admission and resource
retirement.

Choose one affected row first:

| Change | Build target | Exact CTest name | Backing |
| --- | --- | --- | --- |
| Read-only archive projection and EOF | flitzfs_projection_tests | bounded_projection_test | Small synthetic input and archive under private TEMP; no mount. Use only if ordinary-file fixtures are in scope. |
| Owned reads, rename and delete/retirement | flitzfs_native_session_tests | bounded_native_session_invariants | Synthetic in-memory store. |
| Commit/flush and failure fencing | flitzfs_native_flush_tests | bounded_native_flush_test | Synthetic in-memory barrier model, not disk durability. |
| Native filesystem | flitzfs_native_filesystem_tests | bounded_native_filesystem | Synthetic in-memory store. |
| Shared extents | flitzfs_native_shared_extent_tests | bounded_native_shared_extents | Synthetic in-memory store. |

Example below uses the transaction row. Set the tool variables to the admitted
absolute executable paths, Source to its exact owned source root, Build to a
fresh directory, and Receipts to an existing private output root on the same
verified development volume as Build; the supervisor checks its output volume.
Use the same non-instrumented Release cohort for all three commands. No optional file-backed, driver or mount
fixture registration is needed for these rows. The full suite includes ordinary
file fixtures. Select optional file-backed suites with
`FLITZFS_REGISTER_INTEGRATION_FIXTURES=ON` only for separately admitted backing.
Windows SDK builds register their in-memory deferred/uniform write tests with
the owned CPU workers; these are a separate route.

```powershell
$runner = Join-Path $Source 'tools/dev/windows_run.py'
function Invoke-PrivateCase([int]$Seconds, [int]$Share, [int]$Limit, [string[]]$Command) {
    $bounds = @('--output-root', $Receipts, '--timeout', "$Seconds",
        '--memory-share', "$Share", '--cpu-percent', '25', '--processes', "$Limit")
    & $Python -I -B $runner @bounds '--' @Command | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Stopped: inspect the private supervisor receipt.' }
}
$target = 'flitzfs_native_session_tests'
$case = 'bounded_native_session_invariants'
$selector = '^' + [regex]::Escape($case) + '$'
Invoke-PrivateCase 120 8 16 @($CMake, '-S', $Source, '-B', $Build, '-G', 'Ninja',
    "-DCMAKE_MAKE_PROGRAM:FILEPATH=$Ninja", "-DCMAKE_C_COMPILER:FILEPATH=$Cc",
    "-DCMAKE_CXX_COMPILER:FILEPATH=$Cxx", "-DPython3_EXECUTABLE:FILEPATH=$Python",
    '-DCMAKE_BUILD_TYPE=Release', '-DBUILD_SHARED_LIBS=OFF',
    '-DFLITZFS_BUILD_TESTS=ON', '-DFLITZFS_WITH_ZSTD=OFF', '-DFLITZFS_WITH_LZ4=OFF',
    '-DFLITZFS_CPU_SIMD=OFF', '-DFLITZFS_PORTABLE_CPU=OFF',
    '-DFLITZFS_BUILD_VOLUME_APP=OFF', '-DFLITZFS_BUILD_EXPLORER_APP=OFF',
    '-DFLITZFS_BUILD_HIP_ROUTE_PROBE=OFF',
    '-DFLITZFS_BUILD_WINFSP=OFF', '-DFLITZFS_BUILD_NATIVE_WRITE_CONTROL=OFF',
    '-DFLITZFS_BUILD_MOUNT_PROBE=OFF', '-DFLITZFS_BUILD_WRITE_PROBE=OFF',
    '-DFLITZFS_REGISTER_INTEGRATION_FIXTURES=OFF')
Invoke-PrivateCase 900 4 16 @($CMake, '--build', $Build, '--config', 'Release',
    '--parallel', '1', '--target', $target)
Invoke-PrivateCase 90 8 4 @($CTest, '--test-dir', $Build, '-C', 'Release',
    '-R', $selector, '--no-tests=error', '--output-on-failure', '--timeout', '45',
    '--parallel', '1', '--interactive-debug-mode', '0')
```

The share is a divisor of fresh available physical and commit headroom after
the supervisor's reserve, not a fixed RAM reservation. Confirm the named test
ran, the child exited successfully and the owned process tree retired. A started or
skipped test is not a pass. Keep logs and raw receipts private; share only
bounded results. Neither a provider-free
pass nor an unavailable optional provider bypasses real mounted, signed-package,
source/notice or compatible recipient-replacement checks for an Explorer release.

Successful supervisor receipts include total user and kernel CPU time for
the owned process tree in 100-nanosecond ticks. Those totals include fixture
preparation and completed helpers. Elapsed time uses a separate wall clock.
[Windows job accounting](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-jobobject_basic_accounting_information)

MSVC C++ targets explicitly enable `/EHsc`; writer leases and rollback require
exception unwinding. Custom `CMAKE_CXX_FLAGS`, including sanitizer flags, must
preserve that behavior. The store fails compilation when unwinding is disabled.
The main and AMD SDK Windows MSVC AddressSanitizer builds stage the selected
compiler's runtime next to their executables. CTest checks the staged DLL
before starting instrumented tests, including filtered runs. It restores a
missing copy when the configured compiler runtime has the expected checksum.
An unverifiable runtime fails the setup check with a rebuild diagnostic.
Reconfigure and rebuild older sanitizer directories before using them. Keep
the Windows supervisor for unattended launches and the applicable in-memory
test fixtures.
The supervisor keeps CTest in non-interactive mode through nested CMake
`env`, `time`, and `chdir` commands, including CTest launched by
`ctest --build-and-test --test-command`. The Windows staging regression
uses a filtered CTest run to verify that setup restores a missing local
copy and blocks dependent commands when the runtime is unavailable or
mismatched.

GPU and mount probes remain opt-in and are not
ordinary CTest operations. A successful base build does not qualify an optional
application, driver-backed mount or GPU runtime path.

## Optional components

| Component | Read before enabling |
| --- | --- |
| Windows application | [Application contract](../WINDOWS_VOLUME_APP.md) |
| Read-only callbacks | [WinFsp callbacks](../WINFSP_CALLBACKS.md) |
| Writable adapter | [Writable adapter](../NATIVE_WRITABLE_ADAPTER.md) |
| Disposable mount integration | [Read-only probe](../LIVE_MOUNT_PROBE.md), [writable trials](../WRITABLE_MOUNT_TRIAL.md) |
| GPU runtime and worker | [Runtime](../HIP_LZ4_RUNTIME.md), [uniform runtime](../UNIFORM_LZ4_RUNTIME.md) |
| Owned deferred writes | [Ownership and completion](../OWNED_DEFERRED_WRITES.md) |

SDK staging and driver provisioning described for disposable hosted runners
are not automatic local driver-installation instructions. Keep process-tree budgets, fresh
headroom admission and confirmed resource retirement in every authorized live
harness. Safe local builds and their supervised tests need no prior hosted run.

## Verification and provenance

Use the [validation index](../validation/README.md) to select relevant checks.
Record the exact tested source, configuration, commands and failures.
CPU semantics, SDK compilation, actual GPU execution, mounted integration and
power-loss behavior are separate forms of evidence.

Official hosted provisioning verifies its tools and dependencies in isolated
locations. It is development infrastructure, not the final product's dependency
installer. See [host independence](../HOST_INDEPENDENCE.md).

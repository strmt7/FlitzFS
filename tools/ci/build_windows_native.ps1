# Input: staged SDK and pinned .ci-deps/zstd and .ci-deps/lz4 on Windows.
# Output: native build; no downloads, driver installation or mount operations.
[CmdletBinding()]
param([switch]$BuildMountProbe, [switch]$BuildAttachmentProbe, [switch]$BuildWriteProbe, [switch]$PortableCpu, [switch]$RamHostProbe, [switch]$VolumeApp, [switch]$FileBackedFixtures, [switch]$ExplorerApp, [switch]$HostedDokanCarrier)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'Native builds require Windows APIs and the selected SDK/toolchain.'
}
$taskSourceCommit = $env:GITHUB_SHA
if (-not $taskSourceCommit) {
    $taskSourceCommit = git -C (Join-Path $PSScriptRoot '../..') rev-parse HEAD
    if ($LASTEXITCODE) { throw 'Cannot determine the source commit.' }
}
if ($taskSourceCommit -notmatch '^[0-9a-f]{40}$') { throw 'Exact source identity is required.' }
if ($BuildMountProbe -and $BuildWriteProbe) { throw 'Select one isolated mount profile.' }
if ($BuildAttachmentProbe -and (-not $BuildMountProbe -or $PortableCpu -or $ExplorerApp)) { throw 'Mounted attachment qualification requires the existing isolated native mount profile.' }
if ($PortableCpu -and ($BuildMountProbe -or $BuildWriteProbe)) { throw 'Portable CPU qualification cannot build a mount probe.' }
if ($VolumeApp -and (-not $PortableCpu -or $RamHostProbe)) { throw 'Volume app qualification requires a separate portable CPU profile.' }
if ($RamHostProbe -and -not $PortableCpu) { throw 'RAM host probe requires portable CPU mode.' }
if ($ExplorerApp -and (-not $PortableCpu -or $VolumeApp -or $RamHostProbe -or $FileBackedFixtures)) {
    throw 'Explorer app qualification requires its own portable CPU profile and in-memory fixtures.'
}
if ($HostedDokanCarrier) {
    if (-not $PortableCpu -or $BuildMountProbe -or $BuildAttachmentProbe -or $BuildWriteProbe -or
        $RamHostProbe -or $VolumeApp -or $FileBackedFixtures -or $ExplorerApp -or
        $env:RUNNER_ENVIRONMENT -cne 'github-hosted' -or
        $env:GITHUB_REPOSITORY -cne 'strmt7/FlitzFS' -or
        ($env:GITHUB_EVENT_NAME -cne 'workflow_dispatch' -and
         ($env:GITHUB_EVENT_NAME -cne 'push' -or $env:FLITZ_P0_SUITE -cne 'h7' -or
          $env:GITHUB_ACTOR -cne 'strmt7' -or $env:GITHUB_TRIGGERING_ACTOR -cne 'strmt7' -or
          $env:GITHUB_REF -cne 'refs/heads/main' -or $env:RUNNER_ARCH -cne 'X64' -or
          $env:GITHUB_SHA -cne $taskSourceCommit -or $env:GITHUB_WORKFLOW_SHA -cne $taskSourceCommit -or
          $env:FLITZ_EXPECTED_HEAD -cne $taskSourceCommit)) -or
        $env:GITHUB_WORKFLOW_REF -cne 'strmt7/FlitzFS/.github/workflows/p0-dokan-fixed-vhd.yml@refs/heads/main' -or
        $env:GITHUB_RUN_ATTEMPT -cne '1' -or $env:FLITZ_PUBLIC_REPO -cne 'false' -or
        $env:FLITZFS_DOKAN_SDK -ine 'C:\Program Files\Dokan\DokanLibrary-2.3.1' -or
        (Test-Path -LiteralPath 'build-hosted-dokan')) {
        throw 'Hosted Dokan carrier profile refused'
    }
    $sourceDirectory = Join-Path $PSScriptRoot '../..'
    $currentCommit = git -C $sourceDirectory rev-parse HEAD
    if ($LASTEXITCODE -or $currentCommit -cne $taskSourceCommit) { throw 'Hosted Dokan source differs' }
    git -C $sourceDirectory diff --quiet HEAD --
    if ($LASTEXITCODE) { throw 'Hosted Dokan source modified' }
}
if ($ExplorerApp) {
    $sourceDirectory = Join-Path $PSScriptRoot '../..'
    $currentCommit = git -C $sourceDirectory rev-parse HEAD
    if ($LASTEXITCODE -or $currentCommit -cne $taskSourceCommit) { throw 'Explorer build source differs from the selected commit.' }
    git -C $sourceDirectory diff --quiet HEAD --
    if ($LASTEXITCODE) { throw 'Explorer qualification requires unmodified tracked source.' }
    if (-not $env:FLITZFS_WINFSP_SDK) { throw 'Explorer build requires the staged user-mode WinFsp SDK.' }
    if (Test-Path -LiteralPath 'build-explorer') { throw 'Explorer qualification requires a fresh build directory.' }
}
$zstdRuntime = if ($PortableCpu) { 'ON' } else { 'OFF' }
$runtimeFlags = if ($PortableCpu) {
    @('-DCMAKE_POLICY_DEFAULT_CMP0091=NEW', '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded')
} else { @() }
foreach ($codec in @('zstd', 'lz4')) {
    $pin = if ($codec -eq 'zstd') { '916e8e70b33317d469a41ee837e47317807815c8' } else { '36f36d0f3e59668936da3d2b3a48e85cd1613062' }
    $head = git -C ".ci-deps/$codec" rev-parse HEAD
    if ($LASTEXITCODE -or $head -ne $pin) { throw 'Native codec source identity differs' }
    git -C ".ci-deps/$codec" diff --quiet HEAD --
    if ($LASTEXITCODE) { throw 'Native codec source has tracked modifications' }
    $extra = @(git -C ".ci-deps/$codec" ls-files --others)
    if ($LASTEXITCODE -or $extra.Count) { throw 'Native codec source has files outside the pinned commit' }
}
# Keep the existing level-5 decoder coverage after the upstream default changed.
# The native build still shares the outer process budget.
cmake -S .ci-deps/zstd/build/cmake -B .ci-deps/zstd-build -A x64 -DZSTD_BUILD_PROGRAMS=OFF -DZSTD_BUILD_TESTS=OFF -DZSTD_BUILD_SHARED=OFF -DZSTD_BUILD_STATIC=ON -DZSTD_MULTITHREAD_SUPPORT=OFF -DZSTD_LEGACY_SUPPORT=ON -DZSTD_LEGACY_LEVEL=5 -DACTIVATE_MULTITHREADED_COMPILATION=OFF "-DZSTD_USE_STATIC_RUNTIME=$zstdRuntime" @runtimeFlags
if ($LASTEXITCODE) { throw 'Zstandard configure failed' }
cmake --build .ci-deps/zstd-build --config Release --parallel 2 -- /nr:false
if ($LASTEXITCODE) { throw 'Zstandard build failed' }
$libraries = @(Get-ChildItem .ci-deps/zstd-build -Filter zstd_static.lib -Recurse -File)
if ($libraries.Count -ne 1) { throw 'Expected one pinned static Zstandard library' }
$headers = (Resolve-Path .ci-deps/zstd/lib).Path
# LZ4 is a bounded block decoder; no CLI or multithreaded runtime is needed.
cmake -S .ci-deps/lz4/build/cmake -B .ci-deps/lz4-build -A x64 -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON -DLZ4_BUILD_CLI=OFF -DLZ4_BUILD_LEGACY_LZ4C=OFF -DLZ4_BUILD_MULTITHREAD=OFF -DLZ4_STATIC_MULTITHREAD=OFF -DLZ4_BUNDLED_MODE=ON @runtimeFlags
if ($LASTEXITCODE) { throw 'LZ4 configure failed' }
cmake --build .ci-deps/lz4-build --config Release --target lz4_static --parallel 2 -- /nr:false
if ($LASTEXITCODE) { throw 'LZ4 build failed' }
$lz4Libraries = @(Get-ChildItem .ci-deps/lz4-build -Filter lz4.lib -Recurse -File)
if ($lz4Libraries.Count -ne 1) { throw 'Expected one pinned static LZ4 library' }
$lz4Headers = (Resolve-Path .ci-deps/lz4/lib).Path
$probe = if ($BuildMountProbe) { 'ON' } else { 'OFF' }
$writeProbe = if ($BuildWriteProbe) { 'ON' } else { 'OFF' }
$native = if ($PortableCpu -and -not $ExplorerApp) { 'OFF' } else { 'ON' }
$portable = if ($PortableCpu) { 'ON' } else { 'OFF' }
$buildDirectory = if ($HostedDokanCarrier) { 'build-hosted-dokan' } elseif ($ExplorerApp) { 'build-explorer' } elseif ($PortableCpu) { 'build-portable' } else { 'build-native' }
$rootOptions = @("-DFLITZFS_BUILD_VOLUME_APP=$(if ($VolumeApp) { 'ON' } else { 'OFF' })")
$rootOptions += "-DFLITZFS_REGISTER_INTEGRATION_FIXTURES=$(if ($FileBackedFixtures) { 'ON' } else { 'OFF' })"
if ($HostedDokanCarrier) {
    $rootOptions += @('-DFLITZFS_BUILD_HOSTED_DOKAN_CARRIER=ON', '-DFLITZFS_BUILD_TESTS=OFF',
        "-DFLITZFS_DOKAN_SDK=$env:FLITZFS_DOKAN_SDK")
}
if ($native -eq 'ON') { $rootOptions += "-DFLITZFS_WINFSP_SDK=$env:FLITZFS_WINFSP_SDK" }
if ($BuildAttachmentProbe) { $rootOptions += @('-DFLITZFS_BUILD_TESTS=ON', '-DFLITZFS_BUILD_EXPLORER_APP=ON') }
if ($ExplorerApp) {
    $rootOptions += @('-DFLITZFS_BUILD_TESTS=ON', '-DFLITZFS_BUILD_EXPLORER_APP=ON', '-DFLITZFS_EXPLORER_FILE_BACKING=ON')
    $rootOptions += "-DFLITZFS_VOLUME_BUNDLE_SOURCE_COMMIT=$taskSourceCommit"
    $rootOptions += '-DFLITZFS_VOLUME_BUNDLE_NOTICES=ON'
}
$hipRouteProbe = if (-not $PortableCpu -and -not $BuildMountProbe -and -not $BuildWriteProbe) { 'ON' } else { 'OFF' }
$rootOptions += "-DFLITZFS_BUILD_HIP_ROUTE_PROBE=$hipRouteProbe"
if ($RamHostProbe) {
    $rootOptions += '-DFLITZFS_BUILD_RAM_HOST_PROBE=ON'
    $rootOptions += '-DFLITZFS_BUILD_GPU_RAM_PROBE=ON'
    $rootOptions += "-DFLITZFS_RAM_SOURCE_COMMIT=$taskSourceCommit"
} else { $rootOptions += '-DFLITZFS_BUILD_RAM_HOST_PROBE=OFF'; $rootOptions += '-DFLITZFS_BUILD_GPU_RAM_PROBE=OFF' }
cmake -S . -B $buildDirectory -A x64 "-DFLITZFS_PORTABLE_CPU=$portable" -DFLITZFS_REQUIRE_LZ4=ON "-DFLITZFS_LZ4_INCLUDE=$lz4Headers" "-DFLITZFS_LZ4_LIBRARY=$($lz4Libraries[0].FullName)" -DFLITZFS_REQUIRE_ZSTD=ON "-DFLITZFS_BUILD_WINFSP=$native" "-DFLITZFS_BUILD_MOUNT_PROBE=$probe" "-DFLITZFS_BUILD_WRITE_PROBE=$writeProbe" "-DFLITZFS_ZSTD_INCLUDE=$headers" "-DFLITZFS_ZSTD_LIBRARY=$($libraries[0].FullName)" @rootOptions
if ($LASTEXITCODE) { throw 'Native configure failed' }
# The gated mount job launches only this executable and its own children.
# Ordinary/native qualification still builds/tests ALL targets separately.
if ($HostedDokanCarrier) {
    cmake --build $buildDirectory --config Release --target flitzfs_hosted_dokan_fixed_vhd --parallel 2 -- /nr:false
} elseif ($ExplorerApp) {
    cmake --build $buildDirectory --config Release --target flitzfs_stage_volume_app flitzfs_volume_attachment_tests flitzfs_native_volume_file_tests --parallel 2 -- /nr:false
} elseif ($VolumeApp) {
    cmake --build $buildDirectory --config Release --target flitzfs_volume_app flitzfs_volume_app_tests --parallel 2 -- /nr:false
} elseif ($RamHostProbe) {
    cmake --build $buildDirectory --config Release --target flitzfs_ram_host_probe flitzfs_gpu_ram_probe flitzfs_worker_exchange_tests --parallel 2 -- /nr:false
} elseif ($BuildMountProbe) {
    if ($BuildAttachmentProbe) {
        cmake --build $buildDirectory --config Release --target flitzfs_mount_probe flitzfs_volume_attachment_tests --parallel 1 -- /nr:false
    } else {
        cmake --build $buildDirectory --config Release --target flitzfs_mount_probe --parallel 2 -- /nr:false
    }
} elseif ($BuildWriteProbe) {
    cmake --build $buildDirectory --config Release --target flitzfs_write_probe --parallel 2 -- /nr:false
} else {
    cmake --build $buildDirectory --config Release --parallel 2 -- /nr:false
}
if ($LASTEXITCODE) { throw 'Native build failed' }

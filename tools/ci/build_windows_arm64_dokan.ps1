# Explicit native ARM64 hosted Dokan carrier only. No driver install or mount here.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$ExpectedHead,
      [Parameter(Mandatory=$true)][string]$CMakeExe,
      [Parameter(Mandatory=$true)][string]$CMakeSha256)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$WarningPreference = 'Stop'
function Need([bool]$Value) {
    if (-not $Value) { throw 'bounded ARM64 build refused' }
}
function ToolPin {
    $f = [IO.FileInfo]::new($CMakeExe)
    Need ($f.Exists -and $f.Length -gt 0 -and $f.Length -le 128MB -and
          -not ($f.Attributes -band [IO.FileAttributes]::ReparsePoint))
    $stream = [IO.File]::Open($CMakeExe,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        $sha = [Security.Cryptography.SHA256]::Create()
        try {
            $value = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','').ToLowerInvariant()
            Need ($stream.Position -eq $stream.Length -and $value -ceq $CMakeSha256)
        } finally { $sha.Dispose() }
    } finally { $stream.Dispose() }
}
function ReadSmall([string]$Path) {
    $f = [IO.FileInfo]::new($Path)
    Need ($f.Exists -and $f.Length -gt 0 -and $f.Length -le 4MB -and
          -not ($f.Attributes -band [IO.FileAttributes]::ReparsePoint))
    return [IO.File]::ReadAllText($Path)
}
function VerifyPlatform([string]$Directory,[bool]$Cxx) {
    $cache = ReadSmall ([IO.Path]::Combine($Directory,'CMakeCache.txt'))
    Need ([regex]::Matches($cache,'(?m)^CMAKE_GENERATOR_PLATFORM:INTERNAL=ARM64\r?$').Count -eq 1)
    $prefix = [IO.Path]::Combine($Directory,'CMakeFiles\4.5.2')
    $c = ReadSmall ([IO.Path]::Combine($prefix,'CMakeCCompiler.cmake'))
    Need ([regex]::Matches($c,'(?m)^set\(CMAKE_C_COMPILER_ARCHITECTURE_ID "ARM64"\)\r?$').Count -eq 1)
    if ($Cxx) {
        $cpp = ReadSmall ([IO.Path]::Combine($prefix,'CMakeCXXCompiler.cmake'))
        Need ([regex]::Matches($cpp,'(?m)^set\(CMAKE_CXX_COMPILER_ARCHITECTURE_ID "ARM64"\)\r?$').Count -eq 1)
    }
}
function RunCMake([string[]]$Arguments) {
    ToolPin
    & $CMakeExe @Arguments
    if ($LASTEXITCODE -ne 0) { throw 'exact ARM64 CMake child refused' }
    ToolPin
}
Need ($ExpectedHead -cmatch '\A[0-9a-f]{40}\z' -and
      $env:GITHUB_SHA -ceq $ExpectedHead -and $env:GITHUB_WORKFLOW_SHA -ceq $ExpectedHead -and
      $env:FLITZ_EXPECTED_HEAD -ceq $ExpectedHead -and $env:FLITZ_P0_SUITE -ceq 'h3' -and
      $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and $env:RUNNER_ARCH -ceq 'ARM64' -and
      $env:PROCESSOR_ARCHITECTURE -ceq 'ARM64' -and [Environment]::Is64BitProcess -and
      $env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzFS' -and
      ($env:GITHUB_EVENT_NAME -ceq 'workflow_dispatch' -or
       ($env:GITHUB_EVENT_NAME -ceq 'push' -and $env:GITHUB_ACTOR -ceq 'strmt7' -and
        $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7')) -and
      $env:GITHUB_REF -ceq 'refs/heads/main' -and $env:GITHUB_RUN_ATTEMPT -ceq '1' -and
      $env:GITHUB_WORKFLOW_REF -ceq 'strmt7/FlitzFS/.github/workflows/p0-dokan-fixed-vhd-arm64.yml@refs/heads/main' -and
      $env:FLITZ_PUBLIC_REPO -ceq 'false' -and $env:FLITZFS_DOKAN_SDK -ieq 'C:\Program Files\Dokan\DokanLibrary-2.3.1' -and
      $CMakeExe -ieq $env:FLITZFS_CMAKE_ARM64_EXE -and $CMakeSha256 -cmatch '\A[0-9a-f]{64}\z' -and
      $CMakeSha256 -ceq $env:FLITZFS_CMAKE_ARM64_SHA256)
$root = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot,'..\..'))
Need ($root -ieq [IO.Path]::Combine($env:GITHUB_WORKSPACE,'p0-dokan-fixed-vhd-arm64') -and
      (Get-Location).Path -ieq $root)
$head = & git -C $root rev-parse HEAD
Need ($LASTEXITCODE -eq 0 -and @($head).Count -eq 1 -and $head -ceq $ExpectedHead)
& git -C $root diff --quiet HEAD --
Need ($LASTEXITCODE -eq 0)
$toolPrefix = [IO.Path]::Combine($env:RUNNER_TEMP,'flitzfs-tool-cmake-arm64-')
Need ($CMakeExe.StartsWith($toolPrefix,[StringComparison]::OrdinalIgnoreCase) -and
      $CMakeExe.EndsWith('\unpacked\cmake-4.5.2-windows-arm64\bin\cmake.exe',[StringComparison]::OrdinalIgnoreCase) -and
      [IO.Path]::GetFullPath($CMakeExe) -ieq $CMakeExe)
foreach ($codec in @('zstd','lz4')) {
    $pin = if ($codec -ceq 'zstd') { '916e8e70b33317d469a41ee837e47317807815c8' } else { '36f36d0f3e59668936da3d2b3a48e85cd1613062' }
    $h = & git -C ".ci-deps/$codec" rev-parse HEAD
    Need ($LASTEXITCODE -eq 0 -and @($h).Count -eq 1 -and $h -ceq $pin)
    & git -C ".ci-deps/$codec" diff --quiet HEAD --
    Need ($LASTEXITCODE -eq 0)
    $extra = @(& git -C ".ci-deps/$codec" ls-files --others)
    Need ($LASTEXITCODE -eq 0 -and $extra.Count -eq 0)
}
foreach ($name in @('.ci-deps/zstd-arm64-build','.ci-deps/lz4-arm64-build','build-hosted-dokan-arm64')) {
    Need (-not (Test-Path -LiteralPath $name))
}
$runtime = @('-DCMAKE_POLICY_DEFAULT_CMP0091=NEW','-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded')
RunCMake (@('-S','.ci-deps/zstd/build/cmake','-B','.ci-deps/zstd-arm64-build','-A','ARM64',
    '-DZSTD_BUILD_PROGRAMS=OFF','-DZSTD_BUILD_TESTS=OFF','-DZSTD_BUILD_SHARED=OFF','-DZSTD_BUILD_STATIC=ON',
    '-DZSTD_MULTITHREAD_SUPPORT=OFF','-DZSTD_LEGACY_SUPPORT=ON','-DZSTD_LEGACY_LEVEL=5',
    '-DACTIVATE_MULTITHREADED_COMPILATION=OFF','-DZSTD_USE_STATIC_RUNTIME=ON') + $runtime)
VerifyPlatform ([IO.Path]::Combine($root,'.ci-deps\zstd-arm64-build')) $false
RunCMake @('--build','.ci-deps/zstd-arm64-build','--config','Release','--parallel','2','--','/nr:false')
$z = @(Get-ChildItem .ci-deps/zstd-arm64-build -Filter zstd_static.lib -Recurse -File)
Need ($z.Count -eq 1)
$zh = (Resolve-Path .ci-deps/zstd/lib).Path
RunCMake (@('-S','.ci-deps/lz4/build/cmake','-B','.ci-deps/lz4-arm64-build','-A','ARM64',
    '-DBUILD_SHARED_LIBS=OFF','-DBUILD_STATIC_LIBS=ON','-DLZ4_BUILD_CLI=OFF','-DLZ4_BUILD_LEGACY_LZ4C=OFF',
    '-DLZ4_BUILD_MULTITHREAD=OFF','-DLZ4_STATIC_MULTITHREAD=OFF','-DLZ4_BUNDLED_MODE=ON') + $runtime)
VerifyPlatform ([IO.Path]::Combine($root,'.ci-deps\lz4-arm64-build')) $false
RunCMake @('--build','.ci-deps/lz4-arm64-build','--config','Release','--target','lz4_static','--parallel','2','--','/nr:false')
$lz = @(Get-ChildItem .ci-deps/lz4-arm64-build -Filter lz4.lib -Recurse -File)
Need ($lz.Count -eq 1)
$lh = (Resolve-Path .ci-deps/lz4/lib).Path
RunCMake @('-S','.','-B','build-hosted-dokan-arm64','-A','ARM64','-DFLITZFS_PORTABLE_CPU=ON',
    '-DFLITZFS_REQUIRE_LZ4=ON',("-DFLITZFS_LZ4_INCLUDE="+$lh),("-DFLITZFS_LZ4_LIBRARY="+$lz[0].FullName),
    '-DFLITZFS_REQUIRE_ZSTD=ON',("-DFLITZFS_ZSTD_INCLUDE="+$zh),("-DFLITZFS_ZSTD_LIBRARY="+$z[0].FullName),
    '-DFLITZFS_BUILD_WINFSP=OFF','-DFLITZFS_BUILD_VOLUME_APP=OFF','-DFLITZFS_BUILD_EXPLORER_APP=OFF',
    '-DFLITZFS_BUILD_MOUNT_PROBE=OFF','-DFLITZFS_BUILD_WRITE_PROBE=OFF','-DFLITZFS_BUILD_NATIVE_WRITE_CONTROL=OFF',
    '-DFLITZFS_REGISTER_INTEGRATION_FIXTURES=OFF','-DFLITZFS_BUILD_TESTS=OFF',
    '-DFLITZFS_BUILD_HIP_ROUTE_PROBE=OFF','-DFLITZFS_BUILD_RAM_HOST_PROBE=OFF','-DFLITZFS_BUILD_GPU_RAM_PROBE=OFF',
    '-DFLITZFS_BUILD_HOSTED_DOKAN_CARRIER=ON',("-DFLITZFS_DOKAN_SDK="+$env:FLITZFS_DOKAN_SDK))
VerifyPlatform ([IO.Path]::Combine($root,'build-hosted-dokan-arm64')) $true
RunCMake @('--build','build-hosted-dokan-arm64','--config','Release','--target','flitzfs_hosted_dokan_fixed_vhd','--parallel','2','--','/nr:false')
VerifyPlatform ([IO.Path]::Combine($root,'build-hosted-dokan-arm64')) $true
[Console]::WriteLine('H4_ARM64_BUILD_GRAPH cmake=4.5.2 generator_platform=ARM64 c=ARM64 cxx=ARM64 static_zstd=YES static_lz4=YES winfsp=NO')

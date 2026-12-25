# Input: exact current and historical checkouts with pinned CPU codec sources.
# Output: two separately staged Explorer builds and their SDK provenance paths.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$HistoricalRoot, [Parameter(Mandatory)][string]$HistoricalCommit)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$currentRoot = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$priorRoot = (Resolve-Path -LiteralPath $HistoricalRoot).Path
$currentCommit = $env:GITHUB_SHA
$ciEnvironment = $env:GITHUB_ENV
$priorSdk = $env:FLITZFS_WINFSP_SDK
$priorProvenance = $env:FLITZFS_WINFSP_PROVENANCE
if (-not $ciEnvironment -or $currentCommit -notmatch '^[0-9a-f]{40}$' -or
    $HistoricalCommit -notmatch '^[0-9a-f]{40}$' -or $currentCommit -ceq $HistoricalCommit -or
    $currentRoot -eq $priorRoot) { throw 'Expected two distinct exact CI checkouts.' }
$shell = (Get-Command pwsh).Source
$supervisor = Join-Path $currentRoot 'tools/dev/windows_run.py'
$supplierStage = Join-Path $currentRoot 'tools/ci/historical_codec_build.py'

function Build-LineagePackage([string]$Root, [string]$Commit, [string]$ProvenanceKey) {
    Push-Location -LiteralPath $Root
    try {
        $head = git rev-parse HEAD
        if ($LASTEXITCODE -or $head -cne $Commit) { throw 'Wrong package source checkout.' }
        python -B tools/ci/verify_blake3_sources.py
        if ($LASTEXITCODE) { throw 'Digest source verification failed.' }

        # The child tools bind their source via GITHUB_SHA; keep provenance
        # local to this build and publish only its own named receipt afterward.
        $env:GITHUB_SHA = $Commit
        $env:GITHUB_ENV = $null
        $sdkOutput = @(& ./tools/ci/prepare_winfsp_sdk.ps1)
        $sdkOutput | Write-Output
        # The extractor can emit null pipeline entries before its single
        # structured receipt. Do not bind to the first array position.
        $sdkRecords = @($sdkOutput | Where-Object { $_ -is [string] -and $_.StartsWith('{') })
        if ($sdkRecords.Count -ne 1) { throw 'Expected one WinFsp SDK receipt.' }
        $sdk = ConvertFrom-Json -InputObject $sdkRecords[0]
        $env:FLITZFS_WINFSP_SDK = $sdk.sdk
        $env:FLITZFS_WINFSP_PROVENANCE = $sdk.provenance
        $script = Join-Path $Root 'tools/ci/build_windows_native.ps1'
        if ($Root -eq $priorRoot) {
            $supplierReceipt = python -B $supplierStage $Root
            if ($LASTEXITCODE) { throw 'Historical safe-codec variant source gate failed.' }
            Write-Output $supplierReceipt
            $script = Join-Path $Root 'tools/ci/.flitzfs-safe-lz4-build.ps1'
        }
        $report = python -B $supervisor --output-root $env:RUNNER_TEMP --timeout 1200 -- $shell -NoProfile -File $script -PortableCpu -ExplorerApp
        $code = $LASTEXITCODE
        Write-Output $report
        if ($report) {
            $run = ($report | ConvertFrom-Json).run
            Get-Content -LiteralPath (Join-Path $run 'output.log') -Tail 30
        }
        if ($code) { throw 'Explorer helper build or staging failed.' }
        if ($Root -eq $priorRoot) {
            $supplierReceipt = python -B $supplierStage $Root --verify
            if ($LASTEXITCODE) { throw 'Historical safe-codec variant source changed.' }
            Write-Output $supplierReceipt
        }
        Add-Content -LiteralPath $ciEnvironment -Value "$ProvenanceKey=$($sdk.provenance)" -Encoding utf8
    } finally {
        Pop-Location
        $env:GITHUB_SHA = $currentCommit
        $env:GITHUB_ENV = $ciEnvironment
        $env:FLITZFS_WINFSP_SDK = $priorSdk
        $env:FLITZFS_WINFSP_PROVENANCE = $priorProvenance
    }
}

Build-LineagePackage $priorRoot $HistoricalCommit 'FLITZFS_HISTORICAL_WINFSP_PROVENANCE'
Build-LineagePackage $currentRoot $currentCommit 'FLITZFS_WINFSP_PROVENANCE'

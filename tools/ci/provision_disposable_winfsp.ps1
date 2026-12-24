# DANGER BOUNDARY: installs the pinned WinFsp driver ONLY on disposable hosted CI.
# Never run this script on a developer/owner PC or a self-hosted runner.
[CmdletBinding()]
param(
    [ValidateSet('Stable','RetirementReference')][string]$Profile = 'Stable',
    [ValidateSet('Install','Report','Require')][string]$HistoricalAdmissionMode = 'Install'
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# Report/Require are pure source-controlled historical-fixture rights checks.
# Neither installs, stages, loads or invokes WinFsp. Do not treat a successful
# status report or a signed MSI as authorization to distribute a product.
# A non-null Review requires separate review of the exact selected SDK, zero
# fees, applicable historical-fixture rights, linked-probe CI transport and
# the owner's explicit authorization. Never learn these from a workflow input.
$historicalMountRights = @{
    Stable = @{
        Lock = 'winfsp-sdk-lock.json'
        LockSha256 = '9ac4861b6bf7ddb952ae9bc1ef891464bb25c449d1b45e041baec17b76711ad6'
        SourceCommit = 'ada6de157df4fa99f5a866b6ac7af66918d6d838'
        MsiSha256 = '36ce01f9eedbbe6842b7fb4bedc79d7d4f71983e8aceb6877b46a07b331c7e19'
        LicenseSha256 = '68ae2fa9d8e6110ebdc9a236beecf118e279f8a26530daf09c9e682c231f7879'
        Review = $null
    }
    RetirementReference = @{
        Lock = 'winfsp-retirement-sdk-lock.json'
        LockSha256 = '0ce9229e05cc2685cda86342c92c52f8d862547d712901b215433e6ab58d9262'
        SourceCommit = '14d6e0280ae15e2550c44d6dbc476be51649727f'
        MsiSha256 = '293ffb9bcc0b625c85079fe85fa77f8fe98170aba51a02ac9c83d58f6c3b0e2f'
        LicenseSha256 = '68ae2fa9d8e6110ebdc9a236beecf118e279f8a26530daf09c9e682c231f7879'
        Review = $null
    }
}
$historicalScope = 'historical-disposable-hosted-only;own-probe-transport;no-product-distribution'
function Get-HistoricalWinFspMountAdmission {
    param([ValidateSet('Stable','RetirementReference')][string]$SelectedProfile)
    $row = $historicalMountRights[$SelectedProfile]
    $path = Join-Path (Split-Path -Parent $PSScriptRoot) $row.Lock
    $item = Get-Item -LiteralPath $path -Force
    if ($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        $item.Length -le 0 -or $item.Length -gt 16384) {
        throw 'Invalid historical WinFsp admission lock.'
    }
    $actual = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
    $admitted = $false
    $status = 'HOLD_UNREVIEWED'
    if ($actual -cne $row.LockSha256) {
        $status = 'HOLD_LOCK_CHANGED'
    } elseif ($null -ne $row.Review) {
        # There is no reviewed grant in the current repository. A later source
        # change must implement and peer the exact grant and source-scope check;
        # setting a flag, opaque digest, workflow input or environment variable
        # is deliberately insufficient to enable driver provisioning.
        throw 'Historical WinFsp rights review is not implemented for an admitted profile.'
    }
    return [ordered]@{
        schema=1; profile=$SelectedProfile; scope=$historicalScope; state=$status
        selected_lock_sha256=$actual; reviewed_lock_sha256=$row.LockSha256
        reviewed_source_commit=$row.SourceCommit; reviewed_msi_sha256=$row.MsiSha256
        reviewed_vendor_license_sha256=$row.LicenseSha256; admitted=$admitted
        review_evidence_sha256=$null; owner_approval_sha256=$null
        driver_installed=$false; product_distribution_authorized=$false
    }
}

if ($HistoricalAdmissionMode -eq 'Install' -and
    ($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or
     $env:RUNNER_OS -ne 'Windows' -or $env:FLITZFS_ALLOW_DISPOSABLE_MOUNT -ne '1' -or
     $env:GITHUB_EVENT_NAME -cne 'workflow_dispatch' -or $env:GITHUB_REF -cne 'refs/heads/main' -or
     $env:FLITZFS_HISTORICAL_WINFSP_MOUNT_REQUESTED -cne '1')) {
    throw 'Driver provisioning is restricted to explicitly requested disposable hosted historical Windows CI.'
}
$admission = Get-HistoricalWinFspMountAdmission -SelectedProfile $Profile
Write-Output ('Historical WinFsp mounted-fixture license admission: ' + ($admission | ConvertTo-Json -Compress))
if ($HistoricalAdmissionMode -eq 'Report') { return }
if (-not $admission.admitted) { throw 'Historical WinFsp mounted-fixture license admission is held.' }
if ($HistoricalAdmissionMode -eq 'Require') { return }

if (-not $env:RUNNER_TEMP -or -not $env:FLITZFS_WINFSP_SDK) { throw 'Pinned MSI staging is missing.' }

$lockName = if ($Profile -eq 'RetirementReference') { 'winfsp-retirement-sdk-lock.json' } else { 'winfsp-sdk-lock.json' }
$lockPath = Join-Path (Split-Path -Parent $PSScriptRoot) $lockName
if ((Get-Item -LiteralPath $lockPath).Length -gt 16384 -or
    (Get-FileHash -LiteralPath $lockPath -Algorithm SHA256).Hash.ToLowerInvariant() -cne $admission.reviewed_lock_sha256) {
    throw 'Admitted historical WinFsp lock changed before installer admission.'
}
$recipe = Get-Content -LiteralPath $lockPath -Raw | ConvertFrom-Json
if ($recipe.schema -ne 1 -or $recipe.repository -ne 'winfsp/winfsp' -or
    $recipe.tag -notmatch '^v[0-9]+(?:\.[0-9]+){1,3}(?:B[0-9]+)?$' -or
    $recipe.msi_name -notmatch '^winfsp-[0-9]+\.[0-9]+\.[0-9]+\.msi$' -or
    $recipe.sha256 -notmatch '^[0-9a-f]{64}$' -or $recipe.source_commit -notmatch '^[0-9a-f]{40}$' -or
    $recipe.bytes -le 0 -or
    $recipe.url -cne ("https://github.com/winfsp/winfsp/releases/download/" + $recipe.tag + "/" + $recipe.msi_name)) {
    throw 'Invalid source-bound WinFsp SDK lock.'
}
if ($recipe.source_commit -cne $admission.reviewed_source_commit -or $recipe.sha256 -cne $admission.reviewed_msi_sha256) {
    throw 'Historical WinFsp installer identity differs from the admitted profile.'
}

$base = [IO.Path]::GetFullPath($env:RUNNER_TEMP).TrimEnd('\') + '\'
$msi = [IO.Path]::GetFullPath((Join-Path (Split-Path -Parent $env:FLITZFS_WINFSP_SDK) 'winfsp.msi'))
if (-not $msi.StartsWith($base, [StringComparison]::OrdinalIgnoreCase)) { throw 'MSI is outside runner staging.' }
if ((Get-Item -LiteralPath $msi).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'MSI is a reparse point.' }
$expected = $recipe.sha256
if ((Get-Item -LiteralPath $msi).Length -ne $recipe.bytes -or (Get-FileHash -LiteralPath $msi -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) { throw 'Pinned MSI hash mismatch.' }
if ((Get-AuthenticodeSignature -LiteralPath $msi).Status -ne 'Valid') { throw 'MSI Authenticode verification failed.' }
# Inspect the exact AMD64 driver from the already verified, bounded MSI payload.
# This is evidence only: Authenticode does not establish Windows 11 policy/HVCI.
$stage = Split-Path -Parent $msi
$receipt = Get-Item -LiteralPath (Join-Path $stage 'sdk-provenance.json')
if ($receipt.PSIsContainer -or ($receipt.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $receipt.Length -gt 16384) {
    throw 'Invalid SDK provenance file.'
}
$provenance = Get-Content -LiteralPath $receipt.FullName -Raw | ConvertFrom-Json
if ($provenance.commit -cne $env:GITHUB_SHA -or $provenance.dependency.sha256 -cne $expected -or
    $provenance.msi_bytes -ne $recipe.bytes -or -not $provenance.driver_evidence) {
    throw 'Driver evidence is not bound to this commit and pinned MSI.'
}
$driverPath = 'driver/winfsp-x64.sys'
$records = @($provenance.payloads | Where-Object { $_.path -ceq $driverPath })
if ($records.Count -ne 1 -or $records[0].sha256 -cnotmatch '^[0-9a-f]{64}$') {
    throw 'Missing or ambiguous staged AMD64 driver identity.'
}
$driver = Get-Item -LiteralPath (Join-Path (Join-Path $stage 'sdk') $driverPath)
if ($driver.PSIsContainer -or ($driver.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
    $driver.Length -ne $records[0].bytes -or $driver.Length -le 0) {
    throw 'Staged AMD64 driver size or file type differs.'
}
$driverHash = (Get-FileHash -LiteralPath $driver.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
if ($driverHash -cne $records[0].sha256) {
    throw 'Staged AMD64 driver hash differs.'
}
$signature = Get-AuthenticodeSignature -LiteralPath $driver.FullName
$signer = $signature.SignerCertificate
$evidence = [ordered]@{
    schema=1; commit=$env:GITHUB_SHA; candidate=$recipe; phase='before-installer'
    os_description=[Runtime.InteropServices.RuntimeInformation]::OSDescription
    driver=[ordered]@{
        name='winfsp-x64.sys'; bytes=$driver.Length
        sha256=$driverHash
        file_version=$driver.VersionInfo.FileVersion
        signature_status=[string]$signature.Status; signature_type=[string]$signature.SignatureType
        signer_subject=if ($signer) { $signer.Subject } else { $null }
        signer_issuer=if ($signer) { $signer.Issuer } else { $null }
        signer_thumbprint=if ($signer) { $signer.Thumbprint } else { $null }
    }
    driver_installed=$false; windows11_policy_qualified=$false
}
$evidencePath = Join-Path $stage 'driver-provenance.json'
if (Test-Path -LiteralPath $evidencePath) { throw 'Driver evidence output already exists.' }
[IO.File]::WriteAllText($evidencePath, ($evidence | ConvertTo-Json -Depth 8), [Text.UTF8Encoding]::new($false))
Write-Output ('WinFsp driver package evidence: ' + ($evidence | ConvertTo-Json -Depth 8 -Compress))

if (Test-Path 'HKLM:\SOFTWARE\WOW6432Node\WinFsp') { throw 'Refusing to alter an existing WinFsp installation.' }
$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
try {
    $principal = [Security.Principal.WindowsPrincipal]::new($identity)
    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Hosted installer requires administrator context; no elevation is attempted.' }
} finally { $identity.Dispose() }
$arguments = @('/i', ('"' + $msi + '"'), '/qn', '/norestart', 'REBOOT=ReallySuppress', 'ADDLOCAL=F.Main,F.User')
$process = Start-Process -FilePath "$env:SystemRoot\System32\msiexec.exe" -ArgumentList $arguments -PassThru -WindowStyle Hidden
try {
    if (-not $process.WaitForExit(90000)) {
        $process.Kill()
        throw 'Disposable installer timed out; stop this job and discard the VM.'
    }
    if ($process.ExitCode -ne 0) { throw "Installer returned $($process.ExitCode); no reboot or retry is allowed." }
    $evidence.driver_installed = $true
    $evidence.phase = 'installer-completed'
} catch {
    $evidence.phase = 'installer-failed'
    $evidence['error'] = $_.Exception.Message
    throw
} finally {
    $process.Dispose()
    # This file was created by THIS invocation inside its freshly staged VM fixture.
    [IO.File]::WriteAllText($evidencePath, ($evidence | ConvertTo-Json -Depth 8), [Text.UTF8Encoding]::new($false))
}
Write-Output ("Pinned WinFsp " + $recipe.tag + " development candidate provisioned on disposable hosted CI only; Windows 11 production qualification remains separate.")

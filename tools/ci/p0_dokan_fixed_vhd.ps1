# Explicit stock Dokan H2/H3 hosted qualification. No owner OS action or
# driver-security change; only this fresh public hosted VM and synthetic VHD.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$ExpectedHead,
      [ValidateSet('h2','h3','h5','h6','h7')][string]$QualificationSuite='h2')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$WarningPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$phase = 'entry'
$suiteTag = $QualificationSuite.ToUpperInvariant()
$failure = $null
$failureCode = 0
$vhdPath = $null
$identifier = $null
$diskPath = $null
$virtualBytes = [uint64](64 * 1024 * 1024)
$label = 'FLITZP0'
function Require([bool]$Condition) {
    if (-not $Condition) { throw 'bounded condition refused' }
}
function One($Items) {
    $itemsArray = @($Items)
    Require ($itemsArray.Count -eq 1)
    return $itemsArray[0]
}
function OrdinaryDirectory([string]$Path) {
    Require ($Path -match '\A[A-Za-z]:\\' -and [IO.Path]::GetFullPath($Path) -ieq $Path)
    $d = [IO.DirectoryInfo]::new($Path)
    $levels = 0
    while ($null -ne $d) {
        $d.Refresh()
        Require ($d.Exists -and -not ($d.Attributes -band [IO.FileAttributes]::ReparsePoint))
        $levels++
        Require ($levels -le 24)
        $d = $d.Parent
    }
}
function HashBytes([byte[]]$Bytes) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($sha.ComputeHash($Bytes)).Replace('-','').ToLowerInvariant() }
    finally { $sha.Dispose() }
}
function HashDetached {
    $v = One (Hyper-V\Get-VHD -Path $vhdPath)
    Require ($v.Path -ieq $vhdPath -and $v.DiskIdentifier -eq $identifier -and -not $v.Attached)
    $info = [IO.FileInfo]::new($vhdPath)
    Require ($info.Exists -and $info.Length -eq ($virtualBytes + 512) -and
             -not ($info.Attributes -band [IO.FileAttributes]::ReparsePoint))
    $stream = [IO.File]::Open($vhdPath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
    try {
        Require ($stream.Length -eq ($virtualBytes + 512))
        $sha = [Security.Cryptography.SHA256]::Create()
        try {
            $hash = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','').ToLowerInvariant()
        } finally { $sha.Dispose() }
        Require ($stream.Position -eq $stream.Length -and $stream.Length -eq ($virtualBytes + 512))
        return $hash
    } finally { $stream.Dispose() }
}
function BoundDisk([bool]$ReadOnly, [string]$ExpectedPath) {
    $v = One (Hyper-V\Get-VHD -Path $vhdPath)
    Require ($v.Path -ieq $vhdPath -and $v.DiskIdentifier -eq $identifier -and $v.Attached -and
             $v.Size -eq $virtualBytes -and $v.VhdType.ToString() -eq 'Fixed')
    Require ($null -ne $v.DiskNumber -and [uint32]$v.DiskNumber -gt 0)
    $d = One (Storage\Get-Disk -Number ([uint32]$v.DiskNumber))
    Require ($d.Number -eq $v.DiskNumber -and $d.Size -eq $virtualBytes -and
             -not $d.IsBoot -and -not $d.IsSystem -and -not $d.IsOffline -and
             $d.IsReadOnly -eq $ReadOnly -and -not [string]::IsNullOrWhiteSpace($d.Path) -and
             $d.BusType.ToString() -in @('File Backed Virtual','FileBackedVirtual'))
    if ($ExpectedPath) { Require ($d.Path -ieq $ExpectedPath) }
    return $d
}
function BoundPartition($Disk, [uint32]$Number, [uint64]$Offset, [uint64]$Length) {
    $part = One (Storage\Get-Partition -DiskNumber $Disk.Number -PartitionNumber $Number)
    Require ($part.DiskNumber -eq $Disk.Number -and $part.PartitionNumber -eq $Number -and
             $part.Offset -eq $Offset -and $part.Size -eq $Length -and
             -not $part.IsBoot -and -not $part.IsSystem -and -not $part.IsHidden -and
             $Offset -gt 0 -and $Offset -lt $virtualBytes -and $Length -le $virtualBytes - $Offset)
    return $part
}
function BoundVolume($Partition) {
    $vol = One (Storage\Get-Volume -Partition $Partition)
    Require ($vol.FileSystem -eq 'NTFS' -and $vol.FileSystemLabel -eq $label -and
             $vol.Path -match '\A\\\\\?\\Volume\{[0-9a-fA-F-]{36}\}\\\z')
    return $vol
}
function DetachExact {
    $v = One (Hyper-V\Get-VHD -Path $vhdPath)
    Require ($v.Path -ieq $vhdPath -and $v.DiskIdentifier -eq $identifier)
    if ($v.Attached) { Hyper-V\Dismount-VHD -Path $vhdPath -ErrorAction Stop }
    $after = One (Hyper-V\Get-VHD -Path $vhdPath)
    Require ($after.Path -ieq $vhdPath -and $after.DiskIdentifier -eq $identifier -and -not $after.Attached)
}
function VerifyPayload([string]$Path, [byte[]]$Expected) {
    $stream = [IO.File]::Open($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
    try {
        Require ($stream.Length -eq $Expected.Length)
        $actual = New-Object byte[] $Expected.Length
        $total = 0
        while ($total -lt $actual.Length) {
            $n = $stream.Read($actual, $total, $actual.Length - $total)
            Require ($n -gt 0)
            $total += $n
        }
        Require ($stream.ReadByte() -eq -1)
        for ($i = 0; $i -lt $actual.Length; $i++) { Require ($actual[$i] -eq $Expected[$i]) }
        return HashBytes $actual
    } finally { $stream.Dispose() }
}
function PinRegular([string]$Path,[uint64]$Maximum) {
    OrdinaryDirectory ([IO.Path]::GetDirectoryName($Path))
    $info = [IO.FileInfo]::new($Path)
    Require ($info.Exists -and $info.Length -gt 0 -and $info.Length -le $Maximum -and
             -not ($info.Attributes -band [IO.FileAttributes]::ReparsePoint))
    $stamp = "$($info.Length)|$($info.CreationTimeUtc.Ticks)|$($info.LastWriteTimeUtc.Ticks)|$([int]$info.Attributes)"
    $f = [IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        Require ($f.Length -eq $info.Length)
        $sha = [Security.Cryptography.SHA256]::Create()
        try { $digest = [BitConverter]::ToString($sha.ComputeHash($f)).Replace('-','').ToLowerInvariant() }
        finally { $sha.Dispose() }
        $info.Refresh()
        Require ($f.Position -eq $f.Length -and $f.Length -eq $info.Length -and
                 $stamp -ceq "$($info.Length)|$($info.CreationTimeUtc.Ticks)|$($info.LastWriteTimeUtc.Ticks)|$([int]$info.Attributes)")
        return [pscustomobject]@{Bytes=$f.Length;SHA256=$digest;Stamp=$stamp}
    } finally { $f.Dispose() }
}
function H6Receipt([string]$Path,[int]$ExitCode,[string]$Tag='H6') {
    # The direct native actor has returned. This local file is only bounded
    # typed progress from the exact synthetic stage, not a retirement ACK.
    Require ($Tag -ceq 'H6' -or $Tag -ceq 'H7')
    if (-not [IO.File]::Exists($Path)) {
        Require ($ExitCode -ne 0)
        [Console]::WriteLine("${Tag}_LOCAL_RECEIPT state=ABSENT native_exit=$ExitCode terminal=UNASSESSED")
        return
    }
    $pin = PinRegular $Path 1024
    $f = [IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        Require ($f.Length -eq $pin.Bytes -and $f.Length -gt 0 -and $f.Length -le 1024)
        $bytes = New-Object byte[] ([int]$f.Length)
        $at = 0
        while ($at -lt $bytes.Length) {
            $n = $f.Read($bytes,$at,$bytes.Length-$at)
            Require ($n -gt 0 -and $n -le $bytes.Length-$at)
            $at += $n
        }
        Require ($f.ReadByte() -eq -1 -and $f.Length -eq $bytes.Length -and
                 (HashBytes $bytes) -ceq $pin.SHA256)
    } finally { $f.Dispose() }
    $again = PinRegular $Path 1024
    Require ($again.Bytes -eq $pin.Bytes -and $again.SHA256 -ceq $pin.SHA256 -and $again.Stamp -ceq $pin.Stamp)
    $text = [Text.Encoding]::ASCII.GetString($bytes)
    Require ($text.EndsWith([string][char]10,[StringComparison]::Ordinal))
    $lines = @($text.Substring(0,$text.Length-1).Split([char]10))
    $terminal = 'UNASSESSED'
    $count = $lines.Count
    if ($lines[$count-1] -ceq "${Tag}_RESULT pass") {
        $terminal = 'PASS'
        $count--
    } elseif ($lines[$count-1] -ceq "${Tag}_RESULT hold") {
        $terminal = 'HOLD'
        $count--
    }
    $expected = if ($Tag -ceq 'H7') {
        @('H7_PHASE source-preflight','H7_PHASE target-admission','H7_PHASE seed-api',
          'H7_PHASE independent-cold','H7_PHASE seed-held','H7_PHASE matrix','H7_PHASE compaction-source',
          'H7_PHASE compaction-target-admission','H7_PHASE compaction-copy','H7_PHASE compaction-cold',
          'H7_PHASE compaction-guest','H7_PHASE compaction-final','H7_PHASE complete')
    } else {
        @('H6_PHASE source-preflight','H6_PHASE target-admission','H6_PHASE seed-api',
          'H6_PHASE independent-cold','H6_PHASE seed-retirement','H6_PHASE matrix','H6_PHASE complete')
    }
    Require ($count -ge 0 -and $count -le $expected.Count)
    for ($i=0; $i -lt $count; $i++) {
        Require ($lines[$i] -ceq $expected[$i])
    }
    if ($ExitCode -eq 0) {
        Require ($terminal -ceq 'PASS' -and $count -eq $expected.Count)
    } else {
        Require ($terminal -cne 'PASS')
    }
    [Console]::WriteLine("${Tag}_LOCAL_RECEIPT state=EXACT phases=$count terminal=$terminal native_exit=$ExitCode bytes=$($pin.Bytes) sha256=$($pin.SHA256) retirement=UNASSESSED")
}
function RequireSigned([string]$Path,[string]$Role) {
    $sign = One (Microsoft.PowerShell.Security\Get-AuthenticodeSignature -LiteralPath $Path)
    Require ($sign.Status.ToString() -ceq 'Valid' -and $null -ne $sign.SignerCertificate)
    $thumb = $sign.SignerCertificate.Thumbprint
    Require ($thumb -cmatch '\A[0-9A-Fa-f]{40,64}\z' -and
             -not [string]::IsNullOrWhiteSpace($sign.SignerCertificate.Subject) -and
             $sign.SignerCertificate.Subject.Length -le 512)
    $subject = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($sign.SignerCertificate.Subject))
    [Console]::WriteLine("H2_SIGNATURE role=$Role status=Valid thumbprint=$thumb subject_utf8_base64=$subject")
}
function DownloadStock([string]$Path) {
    # The only direct installer acquisition, fixed official asset and whole
    # publisher API digest. TLS trust stays ordinary; no certificate override.
    Add-Type -AssemblyName System.Net.Http
    $handler = [Net.Http.HttpClientHandler]::new()
    $handler.AllowAutoRedirect = $false
    $client = [Net.Http.HttpClient]::new($handler)
    $client.MaxResponseContentBufferSize = 9269248
    $client.Timeout = [TimeSpan]::FromSeconds(90)
    $client.DefaultRequestHeaders.UserAgent.ParseAdd('FlitzFS-Hosted-H2/1')
    $cancel = [Threading.CancellationTokenSource]::new([TimeSpan]::FromSeconds(90))
    $response = $null
    try {
        $uri = [Uri]'https://github.com/dokan-dev/dokany/releases/download/v2.3.1.1000/Dokan_x64.msi'
        for($hop=0;$hop -lt 4;$hop++){
            Require ($uri.IsAbsoluteUri -and $uri.Scheme -ceq 'https' -and $uri.Port -eq 443 -and
                [string]::IsNullOrEmpty($uri.UserInfo) -and
                $uri.Host -in @('github.com','release-assets.githubusercontent.com','objects.githubusercontent.com','github-releases.githubusercontent.com'))
            $response = $client.GetAsync($uri,[Net.Http.HttpCompletionOption]::ResponseHeadersRead,$cancel.Token).GetAwaiter().GetResult()
            $code = [int]$response.StatusCode
            if ($code -eq 200) { break }
            Require ($code -in @(301,302,303,307,308) -and $null -ne $response.Headers.Location)
            $uri = [Uri]::new($uri,$response.Headers.Location)
            $response.Dispose()
            $response = $null
        }
        Require ($null -ne $response -and [int]$response.StatusCode -eq 200 -and
                 ($null -eq $response.Content.Headers.ContentLength -or $response.Content.Headers.ContentLength -eq 9269248))
        $bodyStream = $response.Content.ReadAsStreamAsync().GetAwaiter().GetResult()
        try {
            $output = [IO.FileStream]::new($Path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None,65536,[IO.FileOptions]::WriteThrough)
            try {
                $buffer = New-Object byte[] 65536
                $total = 0
                while ($total -lt 9269248) {
                    $count = [Math]::Min($buffer.Length,9269248-$total)
                    $n = $bodyStream.ReadAsync($buffer,0,$count,$cancel.Token).GetAwaiter().GetResult()
                    Require ($n -gt 0 -and $n -le $count)
                    $output.Write($buffer,0,$n)
                    $total += $n
                }
                Require ($bodyStream.ReadAsync($buffer,0,1,$cancel.Token).GetAwaiter().GetResult() -eq 0)
                $output.Flush($true)
            } finally { $output.Dispose() }
        } finally { $bodyStream.Dispose() }
    } finally {
        if ($null -ne $response) { $response.Dispose() }
        $cancel.Dispose()
        $client.Dispose()
    }
    $pin = PinRegular $Path 9269248
    Require ($pin.Bytes -eq 9269248 -and $pin.SHA256 -ceq '69ff8cb37bfec3a75921c85ffd1c6370b50a9ec4ecef2cf3a009d488dcbf5465')
    RequireSigned $Path 'official-x64-msi'
    $repeat = PinRegular $Path 9269248
    Require ($repeat.SHA256 -ceq $pin.SHA256 -and $repeat.Stamp -ceq $pin.Stamp)
}
function InstalledRole([string]$Path,[string]$Role,[bool]$Signed) {
    $pin = PinRegular $Path (16*1024*1024)
    if ($Signed) {
        RequireSigned $Path $Role
        $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
        Require ($version.FileMajorPart -eq 2 -and $version.FileMinorPart -eq 3 -and
                 $version.FileBuildPart -eq 1 -and $version.FilePrivatePart -eq 1000)
    }
    [Console]::WriteLine("H2_STOCK_ROLE role=$Role bytes=$($pin.Bytes) sha256=$($pin.SHA256)")
    return $pin
}
function RequireHeader([string]$Path,[string]$Role,[uint64]$LfBytes,[string]$LfSha,[uint64]$CrlfBytes,[string]$CrlfSha) {
    $r = InstalledRole $Path $Role $false
    Require (($r.Bytes -eq $LfBytes -and $r.SHA256 -ceq $LfSha) -or
             ($r.Bytes -eq $CrlfBytes -and $r.SHA256 -ceq $CrlfSha))
    return $r
}
function StockDriver {
    $driver = One (CimCmdlets\Get-CimInstance -ClassName Win32_SystemDriver -Filter "Name='Dokan2'")
    Require ($driver.Name -ceq 'Dokan2' -and $driver.State -ceq 'Running' -and
             $driver.PathName -iin @('C:\Windows\System32\drivers\dokan2.sys','\SystemRoot\System32\drivers\dokan2.sys','System32\drivers\dokan2.sys'))
}
try {
    Require (($QualificationSuite -ceq 'h2' -or $QualificationSuite -ceq 'h3' -or $QualificationSuite -ceq 'h5' -or $QualificationSuite -ceq 'h6' -or $QualificationSuite -ceq 'h7') -and
             $env:FLITZ_P0_SUITE -ceq $QualificationSuite -and
             $ExpectedHead -cmatch '\A[a-f0-9]{40}\z' -and $env:FLITZ_PUBLIC_REPO -ceq 'false' -and
             $env:GITHUB_ACTIONS -ceq 'true' -and $env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzFS' -and
             ($env:GITHUB_EVENT_NAME -ceq 'workflow_dispatch' -or
              ($env:GITHUB_EVENT_NAME -ceq 'push' -and $QualificationSuite -ceq 'h7' -and
               $env:GITHUB_ACTOR -ceq 'strmt7' -and $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7')) -and
             $env:GITHUB_REF -ceq 'refs/heads/main' -and
             $env:GITHUB_SHA -ceq $ExpectedHead -and $env:GITHUB_WORKFLOW_SHA -ceq $ExpectedHead -and
             $env:GITHUB_WORKFLOW_REF -ceq 'strmt7/FlitzFS/.github/workflows/p0-dokan-fixed-vhd.yml@refs/heads/main' -and
             $env:GITHUB_RUN_ATTEMPT -ceq '1' -and $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and
             $env:RUNNER_OS -ceq 'Windows' -and $env:RUNNER_ARCH -ceq 'X64' -and
             [Environment]::Is64BitProcess -and $PSVersionTable.PSVersion.Major -eq 5 -and $env:windir -ieq 'C:\Windows')
    if ($env:GITHUB_EVENT_NAME -ceq 'push') {
        [Console]::WriteLine('P0_BRIDGE_PUSH_CONTEXT state=PASS arch=X64 suite=h7 owner=YES attempt=1 immutable_head=YES')
    }
    $self = [Diagnostics.Process]::GetCurrentProcess()
    try { Require ($self.MainModule.FileName -ieq 'C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe') }
    finally { $self.Dispose() }
    $phase = 'stock-tool'
    $psRoot = 'C:\Windows\System32\WindowsPowerShell\v1.0'
    $systemModules = $psRoot + '\Modules\'
    # Process-local selector only. Ordinary stock modules, no alternate
    # compatibility import, policy, trust, service or host state change.
    $env:PSModulePath = $psRoot + '\Modules'
    # Storage uses CDXML-generated functions inside its nested role modules.
    # A qualified Storage\Get-Disk was actually observed at Disk.cdxml.
    # Admit only these six exact function/file pairs, not all CDXML files.
    $storageRoles = @{
        'Get-Disk' = 'Disk'; 'Initialize-Disk' = 'Disk'
        'New-Partition' = 'Disk'; 'Get-Partition' = 'Partition'
        'Format-Volume' = 'Volume'; 'Get-Volume' = 'Volume'
    }
    $protectedOwners = @('S-1-5-18','S-1-5-32-544','S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464')
    # Independently observe each fixed read-only stock metadata role. A failed
    # role does not admit any later native action or retry that role; it merely
    # permits the remaining bounded stock metadata observations to finish.
    $stockPasses = 0
    $stockHolds = @()
    foreach ($role in @('Hyper-V\New-VHD','Hyper-V\Mount-VHD','Hyper-V\Get-VHD','Hyper-V\Dismount-VHD',
                        'Storage\Get-Disk','Storage\Initialize-Disk','Storage\New-Partition','Storage\Get-Partition',
                        'Storage\Format-Volume','Storage\Get-Volume')) {
        $names = $role.Split('\')
        $rolePhase = 'stock-' + $names[0] + '-' + $names[1]
        try {
            $phase = $rolePhase + '-resolve'
            $command = One (Get-Command -Name $role -ErrorAction Stop)
            $observedPath = if ($null -eq $command.Module) { '' } else { [string]$command.Module.Path }
            $observedName = if ($null -eq $command.Module) { '' } else { [string]$command.Module.Name }
            $observedType = if ($null -eq $command.Module) { '' } else { [string]$command.Module.ModuleType }
            $phase = $rolePhase + '-observation-bound'
            Require ($observedPath.Length -le 1024 -and $observedName.Length -le 128 -and $observedType.Length -le 64)
            $observedPath64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($observedPath))
            $observedName64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($observedName))
            $observedType64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($observedType))
            [Console]::WriteLine("H2_STOCK_COMMAND_OBSERVED role=$role type=$($command.CommandType) module_name_utf8_base64=$observedName64 module_type_utf8_base64=$observedType64 module_path_utf8_base64=$observedPath64")
            # Retain the H1 exact stock module-root gate for every role.
            $phase = $rolePhase + '-module-root'
            Require ($null -ne $command.Module -and
                     $command.Module.Path.StartsWith($systemModules,[StringComparison]::OrdinalIgnoreCase))
            $phase = $rolePhase + '-command-name'
            Require ($command.Name -ceq $names[1])
            if ($names[0] -ceq 'Storage') {
                $phase = $rolePhase + '-function-kind'
                Require ($storageRoles.ContainsKey($names[1]) -and $command -is [System.Management.Automation.FunctionInfo] -and
                         $command.CommandType.ToString() -ceq 'Function')
                $leaf = $storageRoles[$names[1]]
                $phase = $rolePhase + '-cdxml-path'
                Require ($observedPath -ieq ($systemModules + 'Storage\' + $leaf + '.cdxml'))
                $phase = $rolePhase + '-module-name'
                Require ($observedName -iin @('Storage',$leaf))
            } else {
                $phase = $rolePhase + '-hyperv-kind'
                Require ($command.CommandType.ToString() -in @('Cmdlet','Function'))
                $phase = $rolePhase + '-module-name'
                Require ($observedName -ieq $names[0])
            }
            # The path is admitted before any file/owner read. PinRegular retains
            # its existing nonreparse, bounded size, held hash and stamp checks.
            $phase = $rolePhase + '-regular-pin'
            $modulePin = PinRegular $command.Module.Path (16*1024*1024)
            $phase = $rolePhase + '-owner-query'
            $moduleOwner = [IO.FileInfo]::new($observedPath).GetAccessControl().GetOwner([Security.Principal.SecurityIdentifier]).Value
            [Console]::WriteLine("H2_STOCK_COMMAND_OWNER role=$role owner_sid=$moduleOwner")
            $phase = $rolePhase + '-owner'
            Require ($moduleOwner -cin $protectedOwners)
            $modulePath64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($command.Module.Path))
            [Console]::WriteLine("H2_STOCK_COMMAND role=$role type=$($command.CommandType) module_path_utf8_base64=$modulePath64 module_sha256=$($modulePin.SHA256) owner_sid=$moduleOwner")
            $stockPasses++
        } catch {
            $stockHolds += $role
            [Console]::WriteLine("H2_STOCK_ROLE_HOLD role=$role stage=$phase hresult=$($_.Exception.HResult)")
        }
    }
    # The previous actual held at the old blanket module-root predicate.
    # These two specifically documented native stock cmdlets can originate
    # from their Windows PowerShell module manifest or the named protected
    # Microsoft GAC assembly. Do not admit any other command/module/assembly.
    foreach ($spec in @(
        @('CimCmdlets','Get-CimInstance','Microsoft.Management.Infrastructure.CimCmdlets.GetCimInstanceCommand','Microsoft.Management.Infrastructure.CimCmdlets'),
        @('Microsoft.PowerShell.Security','Get-AuthenticodeSignature','Microsoft.PowerShell.Commands.GetAuthenticodeSignatureCommand','Microsoft.PowerShell.Security')
    )) {
        $moduleName = [string]$spec[0]
        $commandName = [string]$spec[1]
        $role = $moduleName + '\' + $commandName
        $rolePhase = 'stock-' + $moduleName + '-' + $commandName
        try {
            $phase = $rolePhase + '-resolve'
            $command = One (Get-Command -Name $role -ErrorAction Stop)
            $rawModuleName = if ($null -eq $command.Module) { '' } else { [string]$command.Module.Name }
            $rawCommandPath = if ($null -eq $command.Module) { '' } else { [string]$command.Module.Path }
            $phase = $rolePhase + '-observation-bound'
            Require ($rawModuleName.Length -le 128 -and $rawCommandPath.Length -le 1024)
            $rawModule64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($rawModuleName))
            $rawPath64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($rawCommandPath))
            [Console]::WriteLine("H2_STOCK_NATIVE_COMMAND_OBSERVED role=$role type=$($command.CommandType) module_name_utf8_base64=$rawModule64 module_path_utf8_base64=$rawPath64")
            $phase = $rolePhase + '-command-kind'
            Require ($command -is [System.Management.Automation.CmdletInfo] -and
                     $command.Name -ceq $commandName -and $command.CommandType.ToString() -ceq 'Cmdlet')
            $phase = $rolePhase + '-implementation-observe'
            $implementation = $command.ImplementingType
            $assembly = $implementation.Assembly
            $identity = $assembly.GetName()
            $publicKey = [BitConverter]::ToString($identity.GetPublicKeyToken()).Replace('-','').ToLowerInvariant()
            $version = $identity.Version.ToString()
            $assemblyPath = [string]$assembly.Location
            $observedModule = if ($null -eq $command.Module) { '' } else { [string]$command.Module.Path }
            $observed = "$($implementation.FullName)|$($identity.Name)|$version|$publicKey|$assemblyPath|$observedModule"
            Require ($observed.Length -le 2048)
            $observed64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($observed))
            [Console]::WriteLine("H2_STOCK_CMDLET_OBSERVED role=$role identity_utf8_base64=$observed64")
            $phase = $rolePhase + '-implementation-identity'
            Require ($implementation.FullName -ceq $spec[2] -and $identity.Name -ceq $spec[3] -and
                     $publicKey -ceq '31bf3856ad364e35' -and $version -cmatch '\A[0-9]{1,5}(?:\.[0-9]{1,5}){3}\z')
            $moduleRoot = $systemModules + $moduleName + '\'
            $gacSuffix = '\' + $identity.Name + '\v4.0_' + $version + '__' + $publicKey + '\' + $identity.Name + '.dll'
            $allowedAssembly = @(
                ($psRoot + '\' + $identity.Name + '.dll'),
                ($moduleRoot + $identity.Name + '.dll'),
                ($moduleRoot + $version + '\' + $identity.Name + '.dll'),
                ('C:\Windows\Microsoft.NET\assembly\GAC_MSIL' + $gacSuffix),
                ('C:\Windows\Microsoft.NET\assembly\GAC_64' + $gacSuffix)
            )
            $phase = $rolePhase + '-assembly-path'
            Require ($assemblyPath -iin $allowedAssembly)
            $phase = $rolePhase + '-assembly-pin'
            $assemblyPin = PinRegular $assemblyPath (16*1024*1024)
            $phase = $rolePhase + '-assembly-owner-query'
            $assemblyOwner = [IO.FileInfo]::new($assemblyPath).GetAccessControl().GetOwner([Security.Principal.SecurityIdentifier]).Value
            [Console]::WriteLine("H2_STOCK_CMDLET_OWNER role=$role owner_sid=$assemblyOwner")
            $phase = $rolePhase + '-assembly-owner'
            Require ($assemblyOwner -cin @('S-1-5-18','S-1-5-32-544','S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464'))
            $modulePath = ''
            if ($null -ne $command.Module) {
                $phase = $rolePhase + '-module-name'
                Require ($command.Module.Name -ieq $moduleName)
                $modulePath = [string]$command.Module.Path
                $phase = $rolePhase + '-module-path'
                Require ($modulePath -ieq $assemblyPath -or $modulePath -ieq ($psRoot+'\'+$moduleName+'.psd1') -or
                         ($modulePath.StartsWith($moduleRoot,[StringComparison]::OrdinalIgnoreCase) -and
                          [IO.Path]::GetFileName($modulePath) -ieq ($moduleName + '.psd1')))
                $phase = $rolePhase + '-module-pin'
                $null = PinRegular $modulePath (16*1024*1024)
            } else {
                $phase = $rolePhase + '-snapin-name'
                Require ($null -ne $command.PSSnapIn -and $command.PSSnapIn.Name -ieq $moduleName)
            }
            $assemblyPath64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($assemblyPath))
            $modulePath64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($modulePath))
            [Console]::WriteLine("H2_STOCK_CMDLET role=$role type=$($implementation.FullName) assembly=$($identity.Name) version=$version public_key_token=$publicKey owner_sid=$assemblyOwner module_path_utf8_base64=$modulePath64 assembly_path_utf8_base64=$assemblyPath64 assembly_sha256=$($assemblyPin.SHA256)")
            $stockPasses++
        } catch {
            $stockHolds += $role
            [Console]::WriteLine("H2_STOCK_ROLE_HOLD role=$role stage=$phase hresult=$($_.Exception.HResult)")
        }
    }
    $phase = 'stock-complete-roster'
    [Console]::WriteLine("H2_STOCK_PREFLIGHT roles=12 pass=$stockPasses hold=$($stockHolds.Count)")
    Require ($stockPasses + $stockHolds.Count -eq 12)
    $phase = 'stock-qualified-all'
    Require ($stockPasses -eq 12 -and $stockHolds.Count -eq 0)
    $phase = 'owned-file'
    OrdinaryDirectory $env:RUNNER_TEMP
    $work = [IO.Path]::Combine($env:RUNNER_TEMP, 'flitz-p0-dokan-' + [Guid]::NewGuid().ToString('N'))
    Require (-not [IO.Directory]::Exists($work) -and -not [IO.File]::Exists($work))
    $null = [IO.Directory]::CreateDirectory($work)
    OrdinaryDirectory $work
    $root = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot,'..\..'))
    OrdinaryDirectory $root
    Require ($root -ieq [IO.Path]::Combine($env:GITHUB_WORKSPACE,'p0-dokan-fixed-vhd'))
    $sdk = 'C:\Program Files\Dokan\DokanLibrary-2.3.1'
    $driverPath = 'C:\Windows\System32\drivers\dokan2.sys'
    $dllPath = 'C:\Windows\System32\dokan2.dll'
    $phase = 'absent-stock-provider'
    Require (-not (Test-Path -LiteralPath 'HKLM:\SYSTEM\CurrentControlSet\Services\Dokan2') -and
             -not (Test-Path -LiteralPath $driverPath) -and -not (Test-Path -LiteralPath $dllPath) -and
             -not (Test-Path -LiteralPath $sdk))
    $phase = 'official-publisher-acquisition'
    $msi = [IO.Path]::Combine($work,'Dokan_x64.msi')
    DownloadStock $msi
    $phase = 'normal-owned-vm-installer'
    $msiexec = 'C:\Windows\System32\msiexec.exe'
    $stock = PinRegular $msiexec (16*1024*1024)
    RequireSigned $msiexec 'stock-msiexec'
    $installLog = [IO.Path]::Combine($work,'dokan-install.log')
    Require (-not (Test-Path -LiteralPath $installLog))
    $arguments = @('/i',('"'+$msi+'"'),'/qn','/norestart',
                   'ADDLOCAL=DokanDriverFeature,DokanDevFeature,DokanLibBFeature',
                   '/L*V',('"'+$installLog+'"'))
    $heldMsi = [IO.File]::Open($msi,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        Require ($heldMsi.Length -eq 9269248)
        $sha = [Security.Cryptography.SHA256]::Create()
        try {
            $heldSha = [BitConverter]::ToString($sha.ComputeHash($heldMsi)).Replace('-','').ToLowerInvariant()
            Require ($heldSha -ceq '69ff8cb37bfec3a75921c85ffd1c6370b50a9ec4ecef2cf3a009d488dcbf5465')
            RequireSigned $msi 'held-official-x64-msi'
            $install = Start-Process -FilePath $msiexec -ArgumentList $arguments -Wait -PassThru
            Require ($install.HasExited)
            [Console]::WriteLine("H2_MSI_EXIT rc=$($install.ExitCode)")
            Require ($install.ExitCode -eq 0)
            $install.Dispose()
            $heldMsi.Position = 0
            $again = [BitConverter]::ToString($sha.ComputeHash($heldMsi)).Replace('-','').ToLowerInvariant()
            Require ($again -ceq $heldSha -and $heldMsi.Position -eq 9269248 -and $heldMsi.Length -eq 9269248)
        } finally { $sha.Dispose() }
    } finally { $heldMsi.Dispose() }
    $msiPin = PinRegular $msi 9269248
    Require ($msiPin.Bytes -eq 9269248 -and $msiPin.SHA256 -ceq '69ff8cb37bfec3a75921c85ffd1c6370b50a9ec4ecef2cf3a009d488dcbf5465')
    Require ((PinRegular $msiexec (16*1024*1024)).SHA256 -ceq $stock.SHA256)
    $phase = 'installed-stock-trust'
    OrdinaryDirectory $sdk
    StockDriver
    $driverPin = InstalledRole $driverPath 'dokan2-sys' $true
    $dllPin = InstalledRole $dllPath 'dokan2-dll' $true
    $sdkDllPin = InstalledRole ([IO.Path]::Combine($sdk,'dokan2.dll')) 'sdk-dokan2-dll' $true
    Require ($dllPin.SHA256 -ceq $sdkDllPin.SHA256)
    $libPath = [IO.Path]::Combine($sdk,'lib\dokan2.lib')
    $libPin = InstalledRole $libPath 'dokan2-import-lib' $false
    $headerRoot = [IO.Path]::Combine($sdk,'include\dokan')
    $dokanhPin = RequireHeader ([IO.Path]::Combine($headerRoot,'dokan.h')) 'dokan-h' 49971 '986dad86d25a422089f430d7976d914a3c8babb04e0c5bd041e9544c26f8322e' 51108 'b7b107aeaacd11f79b100964e095c9a4efb598d88309cf806654e46251cea207'
    $fileinfohPin = RequireHeader ([IO.Path]::Combine($headerRoot,'fileinfo.h')) 'fileinfo-h' 48412 'c463ca2e97804865ddef3397d30a9d36e74853cef47dae0e123ab47d2471b7a1' 49771 '33f7e30c2e276d6a129571cbb4ad312739f0fe1e218561fbefca6a45b44a2b39'
    $publichPin = RequireHeader ([IO.Path]::Combine($headerRoot,'public.h')) 'public-h' 17678 'd8485c7600947a396500a0d847ccf44d65ca831e3c63c1f92c724da36bf90895' 18204 '8beb5b40c4980c171798c025a9df1d1bb64786fc2a02ce4d8fc94720dace37c1'
    [Console]::WriteLine('H2_STOCK_INSTALL state=PASS package=x64-2.3.1.1000 service=Running ordinary_trust=YES security_change=NO')
    $phase = 'build-current-first-party'
    $env:FLITZFS_DOKAN_SDK = $sdk
    Set-Location -LiteralPath $root
    $buildScript = [IO.Path]::Combine($root,'tools\ci\build_windows_native.ps1')
    & $buildScript -PortableCpu -HostedDokanCarrier
    Require ($LASTEXITCODE -eq 0)
    $exe = [IO.Path]::Combine($root,'build-hosted-dokan\Release\flitzfs_hosted_dokan_fixed_vhd.exe')
    $exePin = PinRegular $exe (64*1024*1024)
    Require (-not (Test-Path -LiteralPath ([IO.Path]::Combine([IO.Path]::GetDirectoryName($exe),'dokan2.dll'))))
    StockDriver
    Require ((PinRegular $driverPath (16*1024*1024)).SHA256 -ceq $driverPin.SHA256 -and
             (PinRegular $dllPath (16*1024*1024)).SHA256 -ceq $dllPin.SHA256 -and
             (PinRegular $libPath (16*1024*1024)).SHA256 -ceq $libPin.SHA256)
    [Console]::WriteLine("H2_BUILD state=PASS bytes=$($exePin.Bytes) sha256=$($exePin.SHA256)")
    $phase = 'stock-owned-seed'
    $vhdPath = [IO.Path]::Combine($work, 'authored-empty-fixed.vhd')
    Require (-not [IO.File]::Exists($vhdPath) -and -not [IO.Directory]::Exists($vhdPath))
    $new = One (Hyper-V\New-VHD -Path $vhdPath -SizeBytes $virtualBytes -Fixed)
    Require ($new.Path -ieq $vhdPath -and $new.Size -eq $virtualBytes -and
             $new.VhdFormat.ToString() -eq 'VHD' -and $new.VhdType.ToString() -eq 'Fixed' -and
             -not $new.Attached -and $null -ne $new.DiskIdentifier -and
             [Guid]$new.DiskIdentifier -ne [Guid]::Empty)
    $identifier = $new.DiskIdentifier
    $initialHash = HashDetached
    $phase = 'bound-rw-attach'
    $mounted = One (Hyper-V\Mount-VHD -Path $vhdPath -NoDriveLetter -Passthru)
    Require ($mounted.Path -ieq $vhdPath -and $mounted.DiskIdentifier -eq $identifier)
    $disk = BoundDisk $false ''
    $diskPath = $disk.Path
    Require ($disk.PartitionStyle.ToString() -eq 'RAW')
    $phase = 'new-synthetic-partition'
    $disk = BoundDisk $false $diskPath
    Require ($disk.PartitionStyle.ToString() -eq 'RAW')
    $initialized = One (Storage\Initialize-Disk -InputObject $disk -PartitionStyle MBR -PassThru)
    $disk = BoundDisk $false $diskPath
    Require ($initialized.Number -eq $disk.Number -and $disk.PartitionStyle.ToString() -eq 'MBR')
    $created = One (Storage\New-Partition -InputObject $disk -UseMaximumSize)
    $number = [uint32]$created.PartitionNumber
    $offset = [uint64]$created.Offset
    $length = [uint64]$created.Size
    $disk = BoundDisk $false $diskPath
    $partition = BoundPartition $disk $number $offset $length
    $phase = 'format-only-new-bound-partition'
    $formatted = One (Storage\Format-Volume -Partition $partition -FileSystem NTFS -NewFileSystemLabel $label -Confirm:$false)
    $disk = BoundDisk $false $diskPath
    $partition = BoundPartition $disk $number $offset $length
    $volume = BoundVolume $partition
    Require ($formatted.UniqueId -eq $volume.UniqueId)
    $volumeId = $volume.UniqueId
    $volumePath = [string]$volume.Path
    $payloadPath = [IO.Path]::Combine($volume.Path, 'flitz-owned-baseline.bin')
    $payload = New-Object byte[] 69633
    for ($i=0; $i -lt $payload.Length; $i++) { $payload[$i] = [byte](($i*73+19) -band 255) }
    $phase = 'guest-named-write-flush'
    $file = [IO.FileStream]::new($payloadPath,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,
                               [IO.FileShare]::None,4096,[IO.FileOptions]::WriteThrough)
    try {
        $file.Write($payload,0,$payload.Length)
        $file.Flush($true)
        $patch = New-Object byte[] 4097
        for ($i=0; $i -lt $patch.Length; $i++) { $patch[$i] = [byte](($i*11+57) -band 255) }
        $file.Position = 65529
        $file.Write($patch,0,$patch.Length)
        $file.Flush($true)
        [Array]::Copy($patch,0,$payload,65529,$patch.Length)
    } finally { $file.Dispose() }
    $expectedHash = HashBytes $payload
    Require ((VerifyPayload $payloadPath $payload) -ceq $expectedHash)
    $phase = 'detach-cold'
    DetachExact
    $durableHash = HashDetached
    Require ($durableHash -cne $initialHash)
    # Reuse the stock seed producer, not a second H1 cold-baseline run.
    # No stock attachment survives the transition into the compressed arm.
    $phase = 'native-compressed-carrier'
    Require ($volumePath -match '\A\\\\\?\\Volume\{[0-9a-fA-F-]{36}\}\\\z')
    $env:FLITZ_H2_SEED_SHA256 = $durableHash
    $guid = ([Guid]$identifier).ToString('B')
    $offsetText = $offset.ToString([Globalization.CultureInfo]::InvariantCulture)
    $lengthText = $length.ToString([Globalization.CultureInfo]::InvariantCulture)
    $nativeSuite = if ($QualificationSuite -ceq 'h7') { '--hosted-owned-h7' } elseif ($QualificationSuite -ceq 'h6') { '--hosted-owned-h6' } elseif ($QualificationSuite -ceq 'h5') { '--hosted-owned-h5' } elseif ($QualificationSuite -ceq 'h3') { '--hosted-owned-h3' } else { '--hosted-owned-h2' }
    & $exe $nativeSuite $work $volumePath $guid $offsetText $lengthText
    $nativeExit = $LASTEXITCODE
    if ($QualificationSuite -ceq 'h7') { H6Receipt ([IO.Path]::Combine($work,'h7-phase-receipt.txt')) $nativeExit 'H7' }
    if ($QualificationSuite -ceq 'h6') { H6Receipt ([IO.Path]::Combine($work,'h6-phase-receipt.txt')) $nativeExit }
    Require ($nativeExit -eq 0)
    if ($QualificationSuite -ceq 'h7') {
        # The maintained H7 native actor did not acquire DELETE access to the
        # retained stock seed. Reopen this exact known detached file only
        # after the native actor and its independent final hash have returned.
        $retainedSeed = PinRegular $vhdPath (128*1024*1024)
        Require ($retainedSeed.Bytes -eq ($virtualBytes+512) -and $retainedSeed.SHA256 -ceq $durableHash)
        [Console]::WriteLine("H7_STOCK_SEED_OUTER state=PASS bytes=$($retainedSeed.Bytes) sha256=$($retainedSeed.SHA256) retained=YES delete=NO")
    } else {
        Require (-not (Test-Path -LiteralPath $vhdPath))
    }
    Require (
             (PinRegular $exe (64*1024*1024)).SHA256 -ceq $exePin.SHA256 -and
             (PinRegular $driverPath (16*1024*1024)).SHA256 -ceq $driverPin.SHA256 -and
             (PinRegular $dllPath (16*1024*1024)).SHA256 -ceq $dllPin.SHA256)
    $phase = 'complete'
} catch {
    $failure = $phase
    $failureCode = $_.Exception.HResult
} finally {
    # Before native lifetime transfer, retire only our already identified stock
    # seed. After transfer the native actor owns its exact handles; never
    # attempt an alternate detach of an unknown carrier or old host disk.
    if ($null -ne $identifier -and $null -ne $vhdPath -and
        $phase -notin @('native-compressed-carrier','complete')) {
        try { DetachExact } catch { if ($null -eq $failure) { $failure = 'retirement' } }
    }
}
if ($null -ne $failure -or $phase -cne 'complete') {
    [Console]::WriteLine("FLITZ_P0_DOKAN_${suiteTag}_OUTER state=HOLD stage=$failure hresult=$failureCode")
    exit 78
}
[Console]::WriteLine("FLITZ_P0_DOKAN_${suiteTag}_OUTER state=PASS source=EXACT normal_stock=YES no_owner_host=YES retail=UNASSESSED")

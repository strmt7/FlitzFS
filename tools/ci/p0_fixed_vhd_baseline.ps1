# Explicit stock VHD/NTFS provider-free test on a fresh public GitHub-hosted VM.
# No host disks are enumerated, no supplier is installed, and only the
# newly created fixed file's exact attached partition can be initialized.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$ExpectedHead)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$WarningPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$phase = 'entry'
$failure = $null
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
try {
    Require ($ExpectedHead -cmatch '\A[a-f0-9]{40}\z' -and $env:FLITZ_PUBLIC_REPO -ceq 'false' -and
             $env:GITHUB_ACTIONS -ceq 'true' -and $env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzFS' -and
             $env:GITHUB_EVENT_NAME -ceq 'workflow_dispatch' -and $env:GITHUB_REF -ceq 'refs/heads/main' -and
             $env:GITHUB_SHA -ceq $ExpectedHead -and $env:GITHUB_WORKFLOW_SHA -ceq $ExpectedHead -and
             $env:GITHUB_WORKFLOW_REF -ceq 'strmt7/FlitzFS/.github/workflows/p0-fixed-vhd-baseline.yml@refs/heads/main' -and
             $env:GITHUB_RUN_ATTEMPT -ceq '1' -and $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and
             $env:RUNNER_OS -ceq 'Windows' -and $env:RUNNER_ARCH -ceq 'X64' -and
             [Environment]::Is64BitProcess -and $PSVersionTable.PSVersion.Major -eq 5 -and
             $env:windir -ieq 'C:\Windows')
    $self = [Diagnostics.Process]::GetCurrentProcess()
    try { Require ($self.MainModule.FileName -ieq 'C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe') }
    finally { $self.Dispose() }
    $phase = 'stock-tool'
    $systemModules = 'C:\Windows\System32\WindowsPowerShell\v1.0\Modules\'
    foreach ($role in @('Hyper-V\New-VHD','Hyper-V\Mount-VHD','Hyper-V\Get-VHD','Hyper-V\Dismount-VHD',
                        'Storage\Get-Disk','Storage\Initialize-Disk','Storage\New-Partition',
                        'Storage\Get-Partition','Storage\Format-Volume','Storage\Get-Volume')) {
        $command = One (Get-Command -Name $role -ErrorAction Stop)
        Require ($null -ne $command.Module -and
                 $command.Module.Path.StartsWith($systemModules,[StringComparison]::OrdinalIgnoreCase))
    }
    $phase = 'owned-file'
    OrdinaryDirectory $env:RUNNER_TEMP
    $work = [IO.Path]::Combine($env:RUNNER_TEMP, 'flitz-p0-fixed-vhd-' + [Guid]::NewGuid().ToString('N'))
    Require (-not [IO.Directory]::Exists($work) -and -not [IO.File]::Exists($work))
    $null = [IO.Directory]::CreateDirectory($work)
    OrdinaryDirectory $work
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
    $cold = One (Hyper-V\Mount-VHD -Path $vhdPath -NoDriveLetter -ReadOnly -Passthru)
    Require ($cold.Path -ieq $vhdPath -and $cold.DiskIdentifier -eq $identifier)
    $disk = BoundDisk $true ''
    Require ($disk.PartitionStyle.ToString() -eq 'MBR')
    $partition = BoundPartition $disk $number $offset $length
    $volume = BoundVolume $partition
    Require ($volume.UniqueId -eq $volumeId)
    $coldPath = [IO.Path]::Combine($volume.Path, 'flitz-owned-baseline.bin')
    Require ((VerifyPayload $coldPath $payload) -ceq $expectedHash)
    DetachExact
    Require ((HashDetached) -ceq $durableHash)
    $phase = 'complete'
} catch {
    $failure = $phase
} finally {
    # Never dismount an unknown disk. Only the exact created file and its
    # already observed VHD identifier can be retired; otherwise HOLD and let
    # the fresh hosted VM end. No force or broad cleanup.
    if ($null -ne $identifier -and $null -ne $vhdPath) {
        try { DetachExact } catch { if ($null -eq $failure) { $failure = 'retirement' } }
    }
}
if ($null -ne $failure -or $phase -cne 'complete') {
    [Console]::WriteLine("FLITZ_P0_FIXED_VHD_BASELINE_R1 state=HOLD stage=$failure provider=NO")
    exit 78
}
[Console]::WriteLine("FLITZ_P0_FIXED_VHD_BASELINE_R1 state=PASS os_build=$([Environment]::OSVersion.Version.Build) payload_bytes=$($payload.Length) payload_sha256=$expectedHash fixed_bytes=$virtualBytes detached_sha256=$durableHash guest_flush=2 cold_readonly=YES provider=NO retail=UNASSESSED")

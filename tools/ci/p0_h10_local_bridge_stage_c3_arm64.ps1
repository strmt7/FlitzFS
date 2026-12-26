# License scope: only copyrightable newly authored original expression owned
# by Efstratios Mitridis in this file is designated under
# LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
# interfaces, dependencies, data, historical grants and combined products
# remain under their independently applicable terms. No title, distribution
# or commercial release approval is asserted.
# Private exact stock Dokan C3 hosted worker only. Reuses the existing
# architecture-specific stock trust, installation and VHD producer. No owner
# host, security-policy change, release, legacy/default or arbitrary disk.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$ExpectedHead,
      [ValidateSet('c3')][string]$QualificationSuite='c3')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$WarningPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$phase = 'entry'
$suiteTag = 'C3_ARM64'
$failure = $null
$failureCode = 0
$vhdPath = $null
$identifier = $null
$diskPath = $null
$nativeTransferred = $false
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
# Exact native executable/SDK architecture observations, without executing any
# unknown binary or modifying host trust. Binary roles are tied to the held pin.
function ReadPinnedBytes([string]$Path,$Pin,[uint64]$Maximum) {
    Require ($Pin.Bytes -gt 0 -and $Pin.Bytes -le $Maximum)
    $f = [IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        Require ($f.Length -eq $Pin.Bytes)
        $data = New-Object byte[] ([int]$Pin.Bytes)
        $at = 0
        while ($at -lt $data.Length) {
            $n = $f.Read($data,$at,$data.Length-$at)
            Require ($n -gt 0)
            $at += $n
        }
        Require ($f.ReadByte() -eq -1 -and $f.Length -eq $Pin.Bytes -and (HashBytes $data) -ceq $Pin.SHA256)
    } finally { $f.Dispose() }
    $repeat = PinRegular $Path $Maximum
    Require ($repeat.SHA256 -ceq $Pin.SHA256 -and $repeat.Stamp -ceq $Pin.Stamp)
    return ,$data
}
function RequireArm64Pe([string]$Path,[string]$Role,$Pin,[uint64]$Maximum) {
    [Console]::WriteLine("H4_ARM64_PE_GATE role=$Role check=held-regular-and-header")
    [byte[]]$data = ReadPinnedBytes $Path $Pin $Maximum
    Require ($data.Length -ge 128 -and [BitConverter]::IsLittleEndian -and $data[0] -eq 77 -and $data[1] -eq 90)
    $off = [uint64][BitConverter]::ToUInt32($data,60)
    Require ($off -ge 64 -and $off -le ([uint64]$data.Length-26))
    $i = [int]$off
    $sections = [BitConverter]::ToUInt16($data,$i+6)
    $optional = [BitConverter]::ToUInt16($data,$i+20)
    $machine = [BitConverter]::ToUInt16($data,$i+4)
    [Console]::WriteLine(("H4_ARM64_PE_OBSERVED role={0} machine={1:X4} sections={2} optional_bytes={3}" -f $Role,$machine,$sections,$optional))
    Require ([BitConverter]::ToUInt32($data,$i) -eq 0x4550 -and
             $machine -eq 0xaa64 -and
             $sections -ge 1 -and $sections -le 96 -and
             $optional -ge 2 -and $optional -le ($data.Length-$i-24) -and
             [BitConverter]::ToUInt16($data,$i+24) -eq 0x20b)
    [Console]::WriteLine("H4_ARM64_PE role=$Role machine=AA64 bytes=$($Pin.Bytes) sha256=$($Pin.SHA256)")
}
function RequireArm64ImportLib([string]$Path,$Pin) {
    [Console]::WriteLine("H4_ARM64_IMPORT_GATE role=dokan2-import-lib check=held-regular-and-coff")
    [byte[]]$body = ReadPinnedBytes $Path $Pin (16*1024*1024)
    Require ($body.Length -ge 8 -and [Text.Encoding]::ASCII.GetString($body,0,7) -ceq '!<arch>' -and $body[7] -eq 10)
    $at = 8; $linkers = 0; $names = 0; $objects = 0; $members = 0
    while ($at -lt $body.Length) {
        Require ($body.Length-$at -ge 60 -and $members -lt 4096 -and $body[$at+58] -eq 0x60 -and $body[$at+59] -eq 10)
        $members++
        $name = [Text.Encoding]::ASCII.GetString($body,$at,16).TrimEnd([char]' ')
        $field = [Text.Encoding]::ASCII.GetString($body,$at+48,10).Trim()
        Require ($field -cmatch '\A[0-9]{1,9}\z')
        $n = [uint64]::Parse($field,[Globalization.CultureInfo]::InvariantCulture)
        $at += 60
        Require ($n -le ($body.Length-$at))
        if ($name -ceq '/') {
            Require ($objects -eq 0 -and $names -eq 0 -and $n -gt 0 -and $linkers -lt 2)
            $linkers++
        } elseif ($name -ceq '//') {
            Require ($objects -eq 0 -and $linkers -eq 2 -and $names -eq 0 -and $n -gt 0)
            $names = [int]$n
        } else {
            Require ($linkers -eq 2 -and $n -ge 20)
            if ($name -cmatch '\A/[0-9]{1,8}\z') {
                Require ($names -gt 0 -and [uint32]::Parse($name.Substring(1),[Globalization.CultureInfo]::InvariantCulture) -lt $names)
            } else {
                Require ($name -cmatch '\A[A-Za-z0-9_.-]+/\z')
            }
            $sig1 = [BitConverter]::ToUInt16($body,$at)
            $sig2 = [BitConverter]::ToUInt16($body,$at+2)
            # Both normal COFF and the documented short-import/bigobj
            # signatures contain a machine field. No member is executed.
            $machine = if ($sig1 -eq 0 -and $sig2 -eq 0xffff) { [BitConverter]::ToUInt16($body,$at+6) } else { $sig1 }
            if ($machine -ne 0xaa64) { [Console]::WriteLine(("H4_ARM64_IMPORT_MACHINE_REFUSED index={0} machine={1:X4}" -f $objects,$machine)) }
            Require ($machine -eq 0xaa64)
            $objects++
        }
        $at += [int]$n
        if (($n -band 1) -ne 0) { Require ($at -lt $body.Length -and $body[$at] -eq 10); $at++ }
    }
    Require ($at -eq $body.Length -and $linkers -eq 2 -and $objects -gt 0)
    [Console]::WriteLine("H4_ARM64_IMPORT role=dokan2-import-lib machine=AA64 objects=$objects linker_members=$linkers bytes=$($Pin.Bytes) sha256=$($Pin.SHA256)")
}
# Current Windows11 documentation: SAC's registry state is separate from
# the loaded named Code Integrity policy and from VBS/HVCI/other CI policy.
# Registry opened read-only; no policy update, refresh, ownership, or reboot.
function ReadPolicyDword([string]$Path,[string]$Name,[int]$Maximum) {
    $base = [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine,[Microsoft.Win32.RegistryView]::Registry64)
    try {
        $key = $base.OpenSubKey($Path,$false)
        if ($null -eq $key) { return 'ABSENT' }
        try {
            $value = $key.GetValue($Name,$null,[Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
            if ($null -eq $value) { return 'ABSENT' }
            Require ($key.GetValueKind($Name) -eq [Microsoft.Win32.RegistryValueKind]::DWord -and
                     $value -is [int] -and $value -ge 0 -and $value -le $Maximum)
            return $value.ToString([Globalization.CultureInfo]::InvariantCulture)
        } finally { $key.Dispose() }
    } finally { $base.Dispose() }
}
function ReadCiTool([string]$Path) {
    [Console]::WriteLine("H4_CITOOL_GATE check=held-protected-stock-signature")
    $pin = PinRegular $Path (16*1024*1024)
    RequireSigned $Path 'stock-citool'
    $owner = [IO.FileInfo]::new($Path).GetAccessControl().GetOwner([Security.Principal.SecurityIdentifier]).Value
    Require ($owner -cin $protectedOwners)
    $psi = [Diagnostics.ProcessStartInfo]::new()
    $psi.FileName=$Path; $psi.Arguments='-lp -json'; $psi.UseShellExecute=$false; $psi.CreateNoWindow=$true
    $psi.RedirectStandardOutput=$true; $psi.RedirectStandardError=$true
    $p=[Diagnostics.Process]::new(); $p.StartInfo=$psi
    $out=[IO.MemoryStream]::new(); $err=[IO.MemoryStream]::new()
    $retired=$false
    try {
        Require ($p.Start())
        $watch=[Diagnostics.Stopwatch]::StartNew()
        $ob=New-Object byte[] 4096; $eb=New-Object byte[] 4096
        $os=$p.StandardOutput.BaseStream; $es=$p.StandardError.BaseStream
        $ot=$os.ReadAsync($ob,0,$ob.Length); $et=$es.ReadAsync($eb,0,$eb.Length)
        $oeof=$false; $eeof=$false
        while (-not ($oeof -and $eeof -and $p.HasExited)) {
            Require ($watch.ElapsedMilliseconds -lt 15000)
            $progress=$false
            if (-not $oeof -and $ot.IsCompleted) {
                $n=$ot.GetAwaiter().GetResult()
                Require ($n -ge 0 -and $n -le $ob.Length -and $out.Length+$n -le 1MB)
                if ($n -eq 0) { $oeof=$true }
                else { $out.Write($ob,0,$n); $ot=$os.ReadAsync($ob,0,$ob.Length) }
                $progress=$true
            }
            if (-not $eeof -and $et.IsCompleted) {
                $n=$et.GetAwaiter().GetResult()
                Require ($n -ge 0 -and $n -le $eb.Length -and $err.Length+$n -le 4096)
                if ($n -eq 0) { $eeof=$true }
                else { $err.Write($eb,0,$n); $et=$es.ReadAsync($eb,0,$eb.Length) }
                $progress=$true
            }
            if (-not $progress) { [Threading.Thread]::Sleep(10) }
        }
        $retired=$true
        [Console]::WriteLine("H4_CITOOL_OBSERVED retired=YES eof=2 rc=$($p.ExitCode) stdout_bytes=$($out.Length) stderr_bytes=$($err.Length)")
        Require ($p.ExitCode -eq 0 -and $err.Length -eq 0 -and $out.Length -gt 0)
        $again=PinRegular $Path (16*1024*1024)
        Require ($again.SHA256 -ceq $pin.SHA256 -and $again.Stamp -ceq $pin.Stamp)
        [byte[]]$data=$out.ToArray()
        if ($data.Length -ge 2 -and $data[0] -eq 255 -and $data[1] -eq 254) {
            $json=[Text.UnicodeEncoding]::new($false,$false,$true).GetString($data,2,$data.Length-2)
        } else {
            $start=0
            if ($data.Length -ge 3 -and $data[0] -eq 239 -and $data[1] -eq 187 -and $data[2] -eq 191) { $start=3 }
            $json=[Text.UTF8Encoding]::new($false,$true).GetString($data,$start,$data.Length-$start)
        }
        [Console]::WriteLine("H4_CITOOL_GATE check=closed-selected-policy-schema")
        $parsed=Microsoft.PowerShell.Utility\ConvertFrom-Json -InputObject $json -ErrorAction Stop
        Require ($null -ne $parsed.Policies -and @($parsed.Policies).Count -le 256)
        $known=@('VerifiedAndReputableDesktop','VerifiedAndReputableDesktopEvaluation',
                 'VerifiedAndReputableDesktopEvaluationAudit','VerifiedAndReputableDesktopEvaluationAuditNoISG')
        $states=@()
        foreach ($name in $known) {
            $match=@($parsed.Policies | Where-Object { $_.FriendlyName -ceq $name })
            Require ($match.Count -le 1)
            if ($match.Count -eq 0) { $states+='ABSENT'; continue }
            $row=$match[0]
            Require ($row.IsEnforced -is [bool] -and $row.IsSystemPolicy -is [bool])
            $states+= $(if ($row.IsEnforced) { if ($row.IsSystemPolicy) { 'SYSTEM-ON' } else { 'NON-SYSTEM-ON' } }
                         else { if ($row.IsSystemPolicy) { 'SYSTEM-OFF' } else { 'NON-SYSTEM-OFF' } })
        }
        return [pscustomobject]@{States=$states;ToolSha=$pin.SHA256;Rows=@($parsed.Policies).Count}
    } finally {
        if (-not $retired) { [Console]::WriteLine('H4_CITOOL state=HOLD retirement=UNASSESSED no_successor=YES') }
        $out.Dispose(); $err.Dispose(); $p.Dispose()
    }
}
function SecurityEnum($Object,[string]$Name) {
    $r=$Object.CimInstanceProperties[$Name]
    Require ($null -ne $r -and $r.CimType.ToString() -ceq 'UInt32' -and $r.Value -is [uint32] -and $r.Value -in @(0,1,2))
    return $r.Value
}
function ReadArm64Security([string]$Role) {
    [Console]::WriteLine("H4_SECURITY_GATE role=$Role check=client")
    $os=One (CimCmdlets\Get-CimInstance -ClassName Win32_OperatingSystem)
    Require ($os.ProductType -eq 1 -and [string]$os.BuildNumber -cmatch '\A[0-9]{5,6}\z' -and
             [uint32]$os.BuildNumber -ge 22000 -and [string]$os.Version -cmatch '\A10\.0\.[0-9]{5,6}\z')
    [Console]::WriteLine("H4_SECURITY_GATE role=$Role check=sac-registry")
    $sac=ReadPolicyDword 'SYSTEM\CurrentControlSet\Control\CI\Policy' 'VerifiedAndReputablePolicyState' 2
    [Console]::WriteLine("H4_SECURITY_GATE role=$Role check=secure-boot-registry")
    $secureBoot=ReadPolicyDword 'SYSTEM\CurrentControlSet\Control\SecureBoot\State' 'UEFISecureBootEnabled' 1
    [Console]::WriteLine("H4_SECURITY_GATE role=$Role check=deviceguard-cim")
    $dg=One (CimCmdlets\Get-CimInstance -Namespace 'root\Microsoft\Windows\DeviceGuard' -ClassName Win32_DeviceGuard)
    [Console]::WriteLine("H4_SECURITY_GATE role=$Role check=vbs-enum")
    $vbs=SecurityEnum $dg 'VirtualizationBasedSecurityStatus'
    [Console]::WriteLine("H4_SECURITY_GATE role=$Role check=kernel-ci-enum")
    $kernel=SecurityEnum $dg 'CodeIntegrityPolicyEnforcementStatus'
    [Console]::WriteLine("H4_SECURITY_GATE role=$Role check=user-ci-enum")
    $user=SecurityEnum $dg 'UsermodeCodeIntegrityPolicyEnforcementStatus'
    [Console]::WriteLine("H4_SECURITY_GATE role=$Role check=hvci-running-services")
    $service=$dg.CimInstanceProperties['SecurityServicesRunning']
    Require ($null -ne $service -and $service.CimType.ToString() -ceq 'UInt32Array' -and $null -ne $service.Value)
    $running=@($service.Value)
    Require ($running.Count -le 32 -and @($running | Where-Object { $_ -isnot [uint32] }).Count -eq 0)
    $services=(@($running | Sort-Object -Unique) -join ',')
    $hvci=if ($running -contains [uint32]2) { 'YES' } else { 'NO' }
    [Console]::WriteLine("H4_SECURITY_GATE role=$Role check=active-citool-scope")
    $ci=ReadCiTool 'C:\Windows\System32\CiTool.exe'
    $active=@($ci.States | Where-Object { $_ -in @('SYSTEM-ON','NON-SYSTEM-ON') }).Count
    $mode=if ($sac -ceq '1' -and $ci.States[0] -ceq 'SYSTEM-ON' -and $active -eq 1) { 'ENFORCED' }
          elseif ($sac -ceq '2' -and $ci.States[1] -ceq 'SYSTEM-ON' -and $active -eq 1) { 'EVALUATION' }
          elseif ($sac -ceq '0' -and $active -eq 0) { 'OFF' }
          else { 'UNASSESSED' }
    [Console]::WriteLine("H4_SECURITY role=$Role os_build=$($os.BuildNumber) client=YES runner=ARM64 sac_registry=$sac sac_mode=$mode sac_enforcement=$($ci.States[0]) sac_evaluation=$($ci.States[1]) sac_audit=$($ci.States[2]) sac_noisg_audit=$($ci.States[3]) vbs=$vbs hvci_running=$hvci kernel_ci=$kernel user_ci=$user secure_boot_registry=$secureBoot ci_rows=$($ci.Rows) security_change=NO")
    return "$($os.BuildNumber)|$sac|$mode|$($ci.States -join ',')|$vbs|$hvci|$kernel|$user|$secureBoot|$services|$($ci.Rows)|$($ci.ToolSha)"
}
# Bounded read-only signing classification for the already installed stock
# package. No new supplier, certificate acquisition, installer, catalog database
# change, signature override or claim of membership/WHCP/Store eligibility.
function C3CatalogStamp($Info,[uint64]$Maximum) {
    $Info.Refresh()
    # Numeric sparse/virtual/recall values also cover older framework
    # FileAttributes enums without assuming named members exist.
    $forbidden = [uint32]([IO.FileAttributes]::ReparsePoint -bor [IO.FileAttributes]::Directory -bor
        [IO.FileAttributes]::Offline -bor [IO.FileAttributes]::Device -bor
        [IO.FileAttributes]::Compressed -bor [IO.FileAttributes]::Encrypted)
    $forbidden = $forbidden -bor 0x200 -bor 0x10000 -bor 0x40000 -bor 0x400000
    Require ($Info.Exists -and $Info.Length -gt 0 -and $Info.Length -le $Maximum -and
             -not ([uint32]$Info.Attributes -band $forbidden))
    return "$($Info.Length)|$($Info.CreationTimeUtc.Ticks)|$($Info.LastWriteTimeUtc.Ticks)|$([int]$Info.Attributes)"
}
function C3CatalogDigest($Role) {
    Require ($Role.Stream.CanRead -and $Role.Stream.CanSeek -and $Role.Stream.Length -eq $Role.Bytes)
    $Role.Stream.Position = 0
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $digest = [BitConverter]::ToString($sha.ComputeHash($Role.Stream)).Replace('-','').ToLowerInvariant() }
    finally { $sha.Dispose() }
    Require ($Role.Stream.Position -eq $Role.Bytes -and $Role.Stream.Length -eq $Role.Bytes -and
             (C3CatalogStamp $Role.Info $Role.Maximum) -ceq $Role.Stamp)
    return $digest
}
function C3OpenCatalogRole([string]$Path,[uint64]$Maximum) {
    OrdinaryDirectory ([IO.Path]::GetDirectoryName($Path))
    Require ([IO.Path]::GetFullPath($Path) -ieq $Path)
    $info = [IO.FileInfo]::new($Path)
    $stamp = C3CatalogStamp $info $Maximum
    $stream = [IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        $role = [pscustomobject]@{Path=$Path;Info=$info;Stream=$stream;Bytes=[uint64]$info.Length;
                                  Maximum=$Maximum;Stamp=$stamp;SHA256=''}
        $role.SHA256 = C3CatalogDigest $role
        return $role
    } catch {
        $stream.Dispose()
        throw
    }
}
function C3ExactCatalogInf($Role) {
    Require ($Role.Bytes -le 65536)
    $bytes = New-Object byte[] ([int]$Role.Bytes)
    $Role.Stream.Position = 0
    $total = 0
    while ($total -lt $bytes.Length) {
        $n = $Role.Stream.Read($bytes,$total,$bytes.Length-$total)
        Require ($n -gt 0 -and $n -le $bytes.Length-$total)
        $total += $n
    }
    Require ($Role.Stream.ReadByte() -eq -1 -and $Role.Stream.Position -eq $Role.Bytes -and
             (HashBytes $bytes) -ceq $Role.SHA256)
    if ($bytes.Length -ge 2 -and $bytes[0] -eq 255 -and $bytes[1] -eq 254) {
        $text = [Text.UnicodeEncoding]::new($false,$true,$true).GetString($bytes,2,$bytes.Length-2)
    } elseif ($bytes.Length -ge 3 -and $bytes[0] -eq 239 -and $bytes[1] -eq 187 -and $bytes[2] -eq 191) {
        $text = [Text.UTF8Encoding]::new($false,$true).GetString($bytes,3,$bytes.Length-3)
    } else {
        $text = [Text.UTF8Encoding]::new($false,$true).GetString($bytes)
    }
    # Exact tagged stock INF: [Version] CatalogFile = %DriverName%.cat
    # and [Strings] DriverName = "dokan2". A stamped exact literal is also
    # admissible. No other token substitution, continuation or INF evaluation.
    Require ($text.IndexOf([char]0) -eq -1)
    $lines = [regex]::Split($text,'\r\n|\r|\n')
    Require ($lines.Length -gt 0 -and $lines.Length -le 4096)
    $section = ''
    $versionCount = 0
    $stringsCount = 0
    $catalogCount = 0
    $driverNameCount = 0
    foreach ($row in $lines) {
        # Refuse physical line continuations entirely; never interpret a
        # following targeted line as a distinct directive after a join.
        Require ($row.Length -le 2048 -and $row -cnotmatch '\\[ \t]*(?:;[^\r\n]*)?\z')
        if ($row -cmatch '\A[ \t]*\[') {
            Require ($row -cnotmatch '[^\x09\x20-\x7e]')
            $name = [regex]::Match($row,'\A[ \t]*\[([A-Za-z0-9_.-]{1,128})\][ \t]*(?:;[^\r\n]*)?\z')
            Require ($name.Success)
            $section = $name.Groups[1].Value
            if ($section -ieq 'Version') { $versionCount++ }
            if ($section -ieq 'Strings') { $stringsCount++ }
        } elseif ($row -imatch '\A[ \t]*CatalogFile(?:\.[A-Za-z0-9_.-]+)?[ \t]*=') {
            $catalogCount++
            Require ($row -cnotmatch '[^\x09\x20-\x7e]' -and $section -ieq 'Version' -and
                     $row -imatch '\A[ \t]*CatalogFile[ \t]*=[ \t]*(?:dokan2\.cat|%DriverName%\.cat)[ \t]*(?:;[^\r\n]*)?\z')
        } elseif ($row -imatch '\A[ \t]*DriverName[ \t]*=') {
            $driverNameCount++
            Require ($row -cnotmatch '[^\x09\x20-\x7e]' -and $section -ieq 'Strings' -and
                     $row -imatch '\A[ \t]*DriverName[ \t]*=[ \t]*(?:dokan2|"dokan2")[ \t]*(?:;[^\r\n]*)?\z')
        }
    }
    Require ($versionCount -eq 1 -and $stringsCount -eq 1 -and $catalogCount -eq 1 -and $driverNameCount -eq 1)
}
function C3CatalogSignature($Role) {
    $signature = One (Microsoft.PowerShell.Security\Get-AuthenticodeSignature -LiteralPath $Role.Path)
    Require ($signature.Status.ToString() -ceq 'Valid' -and $null -ne $signature.SignerCertificate)
    $kind = $signature.SignatureType.ToString()
    Require ($kind -cin @('Authenticode','Catalog'))
    $der = $signature.SignerCertificate.RawData
    Require ($null -ne $der -and $der.Length -gt 0 -and $der.Length -le 65536)
    return [pscustomobject]@{Kind=$kind;Leaf=(HashBytes $der);Certificate=$signature.SignerCertificate}
}
function C3ObserveStockCatalog([string]$Sdk,[string]$InstalledSys,$InstalledPin) {
    # Optional evidence only. Existing normal signed driver trust and all
    # provider/build/retirement gates remain separately mandatory.
    $unassessed = 'H10_C3_DOKAN_CAT state=UNASSESSED class=UNASSESSED membership=UNASSESSED whcp=UNASSESSED store=UNASSESSED'
    $line = $unassessed
    $held = @()
    try {
        Require ($Sdk -ceq 'C:\Program Files\Dokan\DokanLibrary-2.3.1' -and
                 $InstalledSys -ceq 'C:\Windows\System32\drivers\dokan2.sys')
        $driver = [IO.Path]::Combine($Sdk,'driver')
        $held += C3OpenCatalogRole ([IO.Path]::Combine($driver,'dokan2.cat')) 16MB
        $held += C3OpenCatalogRole ([IO.Path]::Combine($driver,'dokan2.sys')) 16MB
        $held += C3OpenCatalogRole ([IO.Path]::Combine($driver,'dokan.inf')) 64KB
        $held += C3OpenCatalogRole $InstalledSys 16MB
        Require ($held.Count -eq 4 -and $held[1].Bytes -eq $held[3].Bytes -and
                 $held[1].SHA256 -ceq $held[3].SHA256 -and $held[3].Bytes -eq $InstalledPin.Bytes -and
                 $held[3].SHA256 -ceq $InstalledPin.SHA256 -and $held[3].Stamp -ceq $InstalledPin.Stamp)
        C3ExactCatalogInf $held[2]
        $cat = C3CatalogSignature $held[0]
        $sys = C3CatalogSignature $held[3]
        Require ($cat.Certificate.Extensions.Count -gt 0 -and $cat.Certificate.Extensions.Count -le 64)
        $extensions = @($cat.Certificate.Extensions | Where-Object {$_.Oid.Value -ceq '2.5.29.37'})
        Require ($extensions.Count -eq 1 -and $extensions[0].RawData.Length -gt 0 -and
                 $extensions[0].RawData.Length -le 8192)
        $eku = [Security.Cryptography.X509Certificates.X509EnhancedKeyUsageExtension]::new($extensions[0],$extensions[0].Critical)
        Require ($eku.EnhancedKeyUsages.Count -gt 0 -and $eku.EnhancedKeyUsages.Count -le 32)
        $oids = @()
        foreach ($usage in $eku.EnhancedKeyUsages) {
            $oid = $usage.Value
            Require ($oid.Length -le 128 -and $oid -cmatch '\A[0-9]+(?:\.[0-9]+)+\z' -and $oid -cnotin $oids)
            $oids += $oid
        }
        $base = '1.3.6.1.4.1.311.10.3.5' -cin $oids
        $attested = '1.3.6.1.4.1.311.10.3.5.1' -cin $oids
        $class = if ($base -and $attested) {'ATTESTATION_INDICATOR'} elseif ($base -and -not $attested) {'NON_ATTESTATION_INDICATOR'} else {'UNASSESSED'}
        $baseName = if ($base) {'YES'} else {'NO'}
        $attestedName = if ($attested) {'YES'} else {'NO'}
        $sameLeaf = if ($cat.Leaf -ceq $sys.Leaf) {'YES'} else {'NO'}
        foreach ($role in $held) {
            OrdinaryDirectory ([IO.Path]::GetDirectoryName($role.Path))
            Require ((C3CatalogDigest $role) -ceq $role.SHA256)
        }
        $line = "H10_C3_DOKAN_CAT state=OBSERVED catalog_bytes=$($held[0].Bytes) catalog_sha256=$($held[0].SHA256)" +
            " inf_bytes=$($held[2].Bytes) inf_sha256=$($held[2].SHA256) sdk_sys_bytes=$($held[1].Bytes) sdk_sys_sha256=$($held[1].SHA256)" +
            " installed_sys_match=YES inf_catalog_exact=YES cat_status=Valid cat_signature_type=$($cat.Kind) sys_signature_type=$($sys.Kind)" +
            " cat_leaf_sha256=$($cat.Leaf) sys_leaf_sha256=$($sys.Leaf) same_leaf=$sameLeaf eku_count=$($oids.Count) eku_base=$baseName" +
            " eku_attested=$attestedName class=$class membership=UNASSESSED whcp=UNASSESSED store=UNASSESSED"
    } catch {
        $line = $unassessed
    } finally {
        # All files were read-only and the only close is explicit. Never
        # retry a failed close; this does not authorize or modify a provider.
        foreach ($role in $held) {
            try { $role.Stream.Dispose() } catch { $line = $unassessed }
        }
    }
    [Console]::WriteLine($line)
}

function DownloadStock([string]$Path) {
    # The only direct installer acquisition, fixed official asset and whole
    # publisher API digest. TLS trust stays ordinary; no certificate override.
    Add-Type -AssemblyName System.Net.Http
    $handler = [Net.Http.HttpClientHandler]::new()
    $handler.AllowAutoRedirect = $false
    $client = [Net.Http.HttpClient]::new($handler)
    $client.MaxResponseContentBufferSize = 5128192
    $client.Timeout = [TimeSpan]::FromSeconds(90)
    $client.DefaultRequestHeaders.UserAgent.ParseAdd('FlitzFS-Hosted-H3-ARM64/1')
    $cancel = [Threading.CancellationTokenSource]::new([TimeSpan]::FromSeconds(90))
    $response = $null
    try {
        $uri = [Uri]'https://github.com/dokan-dev/dokany/releases/download/v2.3.1.1000/Dokan_ARM64.msi'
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
                 ($null -eq $response.Content.Headers.ContentLength -or $response.Content.Headers.ContentLength -eq 5128192))
        $bodyStream = $response.Content.ReadAsStreamAsync().GetAwaiter().GetResult()
        try {
            $output = [IO.FileStream]::new($Path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None,65536,[IO.FileOptions]::WriteThrough)
            try {
                $buffer = New-Object byte[] 65536
                $total = 0
                while ($total -lt 5128192) {
                    $count = [Math]::Min($buffer.Length,5128192-$total)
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
    $pin = PinRegular $Path 5128192
    Require ($pin.Bytes -eq 5128192 -and $pin.SHA256 -ceq 'f812a5bf11c15bc3910a1f0f53830ff771ceb3c80458f10686b0f45b0db91d2e')
    RequireSigned $Path 'official-arm64-msi'
    $repeat = PinRegular $Path 5128192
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

# One direct authored fixture at a time. Both streams are bounded before
# append, naturally retired process + both EOF are required; unknown never
# authorises kill, retry, another fixture or a stock/carrier detach.
$script:heldC3Process = $null
function InvokeC3([string]$Exe,[string]$Role,[string[]]$Arguments,[int]$Seconds) {
    Require ($null -eq $script:heldC3Process -and (
        ($Role -ceq 'controls' -and $Seconds -eq 120 -and $Arguments.Count -eq 1 -and
         $Arguments[0] -ceq '--h10-stage-c3-controls') -or
        ($Role -ceq 'stock-guest' -and $Seconds -eq 120 -and $Arguments.Count -eq 6 -and
         $Arguments[0] -ceq '--h10-c3-stock-guest-id') -or
        ($Role -ceq 'bridge' -and $Seconds -eq 900 -and $Arguments.Count -eq 8 -and
         $Arguments[0] -ceq '--h10-stage-c3' -and $Arguments[7] -ceq 'U')))
    $pin = PinRegular $Exe 64MB
    $quoted = @()
    foreach ($arg in $Arguments) {
        Require ($arg.Length -gt 0 -and $arg.Length -le 255 -and $arg -cnotmatch '["\x00-\x1f]')
        # Windows CRT argument quoting: double only an existing trailing
        # run of backslashes before the closing double quote.
        $quoted += '"' + [regex]::Replace($arg,'(\\+)$','$1$1') + '"'
    }
    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $Exe
    $start.Arguments = $quoted -join ' '
    $start.WorkingDirectory = [IO.Path]::GetDirectoryName($Exe)
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.StandardOutputEncoding = [Text.UTF8Encoding]::new($false,$true)
    $start.StandardErrorEncoding = [Text.UTF8Encoding]::new($false,$true)
    $process = [Diagnostics.Process]::new()
    $process.StartInfo = $start
    $known = $false
    $clock = [Diagnostics.Stopwatch]::StartNew()
    try {
        Require ($process.Start())
        $heldHandle = $process.Handle
        $heldId = $process.Id
        $heldBirth = $process.StartTime.ToUniversalTime().Ticks
        Require ($heldHandle -ne [IntPtr]::Zero -and $heldId -gt 0 -and $heldBirth -gt 0)
        $outBuffer = New-Object char[] 1024
        $errBuffer = New-Object char[] 1024
        $outText = [Text.StringBuilder]::new()
        $errText = [Text.StringBuilder]::new()
        $outWait = $process.StandardOutput.ReadAsync($outBuffer,0,$outBuffer.Length)
        $errWait = $process.StandardError.ReadAsync($errBuffer,0,$errBuffer.Length)
        while ($clock.Elapsed.TotalSeconds -lt $Seconds) {
            if ($null -ne $outWait -and $outWait.IsCompleted) {
                $n = ($outWait.GetAwaiter()).GetResult()
                Require ($n -ge 0 -and $n -le $outBuffer.Length -and $n -le 8192-$outText.Length)
                if ($n -eq 0) { $outWait = $null }
                else {
                    $null = $outText.Append($outBuffer,0,$n)
                    $outWait = $process.StandardOutput.ReadAsync($outBuffer,0,$outBuffer.Length)
                }
            }
            if ($null -ne $errWait -and $errWait.IsCompleted) {
                $n = ($errWait.GetAwaiter()).GetResult()
                Require ($n -ge 0 -and $n -le $errBuffer.Length -and $n -le 8192-$errText.Length)
                if ($n -eq 0) { $errWait = $null }
                else {
                    $null = $errText.Append($errBuffer,0,$n)
                    $errWait = $process.StandardError.ReadAsync($errBuffer,0,$errBuffer.Length)
                }
            }
            if ($null -eq $outWait -and $null -eq $errWait -and $process.WaitForExit(0)) {
                Require ($process.Id -eq $heldId -and $process.Handle -eq $heldHandle -and
                         $process.StartTime.ToUniversalTime().Ticks -eq $heldBirth)
                $known=$true
                break
            }
            [Threading.Thread]::Sleep(20)
        }
        Require ($known -and $clock.Elapsed.TotalSeconds -lt $Seconds)
        $exitCode = $process.ExitCode
        $out = $outText.ToString()
        $err = $errText.ToString()
        Require ($out -cnotmatch '[^\x0a\x0d\x20-\x7e]' -and $err -cnotmatch '[^\x0a\x0d\x20-\x7e]')
        $repeat = PinRegular $Exe 64MB
        Require ($repeat.Bytes -eq $pin.Bytes -and $repeat.SHA256 -ceq $pin.SHA256)
        [Console]::WriteLine("H10_C3_DIRECT role=$Role rc=$exitCode stdout_chars=$($out.Length) stderr_chars=$($err.Length) dual_eof=YES retired=YES")
        if ($exitCode -ne 0) {
            if ($out -cmatch '\AH10_B2_CHILD_HOLD phase=(before-ready|after-stop) natural_exit=[0-9]{1,10}\r\n\z') {
                [Console]::WriteLine($out.TrimEnd([char[]]@(13,10)))
            }
            if ($err -cmatch '\AFLITZ_H10_STAGE_B2 state=HOLD phase=[a-z-]{1,64} retirement=UNKNOWN\r\n\z') {
                [Console]::WriteLine($err.TrimEnd([char[]]@(13,10)))
            }
        }
        return [pscustomobject]@{Exit=$exitCode;Out=$out;Err=$err}
    } finally {
        if ($known) { $process.Dispose() }
        else {
            $script:heldC3Process = $process
            [Console]::WriteLine("H10_C3_DIRECT role=$Role state=HOLD retirement=UNKNOWN successor=NO")
        }
    }
}
function VerifyC3Base([string]$Row,[string]$SeedHash) {
    Require ($Row -cmatch '\AFLITZ_H10_STAGE_B2 [^\r\n]{1,3000}\r\n\z')
    $parts = $Row.TrimEnd([char[]]@(13,10)).Split(' ')
    $expectedKeys = @('state','synthetic_only','seed_retained','seed_bytes','seed_read_calls','seed_read_bytes',
        'inherited','share_conflict','provider_alias_refusal','trace_rights_denials','natural_worker_exit',
        'local_drive','drive_type','exact_volume','exact_guest','parent_reads','patch_at','patch_bytes',
        'parent_write_calls','parent_flush','letter_removed','independent_root_absence','native_retired','provider_retired','carrier_closed',
        'bridge_parent_closed','known_backing_closes','observed_checkpoint','independent_cold','trace_rows',
        'audit_rows','ready_rows','stop_rows','nonempty_writes','sequence_delta','generation_delta',
        'named_before','named_after','named_final','lower_before','lower_after','lower_final','cleanup','close',
        'union_intervals','changed_bytes','init_raw_bytes','final_raw_bytes','cold_read_calls','cold_read_bytes',
        'cold_native_reads','cold_pieces','free_export','export_writes','export_native_writes','export_pieces',
        'export_guest_reads','export_readonly_attach_retired','trace_sha256','seed_sha256','final_raw_blake3',
        'final_logical_blake3','export_sha256','guest_sha256','backing_delete','provider','mount','product','physical','retail')
    Require ($parts.Count -eq $expectedKeys.Count+1 -and $parts[0] -ceq 'FLITZ_H10_STAGE_B2')
    $v = @{}
    for ($i=0; $i -lt $expectedKeys.Count; $i++) {
        $word = [regex]::Match($parts[$i+1],'\A([a-z0-9_]+)=([A-Za-z0-9_]+)\z')
        Require ($word.Success -and $word.Groups[1].Value -ceq $expectedKeys[$i] -and
                 -not $v.ContainsKey($expectedKeys[$i]))
        $v[$expectedKeys[$i]]=$word.Groups[2].Value
    }
    $fixed = @{
        state='PASS'; synthetic_only='YES'; seed_retained='YES'; seed_bytes='67109376';
        seed_read_calls='390'; seed_read_bytes='402656256'; inherited='9'; share_conflict='1';
        provider_alias_refusal='1'; trace_rights_denials='3'; natural_worker_exit='0';
        local_drive='U'; drive_type='FIXED'; exact_volume='YES'; exact_guest='YES'; parent_reads='36';
        patch_at='65520'; patch_bytes='4096'; parent_write_calls='1'; parent_flush='1';
        letter_removed='YES'; independent_root_absence='YES'; native_retired='YES'; provider_retired='YES'; carrier_closed='YES';
        bridge_parent_closed='YES'; known_backing_closes='5'; observed_checkpoint='EXACT'; independent_cold='YES';
        cold_pieces='65'; free_export='YES'; export_writes='65'; export_native_writes='1025';
        export_pieces='65'; export_guest_reads='18'; export_readonly_attach_retired='YES';
        seed_sha256=$SeedHash; guest_sha256='192ec98fe8e76f0e128709bbc7c3241db4b8c8af8a01c5a6dbd8e93c7241d350';
        backing_delete='NO'; provider='STOCK_DOKAN'; mount='LOCAL'; product='NO'; physical='UNASSESSED'; retail='UNASSESSED'
    }
    foreach ($key in $fixed.Keys) { Require ($v[$key] -ceq $fixed[$key]) }
    foreach ($key in @('trace_sha256','seed_sha256','final_raw_blake3','final_logical_blake3','export_sha256','guest_sha256')) {
        Require ($v[$key] -cmatch '\A[0-9a-f]{64}\z' -and $v[$key] -cnotmatch '\A0{64}\z')
    }
    $numeric = @('trace_rows','audit_rows','ready_rows','stop_rows','nonempty_writes','sequence_delta','generation_delta',
        'named_before','named_after','named_final','lower_before','lower_after','lower_final','cleanup','close',
        'union_intervals','changed_bytes','init_raw_bytes','final_raw_bytes','cold_read_calls','cold_read_bytes','cold_native_reads')
    foreach ($key in $numeric) {
        Require ($v[$key] -cmatch '\A(0|[1-9][0-9]{0,9})\z')
        $v[$key]=[uint64]$v[$key]
    }
    Require ($v.trace_rows -gt 0 -and $v.trace_rows -le 8192 -and $v.audit_rows -gt 0 -and $v.audit_rows -le 256 -and
        $v.ready_rows -lt $v.stop_rows -and $v.stop_rows -le $v.trace_rows -and
        $v.nonempty_writes -gt 0 -and $v.nonempty_writes -le $v.trace_rows -and
        $v.sequence_delta -eq $v.nonempty_writes -and $v.generation_delta -eq 2*$v.nonempty_writes -and
        $v.named_before -lt $v.named_after -and $v.named_after -le $v.named_final -and
        $v.lower_before -lt $v.lower_after -and $v.lower_after -le $v.lower_final -and
        $v.cleanup -gt 0 -and $v.cleanup -eq $v.close -and $v.close -le $v.audit_rows -and
        $v.union_intervals -gt 0 -and $v.union_intervals -le $v.nonempty_writes -and
        $v.changed_bytes -gt 0 -and $v.changed_bytes -le 67108864 -and
        $v.init_raw_bytes -gt 0 -and $v.init_raw_bytes -le 128MB -and
        $v.final_raw_bytes -gt 0 -and $v.final_raw_bytes -le 128MB -and
        $v.cold_read_calls -gt 0 -and $v.cold_read_calls -le 65536 -and
        $v.cold_read_bytes -ge $v.final_raw_bytes -and $v.cold_read_bytes -le 768MB -and
        $v.cold_native_reads -gt 0 -and $v.cold_native_reads -le 65536)
    [Console]::WriteLine($Row.TrimEnd([char[]]@(13,10)))
}
try {
    Require ($QualificationSuite -ceq 'c3' -and
             $env:FLITZ_P0_SUITE -ceq $QualificationSuite -and
             $ExpectedHead -cmatch '\A[a-f0-9]{40}\z' -and $env:FLITZ_PUBLIC_REPO -ceq 'false' -and
             $env:GITHUB_ACTIONS -ceq 'true' -and $env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzFS' -and
             $env:GITHUB_EVENT_NAME -ceq 'push' -and $env:GITHUB_ACTOR -ceq 'strmt7' -and
             $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7' -and $env:GITHUB_REF -ceq 'refs/heads/main' -and
             $env:GITHUB_SHA -ceq $ExpectedHead -and $env:GITHUB_WORKFLOW_SHA -ceq $ExpectedHead -and
             $env:GITHUB_WORKFLOW_REF -ceq 'strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml@refs/heads/main' -and
             $env:GITHUB_RUN_ATTEMPT -ceq '1' -and $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and
             $env:RUNNER_OS -ceq 'Windows' -and $env:RUNNER_ARCH -ceq 'ARM64' -and $env:PROCESSOR_ARCHITECTURE -ceq 'ARM64' -and
             [Environment]::Is64BitProcess -and $PSVersionTable.PSVersion.Major -eq 5 -and $env:windir -ieq 'C:\Windows')
    [Console]::WriteLine('H10_C3_PUSH_CONTEXT state=PASS arch=ARM64 owner=YES attempt=1 immutable_head=YES')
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
    $phase = 'security-before-stock-install'
    $securityBefore = ReadArm64Security 'before'
    $phase = 'owned-file'
    OrdinaryDirectory $env:RUNNER_TEMP
    $work = [IO.Path]::Combine($env:RUNNER_TEMP, 'flitz-p0-h10-c3-arm64-' + [Guid]::NewGuid().ToString('N'))
    Require (-not [IO.Directory]::Exists($work) -and -not [IO.File]::Exists($work))
    $null = [IO.Directory]::CreateDirectory($work)
    OrdinaryDirectory $work
    $root = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot,'..\..'))
    OrdinaryDirectory $root
    Require ($root -ieq [IO.Path]::Combine($env:GITHUB_WORKSPACE,'p0-h10-local-bridge-stage-c3-arm64'))
    $sdk = 'C:\Program Files\Dokan\DokanLibrary-2.3.1'
    $driverPath = 'C:\Windows\System32\drivers\dokan2.sys'
    $dllPath = 'C:\Windows\System32\dokan2.dll'
    $phase = 'absent-stock-provider'
    Require (-not (Test-Path -LiteralPath 'HKLM:\SYSTEM\CurrentControlSet\Services\Dokan2') -and
             -not (Test-Path -LiteralPath $driverPath) -and -not (Test-Path -LiteralPath $dllPath) -and
             -not (Test-Path -LiteralPath $sdk))
    $phase = 'official-publisher-acquisition'
    $msi = [IO.Path]::Combine($work,'Dokan_ARM64.msi')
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
        Require ($heldMsi.Length -eq 5128192)
        $sha = [Security.Cryptography.SHA256]::Create()
        try {
            $heldSha = [BitConverter]::ToString($sha.ComputeHash($heldMsi)).Replace('-','').ToLowerInvariant()
            Require ($heldSha -ceq 'f812a5bf11c15bc3910a1f0f53830ff771ceb3c80458f10686b0f45b0db91d2e')
            RequireSigned $msi 'held-official-arm64-msi'
            $install = Start-Process -FilePath $msiexec -ArgumentList $arguments -Wait -PassThru
            Require ($install.HasExited)
            [Console]::WriteLine("H2_MSI_EXIT rc=$($install.ExitCode)")
            Require ($install.ExitCode -eq 0)
            $install.Dispose()
            $heldMsi.Position = 0
            $again = [BitConverter]::ToString($sha.ComputeHash($heldMsi)).Replace('-','').ToLowerInvariant()
            Require ($again -ceq $heldSha -and $heldMsi.Position -eq 5128192 -and $heldMsi.Length -eq 5128192)
        } finally { $sha.Dispose() }
    } finally { $heldMsi.Dispose() }
    $msiPin = PinRegular $msi 5128192
    Require ($msiPin.Bytes -eq 5128192 -and $msiPin.SHA256 -ceq 'f812a5bf11c15bc3910a1f0f53830ff771ceb3c80458f10686b0f45b0db91d2e')
    Require ((PinRegular $msiexec (16*1024*1024)).SHA256 -ceq $stock.SHA256)
    $phase = 'installed-stock-trust'
    OrdinaryDirectory $sdk
    StockDriver
    $driverPin = InstalledRole $driverPath 'dokan2-sys' $true
    $dllPin = InstalledRole $dllPath 'dokan2-dll' $true
    $sdkDllPin = InstalledRole ([IO.Path]::Combine($sdk,'dokan2.dll')) 'sdk-dokan2-dll' $true
    Require ($dllPin.SHA256 -ceq $sdkDllPin.SHA256)
    RequireArm64Pe $driverPath 'dokan2-sys' $driverPin (16*1024*1024)
    RequireArm64Pe $dllPath 'dokan2-dll' $dllPin (16*1024*1024)
    RequireArm64Pe ([IO.Path]::Combine($sdk,'dokan2.dll')) 'sdk-dokan2-dll' $sdkDllPin (16*1024*1024)
    $libPath = [IO.Path]::Combine($sdk,'lib\dokan2.lib')
    $libPin = InstalledRole $libPath 'dokan2-import-lib' $false
    RequireArm64ImportLib $libPath $libPin
    $headerRoot = [IO.Path]::Combine($sdk,'include\dokan')
    $dokanhPin = RequireHeader ([IO.Path]::Combine($headerRoot,'dokan.h')) 'dokan-h' 49971 '986dad86d25a422089f430d7976d914a3c8babb04e0c5bd041e9544c26f8322e' 51108 'b7b107aeaacd11f79b100964e095c9a4efb598d88309cf806654e46251cea207'
    $fileinfohPin = RequireHeader ([IO.Path]::Combine($headerRoot,'fileinfo.h')) 'fileinfo-h' 48412 'c463ca2e97804865ddef3397d30a9d36e74853cef47dae0e123ab47d2471b7a1' 49771 '33f7e30c2e276d6a129571cbb4ad312739f0fe1e218561fbefca6a45b44a2b39'
    $publichPin = RequireHeader ([IO.Path]::Combine($headerRoot,'public.h')) 'public-h' 17678 'd8485c7600947a396500a0d847ccf44d65ca831e3c63c1f92c724da36bf90895' 18204 '8beb5b40c4980c171798c025a9df1d1bb64786fc2a02ce4d8fc94720dace37c1'
    [Console]::WriteLine('H4_STOCK_INSTALL state=PASS package=ARM64-2.3.1.1000 service=Running ordinary_trust=YES security_change=NO')
    C3ObserveStockCatalog $sdk $driverPath $driverPin
    $phase = 'security-after-stock-install'
    Require ((ReadArm64Security 'after-install') -ceq $securityBefore)
    $phase = 'build-current-first-party'
    $env:FLITZFS_DOKAN_SDK = $sdk
    Set-Location -LiteralPath $root
    $cmakeExe = $env:FLITZFS_CMAKE_ARM64_EXE
    $cmakeSha = $env:FLITZFS_CMAKE_ARM64_SHA256
    Require ($cmakeSha -cmatch '\A[0-9a-f]{64}\z' -and
             $cmakeExe.StartsWith([IO.Path]::Combine($env:RUNNER_TEMP,'flitzfs-tool-cmake-arm64-'),[StringComparison]::OrdinalIgnoreCase) -and
             $cmakeExe.EndsWith('\unpacked\cmake-4.5.2-windows-arm64\bin\cmake.exe',[StringComparison]::OrdinalIgnoreCase))
    $cmakePin = PinRegular $cmakeExe (128*1024*1024)
    Require ($cmakePin.SHA256 -ceq $cmakeSha)
    RequireArm64Pe $cmakeExe 'cmake' $cmakePin (128*1024*1024)
    $buildScript = [IO.Path]::Combine($root,'tools\ci\build_windows_h10_local_bridge_stage_c3.ps1')
    & $buildScript -ExpectedHead $ExpectedHead -CMakeExe $cmakeExe -CMakeSha256 $cmakeSha -StageRoot $work
    Require ($LASTEXITCODE -eq 0)
    $exe = [IO.Path]::Combine($work,'c3-build\Release\flitzfs_h10_local_bridge_stage_c3_fixture.exe')
    $exePin = PinRegular $exe (64*1024*1024)
    RequireArm64Pe $exe 'first-party-guest-fixture' $exePin (64*1024*1024)
    Require (-not (Test-Path -LiteralPath ([IO.Path]::Combine([IO.Path]::GetDirectoryName($exe),'dokan2.dll'))))
    StockDriver
    Require ((PinRegular $driverPath (16*1024*1024)).SHA256 -ceq $driverPin.SHA256 -and
             (PinRegular $dllPath (16*1024*1024)).SHA256 -ceq $dllPin.SHA256 -and
             (PinRegular $libPath (16*1024*1024)).SHA256 -ceq $libPin.SHA256)
    [Console]::WriteLine("H2_BUILD state=PASS bytes=$($exePin.Bytes) sha256=$($exePin.SHA256)")
    $phase = 'c3-authored-controls'
    $controls = InvokeC3 $exe 'controls' @('--h10-stage-c3-controls') 120
    Require ($controls.Exit -eq 0 -and $controls.Err -ceq '' -and
        $controls.Out -ceq "FLITZ_H10_B2_CONTROLS state=PASS envelope_refusals=15 terminal_refusals=25 early_occupancy=3 trace_refusals=64 trace_union=3 guest_sha_kat=2 synthetic_only=YES provider=NO mount=NO`r`nFLITZ_H10_C3_CONTROLS state=PASS roots=23 malformed_roots=9 path_refusals=7 wire_refusals=3 owner_refusals=4 synthetic_only=YES provider=NO mount=NO`r`n")
    [Console]::WriteLine($controls.Out.TrimEnd([char[]]@(13,10)))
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
    Require ($expectedHash -ceq 'c27a75ae66ef459af67471efbd282509a66e217ac0915943aad3e491eec8f480')
    $phase = 'stock-guest-identity'
    $nativeTransferred = $true
    $diskText = ([uint32]$disk.Number).ToString([Globalization.CultureInfo]::InvariantCulture)
    $offsetText = $offset.ToString([Globalization.CultureInfo]::InvariantCulture)
    $lengthText = $length.ToString([Globalization.CultureInfo]::InvariantCulture)
    $probe = InvokeC3 $exe 'stock-guest' @('--h10-c3-stock-guest-id',$work,$volumePath,$diskText,$offsetText,$lengthText) 120
    $proof = [regex]::Match($probe.Out,'\AFLITZ_H10_B2_STOCK_GUEST state=PASS synthetic_identity=([0-9a-f]{48}) bytes=69633 sha256=c27a75ae66ef459af67471efbd282509a66e217ac0915943aad3e491eec8f480 read_calls=18 closed=YES\r\n\z')
    Require ($probe.Exit -eq 0 -and $probe.Err -ceq '' -and $proof.Success)
    $guestId = $proof.Groups[1].Value
    Require ($guestId.Substring(0,16) -cnotmatch '\A0{16}\z' -and $guestId.Substring(16) -cnotmatch '\A0{32}\z')
    [Console]::WriteLine($probe.Out.TrimEnd([char[]]@(13,10)))
    # The stock probe has known retirement. Keep the existing custody
    # latch set before the sole explicit stock detach: no finally retry
    # after an ambiguous detach, hash or later native outcome.
    $nativeTransferred = $true
    $phase = 'detach-cold'
    DetachExact
    $durableHash = HashDetached
    Require ($durableHash -cne $initialHash)
    $phase = 'native-compressed-carrier'
    Require ($volumePath -match '\A\\\\\?\\Volume\{[0-9a-fA-F-]{36}\}\\\z')
    $env:FLITZ_H2_SEED_SHA256 = $durableHash
    $guid = ([Guid]$identifier).ToString('B')
    $nativeTransferred = $true
    $bridge = InvokeC3 $exe 'bridge' @('--h10-stage-c3',$work,$volumePath,$guid,$offsetText,$lengthText,$guestId,'U') 900
    Require ($bridge.Exit -eq 0 -and $bridge.Err -ceq '')
    $bridgeLines = [regex]::Match($bridge.Out,'\A(FLITZ_H10_STAGE_B2 [^\r\n]{1,3000}\r\n)(FLITZ_H10_STAGE_C3 [^\r\n]{1,1000}\r\n)\z')
    Require ($bridgeLines.Success -and
        $bridgeLines.Groups[2].Value -ceq "FLITZ_H10_STAGE_C3 state=PASS synthetic_only=YES existing_healthy=YES creator_backing_closed=YES reopen_existing=YES reopen_no_create=YES reopen_share0=YES reopened_new_object=YES pre_read_identity=EXACT raw_logical_match=YES selected_root=U wire_root=EXACT backing_root_distinct=YES stage_root_distinct=YES local_drive=FIXED exact_guid=YES own_removal=YES independent_absence=YES known_backing_closes=5 cold=YES free_export=YES retired=YES product=NO owner_data=NO physical=UNASSESSED retail=UNASSESSED`r`n")
    VerifyC3Base $bridgeLines.Groups[1].Value $durableHash
    [Console]::WriteLine($bridgeLines.Groups[2].Value.TrimEnd([char[]]@(13,10)))
    $retainedSeed = PinRegular $vhdPath 128MB
    Require ($retainedSeed.Bytes -eq ($virtualBytes+512) -and $retainedSeed.SHA256 -ceq $durableHash -and
             (HashDetached) -ceq $durableHash)
    [Console]::WriteLine("H10_C3_STOCK_SEED_OUTER state=PASS bytes=$($retainedSeed.Bytes) sha256=$($retainedSeed.SHA256) retained=YES delete=NO")
    Require ((PinRegular $exe (64*1024*1024)).SHA256 -ceq $exePin.SHA256 -and
             (PinRegular $driverPath (16*1024*1024)).SHA256 -ceq $driverPin.SHA256 -and
             (PinRegular $dllPath (16*1024*1024)).SHA256 -ceq $dllPin.SHA256 -and
             (PinRegular $libPath (16*1024*1024)).SHA256 -ceq $libPin.SHA256)
    $phase = 'security-after-native-fixture'
    Require ((ReadArm64Security 'after-native') -ceq $securityBefore)
    $phase = 'complete'
} catch {
    $failure = $phase
    $failureCode = $_.Exception.HResult
} finally {
    # Before native lifetime transfer, retire only our already identified stock
    # seed. After transfer the native actor owns its exact handles; never
    # attempt an alternate detach of an unknown carrier or old host disk.
    if (-not $nativeTransferred -and $null -ne $identifier -and $null -ne $vhdPath) {
        try { DetachExact } catch { if ($null -eq $failure) { $failure = 'retirement' } }
    }
}
if ($null -ne $failure -or $phase -cne 'complete') {
    [Console]::WriteLine("FLITZ_H10_${suiteTag}_OUTER state=HOLD stage=$failure hresult=$failureCode")
    exit 78
}
[Console]::WriteLine("FLITZ_H10_${suiteTag}_OUTER state=PASS source=EXACT normal_stock=YES retained_seed=YES no_owner_host=YES client_arm64=YES security_observed_unchanged=YES retail=UNASSESSED")

#requires -Version 7.0
#requires -PSEdition Core
# P0 first hosted metadata-only cohort. No compiler, child, WMI, iSCSI
# provider call, service change, signature-chain retrieval, or file write.
# The separate reviewed workflow must bind exact source bytes and public
# default-main identity. This script does not authenticate that workflow.
param([string] $ExpectedHead)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$WarningPreference = 'Stop'
$phase = 'entry'
$ordinal = -1
function Need([bool] $Ok) {
    if (-not $Ok) { throw [System.InvalidOperationException]::new('metadata-hold') }
}
function SameText([string] $A, [string] $B) {
    return [string]::Equals($A, $B, [System.StringComparison]::Ordinal)
}
function SamePath([string] $A, [string] $B) {
    return [string]::Equals($A, $B, [System.StringComparison]::OrdinalIgnoreCase)
}
function SafeName([string] $Text, [string] $Pattern) {
    return [regex]::IsMatch($Text, $Pattern, [System.Text.RegularExpressions.RegexOptions]::CultureInvariant)
}
function RequireOrdinaryPath([string] $Path) {
    Need ($Path.StartsWith('C:\', [System.StringComparison]::OrdinalIgnoreCase))
    Need (SamePath ([IO.Path]::GetFullPath($Path)) $Path)
    $info = [IO.FileInfo]::new($Path)
    $info.Refresh()
    Need ($info.Exists -and (($info.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) -and
          (($info.Attributes -band [IO.FileAttributes]::Directory) -eq 0))
    $parent = $info.Directory
    $levels = 0
    while ($null -ne $parent) {
        $parent.Refresh()
        Need ($parent.Exists -and (($parent.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0))
        $levels++
        Need ($levels -le 24)
        $parent = $parent.Parent
    }
    return $info
}
function FileStamp([IO.FileInfo] $Info) {
    $Info.Refresh()
    Need $Info.Exists
    return ('{0}|{1}|{2}|{3}' -f $Info.Length, [int]$Info.Attributes,
            $Info.CreationTimeUtc.Ticks, $Info.LastWriteTimeUtc.Ticks)
}
function AclText([System.Security.AccessControl.FileSecurity] $Acl) {
    $sections = [System.Security.AccessControl.AccessControlSections]::Owner -bor
        [System.Security.AccessControl.AccessControlSections]::Group -bor
        [System.Security.AccessControl.AccessControlSections]::Access
    $value = $Acl.GetSecurityDescriptorSddlForm($sections)
    Need ($value.Length -gt 0 -and $value.Length -le 65536)
    return $value
}
function OwnerClass([System.Security.AccessControl.FileSecurity] $Acl) {
    $sid = $Acl.GetOwner([System.Security.Principal.SecurityIdentifier]).Value
    switch -CaseSensitive ($sid) {
        'S-1-5-18' { return 'SYSTEM' }
        'S-1-5-32-544' { return 'ADMINISTRATORS' }
        'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464' { return 'TRUSTEDINSTALLER' }
        default { return 'OTHER_UNASSESSED' }
    }
}
function ReadRole([string] $Name, [string] $Path, [bool] $Versioned, [bool] $SmallAscii) {
    Need (SafeName $Name '\A[a-z][a-z0-9-]{0,40}\z')
    $info = RequireOrdinaryPath $Path
    $before = FileStamp $info
    $limit = if ($SmallAscii) { 4096L } else { 67108864L }
    Need ($info.Length -gt 0 -and $info.Length -le $limit)
    $stream = [IO.FileStream]::new($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read,
                                  [IO.FileShare]::Read, 65536, [IO.FileOptions]::SequentialScan)
    try {
        $extent = $stream.Length
        Need ($extent -eq $info.Length -and $extent -le $limit)
        $acl = [IO.FileSystemAclExtensions]::GetAccessControl($stream)
        $aclBefore = AclText $acl
        $owner = OwnerClass $acl
        $digest = [Convert]::ToHexString([System.Security.Cryptography.SHA256]::HashData($stream)).ToLowerInvariant()
        Need ($stream.Position -eq $extent -and $stream.Length -eq $extent -and
              (SafeName $digest '\A[a-f0-9]{64}\z'))
        $version = 'NA'
        if ($Versioned) {
            $fv = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
            $parts = @($fv.FileMajorPart, $fv.FileMinorPart, $fv.FileBuildPart, $fv.FilePrivatePart)
            foreach ($part in $parts) { Need ($part -is [int] -and $part -ge 0 -and $part -le 65535) }
            $version = $parts -join '.'
        }
        $small = ''
        if ($SmallAscii) {
            $stream.Position = 0
            $buf = [byte[]]::new([int]$extent)
            $stream.ReadExactly($buf)
            Need ($stream.Position -eq $extent -and $stream.ReadByte() -eq -1)
            foreach ($v in $buf) { Need ($v -le 127) }
            Need (SameText ([Convert]::ToHexString([System.Security.Cryptography.SHA256]::HashData($buf)).ToLowerInvariant()) $digest)
            $small = [Text.Encoding]::ASCII.GetString($buf)
        }
        Need (SameText (AclText ([IO.FileSystemAclExtensions]::GetAccessControl($stream))) $aclBefore)
        $now = RequireOrdinaryPath $Path
        Need (SameText (FileStamp $now) $before)
        $sections = [System.Security.AccessControl.AccessControlSections]::Owner -bor
            [System.Security.AccessControl.AccessControlSections]::Group -bor
            [System.Security.AccessControl.AccessControlSections]::Access
        Need (SameText (AclText ([IO.FileSystemAclExtensions]::GetAccessControl($now, $sections))) $aclBefore)
        return [pscustomobject]@{
            Name=$Name; Path=$Path; Bytes=$extent; Sha=$digest; Version=$version; Owner=$owner
            Stamp=$before; PrivateAcl=$aclBefore; Small=$small
        }
    } finally { $stream.Dispose() }
}
function SameRole($A, $B) {
    return (SameText $A.Name $B.Name) -and (SamePath $A.Path $B.Path) -and
        ($A.Bytes -eq $B.Bytes) -and (SameText $A.Sha $B.Sha) -and
        (SameText $A.Version $B.Version) -and (SameText $A.Owner $B.Owner) -and
        (SameText $A.Stamp $B.Stamp) -and (SameText $A.PrivateAcl $B.PrivateAcl) -and
        (SameText $A.Small $B.Small)
}
function ReadServiceMetadata {
    # Ordinary named local SCM query. Does not launch or control the service.
    $service = [System.ServiceProcess.ServiceController]::new('MSiSCSI')
    try {
        Need (SamePath $service.ServiceName 'MSiSCSI')
        $status = [int]$service.Status
        $start = [int]$service.StartType
        Need ($status -ge 1 -and $status -le 7 -and $start -ge 0 -and $start -le 4)
        return ('{0}|{1}' -f $status, $start)
    } finally { $service.Dispose() }
}
function ReadRegistryMetadata {
    $base = [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine,
        [Microsoft.Win32.RegistryView]::Registry64)
    try {
        $kits = $base.OpenSubKey('SOFTWARE\Microsoft\Windows Kits\Installed Roots', $false)
        Need ($null -ne $kits)
        try {
            $root = $kits.GetValue('KitsRoot10', $null,
                [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
            Need ($root -is [string] -and (SamePath ($root.TrimEnd('\')) 'C:\Program Files (x86)\Windows Kits\10'))
        } finally { $kits.Dispose() }
        $nt = $base.OpenSubKey('SOFTWARE\Microsoft\Windows NT\CurrentVersion', $false)
        Need ($null -ne $nt)
        try {
            $build = $nt.GetValue('CurrentBuildNumber', $null)
            $ubr = $nt.GetValue('UBR', $null)
            $inst = $nt.GetValue('InstallationType', $null)
            Need (($build -is [string]) -and (SameText $build '26100') -and
                ($ubr -is [int]) -and $ubr -ge 0 -and $ubr -le 999999 -and
                ($inst -is [string]) -and (SameText $inst 'Server'))
            Need ([Environment]::OSVersion.Version.Build -eq 26100)
            return ('{0}|{1}|{2}|{3}' -f $root.TrimEnd('\'), $build, $ubr, $inst)
        } finally { $nt.Dispose() }
    } finally { $base.Dispose() }
}
try {
    Need ($args.Count -eq 0 -and (SafeName $ExpectedHead '\A[a-f0-9]{40}\z'))
    Need ($IsWindows -and [Environment]::Is64BitProcess -and
          [System.Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture -eq
            [System.Runtime.InteropServices.Architecture]::X64)
    Need ((SameText $env:GITHUB_REPOSITORY 'strmt7/FlitzFS') -and
          (SameText $env:GITHUB_EVENT_NAME 'workflow_dispatch') -and
          (SameText $env:GITHUB_REF 'refs/heads/main') -and
          (SameText $env:GITHUB_SHA $ExpectedHead) -and (SameText $env:GITHUB_WORKFLOW_SHA $ExpectedHead) -and
          (SameText $env:GITHUB_RUN_ATTEMPT '1') -and
          (SameText $env:RUNNER_ENVIRONMENT 'github-hosted') -and
          (SameText $env:RUNNER_OS 'Windows') -and (SameText $env:RUNNER_ARCH 'X64'))
    $image = $env:ImageOS
    $imageVersion = $env:ImageVersion
    Need (SafeName $imageVersion '\A[0-9]{8}\.[0-9]{1,6}\.[0-9]{1,6}\z')
    $candidate = ''
    switch -CaseSensitive ($image) {
        'win25' { $candidate = 'C:\Program Files\Microsoft Visual Studio\2022\Enterprise' }
        'win25-vs2026' { $candidate = 'C:\Program Files\Microsoft Visual Studio\18\Enterprise' }
        default { Need $false }
    }
    $psroot = 'C:\Program Files\PowerShell\7'
    Need ((SamePath $PSHOME $psroot) -and (SamePath $env:SystemRoot 'C:\Windows'))
    $self = [Diagnostics.Process]::GetCurrentProcess()
    try { Need (SamePath $self.MainModule.FileName ($psroot+'\pwsh.exe')) } finally { $self.Dispose() }
    $psv = $PSVersionTable.PSVersion
    Need ($psv.Major -eq 7 -and $psv.Minor -ge 6 -and $psv.Patch -ge 0)
    $phase = 'registry'
    $registry = ReadRegistryMetadata
    $phase = 'service'
    $serviceBefore = ReadServiceMetadata
    $phase = 'toolset-candidate'
    $defaultFile = $candidate+'\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt'
    $default = ReadRole 'vs-toolset-default' $defaultFile $false $true
    Need (SafeName $default.Small '\A14\.[0-9]{1,3}\.[0-9]{1,6}(\r?\n)?\z')
    $toolset = $default.Small.TrimEnd([char[]]@([char]13,[char]10))
    $bin = $candidate+'\VC\Tools\MSVC\'+$toolset+'\bin\Hostx64\x64'
    $sdk = 'C:\Program Files (x86)\Windows Kits\10'
    $um = $sdk+'\Include\10.0.26100.0\um'
    $libs = $sdk+'\Lib\10.0.26100.0\um\x64'
    # This is a fixed advertised candidate, not a registered VS instance.
    # No vswhere/VC env/developer shell is executed; distinct future actor.
    $paths = [ordered]@{
        'ps-exe'=$psroot+'\pwsh.exe'; 'ps-dll'=$psroot+'\pwsh.dll'
        'ps-automation'=$psroot+'\System.Management.Automation.dll'; 'ps-coreclr'=$psroot+'\coreclr.dll'
        'win-iscsidsc'='C:\Windows\System32\iscsidsc.dll'
        'win-advapi32'='C:\Windows\System32\advapi32.dll'
        'win-ws2-32'='C:\Windows\System32\ws2_32.dll'
        'win-svc-host'='C:\Windows\System32\svchost.exe'
        'win-msiscsi-driver-candidate'='C:\Windows\System32\drivers\msiscsi.sys'
        'sdk-iscsidsc-h'=$um+'\iscsidsc.h'; 'sdk-winbase-h'=$um+'\winbase.h'
        'sdk-winsock2-h'=$um+'\winsock2.h'; 'sdk-ws2tcpip-h'=$um+'\ws2tcpip.h'
        'sdk-iscsidsc-lib'=$libs+'\Iscsidsc.Lib'; 'sdk-advapi32-lib'=$libs+'\Advapi32.Lib'
        'sdk-ws2-32-lib'=$libs+'\Ws2_32.Lib'
        'vswhere'='C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
        'vs-cl'=$bin+'\cl.exe'; 'vs-c1xx'=$bin+'\c1xx.dll'
        'vs-c2'=$bin+'\c2.dll'; 'vs-link'=$bin+'\link.exe'
        'vs-vcvarsall'=$candidate+'\VC\Auxiliary\Build\vcvarsall.bat'
    }
    Need ($paths.Count -eq 22)
    $phase = 'file-metadata'
    $rows = [System.Collections.Generic.List[object]]::new()
    $rows.Add($default)
    $total = [long]$default.Bytes
    $ordinal = 0
    foreach ($entry in $paths.GetEnumerator()) {
        $ordinal++
        $pe = SafeName ([IO.Path]::GetExtension($entry.Value).ToLowerInvariant()) '\A\.(exe|dll|sys)\z'
        $row = ReadRole $entry.Key $entry.Value $pe $false
        Need ($row.Bytes -le 268435456L-$total)
        $total += $row.Bytes
        $rows.Add($row)
    }
    Need ($rows.Count -eq 23)
    $phase = 'repeat-metadata'
    $ordinal = -1
    foreach ($row in $rows) {
        $ordinal++
        $small = SameText $row.Name 'vs-toolset-default'
        $pe = SafeName ([IO.Path]::GetExtension($row.Path).ToLowerInvariant()) '\A\.(exe|dll|sys)\z'
        Need (SameRole $row (ReadRole $row.Name $row.Path $pe $small))
    }
    Need ((SameText (ReadRegistryMetadata) $registry) -and
          (SameText (ReadServiceMetadata) $serviceBefore) -and
          (SameText $env:ImageOS $image) -and (SameText $env:ImageVersion $imageVersion))
    $phase = 'observation'
    # No absolute paths, private SID/ACL/host/process identity, or raw source.
    # File digests here are fixed stock publisher/SDK candidate role metadata.
    $registryFields = $registry.Split('|')
    $serviceFields = $serviceBefore.Split('|')
    $serviceStatus = [int]$serviceFields[0]
    $serviceStart = [int]$serviceFields[1]
    $next = if ($serviceStatus -eq 4) { 'HOLD_OTHER_PREREQUISITES' } else { 'HOLD_SERVICE_NOT_RUNNING' }
    [Console]::WriteLine(('P0_METADATA_R1 image={0} image_version={1} build=26100 ubr={2} powershell={3}.{4}.{5} sdk_candidate=10.0.26100.0 msvc_candidate={6} service_status={7} service_start={8}' -f
        $image,$imageVersion,$registryFields[2],$psv.Major,$psv.Minor,$psv.Patch,$toolset,$serviceStatus,$serviceStart))
    foreach ($row in $rows) {
        [Console]::WriteLine(('P0_METADATA_ROLE role={0} bytes={1} sha256={2} file_version={3} owner_class={4} acl_observed=YES signature=UNASSESSED' -f
            $row.Name,$row.Bytes,$row.Sha,$row.Version,$row.Owner))
    }
    [Console]::WriteLine(('P0_METADATA_R1 state=OBSERVED_METADATA_ONLY roles=23 bytes={0} repeated_equal=YES next={1} vs_registration=UNASSESSED signature=UNASSESSED hba=UNASSESSED native=NO provider=NO compiler=NO service_change=NO' -f $total,$next))
    exit 0
} catch {
    [Console]::WriteLine(('P0_METADATA_R1 state=HOLD phase={0} role_index={1} native=NO provider=NO compiler=NO service_change=NO' -f $phase,$ordinal))
    exit 78
}

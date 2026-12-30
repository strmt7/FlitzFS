# Original protected Windows no-child gateway R0 test-only compile qualification; distinct new17 Phase A; no product execution, link, token or GO claim.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$script:utf8=[Text.UTF8Encoding]::new($false,$true)
function Require([bool]$good,[string]$reason){if(-not $good){throw $reason}}
function Sha([byte[]]$bytes){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()}
function Path-MarkRaw([string]$path,[bool]$directory){
    $f=Get-Item -LiteralPath $path -ErrorAction Stop
    Require ($f.PSIsContainer -eq $directory -and ([long]$f.Attributes -band 0x455640L) -eq 0) 'PATH_CLASS'
    Require ([string]::Equals($f.FullName,$path,[StringComparison]::OrdinalIgnoreCase)) 'PATH_NAME'
    if($directory){return [pscustomobject]@{bytes=0L;created=$f.CreationTimeUtc.Ticks;write=0L;attrs=[long]$f.Attributes}}
    [pscustomobject]@{bytes=[long]$f.Length;created=$f.CreationTimeUtc.Ticks;write=$f.LastWriteTimeUtc.Ticks;attrs=[long]$f.Attributes}
}
function Same-Mark($a,$b){
    $a.bytes-eq$b.bytes -and $a.created-eq$b.created -and $a.write-eq$b.write -and $a.attrs-eq$b.attrs
}
function Fixed-LexicalPath([string]$path){
    Require ($path.Length-ge3 -and $path.Length-le240 -and
             $path-cmatch'\A[A-Za-z]:\\(?:[A-Za-z0-9._+() -]+\\)*[A-Za-z0-9._+() -]*\z') 'PATH_LEXICAL'
    foreach($part in $path.Substring(3).Split('\')){
        if($part-ceq''){Require ($path.Length-eq3) 'PATH_COMPONENT';continue}
        Require ($part-cne'.' -and $part-cne'..' -and -not $part.EndsWith('.') -and -not $part.EndsWith(' ')) 'PATH_COMPONENT'
        $stem=$part.Split('.')[0].TrimEnd(' ')
        Require ($stem-inotmatch'\A(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])\z') 'PATH_DOS_DEVICE'
    }
    $p=[IO.Path]::GetFullPath($path)
    Require ([string]::Equals($p,$path,[StringComparison]::OrdinalIgnoreCase)) 'PATH_LEXICAL'
    return $p
}
function Dir-Chain([string]$path){
    $p=Fixed-LexicalPath $path
    $names=[Collections.Generic.List[string]]::new()
    $rootFound=$false
    # Discover only lexical parent names first. No filesystem observation
    # precedes validation of the root and every ancestor in root-to-leaf order.
    for($i=0;$i-lt32;$i++){
        $names.Add($p)
        $parent=[IO.Directory]::GetParent($p)
        if($null-eq$parent){
            Require ($p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
            $rootFound=$true;break
        }
        $p=Fixed-LexicalPath $parent.FullName
    }
    Require $rootFound 'DIRECTORY_CAP'
    $all=[Collections.Generic.List[object]]::new()
    for($i=$names.Count-1;$i-ge0;$i--){
        $name=$names[$i]
        $all.Add([pscustomobject]@{path=$name;mark=(Path-MarkRaw $name $true)})
    }
    return ,$all.ToArray()
}
function Path-Mark([string]$path,[bool]$directory){
    $p=Fixed-LexicalPath $path
    $parent=[IO.Directory]::GetParent($p)
    if($null-ne$parent){
        $null=Dir-Chain $parent.FullName
    }else{
        Require ($directory -and $p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
    }
    # The leaf is observed only after the closed root-to-parent walk.
    return Path-MarkRaw $p $directory
}
function Repeat-Chains($chains){
    $previous=$null
    foreach($r in $chains){
        $p=Fixed-LexicalPath $r.path
        $parent=[IO.Directory]::GetParent($p)
        if($null-eq$parent){
            Require ($p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
        }else{
            Require ($null-ne$previous -and
                     [string]::Equals($previous,$parent.FullName,[StringComparison]::OrdinalIgnoreCase)) 'DIRECTORY_ORDER'
        }
        Require (Same-Mark $r.mark (Path-MarkRaw $p $true)) 'DIRECTORY_REPEAT'
        $previous=$p
    }
}

$script:held=[Collections.Generic.List[object]]::new()
$script:owned=[Collections.Generic.List[object]]::new()
$script:paths=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$script:modeProfile=[pscustomobject]@{finalHeld=25;hashes=128;firstCap=68949510L;weightedCap=328074384L}
$script:openKnown=$true;$script:auxClosed=$true;$script:localRetired=$true;$script:eventClose=$true
$script:closeAttempted=$false;$script:closed=$false;$script:namedMarksRepeated=$false
$script:hashes=0;$script:hashBytes=0L;$script:firstBytes=0L
$script:ordinal=0;$script:directCount=0;$script:directBytes=0L;$script:unknownDirect=$false
# Fixed single direct custody slot and all capture state before Start.
$script:directSlots=[Collections.Generic.List[object]]::new(1)
for($slotIndex=0;$slotIndex-lt1;$slotIndex++){
    $capture=@(
      [pscustomobject]@{stream=$null;buffer=[byte[]]::new(1048577);limit=1048576;used=0;eof=$false;task=$null}
      [pscustomobject]@{stream=$null;buffer=[byte[]]::new(65537);limit=65536;used=0;eof=$false;task=$null}
    )
    $script:directSlots.Add([pscustomobject]@{ordinal=$slotIndex;used=$false;start=$null;process=$null;watch=[Diagnostics.Stopwatch]::new();startAttempted=$false;stdoutReader=$null;stderrReader=$null;states=$capture;exitKnown=$false;stdoutCloseAttempted=$false;stdoutClosed=$false;stderrCloseAttempted=$false;stderrClosed=$false;processCloseAttempted=$false;processClosed=$false;knownClose=$false})
}
$script:auxOwner=[pscustomobject]@{kind='NONE';owner=$null;bytes=$null;acquireAttempted=$false;disposeAttempted=$false;ownerClosed=$false;clearAttempted=$false;arrayCleared=$false}
$script:auxJsonKnown=0;$script:auxEnumKnown=0
$script:digestOwner=[pscustomobject]@{bytes=$null;hash=$null;bufferKnown=$false;hashAttempted=$false;hashKnown=$false;clearAttempted=$false;disposeAttempted=$false}
$script:digestKnown=0
$script:buildWatch=[Diagnostics.Stopwatch]::StartNew()
$script:phase='ENTRY'
# Pure closed phase observation; only fixed internal JSON/enumerator owners use this slot.
function Get-P1AuxState([string]$kind,[bool]$hasOwner,[bool]$hasBytes,[bool]$acquire,[bool]$disposeAttempted,[bool]$ownerClosed,[bool]$clearAttempted,[bool]$arrayCleared){
    if($kind-ceq'NONE' -and -not$hasOwner -and -not$hasBytes -and -not$acquire -and
       -not$disposeAttempted -and -not$ownerClosed -and -not$clearAttempted -and -not$arrayCleared){return 'IDLE'}
    if($hasOwner -and $acquire -and -not$disposeAttempted -and -not$ownerClosed -and -not$clearAttempted -and -not$arrayCleared -and
       (($kind-ceq'JSON' -and $hasBytes) -or ($kind-ceq'ENUM' -and -not$hasBytes))){return 'READY'}
    return 'HOLD'
}
function Get-P1AuxSlotState{
    $s=$script:auxOwner
    return (Get-P1AuxState $s.kind ($null-ne$s.owner) ($null-ne$s.bytes) $s.acquireAttempted $s.disposeAttempted $s.ownerClosed $s.clearAttempted $s.arrayCleared)
}
function Reserve-P1AuxOwner([string]$kind,[object]$bytes){
    Require ($script:auxClosed -and (Get-P1AuxSlotState)-ceq'IDLE' -and
             (($kind-ceq'JSON' -and $bytes-is[byte[]] -and $bytes.Length-ge1 -and $bytes.Length-le2097152 -and $script:auxJsonKnown-lt41) -or
              ($kind-ceq'ENUM' -and $null-eq$bytes -and $script:auxEnumKnown-lt3))) 'AUXILIARY_RETIRE'
    # Sticky unknown is set before any new managed acquisition attempt. A failed
    # acquisition retains its preallocated slot and borrowed JSON bytes.
    $script:auxClosed=$false
    $s=$script:auxOwner;$s.kind=$kind;$s.bytes=$bytes;$s.acquireAttempted=$true
}
function Complete-P1AuxOwner{
    $s=$script:auxOwner
    Require (-not$script:auxClosed -and (Get-P1AuxSlotState)-ceq'READY' -and $s.owner-is[IDisposable]) 'AUXILIARY_RETIRE'
    # Exactly one attempted Dispose; an exception unwinds with the owner and
    # JSON bytes still in the script slot. No clear, retry, or later close.
    $s.disposeAttempted=$true
    $s.owner.Dispose()
    $s.ownerClosed=$true;$s.owner=$null
    if($s.kind-ceq'JSON'){
        $s.clearAttempted=$true
        [Array]::Clear($s.bytes,0,$s.bytes.Length)
        $s.arrayCleared=$true;$s.bytes=$null;$script:auxJsonKnown+=1
    }else{$script:auxEnumKnown+=1}
    # Reuse only after the prior owner and any borrowed bytes are known retired.
    $s.kind='NONE';$s.acquireAttempted=$false;$s.disposeAttempted=$false;$s.ownerClosed=$false;$s.clearAttempted=$false;$s.arrayCleared=$false
    Require ((Get-P1AuxSlotState)-ceq'IDLE') 'AUXILIARY_RETIRE'
    $script:auxClosed=$true
}
function Test-P1AuxStateKat{
    # Fixed inert states only. No owner acquisition, Dispose, I/O or processes.
    $cases=@(
      'NONE|0000000|IDLE','JSON|1110000|READY','ENUM|1010000|READY',
      'JSON|0110000|HOLD','ENUM|0010000|HOLD','JSON|1111000|HOLD','ENUM|1011000|HOLD',
      'JSON|0111100|HOLD','JSON|0111110|HOLD','JSON|0011111|HOLD','ENUM|0011100|HOLD',
      'JSON|1010000|HOLD','ENUM|1110000|HOLD','JSON|1100000|HOLD','NONE|1000000|HOLD',
      'NONE|0001000|HOLD','OTHER|0000000|HOLD','JSON|1110100|HOLD','JSON|1110001|HOLD'
    )
    [int]$idle=0;[int]$ready=0;[int]$hold=0
    foreach($row in $cases){
        $q=$row.Split('|');$bits=$q[1]
        Require ($q.Count-eq3 -and $bits-cmatch'\A[01]{7}\z') 'AUX_OWNER_KAT'
        $state=Get-P1AuxState $q[0] ($bits[0]-eq[char]49) ($bits[1]-eq[char]49) ($bits[2]-eq[char]49) ($bits[3]-eq[char]49) ($bits[4]-eq[char]49) ($bits[5]-eq[char]49) ($bits[6]-eq[char]49)
        Require ($state-ceq$q[2]) 'AUX_OWNER_KAT'
        if($state-ceq'IDLE'){$idle+=1}elseif($state-ceq'READY'){$ready+=1}else{$hold+=1}
    }
    Require ($cases.Count-eq19 -and $idle-eq1 -and $ready-eq2 -and $hold-eq16 -and (Get-P1AuxSlotState)-ceq'IDLE' -and $script:auxClosed) 'AUX_OWNER_KAT'
    Write-Host 'FLITZ_P1_AUX_OWNER_STATE_SYNTHETIC idle=1 ready=2 refused=16 file_io=NO process=NO owner_acquire=NO'
}
function Test-P1DigestSlotIdle{
    $q=$script:digestOwner
    return ($null-eq$q.bytes -and $null-eq$q.hash -and -not$q.bufferKnown -and
            -not$q.hashAttempted -and -not$q.hashKnown -and -not$q.clearAttempted -and -not$q.disposeAttempted)
}
function Held-Digest($r){
    $stream=$r.stream;$extent=$r.mark.bytes
    Repeat-Chains $r.parents
    Require ($extent -gt 0 -and $extent -le $r.cap -and $stream.Length-eq$extent -and
             (Same-Mark $r.mark (Path-Mark $r.path $false))) 'HELD_GEOMETRY'
    Require ($script:hashes -lt $script:modeProfile.hashes -and $script:hashBytes -le ($script:modeProfile.weightedCap-$extent)) 'HASH_CAP'
    Require ($script:auxClosed -and (Test-P1DigestSlotIdle)) 'AUXILIARY_RETIRE'
    $script:hashes++;$script:hashBytes+=$extent
    $stream.Position=0;$slot=$script:digestOwner;$script:auxClosed=$false
    try{
        $slot.bytes=[byte[]]::new(65536)
        Require ($slot.bytes-is[byte[]] -and $slot.bytes.Length-eq65536) 'AUXILIARY_RETIRE'
        $slot.bufferKnown=$true;$slot.hashAttempted=$true
        $slot.hash=[Security.Cryptography.IncrementalHash]::CreateHash([Security.Cryptography.HashAlgorithmName]::SHA256)
        Require ($null-ne$slot.hash -and $slot.hash-is[IDisposable]) 'AUXILIARY_RETIRE'
        $slot.hashKnown=$true
        $left=$extent
        while($left -gt 0){
            Require ($script:buildWatch.ElapsedMilliseconds-lt300000) 'COMPILE_PROFILE_DEADLINE'
            $take=[int][Math]::Min($left,$slot.bytes.Length)
            $stream.ReadExactly($slot.bytes,0,$take);$slot.hash.AppendData($slot.bytes,0,$take);$left-=$take
        }
        Require ($stream.ReadByte()-eq -1 -and $stream.Length-eq$extent) 'HELD_EOF'
        $digest=[Convert]::ToHexString($slot.hash.GetHashAndReset()).ToLowerInvariant()
    }finally{
        # First unknown acquisition/clear/Dispose retains the exact slot and
        # fences all subsequent explicit owner retirement. No retry.
        if($slot.bufferKnown -and $slot.hashKnown){
            $slot.clearAttempted=$true
            [Array]::Clear($slot.bytes,0,$slot.bytes.Length);$slot.bytes=$null
            $slot.disposeAttempted=$true
            $slot.hash.Dispose();$slot.hash=$null
            $slot.bufferKnown=$false;$slot.hashAttempted=$false;$slot.hashKnown=$false
            $slot.clearAttempted=$false;$slot.disposeAttempted=$false
            Require (Test-P1DigestSlotIdle) 'AUXILIARY_RETIRE'
            $script:digestKnown+=1;$script:auxClosed=$true
        }
    }
    Require $script:auxClosed 'AUXILIARY_RETIRE'
    Repeat-Chains $r.parents
    Require (Same-Mark $r.mark (Path-Mark $r.path $false)) 'HELD_REPEAT_MARK'
    return $digest
}
function Open-Role([string]$role,[string]$path,[long]$cap,[long]$bytes=0,[string]$sha=''){
    Require ($script:held.Count -lt $script:modeProfile.finalHeld -and $cap -gt 0 -and $cap -le 67108864L) 'ROLE_CAP'
    $p=Fixed-LexicalPath $path
    $parent=[IO.Directory]::GetParent($p)
    Require ($null-ne$parent) 'ROLE_PARENT'
    $parents=Dir-Chain $parent.FullName
    $m=Path-Mark $path $false
    Require ($m.bytes -gt 0 -and $m.bytes -le $cap -and ($bytes -eq 0 -or $m.bytes -eq $bytes)) 'ROLE_EXTENT'
    $r=[pscustomobject]@{role=$role;path=$path;mark=$m;parents=$parents;cap=$cap;stream=$null;sha=''}
    Require ($script:firstBytes -le ($script:modeProfile.firstCap-$m.bytes) -and $script:paths.Add($path)) 'ROLE_AGGREGATE'
    $script:firstBytes+=$m.bytes
    $script:held.Add($r);$script:owned.Add($r)
    $script:openKnown=$false
    Repeat-Chains $r.parents
    Require (Same-Mark $r.mark (Path-Mark $r.path $false)) 'ROLE_PREOPEN_MARK'
    $r.stream=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    $script:openKnown=$true
    $r.sha=Held-Digest $r
    if($bytes -gt 0){Require ($r.sha -ceq $sha) 'ROLE_PIN'}
    return $r
}
function Repeat-Roles{
    foreach($r in $script:held){Require ((Held-Digest $r) -ceq $r.sha) 'ROLE_REPEAT'}
}
function Pe-X64($r,[string]$kind){
    $s=$r.stream;Require ($r.mark.bytes -ge 512) 'PE_EXTENT'
    $s.Position=0;$head=[byte[]]::new(64);$s.ReadExactly($head,0,64)
    Require ($head[0]-eq 77 -and $head[1]-eq 90) 'PE_MZ'
    $off=[BitConverter]::ToUInt32($head,60)
    Require ($off-ge64 -and $off-le4096 -and $off+26-le$r.mark.bytes) 'PE_OFFSET'
    $s.Position=$off;$p=[byte[]]::new(26);$s.ReadExactly($p,0,26)
    Require ([BitConverter]::ToUInt32($p,0)-eq 17744 -and [BitConverter]::ToUInt16($p,4)-eq 34404 -and
             [BitConverter]::ToUInt16($p,24)-eq 523) 'PE_X64'
    $dll=([BitConverter]::ToUInt16($p,22)-band 0x2000)-ne 0
    Require (($kind -ceq 'ANY') -or ($kind -ceq 'DLL' -and $dll) -or ($kind -ceq 'EXE' -and -not $dll)) 'PE_KIND'
}
function Test-FixedCompileVector($vector,[string[]]$includes,[string]$objectPath,[string]$dependencyPath,[string]$sourcePath){
    if($null-eq$vector -or $vector.GetType()-ne[string[]] -or $vector.Count-ne25 -or
       $null-eq$includes -or $includes.Count-ne5 -or
       [string]::IsNullOrEmpty($objectPath) -or [string]::IsNullOrEmpty($dependencyPath) -or [string]::IsNullOrEmpty($sourcePath)){return $false}
    $flags=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    for($i=0;$i-lt16;$i++){if($vector[$i]-cne$flags[$i]){return $false}}
    for($i=0;$i-lt5;$i++){
        if([string]::IsNullOrEmpty($includes[$i]) -or $vector[16+$i]-cne('/I'+$includes[$i])){return $false}
    }
    return ($vector[21]-ceq('/Fo'+$objectPath) -and $vector[22]-ceq'/sourceDependencies' -and
            $vector[23]-ceq$dependencyPath -and $vector[24]-ceq$sourcePath)
}
function Test-CompileVectorKat{
    # Authored inert strings only; no path access, compiler, process or candidate.
    $inc=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\ucrt','C:\Invented SDK\shared','C:\Invented SDK\um','D:\Fixture\src')
    $obj='D:\Fixture\out\cli.obj';$dep='D:\Fixture\out\cli.json';$src='D:\Fixture\clean_product\windows_file_cli.cpp'
    $valid=[string[]]@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE',
        '/IC:\Invented SDK\vc','/IC:\Invented SDK\ucrt','/IC:\Invented SDK\shared','/IC:\Invented SDK\um','/ID:\Fixture\src',
        '/FoD:\Fixture\out\cli.obj','/sourceDependencies','D:\Fixture\out\cli.json','D:\Fixture\clean_product\windows_file_cli.cpp')
    Require (Test-FixedCompileVector $valid $inc $obj $dep $src) 'DIRECT_VECTOR_KAT'
    $bad=[Collections.Generic.List[object]]::new()
    $bad.Add([string[]]($valid[0..20]+@(($valid[21..24]-join' '))))
    $bad.Add([string[]]($valid[0..23]))
    $wrong=$valid.Clone();$wrong[24]='D:\Fixture\wrong.cpp';$bad.Add($wrong)
    $wrong=$valid.Clone();$wrong[22]='/link';$bad.Add($wrong)
    $wrong=$valid.Clone();$wrong[21]='/FoD:\Fixture\out\wrong.obj';$bad.Add($wrong)
    $wrong=$valid.Clone();$wrong[16]='/IC:\Wrong';$bad.Add($wrong)
    $wrong=$valid.Clone();$wrong[6]='/W3';$bad.Add($wrong)
    $bad.Add([string[]]($valid+@('/link')))
    $wrong=$valid.Clone();$wrong[23]=$src;$wrong[24]=$dep;$bad.Add($wrong)
    $wrong=$valid.Clone();$wrong[23]=$src;$bad.Add($wrong)
    $untyped=[object[]]::new(25);[Array]::Copy($valid,$untyped,25);$bad.Add($untyped)
    Require ($bad.Count-eq11) 'DIRECT_VECTOR_KAT'
    foreach($row in $bad){Require (-not (Test-FixedCompileVector $row $inc $obj $dep $src)) 'DIRECT_VECTOR_KAT'}
    Write-Host 'FLITZ_P1_ARGV_SYNTHETIC positives=1 refused=11 intended_argc=25 collapsed_argc=22 paths=PRIVATE compiler=NO process=NO'
}
function Test-FixedBorrowNoChildVector($vector,[string[]]$includes,[string]$objectPath,[string]$dependencyPath,[string]$sourcePath,[int]$ordinal){
    if($ordinal-ne0 -or $null-eq$vector -or $vector.GetType()-ne[string[]] -or $vector.Count-ne28 -or
       $null-eq$includes -or $includes.Count-ne5 -or [string]::IsNullOrEmpty($includes[4]) -or
       [string]::IsNullOrEmpty($objectPath) -or [string]::IsNullOrEmpty($dependencyPath) -or [string]::IsNullOrEmpty($sourcePath)){return $false}
    $macros=@('/DFLITZ_P1_BORROW_NO_CHILD_TEST_ONLY=1','/DFLITZ_P1_BORROW_PARENT_TEST_ONLY=1','/DFLITZ_P1_PARENT_CAPTURE_TEST_ONLY=1')
    $sourceLeaf='\p1_ready_go_native_borrow_no_child_controller_compile_only.cpp'
    $objSuffix='\output\borrow-no-child.obj';$depSuffix='\output\borrow-no-child.json'
    if(-not ([string]::Equals($sourcePath,($includes[4]+$sourceLeaf),[StringComparison]::Ordinal)) -or
       -not ($includes[4].EndsWith('\clean_product',[StringComparison]::Ordinal)) -or
       -not ($objectPath.EndsWith($objSuffix,[StringComparison]::Ordinal)) -or
       -not ($dependencyPath.EndsWith($depSuffix,[StringComparison]::Ordinal))){return $false}
    $objRoot=$objectPath.Substring(0,$objectPath.Length-$objSuffix.Length)
    $depRoot=$dependencyPath.Substring(0,$dependencyPath.Length-$depSuffix.Length)
    if([string]::IsNullOrEmpty($objRoot) -or -not ([string]::Equals($objRoot,$depRoot,[StringComparison]::Ordinal))){return $false}
    for($i=0;$i-lt3;$i++){if(-not ([string]::Equals($vector[16+$i],$macros[$i],[StringComparison]::Ordinal))){return $false}}
    # Remove only the new exact role macros; preserve the qualified 25-entry grammar.
    $list=[Collections.Generic.List[string]]::new(25)
    for($i=0;$i-lt$vector.Count;$i++){if($i-lt16 -or $i-gt18){$list.Add($vector[$i])}}
    if(-not (Test-FixedCompileVector ($list.ToArray()) $includes $objectPath $dependencyPath $sourcePath)){return $false}
    # Exact ordinal recheck for the entire owned vector, independent of the legacy comparator.
    $flags=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    for($i=0;$i-lt16;$i++){if(-not ([string]::Equals($vector[$i],$flags[$i],[StringComparison]::Ordinal))){return $false}}
    for($i=0;$i-lt5;$i++){if(-not ([string]::Equals($vector[19+$i],('/I'+$includes[$i]),[StringComparison]::Ordinal))){return $false}}
    return ([string]::Equals($vector[24],('/Fo'+$objectPath),[StringComparison]::Ordinal) -and
            [string]::Equals($vector[25],'/sourceDependencies',[StringComparison]::Ordinal) -and
            [string]::Equals($vector[26],$dependencyPath,[StringComparison]::Ordinal) -and
            [string]::Equals($vector[27],$sourcePath,[StringComparison]::Ordinal))
}
function Test-BorrowNoChildVectorKat{
    # Authored inert strings only. No path, stock, process or file access.
    $inc=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\ucrt','C:\Invented SDK\shared','C:\Invented SDK\um','D:\Fixture\clean_product')
    $prefix=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    $macro=@('/DFLITZ_P1_BORROW_NO_CHILD_TEST_ONLY=1','/DFLITZ_P1_BORROW_PARENT_TEST_ONLY=1','/DFLITZ_P1_PARENT_CAPTURE_TEST_ONLY=1')
    $source='D:\Fixture\clean_product\p1_ready_go_native_borrow_no_child_controller_compile_only.cpp'
    $obj='D:\Fixture\output\borrow-no-child.obj';$dep='D:\Fixture\output\borrow-no-child.json'
    $vecList=[Collections.Generic.List[string]]::new(28)
    foreach($f in $prefix){$vecList.Add($f)}
    foreach($f in $macro){$vecList.Add($f)}
    foreach($f in $inc){$vecList.Add(('/I'+$f))}
    $vecList.Add(('/Fo'+$obj));$vecList.Add('/sourceDependencies');$vecList.Add($dep);$vecList.Add($source)
    $good=$vecList.ToArray()
    Require (Test-FixedBorrowNoChildVector $good $inc $obj $dep $source 0) 'DIRECT_BORROW_NO_CHILD_VECTOR_KAT'
    $bad=[Collections.Generic.List[object]]::new()
    foreach($i in 0,1,2){
        $q=16+$i
        $wrong=$good.Clone();$wrong[$q]=$macro[$i].ToLowerInvariant();$bad.Add($wrong)
        $wrong=$good.Clone();$wrong[$q]=$macro[$i].Replace('=1','=0');$bad.Add($wrong)
        $wrong=$good.Clone();$wrong[$q]=$macro[$i]+[char]0;$bad.Add($wrong)
        $wrong=$good.Clone();$wrong[$q]=$macro[$i]+[char]0x00ad;$bad.Add($wrong)
        $missing=[Collections.Generic.List[string]]::new(27)
        for($n=0;$n-lt$good.Count;$n++){if($n-ne$q){$missing.Add($good[$n])}}
        $bad.Add($missing.ToArray())
    }
    foreach($i in 16,17){$wrong=$good.Clone();$wrong[$i]=$good[$i+1];$wrong[$i+1]=$good[$i];$bad.Add($wrong)}
    foreach($pair in @(@(0,'/NOLOGO'),@(6,'/W3'),@(19,'/IC:\Wrong'),@(24,'/FoD:\Fixture\output\wrong.obj'),@(25,'/link'),@(26,'D:\Fixture\output\wrong.json'),@(27,'D:\Fixture\clean_product\wrong.cpp'))){
        $wrong=$good.Clone();$wrong[[int]$pair[0]]=[string]$pair[1];$bad.Add($wrong)
    }
    $bad.Add([string[]]($good+@('/link')))
    $bad.Add([string[]]($good[0..26]))
    $untyped=[object[]]::new(28);[Array]::Copy($good,$untyped,28);$bad.Add($untyped)
    Require ($bad.Count-eq27) 'DIRECT_BORROW_NO_CHILD_VECTOR_KAT'
    foreach($row in $bad){Require (-not(Test-FixedBorrowNoChildVector $row $inc $obj $dep $source 0)) 'DIRECT_BORROW_NO_CHILD_VECTOR_KAT'}
    $wrongSource='D:\Other\clean_product\p1_ready_go_native_borrow_no_child_controller_compile_only.cpp'
    $wrong=$good.Clone();$wrong[27]=$wrongSource
    Require (-not(Test-FixedBorrowNoChildVector $wrong $inc $obj $dep $wrongSource 0)) 'DIRECT_BORROW_NO_CHILD_VECTOR_KAT'
    $wrongObj='D:\Other\output\borrow-no-child.obj';$wrong=$good.Clone();$wrong[24]='/Fo'+$wrongObj
    Require (-not(Test-FixedBorrowNoChildVector $wrong $inc $wrongObj $dep $source 0)) 'DIRECT_BORROW_NO_CHILD_VECTOR_KAT'
    Require (-not(Test-FixedBorrowNoChildVector $good $inc $obj $dep $source 1)) 'DIRECT_BORROW_NO_CHILD_VECTOR_KAT'
    Require (-not(Test-FixedBorrowNoChildVector $good $inc $obj $dep $source -1)) 'DIRECT_BORROW_NO_CHILD_VECTOR_KAT'
    Write-Host 'FLITZ_P1_BORROW_NO_CHILD_ARGV_SYNTHETIC positives=1 refused=31 argc=28 exact_three_role_macros=YES process=NO compiler=NO candidate=NO'
}
function Test-FixedBorrowGatewayVector($vector,[string[]]$includes,[string]$objectPath,[string]$dependencyPath,[string]$sourcePath,[int]$ordinal){
    if($ordinal-ne0 -or $null-eq$vector -or $vector.GetType()-ne[string[]] -or $vector.Count-ne29 -or
       $null-eq$includes -or $includes.Count-ne5 -or [string]::IsNullOrEmpty($includes[4]) -or
       [string]::IsNullOrEmpty($objectPath) -or [string]::IsNullOrEmpty($dependencyPath) -or [string]::IsNullOrEmpty($sourcePath)){return $false}
    $macros=@('/DFLITZ_P1_BORROW_NO_CHILD_TEST_ONLY=1','/DFLITZ_P1_BORROW_PARENT_TEST_ONLY=1','/DFLITZ_P1_PARENT_CAPTURE_TEST_ONLY=1','/DFLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY=1')
    $sourceLeaf='\p1_ready_go_native_borrow_gateway_r0_compile_only.cpp'
    $objSuffix='\output\borrow-gateway.obj';$depSuffix='\output\borrow-gateway.json'
    if(-not ([string]::Equals($sourcePath,($includes[4]+$sourceLeaf),[StringComparison]::Ordinal)) -or
       -not ($includes[4].EndsWith('\clean_product',[StringComparison]::Ordinal)) -or
       -not ($objectPath.EndsWith($objSuffix,[StringComparison]::Ordinal)) -or
       -not ($dependencyPath.EndsWith($depSuffix,[StringComparison]::Ordinal))){return $false}
    $objRoot=$objectPath.Substring(0,$objectPath.Length-$objSuffix.Length)
    $depRoot=$dependencyPath.Substring(0,$dependencyPath.Length-$depSuffix.Length)
    if([string]::IsNullOrEmpty($objRoot) -or -not ([string]::Equals($objRoot,$depRoot,[StringComparison]::Ordinal))){return $false}
    for($i=0;$i-lt4;$i++){if(-not ([string]::Equals($vector[16+$i],$macros[$i],[StringComparison]::Ordinal))){return $false}}
    # Remove only the four exact gateway role macros; preserve the qualified 25-entry grammar.
    $list=[Collections.Generic.List[string]]::new(25)
    for($i=0;$i-lt$vector.Count;$i++){if($i-lt16 -or $i-gt19){$list.Add($vector[$i])}}
    if(-not (Test-FixedCompileVector ($list.ToArray()) $includes $objectPath $dependencyPath $sourcePath)){return $false}
    # Exact ordinal recheck for the entire owned vector, independent of the legacy comparator.
    $flags=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    for($i=0;$i-lt16;$i++){if(-not ([string]::Equals($vector[$i],$flags[$i],[StringComparison]::Ordinal))){return $false}}
    for($i=0;$i-lt5;$i++){if(-not ([string]::Equals($vector[20+$i],('/I'+$includes[$i]),[StringComparison]::Ordinal))){return $false}}
    return ([string]::Equals($vector[25],('/Fo'+$objectPath),[StringComparison]::Ordinal) -and
            [string]::Equals($vector[26],'/sourceDependencies',[StringComparison]::Ordinal) -and
            [string]::Equals($vector[27],$dependencyPath,[StringComparison]::Ordinal) -and
            [string]::Equals($vector[28],$sourcePath,[StringComparison]::Ordinal))
}
function Test-BorrowGatewayVectorKat{
    # Authored inert strings only. No path, stock, process or file access.
    $inc=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\ucrt','C:\Invented SDK\shared','C:\Invented SDK\um','D:\Fixture\clean_product')
    $prefix=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    $macro=@('/DFLITZ_P1_BORROW_NO_CHILD_TEST_ONLY=1','/DFLITZ_P1_BORROW_PARENT_TEST_ONLY=1','/DFLITZ_P1_PARENT_CAPTURE_TEST_ONLY=1','/DFLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY=1')
    $source='D:\Fixture\clean_product\p1_ready_go_native_borrow_gateway_r0_compile_only.cpp'
    $obj='D:\Fixture\output\borrow-gateway.obj';$dep='D:\Fixture\output\borrow-gateway.json'
    $vecList=[Collections.Generic.List[string]]::new(29)
    foreach($f in $prefix){$vecList.Add($f)}
    foreach($f in $macro){$vecList.Add($f)}
    foreach($f in $inc){$vecList.Add(('/I'+$f))}
    $vecList.Add(('/Fo'+$obj));$vecList.Add('/sourceDependencies');$vecList.Add($dep);$vecList.Add($source)
    $good=$vecList.ToArray()
    Require (Test-FixedBorrowGatewayVector $good $inc $obj $dep $source 0) 'DIRECT_BORROW_GATEWAY_VECTOR_KAT'
    $bad=[Collections.Generic.List[object]]::new()
    foreach($i in 0,1,2,3){
        $q=16+$i
        $wrong=$good.Clone();$wrong[$q]=$macro[$i].ToLowerInvariant();$bad.Add($wrong)
        $wrong=$good.Clone();$wrong[$q]=$macro[$i].Replace('=1','=0');$bad.Add($wrong)
        $wrong=$good.Clone();$wrong[$q]=$macro[$i]+[char]0;$bad.Add($wrong)
        $wrong=$good.Clone();$wrong[$q]=$macro[$i]+[char]0x00ad;$bad.Add($wrong)
        $missing=[Collections.Generic.List[string]]::new(28)
        for($n=0;$n-lt$good.Count;$n++){if($n-ne$q){$missing.Add($good[$n])}}
        $bad.Add($missing.ToArray())
    }
    foreach($i in 16,17,18){$wrong=$good.Clone();$wrong[$i]=$good[$i+1];$wrong[$i+1]=$good[$i];$bad.Add($wrong)}
    foreach($pair in @(@(0,'/NOLOGO'),@(6,'/W3'),@(20,'/IC:\Wrong'),@(25,'/FoD:\Fixture\output\wrong.obj'),@(26,'/link'),@(27,'D:\Fixture\output\wrong.json'),@(28,'D:\Fixture\clean_product\wrong.cpp'))){
        $wrong=$good.Clone();$wrong[[int]$pair[0]]=[string]$pair[1];$bad.Add($wrong)
    }
    $bad.Add([string[]]($good+@('/link')))
    $bad.Add([string[]]($good[0..27]))
    $untyped=[object[]]::new(29);[Array]::Copy($good,$untyped,29);$bad.Add($untyped)
    Require ($bad.Count-eq33) 'DIRECT_BORROW_GATEWAY_VECTOR_KAT'
    foreach($row in $bad){Require (-not(Test-FixedBorrowGatewayVector $row $inc $obj $dep $source 0)) 'DIRECT_BORROW_GATEWAY_VECTOR_KAT'}
    $wrongSource='D:\Other\clean_product\p1_ready_go_native_borrow_gateway_r0_compile_only.cpp'
    $wrong=$good.Clone();$wrong[28]=$wrongSource
    Require (-not(Test-FixedBorrowGatewayVector $wrong $inc $obj $dep $wrongSource 0)) 'DIRECT_BORROW_GATEWAY_VECTOR_KAT'
    $wrongObj='D:\Other\output\borrow-gateway.obj';$wrong=$good.Clone();$wrong[25]='/Fo'+$wrongObj
    Require (-not(Test-FixedBorrowGatewayVector $wrong $inc $wrongObj $dep $source 0)) 'DIRECT_BORROW_GATEWAY_VECTOR_KAT'
    Require (-not(Test-FixedBorrowGatewayVector $good $inc $obj $dep $source 1)) 'DIRECT_BORROW_GATEWAY_VECTOR_KAT'
    Require (-not(Test-FixedBorrowGatewayVector $good $inc $obj $dep $source -1)) 'DIRECT_BORROW_GATEWAY_VECTOR_KAT'
    Write-Host 'FLITZ_P1_BORROW_GATEWAY_ARGV_SYNTHETIC positives=1 refused=37 argc=29 exact_four_role_macros=YES process=NO compiler=NO candidate=NO'
}
function Test-StockDependencyRepeatKat{
    # Authored inert strings and records only. No path, compiler or file access.
    $own=[string[]]@('D:\Fixture\src\a.hpp','D:\Fixture\src\b.hpp')
    $roots=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\ucrt','C:\Invented SDK\shared','C:\Invented SDK\um')
    $ok=0;$refused=0;$shapeRefused=0
    foreach($i in 0,1,2,3){
        $path=$roots[$i]+'\a.h';$shape=Get-DependencyPathClass $path $own $roots
        $r=[pscustomobject]@{path=$path;firstRaw=0;region=$shape.region;ownRole=$shape.ownRole;stockRole=$shape.stockRole;extension=$shape.extension}
        $d=New-StockDependencyRepeatDecision $r $path $own $roots 2 1
        Require ($d.allowed -and $d.first-eq0 -and $d.current-eq1 -and $d.stockRole-eq$i -and $d.spelling-ceq'EXACT_REPEAT') 'DEPS_REPEAT_KAT';$ok+=1
    }
    $path='C:\Invented SDK\shared\repeat.h';$r=[pscustomobject]@{path=$path;firstRaw=30;region='STOCK';ownRole=-1;stockRole=2;extension='H'}
    foreach($ordinal in 32,33,237,2047){
        $total=238;if($ordinal-eq2047){$total=2048}
        $d=New-StockDependencyRepeatDecision $r $path $own $roots $total $ordinal
        Require ($d.allowed -and $d.first-eq30 -and $d.current-eq$ordinal -and $d.total-eq$total -and $d.stockRole-eq2) 'DEPS_REPEAT_KAT';$ok+=1
    }
    $cases=@(
        [pscustomobject]@{original=$path;current=$path.ToLowerInvariant();own=$own;region='STOCK';spelling='CASE_ONLY'},
        [pscustomobject]@{original=$own[0];current=$own[0];own=$own;region='PROJECT';spelling='EXACT_REPEAT'},
        [pscustomobject]@{original='C:\Invented SDK\shared-sibling\a.h';current='C:\Invented SDK\shared-sibling\a.h';own=$own;region='OTHER';spelling='EXACT_REPEAT'},
        [pscustomobject]@{original='D:\Outside\a.hpp';current='D:\Outside\a.hpp';own=$own;region='OTHER';spelling='EXACT_REPEAT'},
        [pscustomobject]@{original=$path;current=$path;own=[string[]]@($path);region='AMBIGUOUS';spelling='EXACT_REPEAT'}
    )
    foreach($c in $cases){
        $shape=Get-DependencyPathClass $c.original $c.own $roots
        $r=[pscustomobject]@{path=$c.original;firstRaw=0;region=$shape.region;ownRole=$shape.ownRole;stockRole=$shape.stockRole;extension=$shape.extension}
        $d=New-StockDependencyRepeatDecision $r $c.current $c.own $roots 2 1
        Require (-not $d.allowed -and $d.region-ceq$c.region -and $d.spelling-ceq$c.spelling) 'DEPS_REPEAT_KAT';$refused+=1
    }
    $r=[pscustomobject]@{path=$path;firstRaw=30;region='STOCK';ownRole=-1;stockRole=2;extension='H'}
    $bad=@(
        [pscustomobject]@{record=$r;current=$path;total=238;ordinal=30},
        [pscustomobject]@{record=$r;current=$path;total=238;ordinal=238},
        [pscustomobject]@{record=$r;current=$path;total=2049;ordinal=32},
        [pscustomobject]@{record=$r;current='C:\Invented SDK\shared\wrong.h';total=238;ordinal=32},
        [pscustomobject]@{record=[pscustomobject]@{path=$path;firstRaw=30;region='STOCK';ownRole=-1;stockRole=1;extension='H'};current=$path;total=238;ordinal=32},
        [pscustomobject]@{record=[pscustomobject]@{path=$path;firstRaw=30;region='STOCK';ownRole=-1;stockRole=2;extension='HPP'};current=$path;total=238;ordinal=32}
    )
    foreach($c in $bad){
        try{$null=New-StockDependencyRepeatDecision $c.record $c.current $own $roots $c.total $c.ordinal}
        catch{if($_.Exception.Message-cne'DEPS_REPEAT_SHAPE'){throw};$shapeRefused+=1}
    }
    Require ($ok-eq8 -and $refused-eq5 -and $shapeRefused-eq6) 'DEPS_REPEAT_KAT'
    $conservationOk=0;$conservationRefused=0
    $good=@(
        [pscustomobject]@{total=2;raw=2;project=1;stock=1;repeat=0;unique=2;map=2;seen=2;roots=[int[]]@(0,0,0,0)},
        [pscustomobject]@{total=238;raw=238;project=4;stock=200;repeat=34;unique=204;map=204;seen=204;roots=[int[]]@(5,7,20,2)},
        [pscustomobject]@{total=2048;raw=2048;project=4;stock=4;repeat=2040;unique=8;map=8;seen=8;roots=[int[]]@(510,510,510,510)}
    )
    foreach($c in $good){Require (Test-DependencyOccurrenceConservation $c.total $c.raw $c.project $c.stock $c.repeat $c.unique $c.map $c.seen $c.roots) 'DEPS_REPEAT_KAT';$conservationOk+=1}
    $seed=$good[1]
    foreach($field in @('total','raw','project','stock','repeat','unique','map','seen','roots')){
        $m=[ordered]@{};foreach($p in $seed.PSObject.Properties){$m[$p.Name]=$p.Value}
        if($field-ceq'roots'){$m[$field]=[int[]]@(5,7,20,3)}else{$m[$field]=[int]($m[$field]+1)}
        $c=[pscustomobject]$m
        Require (-not (Test-DependencyOccurrenceConservation $c.total $c.raw $c.project $c.stock $c.repeat $c.unique $c.map $c.seen $c.roots)) 'DEPS_REPEAT_KAT'
        $conservationRefused+=1
    }
    Require ($conservationOk-eq3 -and $conservationRefused-eq9) 'DEPS_REPEAT_KAT'
    Write-Host 'FLITZ_P1_DEPS_REPEAT_SYNTHETIC positives=8 refused=5 shape_refused=6 conservation_positive=3 conservation_refused=9 cap=2048 exact_stock_only=YES raw=NO file_io=NO'
}
function Get-BorrowNoChildOwnNames([int]$ordinal){
    Require ($ordinal-eq0) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
    return [string[]]@(
        'clean_product\p1_fixed18_owner_model.hpp',
        'clean_product\p1_ready_go_borrow_aware_parent_owners.hpp',
        'clean_product\p1_ready_go_capture_lifecycle.hpp',
        'clean_product\p1_ready_go_capture_owner_join.hpp',
        'clean_product\p1_ready_go_capture_pipe_shape.hpp',
        'clean_product\p1_ready_go_native_borrow_no_child_controller.hpp',
        'clean_product\p1_ready_go_native_borrow_parent_preparation.hpp',
        'clean_product\p1_ready_go_native_token.hpp',
        'clean_product\p1_ready_go_no_child_retirement.hpp',
        'clean_product\p1_ready_go_parent_native_capture.hpp'
    )
}
function Test-BorrowNoChildProjectRosterKat{
    # Exact ten invented first-party roles, no provider/file access.
    $roots=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\ucrt','C:\Invented SDK\shared','C:\Invented SDK\um')
    $names=[string[]](Get-BorrowNoChildOwnNames 0)
    $unique=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    Require ($names.Count-eq10) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
    $own=[string[]]@($names | ForEach-Object {'D:\Fixture\'+$_})
    for($i=0;$i-lt10;$i++){
        Require ($unique.Add($own[$i])) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
        $shape=Get-DependencyPathClass $own[$i] $own $roots
        Require ($shape.region-ceq'PROJECT' -and $shape.ownRole-eq$i -and $shape.stockRole-eq-1) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
    }
    $p=$own[9];$shape=Get-DependencyPathClass $p $own $roots
    $row=[pscustomobject]@{path=$p;firstRaw=0;region=$shape.region;ownRole=$shape.ownRole;stockRole=$shape.stockRole;extension=$shape.extension}
    $repeat=New-StockDependencyRepeatDecision $row $p $own $roots 2 1
    Require (-not$repeat.allowed -and $repeat.region-ceq'PROJECT' -and $repeat.ownRole-eq9) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
    $alias=New-DependencyAliasDiagnostic ([string[]]@($p)) $p $own $roots 2 1
    Require ($alias.region-ceq'PROJECT' -and $alias.ownRole-eq9 -and $alias.first-eq0 -and $alias.current-eq1) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
    $amb=$own.Clone();$amb[9]=$amb[0];$shape=Get-DependencyPathClass $amb[0] $amb $roots
    Require ($shape.region-ceq'AMBIGUOUS' -and $shape.ownRole-eq-1) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
    $foreign='D:\Fixture\clean_product\p1_ready_go_parent_contract.hpp';$shape=Get-DependencyPathClass $foreign $own $roots
    Require ($shape.region-ceq'OTHER' -and $shape.ownRole-eq-1) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
    Require (Test-DependencyOccurrenceConservation 14 14 10 2 2 12 12 12 ([int[]]@(1,1,0,0))) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
    Require (-not(Test-DependencyOccurrenceConservation 15 15 11 2 2 13 13 13 ([int[]]@(1,1,0,0)))) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
    $extra=[string[]]($own+@($foreign))
    $refused=0
    try{$null=Get-DependencyPathClass $p $extra $roots}catch{Require ([string]::Equals($_.Exception.Message,'DEPS_REPEAT_SHAPE',[StringComparison]::Ordinal)) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT';$refused+=1}
    try{$null=New-DependencyAliasDiagnostic ([string[]]@($p)) $p $extra $roots 2 1}catch{Require ([string]::Equals($_.Exception.Message,'DEPS_ALIAS_DIAGNOSTIC_SHAPE',[StringComparison]::Ordinal)) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT';$refused+=1}
    try{$null=Get-BorrowNoChildOwnNames 1}catch{Require ([string]::Equals($_.Exception.Message,'DEPS_BORROW_NO_CHILD_ROSTER_KAT',[StringComparison]::Ordinal)) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT';$refused+=1}
    Require ($unique.Count-eq10 -and $refused-eq3) 'DEPS_BORROW_NO_CHILD_ROSTER_KAT'
    Write-Host 'FLITZ_P1_BORROW_NO_CHILD_DEPS_SYNTHETIC exact_project=10 project_positive=10 repeat_refused=1 alias_diagnostic=1 ambiguous_refused=1 foreign_role_refused=1 conservation_positive=1 cap_refused=3 ordinal_refused=1 stock_root_gate=UNCHANGED file_io=NO'
}
function Invoke-Fixed([string]$exe,[string[]]$arguments,[string]$cwd,[hashtable]$variables,[int]$milliseconds){
    # Fixed single compile-only route. The exact caller vector is joined below.
    $roleOrder=@('CL')
    Require (-not $script:unknownDirect -and $script:ordinal-eq$script:directCount -and
             $script:directCount-ge0 -and $script:directCount-lt$roleOrder.Count -and
             $script:buildWatch.ElapsedMilliseconds-lt300000) 'DIRECT_SCOPE'
    $expectedRole=$roleOrder[$script:directCount]
    $expectedMs=120000
    $vectorOrdinal=$script:directCount
    $expectedArgc=29
    Require ($arguments.Count-eq$expectedArgc -and $script:vectors[$vectorOrdinal].Count-eq$expectedArgc) 'DIRECT_ARGC'
    Require ($script:directSlots.Count-eq1) 'DIRECT_SCOPE'
    $directSlot=$script:directSlots[$vectorOrdinal]
    Require ($directSlot.ordinal-eq$vectorOrdinal -and -not$directSlot.used -and $null-eq$directSlot.process -and
             $null-eq$directSlot.stdoutReader -and $null-eq$directSlot.stderrReader -and $directSlot.states.Count-eq2) 'DIRECT_SCOPE'
    Require (Test-FixedBorrowGatewayVector $arguments $script:compileIncludes ($script:compileObjects[$vectorOrdinal]) ($script:compileDependencies[$vectorOrdinal]) ($script:compileTuPaths[$vectorOrdinal]) $vectorOrdinal) 'DIRECT_FIXED_VECTOR_SHAPE'
    for($i=0;$i-lt$arguments.Count;$i++){Require ($arguments[$i]-ceq$script:vectors[$script:directCount][$i]) 'DIRECT_FIXED_VECTOR'}
    $r=@($script:held | Where-Object {$_.role-ceq$expectedRole})
    Require ($milliseconds-eq$expectedMs -and $r.Count-eq1 -and $null-ne$r[0].stream -and
             [string]::Equals($exe,$r[0].path,[StringComparison]::OrdinalIgnoreCase)) 'DIRECT_FIXED_ROLE'
    Repeat-Chains $r[0].parents
    Require (Same-Mark $r[0].mark (Path-Mark $r[0].path $false)) 'DIRECT_FIXED_MARK'
    $directSlot.used=$true
    $directSlot.start=[Diagnostics.ProcessStartInfo]::new();$start=$directSlot.start
    $start.FileName=$exe;$start.WorkingDirectory=$cwd;$start.UseShellExecute=$false
    $start.RedirectStandardOutput=$true;$start.RedirectStandardError=$true;$start.CreateNoWindow=$true
    $start.Environment.Clear()
    foreach($k in $variables.Keys){$start.Environment[$k]=[string]$variables[$k]}
    foreach($arg in $arguments){$start.ArgumentList.Add($arg)}
    Require ($start.ArgumentList.Count-eq$expectedArgc) 'DIRECT_LIST_SHAPE'
    for($i=0;$i-lt$expectedArgc;$i++){Require ([string]::Equals($start.ArgumentList[$i],$arguments[$i],[StringComparison]::Ordinal)) 'DIRECT_LIST_SHAPE'}
    $flagCount=$expectedArgc-9;$sourceIndex=$expectedArgc-1
    Write-Host ('FLITZ_P1_BORROW_GATEWAY_ARGV_ADMITTED ordinal='+$vectorOrdinal+' managed_list='+$expectedArgc+' flags='+$flagCount+' includes=5 suffix=4 source_index='+$sourceIndex+' raw=NO os_argv=UNOBSERVED')
    # Capture buffers, states and retained direct slot already exist.
    $states=$directSlot.states;$out=$states[0].buffer;$err=$states[1].buffer
    Require ($states[0].buffer.Length-eq1048577 -and $states[1].buffer.Length-eq65537 -and
             $null-eq$states[0].task -and $null-eq$states[1].task -and
             $null-eq$states[0].stream -and $null-eq$states[1].stream) 'DIRECT_BUFFER_GEOMETRY'
    $script:unknownDirect=$true
    $directSlot.process=[Diagnostics.Process]::new();$p=$directSlot.process;$p.StartInfo=$start
    $directSlot.startAttempted=$true;$script:directCount++
    $watch=$directSlot.watch;$watch.Start()
    Require ($p.Start()) 'DIRECT_START'
    # Bind each returned reader and borrowed stream immediately in the retained
    # slot. A failure leaves every prior owner, eventual read task and buffer.
    $directSlot.stdoutReader=$p.StandardOutput;$stdoutReader=$directSlot.stdoutReader
    $directSlot.stderrReader=$p.StandardError;$stderrReader=$directSlot.stderrReader
    Require ($null-ne$stdoutReader -and $null-ne$stderrReader -and
             -not [object]::ReferenceEquals($stdoutReader,$stderrReader)) 'DIRECT_READER_OWNERS'
    $states[0].stream=$stdoutReader.BaseStream
    $states[1].stream=$stderrReader.BaseStream
    Require ($null-ne$states[0].stream -and $null-ne$states[1].stream -and
             -not [object]::ReferenceEquals($states[0].stream,$states[1].stream)) 'DIRECT_STREAM_BORROWS'
    foreach($s in $states){
        Require ($s.buffer.Length-eq($s.limit+1) -and $s.limit-in@(1048576,65536)) 'DIRECT_BUFFER_GEOMETRY'
        $s.task=$s.stream.ReadAsync($s.buffer,0,$s.buffer.Length)
    }
    while($true){
        foreach($s in $states){
            if($s.eof -or -not $s.task.IsCompleted){continue}
            $n=[int]$s.task.GetAwaiter().GetResult()
            Require ($n -ge 0 -and $n -le $s.buffer.Length-$s.used) 'DIRECT_READ'
            if($n -eq 0){$s.eof=$true;continue}
            $s.used+=$n
            Require ($s.used-le$s.limit) 'DIRECT_OUTPUT_CAP'
            $next=$s.buffer.Length-$s.used
            Require ($next-gt0) 'DIRECT_POSITIVE_READ'
            $s.task=$s.stream.ReadAsync($s.buffer,$s.used,$next)
        }
        if($states[0].eof -and $states[1].eof -and $p.HasExited){break}
        Require ($watch.ElapsedMilliseconds -lt $milliseconds -and $script:buildWatch.ElapsedMilliseconds-lt300000) 'DIRECT_DEADLINE'
        [Threading.Thread]::Sleep(10)
    }
    # Measured R5: HasExited and dual EOF can precede the process-handle signal.
    # Preserve the first zero-wait observation; at most one bounded natural wait
    # only if it is false, with unchanged local and aggregate deadlines.
    $localMs=$watch.ElapsedMilliseconds;$localGood=$localMs -lt $milliseconds
    $globalMs=-1L;$globalGood=$false;$wait0Called=$false;$wait0Good=$false
    $waitBound=0;$waitCalled=$false;$waitGood=$false
    $preWaitLocal=-1L;$preWaitGlobal=-1L;$postLocal=-1L;$postGlobal=-1L
    if($localGood){
        $globalMs=$script:buildWatch.ElapsedMilliseconds;$globalGood=$globalMs-lt300000
        if($globalGood){
            $wait0Called=$true;$wait0Good=$p.WaitForExit(0);$waitGood=$wait0Good
            if(-not $wait0Good){
                $preWaitLocal=$watch.ElapsedMilliseconds;$preWaitGlobal=$script:buildWatch.ElapsedMilliseconds
                $remaining=[Math]::Min([long]$milliseconds-$preWaitLocal,300000L-$preWaitGlobal)
                $bounded=[Math]::Min(250L,$remaining-1L)
                if($bounded-gt0){
                    $waitBound=[int]$bounded;$waitCalled=$true;$waitGood=$p.WaitForExit($waitBound)
                }
            }
        }
    }
    $postLocal=$watch.ElapsedMilliseconds;$postGlobal=$script:buildWatch.ElapsedMilliseconds
    $postGood=$postLocal-lt$milliseconds -and $postGlobal-lt300000
    $retireGood=$localGood -and $globalGood -and $waitGood -and $postGood
    if($waitCalled -or -not $retireGood){
        Write-Host ("FLITZ_P1_DIRECT_RETIRE_SIGNAL ordinal={0} local_ms={1} aggregate_ms={2} wait0_called={3} wait0_signaled={4} pre_wait_local_ms={5} pre_wait_aggregate_ms={6} wait_ms={7} wait_called={8} bounded_wait_signaled={9} post_local_ms={10} post_aggregate_ms={11} post_within={12} retire_gate={13} stdout_eof=1 stderr_eof=1 has_exited_observed=1" -f
            $script:ordinal,$localMs,$globalMs,[int]$wait0Called,[int]$wait0Good,$preWaitLocal,$preWaitGlobal,$waitBound,[int]$waitCalled,[int]($waitCalled -and $waitGood),$postLocal,$postGlobal,[int]$postGood,[int]$retireGood)
    }
    # Dual EOF and the original process signal precede any owner retirement.
    # An unknown exit observation or first unknown Dispose arrests this entire
    # sequence, retains all unresolved owners in the direct slot, and has no successor.
    $naturalKnown=$localGood -and $globalGood -and $waitGood
    Require ($naturalKnown) 'DIRECT_RETIRE'
    $exitCode=-1
    try{$exitCode=$p.ExitCode;$directSlot.exitKnown=$true}catch{$directSlot.exitKnown=$false}
    if($directSlot.exitKnown){
        $directSlot.stdoutCloseAttempted=$true
        try{$stdoutReader.Dispose();$directSlot.stdoutClosed=$true}catch{$directSlot.stdoutClosed=$false}
    }
    if($directSlot.stdoutClosed){
        $directSlot.stderrCloseAttempted=$true
        try{$stderrReader.Dispose();$directSlot.stderrClosed=$true}catch{$directSlot.stderrClosed=$false}
    }
    if($directSlot.stderrClosed){
        $directSlot.processCloseAttempted=$true
        try{$p.Dispose();$directSlot.processClosed=$true}catch{$directSlot.processClosed=$false}
    }
    $exitKnown=$directSlot.exitKnown;$stdoutClosed=$directSlot.stdoutClosed;$stderrClosed=$directSlot.stderrClosed;$processClosed=$directSlot.processClosed
    $knownClose=$exitKnown -and $stdoutClosed -and $stderrClosed -and $processClosed
    $directSlot.knownClose=$knownClose
    if($knownClose){$script:unknownDirect=$false}
    $ownerLocal=$watch.ElapsedMilliseconds;$ownerGlobal=$script:buildWatch.ElapsedMilliseconds
    $ownerWithin=$ownerLocal-lt$milliseconds -and $ownerGlobal-lt300000
    Write-Host ("FLITZ_P1_DIRECT_OWNER_RETIRE ordinal={0} natural_signal=1 stdout_eof=1 stderr_eof=1 exit_known={1} stdout_reader_closed={2} stderr_reader_closed={3} process_closed={4} known_close={5} local_ms={6} aggregate_ms={7} within={8}" -f
        $script:ordinal,[int]$exitKnown,[int]$stdoutClosed,[int]$stderrClosed,[int]$processClosed,[int]$knownClose,$ownerLocal,$ownerGlobal,[int]$ownerWithin)
    Require ($knownClose) 'DIRECT_OWNER_RETIRE'
    # A natural signal and known owner closure do not waive either deadline.
    Require ($retireGood -and $ownerWithin) 'DIRECT_RETIRE'
    $result=[pscustomobject]@{
        code=$exitCode;stdout=$script:utf8.GetString($out,0,$states[0].used);stderr=$script:utf8.GetString($err,0,$states[1].used)
        outBytes=$states[0].used;errBytes=$states[1].used
        naturalKnown=$true;dualEof=$true;stdoutReaderClosed=$true;stderrReaderClosed=$true;processClosed=$true;knownClose=$true
    }
    Require ($script:directBytes -le (1114112L-$result.outBytes-$result.errBytes)) 'DIRECT_AGGREGATE'
    $script:directBytes+=$result.outBytes+$result.errBytes
    return $result
}
function Close-FixedCfapiHeld{
    Require (-not $script:closeAttempted) 'HELD_CLOSE_RETRY'
    $script:closeAttempted=$true
    if($script:unknownDirect -or -not $script:openKnown -or -not $script:auxClosed -or
       -not $script:localRetired -or -not $script:eventClose){
        return $false
    }
    for($i=$script:owned.Count-1;$i-ge0;$i--){
        try{
            Require ($null-ne$script:owned[$i].stream) 'HELD_OWNER_MISSING'
            $script:owned[$i].stream.Dispose()
            $script:owned[$i].stream=$null
        }catch{
            return $false
        }
    }
    $script:closed=$true
    # All managed owners are known closed before repeating any final name.
    # No reopened body, delete, cleanup or stronger file-ID claim.
    $allNamed=$true
    foreach($r in $script:held){
        try{
            Repeat-Chains $r.parents
            Require (Same-Mark $r.mark (Path-Mark $r.path $false)) 'FINAL_NAMED_MARK'
        }catch{
            $allNamed=$false
        }
    }
    $script:namedMarksRepeated=$allNamed
    return $allNamed
}

function Read-Role($r,[long]$cap){
    Require ($r.mark.bytes-gt0 -and $r.mark.bytes-le$cap -and $cap-le2097152) 'READ_ROLE_CAP'
    $null=Held-Digest $r
    $v=[byte[]]::new([int]$r.mark.bytes);$r.stream.Position=0;$r.stream.ReadExactly($v,0,$v.Length)
    Require ($r.stream.ReadByte()-eq-1 -and (Sha $v)-ceq$r.sha) 'READ_ROLE_PIN'
    Require ((Held-Digest $r)-ceq$r.sha) 'READ_REPEAT'
    return ,$v
}
function Object-Keys($node,[string[]]$names){
    Require ($node.ValueKind-eq[System.Text.Json.JsonValueKind]::Object -and ($names.Count-eq2 -or $names.Count-eq5)) 'DEPS_OBJECT'
    $wanted=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach($name in $names){Require ($null-ne$name -and $wanted.Add($name)) 'DEPS_KEYS'}
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    [int]$count=0
    foreach($p in $node.EnumerateObject()){
        Require ($count-lt$names.Count -and $wanted.Contains($p.Name) -and $seen.Add($p.Name)) 'DEPS_KEYS'
        $count+=1
    }
    Require ($count-eq$names.Count -and $seen.SetEquals($wanted)) 'DEPS_KEYS'
}
function String-Value($node){
    Require ($node.ValueKind-eq[System.Text.Json.JsonValueKind]::String) 'DEPS_STRING'
    return $node.GetString()
}
function Test-OrdinalJsonLiteral($node,[string]$expected){
    Require ($node.ValueKind-eq[System.Text.Json.JsonValueKind]::String) 'DEPS_STRING'
    $actual=$node.GetString()
    return [string]::Equals($actual,$expected,[StringComparison]::Ordinal)
}
function Test-OrdinalDependencyLiterals{
    # Fixed invented JSON only. Same production key/literal helpers, no files or process.
    $rootNames=[string[]]@('Version','Data')
    $dataNames=[string[]]@('Source','ProvidedModule','Includes','ImportedModules','ImportedHeaderUnits')
    $keyCases=@(
        [pscustomobject]@{raw='{"Version":0,"Data":0}';names=$rootNames;allow=$true}
        [pscustomobject]@{raw='{"Data":0,"\u0056ersion":0}';names=$rootNames;allow=$true}
        [pscustomobject]@{raw='{"ImportedHeaderUnits":0,"Source":0,"Includes":0,"ProvidedModule":0,"ImportedModules":0}';names=$dataNames;allow=$true}
        [pscustomobject]@{raw='{"version":0,"Data":0}';names=$rootNames;allow=$false}
        [pscustomobject]@{raw='{"Version\u0000":0,"Data":0}';names=$rootNames;allow=$false}
        [pscustomobject]@{raw='{"Ver\u00adsion":0,"Data":0}';names=$rootNames;allow=$false}
        [pscustomobject]@{raw='{"Ver\u200bsion":0,"Data":0}';names=$rootNames;allow=$false}
        [pscustomobject]@{raw='{"Versi\u00f3n":0,"Data":0}';names=$rootNames;allow=$false}
        [pscustomobject]@{raw='{"Versio\u0301n":0,"Data":0}';names=$rootNames;allow=$false}
        [pscustomobject]@{raw='{"Version":0,"Version":0,"Data":0}';names=$rootNames;allow=$false}
        [pscustomobject]@{raw='{"Version":0,"Data":0,"Extra":0}';names=$rootNames;allow=$false}
        [pscustomobject]@{raw='{"Version":0}';names=$rootNames;allow=$false}
        [pscustomobject]@{raw='{"Source":0,"ProvidedModule\u034f":0,"Includes":0,"ImportedModules":0,"ImportedHeaderUnits":0}';names=$dataNames;allow=$false}
        [pscustomobject]@{raw='{"Source":0,"ProvidedModule":0,"Includes":0,"ImportedModules":0,"importedHeaderUnits":0}';names=$dataNames;allow=$false}
        [pscustomobject]@{raw='{"Source":0,"ProvidedModule":0,"Includes":0,"ImportedModules":0,"ImportedHeaderUnits":0,"Extra":0}';names=$dataNames;allow=$false}
        [pscustomobject]@{raw='{"Source":0,"ProvidedModule":0,"Includes":0,"ImportedModules":0,"\u0053ource":0}';names=$dataNames;allow=$false}
    )
    $versionCases=@(
        [pscustomobject]@{raw='"1.2"';allow=$true}
        [pscustomobject]@{raw='"1\u002e2"';allow=$true}
        [pscustomobject]@{raw='"1.2\u0000"';allow=$false}
        [pscustomobject]@{raw='"1.\u00ad2"';allow=$false}
        [pscustomobject]@{raw='"1.\u200b2"';allow=$false}
        [pscustomobject]@{raw='"1.2\u034f"';allow=$false}
        [pscustomobject]@{raw='"1.2 "';allow=$false}
        [pscustomobject]@{raw='"1.2\u00e9"';allow=$false}
        [pscustomobject]@{raw='"1.2e\u0301"';allow=$false}
    )
    $moduleCases=@(
        [pscustomobject]@{raw='""';allow=$true}
        [pscustomobject]@{raw='"\u0000"';allow=$false}
        [pscustomobject]@{raw='"\u00ad"';allow=$false}
        [pscustomobject]@{raw='"\u200b"';allow=$false}
        [pscustomobject]@{raw='"\u034f"';allow=$false}
        [pscustomobject]@{raw='" "';allow=$false}
        [pscustomobject]@{raw='"M"';allow=$false}
        [pscustomobject]@{raw='"m"';allow=$false}
        [pscustomobject]@{raw='"\u00e9"';allow=$false}
        [pscustomobject]@{raw='"e\u0301"';allow=$false}
    )
    $opts=[System.Text.Json.JsonDocumentOptions]::new();$opts.MaxDepth=4
    [int]$keyOk=0;[int]$keyRefused=0;[int]$versionOk=0;[int]$versionRefused=0;[int]$moduleOk=0;[int]$moduleRefused=0;[int]$typeRefused=0
    foreach($c in $keyCases){
        $bytes=$script:utf8.GetBytes([string]$c.raw);$doc=$null;Reserve-P1AuxOwner 'JSON' $bytes
        try{
            $script:auxOwner.owner=[System.Text.Json.JsonDocument]::Parse([System.ReadOnlyMemory[byte]]::new($bytes,0,$bytes.Length),$opts);$doc=$script:auxOwner.owner
            Require ($null-ne$doc) 'AUXILIARY_RETIRE'
            $allow=$true
            try{Object-Keys ($doc.RootElement) $c.names}catch{
                if(-not [string]::Equals($_.Exception.Message,'DEPS_KEYS',[StringComparison]::Ordinal)){throw}
                $allow=$false
            }
            Require ($allow-eq$c.allow) 'DEPS_ORDINAL_KAT'
            if($allow){$keyOk+=1}else{$keyRefused+=1}
        }finally{if($null-ne$script:auxOwner.owner){Complete-P1AuxOwner;$doc=$null;$bytes=$null}}
    }
    foreach($kind in 0,1){
        $cases=$versionCases;$expected='1.2'
        if($kind-eq1){$cases=$moduleCases;$expected=''}
        foreach($c in $cases){
            $bytes=$script:utf8.GetBytes([string]$c.raw);$doc=$null;Reserve-P1AuxOwner 'JSON' $bytes
            try{
                $script:auxOwner.owner=[System.Text.Json.JsonDocument]::Parse([System.ReadOnlyMemory[byte]]::new($bytes,0,$bytes.Length),$opts);$doc=$script:auxOwner.owner
            Require ($null-ne$doc) 'AUXILIARY_RETIRE'
                $allow=Test-OrdinalJsonLiteral ($doc.RootElement) $expected
                Require ($allow-eq$c.allow) 'DEPS_ORDINAL_KAT'
                if($kind-eq0){if($allow){$versionOk+=1}else{$versionRefused+=1}}
                else{if($allow){$moduleOk+=1}else{$moduleRefused+=1}}
            }finally{if($null-ne$script:auxOwner.owner){Complete-P1AuxOwner;$doc=$null;$bytes=$null}}
        }
    }
    foreach($raw in @('null','0','true','{}','[]')){
        $bytes=$script:utf8.GetBytes([string]$raw);$doc=$null;Reserve-P1AuxOwner 'JSON' $bytes
        try{
            $script:auxOwner.owner=[System.Text.Json.JsonDocument]::Parse([System.ReadOnlyMemory[byte]]::new($bytes,0,$bytes.Length),$opts);$doc=$script:auxOwner.owner
            Require ($null-ne$doc) 'AUXILIARY_RETIRE'
            foreach($expected in @('1.2','')){
                $refused=$false
                try{$null=Test-OrdinalJsonLiteral ($doc.RootElement) $expected}catch{
                    if(-not [string]::Equals($_.Exception.Message,'DEPS_STRING',[StringComparison]::Ordinal)){throw}
                    $refused=$true
                }
                Require $refused 'DEPS_ORDINAL_KAT';$typeRefused+=1
            }
        }finally{if($null-ne$script:auxOwner.owner){Complete-P1AuxOwner;$doc=$null;$bytes=$null}}
    }
    Require ($keyOk-eq3 -and $keyRefused-eq13 -and $versionOk-eq2 -and $versionRefused-eq7 -and
             $moduleOk-eq1 -and $moduleRefused-eq9 -and $typeRefused-eq10 -and $script:auxClosed) 'DEPS_ORDINAL_KAT'
    Write-Host 'FLITZ_P1_DEPS_ORDINAL_SYNTHETIC key_positive=3 key_refused=13 version_positive=2 version_refused=7 module_positive=1 module_refused=9 type_refused=10 raw=NO file_io=NO'
}
function Path-Equal([string]$a,[string]$b){[string]::Equals($a,$b,[StringComparison]::OrdinalIgnoreCase)}
function Require-FixedNtfs([string]$path){
    $p=Fixed-LexicalPath $path
    $volume=$p.Substring(0,3)
    $d=[IO.DriveInfo]::new($volume)
    Require ((Path-Equal $d.Name $volume) -and $d.IsReady -and $d.DriveType-eq[IO.DriveType]::Fixed -and $d.DriveFormat-ceq'NTFS') 'LOCAL_NTFS'
}
function Check-OutputRoster([string]$path,[int]$ordinal){
    $parent=Fixed-LexicalPath $path
    Require ($ordinal-in@(-1,0)) 'OUTPUT_ORDINAL'
    [string[]]$expected=@()
    if($ordinal-eq0){$expected=@('borrow-gateway.json','borrow-gateway.obj')}
    $names=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $wanted=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach($name in $expected){Require ($wanted.Add($name)) 'OUTPUT_ROSTER'}
    $enumerator=$null;Reserve-P1AuxOwner 'ENUM' $null
    try{
        $script:auxOwner.owner=[IO.Directory]::EnumerateFileSystemEntries($parent).GetEnumerator();$enumerator=$script:auxOwner.owner
        Require ($null-ne$enumerator -and $enumerator-is[IDisposable]) 'OUTPUT_ENUM_OWNER'
        $eof=$false
        for($i=0;$i-le$expected.Count;$i++){
            if(-not $enumerator.MoveNext()){$eof=$true;break}
            Require ($i-lt$expected.Count -and $enumerator.Current-is[string]) 'OUTPUT_ENUM_CAP'
            $p=Fixed-LexicalPath $enumerator.Current
            Require (Path-Equal ([IO.Path]::GetDirectoryName($p)) $parent) 'OUTPUT_PARENT'
            $name=[IO.Path]::GetFileName($p)
            Require ($wanted.Contains($name) -and $names.Add($name)) 'OUTPUT_ROSTER'
            $null=Path-Mark $p $false
        }
        Require ($eof -and $names.Count-eq$expected.Count) 'OUTPUT_ROSTER'
    }finally{
        if($null-ne$script:auxOwner.owner){Complete-P1AuxOwner;$enumerator=$null}
    }
}
function Get-DependencyPathClass([string]$path,[string[]]$own,[string[]]$stockRoots){
    Require (-not [string]::IsNullOrEmpty($path) -and $null-ne$own -and $own.Count-ge1 -and $own.Count-le10 -and
             $null-ne$stockRoots -and $stockRoots.Count-eq4) 'DEPS_REPEAT_SHAPE'
    $ownRole=-1;$ownMatches=0;$stockRole=-1;$stockMatches=0
    for($i=0;$i-lt$own.Count;$i++){
        if([string]::Equals($own[$i],$path,[StringComparison]::OrdinalIgnoreCase)){$ownRole=$i;$ownMatches+=1}
    }
    for($i=0;$i-lt4;$i++){
        if($path.StartsWith(($stockRoots[$i]+'\'),[StringComparison]::OrdinalIgnoreCase)){$stockRole=$i;$stockMatches+=1}
    }
    $region='OTHER'
    if($ownMatches-eq1 -and $stockMatches-eq0){$region='PROJECT'}
    elseif($ownMatches-eq0 -and $stockMatches-eq1){$region='STOCK'}
    elseif($ownMatches+$stockMatches-gt1){$region='AMBIGUOUS'}
    if($region-cne'PROJECT'){$ownRole=-1}
    if($region-cne'STOCK'){$stockRole=-1}
    $leaf=$path.Substring($path.LastIndexOf('\')+1);$dot=$leaf.LastIndexOf('.');$extension='NOEXT'
    if($dot-ge0){
        $suffix=$leaf.Substring($dot+1).ToUpperInvariant();$extension='OTHER'
        if($suffix-cin@('H','HPP','HXX','INL','INC','TCC','C','CPP','IXX','DEF')){$extension=$suffix}
    }
    return [pscustomobject]@{region=$region;ownRole=$ownRole;stockRole=$stockRole;extension=$extension}
}
function New-StockDependencyRepeatDecision($record,[string]$path,[string[]]$own,[string[]]$stockRoots,[int]$total,[int]$ordinal){
    # Record is the first accepted raw occurrence under the fixed casefold key;
    # exact canonical spelling and original root/class must match independently.
    Require ($record -is [pscustomobject] -and $record.path -is [string] -and $record.firstRaw -is [int] -and
             $record.region -is [string] -and $record.ownRole -is [int] -and $record.stockRole -is [int] -and $record.extension -is [string] -and
             $record.firstRaw-ge0 -and $record.firstRaw-lt$ordinal -and $ordinal-lt$total -and
             $total-le2048 -and [string]::Equals($record.path,$path,[StringComparison]::OrdinalIgnoreCase)) 'DEPS_REPEAT_SHAPE'
    $original=Get-DependencyPathClass $record.path $own $stockRoots
    $current=Get-DependencyPathClass $path $own $stockRoots
    Require ($record.region-ceq$original.region -and $record.ownRole-eq$original.ownRole -and
             $record.stockRole-eq$original.stockRole -and $record.extension-ceq$original.extension) 'DEPS_REPEAT_SHAPE'
    $spelling='CASE_ONLY'
    if([string]::Equals($record.path,$path,[StringComparison]::Ordinal)){$spelling='EXACT_REPEAT'}
    $allowed=($spelling-ceq'EXACT_REPEAT' -and $original.region-ceq'STOCK' -and $current.region-ceq'STOCK' -and
        $original.ownRole-eq-1 -and $current.ownRole-eq-1 -and $original.stockRole-ge0 -and $original.stockRole-lt4 -and
        $current.stockRole-eq$original.stockRole -and $current.extension-ceq$original.extension)
    return [pscustomobject]@{allowed=$allowed;first=$record.firstRaw;current=$ordinal;total=$total;spelling=$spelling;
        region=$current.region;ownRole=$current.ownRole;stockRole=$current.stockRole;extension=$current.extension}
}
function Test-DependencyOccurrenceConservation([int]$total,[int]$rawCount,[int]$projectCount,[int]$stockCount,[int]$repeatCount,[int]$uniqueCount,[int]$mapCount,[int]$seenCount,[int[]]$repeatByRoot){
    if($total-lt1 -or $total-gt2048 -or $rawCount-ne$total -or $projectCount-lt1 -or $projectCount-gt10 -or
       $stockCount-lt1 -or $repeatCount-lt0 -or $uniqueCount-lt1 -or $uniqueCount-gt$total -or
       $mapCount-ne$uniqueCount -or $seenCount-ne$uniqueCount -or $null-eq$repeatByRoot -or $repeatByRoot.Count-ne4){return $false}
    $sum=0
    foreach($n in $repeatByRoot){if($n-lt0 -or $n-gt$total){return $false};$sum+=$n}
    return ($uniqueCount-eq($projectCount+$stockCount) -and $rawCount-eq($uniqueCount+$repeatCount) -and $sum-eq$repeatCount)
}
function New-DependencyAliasDiagnostic([string[]]$prior,[string]$path,[string[]]$own,[string[]]$stockRoots,[int]$total,[int]$ordinal){
    # Failure-only bounded typed observation of an already lexical path.
    # No path lookup, file open, normalization, hash or raw path emission.
    Require ($null-ne$prior -and $prior.Count-eq$ordinal -and $ordinal-ge1 -and $ordinal-lt$total -and
             $total-le2048 -and $null-ne$own -and $own.Count-ge1 -and $own.Count-le10 -and
             $null-ne$stockRoots -and $stockRoots.Count-eq4 -and -not [string]::IsNullOrEmpty($path)) 'DEPS_ALIAS_DIAGNOSTIC_SHAPE'
    $first=-1;$matches=0
    for($i=0;$i-lt$prior.Count;$i++){
        if([string]::Equals($prior[$i],$path,[StringComparison]::OrdinalIgnoreCase)){$first=$i;$matches+=1}
    }
    Require ($matches-eq1 -and $first-ge0 -and $first-lt$ordinal) 'DEPS_ALIAS_DIAGNOSTIC_SHAPE'
    $spelling='CASE_ONLY'
    if([string]::Equals($prior[$first],$path,[StringComparison]::Ordinal)){$spelling='EXACT_REPEAT'}
    $shape=Get-DependencyPathClass $path $own $stockRoots
    return [pscustomobject]@{first=$first;current=$ordinal;total=$total;spelling=$spelling;region=$shape.region;ownRole=$shape.ownRole;stockRole=$shape.stockRole;extension=$shape.extension}
}
function Test-DependencyAliasDiagnosticKat{
    # Authored inert strings only, including repeated and case-only spellings;
    # neither the diagnostic nor the KAT makes a path admissible.
    $own=[string[]]@('D:\Fixture\src\a.hpp','D:\Fixture\src\b.hpp','D:\Fixture\src\c.hpp')
    $roots=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\ucrt','C:\Invented SDK\shared','C:\Invented SDK\um')
    $positive=@(
        [pscustomobject]@{prior=[string[]]@('C:\Invented SDK\vc\a.h');path='C:\Invented SDK\vc\a.h';first=0;spelling='EXACT_REPEAT';region='STOCK';ownRole=-1;stockRole=0;extension='H'},
        [pscustomobject]@{prior=[string[]]@('C:\Invented SDK\vc\a.h','C:\Invented SDK\shared\B.HPP');path='c:\invented sdk\shared\b.hpp';first=1;spelling='CASE_ONLY';region='STOCK';ownRole=-1;stockRole=2;extension='HPP'},
        [pscustomobject]@{prior=[string[]]@('D:\Fixture\src\a.hpp');path='D:\Fixture\src\a.hpp';first=0;spelling='EXACT_REPEAT';region='PROJECT';ownRole=0;stockRole=-1;extension='HPP'},
        [pscustomobject]@{prior=[string[]]@('D:\Outside\private.zz');path='D:\Outside\private.zz';first=0;spelling='EXACT_REPEAT';region='OTHER';ownRole=-1;stockRole=-1;extension='OTHER'},
        [pscustomobject]@{prior=[string[]]@('C:\Invented SDK\ucrt\vector');path='C:\Invented SDK\ucrt\vector';first=0;spelling='EXACT_REPEAT';region='STOCK';ownRole=-1;stockRole=1;extension='NOEXT'},
        [pscustomobject]@{prior=[string[]]@('C:\Invented SDK\um\A.INL');path='c:\invented sdk\um\a.inl';first=0;spelling='CASE_ONLY';region='STOCK';ownRole=-1;stockRole=3;extension='INL'}
    )
    foreach($row in $positive){
        $ordinal=$row.prior.Count;$total=$ordinal+1
        $x=New-DependencyAliasDiagnostic $row.prior $row.path $own $roots $total $ordinal
        Require ($x.first-eq$row.first -and $x.current-eq$ordinal -and $x.total-eq$total -and
            $x.spelling-ceq$row.spelling -and $x.region-ceq$row.region -and $x.ownRole-eq$row.ownRole -and
            $x.stockRole-eq$row.stockRole -and $x.extension-ceq$row.extension) 'DEPS_ALIAS_DIAGNOSTIC_KAT'
    }
    $one=[string[]]@('C:\Invented SDK\vc\a.h');$same='C:\Invented SDK\vc\a.h'
    $ambiguous=New-DependencyAliasDiagnostic $one $same ([string[]]@($same)) $roots 2 1
    Require ($ambiguous.first-eq0 -and $ambiguous.current-eq1 -and $ambiguous.total-eq2 -and
             $ambiguous.spelling-ceq'EXACT_REPEAT' -and $ambiguous.region-ceq'AMBIGUOUS' -and
             $ambiguous.ownRole-eq-1 -and $ambiguous.stockRole-eq-1 -and $ambiguous.extension-ceq'H') 'DEPS_ALIAS_DIAGNOSTIC_KAT'
    $bad=@(
        [pscustomobject]@{prior=$one;path=$same;own=$own;roots=$roots;total=0;ordinal=1},
        [pscustomobject]@{prior=$one;path=$same;own=$own;roots=$roots;total=2049;ordinal=1},
        [pscustomobject]@{prior=[string[]]@();path=$same;own=$own;roots=$roots;total=2;ordinal=0},
        [pscustomobject]@{prior=$one;path=$same;own=$own;roots=$roots;total=1;ordinal=1},
        [pscustomobject]@{prior=$one;path=$same;own=$own;roots=$roots;total=3;ordinal=2},
        [pscustomobject]@{prior=$one;path='C:\Invented SDK\vc\b.h';own=$own;roots=$roots;total=2;ordinal=1},
        [pscustomobject]@{prior=[string[]]@($same,'c:\invented sdk\vc\a.h');path=$same;own=$own;roots=$roots;total=3;ordinal=2},
        [pscustomobject]@{prior=$one;path=$same;own=[string[]]@();roots=$roots;total=2;ordinal=1},
        [pscustomobject]@{prior=$one;path=$same;own=$own;roots=[string[]]@('C:\Invented SDK\vc');total=2;ordinal=1}
    )
    $refused=0
    foreach($row in $bad){
        try{$null=New-DependencyAliasDiagnostic $row.prior $row.path $row.own $row.roots $row.total $row.ordinal}
        catch{if($_.Exception.Message-cne'DEPS_ALIAS_DIAGNOSTIC_SHAPE'){throw};$refused+=1}
    }
    Require ($positive.Count-eq6 -and $bad.Count-eq9 -and $refused-eq9) 'DEPS_ALIAS_DIAGNOSTIC_KAT'
    Write-Host 'FLITZ_P1_DEPS_ALIAS_SYNTHETIC positives=7 refused=9 cap=2048 raw=NO file_io=NO acceptance_change=NO'
}
function Check-Dependencies($role,[string]$tu,[string[]]$own,[string[]]$stockRoots){
    $bytes=Read-Role $role 2097152
    $doc=$null;Reserve-P1AuxOwner 'JSON' $bytes
    try {
        $opts=[System.Text.Json.JsonDocumentOptions]::new();$opts.MaxDepth=32
        $script:auxOwner.owner=[System.Text.Json.JsonDocument]::Parse([System.ReadOnlyMemory[byte]]::new($bytes,0,$bytes.Length),$opts);$doc=$script:auxOwner.owner
        Require ($null-ne$doc) 'AUXILIARY_RETIRE'
        $root=$doc.RootElement;Object-Keys $root @('Version','Data')
        Require (Test-OrdinalJsonLiteral ($root.GetProperty('Version')) '1.2') 'DEPS_VERSION'
        $data=$root.GetProperty('Data');Object-Keys $data @('Source','ProvidedModule','Includes','ImportedModules','ImportedHeaderUnits')
        Require (Path-Equal (Fixed-LexicalPath (String-Value ($data.GetProperty('Source')))) $tu) 'DEPS_SOURCE'
        Require (Test-OrdinalJsonLiteral ($data.GetProperty('ProvidedModule')) '') 'DEPS_MODULE'
        foreach($k in @('ImportedModules','ImportedHeaderUnits')){
            $a=$data.GetProperty($k)
            Require ($a.ValueKind-eq[System.Text.Json.JsonValueKind]::Array -and $a.GetArrayLength()-eq0) 'DEPS_EXTERNAL_MODULE'
        }
        $inc=$data.GetProperty('Includes')
        Require ($inc.ValueKind-eq[System.Text.Json.JsonValueKind]::Array -and $inc.GetArrayLength()-gt0 -and $inc.GetArrayLength()-le2048) 'DEPS_COUNT'
        $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        $firstByFold=[Collections.Generic.Dictionary[string,object]]::new(2048,[StringComparer]::OrdinalIgnoreCase)
        $project=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        [int]$stock=0;[int]$rawCount=0;[int]$stockRepeat=0
        $repeatByRoot=[int[]]::new(4);$total=$inc.GetArrayLength()
        foreach($v in $inc.EnumerateArray()){
            Require ($rawCount-ge0 -and $rawCount-lt$total -and $total-le2048 -and $firstByFold.Count-eq$seen.Count -and $firstByFold.Count-le$rawCount) 'DEPS_REPEAT_SHAPE'
            $p=Fixed-LexicalPath (String-Value $v)
            if($seen.Contains($p)){
                $alias=$null
                try{
                    Require ($firstByFold.ContainsKey($p)) 'DEPS_REPEAT_SHAPE'
                    $alias=New-StockDependencyRepeatDecision ($firstByFold[$p]) $p $own $stockRoots $total $rawCount
                }catch{Write-Host 'FLITZ_P1_DEPS_ALIAS_DIAGNOSTIC state=UNASSESSED reason=DIAGNOSTIC_UNAVAILABLE raw=NO'}
                if($null-ne$alias -and $alias.allowed){
                    # Exact repeated spelling within one previously admitted fixed stock
                    # root is an occurrence, not another distinct dependency.
                    $stockRepeat+=1;$repeatByRoot[$alias.stockRole]+=1;$rawCount+=1
                    continue
                }
                if($null-ne$alias){
                    Write-Host ('FLITZ_P1_DEPS_ALIAS_DIAGNOSTIC state=REFUSED ordinal='+$script:ordinal+' total='+$alias.total+' first='+$alias.first+' current='+$alias.current+' spelling='+$alias.spelling+' region='+$alias.region+' own_role='+$alias.ownRole+' stock_root='+$alias.stockRole+' extension='+$alias.extension+' raw=NO')
                }
            }
            Require ($seen.Add($p)) 'DEPS_ALIAS'
            $shape=Get-DependencyPathClass $p $own $stockRoots
            if($own.Where({Path-Equal $_ $p}).Count-eq1){
                Require ($shape.region-ceq'PROJECT' -and $shape.ownRole-ge0 -and $shape.ownRole-lt$own.Count -and $shape.stockRole-eq-1) 'DEPS_PROJECT_DUP'
                Require ($project.Add($p)) 'DEPS_PROJECT_DUP'
            }else{
                $rootMatchCount=0
                foreach($r in $stockRoots){if($p.StartsWith($r+'\',[StringComparison]::OrdinalIgnoreCase)){$rootMatchCount++}}
                Require ($rootMatchCount-eq1 -and $shape.region-ceq'STOCK' -and $shape.ownRole-eq-1 -and $shape.stockRole-ge0 -and $shape.stockRole-lt4) 'DEPS_OUTSIDE'
                $stock++
            }
            $firstByFold.Add($p,[pscustomobject]@{path=$p;firstRaw=$rawCount;region=$shape.region;ownRole=$shape.ownRole;stockRole=$shape.stockRole;extension=$shape.extension})
            $rawCount+=1
        }
        Require ($project.Count-eq$own.Count -and $stock-gt0) 'DEPS_PROJECT_ROSTER'
        Require (Test-DependencyOccurrenceConservation $total $rawCount ($project.Count) $stock $stockRepeat ($seen.Count) ($firstByFold.Count) ($seen.Count) $repeatByRoot) 'DEPS_REPEAT_CONSERVATION'
        Write-Host ('FLITZ_P1_DEPS_OCCURRENCES ordinal='+$script:ordinal+' raw='+$rawCount+' distinct='+$seen.Count+' project='+$project.Count+' unique_stock='+$stock+' stock_repeat='+$stockRepeat+' repeats_by_root='+($repeatByRoot -join ',')+' raw_paths=NO physical_identity=UNASSESSED')
        return [pscustomobject]@{project=$project.Count;stock=$stock;total=$seen.Count;raw=$rawCount;stockRepeat=$stockRepeat;repeatByRoot=$repeatByRoot}
    }finally{
        if($null-ne$script:auxOwner.owner){Complete-P1AuxOwner;$doc=$null;$bytes=$null}
    }
}
function Check-Coff($r){
    $s=$r.stream;Require ($r.mark.bytes-ge60 -and $r.mark.bytes-le16777216) 'COFF_EXTENT'
    $head=[byte[]]::new(20);$s.Position=0;$s.ReadExactly($head,0,20)
    [int]$machine=[BitConverter]::ToUInt16($head,0);[int]$sections=[BitConverter]::ToUInt16($head,2)
    Require ($machine-eq0x8664 -and $sections-ge1 -and [BitConverter]::ToUInt16($head,16)-eq0 -and 20L+40L*$sections-le$r.mark.bytes) 'COFF_HEADER'
    Require ((Held-Digest $r)-ceq$r.sha) 'COFF_REPEAT'
    return $sections
}
function Observe-BorrowNoChildCompileCoff($r,[int]$sectionCount){
    # Fresh own ordinary COFF header geometry only. Not a prelink admission.
    $s=$r.stream;$head=[byte[]]::new(20);$s.Position=0;$s.ReadExactly($head,0,20)
    Require ([BitConverter]::ToUInt16($head,0)-eq0x8664 -and [BitConverter]::ToUInt16($head,2)-eq$sectionCount -and
             [BitConverter]::ToUInt16($head,16)-eq0) 'COFF_OBSERVATION'
    [long]$tableEnd=20L+40L*$sectionCount
    [long]$symbolPointer=[BitConverter]::ToUInt32($head,8)
    [long]$symbolCount=[BitConverter]::ToUInt32($head,12)
    [long]$symbolBytes=18L*$symbolCount
    [long]$symbolEnd=$symbolPointer+$symbolBytes
    $bounded=($symbolCount-gt0 -and $symbolPointer-ge$tableEnd -and $symbolEnd-le($r.mark.bytes-4L))
    [long]$stringBytes=0;$terminal=$false
    if($bounded){
        $string=[byte[]]::new(4);$s.Position=$symbolEnd;$s.ReadExactly($string,0,4)
        $stringBytes=[BitConverter]::ToUInt32($string,0)
        $terminal=($stringBytes-ge4L -and $symbolEnd+$stringBytes-eq$r.mark.bytes)
    }
    [pscustomobject]@{tableEnd=$tableEnd;symbolPointer=$symbolPointer;symbolCount=$symbolCount;symbolBytes=$symbolBytes;stringBytes=$stringBytes;symbolRangeBounded=$bounded;terminalExtent=$terminal;headerFlags=[int][BitConverter]::ToUInt16($head,18);prelinkAdmission=$false;raw=$false}
}
function Require-Source-Event{
    $parent=$env:FLITZ_P1_PARENT
    Require ($env:GITHUB_EVENT_NAME-ceq'push' -and $env:GITHUB_REPOSITORY-ceq'strmt7/FlitzFS' -and $env:GITHUB_REF-ceq'refs/heads/main' -and $env:GITHUB_SHA-cmatch'\A[0-9a-f]{40}\z' -and $env:GITHUB_SHA-cne('0'*40) -and $parent-cmatch'\A[0-9a-f]{40}\z' -and $parent-cne('0'*40) -and $env:GITHUB_SHA-cne$parent) 'EVENT_ENV'
    # Parent and path-trigger inclusion are separately gated in the trusted workflow.
    # The publishing controller separately verifies its exact one-path commit; this actor does not observe it.
    # This actor proves exact selected bytes, not a separately observed native tree.
    Require ($env:ImageOS-ceq'win25-vs2026' -and $env:ImageVersion-ceq'20261213.340.1' -and [Environment]::OSVersion.Version.Build-eq26100 -and [Environment]::Is64BitProcess -and [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture-eq[Runtime.InteropServices.Architecture]::X64 -and $PSVersionTable.PSEdition-ceq'Core' -and $ExecutionContext.SessionState.LanguageMode-eq'FullLanguage' -and (Path-Equal $PSHOME 'C:\Program Files\PowerShell\7')) 'HOST_PROFILE'
}
try{
    Require-Source-Event
    Test-P1AuxStateKat
    Test-CompileVectorKat
    Test-BorrowNoChildVectorKat
    Test-BorrowGatewayVectorKat
    Test-BorrowNoChildProjectRosterKat
    Test-DependencyAliasDiagnosticKat
    Test-StockDependencyRepeatKat
    Test-OrdinalDependencyLiterals
    $script:phase='SOURCE';$workspace=Fixed-LexicalPath $env:GITHUB_WORKSPACE
    Require-FixedNtfs $workspace;Require-FixedNtfs 'C:\'
    $sourceSpecs=@(
        @('clean_product\p1_fixed18_owner_model.hpp',32640L,'564b82800adb0b1cc38920dbfbbc1b9ef6a89ada5de5e052dc3cc53b0a3c5452'),
        @('clean_product\p1_ready_go_borrow_aware_parent_owners.hpp',10560L,'ce5bcf7cd19ea26a4f017b30f0c7aea7738c68df80429f07537142e83fbadbc9'),
        @('clean_product\p1_ready_go_capture_lifecycle.hpp',17097L,'6d8ded38bf2803b6c6ff302e2e00bd19e12493397f9a27ab5ef999f740f2eefc'),
        @('clean_product\p1_ready_go_capture_owner_join.hpp',12184L,'f1c4a94d5539994f71b9f525e1646f33cd4f660fee13642b8f41d5e41b6638f0'),
        @('clean_product\p1_ready_go_capture_pipe_shape.hpp',3581L,'805593ca1197c41d693ddf7e362de228f89c0195fd541213b6bbfc24b3bd5921'),
        @('clean_product\p1_ready_go_native_borrow_no_child_controller.hpp',26908L,'8d88d9679d35d3c6519fc4300152add98fcd842bf1bfeddd2079065be3bd53b8'),
        @('clean_product\p1_ready_go_native_borrow_gateway_r0_compile_only.cpp',1057L,'2bbc888b4dbd0cbbd3f6eb69d7d3fd1bc3f733209d73e7db3ace435731058dfd'),
        @('clean_product\p1_ready_go_native_borrow_parent_preparation.hpp',16692L,'f2303975272ffb7b1fa2b14d60796ecd84932bb69c5b65cbf2561028489cbec2'),
        @('clean_product\p1_ready_go_native_token.hpp',11604L,'fce7b73eb885861a1617ff44592985327a53388e76fec97b763a8a6ad9bc0528'),
        @('clean_product\p1_ready_go_no_child_retirement.hpp',19354L,'307ac16658571951ce1122f3793daa5666b12f21b7a7c2feb3f449fe5bdb9bde'),
        @('clean_product\p1_ready_go_parent_native_capture.hpp',32773L,'1a688b77bdae08e03766fefaff4aeac2be5063cbe75a2f2efa244bb531b202c4')
    )
    $sources=@{}
    foreach($v in $sourceSpecs){$p=[IO.Path]::Combine($workspace,$v[0]);$sources.Add($v[0],(Open-Role ('SRC'+$sources.Count) $p 1048576 $v[1] $v[2]))}
    Require ($sources.Count-eq11) 'SOURCE_ROSTER'
    $script:phase='STOCK'
    $vc='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025';$bin=Join-Path $vc 'bin\Hostx64\x64'
    $sdk='C:\Program Files (x86)\Windows Kits\10';$inc=Join-Path $sdk 'Include\10.0.26100.0';$sdkbin=Join-Path $sdk 'bin\10.0.26100.0\x64'
    $stockRoots=@((Join-Path $vc 'include'),(Join-Path $inc 'ucrt'),(Join-Path $inc 'shared'),(Join-Path $inc 'um'))
    $stockSpec=@(
        @('PWSH','C:\Program Files\PowerShell\7\pwsh.exe',301344L,'d654a4b483453f5dde56c8529100387e3996023dce1c4b414156fdc0cc44b734'),
        @('SMA','C:\Program Files\PowerShell\7\System.Management.Automation.dll',19674936L,'f650c1e47a91991bb2abea37f1cbd3bc73c17d28c096d91f25896f37e0c34fcf'),
        @('CL',(Join-Path $bin 'cl.exe'),784232L,'d8c46a127d398eba987caecda686ec54f8563774535d364a784aaffac7daadee'),
        @('C1XX',(Join-Path $bin 'c1xx.dll'),12583264L,'b81dee743af12f5447d091b132a15613e3ab28aeae69b3c16c708101a7926691'),
        @('C2',(Join-Path $bin 'c2.dll'),12683576L,'edec5bd39cd78cf31137e7a387f94753dc69b5a1ed5a16725a61aa1bfbe67580'),
        @('C1_DLL',(Join-Path $bin 'c1.dll'),3511608L,'afc642f7f1f8aa0b872ce021ad5539689425f2b6a8338bdf017063d069ea1f14'),
        @('WINDOWS',(Join-Path $inc 'um\Windows.h'),7511L,'b337d661d03a4abefb7b86a2742ce1ad5d19b57cd8b858bd13e7bbcc1dbeeaaa'),
        @('ACLAPI',(Join-Path $inc 'um\aclapi.h'),21344L,'963251e7ffd638a9e93e60e22b0ee95abf858e846dcc49d6b1df61ae0c59270b'),
        @('SDK_LICENSE',(Join-Path $sdk 'Licenses\10.0.26100.0\sdk_license.rtf'),248573L,'0f4a26ac9dc50066f8a1bfeaaf3f092d1b9e4791df5487b9f3c31e7c3dc4d7f5'),
        @('SDK_NOTICES',(Join-Path $sdk 'Licenses\10.0.26100.0\sdk_third_party_notices.rtf'),22279L,'ebb6640a8246b39b70322c5cec9aad7a71e86ea7b86c9c604d3a7f3ff1b30e89')
    )
    $stocks=@{}
    foreach($v in $stockSpec){$stocks.Add($v[0],(Open-Role $v[0] $v[1] 67108864L $v[2] $v[3]))}
    $fileapi=Open-Role 'FILEAPI' (Join-Path $inc 'um\fileapi.h') 2097152L 40460L 'f8927178c75de487c0e57f044a215e455522bf6eaa0b660421be09cd06ae05a1'
    $ddkver=Open-Role 'SDKDDKVER' (Join-Path $inc 'shared\sdkddkver.h') 2097152L 11565L '2472140e0a4d56595743bb74002a51aee9b58667bd178fc43742e19debfeb774'
    Pe-X64 $stocks.CL 'EXE';foreach($key in @('C1XX','C2','C1_DLL')){Pe-X64 $stocks[$key] 'DLL'}
    $filetext=$script:utf8.GetString((Read-Role $fileapi 2097152))
    $ddktext=$script:utf8.GetString((Read-Role $ddkver 2097152))
    $match=[regex]::Matches($filetext,'CreateDirectory2W\s*\(([\s\S]{1,2048}?)\)\s*;')
    Require ($match.Count-eq1 -and [regex]::Matches($match[0].Groups[1].Value,',').Count-eq4 -and $match[0].Groups[1].Value-cmatch'DIRECTORY_FLAGS' -and $filetext-cmatch'NTDDI_WIN11_GE' -and $ddktext-cmatch'(?m)^\s*#\s*define\s+NTDDI_WIN11_GE\s+0x0A000010(?:\s|$)') 'SDK_DECLARATION'
    $filetext=$null;$ddktext=$null
    $chains=[Collections.Generic.List[object]]::new()
    foreach($p in (@($bin,$sdkbin,'C:\Windows\System32','C:\Windows')+$stockRoots)){$chains.Add((Dir-Chain $p))}
    foreach($chain in $chains){Repeat-Chains $chain}
    Repeat-Roles
    $script:phase='PRIVATE';$temp=Fixed-LexicalPath $env:RUNNER_TEMP
    Require-FixedNtfs $temp
    $null=Dir-Chain $temp
    Require ($env:GITHUB_RUN_ID-cmatch'\A[0-9]{1,20}\z' -and $env:GITHUB_RUN_ATTEMPT-cmatch'\A[0-9]{1,4}\z') 'PRIVATE_EVENT_ID'
    $root=Join-Path $temp ('flitz-p1-borrow-gateway-r0-compile-'+$env:GITHUB_RUN_ID+'-'+$env:GITHUB_RUN_ATTEMPT)
    Require (-not ([IO.File]::Exists($root) -or [IO.Directory]::Exists($root))) 'PRIVATE_EXISTS'
    $null=New-Item -ItemType Directory -Path $root
    $out=Join-Path $root 'output';$scratch=Join-Path $root 'scratch'
    $null=New-Item -ItemType Directory -Path $out;$null=New-Item -ItemType Directory -Path $scratch
    $null=Dir-Chain $out;$null=Dir-Chain $scratch
    Check-OutputRoster $out -1
    $variables=@{SystemRoot='C:\Windows';WINDIR='C:\Windows';SystemDrive='C:';PATH=($bin+';'+$sdkbin+';C:\Windows\System32;C:\Windows');TEMP=$scratch;TMP=$scratch;VSLANG='1033'}
    $prefix=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    $script:compileIncludes=[string[]]($stockRoots+@((Join-Path $workspace 'clean_product')))
    $tu=[string[]]@($sources['clean_product\p1_ready_go_native_borrow_gateway_r0_compile_only.cpp'].path)
    $script:compileTuPaths=$tu
    $labels=@('borrow-gateway');$script:vectors=@()
    $script:compileObjects=[string[]]@((Join-Path $out 'borrow-gateway.obj'))
    $script:compileDependencies=[string[]]@((Join-Path $out 'borrow-gateway.json'))
    foreach($i in @(0)){
        $argv=[Collections.Generic.List[string]]::new(29)
        foreach($flag in $prefix){$argv.Add($flag)}
        foreach($macro in @('/DFLITZ_P1_BORROW_NO_CHILD_TEST_ONLY=1','/DFLITZ_P1_BORROW_PARENT_TEST_ONLY=1','/DFLITZ_P1_PARENT_CAPTURE_TEST_ONLY=1','/DFLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY=1')){$argv.Add($macro)}
        foreach($include in $script:compileIncludes){$argv.Add(('/I'+$include))}
        $argv.Add(('/Fo'+$script:compileObjects[$i]))
        $argv.Add('/sourceDependencies')
        $argv.Add($script:compileDependencies[$i])
        $argv.Add($script:compileTuPaths[$i])
        $vector=$argv.ToArray()
        Require (Test-FixedBorrowGatewayVector $vector $script:compileIncludes ($script:compileObjects[$i]) ($script:compileDependencies[$i]) ($script:compileTuPaths[$i]) $i) 'DIRECT_FIXED_VECTOR_SHAPE'
        $script:vectors+=,$vector
    }
    Require ($script:vectors.Count-eq1) 'DIRECT_ARGC'
    $results=[Collections.Generic.List[object]]::new()
    foreach($i in @(0)){
        $script:phase='COMPILE';$script:ordinal=$i
        Require-FixedNtfs $workspace;Require-FixedNtfs 'C:\';Require-FixedNtfs $root
        Repeat-Roles;foreach($chain in $chains){Repeat-Chains $chain}
        $result=Invoke-Fixed $stocks.CL.path $script:vectors[$i] $root $variables 120000
        if($result.code-ne0 -or $result.errBytes-ne0){
            $diag=[regex]::Matches(($result.stdout+"`n"+$result.stderr),'(?im)\b(?:fatal error|error|warning)\s+([CD][0-9]{4})(?::|\s)')
            $typed=@($diag | Select-Object -First 8 | ForEach-Object {$_.Groups[1].Value})
            Write-Output ('FLITZ_P1_COMPILE_DIAGNOSTIC ordinal='+$i+' matches='+$diag.Count+' codes='+($typed -join ','))
        }
        Require ($result.code-eq0 -and $result.knownClose -and $result.errBytes-eq0) 'COMPILE_RESULT'
        Require ([string]::Equals($result.stdout.Trim(),[IO.Path]::GetFileName($tu[$i]),[StringComparison]::Ordinal)) 'COMPILE_DIAGNOSTIC'
        $script:phase='OUTPUT'
        $obj=Open-Role ('OBJ'+$i) (Join-Path $out ($labels[$i]+'.obj')) 16777216L
        $dep=Open-Role ('DEP'+$i) (Join-Path $out ($labels[$i]+'.json')) 2097152L
        $ownNames=[string[]](Get-BorrowNoChildOwnNames $i)
        Require ($ownNames.Count-eq10) 'DEPS_PROJECT_ROSTER'
        $ownPaths=[Collections.Generic.List[string]]::new(10)
        foreach($name in $ownNames){
            Require ($sources.ContainsKey($name) -and $null-ne$sources[$name].stream) 'DEPS_PROJECT_ROSTER'
            $ownPaths.Add($sources[$name].path)
        }
        $own=$ownPaths.ToArray()
        Require ($own.Count-eq10) 'DEPS_PROJECT_ROSTER'
        $observed=Check-Dependencies $dep $tu[$i] $own $stockRoots
        $sections=Check-Coff $obj
        $coffObserved=Observe-BorrowNoChildCompileCoff $obj $sections
        $results.Add([pscustomobject]@{ordinal=$i;natural=$true;rc=0;directKnown=$true;objectBytes=$obj.mark.bytes;objectSHA256=$obj.sha;sections=$sections;coffObservation=$coffObserved;projectIncludes=$observed.project;stockIncludes=$observed.stock;allIncludes=$observed.total;rawIncludes=$observed.raw;stockRepeated=$observed.stockRepeat;stockRepeatsByRoot=$observed.repeatByRoot})
        Repeat-Roles;foreach($chain in $chains){Repeat-Chains $chain}
        Check-OutputRoster $out $i
    }
    $script:phase='RETIRE';Repeat-Roles;Check-OutputRoster $out 0
    Require-FixedNtfs $workspace;Require-FixedNtfs 'C:\';Require-FixedNtfs $root
    Require ($script:held.Count-eq25 -and $script:owned.Count-eq25 -and $script:hashes-eq128 -and $script:digestKnown-eq128 -and (Test-P1DigestSlotIdle) -and
             $script:auxJsonKnown-eq41 -and $script:auxEnumKnown-eq3 -and $script:auxClosed -and (Get-P1AuxSlotState)-ceq'IDLE' -and
             $script:firstBytes-le$script:modeProfile.firstCap -and $script:hashBytes-le$script:modeProfile.weightedCap) 'EXACT_HELD_SCHEDULE'
    Require (Close-FixedCfapiHeld) 'HELD_RETIRE'
    Require ($results.Count-eq1 -and $script:directCount-eq1 -and $script:directSlots.Count-eq1 -and
             $script:directSlots[0].knownClose -and $script:closed -and $script:namedMarksRepeated) 'COMPLETE'
    $sdkObserved=@([ordered]@{role='FILEAPI';bytes=$fileapi.mark.bytes;sha256=$fileapi.sha},[ordered]@{role='SDKDDKVER';bytes=$ddkver.mark.bytes;sha256=$ddkver.sha})
    $receipt=[ordered]@{state='PASS';profile='P1_BORROW_GATEWAY_R0_TEST_ONLY_COMPILE';sourceRoles=11;exactStock=10;exactSDK=2;sdkDeclaration=$sdkObserved;heldRoles=25;hashes=128;digestOwnersKnown=128;auxJsonKnown=41;auxEnumKnown=3;auxOwnerIdle=$true;testOnly=$true;standardToken='UNASSESSED';readyGoRuntime='NOT_ATTEMPTED';parentStartupRuntime='NOT_ATTEMPTED';localCaptureRuntime='NOT_ATTEMPTED';noChildRetirementRuntime='NOT_ATTEMPTED';gatewayRuntime='NOT_ATTEMPTED';fixtureRuntime='NOT_ATTEMPTED';priorFixed18='UNCHANGED';prelinkAdmission=$false;firstBytes=$script:firstBytes;weightedBytes=$script:hashBytes;compile=1;results=$results;knownClose=$true;localNtfsObserved=$true;fileIdentity='UNASSESSED';stockLoaderClosure='UNASSESSED';tree='UNASSESSED';descendantContainment='UNASSESSED';link=$false;candidateRun=$false;native=$false;store=$false;install=$false}
    Write-Output ('FLITZ_P1_BORROW_GATEWAY_COMPILE_RECEIPT '+($receipt|ConvertTo-Json -Depth 6 -Compress))
    exit 0
}catch{
    if(-not $script:closeAttempted){try{$null=Close-FixedCfapiHeld}catch{}}
    $reason=$_.Exception.Message
    if($reason-cnotin@('PATH_CLASS','PATH_NAME','PATH_LEXICAL','PATH_COMPONENT','PATH_DOS_DEVICE','DIRECTORY_ROOT','DIRECTORY_CAP','DIRECTORY_ORDER','DIRECTORY_REPEAT','HELD_GEOMETRY','HASH_CAP','HELD_EOF','AUXILIARY_RETIRE','HELD_REPEAT_MARK','ROLE_CAP','ROLE_PARENT','ROLE_EXTENT','ROLE_AGGREGATE','ROLE_PREOPEN_MARK','ROLE_PIN','ROLE_REPEAT','PE_EXTENT','PE_MZ','PE_OFFSET','PE_KIND','DIRECT_SCOPE','DIRECT_ARGC','DIRECT_FIXED_VECTOR','DIRECT_VECTOR_KAT','DIRECT_BORROW_NO_CHILD_VECTOR_KAT','DIRECT_BORROW_GATEWAY_VECTOR_KAT','DEPS_BORROW_NO_CHILD_ROSTER_KAT','AUX_OWNER_KAT','COMPILE_PROFILE_DEADLINE','COFF_OBSERVATION','DIRECT_FIXED_VECTOR_SHAPE','DIRECT_LIST_SHAPE','DIRECT_FIXED_ROLE','DIRECT_FIXED_MARK','DIRECT_START','DIRECT_READER_OWNERS','DIRECT_STREAM_BORROWS','DIRECT_BUFFER_GEOMETRY','DIRECT_READ','DIRECT_OUTPUT_CAP','DIRECT_POSITIVE_READ','DIRECT_DEADLINE','DIRECT_RETIRE','DIRECT_OWNER_RETIRE','DIRECT_AGGREGATE','HELD_CLOSE_RETRY','HELD_OWNER_MISSING','FINAL_NAMED_MARK','READ_ROLE_CAP','READ_ROLE_PIN','READ_REPEAT','DEPS_OBJECT','DEPS_KEYS','DEPS_STRING','LOCAL_NTFS','OUTPUT_ORDINAL','OUTPUT_ENUM_OWNER','OUTPUT_ENUM_CAP','OUTPUT_PARENT','OUTPUT_ROSTER','DEPS_VERSION','DEPS_SOURCE','DEPS_MODULE','DEPS_EXTERNAL_MODULE','DEPS_COUNT','DEPS_ALIAS','DEPS_ALIAS_DIAGNOSTIC_KAT','DEPS_REPEAT_SHAPE','DEPS_REPEAT_KAT','DEPS_REPEAT_CONSERVATION','DEPS_ORDINAL_KAT','DEPS_PROJECT_DUP','DEPS_OUTSIDE','DEPS_PROJECT_ROSTER','COFF_EXTENT','COFF_HEADER','COFF_REPEAT','EVENT_ENV','HOST_PROFILE','SOURCE_ROSTER','SDK_LICENSE','SDK_NOTICES','DIRECTORY_FLAGS','SDK_DECLARATION','PRIVATE_EVENT_ID','PRIVATE_EXISTS','COMPILE_RESULT','COMPILE_DIAGNOSTIC','EXACT_HELD_SCHEDULE','HELD_RETIRE')){$reason='MANAGED_UNKNOWN'}
    Write-Output ('FLITZ_P1_BORROW_GATEWAY_COMPILE_HOLD reason='+$reason+' phase='+$script:phase+' direct='+$script:directCount+' held='+$script:held.Count+' directUnknown='+[int]$script:unknownDirect+' closeKnown='+[int]$script:closed)
    if($script:closed -and -not$script:unknownDirect -and $script:openKnown -and $script:auxClosed -and $script:localRetired -and $script:eventClose){exit 78}
    exit 79
}

# Corrected original CLI: fixed two-compile prelink diagnostics only; forced HOLD, no link or candidate execution.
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
$script:modeProfile=[pscustomobject]@{finalHeld=34;hashes=304;firstCap=125811689L;weightedCap=1061106083L;arrayHashes=7;arrayCap=54577977L;roleDigestSumCap=1115684060L}
$script:arrayHashes=0;$script:arrayBytes=0L
$script:correctedDirectiveBytes=$null
$script:linkImageRaw=$null;$script:linkImageRawKnown=$false
$script:digestOwner=[pscustomobject]@{bytes=$null;hash=$null;bufferKnown=$false;hashAttempted=$false;hashKnown=$false;clearAttempted=$false;disposeAttempted=$false}
$script:digestKnown=0
$script:manifestOwner=[pscustomobject]@{bytes=$null;text=$null;input=$null;reader=$null;bytesKnown=$false;inputAttempted=$false;inputKnown=$false;readerAttempted=$false;readerKnown=$false;readerCloseAttempted=$false;inputCloseAttempted=$false;clearAttempted=$false}
$script:manifestKnown=0
$script:archiveRows=0;$script:archiveHeaderBytes=0L
$script:openKnown=$true;$script:auxClosed=$true;$script:localRetired=$true;$script:eventClose=$true
$script:closeAttempted=$false;$script:closed=$false;$script:namedMarksRepeated=$false
$script:hashes=0;$script:hashBytes=0L;$script:firstBytes=0L
$script:ordinal=0;$script:directCount=0;$script:directBytes=0L;$script:unknownDirect=$false
# Fixed direct custody slots and all capture state before any Start.
$script:directSlots=[Collections.Generic.List[object]]::new(3)
for($slotIndex=0;$slotIndex-lt3;$slotIndex++){
    $capture=@(
      [pscustomobject]@{stream=$null;buffer=[byte[]]::new(1048577);limit=1048576;used=0;eof=$false;task=$null}
      [pscustomobject]@{stream=$null;buffer=[byte[]]::new(65537);limit=65536;used=0;eof=$false;task=$null}
    )
    $script:directSlots.Add([pscustomobject]@{ordinal=$slotIndex;used=$false;start=$null;process=$null;watch=[Diagnostics.Stopwatch]::new();startAttempted=$false;stdoutReader=$null;stderrReader=$null;states=$capture;exitKnown=$false;stdoutCloseAttempted=$false;stdoutClosed=$false;stderrCloseAttempted=$false;stderrClosed=$false;processCloseAttempted=$false;processClosed=$false;knownClose=$false})
}
$script:auxOwner=[pscustomobject]@{kind='NONE';owner=$null;bytes=$null;acquireAttempted=$false;disposeAttempted=$false;ownerClosed=$false;clearAttempted=$false;arrayCleared=$false}
$script:auxJsonKnown=0;$script:auxEnumKnown=0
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
             (($kind-ceq'JSON' -and $bytes-is[byte[]] -and $bytes.Length-ge1 -and $bytes.Length-le2097152 -and $script:auxJsonKnown-lt42) -or
              ($kind-ceq'ENUM' -and $null-eq$bytes -and $script:auxEnumKnown-lt6))) 'AUXILIARY_RETIRE'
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
function Test-P1ManifestSlotIdle{
    $q=$script:manifestOwner
    return ($null-eq$q.bytes -and $null-eq$q.text -and $null-eq$q.input -and $null-eq$q.reader -and
            -not$q.bytesKnown -and -not$q.inputAttempted -and -not$q.inputKnown -and
            -not$q.readerAttempted -and -not$q.readerKnown -and -not$q.readerCloseAttempted -and
            -not$q.inputCloseAttempted -and -not$q.clearAttempted)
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
            Require ($script:buildWatch.ElapsedMilliseconds-lt420000) 'LINK_PROFILE_DEADLINE'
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
function Invoke-Fixed([string]$exe,[string[]]$arguments,[string]$cwd,[hashtable]$variables,[int]$milliseconds){
    # Fixed same-job compile twice then link once; no candidate execution.
    $roleOrder=@('CL','CL','LINK')
    Require (-not $script:unknownDirect -and $script:ordinal-eq$script:directCount -and
             $script:directCount-ge0 -and $script:directCount-lt$roleOrder.Count -and
             $script:buildWatch.ElapsedMilliseconds-lt420000) 'DIRECT_SCOPE'
    $expectedRole=$roleOrder[$script:directCount]
    $expectedMs=120000
    $vectorOrdinal=$script:directCount
    Require ($script:directSlots.Count-eq3) 'DIRECT_SCOPE'
    $directSlot=$script:directSlots[$vectorOrdinal]
    Require ($directSlot.ordinal-eq$vectorOrdinal -and -not$directSlot.used -and $null-eq$directSlot.process -and
             $null-eq$directSlot.stdoutReader -and $null-eq$directSlot.stderrReader -and $directSlot.states.Count-eq2) 'DIRECT_SCOPE'
    $expectedArgc=25
    if($vectorOrdinal-lt2){
        Require (Test-FixedCompileVector $arguments $script:compileIncludes ($script:compileObjects[$vectorOrdinal]) ($script:compileDependencies[$vectorOrdinal]) ($script:compileTuPaths[$vectorOrdinal])) 'DIRECT_FIXED_VECTOR_SHAPE'
    }else{
        $expectedArgc=23
        Require ($vectorOrdinal-eq2 -and (Test-FixedLinkVector $arguments $script:linkObjects $script:linkLibraries $script:linkRoots $script:linkImage)) 'DIRECT_LINK_VECTOR_SHAPE'
    }
    Require ($arguments.Count-eq$expectedArgc -and $script:vectors[$vectorOrdinal].Count-eq$expectedArgc) 'DIRECT_ARGC' 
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
    for($i=0;$i-lt$expectedArgc;$i++){Require ($start.ArgumentList[$i]-ceq$arguments[$i]) 'DIRECT_LIST_SHAPE'}
    if($vectorOrdinal-lt2){Write-Host ('FLITZ_P1_ARGV_ADMITTED ordinal='+$vectorOrdinal+' managed_list=25 flags=16 includes=5 suffix=4 source_index=24 raw=NO os_argv=UNOBSERVED')}
    else{Write-Host 'FLITZ_P1_LINK_ARGV_ADMITTED ordinal=2 managed_list=23 flags=10 output=1 objects=2 libraries=7 roots=3 raw=NO os_argv=UNOBSERVED'}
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
        Require ($watch.ElapsedMilliseconds -lt $milliseconds -and $script:buildWatch.ElapsedMilliseconds-lt420000) 'DIRECT_DEADLINE'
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
        $globalMs=$script:buildWatch.ElapsedMilliseconds;$globalGood=$globalMs-lt420000
        if($globalGood){
            $wait0Called=$true;$wait0Good=$p.WaitForExit(0);$waitGood=$wait0Good
            if(-not $wait0Good){
                $preWaitLocal=$watch.ElapsedMilliseconds;$preWaitGlobal=$script:buildWatch.ElapsedMilliseconds
                $remaining=[Math]::Min([long]$milliseconds-$preWaitLocal,420000L-$preWaitGlobal)
                $bounded=[Math]::Min(250L,$remaining-1L)
                if($bounded-gt0){
                    $waitBound=[int]$bounded;$waitCalled=$true;$waitGood=$p.WaitForExit($waitBound)
                }
            }
        }
    }
    $postLocal=$watch.ElapsedMilliseconds;$postGlobal=$script:buildWatch.ElapsedMilliseconds
    $postGood=$postLocal-lt$milliseconds -and $postGlobal-lt420000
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
    $ownerWithin=$ownerLocal-lt$milliseconds -and $ownerGlobal-lt420000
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
    Require ($script:directBytes -le (3342336L-$result.outBytes-$result.errBytes)) 'DIRECT_AGGREGATE'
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
        $owner=$script:owned[$i]
        if($null-eq$owner.stream){return $false}
        try{$owner.stream.Dispose();$owner.stream=$null}catch{return $false}
    }
    $script:closed=$true
    # All managed owners are known closed before repeating any final name.
    # No reopened body, delete, cleanup or stronger file-ID claim.
    foreach($r in $script:held){
        try{
            Repeat-Chains $r.parents
            Require (Same-Mark $r.mark (Path-Mark $r.path $false)) 'FINAL_NAMED_MARK'
        }catch{return $false}
    }
    $script:namedMarksRepeated=$true
    return $true
}

function Read-Role($r,[long]$cap){
    Require ($r.mark.bytes-gt0 -and $r.mark.bytes-le$cap -and $cap-in@(2097152L,16777216L)) 'READ_ROLE_CAP'
    Require ((Held-Digest $r)-ceq$r.sha) 'READ_REPEAT'
    $v=[byte[]]::new([int]$r.mark.bytes);$r.stream.Position=0;$r.stream.ReadExactly($v,0,$v.Length)
    Require ($r.stream.ReadByte()-eq-1 -and $script:arrayHashes-lt$script:modeProfile.arrayHashes -and
             $script:arrayBytes-le($script:modeProfile.arrayCap-$v.Length)) 'READ_ROLE_PIN'
    $script:arrayHashes+=1;$script:arrayBytes+=$v.Length
    Require ((Sha $v)-ceq$r.sha) 'READ_ROLE_PIN'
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
    Require ($ordinal-in@(-1,0,1,2)) 'OUTPUT_ORDINAL'
    [string[]]$expected=@()
    if($ordinal-eq0){$expected=@('cli.json','cli.obj')}
    elseif($ordinal-eq1){$expected=@('cli.json','cli.obj','core.json','core.obj')}
    elseif($ordinal-eq2){$expected=@('cli.json','cli.obj','core.json','core.obj','flitz.exe')}
    $names=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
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
            Require ($name-cin$expected -and $names.Add($name)) 'OUTPUT_ROSTER'
            $null=Path-Mark $p $false
        }
        Require ($eof -and $names.Count-eq$expected.Count) 'OUTPUT_ROSTER'
    }finally{
        if($null-ne$script:auxOwner.owner){Complete-P1AuxOwner;$enumerator=$null}
    }
}
function Get-DependencyPathClass([string]$path,[string[]]$own,[string[]]$stockRoots){
    Require (-not [string]::IsNullOrEmpty($path) -and $null-ne$own -and $own.Count-ge1 -and $own.Count-le4 -and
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
    if($total-lt1 -or $total-gt2048 -or $rawCount-ne$total -or $projectCount-lt1 -or $projectCount-gt4 -or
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
             $total-le2048 -and $null-ne$own -and $own.Count-ge1 -and $own.Count-le4 -and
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
function A-NumberFault([byte[]]$h,[int]$off,[int]$len,[int]$radix,[bool]$blank){
    $field=switch($off){16{'DATE'} 28{'UID'} 34{'GID'} 40{'MODE'} 48{'SIZE'} default{throw 'ARCHIVE_NUMBER_SHAPE'}}
    Require ($null-ne$h -and $h.Length-eq60 -and (($off-eq16 -and $len-eq12 -and $radix-eq10 -and $blank) -or
        ($off-in@(28,34) -and $len-eq6 -and $radix-eq10 -and $blank) -or ($off-eq40 -and $len-eq8 -and $radix-eq8 -and $blank) -or
        ($off-eq48 -and $len-eq10 -and $radix-eq10 -and -not$blank))) 'ARCHIVE_NUMBER_SHAPE'
    [int]$digits=0;$padding=$false;$signed=$false
    for($p=0;$p-lt$len;$p++){
        $v=[int]$h[$off+$p]
        if($off-eq16 -and $p-eq0 -and $v-in@(43,45)){$signed=$true;continue}
        if($v-eq32){$padding=$true;continue}
        if(-not$padding -and $v-ge48 -and $v-lt(48+$radix)){$digits+=1;continue}
        $class=if($v-ge48 -and $v-lt(48+$radix)){'DIGIT_VALID'}elseif($v-ge48 -and $v-le57){'DIGIT_RADIX'}elseif($v-in@(43,45)){'SIGN'}elseif($v-eq0){'NUL'}elseif($v-lt128){'ASCII_OTHER'}else{'NONASCII'}
        return ("field=$field offset=$off width=$len radix=$radix blankAllowed="+[int]$blank+" position=$p class=$class padding="+[int]$padding+" digits=$digits")
    }
    if($digits-eq0 -and ($signed -or -not$blank)){$class=if($signed){'SIGN_NO_DIGITS'}else{'ALL_SPACE'};return ("field=$field offset=$off width=$len radix=$radix blankAllowed="+[int]$blank+" position=$len class=$class padding=1 digits=0")}
    return ''
}
function A-EmitNumberFault([byte[]]$h,[int]$off,[int]$len,[int]$radix,[bool]$blank,[int]$stock,[int]$member){
    Require ($stock-in@(6,7,8,11,12,13,14) -and $member-ge0 -and $member-lt65536) 'ARCHIVE_NUMBER_SHAPE'
    $fact=A-NumberFault $h $off $len $radix $blank
    Require ($fact-is[string] -and $fact.Length-gt0 -and $fact.Length-le180) 'ARCHIVE_NUMBER'
    Write-Host ("FLITZ_P1_LINK_STOCK_ARCHIVE_NUMBER_DIAG stock=$stock member=$member "+$fact+' raw=NO')
}
function A-Number([byte[]]$header,[int]$offset,[int]$length,[int]$radix,[bool]$blankAllowed,[int]$stockOrdinal=-1,[int]$memberOrdinal=-1){
    Require ($null-ne$header -and $header.Length-eq60 -and $offset-ge0 -and
             $length-ge1 -and $length-le12 -and $offset-le(60-$length) -and
             $radix-in@(8,10)) 'ARCHIVE_NUMBER_SHAPE'
    [long]$value=0;[int]$digits=0;$padding=$false;[long]$sign=1;$signed=$false
    $date=$offset-eq16 -and $length-eq12 -and $radix-eq10 -and $blankAllowed
    for($i=0;$i-lt$length;$i++){
        $v=[int]$header[$offset+$i]
        if($date -and $i-eq0 -and $v-in@(43,45)){$signed=$true;if($v-eq45){$sign=-1};continue}
        if($v-eq32){$padding=$true;continue}
        if($stockOrdinal-ge0 -and -not(-not$padding -and $v-ge48 -and $v-lt(48+$radix))){A-EmitNumberFault $header $offset $length $radix $blankAllowed $stockOrdinal $memberOrdinal}
        Require (-not$padding -and $v-ge48 -and $v-lt(48+$radix)) 'ARCHIVE_NUMBER'
        $value=$value*$radix+($v-48);$digits+=1
    }
    $admitted=$digits-gt0 -or ($blankAllowed -and -not$signed)
    if($stockOrdinal-ge0 -and -not$admitted){A-EmitNumberFault $header $offset $length $radix $blankAllowed $stockOrdinal $memberOrdinal}
    Require $admitted 'ARCHIVE_NUMBER'
    return ($sign*$value)
}
function A-Name([byte[]]$header){
    Require ($null-ne$header -and $header.Length-eq60) 'ARCHIVE_NAME'
    for($i=0;$i-lt16;$i++){Require ($header[$i]-ge32 -and $header[$i]-le126) 'ARCHIVE_NAME'}
    $name=[Text.Encoding]::ASCII.GetString($header,0,16).TrimEnd([char]32)
    Require ($name.Length-ge1 -and $name[0]-ne[char]32) 'ARCHIVE_NAME'
    return $name
}
# Failure-only single-read pad class; no raw byte or location.
function A-PadClass([int]$value){
    Require ($value-ge-1 -and $value-le255) 'ARCHIVE_PAD'
    if($value-eq-1){return 'EOF'}
    if($value-eq0){return 'NUL'}
    if($value-eq10){return 'LF'}
    if($value-eq13){return 'CR'}
    if($value-eq32){return 'SPACE'}
    if($value-lt128){return 'ASCII_OTHER'}
    return 'NONASCII'
}
# Only the fixed hosted UCRT metadata census may accept the measured NUL at
# completed member index 4. A real following header must still fit and parse.
function A-PadAdmitted([int]$value,[int]$stock,[int]$member,[long]$afterPad,[bool]$ucrtCensusScope){
    if($value-eq10){return $true}
    return ($value-eq0 -and $ucrtCensusScope -and $stock-eq14 -and $member-eq4 -and $afterPad-ge60)
}
function Read-ArchiveLayout([IO.Stream]$stream,[long]$extent,[int]$cap,[int]$stockOrdinal=-1,[bool]$ucrtCensusScope=$false,[bool]$emitPadFault=$true){
    Require ($null-ne$stream -and $stream.CanRead -and $stream.CanSeek -and $extent-ge8 -and
             $extent-le16777216L -and $stream.Length-eq$extent -and $cap-ge3 -and $cap-le65536) 'ARCHIVE_EXTENT'
    $magic=[byte[]]::new(8);$header=[byte[]]::new(60);$stream.Position=0
    $stream.ReadExactly($magic,0,8)
    Require ([Text.Encoding]::ASCII.GetString($magic)-ceq("!<arch>"+[char]10)) 'ARCHIVE_MAGIC'
    [long]$position=8;[long]$longSize=-1;[int]$members=0;[int]$objects=0;[int]$pads=0;[int]$longReferences=0
    $ucrtMember4Nul=$false
    while($position-lt$extent){
        Require ($script:buildWatch.ElapsedMilliseconds-lt180000) 'STOCK_DEADLINE'
        Require ($members-lt$cap -and $position%2-eq0 -and $position-le($extent-60)) 'ARCHIVE_HEADER_EXTENT'
        $stream.Position=$position;$stream.ReadExactly($header,0,60)
        Require ($header[58]-eq96 -and $header[59]-eq10) 'ARCHIVE_HEADER_END'
        $name=A-Name $header
        $null=A-Number $header 16 12 10 $true $stockOrdinal $members
        $null=A-Number $header 28 6 10 $true $stockOrdinal $members
        $null=A-Number $header 34 6 10 $true $stockOrdinal $members
        $null=A-Number $header 40 8 8 $true $stockOrdinal $members
        $size=A-Number $header 48 10 10 $false $stockOrdinal $members
        $data=$position+60L
        Require ($size-ge0 -and $size-le($extent-$data)) 'ARCHIVE_MEMBER_EXTENT'
        if($members-lt2){
            Require ($name-ceq'/' -and $size-ge(4L+4L*$members)) 'ARCHIVE_LINKER_ORDER'
        }elseif($name-ceq'//'){
            Require ($members-eq2 -and $longSize-eq-1) 'ARCHIVE_LONG_ORDER'
            $longSize=$size
        }else{
            Require ($size-ge20) 'ARCHIVE_OBJECT_EXTENT'
            if($name.StartsWith('/',[StringComparison]::Ordinal)){
                Require ($name-cmatch'\A/[0-9]{1,15}\z' -and $longSize-gt0) 'ARCHIVE_LONG_REFERENCE'
                [long]$reference=0
                foreach($ch in $name.Substring(1).ToCharArray()){$reference=$reference*10L+([int]$ch-48)}
                Require ($reference-lt$longSize) 'ARCHIVE_LONG_REFERENCE'
                $longReferences+=1
            }else{
                Require ($name.EndsWith('/',[StringComparison]::Ordinal) -and $name.Length-ge2 -and
                         $name.IndexOf('/')-eq($name.Length-1)) 'ARCHIVE_MEMBER_NAME'
            }
            $objects+=1
        }
        $members+=1;$position=$data+$size
        # A following member starts aligned; an absent final pad is not a new member.
        if($position%2-ne0 -and $position-lt$extent){
            $stream.Position=$position
            $pad=[int]$stream.ReadByte()
            $padAdmitted=A-PadAdmitted $pad $stockOrdinal ($members-1) ($extent-$position-1L) $ucrtCensusScope
            if(-not$padAdmitted -and $stockOrdinal-ge0 -and $emitPadFault){
                Require ($stockOrdinal-in@(6,7,8,11,12,13,14) -and $members-ge1 -and $members-le65536) 'ARCHIVE_PAD'
                Write-Host ("FLITZ_P1_LINK_STOCK_ARCHIVE_PAD_DIAG stock=$stockOrdinal member="+($members-1)+" class="+(A-PadClass $pad)+' raw=NO')
            }
            Require $padAdmitted 'ARCHIVE_PAD'
            if($pad-eq0){Require (-not$ucrtMember4Nul) 'ARCHIVE_PAD';$ucrtMember4Nul=$true}
            $position+=1;$pads+=1
        }
    }
    Require ($position-eq$extent -and $members-ge3 -and $objects-gt0 -and
             $members-eq(2+$objects+[int]($longSize-ge0))) 'ARCHIVE_ROSTER'
    $stream.Position=$extent
    Require ($stream.ReadByte()-eq-1 -and $stream.Length-eq$extent) 'ARCHIVE_EOF'
    return [pscustomobject]@{members=$members;objects=$objects;longnames=[bool]($longSize-ge0);longReferences=$longReferences;pads=$pads;metadataBytes=(8L+60L*$members+$pads);ucrtMember4Nul=$ucrtMember4Nul}
}
# Complete fixed-role diagnostic metadata only. Nibble zero means no non-LF
# alignment occurrence; 1..5 are closed classes, never raw archive bytes.
function A-PadCode([int]$value){
    Require ($value-ge0 -and $value-le255) 'ARCHIVE_PAD'
    if($value-eq10){return 0}
    if($value-eq0){return 1}
    if($value-eq32){return 2}
    if($value-eq13){return 3}
    if($value-lt128){return 4}
    return 5
}
function Pack-PadCodes([byte[]]$codes,[int]$members){
    Require ($null-ne$codes -and $members-ge3 -and $members-le65536 -and
             $codes.Length-ge$members -and $codes.Length-le65536) 'ARCHIVE_SHADOW_VECTOR'
    $extent=[int][Math]::Ceiling($members/2.0)
    $packed=[byte[]]::new($extent);$counts=[int[]]::new(6)
    for($i=0;$i-lt$codes.Length;$i++){
        if(($i-band1023)-eq0){Require ($script:buildWatch.ElapsedMilliseconds-lt180000) 'STOCK_DEADLINE'}
        $code=[int]$codes[$i]
        if($i-ge$members){Require ($code-eq0) 'ARCHIVE_SHADOW_VECTOR';continue}
        Require ($code-ge0 -and $code-le5) 'ARCHIVE_SHADOW_VECTOR'
        $counts[$code]+=1
        $slot=[int]($i-shr1)
        if(($i-band1)-eq0){$packed[$slot]=[byte]$code}
        else{$packed[$slot]=[byte]($packed[$slot]-bor($code-shl4))}
    }
    Require (($members%2-eq0 -or ($packed[$extent-1]-band240)-eq0) -and
             ($counts[0]+$counts[1]+$counts[2]+$counts[3]+$counts[4]+$counts[5])-eq$members) 'ARCHIVE_SHADOW_VECTOR'
    return [pscustomobject]@{bytes=$packed;counts=$counts;nonLF=($members-$counts[0])}
}
function Read-UcrtPadShadow([IO.Stream]$stream,[long]$extent,[int]$cap,[bool]$realScope){
    $stockOrdinal=if($realScope){14}else{-1}
    Require ($null-ne$stream -and $stream.CanRead -and $stream.CanSeek -and $extent-ge8 -and
             $extent-le16777216L -and $stream.Length-eq$extent -and $cap-ge3 -and $cap-le65536) 'ARCHIVE_EXTENT'
    $magic=[byte[]]::new(8);$header=[byte[]]::new(60);$stream.Position=0
    $stream.ReadExactly($magic,0,8)
    Require ([Text.Encoding]::ASCII.GetString($magic)-ceq("!<arch>"+[char]10)) 'ARCHIVE_MAGIC'
    [long]$position=8;[long]$longSize=-1;[int]$members=0;[int]$objects=0;[int]$pads=0;[int]$longReferences=0
    $codeArray=[byte[]]::new($cap)
    while($position-lt$extent){
        Require ($script:buildWatch.ElapsedMilliseconds-lt180000) 'STOCK_DEADLINE'
        Require ($members-lt$cap -and $position%2-eq0 -and $position-le($extent-60)) 'ARCHIVE_HEADER_EXTENT'
        $stream.Position=$position;$stream.ReadExactly($header,0,60)
        Require ($header[58]-eq96 -and $header[59]-eq10) 'ARCHIVE_HEADER_END'
        $name=A-Name $header
        $null=A-Number $header 16 12 10 $true $stockOrdinal $members
        $null=A-Number $header 28 6 10 $true $stockOrdinal $members
        $null=A-Number $header 34 6 10 $true $stockOrdinal $members
        $null=A-Number $header 40 8 8 $true $stockOrdinal $members
        $size=A-Number $header 48 10 10 $false $stockOrdinal $members
        $data=$position+60L
        Require ($size-ge0 -and $size-le($extent-$data)) 'ARCHIVE_MEMBER_EXTENT'
        if($members-lt2){
            Require ($name-ceq'/' -and $size-ge(4L+4L*$members)) 'ARCHIVE_LINKER_ORDER'
        }elseif($name-ceq'//'){
            Require ($members-eq2 -and $longSize-eq-1) 'ARCHIVE_LONG_ORDER'
            $longSize=$size
        }else{
            Require ($size-ge20) 'ARCHIVE_OBJECT_EXTENT'
            if($name.StartsWith('/',[StringComparison]::Ordinal)){
                Require ($name-cmatch'\A/[0-9]{1,15}\z' -and $longSize-gt0) 'ARCHIVE_LONG_REFERENCE'
                [long]$reference=0
                foreach($ch in $name.Substring(1).ToCharArray()){$reference=$reference*10L+([int]$ch-48)}
                Require ($reference-lt$longSize) 'ARCHIVE_LONG_REFERENCE'
                $longReferences+=1
            }else{
                Require ($name.EndsWith('/',[StringComparison]::Ordinal) -and $name.Length-ge2 -and
                         $name.IndexOf('/')-eq($name.Length-1)) 'ARCHIVE_MEMBER_NAME'
            }
            $objects+=1
        }
        $members+=1;$position=$data+$size
        # Diagnostic traversal only, never archive acceptance: one alignment
        # byte may be classified only if a real following full header fits.
        if($position%2-ne0 -and $position-lt$extent){
            $stream.Position=$position
            $pad=[int]$stream.ReadByte()
            $code=A-PadCode $pad
            if($code-ne0){Require (($extent-$position-1L)-ge60) 'ARCHIVE_PAD'}
            $codeArray[$members-1]=[byte]$code
            $position+=1;$pads+=1
        }
    }
    Require ($position-eq$extent -and $members-ge3 -and $objects-gt0 -and
             $members-eq(2+$objects+[int]($longSize-ge0))) 'ARCHIVE_ROSTER'
    $stream.Position=$extent
    Require ($stream.ReadByte()-eq-1 -and $stream.Length-eq$extent) 'ARCHIVE_EOF'
    $packed=Pack-PadCodes $codeArray $members
    Require ($packed.nonLF-le$pads -and $pads-le$members) 'ARCHIVE_SHADOW_VECTOR'
    return [pscustomobject]@{members=$members;objects=$objects;longnames=[bool]($longSize-ge0);longReferences=$longReferences;pads=$pads;metadataBytes=(8L+60L*$members+$pads);packed=$packed.bytes;counts=$packed.counts;nonLF=$packed.nonLF}
}
function New-ArchiveFixture([string[]]$names,[int[]]$sizes,[bool]$finalPad){
    Require ($names.Count-eq$sizes.Count -and $names.Count-ge1 -and $names.Count-le8) 'ARCHIVE_KAT_SHAPE'
    $out=[Collections.Generic.List[byte]]::new()
    $out.AddRange([Text.Encoding]::ASCII.GetBytes("!<arch>"+[char]10))
    for($i=0;$i-lt$names.Count;$i++){
        Require ($names[$i].Length-ge1 -and $names[$i].Length-le16 -and $sizes[$i]-ge0 -and $sizes[$i]-le40) 'ARCHIVE_KAT_SHAPE'
        $head=$names[$i].PadRight(16)+('0'.PadRight(12))+(' '.PadRight(6))+(' '.PadRight(6))+('0'.PadRight(8))+($sizes[$i].ToString([Globalization.CultureInfo]::InvariantCulture).PadRight(10))+[char]96+[char]10
        Require ($head.Length-eq60) 'ARCHIVE_KAT_SHAPE'
        $out.AddRange([Text.Encoding]::ASCII.GetBytes($head))
        if($sizes[$i]-gt0){$out.AddRange([byte[]]::new($sizes[$i]))}
        if($sizes[$i]%2-ne0 -and ($i-lt($names.Count-1) -or $finalPad)){$out.Add([byte]10)}
    }
    return ,$out.ToArray()
}
function Test-ArchiveBytes([byte[]]$raw,[int]$cap,[int]$stockOrdinal=-1,[bool]$ucrtCensusScope=$false){
    $stream=$null;$known=$false
    try{
        $stream=[IO.MemoryStream]::new($raw,$false)
        $result=Read-ArchiveLayout $stream $raw.Length $cap $stockOrdinal $ucrtCensusScope $false
    }finally{
        if($null-ne$stream){$stream.Dispose();$known=$true}
    }
    Require $known 'ARCHIVE_KAT_OWNER'
    return $result
}
function Test-ArchiveLayoutKat{
    $plain=New-ArchiveFixture @('/','/','a.obj/') @(4,8,20) $false
    $withLong=New-ArchiveFixture @('/','/','//','/0') @(4,8,2,21) $true
    $odd=New-ArchiveFixture @('/','/','a.obj/') @(4,8,21) $false
    $padded=New-ArchiveFixture @('/','/','a.obj/') @(4,8,21) $true
    $good=@(
        [pscustomobject]@{raw=$plain;members=3;objects=1;longnames=0;references=0;pads=0}
        [pscustomobject]@{raw=$withLong;members=4;objects=1;longnames=1;references=1;pads=1}
        [pscustomobject]@{raw=$odd;members=3;objects=1;longnames=0;references=0;pads=0}
        [pscustomobject]@{raw=$padded;members=3;objects=1;longnames=0;references=0;pads=1}
    )
    foreach($row in $good){
        $q=Test-ArchiveBytes $row.raw 8
        Require ($q.members-eq$row.members -and $q.objects-eq$row.objects -and [int]$q.longnames-eq$row.longnames -and
                 $q.longReferences-eq$row.references -and $q.pads-eq$row.pads -and $q.metadataBytes-eq(8+60*$q.members+$q.pads)) 'ARCHIVE_KAT'
    }
    # All mutations are invented tiny arrays. No filesystem, provider or tool.
    $bad=[Collections.Generic.List[object]]::new()
    $changes=@(
        [pscustomobject]@{offset=0;value=0;reason='ARCHIVE_MAGIC'}
        [pscustomobject]@{offset=66;value=0;reason='ARCHIVE_HEADER_END'}
        [pscustomobject]@{offset=56;value=120;reason='ARCHIVE_NUMBER'}
        [pscustomobject]@{offset=8;value=65;reason='ARCHIVE_LINKER_ORDER'}
        [pscustomobject]@{offset=8;value=127;reason='ARCHIVE_NAME'}
    )
    foreach($change in $changes){
        $copy=[byte[]]$plain.Clone();$copy[$change.offset]=[byte]$change.value
        $bad.Add([pscustomobject]@{raw=$copy;cap=8;reason=$change.reason})
    }
    $copy=[byte[]]$plain.Clone();$copy[188]=[byte]57; # final member size first digit, extent no longer fits
    $bad.Add([pscustomobject]@{raw=$copy;cap=8;reason='ARCHIVE_MEMBER_EXTENT'})
    $copy=[byte[]]$padded.Clone();$copy[$copy.Length-1]=[byte]0
    $bad.Add([pscustomobject]@{raw=$copy;cap=8;reason='ARCHIVE_PAD'})
    $bad.Add([pscustomobject]@{raw=([byte[]]($plain+0));cap=8;reason='ARCHIVE_HEADER_EXTENT'})
    $bad.Add([pscustomobject]@{raw=(New-ArchiveFixture @('/','/','/0') @(4,8,20) $false);cap=8;reason='ARCHIVE_LONG_REFERENCE'})
    $bad.Add([pscustomobject]@{raw=(New-ArchiveFixture @('/','/','//','/2') @(4,8,2,20) $false);cap=8;reason='ARCHIVE_LONG_REFERENCE'})
    $bad.Add([pscustomobject]@{raw=(New-ArchiveFixture @('/','/','a.obj/','//') @(4,8,20,2) $false);cap=8;reason='ARCHIVE_LONG_ORDER'})
    $bad.Add([pscustomobject]@{raw=(New-ArchiveFixture @('/','/','a.obj/') @(4,8,19) $false);cap=8;reason='ARCHIVE_OBJECT_EXTENT'})
    $bad.Add([pscustomobject]@{raw=(New-ArchiveFixture @('/','/','a.obj') @(4,8,20) $false);cap=8;reason='ARCHIVE_MEMBER_NAME'})
    $bad.Add([pscustomobject]@{raw=(New-ArchiveFixture @('/','/','/<HYBRIDMAP>/') @(4,8,20) $false);cap=8;reason='ARCHIVE_LONG_REFERENCE'})
    $bad.Add([pscustomobject]@{raw=$withLong;cap=3;reason='ARCHIVE_HEADER_EXTENT'})
    $bad.Add([pscustomobject]@{raw=[byte[]](33,60,97,114,99,104,62,10);cap=8;reason='ARCHIVE_ROSTER'})
    [int]$refused=0
    foreach($q in $bad){
        try{$null=Test-ArchiveBytes $q.raw $q.cap;throw 'ARCHIVE_KAT_ADMITTED'}
        catch{if($_.Exception.Message-cne$q.reason){throw};$refused+=1}
    }
    Require ($good.Count-eq4 -and $bad.Count-eq16 -and $refused-eq16) 'ARCHIVE_KAT'
    Write-Output 'FLITZ_P1_LINK_STOCK_ARCHIVE_SYNTHETIC positives=4 refused=16 layout_only=YES file_io=NO process=NO'
}
function Test-NumberFaultKat{
    $h=[byte[]]::new(60)
    $rows=@(
        @(16,12,10,$true,1,45,'DATE','SIGN',0,1),
        @(28,6,10,$true,2,49,'UID','DIGIT_VALID',1,0),
        @(34,6,10,$true,0,0,'GID','NUL',0,0),
        @(40,8,8,$true,0,56,'MODE','DIGIT_RADIX',0,0),
        @(48,10,10,$false,0,65,'SIZE','ASCII_OTHER',0,0),
        @(48,10,10,$false,0,128,'SIZE','NONASCII',0,0),
        @(48,10,10,$false,10,32,'SIZE','ALL_SPACE',1,0),
        @(40,8,8,$true,2,55,'MODE','DIGIT_VALID',1,1),
        @(16,12,10,$true,12,32,'DATE','SIGN_NO_DIGITS',1,0),
        @(28,6,10,$true,0,43,'UID','SIGN',0,0),
        @(34,6,10,$true,0,45,'GID','SIGN',0,0),
        @(40,8,8,$true,0,43,'MODE','SIGN',0,0),
        @(48,10,10,$false,0,45,'SIZE','SIGN',0,0),
        @(16,12,10,$true,1,43,'DATE','SIGN',0,0),
        @(16,12,10,$true,2,49,'DATE','DIGIT_VALID',1,0)
    )
    foreach($q in $rows){
        for($k=0;$k-lt60;$k++){$h[$k]=32}
        if($q[9]-eq1){$h[$q[0]]=49}
        if($q[6]-ceq'DATE' -and $q[9]-eq0){$h[16]=45}
        if($q[4]-lt$q[1]){$h[$q[0]+$q[4]]=[byte]$q[5]}
        $want="field="+$q[6]+" offset="+$q[0]+" width="+$q[1]+" radix="+$q[2]+" blankAllowed="+[int]$q[3]+" position="+$q[4]+" class="+$q[7]+" padding="+$q[8]+" digits="+$q[9]
        Require ((A-NumberFault $h $q[0] $q[1] $q[2] $q[3])-ceq$want) 'ARCHIVE_KAT'
        try{$null=A-Number $h $q[0] $q[1] $q[2] $q[3];throw 'ARCHIVE_KAT_ADMITTED'}catch{if($_.Exception.Message-cne'ARCHIVE_NUMBER'){throw}}
    }
    for($k=0;$k-lt60;$k++){$h[$k]=32}
    Require ((A-NumberFault $h 28 6 10 $true)-ceq'' -and (A-Number $h 28 6 10 $true)-eq0) 'ARCHIVE_KAT'
    $h[48]=49
    Require ((A-NumberFault $h 48 10 10 $false)-ceq'' -and (A-Number $h 48 10 10 $false)-eq1) 'ARCHIVE_KAT'
    for($k=0;$k-lt60;$k++){$h[$k]=32}
    $h[17]=49
    foreach($v in 43,45){$h[16]=$v;$want=if($v-eq43){1L}else{-1L};Require ((A-NumberFault $h 16 12 10 $true)-ceq'' -and (A-Number $h 16 12 10 $true)-eq$want) 'ARCHIVE_KAT'}
    Write-Host 'FLITZ_P1_LINK_STOCK_ARCHIVE_NUMBER_SYNTHETIC positives=4 refused=15 raw=NO'
}
function Test-PadClassKat{
    $values=@(-1,0,10,13,32,65,127,128,255)
    $classes=@('EOF','NUL','LF','CR','SPACE','ASCII_OTHER','ASCII_OTHER','NONASCII','NONASCII')
    for($i=0;$i-lt$values.Count;$i++){Require ((A-PadClass $values[$i])-ceq$classes[$i]) 'ARCHIVE_KAT'}
    foreach($v in -2,256){
        try{$null=A-PadClass $v;throw 'ARCHIVE_KAT_ADMITTED'}catch{if($_.Exception.Message-cne'ARCHIVE_PAD'){throw}}
    }
    Write-Host 'FLITZ_P1_LINK_STOCK_ARCHIVE_PAD_SYNTHETIC positives=9 refused=2 raw=NO acceptance_change=NO'
}
function Test-UcrtMember4PadKat{
    # Authored six-member layout. Member index 4 has exactly one odd-pad byte;
    # next member begins at 382 and must independently parse to exact EOF.
    $names=@('/','/','a.obj/','b.obj/','c.obj/','d.obj/')
    $raw=New-ArchiveFixture $names @(4,8,20,20,21,20) $false
    Require ($raw.Length-eq462 -and $raw[381]-eq10) 'ARCHIVE_KAT'
    $nul=[byte[]]$raw.Clone();$nul[381]=0
    $lf=Test-ArchiveBytes $raw 8
    $n=Test-ArchiveBytes $nul 8 14 $true
    Require ($lf.members-eq6 -and $lf.objects-eq4 -and $lf.pads-eq1 -and $lf.metadataBytes-eq369 -and
             -not$lf.ucrtMember4Nul -and $n.members-eq$lf.members -and $n.objects-eq$lf.objects -and
             $n.pads-eq$lf.pads -and $n.metadataBytes-eq$lf.metadataBytes -and $n.ucrtMember4Nul) 'ARCHIVE_KAT'
    $lfScope=Test-ArchiveBytes $raw 8 14 $true
    Require (-not$lfScope.ucrtMember4Nul -and $lfScope.metadataBytes-eq369) 'ARCHIVE_KAT'
    $bad=[Collections.Generic.List[object]]::new()
    $bad.Add([pscustomobject]@{raw=$nul;stock=-1;scope=$false;reason='ARCHIVE_PAD'})
    $bad.Add([pscustomobject]@{raw=$nul;stock=14;scope=$false;reason='ARCHIVE_PAD'})
    $bad.Add([pscustomobject]@{raw=$nul;stock=13;scope=$true;reason='ARCHIVE_PAD'})
    foreach($v in 1,13,32,127,128,255){
        $copy=[byte[]]$raw.Clone();$copy[381]=[byte]$v
        $bad.Add([pscustomobject]@{raw=$copy;stock=14;scope=$true;reason='ARCHIVE_PAD'})
    }
    $wrongMember=New-ArchiveFixture $names @(4,8,20,21,20,20) $false
    Require ($wrongMember.Length-eq462 -and $wrongMember[301]-eq10) 'ARCHIVE_KAT'
    $wrongMember[301]=0
    $bad.Add([pscustomobject]@{raw=$wrongMember;stock=14;scope=$true;reason='ARCHIVE_PAD'})
    $final=New-ArchiveFixture @('/','/','a.obj/','b.obj/','c.obj/') @(4,8,20,20,21) $true
    Require ($final.Length-eq382 -and $final[381]-eq10) 'ARCHIVE_KAT'
    $final[381]=0
    $bad.Add([pscustomobject]@{raw=$final;stock=14;scope=$true;reason='ARCHIVE_PAD'})
    # A later member cannot receive the same exception, even after member 4.
    $two=New-ArchiveFixture @('/','/','a.obj/','b.obj/','c.obj/','d.obj/','e.obj/') @(4,8,20,20,21,21,20) $false
    Require ($two.Length-eq544 -and $two[381]-eq10 -and $two[463]-eq10) 'ARCHIVE_KAT'
    $two[381]=0;$two[463]=0
    $bad.Add([pscustomobject]@{raw=$two;stock=14;scope=$true;reason='ARCHIVE_PAD'})
    $truncated=[byte[]]($nul[0..440])
    $bad.Add([pscustomobject]@{raw=$truncated;stock=14;scope=$true;reason='ARCHIVE_PAD'})
    $nextHeader=[byte[]]$nul.Clone();$nextHeader[440]=0
    $bad.Add([pscustomobject]@{raw=$nextHeader;stock=14;scope=$true;reason='ARCHIVE_HEADER_END'})
    $nextExtent=[byte[]]$nul.Clone();$nextExtent[430]=57
    $bad.Add([pscustomobject]@{raw=$nextExtent;stock=14;scope=$true;reason='ARCHIVE_MEMBER_EXTENT'})
    [int]$refused=0
    foreach($q in $bad){
        try{$null=Test-ArchiveBytes $q.raw 8 $q.stock $q.scope;throw 'ARCHIVE_KAT_ADMITTED'}
        catch{if($_.Exception.Message-cne$q.reason){throw};$refused+=1}
    }
    Require ($bad.Count-eq15 -and $refused-eq15 -and -not(A-PadAdmitted -1 14 4 60 $true)) 'ARCHIVE_KAT'
    Write-Host 'FLITZ_P1_LINK_STOCK_ARCHIVE_UCRT_MEMBER4_SYNTHETIC positives=3 refused=16 raw=NO'
}
function Test-ShadowBytes([byte[]]$raw,[int]$cap=8){
    $stream=$null;$known=$false
    try{$stream=[IO.MemoryStream]::new($raw,$false);$q=Read-UcrtPadShadow $stream $raw.Length $cap $false}
    finally{if($null-ne$stream){$stream.Dispose();$known=$true}}
    Require $known 'ARCHIVE_KAT_OWNER'
    return $q
}
function Test-UcrtPadShadowKat{
    $names=@('/','/','a.obj/','b.obj/','c.obj/','d.obj/','e.obj/')
    $two=New-ArchiveFixture $names @(4,8,20,20,21,21,20) $false
    Require ($two.Length-eq544 -and $two[381]-eq10 -and $two[463]-eq10) 'ARCHIVE_KAT'
    $two[381]=0;$two[463]=0
    $q=Test-ShadowBytes $two
    Require ($q.members-eq7 -and $q.objects-eq5 -and $q.pads-eq2 -and $q.nonLF-eq2 -and
             $q.packed.Length-eq4 -and $q.packed[0]-eq0 -and $q.packed[1]-eq0 -and $q.packed[2]-eq17 -and $q.packed[3]-eq0 -and
             $q.counts[0]-eq5 -and $q.counts[1]-eq2) 'ARCHIVE_KAT'
    $all=New-ArchiveFixture @('/','/','a.obj/','b.obj/','c.obj/','d.obj/','e.obj/','f.obj/') @(4,8,21,21,21,21,21,20) $false
    Require ($all.Length-eq630) 'ARCHIVE_KAT'
    $lf=Test-ShadowBytes $all
    Require ($lf.members-eq8 -and $lf.pads-eq5 -and $lf.nonLF-eq0 -and $lf.counts[0]-eq8 -and
             $lf.packed.Length-eq4 -and ($lf.packed[0]-bor$lf.packed[1]-bor$lf.packed[2]-bor$lf.packed[3])-eq0) 'ARCHIVE_KAT'
    $offsets=@(221,303,385,467,549);$values=@(0,32,13,65,255)
    for($i=0;$i-lt5;$i++){Require ($all[$offsets[$i]]-eq10) 'ARCHIVE_KAT';$all[$offsets[$i]]=[byte]$values[$i]}
    $q=Test-ShadowBytes $all
    Require ($q.members-eq8 -and $q.pads-eq5 -and $q.nonLF-eq5 -and $q.packed.Length-eq4 -and
             $q.packed[0]-eq0 -and $q.packed[1]-eq33 -and $q.packed[2]-eq67 -and $q.packed[3]-eq5 -and
             $q.counts[0]-eq3) 'ARCHIVE_KAT'
    for($i=1;$i-le5;$i++){Require ($q.counts[$i]-eq1) 'ARCHIVE_KAT'}
    $max=[byte[]]::new(65536);$max[0]=1;$max[65535]=5
    $p=Pack-PadCodes $max 65536
    Require ($p.bytes.Length-eq32768 -and $p.bytes[0]-eq1 -and $p.bytes[32767]-eq80 -and
             $p.nonLF-eq2 -and $p.counts[0]-eq65534 -and $p.counts[1]-eq1 -and $p.counts[5]-eq1) 'ARCHIVE_KAT'
    $codes=@(10,0,32,13,1,65,127,128,255);$want=@(0,1,2,3,4,4,4,5,5)
    for($i=0;$i-lt$codes.Count;$i++){Require ((A-PadCode $codes[$i])-eq$want[$i]) 'ARCHIVE_KAT'}
    $bad=[Collections.Generic.List[object]]::new()
    $final=New-ArchiveFixture @('/','/','a.obj/','b.obj/','c.obj/') @(4,8,20,20,21) $true
    $final[381]=0
    $bad.Add([pscustomobject]@{raw=$final;cap=8;reason='ARCHIVE_PAD'})
    $bad.Add([pscustomobject]@{raw=([byte[]]($two[0..440]));cap=8;reason='ARCHIVE_PAD'})
    $x=[byte[]]$two.Clone();$x[440]=0;$bad.Add([pscustomobject]@{raw=$x;cap=8;reason='ARCHIVE_HEADER_END'})
    $x=[byte[]]$two.Clone();$x[430]=57;$x[431]=57;$x[432]=57;$bad.Add([pscustomobject]@{raw=$x;cap=8;reason='ARCHIVE_MEMBER_EXTENT'})
    $x=[byte[]]$two.Clone();$x[0]=0;$bad.Add([pscustomobject]@{raw=$x;cap=8;reason='ARCHIVE_MAGIC'})
    $x=[byte[]]$two.Clone();$x[56]=120;$bad.Add([pscustomobject]@{raw=$x;cap=8;reason='ARCHIVE_NUMBER'})
    $x=[byte[]]$two.Clone();$x[8]=65;$bad.Add([pscustomobject]@{raw=$x;cap=8;reason='ARCHIVE_LINKER_ORDER'})
    $bad.Add([pscustomobject]@{raw=$two;cap=2;reason='ARCHIVE_EXTENT'})
    [int]$refused=0
    foreach($row in $bad){
        try{$null=Test-ShadowBytes $row.raw $row.cap;throw 'ARCHIVE_KAT_ADMITTED'}
        catch{if($_.Exception.Message-cne$row.reason){throw};$refused+=1}
    }
    foreach($v in -1,256){
        try{$null=A-PadCode $v;throw 'ARCHIVE_KAT_ADMITTED'}
        catch{if($_.Exception.Message-cne'ARCHIVE_PAD'){throw};$refused+=1}
    }
    $badPack=@(
        [pscustomobject]@{bytes=[byte[]](0,6,0);members=3}
        [pscustomobject]@{bytes=[byte[]](0,0,0,1);members=3}
        [pscustomobject]@{bytes=[byte[]](0,0,0);members=2}
        [pscustomobject]@{bytes=[byte[]](0,0);members=3}
    )
    foreach($row in $badPack){
        try{$null=Pack-PadCodes $row.bytes $row.members;throw 'ARCHIVE_KAT_ADMITTED'}
        catch{if($_.Exception.Message-cne'ARCHIVE_SHADOW_VECTOR'){throw};$refused+=1}
    }
    Require ($bad.Count-eq8 -and $badPack.Count-eq4 -and $refused-eq14) 'ARCHIVE_KAT'
    Write-Host 'FLITZ_P1_LINK_STOCK_UCRT_PAD_SHADOW_SYNTHETIC positives=4 class_codes=9 refused=14 acceptance=NO raw=NO'
}
# Exact previously measured derived alignment-class vector, not archive
# bytes, member names, publisher hash or an externally supplied identity.
function Ucrt-ExpectedPacked{
    $encoded='AAARABARAREAAQEQEAEBEAEQEAEAAAAAEBEAAAAAAAAAAAAAAAEREQERERERAQAQEAEQERAAAAAAABERARARAQAREQEBAAEAABEQABEQABEAEQEAEBEBEREAERAQAQAAAREQAAEREAARAAABAQABABEBARAQABAAEQEBAQAQEAEQABEQAAABABERABAQEAEAEBAAAQERAQEBEQEAAAABEQARAQEBAQEBABEQEBAQAAEQEBERAAABAQEBEBAQERABABEAEBABABEBEAEQEQAREAARABEQARAQEBEAABEREAERARAQEQABABEAEQAQARABEQABERAAABEBAQAREAEREQABERARABEQABABERAAEAERAAEQABABEQEBABEQEQABABEBEBABEBARABARAQAAABARERERAQAAAAAAAAAQEREREQEAAAAAEAEQAQAQEQAAEREAEREAAAABAAAAEAEQAQARAAAAAAAAAAAAEQAAEQAAABERABEAEREAABEREREREREAAAAAEQAAAAAAEQAAABEQARABEAERABEQEAEQAQEQARAQAREQAQAQABERAREQERERAREBAAEBEAEBEQARAQARAAEAAAEBEQABAAEQAQEBEQEREQAREQAREAEAEREQAAAREQAQEAEREQAREAAAEQAAAQAREQEBEQAREBEAAAAQARAQEREBAREBEAAAEREQEAARERERABABABABAAAAERABERAQEQAQEQABAREQAQAAABAAABARAREREREBAQAQABERERERAAAREREBAAAREAAREREREQAAERERAREREREQEREAAAAAAAAQEAABAAEQEBEREQAQEQEAAAEQEBEREQAQEAABABAAEBAAAAARAAARAREREQEAEBERAAEQEQEAEREREREREREAEBEBERERAQAAAAAAEQAAEQA='
    $packed=[Convert]::FromBase64String($encoded)
    Require ($encoded.Length-eq932 -and $packed.Length-eq698 -and
             [Convert]::ToBase64String($packed)-ceq$encoded -and
             (Sha $packed)-ceq'5ecd47ce312e5944086d023d8912992f9e3aa558642915cb485e864bcc1ffe60') 'ARCHIVE_UCRT_MEASURED_PROFILE'
    return ,$packed
}
function Require-UcrtMeasuredVector($q){
    Require ($q-is[pscustomobject] -and $q.members-eq1395 -and $q.objects-eq1392 -and
             $q.longnames-is[bool] -and $q.longnames -and $q.longReferences-ge0 -and $q.longReferences-le$q.objects -and
             $q.pads-eq679 -and $q.nonLF-eq679 -and $q.metadataBytes-eq84387L -and
             $q.packed-is[byte[]] -and $q.packed.Length-eq698 -and $q.counts-is[int[]] -and $q.counts.Length-eq6) 'ARCHIVE_UCRT_MEASURED_PROFILE'
    Require ($q.counts[0]-eq716 -and $q.counts[1]-eq679 -and $q.counts[2]-eq0 -and
             $q.counts[3]-eq0 -and $q.counts[4]-eq0 -and $q.counts[5]-eq0 -and
             ($q.packed[$q.packed.Length-1]-band240)-eq0) 'ARCHIVE_UCRT_MEASURED_PROFILE'
    $expected=Ucrt-ExpectedPacked
    Require ([Convert]::ToBase64String($q.packed)-ceq[Convert]::ToBase64String($expected) -and
             (Sha $q.packed)-ceq'5ecd47ce312e5944086d023d8912992f9e3aa558642915cb485e864bcc1ffe60') 'ARCHIVE_UCRT_MEASURED_PROFILE'
}
function New-UcrtMeasuredVectorFixture{
    # Inert typed copy of the derived measured metadata; no stock I/O.
    return [pscustomobject]@{members=1395;objects=1392;longnames=$true;longReferences=0;pads=679;nonLF=679;
        metadataBytes=84387L;packed=(Ucrt-ExpectedPacked);counts=[int[]](716,679,0,0,0,0)}
}
function Test-UcrtMeasuredVectorKat{
    $q=New-UcrtMeasuredVectorFixture;Require-UcrtMeasuredVector $q
    $q=New-UcrtMeasuredVectorFixture;$q.longReferences=1392;Require-UcrtMeasuredVector $q
    $bad=[Collections.Generic.List[object]]::new()
    $q=New-UcrtMeasuredVectorFixture;$q.members=1394;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.objects=1391;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.longnames=$false;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.longReferences=-1;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.longReferences=1393;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.pads=678;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.nonLF=678;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.metadataBytes=84386L;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.counts[0]=715;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.counts[1]=678;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.counts[2]=1;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.packed[2]=16;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.packed[2]=16;$q.packed[0]=1;$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.packed=[byte[]]($q.packed[0..696]);$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.packed[697]=[byte]($q.packed[697]-bor16);$bad.Add($q)
    $q=New-UcrtMeasuredVectorFixture;$q.packed='x';$bad.Add($q)
    [int]$refused=0
    foreach($row in $bad){
        try{Require-UcrtMeasuredVector $row;throw 'ARCHIVE_KAT_ADMITTED'}
        catch{if($_.Exception.Message-cne'ARCHIVE_UCRT_MEASURED_PROFILE'){throw};$refused+=1}
    }
    Require ($bad.Count-eq16 -and $refused-eq16) 'ARCHIVE_KAT'
    Write-Host 'FLITZ_P1_LINK_STOCK_UCRT_MEASURED_VECTOR_SYNTHETIC positives=2 refused=16 derived_metadata=YES raw_archive=NO'
}
# No successor after unknown acquisition or retirement, no destructive cleanup.
# Closed exact observed seven archive geometry rows from genuine same-image
# metadata-only R6 receipt. These are layout observations, not symbol/loader
# or publisher proof. Every actual archive is independently same-held rehashed.
function New-MeasuredArchiveRows{
    $rows=@(
        [pscustomobject]@{role='OLDNAMES';stockOrdinal=6;members=231;objects=228;longnames=$true;longReferences=228;pads=112;metadataBytes=13980L}
        [pscustomobject]@{role='KERNEL32_LIB';stockOrdinal=7;members=1401;objects=1399;longnames=$false;longReferences=0;pads=655;metadataBytes=84723L}
        [pscustomobject]@{role='ADVAPI32_LIB';stockOrdinal=8;members=781;objects=779;longnames=$false;longReferences=0;pads=403;metadataBytes=47271L}
        [pscustomobject]@{role='MSVCRT';stockOrdinal=11;members=1337;objects=1334;longnames=$true;longReferences=1334;pads=690;metadataBytes=80918L}
        [pscustomobject]@{role='MSVCPRT';stockOrdinal=12;members=1638;objects=1635;longnames=$true;longReferences=60;pads=822;metadataBytes=99110L}
        [pscustomobject]@{role='VCRUNTIME';stockOrdinal=13;members=116;objects=113;longnames=$true;longReferences=113;pads=54;metadataBytes=7022L}
        [pscustomobject]@{role='UCRT';stockOrdinal=14;members=1395;objects=1392;longnames=$true;longReferences=1392;pads=679;metadataBytes=84387L}
    )
    Require ($rows.Count-eq7) 'ARCHIVE_PROFILE_JOIN'
    return ,$rows
}
function Require-MeasuredArchiveRow([string]$role,[int]$stockOrdinal,$layout,$expected){
    Require ($layout-is[pscustomobject] -and $expected-is[pscustomobject] -and
             $role-ceq$expected.role -and $stockOrdinal-eq$expected.stockOrdinal -and
             $layout.longnames-is[bool] -and $layout.longnames-eq$expected.longnames -and
             $layout.members-is[int] -and $layout.objects-is[int] -and $layout.longReferences-is[int] -and
             $layout.pads-is[int] -and $layout.metadataBytes-is[long] -and
             $layout.members-eq$expected.members -and $layout.objects-eq$expected.objects -and
             $layout.longReferences-eq$expected.longReferences -and $layout.pads-eq$expected.pads -and
             $layout.metadataBytes-eq$expected.metadataBytes -and
             $layout.metadataBytes-eq(8L+60L*$layout.members+$layout.pads) -and
             $layout.members-eq(2+$layout.objects+[int]$layout.longnames) -and
             $layout.longReferences-ge0 -and $layout.longReferences-le$layout.objects -and
             $layout.pads-ge0 -and $layout.pads-le$layout.members) 'ARCHIVE_PROFILE_JOIN'
}
function Test-MeasuredArchiveJoinKat{
    $expected=New-MeasuredArchiveRows
    [int]$positive=0;[int]$refused=0
    foreach($row in $expected){
        $q=[pscustomobject]@{members=$row.members;objects=$row.objects;longnames=$row.longnames;
            longReferences=$row.longReferences;pads=$row.pads;metadataBytes=$row.metadataBytes}
        Require-MeasuredArchiveRow $row.role $row.stockOrdinal $q $row
        $positive+=1
        foreach($field in @('members','objects','longnames','longReferences','pads','metadataBytes')){
            $copy=[pscustomobject]@{members=$q.members;objects=$q.objects;longnames=$q.longnames;
                longReferences=$q.longReferences;pads=$q.pads;metadataBytes=$q.metadataBytes}
            if($field-ceq'longnames'){$copy.longnames=-not$copy.longnames}
            else{$copy.$field=$copy.$field+1}
            try{Require-MeasuredArchiveRow $row.role $row.stockOrdinal $copy $row;throw 'ARCHIVE_KAT_ADMITTED'}
            catch{if($_.Exception.Message-cne'ARCHIVE_PROFILE_JOIN'){throw};$refused+=1}
        }
        try{Require-MeasuredArchiveRow 'FOREIGN' $row.stockOrdinal $q $row;throw 'ARCHIVE_KAT_ADMITTED'}
        catch{if($_.Exception.Message-cne'ARCHIVE_PROFILE_JOIN'){throw};$refused+=1}
        try{Require-MeasuredArchiveRow $row.role ($row.stockOrdinal+1) $q $row;throw 'ARCHIVE_KAT_ADMITTED'}
        catch{if($_.Exception.Message-cne'ARCHIVE_PROFILE_JOIN'){throw};$refused+=1}
    }
    Require ($positive-eq7 -and $refused-eq56) 'ARCHIVE_KAT'
    Write-Host 'FLITZ_P1_LINK_ARCHIVE_PROFILE_SYNTHETIC positives=7 refused=56 layout_only=YES raw=NO'
}

# Original narrow inert prelink policy, translated from the separately
# qualified first-party synthetic classic x64 COFF model. No linker execution,
# raw output, source/path discovery, symbol parse or general object validation.
function Get-P1DirectiveSummary([byte[]]$directive,[int]$sectionCount){
    Require ($null-ne$directive -and $directive.Length-ge1 -and $directive.Length-le65536) 'DIRECTIVE_EXTENT'
    Require ($sectionCount-ge1 -and $sectionCount-le4096) 'COFF_SECTION_COUNT'
    $start=0
    if($directive.Length-ge3 -and $directive[0]-eq239 -and $directive[1]-eq187 -and $directive[2]-eq191){$start=3}
    Require ($start-lt$directive.Length) 'DIRECTIVE_TEXT'
    for($position=$start;$position-lt$directive.Length;$position++){
        $octet=$directive[$position]
        Require ($octet-eq9 -or ($octet-ge32 -and $octet-le126)) 'DIRECTIVE_TEXT'
    }
    [string[]]$libNames=@('kernel32','advapi32','oldnames','msvcrt','msvcprt','vcruntime','ucrt')
    [string[]]$staticNames=@('libcmt','libcpmt','libvcruntime','libucrt','libcmtd','libcpmtd','libvcruntimed','libucrtd')
    [string[]]$mismatchKeys=@('_MSC_VER','_ITERATOR_DEBUG_LEVEL','RuntimeLibrary')
    [int[]]$libCounts=[int[]]::new(7);[int[]]$mismatchCounts=[int[]]::new(3)
    [int]$mscVersion=0;[int]$tokenCount=0
    $cursor=$start
    while($cursor-lt$directive.Length){
        if($directive[$cursor]-in@(9,32)){$cursor+=1;continue}
        $stop=$cursor
        while($stop-lt$directive.Length -and $directive[$stop]-notin@(9,32)){
            Require ($stop-$cursor-lt256) 'DIRECTIVE_TOKEN_EXTENT'
            $stop+=1
        }
        Require ($tokenCount-lt256) 'DIRECTIVE_TOKEN_COUNT'
        $tokenCount+=1
        $word=[Text.Encoding]::ASCII.GetString($directive,$cursor,$stop-$cursor)
        $cursor=$stop
        $parsed=[regex]::Match($word,'\A[-/]([A-Za-z]+):(?:"([^" ]+)"|([^" ]+))\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant)
        Require $parsed.Success 'DIRECTIVE_GRAMMAR'
        $option=$parsed.Groups[1].Value.ToUpperInvariant()
        $value=$parsed.Groups[3].Value
        if($parsed.Groups[2].Success){$value=$parsed.Groups[2].Value}
        if($option-ceq'DEFAULTLIB'){
            Require ($value-cmatch'\A[A-Za-z0-9_]+(?:\.[Ll][Ii][Bb])?\z') 'DEFAULTLIB_GRAMMAR'
            $name=$value.ToLowerInvariant()
            if($name.EndsWith('.lib',[StringComparison]::Ordinal)){$name=$name.Substring(0,$name.Length-4)}
            Require ($name-cnotin$staticNames) 'STATIC_RUNTIME'
            $role=-1
            for($i=0;$i-lt$libNames.Length;$i++){if($libNames[$i]-ceq$name){$role=$i}}
            Require ($role-ge0 -and $role-lt7) 'DEFAULTLIB_ROLE'
            $libCounts[$role]=$libCounts[$role]+1
        }elseif($option-ceq'FAILIFMISMATCH'){
            $equal=$value.IndexOf('=')
            Require ($equal-ge0 -and $equal-eq$value.LastIndexOf('=')) 'MISMATCH_GRAMMAR'
            $key=$value.Substring(0,$equal);$datum=$value.Substring($equal+1)
            $role=-1
            for($i=0;$i-lt$mismatchKeys.Length;$i++){if($mismatchKeys[$i]-ceq$key){$role=$i}}
            Require ($role-ge0 -and $role-lt3) 'MISMATCH_ROLE'
            if($role-eq0){
                Require ($datum-cmatch'\A19[0-9]{2}\z') 'MSC_VERSION_SHAPE'
                $numeric=[int]::Parse($datum,[Globalization.CultureInfo]::InvariantCulture)
                Require ($mscVersion-eq0 -or $mscVersion-eq$numeric) 'MSC_VERSION_CONFLICT'
                $mscVersion=$numeric
            }elseif($role-eq1){Require ($datum-ceq'0') 'ITERATOR_RUNTIME'}
            else{Require ($datum-ceq'MD_DynamicRelease') 'DYNAMIC_RUNTIME'}
            $mismatchCounts[$role]=$mismatchCounts[$role]+1
        }else{throw 'DIRECTIVE_ROLE'}
    }
    Require ($libCounts[3]-gt0) 'MSVCRT_REQUIRED'
    $sum=0;foreach($n in $libCounts){$sum+=$n};foreach($n in $mismatchCounts){$sum+=$n}
    Require ($sum-eq$tokenCount) 'DIRECTIVE_CONSERVATION'
    return [pscustomobject]@{sections=$sectionCount;directiveBytes=$directive.Length;tokens=$tokenCount;libraries=$libCounts;mismatches=$mismatchCounts;mscVersion=$mscVersion}
}
# Failure-only closed COFF section metadata. Microsoft PE/COFF describes
# LNK_INFO as object information, not exclusively directives; no other section
# is admitted here. Decode at most eight name bytes and at most 64 bytes of an
# existing bounded string table name. Never export either spelling or body.
function Get-P1CoffInfoShortClass([string]$name){
    switch -CaseSensitive ($name){
        '.drectve'{return 'DRECTVE'}
        '.chks64'{return 'CHKS64'}
        '.cormeta'{return 'CORMETA'}
        '.idlsym'{return 'IDLSYM'}
        '.sxdata'{return 'SXDATA'}
        '.debug$F'{return 'DEBUG_F'}
        '.debug$P'{return 'DEBUG_P'}
        '.debug$S'{return 'DEBUG_S'}
        '.debug$T'{return 'DEBUG_T'}
        '.gfids$y'{return 'GFIDS'}
        '.giats$y'{return 'GIATS'}
        '.gljmp$y'{return 'GLJMP'}
        '.gehcont'{return 'GEHCONT'}
        default{return 'OTHER'}
    }
}
function Get-P1CoffInfoNameClass([byte[]]$coff,[int]$rowOffset,[long]$symPointer,[long]$symCount){
    Require ($null-ne$coff -and $coff.Length-ge40 -and $coff.Length-le16777216 -and
             $rowOffset-ge0 -and $rowOffset-le($coff.Length-40)) 'COFF_INFO_DIAG_SHAPE'
    [int]$end=8;$nul=$false
    for($i=0;$i-lt8;$i++){
        [int]$v=$coff[$rowOffset+$i]
        if($v-eq0){if(-not$nul){$end=$i};$nul=$true;continue}
        if($nul){return 'SHORT_NUL_TAIL'}
        if($v-ge128){return 'SHORT_NONASCII'}
        if($v-lt32 -or $v-eq127){return 'SHORT_CONTROL'}
    }
    if($end-eq0){return 'SHORT_EMPTY'}
    $name=[Text.Encoding]::ASCII.GetString($coff,$rowOffset,$end)
    if(-not$name.StartsWith('/',[StringComparison]::Ordinal)){
        return ('SHORT_'+(Get-P1CoffInfoShortClass $name))
    }
    if($name-cnotmatch'\A/[0-9]{1,7}\z'){return 'REF_BAD_GRAMMAR'}
    [long]$reference=0
    foreach($c in $name.Substring(1).ToCharArray()){$reference=$reference*10L+([int]$c-48)}
    [long]$extent=$coff.Length
    if($symPointer-le0 -or $symPointer-gt($extent-4L) -or $symCount-lt0 -or
       $symCount-gt([long][Math]::Floor(($extent-$symPointer-4L)/18.0))){return 'REF_NO_TABLE'}
    [long]$table=$symPointer+18L*$symCount
    [long]$tableExtent=[BitConverter]::ToUInt32($coff,[int]$table)
    if($tableExtent-lt4 -or $tableExtent-gt($extent-$table)){return 'REF_BAD_TABLE'}
    if($reference-lt4 -or $reference-ge$tableExtent){return 'REF_BAD_OFFSET'}
    [int]$scan=[Math]::Min(64L,$tableExtent-$reference)
    [int]$length=-1
    for($i=0;$i-lt$scan;$i++){
        [int]$v=$coff[[int]($table+$reference+$i)]
        if($v-eq0){$length=$i;break}
        if($v-ge128){return 'REF_NONASCII'}
        if($v-lt32 -or $v-eq127){return 'REF_CONTROL'}
    }
    if($length-lt0){return 'REF_UNTERMINATED'}
    if($length-eq0){return 'REF_EMPTY'}
    $resolved=[Text.Encoding]::ASCII.GetString($coff,[int]($table+$reference),$length)
    if($resolved-ceq'.llvm_addrsig'){return 'REF_LLVM_ADDRSIG'}
    if($resolved-ceq'.llvm.call-graph-profile'){return 'REF_LLVM_CALL_GRAPH'}
    return ('REF_'+(Get-P1CoffInfoShortClass $resolved))
}
function Get-P1CoffOtherInfoFact([byte[]]$coff,[int]$objectOrdinal,[int]$sectionOrdinal,[int]$sectionCount,[long]$symPointer,[long]$symCount){
    Require ($null-ne$coff -and $coff.Length-ge60 -and $coff.Length-le16777216 -and
             $objectOrdinal-in@(0,1) -and $sectionCount-ge1 -and $sectionCount-le4096 -and
             $sectionOrdinal-ge0 -and $sectionOrdinal-lt$sectionCount -and
             (20L+40L*$sectionCount)-le$coff.Length) 'COFF_INFO_DIAG_SHAPE'
    [int]$rowOffset=20+40*$sectionOrdinal
    [uint32]$flags=[BitConverter]::ToUInt32($coff,$rowOffset+36)
    Require (($flags-band512)-ne0) 'COFF_INFO_DIAG_SHAPE'
    $class=Get-P1CoffInfoNameClass $coff $rowOffset $symPointer $symCount
    Require ($class-is[string] -and $class-cmatch'\A(?:SHORT|REF)_[A-Z0-9_]{1,24}\z') 'COFF_INFO_DIAG_SHAPE'
    return [pscustomobject]@{objectOrdinal=$objectOrdinal;sectionOrdinal=$sectionOrdinal;sections=$sectionCount;nameClass=$class;
        flagsHex=$flags.ToString('X8',[Globalization.CultureInfo]::InvariantCulture);
        rawSize=[long][BitConverter]::ToUInt32($coff,$rowOffset+16);
        rawPointer=[int]([BitConverter]::ToUInt32($coff,$rowOffset+20)-ne0);
        relocationPointer=[int]([BitConverter]::ToUInt32($coff,$rowOffset+24)-ne0);
        linePointer=[int]([BitConverter]::ToUInt32($coff,$rowOffset+28)-ne0);
        relocations=[int][BitConverter]::ToUInt16($coff,$rowOffset+32);
        lines=[int][BitConverter]::ToUInt16($coff,$rowOffset+34)}
}
function Test-P1CoffOtherInfoKat{
    # All authored tiny header/name/optional string-table arrays; no real object.
    $enc=[Text.Encoding]::ASCII
    $short=@(
        [pscustomobject]@{name='.drectve';expected='SHORT_DRECTVE'}
        [pscustomobject]@{name='.chks64';expected='SHORT_CHKS64'}
        [pscustomobject]@{name='.cormeta';expected='SHORT_CORMETA'}

        [pscustomobject]@{name='.idlsym';expected='SHORT_IDLSYM'}
        [pscustomobject]@{name='.sxdata';expected='SHORT_SXDATA'}
        [pscustomobject]@{name='.debug$F';expected='SHORT_DEBUG_F'}

        [pscustomobject]@{name='.debug$P';expected='SHORT_DEBUG_P'}
        [pscustomobject]@{name='.debug$S';expected='SHORT_DEBUG_S'}
        [pscustomobject]@{name='.debug$T';expected='SHORT_DEBUG_T'}

        [pscustomobject]@{name='.gfids$y';expected='SHORT_GFIDS'}
        [pscustomobject]@{name='.giats$y';expected='SHORT_GIATS'}
        [pscustomobject]@{name='.gljmp$y';expected='SHORT_GLJMP'}

        [pscustomobject]@{name='.gehcont';expected='SHORT_GEHCONT'}
        [pscustomobject]@{name='.unknown';expected='SHORT_OTHER'}
        [pscustomobject]@{name='/x';expected='REF_BAD_GRAMMAR'}
        [pscustomobject]@{name='/4';expected='REF_NO_TABLE'}

    )
    [int]$names=0
    foreach($row in $short){
        $wire=[byte[]]::new(60);$body=$enc.GetBytes($row.name)
        [Array]::Copy($body,0,$wire,20,$body.Length)
        Require ((Get-P1CoffInfoNameClass $wire 20 0L 0L)-ceq$row.expected) 'COFF_INFO_DIAG_KAT'
        $names+=1
    }
    $wire=[byte[]]::new(60)
    Require ((Get-P1CoffInfoNameClass $wire 20 0L 0L)-ceq'SHORT_EMPTY') 'COFF_INFO_DIAG_KAT';$names+=1
    $wire[20]=46;$wire[22]=97
    Require ((Get-P1CoffInfoNameClass $wire 20 0L 0L)-ceq'SHORT_NUL_TAIL') 'COFF_INFO_DIAG_KAT';$names+=1
    $wire=[byte[]]::new(60);$wire[20]=128
    Require ((Get-P1CoffInfoNameClass $wire 20 0L 0L)-ceq'SHORT_NONASCII') 'COFF_INFO_DIAG_KAT';$names+=1
    $wire[20]=1
    Require ((Get-P1CoffInfoNameClass $wire 20 0L 0L)-ceq'SHORT_CONTROL') 'COFF_INFO_DIAG_KAT';$names+=1
    $long=@(
        [pscustomobject]@{name='.llvm_addrsig';expected='REF_LLVM_ADDRSIG'}
        [pscustomobject]@{name='.llvm.call-graph-profile';expected='REF_LLVM_CALL_GRAPH'}

        [pscustomobject]@{name='.chks64';expected='REF_CHKS64'}
        [pscustomobject]@{name='.unknown-long-name';expected='REF_OTHER'}
        [pscustomobject]@{name='';expected='REF_EMPTY'}

    )
    foreach($row in $long){
        $wire=[byte[]]::new(220);$name=$enc.GetBytes('/4');[Array]::Copy($name,0,$wire,20,$name.Length)
        $body=$enc.GetBytes($row.name);$length=4+$body.Length+1
        [Array]::Copy([BitConverter]::GetBytes([uint32]$length),0,$wire,100,4)
        [Array]::Copy($body,0,$wire,104,$body.Length)
        Require ((Get-P1CoffInfoNameClass $wire 20 100L 0L)-ceq$row.expected) 'COFF_INFO_DIAG_KAT';$names+=1
    }
    $wire=[byte[]]::new(220);$wire[20]=47;$wire[21]=52
    Require ((Get-P1CoffInfoNameClass $wire 20 100L 0L)-ceq'REF_BAD_TABLE') 'COFF_INFO_DIAG_KAT';$names+=1
    [Array]::Copy([BitConverter]::GetBytes([uint32]4),0,$wire,100,4)
    Require ((Get-P1CoffInfoNameClass $wire 20 100L 0L)-ceq'REF_BAD_OFFSET') 'COFF_INFO_DIAG_KAT';$names+=1
    [Array]::Copy([BitConverter]::GetBytes([uint32]5),0,$wire,100,4);$wire[104]=97
    Require ((Get-P1CoffInfoNameClass $wire 20 100L 0L)-ceq'REF_UNTERMINATED') 'COFF_INFO_DIAG_KAT';$names+=1
    $wire[104]=128
    Require ((Get-P1CoffInfoNameClass $wire 20 100L 0L)-ceq'REF_NONASCII') 'COFF_INFO_DIAG_KAT';$names+=1
    $wire[104]=1
    Require ((Get-P1CoffInfoNameClass $wire 20 100L 0L)-ceq'REF_CONTROL') 'COFF_INFO_DIAG_KAT';$names+=1
    $wire=[byte[]]::new(100);$body=$enc.GetBytes('.chks64');[Array]::Copy($body,0,$wire,20,$body.Length)
    [Array]::Copy([BitConverter]::GetBytes([uint32]1049088),0,$wire,56,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]40),0,$wire,36,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]60),0,$wire,40,4)
    $fact=Get-P1CoffOtherInfoFact $wire 1 0 1 0L 0L
    Require ($names-eq30 -and $fact.objectOrdinal-eq1 -and $fact.sectionOrdinal-eq0 -and $fact.sections-eq1 -and
             $fact.nameClass-ceq'SHORT_CHKS64' -and $fact.flagsHex-ceq'00100200' -and $fact.rawSize-eq40L -and
             $fact.rawPointer-eq1 -and $fact.relocationPointer-eq0 -and $fact.linePointer-eq0 -and
             $fact.relocations-eq0 -and $fact.lines-eq0) 'COFF_INFO_DIAG_KAT'
    Write-Host 'FLITZ_P1_COFF_OTHER_INFO_SYNTHETIC name_classes=30 fact=1 raw=NO file_io=NO process=NO acceptance_change=NO'
}
# Measured compatibility is only the fresh own CLI object role zero and
# exact last non-directive informational/removable section geometry observed
# in R1a. The historical object digest is provenance, never a cross-run
# identity pin. No .chks64 content interpretation or authenticity claim.
function Test-P1MeasuredCliChks64([byte[]]$coff,[int]$objectOrdinal,[int]$ordinal,[int]$sectionCount,[long]$symPointer,[bool]$freshCliJoin){
    if(-not$freshCliJoin -or $objectOrdinal-ne0 -or $null-eq$coff -or $coff.Length-ne642158 -or
       $sectionCount-ne1890 -or $ordinal-ne1889 -or $ordinal-ne($sectionCount-1)){return $false}
    [long]$extent=$coff.Length;[long]$tableEnd=20L+40L*$sectionCount
    [int]$rowOffset=20+40*$ordinal
    if($rowOffset-lt20 -or ($rowOffset+40L)-ne$tableEnd -or $tableEnd-gt$extent){return $false}
    if([Text.Encoding]::ASCII.GetString($coff,$rowOffset,8)-cne('.chks64'+[char]0)){return $false}
    [long]$rawSize=[BitConverter]::ToUInt32($coff,$rowOffset+16)
    [long]$rawPointer=[BitConverter]::ToUInt32($coff,$rowOffset+20)
    [uint32]$flags=[BitConverter]::ToUInt32($coff,$rowOffset+36)
    return ($flags-eq2560 -and $rawSize-eq15120L -and $rawSize-eq(8L*$sectionCount) -and
            $rawPointer-ne0 -and $rawPointer-ge$tableEnd -and $rawPointer-le$extent -and
            $rawSize-le($extent-$rawPointer) -and
            ($symPointer-eq0 -or ($symPointer-ge$tableEnd -and $symPointer-le($extent-4L) -and
                                  $rawPointer-le$symPointer -and $rawSize-le($symPointer-$rawPointer))) -and
            [BitConverter]::ToUInt32($coff,$rowOffset+24)-eq0 -and [BitConverter]::ToUInt32($coff,$rowOffset+28)-eq0 -and
            [BitConverter]::ToUInt16($coff,$rowOffset+32)-eq0 -and [BitConverter]::ToUInt16($coff,$rowOffset+34)-eq0)
}
# Independent exact measured own core role1 only. The historical object
# digest is provenance; fresh same-held digest/extent/role join is mandatory.
function Test-P1MeasuredCoreChks64([byte[]]$coff,[int]$objectOrdinal,[int]$ordinal,[int]$sectionCount,[long]$symPointer,[bool]$freshCoreJoin){
    if(-not$freshCoreJoin -or $objectOrdinal-ne1 -or $null-eq$coff -or $coff.Length-ne309023 -or
       $sectionCount-ne1151 -or $ordinal-ne1150 -or $ordinal-ne($sectionCount-1)){return $false}
    [long]$extent=$coff.Length;[long]$tableEnd=20L+40L*$sectionCount
    [int]$rowOffset=20+40*$ordinal
    if($rowOffset-lt20 -or ($rowOffset+40L)-ne$tableEnd -or $tableEnd-gt$extent){return $false}
    if([Text.Encoding]::ASCII.GetString($coff,$rowOffset,8)-cne('.chks64'+[char]0)){return $false}
    [long]$rawSize=[BitConverter]::ToUInt32($coff,$rowOffset+16)
    [long]$rawPointer=[BitConverter]::ToUInt32($coff,$rowOffset+20)
    [uint32]$flags=[BitConverter]::ToUInt32($coff,$rowOffset+36)
    return ($flags-eq2560 -and $rawSize-eq9208L -and $rawSize-eq(8L*$sectionCount) -and
            $rawPointer-ne0 -and $rawPointer-ge$tableEnd -and $rawPointer-le$extent -and
            $rawSize-le($extent-$rawPointer) -and
            ($symPointer-eq0 -or ($symPointer-ge$tableEnd -and $symPointer-le($extent-4L) -and
                                  $rawPointer-le$symPointer -and $rawSize-le($symPointer-$rawPointer))) -and
            [BitConverter]::ToUInt32($coff,$rowOffset+24)-eq0 -and [BitConverter]::ToUInt32($coff,$rowOffset+28)-eq0 -and
            [BitConverter]::ToUInt16($coff,$rowOffset+32)-eq0 -and [BitConverter]::ToUInt16($coff,$rowOffset+34)-eq0)
}
# Complete bounded prelink diagnostic shadow only. Its class labels recognize
# fixed public Microsoft STL/CRT mismatch names, never authorize any token.
# The strict parser below remains the sole admission for both objects.
function Get-P1ShadowLengthClass([int]$n){
    Require ($n-ge0 -and $n-le256) 'COFF_SHADOW_SHAPE'
    if($n-eq0){return 'ZERO'}
    if($n-eq1){return 'ONE'}
    if($n-le4){return 'TWO_TO_FOUR'}
    if($n-le8){return 'FIVE_TO_EIGHT'}
    if($n-le16){return 'NINE_TO_SIXTEEN'}
    if($n-le32){return 'SEVENTEEN_TO_THIRTYTWO'}
    if($n-le64){return 'THIRTYTHREE_TO_SIXTYFOUR'}
    if($n-le128){return 'SIXTYFIVE_TO_128'}
    return '129_TO_256'
}
function Get-P1ShadowKeyClass([string]$key){
    Require ($null-ne$key -and $key.Length-le256) 'COFF_SHADOW_SHAPE'
    [string[]]$knownKeys=@('_MSC_VER','_ITERATOR_DEBUG_LEVEL','RuntimeLibrary','annotate_string','annotate_vector','annotate_optional','_PPLTASKS_WITH_WINRT','_COROUTINE_ABI','_CRT_STDIO_ISO_WIDE_SPECIFIERS')
    [string[]]$keyClasses=@('MSC_VER','ITERATOR_DEBUG','RUNTIME_LIBRARY','ANNOTATE_STRING','ANNOTATE_VECTOR','ANNOTATE_OPTIONAL','PPL_WINRT','COROUTINE_ABI','CRT_STDIO_ISO_WIDE')
    for($k=0;$k-lt$knownKeys.Length;$k++){if($key-ceq$knownKeys[$k]){return $keyClasses[$k]}}
    foreach($known in $knownKeys){if($key.Equals($known,[StringComparison]::OrdinalIgnoreCase)){return 'CASE_ALIAS'}}
    if($key.Length-eq0){return 'EMPTY'}
    if($key-cmatch'\A_CRT_[A-Za-z0-9_]+\z'){return 'CRT_PREFIX'}
    if($key-cmatch'\A_MSVC_[A-Za-z0-9_]+\z'){return 'MSVC_PREFIX'}
    if($key-cmatch'\Aannotate_[A-Za-z0-9_]+\z'){return 'ANNOTATE_PREFIX'}
    if($key-cmatch'\A[A-Za-z_][A-Za-z0-9_]*\z'){return 'OTHER_IDENTIFIER'}
    return 'OTHER'
}
function Get-P1ShadowValueClass([string]$datum){
    Require ($null-ne$datum -and $datum.Length-le256) 'COFF_SHADOW_SHAPE'
    if($datum.Length-eq0){return 'EMPTY'}
    [string[]]$exactValues=@('0','1','2','1900','1952','MD_DynamicRelease','MDd_DynamicDebug','MT_StaticRelease','MTd_StaticDebug')
    [string[]]$valueClasses=@('ZERO','ONE','TWO','MSC_1900','MSC_1952','MD_DYNAMIC_RELEASE','MD_DYNAMIC_DEBUG','MT_STATIC_RELEASE','MT_STATIC_DEBUG')
    for($k=0;$k-lt$exactValues.Length;$k++){if($datum-ceq$exactValues[$k]){return $valueClasses[$k]}}
    if($datum-cmatch'\A19[0-9]{2}\z'){return 'MSC_19_OTHER'}
    if($datum-cmatch'\A[0-9]+\z'){return 'DECIMAL'}
    if($datum-cmatch'\A[+-][0-9]+\z'){return 'SIGNED_DECIMAL'}
    if($datum-cmatch'\A[A-Za-z_][A-Za-z0-9_]*\z'){return 'IDENTIFIER'}
    return 'OTHER'
}
# Primary public Microsoft UCRT wchar.h candidate, diagnostic only.
# No option/argument is admitted by this closed equality label.
function Get-P1ShadowOtherOptionClass([string]$option,[string]$datum){
    Require ($null-ne$option -and $null-ne$datum -and $option.Length-ge1 -and $option.Length-le256 -and
             $datum.Length-ge1 -and $datum.Length-le256) 'COFF_SHADOW_SHAPE'
    if($option-ceq'ALTERNATENAME'){
        if($datum-ceq'_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue'){return 'ALTERNATENAME_AVX2_WMEM_X64'}
        if($datum-ceq'__Avx2WmemEnabled=__Avx2WmemEnabledWeakValue'){return 'ALTERNATENAME_AVX2_WMEM_X86'}
        if($datum.Equals('_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue',[StringComparison]::OrdinalIgnoreCase)){return 'ALTERNATENAME_AVX2_WMEM_CASE'}
        if($datum-cmatch'\A[A-Za-z_][A-Za-z0-9_]*=[A-Za-z_][A-Za-z0-9_]*\z'){return 'ALTERNATENAME_OTHER_PAIR'}
        return 'ALTERNATENAME_OTHER'
    }
    if($option-cin@('INCLUDE','MERGE','SECTION','EXPORT','MANIFESTDEPENDENCY','NODEFAULTLIB','DEF','GUARD')){return ('OTHER_'+$option)}
    return 'OTHER_UNKNOWN'
}
function Get-P1DirectiveMismatchShadow([byte[]]$coff,[int]$lo,[int]$hi,[int]$objectOrdinal){
    Require ($null-ne$coff -and $objectOrdinal-in@(0,1) -and $lo-ge0 -and $hi-gt$lo -and
             $hi-le$coff.Length -and ($hi-$lo)-le65536) 'COFF_SHADOW_SHAPE'
    $start=$lo
    if(($hi-$lo)-ge3 -and $coff[$lo]-eq239 -and $coff[$lo+1]-eq187 -and $coff[$lo+2]-eq191){$start+=3}
    Require ($start-lt$hi) 'DIRECTIVE_TEXT'
    for($position=$start;$position-lt$hi;$position++){
        $octet=$coff[$position]
        Require ($octet-eq9 -or ($octet-ge32 -and $octet-le126)) 'DIRECTIVE_TEXT'
    }
    [string[]]$libNames=@('kernel32','advapi32','oldnames','msvcrt','msvcprt','vcruntime','ucrt')
    [string[]]$staticNames=@('libcmt','libcpmt','libvcruntime','libucrt','libcmtd','libcpmtd','libvcruntimed','libucrtd')
    [int[]]$libClasses=[int[]]::new(10)
    $mismatchRows=[Collections.Generic.List[object]]::new(256)
    $otherRows=[Collections.Generic.List[object]]::new(256)
    $firstByKey=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    [int]$tokens=0;[int]$other=0;$cursor=$start
    while($cursor-lt$hi){
        if($coff[$cursor]-in@(9,32)){$cursor+=1;continue}
        $stop=$cursor
        while($stop-lt$hi -and $coff[$stop]-notin@(9,32)){
            Require ($stop-$cursor-lt256) 'DIRECTIVE_TOKEN_EXTENT';$stop+=1
        }
        Require ($tokens-lt256) 'DIRECTIVE_TOKEN_COUNT'
        [int]$ordinal=$tokens;$tokens+=1
        $word=[Text.Encoding]::ASCII.GetString($coff,$cursor,$stop-$cursor);$cursor=$stop
        $parsed=[regex]::Match($word,'\A[-/]([A-Za-z]+):(?:"([^" ]+)"|([^" ]+))\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant)
        Require $parsed.Success 'DIRECTIVE_GRAMMAR'
        $option=$parsed.Groups[1].Value.ToUpperInvariant()
        $value=$parsed.Groups[3].Value
        if($parsed.Groups[2].Success){$value=$parsed.Groups[2].Value}
        if($option-ceq'DEFAULTLIB'){
            [int]$class=9
            if($value-cmatch'\A[A-Za-z0-9_]+(?:\.[Ll][Ii][Bb])?\z'){
                $name=$value.ToLowerInvariant()
                if($name.EndsWith('.lib',[StringComparison]::Ordinal)){$name=$name.Substring(0,$name.Length-4)}
                $class=8
                if($name-cin$staticNames){$class=7}
                else{for($k=0;$k-lt$libNames.Length;$k++){if($libNames[$k]-ceq$name){$class=$k}}}
            }
            $libClasses[$class]+=1
        }elseif($option-ceq'FAILIFMISMATCH'){
            $equal=$value.IndexOf('=')
            Require ($equal-ge0 -and $equal-eq$value.LastIndexOf('=')) 'MISMATCH_GRAMMAR'
            $key=$value.Substring(0,$equal);$datum=$value.Substring($equal+1)
            Require ($mismatchRows.Count-lt256) 'COFF_SHADOW_SHAPE'
            $repeat=$firstByKey.ContainsKey($key);$same=$false
            if($repeat){$same=$firstByKey[$key]-ceq$datum}else{$firstByKey.Add($key,$datum)}
            $mismatchRows.Add([pscustomobject]@{ordinal=$ordinal;keyClass=(Get-P1ShadowKeyClass $key);valueClass=(Get-P1ShadowValueClass $datum);
                keyLengthClass=(Get-P1ShadowLengthClass $key.Length);valueLengthClass=(Get-P1ShadowLengthClass $datum.Length);
                repeat=[int]$repeat;sameFirstValue=[int]$same})
        }else{
            Require ($otherRows.Count-lt256) 'COFF_SHADOW_SHAPE'
            $literalOption=$parsed.Groups[1].Value
            $optionCase='MIXED'
            if($literalOption-ceq$literalOption.ToUpperInvariant()){$optionCase='UPPER'}
            elseif($literalOption-ceq$literalOption.ToLowerInvariant()){$optionCase='LOWER'}
            $prefix='DASH';if($word[0]-ceq[char]47){$prefix='SLASH'}
            $otherRows.Add([pscustomobject]@{ordinal=$ordinal;optionClass=(Get-P1ShadowOtherOptionClass $option $value);
                optionLengthClass=(Get-P1ShadowLengthClass $literalOption.Length);valueLengthClass=(Get-P1ShadowLengthClass $value.Length);
                prefix=$prefix;optionCase=$optionCase;quoted=[int]($parsed.Groups[2].Success)})
            $other+=1
        }
    }
    Require ($other-eq$otherRows.Count) 'COFF_SHADOW_SHAPE'
    $sum=$other+$mismatchRows.Count
    foreach($count in $libClasses){$sum+=$count}
    Require ($tokens-ge1 -and $tokens-eq$sum) 'COFF_SHADOW_SHAPE'
    return [pscustomobject]@{objectOrdinal=$objectOrdinal;tokens=$tokens;directiveBytes=$hi-$lo;libClasses=$libClasses;
        mismatchRows=$mismatchRows.ToArray();otherRows=$otherRows.ToArray();otherOptions=$other;distinctMismatchKeys=$firstByKey.Count}
}
function Get-P1CoffPrelinkShadow([byte[]]$coff,[int]$objectOrdinal){
    Require ($objectOrdinal-in@(0,1) -and $null-ne$coff -and $coff.Length-ge60 -and $coff.Length-le16777216) 'COFF_SHADOW_SHAPE'
    Require ([BitConverter]::IsLittleEndian -and [BitConverter]::ToUInt16($coff,0)-eq34404 -and [BitConverter]::ToUInt16($coff,16)-eq0) 'COFF_HEADER'
    [int]$sectionCount=[BitConverter]::ToUInt16($coff,2)
    Require ($sectionCount-ge1 -and $sectionCount-le4096) 'COFF_SECTION_COUNT'
    [long]$tableEnd=20L+40L*$sectionCount;[long]$extent=$coff.Length
    Require ($tableEnd-le$extent) 'COFF_SECTION_TABLE'
    [long]$symPointer=[BitConverter]::ToUInt32($coff,8);[long]$symCount=[BitConverter]::ToUInt32($coff,12)
    if($symPointer-ne0){
        Require ($tableEnd-le$symPointer -and $symPointer-le($extent-4L) -and ($symCount*18L)-le($extent-$symPointer-4L)) 'COFF_SYMBOL_EXTENT'
    }else{Require ($symCount-eq0) 'COFF_SYMBOL_EXTENT'}
    $ranges=[Collections.Generic.List[object]]::new($sectionCount)
    $info=[Collections.Generic.List[object]]::new(16);$chosen=$null
    for($ordinal=0;$ordinal-lt$sectionCount;$ordinal++){
        $rowOffset=20+40*$ordinal;$sectionName=[Text.Encoding]::ASCII.GetString($coff,$rowOffset,8)
        [long]$rawSize=[BitConverter]::ToUInt32($coff,$rowOffset+16);[long]$rawPointer=[BitConverter]::ToUInt32($coff,$rowOffset+20)
        [uint32]$flags=[BitConverter]::ToUInt32($coff,$rowOffset+36)
        if($rawPointer-ne0){
            Require ($tableEnd-le$rawPointer -and $rawPointer-le$extent -and $rawSize-le($extent-$rawPointer)) 'COFF_RAW_EXTENT'
            if($rawSize-ne0){$ranges.Add([pscustomobject]@{lo=$rawPointer;hi=$rawPointer+$rawSize;ordinal=$ordinal})}
        }else{Require ($rawSize-eq0 -or ($flags-band128)-ne0) 'COFF_RAW_EXTENT'}
        if($sectionName-ceq'.drectve'){
            Require ($null-eq$chosen) 'COFF_DIRECTIVE_DUPLICATE'
            Require (($flags-band512)-ne0 -and $rawPointer-ne0 -and $rawSize-ge1 -and $rawSize-le65536) 'COFF_DIRECTIVE_SHAPE'
            Require ([BitConverter]::ToUInt32($coff,$rowOffset+24)-eq0 -and [BitConverter]::ToUInt32($coff,$rowOffset+28)-eq0 -and
                     [BitConverter]::ToUInt16($coff,$rowOffset+32)-eq0 -and [BitConverter]::ToUInt16($coff,$rowOffset+34)-eq0) 'COFF_DIRECTIVE_RELOC'
            $chosen=[pscustomobject]@{lo=$rawPointer;hi=$rawPointer+$rawSize;ordinal=$ordinal}
        }elseif(($flags-band512)-ne0){
            Require ($info.Count-lt16) 'COFF_SHADOW_INFO_CAP'
            $fact=Get-P1CoffOtherInfoFact $coff $objectOrdinal $ordinal $sectionCount $symPointer $symCount
            $info.Add([pscustomobject]@{fact=$fact;lo=$rawPointer;hi=$rawPointer+$rawSize;range=($rawPointer-ne0 -and $rawSize-ne0)})
        }
    }
    Require ($null-ne$chosen) 'COFF_DIRECTIVE_MISSING'
    Require ($symPointer-eq0 -or $chosen.hi-le$symPointer) 'COFF_DIRECTIVE_SYMBOL_JOIN'
    foreach($span in $ranges){Require ($span.ordinal-eq$chosen.ordinal -or $chosen.hi-le$span.lo -or $span.hi-le$chosen.lo) 'COFF_DIRECTIVE_OVERLAP'}
    $infoRows=[Collections.Generic.List[object]]::new(16)
    foreach($row in $info){
        $disjoint=$row.range;$beforeSymbols=($row.range -and ($symPointer-eq0 -or $row.hi-le$symPointer))
        if($row.range){
            foreach($span in $ranges){
                if($span.ordinal-ne$row.fact.sectionOrdinal -and $row.hi-gt$span.lo -and $span.hi-gt$row.lo){$disjoint=$false}
            }
        }
        $infoRows.Add([pscustomobject]@{fact=$row.fact;disjoint=[int]$disjoint;beforeSymbols=[int]$beforeSymbols})
    }
    $directives=Get-P1DirectiveMismatchShadow $coff ([int]$chosen.lo) ([int]$chosen.hi) $objectOrdinal
    return [pscustomobject]@{objectOrdinal=$objectOrdinal;sections=$sectionCount;infoRows=$infoRows.ToArray();directives=$directives}
}
function Write-P1CoffPrelinkShadow($shadow,[int]$objectOrdinal){
    Require ($null-ne$shadow -and $shadow.objectOrdinal-eq$objectOrdinal -and $objectOrdinal-in@(0,1) -and
             $shadow.sections-ge1 -and $shadow.sections-le4096 -and $shadow.infoRows.Count-le16 -and
             $shadow.directives.objectOrdinal-eq$objectOrdinal -and $shadow.directives.mismatchRows.Count-le256 -and
             $shadow.directives.otherRows.Count-le256 -and $shadow.directives.otherRows.Count-eq$shadow.directives.otherOptions -and
             $shadow.directives.tokens-ge1 -and $shadow.directives.tokens-le256) 'COFF_SHADOW_SHAPE'
    foreach($row in $shadow.infoRows){
        $f=$row.fact
        Write-Host ("FLITZ_P1_COFF_SHADOW_INFO object={0} section={1} sections={2} name_class={3} flags={4} raw_size={5} raw_pointer={6} relocation_pointer={7} line_pointer={8} relocations={9} lines={10} disjoint={11} before_symbols={12} acceptance=NO raw=NO" -f
            $f.objectOrdinal,$f.sectionOrdinal,$f.sections,$f.nameClass,$f.flagsHex,$f.rawSize,$f.rawPointer,$f.relocationPointer,$f.linePointer,$f.relocations,$f.lines,$row.disjoint,$row.beforeSymbols)
    }
    foreach($row in $shadow.directives.mismatchRows){
        Write-Host ("FLITZ_P1_COFF_SHADOW_MISMATCH object={0} token={1} key_class={2} value_class={3} key_length={4} value_length={5} repeat={6} same_first_value={7} acceptance=NO raw=NO" -f
            $objectOrdinal,$row.ordinal,$row.keyClass,$row.valueClass,$row.keyLengthClass,$row.valueLengthClass,$row.repeat,$row.sameFirstValue)
    }
    foreach($row in $shadow.directives.otherRows){
        Write-Host ("FLITZ_P1_COFF_SHADOW_OTHER object={0} token={1} option_class={2} option_length={3} value_length={4} prefix={5} option_case={6} quoted={7} acceptance=NO raw=NO" -f
            $objectOrdinal,$row.ordinal,$row.optionClass,$row.optionLengthClass,$row.valueLengthClass,$row.prefix,$row.optionCase,$row.quoted)
    }
    Write-Host ("FLITZ_P1_COFF_SHADOW_COMPLETE object={0} sections={1} info={2} directive_bytes={3} tokens={4} mismatch={5} distinct_mismatch_keys={6} lib_classes={7} other_options={8} acceptance=NO raw=NO" -f
        $objectOrdinal,$shadow.sections,$shadow.infoRows.Count,$shadow.directives.directiveBytes,$shadow.directives.tokens,$shadow.directives.mismatchRows.Count,
        $shadow.directives.distinctMismatchKeys,($shadow.directives.libClasses-join','),$shadow.directives.otherOptions)
}
# Measured same-event own CLI/core profile only. Current R4 observed both
# exact 413-byte/11-token profiles with seven literal mismatch roles and
# one exact SDK-emitted x64 alternative at ordinal5. No arbitrary directive,
# alias, raw wire identity, or explicit linker argv option is admitted.
function Get-P1MeasuredOwnDirectiveSummary([byte[]]$directive,[int]$sectionCount,[int]$objectOrdinal,[bool]$freshOwnJoin){
    Require ($freshOwnJoin -and (($objectOrdinal-eq0 -and $sectionCount-eq1890) -or
             ($objectOrdinal-eq1 -and $sectionCount-eq1151))) 'MEASURED_DIRECTIVE_JOIN'
    Require ($null-ne$directive -and $directive.Length-eq413) 'MEASURED_DIRECTIVE_EXTENT'
    $start=0
    if($directive[0]-eq239 -and $directive[1]-eq187 -and $directive[2]-eq191){$start=3}
    for($position=$start;$position-lt$directive.Length;$position++){
        $octet=$directive[$position]
        Require ($octet-eq9 -or ($octet-ge32 -and $octet-le126)) 'MEASURED_DIRECTIVE_TEXT'
    }
    [string[]]$libNames=@('kernel32','advapi32','oldnames','msvcrt','msvcprt','vcruntime','ucrt')
    [string[]]$staticNames=@('libcmt','libcpmt','libvcruntime','libucrt','libcmtd','libcpmtd','libvcruntimed','libucrtd')
    [int[]]$keyPositions=@(0,1,2,4,6,7,8)
    [string[]]$keyNames=@('_MSC_VER','_ITERATOR_DEBUG_LEVEL','RuntimeLibrary','_CRT_STDIO_ISO_WIDE_SPECIFIERS','annotate_string','annotate_vector','annotate_optional')
    [string[]]$keyValues=@('1900','0','MD_DynamicRelease','0','0','0','0')
    [int[]]$libCounts=[int[]]::new(7);[int[]]$mismatchCounts=[int[]]::new(7)
    [int]$tokens=0;[int]$alternates=0;$cursor=$start
    while($cursor-lt$directive.Length){
        if($directive[$cursor]-in@(9,32)){$cursor+=1;continue}
        $stop=$cursor
        while($stop-lt$directive.Length -and $directive[$stop]-notin@(9,32)){
            Require ($stop-$cursor-lt256) 'MEASURED_DIRECTIVE_TOKEN_EXTENT';$stop+=1
        }
        Require ($tokens-lt11) 'MEASURED_DIRECTIVE_TOKEN_COUNT'
        [int]$ordinal=$tokens;$tokens+=1
        $word=[Text.Encoding]::ASCII.GetString($directive,$cursor,$stop-$cursor);$cursor=$stop
        $parsed=[regex]::Match($word,'\A[-/]([A-Za-z]+):(?:"([^" ]+)"|([^" ]+))\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant)
        Require $parsed.Success 'MEASURED_DIRECTIVE_GRAMMAR'
        $option=$parsed.Groups[1].Value.ToUpperInvariant()
        $value=$parsed.Groups[3].Value
        if($parsed.Groups[2].Success){$value=$parsed.Groups[2].Value}
        [int]$keyRole=-1
        for($k=0;$k-lt$keyPositions.Length;$k++){if($keyPositions[$k]-eq$ordinal){$keyRole=$k}}
        if($keyRole-ge0){
            Require ($option-ceq'FAILIFMISMATCH' -and $mismatchCounts[$keyRole]-eq0 -and
                     $value-ceq($keyNames[$keyRole]+'='+$keyValues[$keyRole])) 'MEASURED_DIRECTIVE_MISMATCH'
            $mismatchCounts[$keyRole]=1
        }elseif($ordinal-eq5){
            Require ($alternates-eq0 -and
                     $word-ceq'/alternatename:_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue') 'MEASURED_DIRECTIVE_ALTERNATE'
            $alternates=1
        }else{
            Require ($ordinal-in@(3,9,10) -and $option-ceq'DEFAULTLIB' -and
                     $value-cmatch'\A[A-Za-z0-9_]+(?:\.[Ll][Ii][Bb])?\z') 'MEASURED_DIRECTIVE_LIBRARY'
            $name=$value.ToLowerInvariant()
            if($name.EndsWith('.lib',[StringComparison]::Ordinal)){$name=$name.Substring(0,$name.Length-4)}
            Require ($name-cnotin$staticNames) 'STATIC_RUNTIME'
            [int]$libRole=-1
            for($k=0;$k-lt$libNames.Length;$k++){if($libNames[$k]-ceq$name){$libRole=$k}}
            Require ($libRole-in@(2,3,4) -and $libCounts[$libRole]-eq0) 'MEASURED_DIRECTIVE_LIBRARY'
            $libCounts[$libRole]=1
        }
    }
    Require ($tokens-eq11 -and $alternates-eq1 -and ($libCounts-join',')-ceq'0,0,1,1,1,0,0' -and
             ($mismatchCounts-join',')-ceq'1,1,1,1,1,1,1') 'MEASURED_DIRECTIVE_CONSERVATION'
    return [pscustomobject]@{role=$objectOrdinal;sections=$sectionCount;directiveBytes=$directive.Length;tokens=$tokens;
        libraries=$libCounts;mismatches=$mismatchCounts;mscVersion=1900;alternates=$alternates;measuredOwnDirective=1}
}
function Join-P1MeasuredOwnDirectiveSummaries($cliSummary,$coreSummary){
    # The complete internal own-role summaries are immediately joined;
    # neither unknown nor generic profile can enter this measured route.
    for($role=0;$role-lt2;$role++){
        $summary=$cliSummary;$expectedSections=1890
        if($role-eq1){$summary=$coreSummary;$expectedSections=1151}
        Require ($null-ne$summary -and $summary-is[pscustomobject]) 'MEASURED_DIRECTIVE_PAIR'
        foreach($field in @('role','sections','directiveBytes','tokens','libraries','mismatches','mscVersion','alternates','measuredOwnDirective','measuredCliInfo','measuredCoreInfo')){
            Require ($null-ne$summary.PSObject.Properties[$field]) 'MEASURED_DIRECTIVE_PAIR'
        }
        Require ($summary.role-is[int] -and $summary.role-eq$role -and
                 $summary.sections-is[int] -and $summary.sections-eq$expectedSections -and
                 $summary.directiveBytes-is[int] -and $summary.directiveBytes-eq413 -and
                 $summary.tokens-is[int] -and $summary.tokens-eq11 -and
                 $summary.libraries-is[int[]] -and $summary.libraries.Length-eq7 -and
                 $summary.mismatches-is[int[]] -and $summary.mismatches.Length-eq7 -and
                 ($summary.libraries-join',')-ceq'0,0,1,1,1,0,0' -and
                 ($summary.mismatches-join',')-ceq'1,1,1,1,1,1,1' -and
                 $summary.mscVersion-is[int] -and $summary.mscVersion-eq1900 -and
                 $summary.alternates-is[int] -and $summary.alternates-eq1 -and
                 $summary.measuredOwnDirective-is[int] -and $summary.measuredOwnDirective-eq1 -and
                 $summary.measuredCliInfo-is[int] -and $summary.measuredCliInfo-eq(1-$role) -and
                 $summary.measuredCoreInfo-is[int] -and $summary.measuredCoreInfo-eq$role) 'MEASURED_DIRECTIVE_PAIR'
    }
    [int[]]$libs=[int[]]::new(7);[int[]]$mismatches=[int[]]::new(7)
    for($i=0;$i-lt7;$i++){$libs[$i]=$cliSummary.libraries[$i]+$coreSummary.libraries[$i];$mismatches[$i]=$cliSummary.mismatches[$i]+$coreSummary.mismatches[$i]}
    return [pscustomobject]@{libraries=$libs;mismatches=$mismatches;mscVersion=1900;alternates=2;measuredOwnDirective=1}
}
function Get-P1CoffDirectiveSummary([byte[]]$coff,[int]$objectOrdinal=-1,[bool]$freshCliJoin=$false,[bool]$actualDiagnostic=$false,[bool]$freshCoreJoin=$false,[bool]$measuredDirectiveJoin=$false){
    Require ($objectOrdinal-in@(-1,0,1)) 'COFF_INFO_DIAG_SHAPE'
    Require ($null-ne$coff -and $coff.Length-ge60 -and $coff.Length-le16777216) 'COFF_EXTENT'
    Require ([BitConverter]::IsLittleEndian -and [BitConverter]::ToUInt16($coff,0)-eq34404 -and [BitConverter]::ToUInt16($coff,16)-eq0) 'COFF_HEADER'
    [int]$sectionCount=[BitConverter]::ToUInt16($coff,2)
    Require ($sectionCount-ge1 -and $sectionCount-le4096) 'COFF_SECTION_COUNT'
    [long]$tableEnd=20L+40L*$sectionCount;[long]$extent=$coff.Length
    Require ($tableEnd-le$extent) 'COFF_SECTION_TABLE'
    [long]$symPointer=[BitConverter]::ToUInt32($coff,8)
    [long]$symCount=[BitConverter]::ToUInt32($coff,12)
    if($symPointer-ne0){
        Require ($tableEnd-le$symPointer -and $symPointer-le($extent-4L) -and ($symCount*18L)-le($extent-$symPointer-4L)) 'COFF_SYMBOL_EXTENT'
    }else{Require ($symCount-eq0) 'COFF_SYMBOL_EXTENT'}
    $ranges=[Collections.Generic.List[object]]::new($sectionCount)
    $chosen=$null;$measuredInfo=$null;[int]$measuredRole=-1
    for($ordinal=0;$ordinal-lt$sectionCount;$ordinal++){
        $rowOffset=20+40*$ordinal
        $sectionName=[Text.Encoding]::ASCII.GetString($coff,$rowOffset,8)
        [long]$rawSize=[BitConverter]::ToUInt32($coff,$rowOffset+16)
        [long]$rawPointer=[BitConverter]::ToUInt32($coff,$rowOffset+20)
        [uint32]$flags=[BitConverter]::ToUInt32($coff,$rowOffset+36)
        if($rawPointer-ne0){
            Require ($tableEnd-le$rawPointer -and $rawPointer-le$extent -and $rawSize-le($extent-$rawPointer)) 'COFF_RAW_EXTENT'
            if($rawSize-ne0){$ranges.Add([pscustomobject]@{lo=$rawPointer;hi=$rawPointer+$rawSize;ordinal=$ordinal})}
        }else{Require ($rawSize-eq0 -or ($flags-band128)-ne0) 'COFF_RAW_EXTENT'}
        if($sectionName-ceq'.drectve'){
            Require ($null-eq$chosen) 'COFF_DIRECTIVE_DUPLICATE'
            Require (($flags-band512)-ne0 -and $rawPointer-ne0 -and $rawSize-ge1 -and $rawSize-le65536) 'COFF_DIRECTIVE_SHAPE'
            Require ([BitConverter]::ToUInt32($coff,$rowOffset+24)-eq0 -and [BitConverter]::ToUInt32($coff,$rowOffset+28)-eq0 -and
                     [BitConverter]::ToUInt16($coff,$rowOffset+32)-eq0 -and [BitConverter]::ToUInt16($coff,$rowOffset+34)-eq0) 'COFF_DIRECTIVE_RELOC'
            $chosen=[pscustomobject]@{lo=$rawPointer;hi=$rawPointer+$rawSize;ordinal=$ordinal}
        }else{
            if(($flags-band512)-ne0 -and (Test-P1MeasuredCliChks64 $coff $objectOrdinal $ordinal $sectionCount $symPointer $freshCliJoin)){
                Require ($null-eq$measuredInfo) 'COFF_MEASURED_CLI_OVERLAP'
                $measuredInfo=[pscustomobject]@{lo=$rawPointer;hi=$rawPointer+$rawSize;ordinal=$ordinal};$measuredRole=0
            }elseif(($flags-band512)-ne0 -and (Test-P1MeasuredCoreChks64 $coff $objectOrdinal $ordinal $sectionCount $symPointer $freshCoreJoin)){
                Require ($null-eq$measuredInfo) 'COFF_MEASURED_CORE_OVERLAP'
                $measuredInfo=[pscustomobject]@{lo=$rawPointer;hi=$rawPointer+$rawSize;ordinal=$ordinal};$measuredRole=1
            }else{
                if($actualDiagnostic -and $objectOrdinal-ge0 -and ($flags-band512)-ne0){
                    $fact=Get-P1CoffOtherInfoFact $coff $objectOrdinal $ordinal $sectionCount $symPointer $symCount
                    Write-Host ("FLITZ_P1_COFF_OTHER_INFO_DIAG object={0} section={1} sections={2} name_class={3} flags={4} raw_size={5} raw_pointer={6} relocation_pointer={7} line_pointer={8} relocations={9} lines={10} raw=NO" -f
                        $fact.objectOrdinal,$fact.sectionOrdinal,$fact.sections,$fact.nameClass,$fact.flagsHex,$fact.rawSize,
                        $fact.rawPointer,$fact.relocationPointer,$fact.linePointer,$fact.relocations,$fact.lines)
                }
                Require (($flags-band512)-eq0) 'COFF_OTHER_INFO'
            }
        }
    }
    Require ($null-ne$chosen) 'COFF_DIRECTIVE_MISSING'
    Require ($symPointer-eq0 -or $chosen.hi-le$symPointer) 'COFF_DIRECTIVE_SYMBOL_JOIN'
    foreach($span in $ranges){Require ($span.ordinal-eq$chosen.ordinal -or $chosen.hi-le$span.lo -or $span.hi-le$chosen.lo) 'COFF_DIRECTIVE_OVERLAP'}
    if($null-ne$measuredInfo){
        foreach($span in $ranges){
            if($measuredRole-eq0){Require ($span.ordinal-eq$measuredInfo.ordinal -or $measuredInfo.hi-le$span.lo -or $span.hi-le$measuredInfo.lo) 'COFF_MEASURED_CLI_OVERLAP'}
            else{Require ($span.ordinal-eq$measuredInfo.ordinal -or $measuredInfo.hi-le$span.lo -or $span.hi-le$measuredInfo.lo) 'COFF_MEASURED_CORE_OVERLAP'}
        }
    }
    $directive=[byte[]]::new([int]($chosen.hi-$chosen.lo))
    [Array]::Copy($coff,[int]$chosen.lo,$directive,0,$directive.Length)
    if($measuredDirectiveJoin){
        $freshOwnJoin=(($objectOrdinal-eq0 -and $freshCliJoin) -or ($objectOrdinal-eq1 -and $freshCoreJoin))
        Require ($null-ne$measuredInfo -and $measuredRole-eq$objectOrdinal -and $freshOwnJoin) 'MEASURED_DIRECTIVE_JOIN'
        $own=Get-P1MeasuredOwnDirectiveSummary $directive $sectionCount $objectOrdinal $freshOwnJoin
        return [pscustomobject]@{role=$own.role;sections=$own.sections;directiveBytes=$own.directiveBytes;tokens=$own.tokens;
            libraries=$own.libraries;mismatches=$own.mismatches;mscVersion=$own.mscVersion;alternates=$own.alternates;measuredOwnDirective=1;
            measuredCliInfo=[int]($measuredRole-eq0);measuredCoreInfo=[int]($measuredRole-eq1)}
    }
    $summary=Get-P1DirectiveSummary $directive $sectionCount
    return [pscustomobject]@{sections=$summary.sections;directiveBytes=$summary.directiveBytes;tokens=$summary.tokens;
        libraries=$summary.libraries;mismatches=$summary.mismatches;mscVersion=$summary.mscVersion;
        measuredCliInfo=[int]($null-ne$measuredInfo -and $measuredRole-eq0);measuredCoreInfo=[int]($null-ne$measuredInfo -and $measuredRole-eq1)}
}
function Join-P1CoffDirectiveSummaries($cliSummary,$coreSummary){
    # Both owners are internally constructed by the exact parser immediately
    # before this join. Do not accept arbitrary external object/getter shapes.
    foreach($summary in @($cliSummary,$coreSummary)){
        Require ($null-ne$summary -and $summary-is[pscustomobject] -and
                 $summary.sections-is[int] -and $summary.sections-ge1 -and $summary.sections-le4096 -and
                 $summary.directiveBytes-is[int] -and $summary.directiveBytes-ge1 -and $summary.directiveBytes-le65536 -and
                 $summary.tokens-is[int] -and $summary.tokens-ge1 -and $summary.tokens-le256 -and
                 $summary.libraries-is[int[]] -and $summary.libraries.Length-eq7 -and
                 $summary.mismatches-is[int[]] -and $summary.mismatches.Length-eq3 -and
                 $summary.mscVersion-is[int]) 'COFF_PAIR_SHAPE'
        $sum=0
        foreach($count in $summary.libraries){Require ($count-ge0 -and $count-le256) 'COFF_PAIR_SHAPE';$sum+=$count}
        foreach($count in $summary.mismatches){Require ($count-ge0 -and $count-le256) 'COFF_PAIR_SHAPE';$sum+=$count}
        Require ($summary.libraries[3]-gt0 -and $sum-eq$summary.tokens -and
                 (($summary.mismatches[0]-eq0 -and $summary.mscVersion-eq0) -or
                  ($summary.mismatches[0]-gt0 -and $summary.mscVersion-ge1900 -and $summary.mscVersion-le1999))) 'COFF_PAIR_SHAPE'
    }
    Require ($cliSummary.mscVersion-eq0 -or $coreSummary.mscVersion-eq0 -or $cliSummary.mscVersion-eq$coreSummary.mscVersion) 'COFF_PAIR_MSC_CONFLICT'
    [int[]]$libs=[int[]]::new(7);[int[]]$mismatches=[int[]]::new(3)
    for($i=0;$i-lt7;$i++){$libs[$i]=$cliSummary.libraries[$i]+$coreSummary.libraries[$i]}
    for($i=0;$i-lt3;$i++){$mismatches[$i]=$cliSummary.mismatches[$i]+$coreSummary.mismatches[$i]}
    return [pscustomobject]@{libraries=$libs;mismatches=$mismatches;mscVersion=[Math]::Max($cliSummary.mscVersion,$coreSummary.mscVersion)}
}


# Fixed wholly invented x64 COFF/directive wire fixtures; no file/child.
function Set-P1ExactFixtureBytes([byte[]]$target,[int]$offset,[byte[]]$value){
    Require ($null-ne$target -and $null-ne$value -and $offset-ge0 -and $value.Length-le($target.Length-$offset)) 'COFF_KAT_GEOMETRY'
    [Array]::Copy($value,0,$target,$offset,$value.Length)
}
function New-P1CoffFixture([byte[]]$directive,[int]$sections=2,[bool]$symbols=$false){
    Require ($null-ne$directive -and $directive.Length-le65536 -and $sections-ge2 -and $sections-le4096) 'COFF_KAT_GEOMETRY'
    $tableEnd=20+40*$sections;$dp=$tableEnd+4
    $symbolExtent=0;if($symbols){$symbolExtent=22}
    $r=[byte[]]::new($dp+$directive.Length+$symbolExtent)
    Set-P1ExactFixtureBytes $r 0 ([BitConverter]::GetBytes([uint16]34404))
    Set-P1ExactFixtureBytes $r 2 ([BitConverter]::GetBytes([uint16]$sections))
    if($symbols){
        Set-P1ExactFixtureBytes $r 8 ([BitConverter]::GetBytes([uint32]($dp+$directive.Length)))
        Set-P1ExactFixtureBytes $r 12 ([BitConverter]::GetBytes([uint32]1))
        Set-P1ExactFixtureBytes $r ($r.Length-4) ([BitConverter]::GetBytes([uint32]4))
    }
    $enc=[Text.Encoding]::ASCII
    Set-P1ExactFixtureBytes $r 20 ($enc.GetBytes('.text'))
    Set-P1ExactFixtureBytes $r 36 ([BitConverter]::GetBytes([uint32]4))
    Set-P1ExactFixtureBytes $r 40 ([BitConverter]::GetBytes([uint32]$tableEnd))
    Set-P1ExactFixtureBytes $r 56 ([BitConverter]::GetBytes([uint32]32))
    Set-P1ExactFixtureBytes $r 60 ($enc.GetBytes('.drectve'))
    Set-P1ExactFixtureBytes $r 76 ([BitConverter]::GetBytes([uint32]$directive.Length))
    Set-P1ExactFixtureBytes $r 80 ([BitConverter]::GetBytes([uint32]$dp))
    Set-P1ExactFixtureBytes $r 96 ([BitConverter]::GetBytes([uint32]512))
    for($i=2;$i-lt$sections;$i++){
        $at=20+40*$i
        Set-P1ExactFixtureBytes $r $at ($enc.GetBytes('.bss'))
        Set-P1ExactFixtureBytes $r ($at+36) ([BitConverter]::GetBytes([uint32]128))
    }
    Set-P1ExactFixtureBytes $r $tableEnd ($enc.GetBytes('ABCD'))
    Set-P1ExactFixtureBytes $r $dp $directive
    return ,$r
}
function Copy-P1CoffFixturePatch([byte[]]$original,[int]$offset,[byte[]]$replacement){
    [byte[]]$r=$original.Clone()
    Set-P1ExactFixtureBytes $r $offset $replacement
    return ,$r
}
function Test-P1CoffRejected([byte[]]$raw,[string]$reason,[bool]$onlyDirective=$false){
    $rejected=$false
    try{
        if($onlyDirective){$null=Get-P1DirectiveSummary $raw 2}
        else{$null=Get-P1CoffDirectiveSummary $raw}
    }catch{
        Require ($_.Exception.Message-ceq$reason) 'COFF_KAT_REASON'
        $rejected=$true
    }
    Require $rejected 'COFF_KAT_ADMITTED'
}
# Invented full-size wire only; no actual object body or historical SHA pin.
function New-P1MeasuredCliInfoFixture{
    [byte[]]$wire=[byte[]]::new(642158)
    $enc=[Text.Encoding]::ASCII
    $directive=$enc.GetBytes('/DEFAULTLIB:msvcrt')
    [Array]::Copy([BitConverter]::GetBytes([uint16]34404),0,$wire,0,2)
    [Array]::Copy([BitConverter]::GetBytes([uint16]1890),0,$wire,2,2)
    [Array]::Copy($enc.GetBytes('.drectve'),0,$wire,20,8)
    [Array]::Copy([BitConverter]::GetBytes([uint32]$directive.Length),0,$wire,36,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]75620),0,$wire,40,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]512),0,$wire,56,4)
    [Array]::Copy($directive,0,$wire,75620,$directive.Length)
    [int]$last=20+40*1889
    [Array]::Copy($enc.GetBytes('.chks64'),0,$wire,$last,7)
    [Array]::Copy([BitConverter]::GetBytes([uint32]15120),0,$wire,$last+16,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]75748),0,$wire,$last+20,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]2560),0,$wire,$last+36,4)
    return ,$wire
}
function Test-P1MeasuredCliInfoRejected([byte[]]$wire,[int]$role,[bool]$join,[string]$reason){
    $refused=$false
    try{$null=Get-P1CoffDirectiveSummary $wire $role $join $false}
    catch{Require ($_.Exception.Message-ceq$reason) 'COFF_MEASURED_CLI_KAT';$refused=$true}
    Require $refused 'COFF_MEASURED_CLI_KAT'
}
function Test-P1MeasuredCliInfoKat{
    $wire=New-P1MeasuredCliInfoFixture
    $summary=Get-P1CoffDirectiveSummary $wire 0 $true $false
    Require ($summary.sections-eq1890 -and $summary.measuredCliInfo-is[int] -and $summary.measuredCliInfo-eq1 -and
             $summary.tokens-eq1 -and ($summary.libraries-join',')-ceq'0,0,0,1,0,0,0') 'COFF_MEASURED_CLI_KAT'
    $refused=0
    Test-P1MeasuredCliInfoRejected $wire 0 $false 'COFF_OTHER_INFO';$refused+=1
    Test-P1MeasuredCliInfoRejected $wire 1 $true 'COFF_OTHER_INFO';$refused+=1
    [byte[]]$short=[byte[]]::new(642157);[Array]::Copy($wire,0,$short,0,$short.Length)
    Test-P1MeasuredCliInfoRejected $short 0 $true 'COFF_OTHER_INFO';$refused+=1
    [int]$last=20+40*1889
    $numeric=@(
        [pscustomobject]@{offset=$last+36;width=4;value=512;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+36;width=4;value=2592;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+36;width=4;value=2561;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+16;width=4;value=15119;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+16;width=4;value=15128;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+20;width=4;value=0;reason='COFF_RAW_EXTENT'}
        [pscustomobject]@{offset=$last+20;width=4;value=75619;reason='COFF_RAW_EXTENT'}
        [pscustomobject]@{offset=$last+20;width=4;value=642157;reason='COFF_RAW_EXTENT'}
        [pscustomobject]@{offset=$last+24;width=4;value=1;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+28;width=4;value=1;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+32;width=2;value=1;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+34;width=2;value=1;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=8;width=4;value=75848;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=96;width=4;value=512;reason='COFF_OTHER_INFO'}

    )
    foreach($row in $numeric){
        if($row.width-eq2){$patch=[BitConverter]::GetBytes([uint16]$row.value)}
        else{$patch=[BitConverter]::GetBytes([uint32]$row.value)}
        Test-P1MeasuredCliInfoRejected (Copy-P1CoffFixturePatch $wire $row.offset $patch) 0 $true $row.reason
        $refused+=1
    }
    $name=[Text.Encoding]::ASCII.GetBytes('.chks64x')
    Test-P1MeasuredCliInfoRejected (Copy-P1CoffFixturePatch $wire $last $name) 0 $true 'COFF_OTHER_INFO';$refused+=1
    [byte[]]$moved=$wire.Clone()
    [Array]::Copy($moved,$last,$moved,$last-40,40);[Array]::Clear($moved,$last,40)
    Test-P1MeasuredCliInfoRejected $moved 0 $true 'COFF_OTHER_INFO';$refused+=1
    [byte[]]$overlap=$wire.Clone()
    [Array]::Copy([BitConverter]::GetBytes([uint32]16),0,$overlap,76,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]75748),0,$overlap,80,4)
    Test-P1MeasuredCliInfoRejected $overlap 0 $true 'COFF_MEASURED_CLI_OVERLAP';$refused+=1
    Require ($refused-eq20) 'COFF_MEASURED_CLI_KAT'
    Write-Host 'FLITZ_P1_COFF_MEASURED_CLI_INFO_SYNTHETIC positives=1 refused=20 actual_object=NO raw=NO file_io=NO process=NO'
}
# Invented core role1 geometry only; no actual object body or hash.
function New-P1MeasuredCoreInfoFixture{
    [byte[]]$wire=[byte[]]::new(309023)
    $enc=[Text.Encoding]::ASCII
    $directive=$enc.GetBytes('/DEFAULTLIB:msvcrt')
    [Array]::Copy([BitConverter]::GetBytes([uint16]34404),0,$wire,0,2)
    [Array]::Copy([BitConverter]::GetBytes([uint16]1151),0,$wire,2,2)
    [Array]::Copy($enc.GetBytes('.drectve'),0,$wire,20,8)
    [Array]::Copy([BitConverter]::GetBytes([uint32]$directive.Length),0,$wire,36,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]46060),0,$wire,40,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]512),0,$wire,56,4)
    [Array]::Copy($directive,0,$wire,46060,$directive.Length)
    [int]$last=20+40*1150
    [Array]::Copy($enc.GetBytes('.chks64'),0,$wire,$last,7)
    [Array]::Copy([BitConverter]::GetBytes([uint32]9208),0,$wire,$last+16,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]46188),0,$wire,$last+20,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]2560),0,$wire,$last+36,4)
    return ,$wire
}
function Test-P1MeasuredCoreInfoRejected([byte[]]$wire,[int]$role,[bool]$join,[string]$reason){
    $refused=$false
    try{$null=Get-P1CoffDirectiveSummary $wire $role $false $false $join}
    catch{Require ($_.Exception.Message-ceq$reason) 'COFF_MEASURED_CORE_KAT';$refused=$true}
    Require $refused 'COFF_MEASURED_CORE_KAT'
}
function Test-P1MeasuredCoreInfoKat{
    $wire=New-P1MeasuredCoreInfoFixture
    $summary=Get-P1CoffDirectiveSummary $wire 1 $false $false $true
    Require ($summary.sections-eq1151 -and $summary.measuredCoreInfo-is[int] -and $summary.measuredCoreInfo-eq1 -and
             $summary.measuredCliInfo-eq0 -and $summary.tokens-eq1 -and ($summary.libraries-join',')-ceq'0,0,0,1,0,0,0') 'COFF_MEASURED_CORE_KAT'
    $refused=0
    Test-P1MeasuredCoreInfoRejected $wire 1 $false 'COFF_OTHER_INFO';$refused+=1
    Test-P1MeasuredCoreInfoRejected $wire 0 $true 'COFF_OTHER_INFO';$refused+=1
    [byte[]]$short=[byte[]]::new(309022);[Array]::Copy($wire,0,$short,0,$short.Length)
    Test-P1MeasuredCoreInfoRejected $short 1 $true 'COFF_OTHER_INFO';$refused+=1
    [int]$last=20+40*1150
    $numeric=@(
        [pscustomobject]@{offset=$last+36;width=4;value=512;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+36;width=4;value=2592;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+36;width=4;value=2561;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+16;width=4;value=9207;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+16;width=4;value=9216;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+20;width=4;value=0;reason='COFF_RAW_EXTENT'}
        [pscustomobject]@{offset=$last+20;width=4;value=46059;reason='COFF_RAW_EXTENT'}
        [pscustomobject]@{offset=$last+20;width=4;value=309022;reason='COFF_RAW_EXTENT'}
        [pscustomobject]@{offset=$last+24;width=4;value=1;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+28;width=4;value=1;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+32;width=2;value=1;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=$last+34;width=2;value=1;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=8;width=4;value=46288;reason='COFF_OTHER_INFO'}
        [pscustomobject]@{offset=96;width=4;value=512;reason='COFF_OTHER_INFO'}
    )
    foreach($row in $numeric){
        if($row.width-eq2){$patch=[BitConverter]::GetBytes([uint16]$row.value)}
        else{$patch=[BitConverter]::GetBytes([uint32]$row.value)}
        Test-P1MeasuredCoreInfoRejected (Copy-P1CoffFixturePatch $wire $row.offset $patch) 1 $true $row.reason
        $refused+=1
    }
    $name=[Text.Encoding]::ASCII.GetBytes('.chks64x')
    Test-P1MeasuredCoreInfoRejected (Copy-P1CoffFixturePatch $wire $last $name) 1 $true 'COFF_OTHER_INFO';$refused+=1
    [byte[]]$moved=$wire.Clone()
    [Array]::Copy($moved,$last,$moved,$last-40,40);[Array]::Clear($moved,$last,40)
    Test-P1MeasuredCoreInfoRejected $moved 1 $true 'COFF_OTHER_INFO';$refused+=1
    [byte[]]$overlap=$wire.Clone()
    [Array]::Copy([BitConverter]::GetBytes([uint32]16),0,$overlap,76,4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]46188),0,$overlap,80,4)
    Test-P1MeasuredCoreInfoRejected $overlap 1 $true 'COFF_MEASURED_CORE_OVERLAP';$refused+=1
    Require ($refused-eq20) 'COFF_MEASURED_CORE_KAT'
    Write-Host 'FLITZ_P1_COFF_MEASURED_CORE_INFO_SYNTHETIC positives=1 refused=20 actual_object=NO raw=NO file_io=NO process=NO'
}
function Test-P1CoffShadowRejected([byte[]]$wire,[int]$role,[string]$reason){
    $refused=$false
    try{$null=Get-P1CoffPrelinkShadow $wire $role}
    catch{Require ($_.Exception.Message-ceq$reason) 'COFF_SHADOW_KAT';$refused=$true}
    Require $refused 'COFF_SHADOW_KAT'
}
# Invented profile words and own-shaped COFF fixtures only. The actual
# order of the three known libraries was not observed; this fixture and
# its complete permutation deliberately use different allowed orders.
function New-P1MeasuredDirectiveWords([bool]$bare=$false){
    [string[]]$words=@(
        '/FAILIFMISMATCH:"_MSC_VER=1900"'
        '/FAILIFMISMATCH:"_ITERATOR_DEBUG_LEVEL=0"'
        '/FAILIFMISMATCH:"RuntimeLibrary=MD_DynamicRelease"'
        '/DEFAULTLIB:"msvcprt"'
        '/FAILIFMISMATCH:"_CRT_STDIO_ISO_WIDE_SPECIFIERS=0"'
        '/alternatename:_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue'
        '/FAILIFMISMATCH:"annotate_string=0"'
        '/FAILIFMISMATCH:"annotate_vector=0"'
        '/FAILIFMISMATCH:"annotate_optional=0"'
        '/DEFAULTLIB:"msvcrt"'
        '/DEFAULTLIB:"oldnames"')
    if($bare){for($i=0;$i-lt$words.Length;$i++){$words[$i]=$words[$i].Replace('"','')}}
    return ,$words
}
function New-P1MeasuredDirectiveWire([string[]]$words,[int]$extent=413,[bool]$withBom=$true){
    Require ($null-ne$words -and $words.Length-ge1 -and $words.Length-le12 -and $extent-ge1 -and $extent-le1024) 'MEASURED_DIRECTIVE_KAT'
    $body=[Text.Encoding]::ASCII.GetBytes(($words-join' '))
    [int]$start=0;if($withBom){$start=3}
    Require ($body.Length-le($extent-$start)) 'MEASURED_DIRECTIVE_KAT'
    [byte[]]$wire=[byte[]]::new($extent)
    for($i=0;$i-lt$wire.Length;$i++){$wire[$i]=32}
    if($withBom){$wire[0]=239;$wire[1]=187;$wire[2]=191}
    [Array]::Copy($body,0,$wire,$start,$body.Length)
    return ,$wire
}
function Test-P1MeasuredOwnDirectiveRejected([byte[]]$directive,[int]$sectionCount,[int]$role,[bool]$join,[string]$reason){
    $refused=$false
    try{$null=Get-P1MeasuredOwnDirectiveSummary $directive $sectionCount $role $join}
    catch{Require ($_.Exception.Message-ceq$reason) 'MEASURED_DIRECTIVE_KAT';$refused=$true}
    Require $refused 'MEASURED_DIRECTIVE_KAT'
}
function New-P1MeasuredOwnCoffFixture([byte[]]$directive,[int]$role){
    Require ($role-in@(0,1) -and $null-ne$directive -and $directive.Length-eq413) 'MEASURED_DIRECTIVE_KAT'
    if($role-eq0){$wire=New-P1MeasuredCliInfoFixture;$sectionCount=1890}
    else{$wire=New-P1MeasuredCoreInfoFixture;$sectionCount=1151}
    [int]$tableEnd=20+40*$sectionCount;[int]$last=20+40*($sectionCount-1)
    Set-P1ExactFixtureBytes $wire 36 ([BitConverter]::GetBytes([uint32]$directive.Length))
    Set-P1ExactFixtureBytes $wire $tableEnd $directive
    Set-P1ExactFixtureBytes $wire ($last+20) ([BitConverter]::GetBytes([uint32]($tableEnd+512)))
    return ,$wire
}
function Test-P1MeasuredOwnCoffRejected([byte[]]$wire,[int]$role,[bool]$cli,[bool]$core,[bool]$measured,[string]$reason){
    $refused=$false
    try{$null=Get-P1CoffDirectiveSummary $wire $role $cli $false $core $measured}
    catch{Require ($_.Exception.Message-ceq$reason) 'MEASURED_DIRECTIVE_KAT';$refused=$true}
    Require $refused 'MEASURED_DIRECTIVE_KAT'
}
function Copy-P1MeasuredPairFixture($summary){
    return [pscustomobject]@{role=$summary.role;sections=$summary.sections;directiveBytes=$summary.directiveBytes;tokens=$summary.tokens;
        libraries=[int[]]$summary.libraries.Clone();mismatches=[int[]]$summary.mismatches.Clone();mscVersion=$summary.mscVersion;
        alternates=$summary.alternates;measuredOwnDirective=$summary.measuredOwnDirective;
        measuredCliInfo=$summary.measuredCliInfo;measuredCoreInfo=$summary.measuredCoreInfo}
}
function Test-P1MeasuredPairRejected($cli,$core){
    $refused=$false
    try{$null=Join-P1MeasuredOwnDirectiveSummaries $cli $core}
    catch{Require ($_.Exception.Message-ceq'MEASURED_DIRECTIVE_PAIR') 'MEASURED_DIRECTIVE_KAT';$refused=$true}
    Require $refused 'MEASURED_DIRECTIVE_KAT'
}
# Corrected own-role geometry only. Current exact compiler sources have not
# been byte-reproducible across hosted events. Historical strict fixture
# parsers remain unchanged; this gate itself never invokes LINK.
function Add-P1CorrectedObjectRange($rangeKeys,[long]$lo,[long]$length,[long]$tableEnd,[long]$symbolPointer){
    Require ($length-gt0 -and $lo-ge$tableEnd -and $lo-le$symbolPointer -and
             $length-le($symbolPointer-$lo) -and $symbolPointer-lt1048576L -and $rangeKeys.Count-lt5670) 'CORRECTED_COFF_RANGE'
    [long]$hi=$lo+$length
    $rangeKeys.Add(($lo-shl20)-bor$hi)
}
function Test-P1CorrectedLongName([byte[]]$coff,[long]$stringStart,[long]$stringBytes,[long]$offset){
    # The complete bounded terminal string table ends in NUL (checked once).
    # All admitted offsets have a bounded terminator without exposing content.
    return ($null-ne$coff -and $stringBytes-ge4L -and $offset-ge4L -and $offset-lt$stringBytes -and
            $stringStart-ge0L -and $stringStart-le$coff.Length -and $stringBytes-eq($coff.Length-$stringStart))
}
function Get-P1CorrectedOwnCoffGate([byte[]]$coff,[int]$role,[bool]$freshOwnJoin){
    Require ($freshOwnJoin -and $role-in@(0,1) -and $null-ne$coff -and [BitConverter]::IsLittleEndian) 'CORRECTED_COFF_JOIN'
    [int]$expectedSections=1890;[long]$min=638976L;[long]$end=643072L
    if($role-eq1){$expectedSections=1151;$min=307200L;$end=311296L}
    [long]$extent=$coff.Length
    Require ($extent-ge$min -and $extent-lt$end) 'CORRECTED_COFF_EXTENT'
    Require ([BitConverter]::ToUInt16($coff,0)-eq34404 -and [BitConverter]::ToUInt16($coff,16)-eq0 -and
             ([BitConverter]::ToUInt16($coff,18)-band8194)-eq0) 'COFF_HEADER'
    [int]$sections=[BitConverter]::ToUInt16($coff,2)
    Require ($sections-eq$expectedSections) 'COFF_SECTION_COUNT'
    [long]$tableEnd=20L+40L*$sections
    [long]$symbolPointer=[BitConverter]::ToUInt32($coff,8)
    [long]$symbolCount=[BitConverter]::ToUInt32($coff,12)
    Require ($tableEnd-le$symbolPointer -and $symbolPointer-le($extent-4L) -and
             $symbolCount-gt0L -and $symbolCount-le(($extent-$symbolPointer-4L)/18L)) 'CORRECTED_COFF_SYMBOL'
    [long]$symbolBytes=18L*$symbolCount;[long]$stringStart=$symbolPointer+$symbolBytes
    Require ($symbolBytes-le($extent-$symbolPointer-4L) -and $stringStart-le($extent-4L)) 'CORRECTED_COFF_SYMBOL'
    [long]$stringBytes=[BitConverter]::ToUInt32($coff,[int]$stringStart)
    Require ($stringBytes-ge4L -and $stringBytes-eq($extent-$stringStart) -and
             ($stringBytes-eq4L -or $coff[$extent-1L]-eq0)) 'CORRECTED_COFF_STRING'
    [long]$symbolOrdinal=0;[long]$primary=0;[long]$auxiliary=0;[long]$longSymbols=0
    while($symbolOrdinal-lt$symbolCount){
        [int]$at=$symbolPointer+18L*$symbolOrdinal
        [int]$aux=$coff[$at+17]
        [int]$section=[BitConverter]::ToInt16($coff,$at+12)
        Require ($aux-le($symbolCount-$symbolOrdinal-1L) -and $section-ge-2 -and $section-le$sections) 'CORRECTED_COFF_SYMBOL'
        if([BitConverter]::ToUInt32($coff,$at)-eq0){
            Require (Test-P1CorrectedLongName $coff $stringStart $stringBytes ([BitConverter]::ToUInt32($coff,$at+4))) 'CORRECTED_COFF_STRING'
            $longSymbols+=1
        }
        $primary+=1;$auxiliary+=$aux;$symbolOrdinal+=1L+$aux
    }
    Require ($symbolOrdinal-eq$symbolCount -and $primary+$auxiliary-eq$symbolCount) 'CORRECTED_COFF_SYMBOL'
    $ranges=[Collections.Generic.List[long]]::new(3*$sections)
    [long]$rawBytes=0;[long]$relocationBytes=0;[long]$lineBytes=0
    [int]$rawRanges=0;[int]$relocationRanges=0;[int]$lineRanges=0;[int]$longSections=0
    [int]$infoCount=0;[int]$directiveCount=0;[int]$directiveStart=-1
    for($i=0;$i-lt$sections;$i++){
        [int]$row=20+40*$i
        $name=[Text.Encoding]::ASCII.GetString($coff,$row,8)
        if($coff[$row]-eq47){
            # Documented long section names are slash + decimal string-table
            # offset. No alternate base/undocumented syntax in this profile.
            [long]$offset=0;[int]$digits=0;$padding=$false
            for($k=1;$k-lt8;$k++){
                [int]$ch=$coff[$row+$k]
                if($ch-eq0){$padding=$true;continue}
                Require (-not$padding -and $ch-ge48 -and $ch-le57) 'CORRECTED_COFF_STRING'
                $offset=10L*$offset+($ch-48);$digits+=1
            }
            Require ($digits-gt0 -and (Test-P1CorrectedLongName $coff $stringStart $stringBytes $offset)) 'CORRECTED_COFF_STRING'
            $longSections+=1
        }
        [long]$rawSize=[BitConverter]::ToUInt32($coff,$row+16)
        [long]$rawPointer=[BitConverter]::ToUInt32($coff,$row+20)
        [long]$relocPointer=[BitConverter]::ToUInt32($coff,$row+24)
        [long]$linePointer=[BitConverter]::ToUInt32($coff,$row+28)
        [int]$relocCount=[BitConverter]::ToUInt16($coff,$row+32)
        [int]$lineCount=[BitConverter]::ToUInt16($coff,$row+34)
        [uint32]$flags=[BitConverter]::ToUInt32($coff,$row+36)
        if($rawPointer-ne0L){
            Require ($rawPointer-ge$tableEnd -and $rawPointer-le$symbolPointer -and $rawSize-le($symbolPointer-$rawPointer)) 'COFF_RAW_EXTENT'
            if($rawSize-gt0L){Add-P1CorrectedObjectRange $ranges $rawPointer $rawSize $tableEnd $symbolPointer;$rawBytes+=$rawSize;$rawRanges+=1}
        }else{Require ($rawSize-eq0L -or ($flags-band128)-ne0) 'COFF_RAW_EXTENT'}
        # A 65535-entry relocation table cannot fit either selected bounded
        # extent after its exact section table, so this profile refuses overflow.
        Require (($flags-band16777216)-eq0 -and $relocCount-lt65535) 'CORRECTED_COFF_RELOCATION'
        if($relocCount-eq0){Require ($relocPointer-eq0L) 'CORRECTED_COFF_RELOCATION'}
        else{
            [long]$n=10L*$relocCount
            Add-P1CorrectedObjectRange $ranges $relocPointer $n $tableEnd $symbolPointer
            $relocationBytes+=$n;$relocationRanges+=1
        }
        if($lineCount-eq0){Require ($linePointer-eq0L) 'CORRECTED_COFF_LINE'}
        else{
            [long]$n=6L*$lineCount
            Add-P1CorrectedObjectRange $ranges $linePointer $n $tableEnd $symbolPointer
            $lineBytes+=$n;$lineRanges+=1
        }
        if([string]::Equals($name,'.drectve',[StringComparison]::Ordinal)){
            Require ($directiveCount-eq0 -and ($flags-band512)-ne0 -and $rawPointer-ne0L -and
                     $rawSize-eq413L -and $relocPointer-eq0L -and $linePointer-eq0L -and
                     $relocCount-eq0 -and $lineCount-eq0) 'COFF_DIRECTIVE_SHAPE'
            $directiveCount+=1;$directiveStart=[int]$rawPointer
        }elseif(($flags-band512)-ne0){
            Require ($infoCount-eq0 -and $i-eq($sections-1) -and
                     [string]::Equals($name,('.chks64'+[char]0),[StringComparison]::Ordinal) -and
                     $flags-eq2560 -and $rawSize-eq(8L*$sections) -and $rawPointer-ne0L -and
                     $relocPointer-eq0L -and $linePointer-eq0L -and
                     $relocCount-eq0 -and $lineCount-eq0) 'COFF_OTHER_INFO'
            $infoCount+=1
        }
    }
    Require ($directiveCount-eq1 -and $directiveStart-ge$tableEnd -and $infoCount-eq1 -and
             $ranges.Count-eq($rawRanges+$relocationRanges+$lineRanges)) 'CORRECTED_COFF_INFO'
    $ranges.Sort()
    [long]$previous=$tableEnd;[long]$gapBytes=0
    foreach($packed in $ranges){
        [long]$lo=$packed-shr20;[long]$hi=$packed-band1048575L
        Require ($lo-ge$previous -and $hi-gt$lo -and $hi-le$symbolPointer) 'CORRECTED_COFF_OVERLAP'
        $gapBytes+=$lo-$previous;$previous=$hi
    }
    $gapBytes+=$symbolPointer-$previous
    Require ($rawBytes+$relocationBytes+$lineBytes+$gapBytes-eq($symbolPointer-$tableEnd) -and
             $tableEnd+$rawBytes+$relocationBytes+$lineBytes+$gapBytes+$symbolBytes+$stringBytes-eq$extent) 'CORRECTED_COFF_CONSERVATION'
    # Existing exact measured seven mismatch/one alternate/three library
    # grammar is reused unchanged. The actual held bytes never enter logs.
    Require ($script:auxClosed -and $null-eq$script:correctedDirectiveBytes) 'AUXILIARY_RETIRE'
    $directiveKnown=$false;$script:auxClosed=$false
    try{
        $script:correctedDirectiveBytes=[byte[]]::new(413)
        Require ($script:correctedDirectiveBytes-is[byte[]] -and $script:correctedDirectiveBytes.Length-eq413) 'CORRECTED_COFF_JOIN'
        $directiveKnown=$true
        [Array]::Copy($coff,$directiveStart,$script:correctedDirectiveBytes,0,413)
        $d=Get-P1MeasuredOwnDirectiveSummary $script:correctedDirectiveBytes $sections $role $freshOwnJoin
    }finally{
        # Unknown acquisition or clear leaves this retained slot and sticky
        # whole graph fence. No retry, later object clear or held close.
        if($directiveKnown){
            [Array]::Clear($script:correctedDirectiveBytes,0,413);$script:correctedDirectiveBytes=$null
            $script:auxClosed=$true
        }
    }
    return [pscustomobject]@{role=$role;sections=$sections;directiveBytes=$d.directiveBytes;tokens=$d.tokens;
        libraries=$d.libraries;mismatches=$d.mismatches;mscVersion=$d.mscVersion;alternates=$d.alternates;
        measuredOwnDirective=$d.measuredOwnDirective;measuredCliInfo=[int]($role-eq0);measuredCoreInfo=[int]($role-eq1);
        extent=$extent;tableEnd=$tableEnd;symbolPointer=$symbolPointer;symbolCount=$symbolCount;primarySymbols=$primary;
        auxiliarySymbols=$auxiliary;symbolBytes=$symbolBytes;stringBytes=$stringBytes;longSymbols=$longSymbols;
        longSections=$longSections;rawRanges=$rawRanges;rawBytes=$rawBytes;relocationRanges=$relocationRanges;
        relocationBytes=$relocationBytes;lineRanges=$lineRanges;lineBytes=$lineBytes;gapBytes=$gapBytes;infoCount=$infoCount}
}

# Entirely invented fixed profiles: no compiler output, raw supplier body,
# source-file access, native execution or LINK.
function New-P1CorrectedGeometryFixture([int]$role,[int]$extent){
    Require ($role-in@(0,1) -and $extent-ge307199 -and $extent-le643072) 'CORRECTED_COFF_KAT'
    [int]$sections=1890;if($role-eq1){$sections=1151}
    [int]$tableEnd=20+40*$sections;[int]$last=20+40*($sections-1)
    [int]$sym=$extent-62
    $directive=New-P1MeasuredDirectiveWire (New-P1MeasuredDirectiveWords)
    [byte[]]$wire=[byte[]]::new($extent)
    $enc=[Text.Encoding]::ASCII
    Set-P1ExactFixtureBytes $wire 0 ([BitConverter]::GetBytes([uint16]34404))
    Set-P1ExactFixtureBytes $wire 2 ([BitConverter]::GetBytes([uint16]$sections))
    Set-P1ExactFixtureBytes $wire 8 ([BitConverter]::GetBytes([uint32]$sym))
    Set-P1ExactFixtureBytes $wire 12 ([BitConverter]::GetBytes([uint32]3))
    Set-P1ExactFixtureBytes $wire 20 ($enc.GetBytes('.drectve'))
    Set-P1ExactFixtureBytes $wire 36 ([BitConverter]::GetBytes([uint32]413))
    Set-P1ExactFixtureBytes $wire 40 ([BitConverter]::GetBytes([uint32]$tableEnd))
    Set-P1ExactFixtureBytes $wire 56 ([BitConverter]::GetBytes([uint32]512))
    Set-P1ExactFixtureBytes $wire $tableEnd $directive
    # Ordinary section with disjoint raw, relocation and line extents.
    Set-P1ExactFixtureBytes $wire 60 ($enc.GetBytes('.text'))
    Set-P1ExactFixtureBytes $wire 76 ([BitConverter]::GetBytes([uint32]16))
    Set-P1ExactFixtureBytes $wire 80 ([BitConverter]::GetBytes([uint32]($tableEnd+416)))
    Set-P1ExactFixtureBytes $wire 84 ([BitConverter]::GetBytes([uint32]($tableEnd+432)))
    Set-P1ExactFixtureBytes $wire 88 ([BitConverter]::GetBytes([uint32]($tableEnd+442)))
    Set-P1ExactFixtureBytes $wire 92 ([BitConverter]::GetBytes([uint16]1))
    Set-P1ExactFixtureBytes $wire 94 ([BitConverter]::GetBytes([uint16]1))
    Set-P1ExactFixtureBytes $wire 96 ([BitConverter]::GetBytes([uint32]1610612768))
    # One documented long section-name offset and one long primary symbol.
    Set-P1ExactFixtureBytes $wire 100 ($enc.GetBytes('/4'))
    Set-P1ExactFixtureBytes $wire $last ($enc.GetBytes('.chks64'))
    Set-P1ExactFixtureBytes $wire ($last+16) ([BitConverter]::GetBytes([uint32](8*$sections)))
    Set-P1ExactFixtureBytes $wire ($last+20) ([BitConverter]::GetBytes([uint32]($tableEnd+512)))
    Set-P1ExactFixtureBytes $wire ($last+36) ([BitConverter]::GetBytes([uint32]2560))
    Set-P1ExactFixtureBytes $wire $sym ($enc.GetBytes('f'))
    Set-P1ExactFixtureBytes $wire ($sym+12) ([BitConverter]::GetBytes([uint16]2))
    $wire[$sym+17]=1
    Set-P1ExactFixtureBytes $wire ($sym+36+4) ([BitConverter]::GetBytes([uint32]4))
    Set-P1ExactFixtureBytes $wire ($sym+36+12) ([BitConverter]::GetBytes([uint16]2))
    Set-P1ExactFixtureBytes $wire ($sym+54) ([BitConverter]::GetBytes([uint32]8))
    Set-P1ExactFixtureBytes $wire ($sym+58) ($enc.GetBytes('abc'))
    return ,$wire
}
function Test-P1CorrectedGeometryRefused([byte[]]$wire,[int]$role,[bool]$join,[string]$reason){
    $refused=$false
    try{$null=Get-P1CorrectedOwnCoffGate $wire $role $join}
    catch{Require ([string]::Equals($_.Exception.Message,$reason,[StringComparison]::Ordinal)) 'CORRECTED_COFF_KAT';$refused=$true}
    Require $refused 'CORRECTED_COFF_KAT'
}
function Test-P1CorrectedGeometryKat{
    [int]$positives=0;[int]$refused=0
    $summaries=[object[]]::new(2)
    for($role=0;$role-lt2;$role++){
        [int]$low=638976;[int]$measured=642222;[int]$upper=643072;[int]$sections=1890
        if($role-eq1){$low=307200;$measured=309039;$upper=311296;$sections=1151}
        foreach($size in @($low,$measured,($upper-1))){
            $wire=New-P1CorrectedGeometryFixture $role $size
            $g=Get-P1CorrectedOwnCoffGate $wire $role $true
            Require ($g.role-eq$role -and $g.extent-eq$size -and $g.sections-eq$sections -and $g.symbolCount-eq3 -and
                     $g.primarySymbols-eq2 -and $g.auxiliarySymbols-eq1 -and $g.symbolBytes-eq54L -and
                     $g.stringBytes-eq8L -and $g.rawRanges-eq3 -and $g.rawBytes-eq(429L+8L*$sections) -and
                     $g.relocationRanges-eq1 -and $g.relocationBytes-eq10L -and $g.lineRanges-eq1 -and $g.lineBytes-eq6L -and
                     $g.longSections-eq1 -and $g.longSymbols-eq1 -and $g.infoCount-eq1 -and
                     $g.tableEnd+$g.rawBytes+$g.relocationBytes+$g.lineBytes+$g.gapBytes+$g.symbolBytes+$g.stringBytes-eq$size) 'CORRECTED_COFF_KAT'
            $positives+=1
            if($size-eq$measured){$summaries[$role]=$g}
        }
        foreach($badSize in @(($low-1),$upper)){
            Test-P1CorrectedGeometryRefused (New-P1CorrectedGeometryFixture $role $badSize) $role $true 'CORRECTED_COFF_EXTENT'
            $refused+=1
        }
        $wire=New-P1CorrectedGeometryFixture $role $measured
        Test-P1CorrectedGeometryRefused $wire $role $false 'CORRECTED_COFF_JOIN';$refused+=1
        Test-P1CorrectedGeometryRefused $wire (1-$role) $true 'CORRECTED_COFF_EXTENT';$refused+=1
        [int]$table=20+40*$sections;[int]$last=20+40*($sections-1);[int]$sym=$measured-62
        $patches=@(
            [pscustomobject]@{at=0;width=2;value=332;reason='COFF_HEADER'}
            [pscustomobject]@{at=16;width=2;value=1;reason='COFF_HEADER'}
            [pscustomobject]@{at=18;width=2;value=2;reason='COFF_HEADER'}
            [pscustomobject]@{at=2;width=2;value=($sections-1);reason='COFF_SECTION_COUNT'}
            [pscustomobject]@{at=8;width=4;value=($table-1);reason='CORRECTED_COFF_SYMBOL'}
            [pscustomobject]@{at=12;width=4;value=0;reason='CORRECTED_COFF_SYMBOL'}
            [pscustomobject]@{at=12;width=4;value=4294967295L;reason='CORRECTED_COFF_SYMBOL'}
            [pscustomobject]@{at=($sym+54);width=4;value=3;reason='CORRECTED_COFF_STRING'}
            [pscustomobject]@{at=($sym+54);width=4;value=9;reason='CORRECTED_COFF_STRING'}
            [pscustomobject]@{at=($sym+54);width=4;value=7;reason='CORRECTED_COFF_STRING'}
            [pscustomobject]@{at=($sym+17);width=1;value=255;reason='CORRECTED_COFF_SYMBOL'}
            [pscustomobject]@{at=($sym+12);width=2;value=($sections+1);reason='CORRECTED_COFF_SYMBOL'}
            [pscustomobject]@{at=($sym+40);width=4;value=8;reason='CORRECTED_COFF_STRING'}
            [pscustomobject]@{at=($measured-1);width=1;value=65;reason='CORRECTED_COFF_STRING'}
            [pscustomobject]@{at=101;width=1;value=57;reason='CORRECTED_COFF_STRING'}
            [pscustomobject]@{at=80;width=4;value=($table-1);reason='COFF_RAW_EXTENT'}
            [pscustomobject]@{at=80;width=4;value=($sym-8);reason='COFF_RAW_EXTENT'}
            [pscustomobject]@{at=80;width=4;value=$table;reason='CORRECTED_COFF_OVERLAP'}
            [pscustomobject]@{at=84;width=4;value=0;reason='CORRECTED_COFF_RANGE'}
            [pscustomobject]@{at=84;width=4;value=($sym-5);reason='CORRECTED_COFF_RANGE'}
            [pscustomobject]@{at=84;width=4;value=($table+417);reason='CORRECTED_COFF_OVERLAP'}
            [pscustomobject]@{at=92;width=2;value=0;reason='CORRECTED_COFF_RELOCATION'}
            [pscustomobject]@{at=96;width=4;value=16777216;reason='CORRECTED_COFF_RELOCATION'}
            [pscustomobject]@{at=94;width=2;value=0;reason='CORRECTED_COFF_LINE'}
            [pscustomobject]@{at=88;width=4;value=($sym-2);reason='CORRECTED_COFF_RANGE'}
            [pscustomobject]@{at=($last+16);width=4;value=(8*$sections-1);reason='COFF_OTHER_INFO'}
            [pscustomobject]@{at=($last+36);width=4;value=512;reason='COFF_OTHER_INFO'}
            [pscustomobject]@{at=($last+36);width=4;value=0;reason='CORRECTED_COFF_INFO'}
            [pscustomobject]@{at=$last;width=1;value=65;reason='COFF_OTHER_INFO'}
            [pscustomobject]@{at=96;width=4;value=512;reason='COFF_OTHER_INFO'}
            [pscustomobject]@{at=36;width=4;value=412;reason='COFF_DIRECTIVE_SHAPE'}
            [pscustomobject]@{at=($table+3);width=1;value=0;reason='MEASURED_DIRECTIVE_TEXT'}
        )
        foreach($row in $patches){
            [byte[]]$patch=switch($row.width){1{[byte]$row.value} 2{[BitConverter]::GetBytes([uint16]$row.value)} 4{[BitConverter]::GetBytes([uint32]$row.value)} default{throw 'CORRECTED_COFF_KAT'}}
            Test-P1CorrectedGeometryRefused (Copy-P1CoffFixturePatch $wire $row.at $patch) $role $true $row.reason
            $refused+=1
        }
    }
    $pair=Join-P1MeasuredOwnDirectiveSummaries $summaries[0] $summaries[1]
    Require ($positives-eq6 -and $refused-eq72 -and $pair.measuredOwnDirective-eq1 -and
             ($pair.libraries-join',')-ceq'0,0,2,2,2,0,0' -and ($pair.mismatches-join',')-ceq'2,2,2,2,2,2,2') 'CORRECTED_COFF_KAT'
    Write-Host 'FLITZ_P1_CORRECTED_COFF_GATE_SYNTHETIC positives=6 refused=72 pair=1 terminal_extent=YES actual_object=NO raw=NO file_io=NO process=NO link=NO'
}

function Test-P1MeasuredOwnDirectiveKat{
    $words=New-P1MeasuredDirectiveWords
    $directive=New-P1MeasuredDirectiveWire $words
    $different=[string[]]$words.Clone()
    $different[3]='/DEFAULTLIB:"oldnames"';$different[9]='/DEFAULTLIB:"msvcprt"';$different[10]='/DEFAULTLIB:"msvcrt"'
    $directive2=New-P1MeasuredDirectiveWire $different
    $direct0=Get-P1MeasuredOwnDirectiveSummary $directive 1890 0 $true
    $direct1=Get-P1MeasuredOwnDirectiveSummary $directive2 1151 1 $true
    Require ($direct0.role-eq0 -and $direct1.role-eq1 -and $direct0.tokens-eq11 -and $direct1.tokens-eq11 -and
             ($direct0.mismatches-join',')-ceq'1,1,1,1,1,1,1' -and ($direct1.mismatches-join',')-ceq'1,1,1,1,1,1,1' -and
             ($direct0.libraries-join',')-ceq'0,0,1,1,1,0,0' -and ($direct1.libraries-join',')-ceq'0,0,1,1,1,0,0' -and
             $direct0.alternates-eq1 -and $direct1.alternates-eq1) 'MEASURED_DIRECTIVE_KAT'
    $wire0=New-P1MeasuredOwnCoffFixture $directive 0
    $wire1=New-P1MeasuredOwnCoffFixture $directive2 1
    $summary0=Get-P1CoffDirectiveSummary $wire0 0 $true $false $false $true
    $summary1=Get-P1CoffDirectiveSummary $wire1 1 $false $false $true $true
    $pair=Join-P1MeasuredOwnDirectiveSummaries $summary0 $summary1
    Require ($summary0.measuredCliInfo-eq1 -and $summary0.measuredCoreInfo-eq0 -and
             $summary1.measuredCliInfo-eq0 -and $summary1.measuredCoreInfo-eq1 -and $pair.measuredOwnDirective-eq1 -and
             ($pair.libraries-join',')-ceq'0,0,2,2,2,0,0' -and ($pair.mismatches-join',')-ceq'2,2,2,2,2,2,2' -and
             $pair.mscVersion-eq1900 -and $pair.alternates-eq2) 'MEASURED_DIRECTIVE_KAT'
    [int]$refused=0
    Test-P1MeasuredOwnDirectiveRejected $directive 1151 0 $true 'MEASURED_DIRECTIVE_JOIN';$refused+=1
    Test-P1MeasuredOwnDirectiveRejected $directive 1890 0 $false 'MEASURED_DIRECTIVE_JOIN';$refused+=1
    Test-P1MeasuredOwnDirectiveRejected $directive 1890 2 $true 'MEASURED_DIRECTIVE_JOIN';$refused+=1
    Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $words 412) 1890 0 $true 'MEASURED_DIRECTIVE_EXTENT';$refused+=1
    Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $words 414) 1890 0 $true 'MEASURED_DIRECTIVE_EXTENT';$refused+=1
    $bad=[byte[]]$directive.Clone();$bad[3]=255
    Test-P1MeasuredOwnDirectiveRejected $bad 1890 0 $true 'MEASURED_DIRECTIVE_TEXT';$refused+=1
    $bad=[byte[]]$directive.Clone();$bad[3]=0
    Test-P1MeasuredOwnDirectiveRejected $bad 1890 0 $true 'MEASURED_DIRECTIVE_TEXT';$refused+=1
    [string[]]$longWords=@(('/'+('a'*256)))
    Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $longWords) 1890 0 $true 'MEASURED_DIRECTIVE_TOKEN_EXTENT';$refused+=1
    $bare=New-P1MeasuredDirectiveWords $true
    $wrong=[string[]]$bare.Clone();$wrong[0]='notdirective'
    Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $wrong) 1890 0 $true 'MEASURED_DIRECTIVE_GRAMMAR';$refused+=1
    $keyRows=@(
        [pscustomobject]@{at=0;badValue='/FAILIFMISMATCH:_MSC_VER=1901';badKey='/FAILIFMISMATCH:_msc_ver=1900'}
        [pscustomobject]@{at=1;badValue='/FAILIFMISMATCH:_ITERATOR_DEBUG_LEVEL=1';badKey='/FAILIFMISMATCH:_iterator_debug_level=0'}
        [pscustomobject]@{at=2;badValue='/FAILIFMISMATCH:RuntimeLibrary=MDd_DynamicDebug';badKey='/FAILIFMISMATCH:runtimelibrary=MD_DynamicRelease'}
        [pscustomobject]@{at=4;badValue='/FAILIFMISMATCH:_CRT_STDIO_ISO_WIDE_SPECIFIERS=1';badKey='/FAILIFMISMATCH:_crt_stdio_iso_wide_specifiers=0'}
        [pscustomobject]@{at=6;badValue='/FAILIFMISMATCH:annotate_string=1';badKey='/FAILIFMISMATCH:ANNOTATE_STRING=0'}
        [pscustomobject]@{at=7;badValue='/FAILIFMISMATCH:annotate_vector=1';badKey='/FAILIFMISMATCH:ANNOTATE_VECTOR=0'}
        [pscustomobject]@{at=8;badValue='/FAILIFMISMATCH:annotate_optional=1';badKey='/FAILIFMISMATCH:ANNOTATE_OPTIONAL=0'})
    foreach($row in $keyRows){
        $wrong=[string[]]$bare.Clone();$wrong[$row.at]=$row.badValue
        Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $wrong) 1890 0 $true 'MEASURED_DIRECTIVE_MISMATCH';$refused+=1
        $wrong=[string[]]$bare.Clone();$wrong[$row.at]=$row.badKey
        Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $wrong) 1151 1 $true 'MEASURED_DIRECTIVE_MISMATCH';$refused+=1
    }
    $wrong=[string[]]$bare.Clone();$wrong[0]=$bare[1];$wrong[1]=$bare[0]
    Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $wrong) 1890 0 $true 'MEASURED_DIRECTIVE_MISMATCH';$refused+=1
    $wrong=[string[]]$bare.Clone();$wrong[4]=$bare[0]
    Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $wrong) 1890 0 $true 'MEASURED_DIRECTIVE_MISMATCH';$refused+=1
    $wrong=[string[]]$bare.Clone();$wrong[6]='/DEFAULTLIB:msvcrt'
    Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $wrong) 1890 0 $true 'MEASURED_DIRECTIVE_MISMATCH';$refused+=1
    [string[]]$wrongAlternates=@(
        '/ALTERNATENAME:_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue'
        '-alternatename:_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue'
        '/alternatename:"_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue"'
        '/alternatename:__Avx2WmemEnabled=__Avx2WmemEnabledWeakValue'
        '/alternatename:_avx2WmemEnabled=_Avx2WmemEnabledWeakValue'
        '/alternatename:x=y')
    foreach($option in $wrongAlternates){
        $wrong=[string[]]$bare.Clone();$wrong[5]=$option
        Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $wrong) 1890 0 $true 'MEASURED_DIRECTIVE_ALTERNATE';$refused+=1
    }
    $wrong=[string[]]$bare.Clone();$wrong[5]=$bare[9];$wrong[9]=$bare[5]
    Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $wrong) 1890 0 $true 'MEASURED_DIRECTIVE_ALTERNATE';$refused+=1
    $libRows=@(
        [pscustomobject]@{word='/DEFAULTLIB:msvcprt';reason='MEASURED_DIRECTIVE_LIBRARY'}
        [pscustomobject]@{word='/DEFAULTLIB:"C:\x.lib"';reason='MEASURED_DIRECTIVE_LIBRARY'}
        [pscustomobject]@{word='/DEFAULTLIB:libcmt';reason='STATIC_RUNTIME'}
        [pscustomobject]@{word='/DEFAULTLIB:unknown';reason='MEASURED_DIRECTIVE_LIBRARY'}
        [pscustomobject]@{word='/INCLUDE:x';reason='MEASURED_DIRECTIVE_LIBRARY'})
    foreach($row in $libRows){
        $wrong=[string[]]$bare.Clone();$wrong[9]=$row.word
        Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $wrong) 1890 0 $true $row.reason;$refused+=1
    }
    [string[]]$extra=@($bare)+@('/INCLUDE:x')
    Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire $extra) 1890 0 $true 'MEASURED_DIRECTIVE_TOKEN_COUNT';$refused+=1
    Test-P1MeasuredOwnDirectiveRejected (New-P1MeasuredDirectiveWire ($bare[0..9])) 1890 0 $true 'MEASURED_DIRECTIVE_CONSERVATION';$refused+=1
    Require ($refused-eq40) 'MEASURED_DIRECTIVE_KAT'
    Test-P1CoffRejected $directive 'MISMATCH_ROLE' $true
    Test-P1MeasuredOwnCoffRejected $wire0 0 $false $false $true 'COFF_OTHER_INFO'
    $withoutInfo=[byte[]]$wire0.Clone();[Array]::Clear($withoutInfo,20+40*1889,40)
    Test-P1MeasuredOwnCoffRejected $withoutInfo 0 $true $false $true 'MEASURED_DIRECTIVE_JOIN'
    Test-P1MeasuredOwnCoffRejected $wire0 1 $false $true $true 'COFF_OTHER_INFO'
    Test-P1MeasuredOwnCoffRejected $wire0 0 $true $false $false 'MISMATCH_ROLE'
    Test-P1MeasuredPairRejected $summary1 $summary0
    Test-P1MeasuredPairRejected $summary0 $summary0
    $generic=Get-P1CoffDirectiveSummary (New-P1CoffFixture ([Text.Encoding]::ASCII.GetBytes('/DEFAULTLIB:msvcrt')))
    Test-P1MeasuredPairRejected $summary0 $generic
    $badPair=Copy-P1MeasuredPairFixture $summary1;$badPair.mismatches[6]=0
    Test-P1MeasuredPairRejected $summary0 $badPair
    $badPair=Copy-P1MeasuredPairFixture $summary1;$badPair.measuredCoreInfo=0
    Test-P1MeasuredPairRejected $summary0 $badPair
    Write-Host 'FLITZ_P1_COFF_MEASURED_OWN_DIRECTIVE_SYNTHETIC direct_positive=2 coff_positive=2 pair_positive=1 direct_refused=40 coff_refused=4 pair_refused=5 prior_strict_refused=1 actual_object=NO file_io=NO process=NO raw=NO'
}
function Test-P1CoffShadowCandidatesKat{
    $keyRows=@(
        [pscustomobject]@{v='_CRT_STDIO_ISO_WIDE_SPECIFIERS';c='CRT_STDIO_ISO_WIDE'}
        [pscustomobject]@{v='_crt_stdio_iso_wide_specifiers';c='CASE_ALIAS'}
        [pscustomobject]@{v='_CRT_STDIO_LEGACY_WIDE_SPECIFIERS';c='CRT_PREFIX'}
        [pscustomobject]@{v='_CRT_STDIO_ISO_WIDE_SPECIFIERS_X';c='CRT_PREFIX'}
    )
    foreach($row in $keyRows){Require ((Get-P1ShadowKeyClass $row.v)-ceq$row.c) 'COFF_SHADOW_CANDIDATE_KAT'}
    $optionRows=@(
        [pscustomobject]@{o='ALTERNATENAME';v='_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue';c='ALTERNATENAME_AVX2_WMEM_X64'}
        [pscustomobject]@{o='ALTERNATENAME';v='__Avx2WmemEnabled=__Avx2WmemEnabledWeakValue';c='ALTERNATENAME_AVX2_WMEM_X86'}
        [pscustomobject]@{o='ALTERNATENAME';v='_avx2WmemEnabled=_Avx2WmemEnabledWeakValue';c='ALTERNATENAME_AVX2_WMEM_CASE'}
        [pscustomobject]@{o='ALTERNATENAME';v='x=y';c='ALTERNATENAME_OTHER_PAIR'}
        [pscustomobject]@{o='ALTERNATENAME';v='x=y=z';c='ALTERNATENAME_OTHER'}
        [pscustomobject]@{o='INCLUDE';v='invented';c='OTHER_INCLUDE'}
        [pscustomobject]@{o='MERGE';v='a=b';c='OTHER_MERGE'}
        [pscustomobject]@{o='SECTION';v='a';c='OTHER_SECTION'}
        [pscustomobject]@{o='EXPORT';v='a';c='OTHER_EXPORT'}
        [pscustomobject]@{o='MANIFESTDEPENDENCY';v='a';c='OTHER_MANIFESTDEPENDENCY'}
        [pscustomobject]@{o='NODEFAULTLIB';v='a';c='OTHER_NODEFAULTLIB'}
        [pscustomobject]@{o='DEF';v='a';c='OTHER_DEF'}
        [pscustomobject]@{o='GUARD';v='a';c='OTHER_GUARD'}
        [pscustomobject]@{o='UNKNOWN';v='a=b';c='OTHER_UNKNOWN'}
    )
    foreach($row in $optionRows){Require ((Get-P1ShadowOtherOptionClass $row.o $row.v)-ceq$row.c) 'COFF_SHADOW_CANDIDATE_KAT'}
    $enc=[Text.Encoding]::ASCII
    $d=$enc.GetBytes('/DEFAULTLIB:msvcrt /FAILIFMISMATCH:"_CRT_STDIO_ISO_WIDE_SPECIFIERS=0" /alternatename:_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue')
    $wire=New-P1CoffFixture $d
    $shadow=(Get-P1CoffPrelinkShadow $wire 0).directives
    Require ($shadow.tokens-eq3 -and $shadow.mismatchRows.Count-eq1 -and $shadow.distinctMismatchKeys-eq1 -and
             $shadow.mismatchRows[0].ordinal-eq1 -and $shadow.mismatchRows[0].keyClass-ceq'CRT_STDIO_ISO_WIDE' -and
             $shadow.mismatchRows[0].keyLengthClass-ceq'SEVENTEEN_TO_THIRTYTWO' -and $shadow.mismatchRows[0].valueClass-ceq'ZERO' -and
             $shadow.otherRows.Count-eq1 -and $shadow.otherOptions-eq1 -and $shadow.otherRows[0].ordinal-eq2 -and
             $shadow.otherRows[0].optionClass-ceq'ALTERNATENAME_AVX2_WMEM_X64' -and $shadow.otherRows[0].prefix-ceq'SLASH' -and
             $shadow.otherRows[0].optionLengthClass-ceq'NINE_TO_SIXTEEN' -and $shadow.otherRows[0].valueLengthClass-ceq'THIRTYTHREE_TO_SIXTYFOUR' -and
             $shadow.otherRows[0].optionCase-ceq'LOWER' -and $shadow.otherRows[0].quoted-eq0) 'COFF_SHADOW_CANDIDATE_KAT'
    $d2=$enc.GetBytes('/DEFAULTLIB:msvcrt -AlTeRnAtEnAmE:"_Avx2WmemEnabled=_Avx2WmemEnabledWeakValue" /INCLUDE:invented')
    $shadow2=(Get-P1CoffPrelinkShadow (New-P1CoffFixture $d2) 1).directives
    Require ($shadow2.tokens-eq3 -and $shadow2.otherRows.Count-eq2 -and $shadow2.otherRows[0].ordinal-eq1 -and
             $shadow2.otherRows[0].optionClass-ceq'ALTERNATENAME_AVX2_WMEM_X64' -and $shadow2.otherRows[0].prefix-ceq'DASH' -and
             $shadow2.otherRows[0].optionCase-ceq'MIXED' -and $shadow2.otherRows[0].quoted-eq1 -and
             $shadow2.otherRows[1].ordinal-eq2 -and $shadow2.otherRows[1].optionClass-ceq'OTHER_INCLUDE') 'COFF_SHADOW_CANDIDATE_KAT'
    # Strict directive admission remains exactly unchanged: neither
    # primary candidate is accepted, even when shadow class is exact.
    Test-P1CoffRejected $d 'MISMATCH_ROLE' $true
    Test-P1CoffRejected $d2 'DIRECTIVE_ROLE' $true
    Write-Host 'FLITZ_P1_COFF_SHADOW_CANDIDATE_SYNTHETIC key_classes=4 option_classes=14 complete=2 strict_refused=2 acceptance=NO file_io=NO process=NO raw=NO'
}
function Test-P1CoffPrelinkShadowKat{
    $keys=@(
        [pscustomobject]@{v='_MSC_VER';c='MSC_VER'}
        [pscustomobject]@{v='_ITERATOR_DEBUG_LEVEL';c='ITERATOR_DEBUG'}
        [pscustomobject]@{v='RuntimeLibrary';c='RUNTIME_LIBRARY'}
        [pscustomobject]@{v='annotate_string';c='ANNOTATE_STRING'}
        [pscustomobject]@{v='annotate_vector';c='ANNOTATE_VECTOR'}
        [pscustomobject]@{v='annotate_optional';c='ANNOTATE_OPTIONAL'}
        [pscustomobject]@{v='_PPLTASKS_WITH_WINRT';c='PPL_WINRT'}
        [pscustomobject]@{v='_COROUTINE_ABI';c='COROUTINE_ABI'}
        [pscustomobject]@{v='annotate_Vector';c='CASE_ALIAS'}
        [pscustomobject]@{v='';c='EMPTY'}
        [pscustomobject]@{v='_CRT_X';c='CRT_PREFIX'}
        [pscustomobject]@{v='_MSVC_FOO';c='MSVC_PREFIX'}
        [pscustomobject]@{v='annotate_extra';c='ANNOTATE_PREFIX'}
        [pscustomobject]@{v='someKey';c='OTHER_IDENTIFIER'}
        [pscustomobject]@{v='bad-key';c='OTHER'}
    )
    $values=@(
        [pscustomobject]@{v='';c='EMPTY'}
        [pscustomobject]@{v='0';c='ZERO'}
        [pscustomobject]@{v='1';c='ONE'}
        [pscustomobject]@{v='2';c='TWO'}
        [pscustomobject]@{v='1900';c='MSC_1900'}
        [pscustomobject]@{v='1952';c='MSC_1952'}
        [pscustomobject]@{v='MD_DynamicRelease';c='MD_DYNAMIC_RELEASE'}
        [pscustomobject]@{v='MDd_DynamicDebug';c='MD_DYNAMIC_DEBUG'}
        [pscustomobject]@{v='MT_StaticRelease';c='MT_STATIC_RELEASE'}
        [pscustomobject]@{v='MTd_StaticDebug';c='MT_STATIC_DEBUG'}
        [pscustomobject]@{v='1911';c='MSC_19_OTHER'}
        [pscustomobject]@{v='123';c='DECIMAL'}
        [pscustomobject]@{v='+42';c='SIGNED_DECIMAL'}
        [pscustomobject]@{v='value';c='IDENTIFIER'}
        [pscustomobject]@{v='bad/value';c='OTHER'}
    )
    foreach($row in $keys){Require ((Get-P1ShadowKeyClass $row.v)-ceq$row.c) 'COFF_SHADOW_KAT'}
    foreach($row in $values){Require ((Get-P1ShadowValueClass $row.v)-ceq$row.c) 'COFF_SHADOW_KAT'}
    [int[]]$lengths=@(0,1,2,4,5,8,9,16,17,32,33,64,65,128,129,256)
    [string[]]$lengthClasses=@('ZERO','ONE','TWO_TO_FOUR','TWO_TO_FOUR','FIVE_TO_EIGHT','FIVE_TO_EIGHT','NINE_TO_SIXTEEN','NINE_TO_SIXTEEN',
        'SEVENTEEN_TO_THIRTYTWO','SEVENTEEN_TO_THIRTYTWO','THIRTYTHREE_TO_SIXTYFOUR','THIRTYTHREE_TO_SIXTYFOUR','SIXTYFIVE_TO_128','SIXTYFIVE_TO_128','129_TO_256','129_TO_256')
    for($k=0;$k-lt$lengths.Length;$k++){Require ((Get-P1ShadowLengthClass $lengths[$k])-ceq$lengthClasses[$k]) 'COFF_SHADOW_KAT'}
    $enc=[Text.Encoding]::ASCII
    $d=$enc.GetBytes('/DEFAULTLIB:msvcrt /DEFAULTLIB:libcmt /DEFAULTLIB:unknown /DEFAULTLIB:"bad/path" /FAILIFMISMATCH:"_MSC_VER=1900" /FAILIFMISMATCH:"annotate_vector=0" /FAILIFMISMATCH:"annotate_string=0" /FAILIFMISMATCH:"annotate_optional=0" /FAILIFMISMATCH:"annotate_vector=1" /FAILIFMISMATCH:"private_key=abc" /FAILIFMISMATCH:"annotate_vector=0" /INCLUDE:invented')
    $wire=New-P1CoffFixture $d 3
    $name=$enc.GetBytes(('.chks64'+[char]0))
    Set-P1ExactFixtureBytes $wire 20 $name;Set-P1ExactFixtureBytes $wire 56 ([BitConverter]::GetBytes([uint32]2560))
    Set-P1ExactFixtureBytes $wire 100 $name;Set-P1ExactFixtureBytes $wire 136 ([BitConverter]::GetBytes([uint32]2560))
    $shadow=Get-P1CoffPrelinkShadow $wire 0
    Require ($shadow.sections-eq3 -and $shadow.infoRows.Count-eq2 -and $shadow.infoRows[0].fact.sectionOrdinal-eq0 -and
             $shadow.infoRows[0].fact.nameClass-ceq'SHORT_CHKS64' -and $shadow.infoRows[0].disjoint-eq1 -and $shadow.infoRows[0].beforeSymbols-eq1 -and
             $shadow.infoRows[1].fact.sectionOrdinal-eq2 -and $shadow.infoRows[1].disjoint-eq0 -and $shadow.infoRows[1].beforeSymbols-eq0 -and
             $shadow.directives.tokens-eq12 -and $shadow.directives.otherOptions-eq1 -and ($shadow.directives.libClasses-join',')-ceq'0,0,0,1,0,0,0,1,1,1' -and
             $shadow.directives.mismatchRows.Count-eq7 -and $shadow.directives.distinctMismatchKeys-eq5) 'COFF_SHADOW_KAT'
    Require ($shadow.directives.mismatchRows[1].ordinal-eq5 -and $shadow.directives.mismatchRows[1].keyClass-ceq'ANNOTATE_VECTOR' -and
             $shadow.directives.mismatchRows[1].valueClass-ceq'ZERO' -and $shadow.directives.mismatchRows[4].repeat-eq1 -and
             $shadow.directives.mismatchRows[4].sameFirstValue-eq0 -and $shadow.directives.mismatchRows[6].repeat-eq1 -and
             $shadow.directives.mismatchRows[6].sameFirstValue-eq1) 'COFF_SHADOW_KAT'
    $d2=$enc.GetBytes('/DEFAULTLIB:msvcrt /FAILIFMISMATCH:"annotate_vector=0"')
    $wire2=New-P1CoffFixture $d2
    $shadow2=Get-P1CoffPrelinkShadow $wire2 1
    Require ($shadow2.objectOrdinal-eq1 -and $shadow2.infoRows.Count-eq0 -and $shadow2.directives.mismatchRows.Count-eq1 -and
             $shadow2.directives.mismatchRows[0].keyClass-ceq'ANNOTATE_VECTOR') 'COFF_SHADOW_KAT'
    # The original strict parser must still refuse this very same directive.
    Test-P1CoffRejected $d2 'MISMATCH_ROLE' $true
    $info16=New-P1CoffFixture $d2 18
    for($k=2;$k-lt18;$k++){Set-P1ExactFixtureBytes $info16 (20+40*$k+36) ([BitConverter]::GetBytes([uint32]512))}
    Require ((Get-P1CoffPrelinkShadow $info16 0).infoRows.Count-eq16) 'COFF_SHADOW_KAT'
    [string[]]$words=[string[]]::new(256);for($k=0;$k-lt256;$k++){$words[$k]='/FAILIFMISMATCH:"annotate_vector=0"'}
    $maxwire=New-P1CoffFixture ($enc.GetBytes(($words-join' ')))
    $maxshadow=Get-P1CoffPrelinkShadow $maxwire 1
    Require ($maxshadow.directives.tokens-eq256 -and $maxshadow.directives.mismatchRows.Count-eq256 -and
             $maxshadow.directives.distinctMismatchKeys-eq1 -and $maxshadow.directives.mismatchRows[255].ordinal-eq255 -and
             $maxshadow.directives.mismatchRows[255].sameFirstValue-eq1) 'COFF_SHADOW_KAT'
    $refused=0
    $info17=New-P1CoffFixture $d2 19
    for($k=2;$k-lt19;$k++){Set-P1ExactFixtureBytes $info17 (20+40*$k+36) ([BitConverter]::GetBytes([uint32]512))}
    Test-P1CoffShadowRejected $info17 0 'COFF_SHADOW_INFO_CAP';$refused+=1
    Test-P1CoffShadowRejected (New-P1CoffFixture ($enc.GetBytes((($words-join' ')+' '+$words[0])))) 1 'DIRECTIVE_TOKEN_COUNT';$refused+=1
    Test-P1CoffShadowRejected (New-P1CoffFixture ($enc.GetBytes('/FAILIFMISMATCH:noequal'))) 0 'MISMATCH_GRAMMAR';$refused+=1
    Test-P1CoffShadowRejected (New-P1CoffFixture ($enc.GetBytes('/FAILIFMISMATCH:a=b=c'))) 0 'MISMATCH_GRAMMAR';$refused+=1
    Test-P1CoffShadowRejected (New-P1CoffFixture ([byte[]]@(1))) 0 'DIRECTIVE_TEXT';$refused+=1
    Test-P1CoffShadowRejected (New-P1CoffFixture ($enc.GetBytes(('/FAILIFMISMATCH:'+('a'*256))))) 0 'DIRECTIVE_TOKEN_EXTENT';$refused+=1
    Test-P1CoffShadowRejected (New-P1CoffFixture ($enc.GetBytes('not-a-directive'))) 0 'DIRECTIVE_GRAMMAR';$refused+=1
    Test-P1CoffShadowRejected $wire2 2 'COFF_SHADOW_SHAPE';$refused+=1
    Require ($keys.Count-eq15 -and $values.Count-eq15 -and $lengths.Length-eq16 -and $refused-eq8) 'COFF_SHADOW_KAT'
    Write-Host 'FLITZ_P1_COFF_SHADOW_SYNTHETIC key_classes=15 value_classes=15 length_cases=16 complete=4 refused=8 strict_mismatch_refused=1 acceptance=NO file_io=NO process=NO raw=NO'
}
function Test-P1CoffDirectiveKat{
    $enc=[Text.Encoding]::ASCII
    $baseText=' /DEFAULTLIB:"MSVCRT" /DEFAULTLIB:"OLDNAMES" /DEFAULTLIB:msvcprt /FAILIFMISMATCH:"_MSC_VER=1952" /FAILIFMISMATCH:"_ITERATOR_DEBUG_LEVEL=0" /FAILIFMISMATCH:"RuntimeLibrary=MD_DynamicRelease" '
    $base=$enc.GetBytes($baseText);$d=$enc.GetBytes('/DEFAULTLIB:msvcrt')
    $bomText=$enc.GetBytes('/DEFAULTLIB:"MSVCRT" /DEFAULTLIB:Kernel32.lib');$bom=[byte[]]::new(3+$bomText.Length)
    $bom[0]=239;$bom[1]=187;$bom[2]=191;[Array]::Copy($bomText,0,$bom,3,$bomText.Length)
    $many=[string[]]::new(256);for($i=0;$i-lt$many.Length;$i++){$many[$i]='/DEFAULTLIB:msvcrt'}
    $positive=@(
        [pscustomobject]@{raw=(New-P1CoffFixture $base 2 $true);sha='0de2f08d2140bb1a951548a943dac74d408af34f9db523f557b1451c369c4566';sections=2;extent=190;tokens=6;libs='0,0,1,1,1,0,0';mis='1,1,1';msc=1952}
        [pscustomobject]@{raw=(New-P1CoffFixture ($enc.GetBytes(('-defaultlib:msvcrt.lib'+[char]9+'/DEFAULTLIB:MSVCRT /DEFAULTLIB:UCRT.LIB'))));sha='5da732cb969c9be07b202addf5046f685a9d44f29055723365e26c20a817f90e';sections=2;extent=62;tokens=3;libs='0,0,0,2,0,0,1';mis='0,0,0';msc=0}
        [pscustomobject]@{raw=(New-P1CoffFixture $bom);sha='242f5192d4a5e201f6f7b1efdc2dbaf386e8ba70960d643709903096c0c492dd';sections=2;extent=48;tokens=2;libs='1,0,0,1,0,0,0';mis='0,0,0';msc=0}
        [pscustomobject]@{raw=(New-P1CoffFixture $d);sha='0385cf81586970d2ce7870a88dcb3bc35a2fffdf2e4c187179e267324be75cdc';sections=2;extent=18;tokens=1;libs='0,0,0,1,0,0,0';mis='0,0,0';msc=0}
        [pscustomobject]@{raw=(New-P1CoffFixture $d 4096);sha='23b8eeec8da1458233f1bef46ef42dc5a48905b7ef01755a9466271924f88c87';sections=4096;extent=18;tokens=1;libs='0,0,0,1,0,0,0';mis='0,0,0';msc=0}
        [pscustomobject]@{raw=(New-P1CoffFixture ($enc.GetBytes(($many-join' '))));sha='267d819822ecc851c9d5c1a6e027cf65525287044173b9d6a25f72a2dcc226b4';sections=2;extent=4863;tokens=256;libs='0,0,0,256,0,0,0';mis='0,0,0';msc=0}
    )
    Require ($positive.Count-eq6) 'COFF_KAT_ROSTER'
    foreach($row in $positive){
        Require ((Sha $row.raw)-ceq$row.sha) 'COFF_KAT_WIRE'
        $summary=Get-P1CoffDirectiveSummary $row.raw
        Require ($summary.sections-eq$row.sections -and $summary.directiveBytes-eq$row.extent -and $summary.tokens-eq$row.tokens -and
                 ($summary.libraries-join',')-ceq$row.libs -and ($summary.mismatches-join',')-ceq$row.mis -and $summary.mscVersion-eq$row.msc) 'COFF_KAT_RESULT'
    }
    $withSymbols=New-P1CoffFixture $base 2 $true;$withoutSymbols=New-P1CoffFixture $base
    Test-P1CoffRejected ($enc.GetBytes('short')) 'COFF_EXTENT'
    $numeric=@(
        [pscustomobject]@{offset=0;width=2;value=332;reason='COFF_HEADER'}
        [pscustomobject]@{offset=16;width=2;value=1;reason='COFF_HEADER'}
        [pscustomobject]@{offset=2;width=2;value=0;reason='COFF_SECTION_COUNT'}
        [pscustomobject]@{offset=2;width=2;value=4097;reason='COFF_SECTION_COUNT'}
        [pscustomobject]@{offset=2;width=2;value=200;reason='COFF_SECTION_TABLE'}
        [pscustomobject]@{offset=8;width=4;value=0;reason='COFF_SYMBOL_EXTENT'}
        [pscustomobject]@{offset=12;width=4;value=4294967295L;reason='COFF_SYMBOL_EXTENT'}
        [pscustomobject]@{offset=8;width=4;value=105;reason='COFF_DIRECTIVE_SYMBOL_JOIN'}
        [pscustomobject]@{offset=96;width=4;value=0;reason='COFF_DIRECTIVE_SHAPE'}
        [pscustomobject]@{offset=76;width=4;value=0;reason='COFF_DIRECTIVE_SHAPE'}
        [pscustomobject]@{offset=80;width=4;value=99;reason='COFF_RAW_EXTENT'}
        [pscustomobject]@{offset=76;width=4;value=4294967295L;reason='COFF_RAW_EXTENT'}
        [pscustomobject]@{offset=40;width=4;value=104;reason='COFF_DIRECTIVE_OVERLAP'}
        [pscustomobject]@{offset=84;width=4;value=(104+$base.Length);reason='COFF_DIRECTIVE_RELOC'}
        [pscustomobject]@{offset=94;width=2;value=1;reason='COFF_DIRECTIVE_RELOC'}
        [pscustomobject]@{offset=56;width=4;value=512;reason='COFF_OTHER_INFO'}
    )
    foreach($row in $numeric){
        if($row.width-eq2){$patch=[BitConverter]::GetBytes([uint16]$row.value)}
        else{$patch=[BitConverter]::GetBytes([uint32]$row.value)}
        Test-P1CoffRejected (Copy-P1CoffFixturePatch $withSymbols $row.offset $patch) $row.reason
    }
    Test-P1CoffRejected (Copy-P1CoffFixturePatch $withSymbols 20 ($enc.GetBytes('.drectve'))) 'COFF_DIRECTIVE_SHAPE'
    $missing=Copy-P1CoffFixturePatch $withoutSymbols 96 ([BitConverter]::GetBytes([uint32]0))
    $missing=Copy-P1CoffFixturePatch $missing 60 ($enc.GetBytes(('.other'+[char]0+[char]0)))
    Test-P1CoffRejected $missing 'COFF_DIRECTIVE_MISSING'
    $doubled=Copy-P1CoffFixturePatch $withoutSymbols 56 ([BitConverter]::GetBytes([uint32]512))
    $doubled=Copy-P1CoffFixturePatch $doubled 20 ($enc.GetBytes('.drectve'))
    Test-P1CoffRejected $doubled 'COFF_DIRECTIVE_DUPLICATE'
    Require ($numeric.Count+4-eq20) 'COFF_KAT_ROSTER'
    Test-P1CoffRejected ([byte[]]::new(0)) 'DIRECTIVE_EXTENT' $true
    Test-P1CoffRejected ($enc.GetBytes(('/DEFAULTLIB:msvcrt'+[char]0))) 'DIRECTIVE_TEXT' $true
    Test-P1CoffRejected ($enc.GetBytes(('/DEFAULTLIB:msvcrt'+[char]10))) 'DIRECTIVE_TEXT' $true
    Test-P1CoffRejected ([byte[]](@(239,187,191)+$d+@(195,169))) 'DIRECTIVE_TEXT' $true
    Test-P1CoffRejected ([byte[]]@(239,187)) 'DIRECTIVE_TEXT' $true
    $manyBad=[string[]]::new(257);for($i=0;$i-lt$manyBad.Length;$i++){$manyBad[$i]='/DEFAULTLIB:msvcrt'}
    $badText=@(
        [pscustomobject]@{s=('/DEFAULTLIB:'+('A'*256));reason='DIRECTIVE_TOKEN_EXTENT'}
        [pscustomobject]@{s=($manyBad-join' ');reason='DIRECTIVE_TOKEN_COUNT'}
        [pscustomobject]@{s='/DEFAULTLIB:"MSVCRT';reason='DIRECTIVE_GRAMMAR'}
        [pscustomobject]@{s='/DEFAULTLIB';reason='DIRECTIVE_GRAMMAR'}
        [pscustomobject]@{s='@response.rsp';reason='DIRECTIVE_GRAMMAR'}
        [pscustomobject]@{s='/DEFAULTLIB:msvcrt /INCLUDE:unqualified_symbol';reason='DIRECTIVE_ROLE'}
        [pscustomobject]@{s='/DEFAULTLIB:msvcrt /DEFAULTLIB:C:\foreign.lib';reason='DEFAULTLIB_GRAMMAR'}
        [pscustomobject]@{s='/DEFAULTLIB:msvcrt /DEFAULTLIB:libcmt';reason='STATIC_RUNTIME'}
        [pscustomobject]@{s='/DEFAULTLIB:msvcrt /DEFAULTLIB:unknown';reason='DEFAULTLIB_ROLE'}
        [pscustomobject]@{s='/DEFAULTLIB:msvcrt /FAILIFMISMATCH:_MSC_VER';reason='MISMATCH_GRAMMAR'}
        [pscustomobject]@{s='/DEFAULTLIB:msvcrt /FAILIFMISMATCH:unknown=1';reason='MISMATCH_ROLE'}
        [pscustomobject]@{s='/DEFAULTLIB:msvcrt /FAILIFMISMATCH:_MSC_VER=9999';reason='MSC_VERSION_SHAPE'}
        [pscustomobject]@{s='/DEFAULTLIB:msvcrt /FAILIFMISMATCH:_MSC_VER=1900 /FAILIFMISMATCH:_MSC_VER=1952';reason='MSC_VERSION_CONFLICT'}
        [pscustomobject]@{s='/DEFAULTLIB:msvcrt /FAILIFMISMATCH:_ITERATOR_DEBUG_LEVEL=2';reason='ITERATOR_RUNTIME'}
        [pscustomobject]@{s='/DEFAULTLIB:msvcrt /FAILIFMISMATCH:RuntimeLibrary=MT_StaticRelease';reason='DYNAMIC_RUNTIME'}
    )
    Require ($badText.Count+5-eq20) 'COFF_KAT_ROSTER'
    foreach($row in $badText){Test-P1CoffRejected ($enc.GetBytes($row.s)) $row.reason $true}
    $cli=Get-P1CoffDirectiveSummary $withoutSymbols
    $core=Get-P1DirectiveSummary ($enc.GetBytes('/DEFAULTLIB:msvcrt /DEFAULTLIB:ucrt')) 2
    $joined=Join-P1CoffDirectiveSummaries $cli $core
    Require (($joined.libraries-join',')-ceq'0,0,1,2,1,0,1' -and ($joined.mismatches-join',')-ceq'1,1,1' -and $joined.mscVersion-eq1952) 'COFF_KAT_RESULT'
    $older=Get-P1DirectiveSummary ($enc.GetBytes('/DEFAULTLIB:msvcrt /FAILIFMISMATCH:_MSC_VER=1900')) 2
    $refused=$false
    try{$null=Join-P1CoffDirectiveSummaries $cli $older}catch{Require ($_.Exception.Message-ceq'COFF_PAIR_MSC_CONFLICT') 'COFF_KAT_REASON';$refused=$true}
    Require $refused 'COFF_KAT_ADMITTED'
    Write-Host 'FLITZ_P1_LINK_COFF_SYNTHETIC positives=6 geometry_refused=20 directive_refused=20 pair_positive=1 pair_conflict=1 raw=NO file_io=NO process=NO'
}


function Test-FixedLinkVector($vector,[string[]]$objects,[string[]]$libraries,[string[]]$roots,[string]$image){
    if($null-eq$vector -or $vector.GetType()-ne[string[]] -or $vector.Count-ne23 -or
       $null-eq$objects -or $objects.Count-ne2 -or $null-eq$libraries -or $libraries.Count-ne7 -or
       $null-eq$roots -or $roots.Count-ne3 -or [string]::IsNullOrEmpty($image)){return $false}
    $flags=[string[]]@('/NOLOGO','/MACHINE:X64','/SUBSYSTEM:CONSOLE','/INCREMENTAL:NO','/DYNAMICBASE','/NXCOMPAT','/MANIFEST:EMBED',"/MANIFESTUAC:level='asInvoker' uiAccess='false'",'/VERBOSE:LIB','/WX')
    for($i=0;$i-lt10;$i++){if($vector[$i]-cne$flags[$i]){return $false}}
    if($vector[10]-cne('/OUT:'+$image)){return $false}
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    if(-not$seen.Add($image)){return $false}
    for($i=0;$i-lt2;$i++){
        if([string]::IsNullOrEmpty($objects[$i]) -or $vector[11+$i]-cne$objects[$i] -or -not$seen.Add($objects[$i])){return $false}
    }
    for($i=0;$i-lt7;$i++){
        if([string]::IsNullOrEmpty($libraries[$i]) -or $vector[13+$i]-cne$libraries[$i] -or -not$seen.Add($libraries[$i])){return $false}
    }
    for($i=0;$i-lt3;$i++){
        if([string]::IsNullOrEmpty($roots[$i]) -or $vector[20+$i]-cne('/LIBPATH:'+$roots[$i]) -or -not$seen.Add($roots[$i])){return $false}
    }
    return $true
}
function New-FixedLinkVector([string[]]$objects,[string[]]$libraries,[string[]]$roots,[string]$image){
    $argv=[Collections.Generic.List[string]]::new(23)
    foreach($flag in @('/NOLOGO','/MACHINE:X64','/SUBSYSTEM:CONSOLE','/INCREMENTAL:NO','/DYNAMICBASE','/NXCOMPAT','/MANIFEST:EMBED',"/MANIFESTUAC:level='asInvoker' uiAccess='false'",'/VERBOSE:LIB','/WX')){
        $argv.Add($flag)
    }
    $argv.Add(('/OUT:'+$image))
    foreach($obj in $objects){$argv.Add($obj)}
    foreach($lib in $libraries){$argv.Add($lib)}
    foreach($root in $roots){$argv.Add(('/LIBPATH:'+$root))}
    $vector=$argv.ToArray()
    Require (Test-FixedLinkVector $vector $objects $libraries $roots $image) 'DIRECT_LINK_VECTOR_SHAPE'
    return ,$vector
}
function Test-FixedLinkVectorKat{
    # Authored invented path strings only, no path opens or child creation.
    $obj=[string[]]@('D:\Fixture\output\cli.obj','D:\Fixture\output\core.obj')
    $lib=[string[]]@('C:\Invented SDK\um\Kernel32.lib','C:\Invented SDK\um\Advapi32.lib','C:\Invented SDK\vc\oldnames.lib','C:\Invented SDK\vc\msvcrt.lib','C:\Invented SDK\vc\msvcprt.lib','C:\Invented SDK\vc\vcruntime.lib','C:\Invented SDK\ucrt\ucrt.lib')
    $roots=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\um','C:\Invented SDK\ucrt')
    $image='D:\Fixture\output\flitz.exe'
    $vector=New-FixedLinkVector $obj $lib $roots $image
    Require ($vector.Count-eq23 -and $vector[7]-ceq"/MANIFESTUAC:level='asInvoker' uiAccess='false'" -and
             $vector[10]-ceq'/OUT:D:\Fixture\output\flitz.exe' -and $vector[11]-ceq$obj[0] -and
             $vector[19]-ceq$lib[6] -and $vector[22]-ceq'/LIBPATH:C:\Invented SDK\ucrt') 'DIRECT_LINK_VECTOR_KAT'
    $bad=[Collections.Generic.List[object]]::new()
    $bad.Add([string[]]($vector[0..9]+@(($vector[10..12]-join' '))+$vector[13..22]))
    $bad.Add([string[]]($vector[0..21]))
    $bad.Add([string[]]($vector+@('/FORCE')))
    $wrong=$vector.Clone();$wrong[1]='/MACHINE:X86';$bad.Add($wrong)
    $wrong=$vector.Clone();$wrong[7]="/MANIFESTUAC:level='requireAdministrator' uiAccess='false'";$bad.Add($wrong)
    $wrong=$vector.Clone();$wrong[8]='/NODEFAULTLIB';$bad.Add($wrong)
    $wrong=$vector.Clone();$wrong[9]='/ENTRY:other';$bad.Add($wrong)
    $wrong=$vector.Clone();$wrong[10]='/OUT:D:\Fixture\output\other.exe';$bad.Add($wrong)
    $wrong=$vector.Clone();$wrong[12]=$obj[0];$bad.Add($wrong)
    $wrong=$vector.Clone();$wrong[16]='C:\Invented SDK\vc\libcmt.lib';$bad.Add($wrong)
    $wrong=$vector.Clone();$wrong[22]='/LIBPATH:C:\Other';$bad.Add($wrong)
    $untyped=[object[]]::new(23);[Array]::Copy($vector,$untyped,23);$bad.Add($untyped)
    Require ($bad.Count-eq12) 'DIRECT_LINK_VECTOR_KAT'
    foreach($case in $bad){Require (-not(Test-FixedLinkVector $case $obj $lib $roots $image)) 'DIRECT_LINK_VECTOR_KAT'}
    Write-Host 'FLITZ_P1_LINK_ARGV_SYNTHETIC positives=1 refused=12 argc=23 fixed_flags=10 output=1 objects=2 libraries=7 roots=3 raw=NO process=NO'
}


# Fixed output PE metadata (no load/execute, symbol import verification or
# generic resource validator). Only the console x64 first-party link profile
# and a single neutral manifest resource are admitted.
function Get-P1PeRvaSpan($image,[long]$rva,[long]$size){
    Require ($image-is[pscustomobject] -and $rva-ge1 -and $size-ge1 -and $rva-le$image.imageSize -and $size-le($image.imageSize-$rva)) 'IMAGE_RVA_EXTENT'
    $found=$null
    foreach($section in $image.sections){
        if($rva-ge$section.va -and $rva-lt($section.va+$section.virtualSize)){
            $delta=$rva-$section.va
            Require ($delta-lt$section.rawSize -and $size-le($section.rawSize-$delta) -and $size-le($section.virtualSize-$delta)) 'IMAGE_RVA_RAW'
            Require ($null-eq$found) 'IMAGE_RVA_ALIAS'
            $found=[pscustomobject]@{offset=$section.raw+$delta;available=[Math]::Min(($section.rawSize-$delta),($section.virtualSize-$delta))}
        }
    }
    Require ($null-ne$found -and $found.offset-le$image.extent -and $size-le($image.extent-$found.offset)) 'IMAGE_RVA_SECTION'
    return $found
}
function Get-P1PeImageGeometry([byte[]]$raw){
    Require ($null-ne$raw -and $raw.Length-ge512 -and $raw.Length-le16777216 -and [BitConverter]::IsLittleEndian) 'IMAGE_EXTENT'
    Require ($raw[0]-eq77 -and $raw[1]-eq90) 'IMAGE_MZ'
    [long]$pe=[BitConverter]::ToUInt32($raw,60)
    Require ($pe-ge64 -and $pe-le4096 -and $pe+24L-le$raw.Length) 'IMAGE_PE_OFFSET'
    Require ([BitConverter]::ToUInt32($raw,[int]$pe)-eq17744 -and [BitConverter]::ToUInt16($raw,[int]($pe+4))-eq34404) 'IMAGE_PE_X64'
    [int]$sectionCount=[BitConverter]::ToUInt16($raw,[int]($pe+6))
    [int]$optionalBytes=[BitConverter]::ToUInt16($raw,[int]($pe+20))
    [uint16]$characteristics=[BitConverter]::ToUInt16($raw,[int]($pe+22))
    Require ($sectionCount-ge1 -and $sectionCount-le96 -and $optionalBytes-eq240 -and
             ($characteristics-band2)-ne0 -and ($characteristics-band0x2000)-eq0) 'IMAGE_PE_KIND'
    [long]$opt=$pe+24L;[long]$sectionStart=$opt+$optionalBytes;[long]$sectionEnd=$sectionStart+40L*$sectionCount
    Require ($sectionEnd-le$raw.Length -and [BitConverter]::ToUInt16($raw,[int]$opt)-eq523) 'IMAGE_OPTIONAL_EXTENT'
    [long]$imageSize=[BitConverter]::ToUInt32($raw,[int]($opt+56))
    [long]$headerSize=[BitConverter]::ToUInt32($raw,[int]($opt+60))
    [uint16]$subsystem=[BitConverter]::ToUInt16($raw,[int]($opt+68))
    [uint16]$dllChars=[BitConverter]::ToUInt16($raw,[int]($opt+70))
    Require ($imageSize-ge$headerSize -and $imageSize-le67108864L -and $headerSize-ge$sectionEnd -and $headerSize-le$raw.Length -and
             $subsystem-eq3 -and ($dllChars-band0x140)-eq0x140 -and [BitConverter]::ToUInt32($raw,[int]($opt+108))-eq16) 'IMAGE_OPTIONAL_PROFILE'
    $sections=[Collections.Generic.List[object]]::new($sectionCount)
    for($i=0;$i-lt$sectionCount;$i++){
        $at=[int]($sectionStart+40L*$i)
        [long]$virtualSize=[BitConverter]::ToUInt32($raw,$at+8)
        [long]$va=[BitConverter]::ToUInt32($raw,$at+12)
        [long]$rawSize=[BitConverter]::ToUInt32($raw,$at+16)
        [long]$pointer=[BitConverter]::ToUInt32($raw,$at+20)
        Require ($va-ge$headerSize -and $virtualSize-ge1 -and $va-le$imageSize -and $virtualSize-le($imageSize-$va)) 'IMAGE_SECTION_VIRTUAL'
        if($rawSize-ne0){Require ($pointer-ge$headerSize -and $pointer-le$raw.Length -and $rawSize-le($raw.Length-$pointer)) 'IMAGE_SECTION_RAW'}
        else{Require ($pointer-eq0) 'IMAGE_SECTION_RAW'}
        foreach($other in $sections){
            Require ($va+$virtualSize-le$other.va -or $other.va+$other.virtualSize-le$va) 'IMAGE_SECTION_ALIAS'
            if($rawSize-ne0 -and $other.rawSize-ne0){
                Require ($pointer+$rawSize-le$other.raw -or $other.raw+$other.rawSize-le$pointer) 'IMAGE_SECTION_ALIAS'
            }
        }
        $sections.Add([pscustomobject]@{va=$va;virtualSize=$virtualSize;raw=$pointer;rawSize=$rawSize})
    }
    $dirs=[Collections.Generic.List[object]]::new(16)
    for($i=0;$i-lt16;$i++){
        $at=[int]($opt+112L+8L*$i)
        [long]$rva=[BitConverter]::ToUInt32($raw,$at);[long]$size=[BitConverter]::ToUInt32($raw,$at+4)
        Require (($rva-eq0 -and $size-eq0) -or ($rva-ge1 -and $size-ge1)) 'IMAGE_DIRECTORY_PAIR'
        $dirs.Add([pscustomobject]@{rva=$rva;size=$size})
    }
    # Link-only output must not have exports, Authenticode certificate, delay
    # imports or CLR header. No signature/package/loader assertion follows.
    foreach($i in @(0,4,13,14)){Require ($dirs[$i].rva-eq0 -and $dirs[$i].size-eq0) 'IMAGE_DIRECTORY_PROFILE'}
    Require ($dirs[1].size-ge40 -and $dirs[1].size-le1300 -and $dirs[1].size%20-eq0 -and
             $dirs[2].size-ge24 -and $dirs[2].size-le131072) 'IMAGE_DIRECTORY_PROFILE'
    return [pscustomobject]@{extent=[long]$raw.Length;imageSize=$imageSize;sections=$sections.ToArray();dirs=$dirs.ToArray();subsystem=3;dynamicBase=$true;nxCompat=$true}
}
function Get-P1PeImportName([byte[]]$raw,$image,[long]$rva){
    $span=Get-P1PeRvaSpan $image $rva 1
    [int]$cap=[int][Math]::Min(128L,$span.available)
    $start=[int]$span.offset;$length=0;$eof=$false
    for($i=0;$i-lt$cap;$i++){
        if($raw[$start+$i]-eq0){$eof=$true;break}
        $v=$raw[$start+$i]
        Require (($v-ge48 -and $v-le57) -or ($v-ge65 -and $v-le90) -or ($v-ge97 -and $v-le122) -or $v-in@(45,46,95)) 'IMAGE_IMPORT_NAME'
        $length+=1
    }
    Require ($eof -and $length-ge5) 'IMAGE_IMPORT_NAME'
    $s=[Text.Encoding]::ASCII.GetString($raw,$start,$length).ToLowerInvariant()
    Require ($s-cmatch'\A[a-z0-9][a-z0-9_.-]*\.dll\z') 'IMAGE_IMPORT_NAME'
    return $s
}
function Get-P1PeImports([byte[]]$raw,$image){
    $directory=$image.dirs[1]
    $span=Get-P1PeRvaSpan $image $directory.rva $directory.size
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    [string[]]$exactNames=@('kernel32.dll','advapi32.dll','msvcp140.dll','vcruntime140.dll','vcruntime140_1.dll','ucrtbase.dll')
    [int[]]$counts=[int[]]::new(7);$terminated=$false
    $rows=[int]($directory.size/20L)
    for($i=0;$i-lt$rows;$i++){
        $offset=[int]($span.offset+20L*$i)
        $allZero=$true;for($j=0;$j-lt20;$j++){if($raw[$offset+$j]-ne0){$allZero=$false}}
        if($allZero){Require ($i-eq($rows-1)) 'IMAGE_IMPORT_TERMINATOR';$terminated=$true;break}
        $nameRva=[BitConverter]::ToUInt32($raw,$offset+12)
        Require ($nameRva-ge1 -and [BitConverter]::ToUInt32($raw,$offset+16)-ge1) 'IMAGE_IMPORT_DESCRIPTOR'
        $name=Get-P1PeImportName $raw $image $nameRva
        Require ($seen.Add($name)) 'IMAGE_IMPORT_ALIAS'
        $role=-1
        for($j=0;$j-lt$exactNames.Length;$j++){if($exactNames[$j]-ceq$name){$role=$j}}
        # The API-set family is an observed name class only, not a loaded module,
        # exact runtime roster, package entitlement or execution admission.
        if($role-lt0 -and $name-cmatch'\Aapi-ms-win-crt-[a-z0-9]+(?:-[a-z0-9]+)*-l[0-9]+-[0-9]+-[0-9]+\.dll\z'){$role=6}
        Require ($role-ge0 -and $role-lt7) 'IMAGE_IMPORT_ROLE'
        $counts[$role]=$counts[$role]+1
    }
    Require ($terminated -and $seen.Count-eq($rows-1) -and $seen.Count-ge1 -and $seen.Count-le64) 'IMAGE_IMPORT_ROSTER'
    Require ($counts[0]-eq1 -and $counts[1]-eq1) 'IMAGE_IMPORT_CORE'
    $moduleNames=[Collections.Generic.List[string]]::new($seen.Count)
    foreach($name in $seen){$moduleNames.Add($name)}
    $moduleNames.Sort([StringComparer]::Ordinal)
    Require ($moduleNames.Count-eq$seen.Count) 'IMAGE_IMPORT_ROSTER'
    return [pscustomobject]@{rows=$seen.Count;classCounts=$counts;moduleNames=$moduleNames.ToArray();moduleNamesObservedOnly=$true;apiSetObservedOnly=$true;symbolRoster='UNASSESSED';loader='UNASSESSED'}
}
function Get-P1PeResourceDirectory([byte[]]$raw,[long]$base,[long]$extent,[long]$offset){
    Require ($offset-ge0 -and $offset-le($extent-16L)) 'IMAGE_RESOURCE_DIRECTORY'
    $at=[int]($base+$offset)
    [int]$named=[BitConverter]::ToUInt16($raw,$at+12);[int]$ids=[BitConverter]::ToUInt16($raw,$at+14)
    # Exact profile requires only numeric single-member levels; other
    # resources do not silently pass this narrow original manifest gate.
    Require ($named-eq0 -and $ids-eq1 -and $offset+24L-le$extent) 'IMAGE_RESOURCE_ROSTER'
    [uint32]$id=[BitConverter]::ToUInt32($raw,$at+16);[uint32]$target=[BitConverter]::ToUInt32($raw,$at+20)
    Require (($id-band0x80000000L)-eq0 -and $id-le65535) 'IMAGE_RESOURCE_ID'
    return [pscustomobject]@{id=[int]$id;isDir=(($target-band0x80000000L)-ne0);offset=[long]($target-band0x7fffffff);lo=$offset;hi=$offset+24L}
}
function Get-P1PeManifest([byte[]]$raw,$image){
    $dir=$image.dirs[2];$span=Get-P1PeRvaSpan $image $dir.rva $dir.size
    $type=Get-P1PeResourceDirectory $raw $span.offset $dir.size 0
    Require ($type.id-eq24 -and $type.isDir) 'IMAGE_MANIFEST_TYPE'
    $name=Get-P1PeResourceDirectory $raw $span.offset $dir.size $type.offset
    Require ($name.id-eq1 -and $name.isDir -and $name.lo-ge$type.hi) 'IMAGE_MANIFEST_NAME'
    $language=Get-P1PeResourceDirectory $raw $span.offset $dir.size $name.offset
    Require ($language.id-in@(0,1033) -and -not$language.isDir -and $language.lo-ge$name.hi) 'IMAGE_MANIFEST_LANGUAGE'
    Require ($language.offset-ge$language.hi -and $language.offset-le($dir.size-16L)) 'IMAGE_MANIFEST_DATA'
    $at=[int]($span.offset+$language.offset)
    [long]$dataRva=[BitConverter]::ToUInt32($raw,$at);[long]$dataSize=[BitConverter]::ToUInt32($raw,$at+4)
    Require ($dataSize-ge1 -and $dataSize-le65536 -and [BitConverter]::ToUInt32($raw,$at+8)-in@(0,65001) -and [BitConverter]::ToUInt32($raw,$at+12)-eq0) 'IMAGE_MANIFEST_DATA'
    $data=Get-P1PeRvaSpan $image $dataRva $dataSize
    Require ($data.offset-ge($span.offset+$language.offset+16L) -and $data.offset+$dataSize-le($span.offset+$dir.size)) 'IMAGE_MANIFEST_DATA'
    Require ($script:auxClosed -and (Test-P1ManifestSlotIdle) -and $script:manifestKnown-lt3) 'AUXILIARY_RETIRE'
    $slot=$script:manifestOwner;$script:auxClosed=$false
    try{
        $slot.bytes=[byte[]]::new([int]$dataSize)
        Require ($slot.bytes-is[byte[]] -and $slot.bytes.Length-eq$dataSize) 'AUXILIARY_RETIRE'
        $slot.bytesKnown=$true
        [Array]::Copy($raw,[int]$data.offset,$slot.bytes,0,$slot.bytes.Length)
        # Exact preexisting UTF-8, XML structure, DTD/resolver and depth policy.
        $start=0
        if($slot.bytes.Length-ge3 -and $slot.bytes[0]-eq239 -and $slot.bytes[1]-eq187 -and $slot.bytes[2]-eq191){$start=3}
        $slot.text=$script:utf8.GetString($slot.bytes,$start,$slot.bytes.Length-$start)
        Require ($slot.text.Length-ge1 -and $slot.text.IndexOf([char]0)-lt0) 'IMAGE_MANIFEST_TEXT'
        $settings=[Xml.XmlReaderSettings]::new();$settings.DtdProcessing=[Xml.DtdProcessing]::Prohibit;$settings.XmlResolver=$null
        $settings.MaxCharactersInDocument=65536;$settings.MaxCharactersFromEntities=0
        $slot.inputAttempted=$true
        $slot.input=[IO.StringReader]::new($slot.text)
        Require ($null-ne$slot.input -and $slot.input-is[IDisposable]) 'AUXILIARY_RETIRE'
        $slot.inputKnown=$true;$slot.readerAttempted=$true
        $slot.reader=[Xml.XmlReader]::Create($slot.input,$settings)
        Require ($null-ne$slot.reader -and $slot.reader-is[IDisposable]) 'AUXILIARY_RETIRE'
        $slot.readerKnown=$true;$reader=$slot.reader
        $nodes=0;$levels=0;$assembly=0;$eof=$false
        [string[]]$names=[string[]]::new(13);[string[]]$namespaces=[string[]]::new(13)
        while($reader.Read()){
            $nodes+=1
            Require ($nodes-le1024 -and $reader.Depth-le12) 'IMAGE_MANIFEST_XML'
            if($reader.NodeType-eq[Xml.XmlNodeType]::Element){
                $names[$reader.Depth]=$reader.LocalName;$namespaces[$reader.Depth]=$reader.NamespaceURI
                if($reader.Depth-eq0){
                    Require ($reader.LocalName-ceq'assembly' -and $reader.NamespaceURI-ceq'urn:schemas-microsoft-com:asm.v1') 'IMAGE_MANIFEST_XML'
                    $assembly+=1
                }
                if($reader.LocalName-ceq'requestedExecutionLevel'){
                    Require ($reader.Depth-eq4 -and ($names[0..4]-join'/')-ceq'assembly/trustInfo/security/requestedPrivileges/requestedExecutionLevel' -and
                             $namespaces[1]-ceq'urn:schemas-microsoft-com:asm.v3' -and $namespaces[2]-ceq$namespaces[1] -and
                             $namespaces[3]-ceq$namespaces[1] -and $namespaces[4]-ceq$namespaces[1] -and
                             $reader.AttributeCount-eq2 -and $reader.GetAttribute('level')-ceq'asInvoker' -and
                             $reader.GetAttribute('uiAccess')-ceq'false') 'IMAGE_MANIFEST_UAC'
                    $levels+=1
                }
            }
        }
        $eof=$reader.EOF
        Require ($eof -and $assembly-eq1 -and $levels-eq1) 'IMAGE_MANIFEST_UAC'
    }finally{
        # Known refusal before reader acquisition may clear the known bytes.
        # Unknown acquisition or the first unknown Dispose/clear preserves
        # the slot and leaves the entire subsequent image/held graph fenced.
        if($slot.bytesKnown -and (-not$slot.inputAttempted -or $slot.inputKnown) -and
           (-not$slot.readerAttempted -or $slot.readerKnown)){
            if($slot.readerKnown){$slot.readerCloseAttempted=$true;$slot.reader.Dispose();$slot.reader=$null;$reader=$null}
            if($slot.inputKnown){$slot.inputCloseAttempted=$true;$slot.input.Dispose();$slot.input=$null}
            $slot.clearAttempted=$true
            [Array]::Clear($slot.bytes,0,$slot.bytes.Length);$slot.bytes=$null;$slot.text=$null
            $slot.bytesKnown=$false;$slot.inputAttempted=$false;$slot.inputKnown=$false
            $slot.readerAttempted=$false;$slot.readerKnown=$false;$slot.readerCloseAttempted=$false
            $slot.inputCloseAttempted=$false;$slot.clearAttempted=$false
            Require (Test-P1ManifestSlotIdle) 'AUXILIARY_RETIRE'
            $script:manifestKnown+=1;$script:auxClosed=$true
        }
    }
    Require $script:auxClosed 'AUXILIARY_RETIRE'
    return [pscustomobject]@{manifestBytes=$dataSize;language=$language.id;asInvoker=$true;uiAccess=$false;manifestOnly=$true}
}
function Get-P1LinkedImageSummary([byte[]]$raw){
    $geometry=Get-P1PeImageGeometry $raw
    $imports=Get-P1PeImports $raw $geometry
    $manifest=Get-P1PeManifest $raw $geometry
    return [pscustomobject]@{sections=$geometry.sections.Length;subsystem=3;dynamicBase=$true;nxCompat=$true;imports=$imports;manifest=$manifest;imageIntegrity='UNASSESSED';loader='UNASSESSED';nativeRun=$false}
}


# Original source-only PE32+ import-symbol metadata census; no loader or execution.
# Accept only previously admitted exact geometry/module-name record and fixed profile.
# Preserve raw held image ownership with caller; no mutation, stock file or provider.
function Get-FlitzFsSymbolSpan($Image, [long]$Rva, [long]$Extent, [string]$Reason) {
    try {
        return (Get-P1PeRvaSpan $Image $Rva $Extent)
    } catch {
        if ($_.Exception.Message -cin @('IMAGE_RVA_EXTENT', 'IMAGE_RVA_RAW',
                'IMAGE_RVA_ALIAS', 'IMAGE_RVA_SECTION')) {
            throw $Reason
        }
        throw
    }
}

function Get-FlitzFsSymbolRange([long]$Offset, [long]$Extent, [string]$Kind) {
    Require ($Offset -ge 0L -and $Extent -gt 0L -and $Offset -le 16777216L -and
        $Extent -le (16777216L - $Offset)) 'SYMBOL_THUNK_BOUNDS'
    return [pscustomobject]@{
        lo = $Offset; hi = $Offset + $Extent; kind = $Kind
    }
}

function Test-FlitzFsSymbolOverlap($A, $B) {
    return ($A.lo -lt $B.hi -and $B.lo -lt $A.hi)
}

function Add-FlitzFsSymbolStructure($Ranges, $Range) {
    foreach ($old in $Ranges) {
        Require (!(Test-FlitzFsSymbolOverlap $old $Range)) 'SYMBOL_THUNK_ALIAS'
    }
    $Ranges.Add($Range)
}

function Get-FlitzFsSymbolLookup([byte[]]$Raw, $Image, $Descriptor, [long]$PriorTotal) {
    $span = Get-FlitzFsSymbolSpan $Image $Descriptor.ilt 8L 'SYMBOL_THUNK_BOUNDS'
    $list = [Collections.Generic.List[uint64]]::new()
    $terminated = $false
    for ($i = 0; $i -le 512; $i++) {
        $at = 8L * $i
        Require ($at -le ($span.available - 8L)) 'SYMBOL_THUNK_BOUNDS'
        $value = [BitConverter]::ToUInt64($Raw, [int]($span.offset + $at))
        if ($value -eq [uint64]0) {
            $terminated = $true
            break
        }
        Require ($i -lt 512 -and $PriorTotal + $list.Count -lt 4096L) 'SYMBOL_THUNK_CAP'
        $list.Add($value)
    }
    Require ($terminated) 'SYMBOL_THUNK_CAP'
    Require ($list.Count -gt 0) 'SYMBOL_EMPTY_MODULE'
    $extent = 8L * ($list.Count + 1L)
    $iatSpan = Get-FlitzFsSymbolSpan $Image $Descriptor.iat $extent 'SYMBOL_THUNK_BOUNDS'
    return [pscustomobject]@{
        values = $list
        iltRange = (Get-FlitzFsSymbolRange $span.offset $extent 'ilt')
        iatRange = (Get-FlitzFsSymbolRange $iatSpan.offset $extent 'iat')
        iatOffset = [long]$iatSpan.offset
    }
}

function Get-FlitzFsSymbolName([byte[]]$Raw, $Image, [uint64]$Value, $Structures, $Names) {
    Require ($Value -le [uint32]::MaxValue -and $Value -ne [uint64]0) 'SYMBOL_NAME_RVA'
    $span = Get-FlitzFsSymbolSpan $Image ([long]$Value) 2L 'SYMBOL_NAME_BOUNDS'
    $start = [long]$span.offset
    # A name may not start inside any structural byte range.
    foreach ($old in $Structures) {
        Require ($start -lt $old.lo -or $start -ge $old.hi) 'SYMBOL_NAME_ALIAS'
    }
    $cap = [int][Math]::Min(513L, ($span.available - 2L))
    Require ($cap -ge 1) 'SYMBOL_NAME_BOUNDS'
    $length = 0
    $terminated = $false
    for ($i = 0; $i -lt $cap; $i++) {
        $byte = $Raw[[int]($start + 2L + $i)]
        if ($byte -eq 0) {
            $terminated = $true
            break
        }
        Require ($i -lt 512) 'SYMBOL_NAME_BOUNDS'
        Require ($byte -ge 0x21 -and $byte -le 0x7e) 'SYMBOL_NAME_TEXT'
        $length++
    }
    Require ($terminated) 'SYMBOL_NAME_BOUNDS'
    Require ($length -gt 0) 'SYMBOL_NAME_TEXT'
    $nameRange = Get-FlitzFsSymbolRange $start (3L + $length) 'name'
    foreach ($old in $Structures) {
        Require (!(Test-FlitzFsSymbolOverlap $old $nameRange)) 'SYMBOL_NAME_ALIAS'
    }
    # Cross-module exact string pooling is permitted, partial overlap is not.
    # Same exact raw byte interval necessarily has the same held hint/name data.
    $pooled = $false
    foreach ($old in $Names) {
        if (Test-FlitzFsSymbolOverlap $old $nameRange) {
            Require ($old.lo -eq $nameRange.lo -and $old.hi -eq $nameRange.hi) 'SYMBOL_NAME_ALIAS'
            $pooled = $true
        }
    }
    if (!$pooled) {
        $Names.Add($nameRange)
    }
    return [pscustomobject]@{
        hint = [int][BitConverter]::ToUInt16($Raw, [int]$start)
        name = [Text.Encoding]::ASCII.GetString($Raw, [int]($start + 2L), $length)
    }
}

function Get-FlitzFsImportSymbolCensus($Raw, $Image, $Imports, [string]$Profile) {
    Require ($Raw -is [byte[]] -and $Raw.Length -ge 512 -and $Raw.Length -le 16777216 -and
        $Image -is [pscustomobject] -and $Image.extent -eq $Raw.Length -and
        $Imports -is [pscustomobject] -and $Imports.moduleNamesObservedOnly -is [bool] -and
        $Imports.moduleNamesObservedOnly -and [BitConverter]::IsLittleEndian) 'SYMBOL_ENTRY'
    [string[]]$expected = @()
    if ([StringComparer]::Ordinal.Equals($Profile, 'neutral2')) {
        $expected = @('advapi32.dll', 'kernel32.dll')
    } elseif ([StringComparer]::Ordinal.Equals($Profile, 'actual11')) {
        $expected = @(
            'advapi32.dll',
            'api-ms-win-crt-heap-l1-1-0.dll',
            'api-ms-win-crt-locale-l1-1-0.dll',
            'api-ms-win-crt-math-l1-1-0.dll',
            'api-ms-win-crt-runtime-l1-1-0.dll',
            'api-ms-win-crt-stdio-l1-1-0.dll',
            'api-ms-win-crt-string-l1-1-0.dll',
            'kernel32.dll',
            'msvcp140.dll',
            'vcruntime140.dll',
            'vcruntime140_1.dll'
        )
    } else {
        throw 'SYMBOL_MODULE_SET'
    }
    Require ($Imports.rows -eq $expected.Count -and $Imports.moduleNames -is [string[]] -and
        $Imports.moduleNames.Count -eq $expected.Count -and $expected.Count -le 64) 'SYMBOL_MODULE_SET'
    for ($i = 0; $i -lt $expected.Count; $i++) {
        Require ([StringComparer]::Ordinal.Equals($Imports.moduleNames[$i], $expected[$i])) 'SYMBOL_MODULE_SET'
    }
    Require ($Image.dirs.Count -eq 16 -and $Image.dirs[11].rva -eq 0L -and
        $Image.dirs[11].size -eq 0L) 'SYMBOL_BOUND_DIRECTORY'
    $id = $Image.dirs[12]
    Require ($id.rva -gt 0L -and $id.size -gt 0L -and $id.rva % 8L -eq 0L -and
        $id.size % 8L -eq 0L) 'SYMBOL_IAT_DIRECTORY'
    $idSpan = Get-FlitzFsSymbolSpan $Image $id.rva $id.size 'SYMBOL_IAT_DIRECTORY'
    $idRange = Get-FlitzFsSymbolRange $idSpan.offset $id.size 'directory'
    $directory = $Image.dirs[1]
    Require ($directory.size -eq 20L * ($expected.Count + 1L)) 'SYMBOL_MODULE_SET'
    $descSpan = Get-FlitzFsSymbolSpan $Image $directory.rva $directory.size 'SYMBOL_THUNK_BOUNDS'
    $structures = [Collections.Generic.List[object]]::new()
    $structures.Add((Get-FlitzFsSymbolRange $descSpan.offset $directory.size 'descriptors'))
    $starts = [Collections.Generic.HashSet[long]]::new()
    $names = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $descriptors = [Collections.Generic.List[object]]::new()
    for ($i = 0; $i -lt $expected.Count; $i++) {
        $at = [int]($descSpan.offset + 20L * $i)
        [long]$ilt = [BitConverter]::ToUInt32($Raw, $at)
        [long]$iat = [BitConverter]::ToUInt32($Raw, ($at + 16))
        Require ([BitConverter]::ToUInt32($Raw, ($at + 4)) -eq 0 -and
            [BitConverter]::ToUInt32($Raw, ($at + 8)) -eq 0) 'SYMBOL_BOUND_DESCRIPTOR'
        Require ($ilt -ne 0L) 'SYMBOL_LOOKUP_MISSING'
        Require ($ilt % 8L -eq 0L -and $iat % 8L -eq 0L) 'SYMBOL_THUNK_ALIGNMENT'
        Require ($starts.Add($ilt) -and $starts.Add($iat)) 'SYMBOL_THUNK_ALIAS'
        $nameRva = [BitConverter]::ToUInt32($Raw, ($at + 12))
        $name = Get-P1PeImportName $Raw $Image $nameRva
        Require ($name -cin $expected -and $names.Add($name)) 'SYMBOL_MODULE_SET'
        $ms = Get-FlitzFsSymbolSpan $Image $nameRva ($name.Length + 1L) 'SYMBOL_NAME_BOUNDS'
        Add-FlitzFsSymbolStructure $structures (Get-FlitzFsSymbolRange $ms.offset ($name.Length + 1L) 'module')
        $descriptors.Add([pscustomobject]@{
            module = $name; ilt = $ilt; iat = $iat; lookup = $null
        })
    }
    Require ($names.Count -eq $expected.Count) 'SYMBOL_MODULE_SET'
    [long]$total = 0L
    $iatStarts = [Collections.Generic.List[long]]::new()
    $iatRanges = [Collections.Generic.Dictionary[long,object]]::new()
    foreach ($row in $descriptors) {
        $row.lookup = Get-FlitzFsSymbolLookup $Raw $Image $row $total
        $total += $row.lookup.values.Count
        Add-FlitzFsSymbolStructure $structures $row.lookup.iltRange
        Add-FlitzFsSymbolStructure $structures $row.lookup.iatRange
        $iatStarts.Add($row.lookup.iatRange.lo)
        $iatRanges.Add($row.lookup.iatRange.lo, $row.lookup.iatRange)
    }
    $iatStarts.Sort()
    [long]$next = $idRange.lo
    foreach ($start in $iatStarts) {
        $range = $iatRanges[$start]
        Require ($range.lo -eq $next -and $range.hi -le $idRange.hi) 'SYMBOL_IAT_DIRECTORY'
        $next = $range.hi
    }
    Require ($next -eq $idRange.hi) 'SYMBOL_IAT_DIRECTORY'
    foreach ($row in $descriptors) {
        for ($i = 0; $i -le $row.lookup.values.Count; $i++) {
            $observed = [BitConverter]::ToUInt64($Raw, [int]($row.lookup.iatOffset + 8L * $i))
            $wanted = if ($i -eq $row.lookup.values.Count) { [uint64]0 } else { $row.lookup.values[$i] }
            Require ($observed -eq $wanted) 'SYMBOL_IAT_MISMATCH'
        }
    }
    $namesPool = [Collections.Generic.List[object]]::new()
    $wire = [Text.StringBuilder]::new(1024, 4194304)
    $null = $wire.Append("FSP1-IMPORT-SYMBOLS-R0`n")
    $culture = [Globalization.CultureInfo]::InvariantCulture
    $flag = [uint64]::Parse('9223372036854775808', $culture)
    [int]$named = 0
    [int]$ordinal = 0
    foreach ($module in $expected) {
        $selected = $null
        foreach ($row in $descriptors) {
            if ([StringComparer]::Ordinal.Equals($row.module, $module)) {
                Require ($null -eq $selected) 'SYMBOL_MODULE_SET'
                $selected = $row
            }
        }
        Require ($null -ne $selected) 'SYMBOL_MODULE_SET'
        $targets = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
        for ($i = 0; $i -lt $selected.lookup.values.Count; $i++) {
            [uint64]$value = $selected.lookup.values[$i]
            if ($value -ge $flag) {
                [uint64]$low = $value - $flag
                Require ($low -le 65535) 'SYMBOL_ORDINAL_BITS'
                Require ($low -ne 0) 'SYMBOL_ORDINAL_ZERO'
                $valueText = $low.ToString($culture)
                Require ($targets.Add('O:' + $valueText)) 'SYMBOL_TARGET_DUPLICATE'
                $kind = 'O'
                $name = '-'
                $ordinal++
            } else {
                $meta = Get-FlitzFsSymbolName $Raw $Image $value $structures $namesPool
                Require ($targets.Add('N:' + $meta.name)) 'SYMBOL_TARGET_DUPLICATE'
                $kind = 'N'
                $valueText = $meta.hint.ToString($culture)
                $name = $meta.name
                $named++
            }
            $line = $module + "`t" + $i.ToString($culture) + "`t" + $kind + "`t" +
                $valueText + "`t" + $name + "`n"
            Require ($line.Length -le (4194304 - $wire.Length)) 'SYMBOL_WIRE_CAP'
            $null = $wire.Append($line)
        }
    }
    Require ($named + $ordinal -eq $total -and $total -ge 1 -and $total -le 4096L) 'SYMBOL_TOTAL'
    $bytes = [Text.Encoding]::ASCII.GetBytes($wire.ToString())
    Require ($bytes.Length -eq $wire.Length -and $bytes.Length -le 4194304) 'SYMBOL_WIRE_CAP'
    $digest = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()
    $extent = $bytes.Length
    [Array]::Clear($bytes)
    # Managed immutable strings cannot be claimed erased; only counts/hash leave this helper.
    return [pscustomobject]@{
        modules = $expected.Count; entries = $total; named = $named; ordinal = $ordinal
        canonicalBytes = $extent; canonicalSHA256 = $digest
        metadataOnly = $true; exportAvailability = 'UNASSESSED'; loader = 'UNASSESSED'
    }
}

function Get-P1HeldImageSymbolMetadata([byte[]]$raw,$oldSummary){
    Require $script:auxClosed 'AUXILIARY_RETIRE'
    $script:auxClosed=$false
    try{
        $symbolGeometry=Get-P1PeImageGeometry $raw
    }catch{throw}
    try{
        $result=Get-FlitzFsImportSymbolCensus $raw $symbolGeometry $oldSummary.imports 'actual11'
    }catch{
        $symbolReason=$_.Exception.Message
        if($symbolReason-cin@('SYMBOL_BOUND_DESCRIPTOR', 'SYMBOL_BOUND_DIRECTORY', 'SYMBOL_EMPTY_MODULE', 'SYMBOL_IAT_DIRECTORY', 'SYMBOL_IAT_MISMATCH', 'SYMBOL_LOOKUP_MISSING', 'SYMBOL_MODULE_SET', 'SYMBOL_NAME_ALIAS', 'SYMBOL_NAME_BOUNDS', 'SYMBOL_NAME_RVA', 'SYMBOL_NAME_TEXT', 'SYMBOL_ORDINAL_BITS', 'SYMBOL_ORDINAL_ZERO', 'SYMBOL_TARGET_DUPLICATE', 'SYMBOL_THUNK_ALIAS', 'SYMBOL_THUNK_ALIGNMENT', 'SYMBOL_THUNK_BOUNDS', 'SYMBOL_THUNK_CAP')){
            $script:auxClosed=$true
        }
        throw
    }
    Require ($result-is[pscustomobject]) 'SYMBOL_RESULT'
    [string[]]$fieldNames=@($result.PSObject.Properties.Name)
    Require ($fieldNames.Count-eq9 -and [StringComparer]::Ordinal.Equals(
        ($fieldNames-join','), 'modules,entries,named,ordinal,canonicalBytes,canonicalSHA256,metadataOnly,exportAvailability,loader')) 'SYMBOL_RESULT'
    Require ($result.modules-is[int] -and $result.modules-eq11 -and $result.entries-is[long] -and
        $result.entries-ge1L -and $result.entries-le4096L -and
        $result.named-is[int] -and $result.ordinal-is[int] -and $result.named-ge0 -and
        $result.named-le4096 -and $result.ordinal-ge0 -and $result.ordinal-le4096 -and
        ([long]$result.named+[long]$result.ordinal)-eq$result.entries -and
        $result.canonicalBytes-is[int] -and $result.canonicalBytes-ge1 -and $result.canonicalBytes-le4194304 -and
        $result.canonicalSHA256-is[string] -and $result.canonicalSHA256-cmatch'\A[a-f0-9]{64}\z' -and
        $result.metadataOnly-is[bool] -and $result.metadataOnly -and
        $result.exportAvailability-is[string] -and [StringComparer]::Ordinal.Equals($result.exportAvailability,'UNASSESSED') -and
        $result.loader-is[string] -and [StringComparer]::Ordinal.Equals($result.loader,'UNASSESSED')) 'SYMBOL_RESULT'
    $script:auxClosed=$true
    return $result
}

function Set-P1PeFixture16([byte[]]$r,[int]$offset,[uint16]$v){Set-P1ExactFixtureBytes $r $offset ([BitConverter]::GetBytes($v))}
function Set-P1PeFixture32([byte[]]$r,[int]$offset,[uint32]$v){Set-P1ExactFixtureBytes $r $offset ([BitConverter]::GetBytes($v))}
function New-P1PeFixture([string]$xml){
    $body=$script:utf8.GetBytes($xml);Require ($body.Length-ge1 -and $body.Length-le424) 'IMAGE_KAT_GEOMETRY'
    $enc=[Text.Encoding]::ASCII;$r=[byte[]]::new(1536)
    Set-P1ExactFixtureBytes $r 0 ($enc.GetBytes('MZ'))
    Set-P1PeFixture32 $r 60 128
    Set-P1PeFixture32 $r 128 17744
    Set-P1PeFixture16 $r 132 34404
    Set-P1PeFixture16 $r 134 2
    Set-P1PeFixture16 $r 148 240
    Set-P1PeFixture16 $r 150 2
    Set-P1PeFixture16 $r 152 523
    Set-P1PeFixture32 $r 208 12288
    Set-P1PeFixture32 $r 212 512
    Set-P1PeFixture16 $r 220 3
    Set-P1PeFixture16 $r 222 320
    Set-P1PeFixture32 $r 260 16
    Set-P1PeFixture32 $r 272 4096
    Set-P1PeFixture32 $r 276 60
    Set-P1PeFixture32 $r 280 8192
    Set-P1PeFixture32 $r 284 512
    Set-P1ExactFixtureBytes $r 392 ($enc.GetBytes('.idata'))
    Set-P1PeFixture32 $r 400 512
    Set-P1PeFixture32 $r 404 4096
    Set-P1PeFixture32 $r 408 512
    Set-P1PeFixture32 $r 412 512
    Set-P1ExactFixtureBytes $r 432 ($enc.GetBytes('.rsrc'))
    Set-P1PeFixture32 $r 440 512
    Set-P1PeFixture32 $r 444 8192
    Set-P1PeFixture32 $r 448 512
    Set-P1PeFixture32 $r 452 1024
    Set-P1PeFixture32 $r 512 4224
    Set-P1PeFixture32 $r 524 4176
    Set-P1PeFixture32 $r 528 4240
    Set-P1PeFixture32 $r 532 4256
    Set-P1PeFixture32 $r 544 4192
    Set-P1PeFixture32 $r 548 4272
    Set-P1ExactFixtureBytes $r 592 ($enc.GetBytes(('KERNEL32.dll'+[char]0)))
    Set-P1ExactFixtureBytes $r 608 ($enc.GetBytes(('ADVAPI32.dll'+[char]0)))
    Set-P1PeFixture16 $r 1038 1
    Set-P1PeFixture32 $r 1040 24
    Set-P1PeFixture32 $r 1044 2147483672
    Set-P1PeFixture16 $r 1062 1
    Set-P1PeFixture32 $r 1064 1
    Set-P1PeFixture32 $r 1068 2147483696
    Set-P1PeFixture16 $r 1086 1
    Set-P1PeFixture32 $r 1088 1033
    Set-P1PeFixture32 $r 1092 72
    Set-P1PeFixture32 $r 1096 8280
    Set-P1PeFixture32 $r 1100 $body.Length
    Set-P1PeFixture32 $r 1104 65001
    Set-P1ExactFixtureBytes $r 1112 $body
    return ,$r
}
function Test-P1PeFixtureRejected([byte[]]$raw,[string]$reason,[string]$sha){
    Require ((Sha $raw)-ceq$sha) 'IMAGE_KAT_WIRE'
    $refused=$false
    try{$null=Get-P1LinkedImageSummary $raw}catch{Require ($_.Exception.Message-ceq$reason) 'IMAGE_KAT_REASON';$refused=$true}
    Require ($refused -and $script:auxClosed) 'IMAGE_KAT_ADMITTED'
}
function Test-P1LinkedImageKat{
    $xml='<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0"><trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges><requestedExecutionLevel level="asInvoker" uiAccess="false"/></requestedPrivileges></security></trustInfo></assembly>'
    $base=New-P1PeFixture $xml
    Require ((Sha $base)-ceq'ddd236f9faa9afbb5bedbecca0500322cdefe8547c1dda4627aa26a38082c694') 'IMAGE_KAT_WIRE'
    $result=Get-P1LinkedImageSummary $base
    Require ($result.sections-eq2 -and $result.subsystem-eq3 -and $result.dynamicBase -and $result.nxCompat -and
             $result.imports.rows-eq2 -and ($result.imports.classCounts-join',')-ceq'1,1,0,0,0,0,0' -and
             $result.imports.moduleNames.Count-eq2 -and $result.imports.moduleNamesObservedOnly -and
             [string]::Equals($result.imports.moduleNames[0],'advapi32.dll',[StringComparison]::Ordinal) -and
             [string]::Equals($result.imports.moduleNames[1],'kernel32.dll',[StringComparison]::Ordinal) -and
             $result.manifest.manifestBytes-eq273 -and $result.manifest.language-eq1033 -and $result.manifest.asInvoker -and
             -not$result.manifest.uiAccess -and -not$result.nativeRun -and $script:auxClosed) 'IMAGE_KAT_RESULT'
    $rows=@(
        [pscustomobject]@{offset=0;width=2;value=0;reason='IMAGE_MZ';sha='d17a466df5f28cdcac45fd1fc4b8efc3ace13460ebecc22d9b39d3a6170f61aa'}
        [pscustomobject]@{offset=60;width=4;value=4097;reason='IMAGE_PE_OFFSET';sha='a6c23d35ecfd08affc175456ac947cdfc311e23c5053b3741bc820d5e967d4bb'}
        [pscustomobject]@{offset=132;width=2;value=332;reason='IMAGE_PE_X64';sha='5b2bb6e3c2b5dfbe7f6d92821b395bd9b17c5c8ae3a4b023de97f476a10f9242'}
        [pscustomobject]@{offset=134;width=2;value=97;reason='IMAGE_PE_KIND';sha='1851e3584705ee583008b7e9d8f8f5980e2932ab2b4fa874379aa1d7875faa82'}
        [pscustomobject]@{offset=150;width=2;value=8194;reason='IMAGE_PE_KIND';sha='1ae89a1565b8e1b1b669fd96ba2cef8d96a3291d801c9d43f1550cce051b9985'}
        [pscustomobject]@{offset=220;width=2;value=2;reason='IMAGE_OPTIONAL_PROFILE';sha='1a878c18c3f674451c12e0975de0a740b14beef6000e475cfc5fa5c912d8d9d7'}
        [pscustomobject]@{offset=222;width=2;value=256;reason='IMAGE_OPTIONAL_PROFILE';sha='794ff6f837ecf75e2563ddb0cf75779e6fb2beb75d9e17faa846fcf1c9a9d40c'}
        [pscustomobject]@{offset=444;width=4;value=4096;reason='IMAGE_SECTION_ALIAS';sha='20f7a49a6cb6403de3912a7366940b734494b67a002e1a5277b4ddacad06c577'}
        [pscustomobject]@{offset=524;width=4;value=1;reason='IMAGE_RVA_SECTION';sha='c4c57e5c6fd58136d643905c666aa888456cfe1ef1d67ea6281ff2a892288da8'}
        [pscustomobject]@{offset=544;width=4;value=4176;reason='IMAGE_IMPORT_ALIAS';sha='20131261267afd74a752d7acdbaee888c2cee1e74b30cf577c14d14cb6341d63'}
        [pscustomobject]@{offset=1040;width=4;value=25;reason='IMAGE_MANIFEST_TYPE';sha='a6de9bff62d2b13fb09e0b9d9ef1544e5b02ac10130e835c0879fdbe9bfb9cdf'}
        [pscustomobject]@{offset=1064;width=4;value=2;reason='IMAGE_MANIFEST_NAME';sha='27df01f3824380623c3bd3e73991fe19d69848173f61269d0c83f84dd81f374b'}
        [pscustomobject]@{offset=1108;width=4;value=1;reason='IMAGE_MANIFEST_DATA';sha='13a5c8909a96656be786f08535fd030eff29e27a7309d4a6aa715b3eb8d7eefb'}
    )
    foreach($row in $rows){
        if($row.width-eq2){$patch=[BitConverter]::GetBytes([uint16]$row.value)}
        else{$patch=[BitConverter]::GetBytes([uint32]$row.value)}
        Test-P1PeFixtureRejected (Copy-P1CoffFixturePatch $base $row.offset $patch) $row.reason $row.sha
    }
    $delay=Copy-P1CoffFixturePatch $base 368 ([BitConverter]::GetBytes([uint32]4096))
    $delay=Copy-P1CoffFixturePatch $delay 372 ([BitConverter]::GetBytes([uint32]32))
    Test-P1PeFixtureRejected $delay 'IMAGE_DIRECTORY_PROFILE' '97edb277465e5b1f7de7614d64fed0bb24c770091b14f7c10c27c57054af8681'
    $badUac=New-P1PeFixture ($xml.Replace('asInvoker','requireAdministrator'))
    Test-P1PeFixtureRejected $badUac 'IMAGE_MANIFEST_UAC' '4a6bf9dafe8895b60b58754759de97d323a49c0619c6ef82f4495af48dcc55da'
    Require ($rows.Count+2-eq15 -and $script:manifestKnown-eq2 -and (Test-P1ManifestSlotIdle)) 'IMAGE_KAT_ROSTER'
    Write-Host 'FLITZ_P1_LINK_PE_SYNTHETIC positives=1 refused=15 imports=2 manifest=1 native=NO raw=NO'
}


function Resolve-P1LinkTraceRole([string]$token,[string[]]$objects,[string[]]$libraries,[bool]$allowMember,[bool]$fullOnly){
    Require (-not[string]::IsNullOrEmpty($token) -and $token.Length-le1024) 'LINK_TRACE_TOKEN'
    [string[]]$roles=$objects+$libraries
    $match=-1;$count=0;$caseOnly=0
    for($i=0;$i-lt$roles.Length;$i++){
        $full=$roles[$i]
        $leaf=$full.Substring($full.LastIndexOf('\')+1)
        $stems=[string[]]@($full)
        if(-not$fullOnly){$stems=[string[]]@($full,$leaf)}
        foreach($stem in $stems){
            if($token-ceq$stem){$match=$i;$count+=1;continue}
            if([string]::Equals($token,$stem,[StringComparison]::OrdinalIgnoreCase)){$caseOnly+=1;continue}
            # A legal absolute held path can contain '(x86)'. Only an
            # already known exact library stem followed by '(' introduces
            # a member suffix; never split at the first '(' in a path.
            if($allowMember -and $i-ge2){
                $prefix=$stem+'('
                if($token.StartsWith($prefix,[StringComparison]::Ordinal)){
                    Require ($token.EndsWith(')',[StringComparison]::Ordinal) -and $token.Length-gt($prefix.Length+1)) 'LINK_TRACE_MEMBER'
                    $member=$token.Substring($prefix.Length,$token.Length-$prefix.Length-1)
                    Require ($member-cmatch'\A[A-Za-z0-9_.$@-]{1,256}\z') 'LINK_TRACE_MEMBER'
                    $match=$i;$count+=1
                }elseif($token.StartsWith($prefix,[StringComparison]::OrdinalIgnoreCase)){$caseOnly+=1}
            }
        }
    }
    Require ($count-eq1 -and $caseOnly-eq0) 'LINK_TRACE_ROLE'
    return $match
}
function Get-P1LinkTrace([string]$text,[string[]]$objects,[string[]]$libraries){
    Require ($null-ne$text -and $text.Length-ge1 -and $text.Length-le1048576 -and
             $objects.Count-eq2 -and $libraries.Count-eq7) 'LINK_TRACE_EXTENT'
    # The raw trace stays in the already captured parent owner, never output.
    # Exact same-spelling fixed paths only, no alternate/casefold resolution.
    [int[]]$searched=[int[]]::new(7);[int[]]$loaded=[int[]]::new(7);[int[]]$referenced=[int[]]::new(9)
    $found=0;$starts=0;$finishes=0;$inside=$false;$lineCount=0;$class='ENTRY'
    try{
        $lines=$text.Split([char]10)
        Require ($lines.Length-le8192) 'LINK_TRACE_LINES'
        for($ordinal=0;$ordinal-lt$lines.Length;$ordinal++){
            $lineCount+=1;$class='OTHER';$line=$lines[$ordinal]
            if($line.EndsWith([string][char]13,[StringComparison]::Ordinal)){$line=$line.Substring(0,$line.Length-1)}
            Require ($line.Length-le2048) 'LINK_TRACE_LINE_EXTENT'
            foreach($ch in $line.ToCharArray()){Require ([int]$ch-ge32 -and [int]$ch-le126) 'LINK_TRACE_TEXT'}
            $line=$line.Trim([char]32)
            if($line.Length-eq0){continue}
            if($line-ceq'Searching libraries'){
                $class='START';Require (-not$inside -and $starts-lt16) 'LINK_TRACE_PHASE';$inside=$true;$starts+=1
            }elseif($line-ceq'Finished searching libraries'){
                $class='FINISH';Require $inside 'LINK_TRACE_PHASE';$inside=$false;$finishes+=1
            }elseif($line.StartsWith('Searching ',[StringComparison]::Ordinal)){
                $class='SEARCH';Require ($inside -and $line.EndsWith(':',[StringComparison]::Ordinal)) 'LINK_TRACE_PHASE'
                $role=Resolve-P1LinkTraceRole ($line.Substring(10,$line.Length-11)) $objects $libraries $false $true
                Require ($role-ge2 -and $role-lt9) 'LINK_TRACE_SEARCH'
                $searched[$role-2]=$searched[$role-2]+1
            }elseif($line.StartsWith('Found ',[StringComparison]::Ordinal)){
                $class='FOUND';Require ($inside -and $line.Substring(6)-cmatch'\A[!-~]{1,512}\z') 'LINK_TRACE_FOUND';$found+=1
            }elseif($line.StartsWith('Referenced in ',[StringComparison]::Ordinal)){
                $class='REFERENCE';Require $inside 'LINK_TRACE_PHASE'
                $role=Resolve-P1LinkTraceRole ($line.Substring(14)) $objects $libraries $true $false
                $referenced[$role]=$referenced[$role]+1
            }elseif($line.StartsWith('Loaded ',[StringComparison]::Ordinal)){
                $class='LOAD';Require $inside 'LINK_TRACE_PHASE'
                $role=Resolve-P1LinkTraceRole ($line.Substring(7)) $objects $libraries $true $false
                Require ($role-ge2 -and $role-lt9) 'LINK_TRACE_LOAD';$loaded[$role-2]=$loaded[$role-2]+1
            }else{throw 'LINK_TRACE_CLASS'}
        }
        $searchTotal=0;foreach($n in $searched){$searchTotal+=$n}
        Require (-not$inside -and $starts-ge1 -and $starts-eq$finishes -and $searchTotal-ge1) 'LINK_TRACE_ROSTER'
    }catch{
        $reason=$_.Exception.Message
        if($reason-cnotin@('LINK_TRACE_EXTENT','LINK_TRACE_LINES','LINK_TRACE_LINE_EXTENT','LINK_TRACE_TEXT','LINK_TRACE_PHASE','LINK_TRACE_ROLE','LINK_TRACE_MEMBER','LINK_TRACE_SEARCH','LINK_TRACE_TOKEN','LINK_TRACE_FOUND','LINK_TRACE_LOAD','LINK_TRACE_CLASS','LINK_TRACE_ROSTER')){$reason='LINK_TRACE_UNKNOWN'}
        # Closed synthetic/direct caller may capture this typed marker without
        # ever forwarding untrusted text, paths or symbol strings.
        throw ('LINK_TRACE_REFUSED:'+ $reason + ':' + $class + ':' + [string]$lineCount)
    }
    return [pscustomobject]@{lines=$lineCount;phases=$starts;found=$found;searched=$searched;referenced=$referenced;loaded=$loaded;raw=$false;memberProvenance='UNASSESSED';descendantContainment='UNASSESSED'}
}
function Test-P1LinkTraceKat{
    $obj=[string[]]@('D:\Fixture\output\cli.obj','D:\Fixture\output\core.obj')
    $lib=[string[]]@('C:\Invented Program Files (x86)\um\Kernel32.lib','C:\Invented Program Files (x86)\um\Advapi32.lib','C:\Invented SDK\vc\oldnames.lib','C:\Invented SDK\vc\msvcrt.lib','C:\Invented SDK\vc\msvcprt.lib','C:\Invented SDK\vc\vcruntime.lib','C:\Invented Program Files (x86)\ucrt\ucrt.lib')
    $valid=(@('Searching libraries',('  Searching '+$lib[0]+':'),'  Found invented_symbol','    Referenced in cli.obj','    Loaded Kernel32.lib(example.obj)',('  Searching '+$lib[0]+':'),('  Searching '+$lib[3]+':'),'Finished searching libraries','')-join([char]10))
    $fullMember=$valid.Replace('Kernel32.lib(example.obj)',($lib[0]+'(example.obj)'))
    foreach($positive in @($valid,$fullMember)){
        $r=Get-P1LinkTrace $positive $obj $lib
        Require ($r.lines-eq9 -and $r.phases-eq1 -and $r.found-eq1 -and ($r.searched-join',')-ceq'2,0,0,1,0,0,0' -and
                 ($r.loaded-join',')-ceq'1,0,0,0,0,0,0' -and ($r.referenced-join',')-ceq'1,0,0,0,0,0,0,0,0') 'LINK_TRACE_KAT'
    }
    $cases=@(
        [pscustomobject]@{text=$valid.Replace($lib[0],'C:\Outside\Kernel32.lib');reason='LINK_TRACE_ROLE';class='SEARCH';line=2}
        [pscustomobject]@{text=$valid.Replace($lib[0],$lib[0].ToLowerInvariant());reason='LINK_TRACE_ROLE';class='SEARCH';line=2}
        [pscustomobject]@{text=$valid.Replace('example.obj','..\example.obj');reason='LINK_TRACE_MEMBER';class='LOAD';line=5}
        [pscustomobject]@{text=$valid.Replace('Kernel32.lib(example.obj)','cli.obj');reason='LINK_TRACE_LOAD';class='LOAD';line=5}
        [pscustomobject]@{text=$valid.Replace('Found invented_symbol','Unknown private line');reason='LINK_TRACE_CLASS';class='OTHER';line=3}
        [pscustomobject]@{text=$valid.Replace('Finished searching libraries','');reason='LINK_TRACE_ROSTER';class='OTHER';line=9}
        [pscustomobject]@{text=$valid.Replace('Searching libraries','Finished searching libraries');reason='LINK_TRACE_PHASE';class='FINISH';line=1}
        [pscustomobject]@{text=$valid.Replace('Referenced in cli.obj','Referenced in foreign.obj');reason='LINK_TRACE_ROLE';class='REFERENCE';line=4}
        [pscustomobject]@{text=$fullMember.Replace('example.obj)','example.obj');reason='LINK_TRACE_MEMBER';class='LOAD';line=5}
        [pscustomobject]@{text=$fullMember.Replace(($lib[0]+'(example.obj)'),'C:\Invented Program Files (x86)\outside\Kernel32.lib(example.obj)');reason='LINK_TRACE_ROLE';class='LOAD';line=5}
    )
    Require ($cases.Count-eq10) 'LINK_TRACE_KAT'
    foreach($case in $cases){
        $reject=$false
        try{$null=Get-P1LinkTrace $case.text $obj $lib}
        catch{
            Require ($_.Exception.Message-ceq('LINK_TRACE_REFUSED:'+$case.reason+':'+$case.class+':'+[string]$case.line)) 'LINK_TRACE_KAT'
            $reject=$true
        }
        Require $reject 'LINK_TRACE_KAT'
    }
    Write-Host 'FLITZ_P1_LINK_TRACE_SYNTHETIC positives=2 refused=10 exact_stock_paths=YES parenthesized_sdk=YES member_provenance=UNASSESSED raw=NO process=NO'
}

function Require-Source-Event{
    $parent=$env:FLITZ_P1_LINK_PARENT
    Require ($env:GITHUB_EVENT_NAME-ceq'push' -and $env:GITHUB_REPOSITORY-ceq'strmt7/FlitzFS' -and $env:GITHUB_REF-ceq'refs/heads/main' -and $env:GITHUB_SHA-cmatch'\A[0-9a-f]{40}\z' -and $env:GITHUB_SHA-cne('0'*40) -and $parent-cmatch'\A[0-9a-f]{40}\z' -and $parent-cne('0'*40) -and $env:GITHUB_SHA-cne$parent) 'EVENT_ENV'
    # Parent and path-trigger inclusion are separately gated in the trusted workflow.
    # The publishing controller separately verifies its exact one-path commit; this actor does not observe it.
    # Exact selected bytes and held stock; no separately observed native tree.
    Require ([string]::IsNullOrEmpty($env:GH_TOKEN) -and [string]::IsNullOrEmpty($env:GITHUB_TOKEN)) 'TOKEN_ENV'
    Require ($env:ImageOS-ceq'win25-vs2026' -and $env:ImageVersion-ceq'20261213.340.1' -and [Environment]::OSVersion.Version.Build-eq26100 -and [Environment]::Is64BitProcess -and [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture-eq[Runtime.InteropServices.Architecture]::X64 -and $PSVersionTable.PSEdition-ceq'Core' -and $ExecutionContext.SessionState.LanguageMode-eq'FullLanguage' -and (Path-Equal $PSHOME 'C:\Program Files\PowerShell\7')) 'HOST_PROFILE'
}
try{
    Require-Source-Event
    Test-CompileVectorKat
    Test-DependencyAliasDiagnosticKat
    Test-StockDependencyRepeatKat
    Test-P1AuxStateKat
    Test-OrdinalDependencyLiterals
    $archiveKatResult=@(Test-ArchiveLayoutKat)
    Require ($archiveKatResult.Count-eq1 -and $archiveKatResult[0]-is[string] -and
             $archiveKatResult[0]-ceq'FLITZ_P1_LINK_STOCK_ARCHIVE_SYNTHETIC positives=4 refused=16 layout_only=YES file_io=NO process=NO') 'ARCHIVE_KAT'
    Write-Host $archiveKatResult[0]
    Test-NumberFaultKat
    Test-PadClassKat
    Test-UcrtMember4PadKat
    Test-UcrtPadShadowKat
    Test-UcrtMeasuredVectorKat
    Test-MeasuredArchiveJoinKat
    Test-P1CoffDirectiveKat
    Test-P1CoffOtherInfoKat
    Test-P1MeasuredCliInfoKat
    Test-P1MeasuredCoreInfoKat
    Test-P1CoffPrelinkShadowKat
    Test-P1CoffShadowCandidatesKat
    Test-P1MeasuredOwnDirectiveKat
    Test-P1CorrectedGeometryKat
    Test-FixedLinkVectorKat
    Test-P1LinkTraceKat
    Test-P1LinkedImageKat
    # Genuine exact same-image R6 metadata-only receipt; revalidate each
    # actual fixed path on its retained owner before either compiler; no linker invocation.
    $mdPins=@(
        [pscustomobject]@{role='MSVCRT';bytes=8163522L;sha='e61d5927b64d5448675b403b3cb43c33ae737237408cc18a8944da3d27b8acdb'}
        [pscustomobject]@{role='MSVCPRT';bytes=6280454L;sha='33036728ad5962dad8e28737d7c813790e760c17058765c9ac83bc9ed6a09793'}
        [pscustomobject]@{role='VCRUNTIME';bytes=269956L;sha='54707f836c459a6bab635ca0f91f46f25bab88559b40c6d69ed36c7a1563481b'}
        [pscustomobject]@{role='UCRT';bytes=285588L;sha='7ef4eac926bf597d2f243f16cdfed7e0db22cb3ca34a1d7e088a84c994a03d66'}
    )
    $mdNames=@('MSVCRT','MSVCPRT','VCRUNTIME','UCRT')
    Require ($mdPins.Count-eq4) 'MD_STOCK_UNQUALIFIED'
    for($i=0;$i-lt4;$i++){
        Require ($mdPins[$i].role-ceq$mdNames[$i] -and $mdPins[$i].bytes-gt0 -and $mdPins[$i].bytes-le16777216L -and
                 $mdPins[$i].sha-cmatch'\A[0-9a-f]{64}\z') 'MD_STOCK_UNQUALIFIED'
    }
    $script:phase='SOURCE';$workspace=Fixed-LexicalPath $env:GITHUB_WORKSPACE
    Require-FixedNtfs $workspace;Require-FixedNtfs 'C:\'
    $sourceSpecs=@(
        @('src\clean_file_core.cpp',1057L,'1e837785296378a35e92f86f35d24890ef6f3a033fe0f5f208ef041c009db96c'),
        @('src\clean_file_core.hpp',1398L,'2878eb8730e6ebc666c2ce5c8d722cf26597e0d119773ab64e1d2271c004849d'),
        @('src\clean_generation.hpp',19670L,'5be41c2d3a12b5da87502998be1091bfc99a6d90b0e157696467e2df0da120b6'),
        @('src\clean_generation_recovery.hpp',8254L,'07e6e4fdc789732be66930cb22de979fd30a4e2acf37938e9c2a8fa42e0e728d'),
        @('clean_product\windows_file_cli.cpp',42843L,'d8fe86baa54758ef9700127e8396d1b9687769ce25a685dbe1d146d28915d434'),
        @('src\framed_prefix_block_research.hpp',10403L,'e42cc1798da4b57ba661be7eaf43aa805c3cfcccec2fac1759f11d73c6a9a382')
    )
    $sources=@{}
    foreach($v in $sourceSpecs){$p=[IO.Path]::Combine($workspace,$v[0]);$sources.Add($v[0],(Open-Role ('SRC'+$sources.Count) $p 1048576 $v[1] $v[2]))}
    Require ($sources.Count-eq6) 'SOURCE_ROSTER'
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
    $fileBytes=Read-Role $fileapi 2097152
    try{$filetext=$script:utf8.GetString($fileBytes)}finally{[Array]::Clear($fileBytes,0,$fileBytes.Length);$fileBytes=$null}
    $ddkBytes=Read-Role $ddkver 2097152
    try{$ddktext=$script:utf8.GetString($ddkBytes)}finally{[Array]::Clear($ddkBytes,0,$ddkBytes.Length);$ddkBytes=$null}
    $match=[regex]::Matches($filetext,'CreateDirectory2W\s*\(([\s\S]{1,2048}?)\)\s*;')
    Require ($match.Count-eq1 -and [regex]::Matches($match[0].Groups[1].Value,',').Count-eq4 -and $match[0].Groups[1].Value-cmatch'DIRECTORY_FLAGS' -and $filetext-cmatch'NTDDI_WIN11_GE' -and $ddktext-cmatch'(?m)^\s*#\s*define\s+NTDDI_WIN11_GE\s+0x0A000010(?:\s|$)') 'SDK_DECLARATION'
    $filetext=$null;$ddktext=$null
    $vclib=Join-Path $vc 'lib\x64';$sdkLib=Join-Path $sdk 'Lib\10.0.26100.0'
    $umlib=Join-Path $sdkLib 'um\x64';$ucrtlib=Join-Path $sdkLib 'ucrt\x64'
    $linkStock=@(
        [pscustomobject]@{role='LINK';path=(Join-Path $bin 'link.exe');bytes=3592544L;sha='5aaf9365fabd86eb2a7f3fccd85c835e1453c462a93d44270058ba583414c276';cap=16777216L;kind='EXE'}
        [pscustomobject]@{role='CVTRES';path=(Join-Path $bin 'cvtres.exe');bytes=46536L;sha='3ff5863a972cfffd3761161d1ae70c2f663723e84c8c37b3a66661c765207c97';cap=1048576L;kind='EXE'}
        [pscustomobject]@{role='RC';path=(Join-Path $sdkbin 'rc.exe');bytes=55736L;sha='9e2ee68da28b3318f50a9f1008d64567a9b402bda384a007a9b71a3f16bd011b';cap=1048576L;kind='EXE'}
        [pscustomobject]@{role='MT';path=(Join-Path $sdkbin 'mt.exe');bytes=1976744L;sha='fa74dd31612c78de40169599640fb955ef9ccb9f2dfabf80f100022ff1b8bc22';cap=4194304L;kind='EXE'}
        [pscustomobject]@{role='OLDNAMES';path=(Join-Path $vclib 'oldnames.lib');bytes=150126L;sha='12d4d6b34cf13c22371ce765877fb746b545c01fff4747ea085f772cdc0ba048';cap=16777216L;kind='ARCHIVE'}
        [pscustomobject]@{role='KERNEL32_LIB';path=(Join-Path $umlib 'Kernel32.lib');bytes=311908L;sha='842f5ce7ad8cf5aab7491b791e7968d2be510ae93f4019d3311797289399d221';cap=16777216L;kind='ARCHIVE'}
        [pscustomobject]@{role='ADVAPI32_LIB';path=(Join-Path $umlib 'Advapi32.lib');bytes=178306L;sha='ecafe89a632a35b183c2129d2d8612b31a4d43a9cda78c4b2e3bc6b130ae3c6f';cap=16777216L;kind='ARCHIVE'}
        [pscustomobject]@{role='MSVCRT';path=(Join-Path $vclib 'msvcrt.lib');bytes=$mdPins[0].bytes;sha=$mdPins[0].sha;cap=16777216L;kind='ARCHIVE'}
        [pscustomobject]@{role='MSVCPRT';path=(Join-Path $vclib 'msvcprt.lib');bytes=$mdPins[1].bytes;sha=$mdPins[1].sha;cap=16777216L;kind='ARCHIVE'}
        [pscustomobject]@{role='VCRUNTIME';path=(Join-Path $vclib 'vcruntime.lib');bytes=$mdPins[2].bytes;sha=$mdPins[2].sha;cap=16777216L;kind='ARCHIVE'}
        [pscustomobject]@{role='UCRT';path=(Join-Path $ucrtlib 'ucrt.lib');bytes=$mdPins[3].bytes;sha=$mdPins[3].sha;cap=16777216L;kind='ARCHIVE'}
    )
    $linkStockNames=@('LINK','CVTRES','RC','MT','OLDNAMES','KERNEL32_LIB','ADVAPI32_LIB','MSVCRT','MSVCPRT','VCRUNTIME','UCRT')
    Require ($linkStock.Count-eq11 -and $script:held.Count-eq18) 'LINK_STOCK_ROSTER'
    $archiveLayouts=[Collections.Generic.List[object]]::new(7)
    $expectedArchives=New-MeasuredArchiveRows
    $archiveOrdinals=@(6,7,8,11,12,13,14)
    $ucrtPath=Join-Path $ucrtlib 'ucrt.lib'
    $ucrtMeasured=$false
    for($i=0;$i-lt11;$i++){
        $v=$linkStock[$i];Require ($v.role-ceq$linkStockNames[$i] -and $script:buildWatch.ElapsedMilliseconds-lt180000) 'LINK_STOCK_ROSTER'
        $linkedRole=Open-Role $v.role $v.path $v.cap $v.bytes $v.sha
        $stocks.Add($v.role,$linkedRole)
        if($v.kind-ceq'EXE'){Pe-X64 $linkedRole 'EXE'}
        else{
            Require ($v.kind-ceq'ARCHIVE' -and $i-ge4 -and $i-le10 -and
                     $linkedRole.role-ceq$v.role -and $linkedRole.path-ceq$v.path -and
                     $linkedRole.mark.bytes-eq$v.bytes -and $linkedRole.sha-ceq$v.sha -and
                     $v.cap-eq16777216L) 'LINK_STOCK_ROSTER'
            $archiveIndex=$i-4
            Require ($script:archiveRows-eq$archiveIndex -and $archiveLayouts.Count-eq$archiveIndex) 'ARCHIVE_RECEIPT'
            $metadataOrdinal=$archiveOrdinals[$archiveIndex]
            $ucrtScope=($i-eq10 -and $metadataOrdinal-eq14 -and $v.role-ceq'UCRT' -and
                $linkedRole.role-ceq'UCRT' -and $v.path-ceq$ucrtPath -and $linkedRole.path-ceq$ucrtPath -and
                $v.bytes-eq285588L -and $v.sha-ceq'7ef4eac926bf597d2f243f16cdfed7e0db22cb3ca34a1d7e088a84c994a03d66' -and
                $env:ImageOS-ceq'win25-vs2026' -and $env:ImageVersion-ceq'20261213.340.1')
            Require ($ucrtScope-eq($i-eq10)) 'LINK_STOCK_ROSTER'
            if($ucrtScope){
                $layout=Read-UcrtPadShadow $linkedRole.stream $linkedRole.mark.bytes 65536 $true
                Require-UcrtMeasuredVector $layout
                Require (-not$ucrtMeasured) 'ARCHIVE_UCRT_MEASURED_PROFILE'
                $ucrtMeasured=$true
            }else{
                $layout=Read-ArchiveLayout $linkedRole.stream $linkedRole.mark.bytes 65536 $metadataOrdinal $false
                Require ($layout-is[pscustomobject] -and $layout.ucrtMember4Nul-is[bool] -and -not$layout.ucrtMember4Nul) 'ARCHIVE_RECEIPT'
            }
            Require-MeasuredArchiveRow $v.role $metadataOrdinal $layout ($expectedArchives[$archiveIndex])
            Require ($layout.metadataBytes-ge188 -and $layout.metadataBytes-le3997704L -and
                     $script:archiveHeaderBytes-le(27983928L-$layout.metadataBytes)) 'ARCHIVE_RECEIPT'
            $script:archiveRows+=1;$script:archiveHeaderBytes+=$layout.metadataBytes
            $archiveLayouts.Add([pscustomobject]@{role=$v.role;members=$layout.members;objects=$layout.objects;longnames=$layout.longnames;longReferences=$layout.longReferences;pads=$layout.pads;metadataBytes=$layout.metadataBytes})
        }
    }
    Require ($script:held.Count-eq29 -and $stocks.Count-eq21 -and $script:archiveRows-eq7 -and
             $archiveLayouts.Count-eq7 -and $script:archiveHeaderBytes-eq417411L -and $ucrtMeasured) 'LINK_STOCK_ROSTER'
    $chains=[Collections.Generic.List[object]]::new()
    foreach($p in (@($bin,$sdkbin,'C:\Windows\System32','C:\Windows',$vclib,$umlib,$ucrtlib)+$stockRoots)){$chains.Add((Dir-Chain $p))}
    foreach($chain in $chains){Repeat-Chains $chain}
    Repeat-Roles
    Require ($script:hashes-eq62 -and $script:firstBytes-eq71285737L -and $script:hashBytes-eq142675524L -and
             $script:archiveRows-eq7 -and $script:archiveHeaderBytes-eq417411L -and $ucrtMeasured -and
             $script:directCount-eq0 -and -not$script:unknownDirect) 'LINK_STOCK_ROSTER'
    Write-Host ('FLITZ_P1_LINK_STOCK_ADMITTED state=PASS source_roles=6 stock_roles=23 held=29 hashes=62 first_bytes=71285737 weighted_bytes=142675524 archive_rows=7 archive_metadata_bytes='+$script:archiveHeaderBytes+' ucrt_measured_vector=1 stock_retire=PENDING physical_identity=UNASSESSED raw=NO')
    $script:phase='PRIVATE';$temp=Fixed-LexicalPath $env:RUNNER_TEMP
    Require-FixedNtfs $temp
    $null=Dir-Chain $temp
    Require ($env:GITHUB_RUN_ID-cmatch'\A[0-9]{1,20}\z' -and $env:GITHUB_RUN_ATTEMPT-cmatch'\A[0-9]{1,4}\z') 'PRIVATE_EVENT_ID'
    $root=Join-Path $temp ('flitz-p1-prelink-diagnostic-'+$env:GITHUB_RUN_ID+'-'+$env:GITHUB_RUN_ATTEMPT)
    Require (-not ([IO.File]::Exists($root) -or [IO.Directory]::Exists($root))) 'PRIVATE_EXISTS'
    $null=New-Item -ItemType Directory -Path $root
    $out=Join-Path $root 'output';$scratch=Join-Path $root 'scratch'
    $null=New-Item -ItemType Directory -Path $out;$null=New-Item -ItemType Directory -Path $scratch
    $null=Dir-Chain $out;$null=Dir-Chain $scratch
    Check-OutputRoster $out -1
    $variables=@{SystemRoot='C:\Windows';WINDIR='C:\Windows';SystemDrive='C:';PATH=($bin+';'+$sdkbin+';C:\Windows\System32;C:\Windows');TEMP=$scratch;TMP=$scratch;VSLANG='1033'}
    $prefix=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    $script:compileIncludes=[string[]]($stockRoots+@((Join-Path $workspace 'src')))
    $tu=[string[]]@($sources['clean_product\windows_file_cli.cpp'].path,$sources['src\clean_file_core.cpp'].path)
    $script:compileTuPaths=$tu
    $labels=@('cli','core');$script:vectors=@()
    $script:compileObjects=[string[]]@((Join-Path $out 'cli.obj'),(Join-Path $out 'core.obj'))
    $script:compileDependencies=[string[]]@((Join-Path $out 'cli.json'),(Join-Path $out 'core.json'))
    foreach($i in 0,1){
        $argv=[Collections.Generic.List[string]]::new(25)
        foreach($flag in $prefix){$argv.Add($flag)}
        foreach($include in $script:compileIncludes){$argv.Add(('/I'+$include))}
        $argv.Add(('/Fo'+$script:compileObjects[$i]))
        $argv.Add('/sourceDependencies')
        $argv.Add($script:compileDependencies[$i])
        $argv.Add($script:compileTuPaths[$i])
        $vector=$argv.ToArray()
        Require (Test-FixedCompileVector $vector $script:compileIncludes ($script:compileObjects[$i]) ($script:compileDependencies[$i]) ($script:compileTuPaths[$i])) 'DIRECT_FIXED_VECTOR_SHAPE'
        $script:vectors+=,$vector
    }
    Require ($script:vectors.Count-eq2) 'DIRECT_ARGC'
    $results=[Collections.Generic.List[object]]::new()
    $objectOwners=[Collections.Generic.List[object]]::new(2)
    foreach($i in 0,1){
        $script:phase='COMPILE';$script:ordinal=$i
        Require-FixedNtfs $workspace;Require-FixedNtfs 'C:\';Require-FixedNtfs $root
        Repeat-Roles;foreach($chain in $chains){Repeat-Chains $chain}
        $result=Invoke-Fixed $stocks.CL.path $script:vectors[$i] $root $variables 120000
        if($result.code-ne0 -or $result.errBytes-ne0){
            $diag=[regex]::Matches(($result.stdout+"`n"+$result.stderr),'(?im)\b(?:fatal error|error|warning)\s+([CD][0-9]{4})(?::|\s)')
            $typed=@($diag | Select-Object -First 8 | ForEach-Object {$_.Groups[1].Value})
            Write-Host ('FLITZ_P1_COMPILE_DIAGNOSTIC ordinal='+$i+' matches='+$diag.Count+' codes='+($typed -join ','))
        }
        Require ($result.code-eq0 -and $result.knownClose -and $result.errBytes-eq0) 'COMPILE_RESULT'
        Require ($result.stdout.Trim()-ceq[IO.Path]::GetFileName($tu[$i])) 'COMPILE_DIAGNOSTIC'
        $script:phase='OUTPUT'
        $obj=Open-Role ('OBJ'+$i) (Join-Path $out ($labels[$i]+'.obj')) 16777216L
        $objectOwners.Add($obj)
        $dep=Open-Role ('DEP'+$i) (Join-Path $out ($labels[$i]+'.json')) 2097152L
        $own=@($sources['src\clean_file_core.hpp'].path,$sources['src\clean_generation.hpp'].path,$sources['src\framed_prefix_block_research.hpp'].path)
        if($i-eq0){$own+=@($sources['src\clean_generation_recovery.hpp'].path)}
        $observed=Check-Dependencies $dep $tu[$i] $own $stockRoots
        $sections=Check-Coff $obj
        $results.Add([pscustomobject]@{ordinal=$i;natural=$true;rc=0;directKnown=$true;objectBytes=$obj.mark.bytes;objectSHA256=$obj.sha;sections=$sections;projectIncludes=$observed.project;stockIncludes=$observed.stock;allIncludes=$observed.total;rawIncludes=$observed.raw;stockRepeated=$observed.stockRepeat;stockRepeatsByRoot=$observed.repeatByRoot})
        Repeat-Roles;foreach($chain in $chains){Repeat-Chains $chain}
        Check-OutputRoster $out $i
        Write-Host ('FLITZ_P1_LINK_COMPILE_PHASE state=PASS ordinal='+$i+' natural=1 rc=0 known_close=1 object_bytes='+$obj.mark.bytes+' object_sha256='+$obj.sha+' sections='+$sections+' raw_includes='+$observed.raw+' distinct_includes='+$observed.total+' project='+$observed.project+' stock_unique='+$observed.stock+' stock_repeat='+$observed.stockRepeat+' raw=NO')
    }
    Require ($objectOwners.Count-eq2 -and $script:directCount-eq2 -and $script:held.Count-eq33) 'LINK_PRE_OBJECTS'
    $script:phase='PRELINK'
    $summaries=[Collections.Generic.List[object]]::new(2)
    $corrected=[Collections.Generic.List[object]]::new(2);$correctedPair=$null
    # Reference sizes from the separately observed corrected compile-only job.
    # Equality flags are diagnostics, never admission or historical digest pins.
    [long[]]$referenceExtents=@(642214L,309027L)
    [int[]]$referenceSections=@(1890,1151)
    # Reserve both fresh owned exact byte arrays before the first Read-Role.
    # Keep the same two array hashes and same held-digest calls as the prior
    # actual shadow and corrected prelink gate; no link while arrays are held.
    $script:prelinkRaw=[object[]]::new(2);[long]$prelinkBytes=0;$raw=$null
    try{
        for($i=0;$i-lt2;$i++){
            $obj=$objectOwners[$i]
            Require ($obj.role-ceq('OBJ'+$i) -and $null-ne$obj.stream -and $obj.path-ceq$script:compileObjects[$i] -and
                     $results[$i].ordinal-eq$i -and $results[$i].natural -and $results[$i].rc-eq0 -and $results[$i].directKnown -and
                     $results[$i].objectBytes-eq$obj.mark.bytes -and $results[$i].objectSHA256-ceq$obj.sha) 'LINK_PRE_OBJECTS'
            $script:prelinkRaw[$i]=Read-Role $obj 16777216L
            if($script:prelinkRaw[$i]-isnot[byte[]] -or
               ($i-eq1 -and [object]::ReferenceEquals($script:prelinkRaw[0],$script:prelinkRaw[1]))){
                $script:auxClosed=$false
                throw 'COFF_SHADOW_OWNER'
            }
            Require ($script:prelinkRaw[$i].Length-eq$obj.mark.bytes -and
                     $prelinkBytes-le(33554432L-$script:prelinkRaw[$i].Length)) 'LINK_PRE_OBJECTS'
            $prelinkBytes+=$script:prelinkRaw[$i].Length
        }
        # Pure diagnostics only. A malformed/incomplete shadow is recorded;
        # every result remains HOLD, including a complete two-object census.
        $shadowComplete=$true
        for($i=0;$i-lt2;$i++){
            try{
                $shadow=Get-P1CoffPrelinkShadow $script:prelinkRaw[$i] $i
                Require ($shadow.sections-eq$results[$i].sections) 'COFF_SHADOW_SHAPE'
                Write-P1CoffPrelinkShadow $shadow $i
                $summaries.Add([pscustomobject]@{objectOrdinal=$i;objectBytes=$objectOwners[$i].mark.bytes;sections=$shadow.sections;
                    referenceExtentMatch=($objectOwners[$i].mark.bytes-eq$referenceExtents[$i]);referenceSectionMatch=($shadow.sections-eq$referenceSections[$i]);
                    info=$shadow.infoRows.Count;directiveBytes=$shadow.directives.directiveBytes;tokens=$shadow.directives.tokens;
                    mismatches=$shadow.directives.mismatchRows.Count;distinctMismatchKeys=$shadow.directives.distinctMismatchKeys;
                    libraryClasses=$shadow.directives.libClasses;otherOptions=$shadow.directives.otherOptions})
            }catch{
                $shadowComplete=$false;$shadowReason=$_.Exception.Message
                if($shadowReason-cnotin@('COFF_SHADOW_SHAPE','COFF_SHADOW_INFO_CAP','COFF_HEADER','COFF_SECTION_COUNT','COFF_SECTION_TABLE',
                    'COFF_SYMBOL_EXTENT','COFF_RAW_EXTENT','COFF_DIRECTIVE_DUPLICATE','COFF_DIRECTIVE_SHAPE','COFF_DIRECTIVE_RELOC',
                    'COFF_DIRECTIVE_MISSING','COFF_DIRECTIVE_SYMBOL_JOIN','COFF_DIRECTIVE_OVERLAP','COFF_INFO_DIAG_SHAPE',
                    'DIRECTIVE_TEXT','DIRECTIVE_TOKEN_EXTENT','DIRECTIVE_TOKEN_COUNT','DIRECTIVE_GRAMMAR','MISMATCH_GRAMMAR')){$shadowReason='MANAGED_UNKNOWN'}
                try{Write-Host ('FLITZ_P1_COFF_SHADOW_HOLD object='+$i+' reason='+$shadowReason+' acceptance=NO raw=NO')}catch{}
            }
        }
        Require ($shadowComplete -and $summaries.Count-eq2 -and
                 $summaries[0].objectOrdinal-eq0 -and $summaries[1].objectOrdinal-eq1) 'COFF_SHADOW_INCOMPLETE'
        # Exact same held arrays already joined by length and repeated SHA.
        # Only both complete corrected own-role profiles and exact pair,
        # followed by known scratch retirement and held repeat, can reach LINK.
        for($i=0;$i-lt2;$i++){
            $script:ordinal=$i
            try{
                $g=Get-P1CorrectedOwnCoffGate $script:prelinkRaw[$i] $i $true
                Require ($g.role-eq$i -and $g.extent-eq$objectOwners[$i].mark.bytes -and
                         $g.sections-eq$results[$i].sections -and $g.infoCount-eq1) 'CORRECTED_COFF_JOIN'
                $corrected.Add($g)
                Write-Host ('FLITZ_P1_CORRECTED_COFF_OWN_GATE object='+$i+' '+($g|ConvertTo-Json -Depth 5 -Compress)+' acceptance=NO raw=NO')
            }catch{
                $r=$_.Exception.Message
                if($r-cnotin@('CORRECTED_COFF_JOIN','CORRECTED_COFF_EXTENT','COFF_HEADER','COFF_SECTION_COUNT',
                    'CORRECTED_COFF_SYMBOL','CORRECTED_COFF_STRING','CORRECTED_COFF_RANGE','COFF_RAW_EXTENT',
                    'CORRECTED_COFF_RELOCATION','CORRECTED_COFF_LINE','COFF_DIRECTIVE_SHAPE','COFF_OTHER_INFO',
                    'CORRECTED_COFF_INFO','CORRECTED_COFF_OVERLAP','CORRECTED_COFF_CONSERVATION','MEASURED_DIRECTIVE_JOIN',
                    'MEASURED_DIRECTIVE_EXTENT','MEASURED_DIRECTIVE_TEXT','MEASURED_DIRECTIVE_TOKEN_EXTENT',
                    'MEASURED_DIRECTIVE_TOKEN_COUNT','MEASURED_DIRECTIVE_GRAMMAR','MEASURED_DIRECTIVE_MISMATCH',
                    'MEASURED_DIRECTIVE_ALTERNATE','MEASURED_DIRECTIVE_LIBRARY','MEASURED_DIRECTIVE_CONSERVATION',
                    'STATIC_RUNTIME')){$r='MANAGED_UNKNOWN'}
                Write-Host ('FLITZ_P1_CORRECTED_COFF_OWN_GATE_HOLD object='+$i+' reason='+$r+' acceptance=NO raw=NO')
                throw $r
            }
        }
        Require ($corrected.Count-eq2) 'CORRECTED_COFF_JOIN'
        $correctedPair=Join-P1MeasuredOwnDirectiveSummaries $corrected[0] $corrected[1]
        Require ($correctedPair.measuredOwnDirective-eq1 -and ($correctedPair.libraries-join',')-ceq'0,0,2,2,2,0,0' -and
                 ($correctedPair.mismatches-join',')-ceq'2,2,2,2,2,2,2') 'CORRECTED_COFF_JOIN'
    }finally{
        $raw=$null
        if($script:auxClosed){
            for($i=1;$i-ge0;$i--){
                if($null-ne$script:prelinkRaw[$i]){
                    # Fence the entire retained graph on an unexpected clear
                    # failure; never retry the attempted array or continue.
                    $script:auxClosed=$false
                    [Array]::Clear($script:prelinkRaw[$i],0,$script:prelinkRaw[$i].Length);$script:prelinkRaw[$i]=$null
                    $script:auxClosed=$true
                }
            }
        }
    }
    Require ($script:auxClosed -and $null-eq$script:correctedDirectiveBytes -and
             $null-eq$script:prelinkRaw[0] -and $null-eq$script:prelinkRaw[1] -and
             $corrected.Count-eq2 -and $null-ne$correctedPair -and $script:directCount-eq2 -and
             $script:directSlots[0].knownClose -and $script:directSlots[1].knownClose) 'AUXILIARY_RETIRE'
    $script:linkObjects=[string[]]@($objectOwners[0].path,$objectOwners[1].path)
    $script:linkLibraries=[string[]]@($stocks.KERNEL32_LIB.path,$stocks.ADVAPI32_LIB.path,$stocks.OLDNAMES.path,$stocks.MSVCRT.path,$stocks.MSVCPRT.path,$stocks.VCRUNTIME.path,$stocks.UCRT.path)
    $script:linkRoots=[string[]]@($vclib,$umlib,$ucrtlib)
    $script:linkImage=Join-Path $out 'flitz.exe'
    Require (-not([IO.File]::Exists($script:linkImage) -or [IO.Directory]::Exists($script:linkImage))) 'LINK_IMAGE_EXISTS'
    $linkVector=New-FixedLinkVector $script:linkObjects $script:linkLibraries $script:linkRoots $script:linkImage
    $script:vectors+=,$linkVector
    Require ($script:vectors.Count-eq3) 'DIRECT_ARGC'
    Write-Host ('FLITZ_P1_LINK_PRELINK_OBJECTS state=PASS objects=2 cli_sections='+$corrected[0].sections+' core_sections='+$corrected[1].sections+' cli_directive_bytes='+$corrected[0].directiveBytes+' core_directive_bytes='+$corrected[1].directiveBytes+' default_role_counts='+($correctedPair.libraries-join',')+' mismatch_counts='+($correctedPair.mismatches-join',')+' alternate_count='+$correctedPair.alternates+' profile=CORRECTED_OWN_GEOMETRY_EXACT raw=NO')
    Require-FixedNtfs $workspace;Require-FixedNtfs 'C:\';Require-FixedNtfs $root
    Check-OutputRoster $out 1;Repeat-Roles;foreach($chain in $chains){Repeat-Chains $chain}
    $script:phase='LINK';$script:ordinal=2
    $linkResult=Invoke-Fixed $stocks.LINK.path $linkVector $root $variables 120000
    if($linkResult.code-ne0 -or $linkResult.errBytes-ne0){
        $diag=[regex]::Matches(($linkResult.stdout+[char]10+$linkResult.stderr),'(?im)\b(?:fatal error|error|warning)\s+(LNK[0-9]{4})(?::|\s)')
        $typed=@($diag | Select-Object -First 8 | ForEach-Object {$_.Groups[1].Value})
        Write-Host ('FLITZ_P1_LINK_DIAGNOSTIC matches='+$diag.Count+' codes='+($typed-join','))
    }
    Require ($linkResult.code-eq0 -and $linkResult.knownClose -and $linkResult.errBytes-eq0) 'LINK_RESULT'
    Write-Host ('FLITZ_P1_LINK_DIRECT state=PASS ordinal=2 natural=1 rc=0 known_close=1 dual_eof=1 stdout_bytes='+$linkResult.outBytes+' stderr_bytes='+$linkResult.errBytes+' raw=NO candidate_run=NO')
    $script:phase='LINK_OUTPUT'
    $image=Open-Role 'IMAGE' $script:linkImage 16777216L
    Check-OutputRoster $out 2
    # Exact same one-open/two-read-hash/array-hash schedule as Read-Role,
    # but retain the newly generated image array before any read touches it.
    Require ($image.role-ceq'IMAGE' -and $null-ne$image.stream -and $image.mark.bytes-gt0L -and
             $image.mark.bytes-le16777216L -and $script:auxClosed -and $null-eq$script:linkImageRaw -and
             -not$script:linkImageRawKnown) 'READ_ROLE_CAP'
    Require ((Held-Digest $image)-ceq$image.sha) 'READ_REPEAT'
    $script:auxClosed=$false
    $script:linkImageRaw=[byte[]]::new([int]$image.mark.bytes)
    Require ($script:linkImageRaw-is[byte[]] -and $script:linkImageRaw.Length-eq$image.mark.bytes) 'READ_ROLE_PIN'
    $image.stream.Position=0;$image.stream.ReadExactly($script:linkImageRaw,0,$script:linkImageRaw.Length)
    Require ($image.stream.ReadByte()-eq-1 -and $script:arrayHashes-lt$script:modeProfile.arrayHashes -and
             $script:arrayBytes-le($script:modeProfile.arrayCap-$script:linkImageRaw.Length)) 'READ_ROLE_PIN'
    $script:arrayHashes+=1;$script:arrayBytes+=$script:linkImageRaw.Length
    Require ((Sha $script:linkImageRaw)-ceq$image.sha) 'READ_ROLE_PIN'
    $script:auxClosed=$true
    try{
        Require ((Held-Digest $image)-ceq$image.sha) 'READ_REPEAT'
        $peResult=Get-P1LinkedImageSummary $script:linkImageRaw
        $peSymbols=Get-P1HeldImageSymbolMetadata $script:linkImageRaw $peResult
    }finally{
        # Unknown read/hash/parser retirement keeps the held image and array.
        # Only a known graph may clear the raw array once, with sticky failure.
        if($script:auxClosed){
            $script:auxClosed=$false
            [Array]::Clear($script:linkImageRaw,0,$script:linkImageRaw.Length);$script:linkImageRaw=$null
            $script:linkImageRawKnown=$true;$script:auxClosed=$true
        }
    }
    Require ($script:auxClosed -and $script:linkImageRawKnown -and $null-eq$script:linkImageRaw) 'AUXILIARY_RETIRE'
    Write-Host ('FLITZ_P1_LINK_PE_METADATA state=PASS image_bytes='+$image.mark.bytes+' image_sha256='+$image.sha+' sections='+$peResult.sections+' import_rows='+$peResult.imports.rows+' import_class_counts='+($peResult.imports.classCounts-join',')+' manifest_bytes='+$peResult.manifest.manifestBytes+' as_invoker=1 ui_access=0 loader=UNASSESSED raw=NO native=NO')
    Write-Host ('FLITZ_P1_LINK_PE_SYMBOL_METADATA state=PASS modules='+$peSymbols.modules+' entries='+$peSymbols.entries+' named='+$peSymbols.named+' ordinal='+$peSymbols.ordinal+' canonical_bytes='+$peSymbols.canonicalBytes+' canonical_sha256='+$peSymbols.canonicalSHA256+' export_availability=UNASSESSED loader=UNASSESSED raw=NO native=NO')
    $script:phase='LINK_TRACE'
    try{$trace=Get-P1LinkTrace $linkResult.stdout $script:linkObjects $script:linkLibraries}
    catch{
        $message=$_.Exception.Message
        $typed=[regex]::Match($message,'\ALINK_TRACE_REFUSED:(LINK_TRACE_[A-Z_]{1,24}):(ENTRY|OTHER|START|FINISH|SEARCH|FOUND|REFERENCE|LOAD):([0-9]{1,4})\z')
        if($typed.Success){Write-Host ('FLITZ_P1_LINK_TRACE_HOLD reason='+$typed.Groups[1].Value+' class='+$typed.Groups[2].Value+' line='+$typed.Groups[3].Value+' raw=NO')}
        else{Write-Host 'FLITZ_P1_LINK_TRACE_HOLD reason=UNASSESSED class=ENTRY line=0 raw=NO'}
        throw 'LINK_TRACE_GATE'
    }
    $linkResult.stdout=$null;$linkResult.stderr=$null
    Repeat-Roles;foreach($chain in $chains){Repeat-Chains $chain}
    Check-OutputRoster $out 2
    $script:phase='RETIRE';Repeat-Roles
    Require-FixedNtfs $workspace;Require-FixedNtfs 'C:\';Require-FixedNtfs $root
    Require ($script:held.Count-eq34 -and $script:owned.Count-eq34 -and $script:hashes-eq304 -and $script:arrayHashes-eq7 -and
             $script:firstBytes-le$script:modeProfile.firstCap -and $script:hashBytes-le$script:modeProfile.weightedCap -and
             $script:arrayBytes-le$script:modeProfile.arrayCap -and ($script:hashBytes+$script:arrayBytes)-le$script:modeProfile.roleDigestSumCap -and
             $script:buildWatch.ElapsedMilliseconds-lt420000) 'EXACT_HELD_SCHEDULE'
    Require (Close-FixedCfapiHeld) 'HELD_RETIRE'
    Require ($results.Count-eq2 -and $summaries.Count-eq2 -and $corrected.Count-eq2 -and $null-ne$correctedPair -and $script:directCount-eq3 -and $script:directSlots.Count-eq3 -and
             $script:auxJsonKnown-eq42 -and $script:auxEnumKnown-eq6 -and $script:auxClosed -and $null-eq$script:correctedDirectiveBytes -and
             $script:linkImageRawKnown -and $null-eq$script:linkImageRaw -and (Get-P1AuxSlotState)-ceq'IDLE' -and
             $script:digestKnown-eq304 -and (Test-P1DigestSlotIdle) -and
             $script:manifestKnown-eq3 -and (Test-P1ManifestSlotIdle) -and
             $script:directSlots[0].knownClose -and $script:directSlots[1].knownClose -and $script:directSlots[2].knownClose -and
             $script:closed -and $script:namedMarksRepeated -and $script:archiveRows-eq7 -and
             $archiveLayouts.Count-eq7 -and $script:archiveHeaderBytes-eq417411L -and $ucrtMeasured) 'COMPLETE'
    $sdkObserved=@([ordered]@{role='FILEAPI';bytes=$fileapi.mark.bytes;sha256=$fileapi.sha},[ordered]@{role='SDKDDKVER';bytes=$ddkver.mark.bytes;sha256=$ddkver.sha})
    # Exact retained stock input identities only, not a component/redistribution grant or notice binding.
    $sdkNoticeInputs=@(
        [ordered]@{role='SDK_LICENSE';bytes=$stocks.SDK_LICENSE.mark.bytes;sha256=$stocks.SDK_LICENSE.sha;rights='UNASSESSED';binding='UNASSESSED'}
        [ordered]@{role='SDK_NOTICES';bytes=$stocks.SDK_NOTICES.mark.bytes;sha256=$stocks.SDK_NOTICES.sha;rights='UNASSESSED';binding='UNASSESSED'}
    )
    $receipt=[ordered]@{state='PASS';profile='P1_CORRECTED_COMPILE_LINK_ONLY_MD';sourceRoles=6;exactStock=23;auxJsonKnown=42;auxEnumKnown=6;auxOwnerIdle=$true;sdkDeclaration=$sdkObserved;sdkNoticeInputs=$sdkNoticeInputs;productNoticeBinding='UNASSESSED';runtimeFramework='UNASSESSED';commercialRights='UNASSESSED';heldRoles=34;heldDigestCalls=304;arrayHashes=7;firstBytes=$script:firstBytes;weightedHeldBytes=$script:hashBytes;arrayHashBytes=$script:arrayBytes;archiveRows=7;archiveMetadataBytes=$script:archiveHeaderBytes;archiveLayouts=$archiveLayouts;archiveProfile='EXACT_R6_LAYOUT_ONLY';ucrtMeasuredVectorSha256='5ecd47ce312e5944086d023d8912992f9e3aa558642915cb485e864bcc1ffe60';compile=2;compileResults=$results;shadowComplete=$true;shadowSummaries=$summaries;correctedGateComplete=$true;correctedGateSummaries=$corrected;correctedPair=$correctedPair;directiveScratchBytes=413;directiveScratchKnown=$true;acceptance=$false;link=$true;linkNatural=$true;linkRc=0;linkKnownClose=$true;imageBytes=$image.mark.bytes;imageSHA256=$image.sha;imageArrayKnown=$true;digestOwnersKnown=304;manifestOwnersKnown=3;manifestOwnerIdle=$true;pe=$peResult;symbolMetadata=$peSymbols;trace=$trace;knownClose=$true;localNtfsObserved=$true;fileIdentity='UNASSESSED';stockLoaderClosure='UNASSESSED';tree='UNASSESSED';descendantContainment='UNASSESSED';candidateRun=$false;native=$false;store=$false;install=$false;package=$false}
    Write-Host ('FLITZ_P1_CORRECTED_COMPILE_LINK_ONLY_RECEIPT '+($receipt|ConvertTo-Json -Depth 8 -Compress))
    return [int]0
}catch{
    if(-not $script:closeAttempted){try{$null=Close-FixedCfapiHeld}catch{}}
    $reason=$_.Exception.Message
    if($reason-cnotin@('SYMBOL_BOUND_DESCRIPTOR','SYMBOL_BOUND_DIRECTORY','SYMBOL_EMPTY_MODULE','SYMBOL_IAT_DIRECTORY','SYMBOL_IAT_MISMATCH','SYMBOL_LOOKUP_MISSING','SYMBOL_MODULE_SET','SYMBOL_NAME_ALIAS','SYMBOL_NAME_BOUNDS','SYMBOL_NAME_RVA','SYMBOL_NAME_TEXT','SYMBOL_ORDINAL_BITS','SYMBOL_ORDINAL_ZERO','SYMBOL_TARGET_DUPLICATE','SYMBOL_THUNK_ALIAS','SYMBOL_THUNK_ALIGNMENT','SYMBOL_THUNK_BOUNDS','SYMBOL_THUNK_CAP','SYMBOL_ENTRY','SYMBOL_TOTAL','SYMBOL_WIRE_CAP','SYMBOL_RESULT','ARCHIVE_EOF','ARCHIVE_EXTENT','ARCHIVE_HEADER_END','ARCHIVE_HEADER_EXTENT','ARCHIVE_KAT','ARCHIVE_KAT_ADMITTED','ARCHIVE_KAT_OWNER','ARCHIVE_KAT_SHAPE','ARCHIVE_LINKER_ORDER','ARCHIVE_LONG_ORDER','ARCHIVE_LONG_REFERENCE','ARCHIVE_MAGIC','ARCHIVE_MEMBER_EXTENT','ARCHIVE_MEMBER_NAME','ARCHIVE_NAME','ARCHIVE_NUMBER','ARCHIVE_NUMBER_SHAPE','ARCHIVE_OBJECT_EXTENT','ARCHIVE_PAD','ARCHIVE_PROFILE_JOIN','ARCHIVE_RECEIPT','ARCHIVE_ROSTER','ARCHIVE_SHADOW_VECTOR','ARCHIVE_UCRT_MEASURED_PROFILE','AUXILIARY_RETIRE','AUX_OWNER_KAT','COFF_DIRECTIVE_DUPLICATE','COFF_DIRECTIVE_MISSING','COFF_DIRECTIVE_OVERLAP','COFF_DIRECTIVE_RELOC','COFF_DIRECTIVE_SHAPE','COFF_DIRECTIVE_SYMBOL_JOIN','COFF_EXTENT','COFF_HEADER','COFF_INFO_DIAG_KAT','COFF_INFO_DIAG_SHAPE','COFF_KAT_ADMITTED','COFF_KAT_GEOMETRY','COFF_KAT_REASON','COFF_KAT_RESULT','COFF_KAT_ROSTER','COFF_KAT_WIRE','COFF_MEASURED_CLI_KAT','COFF_MEASURED_CLI_OVERLAP','COFF_OTHER_INFO','COFF_PAIR_MSC_CONFLICT','COFF_PAIR_SHAPE','COFF_RAW_EXTENT','COFF_REPEAT','COFF_SECTION_COUNT','COFF_SECTION_TABLE','COFF_SHADOW_INCOMPLETE','COFF_SHADOW_INFO_CAP','COFF_SHADOW_KAT','COFF_SHADOW_OWNER','COFF_SHADOW_SHAPE','COFF_SYMBOL_EXTENT','CORRECTED_COFF_JOIN','CORRECTED_COFF_EXTENT','CORRECTED_COFF_SYMBOL','CORRECTED_COFF_STRING','CORRECTED_COFF_RANGE','CORRECTED_COFF_RELOCATION','CORRECTED_COFF_LINE','CORRECTED_COFF_INFO','CORRECTED_COFF_OVERLAP','CORRECTED_COFF_CONSERVATION','CORRECTED_COFF_KAT','MEASURED_DIRECTIVE_JOIN','MEASURED_DIRECTIVE_EXTENT','MEASURED_DIRECTIVE_TEXT','MEASURED_DIRECTIVE_TOKEN_EXTENT','MEASURED_DIRECTIVE_TOKEN_COUNT','MEASURED_DIRECTIVE_GRAMMAR','MEASURED_DIRECTIVE_MISMATCH','MEASURED_DIRECTIVE_ALTERNATE','MEASURED_DIRECTIVE_LIBRARY','MEASURED_DIRECTIVE_CONSERVATION','MEASURED_DIRECTIVE_PAIR','COMPILE_DIAGNOSTIC','COMPILE_RESULT','COMPLETE','DEFAULTLIB_GRAMMAR','DEFAULTLIB_ROLE','DEPS_ALIAS','DEPS_ALIAS_DIAGNOSTIC_KAT','DEPS_COUNT','DEPS_EXTERNAL_MODULE','DEPS_KEYS','DEPS_MODULE','DEPS_OBJECT','DEPS_ORDINAL_KAT','DEPS_OUTSIDE','DEPS_PROJECT_DUP','DEPS_PROJECT_ROSTER','DEPS_REPEAT_CONSERVATION','DEPS_REPEAT_KAT','DEPS_REPEAT_SHAPE','DEPS_SOURCE','DEPS_STRING','DEPS_VERSION','DIRECTIVE_CONSERVATION','DIRECTIVE_EXTENT','DIRECTIVE_GRAMMAR','DIRECTIVE_ROLE','DIRECTIVE_TEXT','DIRECTIVE_TOKEN_COUNT','DIRECTIVE_TOKEN_EXTENT','DIRECTORY_CAP','DIRECTORY_FLAGS','DIRECTORY_ORDER','DIRECTORY_REPEAT','DIRECTORY_ROOT','DIRECT_AGGREGATE','DIRECT_ARGC','DIRECT_BUFFER_GEOMETRY','DIRECT_DEADLINE','DIRECT_FIXED_MARK','DIRECT_FIXED_ROLE','DIRECT_FIXED_VECTOR','DIRECT_FIXED_VECTOR_SHAPE','DIRECT_LINK_VECTOR_KAT','DIRECT_LINK_VECTOR_SHAPE','DIRECT_LIST_SHAPE','DIRECT_OUTPUT_CAP','DIRECT_OWNER_RETIRE','DIRECT_POSITIVE_READ','DIRECT_READ','DIRECT_READER_OWNERS','DIRECT_RETIRE','DIRECT_SCOPE','DIRECT_START','DIRECT_STREAM_BORROWS','DIRECT_VECTOR_KAT','DYNAMIC_RUNTIME','EVENT_ENV','EXACT_HELD_SCHEDULE','FINAL_NAMED_MARK','HASH_CAP','HELD_CLOSE_RETRY','HELD_EOF','HELD_GEOMETRY','HELD_OWNER_MISSING','HELD_REPEAT_MARK','HELD_RETIRE','HOST_PROFILE','IMAGE_DIRECTORY_PAIR','IMAGE_DIRECTORY_PROFILE','IMAGE_EXTENT','IMAGE_IMPORT_ALIAS','IMAGE_IMPORT_CORE','IMAGE_IMPORT_DESCRIPTOR','IMAGE_IMPORT_NAME','IMAGE_IMPORT_ROLE','IMAGE_IMPORT_ROSTER','IMAGE_IMPORT_TERMINATOR','IMAGE_KAT_ADMITTED','IMAGE_KAT_GEOMETRY','IMAGE_KAT_REASON','IMAGE_KAT_RESULT','IMAGE_KAT_ROSTER','IMAGE_KAT_WIRE','IMAGE_MANIFEST_DATA','IMAGE_MANIFEST_LANGUAGE','IMAGE_MANIFEST_NAME','IMAGE_MANIFEST_TEXT','IMAGE_MANIFEST_TYPE','IMAGE_MANIFEST_UAC','IMAGE_MANIFEST_XML','IMAGE_MZ','IMAGE_OPTIONAL_EXTENT','IMAGE_OPTIONAL_PROFILE','IMAGE_PE_KIND','IMAGE_PE_OFFSET','IMAGE_PE_X64','IMAGE_RESOURCE_DIRECTORY','IMAGE_RESOURCE_ID','IMAGE_RESOURCE_ROSTER','IMAGE_RVA_ALIAS','IMAGE_RVA_EXTENT','IMAGE_RVA_RAW','IMAGE_RVA_SECTION','IMAGE_SECTION_ALIAS','IMAGE_SECTION_RAW','IMAGE_SECTION_VIRTUAL','ITERATOR_RUNTIME','LINK_IMAGE_EXISTS','LINK_OUTPUT','LINK_PRE_OBJECTS','LINK_PROFILE_DEADLINE','LINK_RESULT','LINK_STOCK_ROSTER','LINK_TRACE','LINK_TRACE_CLASS','LINK_TRACE_EXTENT','LINK_TRACE_FOUND','LINK_TRACE_GATE','LINK_TRACE_KAT','LINK_TRACE_LINES','LINK_TRACE_LINE_EXTENT','LINK_TRACE_LOAD','LINK_TRACE_MEMBER','LINK_TRACE_PHASE','LINK_TRACE_ROLE','LINK_TRACE_ROSTER','LINK_TRACE_SEARCH','LINK_TRACE_TEXT','LINK_TRACE_TOKEN','LINK_TRACE_UNKNOWN','LOCAL_NTFS','MANAGED_UNKNOWN','MD_STOCK_UNQUALIFIED','MISMATCH_GRAMMAR','MISMATCH_ROLE','MSC_VERSION_CONFLICT','MSC_VERSION_SHAPE','MSVCRT_REQUIRED','OUTPUT_ENUM_CAP','OUTPUT_ENUM_OWNER','OUTPUT_ORDINAL','OUTPUT_PARENT','OUTPUT_ROSTER','PATH_CLASS','PATH_COMPONENT','PATH_DOS_DEVICE','PATH_LEXICAL','PATH_NAME','PE_EXTENT','PE_KIND','PE_MZ','PE_OFFSET','PRIVATE_EVENT_ID','PRIVATE_EXISTS','READ_REPEAT','READ_ROLE_CAP','READ_ROLE_PIN','ROLE_AGGREGATE','ROLE_CAP','ROLE_EXTENT','ROLE_PARENT','ROLE_PIN','ROLE_PREOPEN_MARK','ROLE_REPEAT','SDK_DECLARATION','SDK_LICENSE','SDK_NOTICES','SOURCE_ROSTER','STATIC_RUNTIME','STOCK_DEADLINE','TOKEN_ENV')){$reason='MANAGED_UNKNOWN'}
    Write-Host ('FLITZ_P1_LINK_ONLY_HOLD reason='+$reason+' phase='+$script:phase+' direct='+$script:directCount+' held='+$script:held.Count+' directUnknown='+[int]$script:unknownDirect+' closeKnown='+[int]$script:closed)
    if($script:closed -and -not$script:unknownDirect -and $script:openKnown -and $script:auxClosed -and $script:localRetired -and $script:eventClose){return [int]78}
    return [int]79
}

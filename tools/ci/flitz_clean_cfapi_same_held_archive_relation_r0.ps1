# Original private same-held CFAPI object/archive target-subset qualification; exact two /c only, no LINK, product, callback, sync root or data action.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$script:utf8=[Text.UTF8Encoding]::new($false,$true)
function Require([bool]$good,[string]$reason){if(-not $good){throw $reason}}
function Sha([byte[]]$bytes){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()}
# Original pure first-error projection. No file, process, stock, or path authority.
# The caller separately owns the exact compiler stdout/stderr and the fixed role map.
# Each stream is ordered alone; there is no cross-stream chronology claim.
function New-P1CfapiFirstErrorReceipt([string]$state,[string]$code='NONE',
    [string]$role='NONE',[int]$line=0,[int]$column=0,[string]$symbol='NONE'){
    [pscustomobject]@{state=$state;code=$code;role=$role;line=$line;column=$column;symbol=$symbol}
}
function Get-P1CfapiFirstErrorProjection([object]$body,[object]$roleMap,[int]$cap){
    $ordinal=[StringComparison]::Ordinal
    $roles=@('CFAPI_HEADER','NTSTATUS_HEADER','WINDOWS_HEADER','ACLAPI_HEADER','FILEAPI_HEADER',
        'SDKDDKVER_HEADER','PROJECT_TU','PROJECT_CALLBACK','PROJECT_OWNERS','PROJECT_FIXTURE',
        'PROJECT_EMIT_BRIDGE','PROJECT_EMIT','PROJECT_RANGE','PROJECT_LEDGER','PROJECT_GENERATION',
        'PROJECT_RECOVERY','PROJECT_PREFIX','WINTERNL_HEADER')
    if($body -isnot [string] -or $cap -notin @(1048576,65536) -or $body.Length -gt $cap -or
       $body.IndexOf([char]0) -ge 0){
        return (New-P1CfapiFirstErrorReceipt 'BOUNDED_HOLD')
    }
    if($roleMap -isnot [array] -or $roleMap.Count -ne $roles.Count){
        return (New-P1CfapiFirstErrorReceipt 'ROLE_MAP_HOLD')
    }
    $names=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $paths=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach($row in $roleMap){
        if($null -eq $row -or $row -isnot [pscustomobject] -or
           @($row.PSObject.Properties).Count -ne 2 -or
           $row.PSObject.Properties['role'] -isnot [Management.Automation.PSNoteProperty] -or
           $row.PSObject.Properties['path'] -isnot [Management.Automation.PSNoteProperty] -or
           -not [string]::Equals($row.PSObject.Properties['role'].Name,'role',$ordinal) -or
           -not [string]::Equals($row.PSObject.Properties['path'].Name,'path',$ordinal) -or
           $row.role -isnot [string] -or $row.path -isnot [string]){
            return (New-P1CfapiFirstErrorReceipt 'ROLE_MAP_HOLD')
        }
        $known=$false
        foreach($role in $roles){if([string]::Equals($role,$row.role,$ordinal)){$known=$true;break}}
        if(-not $known -or -not $names.Add($row.role) -or
           $row.path.Length -lt 4 -or $row.path.Length -gt 240 -or
           $row.path -cnotmatch '\A[A-Za-z]:\\(?:[A-Za-z0-9._+() -]+\\)*[A-Za-z0-9._+() -]+\z' -or
           -not $paths.Add($row.path)){
            return (New-P1CfapiFirstErrorReceipt 'ROLE_MAP_HOLD')
        }
    }
    $timeout=[TimeSpan]::FromMilliseconds(100)
    $recognize=[regex]::new('\b(?:fatal error|error)\s+([CD][0-9]{4})(?::|\s)',
        ([Text.RegularExpressions.RegexOptions]::CultureInvariant -bor
         [Text.RegularExpressions.RegexOptions]::IgnoreCase),$timeout)
    $suffix=[regex]::new('\A\((?<line>[1-9][0-9]{0,5})(?:,(?<column>[1-9][0-9]{0,5}))?\): (?:fatal error|error) (?<code>[CD][0-9]{4}):(?: (?<detail>[^\r\n]*))?\z',
        [Text.RegularExpressions.RegexOptions]::CultureInvariant,$timeout)
    $start=0;$lines=0
    try{
        while($start -lt $body.Length){
            if($lines -ge 8192){return (New-P1CfapiFirstErrorReceipt 'BOUNDED_HOLD')}
            $end=$body.IndexOf([char]10,$start)
            if($end -lt 0){$end=$body.Length}
            $size=$end-$start
            if($size -gt 4097){return (New-P1CfapiFirstErrorReceipt 'BOUNDED_HOLD')}
            if($size -gt 0 -and $end -lt $body.Length -and $body[$end-1] -eq [char]13){$size--}
            if($size -gt 4096){return (New-P1CfapiFirstErrorReceipt 'BOUNDED_HOLD')}
            $text=$body.Substring($start,$size)
            if($text.IndexOf([char]13) -ge 0){return (New-P1CfapiFirstErrorReceipt 'BOUNDED_HOLD')}
            $lines++;$start=$end+1
            $match=$recognize.Match($text)
            if(-not $match.Success){continue}
            # Never skip the first recognized error to find a later favorable one.
            $observed=$match.Groups[1].Value
            $code='OTHER'
            foreach($known in @('C3646','C4430','C2039','C2065','C1083')){
                if([string]::Equals($observed,$known,$ordinal)){$code=$known;break}
            }
            foreach($row in $roleMap){
                $prefix=$row.path+'('
                if(-not $text.StartsWith($prefix,$ordinal)){continue}
                $parsed=$suffix.Match($text.Substring($row.path.Length))
                if(-not $parsed.Success -or -not [string]::Equals($parsed.Groups['code'].Value,$observed,$ordinal)){
                    return (New-P1CfapiFirstErrorReceipt 'UNLOCATED' $code)
                }
                $line=[int]$parsed.Groups['line'].Value
                $column=0
                if($parsed.Groups['column'].Success){$column=[int]$parsed.Groups['column'].Value}
                $detail=$parsed.Groups['detail'].Value
                $symbol='OTHER'
                if($code -ceq 'C3646'){
                    if([string]::Equals($detail,"'CompletionStatus': unknown override specifier",$ordinal)){
                        $symbol='COMPLETION_STATUS'
                    }elseif([string]::Equals($detail,"'NTSTATUS': unknown override specifier",$ordinal)){
                        $symbol='NTSTATUS'
                    }
                }elseif($code -ceq 'C4430' -and [string]::Equals($detail,
                    'missing type specifier - int assumed. Note: C++ does not support default-int',$ordinal)){
                    $symbol='MISSING_TYPE'
                }elseif($code -ceq 'C2039' -and $detail.StartsWith("'CompletionStatus': is not a member of ",$ordinal)){
                    $symbol='COMPLETION_STATUS'
                }elseif($code -ceq 'C2065' -and [string]::Equals($detail,"'NTSTATUS': undeclared identifier",$ordinal)){
                    $symbol='NTSTATUS'
                }
                return (New-P1CfapiFirstErrorReceipt 'LOCATED' $code $row.role $line $column $symbol)
            }
            return (New-P1CfapiFirstErrorReceipt 'UNLOCATED' $code)
        }
    }catch{
        # Closed output only; no exception text, compiler message, raw path or body.
        return (New-P1CfapiFirstErrorReceipt 'CLASSIFIER_HOLD')
    }
    return (New-P1CfapiFirstErrorReceipt 'NONE')
}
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
$script:modeProfile=[pscustomobject]@{finalHeld=32;hashes=231;firstCap=88617291L;weightedCap=616388732L}
$script:openKnown=$true;$script:auxClosed=$true;$script:localRetired=$true;$script:eventClose=$true
$script:anchorOwner=[pscustomobject]@{attempted=$false;stream=$null;bytes=$null;closeAttempted=$false;clearAttempted=$false;known=$false}
$script:emissionOwner=[pscustomobject]@{attempted=$false;bytes=$null;relation=$null;clearAttempted=$false;known=$false}
$script:relationOwner=[pscustomobject]@{state='EMPTY';attempted=$false;objectRecord=$null;archiveRecord=$null;bytes=$null;relation=$null;facts=$null;clearAttempted=$false;known=$false}
$script:relationPureState='EMPTY'
$script:closeAttempted=$false;$script:closed=$false;$script:namedMarksRepeated=$false
$script:hashes=0;$script:hashBytes=0L;$script:firstBytes=0L
$script:ordinal=0;$script:directCount=0;$script:directBytes=0L;$script:unknownDirect=$false
# Fixed two sequential direct custody slots and all capture state before either Start.
$script:directSlots=[Collections.Generic.List[object]]::new(2)
for($slotIndex=0;$slotIndex-lt2;$slotIndex++){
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
             (($kind-ceq'JSON' -and $bytes-is[byte[]] -and $bytes.Length-ge1 -and $bytes.Length-le2097152 -and $script:auxJsonKnown-lt42) -or
              ($kind-ceq'ENUM' -and $null-eq$bytes -and $script:auxEnumKnown-lt4))) 'AUXILIARY_RETIRE'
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
function Test-FixedCfapiR0Vector($vector,[string[]]$includes,[string]$objectPath,[string]$dependencyPath,[string]$sourcePath,[int]$ordinal){
    if($ordinal-ne0 -or $null-eq$vector -or $vector.GetType()-ne[string[]] -or $vector.Count-ne27 -or
       $null-eq$includes -or $includes.Count-ne6 -or
       [string]::IsNullOrEmpty($objectPath) -or [string]::IsNullOrEmpty($dependencyPath) -or [string]::IsNullOrEmpty($sourcePath)){return $false}
    $sourceLeaf='\p1_cfapi_local_projection_r0_compile_only.cpp'
    $projectSuffix='\clean_product';$srcSuffix='\src'
    $objSuffix='\output\cfapi-clean-r0.obj';$depSuffix='\output\cfapi-clean-r0.json'
    if([string]::IsNullOrEmpty($includes[4]) -or [string]::IsNullOrEmpty($includes[5]) -or
       -not ($includes[4].EndsWith($projectSuffix,[StringComparison]::Ordinal)) -or
       -not ($includes[5].EndsWith($srcSuffix,[StringComparison]::Ordinal)) -or
       -not ([string]::Equals($sourcePath,($includes[4]+$sourceLeaf),[StringComparison]::Ordinal)) -or
       -not ($objectPath.EndsWith($objSuffix,[StringComparison]::Ordinal)) -or
       -not ($dependencyPath.EndsWith($depSuffix,[StringComparison]::Ordinal))){return $false}
    $projectRoot=$includes[4].Substring(0,$includes[4].Length-$projectSuffix.Length)
    $srcRoot=$includes[5].Substring(0,$includes[5].Length-$srcSuffix.Length)
    $objRoot=$objectPath.Substring(0,$objectPath.Length-$objSuffix.Length)
    $depRoot=$dependencyPath.Substring(0,$dependencyPath.Length-$depSuffix.Length)
    if([string]::IsNullOrEmpty($projectRoot) -or [string]::IsNullOrEmpty($objRoot) -or
       -not ([string]::Equals($projectRoot,$srcRoot,[StringComparison]::Ordinal)) -or
       -not ([string]::Equals($objRoot,$depRoot,[StringComparison]::Ordinal))){return $false}
    $flags=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    for($i=0;$i-lt16;$i++){if(-not ([string]::Equals($vector[$i],$flags[$i],[StringComparison]::Ordinal))){return $false}}
    if(-not ([string]::Equals($vector[16],'/DFLITZ_FS_CFAPI_CLEAN_R0_COMPILE_ONLY=1',[StringComparison]::Ordinal))){return $false}
    for($i=0;$i-lt6;$i++){
        if([string]::IsNullOrEmpty($includes[$i]) -or
           -not ([string]::Equals($vector[17+$i],('/I'+$includes[$i]),[StringComparison]::Ordinal))){return $false}
    }
    return ([string]::Equals($vector[23],('/Fo'+$objectPath),[StringComparison]::Ordinal) -and
            [string]::Equals($vector[24],'/sourceDependencies',[StringComparison]::Ordinal) -and
            [string]::Equals($vector[25],$dependencyPath,[StringComparison]::Ordinal) -and
            [string]::Equals($vector[26],$sourcePath,[StringComparison]::Ordinal))
}
function Test-CfapiR0VectorKat{
    # Authored inert strings only. No path, stock, process or file access.
    $inc=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\ucrt','C:\Invented SDK\shared','C:\Invented SDK\um','D:\Fixture\clean_product','D:\Fixture\src')
    $prefix=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    $macro='/DFLITZ_FS_CFAPI_CLEAN_R0_COMPILE_ONLY=1'
    $source='D:\Fixture\clean_product\p1_cfapi_local_projection_r0_compile_only.cpp'
    $obj='D:\Fixture\output\cfapi-clean-r0.obj';$dep='D:\Fixture\output\cfapi-clean-r0.json'
    $list=[Collections.Generic.List[string]]::new(27)
    foreach($f in $prefix){$list.Add($f)}
    $list.Add($macro)
    foreach($f in $inc){$list.Add(('/I'+$f))}
    $list.Add(('/Fo'+$obj));$list.Add('/sourceDependencies');$list.Add($dep);$list.Add($source)
    $good=$list.ToArray()
    Require (Test-FixedCfapiR0Vector $good $inc $obj $dep $source 0) 'DIRECT_CFAPI_R0_VECTOR_KAT'
    $bad=[Collections.Generic.List[object]]::new()
    foreach($badMacro in @($macro.ToLowerInvariant(),$macro.Replace('=1','=0'),($macro+[char]0),($macro+[char]0x00ad))){
        $wrong=$good.Clone();$wrong[16]=$badMacro;$bad.Add($wrong)
    }
    $missing=[Collections.Generic.List[string]]::new(26)
    for($n=0;$n-lt$good.Count;$n++){if($n-ne16){$missing.Add($good[$n])}}
    $bad.Add($missing.ToArray())
    foreach($pair in @(@(0,'/NOLOGO'),@(6,'/W3'),@(17,'/IC:\Wrong'),@(21,'/ID:\Other\clean_product'),
                      @(22,'/ID:\Other\src'),@(23,'/FoD:\Fixture\output\wrong.obj'),@(24,'/link'),
                      @(25,'D:\Fixture\output\wrong.json'),@(26,'D:\Fixture\clean_product\wrong.cpp'))){
        $wrong=$good.Clone();$wrong[[int]$pair[0]]=[string]$pair[1];$bad.Add($wrong)
    }
    $bad.Add([string[]]($good+@('/link')))
    $bad.Add([string[]]($good[0..25]))
    $untyped=[object[]]::new(27);[Array]::Copy($good,$untyped,27);$bad.Add($untyped)
    Require ($bad.Count-eq17) 'DIRECT_CFAPI_R0_VECTOR_KAT'
    foreach($row in $bad){Require (-not(Test-FixedCfapiR0Vector $row $inc $obj $dep $source 0)) 'DIRECT_CFAPI_R0_VECTOR_KAT'}
    $wrongSource='D:\Other\clean_product\p1_cfapi_local_projection_r0_compile_only.cpp'
    $wrong=$good.Clone();$wrong[26]=$wrongSource
    Require (-not(Test-FixedCfapiR0Vector $wrong $inc $obj $dep $wrongSource 0)) 'DIRECT_CFAPI_R0_VECTOR_KAT'
    $wrongObj='D:\Other\output\cfapi-clean-r0.obj';$wrong=$good.Clone();$wrong[23]='/Fo'+$wrongObj
    Require (-not(Test-FixedCfapiR0Vector $wrong $inc $wrongObj $dep $source 0)) 'DIRECT_CFAPI_R0_VECTOR_KAT'
    $wrongInc=$inc.Clone();$wrongInc[5]='D:\Other\src';$wrong=$good.Clone();$wrong[22]='/I'+$wrongInc[5]
    Require (-not(Test-FixedCfapiR0Vector $wrong $wrongInc $obj $dep $source 0)) 'DIRECT_CFAPI_R0_VECTOR_KAT'
    Require (-not(Test-FixedCfapiR0Vector $good $inc $obj $dep $source 1)) 'DIRECT_CFAPI_R0_VECTOR_KAT'
    Require (-not(Test-FixedCfapiR0Vector $good $inc $obj $dep $source -1)) 'DIRECT_CFAPI_R0_VECTOR_KAT'
    Write-Host 'FLITZ_P1_CFAPI_R0_ARGV_SYNTHETIC positives=1 refused=22 argc=27 exact_one_role_macro=YES exact_six_includes=YES process=NO compiler=NO candidate=NO'
}
# New second ordinal only; original one-role vector and KAT stay byte exact.
function Test-FixedCfapiR0EmittedVector($vector,[string[]]$includes,[string]$objectPath,[string]$dependencyPath,[string]$sourcePath,[int]$ordinal){
    if($ordinal-ne1 -or $null-eq$vector -or $vector.GetType()-ne[string[]] -or $vector.Count-ne28 -or
       $null-eq$includes -or $includes.Count-ne6 -or
       [string]::IsNullOrEmpty($objectPath) -or [string]::IsNullOrEmpty($dependencyPath) -or [string]::IsNullOrEmpty($sourcePath)){return $false}
    $sourceSuffix='\source\p1_cfapi_local_projection_r0_link_anchor.cpp'
    $projectSuffix='\clean_product';$srcSuffix='\src'
    $objSuffix='\output\cfapi-clean-r0-emitted.obj';$depSuffix='\output\cfapi-clean-r0-emitted.json'
    if([string]::IsNullOrEmpty($includes[4]) -or [string]::IsNullOrEmpty($includes[5]) -or
       -not($includes[4].EndsWith($projectSuffix,[StringComparison]::Ordinal)) -or
       -not($includes[5].EndsWith($srcSuffix,[StringComparison]::Ordinal)) -or
       -not($sourcePath.EndsWith($sourceSuffix,[StringComparison]::Ordinal)) -or
       -not($objectPath.EndsWith($objSuffix,[StringComparison]::Ordinal)) -or
       -not($dependencyPath.EndsWith($depSuffix,[StringComparison]::Ordinal))){return $false}
    $projectRoot=$includes[4].Substring(0,$includes[4].Length-$projectSuffix.Length)
    $srcRoot=$includes[5].Substring(0,$includes[5].Length-$srcSuffix.Length)
    $objRoot=$objectPath.Substring(0,$objectPath.Length-$objSuffix.Length)
    $depRoot=$dependencyPath.Substring(0,$dependencyPath.Length-$depSuffix.Length)
    $sourceRoot=$sourcePath.Substring(0,$sourcePath.Length-$sourceSuffix.Length)
    if([string]::IsNullOrEmpty($projectRoot) -or [string]::IsNullOrEmpty($objRoot) -or
       -not([string]::Equals($projectRoot,$srcRoot,[StringComparison]::Ordinal)) -or
       -not([string]::Equals($objRoot,$depRoot,[StringComparison]::Ordinal)) -or
       -not([string]::Equals($objRoot,$sourceRoot,[StringComparison]::Ordinal)) -or
       [string]::Equals($projectRoot,$objRoot,[StringComparison]::OrdinalIgnoreCase)){return $false}
    $flags=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    for($i=0;$i-lt16;$i++){if(-not([string]::Equals($vector[$i],$flags[$i],[StringComparison]::Ordinal))){return $false}}
    if(-not([string]::Equals($vector[16],'/DFLITZ_FS_CFAPI_CLEAN_R0_COMPILE_ONLY=1',[StringComparison]::Ordinal)) -or
       -not([string]::Equals($vector[17],'/DFLITZ_FS_CFAPI_CLEAN_R0_LINK_ANCHOR=1',[StringComparison]::Ordinal))){return $false}
    for($i=0;$i-lt6;$i++){
        if([string]::IsNullOrEmpty($includes[$i]) -or -not([string]::Equals($vector[18+$i],('/I'+$includes[$i]),[StringComparison]::Ordinal))){return $false}
    }
    return ([string]::Equals($vector[24],('/Fo'+$objectPath),[StringComparison]::Ordinal) -and
            [string]::Equals($vector[25],'/sourceDependencies',[StringComparison]::Ordinal) -and
            [string]::Equals($vector[26],$dependencyPath,[StringComparison]::Ordinal) -and
            [string]::Equals($vector[27],$sourcePath,[StringComparison]::Ordinal))
}
function Test-CfapiR0EmittedVectorKat{
    $inc=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\ucrt','C:\Invented SDK\shared','C:\Invented SDK\um','D:\Project\clean_product','D:\Project\src')
    $prefix=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    $macro='/DFLITZ_FS_CFAPI_CLEAN_R0_LINK_ANCHOR=1'
    $source='E:\Private\source\p1_cfapi_local_projection_r0_link_anchor.cpp'
    $obj='E:\Private\output\cfapi-clean-r0-emitted.obj';$dep='E:\Private\output\cfapi-clean-r0-emitted.json'
    $list=[Collections.Generic.List[string]]::new(28)
    foreach($f in $prefix){$list.Add($f)}
    $list.Add('/DFLITZ_FS_CFAPI_CLEAN_R0_COMPILE_ONLY=1');$list.Add($macro)
    foreach($f in $inc){$list.Add(('/I'+$f))}
    $list.Add(('/Fo'+$obj));$list.Add('/sourceDependencies');$list.Add($dep);$list.Add($source)
    $good=$list.ToArray()
    Require (Test-FixedCfapiR0EmittedVector $good $inc $obj $dep $source 1) 'DIRECT_CFAPI_EMITTED_VECTOR_KAT'
    $bad=[Collections.Generic.List[object]]::new()
    foreach($badMacro in @($macro.ToLowerInvariant(),$macro.Replace('=1','=0'),($macro+[char]0),($macro+[char]0x00ad))){
        $wrong=$good.Clone();$wrong[17]=$badMacro;$bad.Add($wrong)
    }
    $missing=[Collections.Generic.List[string]]::new(27)
    for($i=0;$i-lt28;$i++){if($i-ne17){$missing.Add($good[$i])}}
    $bad.Add($missing.ToArray())
    foreach($pair in @(@(0,'/NOLOGO'),@(16,'/DFLITZ_FS_CFAPI_CLEAN_R0_COMPILE_ONLY=0'),@(18,'/IC:\Wrong'),
                       @(22,'/ID:\Other\clean_product'),@(23,'/ID:\Other\src'),@(24,'/FoE:\Private\output\wrong.obj'),
                       @(25,'/link'),@(26,'E:\Private\output\wrong.json'),@(27,'E:\Private\source\wrong.cpp'))){
        $wrong=$good.Clone();$wrong[[int]$pair[0]]=[string]$pair[1];$bad.Add($wrong)
    }
    $bad.Add([string[]]($good+@('/link')))
    $untyped=[object[]]::new(28);[Array]::Copy($good,$untyped,28);$bad.Add($untyped)
    Require ($bad.Count-eq16) 'DIRECT_CFAPI_EMITTED_VECTOR_KAT'
    foreach($row in $bad){Require (-not(Test-FixedCfapiR0EmittedVector $row $inc $obj $dep $source 1)) 'DIRECT_CFAPI_EMITTED_VECTOR_KAT'}
    foreach($ordinal in @(-1,0,2)){Require (-not(Test-FixedCfapiR0EmittedVector $good $inc $obj $dep $source $ordinal)) 'DIRECT_CFAPI_EMITTED_VECTOR_KAT'}
    $wrongSource=$source.Replace('E:\Private','E:\Other');$wrong=$good.Clone();$wrong[27]=$wrongSource
    Require (-not(Test-FixedCfapiR0EmittedVector $wrong $inc $obj $dep $wrongSource 1)) 'DIRECT_CFAPI_EMITTED_VECTOR_KAT'
    $wrongDep=$dep.Replace('E:\Private','E:\Other');$wrong=$good.Clone();$wrong[26]=$wrongDep
    Require (-not(Test-FixedCfapiR0EmittedVector $wrong $inc $obj $wrongDep $source 1)) 'DIRECT_CFAPI_EMITTED_VECTOR_KAT'
    $wrongInc=$inc.Clone();$wrongInc[5]='D:\Other\src';$wrong=$good.Clone();$wrong[23]='/I'+$wrongInc[5]
    Require (-not(Test-FixedCfapiR0EmittedVector $wrong $wrongInc $obj $dep $source 1)) 'DIRECT_CFAPI_EMITTED_VECTOR_KAT'
    $wrongInc=$inc.Clone();$wrongInc[4]='E:\Private\clean_product';$wrongInc[5]='E:\Private\src';$wrong=$good.Clone()
    $wrong[22]='/I'+$wrongInc[4];$wrong[23]='/I'+$wrongInc[5]
    Require (-not(Test-FixedCfapiR0EmittedVector $wrong $wrongInc $obj $dep $source 1)) 'DIRECT_CFAPI_EMITTED_VECTOR_KAT'
    Write-Output 'FLITZ_P1_CFAPI_EMITTED_ARGV_PURE positive=1 refused=23 argc=28 old=UNCHANGED process=NO compiler=NO'
}
function Test-CfapiNewOwnerAdmission([bool]$outerKnown,[bool]$attempted,[bool]$hasStream,[bool]$hasBytes,
                                    [bool]$closeAttempted,[bool]$clearAttempted,[bool]$known){
    return ($outerKnown -and -not$attempted -and -not$hasStream -and -not$hasBytes -and
            -not$closeAttempted -and -not$clearAttempted -and -not$known)
}
function Test-CfapiNewOwnerAdmissionKat{
    [int]$positive=0;[int]$refused=0
    for($i=0;$i-lt128;$i++){
        $good=Test-CfapiNewOwnerAdmission (($i-band1)-ne0) (($i-band2)-ne0) (($i-band4)-ne0) (($i-band8)-ne0) (($i-band16)-ne0) (($i-band32)-ne0) (($i-band64)-ne0)
        Require ($good-eq($i-eq1)) 'CFAPI_EMITTED_OWNER_KAT'
        if($good){$positive++}else{$refused++}
    }
    Require ($positive-eq1 -and $refused-eq127) 'CFAPI_EMITTED_OWNER_KAT'
    Write-Output 'FLITZ_P1_CFAPI_EMITTED_OWNER_ADMISSION_PURE positive=1 refused=127 file=NO owner=NO'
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
function Get-CfapiR0OwnNames([int]$ordinal){
    Require ($ordinal-eq0) 'DEPS_CFAPI_R0_ROSTER_KAT'
    return [string[]]@(
        'clean_product\p1_cfapi_local_projection_r0_callback.hpp',
        'clean_product\p1_cfapi_local_projection_r0_fixture.hpp',
        'clean_product\p1_cfapi_local_projection_r0_owners.hpp',
        'src\clean_cfapi_emit.hpp',
        'src\clean_cfapi_emit_claim_bridge.hpp',
        'src\clean_cfapi_range_plan.hpp',
        'src\clean_cfapi_request_ledger.hpp',
        'src\clean_generation.hpp',
        'src\clean_generation_recovery.hpp',
        'src\framed_prefix_block_research.hpp'
    )
}
function Test-CfapiR0ProjectRosterKat{
    # Exact ten invented first-party roles, no provider/file access.
    $roots=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\ucrt','C:\Invented SDK\shared','C:\Invented SDK\um')
    $names=[string[]](Get-CfapiR0OwnNames 0)
    $unique=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    Require ($names.Count-eq10) 'DEPS_CFAPI_R0_ROSTER_KAT'
    $own=[string[]]@($names | ForEach-Object {'D:\Fixture\'+$_})
    for($i=0;$i-lt10;$i++){
        Require ($unique.Add($own[$i])) 'DEPS_CFAPI_R0_ROSTER_KAT'
        $shape=Get-DependencyPathClass $own[$i] $own $roots
        Require ($shape.region-ceq'PROJECT' -and $shape.ownRole-eq$i -and $shape.stockRole-eq-1) 'DEPS_CFAPI_R0_ROSTER_KAT'
    }
    $p=$own[9];$shape=Get-DependencyPathClass $p $own $roots
    $row=[pscustomobject]@{path=$p;firstRaw=0;region=$shape.region;ownRole=$shape.ownRole;stockRole=$shape.stockRole;extension=$shape.extension}
    $repeat=New-StockDependencyRepeatDecision $row $p $own $roots 2 1
    Require (-not$repeat.allowed -and $repeat.region-ceq'PROJECT' -and $repeat.ownRole-eq9) 'DEPS_CFAPI_R0_ROSTER_KAT'
    $alias=New-DependencyAliasDiagnostic ([string[]]@($p)) $p $own $roots 2 1
    Require ($alias.region-ceq'PROJECT' -and $alias.ownRole-eq9 -and $alias.first-eq0 -and $alias.current-eq1) 'DEPS_CFAPI_R0_ROSTER_KAT'
    $amb=$own.Clone();$amb[9]=$amb[0];$shape=Get-DependencyPathClass $amb[0] $amb $roots
    Require ($shape.region-ceq'AMBIGUOUS' -and $shape.ownRole-eq-1) 'DEPS_CFAPI_R0_ROSTER_KAT'
    $foreign='D:\Fixture\clean_product\p1_ready_go_parent_contract.hpp';$shape=Get-DependencyPathClass $foreign $own $roots
    Require ($shape.region-ceq'OTHER' -and $shape.ownRole-eq-1) 'DEPS_CFAPI_R0_ROSTER_KAT'
    Require (Test-DependencyOccurrenceConservation 14 14 10 2 2 12 12 12 ([int[]]@(1,1,0,0))) 'DEPS_CFAPI_R0_ROSTER_KAT'
    Require (-not(Test-DependencyOccurrenceConservation 15 15 11 2 2 13 13 13 ([int[]]@(1,1,0,0)))) 'DEPS_CFAPI_R0_ROSTER_KAT'
    $extra=[string[]]($own+@($foreign))
    $refused=0
    try{$null=Get-DependencyPathClass $p $extra $roots}catch{Require ([string]::Equals($_.Exception.Message,'DEPS_REPEAT_SHAPE',[StringComparison]::Ordinal)) 'DEPS_CFAPI_R0_ROSTER_KAT';$refused+=1}
    try{$null=New-DependencyAliasDiagnostic ([string[]]@($p)) $p $extra $roots 2 1}catch{Require ([string]::Equals($_.Exception.Message,'DEPS_ALIAS_DIAGNOSTIC_SHAPE',[StringComparison]::Ordinal)) 'DEPS_CFAPI_R0_ROSTER_KAT';$refused+=1}
    try{$null=Get-CfapiR0OwnNames 1}catch{Require ([string]::Equals($_.Exception.Message,'DEPS_CFAPI_R0_ROSTER_KAT',[StringComparison]::Ordinal)) 'DEPS_CFAPI_R0_ROSTER_KAT';$refused+=1}
    Require ($unique.Count-eq10 -and $refused-eq3) 'DEPS_CFAPI_R0_ROSTER_KAT'
    Write-Host 'FLITZ_P1_CFAPI_R0_DEPS_SYNTHETIC exact_project=10 project_positive=10 repeat_refused=1 alias_diagnostic=1 ambiguous_refused=1 foreign_role_refused=1 conservation_positive=1 cap_refused=3 ordinal_refused=1 stock_root_gate=UNCHANGED file_io=NO'
}
function Test-CfapiRequiredSdkRoster($seen,[string[]]$required,[string[]]$own,[string[]]$roots){
    if($null-eq$seen -or $seen.GetType()-ne[Collections.Generic.HashSet[string]] -or
       $null-eq$required -or $required.Count-ne7 -or $null-eq$roots -or $roots.Count-ne4){return $false}
    $expectedRoot=@(3,3,3,2,3,2,3)
    $expectedLeaf=@('Windows.h','aclapi.h','fileapi.h','sdkddkver.h','cfapi.h','ntstatus.h','winternl.h')
    $unique=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    for($i=0;$i-lt7;$i++){
        $path=$required[$i]
        $expected=$roots[$expectedRoot[$i]]+'\'+$expectedLeaf[$i]
        if([string]::IsNullOrEmpty($path) -or
           -not ([string]::Equals($path,$expected,[StringComparison]::OrdinalIgnoreCase)) -or
           -not $unique.Add($path) -or -not $seen.Contains($path)){return $false}
        $shape=Get-DependencyPathClass $path $own $roots
        if($shape.region-cne'STOCK' -or $shape.ownRole-ne-1 -or $shape.stockRole-ne$expectedRoot[$i]){return $false}
    }
    return $unique.Count-eq7
}
function Test-CfapiRequiredSdkRosterKat{
    $roots=[string[]]@('C:\Invented SDK\vc','C:\Invented SDK\ucrt','C:\Invented SDK\shared','C:\Invented SDK\um')
    $own=[string[]]@(Get-CfapiR0OwnNames 0 | ForEach-Object {'D:\Fixture\'+$_})
    $expected=[string[]]@(($roots[3]+'\Windows.h'),($roots[3]+'\aclapi.h'),($roots[3]+'\fileapi.h'),
                         ($roots[2]+'\sdkddkver.h'),($roots[3]+'\cfapi.h'),($roots[2]+'\ntstatus.h'),($roots[3]+'\winternl.h'))
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach($p in $expected){Require ($seen.Add($p)) 'DEPS_CFAPI_SDK_KAT'}
    Require (Test-CfapiRequiredSdkRoster $seen $expected $own $roots) 'DEPS_CFAPI_SDK_KAT'
    $refused=0
    foreach($p in $expected){
        Require ($seen.Remove($p) -and -not(Test-CfapiRequiredSdkRoster $seen $expected $own $roots) -and $seen.Add($p)) 'DEPS_CFAPI_SDK_KAT'
        $refused++
    }
    $wrong=$expected.Clone();$wrong[5]=$wrong[0]
    Require (-not(Test-CfapiRequiredSdkRoster $seen $wrong $own $roots)) 'DEPS_CFAPI_SDK_KAT';$refused++
    $wrong=$expected.Clone();$wrong[4]=$roots[2]+'\cfapi.h'
    Require (-not(Test-CfapiRequiredSdkRoster $seen $wrong $own $roots)) 'DEPS_CFAPI_SDK_KAT';$refused++
    $wrong=$expected.Clone();$wrong[6]=$roots[2]+'\winternl.h'
    Require (-not(Test-CfapiRequiredSdkRoster $seen $wrong $own $roots)) 'DEPS_CFAPI_SDK_KAT';$refused++
    $wrong=[string[]]($expected+@($roots[3]+'\extra.h'))
    Require (-not(Test-CfapiRequiredSdkRoster $seen $wrong $own $roots)) 'DEPS_CFAPI_SDK_KAT';$refused++
    Require ($refused-eq11) 'DEPS_CFAPI_SDK_KAT'
    Write-Host 'FLITZ_P1_CFAPI_R0_REQUIRED_SDK_SYNTHETIC positive=1 refused=11 exact_roles=7 file_io=NO'
}
# Lexical receipt from exact held SDK text only. It is not preprocessor or ABI proof.
function Test-CfapiNtstatusDeclaration([object]$typeText,[object]$cfapiText){
    if($typeText -isnot [string] -or $cfapiText -isnot [string] -or
       $typeText.Length-gt2097152 -or $cfapiText.Length-gt2097152){return $false}
    $opts=[Text.RegularExpressions.RegexOptions]::CultureInvariant -bor [Text.RegularExpressions.RegexOptions]::Multiline
    $deadline=[TimeSpan]::FromMilliseconds(100)
    $decl=[regex]::new('^[ \t]*typedef[ \t]+(?:_Return_type_success_\([ \t]*return[ \t]*>=[ \t]*0[ \t]*\)[ \t]+)?LONG[ \t]+NTSTATUS[ \t]*;[ \t]*\r?$',$opts,$deadline)
    $member=[regex]::new('\A[ \t]*NTSTATUS[ \t]+CompletionStatus[ \t]*;[ \t]*\r?\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant,$deadline)
    $lines=$cfapiText.Split([char]10)
    return ($decl.Matches($typeText).Count-eq1 -and $lines.Length-ge643 -and $member.IsMatch($lines[642]))
}
function Test-CfapiNtstatusDeclarationKat{
    $plain='typedef LONG NTSTATUS;'
    $sal='typedef _Return_type_success_(return >= 0) LONG NTSTATUS;'
    $before=[string]([char]10)*642
    $member='            NTSTATUS CompletionStatus;'
    $shape=$before+$member
    Require (Test-CfapiNtstatusDeclaration $plain $shape) 'SDK_DECLARATION'
    Require (Test-CfapiNtstatusDeclaration ($sal+[char]13+[char]10) ($shape+[char]13+[char]10)) 'SDK_DECLARATION'
    Require (-not(Test-CfapiNtstatusDeclaration 'typedef LONG OTHER;' $shape)) 'SDK_DECLARATION'
    Require (-not(Test-CfapiNtstatusDeclaration ($plain+[char]10+$sal) $shape)) 'SDK_DECLARATION'
    Require (-not(Test-CfapiNtstatusDeclaration $plain ($before+'            LONG CompletionStatus;'))) 'SDK_DECLARATION'
    Require (-not(Test-CfapiNtstatusDeclaration $plain ([string][char]10+$shape))) 'SDK_DECLARATION'
    Require (-not(Test-CfapiNtstatusDeclaration $null $shape)) 'SDK_DECLARATION'
    Require (-not(Test-CfapiNtstatusDeclaration $plain 'NTSTATUS CompletionStatus;')) 'SDK_DECLARATION'
    Write-Host 'FLITZ_P1_CFAPI_NTSTATUS_DECLARATION_SYNTHETIC positive=2 refused=6 file_io=NO effective_preprocessor=UNASSESSED'
}
function Test-CfapiFirstErrorWinternlKat{
    $names=@('CFAPI_HEADER','NTSTATUS_HEADER','WINDOWS_HEADER','ACLAPI_HEADER','FILEAPI_HEADER',
        'SDKDDKVER_HEADER','PROJECT_TU','PROJECT_CALLBACK','PROJECT_OWNERS','PROJECT_FIXTURE',
        'PROJECT_EMIT_BRIDGE','PROJECT_EMIT','PROJECT_RANGE','PROJECT_LEDGER','PROJECT_GENERATION',
        'PROJECT_RECOVERY','PROJECT_PREFIX','WINTERNL_HEADER')
    $map=@($names | ForEach-Object {[pscustomobject]@{role=$_;path=('C:\Invented SDK\'+$_+'.h')}})
    $line=$map[17].path+"(51): error C3646: 'NTSTATUS': unknown override specifier"
    $observed=Get-P1CfapiFirstErrorProjection $line $map 65536
    Require ($observed.state-ceq'LOCATED' -and $observed.role-ceq'WINTERNL_HEADER' -and
             $observed.line-eq51 -and $observed.column-eq0 -and $observed.code-ceq'C3646' -and
             $observed.symbol-ceq'NTSTATUS') 'DEPS_CFAPI_SDK_KAT'
    $missing=Get-P1CfapiFirstErrorProjection $line @($map[0..16]) 65536
    Require ($missing.state-ceq'ROLE_MAP_HOLD') 'DEPS_CFAPI_SDK_KAT'
    $duplicate=@($map[0..16])+@($map[0])
    Require ((Get-P1CfapiFirstErrorProjection $line $duplicate 65536).state-ceq'ROLE_MAP_HOLD') 'DEPS_CFAPI_SDK_KAT'
    Write-Host 'FLITZ_P1_CFAPI_FIRST_ERROR_WINTERNL_SYNTHETIC positive=1 refused=2 file_io=NO'
}
function Invoke-Fixed([string]$exe,[string[]]$arguments,[string]$cwd,[hashtable]$variables,[int]$milliseconds){
    # Fixed two sequential compile-only roles, never LINK. The exact caller vectors are joined below.
    $roleOrder=@('CL','CL')
    Require (-not $script:unknownDirect -and $script:ordinal-eq$script:directCount -and
             $script:directCount-ge0 -and $script:directCount-lt$roleOrder.Count -and
             $script:buildWatch.ElapsedMilliseconds-lt300000) 'DIRECT_SCOPE'
    $expectedRole=$roleOrder[$script:directCount]
    $expectedMs=120000
    $vectorOrdinal=$script:directCount
    $expectedArgc=if($vectorOrdinal-eq0){27}else{28}
    Require ($arguments.Count-eq$expectedArgc -and $script:vectors[$vectorOrdinal].Count-eq$expectedArgc) 'DIRECT_ARGC'
    Require ($script:directSlots.Count-eq2) 'DIRECT_SCOPE'
    if($vectorOrdinal-eq1){Require $script:directSlots[0].knownClose 'DIRECT_SCOPE'}
    $directSlot=$script:directSlots[$vectorOrdinal]
    Require ($directSlot.ordinal-eq$vectorOrdinal -and -not$directSlot.used -and $null-eq$directSlot.process -and
             $null-eq$directSlot.stdoutReader -and $null-eq$directSlot.stderrReader -and $directSlot.states.Count-eq2) 'DIRECT_SCOPE'
    $shape=if($vectorOrdinal-eq0){
        Test-FixedCfapiR0Vector $arguments $script:compileIncludes ($script:compileObjects[$vectorOrdinal]) ($script:compileDependencies[$vectorOrdinal]) ($script:compileTuPaths[$vectorOrdinal]) $vectorOrdinal
    }else{
        Test-FixedCfapiR0EmittedVector $arguments $script:compileIncludes ($script:compileObjects[$vectorOrdinal]) ($script:compileDependencies[$vectorOrdinal]) ($script:compileTuPaths[$vectorOrdinal]) $vectorOrdinal
    }
    Require $shape 'DIRECT_FIXED_VECTOR_SHAPE'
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
    $flagCount=$expectedArgc-10;$sourceIndex=$expectedArgc-1
    Write-Host ('FLITZ_P1_CFAPI_R0_ARGV_ADMITTED ordinal='+$vectorOrdinal+' managed_list='+$expectedArgc+' flags='+$flagCount+' includes=6 suffix=4 source_index='+$sourceIndex+' raw=NO os_argv=UNOBSERVED')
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
    Require ($script:directBytes -le (2228224L-$result.outBytes-$result.errBytes)) 'DIRECT_AGGREGATE'
    $script:directBytes+=$result.outBytes+$result.errBytes
    return $result
}
function Close-FixedCfapiHeld{
    Require (-not $script:closeAttempted) 'HELD_CLOSE_RETRY'
    $script:closeAttempted=$true
    if($script:unknownDirect -or -not $script:openKnown -or -not $script:auxClosed -or
       -not $script:localRetired -or -not $script:eventClose -or
       $script:relationPureState-cnotin@('EMPTY','KNOWN') -or
       $script:relationOwner.state-cnotin@('EMPTY','HELD_JOIN')){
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
    Require ($ordinal-in@(-1,0,1)) 'OUTPUT_ORDINAL'
    [string[]]$expected=@()
    if($ordinal-eq0){$expected=@('cfapi-clean-r0.json','cfapi-clean-r0.obj')}
    if($ordinal-eq1){$expected=@('cfapi-clean-r0.json','cfapi-clean-r0.obj','cfapi-clean-r0-emitted.json','cfapi-clean-r0-emitted.obj')}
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
function Check-Dependencies($role,[string]$tu,[string[]]$own,[string[]]$stockRoots,[string[]]$requiredSdk){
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
        Require (Test-CfapiRequiredSdkRoster $seen $requiredSdk $own $stockRoots) 'DEPS_CFAPI_REQUIRED_SDK'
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
function Observe-CfapiR0CompileCoff($r,[int]$sectionCount){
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
# Ordinary AMD64 COFF emission relation only. No linker admission, file or API calls.
function Add-CfapiCoffRegion([Collections.Generic.List[long]]$starts,[Collections.Generic.List[long]]$ends,[long]$start,[long]$size,[long]$minimum,[long]$extent){
    Require ($size-gt0 -and $start-ge$minimum -and $start-le$extent -and $size-le($extent-$start)) 'COFF_REGION'
    $starts.Add($start)
    $ends.Add($start+$size)
}
function Get-CfapiCoffName([byte[]]$body,[int]$offset,[long]$stringStart,[long]$stringSize,[Collections.Generic.Dictionary[long,object]]$cache,[ref]$budget){
    Require ($offset-ge0 -and $offset-le($body.Length-18)) 'COFF_NAME'
    Require ($budget.Value-ge0 -and $budget.Value-le8388608L) 'COFF_NAME_BUDGET'
    if([BitConverter]::ToUInt32($body,$offset)-eq0){
        [long]$relative=[BitConverter]::ToUInt32($body,$offset+4)
        Require ($relative-ge4 -and $relative-lt$stringSize) 'COFF_NAME'
        if($cache.ContainsKey($relative)){return $cache[$relative]}
        [int]$start=$stringStart+$relative
        [int]$end=$start
        while($end-lt($stringStart+$stringSize)){
            # Charge the next payload byte, including terminal NUL, before reading it.
            Require ($budget.Value-le(8388608L-($end-$start)-1L)) 'COFF_NAME_BUDGET'
            if($body[$end]-eq0){break}
            Require ($end-$start-lt4096 -and $body[$end]-ge32 -and $body[$end]-le126) 'COFF_NAME'
            $end++
        }
        Require ($end-gt$start -and $end-lt($stringStart+$stringSize)) 'COFF_NAME'
        $budget.Value=[long]$budget.Value+($end-$start)+1
        Require ($budget.Value-le8388608L) 'COFF_NAME_BUDGET'
        $row=[pscustomobject]@{name=[Text.Encoding]::ASCII.GetString($body,$start,$end-$start);boundary=($relative-eq4 -or $body[$start-1]-eq0)}
        $cache.Add($relative,$row)
        return $row
    }
    Require ($budget.Value-le8388600L) 'COFF_NAME_BUDGET'
    [int]$count=0
    $nul=$false
    for($i=0;$i-lt8;$i++){
        $v=$body[$offset+$i]
        if($v-eq0){$nul=$true;continue}
        Require (-not$nul -and $v-ge32 -and $v-le126) 'COFF_NAME'
        $count++
    }
    Require ($count-gt0) 'COFF_NAME'
    $budget.Value=[long]$budget.Value+8L
    Require ($budget.Value-le8388608L) 'COFF_NAME_BUDGET'
    return [pscustomobject]@{name=[Text.Encoding]::ASCII.GetString($body,$offset,$count);boundary=$true}
}
function Get-CfapiEmittedRelocationWitness([object]$raw){
    Require ($raw-is[byte[]] -and [BitConverter]::IsLittleEndian -and $raw.Length-ge60 -and $raw.Length-le16777216) 'COFF_EXTENT'
    [byte[]]$body=$raw
    [int]$sections=[BitConverter]::ToUInt16($body,2)
    Require ([BitConverter]::ToUInt16($body,0)-eq0x8664 -and $sections-ge1 -and $sections-le4096 -and
             [BitConverter]::ToUInt16($body,16)-eq0 -and [BitConverter]::ToUInt16($body,18)-eq0) 'COFF_HEADER'
    [long]$headerEnd=20L+40L*$sections
    Require ($headerEnd-le$body.Length) 'COFF_HEADER'
    [long]$symbolStart=[BitConverter]::ToUInt32($body,8)
    [long]$symbolSlots=[BitConverter]::ToUInt32($body,12)
    Require ($symbolStart-ge$headerEnd -and $symbolStart-le$body.Length -and $symbolSlots-ge1 -and $symbolSlots-le262144L -and
             18L*$symbolSlots-le($body.Length-$symbolStart)) 'COFF_SYMBOL_EXTENT'
    [long]$stringStart=$symbolStart+18L*$symbolSlots
    Require ($stringStart-le($body.Length-4L)) 'COFF_STRING_EXTENT'
    [long]$stringSize=[BitConverter]::ToUInt32($body,[int]$stringStart)
    Require ($stringSize-ge4 -and $stringSize-eq($body.Length-$stringStart)) 'COFF_STRING_EXTENT'
    $starts=[Collections.Generic.List[long]]::new(1+2*$sections)
    $ends=[Collections.Generic.List[long]]::new(1+2*$sections)
    Add-CfapiCoffRegion $starts $ends $symbolStart ($body.Length-$symbolStart) $headerEnd $body.Length
    $rawSize=[long[]]::new($sections)
    $relPtr=[long[]]::new($sections)
    $relCount=[int[]]::new($sections)
    $flags=[uint32[]]::new($sections)
    [long]$relocations=0
    for($i=0;$i-lt$sections;$i++){
        [int]$p=20+40*$i
        Require ([BitConverter]::ToUInt32($body,$p+8)-eq0 -and [BitConverter]::ToUInt32($body,$p+12)-eq0 -and
                 [BitConverter]::ToUInt32($body,$p+28)-eq0 -and
                 [BitConverter]::ToUInt16($body,$p+34)-eq0) 'COFF_SECTION'
        $rawSize[$i]=[BitConverter]::ToUInt32($body,$p+16)
        [long]$rawPtr=[BitConverter]::ToUInt32($body,$p+20)
        $relPtr[$i]=[BitConverter]::ToUInt32($body,$p+24)
        $relCount[$i]=[BitConverter]::ToUInt16($body,$p+32)
        $flags[$i]=[BitConverter]::ToUInt32($body,$p+36)
        Require (($flags[$i]-band0x01000000)-eq0) 'COFF_SECTION'
        if($rawPtr-eq0){
            Require ($rawSize[$i]-eq0 -or (($flags[$i]-band0x80)-ne0 -and $relCount[$i]-eq0)) 'COFF_SECTION'
        }else{
            Add-CfapiCoffRegion $starts $ends $rawPtr $rawSize[$i] $headerEnd $body.Length
        }
        if($relCount[$i]-eq0){
            Require ($relPtr[$i]-eq0) 'COFF_SECTION'
        }else{
            Require ($rawPtr-gt0 -and $rawSize[$i]-gt0) 'COFF_SECTION'
            Add-CfapiCoffRegion $starts $ends $relPtr[$i] (10L*$relCount[$i]) $headerEnd $body.Length
        }
        $relocations+=$relCount[$i]
        Require ($relocations-le262144L) 'COFF_RELOCATION_CAP'
    }
    [long[]]$left=$starts.ToArray()
    [long[]]$right=$ends.ToArray()
    [Array]::Sort([Array]$left,[Array]$right)
    [long]$last=$headerEnd
    for($i=0;$i-lt$left.Length;$i++){
        Require ($left[$i]-ge$last -and $right[$i]-gt$left[$i]) 'COFF_REGION'
        $last=$right[$i]
    }
    $names=@('CfConnectSyncRoot','CfDisconnectSyncRoot','CfExecute','CfGetSyncRootInfoByHandle','CfCreatePlaceholders',
             'CfDehydratePlaceholder','CfGetPlaceholderInfo','CfGetPlaceholderRangeInfo','CfGetPlatformInfo',
             'CfRegisterSyncRoot','CfUnregisterSyncRoot')
    $primary=[bool[]]::new([int]$symbolSlots)
    $target=[int[]]::new([int]$symbolSlots)
    $map=[int[]]::new(11)
    for($i=0;$i-lt$target.Length;$i++){$target[$i]=-1}
    for($i=0;$i-lt$map.Length;$i++){$map[$i]=-1}
    $cache=[Collections.Generic.Dictionary[long,object]]::new()
    [long]$budget=0
    [int]$slot=0
    [int]$primaryCount=0
    [int]$auxCount=0
    [int]$bare=0
    [int]$imported=0
    [int]$otherUndefined=0
    while($slot-lt$symbolSlots){
        [int]$p=$symbolStart+18L*$slot
        $primary[$slot]=$true
        $primaryCount++
        $row=Get-CfapiCoffName $body $p $stringStart $stringSize $cache ([ref]$budget)
        $name=$row.name
        [uint32]$value=[BitConverter]::ToUInt32($body,$p+8)
        [int]$section=[BitConverter]::ToInt16($body,$p+12)
        [int]$type=[BitConverter]::ToUInt16($body,$p+14)
        [int]$storage=$body[$p+16]
        [int]$aux=$body[$p+17]
        Require ($section-ge-2 -and $section-le$sections -and $aux-le($symbolSlots-$slot-1L)) 'COFF_SYMBOL'
        $family=$name.StartsWith('Cf',[StringComparison]::OrdinalIgnoreCase)
        if($name.StartsWith('__imp_',[StringComparison]::OrdinalIgnoreCase)){
            $family=$name.Substring(6).StartsWith('Cf',[StringComparison]::OrdinalIgnoreCase)
        }
        if($family){
            [int]$found=-1
            $isImported=$false
            for($i=0;$i-lt11;$i++){
                if([string]::Equals($name,$names[$i],[StringComparison]::Ordinal)){$found=$i;break}
                if([string]::Equals($name,('__imp_'+$names[$i]),[StringComparison]::Ordinal)){$found=$i;$isImported=$true;break}
            }
            Require ($found-ge0 -and $row.boundary) 'COFF_CFAPI_NAME'
            Require ($section-eq0 -and $value-eq0 -and $storage-eq2 -and $aux-eq0 -and ($type-eq0 -or $type-eq0x20)) 'COFF_CFAPI_SYMBOL'
            Require ($map[$found]-eq-1) 'COFF_CFAPI_DUPLICATE'
            $map[$found]=$slot
            $target[$slot]=$found
            if($isImported){$imported++}else{$bare++}
        }elseif($section-eq0 -and $storage-eq2){
            $otherUndefined++
        }
        $auxCount+=$aux
        $slot+=1+$aux
    }
    Require ($slot-eq$symbolSlots -and $primaryCount+$auxCount-eq$symbolSlots) 'COFF_SYMBOL'
    Require ($bare+$imported-eq11 -and -not($map -contains -1)) 'COFF_CFAPI_ROSTER'
    $counts=[int[]]::new(11)
    [long]$targetReferences=0
    [long]$nonTarget=0
    for($i=0;$i-lt$sections;$i++){
        $siteStarts=[long[]]::new($relCount[$i])
        $siteEnds=[long[]]::new($relCount[$i])
        for($j=0;$j-lt$relCount[$i];$j++){
            [int]$p=$relPtr[$i]+10L*$j
            [long]$site=[BitConverter]::ToUInt32($body,$p)
            [long]$index=[BitConverter]::ToUInt32($body,$p+4)
            [int]$kind=[BitConverter]::ToUInt16($body,$p+8)
            Require ($index-lt$symbolSlots -and $primary[[int]$index]) 'COFF_RELOCATION_SYMBOL'
            # Strict common ordinary AMD64 relocation subset only. No extended count, PAIR, SREL32 or SSPAN32.
            Require ($kind-ge1 -and $kind-le12) 'COFF_RELOCATION_TYPE'
            [int]$width=4
            if($kind-eq1){$width=8}
            elseif($kind-eq10){$width=2}
            elseif($kind-eq12){$width=1}
            Require ($rawSize[$i]-ge$width -and $site-le($rawSize[$i]-$width)) 'COFF_RELOCATION_SITE'
            $siteStarts[$j]=$site
            $siteEnds[$j]=$site+$width
            $which=$target[[int]$index]
            if($which-ge0){
                Require ($kind-ge4 -and $kind-le9 -and ($flags[$i]-band0x20000020)-eq0x20000020) 'COFF_CFAPI_RELOCATION'
                $counts[$which]++
                $targetReferences++
            }else{
                $nonTarget++
            }
        }
        [Array]::Sort([Array]$siteStarts,[Array]$siteEnds)
        for($j=1;$j-lt$siteStarts.Length;$j++){
            Require ($siteStarts[$j]-ge$siteEnds[$j-1]) 'COFF_RELOCATION_OVERLAP'
        }
    }
    foreach($count in $counts){Require ($count-gt0) 'COFF_CFAPI_RELOCATION_MISSING'}
    Require ($targetReferences+$nonTarget-eq$relocations) 'COFF_RELOCATION_CAP'
    return [pscustomobject]@{sections=$sections;symbolSlots=$symbolSlots;primary=$primaryCount;aux=$auxCount;bare=$bare;imported=$imported;
        targetReferences=$targetReferences;nonTargetReferences=$nonTarget;otherUndefined=$otherUndefined;counts=$counts;
        exactEleven=$true;relocationRelationOnly=$true;linkAdmission=$false;runtime='NOT_ATTEMPTED'}
}

function Test-CfapiEmittedRelocationWitness{
    # Frozen invented complete wire controls only. Never read a file or invoke an OS/provider/compiler.
    $bases=@(
        '743;8f17ba4f99ffaf36bfaefca4761a9a61475c0c7a168d30441664ea8dc6dbd97b;ZIYBAAAAAAD0AAAADgAAAAAAAAAudGV4dAAAAAAAAAAAAAAAQAAAADwAAAB8AAAAAAAAAAwAAAAgAABgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABAAEAAAAAQAAAAQACAAAAAIAAAAEAAwAAAADAAAABAAQAAAABAAAAAQAFAAAAAUAAAAEABgAAAAGAAAABAAcAAAABwAAAAQAIAAAAAgAAAAEACQAAAAJAAAABAAoAAAACgAAAAQALAAAAAsAAAAEAAAAAAAEAAAAAAAAAAAAAAACAAAAAAAWAAAAAAAAAAAAAAACAAAAAAArAAAAAAAAAAAAAAACAAAAAAA1AAAAAAAAAAAAAAACAAAAAABPAAAAAAAAAAAAAAACAAAAAABkAAAAAAAAAAAAAAACAAAAAAB7AAAAAAAAAAAAAAACAAAAAACQAAAAAAAAAAAAAAACAAAAAACqAAAAAAAAAAAAAAACAAAAAAC8AAAAAAAAAAAAAAACAAAAAADPAAAAAAAAAAAAAAACAAAAAADkAAAAAAAAAAAAAAACAC50ZXh0AAAAAAAAAAEAAAADAQAAAAAAAAAAAAAAAAAAAAAAAPcAAABDZkNvbm5lY3RTeW5jUm9vdABDZkRpc2Nvbm5lY3RTeW5jUm9vdABDZkV4ZWN1dGUAQ2ZHZXRTeW5jUm9vdEluZm9CeUhhbmRsZQBDZkNyZWF0ZVBsYWNlaG9sZGVycwBDZkRlaHlkcmF0ZVBsYWNlaG9sZGVyAENmR2V0UGxhY2Vob2xkZXJJbmZvAENmR2V0UGxhY2Vob2xkZXJSYW5nZUluZm8AQ2ZHZXRQbGF0Zm9ybUluZm8AQ2ZSZWdpc3RlclN5bmNSb290AENmVW5yZWdpc3RlclN5bmNSb290AF9faW1wX0dldExhc3RFcnJvcgA=',
        '809;d88da102c170d8fba78a36cb2c2c0148cd6f446d0275f9ef0bf06fc2f346b198;ZIYBAAAAAAD0AAAADgAAAAAAAAAudGV4dAAAAAAAAAAAAAAAQAAAADwAAAB8AAAAAAAAAAwAAAAgAABgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABAAEAAAAAQAAAAQACAAAAAIAAAAEAAwAAAADAAAABAAQAAAABAAAAAQAFAAAAAUAAAAEABgAAAAGAAAABAAcAAAABwAAAAQAIAAAAAgAAAAEACQAAAAJAAAABAAoAAAACgAAAAQALAAAAAsAAAAEAAAAAAAEAAAAAAAAAAAAAAACAAAAAAAcAAAAAAAAAAAAAAACAAAAAAA3AAAAAAAAAAAAAAACAAAAAABHAAAAAAAAAAAAAAACAAAAAABnAAAAAAAAAAAAAAACAAAAAACCAAAAAAAAAAAAAAACAAAAAACfAAAAAAAAAAAAAAACAAAAAAC6AAAAAAAAAAAAAAACAAAAAADaAAAAAAAAAAAAAAACAAAAAADyAAAAAAAAAAAAAAACAAAAAAALAQAAAAAAAAAAAAACAAAAAAAmAQAAAAAAAAAAAAACAC50ZXh0AAAAAAAAAAEAAAADAQAAAAAAAAAAAAAAAAAAAAAAADkBAABfX2ltcF9DZkNvbm5lY3RTeW5jUm9vdABfX2ltcF9DZkRpc2Nvbm5lY3RTeW5jUm9vdABfX2ltcF9DZkV4ZWN1dGUAX19pbXBfQ2ZHZXRTeW5jUm9vdEluZm9CeUhhbmRsZQBfX2ltcF9DZkNyZWF0ZVBsYWNlaG9sZGVycwBfX2ltcF9DZkRlaHlkcmF0ZVBsYWNlaG9sZGVyAF9faW1wX0NmR2V0UGxhY2Vob2xkZXJJbmZvAF9faW1wX0NmR2V0UGxhY2Vob2xkZXJSYW5nZUluZm8AX19pbXBfQ2ZHZXRQbGF0Zm9ybUluZm8AX19pbXBfQ2ZSZWdpc3RlclN5bmNSb290AF9faW1wX0NmVW5yZWdpc3RlclN5bmNSb290AF9faW1wX0dldExhc3RFcnJvcgA=',
        '773;d1d8205577f51a8d30796350b013db504bd13856ec5d4086eebf65c80ddd797a;ZIYBAAAAAAD0AAAADgAAAAAAAAAudGV4dAAAAAAAAAAAAAAAQAAAADwAAAB8AAAAAAAAAAwAAAAgAABgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABAAEAAAAAQAAAAQACAAAAAIAAAAEAAwAAAADAAAABAAQAAAABAAAAAQAFAAAAAUAAAAEABgAAAAGAAAABAAcAAAABwAAAAQAIAAAAAgAAAAEACQAAAAJAAAABAAoAAAACgAAAAQALAAAAAsAAAAEAAAAAAAEAAAAAAAAAAAAAAACAAAAAAAWAAAAAAAAAAAAAAACAAAAAAAxAAAAAAAAAAAAAAACAAAAAAA7AAAAAAAAAAAAAAACAAAAAABbAAAAAAAAAAAAAAACAAAAAABwAAAAAAAAAAAAAAACAAAAAACNAAAAAAAAAAAAAAACAAAAAACiAAAAAAAAAAAAAAACAAAAAADCAAAAAAAAAAAAAAACAAAAAADUAAAAAAAAAAAAAAACAAAAAADtAAAAAAAAAAAAAAACAAAAAAACAQAAAAAAAAAAAAACAC50ZXh0AAAAAAAAAAEAAAADAQAAAAAAAAAAAAAAAAAAAAAAABUBAABDZkNvbm5lY3RTeW5jUm9vdABfX2ltcF9DZkRpc2Nvbm5lY3RTeW5jUm9vdABDZkV4ZWN1dGUAX19pbXBfQ2ZHZXRTeW5jUm9vdEluZm9CeUhhbmRsZQBDZkNyZWF0ZVBsYWNlaG9sZGVycwBfX2ltcF9DZkRlaHlkcmF0ZVBsYWNlaG9sZGVyAENmR2V0UGxhY2Vob2xkZXJJbmZvAF9faW1wX0NmR2V0UGxhY2Vob2xkZXJSYW5nZUluZm8AQ2ZHZXRQbGF0Zm9ybUluZm8AX19pbXBfQ2ZSZWdpc3RlclN5bmNSb290AENmVW5yZWdpc3RlclN5bmNSb290AF9faW1wX0dldExhc3RFcnJvcgA=',
        '783;df60c49b52c1c1a15356b8c1bdb12c12d6c99ce58225b27f83eb6c07a92ae7b0;ZIYBAAAAAAD+AAAADgAAAAAAAAAudGV4dAAAAAAAAAAAAAAAQAAAADwAAAB8AAAAAAAAAA0AAAAgAABgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABAAEAAAAAQAAAAQACAAAAAIAAAAEAAwAAAADAAAABAAQAAAABAAAAAQAFAAAAAUAAAAEABgAAAAGAAAABAAcAAAABwAAAAQAIAAAAAgAAAAEACQAAAAJAAAABAAoAAAACgAAAAQALAAAAAsAAAAEADAAAAAAAAAABAAAAAAABAAAAAAAAAAAAAAAAgAAAAAAFgAAAAAAAAAAAAAAAgAAAAAAMQAAAAAAAAAAAAAAAgAAAAAAOwAAAAAAAAAAAAAAAgAAAAAAWwAAAAAAAAAAAAAAAgAAAAAAcAAAAAAAAAAAAAAAAgAAAAAAjQAAAAAAAAAAAAAAAgAAAAAAogAAAAAAAAAAAAAAAgAAAAAAwgAAAAAAAAAAAAAAAgAAAAAA1AAAAAAAAAAAAAAAAgAAAAAA7QAAAAAAAAAAAAAAAgAAAAAAAgEAAAAAAAAAAAAAAgAudGV4dAAAAAAAAAABAAAAAwEAAAAAAAAAAAAAAAAAAAAAAAAVAQAAQ2ZDb25uZWN0U3luY1Jvb3QAX19pbXBfQ2ZEaXNjb25uZWN0U3luY1Jvb3QAQ2ZFeGVjdXRlAF9faW1wX0NmR2V0U3luY1Jvb3RJbmZvQnlIYW5kbGUAQ2ZDcmVhdGVQbGFjZWhvbGRlcnMAX19pbXBfQ2ZEZWh5ZHJhdGVQbGFjZWhvbGRlcgBDZkdldFBsYWNlaG9sZGVySW5mbwBfX2ltcF9DZkdldFBsYWNlaG9sZGVyUmFuZ2VJbmZvAENmR2V0UGxhdGZvcm1JbmZvAF9faW1wX0NmUmVnaXN0ZXJTeW5jUm9vdABDZlVucmVnaXN0ZXJTeW5jUm9vdABfX2ltcF9HZXRMYXN0RXJyb3IA'
    )
    $rows=@(
        'all-bare;0;743;8f17ba4f99ffaf36bfaefca4761a9a61475c0c7a168d30441664ea8dc6dbd97b;OK;1,14,13,1,11,0,11,1,1,1,1,1,1,1,1,1,1,1,1,1;',
        'all-imported;1;809;d88da102c170d8fba78a36cb2c2c0148cd6f446d0275f9ef0bf06fc2f346b198;OK;1,14,13,1,0,11,11,1,1,1,1,1,1,1,1,1,1,1,1,1;',
        'mixed;2;773;d1d8205577f51a8d30796350b013db504bd13856ec5d4086eebf65c80ddd797a;OK;1,14,13,1,6,5,11,1,1,1,1,1,1,1,1,1,1,1,1,1;',
        'mixed-repeated-target;3;783;df60c49b52c1c1a15356b8c1bdb12c12d6c99ce58225b27f83eb6c07a92ae7b0;OK;1,14,13,1,6,5,12,1,1,2,1,1,1,1,1,1,1,1,1,1;',
        'wrong-machine;0;743;5ba2ca1393885e86569c8a39d9f5eb70db588fb8975fc291f7e7f64d57cd342a;COFF_HEADER;;0|6486|4c01',
        'zero-sections;0;743;39de67245a1721df40b9bad22d6ebe247f2a92ca3a28f55057028cfb498567af;COFF_HEADER;;2|0100|0000',
        'optional-header;0;743;8ecab0f3398a8a4224242baba4ad17414c1b1724be1de6f47017eca094b92692;COFF_HEADER;;16|0000|0100',
        'symbol-overlap-header;0;743;4020a063e4f1cadedf22dc060d738cf93d6e643dc0c827448a3107eabb5d3b62;COFF_SYMBOL_EXTENT;;8|f4000000|14000000',
        'symbol-count-cap;0;743;4522027aa0cfaee9eaf6a3267197821c39c516eebf5dcc3a4ccb016f51840f3a;COFF_SYMBOL_EXTENT;;12|0e000000|01000400',
        'string-table-trailing;0;743;7fa1fab488ff0e32f9b0947efd70a898750f6f8b3eebd2eff496ae17143b28ff;COFF_STRING_EXTENT;;496|f7000000|04000000',
        'line-numbers;0;743;5689d6cd1aeb8aa3cc1ff2cd38fcaa8ad6c07ab7dd10551ff2a4740afca1ec1a;COFF_SECTION;;48|00000000|3c000000~54|0000|0100',
        'extended-reloc-count;0;743;b8735d1bc2a647bf5ad0c8cce57741ad26c561ec31cdc3b03eefe3b830e1f1bf;COFF_SECTION;;56|20000060|20000061',
        'reloc-raw-overlap;0;743;284b61f429e58526fce1c61e180c05557c2e869fd7a709a85f671b20c8e2cbb3;COFF_REGION;;44|7c000000|3c000000',
        'raw-outside;0;743;d58f274b6d31d334cd8da2f185433d1c1c700f81480b4c85113040f47a221be4;COFF_REGION;;40|3c000000|e2020000',
        'invalid-long-offset;0;743;26817bf2621718457f297a13f8380dc2bea8b123ec73dbbde7a6c4abc3fa231f;COFF_NAME;;248|04000000|03000000',
        'name-terminal-nul;0;743;73bea77489b6ccadd1dae1f9ca038a3d92122f95be720bba4773bf705eaa289c;COFF_NAME;;742|00|58',
        'control-char-name;0;743;f8bb8540bb87b8300ef4034f0127511679b4bd513f7c407f2a36342f843914d6;COFF_NAME;;500|43|01',
        'target-case-alias;0;743;8d9292811ef9311144da26bb04207947e405dadc56abe6cf5e0bfae7ea0a0292;COFF_CFAPI_NAME;;500|43|63',
        'target-duplicate;0;743;2df4eb8bdb7bee69c0414ca1be62caa4c87ac11b664f2860560ee8eec241c6fd;COFF_CFAPI_DUPLICATE;;266|16000000|04000000',
        'target-defined;0;743;f1089768e3596ef58de2110c4d040182eba4b9c04de2593dbd115d4e1ae5d79a;COFF_CFAPI_SYMBOL;;256|0000|0100',
        'target-nonzero-value;0;743;1ef6616118444432044bbbb52f868c1baa23ffe91da2fe03f205f165f01c914e;COFF_CFAPI_SYMBOL;;252|00000000|01000000',
        'target-weak-class;0;743;1e093acff0b466db0d125467170f8eaa2bba1e745cd7c7a28ac490d406bcb11c;COFF_CFAPI_SYMBOL;;260|02|69',
        'target-aux;0;743;6e102a13a0c76bc046520e574089939326e9505ad45e8a4a3e6261aaab8e1dbb;COFF_CFAPI_SYMBOL;;261|00|01',
        'target-roster-missing;0;743;8253bd3d5db3cc484954355bc9f1532b41e9d6b94d996ebc35239c9b3fe72ae8;COFF_CFAPI_ROSTER;;500|4366|5878',
        'target-no-relocation;0;743;f84112649cf5073f0e60d23abb33d7ca993f1f7bbfe0c76501b162f0acad030e;COFF_CFAPI_RELOCATION_MISSING;;128|00000000|0b000000',
        'reloc-aux-slot;0;743;67f7d3e64a04d85f9a587fd3e3ababc15a7bfe9488857ee9ef777c3709eba345;COFF_RELOCATION_SYMBOL;;128|00000000|0d000000',
        'reloc-index-oob;0;743;5b9b7b6018b358d6acc851f91c8ef3fea329acc4b22c6b1d6f91538abf6ba942;COFF_RELOCATION_SYMBOL;;128|00000000|0e000000',
        'reloc-unknown-type;0;743;776b1eff9303b4f969d7d099c520f8846776cd5506c8749216e805494a4bde80;COFF_RELOCATION_TYPE;;132|0400|ffff',
        'reloc-site-oob;0;743;83bc38026d1b86b56f36e94eb15914a6178ca6ca10f25b295df52807bc8783d8;COFF_RELOCATION_SITE;;124|00000000|3d000000',
        'target-data-relocation;0;743;a9d8ddaed77e9f3246440b1edaf828046bad83c6071d8d6eb70be318067d774e;COFF_CFAPI_RELOCATION;;132|0400|0100',
        'non-executable-section;0;743;f51741e3378778c8cc6127c005e0c450263c9c39f634c734dd20ab137b212762;COFF_CFAPI_RELOCATION;;56|20000060|20000040',
        'bare-import-alias-duplicate;0;767;534dcf800c08e40512abee56901f075fe75b510ddf2263dae1d3c46b8161d1e5;COFF_CFAPI_DUPLICATE;;496|f7000000|0f010000~266|16000000|f7000000~743||5f5f696d705f4366436f6e6e65637453796e63526f6f7400',
        'truncated-string-extent;0;742;879557bb61ba1cc34c014084360a5692aa865b43fe4cc2a394feea0aed46f5ba;COFF_STRING_EXTENT;;742|00|',
        'object-physical-virtual-size-nonzero;0;743;de7e110ed92c8670dc446891346f68b0a6e9570f183c148d000b48c9ec0436fe;COFF_SECTION;;28|00000000|01000000',
        'two-target-relocs-same-site;0;743;f59920afc42a8d309e0961a5d72b98c5c226a48244222b5d21ad4cd47d9c34a9;COFF_RELOCATION_OVERLAP;;134|04000000|00000000',
        'two-target-relocs-partial-overlap;0;743;0b1fb50fa14727b32ead4567a4c241280d86287c48302dd5155e330d928e8188;COFF_RELOCATION_OVERLAP;;134|04000000|02000000',
        'target-and-other-relocs-overlap;0;743;f2f0c276c8546ada1c54f81e00a5fdee6213cd956f8f72688e702f311139d892;COFF_RELOCATION_OVERLAP;;234|2c000000|02000000',
        'order-independent-nonoverlap;0;743;ea0152dc1eb31c3b82970b3274a8a773bbb7c732aa2bca5846880e2f9d4b0ef1;OK;1,14,13,1,11,0,11,1,1,1,1,1,1,1,1,1,1,1,1,1;124|0000000000000000040004000000010000000400|0400000001000000040000000000000000000400'
    )
    $decoded=[Collections.Generic.List[byte[]]]::new(4)
    $baseHashes=[Collections.Generic.List[string]]::new(4)
    foreach($base in $bases){
        $f=$base.Split(';')
        Require ($f.Count-eq3 -and $f[0]-cmatch'\A[0-9]{1,5}\z' -and $f[1]-cmatch'\A[0-9a-f]{64}\z') 'COFF_KAT_WIRE'
        $body=[Convert]::FromBase64String($f[2])
        Require ($body.Length-eq[int]$f[0] -and [string]::Equals((Sha $body),$f[1],[StringComparison]::Ordinal)) 'COFF_KAT_WIRE'
        $decoded.Add($body)
        $baseHashes.Add($f[1])
    }
    [int]$positive=0
    [int]$refused=0
    foreach($row in $rows){
        $f=$row.Split(';')
        Require ($f.Count-eq7 -and $f[1]-cmatch'\A[0-3]\z' -and $f[2]-cmatch'\A[0-9]{1,5}\z' -and $f[3]-cmatch'\A[0-9a-f]{64}\z') 'COFF_KAT_WIRE'
        $body=[byte[]]$decoded[[int]$f[1]].Clone()
        $patches=@()
        if($f[6].Length-gt0){$patches=$f[6].Split('~')}
        foreach($description in $patches){
            $fields=$description.Split('|')
            Require ($fields.Count-eq3 -and $fields[0]-cmatch'\A[0-9]{1,5}\z') 'COFF_KAT_WIRE'
            [int]$off=[int]$fields[0]
            $previous=[Convert]::FromHexString($fields[1])
            $replacement=[Convert]::FromHexString($fields[2])
            Require ($off-ge0 -and $off-le($body.Length-$previous.Length)) 'COFF_KAT_WIRE'
            for($i=0;$i-lt$previous.Length;$i++){Require ($body[$off+$i]-eq$previous[$i]) 'COFF_KAT_WIRE'}
            $next=[byte[]]::new($body.Length-$previous.Length+$replacement.Length)
            [Array]::Copy($body,0,$next,0,$off)
            [Array]::Copy($replacement,0,$next,$off,$replacement.Length)
            [Array]::Copy($body,$off+$previous.Length,$next,$off+$replacement.Length,$body.Length-$off-$previous.Length)
            [Array]::Clear($body,0,$body.Length)
            $body=$next
        }
        Require ($body.Length-eq[int]$f[2] -and [string]::Equals((Sha $body),$f[3],[StringComparison]::Ordinal)) 'COFF_KAT_WIRE'
        $result=$null
        $failure='OK'
        try{$result=Get-CfapiEmittedRelocationWitness $body}catch{$failure=$_.Exception.Message}
        Require ([string]::Equals($failure,$f[4],[StringComparison]::Ordinal)) 'COFF_KAT_CASE'
        if([string]::Equals($f[4],'OK',[StringComparison]::Ordinal)){
            Require ($null-ne$result -and $result.exactEleven -and $result.relocationRelationOnly -and -not$result.linkAdmission -and
                     [string]::Equals($result.runtime,'NOT_ATTEMPTED',[StringComparison]::Ordinal)) 'COFF_KAT_CASE'
            $g=@($result.sections,$result.symbolSlots,$result.primary,$result.aux,$result.bare,$result.imported,$result.targetReferences,
                 $result.nonTargetReferences,$result.otherUndefined)+$result.counts
            Require ([string]::Equals(($g-join','),$f[5],[StringComparison]::Ordinal)) 'COFF_KAT_CASE'
            $positive++
        }else{
            Require ($null-eq$result) 'COFF_KAT_CASE'
            $refused++
        }
        Require ([string]::Equals((Sha $body),$f[3],[StringComparison]::Ordinal)) 'COFF_KAT_WIRE'
        [Array]::Clear($body,0,$body.Length)
    }
    Require ($decoded.Count-eq4 -and $rows.Count-eq38 -and $positive-eq5 -and $refused-eq33) 'COFF_KAT_CASE'
    $direct=@(
        'long-budget-exact;244;8388590;8388608;OK;CfConnectSyncRoot',
        'long-budget-minus-one;244;8388591;8388591;COFF_NAME_BUDGET;',
        'short-budget-exact;460;8388600;8388608;OK;.text',
        'short-budget-minus-one;460;8388601;8388601;COFF_NAME_BUDGET;'
    )
    [int]$directPositive=0;[int]$directRefused=0
    foreach($row in $direct){
        $f=$row.Split(';')
        Require ($f.Count-eq6) 'COFF_KAT_CASE'
        [long]$budget=[long]$f[2]
        $cache=[Collections.Generic.Dictionary[long,object]]::new()
        $nameResult=$null;$failure='OK'
        try{$nameResult=Get-CfapiCoffName $decoded[0] ([int]$f[1]) 496L 247L $cache ([ref]$budget)}
        catch{$failure=$_.Exception.Message}
        Require ([string]::Equals($failure,$f[4],[StringComparison]::Ordinal) -and $budget-eq[long]$f[3]) 'COFF_KAT_CASE'
        if([string]::Equals($f[4],'OK',[StringComparison]::Ordinal)){
            Require ($null-ne$nameResult -and [string]::Equals($nameResult.name,$f[5],[StringComparison]::Ordinal)) 'COFF_KAT_CASE'
            $directPositive++
        }else{Require ($null-eq$nameResult) 'COFF_KAT_CASE';$directRefused++}
    }
    Require ($directPositive-eq2 -and $directRefused-eq2) 'COFF_KAT_CASE'
    for($i=0;$i-lt$decoded.Count;$i++){
        Require ([string]::Equals((Sha $decoded[$i]),$baseHashes[$i],[StringComparison]::Ordinal)) 'COFF_KAT_WIRE'
        [Array]::Clear($decoded[$i],0,$decoded[$i].Length)
    }
    Write-Output 'FLITZ_FS_CFAPI_EMITTED_COFF_R0A_PURE PASS positive=5 refused=33 directPositive=2 directRefused=2 exactEleven=YES linkerAdmission=NO native=NO raw=NO'
}

# Exact one new private source role, never project content or an executable.
function Write-CfapiPrivateAnchor([string]$root,[string]$sourceDir){
    $slot=$script:anchorOwner
    Require (Test-CfapiNewOwnerAdmission $script:localRetired $slot.attempted ($null-ne$slot.stream) ($null-ne$slot.bytes) $slot.closeAttempted $slot.clearAttempted $slot.known) 'CFAPI_ANCHOR_OWNER'
    Require ([string]::Equals((Fixed-LexicalPath $root),$root,[StringComparison]::Ordinal) -and
             [string]::Equals((Fixed-LexicalPath $sourceDir),(Join-Path $root 'source'),[StringComparison]::Ordinal)) 'CFAPI_ANCHOR_SCOPE'
    $parents=Dir-Chain $sourceDir
    $path=Join-Path $sourceDir 'p1_cfapi_local_projection_r0_link_anchor.cpp'
    Require (-not([IO.File]::Exists($path) -or [IO.Directory]::Exists($path))) 'CFAPI_ANCHOR_SCOPE'
    $script:localRetired=$false
    $slot.attempted=$true
    $slot.bytes=[Convert]::FromBase64String('Ly8gT3JpZ2luYWwgcHJpdmF0ZSBDRkFQSSBSMCBlbWlzc2lvbiBhbmNob3IuIE5ldmVyIGEgcnVudGltZSBjYXJyaWVyLgojaWYgIWRlZmluZWQoRkxJVFpfRlNfQ0ZBUElfQ0xFQU5fUjBfQ09NUElMRV9PTkxZKSB8fCBGTElUWl9GU19DRkFQSV9DTEVBTl9SMF9DT01QSUxFX09OTFkgIT0gMQojZXJyb3IgImNvbXBpbGUtb25seSBhZG1pc3Npb24gaXMgcmVxdWlyZWQgZm9yIHRoZSBsaW5rIGFuY2hvciIKI2VuZGlmCiNpZiAhZGVmaW5lZChGTElUWl9GU19DRkFQSV9DTEVBTl9SMF9MSU5LX0FOQ0hPUikgfHwgRkxJVFpfRlNfQ0ZBUElfQ0xFQU5fUjBfTElOS19BTkNIT1IgIT0gMQojZXJyb3IgInByaXZhdGUgbGluayBhbmNob3Igb25seSIKI2VuZGlmCiNpbmNsdWRlICJwMV9jZmFwaV9sb2NhbF9wcm9qZWN0aW9uX3IwX2ZpeHR1cmUuaHBwIgpuYW1lc3BhY2UgZmxpdHo6OmNsZWFuX2xvY2FsX2NmYXBpX3IwIHsKY2xhc3MgRnV0dXJlUXVhbGlmaWVkSG9zdGVkQ2FycmllciBmaW5hbCB7CiAgICB1c2luZyBSdW5NZW1iZXIgPSBMb2NhbFJlcG9ydCAoUjBIb3N0ZWRGaXh0dXJlOjoqKShRdWFsaWZpZWRTY3JhdGNoJikgbm9leGNlcHQ7CiAgICBzdGF0aWMgUnVuTWVtYmVyIHZvbGF0aWxlIGFuY2hvcl87CnB1YmxpYzoKICAgIHN0YXRpYyBpbnQgbGlua19vbmx5X2Rpc3Bvc2l0aW9uKCkgbm9leGNlcHQgewogICAgICAgIGNvbnN0IGF1dG8gcmV0YWluZWQgPSBhbmNob3JfOwogICAgICAgIHJldHVybiByZXRhaW5lZCAhPSBudWxscHRyID8gNzggOiA3OTsKICAgIH0KfTsKY29uc3Rpbml0IEZ1dHVyZVF1YWxpZmllZEhvc3RlZENhcnJpZXI6OlJ1bk1lbWJlciB2b2xhdGlsZQogICAgRnV0dXJlUXVhbGlmaWVkSG9zdGVkQ2Fycmllcjo6YW5jaG9yXyA9ICZSMEhvc3RlZEZpeHR1cmU6OnJ1bjsKfQppbnQgd21haW4oKSBub2V4Y2VwdCB7CiAgICByZXR1cm4gZmxpdHo6OmNsZWFuX2xvY2FsX2NmYXBpX3IwOjpGdXR1cmVRdWFsaWZpZWRIb3N0ZWRDYXJyaWVyOjpsaW5rX29ubHlfZGlzcG9zaXRpb24oKTsKfQo=')
    Require ($slot.bytes-is[byte[]] -and $slot.bytes.Length-eq1031 -and [string]::Equals((Sha $slot.bytes),'0e61dfee95e6a5bdd3342d615f4782adc180858fddc596ba522b1709ee86571a',[StringComparison]::Ordinal)) 'CFAPI_ANCHOR_PIN'
    Repeat-Chains $parents
    $slot.stream=[IO.File]::Open($path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    Require ($slot.stream-is[IO.FileStream] -and $slot.stream.CanWrite -and $slot.stream.Position-eq0 -and $slot.stream.Length-eq0) 'CFAPI_ANCHOR_OWNER'
    $slot.stream.Write($slot.bytes,0,$slot.bytes.Length)
    Require ($slot.stream.Position-eq1031 -and $slot.stream.Length-eq1031) 'CFAPI_ANCHOR_WRITE'
    $slot.stream.Flush($true)
    Require ($slot.stream.Position-eq1031 -and $slot.stream.Length-eq1031) 'CFAPI_ANCHOR_WRITE'
    $slot.closeAttempted=$true
    $slot.stream.Dispose()
    $slot.stream=$null
    $slot.clearAttempted=$true
    [Array]::Clear($slot.bytes,0,$slot.bytes.Length)
    $slot.bytes=$null
    $slot.known=$true
    $script:localRetired=$true
    Repeat-Chains $parents
    return $path
}
function Read-CfapiEmittedRoleWitness($r){
    $slot=$script:emissionOwner
    Require ((Get-P1AuxSlotState)-ceq'IDLE' -and (Test-P1DigestSlotIdle) -and
             (Test-CfapiNewOwnerAdmission $script:auxClosed $slot.attempted $false ($null-ne$slot.bytes) $false $slot.clearAttempted $slot.known) -and
             $script:ordinal-eq1 -and [string]::Equals($r.role,'OBJ1',[StringComparison]::Ordinal) -and
             $r.mark.bytes-ge60 -and $r.mark.bytes-le16777216L) 'CFAPI_EMITTED_OWNER'
    Require ([string]::Equals((Held-Digest $r),$r.sha,[StringComparison]::Ordinal)) 'CFAPI_EMITTED_REPEAT'
    $script:auxClosed=$false
    $slot.attempted=$true
    $slot.bytes=[byte[]]::new([int]$r.mark.bytes)
    Require ($slot.bytes-is[byte[]] -and $slot.bytes.Length-eq$r.mark.bytes) 'CFAPI_EMITTED_OWNER'
    $r.stream.Position=0
    $r.stream.ReadExactly($slot.bytes,0,$slot.bytes.Length)
    Require ($r.stream.ReadByte()-eq-1 -and $r.stream.Length-eq$r.mark.bytes -and
             [string]::Equals((Sha $slot.bytes),$r.sha,[StringComparison]::Ordinal)) 'CFAPI_EMITTED_REPEAT'
    $slot.relation=Get-CfapiEmittedRelocationWitness $slot.bytes
    Require ($null-ne$slot.relation -and $slot.relation.exactEleven -and $slot.relation.relocationRelationOnly -and
             -not$slot.relation.linkAdmission) 'CFAPI_EMITTED_RELATION'
    Require ([string]::Equals((Sha $slot.bytes),$r.sha,[StringComparison]::Ordinal)) 'CFAPI_EMITTED_REPEAT'
    $slot.clearAttempted=$true
    [Array]::Clear($slot.bytes,0,$slot.bytes.Length)
    $slot.bytes=$null
    $slot.known=$true
    $script:auxClosed=$true
    Require ([string]::Equals((Held-Digest $r),$r.sha,[StringComparison]::Ordinal)) 'CFAPI_EMITTED_REPEAT'
    return $slot.relation
}

# Original bounded CFAPI import-library relation only. No acquisition, LINK, PE load or provider.
# This strict two-linker-member dialect admits the fixed ordinary AMD64 named CODE target subset.
function Need-CldRelation([bool]$good,[string]$reason){
 if(-not $good){throw $reason}
}
function Cld-RelationEqual([string]$a,[string]$b){
 return [string]::Equals($a,$b,[StringComparison]::Ordinal)
}
function Cld-RelationNumber([byte[]]$b,[int]$p,[int]$width,[int]$radix,[bool]$blank,[bool]$signed){
 Need-CldRelation ($p-ge0 -and $width-gt0 -and $p-le($b.Length-$width) -and ($radix-eq8 -or $radix-eq10)) 'ARCHIVE_LAYOUT'
 [long]$value=0;$digits=0;$padding=$false;$hasSign=$false;[long]$sgn=1
 for($i=0;$i-lt$width;$i++){
  [int]$c=$b[$p+$i]
  if($signed -and $i-eq0 -and ($c-eq43 -or $c-eq45)){$hasSign=$true;if($c-eq45){$sgn=-1};continue}
  if($c-eq32){$padding=$true;continue}
  Need-CldRelation (-not $padding -and $c-ge48 -and $c-lt(48+$radix)) 'ARCHIVE_LAYOUT'
  $value=$value*$radix+($c-48);$digits++
 }
 Need-CldRelation ($digits-gt0 -or ($blank -and -not $hasSign)) 'ARCHIVE_LAYOUT'
 return ($sgn*$value)
}
function Cld-RelationU([byte[]]$b,[int]$p,[int]$width,[int]$end,[bool]$be,[string]$reason){
 Need-CldRelation (($width-eq2 -or $width-eq4) -and $end-ge0 -and $end-le$b.Length -and
  $p-ge0 -and $p-le($end-$width)) $reason
 [long]$v=0
 for($i=0;$i-lt$width;$i++){
  $j=$i;if(-not $be){$j=$width-1-$i}
  $v=$v*256+[long]$b[$p+$j]
 }
 return $v
}
function Cld-RelationName([byte[]]$b,[int]$p,[int]$end,[string]$reason,[bool]$directory){
 Need-CldRelation ($p-ge0 -and $end-le$b.Length -and $p-lt$end) $reason
 $q=$p
 while($q-lt$end -and $b[$q]-ne0){
  Need-CldRelation (($q-$p)-lt256) $reason
  [int]$c=$b[$q]
  Need-CldRelation (($c-ge32 -and $c-le126) -or ($directory -and $q-eq$p -and $c-eq127)) $reason
  $q++
 }
 Need-CldRelation ($q-gt$p -and $q-lt$end) $reason
 $name=[Text.Encoding]::ASCII.GetString($b,$p,$q-$p)
 if($b[$p]-eq127){
  # One opaque documented COFF null-thunk symbol class only; never a target short import.
  Need-CldRelation ($directory -and $name.Length-eq23 -and
   [string]::Equals($name.Substring(1,6),'CldApi',[StringComparison]::OrdinalIgnoreCase) -and
   (Cld-RelationEqual ($name.Substring(7)) '_NULL_THUNK_DATA')) $reason
 }
 return [pscustomobject]@{name=$name;next=$q+1}
}
function Cld-RelationLayout($body){
 Need-CldRelation ($body-is[byte[]] -and $body.Length-ge8 -and $body.Length-le65536) 'ARCHIVE_LAYOUT'
 Need-CldRelation (Cld-RelationEqual ([Text.Encoding]::ASCII.GetString($body,0,8)) ("!<arch>"+[char]10)) 'ARCHIVE_LAYOUT'
 $rows=[Collections.Generic.List[object]]::new()
 $by=[Collections.Generic.Dictionary[int,object]]::new()
 [int]$p=8;$pads=0
 while($p-lt$body.Length){
  Need-CldRelation ($rows.Count-lt64 -and $p%2-eq0 -and $p-le($body.Length-60)) 'ARCHIVE_LAYOUT'
  Need-CldRelation ($body[$p+58]-eq96 -and $body[$p+59]-eq10) 'ARCHIVE_LAYOUT'
  for($i=0;$i-lt16;$i++){Need-CldRelation ($body[$p+$i]-ge32 -and $body[$p+$i]-le126) 'ARCHIVE_LAYOUT'}
  $name=[Text.Encoding]::ASCII.GetString($body,$p,16).TrimEnd([char]32)
  Need-CldRelation ($name.Length-ge1 -and $name[0]-ne[char]32) 'ARCHIVE_LAYOUT'
  $null=Cld-RelationNumber $body ($p+16) 12 10 $true $true
  $null=Cld-RelationNumber $body ($p+28) 6 10 $true $false
  $null=Cld-RelationNumber $body ($p+34) 6 10 $true $false
  $null=Cld-RelationNumber $body ($p+40) 8 8 $true $false
  [long]$n=Cld-RelationNumber $body ($p+48) 10 10 $false $false
  [int]$start=$p+60
  Need-CldRelation ($n-ge0 -and $n-le($body.Length-$start)) 'ARCHIVE_LAYOUT'
  if($rows.Count-lt2){
   Need-CldRelation ((Cld-RelationEqual $name '/') -and $n-ge(4+4*$rows.Count)) 'ARCHIVE_LAYOUT'
  }else{
   Need-CldRelation ($n-ge20 -and $name.Length-ge2 -and $name.EndsWith('/',[StringComparison]::Ordinal) -and
    $name.IndexOf('/')-eq($name.Length-1)) 'ARCHIVE_LAYOUT'
  }
  $row=[pscustomobject]@{head=$p;start=$start;size=[int]$n;end=$start+[int]$n}
  if($rows.Count-ge2){$by.Add($p,$row)}
  $rows.Add($row)
  $p=$row.end
  if($p%2-ne0){
   Need-CldRelation ($p-lt$body.Length -and $body[$p]-eq10) 'ARCHIVE_LAYOUT'
   $p++;$pads++
  }
 }
 Need-CldRelation ($p-eq$body.Length -and $rows.Count-ge3 -and $by.Count-eq($rows.Count-2)) 'ARCHIVE_LAYOUT'
 return [pscustomobject]@{rows=$rows;ordinary=$by;pads=$pads;metadata=(8+60*$rows.Count+$pads)}
}
function Cld-RelationFirst([byte[]]$b,$row,$ordinary){
 [long]$n=Cld-RelationU $b $row.start 4 $row.end $true 'DIRECTORY_BOUNDS'
 Need-CldRelation ($n-ge1 -and $n-le1024 -and 4+4*$n-le$row.size) 'DIRECTORY_BOUNDS'
 $offsets=[Collections.Generic.List[int]]::new([int]$n)
 [int]$previous=-1
 for($i=0;$i-lt$n;$i++){
  [long]$raw=Cld-RelationU $b ($row.start+4+4*$i) 4 $row.end $true 'DIRECTORY_BOUNDS'
  Need-CldRelation ($raw-le65535 -and $ordinary.ContainsKey([int]$raw)) 'DIRECTORY_OFFSET'
  Need-CldRelation ($raw-ge$previous) 'DIRECTORY_ORDER'
  $offsets.Add([int]$raw);$previous=[int]$raw
 }
 $map=[Collections.Generic.Dictionary[string,int]]::new([StringComparer]::Ordinal)
 [int]$p=$row.start+4+4*[int]$n
 for($i=0;$i-lt$n;$i++){
  $item=Cld-RelationName $b $p $row.end 'DIRECTORY_SHAPE' $true
  Need-CldRelation (-not $map.ContainsKey($item.name)) 'DIRECTORY_RELATION'
  $map.Add($item.name,$offsets[$i]);$p=$item.next
 }
 Need-CldRelation ($p-eq$row.end) 'DIRECTORY_SHAPE'
 return ,$map
}
function Cld-RelationSecond([byte[]]$b,$row,$ordinary){
 [long]$m=Cld-RelationU $b $row.start 4 $row.end $false 'DIRECTORY_BOUNDS'
 Need-CldRelation ($m-ge1 -and $m-le62 -and 8+4*$m-le$row.size) 'DIRECTORY_BOUNDS'
 $offsets=[Collections.Generic.List[int]]::new([int]$m)
 [int]$previous=-1
 for($i=0;$i-lt$m;$i++){
  [long]$raw=Cld-RelationU $b ($row.start+4+4*$i) 4 $row.end $false 'DIRECTORY_BOUNDS'
  Need-CldRelation ($raw-le65535 -and $ordinary.ContainsKey([int]$raw)) 'DIRECTORY_OFFSET'
  Need-CldRelation ($raw-gt$previous) 'DIRECTORY_ORDER'
  $offsets.Add([int]$raw);$previous=[int]$raw
 }
 Need-CldRelation ($offsets.Count-eq$ordinary.Count) 'DIRECTORY_RELATION'
 [int]$countAt=$row.start+4+4*[int]$m
 [long]$n=Cld-RelationU $b $countAt 4 $row.end $false 'DIRECTORY_BOUNDS'
 Need-CldRelation ($n-ge1 -and $n-le1024 -and 2*$n-le($row.end-$countAt-4)) 'DIRECTORY_BOUNDS'
 $indexes=[Collections.Generic.List[int]]::new([int]$n)
 for($i=0;$i-lt$n;$i++){
  [long]$raw=Cld-RelationU $b ($countAt+4+2*$i) 2 $row.end $false 'DIRECTORY_BOUNDS'
  Need-CldRelation ($raw-ge1 -and $raw-le$m) 'DIRECTORY_INDEX'
  $indexes.Add([int]$raw-1)
 }
 $map=[Collections.Generic.Dictionary[string,int]]::new([StringComparer]::Ordinal)
 [int]$p=$countAt+4+2*[int]$n;$last=$null
 for($i=0;$i-lt$n;$i++){
  $item=Cld-RelationName $b $p $row.end 'DIRECTORY_SHAPE' $true
  if($null-ne$last){Need-CldRelation ([string]::CompareOrdinal($last,$item.name)-lt0) 'DIRECTORY_ORDER'}
  Need-CldRelation (-not $map.ContainsKey($item.name)) 'DIRECTORY_RELATION'
  $map.Add($item.name,$offsets[$indexes[$i]]);$p=$item.next;$last=$item.name
 }
 Need-CldRelation ($p-eq$row.end) 'DIRECTORY_SHAPE'
 return ,$map
}
function Cld-RelationShort([byte[]]$b,$row,[string]$target){
 $p=$row.start;$e=$row.end
 $sig1=Cld-RelationU $b $p 2 $e $false 'IMPORT_HEADER'
 $sig2=Cld-RelationU $b ($p+2) 2 $e $false 'IMPORT_HEADER'
 $version=Cld-RelationU $b ($p+4) 2 $e $false 'IMPORT_HEADER'
 $machine=Cld-RelationU $b ($p+6) 2 $e $false 'IMPORT_HEADER'
 Need-CldRelation ($sig1-eq0 -and $sig2-eq65535 -and $version-eq0 -and $machine-eq0x8664) 'IMPORT_HEADER'
 $size=Cld-RelationU $b ($p+12) 4 $e $false 'IMPORT_EXTENT'
 Need-CldRelation ($size-eq($e-$p-20)) 'IMPORT_EXTENT'
 $bits=Cld-RelationU $b ($p+18) 2 $e $false 'IMPORT_HEADER'
 Need-CldRelation ($bits-eq4) 'IMPORT_KIND'
 $name=Cld-RelationName $b ($p+20) $e 'IMPORT_EXTENT' $false
 $dll=Cld-RelationName $b $name.next $e 'IMPORT_EXTENT' $false
 Need-CldRelation ($dll.next-eq$e) 'IMPORT_EXTENT'
 Need-CldRelation (Cld-RelationEqual $name.name $target) 'IMPORT_NAME'
 Need-CldRelation ([string]::Equals($dll.name,'CldApi.dll',[StringComparison]::OrdinalIgnoreCase)) 'IMPORT_DLL'
 # The unsigned field is a name hint, never a proof of export ordinal or loader resolution.
 return $true
}
function Cld-RelationTargets{
 return ,@('CfConnectSyncRoot','CfDisconnectSyncRoot','CfExecute','CfGetSyncRootInfoByHandle',
  'CfCreatePlaceholders','CfDehydratePlaceholder','CfGetPlaceholderInfo','CfGetPlaceholderRangeInfo',
  'CfGetPlatformInfo','CfRegisterSyncRoot','CfUnregisterSyncRoot')
}
function Cld-RelationCounts{
 return ,@(1,1,1,2,1,1,1,1,1,1,1)
}
function Read-CldArchiveRelation($body){
 $layout=Cld-RelationLayout $body
 $first=Cld-RelationFirst $body ($layout.rows[0]) $layout.ordinary
 $second=Cld-RelationSecond $body ($layout.rows[1]) $layout.ordinary
 Need-CldRelation ($first.Count-eq$second.Count) 'DIRECTORY_RELATION'
 foreach($key in $first.Keys){
  Need-CldRelation ($second.ContainsKey($key) -and $second[$key]-eq$first[$key]) 'DIRECTORY_RELATION'
 }
 $names=Cld-RelationTargets
 $targets=[Collections.Generic.Dictionary[string,int]]::new([StringComparer]::Ordinal)
 $members=[Collections.Generic.HashSet[int]]::new()
 for($i=0;$i-lt$names.Count;$i++){
  $name=$names[$i];$alias='__imp_'+$name
  Need-CldRelation ($first.ContainsKey($name) -and $first.ContainsKey($alias)) 'IMPORT_ALIAS'
  $head=$first[$name]
  Need-CldRelation ($head-eq$first[$alias] -and $members.Add($head)) 'IMPORT_ALIAS'
  $targets.Add($name,$head)
  Need-CldRelation (Cld-RelationShort $body ($layout.ordinary[$head]) $name) 'IMPORT_HEADER'
 }
 # All recognized short members checked for unindexed duplicate target names. Ordinary long
 # COFF bodies and unrelated import definitions remain explicitly unassessed.
 foreach($head in $layout.ordinary.Keys){
  if($members.Contains($head)){continue}
  $row=$layout.ordinary[$head];$p=$row.start;$e=$row.end
  if((Cld-RelationU $body $p 2 $e $false 'IMPORT_HEADER')-eq0 -and
     (Cld-RelationU $body ($p+2) 2 $e $false 'IMPORT_HEADER')-eq65535){
   $size=Cld-RelationU $body ($p+12) 4 $e $false 'IMPORT_EXTENT'
   Need-CldRelation ($size-eq($e-$p-20)) 'IMPORT_EXTENT'
   $name=Cld-RelationName $body ($p+20) $e 'IMPORT_EXTENT' $false
   Need-CldRelation (-not $targets.ContainsKey($name.name)) 'IMPORT_DUPLICATE'
  }
 }
 return [pscustomobject]@{members=$layout.rows.Count;objects=$layout.ordinary.Count;pads=$layout.pads;
  metadata=$layout.metadata;directorySymbols=$first.Count;pairedMembers=$members.Count;
  targetOrdinals=@(0,1,2,3,4,5,6,7,8,9,10);otherRelation='UNASSESSED';linkAdmission=$false}
}
# Neutral model-only owner join. The later actual actor must derive rows and owner facts from
# the same retained exact object and library bytes, never accept this invented packet as authority.
function Assert-CldToyOwner($packet){
 Need-CldRelation ($null-ne$packet -and $packet.rows.Count-eq11) 'OBJECT_ROSTER'
 $counts=Cld-RelationCounts
 for($i=0;$i-lt11;$i++){
  $r=$packet.rows[$i]
  Need-CldRelation (($r.ordinal-is[int] -or $r.ordinal-is[long]) -and $r.ordinal-eq$i) 'OBJECT_ROSTER'
 }
 foreach($r in $packet.rows){Need-CldRelation (Cld-RelationEqual $r.nameKind 'BARE') 'OBJECT_KIND'}
 for($i=0;$i-lt11;$i++){
  Need-CldRelation (($packet.rows[$i].count-is[int] -or $packet.rows[$i].count-is[long]) -and $packet.rows[$i].count-eq$counts[$i]) 'OBJECT_COUNTS'
 }
 Need-CldRelation ((Cld-RelationEqual $packet.objectRole 'OBJ1') -and (Cld-RelationEqual $packet.archiveRole 'CLDAPI_LIB') -and
  (Cld-RelationEqual $packet.objectBasis 'SYNTHETIC-EPOCH-1-OBJ1') -and
  (Cld-RelationEqual $packet.archiveBasis 'SYNTHETIC-EPOCH-1-CLDAPI')) 'OWNER_BASIS'
 Need-CldRelation ($packet.objectHeldRepeat-is[bool] -and $packet.objectHeldRepeat -and
  $packet.archiveHeldRepeat-is[bool] -and $packet.archiveHeldRepeat) 'OWNER_REPEAT'
 Need-CldRelation ($packet.objectKnownRetirement-is[bool] -and $packet.objectKnownRetirement -and
  $packet.archiveKnownRetirement-is[bool] -and $packet.archiveKnownRetirement) 'OWNER_RETIRE'
 return [pscustomobject]@{rows=11;relocations=12;knownRetire=$true;linkAdmission=$false}
}

# Exact compact projection of the frozen original 2/32 archive + 10 owner and supplemental 2/5 name controls.
$script:CldFixtureOwner=$null
function New-CldMemoryOwner{
 return [pscustomobject]@{phase='EMPTY';parent=$null;child=$null;unknown=$false}
}
function Cld-MemoryStep($o,[string]$expect,[string]$next){
 $allowed=switch -CaseSensitive -Exact ($expect){
  'EMPTY'{'PARENT_RESERVED'}
  'PARENT_RESERVED'{'PARENT_HELD'}
  'PARENT_HELD'{'CHILD_RESERVED'}
  'CHILD_RESERVED'{'BOTH_HELD'}
  'BOTH_HELD'{'READ_KNOWN'}
  'READ_KNOWN'{'CHILD_CLOSE_PENDING'}
  'CHILD_CLOSE_PENDING'{'PARENT_ONLY'}
  'PARENT_ONLY'{'PARENT_CLOSE_PENDING'}
  'PARENT_CLOSE_PENDING'{'RETIRED'}
 }
 if($o.unknown -or -not (Cld-RelationEqual $o.phase $expect) -or $null-eq$allowed -or
  -not (Cld-RelationEqual $allowed $next)){$o.unknown=$true;throw 'FIXTURE_OWNER'}
 $o.phase=$next
}
function Test-CldMemoryOwners{
 $states=@('EMPTY','PARENT_RESERVED','PARENT_HELD','CHILD_RESERVED','BOTH_HELD','READ_KNOWN',
  'CHILD_CLOSE_PENDING','PARENT_ONLY','PARENT_CLOSE_PENDING','RETIRED')
 $cases=@(
  @('RETIRED',$false,$false,'KNOWN'),
  @('PARENT_RESERVED',$false,$false,'FAULT'),
  @('CHILD_RESERVED',$true,$false,'FAULT'),
  @('BOTH_HELD',$true,$true,'FAULT'),
  @('CHILD_CLOSE_PENDING',$true,$true,'FAULT'),
  @('PARENT_CLOSE_PENDING',$true,$false,'FAULT'),
  @('RETIRED',$false,$false,'DUPLICATE'),
  @('BOTH_HELD',$true,$true,'REVERSE')
 )
 $positive=0;$refused=0
 foreach($case in $cases){
  $o=New-CldMemoryOwner
  $parent=[object]::new();$child=[object]::new()
  for($i=0;$i-lt($states.Length-1) -and -not (Cld-RelationEqual $o.phase $case[0]);$i++){
   $before=$states[$i];$after=$states[$i+1]
   if(Cld-RelationEqual $after 'PARENT_HELD'){$o.parent=$parent}
   if(Cld-RelationEqual $after 'BOTH_HELD'){$o.child=$child}
   Cld-MemoryStep $o $before $after
   if(Cld-RelationEqual $after 'PARENT_ONLY'){$o.child=$null}
   if(Cld-RelationEqual $after 'RETIRED'){$o.parent=$null}
  }
  Need-CldRelation ((Cld-RelationEqual $o.phase $case[0]) -and
   (($null-ne$o.parent)-eq$case[1]) -and (($null-ne$o.child)-eq$case[2])) 'FIXTURE_RESULT'
  if(Cld-RelationEqual $case[3] 'KNOWN'){
   Need-CldRelation (-not $o.unknown) 'FIXTURE_RESULT';$positive++;continue
  }
  $beforeParent=$o.parent;$beforeChild=$o.child;$beforePhase=$o.phase
  if(Cld-RelationEqual $case[3] 'FAULT'){$o.unknown=$true}
  $reason='NO_REFUSAL'
  try{
   if(Cld-RelationEqual $case[3] 'REVERSE'){Cld-MemoryStep $o 'PARENT_ONLY' 'PARENT_CLOSE_PENDING'}
   else{Cld-MemoryStep $o 'EMPTY' 'PARENT_RESERVED'}
  }catch{$reason=$_.Exception.Message}
  Need-CldRelation ((Cld-RelationEqual $reason 'FIXTURE_OWNER') -and $o.unknown -and
   (Cld-RelationEqual $o.phase $beforePhase) -and [object]::ReferenceEquals($o.parent,$beforeParent) -and
   [object]::ReferenceEquals($o.child,$beforeChild)) 'FIXTURE_RESULT'
  # A successor legal for the preserved pre-fault phase, if any, must also refuse.
  $reason='NO_REFUSAL';$i=[Array]::IndexOf($states,$beforePhase)
  try{
   if($i-ge0 -and $i-lt($states.Length-1)){Cld-MemoryStep $o $beforePhase $states[$i+1]}
   else{Cld-MemoryStep $o 'EMPTY' 'PARENT_RESERVED'}
  }catch{$reason=$_.Exception.Message}
  Need-CldRelation ((Cld-RelationEqual $reason 'FIXTURE_OWNER') -and $o.unknown -and
   (Cld-RelationEqual $o.phase $beforePhase) -and [object]::ReferenceEquals($o.parent,$beforeParent) -and
   [object]::ReferenceEquals($o.child,$beforeChild)) 'FIXTURE_RESULT'
  $refused++
 }
 Need-CldRelation ($positive-eq1 -and $refused-eq7) 'FIXTURE_RESULT'
 return [pscustomobject]@{positive=$positive;refused=$refused}
}
function Cld-TestHash([byte[]]$body){
 return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($body)).ToLowerInvariant()
}
function Cld-TestFixtures{
 $encoded='H4sIAAAAAAACA+1ca1PbWLb9Kyl/hqrzfuQbAU+F25mQIvS90zWVSp3HPolvG5syppOZrv7vdx3ZMH6C7MDQ3BEUSJaOpL33WXvth2T93rsaXw+mg9+o9/rvv/euBiMshTXqoOeiIhu8NlLnEkyMzHnJfaIcJVfCOyOT1yJrTzqFooKVMbHiYg6eonO9Twe9r/S997onuEyGW2GkcZJYEEWw+34lEzv9ro6XRirplrcZxgJrfrhrFtqrpaXBoKWlXVlmt7S0ipaXcXnpJFtehuWl52Z56dTysoilZTB3SyWNwV8xhF/Mj1VaWo91qQW2Fosz6KKL8SZbrLUZ34xRxlsYb8cztzqqGamta/Zrq4zecKaV/c02a/T6+VT9ZExRwnrlDMcnZdLGc+54/MxWwKoGYiGFZtjOoZ02DscmjNNWWLnJwm2OmlsM2yGRwhH3jN9o65ZHLui+ccStBbZa7IGjHhoJS1erYsR+V9p0/Oox0B/bYYnc7hqbxtcxus6brSi2s2s/iPmHj2hGaUN293O3OkrhP+xV58RYXffhs68+uHLGe8b9G3hYS7GBh9OcAhXTzUqzGdQ5X4JhmyWY1dZlnC/hPg33hvkSzOkbSlWzJdRplmDKsMD0WKk833A7a9i9UnI9Y91fj1Czk7KIv7T7+Nb8+gQM8WMM/LT+3tb/9uHox/TA1r60V9zdK5b8SITYJ4Y/FJkfPZLsGh924Pq9cwX9RFzdlo9xRlhHccuMFzMp0yJH/zAfK+lXx9zmxQU/DXfCROyWNvMCf6rWPLemQ2XLJ9dtLdLcr5tYXFE78ugGDf8Nc8d3mjs9X5EL+q2z/3PNld1prm51UQu67B4zXhYu9aLPtcwbngOXWqqd9LtV0Cz5Xfts53l03G8O7RpeH86ynke//fzRtdNvS274PP64bwz0m3XdktM+F9ewnXSj+Ur4l26t8uqX5INxQbd21cBzxXe909z5+Uqa67djXllnvffHwXLLNzruSqISvOQ8WSStWYogSraxaOXI10sYIaKwulgik5yDM7AYuJPcha7l+1Qt373auU/XyH2UInOHwnO39u2Ptozbt2meuLj/wVbAozR2nq59+xQtgX3aBi1bSU/VyH38NkLX8u1avl3Lt2v5di3fruW7Z7nb7GuZR5pGB/NiWmuFFnRr5TubNfyztnxLXtBvxcufca72ajGVtKDLjr7+4nAZF32uTQx5Jlzu2fItYcnvWka7Z9Nxvzn0a3h9III+m377+aNrp9+mWP9s/rhvDLSbdd2Ulzwj1+zV8gV1lvYt3xfmg3pBt1bZ2rPF971avkgoy0Mt32147P3x6aA3oi/h7pHfYYg07L3uXQ++jML0ZkK9g+WecI4yeeWFzpxlL4LKSDSM5yyRZ6JkZVRwzmZyiStrHWfS8ZwjqdrHVLUnPKFwPcYpe0fnx29P/7v/+d3RL2c/X9QrhWn6Ste42t/ZQU9wbJKl9+lT7UzfSvaVQqbJ4XQSBkOarIinUjEuW5Oisl7qJDzzmnSABCSUVSFIyN20bEPgyadgtScjRPLQxsbW4hlz0Kuzg62NIZdlHOd8eBXyinBOaBMDOBPCYMIoGq59iGAWZxHwvJPAAGVWpDVGxGitpJhhNs9DdMq1Fo4D05CrCqfdimhlMLmeHqbxzQj/w9WKiCxHn1UOJQcXnYtMliKsjb6kygxwwqJ5wewH6eBZHAgLgKSXyebkiC+JeHJ63j++ODv/5fObs5/fn3xcsaBrTNd0aXrzVcX4RnHHpVzT9HAwmtJkMF6ddBNhP0yulCSYtbwU8vBWoC9yYZJ0OabCnXYhep0d8o5ijA3SB1VBq7cIffaXv3zsr1jWirmk2qtboXVm9wl9MxpPAFhaRUNxVhVui0oOPCKFj7FCw6vGj5zTVkaRI082UvbwMeR4EkCQyJNYYmab1Ocn/fOHhTZMbBR6GiZfIPTl4Pp6MPqy6vwwsOGZTC7ZlhhsdIyl4pg3giyplDhlqGEppaK0d44H5EAc3q+tdnGLyOf9d0cXp2fvV0BcAaLkdgyPboZb5PRISEnW+XWZCQADkTclySlqDvZzJUmwEmzgI3njQRYCcouAQwzk3ybnx7dHH/orQjpdDbpJyGtK41E+vKTLCLra5nAODM1EMhEBSIGbUonCZ01CROQXymcCfXrskswyIUM2SBYpwtWCBwh2cThrwVm3ndeKA960Mdlmue93OY+YySKyjVSSc0Jl2M3HQD54kzRAyyxxpm3KAq4HmtMlQanMFZSksJPLOVZndNYoxq7M5qv3iZ1vroaDFKar4UthnjXciCPsexUqJMDKUTIO26J4zIoSwlUyBIALmNqB4rhX3EERSbSD07lKp/N+dm9Bg41iX//jMo6HW1GSC1U6iK7UIilGIWFuRNiI+KAskKspgdgy02DmqEvGaK6BEMec9pZ2QIkTcLvbvvmDKBmMMn0//CdNxquczLzV0coUUiGIJiSvBGYF0mnIpS0PCsFFSAP6d1k6H72EWuQjOJzZLRKfvj/p/21FYCkaKdmc2u4TdPwbTcpw/G1FWOGitxmWhSQFTkWZx8IQSCSSKu1S5siwVEw6qaRQ9DguZSEVEZU1hqk9hc3bhJ2T8LfJePRlTiCrcVoYr8G0JHEWpLPgYy9VIJkAb26iFdlBWKr5EAOBMPCHQyJoAWQuotuJiZeEFlstfHl1n8RkcWHPE2AppHAQKyehuUfcAzCK9NZRCiXULzQZjsAnRQAWEe9USNnsKLE2LSQeVkTU2LxKEoaFrJWyRUfGZEDtajOySiUUcjHhdAnIdxnYI8UAcyevudZAtikBuCjtScJVbmtinA1boECTy8EoDO+Jdhw5LaOSAVXOUc9QFtwGmBYg8BwJuAF0ecjZcio2Jo+oB50i4J1QG/kdop0Sdmu4+zqeTA9RNvC1iiEbkJNQMFvNGnSOAT8pI7kUyamgFWchSeVQmYC+ED7qHR4hZYJ503KEO/3rh7Pzi89v+0drtuTKzTPK3nzutwgoVgSEA/tS59gHZEWko4e9FHJKh/k3YFaEOKWJc7ATUkmgQCH/KSxr7lAwlvYCesx2LeW2MFUjIBjqeoBTLcuoCyUfhOK4NEsK7gJhCH7ui+TZwVpeIDN0WDR1bkS4CoCqKCgctFE7yCgeNuJlSF8Ho9XYao3zvKB8IcXr80GcJxGNkrCS00kzUTnKApQSEiIHY5z7ADBIhAqUlX4HGWuAQSncqwXfWskwkzGHaTik71MaTVfkDBwyUUAUQvId4NcIoRxFAtITVZ+xUdEijgpnUMAWI1G5AprOpYDsRRTONsnZ/9tF//1aFcYw37ftI+y77bZslHdC1zT5ba1KyKgEjYsgR4RxSJZ8tPAkVFtkfUQqBX8HMIJEoYhswCNWGVcpT3qAVG6c+J8QmNZErYSpGjGF2iJiY9JfEUlXgxHyaFzQWnKckEqrqIiASE0sUxEoBzRZ8KiLpqDuhluJgGmzMGaiHOweMtZcaqOM4PNKlysSShmYKQgj4OugUJ5EaROiPYjbOkNcwWgAKKHw9jnAeiGHhACA7CQwrcs+Em6b6BtkImk8Wc9No4nMIWEKNfnU5JBeoOBGimFdLaWSTKg2ktS1JQQaipo0Ig6K9ZQtCzHvI2TaIuQoXFINN5f1wNXcnzsB70GJrYwWntUwqU0slbYjqu0kEYoKalQU5R4pR/KqOBG5USEjGm2E5Pujv/bX5Nxa/83hOBxuE5G0zFIYC7whdHuIFpMFIFGF2OhdDSyeAvI4nb1IEcWWQbFoQ4KMqBTTJhFP3r1blVCYhyVsEcARHRHBdXAo/jIyeBQmXCBeI9eUgYoEDkBJQYjCPNVGW5CqaWsC1ZGcaE9I0mwL33E8/Yq8Mw7poUQO6QNSCkdZo76zwLKKhPrElXp70sma0ItcTOYoo5QCnHNCVg9eRSoiJIVN0h69Oz1arVbNlqbFwUPZ3c2oSfbpLo++KwY3KASGdiiVIgxuA0OVlbwthpDj8VjfXoCyTfGYkVaXIAyDPhxZU0SgSCFaVAlCbwTLzx/enR4fXVRQd4/Adm896N560L31oHvrQffWg+4R2O4R2O4R2O4R2O4R2O6tB91bD7q3HnRvPejeetC99aB760H31oPurQfdWw/2je8q7x7fm0dfx99GNHkTrqn3+vfeOP4vpen5eIhPvbM3/1VvZM+2YcTgGhs//vL+4m3/4vT4sP/h7PjtIT+cDwuT9HXwG82PPX53cvTh9PO70zf/2rX9FLPRd9d6S8N8TlcUpr3X08kN3Z1hfcfsgJ9G0OKcpoMJXdabnctHbdk7GX+7bp73vb1f9pod9OpNn5/q7b3XvTdH57V13TyP1HvNa3v9biRvPVK0HinvGSmWRqrW59StR5rWI23rka71SN/e8vdP0qc/5og+BqKvlx7nnt94ejW7I9LcaUm/YqWDfQf7PyXsK5bp+xUmmvIMl/3ji8/nZx8v+ue9xbt9dzf3Omx32H55lM4exwvKeEKDL6POBzofeIFpDX8cJxhcXo0nGPRqEqZfafJq+jWMXpXJ+J80ehXD7KtsnVtscIvZQyv9k841XmDGv+4azUN/i45Rv5/xakLDMfKk+bPFnR88GB5Y5wMv1weOz35+f/FxyQuaZxpfXdcnW6fjaRh2HrGrR4hn9QjeecQje8Rt1TADEHKkis0fcwXR1Q5dcPjzusL/vO+ff35z9PF02RFu26NzR5jMMPXnDgolDK87V+hc4Ydc4bz/oX900Vv++sSvFRWv5hCBM9zB4z8vS5o7WecQ/zkOcXGKYZsc4i44/L/2h+Ww0gWIzh8af/g0O3T9zjJ9D2n6cUqX9dUsgEmajif/uANfSnR1h5rZF+FsWXwkQxdFWqukki5aKYd1UhFbsR+f65f8Fn1xOP5Gk92utvjusx2vNhqPTu4usnTBWy+ZX3H+8REUbJoUDym4erm7x6mt2+tyN6UMvtep3eWiSzoasro+WaMbUZpnunHRxuz4WzfrkEKefRG23fWUtGVvm+bxTRzSCQ13UG/3Sfz0x/8Bd2yFTT57AAA='
 [byte[]]$packed=[Convert]::FromBase64String($encoded)
 Need-CldRelation ($packed.Length-eq3785 -and (Cld-RelationEqual ([Convert]::ToBase64String($packed)) $encoded) -and
  (Cld-RelationEqual (Cld-TestHash $packed) 'ceceb9242b2be111f6e512c05e4dff21f09e926d4adcc874fec6812d2b80bc50')) 'FIXTURE_PIN'
 [byte[]]$raw=[byte[]]::new(31550)
 Need-CldRelation ($null-eq$script:CldFixtureOwner) 'FIXTURE_OWNER'
 $script:CldFixtureOwner=New-CldMemoryOwner
 $o=$script:CldFixtureOwner
 try{
  Cld-MemoryStep $o 'EMPTY' 'PARENT_RESERVED'
  $o.parent=[IO.MemoryStream]::new($packed,$false)
  Need-CldRelation ($null-ne$o.parent -and $o.parent.GetType()-eq[IO.MemoryStream]) 'FIXTURE_OWNER'
  Cld-MemoryStep $o 'PARENT_RESERVED' 'PARENT_HELD'
  Cld-MemoryStep $o 'PARENT_HELD' 'CHILD_RESERVED'
  $o.child=[IO.Compression.GZipStream]::new($o.parent,[IO.Compression.CompressionMode]::Decompress,$true)
  Need-CldRelation ($null-ne$o.child -and $o.child.GetType()-eq[IO.Compression.GZipStream]) 'FIXTURE_OWNER'
  Cld-MemoryStep $o 'CHILD_RESERVED' 'BOTH_HELD'
  $o.child.ReadExactly($raw,0,$raw.Length)
  Need-CldRelation ($o.child.ReadByte()-eq-1) 'FIXTURE_PIN'
  Cld-MemoryStep $o 'BOTH_HELD' 'READ_KNOWN'
  Cld-MemoryStep $o 'READ_KNOWN' 'CHILD_CLOSE_PENDING'
  $o.child.Dispose()
  Cld-MemoryStep $o 'CHILD_CLOSE_PENDING' 'PARENT_ONLY'
  $o.child=$null
  Cld-MemoryStep $o 'PARENT_ONLY' 'PARENT_CLOSE_PENDING'
  $o.parent.Dispose()
  Cld-MemoryStep $o 'PARENT_CLOSE_PENDING' 'RETIRED'
  $o.parent=$null
 }catch{
  $o.unknown=$true;throw 'FIXTURE_OWNER'
 }
 Need-CldRelation (Cld-RelationEqual (Cld-TestHash $raw) '0a677124c8bd1822e49f774b771795feba263a45800e864a9ad8c9d4c45e1723') 'FIXTURE_PIN'
 $json=[Text.Encoding]::ASCII.GetString($raw)
 return (ConvertFrom-Json -InputObject $json -AsHashtable -Depth 16)
}
function Cld-TestExactBody([byte[]]$body,$pin){
 Need-CldRelation ($pin.Count-eq2 -and $body.Length-eq$pin[0] -and
  (Cld-RelationEqual (Cld-TestHash $body) $pin[1])) 'FIXTURE_PIN'
}
function Test-CldArchiveRelation{
 $memory=Test-CldMemoryOwners
 $f=Cld-TestFixtures
 Need-CldRelation ((Cld-RelationEqual $script:CldFixtureOwner.phase 'RETIRED') -and
  -not $script:CldFixtureOwner.unknown -and $null-eq$script:CldFixtureOwner.parent -and
  $null-eq$script:CldFixtureOwner.child -and $memory.positive-eq1 -and $memory.refused-eq7) 'FIXTURE_RESULT'
 Need-CldRelation ($f.positive.Count-eq2 -and $f.negative.Count-eq32 -and $f.ownerCases.Count-eq10 -and
  $f.nameCases.Count-eq7) 'FIXTURE_PIN'
 $accepted=0;$refused=0;$ownerGood=0;$ownerBad=0;$nameGood=0;$nameBad=0
 [byte[]]$base=[Convert]::FromHexString($f.positive[0].hex)
 Cld-TestExactBody $base $f.positive[0].pin
 foreach($row in $f.positive){
  [byte[]]$body=[Convert]::FromHexString($row.hex)
  Cld-TestExactBody $body $row.pin
  $r=Read-CldArchiveRelation $body
  Need-CldRelation ($r.members-eq14 -and $r.objects-eq12 -and $r.pads-eq6 -and $r.metadata-eq854 -and
   $r.directorySymbols-eq24 -and $r.pairedMembers-eq11 -and $r.targetOrdinals.Count-eq11 -and
   -not $r.linkAdmission -and (Cld-RelationEqual $r.otherRelation 'UNASSESSED')) 'FIXTURE_RESULT'
  for($i=0;$i-lt11;$i++){Need-CldRelation ($r.targetOrdinals[$i]-eq$i) 'FIXTURE_RESULT'}
  $accepted++
 }
 foreach($row in $f.negative){
  if($row.Contains('hex')){[byte[]]$body=[Convert]::FromHexString($row.hex)}
  else{
   [byte[]]$body=[byte[]]$base.Clone()
   foreach($patch in $row.patches){
    [int]$p=$patch[0];[byte[]]$old=[Convert]::FromHexString($patch[1]);[byte[]]$new=[Convert]::FromHexString($patch[2])
    Need-CldRelation ($old.Length-eq$new.Length -and $p-ge0 -and $p-le($body.Length-$old.Length)) 'FIXTURE_PIN'
    for($i=0;$i-lt$old.Length;$i++){Need-CldRelation ($body[$p+$i]-eq$old[$i]) 'FIXTURE_PIN'}
    [Array]::Copy($new,0,$body,$p,$new.Length)
   }
  }
  Cld-TestExactBody $body $row.pin
  $reason='NO_REFUSAL'
  try{$null=Read-CldArchiveRelation $body}catch{$reason=$_.Exception.Message}
  Need-CldRelation (Cld-RelationEqual $reason $row.reason) 'FIXTURE_RESULT'
  $refused++
 }
 $owner=Assert-CldToyOwner $f.ownerBase
 Need-CldRelation ($owner.rows-eq11 -and $owner.relocations-eq12 -and $owner.knownRetire -and -not $owner.linkAdmission) 'FIXTURE_RESULT'
 $ownerGood++
 foreach($row in $f.ownerCases){
  $reason='NO_REFUSAL'
  try{$null=Assert-CldToyOwner $row.packet}catch{$reason=$_.Exception.Message}
  Need-CldRelation (Cld-RelationEqual $reason $row.expected) 'FIXTURE_RESULT'
  $ownerBad++
 }
 foreach($row in $f.nameCases){
  [byte[]]$body=[Convert]::FromHexString($row.hex);$reason='NO_REFUSAL'
  try{$r=Cld-RelationName $body 0 $body.Length 'DIRECTORY_SHAPE' $row.directory}
  catch{$reason=$_.Exception.Message}
  if($row.accept){
   Need-CldRelation ((Cld-RelationEqual $reason 'NO_REFUSAL') -and $r.next-eq$body.Length -and $body[0]-eq127) 'FIXTURE_RESULT'
   $nameGood++
  }else{
   Need-CldRelation (Cld-RelationEqual $reason 'DIRECTORY_SHAPE') 'FIXTURE_RESULT';$nameBad++
  }
 }
 Need-CldRelation ($accepted-eq2 -and $refused-eq32 -and $ownerGood-eq1 -and $ownerBad-eq10 -and
  $nameGood-eq2 -and $nameBad-eq5) 'FIXTURE_RESULT'
 Need-CldRelation (Cld-RelationEqual (Cld-TestHash $base) $f.positive[0].pin[1]) 'FIXTURE_PIN'
 Write-Output 'FLITZ_FS_CFAPI_CLDAPI_OBJ11_RELATION_R0_PURE PASS archivePositive=2 archiveRefused=32 ownerPositive=1 ownerRefused=10 opaqueNamePositive=2 opaqueNameRefused=5 memoryPositive=1 memoryRefused=7 targetPairs=11 relocations=12 sameHeldActual=NO archiveStock=NO linkAdmission=NO native=NO raw=NO'
}


# Exact same-epoch relation join. The production facts are derived below from
# the current held/owned records; an invented packet never grants authority.
function Get-CfapiSameHeldJoinState($f){
    $x=$f.object;$a=$f.archive
    if($f.directCount -ne 2 -or $f.ordinal -ne 1 -or $f.directKnown.Count -ne 2 -or
       $f.directKnown[0] -isnot [bool] -or -not $f.directKnown[0] -or $f.directKnown[1] -isnot [bool] -or -not $f.directKnown[1]){return 'DIRECT_STATE'}
    if($f.objectRole -cne 'OBJ1' -or $f.archiveRole -cne 'CLDAPI_LIB'){return 'ROLE_ID'}
    if($f.recordInHeld.Count -ne 2 -or $f.sameOwnedRecord.Count -ne 2 -or -not $f.recordInHeld[0] -or -not $f.recordInHeld[1] -or
       -not $f.sameOwnedRecord[0] -or -not $f.sameOwnedRecord[1] -or -not $f.distinctRecords -or -not $f.distinctStreams -or
       -not $f.distinctPaths -or -not $f.epochCurrent){return 'OWNER_BASIS'}
    if($f.objectBefore -cnotmatch '\A[0-9a-f]{64}\z' -or $f.objectBefore -cne $f.objectAfter -or
       $f.archiveBefore -cne 'd04c000e707cd70b48e8ea0997b18c9b3dfb84c6d216b2050fdf43d151591994' -or
       $f.archiveAfter -cne $f.archiveBefore -or $f.archiveExtent -ne 13084){return 'OWNER_REPEAT'}
    if(-not $f.objectArrayKnown -or -not $f.archiveArrayKnown -or -not $f.noArrayOverlap){return 'ARRAY_OWNER'}
    if($x.bare -ne 11 -or $x.imported -ne 0 -or $x.targetReferences -ne 12 -or -not $x.exactEleven -or -not $x.relocationRelationOnly){return 'OBJECT_SHAPE'}
    $expected=Cld-RelationCounts
    if($x.counts.Count -ne 11){return 'OBJECT_COUNTS'}
    for($i=0;$i -lt 11;$i++){if($x.counts[$i] -ne $expected[$i]){return 'OBJECT_COUNTS'}}
    if($a.members -ne 55 -or $a.objects -ne 53 -or $a.pads -ne 24 -or $a.metadata -ne 3332 -or $a.pairedMembers -ne 11 -or
       $a.directorySymbols -lt 22 -or $a.directorySymbols -gt 1024 -or $a.otherRelation -cne 'UNASSESSED'){return 'ARCHIVE_SHAPE'}
    if($a.targetOrdinals.Count -ne 11){return 'TARGET_ROSTER'}
    for($i=0;$i -lt 11;$i++){if($a.targetOrdinals[$i] -ne $i){return 'TARGET_ROSTER'}}
    if($x.linkAdmission -isnot [bool] -or $x.linkAdmission -or $a.linkAdmission -isnot [bool] -or $a.linkAdmission){return 'RELATION_ADMISSION'}
    if($f.unknown){return 'RETIRE_STATE'}
    if($f.stage -ceq 'HELD_JOIN'){
        if($f.closeAttempted -or $f.allCloseKnown -or $f.namedMarksRepeated){return 'RETIRE_STATE'}
        return 'RELATION_HELD'
    }
    if($f.stage -ceq 'OBSERVED'){
        if(-not $f.closeAttempted -or -not $f.allCloseKnown){return 'RETIRE_STATE'}
        if(-not $f.namedMarksRepeated){return 'POST_MARK'}
        return 'RELATION_OBSERVED'
    }
    return 'RETIRE_STATE'
}
function Test-CfapiSameHeldJoin{
    # Exact preregistered invented rows, no stock read, process, file, compile or provider.
    $raw=[Convert]::FromBase64String('eyJzY29wZSI6IkZyb3plbiBpbnZlbnRlZCBzYW1lLWVwb2NoIHJlbGF0aW9uIGpvaW4gcGhhc2UtY29udHJvbCByb3dzIGJlZm9yZSBpbXBsZW1lbnRhdGlvbi4gRmFjdCBib29sZWFucyBhcmUgc3ludGhldGljIG1vZGVsIGlucHV0cyBvbmx5LCBuZXZlciBhY3R1YWwgbmF0aXZlIG93bmVyIGF1dGhvcml0eS4gUHJvZHVjdGlvbiBtdXN0IGRlcml2ZSB0aGVtIGV4Y2x1c2l2ZWx5IGZyb20gc2FtZSBoZWxkIG9iamVjdCBhbmQgbGlicmFyeSBzbG90cyBhbmQga25vd24gYWdncmVnYXRlIGNsb3NlLiIsIm9sZFByb3ZlbmFuY2UiOiJQcmlvciBzZXBhcmF0ZSAvY8OXMiBvYmplY3QxMSBhbmQgQ2xkQXBpIGFyY2hpdmUgbWV0YWRhdGEsIGxhdGVzdCBwcmlvciBwdXJlIHBhcnNlciBjb250cm9scy4gTm8gcHJldmlvdXMgb2JqZWN0IGJ5dGVzIGF2YWlsYWJsZSBvciByZXVzZS4gU3ludGhldGljIGZyZXNoIG9iamVjdCBkaWdlc3RzIGludGVudGlvbmFsbHkgZGlmZmVyIGJldHdlZW4gcG9zaXRpdmUgcm93cywgYWN0dWFsIG9sZCBvYmplY3QgcGluIGlzIG5vdCBhdXRob3JpdHkuIiwidGFyZ2V0TmFtZXMiOlsiQ2ZDb25uZWN0U3luY1Jvb3QiLCJDZkRpc2Nvbm5lY3RTeW5jUm9vdCIsIkNmRXhlY3V0ZSIsIkNmR2V0U3luY1Jvb3RJbmZvQnlIYW5kbGUiLCJDZkNyZWF0ZVBsYWNlaG9sZGVycyIsIkNmRGVoeWRyYXRlUGxhY2Vob2xkZXIiLCJDZkdldFBsYWNlaG9sZGVySW5mbyIsIkNmR2V0UGxhY2Vob2xkZXJSYW5nZUluZm8iLCJDZkdldFBsYXRmb3JtSW5mbyIsIkNmUmVnaXN0ZXJTeW5jUm9vdCIsIkNmVW5yZWdpc3RlclN5bmNSb290Il0sImNvdW50VmVjdG9yIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZ2VvbWV0cnkiOnsiYXJjaGl2ZSI6MTMwODQsInNoYTI1NiI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiYWN0dWFsRGlyZWN0b3J5U3ltYm9scyI6IlVOQVNTRVNTRUQsIG11c3QgYmUgZnJlc2hseSBvYnNlcnZlZCwgbm8gaW52ZW50ZWQgMjQgcGluIn0sInJvd3MiOlt7ImlkIjoiZXhhY3QtcHJlLXJldGlyZW1lbnQiLCJleHBlY3RlZCI6IlJFTEFUSU9OX0hFTEQiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjpmYWxzZX19LHsiaWQiOiJleGFjdC1wb3N0LXJldGlyZW1lbnQiLCJleHBlY3RlZCI6IlJFTEFUSU9OX09CU0VSVkVEIiwiZmFjdHMiOnsiZGlyZWN0Q291bnQiOjIsIm9yZGluYWwiOjEsImRpcmVjdEtub3duIjpbdHJ1ZSx0cnVlXSwib2JqZWN0Um9sZSI6Ik9CSjEiLCJhcmNoaXZlUm9sZSI6IkNMREFQSV9MSUIiLCJyZWNvcmRJbkhlbGQiOlt0cnVlLHRydWVdLCJzYW1lT3duZWRSZWNvcmQiOlt0cnVlLHRydWVdLCJkaXN0aW5jdFJlY29yZHMiOnRydWUsImRpc3RpbmN0U3RyZWFtcyI6dHJ1ZSwiZGlzdGluY3RQYXRocyI6dHJ1ZSwiZXBvY2hDdXJyZW50Ijp0cnVlLCJvYmplY3RCZWZvcmUiOiJhM2FiYTMzMDZmM2NjMGY1ZGExYjc3NDJiMjM3NzczODBlY2UwZWIxYTU1M2YwNjQyN2M4MTFkZmIxYjRlNTRjIiwib2JqZWN0QWZ0ZXIiOiJhM2FiYTMzMDZmM2NjMGY1ZGExYjc3NDJiMjM3NzczODBlY2UwZWIxYTU1M2YwNjQyN2M4MTFkZmIxYjRlNTRjIiwiYXJjaGl2ZUJlZm9yZSI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlQWZ0ZXIiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUV4dGVudCI6MTMwODQsIm9iamVjdEFycmF5S25vd24iOnRydWUsImFyY2hpdmVBcnJheUtub3duIjp0cnVlLCJub0FycmF5T3ZlcmxhcCI6dHJ1ZSwib2JqZWN0Ijp7ImJhcmUiOjExLCJpbXBvcnRlZCI6MCwidGFyZ2V0UmVmZXJlbmNlcyI6MTIsImNvdW50cyI6WzEsMSwxLDIsMSwxLDEsMSwxLDEsMV0sImV4YWN0RWxldmVuIjp0cnVlLCJyZWxvY2F0aW9uUmVsYXRpb25Pbmx5Ijp0cnVlLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sImFyY2hpdmUiOnsibWVtYmVycyI6NTUsIm9iamVjdHMiOjUzLCJwYWRzIjoyNCwibWV0YWRhdGEiOjMzMzIsImRpcmVjdG9yeVN5bWJvbHMiOjI0LCJwYWlyZWRNZW1iZXJzIjoxMSwidGFyZ2V0T3JkaW5hbHMiOlswLDEsMiwzLDQsNSw2LDcsOCw5LDEwXSwib3RoZXJSZWxhdGlvbiI6IlVOQVNTRVNTRUQiLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sInN0YWdlIjoiT0JTRVJWRUQiLCJhbGxDbG9zZUtub3duIjp0cnVlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOnRydWUsInVua25vd24iOmZhbHNlLCJjbG9zZUF0dGVtcHRlZCI6dHJ1ZX19LHsiaWQiOiJvbmUtZGlyZWN0LW9ubHkiLCJleHBlY3RlZCI6IkRJUkVDVF9TVEFURSIsImZhY3RzIjp7ImRpcmVjdENvdW50IjoxLCJvcmRpbmFsIjoxLCJkaXJlY3RLbm93biI6W3RydWUsdHJ1ZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJDTERBUElfTElCIiwicmVjb3JkSW5IZWxkIjpbdHJ1ZSx0cnVlXSwic2FtZU93bmVkUmVjb3JkIjpbdHJ1ZSx0cnVlXSwiZGlzdGluY3RSZWNvcmRzIjp0cnVlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOnRydWUsImVwb2NoQ3VycmVudCI6dHJ1ZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsxLDEsMSwyLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6dHJ1ZSwicmVsb2NhdGlvblJlbGF0aW9uT25seSI6dHJ1ZSwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJhcmNoaXZlIjp7Im1lbWJlcnMiOjU1LCJvYmplY3RzIjo1MywicGFkcyI6MjQsIm1ldGFkYXRhIjozMzMyLCJkaXJlY3RvcnlTeW1ib2xzIjoyNCwicGFpcmVkTWVtYmVycyI6MTEsInRhcmdldE9yZGluYWxzIjpbMCwxLDIsMyw0LDUsNiw3LDgsOSwxMF0sIm90aGVyUmVsYXRpb24iOiJVTkFTU0VTU0VEIiwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJzdGFnZSI6IkhFTERfSk9JTiIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6Indyb25nLWRpcmVjdC1vcmRpbmFsIiwiZXhwZWN0ZWQiOiJESVJFQ1RfU1RBVEUiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MCwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjpmYWxzZX19LHsiaWQiOiJkaXJlY3Qtb3duZXItdW5rbm93biIsImV4cGVjdGVkIjoiRElSRUNUX1NUQVRFIiwiZmFjdHMiOnsiZGlyZWN0Q291bnQiOjIsIm9yZGluYWwiOjEsImRpcmVjdEtub3duIjpbdHJ1ZSxmYWxzZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJDTERBUElfTElCIiwicmVjb3JkSW5IZWxkIjpbdHJ1ZSx0cnVlXSwic2FtZU93bmVkUmVjb3JkIjpbdHJ1ZSx0cnVlXSwiZGlzdGluY3RSZWNvcmRzIjp0cnVlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOnRydWUsImVwb2NoQ3VycmVudCI6dHJ1ZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsxLDEsMSwyLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6dHJ1ZSwicmVsb2NhdGlvblJlbGF0aW9uT25seSI6dHJ1ZSwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJhcmNoaXZlIjp7Im1lbWJlcnMiOjU1LCJvYmplY3RzIjo1MywicGFkcyI6MjQsIm1ldGFkYXRhIjozMzMyLCJkaXJlY3RvcnlTeW1ib2xzIjoyNCwicGFpcmVkTWVtYmVycyI6MTEsInRhcmdldE9yZGluYWxzIjpbMCwxLDIsMyw0LDUsNiw3LDgsOSwxMF0sIm90aGVyUmVsYXRpb24iOiJVTkFTU0VTU0VEIiwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJzdGFnZSI6IkhFTERfSk9JTiIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6Im9iamVjdC1yb2xlLXN1YnN0aXR1dGUiLCJleHBlY3RlZCI6IlJPTEVfSUQiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMCIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjpmYWxzZX19LHsiaWQiOiJhcmNoaXZlLXJvbGUtc3Vic3RpdHV0ZSIsImV4cGVjdGVkIjoiUk9MRV9JRCIsImZhY3RzIjp7ImRpcmVjdENvdW50IjoyLCJvcmRpbmFsIjoxLCJkaXJlY3RLbm93biI6W3RydWUsdHJ1ZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJPVEhFUl9MSUIiLCJyZWNvcmRJbkhlbGQiOlt0cnVlLHRydWVdLCJzYW1lT3duZWRSZWNvcmQiOlt0cnVlLHRydWVdLCJkaXN0aW5jdFJlY29yZHMiOnRydWUsImRpc3RpbmN0U3RyZWFtcyI6dHJ1ZSwiZGlzdGluY3RQYXRocyI6dHJ1ZSwiZXBvY2hDdXJyZW50Ijp0cnVlLCJvYmplY3RCZWZvcmUiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0Iiwib2JqZWN0QWZ0ZXIiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0IiwiYXJjaGl2ZUJlZm9yZSI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlQWZ0ZXIiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUV4dGVudCI6MTMwODQsIm9iamVjdEFycmF5S25vd24iOnRydWUsImFyY2hpdmVBcnJheUtub3duIjp0cnVlLCJub0FycmF5T3ZlcmxhcCI6dHJ1ZSwib2JqZWN0Ijp7ImJhcmUiOjExLCJpbXBvcnRlZCI6MCwidGFyZ2V0UmVmZXJlbmNlcyI6MTIsImNvdW50cyI6WzEsMSwxLDIsMSwxLDEsMSwxLDEsMV0sImV4YWN0RWxldmVuIjp0cnVlLCJyZWxvY2F0aW9uUmVsYXRpb25Pbmx5Ijp0cnVlLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sImFyY2hpdmUiOnsibWVtYmVycyI6NTUsIm9iamVjdHMiOjUzLCJwYWRzIjoyNCwibWV0YWRhdGEiOjMzMzIsImRpcmVjdG9yeVN5bWJvbHMiOjI0LCJwYWlyZWRNZW1iZXJzIjoxMSwidGFyZ2V0T3JkaW5hbHMiOlswLDEsMiwzLDQsNSw2LDcsOCw5LDEwXSwib3RoZXJSZWxhdGlvbiI6IlVOQVNTRVNTRUQiLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sInN0YWdlIjoiSEVMRF9KT0lOIiwiYWxsQ2xvc2VLbm93biI6ZmFsc2UsIm5hbWVkTWFya3NSZXBlYXRlZCI6ZmFsc2UsInVua25vd24iOmZhbHNlLCJjbG9zZUF0dGVtcHRlZCI6ZmFsc2V9fSx7ImlkIjoicm9sZS1taXNzaW5nLWhlbGQiLCJleHBlY3RlZCI6Ik9XTkVSX0JBU0lTIiwiZmFjdHMiOnsiZGlyZWN0Q291bnQiOjIsIm9yZGluYWwiOjEsImRpcmVjdEtub3duIjpbdHJ1ZSx0cnVlXSwib2JqZWN0Um9sZSI6Ik9CSjEiLCJhcmNoaXZlUm9sZSI6IkNMREFQSV9MSUIiLCJyZWNvcmRJbkhlbGQiOlt0cnVlLGZhbHNlXSwic2FtZU93bmVkUmVjb3JkIjpbdHJ1ZSx0cnVlXSwiZGlzdGluY3RSZWNvcmRzIjp0cnVlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOnRydWUsImVwb2NoQ3VycmVudCI6dHJ1ZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsxLDEsMSwyLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6dHJ1ZSwicmVsb2NhdGlvblJlbGF0aW9uT25seSI6dHJ1ZSwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJhcmNoaXZlIjp7Im1lbWJlcnMiOjU1LCJvYmplY3RzIjo1MywicGFkcyI6MjQsIm1ldGFkYXRhIjozMzMyLCJkaXJlY3RvcnlTeW1ib2xzIjoyNCwicGFpcmVkTWVtYmVycyI6MTEsInRhcmdldE9yZGluYWxzIjpbMCwxLDIsMyw0LDUsNiw3LDgsOSwxMF0sIm90aGVyUmVsYXRpb24iOiJVTkFTU0VTU0VEIiwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJzdGFnZSI6IkhFTERfSk9JTiIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6Im93bmVyLXJlY29yZC1zdWJzdGl0dXRlIiwiZXhwZWN0ZWQiOiJPV05FUl9CQVNJUyIsImZhY3RzIjp7ImRpcmVjdENvdW50IjoyLCJvcmRpbmFsIjoxLCJkaXJlY3RLbm93biI6W3RydWUsdHJ1ZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJDTERBUElfTElCIiwicmVjb3JkSW5IZWxkIjpbdHJ1ZSx0cnVlXSwic2FtZU93bmVkUmVjb3JkIjpbZmFsc2UsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjpmYWxzZX19LHsiaWQiOiJyZWNvcmQtYWxpYXMiLCJleHBlY3RlZCI6Ik9XTkVSX0JBU0lTIiwiZmFjdHMiOnsiZGlyZWN0Q291bnQiOjIsIm9yZGluYWwiOjEsImRpcmVjdEtub3duIjpbdHJ1ZSx0cnVlXSwib2JqZWN0Um9sZSI6Ik9CSjEiLCJhcmNoaXZlUm9sZSI6IkNMREFQSV9MSUIiLCJyZWNvcmRJbkhlbGQiOlt0cnVlLHRydWVdLCJzYW1lT3duZWRSZWNvcmQiOlt0cnVlLHRydWVdLCJkaXN0aW5jdFJlY29yZHMiOmZhbHNlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOnRydWUsImVwb2NoQ3VycmVudCI6dHJ1ZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsxLDEsMSwyLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6dHJ1ZSwicmVsb2NhdGlvblJlbGF0aW9uT25seSI6dHJ1ZSwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJhcmNoaXZlIjp7Im1lbWJlcnMiOjU1LCJvYmplY3RzIjo1MywicGFkcyI6MjQsIm1ldGFkYXRhIjozMzMyLCJkaXJlY3RvcnlTeW1ib2xzIjoyNCwicGFpcmVkTWVtYmVycyI6MTEsInRhcmdldE9yZGluYWxzIjpbMCwxLDIsMyw0LDUsNiw3LDgsOSwxMF0sIm90aGVyUmVsYXRpb24iOiJVTkFTU0VTU0VEIiwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJzdGFnZSI6IkhFTERfSk9JTiIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6InN0cmVhbS1hbGlhcyIsImV4cGVjdGVkIjoiT1dORVJfQkFTSVMiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjpmYWxzZSwiZGlzdGluY3RQYXRocyI6dHJ1ZSwiZXBvY2hDdXJyZW50Ijp0cnVlLCJvYmplY3RCZWZvcmUiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0Iiwib2JqZWN0QWZ0ZXIiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0IiwiYXJjaGl2ZUJlZm9yZSI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlQWZ0ZXIiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUV4dGVudCI6MTMwODQsIm9iamVjdEFycmF5S25vd24iOnRydWUsImFyY2hpdmVBcnJheUtub3duIjp0cnVlLCJub0FycmF5T3ZlcmxhcCI6dHJ1ZSwib2JqZWN0Ijp7ImJhcmUiOjExLCJpbXBvcnRlZCI6MCwidGFyZ2V0UmVmZXJlbmNlcyI6MTIsImNvdW50cyI6WzEsMSwxLDIsMSwxLDEsMSwxLDEsMV0sImV4YWN0RWxldmVuIjp0cnVlLCJyZWxvY2F0aW9uUmVsYXRpb25Pbmx5Ijp0cnVlLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sImFyY2hpdmUiOnsibWVtYmVycyI6NTUsIm9iamVjdHMiOjUzLCJwYWRzIjoyNCwibWV0YWRhdGEiOjMzMzIsImRpcmVjdG9yeVN5bWJvbHMiOjI0LCJwYWlyZWRNZW1iZXJzIjoxMSwidGFyZ2V0T3JkaW5hbHMiOlswLDEsMiwzLDQsNSw2LDcsOCw5LDEwXSwib3RoZXJSZWxhdGlvbiI6IlVOQVNTRVNTRUQiLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sInN0YWdlIjoiSEVMRF9KT0lOIiwiYWxsQ2xvc2VLbm93biI6ZmFsc2UsIm5hbWVkTWFya3NSZXBlYXRlZCI6ZmFsc2UsInVua25vd24iOmZhbHNlLCJjbG9zZUF0dGVtcHRlZCI6ZmFsc2V9fSx7ImlkIjoibGV4aWNhbC1wYXRoLWFsaWFzIiwiZXhwZWN0ZWQiOiJPV05FUl9CQVNJUyIsImZhY3RzIjp7ImRpcmVjdENvdW50IjoyLCJvcmRpbmFsIjoxLCJkaXJlY3RLbm93biI6W3RydWUsdHJ1ZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJDTERBUElfTElCIiwicmVjb3JkSW5IZWxkIjpbdHJ1ZSx0cnVlXSwic2FtZU93bmVkUmVjb3JkIjpbdHJ1ZSx0cnVlXSwiZGlzdGluY3RSZWNvcmRzIjp0cnVlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOmZhbHNlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjpmYWxzZX19LHsiaWQiOiJwcmlvci1lcG9jaC1wYWNrZXQiLCJleHBlY3RlZCI6Ik9XTkVSX0JBU0lTIiwiZmFjdHMiOnsiZGlyZWN0Q291bnQiOjIsIm9yZGluYWwiOjEsImRpcmVjdEtub3duIjpbdHJ1ZSx0cnVlXSwib2JqZWN0Um9sZSI6Ik9CSjEiLCJhcmNoaXZlUm9sZSI6IkNMREFQSV9MSUIiLCJyZWNvcmRJbkhlbGQiOlt0cnVlLHRydWVdLCJzYW1lT3duZWRSZWNvcmQiOlt0cnVlLHRydWVdLCJkaXN0aW5jdFJlY29yZHMiOnRydWUsImRpc3RpbmN0U3RyZWFtcyI6dHJ1ZSwiZGlzdGluY3RQYXRocyI6dHJ1ZSwiZXBvY2hDdXJyZW50IjpmYWxzZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsxLDEsMSwyLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6dHJ1ZSwicmVsb2NhdGlvblJlbGF0aW9uT25seSI6dHJ1ZSwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJhcmNoaXZlIjp7Im1lbWJlcnMiOjU1LCJvYmplY3RzIjo1MywicGFkcyI6MjQsIm1ldGFkYXRhIjozMzMyLCJkaXJlY3RvcnlTeW1ib2xzIjoyNCwicGFpcmVkTWVtYmVycyI6MTEsInRhcmdldE9yZGluYWxzIjpbMCwxLDIsMyw0LDUsNiw3LDgsOSwxMF0sIm90aGVyUmVsYXRpb24iOiJVTkFTU0VTU0VEIiwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJzdGFnZSI6IkhFTERfSk9JTiIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6Im9iamVjdC1yZXBlYXQtbWlzbWF0Y2giLCJleHBlY3RlZCI6Ik9XTkVSX1JFUEVBVCIsImZhY3RzIjp7ImRpcmVjdENvdW50IjoyLCJvcmRpbmFsIjoxLCJkaXJlY3RLbm93biI6W3RydWUsdHJ1ZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJDTERBUElfTElCIiwicmVjb3JkSW5IZWxkIjpbdHJ1ZSx0cnVlXSwic2FtZU93bmVkUmVjb3JkIjpbdHJ1ZSx0cnVlXSwiZGlzdGluY3RSZWNvcmRzIjp0cnVlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOnRydWUsImVwb2NoQ3VycmVudCI6dHJ1ZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiZTEyOWMyNWZmNmMzMDZhYjA5ZTQ4ODMyNGQ2OTU4MDA3NGUwZWE0ZjIzNmE5ZDhlMGYyMDVmZDQwNmQ5ZTljZCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsxLDEsMSwyLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6dHJ1ZSwicmVsb2NhdGlvblJlbGF0aW9uT25seSI6dHJ1ZSwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJhcmNoaXZlIjp7Im1lbWJlcnMiOjU1LCJvYmplY3RzIjo1MywicGFkcyI6MjQsIm1ldGFkYXRhIjozMzMyLCJkaXJlY3RvcnlTeW1ib2xzIjoyNCwicGFpcmVkTWVtYmVycyI6MTEsInRhcmdldE9yZGluYWxzIjpbMCwxLDIsMyw0LDUsNiw3LDgsOSwxMF0sIm90aGVyUmVsYXRpb24iOiJVTkFTU0VTU0VEIiwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJzdGFnZSI6IkhFTERfSk9JTiIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6ImFyY2hpdmUtcmVwZWF0LW1pc21hdGNoIiwiZXhwZWN0ZWQiOiJPV05FUl9SRVBFQVQiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6IjIzZjNlMWU3YWI2YmI3ZGU3MmZlYTEwZDA3ODA2YWE1ZDYzNmI4ZDFjZGZmOWU5ZmZkMDYwYmM4MTAzMDEzZDQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjpmYWxzZX19LHsiaWQiOiJhcmNoaXZlLXN0b2NrLXBpbi1taXNtYXRjaC1ib3RoIiwiZXhwZWN0ZWQiOiJPV05FUl9SRVBFQVQiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZWNjNWY4OTIxMjg0YzRjMDg1MzIyOTY5M2FhZmMxZmY5ZmY0MGZhMjk3ODcwNDdmN2U5MjUwZjI3ZWFmZDRiNCIsImFyY2hpdmVBZnRlciI6ImVjYzVmODkyMTI4NGM0YzA4NTMyMjk2OTNhYWZjMWZmOWZmNDBmYTI5Nzg3MDQ3ZjdlOTI1MGYyN2VhZmQ0YjQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjpmYWxzZX19LHsiaWQiOiJhcmNoaXZlLWV4dGVudC1taXNtYXRjaCIsImV4cGVjdGVkIjoiT1dORVJfUkVQRUFUIiwiZmFjdHMiOnsiZGlyZWN0Q291bnQiOjIsIm9yZGluYWwiOjEsImRpcmVjdEtub3duIjpbdHJ1ZSx0cnVlXSwib2JqZWN0Um9sZSI6Ik9CSjEiLCJhcmNoaXZlUm9sZSI6IkNMREFQSV9MSUIiLCJyZWNvcmRJbkhlbGQiOlt0cnVlLHRydWVdLCJzYW1lT3duZWRSZWNvcmQiOlt0cnVlLHRydWVdLCJkaXN0aW5jdFJlY29yZHMiOnRydWUsImRpc3RpbmN0U3RyZWFtcyI6dHJ1ZSwiZGlzdGluY3RQYXRocyI6dHJ1ZSwiZXBvY2hDdXJyZW50Ijp0cnVlLCJvYmplY3RCZWZvcmUiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0Iiwib2JqZWN0QWZ0ZXIiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0IiwiYXJjaGl2ZUJlZm9yZSI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlQWZ0ZXIiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUV4dGVudCI6MTMwODUsIm9iamVjdEFycmF5S25vd24iOnRydWUsImFyY2hpdmVBcnJheUtub3duIjp0cnVlLCJub0FycmF5T3ZlcmxhcCI6dHJ1ZSwib2JqZWN0Ijp7ImJhcmUiOjExLCJpbXBvcnRlZCI6MCwidGFyZ2V0UmVmZXJlbmNlcyI6MTIsImNvdW50cyI6WzEsMSwxLDIsMSwxLDEsMSwxLDEsMV0sImV4YWN0RWxldmVuIjp0cnVlLCJyZWxvY2F0aW9uUmVsYXRpb25Pbmx5Ijp0cnVlLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sImFyY2hpdmUiOnsibWVtYmVycyI6NTUsIm9iamVjdHMiOjUzLCJwYWRzIjoyNCwibWV0YWRhdGEiOjMzMzIsImRpcmVjdG9yeVN5bWJvbHMiOjI0LCJwYWlyZWRNZW1iZXJzIjoxMSwidGFyZ2V0T3JkaW5hbHMiOlswLDEsMiwzLDQsNSw2LDcsOCw5LDEwXSwib3RoZXJSZWxhdGlvbiI6IlVOQVNTRVNTRUQiLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sInN0YWdlIjoiSEVMRF9KT0lOIiwiYWxsQ2xvc2VLbm93biI6ZmFsc2UsIm5hbWVkTWFya3NSZXBlYXRlZCI6ZmFsc2UsInVua25vd24iOmZhbHNlLCJjbG9zZUF0dGVtcHRlZCI6ZmFsc2V9fSx7ImlkIjoib2JqZWN0LWFycmF5LXVua25vd24iLCJleHBlY3RlZCI6IkFSUkFZX09XTkVSIiwiZmFjdHMiOnsiZGlyZWN0Q291bnQiOjIsIm9yZGluYWwiOjEsImRpcmVjdEtub3duIjpbdHJ1ZSx0cnVlXSwib2JqZWN0Um9sZSI6Ik9CSjEiLCJhcmNoaXZlUm9sZSI6IkNMREFQSV9MSUIiLCJyZWNvcmRJbkhlbGQiOlt0cnVlLHRydWVdLCJzYW1lT3duZWRSZWNvcmQiOlt0cnVlLHRydWVdLCJkaXN0aW5jdFJlY29yZHMiOnRydWUsImRpc3RpbmN0U3RyZWFtcyI6dHJ1ZSwiZGlzdGluY3RQYXRocyI6dHJ1ZSwiZXBvY2hDdXJyZW50Ijp0cnVlLCJvYmplY3RCZWZvcmUiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0Iiwib2JqZWN0QWZ0ZXIiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0IiwiYXJjaGl2ZUJlZm9yZSI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlQWZ0ZXIiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUV4dGVudCI6MTMwODQsIm9iamVjdEFycmF5S25vd24iOmZhbHNlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsxLDEsMSwyLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6dHJ1ZSwicmVsb2NhdGlvblJlbGF0aW9uT25seSI6dHJ1ZSwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJhcmNoaXZlIjp7Im1lbWJlcnMiOjU1LCJvYmplY3RzIjo1MywicGFkcyI6MjQsIm1ldGFkYXRhIjozMzMyLCJkaXJlY3RvcnlTeW1ib2xzIjoyNCwicGFpcmVkTWVtYmVycyI6MTEsInRhcmdldE9yZGluYWxzIjpbMCwxLDIsMyw0LDUsNiw3LDgsOSwxMF0sIm90aGVyUmVsYXRpb24iOiJVTkFTU0VTU0VEIiwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJzdGFnZSI6IkhFTERfSk9JTiIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6ImFyY2hpdmUtYXJyYXktdW5rbm93biIsImV4cGVjdGVkIjoiQVJSQVlfT1dORVIiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOmZhbHNlLCJub0FycmF5T3ZlcmxhcCI6dHJ1ZSwib2JqZWN0Ijp7ImJhcmUiOjExLCJpbXBvcnRlZCI6MCwidGFyZ2V0UmVmZXJlbmNlcyI6MTIsImNvdW50cyI6WzEsMSwxLDIsMSwxLDEsMSwxLDEsMV0sImV4YWN0RWxldmVuIjp0cnVlLCJyZWxvY2F0aW9uUmVsYXRpb25Pbmx5Ijp0cnVlLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sImFyY2hpdmUiOnsibWVtYmVycyI6NTUsIm9iamVjdHMiOjUzLCJwYWRzIjoyNCwibWV0YWRhdGEiOjMzMzIsImRpcmVjdG9yeVN5bWJvbHMiOjI0LCJwYWlyZWRNZW1iZXJzIjoxMSwidGFyZ2V0T3JkaW5hbHMiOlswLDEsMiwzLDQsNSw2LDcsOCw5LDEwXSwib3RoZXJSZWxhdGlvbiI6IlVOQVNTRVNTRUQiLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sInN0YWdlIjoiSEVMRF9KT0lOIiwiYWxsQ2xvc2VLbm93biI6ZmFsc2UsIm5hbWVkTWFya3NSZXBlYXRlZCI6ZmFsc2UsInVua25vd24iOmZhbHNlLCJjbG9zZUF0dGVtcHRlZCI6ZmFsc2V9fSx7ImlkIjoib3ZlcmxhcHBpbmctYXJyYXktb3duZXJzIiwiZXhwZWN0ZWQiOiJBUlJBWV9PV05FUiIsImZhY3RzIjp7ImRpcmVjdENvdW50IjoyLCJvcmRpbmFsIjoxLCJkaXJlY3RLbm93biI6W3RydWUsdHJ1ZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJDTERBUElfTElCIiwicmVjb3JkSW5IZWxkIjpbdHJ1ZSx0cnVlXSwic2FtZU93bmVkUmVjb3JkIjpbdHJ1ZSx0cnVlXSwiZGlzdGluY3RSZWNvcmRzIjp0cnVlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOnRydWUsImVwb2NoQ3VycmVudCI6dHJ1ZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOmZhbHNlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjpmYWxzZX19LHsiaWQiOiJvYmplY3QtbWl4ZWQtaW1wb3J0IiwiZXhwZWN0ZWQiOiJPQkpFQ1RfU0hBUEUiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTAsImltcG9ydGVkIjoxLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjpmYWxzZX19LHsiaWQiOiJvYmplY3QtcmVsb2NhdGlvbi1jb3VudCIsImV4cGVjdGVkIjoiT0JKRUNUX0NPVU5UUyIsImZhY3RzIjp7ImRpcmVjdENvdW50IjoyLCJvcmRpbmFsIjoxLCJkaXJlY3RLbm93biI6W3RydWUsdHJ1ZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJDTERBUElfTElCIiwicmVjb3JkSW5IZWxkIjpbdHJ1ZSx0cnVlXSwic2FtZU93bmVkUmVjb3JkIjpbdHJ1ZSx0cnVlXSwiZGlzdGluY3RSZWNvcmRzIjp0cnVlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOnRydWUsImVwb2NoQ3VycmVudCI6dHJ1ZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsyLDEsMSwxLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6dHJ1ZSwicmVsb2NhdGlvblJlbGF0aW9uT25seSI6dHJ1ZSwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJhcmNoaXZlIjp7Im1lbWJlcnMiOjU1LCJvYmplY3RzIjo1MywicGFkcyI6MjQsIm1ldGFkYXRhIjozMzMyLCJkaXJlY3RvcnlTeW1ib2xzIjoyNCwicGFpcmVkTWVtYmVycyI6MTEsInRhcmdldE9yZGluYWxzIjpbMCwxLDIsMyw0LDUsNiw3LDgsOSwxMF0sIm90aGVyUmVsYXRpb24iOiJVTkFTU0VTU0VEIiwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJzdGFnZSI6IkhFTERfSk9JTiIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6Im9iamVjdC1leHRyYS10YXJnZXQiLCJleHBlY3RlZCI6Ik9CSkVDVF9TSEFQRSIsImZhY3RzIjp7ImRpcmVjdENvdW50IjoyLCJvcmRpbmFsIjoxLCJkaXJlY3RLbm93biI6W3RydWUsdHJ1ZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJDTERBUElfTElCIiwicmVjb3JkSW5IZWxkIjpbdHJ1ZSx0cnVlXSwic2FtZU93bmVkUmVjb3JkIjpbdHJ1ZSx0cnVlXSwiZGlzdGluY3RSZWNvcmRzIjp0cnVlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOnRydWUsImVwb2NoQ3VycmVudCI6dHJ1ZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsxLDEsMSwyLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6ZmFsc2UsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjpmYWxzZX19LHsiaWQiOiJhcmNoaXZlLW1lbWJlci1nZW9tZXRyeSIsImV4cGVjdGVkIjoiQVJDSElWRV9TSEFQRSIsImZhY3RzIjp7ImRpcmVjdENvdW50IjoyLCJvcmRpbmFsIjoxLCJkaXJlY3RLbm93biI6W3RydWUsdHJ1ZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJDTERBUElfTElCIiwicmVjb3JkSW5IZWxkIjpbdHJ1ZSx0cnVlXSwic2FtZU93bmVkUmVjb3JkIjpbdHJ1ZSx0cnVlXSwiZGlzdGluY3RSZWNvcmRzIjp0cnVlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOnRydWUsImVwb2NoQ3VycmVudCI6dHJ1ZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsxLDEsMSwyLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6dHJ1ZSwicmVsb2NhdGlvblJlbGF0aW9uT25seSI6dHJ1ZSwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJhcmNoaXZlIjp7Im1lbWJlcnMiOjU2LCJvYmplY3RzIjo1MywicGFkcyI6MjQsIm1ldGFkYXRhIjozMzMyLCJkaXJlY3RvcnlTeW1ib2xzIjoyNCwicGFpcmVkTWVtYmVycyI6MTEsInRhcmdldE9yZGluYWxzIjpbMCwxLDIsMyw0LDUsNiw3LDgsOSwxMF0sIm90aGVyUmVsYXRpb24iOiJVTkFTU0VTU0VEIiwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJzdGFnZSI6IkhFTERfSk9JTiIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6ImFyY2hpdmUtZHVwbGljYXRlLXRhcmdldC1vcmRpbmFsIiwiZXhwZWN0ZWQiOiJUQVJHRVRfUk9TVEVSIiwiZmFjdHMiOnsiZGlyZWN0Q291bnQiOjIsIm9yZGluYWwiOjEsImRpcmVjdEtub3duIjpbdHJ1ZSx0cnVlXSwib2JqZWN0Um9sZSI6Ik9CSjEiLCJhcmNoaXZlUm9sZSI6IkNMREFQSV9MSUIiLCJyZWNvcmRJbkhlbGQiOlt0cnVlLHRydWVdLCJzYW1lT3duZWRSZWNvcmQiOlt0cnVlLHRydWVdLCJkaXN0aW5jdFJlY29yZHMiOnRydWUsImRpc3RpbmN0U3RyZWFtcyI6dHJ1ZSwiZGlzdGluY3RQYXRocyI6dHJ1ZSwiZXBvY2hDdXJyZW50Ijp0cnVlLCJvYmplY3RCZWZvcmUiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0Iiwib2JqZWN0QWZ0ZXIiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0IiwiYXJjaGl2ZUJlZm9yZSI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlQWZ0ZXIiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUV4dGVudCI6MTMwODQsIm9iamVjdEFycmF5S25vd24iOnRydWUsImFyY2hpdmVBcnJheUtub3duIjp0cnVlLCJub0FycmF5T3ZlcmxhcCI6dHJ1ZSwib2JqZWN0Ijp7ImJhcmUiOjExLCJpbXBvcnRlZCI6MCwidGFyZ2V0UmVmZXJlbmNlcyI6MTIsImNvdW50cyI6WzEsMSwxLDIsMSwxLDEsMSwxLDEsMV0sImV4YWN0RWxldmVuIjp0cnVlLCJyZWxvY2F0aW9uUmVsYXRpb25Pbmx5Ijp0cnVlLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sImFyY2hpdmUiOnsibWVtYmVycyI6NTUsIm9iamVjdHMiOjUzLCJwYWRzIjoyNCwibWV0YWRhdGEiOjMzMzIsImRpcmVjdG9yeVN5bWJvbHMiOjI0LCJwYWlyZWRNZW1iZXJzIjoxMSwidGFyZ2V0T3JkaW5hbHMiOlswLDEsMiwzLDQsNSw1LDcsOCw5LDEwXSwib3RoZXJSZWxhdGlvbiI6IlVOQVNTRVNTRUQiLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sInN0YWdlIjoiSEVMRF9KT0lOIiwiYWxsQ2xvc2VLbm93biI6ZmFsc2UsIm5hbWVkTWFya3NSZXBlYXRlZCI6ZmFsc2UsInVua25vd24iOmZhbHNlLCJjbG9zZUF0dGVtcHRlZCI6ZmFsc2V9fSx7ImlkIjoiYXJjaGl2ZS1tZW1iZXItcGFpci1taXNzaW5nIiwiZXhwZWN0ZWQiOiJBUkNISVZFX1NIQVBFIiwiZmFjdHMiOnsiZGlyZWN0Q291bnQiOjIsIm9yZGluYWwiOjEsImRpcmVjdEtub3duIjpbdHJ1ZSx0cnVlXSwib2JqZWN0Um9sZSI6Ik9CSjEiLCJhcmNoaXZlUm9sZSI6IkNMREFQSV9MSUIiLCJyZWNvcmRJbkhlbGQiOlt0cnVlLHRydWVdLCJzYW1lT3duZWRSZWNvcmQiOlt0cnVlLHRydWVdLCJkaXN0aW5jdFJlY29yZHMiOnRydWUsImRpc3RpbmN0U3RyZWFtcyI6dHJ1ZSwiZGlzdGluY3RQYXRocyI6dHJ1ZSwiZXBvY2hDdXJyZW50Ijp0cnVlLCJvYmplY3RCZWZvcmUiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0Iiwib2JqZWN0QWZ0ZXIiOiIyMWZjYjZkYjA3NGRmOWZmODBlYzhiZmU3OGJiYmRlZDQ3ZWY3ZTU1MDk1NjZjZDZiZDE5ZWE0NmIzNWMxZTA0IiwiYXJjaGl2ZUJlZm9yZSI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlQWZ0ZXIiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUV4dGVudCI6MTMwODQsIm9iamVjdEFycmF5S25vd24iOnRydWUsImFyY2hpdmVBcnJheUtub3duIjp0cnVlLCJub0FycmF5T3ZlcmxhcCI6dHJ1ZSwib2JqZWN0Ijp7ImJhcmUiOjExLCJpbXBvcnRlZCI6MCwidGFyZ2V0UmVmZXJlbmNlcyI6MTIsImNvdW50cyI6WzEsMSwxLDIsMSwxLDEsMSwxLDEsMV0sImV4YWN0RWxldmVuIjp0cnVlLCJyZWxvY2F0aW9uUmVsYXRpb25Pbmx5Ijp0cnVlLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sImFyY2hpdmUiOnsibWVtYmVycyI6NTUsIm9iamVjdHMiOjUzLCJwYWRzIjoyNCwibWV0YWRhdGEiOjMzMzIsImRpcmVjdG9yeVN5bWJvbHMiOjI0LCJwYWlyZWRNZW1iZXJzIjoxMCwidGFyZ2V0T3JkaW5hbHMiOlswLDEsMiwzLDQsNSw2LDcsOCw5LDEwXSwib3RoZXJSZWxhdGlvbiI6IlVOQVNTRVNTRUQiLCJsaW5rQWRtaXNzaW9uIjpmYWxzZX0sInN0YWdlIjoiSEVMRF9KT0lOIiwiYWxsQ2xvc2VLbm93biI6ZmFsc2UsIm5hbWVkTWFya3NSZXBlYXRlZCI6ZmFsc2UsInVua25vd24iOmZhbHNlLCJjbG9zZUF0dGVtcHRlZCI6ZmFsc2V9fSx7ImlkIjoiZm9yZ2VkLWxpbmstYWRtaXNzaW9uIiwiZXhwZWN0ZWQiOiJSRUxBVElPTl9BRE1JU1NJT04iLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOnRydWV9LCJzdGFnZSI6IkhFTERfSk9JTiIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6ImNsYWltZWQtb2JzZXJ2ZWQtYmVmb3JlLWNsb3NlIiwiZXhwZWN0ZWQiOiJSRVRJUkVfU1RBVEUiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJPQlNFUlZFRCIsImFsbENsb3NlS25vd24iOmZhbHNlLCJuYW1lZE1hcmtzUmVwZWF0ZWQiOmZhbHNlLCJ1bmtub3duIjpmYWxzZSwiY2xvc2VBdHRlbXB0ZWQiOmZhbHNlfX0seyJpZCI6ImNsb3NlLXVua25vd24iLCJleHBlY3RlZCI6IlJFVElSRV9TVEFURSIsImZhY3RzIjp7ImRpcmVjdENvdW50IjoyLCJvcmRpbmFsIjoxLCJkaXJlY3RLbm93biI6W3RydWUsdHJ1ZV0sIm9iamVjdFJvbGUiOiJPQkoxIiwiYXJjaGl2ZVJvbGUiOiJDTERBUElfTElCIiwicmVjb3JkSW5IZWxkIjpbdHJ1ZSx0cnVlXSwic2FtZU93bmVkUmVjb3JkIjpbdHJ1ZSx0cnVlXSwiZGlzdGluY3RSZWNvcmRzIjp0cnVlLCJkaXN0aW5jdFN0cmVhbXMiOnRydWUsImRpc3RpbmN0UGF0aHMiOnRydWUsImVwb2NoQ3VycmVudCI6dHJ1ZSwib2JqZWN0QmVmb3JlIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsIm9iamVjdEFmdGVyIjoiMjFmY2I2ZGIwNzRkZjlmZjgwZWM4YmZlNzhiYmJkZWQ0N2VmN2U1NTA5NTY2Y2Q2YmQxOWVhNDZiMzVjMWUwNCIsImFyY2hpdmVCZWZvcmUiOiJkMDRjMDAwZTcwN2NkNzBiNDhlOGVhMDk5N2IxOGM5YjNkZmI4NGM2ZDIxNmIyMDUwZmRmNDNkMTUxNTkxOTk0IiwiYXJjaGl2ZUFmdGVyIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVFeHRlbnQiOjEzMDg0LCJvYmplY3RBcnJheUtub3duIjp0cnVlLCJhcmNoaXZlQXJyYXlLbm93biI6dHJ1ZSwibm9BcnJheU92ZXJsYXAiOnRydWUsIm9iamVjdCI6eyJiYXJlIjoxMSwiaW1wb3J0ZWQiOjAsInRhcmdldFJlZmVyZW5jZXMiOjEyLCJjb3VudHMiOlsxLDEsMSwyLDEsMSwxLDEsMSwxLDFdLCJleGFjdEVsZXZlbiI6dHJ1ZSwicmVsb2NhdGlvblJlbGF0aW9uT25seSI6dHJ1ZSwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJhcmNoaXZlIjp7Im1lbWJlcnMiOjU1LCJvYmplY3RzIjo1MywicGFkcyI6MjQsIm1ldGFkYXRhIjozMzMyLCJkaXJlY3RvcnlTeW1ib2xzIjoyNCwicGFpcmVkTWVtYmVycyI6MTEsInRhcmdldE9yZGluYWxzIjpbMCwxLDIsMyw0LDUsNiw3LDgsOSwxMF0sIm90aGVyUmVsYXRpb24iOiJVTkFTU0VTU0VEIiwibGlua0FkbWlzc2lvbiI6ZmFsc2V9LCJzdGFnZSI6Ik9CU0VSVkVEIiwiYWxsQ2xvc2VLbm93biI6ZmFsc2UsIm5hbWVkTWFya3NSZXBlYXRlZCI6ZmFsc2UsInVua25vd24iOnRydWUsImNsb3NlQXR0ZW1wdGVkIjp0cnVlfX0seyJpZCI6Im5hbWVkLXJlY2hlY2stbm90LWtub3duIiwiZXhwZWN0ZWQiOiJQT1NUX01BUksiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJPQlNFUlZFRCIsImFsbENsb3NlS25vd24iOnRydWUsIm5hbWVkTWFya3NSZXBlYXRlZCI6ZmFsc2UsInVua25vd24iOmZhbHNlLCJjbG9zZUF0dGVtcHRlZCI6dHJ1ZX19LHsiaWQiOiJyZXRpcmVtZW50LWF0dGVtcHQtYmVmb3JlLWhlbGQtcmVzdWx0IiwiZXhwZWN0ZWQiOiJSRVRJUkVfU1RBVEUiLCJmYWN0cyI6eyJkaXJlY3RDb3VudCI6Miwib3JkaW5hbCI6MSwiZGlyZWN0S25vd24iOlt0cnVlLHRydWVdLCJvYmplY3RSb2xlIjoiT0JKMSIsImFyY2hpdmVSb2xlIjoiQ0xEQVBJX0xJQiIsInJlY29yZEluSGVsZCI6W3RydWUsdHJ1ZV0sInNhbWVPd25lZFJlY29yZCI6W3RydWUsdHJ1ZV0sImRpc3RpbmN0UmVjb3JkcyI6dHJ1ZSwiZGlzdGluY3RTdHJlYW1zIjp0cnVlLCJkaXN0aW5jdFBhdGhzIjp0cnVlLCJlcG9jaEN1cnJlbnQiOnRydWUsIm9iamVjdEJlZm9yZSI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJvYmplY3RBZnRlciI6IjIxZmNiNmRiMDc0ZGY5ZmY4MGVjOGJmZTc4YmJiZGVkNDdlZjdlNTUwOTU2NmNkNmJkMTllYTQ2YjM1YzFlMDQiLCJhcmNoaXZlQmVmb3JlIjoiZDA0YzAwMGU3MDdjZDcwYjQ4ZThlYTA5OTdiMThjOWIzZGZiODRjNmQyMTZiMjA1MGZkZjQzZDE1MTU5MTk5NCIsImFyY2hpdmVBZnRlciI6ImQwNGMwMDBlNzA3Y2Q3MGI0OGU4ZWEwOTk3YjE4YzliM2RmYjg0YzZkMjE2YjIwNTBmZGY0M2QxNTE1OTE5OTQiLCJhcmNoaXZlRXh0ZW50IjoxMzA4NCwib2JqZWN0QXJyYXlLbm93biI6dHJ1ZSwiYXJjaGl2ZUFycmF5S25vd24iOnRydWUsIm5vQXJyYXlPdmVybGFwIjp0cnVlLCJvYmplY3QiOnsiYmFyZSI6MTEsImltcG9ydGVkIjowLCJ0YXJnZXRSZWZlcmVuY2VzIjoxMiwiY291bnRzIjpbMSwxLDEsMiwxLDEsMSwxLDEsMSwxXSwiZXhhY3RFbGV2ZW4iOnRydWUsInJlbG9jYXRpb25SZWxhdGlvbk9ubHkiOnRydWUsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwiYXJjaGl2ZSI6eyJtZW1iZXJzIjo1NSwib2JqZWN0cyI6NTMsInBhZHMiOjI0LCJtZXRhZGF0YSI6MzMzMiwiZGlyZWN0b3J5U3ltYm9scyI6MjQsInBhaXJlZE1lbWJlcnMiOjExLCJ0YXJnZXRPcmRpbmFscyI6WzAsMSwyLDMsNCw1LDYsNyw4LDksMTBdLCJvdGhlclJlbGF0aW9uIjoiVU5BU1NFU1NFRCIsImxpbmtBZG1pc3Npb24iOmZhbHNlfSwic3RhZ2UiOiJIRUxEX0pPSU4iLCJhbGxDbG9zZUtub3duIjpmYWxzZSwibmFtZWRNYXJrc1JlcGVhdGVkIjpmYWxzZSwidW5rbm93biI6ZmFsc2UsImNsb3NlQXR0ZW1wdGVkIjp0cnVlfX1dLCJwb3NpdGl2ZSI6MiwicmVmdXNlZCI6MjksImFjdHVhbCI6Ik5PVF9SVU4ifQ==')
    Require ($raw.Length -eq 38332 -and (Sha $raw) -ceq '82c68bc2f6ca99db68e4a7ef370c2563ae56412d668ea11c8f22b0fb124ff4ec') 'RELATION_KAT_PIN'
    $f=ConvertFrom-Json -InputObject ($script:utf8.GetString($raw)) -AsHashtable -Depth 20
    Require ($f.rows.Count -eq 31 -and $f.positive -eq 2 -and $f.refused -eq 29) 'RELATION_KAT'
    $positive=0;$negative=0
    foreach($row in $f.rows){
        $status=Get-CfapiSameHeldJoinState $row.facts
        Require ($status -ceq $row.expected) 'RELATION_KAT'
        if($status -ceq 'RELATION_HELD' -or $status -ceq 'RELATION_OBSERVED'){$positive++}else{$negative++}
    }
    Require ($positive -eq 2 -and $negative -eq 29) 'RELATION_KAT'
    [Array]::Clear($raw,0,$raw.Length)
    Write-Output 'FLITZ_FS_CFAPI_SAME_HELD_JOIN_R0_PURE PASS positive=2 refused=29 native=NO raw=NO'
}
function Test-CfapiSameHeldRecord($r,[string]$name,$list){
    if($null -eq $r -or $r.role -cne $name -or $null -eq $r.stream -or $r.stream -isnot [IO.FileStream] -or
       -not $r.stream.CanRead -or -not $r.stream.CanSeek){return $false}
    $matches=0;$same=0
    foreach($row in $list){
        if($row.role -ceq $name){$matches++;if([object]::ReferenceEquals($row,$r)){$same++}}
    }
    return ($matches -eq 1 -and $same -eq 1)
}
function Read-CfapiSameHeldArchiveJoin($obj,$archive,$witness){
    $slot=$script:relationOwner
    Require ($slot.state -ceq 'EMPTY' -and -not $slot.attempted -and $null -eq $slot.bytes -and
             -not $slot.clearAttempted -and -not $script:closeAttempted) 'RELATION_OWNER'
    $slot.attempted=$true;$slot.state='PRECHECK'
    $slot.objectRecord=$obj;$slot.archiveRecord=$archive
    $held=@((Test-CfapiSameHeldRecord $obj 'OBJ1' $script:held),(Test-CfapiSameHeldRecord $archive 'CLDAPI_LIB' $script:held))
    $owned=@((Test-CfapiSameHeldRecord $obj 'OBJ1' $script:owned),(Test-CfapiSameHeldRecord $archive 'CLDAPI_LIB' $script:owned))
    Require ($held[0] -and $held[1] -and $owned[0] -and $owned[1] -and
             -not [object]::ReferenceEquals($obj,$archive) -and -not [object]::ReferenceEquals($obj.stream,$archive.stream) -and
             -not (Path-Equal $obj.path $archive.path) -and $script:ordinal -eq 1 -and $script:directCount -eq 2 -and
             $script:directSlots[0].knownClose -and $script:directSlots[1].knownClose -and $script:auxClosed -and
             (Get-P1AuxSlotState) -ceq 'IDLE' -and (Test-P1DigestSlotIdle) -and
             $script:emissionOwner.known -and $script:emissionOwner.clearAttempted -and $null -eq $script:emissionOwner.bytes -and
             [object]::ReferenceEquals($witness,$script:emissionOwner.relation)) 'RELATION_OWNER'
    $objectBefore=Held-Digest $obj;$archiveBefore=Held-Digest $archive
    Require ($objectBefore -ceq $obj.sha -and $archiveBefore -ceq $archive.sha -and $archive.mark.bytes -eq 13084 -and
             $archiveBefore -ceq 'd04c000e707cd70b48e8ea0997b18c9b3dfb84c6d216b2050fdf43d151591994') 'RELATION_REPEAT'
    $slot.state='READ_PENDING';$script:auxClosed=$false
    $slot.bytes=[byte[]]::new(13084)
    Require ($slot.bytes -is [byte[]] -and $slot.bytes.Length -eq 13084 -and $archive.stream.Length -eq 13084) 'RELATION_ARRAY'
    $archive.stream.Position=0;$archive.stream.ReadExactly($slot.bytes,0,13084)
    Require ($archive.stream.Position -eq 13084 -and $archive.stream.ReadByte()-eq-1 -and $archive.stream.Length -eq 13084 -and
             (Sha $slot.bytes) -ceq $archive.sha) 'RELATION_REPEAT'
    $slot.relation=Read-CldArchiveRelation $slot.bytes
    Require ($null -ne $slot.relation -and (Sha $slot.bytes) -ceq $archive.sha) 'RELATION_REPEAT'
    $slot.state='CLEAR_PENDING';$slot.clearAttempted=$true
    [Array]::Clear($slot.bytes,0,$slot.bytes.Length);$slot.bytes=$null
    $script:auxClosed=$true
    $archiveAfter=Held-Digest $archive;$objectAfter=Held-Digest $obj
    Require ($archiveAfter -ceq $archive.sha -and $objectAfter -ceq $obj.sha) 'RELATION_REPEAT'
    $slot.facts=[pscustomobject]@{
        directCount=$script:directCount;ordinal=$script:ordinal;directKnown=@($script:directSlots[0].knownClose,$script:directSlots[1].knownClose)
        objectRole=$obj.role;archiveRole=$archive.role;recordInHeld=$held;sameOwnedRecord=$owned
        distinctRecords=(-not [object]::ReferenceEquals($obj,$archive));distinctStreams=(-not [object]::ReferenceEquals($obj.stream,$archive.stream))
        distinctPaths=(-not (Path-Equal $obj.path $archive.path));epochCurrent=($script:ordinal -eq 1 -and $script:directCount -eq 2 -and [object]::ReferenceEquals($slot.objectRecord,$obj) -and [object]::ReferenceEquals($slot.archiveRecord,$archive))
        objectBefore=$objectBefore;objectAfter=$objectAfter;archiveBefore=$archiveBefore;archiveAfter=$archiveAfter;archiveExtent=$archive.mark.bytes
        objectArrayKnown=($script:emissionOwner.known -and $script:emissionOwner.clearAttempted -and $null -eq $script:emissionOwner.bytes)
        archiveArrayKnown=($slot.clearAttempted -and $null -eq $slot.bytes -and $script:auxClosed)
        noArrayOverlap=($null -eq $script:emissionOwner.bytes);object=$witness;archive=$slot.relation;stage='HELD_JOIN'
        allCloseKnown=$script:closed;namedMarksRepeated=$script:namedMarksRepeated;unknown=$script:unknownDirect;closeAttempted=$script:closeAttempted
    }
    $status=Get-CfapiSameHeldJoinState $slot.facts
    Require ($status -ceq 'RELATION_HELD') $status
    $slot.state='HELD_JOIN';$slot.known=$true
}
function Complete-CfapiSameHeldArchiveJoin{
    $slot=$script:relationOwner
    Require ($slot.state -ceq 'HELD_JOIN' -and $slot.known -and $slot.attempted -and $slot.clearAttempted -and
             $null -eq $slot.bytes -and $null -ne $slot.facts -and $script:closeAttempted -and $script:closed -and
             $script:namedMarksRepeated -and $null -eq $slot.objectRecord.stream -and $null -eq $slot.archiveRecord.stream) 'RELATION_RETIRE'
    $slot.facts.stage='OBSERVED';$slot.facts.allCloseKnown=$script:closed
    $slot.facts.namedMarksRepeated=$script:namedMarksRepeated;$slot.facts.unknown=$script:unknownDirect
    $slot.facts.closeAttempted=$script:closeAttempted
    $status=Get-CfapiSameHeldJoinState $slot.facts
    Require ($status -ceq 'RELATION_OBSERVED') $status
    $slot.state='OBSERVED'
    return [ordered]@{
        state='OBSERVED_SAME_HELD_TARGET_SUBSET';objectRole='OBJ1';archiveRole='CLDAPI_LIB'
        archiveBytes=$slot.facts.archiveExtent;archiveSHA256=$slot.facts.archiveBefore;objectSHA256=$slot.facts.objectBefore
        members=$slot.relation.members;objects=$slot.relation.objects;pads=$slot.relation.pads;metadata=$slot.relation.metadata
        directorySymbols=$slot.relation.directorySymbols;pairedMembers=$slot.relation.pairedMembers;targetOrdinals=$slot.relation.targetOrdinals
        bare=$slot.facts.object.bare;imported=$slot.facts.object.imported;relocations=$slot.facts.object.targetReferences;counts=$slot.facts.object.counts
        sameHeldActual=$true;archiveStock=$true;knownClose=$true;namedRepeat=$true;otherRelation='UNASSESSED';linkAdmission=$false
    }
}

function Require-Source-Event{
    $parent=$env:FLITZ_P1_SAME_HELD_PARENT
    Require ($env:GITHUB_EVENT_NAME-ceq'push' -and $env:GITHUB_REPOSITORY-ceq'strmt7/FlitzFS' -and $env:GITHUB_REF-ceq'refs/heads/main' -and $env:GITHUB_SHA-cmatch'\A[0-9a-f]{40}\z' -and $env:GITHUB_SHA-cne('0'*40) -and $parent-cmatch'\A[0-9a-f]{40}\z' -and $parent-cne('0'*40) -and $env:GITHUB_SHA-cne$parent) 'EVENT_ENV'
    # Parent and path-trigger inclusion are separately gated in the trusted workflow.
    # The publishing controller separately verifies its exact selected-path commit roster; this actor does not observe it.
    # This actor proves exact selected bytes, not a separately observed native tree.
    Require ($env:ImageOS-ceq'win25-vs2026' -and $env:ImageVersion-ceq'20261213.340.1' -and [Environment]::OSVersion.Version.Build-eq26100 -and [Environment]::Is64BitProcess -and [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture-eq[Runtime.InteropServices.Architecture]::X64 -and $PSVersionTable.PSEdition-ceq'Core' -and $ExecutionContext.SessionState.LanguageMode-eq'FullLanguage' -and (Path-Equal $PSHOME 'C:\Program Files\PowerShell\7')) 'HOST_PROFILE'
}
try{
    Require-Source-Event
    Test-P1AuxStateKat
    Test-CompileVectorKat
    Test-CfapiR0VectorKat
    Test-CfapiR0ProjectRosterKat
    Test-CfapiRequiredSdkRosterKat
    Test-CfapiNtstatusDeclarationKat
    Test-CfapiFirstErrorWinternlKat
    Test-DependencyAliasDiagnosticKat
    Test-StockDependencyRepeatKat
    Test-OrdinalDependencyLiterals
    Test-CfapiR0EmittedVectorKat
    Test-CfapiNewOwnerAdmissionKat
    Test-CfapiEmittedRelocationWitness
    $script:phase='RELATION_PURE';$script:relationPureState='PENDING'
    Test-CldArchiveRelation
    Require ($null-ne$script:CldFixtureOwner -and $script:CldFixtureOwner.phase-ceq'RETIRED' -and
             -not $script:CldFixtureOwner.unknown -and $null-eq$script:CldFixtureOwner.parent -and $null-eq$script:CldFixtureOwner.child) 'RELATION_KAT_OWNER'
    Test-CfapiSameHeldJoin
    $script:relationPureState='KNOWN'
    $script:phase='SOURCE';$workspace=Fixed-LexicalPath $env:GITHUB_WORKSPACE
    Require-FixedNtfs $workspace;Require-FixedNtfs 'C:\'
    $sourceSpecs=@(
        @('clean_product\p1_cfapi_local_projection_r0_callback.hpp',25592L,'8766711af0cfc3152c27ab7943ff7739dcebc8bd9ea0d7cb08d3980d675a96b8'),
        @('clean_product\p1_cfapi_local_projection_r0_compile_only.cpp',510L,'d4897163bb4c4d97a766ec2483656e2f7dc7d521b6bc88aa5fa43fb9867de566'),
        @('clean_product\p1_cfapi_local_projection_r0_fixture.hpp',31497L,'fe9f817b4fff7e01bc0b09f2ab4f964824e886034067bc467244cd902e58c383'),
        @('clean_product\p1_cfapi_local_projection_r0_owners.hpp',34048L,'dbe56dd1c14493c499f3715c1f1a722796a4663d49ec8c6c09b772b3a3f6833b'),
        @('src\clean_cfapi_emit.hpp',8281L,'781b42f4233cebd313606c994c9221cc195ae52d2aa6106a72da570b5c962606'),
        @('src\clean_cfapi_emit_claim_bridge.hpp',21678L,'9832f09123dc53355d26533158ca80151da8088e7de03c9a37f4f0463dad110d'),
        @('src\clean_cfapi_range_plan.hpp',5978L,'b63f7a502518eb4c29b4fddbe69a9f858021489b2d93abf65bbaaa252422c733'),
        @('src\clean_cfapi_request_ledger.hpp',22859L,'7b9b18ade31a812ad14702c4fcfcf639dcfa9bf8d78413fb1a8d5e464e19b985'),
        @('src\clean_generation.hpp',19670L,'5be41c2d3a12b5da87502998be1091bfc99a6d90b0e157696467e2df0da120b6'),
        @('src\clean_generation_recovery.hpp',8254L,'07e6e4fdc789732be66930cb22de979fd30a4e2acf37938e9c2a8fa42e0e728d'),
        @('src\framed_prefix_block_research.hpp',10403L,'e42cc1798da4b57ba661be7eaf43aa805c3cfcccec2fac1759f11d73c6a9a382')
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
    $cfapi=Open-Role 'CFAPI_HEADER' (Join-Path $inc 'um\cfapi.h') 2097152L 36046L 'c50fb112b31a38e91151b84c46fcfefeb395aa12faa60cdc270103cdce7c4ae7'
    $ntstatus=Open-Role 'NTSTATUS_HEADER' (Join-Path $inc 'shared\ntstatus.h') 2097152L 708572L '966271a59c8af0ebf21c53c9dbd4588de16565bb4cf92799a7f7c9272e43d1b2'
    $winternl=Open-Role 'WINTERNL_HEADER' (Join-Path $inc 'um\winternl.h') 2097152L 30360L 'a43424486349c38f697c009512dfe4eb8fca733d7665afab42f50752170b9785'
    $cldArchive=Open-Role 'CLDAPI_LIB' (Join-Path $sdk 'Lib\10.0.26100.0\um\x64\CldApi.lib') 13084L 13084L 'd04c000e707cd70b48e8ea0997b18c9b3dfb84c6d216b2050fdf43d151591994'
    $requiredSdk=[string[]]@($stocks.WINDOWS.path,$stocks.ACLAPI.path,$fileapi.path,$ddkver.path,$cfapi.path,$ntstatus.path,$winternl.path)
    Pe-X64 $stocks.CL 'EXE';foreach($key in @('C1XX','C2','C1_DLL')){Pe-X64 $stocks[$key] 'DLL'}
    $filetext=$script:utf8.GetString((Read-Role $fileapi 2097152))
    $ddktext=$script:utf8.GetString((Read-Role $ddkver 2097152))
    $match=[regex]::Matches($filetext,'CreateDirectory2W\s*\(([\s\S]{1,2048}?)\)\s*;')
    Require ($match.Count-eq1 -and [regex]::Matches($match[0].Groups[1].Value,',').Count-eq4 -and $match[0].Groups[1].Value-cmatch'DIRECTORY_FLAGS' -and $filetext-cmatch'NTDDI_WIN11_GE' -and $ddktext-cmatch'(?m)^\s*#\s*define\s+NTDDI_WIN11_GE\s+0x0A000010(?:\s|$)') 'SDK_DECLARATION'
    $filetext=$null;$ddktext=$null
    $wintext=$script:utf8.GetString((Read-Role $winternl 2097152))
    $cftext=$script:utf8.GetString((Read-Role $cfapi 2097152))
    Require (Test-CfapiNtstatusDeclaration $wintext $cftext) 'SDK_DECLARATION'
    $wintext=$null;$cftext=$null
    $chains=[Collections.Generic.List[object]]::new()
    foreach($p in (@($bin,$sdkbin,'C:\Windows\System32','C:\Windows')+$stockRoots)){$chains.Add((Dir-Chain $p))}
    foreach($chain in $chains){Repeat-Chains $chain}
    Repeat-Roles
    $script:phase='PRIVATE';$temp=Fixed-LexicalPath $env:RUNNER_TEMP
    Require-FixedNtfs $temp
    $null=Dir-Chain $temp
    Require (-not (Path-Equal $workspace $temp) -and
             -not $workspace.StartsWith($temp+'\',[StringComparison]::OrdinalIgnoreCase) -and
             -not $temp.StartsWith($workspace+'\',[StringComparison]::OrdinalIgnoreCase)) 'PRIVATE_SCOPE'
    Require ($env:GITHUB_RUN_ID-cmatch'\A[0-9]{1,20}\z' -and $env:GITHUB_RUN_ATTEMPT-cmatch'\A[0-9]{1,4}\z') 'PRIVATE_EVENT_ID'
    $root=Join-Path $temp ('flitz-p1-cfapi-clean-r0-same-held-'+$env:GITHUB_RUN_ID+'-'+$env:GITHUB_RUN_ATTEMPT)
    Require (-not ([IO.File]::Exists($root) -or [IO.Directory]::Exists($root))) 'PRIVATE_EXISTS'
    $null=New-Item -ItemType Directory -Path $root
    $out=Join-Path $root 'output';$scratch=Join-Path $root 'scratch';$sourceDir=Join-Path $root 'source'
    $null=New-Item -ItemType Directory -Path $out;$null=New-Item -ItemType Directory -Path $scratch
    Require (-not([IO.File]::Exists($sourceDir) -or [IO.Directory]::Exists($sourceDir))) 'CFAPI_ANCHOR_SCOPE'
    $null=New-Item -ItemType Directory -Path $sourceDir
    $null=Dir-Chain $out;$null=Dir-Chain $scratch
    $anchorPath=Write-CfapiPrivateAnchor $root $sourceDir
    $anchorRole=Open-Role 'SRC11' $anchorPath 1031L 1031L '0e61dfee95e6a5bdd3342d615f4782adc180858fddc596ba522b1709ee86571a'
    Require ($script:anchorOwner.attempted -and $script:anchorOwner.known -and $script:anchorOwner.closeAttempted -and
             $script:anchorOwner.clearAttempted -and $script:localRetired -and $null-eq$script:anchorOwner.stream -and
             $null-eq$script:anchorOwner.bytes -and $sources.Count-eq11) 'CFAPI_ANCHOR_OWNER'
    Check-OutputRoster $out -1
    $variables=@{SystemRoot='C:\Windows';WINDIR='C:\Windows';SystemDrive='C:';PATH=($bin+';'+$sdkbin+';C:\Windows\System32;C:\Windows');TEMP=$scratch;TMP=$scratch;VSLANG='1033'}
    $prefix=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    $script:compileIncludes=[string[]]($stockRoots+@((Join-Path $workspace 'clean_product'),(Join-Path $workspace 'src')))
    $tu=[string[]]@($sources['clean_product\p1_cfapi_local_projection_r0_compile_only.cpp'].path,$anchorRole.path)
    $script:compileTuPaths=$tu
    $labels=@('cfapi-clean-r0','cfapi-clean-r0-emitted');$script:vectors=@()
    $script:compileObjects=[string[]]@((Join-Path $out 'cfapi-clean-r0.obj'),(Join-Path $out 'cfapi-clean-r0-emitted.obj'))
    $script:compileDependencies=[string[]]@((Join-Path $out 'cfapi-clean-r0.json'),(Join-Path $out 'cfapi-clean-r0-emitted.json'))
    foreach($i in @(0,1)){
        $argumentCount=if($i-eq0){27}else{28}
        $argv=[Collections.Generic.List[string]]::new($argumentCount)
        foreach($flag in $prefix){$argv.Add($flag)}
        $argv.Add('/DFLITZ_FS_CFAPI_CLEAN_R0_COMPILE_ONLY=1')
        if($i-eq1){$argv.Add('/DFLITZ_FS_CFAPI_CLEAN_R0_LINK_ANCHOR=1')}
        foreach($include in $script:compileIncludes){$argv.Add(('/I'+$include))}
        $argv.Add(('/Fo'+$script:compileObjects[$i]))
        $argv.Add('/sourceDependencies')
        $argv.Add($script:compileDependencies[$i])
        $argv.Add($script:compileTuPaths[$i])
        $vector=$argv.ToArray()
        $shape=if($i-eq0){
            Test-FixedCfapiR0Vector $vector $script:compileIncludes ($script:compileObjects[$i]) ($script:compileDependencies[$i]) ($script:compileTuPaths[$i]) $i
        }else{
            Test-FixedCfapiR0EmittedVector $vector $script:compileIncludes ($script:compileObjects[$i]) ($script:compileDependencies[$i]) ($script:compileTuPaths[$i]) $i
        }
        Require $shape 'DIRECT_FIXED_VECTOR_SHAPE'
        $script:vectors+=,$vector
    }
    Require ($script:vectors.Count-eq2) 'DIRECT_ARGC'
    $results=[Collections.Generic.List[object]]::new()
    foreach($i in @(0,1)){
        $script:phase='COMPILE';$script:ordinal=$i
        Require-FixedNtfs $workspace;Require-FixedNtfs 'C:\';Require-FixedNtfs $root
        Repeat-Roles;foreach($chain in $chains){Repeat-Chains $chain}
        $result=Invoke-Fixed $stocks.CL.path $script:vectors[$i] $root $variables 120000
        if($result.code-ne0 -or $result.errBytes-ne0){
            $diag=[regex]::Matches(($result.stdout+"`n"+$result.stderr),'(?im)\b(?:fatal error|error|warning)\s+([CD][0-9]{4})(?::|\s)')
            $typed=@($diag | Select-Object -First 8 | ForEach-Object {$_.Groups[1].Value})
            Write-Output ('FLITZ_P1_COMPILE_DIAGNOSTIC ordinal='+$i+' matches='+$diag.Count+' codes='+($typed -join ','))
            # The direct child already returned known natural/dual-EOF/reader/process closure.
            # Only fixed first-error enum/role/line/column are observed; no raw messages or path.
            if($result.knownClose -and $result.naturalKnown -and $result.dualEof -and
               $result.stdoutReaderClosed -and $result.stderrReaderClosed -and $result.processClosed){
                try{
                    $firstErrorRoles=@(
                        [pscustomobject]@{role='CFAPI_HEADER';path=$cfapi.path}
                        [pscustomobject]@{role='NTSTATUS_HEADER';path=$ntstatus.path}
                        [pscustomobject]@{role='WINDOWS_HEADER';path=$stocks.WINDOWS.path}
                        [pscustomobject]@{role='ACLAPI_HEADER';path=$stocks.ACLAPI.path}
                        [pscustomobject]@{role='FILEAPI_HEADER';path=$fileapi.path}
                        [pscustomobject]@{role='SDKDDKVER_HEADER';path=$ddkver.path}
                        [pscustomobject]@{role='PROJECT_TU';path=$tu[$i]}
                        [pscustomobject]@{role='PROJECT_CALLBACK';path=$sources['clean_product\p1_cfapi_local_projection_r0_callback.hpp'].path}
                        [pscustomobject]@{role='PROJECT_OWNERS';path=$sources['clean_product\p1_cfapi_local_projection_r0_owners.hpp'].path}
                        [pscustomobject]@{role='PROJECT_FIXTURE';path=$sources['clean_product\p1_cfapi_local_projection_r0_fixture.hpp'].path}
                        [pscustomobject]@{role='PROJECT_EMIT_BRIDGE';path=$sources['src\clean_cfapi_emit_claim_bridge.hpp'].path}
                        [pscustomobject]@{role='PROJECT_EMIT';path=$sources['src\clean_cfapi_emit.hpp'].path}
                        [pscustomobject]@{role='PROJECT_RANGE';path=$sources['src\clean_cfapi_range_plan.hpp'].path}
                        [pscustomobject]@{role='PROJECT_LEDGER';path=$sources['src\clean_cfapi_request_ledger.hpp'].path}
                        [pscustomobject]@{role='PROJECT_GENERATION';path=$sources['src\clean_generation.hpp'].path}
                        [pscustomobject]@{role='PROJECT_RECOVERY';path=$sources['src\clean_generation_recovery.hpp'].path}
                        [pscustomobject]@{role='PROJECT_PREFIX';path=$sources['src\framed_prefix_block_research.hpp'].path}
                        [pscustomobject]@{role='WINTERNL_HEADER';path=$winternl.path}
                    )
                    try{$firstErrorStdout=Get-P1CfapiFirstErrorProjection $result.stdout $firstErrorRoles 1048576}
                    catch{$firstErrorStdout=New-P1CfapiFirstErrorReceipt 'CLASSIFIER_HOLD'}
                    try{$firstErrorStderr=Get-P1CfapiFirstErrorProjection $result.stderr $firstErrorRoles 65536}
                    catch{$firstErrorStderr=New-P1CfapiFirstErrorReceipt 'CLASSIFIER_HOLD'}
                }catch{
                    # Diagnostic uncertainty never changes the existing compile failure gate.
                    $firstErrorStdout=New-P1CfapiFirstErrorReceipt 'CLASSIFIER_HOLD'
                    $firstErrorStderr=New-P1CfapiFirstErrorReceipt 'CLASSIFIER_HOLD'
                }
                Write-Output ('FLITZ_P1_CFAPI_FIRST_ERROR stream=stdout '+($firstErrorStdout|ConvertTo-Json -Compress -Depth 2))
                Write-Output ('FLITZ_P1_CFAPI_FIRST_ERROR stream=stderr '+($firstErrorStderr|ConvertTo-Json -Compress -Depth 2))
            }
        }
        Require ($result.code-eq0 -and $result.knownClose -and $result.errBytes-eq0) 'COMPILE_RESULT'
        Require ([string]::Equals($result.stdout.Trim(),[IO.Path]::GetFileName($tu[$i]),[StringComparison]::Ordinal)) 'COMPILE_DIAGNOSTIC'
        $script:phase='OUTPUT'
        $obj=Open-Role ('OBJ'+$i) (Join-Path $out ($labels[$i]+'.obj')) 16777216L
        $dep=Open-Role ('DEP'+$i) (Join-Path $out ($labels[$i]+'.json')) 2097152L
        $ownNames=[string[]](Get-CfapiR0OwnNames 0)
        Require ($ownNames.Count-eq10) 'DEPS_PROJECT_ROSTER'
        $ownPaths=[Collections.Generic.List[string]]::new(10)
        foreach($name in $ownNames){
            Require ($sources.ContainsKey($name) -and $null-ne$sources[$name].stream) 'DEPS_PROJECT_ROSTER'
            $ownPaths.Add($sources[$name].path)
        }
        $own=$ownPaths.ToArray()
        Require ($own.Count-eq10) 'DEPS_PROJECT_ROSTER'
        $observed=Check-Dependencies $dep $tu[$i] $own $stockRoots $requiredSdk
        $sections=Check-Coff $obj
        $coffObserved=Observe-CfapiR0CompileCoff $obj $sections
        $emittedWitness=$null
        if($i-eq1){
            $script:phase='EMITTED_COFF'
            $emittedWitness=Read-CfapiEmittedRoleWitness $obj
            Require ($emittedWitness.sections-eq$sections) 'CFAPI_EMITTED_RELATION'
            $script:phase='SAME_HELD_RELATION'
            Read-CfapiSameHeldArchiveJoin $obj $cldArchive $emittedWitness
            $script:phase='OUTPUT'
        }
        $results.Add([pscustomobject]@{ordinal=$i;natural=$true;rc=0;directKnown=$true;objectBytes=$obj.mark.bytes;objectSHA256=$obj.sha;sections=$sections;coffObservation=$coffObserved;emittedApiRelation=$emittedWitness;projectIncludes=$observed.project;stockIncludes=$observed.stock;allIncludes=$observed.total;rawIncludes=$observed.raw;stockRepeated=$observed.stockRepeat;stockRepeatsByRoot=$observed.repeatByRoot})
        Repeat-Roles;foreach($chain in $chains){Repeat-Chains $chain}
        Check-OutputRoster $out $i
    }
    $script:phase='RETIRE';Repeat-Roles;Check-OutputRoster $out 1
    Require-FixedNtfs $workspace;Require-FixedNtfs 'C:\';Require-FixedNtfs $root
    Require ($script:held.Count-eq32 -and $script:owned.Count-eq32 -and $script:hashes-eq231 -and $script:digestKnown-eq231 -and (Test-P1DigestSlotIdle) -and
             $script:relationPureState-ceq'KNOWN' -and $script:relationOwner.state-ceq'HELD_JOIN' -and $script:relationOwner.known -and
             $script:relationOwner.attempted -and $script:relationOwner.clearAttempted -and $null-eq$script:relationOwner.bytes -and
             $script:auxJsonKnown-eq42 -and $script:auxEnumKnown-eq4 -and $script:auxClosed -and (Get-P1AuxSlotState)-ceq'IDLE' -and
             $script:anchorOwner.attempted -and $script:anchorOwner.known -and $script:anchorOwner.closeAttempted -and
             $script:anchorOwner.clearAttempted -and $null-eq$script:anchorOwner.stream -and $null-eq$script:anchorOwner.bytes -and
             $script:emissionOwner.attempted -and $script:emissionOwner.known -and $script:emissionOwner.clearAttempted -and
             $null-eq$script:emissionOwner.bytes -and $script:emissionOwner.relation.exactEleven -and
             -not$script:emissionOwner.relation.linkAdmission -and
             $script:firstBytes-le$script:modeProfile.firstCap -and $script:hashBytes-le$script:modeProfile.weightedCap) 'EXACT_HELD_SCHEDULE'
    Require (Close-FixedCfapiHeld) 'HELD_RETIRE'
    $sameHeldRelation=Complete-CfapiSameHeldArchiveJoin
    Require ($results.Count-eq2 -and $script:directCount-eq2 -and $script:directSlots.Count-eq2 -and
             $script:directSlots[0].knownClose -and $script:directSlots[1].knownClose -and
             $null-eq$results[0].emittedApiRelation -and $results[1].emittedApiRelation.exactEleven -and
             -not$results[1].emittedApiRelation.linkAdmission -and $script:closed -and $script:namedMarksRepeated) 'COMPLETE'
    $sdkObserved=@([ordered]@{role='FILEAPI';bytes=$fileapi.mark.bytes;sha256=$fileapi.sha},[ordered]@{role='SDKDDKVER';bytes=$ddkver.mark.bytes;sha256=$ddkver.sha},[ordered]@{role='CFAPI_HEADER';bytes=$cfapi.mark.bytes;sha256=$cfapi.sha},[ordered]@{role='NTSTATUS_HEADER';bytes=$ntstatus.mark.bytes;sha256=$ntstatus.sha},[ordered]@{role='WINTERNL_HEADER';bytes=$winternl.mark.bytes;sha256=$winternl.sha})
    $receipt=[ordered]@{state='PASS';profile='P1_CFAPI_CLEAN_GENERATION_R0_SAME_HELD_RELATION';sourceRoles=12;checkoutSourceRoles=11;privateAnchor=1;exactStock=10;exactSDK=5;sdkDeclaration=$sdkObserved;ntstatusDeclaration='EXACT_TEXT_ONLY';requiredSdkIncludes=7;heldRoles=32;hashes=231;digestOwnersKnown=231;auxJsonKnown=42;auxEnumKnown=4;anchorWriteKnown=$true;anchorFlushObserved=$true;anchorPhysicalDurability='UNASSESSED';emittedArrayKnown=$true;newArrayHashes=5;newArrayBytes=(1031L+2L*$results[1].objectBytes+26168L);exactArchive=1;sameHeldArchiveRelation=$sameHeldRelation;auxOwnerIdle=$true;testOnly=$true;standardToken='UNASSESSED';cfapiRuntime='NOT_ATTEMPTED';registration='NOT_ATTEMPTED';callback='NOT_ATTEMPTED';dataIO='NOT_ATTEMPTED';dehydrate='NOT_ATTEMPTED';unregister='NOT_ATTEMPTED';driver='NOT_ATTEMPTED';prelinkAdmission=$false;firstBytes=$script:firstBytes;weightedBytes=$script:hashBytes;compile=2;emittedApiRelationOnly=$true;linkerInputs='TARGET_SUBSET_RELATION_ONLY';results=$results;knownClose=$true;localNtfsObserved=$true;fileIdentity='UNASSESSED';stockLoaderClosure='UNASSESSED';tree='UNASSESSED';descendantContainment='UNASSESSED';link=$false;candidateRun=$false;native=$false;store=$false;install=$false}
    Write-Output ('FLITZ_P1_CFAPI_SAME_HELD_RELATION_RECEIPT '+($receipt|ConvertTo-Json -Depth 6 -Compress))
    exit 0
}catch{
    if(-not $script:closeAttempted){try{$null=Close-FixedCfapiHeld}catch{}}
    $reason=$_.Exception.Message
    if($reason-cnotin@('PATH_CLASS','PATH_NAME','PATH_LEXICAL','PATH_COMPONENT','PATH_DOS_DEVICE','DIRECTORY_ROOT','DIRECTORY_CAP','DIRECTORY_ORDER','DIRECTORY_REPEAT','HELD_GEOMETRY','HASH_CAP','HELD_EOF','AUXILIARY_RETIRE','HELD_REPEAT_MARK','ROLE_CAP','ROLE_PARENT','ROLE_EXTENT','ROLE_AGGREGATE','ROLE_PREOPEN_MARK','ROLE_PIN','ROLE_REPEAT','PE_EXTENT','PE_MZ','PE_OFFSET','PE_KIND','DIRECT_SCOPE','DIRECT_ARGC','DIRECT_FIXED_VECTOR','DIRECT_VECTOR_KAT','DIRECT_CFAPI_R0_VECTOR_KAT','DEPS_CFAPI_R0_ROSTER_KAT','DEPS_CFAPI_SDK_KAT','DEPS_CFAPI_REQUIRED_SDK','PRIVATE_SCOPE','AUX_OWNER_KAT','COMPILE_PROFILE_DEADLINE','COFF_OBSERVATION','DIRECT_FIXED_VECTOR_SHAPE','DIRECT_LIST_SHAPE','DIRECT_FIXED_ROLE','DIRECT_FIXED_MARK','DIRECT_START','DIRECT_READER_OWNERS','DIRECT_STREAM_BORROWS','DIRECT_BUFFER_GEOMETRY','DIRECT_READ','DIRECT_OUTPUT_CAP','DIRECT_POSITIVE_READ','DIRECT_DEADLINE','DIRECT_RETIRE','DIRECT_OWNER_RETIRE','DIRECT_AGGREGATE','HELD_CLOSE_RETRY','HELD_OWNER_MISSING','FINAL_NAMED_MARK','READ_ROLE_CAP','READ_ROLE_PIN','READ_REPEAT','DEPS_OBJECT','DEPS_KEYS','DEPS_STRING','LOCAL_NTFS','OUTPUT_ORDINAL','OUTPUT_ENUM_OWNER','OUTPUT_ENUM_CAP','OUTPUT_PARENT','OUTPUT_ROSTER','DEPS_VERSION','DEPS_SOURCE','DEPS_MODULE','DEPS_EXTERNAL_MODULE','DEPS_COUNT','DEPS_ALIAS','DEPS_ALIAS_DIAGNOSTIC_KAT','DEPS_REPEAT_SHAPE','DEPS_REPEAT_KAT','DEPS_REPEAT_CONSERVATION','DEPS_ORDINAL_KAT','DEPS_PROJECT_DUP','DEPS_OUTSIDE','DEPS_PROJECT_ROSTER','COFF_EXTENT','COFF_HEADER','COFF_REPEAT','EVENT_ENV','HOST_PROFILE','SOURCE_ROSTER','SDK_LICENSE','SDK_NOTICES','DIRECTORY_FLAGS','SDK_DECLARATION','PRIVATE_EVENT_ID','PRIVATE_EXISTS','COMPILE_RESULT','COMPILE_DIAGNOSTIC','EXACT_HELD_SCHEDULE','HELD_RETIRE','DIRECT_CFAPI_EMITTED_VECTOR_KAT','CFAPI_EMITTED_OWNER_KAT','CFAPI_ANCHOR_OWNER','CFAPI_ANCHOR_SCOPE','CFAPI_ANCHOR_PIN','CFAPI_ANCHOR_WRITE','CFAPI_EMITTED_OWNER','CFAPI_EMITTED_REPEAT','CFAPI_EMITTED_RELATION','COFF_REGION','COFF_NAME','COFF_NAME_BUDGET','COFF_SYMBOL_EXTENT','COFF_STRING_EXTENT','COFF_SECTION','COFF_RELOCATION_CAP','COFF_SYMBOL','COFF_CFAPI_NAME','COFF_CFAPI_SYMBOL','COFF_CFAPI_DUPLICATE','COFF_CFAPI_ROSTER','COFF_RELOCATION_SYMBOL','COFF_RELOCATION_TYPE','COFF_RELOCATION_SITE','COFF_CFAPI_RELOCATION','COFF_RELOCATION_OVERLAP','COFF_CFAPI_RELOCATION_MISSING','COFF_KAT_WIRE','COFF_KAT_CASE','ARCHIVE_LAYOUT','DIRECTORY_BOUNDS','DIRECTORY_OFFSET','DIRECTORY_ORDER','DIRECTORY_SHAPE','DIRECTORY_RELATION','DIRECTORY_INDEX','IMPORT_HEADER','IMPORT_EXTENT','IMPORT_KIND','IMPORT_NAME','IMPORT_DLL','IMPORT_ALIAS','IMPORT_DUPLICATE','FIXTURE_OWNER','FIXTURE_RESULT','FIXTURE_PIN','OBJECT_ROSTER','OBJECT_KIND','OBJECT_COUNTS','OWNER_BASIS','OWNER_REPEAT','OWNER_RETIRE','RELATION_KAT_PIN','RELATION_KAT','RELATION_KAT_OWNER','RELATION_OWNER','RELATION_REPEAT','RELATION_ARRAY','RELATION_RETIRE','DIRECT_STATE','ROLE_ID','ARRAY_OWNER','OBJECT_SHAPE','ARCHIVE_SHAPE','TARGET_ROSTER','RELATION_ADMISSION','RETIRE_STATE','POST_MARK')){$reason='MANAGED_UNKNOWN'}
    Write-Output ('FLITZ_P1_CFAPI_SAME_HELD_RELATION_HOLD reason='+$reason+' phase='+$script:phase+' direct='+$script:directCount+' held='+$script:held.Count+' directUnknown='+[int]$script:unknownDirect+' closeKnown='+[int]$script:closed)
    if($script:closed -and -not$script:unknownDirect -and $script:openKnown -and $script:auxClosed -and $script:localRetired -and $script:eventClose){exit 78}
    exit 79
}

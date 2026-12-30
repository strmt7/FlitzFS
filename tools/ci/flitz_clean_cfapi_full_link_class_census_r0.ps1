# Original bounded CFAPI link-input class-only metadata. Private pure source.
# The grammar is intentionally not an MSVC linker, loader or native stock authorization.
function Need-Census([bool]$Good,[string]$Reason) {
    if (-not $Good) { throw $Reason }
}
function Read-CensusLe([byte[]]$B,[long]$At,[int]$Width,[string]$Reason) {
    Need-Census ($null -ne $B -and $Width -in @(1,2,4) -and $At -ge 0 -and $At -le ($B.LongLength-$Width)) $Reason
    [long]$v=0; for($i=0;$i -lt $Width;$i++){ $v += [long]$B[$At+$i] * ([long]1 -shl (8*$i)) }; return $v
}
function Read-CensusBe32([byte[]]$B,[long]$At,[string]$Reason) {
    Need-Census ($null -ne $B -and $At -ge 0 -and $At -le ($B.LongLength-4)) $Reason
    [long]$v=0;for($i=0;$i -lt 4;$i++){ $v=256L*$v+[long]$B[$At+$i] }; return $v
}
function Read-CensusTerminated([byte[]]$B,[int]$At,[int]$End,[string]$Reason) {
    Need-Census ($At -ge 0 -and $At -lt $End -and $End -le $B.Length) $Reason
    [int]$n=0
    while($At+$n -lt $End -and $B[$At+$n] -ne 0){
        Need-Census ($n -lt 1024) $Reason; $n++
    }
    Need-Census ($n -gt 0 -and $At+$n -lt $End -and $B[$At+$n] -eq 0) $Reason
    return $n
}
function Test-CensusNameClass([byte[]]$B,[int]$At,[int]$Length,[string]$Kind,[bool]$CldOpaqueAuthorized) {
    $reason=switch -CaseSensitive ($Kind){
        'COFF' {'COFF_NAME_CLASS_UNASSESSED_HOLD'}
        'LONGNAME' {'LONGNAME_CLASS_UNASSESSED_HOLD'}
        'IMPORT' {'IMPORT_NAME_CLASS_UNASSESSED_HOLD'}
        'DIRECTORY' {'DIRECTORY_NAME_CLASS_UNASSESSED_HOLD'}
        default {throw 'NAME_SPAN_HOLD'}
    }
    Need-Census ($At -ge 0 -and $Length -ge 1 -and $Length -le 1024 -and $At -le $B.Length-$Length) $reason
    $opaque=$B[$At] -eq 127
    if($opaque){
        Need-Census ($Kind -ceq 'DIRECTORY' -and $CldOpaqueAuthorized -and $Length -eq 23) $reason
        # Classify the exact Cld-only opaque null-thunk spelling. Prefix case
        # comparison is for this classification only, never raw name identity.
        $prefix=[Text.Encoding]::ASCII.GetBytes('cldapi')
        $suffix=[Text.Encoding]::ASCII.GetBytes('_NULL_THUNK_DATA')
        for($i=0;$i -lt 6;$i++){
            $c=[int]$B[$At+1+$i]
            if($c -ge 65 -and $c -le 90){$c+=32}
            Need-Census ($c -eq $prefix[$i]) $reason
        }
        for($i=0;$i -lt 16;$i++){Need-Census ($B[$At+7+$i] -eq $suffix[$i]) $reason}
        return 'KNOWN_CLOSED_CLD_OPAQUE'
    }
    for($i=0;$i -lt $Length;$i++){
        $c=$B[$At+$i];Need-Census ($c -ge 32 -and $c -le 126) $reason
    }
    return 'KNOWN_PRINTABLE'
}
function Read-CensusName([byte[]]$B,[int]$At,[int]$Strings,[bool]$SectionName) {
    Need-Census ($At -ge 0 -and $At -le $B.Length-8 -and $Strings -ge 0 -and $Strings -le $B.Length-4) 'COFF_NAME'
    if($SectionName -and $B[$At] -eq 47){
        [long]$n=0;[int]$digits=0;[bool]$ended=$false
        for($i=1;$i -lt 8;$i++){
            $c=$B[$At+$i]
            if($c -eq 0){$ended=$true;continue}
            Need-Census (-not $ended -and $c -ge 48 -and $c -le 57) 'COFF_NAME'
            $n=10L*$n+($c-48);$digits++
        }
        Need-Census ($digits -gt 0 -and $n -ge 4 -and $n -lt $B.Length-$Strings) 'COFF_NAME'
        $off=[int]($Strings+$n);$len=Read-CensusTerminated $B $off $B.Length 'COFF_NAME'
        $null=Test-CensusNameClass $B $off $len 'COFF' $false
        return ,([int[]]@($off,$len))
    }
    if(-not $SectionName -and (Read-CensusLe $B $At 4 'COFF_NAME') -eq 0){
        $n=Read-CensusLe $B ($At+4) 4 'COFF_NAME'
        Need-Census ($n -ge 4 -and $n -lt $B.Length-$Strings) 'COFF_NAME'
        # COFF symbol offsets are not assumed to be unique string boundaries.
        $off=[int]($Strings+$n);$len=Read-CensusTerminated $B $off $B.Length 'COFF_NAME'
        $null=Test-CensusNameClass $B $off $len 'COFF' $false
        return ,([int[]]@($off,$len))
    }
    $len=0;while($len -lt 8 -and $B[$At+$len] -ne 0){$len++}
    Need-Census ($len -gt 0) 'COFF_NAME'
    for($i=$len;$i -lt 8;$i++){Need-Census ($B[$At+$i] -eq 0) 'COFF_NAME'}
    $null=Test-CensusNameClass $B $At $len 'COFF' $false
    return ,([int[]]@($At,$len))
}
function Compare-CensusName([byte[]]$A,[int]$Ao,[int]$An,[byte[]]$B,[int]$Bo,[int]$Bn,[long[]]$Budget) {
    Need-Census ($null -ne $A -and $null -ne $B -and $An -gt 0 -and $An -le 1024 -and
        $Bn -gt 0 -and $Bn -le 1024 -and $Ao -ge 0 -and $Ao -le $A.Length-$An -and
        $Bo -ge 0 -and $Bo -le $B.Length-$Bn -and $Budget.Length -eq 2) 'NAME_SPAN_HOLD'
    $n=[Math]::Min($An,$Bn)
    for($i=0;$i -lt $n;$i++){
        Need-Census ($Budget[0] -le $Budget[1]-2L) 'NAME_COMPARE_CAP_HOLD'
        $Budget[0]+=2L;$aa=$A[$Ao+$i];$bb=$B[$Bo+$i]
        if($aa -lt $bb){return -1};if($aa -gt $bb){return 1}
    }
    if($An -lt $Bn){return -1};if($An -gt $Bn){return 1};return 0
}
function Sort-CensusIndex([byte[]]$Raw,[int[]]$Offsets,[uint16[]]$Lengths,[int[]]$Ties,
    [int[]]$Indices,[int[]]$Temp,[int]$Count,[long[]]$Budget) {
    Need-Census ($Count -ge 0 -and $Count -le $Indices.Length -and $Count -le $Temp.Length -and
        $Offsets.Length -eq $Lengths.Length -and ($null -eq $Ties -or $Ties.Length -eq $Offsets.Length)) 'NAME_SORT_SHAPE'
    for($i=0;$i -lt $Count;$i++){
        Need-Census ($Indices[$i] -ge 0 -and $Indices[$i] -lt $Offsets.Length) 'NAME_SORT_SHAPE'
    }
    # Stable bottom-up merge; never a search across all candidate names.
    for([int]$width=1;$width -lt $Count;$width*=2){
        for([int]$lo=0;$lo -lt $Count;$lo+=2*$width){
            $mid=[Math]::Min($Count,$lo+$width);$hi=[Math]::Min($Count,$lo+2*$width)
            $x=$lo;$y=$mid;$z=$lo
            while($x -lt $mid -and $y -lt $hi){
                $li=$Indices[$x];$ri=$Indices[$y]
                $c=Compare-CensusName $Raw $Offsets[$li] $Lengths[$li] $Raw $Offsets[$ri] $Lengths[$ri] $Budget
                if($c -eq 0){
                    $lt=if($null -eq $Ties){$li}else{$Ties[$li]}
                    $rt=if($null -eq $Ties){$ri}else{$Ties[$ri]}
                    if($lt -lt $rt){$c=-1}elseif($lt -gt $rt){$c=1}
                }
                if($c -le 0){$Temp[$z]=$li;$x++}else{$Temp[$z]=$ri;$y++};$z++
            }
            while($x -lt $mid){$Temp[$z]=$Indices[$x];$x++;$z++}
            while($y -lt $hi){$Temp[$z]=$Indices[$y];$y++;$z++}
        }
        [Array]::Copy($Temp,0,$Indices,0,$Count)
    }
}
function New-CensusDigestOwner {
    return [pscustomobject]@{state='EMPTY';hash=$null;scratch=$null;used=0;bytes=0L;digest=$null;
        closeAttempted=$false;knownClose=$false;result=$null}
}
function Add-CensusSpan($Owner,[byte[]]$B,[int]$At,[int]$Count) {
    Need-Census ($Owner.state -ceq 'HELD' -and $null -ne $Owner.hash -and $Count -ge 0 -and
        $At -ge 0 -and $At -le $B.Length-$Count -and $Owner.bytes -le 67108864L-$Count) 'INCIDENCE_OWNER_HOLD'
    if($Count -eq 0){return}
    $Owner.state='APPEND_PENDING'
    $Owner.hash.AppendData($B,$At,$Count)
    $Owner.bytes+=$Count;$Owner.state='HELD'
}
function Start-CensusDigest($Owner) {
    Need-Census ($Owner.state -ceq 'EMPTY' -and $null -eq $Owner.hash -and $null -eq $Owner.scratch -and
        -not $Owner.closeAttempted) 'INCIDENCE_OWNER_HOLD'
    $Owner.state='ACQUIRE_PENDING'
    $Owner.scratch=[byte[]]::new(64)
    $Owner.hash=[Security.Cryptography.IncrementalHash]::CreateHash([Security.Cryptography.HashAlgorithmName]::SHA256)
    Need-Census ($Owner.hash -is [IDisposable]) 'INCIDENCE_OWNER_HOLD'
    $Owner.state='HELD'
    $p=[Text.Encoding]::ASCII.GetBytes("FLTZ-LINK-CENSUS-R0"+[char]0)
    Need-Census ($p.Length -eq 20) 'INCIDENCE_OWNER_HOLD';Add-CensusSpan $Owner $p 0 $p.Length
}
function Add-CensusField($Owner,[int]$Width,[long]$Value) {
    Need-Census ($Owner.state -ceq 'HELD' -and $Width -in @(1,2,4) -and
        $Owner.used -ge 0 -and $Owner.used -le $Owner.scratch.Length-$Width -and
        $Value -ge -32768 -and $Value -le 4294967295L) 'INCIDENCE_OWNER_HOLD'
    for($k=0;$k -lt $Width;$k++){
        $Owner.scratch[$Owner.used+$k]=[byte](($Value -shr (8*$k)) -band 255L)
    };$Owner.used+=$Width
}
function Start-CensusRecord($Owner,[int]$Tag,[int]$Role) {
    Need-Census ($Owner.state -ceq 'HELD' -and $Owner.used -eq 0 -and $Tag -ge 0 -and $Tag -le 255 -and
        $Role -ge 0 -and $Role -le 10) 'INCIDENCE_OWNER_HOLD'
    Add-CensusField $Owner 1 $Tag;Add-CensusField $Owner 1 $Role
}
function Commit-CensusRecord($Owner,[int]$Expected) {
    Need-Census ($Owner.used -eq $Expected) 'INCIDENCE_RECORD_HOLD'
    Add-CensusSpan $Owner $Owner.scratch 0 $Owner.used
    $Owner.used=0
}
function Complete-CensusDigest($Owner,[int]$Roles) {
    Need-Census ($Owner.state -ceq 'HELD' -and $Roles -ge 1 -and $Roles -le 10 -and
        -not $Owner.closeAttempted -and $null -eq $Owner.digest) 'INCIDENCE_OWNER_HOLD'
    Start-CensusRecord $Owner 255 $Roles;Commit-CensusRecord $Owner 2
    $Owner.state='FINAL_PENDING';$Owner.digest=$Owner.hash.GetHashAndReset()
    Need-Census ($Owner.digest -is [byte[]] -and $Owner.digest.Length -eq 32) 'INCIDENCE_OWNER_HOLD'
    $Owner.result=[Convert]::ToHexString($Owner.digest).ToLowerInvariant()
    $Owner.state='CLOSE_PENDING';$Owner.closeAttempted=$true;$Owner.hash.Dispose();$Owner.hash=$null
    [Array]::Clear($Owner.digest,0,$Owner.digest.Length);$Owner.digest=$null
    [Array]::Clear($Owner.scratch,0,$Owner.scratch.Length);$Owner.scratch=$null
    $Owner.knownClose=$true;$Owner.state='KNOWN'
    return [pscustomobject]@{bytes=$Owner.bytes;sha256=$Owner.result;knownClose=$true;linkAdmission=$false}
}
function Stop-CensusDigest($Owner) {
    # Only a caller that knows a pure structural refusal may retire a known,
    # non-pending hash owner; do not retry an uncertain append/final/Dispose.
    Need-Census ($Owner.state -ceq 'HELD' -and -not $Owner.closeAttempted -and $null -ne $Owner.hash) 'INCIDENCE_OWNER_HOLD'
    $Owner.state='CLOSE_PENDING';$Owner.closeAttempted=$true;$Owner.hash.Dispose();$Owner.hash=$null
    [Array]::Clear($Owner.scratch,0,$Owner.scratch.Length);$Owner.scratch=$null;$Owner.used=0
    $Owner.knownClose=$true;$Owner.state='ABORTED'
}
function Add-CensusRegion([long[]]$Regions,[ref]$Used,[long]$Start,[long]$Length,[long]$Floor,[long]$End) {
    Need-Census ($Start -ge $Floor -and $Length -gt 0 -and $Start -le $End-$Length -and
        $Used.Value -lt $Regions.Length) 'COFF_REGION'
    # Both fields <=16MiB; positive signed 64-bit key sorts by start then end.
    $Regions[$Used.Value]=$Start*4294967296L+$Start+$Length;$Used.Value++
}
function New-CensusOwnedNames {
    return [pscustomobject]@{state='EMPTY';bytes=$null;offsets=$null;lengths=$null;counts=$null;sorted=$null;
        count=0;used=0;rawEpoch=0;closeAttempted=$false;knownClose=$false}
}
function Test-CensusOwnedNames($Pool) {
    return ($Pool.state -ceq 'COPIED' -and $Pool.bytes -is [byte[]] -and $Pool.offsets -is [int[]] -and
        $Pool.lengths -is [uint16[]] -and $Pool.counts -is [int[]] -and $Pool.sorted -is [int[]] -and
        $Pool.count -eq $Pool.offsets.Length -and $Pool.count -eq $Pool.lengths.Length -and
        $Pool.count -eq $Pool.counts.Length -and $Pool.count -eq $Pool.sorted.Length -and
        $Pool.used -eq $Pool.bytes.Length -and $Pool.rawEpoch -gt 0 -and -not $Pool.closeAttempted)
}
function Copy-CensusOwnedNames($Pool,[byte[]]$Raw,[int[]]$Offsets,[uint16[]]$Lengths,[int[]]$Indices,
    [int[]]$Leader,[int]$Candidates,[int]$Remaining,[int]$Epoch,[long[]]$Budget) {
    Need-Census ($Pool.state -ceq 'EMPTY' -and $null -eq $Pool.bytes -and $Epoch -gt 0 -and
        $Candidates -ge 0 -and $Candidates -le $Indices.Length -and $Remaining -ge 0 -and $Remaining -le 32768 -and
        $Leader.Length -eq $Offsets.Length) 'NAME_OWNER_HOLD'
    [int]$groups=0;[long]$bytes=0;$i=0
    while($i -lt $Candidates){
        $left=$Indices[$i];$j=$i+1
        while($j -lt $Candidates){
            $right=$Indices[$j]
            if((Compare-CensusName $Raw $Offsets[$left] $Lengths[$left] $Raw $Offsets[$right] $Lengths[$right] $Budget) -ne 0){break}
            $j++
        }
        Need-Census ($groups -lt $Remaining) 'NAME_DISTINCT_CAP_HOLD'
        Need-Census ($bytes -le 8388608L-$Lengths[$left] -and $Leader[$left] -eq 0) 'NAME_POOL_CAP_HOLD'
        $Leader[$left]=$j-$i;$groups++;$bytes+=$Lengths[$left];$i=$j
    }
    # Reserve the complete private owner before any allocation/copy.
    $Pool.state='COPY_PENDING';$Pool.rawEpoch=$Epoch
    $Pool.bytes=[byte[]]::new([int]$bytes);$Pool.offsets=[int[]]::new($groups)
    $Pool.lengths=[uint16[]]::new($groups);$Pool.counts=[int[]]::new($groups)
    $Pool.sorted=[int[]]::new($groups);$Pool.count=$groups
    [int]$g=0;[int]$cursor=0
    for($i=0;$i -lt $Leader.Length;$i++){
        if($Leader[$i] -le 0){continue}
        $n=[int]$Lengths[$i]
        Need-Census ($g -lt $groups -and $cursor -le $Pool.bytes.Length-$n) 'NAME_POOL_CAP_HOLD'
        [Array]::Copy($Raw,$Offsets[$i],$Pool.bytes,$cursor,$n)
        $Pool.offsets[$g]=$cursor;$Pool.lengths[$g]=[uint16]$n;$Pool.counts[$g]=$Leader[$i]
        $Leader[$i]=-$g-1;$g++;$cursor+=$n
    }
    Need-Census ($g -eq $groups -and $cursor -eq $Pool.bytes.Length) 'NAME_POOL_CAP_HOLD'
    $i=0;$g=0
    while($i -lt $Candidates){
        $left=$Indices[$i];$pos=-$Leader[$left]-1
        Need-Census ($pos -ge 0 -and $pos -lt $groups -and $g -lt $groups) 'NAME_OWNER_HOLD'
        $Pool.sorted[$g]=$pos;$g++;$i+=$Pool.counts[$pos]
    }
    Need-Census ($g -eq $groups) 'NAME_OWNER_HOLD'
    $Pool.used=$cursor;$Pool.state='COPIED'
    Need-Census (Test-CensusOwnedNames $Pool) 'NAME_OWNER_HOLD'
}
function Close-CensusOwnedNames($Pool) {
    Need-Census ((Test-CensusOwnedNames $Pool) -and -not $Pool.closeAttempted) 'NAME_OWNER_HOLD'
    $Pool.state='CLOSE_PENDING';$Pool.closeAttempted=$true
    # Retire descriptors before the private byte owner; no raw-object offset is retained.
    [Array]::Clear($Pool.sorted,0,$Pool.sorted.Length);$Pool.sorted=$null
    [Array]::Clear($Pool.counts,0,$Pool.counts.Length);$Pool.counts=$null
    [Array]::Clear($Pool.lengths,0,$Pool.lengths.Length);$Pool.lengths=$null
    [Array]::Clear($Pool.offsets,0,$Pool.offsets.Length);$Pool.offsets=$null
    [Array]::Clear($Pool.bytes,0,$Pool.bytes.Length);$Pool.bytes=$null
    $Pool.knownClose=$true;$Pool.state='KNOWN'
}
function Get-CensusDirective([byte[]]$B,[int]$At,[int]$Count) {
    [int]$tokens=0;[int]$defaults=0;[int]$mismatch=0;[int]$other=0;[int]$msvcrt=0
    $i=$At;$end=$At+$Count
    if($Count -ge 3 -and $B[$i] -eq 239 -and $B[$i+1] -eq 187 -and $B[$i+2] -eq 191){$i+=3}
    while($i -lt $end){
        while($i -lt $end -and $B[$i] -in @(9,10,13,32)){$i++}
        if($i -eq $end){break}
        $start=$i;[bool]$quoted=$false
        while($i -lt $end){
            $c=$B[$i]
            if(-not $quoted -and $c -in @(9,10,13,32)){break}
            Need-Census ($c -ge 32 -and $c -le 126 -and $i-$start -lt 1024) 'DIRECTIVE_SHAPE_HOLD'
            if($c -eq 34){$quoted=-not $quoted};$i++
        }
        Need-Census (-not $quoted -and $i -gt $start -and $tokens -lt 4096) 'DIRECTIVE_SHAPE_HOLD'
        # Bounded ephemeral token only; no raw token or path in the receipt.
        $token=[Text.Encoding]::ASCII.GetString($B,$start,$i-$start);$tokens++
        if($token -cmatch '\A/DEFAULTLIB:"[A-Za-z0-9._-]{1,64}"\z'){
            $defaults++;if($token -ceq '/DEFAULTLIB:"MSVCRT"'){$msvcrt++}
        }elseif($token -cmatch '\A/FAILIFMISMATCH:"(?:_MSC_VER|_ITERATOR_DEBUG_LEVEL|RuntimeLibrary)=[A-Za-z0-9._-]{1,128}"\z'){$mismatch++}
        else{$other++}
        $token=$null
    }
    return [pscustomobject]@{tokens=$tokens;defaults=$defaults;msvcrt=$msvcrt;mismatch=$mismatch;other=$other}
}
function Get-CensusObject([byte[]]$B,[int]$Role,[int]$RemainingNames,[int]$Epoch,$Digest,$Pool) {
    Need-Census ($Role -in @(0,1) -and $B.Length -ge 60 -and $B.Length -le 16777216 -and
        (Read-CensusLe $B 0 2 'COFF_HEADER') -eq 34404 -and
        (Read-CensusLe $B 16 2 'COFF_HEADER') -eq 0 -and
        (Read-CensusLe $B 18 2 'COFF_HEADER') -eq 0 -and $Digest.state -ceq 'HELD' -and
        $Pool.state -ceq 'EMPTY') 'COFF_HEADER'
    [int]$sections=Read-CensusLe $B 2 2 'COFF_HEADER'
    [long]$symStart=Read-CensusLe $B 8 4 'COFF_SYMBOL_EXTENT'
    [long]$slots=Read-CensusLe $B 12 4 'COFF_SYMBOL_EXTENT'
    $headerEnd=20L+40L*$sections
    Need-Census ($sections -ge 1 -and $sections -le 4096 -and $headerEnd -le $B.Length -and
        $slots -ge 1 -and $slots -le 262144 -and $symStart -ge $headerEnd -and
        $symStart -le $B.Length-4L -and 18L*$slots -le $B.Length-4L-$symStart) 'COFF_SYMBOL_EXTENT'
    [int]$stringStart=$symStart+18L*$slots
    Need-Census ((Read-CensusLe $B $stringStart 4 'COFF_STRING_EXTENT') -eq $B.Length-$stringStart) 'COFF_STRING_EXTENT'
    [long[]]$regions=[long[]]::new(1+2*$sections);[int]$regionUsed=0
    Add-CensusRegion $regions ([ref]$regionUsed) $symStart ($B.Length-$symStart) $headerEnd $B.Length
    [uint16[]]$association=[uint16[]]::new($sections)
    [byte[]]$sectionAuxSeen=[byte[]]::new($sections)
    [byte[]]$sectionSelection=[byte[]]::new($sections)
    [byte[]]$sectionComdat=[byte[]]::new($sections)
    [long]$relocations=0;[long]$directiveBytes=0
    [int]$directiveTokens=0;[int]$directiveDefaults=0;[int]$directiveMsvcrt=0;[int]$directiveMismatch=0;[int]$directiveOther=0
    [long[]]$compare=[long[]]@(0,67108864L)
    $dname=[Text.Encoding]::ASCII.GetBytes('.drectve')
    for($i=0;$i -lt $sections;$i++){
        $p=20+40*$i
        Need-Census ((Read-CensusLe $B ($p+8) 4 'COFF_SECTION') -eq 0 -and
            (Read-CensusLe $B ($p+12) 4 'COFF_SECTION') -eq 0 -and
            (Read-CensusLe $B ($p+28) 4 'COFF_SECTION') -eq 0 -and
            (Read-CensusLe $B ($p+34) 2 'COFF_SECTION') -eq 0) 'COFF_SECTION'
        $size=Read-CensusLe $B ($p+16) 4 'COFF_SECTION';$raw=Read-CensusLe $B ($p+20) 4 'COFF_SECTION'
        $rel=Read-CensusLe $B ($p+24) 4 'COFF_SECTION';$nr=Read-CensusLe $B ($p+32) 2 'COFF_SECTION'
        $flags=Read-CensusLe $B ($p+36) 4 'COFF_SECTION'
        if(($flags -band 16777216L) -ne 0){
            Need-Census ($nr -eq 65535 -and $rel -gt 0) 'RELOC_OVERFLOW_SHAPE'
            throw 'RELOC_OVERFLOW_UNASSESSED'
        }
        if(($flags -band 4096L) -ne 0){$sectionComdat[$i]=1}
        if($raw -eq 0){
            Need-Census ($size -eq 0 -or (($flags -band 128L) -ne 0 -and $nr -eq 0)) 'COFF_SECTION'
        }else{Add-CensusRegion $regions ([ref]$regionUsed) $raw $size $headerEnd $B.Length}
        if($nr -eq 0){Need-Census ($rel -eq 0) 'COFF_SECTION'}
        else{Need-Census ($raw -gt 0 -and $size -gt 0) 'COFF_SECTION';Add-CensusRegion $regions ([ref]$regionUsed) $rel (10L*$nr) $headerEnd $B.Length}
        Need-Census ($relocations -le 262144L-$nr) 'COFF_RELOCATION_CAP';$relocations+=$nr
        $name=Read-CensusName $B $p $stringStart $true
        if($name[1] -eq 8 -and (Compare-CensusName $B $name[0] $name[1] $dname 0 8 $compare) -eq 0){
            Need-Census ($size -gt 0 -and $raw -gt 0 -and $directiveBytes -le 65536L-$size) 'DIRECTIVE_SHAPE_HOLD'
            $directiveBytes+=$size;$d=Get-CensusDirective $B ([int]$raw) ([int]$size)
            Need-Census ($directiveTokens -le 4096-$d.tokens) 'DIRECTIVE_SHAPE_HOLD'
            $directiveTokens+=$d.tokens;$directiveDefaults+=$d.defaults;$directiveMsvcrt+=$d.msvcrt
            $directiveMismatch+=$d.mismatch;$directiveOther+=$d.other
        }
    }
    [Array]::Sort([Array]$regions,0,$regionUsed)
    $last=$headerEnd
    for($i=0;$i -lt $regionUsed;$i++){
        $start=$regions[$i] -shr 32;$end=$regions[$i] -band 4294967295L
        Need-Census ($start -ge $last -and $end -gt $start) 'COFF_REGION';$last=$end
    }
    # Fixed primitive columns: 24 requested bytes per physical symbol slot.
    [byte[]]$slotKind=[byte[]]::new([int]$slots)
    [int[]]$nameOff=[int[]]::new([int]$slots)
    [uint16[]]$nameLen=[uint16[]]::new([int]$slots)
    [byte[]]$kind=[byte[]]::new([int]$slots);[byte[]]$auxKind=[byte[]]::new([int]$slots)
    [byte[]]$selection=[byte[]]::new([int]$slots);[uint16[]]$assoc=[uint16[]]::new([int]$slots)
    [int[]]$indices=[int[]]::new([int]$slots);[int[]]$temp=[int[]]::new([int]$slots)
    [int[]]$leaders=[int[]]::new([int]$slots)
    [int[]]$storageCounts=[int[]]::new(256);[int[]]$classes=[int[]]::new(13)
    [int[]]$auxCounts=[int[]]::new(7);[int[]]$comdatCounts=[int[]]::new(8)
    [int[]]$weakCounts=[int[]]::new(5);[int]$primary=0;[int]$auxTotal=0;[int]$candidates=0
    [long]$nameBytes=0;[int]$slot=0;[int]$associationEdges=0
    while($slot -lt $slots){
        $p=[int]($symStart+18L*$slot)
        $n=Read-CensusName $B $p $stringStart $false
        Need-Census ($nameBytes -le 8388608L-$n[1]) 'NAME_POOL_CAP_HOLD';$nameBytes+=$n[1]
        $nameOff[$slot]=$n[0];$nameLen[$slot]=[uint16]$n[1]
        $value=Read-CensusLe $B ($p+8) 4 'COFF_SYMBOL'
        $sec=Read-CensusLe $B ($p+12) 2 'COFF_SYMBOL';if($sec -ge 32768){$sec-=65536}
        $type=Read-CensusLe $B ($p+14) 2 'COFF_SYMBOL';$storage=[int]$B[$p+16];$aux=[int]$B[$p+17]
        Need-Census ($sec -ge -2 -and $sec -le $sections -and $aux -le $slots-$slot-1) 'AUX_SHAPE'
        $slotKind[$slot]=1;$primary++;$auxTotal+=$aux;$storageCounts[$storage]++
        for($j=1;$j -le $aux;$j++){$slotKind[$slot+$j]=2}
        [int]$c=11;[int]$ac=if($aux -gt 0){6}else{0}
        if($storage -eq 2){
            if($sec -gt 0){
                $c=1
                if($aux -eq 1 -and ($type -band 32) -ne 0){$ac=4}
            }elseif($sec -eq 0 -and $value -eq 0 -and $aux -eq 1){$c=4;$ac=2}
            elseif($sec -eq 0 -and $value -eq 0 -and $aux -eq 0){$c=2}
            elseif($sec -eq 0 -and $value -gt 0 -and $aux -eq 0){$c=3}
            elseif($sec -eq -1 -and $aux -eq 0){$c=6}
            else{$c=10;Need-Census (-not($sec -eq 0 -and $value -eq 0 -and $aux -gt 1)) 'AUX_SHAPE'}
        }elseif($storage -eq 105){
            Need-Census ($sec -eq 0 -and $value -eq 0 -and $aux -eq 1) 'AUX_SHAPE'
            $c=5;$ac=2
        }elseif($storage -eq 3){
            $c=8
            if($sec -gt 0 -and $value -eq 0 -and $type -eq 0 -and $aux -eq 1){
                $sectionName=Read-CensusName $B (20+40*($sec-1)) $stringStart $true
                if((Compare-CensusName $B $n[0] $n[1] $B $sectionName[0] $sectionName[1] $compare) -eq 0){
                    $c=7;$ac=1
                    Need-Census ($sectionAuxSeen[$sec-1] -eq 0) 'COMDAT_ASSOC_TARGET'
                    $sectionAuxSeen[$sec-1]=1
                    $selection[$slot]=$B[$p+32];$sectionSelection[$sec-1]=$selection[$slot]
                    if($sectionComdat[$sec-1] -eq 1){
                        $q=[Math]::Min(7,[int]$selection[$slot]);$comdatCounts[$q]++
                        if($selection[$slot] -eq 5){
                            $target=Read-CensusLe $B ($p+30) 2 'COMDAT_ASSOC_TARGET'
                            Need-Census ($target -ge 1 -and $target -le $sections -and
                                (Read-CensusLe $B ($p+34) 2 'COMDAT_ASSOC_TARGET') -eq 0) 'COMDAT_ASSOC_TARGET'
                            $assoc[$slot]=[uint16]$target;$association[$sec-1]=[uint16]$target;$associationEdges++
                        }
                    }else{Need-Census ($selection[$slot] -eq 0) 'COMDAT_ASSOC_TARGET'}
                }
            }
        }elseif($storage -eq 103){
            Need-Census ($sec -eq -2 -and $aux -ge 1) 'AUX_SHAPE';$c=9;$ac=3
        }elseif($storage -eq 101){
            $c=12;if($aux -eq 1){$ac=5}
        }
        $kind[$slot]=[byte]$c;$auxKind[$slot]=[byte]$ac;$classes[$c]++
        $auxCounts[$ac]+=$aux
        if($storage -in @(2,105)){
            $indices[$candidates]=$slot;$candidates++
        }
        $slot+=1+$aux
    }
    Need-Census ($slot -eq $slots -and $primary+$auxTotal -eq $slots) 'AUX_SHAPE'
    # Association graph: fixed color/path arrays, each node retired once.
    [byte[]]$color=[byte[]]::new($sections);[int[]]$chain=[int[]]::new($sections)
    for($i=0;$i -lt $sections;$i++){
        if($sectionComdat[$i] -eq 1){Need-Census ($sectionAuxSeen[$i] -eq 1) 'COMDAT_ASSOC_TARGET'}
        if($association[$i] -eq 0 -or $color[$i] -eq 2){continue}
        $n=0;$current=$i
        while($association[$current] -ne 0 -and $color[$current] -eq 0){
            $color[$current]=1;$chain[$n]=$current;$n++
            $current=[int]$association[$current]-1
            Need-Census ($current -ge 0 -and $current -lt $sections -and $sectionComdat[$current] -eq 1 -and
                $sectionAuxSeen[$current] -eq 1) 'COMDAT_ASSOC_TARGET'
        }
        Need-Census ($color[$current] -ne 1) 'COMDAT_ASSOC_CYCLE'
        for($j=0;$j -lt $n;$j++){$color[$chain[$j]]=2}
    }
    for($slot=0;$slot -lt $slots;$slot++){
        if($slotKind[$slot] -ne 1 -or $auxKind[$slot] -ne 2){continue}
        $p=[int]($symStart+18L*$slot);$tag=Read-CensusLe $B ($p+18) 4 'WEAK_TAG'
        Need-Census ($tag -lt $slots -and $slotKind[$tag] -eq 1) 'WEAK_TAG'
        $mode=Read-CensusLe $B ($p+22) 4 'WEAK_TAG'
        if($mode -ge 1 -and $mode -le 3){$weakCounts[$mode]++}else{$weakCounts[4]++}
    }
    # Emit one root canonical record stream, raw names borrowed only within this source owner.
    Start-CensusRecord $Digest 16 $Role
    foreach($v in @($B.Length,$sections,$slots,$primary,$auxTotal,$relocations)){Add-CensusField $Digest 4 $v}
    Commit-CensusRecord $Digest 26
    for($slot=0;$slot -lt $slots;$slot++){
        if($slotKind[$slot] -ne 1){continue}
        $p=[int]($symStart+18L*$slot)
        $sec=Read-CensusLe $B ($p+12) 2 'COFF_SYMBOL';if($sec -ge 32768){$sec-=65536}
        $tag=4294967295L;$mode=4294967295L
        if($auxKind[$slot] -eq 2){$tag=Read-CensusLe $B ($p+18) 4 'WEAK_TAG';$mode=Read-CensusLe $B ($p+22) 4 'WEAK_TAG'}
        Start-CensusRecord $Digest 17 $Role
        Add-CensusField $Digest 4 $slot;Add-CensusField $Digest 1 $B[$p+16];Add-CensusField $Digest 2 $sec
        Add-CensusField $Digest 4 (Read-CensusLe $B ($p+8) 4 'COFF_SYMBOL')
        Add-CensusField $Digest 2 (Read-CensusLe $B ($p+14) 2 'COFF_SYMBOL')
        Add-CensusField $Digest 1 $B[$p+17];Add-CensusField $Digest 1 $kind[$slot];Add-CensusField $Digest 1 $auxKind[$slot]
        Add-CensusField $Digest 4 $tag;Add-CensusField $Digest 4 $mode;Add-CensusField $Digest 1 $selection[$slot]
        Add-CensusField $Digest 4 $assoc[$slot];Add-CensusField $Digest 2 $nameLen[$slot]
        Commit-CensusRecord $Digest 33;Add-CensusSpan $Digest $B $nameOff[$slot] $nameLen[$slot]
    }
    [int[]]$relocTypes=[int[]]::new(17);[int[]]$relocTargets=[int[]]::new(13)
    [int]$ordinary=0;[int]$ignored=0;[int]$span=0;[int]$pair=0
    for($i=0;$i -lt $sections;$i++){
        $sh=20+40*$i;$rawSize=Read-CensusLe $B ($sh+16) 4 'COFF_SECTION'
        $rel=Read-CensusLe $B ($sh+24) 4 'COFF_SECTION';$count=Read-CensusLe $B ($sh+32) 2 'COFF_SECTION'
        [bool]$pairRequired=$false
        for($j=0;$j -lt $count;$j++){
            $p=[int]($rel+10L*$j);$va=Read-CensusLe $B $p 4 'RELOC_SHAPE_HOLD'
            $index=Read-CensusLe $B ($p+4) 4 'RELOC_SHAPE_HOLD';$type=Read-CensusLe $B ($p+8) 2 'RELOC_SHAPE_HOLD'
            [int]$rk=0
            if($pairRequired){
                Need-Census ($type -eq 15) 'RELOC_PAIR_SHAPE_HOLD'
                $rk=4;$pair++;$pairRequired=$false
            }elseif($type -eq 0){$rk=2;$ignored++}
            elseif($type -eq 14 -or $type -eq 16){
                Need-Census ($j+1 -lt $count -and $va -lt $rawSize) 'RELOC_PAIR_SHAPE_HOLD'
                $rk=3;$span++;$pairRequired=$true
            }elseif($type -eq 15){throw 'RELOC_PAIR_SHAPE_HOLD'}
            elseif($type -ge 1 -and $type -le 12){
                Need-Census ($va -lt $rawSize -and $index -lt $slots -and $slotKind[$index] -eq 1) 'RELOC_PRIMARY'
                $rk=1;$ordinary++;$relocTargets[$kind[$index]]++
            }else{throw 'RELOC_TYPE_UNASSESSED_HOLD'}
            $relocTypes[$type]++
            Start-CensusRecord $Digest 18 $Role
            foreach($v in @(($i+1),$j,$va,$index)){Add-CensusField $Digest 4 $v}
            Add-CensusField $Digest 2 $type;Add-CensusField $Digest 1 $rk;Commit-CensusRecord $Digest 21
        }
        Need-Census (-not $pairRequired) 'RELOC_PAIR_SHAPE_HOLD'
    }
    Need-Census ($ordinary+$ignored+$span+$pair -eq $relocations -and $span -eq $pair) 'RELOC_SHAPE_HOLD'
    Start-CensusRecord $Digest 19 $Role;Add-CensusField $Digest 4 $directiveBytes;Commit-CensusRecord $Digest 6
    for($i=0;$i -lt $sections;$i++){
        $p=20+40*$i;$nm=Read-CensusName $B $p $stringStart $true
        if($nm[1] -eq 8 -and (Compare-CensusName $B $nm[0] $nm[1] $dname 0 8 $compare) -eq 0){
            $raw=Read-CensusLe $B ($p+20) 4 'DIRECTIVE_SHAPE_HOLD';$size=Read-CensusLe $B ($p+16) 4 'DIRECTIVE_SHAPE_HOLD'
            Add-CensusSpan $Digest $B ([int]$raw) ([int]$size)
        }
    }
    Start-CensusRecord $Digest 31 $Role
    foreach($v in @($primary,$auxTotal,$ordinary,$relocations)){Add-CensusField $Digest 4 $v};Commit-CensusRecord $Digest 18
    Sort-CensusIndex $B $nameOff $nameLen $null $indices $temp $candidates $compare
    Copy-CensusOwnedNames $Pool $B $nameOff $nameLen $indices $leaders $candidates $RemainingNames $Epoch $compare
    # Complete shape is not semantic admission. Unknown classifications remain link HOLD.
    $state='CENSUS_COMPLETE_LINK_HOLD'
    if($classes[11] -gt 0){$state='CENSUS_COMPLETE_UNSUPPORTED_CLASS'}
    elseif($weakCounts[4] -gt 0){$state='CENSUS_COMPLETE_UNKNOWN_WEAK_MODE'}
    elseif($comdatCounts[7] -gt 0 -or $comdatCounts[0] -gt 0){$state='CENSUS_COMPLETE_UNKNOWN_COMDAT_SELECTION'}
    elseif($span -gt 0){$state='CENSUS_COMPLETE_UNSUPPORTED_RELOC_CLASS'}
    # Return typed aggregate counts only. The caller retains the independently copied pool.
    return [pscustomobject]@{sections=$sections;slots=$slots;primary=$primary;aux=$auxTotal;storage=$storageCounts;
        classes=$classes;auxClasses=$auxCounts;weakModes=$weakCounts;comdat=$comdatCounts;associationEdges=$associationEdges;
        relocations=$relocations;ordinaryRelocations=$ordinary;ignoredAbsolute=$ignored;span=$span;pair=$pair;
        relocationTypes=$relocTypes;relocationTargets=$relocTargets;nameOccurrenceBytes=$nameBytes;directOccurrences=$candidates;
        directDistinct=$Pool.count;directPoolBytes=$Pool.used;compareBytes=$compare[0];directiveBytes=$directiveBytes;
        directiveTokens=$directiveTokens;defaultLibraries=$directiveDefaults;defaultMsvcrt=$directiveMsvcrt;
        failIfMismatch=$directiveMismatch;directiveOther=$directiveOther;linkAdmission=$false;state=$state}
}
function Read-CensusArchiveText([byte[]]$B,[int]$At,[int]$Count) {
    Need-Census ($At -ge 0 -and $Count -ge 1 -and $At -le $B.Length-$Count) 'ARCHIVE_LAYOUT'
    for($i=0;$i -lt $Count;$i++){Need-Census ($B[$At+$i] -ge 32 -and $B[$At+$i] -le 126) 'ARCHIVE_LAYOUT'}
    return [Text.Encoding]::ASCII.GetString($B,$At,$Count).TrimEnd([char]32)
}
function Read-CensusArchiveNumber([byte[]]$B,[int]$At,[int]$Width,[int]$Radix,[bool]$Blank,[bool]$Signed) {
    Need-Census ($At -ge 0 -and $Width -ge 1 -and $At -le $B.Length-$Width -and $Radix -in @(8,10)) 'ARCHIVE_LAYOUT'
    [long]$v=0;[int]$digits=0;[bool]$padding=$false;[int]$sign=1
    for($i=0;$i -lt $Width;$i++){
        $c=$B[$At+$i]
        if($i -eq 0 -and $Signed -and $c -eq 45){$sign=-1;continue}
        if($c -eq 32){$padding=$true;continue}
        Need-Census (-not $padding -and $c -ge 48 -and $c -lt (48+$Radix) -and
            $v -le ([long]::MaxValue-($c-48))/$Radix) 'ARCHIVE_LAYOUT'
        $v=$v*$Radix+($c-48);$digits++
    }
    Need-Census ($digits -gt 0 -or ($Blank -and $sign -eq 1)) 'ARCHIVE_LAYOUT';return $sign*$v
}
function Find-CensusMember([int[]]$Offsets,[int]$Count,[long]$Wanted) {
    $left=0;$right=$Count
    while($left -lt $right){
        $mid=$left+(($right-$left) -shr 1)
        if($Offsets[$mid] -lt $Wanted){$left=$mid+1}else{$right=$mid}
    }
    if($left -lt $Count -and $Offsets[$left] -eq $Wanted){return $left};return -1
}
function Get-CensusImport([byte[]]$B,[int]$At,[int]$Size) {
    Need-Census ($Size -ge 20 -and $At -ge 0 -and $At -le $B.Length-$Size -and
        (Read-CensusLe $B $At 2 'IMPORT_HEADER') -eq 0 -and
        (Read-CensusLe $B ($At+2) 2 'IMPORT_HEADER') -eq 65535 -and
        (Read-CensusLe $B ($At+4) 2 'IMPORT_HEADER') -eq 0 -and
        (Read-CensusLe $B ($At+6) 2 'IMPORT_HEADER') -eq 34404) 'IMPORT_HEADER'
    $data=Read-CensusLe $B ($At+12) 4 'IMPORT_EXTENT'
    Need-Census ($data -eq $Size-20) 'IMPORT_EXTENT'
    $info=Read-CensusLe $B ($At+18) 2 'IMPORT_HEADER'
    $type=$info -band 3;$nt=($info -shr 2) -band 7
    Need-Census (($info -band 65504) -eq 0 -and $type -le 2 -and $nt -le 4) 'IMPORT_KIND_HOLD'
    $off=$At+20;$end=$At+$Size
    $n=Read-CensusTerminated $B $off $end 'IMPORT_NAME_SHAPE_HOLD';$null=Test-CensusNameClass $B $off $n 'IMPORT' $false;$off+=$n+1
    $n=Read-CensusTerminated $B $off $end 'IMPORT_NAME_SHAPE_HOLD';$null=Test-CensusNameClass $B $off $n 'IMPORT' $false;$off+=$n+1
    if($nt -eq 4){$n=Read-CensusTerminated $B $off $end 'IMPORT_NAME_SHAPE_HOLD';$null=Test-CensusNameClass $B $off $n 'IMPORT' $false;$off+=$n+1}
    Need-Census ($off -eq $end) 'IMPORT_NAME_SHAPE_HOLD'
    return ,([int[]]@($type,$nt))
}
function Compare-CensusArchivePair([byte[]]$B,$A,[int]$Ai,$C,[int]$Ci,[long[]]$Budget) {
    $cmp=Compare-CensusName $B $A.offsets[$Ai] $A.lengths[$Ai] $B $C.offsets[$Ci] $C.lengths[$Ci] $Budget
    if($cmp -ne 0){return $cmp}
    if($A.members[$Ai] -lt $C.members[$Ci]){return -1}
    if($A.members[$Ai] -gt $C.members[$Ci]){return 1};return 0
}
function New-CensusDirectory([int]$Rows) {
    Need-Census ($Rows -ge 0 -and $Rows -le 131072) 'DIRECTORY_SHAPE_HOLD'
    return [pscustomobject]@{count=$Rows;offsets=[int[]]::new($Rows);lengths=[uint16[]]::new($Rows);
        members=[int[]]::new($Rows);sorted=[int[]]::new($Rows);scratch=[int[]]::new($Rows)}
}
function Read-CensusDirectoryOne([byte[]]$B,[int]$At,[int]$Size,[int[]]$Objects,[int]$Count,[int]$RowsRemaining,[bool]$CldOpaqueAuthorized) {
    Need-Census ($Size -ge 4 -and $At -ge 0 -and $At -le $B.Length-$Size) 'DIRECTORY_SHAPE_HOLD'
    [long]$n=Read-CensusBe32 $B $At 'DIRECTORY_SHAPE_HOLD'
    Need-Census ($n -le 131072 -and 2L*$n -le $RowsRemaining -and 4L+4L*$n -le $Size) 'DIRECTORY_SHAPE_HOLD'
    $d=New-CensusDirectory ([int]$n);$pos=$At+4+4*[int]$n;$end=$At+$Size;[long]$last=-1
    for($i=0;$i -lt $n;$i++){
        $off=Read-CensusBe32 $B ($At+4+4*$i) 'DIRECTORY_OFFSET_HOLD'
        Need-Census ($off -ge $last -and (Find-CensusMember $Objects $Count $off) -ge 0) 'DIRECTORY_OFFSET_HOLD'
        $last=$off;$len=Read-CensusTerminated $B $pos $end 'DIRECTORY_NAME_HOLD'
        $null=Test-CensusNameClass $B $pos $len 'DIRECTORY' $CldOpaqueAuthorized
        $d.offsets[$i]=$pos;$d.lengths[$i]=[uint16]$len;$d.members[$i]=[int]$off;$d.sorted[$i]=$i
        $pos+=$len+1
    }
    Need-Census ($pos -eq $end) 'DIRECTORY_SHAPE_HOLD';return $d
}
function Read-CensusDirectoryTwo([byte[]]$B,[int]$At,[int]$Size,[int[]]$Objects,[int]$Count,[int]$Expected,[long[]]$Budget,[bool]$CldOpaqueAuthorized) {
    Need-Census ($Size -ge 8 -and $At -ge 0 -and $At -le $B.Length-$Size) 'DIRECTORY_SHAPE_HOLD'
    $m=Read-CensusLe $B $At 4 'DIRECTORY_SHAPE_HOLD'
    Need-Census ($m -eq $Count -and 8L+4L*$m -le $Size) 'DIRECTORY_SHAPE_HOLD'
    for($i=0;$i -lt $Count;$i++){
        Need-Census ((Read-CensusLe $B ($At+4+4*$i) 4 'DIRECTORY_OFFSET_HOLD') -eq $Objects[$i]) 'DIRECTORY_OFFSET_HOLD'
    }
    $n=Read-CensusLe $B ($At+4+4*$Count) 4 'DIRECTORY_SHAPE_HOLD'
    Need-Census ($n -eq $Expected -and $n -le 131072 -and 8L+4L*$m+2L*$n -le $Size) 'DIRECTORY_SHAPE_HOLD'
    $d=New-CensusDirectory ([int]$n);$iAt=$At+8+4*$Count;$pos=$iAt+2*[int]$n;$end=$At+$Size
    for($i=0;$i -lt $n;$i++){
        $ix=Read-CensusLe $B ($iAt+2*$i) 2 'DIRECTORY_INDEX_HOLD'
        Need-Census ($ix -ge 1 -and $ix -le $Count) 'DIRECTORY_INDEX_HOLD'
        $len=Read-CensusTerminated $B $pos $end 'DIRECTORY_NAME_HOLD'
        $null=Test-CensusNameClass $B $pos $len 'DIRECTORY' $CldOpaqueAuthorized
        $d.offsets[$i]=$pos;$d.lengths[$i]=[uint16]$len;$d.members[$i]=$Objects[$ix-1];$d.sorted[$i]=$i
        if($i -gt 0){
            Need-Census ((Compare-CensusName $B $d.offsets[$i-1] $d.lengths[$i-1] $B $pos $len $Budget) -le 0) 'DIRECTORY_ORDER_HOLD'
        }
        $pos+=$len+1
    }
    Need-Census ($pos -eq $end) 'DIRECTORY_SHAPE_HOLD';return $d
}
function Get-CensusDirectoryBuckets([byte[]]$B,$D,$Pool,[long[]]$Budget) {
    Need-Census (Test-CensusOwnedNames $Pool) 'NAME_OWNER_HOLD'
    [int[]]$unique=[int[]]::new(3);[int[]]$occurrence=[int[]]::new(3)
    [int]$di=0
    for($pi=0;$pi -lt $Pool.count;$pi++){
        $p=$Pool.sorted[$pi]
        Need-Census ($p -ge 0 -and $p -lt $Pool.count) 'NAME_OWNER_HOLD'
        while($di -lt $D.count){
            $directoryIndex=$D.sorted[$di]
            $cmp=Compare-CensusName $B $D.offsets[$directoryIndex] $D.lengths[$directoryIndex] $Pool.bytes $Pool.offsets[$p] $Pool.lengths[$p] $Budget
            if($cmp -ge 0){break};$di++
        }
        $start=$di
        while($di -lt $D.count){
            $directoryIndex=$D.sorted[$di]
            $cmp=Compare-CensusName $B $D.offsets[$directoryIndex] $D.lengths[$directoryIndex] $Pool.bytes $Pool.offsets[$p] $Pool.lengths[$p] $Budget
            if($cmp -ne 0){break};$di++
        }
        $bucket=[Math]::Min(2,$di-$start);$unique[$bucket]++;$occurrence[$bucket]+=$Pool.counts[$p]
    }
    return [pscustomobject]@{unique=$unique;occurrences=$occurrence;ownedNames=$Pool.count;
        basis='RAW_DIRECTORY_PAIR_ROW_MULTIPLICITY_NOT_PROVIDER_COUNT';linkAdmission=$false}
}
function Get-CensusGlobalNameCount($A,$C,[long[]]$Budget) {
    Need-Census ((Test-CensusOwnedNames $A) -and (Test-CensusOwnedNames $C) -and
        $A.rawEpoch -ne $C.rawEpoch -and -not [object]::ReferenceEquals($A.bytes,$C.bytes) -and
        $A.count -le 32768-$C.count) 'NAME_OWNER_HOLD'
    $x=0;$y=0;$n=0
    while($x -lt $A.count -and $y -lt $C.count){
        $i=$A.sorted[$x];$j=$C.sorted[$y]
        $cmp=Compare-CensusName $A.bytes $A.offsets[$i] $A.lengths[$i] $C.bytes $C.offsets[$j] $C.lengths[$j] $Budget
        if($cmp -le 0){$x++};if($cmp -ge 0){$y++};$n++
    }
    return $n+($A.count-$x)+($C.count-$y)
}
function Get-CensusArchiveGlobalBuckets([byte[]]$B,$D,$A,$C,[long[]]$Budget) {
    Need-Census ((Test-CensusOwnedNames $A) -and (Test-CensusOwnedNames $C) -and
        $A.rawEpoch -ne $C.rawEpoch -and -not [object]::ReferenceEquals($A.bytes,$C.bytes) -and
        $A.count -le 32768-$C.count) 'NAME_OWNER_HOLD'
    [int[]]$unique=[int[]]::new(3);[int[]]$occurrence=[int[]]::new(3)
    $x=0;$y=0;$di=0
    while($x -lt $A.count -or $y -lt $C.count){
        $i=if($x -lt $A.count){$A.sorted[$x]}else{-1}
        $j=if($y -lt $C.count){$C.sorted[$y]}else{-1}
        $cmp=if($i -lt 0){1}elseif($j -lt 0){-1}else{
            Compare-CensusName $A.bytes $A.offsets[$i] $A.lengths[$i] $C.bytes $C.offsets[$j] $C.lengths[$j] $Budget
        }
        $p=if($cmp -le 0){$A}else{$C};$k=if($cmp -le 0){$i}else{$j};$oc=$p.counts[$k]
        if($cmp -eq 0){$oc+=$C.counts[$j]}
        if($cmp -le 0){$x++};if($cmp -ge 0){$y++}
        while($di -lt $D.count){
            $directoryIndex=$D.sorted[$di]
            $v=Compare-CensusName $B $D.offsets[$directoryIndex] $D.lengths[$directoryIndex] $p.bytes $p.offsets[$k] $p.lengths[$k] $Budget
            if($v -ge 0){break};$di++
        }
        $start=$di
        while($di -lt $D.count){
            $directoryIndex=$D.sorted[$di]
            $v=Compare-CensusName $B $D.offsets[$directoryIndex] $D.lengths[$directoryIndex] $p.bytes $p.offsets[$k] $p.lengths[$k] $Budget
            if($v -ne 0){break};$di++
        }
        $bucket=[Math]::Min(2,$di-$start);$unique[$bucket]++;$occurrence[$bucket]+=$oc
    }
    return [pscustomobject]@{unique=$unique;occurrences=$occurrence;
        basis='RAW_DIRECTORY_PAIR_ROW_MULTIPLICITY_NOT_PROVIDER_COUNT';linkAdmission=$false}
}
function Get-CensusArchive([byte[]]$B,[int]$Role,[int]$MembersRemaining,[int]$RowsRemaining,[string]$PadProfile,
    $Digest,$FirstPool=$null,$SecondPool=$null,[bool]$CldOpaqueAuthorized=$false) {
    Need-Census ($Role -ge 2 -and $Role -le 9 -and $MembersRemaining -ge 3 -and $MembersRemaining -le 8192 -and
        $RowsRemaining -ge 0 -and $RowsRemaining -le 262144 -and $PadProfile -cin @('NONE','INVENTED_D_NUL','UCRT_EXACT') -and
        ($PadProfile -cne 'UCRT_EXACT' -or $Role -eq 9) -and
        ($PadProfile -cne 'INVENTED_D_NUL' -or ($Role -eq 2 -and $B.Length -eq 688)) -and
        (-not $CldOpaqueAuthorized -or ($Role -eq 2 -and $B.Length -eq 13084 -and $PadProfile -ceq 'NONE')) -and
        $B.Length -ge 68 -and $B.Length -le 16777216 -and $Digest.state -ceq 'HELD' -and
        [Text.Encoding]::ASCII.GetString($B,0,8) -ceq ("!<arch>"+[char]10)) 'ARCHIVE_LAYOUT'
    # Primitive member columns, no member-name or raw-body object retained.
    [int[]]$headers=[int[]]::new($MembersRemaining);[int[]]$lengths=[int[]]::new($MembersRemaining)
    [byte[]]$kinds=[byte[]]::new($MembersRemaining);[byte[]]$pads=[byte[]]::new($MembersRemaining)
    [byte[]]$shortTypes=[byte[]]::new($MembersRemaining);[byte[]]$shortNames=[byte[]]::new($MembersRemaining)
    [int[]]$objects=[int[]]::new($MembersRemaining);[int[]]$counts=[int[]]::new(8)
    [int[]]$specialAt=[int[]]::new(3);[int[]]$specialSize=[int[]]::new(3)
    [int]$members=0;[int]$ordinary=0;[int]$pos=8;[int]$longAt=-1;[int]$longSize=0
    [int]$longRefs=0;[int]$lf=0;[int]$nul=0;[int]$other=0
    while($pos -lt $B.Length){
        Need-Census ($members -lt $MembersRemaining -and $pos%2 -eq 0 -and $pos -le $B.Length-60 -and
            $B[$pos+58] -eq 96 -and $B[$pos+59] -eq 10) 'ARCHIVE_LAYOUT'
        $name=Read-CensusArchiveText $B $pos 16
        $null=Read-CensusArchiveNumber $B ($pos+16) 12 10 $true $true
        $null=Read-CensusArchiveNumber $B ($pos+28) 6 10 $true $true
        $null=Read-CensusArchiveNumber $B ($pos+34) 6 10 $true $true
        $null=Read-CensusArchiveNumber $B ($pos+40) 8 8 $true $false
        $size=Read-CensusArchiveNumber $B ($pos+48) 10 10 $false $false;$data=$pos+60
        Need-Census ($size -ge 0 -and $size -le $B.Length-$data) 'ARCHIVE_LAYOUT'
        [int]$kind=0;$st=255;$sn=255
        if($members -lt 2){
            Need-Census ($name -ceq '/' -and $size -ge 4) 'ARCHIVE_SPECIAL_POSITION_HOLD'
            $kind=$members+1;$specialAt[$members]=$data;$specialSize[$members]=[int]$size
        }elseif($name -ceq '//'){
            Need-Census ($members -eq 2 -and $longAt -eq -1) 'ARCHIVE_SPECIAL_POSITION_HOLD'
            $kind=3;$longAt=$data;$longSize=[int]$size
            $p=$longAt
            while($p -lt $longAt+$longSize){
                $n=Read-CensusTerminated $B $p ($longAt+$longSize) 'LONGNAME_BOUNDARY_HOLD'
                $null=Test-CensusNameClass $B $p $n 'LONGNAME' $false;$p+=$n+1
            }
            Need-Census ($p -eq $longAt+$longSize) 'LONGNAME_BOUNDARY_HOLD'
        }else{
            Need-Census ($name -cne '/' -and $name -cne '//' -and $name.Length -ge 2 -and $size -ge 20) 'ARCHIVE_SPECIAL_POSITION_HOLD'
            if($name.StartsWith('/',[StringComparison]::Ordinal)){
                Need-Census ($name -cmatch '\A/[0-9]{1,15}\z' -and $longAt -ge 0 -and $longSize -gt 0) 'LONGNAME_BOUNDARY_HOLD'
                [long]$r=0
                for($j=1;$j -lt $name.Length;$j++){
                    $r=10L*$r+([int]$name[$j]-48);Need-Census ($r -lt $longSize) 'LONGNAME_BOUNDARY_HOLD'
                }
                Need-Census ($r -eq 0 -or $B[$longAt+$r-1] -eq 0) 'LONGNAME_BOUNDARY_HOLD'
                $n=Read-CensusTerminated $B ([int]($longAt+$r)) ($longAt+$longSize) 'LONGNAME_BOUNDARY_HOLD'
                $null=Test-CensusNameClass $B ([int]($longAt+$r)) $n 'LONGNAME' $false
                $longRefs++
            }else{
                Need-Census ($name.EndsWith('/',[StringComparison]::Ordinal) -and $name.IndexOf('/') -eq $name.Length-1) 'ARCHIVE_SPECIAL_POSITION_HOLD'
            }
            $objects[$ordinary]=$pos;$ordinary++
            $sig=Read-CensusLe $B $data 2 'ARCHIVE_MEMBER_SHAPE_HOLD'
            $part=Read-CensusLe $B ($data+2) 2 'ARCHIVE_MEMBER_SHAPE_HOLD'
            if($sig -eq 0 -and $part -eq 65535){
                if((Read-CensusLe $B ($data+4) 2 'ARCHIVE_MEMBER_SHAPE_HOLD') -eq 0){
                    $imp=Get-CensusImport $B $data ([int]$size);$kind=5;$st=$imp[0];$sn=$imp[1]
                }else{$kind=6} # anonymous/bigobj candidate only, not validation of that object.
            }elseif($sig -eq 34404){
                $nsec=Read-CensusLe $B ($data+2) 2 'ARCHIVE_MEMBER_SHAPE_HOLD'
                $os=Read-CensusLe $B ($data+16) 2 'ARCHIVE_MEMBER_SHAPE_HOLD'
                Need-Census ($nsec -gt 0 -and $os -eq 0 -and 20L+40L*$nsec -le $size) 'ARCHIVE_MEMBER_SHAPE_HOLD'
                $kind=4
            }else{$kind=7}
        }
        $headers[$members]=$pos;$lengths[$members]=[int]$size;$kinds[$members]=[byte]$kind
        $shortTypes[$members]=[byte]$st;$shortNames[$members]=[byte]$sn;$counts[$kind]++
        $pos=[int]($data+$size)
        if($pos%2 -ne 0 -and $pos -lt $B.Length){
            $pad=$B[$pos]
            if($pad -eq 10){$pads[$members]=1;$lf++}
            elseif($pad -eq 0 -and $pos -le $B.Length-61 -and
                ($PadProfile -ceq 'UCRT_EXACT' -or ($PadProfile -ceq 'INVENTED_D_NUL' -and $pos -eq 607 -and $nul -eq 0))){
                $pads[$members]=2;$nul++
            }else{throw 'ARCHIVE_PAD_CLASS_HOLD'}
            $pos++
        }
        $members++
    }
    Need-Census ($pos -eq $B.Length -and $ordinary -gt 0 -and $members -eq 2+$ordinary+[int]($longAt -ge 0)) 'ARCHIVE_LAYOUT'
    if($PadProfile -ceq 'INVENTED_D_NUL'){Need-Census ($nul -eq 1 -and $lf -eq 3 -and $members -eq 6) 'ARCHIVE_PAD_CLASS_HOLD'}
    if($PadProfile -ceq 'UCRT_EXACT'){
        Need-Census ($members -eq 1395 -and $ordinary -eq 1392 -and $longAt -ge 0 -and $longRefs -eq 1392 -and
            $nul -eq 679 -and $lf -eq 0) 'ARCHIVE_PAD_CLASS_HOLD'
        $encoded='AAARABARAREAAQEQEAEBEAEQEAEAAAAAEBEAAAAAAAAAAAAAAAEREQERERERAQAQEAEQERAAAAAAABERARARAQAREQEBAAEAABEQABEQABEAEQEAEBEBEREAERAQAQAAAREQAAEREAARAAABAQABABEBARAQABAAEQEBAQAQEAEQABEQAAABABERABAQEAEAEBAAAQERAQEBEQEAAAABEQARAQEBAQEBABEQEBAQAAEQEBERAAABAQEBEBAQERABABEAEBABABEBEAEQEQAREAARABEQARAQEBEAABEREAERARAQEQABABEAEQAQARABEQABERAAABEBAQAREAEREQABERARABEQABABERAAEAERAAEQABABEQEBABEQEQABABEBEBABEBARABARAQAAABARERERAQAAAAAAAAAQEREREQEAAAAAEAEQAQAQEQAAEREAEREAAAABAAAAEAEQAQARAAAAAAAAAAAAEQAAEQAAABERABEAEREAABEREREREREAAAAAEQAAAAAAEQAAABEQARABEAERABEQEAEQAQEQARAQAREQAQAQABERAREQERERAREBAAEBEAEBEQARAQARAAEAAAEBEQABAAEQAQEBEQEREQAREQAREAEAEREQAAAREQAQEAEREQAREAAAEQAAAQAREQEBEQAREBEAAAAQARAQEREBAREBEAAAEREQEAARERERABABABABAAAAERABERAQEQAQEQABAREQAQAAABAAABARAREREREBAQAQABERERERAAAREREBAAAREAAREREREQAAERERAREREREQEREAAAAAAAAQEAABAAEQEBEREQAQEQEAAAEQEBEREQAQEAABABAAEBAAAAARAAARAREREQEAEBERAAEQEQEAEREREREREREAEBEBERERAQAAAAAAEQAAEQA='
        $expected=[Convert]::FromBase64String($encoded)
        Need-Census ($encoded.Length -eq 932 -and $expected.Length -eq 698 -and
            [Convert]::ToBase64String($expected) -ceq $encoded -and ($expected[697] -band 240) -eq 0) 'ARCHIVE_PAD_CLASS_HOLD'
        for($i=0;$i -lt $members;$i++){
            $c=if($i%2 -eq 0){$expected[$i -shr 1] -band 15}else{$expected[$i -shr 1] -shr 4}
            Need-Census ($c -in @(0,1) -and (($pads[$i] -eq 2) -eq ($c -eq 1))) 'ARCHIVE_PAD_CLASS_HOLD'
        }
    }
    [long[]]$compare=[long[]]@(0,67108864L)
    $one=Read-CensusDirectoryOne $B $specialAt[0] $specialSize[0] $objects $ordinary $RowsRemaining $CldOpaqueAuthorized
    $two=Read-CensusDirectoryTwo $B $specialAt[1] $specialSize[1] $objects $ordinary $one.count $compare $CldOpaqueAuthorized
    Sort-CensusIndex $B $one.offsets $one.lengths $one.members $one.sorted $one.scratch $one.count $compare
    Sort-CensusIndex $B $two.offsets $two.lengths $two.members $two.sorted $two.scratch $two.count $compare
    [int]$unique=0;[int]$distinct=0
    for($i=0;$i -lt $one.count;$i++){
        $x=$one.sorted[$i];$y=$two.sorted[$i]
        Need-Census ((Compare-CensusArchivePair $B $one $x $two $y $compare) -eq 0) 'ARCHIVE_PAIR_MULTIPLICITY_HOLD'
        if($i -eq 0){$unique++;$distinct++}
        else{
            $p=$two.sorted[$i-1]
            if((Compare-CensusArchivePair $B $two $p $two $y $compare) -ne 0){$unique++}
            if((Compare-CensusName $B $two.offsets[$p] $two.lengths[$p] $B $two.offsets[$y] $two.lengths[$y] $compare) -ne 0){$distinct++}
        }
    }
    $duplicates=$one.count-$unique
    Start-CensusRecord $Digest 32 $Role
    foreach($v in @($B.Length,$members,$ordinary,$lf,$nul,$other,$one.count,$two.count,$unique,$duplicates)){Add-CensusField $Digest 4 $v}
    Commit-CensusRecord $Digest 42
    for($i=0;$i -lt $members;$i++){
        Start-CensusRecord $Digest 33 $Role
        foreach($v in @($i,$headers[$i],$lengths[$i])){Add-CensusField $Digest 4 $v}
        foreach($v in @($kinds[$i],$pads[$i],$shortTypes[$i],$shortNames[$i])){Add-CensusField $Digest 1 $v}
        Commit-CensusRecord $Digest 18
    }
    for($i=0;$i -lt $two.count;$i++){
        $y=$two.sorted[$i];Start-CensusRecord $Digest 34 $Role
        Add-CensusField $Digest 4 $two.members[$y];Add-CensusField $Digest 2 $two.lengths[$y]
        Commit-CensusRecord $Digest 8;Add-CensusSpan $Digest $B $two.offsets[$y] $two.lengths[$y]
    }
    Start-CensusRecord $Digest 47 $Role;Commit-CensusRecord $Digest 2
    $global=$null;$first=$null;$second=$null
    if($null -ne $FirstPool -or $null -ne $SecondPool){
        Need-Census ($null -ne $FirstPool -and $null -ne $SecondPool) 'NAME_OWNER_HOLD'
        $first=Get-CensusDirectoryBuckets $B $two $FirstPool $compare
        $second=Get-CensusDirectoryBuckets $B $two $SecondPool $compare
        $global=Get-CensusArchiveGlobalBuckets $B $two $FirstPool $SecondPool $compare
    }
    $state=if($nul -gt 0){'CENSUS_COMPLETE_NONLF_PAD_UNASSESSED'}else{'CENSUS_COMPLETE_LINK_HOLD'}
    # Exact raw directory spans and indexes do not leave this role.
    return [pscustomobject]@{members=$members;ordinary=$ordinary;memberKinds=$counts;longNames=($longAt -ge 0);
        longReferences=$longRefs;pads=$lf+$nul+$other;lfPads=$lf;nulPads=$nul;otherPads=$other;
        layoutMetadata=8L+60L*$members+$lf+$nul+$other;firstRows=$one.count;secondRows=$two.count;
        uniquePairs=$unique;duplicateRows=$duplicates;distinctNames=$distinct;pairExact=$true;
        firstPool=$first;secondPool=$second;globalPools=$global;compareBytes=$compare[0];
        linkAdmission=$false;state=$state}
}
function Get-CensusNameOwnerDisposition($Facts) {
    # Pure explicit admission model for the later same-held external raw owner.
    # This never claims a Windows/managed file, emits a name or closes a handle.
    if($null -eq $Facts){return 'NAME_OWNER_HOLD'}
    if($Facts.unknown -or $Facts.pendingOffsets -or $Facts.reusedEpoch){return 'NAME_OWNER_UNKNOWN_HOLD'}
    if(-not $Facts.exactSource -or -not $Facts.copyBeforeRetire -or $Facts.staleOffset -or
        -not $Facts.knownRawRetire -or -not $Facts.newEpoch){return 'NAME_OWNER_HOLD'}
    if(-not $Facts.exactBytes -or $Facts.caseFold){return 'NAME_EXACT_BYTES_HOLD'}
    if(-not $Facts.spanValid){return 'NAME_SPAN_HOLD'}
    if($Facts.poolNeeded -lt 0 -or $Facts.poolNeeded -gt $Facts.poolCap){return 'NAME_POOL_CAP_HOLD'}
    if($Facts.entriesNeeded -lt 0 -or $Facts.entriesNeeded -gt $Facts.entryCap){return 'NAME_DISTINCT_CAP_HOLD'}
    return 'CENSUS_COMPLETE_LINK_HOLD'
}

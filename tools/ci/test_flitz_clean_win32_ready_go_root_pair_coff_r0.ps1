# Original pure fixture contract for the neutral two-root observation helper.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
function Get-RootPairFixturePin([byte[]]$wire){
    $header=[Text.Encoding]::ASCII.GetBytes(('blob '+$wire.Length+[char]0))
    $all=[byte[]]::new($header.Length+$wire.Length)
    [Array]::Copy($header,0,$all,0,$header.Length);[Array]::Copy($wire,0,$all,$header.Length,$wire.Length)
    try{
        $strong=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($wire)).ToLowerInvariant()
        $native=[Convert]::ToHexString([Security.Cryptography.SHA1]::HashData($all)).ToLowerInvariant()
        $native256=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($all)).ToLowerInvariant()
        return ,@([string]$wire.Length,$strong,$native,$native256)
    }finally{[Array]::Clear($all,0,$all.Length)}
}
function Require-RootPairFixturePin([byte[]]$wire,$pin){
    Need-RootPair ($pin.Count-eq4 -and ((Get-RootPairFixturePin $wire)-join',')-ceq($pin-join',')) 'FIXTURE_PIN'
}
function Get-RootPairOwnerModel([string]$state,[string]$event,[long]$extent){
    if($state-ceq'IDLE' -and $event-ceq'RESERVE'){
        if($extent-lt1 -or $extent-gt1024){return 'CAP_REFUSED_NO_ACQUIRE'}
        return 'ROOT0_NAME_OWNED'
    }
    if($state-cne'OWNED'){return 'OWNER_UNKNOWN_NO_SUCCESSOR'}
    switch -CaseSensitive ($event){
        'COMPARE_RETIRE_KNOWN' {return 'COMPLETE_OBSERVATION_ONLY'}
        'CLEAR_THROW' {return 'OWNER_UNKNOWN_NO_SUCCESSOR'}
        'SECOND_RAW_UNKNOWN' {return 'OWNER_UNKNOWN_RETAIN_ROOT0_NO_SUCCESSOR'}
        'STRUCTURAL_HOLD_KNOWN' {return 'KNOWN_HOLD_NO_LINK'}
        'RESERVE' {return 'OWNER_UNKNOWN_NO_SUCCESSOR'}
        'STALE_BORROW' {return 'OWNER_UNQUALIFIED_NO_COMPARE'}
        'HASH_ONLY' {return 'OWNER_UNQUALIFIED_NO_COMPARE'}
        default {return 'OWNER_UNKNOWN_NO_SUCCESSOR'}
    }
}
function Test-RootPairOwnerModel($fixture){
    $ids=@('O01','O02','O03','O04','O05','O06','O07','O08','O09','O10')
    $events=@('RESERVE','COMPARE_RETIRE_KNOWN','CLEAR_THROW','SECOND_RAW_UNKNOWN','STRUCTURAL_HOLD_KNOWN','RESERVE','STALE_BORROW','HASH_ONLY','RESERVE','RESERVE')
    $states=@('IDLE','OWNED','OWNED','OWNED','OWNED','OWNED','OWNED','OWNED','IDLE','IDLE')
    $sizes=@(55L,55L,55L,55L,55L,55L,55L,55L,1025L,0L)
    Need-RootPair ($fixture.ownerControls.Count-eq10) 'OWNER_KAT'
    for($i=0;$i-lt10;$i++){
        $row=$fixture.ownerControls[$i]
        Need-RootPair ($row.id-ceq$ids[$i] -and (Get-RootPairOwnerModel $states[$i] $events[$i] $sizes[$i])-ceq$row.expect) 'OWNER_KAT'
    }
}
# Fixture copies only. Never native input. Unknown retains exact local slots in script scope.
$script:rootPairContractHold=$null
function Clear-RootPairFixtureRaw($slot,[string]$side){
    Need-RootPair ($slot.state-ceq'ACTIVE' -and $side-cin@('left','right')) 'OWNER_UNKNOWN'
    if($side-ceq'left'){
        Need-RootPair (-not$slot.leftClearAttempted -and $null-ne$slot.left) 'OWNER_UNKNOWN'
        $slot.leftClearAttempted=$true
        [Array]::Clear($slot.left,0,$slot.left.Length);$slot.left=$null;$slot.leftKnown=$true
    }else{
        Need-RootPair (-not$slot.rightClearAttempted -and $null-ne$slot.right) 'OWNER_UNKNOWN'
        $slot.rightClearAttempted=$true
        [Array]::Clear($slot.right,0,$slot.right.Length);$slot.right=$null;$slot.rightKnown=$true
    }
}
function Invoke-RootPairFixtureCase([byte[]]$left,[byte[]]$right,[int]$boundLeft,[int]$boundRight){
    Need-RootPair ($null-eq$script:rootPairContractHold) 'OWNER_UNKNOWN'
    $slot=[pscustomobject]@{state='ACTIVE';left=$left;right=$right;leftClearAttempted=$false;rightClearAttempted=$false;leftKnown=$false;rightKnown=$false;name=(New-RootPairNameOwner)}
    $script:rootPairContractHold=$slot
    $failure='';$first=$null;$second=$null
    try{
        $first=Read-RootPairCoff $slot.left 0 $boundLeft
        Reserve-RootPairName $slot.name $slot.left $first
        Clear-RootPairFixtureRaw $slot 'left'
        Mark-RootPairFirstRawKnown $slot.name $slot.leftKnown
        $second=Read-RootPairCoff $slot.right 1 $boundRight
        Compare-RootPairName $slot.name $slot.right $second
    }catch{
        $failure=$_.Exception.Message
        if($failure-cnotin@('ROOT_ROLE','HEADER','SECTION_TABLE','SYMBOL_EXTENT','STRING_TERMINAL','DIRECTIVE_CARDINALITY','DIRECTIVE_SHAPE','DIRECTIVE_RELOC','RAW_EXTENT','RAW_OVERLAP','SYMBOL_AUX','SYMBOL_SECTION','SYMBOL_LONG','RELOC_AUX','RELOC_INDEX','RELOC_SPECIAL','RELOC_TYPE','RELOC_SPAN','DIRECTIVE_TEXT','DIRECTIVE_OPTION','DIRECTIVE_LIBRARY','SHAPE_DEFINITION','SHAPE_REFERENCE','SHAPE_CARDINALITY','SHAPE_NAME_EQUALITY','SHAPE_RELOC_ABSENT','SHAPE_RELOC_CLASS','ENTRY_CARDINALITY','ENTRY_DEFINITION')){
            $slot.state='UNKNOWN';throw 'OWNER_UNKNOWN'
        }
        if($slot.name.state-cnotin@('IDLE','OWNED')){$slot.state='UNKNOWN';throw 'OWNER_UNKNOWN'}
    }
    # The above finite fixture-shape refusal is known, not a managed/owner exception.
    try{
        if(-not$slot.leftKnown){Clear-RootPairFixtureRaw $slot 'left'}
        if($slot.name.state-ceq'OWNED' -and -not$slot.name.root0Cleared){Mark-RootPairFirstRawKnown $slot.name $slot.leftKnown}
        if(-not$slot.rightKnown){Clear-RootPairFixtureRaw $slot 'right'}
        if($slot.name.state-ceq'OWNED'){Retire-RootPairName $slot.name $slot.rightKnown}
        Need-RootPair ($slot.leftKnown -and $slot.rightKnown -and $slot.name.state-cin@('IDLE','RETIRED')) 'OWNER_UNKNOWN'
        $slot.state='RETIRED'
    }catch{$slot.state='UNKNOWN';throw 'OWNER_UNKNOWN'}
    $script:rootPairContractHold=$null
    if($failure-cne''){return [pscustomobject]@{result=$failure;known=$true}}
    Need-RootPair ($null-ne$first -and $null-ne$second -and $slot.name.state-ceq'RETIRED' -and $slot.name.compared) 'FIXTURE_RESULT'
    [pscustomobject]@{result='OBSERVED_ROOT_PAIR';known=$true;left=$first;right=$second;linkAdmission=$false}
}
function Get-RootPairFixtureCounts($value){
    return ,@($value.slots,$value.primary,$value.aux,$value.ordinary,$value.shapeOccurrences)
}
function Invoke-RootPairFrozenContract($fixture){
    Need-RootPair ($null-eq$script:rootPairContractHold -and $fixture.roots.Count-eq4 -and $fixture.mutations.Count-eq47 -and $fixture.pairCases.Count-eq3) 'FIXTURE_GEOMETRY'
    $bases=[Collections.Generic.List[byte[]]]::new(4)
    for($i=0;$i-lt4;$i++){
        $item=$fixture.roots[$i]
        Need-RootPair ($item.role-eq($i%2) -and $item.variant-eq([Math]::Floor($i/2))) 'FIXTURE_GEOMETRY'
        $raw=[Convert]::FromHexString($item.hex)
        Require-RootPairFixturePin $raw $item.pin
        $bases.Add($raw)
    }
    $positive=0;$negative=0
    for($i=0;$i-lt2;$i++){
        $pair=$fixture.pairCases[$i]
        Need-RootPair ($pair.id-ceq('P0'+$i) -and $pair.result-ceq'OBSERVED_ROOT_PAIR' -and
          ($pair.roots[0]-join',')-ceq($fixture.roots[2*$i].pin-join',') -and
          ($pair.roots[1]-join',')-ceq($fixture.roots[2*$i+1].pin-join',')) 'FIXTURE_PIN'
        $r=Invoke-RootPairFixtureCase ([byte[]]$bases[2*$i].Clone()) ([byte[]]$bases[2*$i+1].Clone()) 0 1
        $expected=$fixture.positiveExpected[$i]
        Need-RootPair ($r.result-ceq'OBSERVED_ROOT_PAIR' -and $r.known -and -not$r.linkAdmission -and
          ((Get-RootPairFixtureCounts $r.left)-join',')-ceq($expected.root0-join',') -and
          ((Get-RootPairFixtureCounts $r.right)-join',')-ceq($expected.root1-join',') -and
          $r.left.nameLength-eq$expected.shapeNameBytes -and $r.right.nameLength-eq$expected.shapeNameBytes -and
          $r.left.directive.libraries-eq1 -and $r.right.directive.libraries-eq1 -and
          $r.left.directive.mismatches-eq1 -and $r.right.directive.mismatches-eq1 -and $r.right.shapeRelocations-eq1) 'FIXTURE_RESULT'
        $positive++
    }
    for($i=0;$i-lt47;$i++){
        $item=$fixture.mutations[$i];$number=$i+1;if($i-ge44){$number++};$id='M'+$number.ToString('D2')
        Need-RootPair ($item.id-ceq$id -and $item.role-in@(0,1) -and $item.variant-eq0) 'FIXTURE_GEOMETRY'
        $left=[byte[]]$bases[0].Clone();$right=[byte[]]$bases[1].Clone()
        $raw=if($item.role-eq0){,$left}else{,$right}
        if($item.PSObject.Properties.Name-ccontains'appendHex'){
            $extra=[Convert]::FromHexString($item.appendHex)
            $joined=[byte[]]::new($raw.Length+$extra.Length)
            [Array]::Copy($raw,0,$joined,0,$raw.Length);[Array]::Copy($extra,0,$joined,$raw.Length,$extra.Length)
            [Array]::Clear($extra,0,$extra.Length);[Array]::Clear($raw,0,$raw.Length)
            $raw=$joined;if($item.role-eq0){$left=$raw}else{$right=$raw}
        }else{
            foreach($patch in $item.patches){
                $before=[Convert]::FromHexString($patch.oldHex);$after=[Convert]::FromHexString($patch.newHex)
                Need-RootPair ($before.Length-eq$after.Length -and (Match-RootPairBytes $raw $patch.offset $before)) 'FIXTURE_GEOMETRY'
                [Array]::Copy($after,0,$raw,[long]$patch.offset,$after.Length)
                [Array]::Clear($before,0,$before.Length);[Array]::Clear($after,0,$after.Length)
            }
        }
        Require-RootPairFixturePin $raw $item.pin
        $r=Invoke-RootPairFixtureCase $left $right 0 1
        Need-RootPair ($r.result-ceq$item.reason -and $r.known) 'FIXTURE_RESULT'
        $negative++
    }
    $swapCase=$fixture.pairCases[2]
    Need-RootPair ($swapCase.id-ceq'M45' -and $swapCase.result-ceq'ROOT_ROLE' -and
      ($swapCase.roots[0]-join',')-ceq($fixture.roots[1].pin-join',') -and
      ($swapCase.roots[1]-join',')-ceq($fixture.roots[0].pin-join',')) 'FIXTURE_PIN'
    $swap=Invoke-RootPairFixtureCase ([byte[]]$bases[1].Clone()) ([byte[]]$bases[0].Clone()) 1 0
    Need-RootPair ($swap.result-ceq'ROOT_ROLE' -and $swap.known) 'FIXTURE_RESULT';$negative++
    Test-RootPairOwnerModel $fixture
    Need-RootPair ($positive-eq2 -and $negative-eq48 -and $null-eq$script:rootPairContractHold) 'FIXTURE_RESULT'
    foreach($baseBytes in $bases){[Array]::Clear($baseBytes,0,$baseBytes.Length)}
    Write-Output 'FLITZ_P1_ROOT_PAIR_COFF_NEUTRAL_R0 state=PASS positive=2 refused=48 owner_model=10 owned_name_cap=1024 raw=NO compiler=NO stock=NO link=NO resolution=UNASSESSED'
}

# Original invented two-root COFF metadata class fixture contract; no native I/O.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$script:rcFixtureHold=$null
function New-RCFixtureSlot{
    [pscustomobject]@{
        state='ACTIVE';rawState='IDLE';raw=$null;rawKnown=$true;pinState='IDLE';pinAux=$null
        patchState='IDLE';patchBefore=$null;patchAfter=$null;name=(New-RCNameOwner)
    }
}
function Get-RCFixturePin($slot,[byte[]]$wire){
    Need-RC ($slot.state-ceq'ACTIVE' -and $slot.rawState-ceq'READY' -and [object]::ReferenceEquals($slot.raw,$wire) -and $slot.pinState-ceq'IDLE' -and $null-eq$slot.pinAux) 'FIXTURE_OWNER_UNKNOWN'
    $header=[Text.Encoding]::ASCII.GetBytes(('blob '+$wire.Length+[char]0))
    $slot.pinState='RESERVED'
    $slot.pinAux=[byte[]]::new($header.Length+$wire.Length)
    [Array]::Copy($header,0,$slot.pinAux,0,$header.Length)
    [Array]::Copy($wire,0,$slot.pinAux,$header.Length,$wire.Length)
    $strong=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($wire)).ToLowerInvariant()
    # SHA1 is only the native Git object identifier, never a security digest.
    $native=[Convert]::ToHexString([Security.Cryptography.SHA1]::HashData($slot.pinAux)).ToLowerInvariant()
    $native256=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($slot.pinAux)).ToLowerInvariant()
    $slot.pinState='CLEAR_PENDING'
    [Array]::Clear($slot.pinAux,0,$slot.pinAux.Length)
    $slot.pinAux=$null;$slot.pinState='IDLE'
    return ,@([string]$wire.Length,$strong,$native,$native256)
}
function Assert-RCFixturePin($slot,$pin){
    Need-RC ($pin.Count-eq4 -and ((Get-RCFixturePin $slot $slot.raw)-join',')-ceq($pin-join',')) 'FIXTURE_PIN'
}
function Open-RCFixtureBase($slot,$fixture,[int]$role,[int]$variant,[object]$mutation){
    Need-RC ($slot.state-ceq'ACTIVE' -and $slot.rawState-ceq'IDLE' -and $slot.rawKnown -and $null-eq$slot.raw -and $role-in@(0,1) -and $variant-in@(0,1)) 'FIXTURE_OWNER_UNKNOWN'
    $row=$fixture.rawBases[2*$role+$variant]
    Need-RC ($row.role-eq$role -and $row.variant-eq$variant) 'FIXTURE_GEOMETRY'
    $slot.rawState='RESERVED';$slot.rawKnown=$false
    $slot.raw=[Convert]::FromHexString([string]$row.hex)
    $slot.rawState='READY'
    Assert-RCFixturePin $slot $row.pin
    if($null-ne$mutation -and $mutation.rootRole-eq$role){
        Need-RC ($mutation.variant-eq$variant -and $mutation.patches.Count-ge1 -and $mutation.patches.Count-le2) 'FIXTURE_GEOMETRY'
        foreach($patch in $mutation.patches){
            Need-RC ($slot.patchState-ceq'IDLE' -and $null-eq$slot.patchBefore -and $null-eq$slot.patchAfter) 'FIXTURE_OWNER_UNKNOWN'
            $slot.patchState='RESERVED'
            $slot.patchBefore=[Convert]::FromHexString([string]$patch.old)
            $slot.patchAfter=[Convert]::FromHexString([string]$patch.new)
            Need-RC ($slot.patchBefore.Length-ge1 -and $slot.patchBefore.Length-eq$slot.patchAfter.Length -and (Match-RCBytes $slot.raw $patch.at $slot.patchBefore)) 'FIXTURE_GEOMETRY'
            [Array]::Copy($slot.patchAfter,0L,$slot.raw,[long]$patch.at,[long]$slot.patchAfter.Length)
            $slot.patchState='CLEAR_BEFORE'
            [Array]::Clear($slot.patchBefore,0,$slot.patchBefore.Length);$slot.patchBefore=$null
            $slot.patchState='CLEAR_AFTER'
            [Array]::Clear($slot.patchAfter,0,$slot.patchAfter.Length);$slot.patchAfter=$null
            $slot.patchState='IDLE'
        }
        Assert-RCFixturePin $slot $mutation.pin
    }
}
function Close-RCFixtureRaw($slot){
    Need-RC ($slot.state-ceq'ACTIVE' -and $slot.rawState-ceq'READY' -and $slot.raw-is[byte[]] -and $slot.pinState-ceq'IDLE' -and $slot.patchState-ceq'IDLE' -and $null-eq$slot.pinAux -and $null-eq$slot.patchBefore -and $null-eq$slot.patchAfter) 'FIXTURE_OWNER_UNKNOWN'
    $slot.rawState='CLEAR_PENDING'
    [Array]::Clear($slot.raw,0,$slot.raw.Length)
    $slot.raw=$null;$slot.rawKnown=$true;$slot.rawState='IDLE'
}
function Invoke-RCFixturePair($fixture,[int]$variant,[object]$mutation,[int]$boundFirst=0,[int]$boundSecond=1){
    Need-RC ($null-eq$script:rcFixtureHold) 'FIXTURE_OWNER_UNKNOWN'
    $slot=New-RCFixtureSlot;$script:rcFixtureHold=$slot
    $first=$null;$second=$null;$failure=''
    try{
        Open-RCFixtureBase $slot $fixture 0 $variant $mutation
        $first=Read-RCClass $slot.raw 0 $boundFirst
        Reserve-RCName $slot.name $slot.raw $first
        Close-RCFixtureRaw $slot
        Mark-RCRoot0Closed $slot.name $slot.rawKnown
        Open-RCFixtureBase $slot $fixture 1 $variant $mutation
        $second=Read-RCClass $slot.raw 1 $boundSecond
        Compare-RCName $slot.name $slot.raw $second
    }catch{
        $failure=$_.Exception.Message
        if(-not(Test-RCKnownReason $failure) -or $slot.rawState-cnotin@('IDLE','READY') -or $slot.pinState-cne'IDLE' -or $slot.patchState-cne'IDLE' -or $slot.name.state-cnotin@('IDLE','OWNED')){
            $slot.state='UNKNOWN';throw 'FIXTURE_OWNER_UNKNOWN'
        }
    }
    # Only a known finite parser refusal or exact completed comparison reaches one-attempt retirement.
    try{
        if($slot.rawState-ceq'READY'){Close-RCFixtureRaw $slot}
        if($slot.name.state-ceq'OWNED'){
            if(-not$slot.name.root0Cleared){Mark-RCRoot0Closed $slot.name $slot.rawKnown}
            Close-RCName $slot.name $slot.rawKnown
        }
        Need-RC ($slot.rawState-ceq'IDLE' -and $slot.rawKnown -and $null-eq$slot.raw -and $slot.name.state-cin@('IDLE','RETIRED')) 'FIXTURE_OWNER_UNKNOWN'
        $slot.state='RETIRED'
    }catch{$slot.state='UNKNOWN';throw 'FIXTURE_OWNER_UNKNOWN'}
    $script:rcFixtureHold=$null
    if($failure-cne''){return [pscustomobject]@{result=$failure;known=$true}}
    Need-RC ($null-ne$first -and $null-ne$second -and $slot.name.state-ceq'RETIRED' -and $slot.name.compared) 'FIXTURE_RESULT'
    [pscustomobject]@{result='OBSERVED_PAIR_ONLY';known=$true;first=$first;second=$second;prelinkAdmission=$false}
}
function Assert-RCFixtureExpected($observed,$expected){
    Need-RC ($observed-is[pscustomobject] -and -not$observed.prelinkAdmission -and $observed.nameByteWalk-ge1 -and $observed.nameByteWalk-le37785600L) 'FIXTURE_RESULT'
    foreach($field in @('sections','symbolSlots','primary','aux','comdat','sectionLong','relocations','directiveBytes','directiveTokens','alternateRows','selectedNameBytes','selectedRel32','selectedDefinition','selectedReference','mainDefinitions')){
        Need-RC ($observed.$field-eq$expected[$field]) 'FIXTURE_RESULT'
    }
    foreach($field in @('relocationTypes0Through12','libraryRows','mismatchRows')){
        Need-RC (($observed.$field-join',')-ceq($expected[$field]-join',')) 'FIXTURE_RESULT'
    }
    Need-RC ($observed.prelinkAdmission-is[bool] -and $expected.prelinkAdmission-is[bool] -and -not$expected.prelinkAdmission -and $observed.selectedIncidences-eq$expected.selectedRel32) 'FIXTURE_RESULT'
}
function Open-RCFixtureDirective($slot,$row){
    Need-RC ($slot.state-ceq'ACTIVE' -and $slot.rawState-ceq'IDLE' -and $slot.rawKnown -and $null-eq$slot.raw) 'FIXTURE_OWNER_UNKNOWN'
    $slot.rawState='RESERVED';$slot.rawKnown=$false
    if($null-ne$row.hex){$slot.raw=[Convert]::FromHexString([string]$row.hex)}
    else{
        switch -CaseSensitive ($row.id){
            'D01' {$slot.raw=[Text.Encoding]::ASCII.GetBytes(((@('/DEFAULTLIB:msvcrt')*256)-join' '))}
            'D02' {$slot.raw=[Text.Encoding]::ASCII.GetBytes(((@('/DEFAULTLIB:msvcrt')*257)-join' '))}
            'D05' {$slot.raw=[Text.Encoding]::ASCII.GetBytes((' '*65536))}
            'D06' {$slot.raw=[Text.Encoding]::ASCII.GetBytes((' '*65537))}
            default {throw 'FIXTURE_GEOMETRY'}
        }
    }
    $slot.rawState='READY';Assert-RCFixturePin $slot $row.pin
}
function Invoke-RCFixtureDirective($row){
    Need-RC ($null-eq$script:rcFixtureHold) 'FIXTURE_OWNER_UNKNOWN'
    $slot=New-RCFixtureSlot;$script:rcFixtureHold=$slot;$value=$null;$failure=''
    try{
        Open-RCFixtureDirective $slot $row
        $value=Read-RCDirective $slot.raw 0L $slot.raw.LongLength
    }catch{
        $failure=$_.Exception.Message
        if(-not(Test-RCKnownReason $failure) -or $slot.rawState-cne'READY' -or $slot.pinState-cne'IDLE'){
            $slot.state='UNKNOWN';throw 'FIXTURE_OWNER_UNKNOWN'
        }
    }
    try{Close-RCFixtureRaw $slot;$slot.state='RETIRED'}catch{$slot.state='UNKNOWN';throw 'FIXTURE_OWNER_UNKNOWN'}
    $script:rcFixtureHold=$null
    if($failure-cne''){return [pscustomobject]@{result=$failure;known=$true}}
    Need-RC ($null-ne$value) 'FIXTURE_RESULT'
    [pscustomobject]@{result='OBSERVED_DIRECTIVE_ONLY';known=$true;value=$value}
}
# Pure abstract transition oracle. No real owner, process, stock, compiler or I/O in this model.
# Original event contexts remain immutable. The independently frozen delta clarification:
# only entering second direct (O08/O13) increments 0->1; existing entered/unknown counts are retained.
function Get-RCFakeOwnerTransition([string]$prior,[string]$event,[int]$priorSecond){
    Need-RC ($priorSecond-in@(0,1)) 'OWNER_KAT'
    $next='UNKNOWN';$stop=$true;[int]$delta=0
    switch -CaseSensitive ($event){
        'RESERVE_RAW' {if($prior-ceq'IDLE' -and $priorSecond-eq0){$next='RAW_RESERVED';$stop=$false}}
        'RAW_RETURN' {if($prior-ceq'RAW_RESERVED' -and $priorSecond-eq0){$next='RAW_READY';$stop=$false}}
        'RAW_THROW' {if($prior-ceq'RAW_RESERVED' -and $priorSecond-eq0){$next='UNKNOWN'}}
        'NAME_RETURN' {if($prior-ceq'RAW_READY' -and $priorSecond-eq0){$next='RAW_AND_NAME_READY';$stop=$false}}
        'NAME_THROW' {if($prior-ceq'RAW_READY' -and $priorSecond-eq0){$next='UNKNOWN'}}
        'RAWCLEAR_RETURN' {if($prior-ceq'RAW_AND_NAME_READY' -and $priorSecond-eq0){$next='ROOT0_NAME_OWNED';$stop=$false}}
        'RAWCLEAR_THROW' {if($prior-ceq'RAW_AND_NAME_READY' -and $priorSecond-eq0){$next='UNKNOWN'}}
        'SECONDDIRECT_RETURN' {if($prior-ceq'ROOT0_NAME_OWNED' -and $priorSecond-eq0){$delta=1;$next='ROOT1_READY';$stop=$false}}
        'PAIR_COMPARE_RETURN' {if($prior-ceq'ROOT1_READY' -and $priorSecond-eq1){$next='PAIR_CLOSED';$stop=$false}}
        'PAIR_COMPARE_REFUSE' {if($prior-ceq'ROOT1_READY' -and $priorSecond-eq1){$next='KNOWN_HOLD'}}
        'ROOT1_CLEAR_THROW' {if($prior-ceq'ROOT1_READY' -and $priorSecond-eq1){$next='UNKNOWN'}}
        'NAME_CLEAR_THROW' {if($prior-ceq'ROOT1_READY' -and $priorSecond-eq1){$next='UNKNOWN'}}
        'SECONDDIRECT_THROW' {if($prior-ceq'ROOT0_NAME_OWNED' -and $priorSecond-eq0){$delta=1;$next='UNKNOWN'}}
        'JSON_RETIRE_RETURN' {if($prior-ceq'RAW_READY' -and $priorSecond-eq0){$next='RAW_CLOSED';$stop=$false}}
        'JSON_PARSE_THROW' {if($prior-ceq'RAW_READY' -and $priorSecond-eq0){$next='UNKNOWN'}}
        'JSON_DISPOSE_THROW' {if($prior-ceq'JSON_READY' -and $priorSecond-eq0){$next='UNKNOWN'}}
        'JSON_CLEAR_THROW' {if($prior-ceq'JSON_READY' -and $priorSecond-eq0){$next='UNKNOWN'}}
        'SUCCESSOR_AFTER_UNKNOWN' {if($prior-ceq'UNKNOWN'){$next='UNKNOWN'}}
        'SUCCESSOR_AFTER_PAIR' {if($prior-ceq'PAIR_CLOSED' -and $priorSecond-eq1){$next='KNOWN_HOLD'}}
        'KNOWN_ROOT0_REFUSAL' {if($prior-ceq'RAW_READY' -and $priorSecond-eq0){$next='KNOWN_HOLD'}}
        default {throw 'OWNER_KAT'}
    }
    [pscustomobject]@{state=$next;stop=$stop;delta=$delta;attemptCount=$priorSecond+$delta}
}
function Test-RCFakeOwnerModel($fixture){
    [string[]]$events=@('RESERVE_RAW','RAW_RETURN','RAW_THROW','NAME_RETURN','NAME_THROW','RAWCLEAR_RETURN','RAWCLEAR_THROW','SECONDDIRECT_RETURN','PAIR_COMPARE_RETURN','PAIR_COMPARE_REFUSE','ROOT1_CLEAR_THROW','NAME_CLEAR_THROW','SECONDDIRECT_THROW','JSON_RETIRE_RETURN','JSON_PARSE_THROW','JSON_DISPOSE_THROW','JSON_CLEAR_THROW','SUCCESSOR_AFTER_UNKNOWN','SUCCESSOR_AFTER_PAIR','KNOWN_ROOT0_REFUSAL')
    [string[]]$states=@('IDLE','RAW_RESERVED','RAW_RESERVED','RAW_READY','RAW_READY','RAW_AND_NAME_READY','RAW_AND_NAME_READY','ROOT0_NAME_OWNED','ROOT1_READY','ROOT1_READY','ROOT1_READY','ROOT1_READY','ROOT0_NAME_OWNED','RAW_READY','RAW_READY','JSON_READY','JSON_READY','UNKNOWN','PAIR_CLOSED','RAW_READY')
    Need-RC ($events.Count-eq20 -and $states.Count-eq20 -and $fixture.ownerControls.Count-eq20) 'OWNER_KAT'
    for($caseIndex=0;$caseIndex-lt20;$caseIndex++){
        $row=$fixture.ownerControls[$caseIndex];$ordinal=$caseIndex+1
        Need-RC ($row.id-ceq('O'+$ordinal.ToString('D2')) -and $row.prior-ceq$states[$caseIndex]) 'OWNER_KAT'
        [int]$priorSecond=[int]($ordinal-in@(9,10,11,12,19))
        [int]$delta=[int]($ordinal-in@(8,13))
        [int]$originalContext=[int]($ordinal-in@(8,9,10,11,12,13))
        Need-RC ($row.secondDirectAttempts-eq$originalContext) 'OWNER_KAT'
        $actual=Get-RCFakeOwnerTransition $states[$caseIndex] $events[$caseIndex] $priorSecond
        Need-RC ($actual.state-ceq$row.expect -and $actual.stop-eq$row.stop -and $actual.delta-eq$delta -and $actual.attemptCount-eq($priorSecond+$delta)) 'OWNER_KAT'
        if($ordinal-eq18){
            $priorOne=Get-RCFakeOwnerTransition 'UNKNOWN' 'SUCCESSOR_AFTER_UNKNOWN' 1
            Need-RC ($priorOne.state-ceq'UNKNOWN' -and $priorOne.stop -and $priorOne.delta-eq0 -and $priorOne.attemptCount-eq1) 'OWNER_KAT'
        }
    }
}
function Invoke-RCFixtureContract([string]$fixtureText){
    Need-RC ($null-eq$script:rcFixtureHold -and $fixtureText.Length-ge1 -and $fixtureText.Length-le65536) 'FIXTURE_GEOMETRY'
    $fixture=$fixtureText | ConvertFrom-Json -AsHashtable -Depth 40
    Need-RC ($fixture.Count-eq6 -and $fixture.rawBases.Count-eq4 -and $fixture.positives.Count-eq2 -and $fixture.negative.Count-eq51 -and $fixture.directiveControls.Count-eq13 -and $fixture.ownerControls.Count-eq20) 'FIXTURE_GEOMETRY'
    $positive=0;$refused=0;$directivePositive=0;$directiveRefused=0
    for($variant=0;$variant-lt2;$variant++){
        $row=$fixture.positives[$variant]
        Need-RC ($row.id-ceq('P0'+$variant) -and $row.expected-ceq'OBSERVED_PAIR_ONLY' -and ($row.roots[0]-join',')-ceq('0,'+$variant) -and ($row.roots[1]-join',')-ceq('1,'+$variant)) 'FIXTURE_GEOMETRY'
        $result=Invoke-RCFixturePair $fixture $variant $null
        Need-RC ($result.result-ceq$row.expected -and $result.known -and -not$result.prelinkAdmission) 'FIXTURE_RESULT'
        Assert-RCFixtureExpected $result.first $fixture.rawBases[$variant].expected
        Assert-RCFixtureExpected $result.second $fixture.rawBases[2+$variant].expected
        $positive++
    }
    for($caseIndex=0;$caseIndex-lt51;$caseIndex++){
        $row=$fixture.negative[$caseIndex]
        Need-RC ($row.id-ceq('M'+($caseIndex+1).ToString('D2')) -and $row.rootRole-in@(0,1) -and $row.variant-in@(0,1) -and (Test-RCKnownReason $row.reason)) 'FIXTURE_GEOMETRY'
        $result=Invoke-RCFixturePair $fixture $row.variant $row
        Need-RC ($result.result-ceq$row.reason -and $result.known) 'FIXTURE_RESULT'
        $refused++
    }
    $role=$fixture.pairRoleControl
    Need-RC ($role.id-ceq'R01' -and $role.inputRole-eq0 -and $role.expectedBoundRole-eq1 -and $role.expect-ceq'ROOT_ROLE' -and $role.preparse) 'FIXTURE_GEOMETRY'
    $roleResult=Invoke-RCFixturePair $fixture 0 $null $role.expectedBoundRole 1
    Need-RC ($roleResult.result-ceq'ROOT_ROLE' -and $roleResult.known) 'FIXTURE_RESULT'
    $refused++
    for($caseIndex=0;$caseIndex-lt13;$caseIndex++){
        $row=$fixture.directiveControls[$caseIndex]
        Need-RC ($row.id-ceq('D'+($caseIndex+1).ToString('D2'))) 'FIXTURE_GEOMETRY'
        $result=Invoke-RCFixtureDirective $row
        Need-RC ($result.result-ceq$row.expect -and $result.known) 'FIXTURE_RESULT'
        if($result.result-ceq'OBSERVED_DIRECTIVE_ONLY'){
            Need-RC ($result.value.tokens-eq$row.counts.tokens -and ($result.value.libraryRows-join',')-ceq($row.counts.libraryRows-join',') -and ($result.value.mismatchRows-join',')-ceq($row.counts.mismatchRows-join',') -and $result.value.alternates-eq$row.counts.alternates) 'FIXTURE_RESULT'
            $directivePositive++
        }else{$directiveRefused++}
    }
    Test-RCFakeOwnerModel $fixture
    Need-RC ($positive-eq2 -and $refused-eq52 -and $directivePositive-eq3 -and $directiveRefused-eq10 -and $null-eq$script:rcFixtureHold) 'FIXTURE_RESULT'
    Write-Output 'FLITZ_P1_ROOT_PAIR_REAL_COFF_NEUTRAL_R0 state=PASS positive=2 refused=52 directive_positive=3 directive_refused=10 owner_model=20 unknown_owner_successor=0 prelinkAdmission=false raw=NO compiler=NO stock=NO link=NO resolution=UNASSESSED'
}

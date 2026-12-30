# Original invented-only class census test contract. No top-level invocation.
function New-CensusFixtureOwner {
    return [pscustomobject]@{state='EMPTY';bytes=$null;hashBytes=$null;patchBytes=$null;pin=$null;
        closeAttempted=$false;knownClose=$false}
}
function Assert-CensusFixturePin($Owner,$Pin) {
    Need-Census ($Owner.state -ceq 'HELD' -and $Owner.bytes -is [byte[]] -and
        $null -eq $Owner.hashBytes -and $Pin.Count -ge 2 -and $Owner.bytes.Length -eq [long]$Pin[0] -and
        [string]$Pin[1] -cmatch '\A[0-9a-f]{64}\z') 'CENSUS_FIXTURE_PIN'
    $Owner.state='HASH_PENDING'
    $Owner.hashBytes=[Security.Cryptography.SHA256]::HashData($Owner.bytes)
    Need-Census ($Owner.hashBytes.Length -eq 32) 'CENSUS_FIXTURE_PIN'
    $digest=[Convert]::ToHexString($Owner.hashBytes).ToLowerInvariant()
    [Array]::Clear($Owner.hashBytes,0,$Owner.hashBytes.Length);$Owner.hashBytes=$null;$Owner.state='HELD'
    Need-Census ($digest -ceq [string]$Pin[1]) 'CENSUS_FIXTURE_PIN'
}
function Open-CensusFixture($Owner,$Base,$Case) {
    Need-Census ($Owner.state -ceq 'EMPTY' -and $null -eq $Owner.bytes -and -not $Owner.closeAttempted -and
        [string]$Base.hex -cmatch '\A[0-9a-f]+\z' -and ([string]$Base.hex).Length%2 -eq 0 -and
        ([string]$Base.hex).Length -le 16384 -and $Case.patches.Count -le 4) 'CENSUS_FIXTURE_PIN'
    $Owner.state='DECODE_PENDING';$Owner.bytes=[Convert]::FromHexString([string]$Base.hex);$Owner.state='HELD'
    Assert-CensusFixturePin $Owner $Base.pin
    foreach($m in $Case.patches){
        Need-Census ($m.offset -ge 0 -and $m.old -cmatch '\A[0-9a-f]+\z' -and $m.new -cmatch '\A[0-9a-f]+\z' -and
            $m.old.Length -eq $m.new.Length -and $m.old.Length%2 -eq 0 -and
            $m.offset -le $Owner.bytes.Length-$m.old.Length/2 -and
            [Convert]::ToHexString($Owner.bytes,[int]$m.offset,[int]($m.old.Length/2)).ToLowerInvariant() -ceq [string]$m.old) 'CENSUS_FIXTURE_PIN'
        $Owner.state='PATCH_PENDING';$Owner.patchBytes=[Convert]::FromHexString([string]$m.new)
        [Array]::Copy($Owner.patchBytes,0,$Owner.bytes,[int]$m.offset,$Owner.patchBytes.Length)
        [Array]::Clear($Owner.patchBytes,0,$Owner.patchBytes.Length);$Owner.patchBytes=$null;$Owner.state='HELD'
    }
    Assert-CensusFixturePin $Owner $Case.pin;$Owner.pin=$Case.pin
}
function Close-CensusFixture($Owner) {
    Need-Census ($Owner.state -ceq 'HELD' -and $null -ne $Owner.pin -and $null -eq $Owner.hashBytes -and
        $null -eq $Owner.patchBytes -and -not $Owner.closeAttempted) 'CENSUS_FIXTURE_OWNER'
    Assert-CensusFixturePin $Owner $Owner.pin
    $Owner.state='CLOSE_PENDING';$Owner.closeAttempted=$true
    [Array]::Clear($Owner.bytes,0,$Owner.bytes.Length);$Owner.bytes=$null
    $Owner.knownClose=$true;$Owner.state='KNOWN'
}
function Test-CensusDirectCase($Base,$Case) {
    $fixture=New-CensusFixtureOwner;Open-CensusFixture $fixture $Base $Case
    $digest=New-CensusDigestOwner;Start-CensusDigest $digest;$pool=New-CensusOwnedNames
    $reason=$null;$result=$null
    try{$result=Get-CensusObject $fixture.bytes 0 32768 1 $digest $pool}catch{$reason=$_.Exception.Message}
    if($null -eq $Case.canonical){
        Need-Census ($null -eq $result -and $reason -ceq [string]$Case.expected -and
            $digest.state -ceq 'HELD' -and $pool.state -ceq 'EMPTY') 'CENSUS_FIXTURE_RESULT'
        Stop-CensusDigest $digest;Close-CensusFixture $fixture
        Need-Census ($digest.knownClose -and $fixture.knownClose) 'CENSUS_FIXTURE_OWNER'
        return $false
    }
    Need-Census ($null -eq $reason -and $null -ne $result -and $result.state -ceq [string]$Case.expected -and
        -not $result.linkAdmission -and (Test-CensusOwnedNames $pool)) 'CENSUS_FIXTURE_RESULT'
    $receipt=Complete-CensusDigest $digest 1
    Need-Census ($receipt.knownClose -and $receipt.bytes -eq [long]$Case.canonical[0] -and
        $receipt.sha256 -ceq [string]$Case.canonical[1] -and -not $receipt.linkAdmission) 'CENSUS_CANONICAL_PIN'
    Need-Census ($result.sections -eq 4 -and $result.slots -eq 17 -and $result.primary -eq 11 -and
        $result.aux -eq 6 -and $result.relocations -eq 4 -and $result.directiveTokens -eq 4 -and
        $result.defaultLibraries -eq 1 -and $result.defaultMsvcrt -eq 1 -and $result.failIfMismatch -eq 3 -and
        $result.directiveOther -eq 0 -and $result.associationEdges -eq 1) 'CENSUS_FIXTURE_RESULT'
    if($Case.name -ceq 'classic-all-class-neutral'){
        Need-Census ($result.storage[2] -eq 6 -and $result.storage[105] -eq 1 -and $result.storage[3] -eq 3 -and
            $result.storage[103] -eq 1 -and $result.classes[1] -eq 2 -and $result.classes[2] -eq 1 -and
            $result.classes[3] -eq 1 -and $result.classes[4] -eq 1 -and $result.classes[5] -eq 1 -and
            $result.classes[6] -eq 1 -and $result.classes[7] -eq 3 -and $result.classes[9] -eq 1 -and
            $result.auxClasses[1] -eq 3 -and $result.auxClasses[2] -eq 2 -and $result.auxClasses[3] -eq 1 -and
            $result.weakModes[1] -eq 1 -and $result.weakModes[3] -eq 1 -and $result.comdat[2] -eq 1 -and
            $result.comdat[5] -eq 1 -and $result.relocationTargets[1] -eq 1 -and $result.relocationTargets[2] -eq 1 -and
            $result.relocationTargets[3] -eq 1 -and $result.relocationTargets[4] -eq 1) 'CENSUS_FIXTURE_RESULT'
    }elseif($Case.name -ceq 'unknown-storage'){
        Need-Census ($result.storage[250] -eq 1 -and $result.classes[11] -eq 1 -and $result.auxClasses[6] -eq 1) 'CENSUS_FIXTURE_RESULT'
    }elseif($Case.name -ceq 'weak-mode-other'){
        Need-Census ($result.weakModes[4] -eq 1) 'CENSUS_FIXTURE_RESULT'
    }elseif($Case.name -ceq 'comdat-selection-other'){
        Need-Census ($result.comdat[7] -eq 1) 'CENSUS_FIXTURE_RESULT'
    }elseif($Case.name -ceq 'common-to-ordinary'){
        Need-Census ($result.classes[3] -eq 0 -and $result.classes[2] -eq 2 -and $result.relocationTargets[2] -eq 2) 'CENSUS_FIXTURE_RESULT'
    }
    if($null -ne $Case.counts){
        $c=$Case.counts
        Need-Census ($result.relocations -eq $c.physical -and $result.ordinaryRelocations -eq $c.ordinary -and
            $result.ignoredAbsolute -eq $c.ignoredAbsolute -and $result.span -eq $c.span -and $result.pair -eq $c.pair -and
            $result.relocationTargets[2] -eq $c.toOrdinary -and $result.relocationTargets[4] -eq $c.toWeak2 -and
            $result.relocationTargets[3] -eq $c.toCommon -and $result.relocationTargets[1] -eq $c.toDefined) 'CENSUS_FIXTURE_RESULT'
    }
    Close-CensusOwnedNames $pool;Close-CensusFixture $fixture
    Need-Census ($digest.knownClose -and $fixture.knownClose -and $pool.knownClose) 'CENSUS_FIXTURE_OWNER'
    return $true
}
function Test-CensusArchiveCase($Base,$Case) {
    $fixture=New-CensusFixtureOwner;Open-CensusFixture $fixture $Base $Case
    $digest=New-CensusDigestOwner;Start-CensusDigest $digest
    $reason=$null;$result=$null
    try{$result=Get-CensusArchive $fixture.bytes 2 8192 262144 $Case.profile $digest}catch{$reason=$_.Exception.Message}
    if($null -eq $Case.canonical){
        Need-Census ($null -eq $result -and $reason -ceq [string]$Case.expected -and $digest.state -ceq 'HELD') 'CENSUS_FIXTURE_RESULT'
        Stop-CensusDigest $digest;Close-CensusFixture $fixture
        Need-Census ($digest.knownClose -and $fixture.knownClose) 'CENSUS_FIXTURE_OWNER'
        return $false
    }
    Need-Census ($null -eq $reason -and $null -ne $result -and $result.state -ceq [string]$Case.expected -and
        -not $result.linkAdmission -and $result.pairExact) 'CENSUS_FIXTURE_RESULT'
    $receipt=Complete-CensusDigest $digest 1
    Need-Census ($receipt.knownClose -and $receipt.bytes -eq [long]$Case.canonical[0] -and
        $receipt.sha256 -ceq [string]$Case.canonical[1] -and -not $receipt.linkAdmission) 'CENSUS_CANONICAL_PIN'
    Need-Census ($result.members -eq 6 -and $result.ordinary -eq 3 -and $result.longNames -and $result.longReferences -eq 1 -and
        $result.pads -eq 4 -and $result.firstRows -eq 5 -and $result.secondRows -eq 5 -and
        $result.uniquePairs -eq 3 -and $result.duplicateRows -eq 2 -and $result.distinctNames -eq 2 -and
        $result.memberKinds[1] -eq 1 -and $result.memberKinds[2] -eq 1 -and $result.memberKinds[3] -eq 1 -and
        $result.memberKinds[4] -eq 1 -and $result.memberKinds[5] -eq 1 -and $result.memberKinds[6] -eq 1 -and
        $result.memberKinds[7] -eq 0) 'CENSUS_FIXTURE_RESULT'
    Close-CensusFixture $fixture
    Need-Census ($digest.knownClose -and $fixture.knownClose) 'CENSUS_FIXTURE_OWNER'
    return $true
}
function New-CensusOwnerFacts {
    return [pscustomobject]@{unknown=$false;pendingOffsets=$false;reusedEpoch=$false;exactSource=$true;copyBeforeRetire=$true;
        staleOffset=$false;knownRawRetire=$true;newEpoch=$true;exactBytes=$true;caseFold=$false;spanValid=$true;
        poolNeeded=10;poolCap=10;entriesNeeded=6;entryCap=6}
}
function Test-CensusOwnerCases($Fixture) {
    Need-Census ($Fixture.owner.role.Count -eq 2 -and $Fixture.owner.cases.Count -eq 12) 'CENSUS_FIXTURE_RESULT'
    $pool0=New-CensusOwnedNames;$pool1=New-CensusOwnedNames
    $pools=@($pool0,$pool1);$rawOwners=@((New-CensusFixtureOwner),(New-CensusFixtureOwner))
    [long[]]$rootSpent=[long[]]::new(2)
    for($r=0;$r -lt 2;$r++){
        $spec=$Fixture.owner.role[$r];$o=$rawOwners[$r]
        Need-Census ($spec.role -eq $r -and $spec.names.Count -in @(3,4) -and $o.state -ceq 'EMPTY') 'CENSUS_FIXTURE_PIN'
        $o.state='DECODE_PENDING';$o.bytes=[Convert]::FromHexString([string]$spec.hex);$o.state='HELD'
        Assert-CensusFixturePin $o $spec.raw
        $n=$spec.names.Count;$off=[int[]]::new($n);$len=[uint16[]]::new($n)
        $ix=[int[]]::new($n);$tmp=[int[]]::new($n);$leaders=[int[]]::new($n)
        for($i=0;$i -lt $n;$i++){
            $off[$i]=[int]$spec.names[$i][0];$len[$i]=[uint16]$spec.names[$i][1];$ix[$i]=$i
        }
        $budget=[long[]]@(0,67108864L)
        Sort-CensusIndex $o.bytes $off $len $null $ix $tmp $n $budget
        Copy-CensusOwnedNames $pools[$r] $o.bytes $off $len $ix $leaders $n 32768 ($r+1) $budget
        $rootSpent[$r]=$budget[0]
        Need-Census ((Test-CensusOwnedNames $pools[$r]) -and $pools[$r].used -eq $spec.expectedPoolBytes -and
            [Convert]::ToHexString($pools[$r].bytes).ToLowerInvariant() -ceq [string]$spec.expectedOwnedHex -and
            -not [object]::ReferenceEquals($pools[$r].bytes,$o.bytes)) 'CENSUS_FIXTURE_RESULT'
        # Real invented raw copy poison and retirement. No raw owner can be used after.
        $o.state='CLOSE_PENDING';$o.closeAttempted=$true
        $poison=if($r -eq 0){165}else{90}
        for($i=0;$i -lt $o.bytes.Length;$i++){$o.bytes[$i]=[byte]$poison}
        Need-Census ([Convert]::ToHexString($pools[$r].bytes).ToLowerInvariant() -ceq [string]$spec.expectedOwnedHex) 'NAME_EXACT_BYTES_HOLD'
        [Array]::Clear($o.bytes,0,$o.bytes.Length);$o.bytes=$null;$o.knownClose=$true;$o.state='KNOWN'
    }
    Need-Census ($rawOwners[0].knownClose -and $rawOwners[1].knownClose -and
        $pool0.rawEpoch -ne $pool1.rawEpoch -and $pool0.used+$pool1.used -eq 22 -and
        $pool0.count+$pool1.count -eq 6) 'CENSUS_FIXTURE_OWNER'
    Need-Census ($rootSpent[0] -ge 0 -and $rootSpent[0] -le 67108864L -and
        $rootSpent[1] -ge 0 -and $rootSpent[1] -le 67108864L) 'NAME_COMPARE_CAP_HOLD'
    # Shared remaining direct-root comparison cap; not a fresh 128MiB allowance.
    $budget=[long[]]@(0,(134217728L-$rootSpent[0]-$rootSpent[1]))
    Need-Census ((Get-CensusGlobalNameCount $pool0 $pool1 $budget) -eq 5) 'CENSUS_FIXTURE_RESULT'
    $base=$Fixture.archiveBase;$case=$Fixture.archive[0]
    $archive=New-CensusFixtureOwner;Open-CensusFixture $archive $base $case
    $digest=New-CensusDigestOwner;Start-CensusDigest $digest
    $q=Get-CensusArchive $archive.bytes 2 8192 262144 'NONE' $digest $pool0 $pool1
    $rec=Complete-CensusDigest $digest 1
    Need-Census ($rec.sha256 -ceq [string]$case.canonical[1] -and $rec.bytes -eq [long]$case.canonical[0] -and
        $q.globalPools.unique[0] -eq 3 -and $q.globalPools.unique[1] -eq 1 -and $q.globalPools.unique[2] -eq 1 -and
        $q.globalPools.occurrences[0] -eq 4 -and $q.globalPools.occurrences[1] -eq 1 -and
        $q.globalPools.occurrences[2] -eq 2 -and -not $q.globalPools.linkAdmission -and
        $q.firstPool.basis -ceq 'RAW_DIRECTORY_PAIR_ROW_MULTIPLICITY_NOT_PROVIDER_COUNT' -and
        $q.secondPool.basis -ceq 'RAW_DIRECTORY_PAIR_ROW_MULTIPLICITY_NOT_PROVIDER_COUNT' -and
        $q.globalPools.basis -ceq 'RAW_DIRECTORY_PAIR_ROW_MULTIPLICITY_NOT_PROVIDER_COUNT') 'CENSUS_FIXTURE_RESULT'
    # Existing D exact second-directory first two rows: same raw SymA and SAME member offset.
    # This intentionally tests row multiplicity, not an admitted alternate directory or provider.
    $sameProviderRows=[pscustomobject]@{count=2;offsets=[int[]]@(208,213);lengths=[uint16[]]@(4,4);
        members=[int[]]@(320,320);sorted=[int[]]@(0,1)}
    Need-Census ($sameProviderRows.members[0] -eq $sameProviderRows.members[1] -and
        $q.compareBytes -ge 0 -and $q.compareBytes -le 67108864L) 'CENSUS_FIXTURE_RESULT'
    $rowBudget=[long[]]@(0,(67108864L-$q.compareBytes))
    $rows=Get-CensusDirectoryBuckets $archive.bytes $sameProviderRows $pool0 $rowBudget
    Need-Census ($rows.basis -ceq 'RAW_DIRECTORY_PAIR_ROW_MULTIPLICITY_NOT_PROVIDER_COUNT' -and
        $rows.unique[0] -eq 2 -and $rows.unique[1] -eq 0 -and $rows.unique[2] -eq 1 -and
        $rows.occurrences[0] -eq 2 -and $rows.occurrences[1] -eq 0 -and $rows.occurrences[2] -eq 2) 'CENSUS_FIXTURE_RESULT'
    Close-CensusFixture $archive
    # Inert explicit facts include the actual two independently copied/retired roots above.
    $ok=0;$bad=0
    foreach($c in $Fixture.owner.cases){
        $f=New-CensusOwnerFacts
        switch -CaseSensitive ($c.case){
            'known-copied-before-both-clear-merge' {}
            'old-offset-descriptor-after-retire' {$f.staleOffset=$true}
            'uncertain-first-raw-clear' {$f.unknown=$true;$f.knownRawRetire=$false}
            'late-copy-source-alias-after-clear' {$f.copyBeforeRetire=$false}
            'digest-only-name-comparison' {$f.exactBytes=$false}
            'case-fold-distinct-names' {$f.caseFold=$true}
            'same-role-pool-cap9-required10' {$f.poolCap=9}
            'both-role-distinct-cap5-required6-per-role' {$f.entryCap=5}
            'span-one-past-raw' {$f.spanValid=$false}
            'archive-array-retire-with-pending-offset' {$f.pendingOffsets=$true}
            'numeric-array-owner-reuse-without-new-epoch' {$f.reusedEpoch=$true;$f.newEpoch=$false}
            'one-owner-known-close-then-new-independent-role' {}
            default {throw 'CENSUS_FIXTURE_RESULT'}
        }
        $state=Get-CensusNameOwnerDisposition $f
        Need-Census ($state -ceq [string]$c.expect) 'CENSUS_FIXTURE_RESULT'
        if($state -ceq 'CENSUS_COMPLETE_LINK_HOLD'){$ok++}else{$bad++}
    }
    Close-CensusOwnedNames $pool1;Close-CensusOwnedNames $pool0
    Need-Census ($pool0.knownClose -and $pool1.knownClose -and $archive.knownClose -and $digest.knownClose -and
        $ok -eq 2 -and $bad -eq 10) 'CENSUS_FIXTURE_OWNER'
    return [pscustomobject]@{positive=$ok;refused=$bad}
}
function Test-CensusClassR0($Fixture) {
    Need-Census ($Fixture.scope -ceq 'CLASS_CENSUS_R0_INVENTED_ONLY' -and $Fixture.direct.Count -eq 20 -and
        $Fixture.archive.Count -eq 9 -and $Fixture.owner.cases.Count -eq 12) 'CENSUS_FIXTURE_RESULT'
    $dop=0;$dof=0;$arp=0;$arf=0
    foreach($c in $Fixture.direct){if(Test-CensusDirectCase $Fixture.directBase $c){$dop++}else{$dof++}}
    foreach($c in $Fixture.archive){if(Test-CensusArchiveCase $Fixture.archiveBase $c){$arp++}else{$arf++}}
    $o=Test-CensusOwnerCases $Fixture
    Need-Census ($dop -eq 9 -and $dof -eq 11 -and $arp -eq 2 -and $arf -eq 7 -and
        $o.positive -eq 2 -and $o.refused -eq 10) 'CENSUS_FIXTURE_RESULT'
    return 'FLITZ_FS_CFAPI_LINK_CLASS_CENSUS_R0_PURE PASS direct=9/11 archive=2/7 owner=2/10 positive=13 refused=28 canonical=11 linkAdmission=NO native=NO raw=NO'
}
function Test-CensusNameClassR0a($Fixture) {
    Need-Census ($Fixture.scope -ceq 'CLASS_CENSUS_R0A_NAME_CLASSES_INVENTED_ONLY' -and
        $Fixture.direct.Count -eq 3 -and $Fixture.archive.Count -eq 4 -and $Fixture.nameShape.Count -eq 7) 'CENSUS_FIXTURE_RESULT'
    $d=0;$a=0;$good=0;$bad=0
    foreach($c in $Fixture.direct){
        Need-Census (-not (Test-CensusDirectCase $Fixture.directBase $c)) 'CENSUS_FIXTURE_RESULT';$d++
    }
    foreach($c in $Fixture.archive){
        Need-Census (-not (Test-CensusArchiveCase $Fixture.archiveBase $c)) 'CENSUS_FIXTURE_RESULT';$a++
    }
    foreach($c in $Fixture.nameShape){
        $o=New-CensusFixtureOwner;$o.state='DECODE_PENDING';$o.bytes=[Convert]::FromHexString([string]$c.bytes);$o.state='HELD'
        Assert-CensusFixturePin $o $c.pin;$o.pin=$c.pin
        Need-Census ($c.authority -is [bool]) 'CENSUS_FIXTURE_RESULT'
        $state=$null;$reason=$null
        try{$state=Test-CensusNameClass $o.bytes 0 $o.bytes.Length 'DIRECTORY' $c.authority}catch{$reason=$_.Exception.Message}
        if($c.expected -ceq 'KNOWN_PRINTABLE' -or $c.expected -ceq 'KNOWN_CLOSED_CLD_OPAQUE'){
            Need-Census ($null -eq $reason -and $state -ceq $c.expected) 'CENSUS_FIXTURE_RESULT';$good++
        }else{
            Need-Census ($null -eq $state -and $reason -ceq $c.expected) 'CENSUS_FIXTURE_RESULT';$bad++
        }
        Close-CensusFixture $o;Need-Census ($o.knownClose) 'CENSUS_FIXTURE_OWNER'
    }
    Need-Census ($d -eq 3 -and $a -eq 4 -and $good -eq 2 -and $bad -eq 5) 'CENSUS_FIXTURE_RESULT'
    return 'FLITZ_FS_CFAPI_LINK_CLASS_CENSUS_R0A_NAME_CLASSES_PURE PASS direct_refused=3 archive_refused=4 lexical=2/5 raw=NO native=NO linkAdmission=NO'
}

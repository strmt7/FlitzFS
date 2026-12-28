# Original fixed dedicated snapshot-combined orchestration.
# Functions only. No acquisition, process or OS operation on import.
# Caller has exact fixed17 source, stock31 and full current owner/event proof.
function SJC-TraceKat{
    V-Need ($script:sourceCustodyMode-ceq'SNAPSHOT_COMBINED' -and $script:hostMode-ceq'SNAPSHOT_COMBINED') 'SJC_TRACE_MODE'
    $roles=V-ExactTable
    V-Need ($roles.Length-eq17 -and (V-Profile).total-eq215219L) 'PVA_TRACE_TABLE'
    $fake=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach($r in $roles){$fake.Add($r.path,[pscustomobject]@{path=('X:\stage\'+$r.path.Replace('/','\'))})}
    $roots=@('X:\stock\vc','X:\stock\ucrt','X:\stock\shared','X:\stock\um')
    $transport='src/cfapi_standalone_transport.cpp'
    $persist='src/clean_native_persistent_vault.cpp'
    $test='tests/test_clean_native_persistent_vault.cpp'
    $journal='tests/test_clean_native_snapshot_journal_producer.cpp'
    $observer='tests/test_clean_native_committed_snapshot.cpp'
    $nl=[string][char]10
    $t=@('cfapi_standalone_transport.cpp',
        'Note: including file: X:\stage\src\cfapi_standalone_transport.hpp',
        'Note: including file:  X:\stock\um\windows.h') -join $nl
    $pLegacy=@('clean_native_persistent_vault.cpp',
        'Note: including file: X:\stage\src\clean_native_persistent_vault.hpp',
        'Note: including file:  X:\stage\src\cfapi_standalone_transport.hpp',
        'Note: including file:   X:\stock\um\windows.h',
        'Note: including file:  X:\stage\src\clean_persistent_vault_authority.hpp',
        'Note: including file:   X:\stage\src\clean_cold_reopen.hpp',
        'Note: including file:    X:\stage\src\clean_generation_recovery.hpp',
        'Note: including file:     X:\stage\src\clean_generation.hpp',
        'Note: including file:      X:\stage\src\framed_prefix_block_research.hpp',
        'Note: including file:       X:\stock\vc\array',
        'Note: including file:    X:\stage\src\clean_logical_digest.hpp') -join $nl
    $testText=$pLegacy.Replace('clean_native_persistent_vault.cpp','test_clean_native_persistent_vault.cpp').Replace('X:\stage\src\','X:\stage\src/').Replace('X:\stock\vc\array','X:\stock\vc/array')
    $p=@('clean_native_persistent_vault.cpp',
        'Note: including file: X:\stage\src\clean_native_committed_snapshot.hpp',
        'Note: including file:  X:\stage\src\clean_native_persistent_vault.hpp',
        'Note: including file:   X:\stage\src\cfapi_standalone_transport.hpp',
        'Note: including file:    X:\stock\um\windows.h',
        'Note: including file:   X:\stage\src\clean_persistent_vault_authority.hpp',
        'Note: including file:    X:\stage\src\clean_cold_reopen.hpp',
        'Note: including file:     X:\stage\src\clean_generation_recovery.hpp',
        'Note: including file:      X:\stage\src\clean_generation.hpp',
        'Note: including file:       X:\stage\src\framed_prefix_block_research.hpp',
        'Note: including file:        X:\stock\vc\array',
        'Note: including file:     X:\stage\src\clean_logical_digest.hpp',
        'Note: including file:  X:\stage\src\clean_committed_readonly_snapshot.hpp',
        'Note: including file:   X:\stage\src\clean_dirty_writeback_journal.hpp',
        'Note: including file:  X:\stage\src\clean_snapshot_journal_token.hpp') -join $nl
    $journalText=$p.Replace('clean_native_persistent_vault.cpp','test_clean_native_snapshot_journal_producer.cpp')
    $observerText=$p.Replace('clean_native_persistent_vault.cpp','test_clean_native_committed_snapshot.cpp')
    $a=V-Trace $t $transport $fake $roots
    $b=V-Trace $p $persist $fake $roots
    $c=V-Trace $testText $test $fake $roots
    $d=V-Trace $journalText $journal $fake $roots
    $e=V-Trace $observerText $observer $fake $roots
    V-Need ($a.project-eq1 -and $a.stock-eq1 -and $b.project-eq12 -and $b.stock-eq2 -and
        $c.project-eq8 -and $c.stock-eq2 -and $d.project-eq12 -and $d.stock-eq2 -and
        $e.project-eq12 -and $e.stock-eq2) 'SJC_TRACE_POSITIVE'
    $bad=@(
      [pscustomobject]@{text=$t.Replace('X:\stage\src\','X:\foreign\src\');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
      [pscustomobject]@{text=$t.Replace('X:\stage\src\','X:\stage\src\..\src\');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
      [pscustomobject]@{text=$t.Replace('file: X:\stage','file:   X:\stage');tu=$transport;roots=$roots;reason='V_TRACE_DEPTH'},
      [pscustomobject]@{text=$t.Replace('cfapi_standalone_transport.hpp','clean_persistent_vault_authority.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
      [pscustomobject]@{text=($t+$nl+'Note: including file: X:\stage\src\cfapi_standalone_transport.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
      [pscustomobject]@{text=('cfapi_standalone_transport.cpp'+$nl+'Note: including file: X:\stock\um\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=$t.Replace('X:\stock\um\windows.h','X:\stock\um-other\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
      [pscustomobject]@{text=$t.Replace('X:\stock\um\windows.h','X:\stock\um\..\um\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_STOCK_SUFFIX'},
      [pscustomobject]@{text=$t;tu=$transport;roots=@($roots[0],$roots[0],$roots[2],$roots[3]);reason='V_TRACE_STOCK_ALIAS'},
      [pscustomobject]@{text=$t;tu=$transport;roots=@($roots[0],$roots[1],$roots[2],'X:\stage\src');reason='V_TRACE_STOCK_ALIAS'},
      [pscustomobject]@{text=($t+$nl+'cfapi_standalone_transport.cpp');tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=$t.Replace('cfapi_standalone_transport.hpp','cfapi_standalone_transport.cpp');tu=$transport;roots=$roots;reason='V_TRACE_PROJECT_KIND'},
      [pscustomobject]@{text=$p;tu='src/clean_native_cold_process.cpp';roots=$roots;reason='V_TRACE_SCOPE'},
      [pscustomobject]@{text=($t+$nl+'warning C4244: unknown');tu=$transport;roots=$roots;reason='V_TRACE_GRAMMAR'},
      [pscustomobject]@{text=(($p -split '\n' | Where-Object {$_ -cnotmatch 'clean_snapshot_journal_token\.hpp$'}) -join $nl);tu=$persist;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=$p.Replace('clean_dirty_writeback_journal.hpp','clean_persistent_vault_authority.hpp');tu=$persist;roots=$roots;reason='V_TRACE_EDGE'},
      [pscustomobject]@{text=($p+$nl+'Note: including file:  X:\stage\src\clean_snapshot_journal_token.hpp');tu=$persist;roots=$roots;reason='V_TRACE_EDGE'},
      [pscustomobject]@{text=(($journalText -split '\n' | Where-Object {$_ -cnotmatch 'clean_snapshot_journal_token\.hpp$'}) -join $nl);tu=$journal;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=$journalText.Replace('test_clean_native_snapshot_journal_producer.cpp','foreign.cpp');tu=$journal;roots=$roots;reason='V_TRACE_GRAMMAR'},
      [pscustomobject]@{text=($journalText+$nl+'Note: including file:  X:\stage\src\clean_snapshot_journal_token.hpp');tu=$journal;roots=$roots;reason='V_TRACE_EDGE'},
      [pscustomobject]@{text=(($observerText -split '\n' | Where-Object {$_ -cnotmatch 'clean_snapshot_journal_token\.hpp$'}) -join $nl);tu=$observer;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=$observerText.Replace('test_clean_native_committed_snapshot.cpp','foreign.cpp');tu=$observer;roots=$roots;reason='V_TRACE_GRAMMAR'},
      [pscustomobject]@{text=($observerText+$nl+'Note: including file:  X:\stage\src\clean_snapshot_journal_token.hpp');tu=$observer;roots=$roots;reason='V_TRACE_EDGE'}
    )
    $refused=0
    foreach($case in $bad){
        $okay=$false
        try{$null=V-Trace $case.text $case.tu $fake $case.roots}catch{
            if($_.Exception.Message-cne$case.reason){throw}
            $okay=$true
        }
        V-Need $okay 'PVA_TRACE_REFUSED'
        $refused++
    }
    V-Need ($refused-eq23) 'SJC_TRACE_TOTAL'
    $text=(V-Profile).text
    $tableCases=@(
        [pscustomobject]@{text=$text.TrimEnd([char]10);reason='V_TABLE_LINES'},
        [pscustomobject]@{text=$text.Replace('src/clean_snapshot_journal_token.hpp','src/foreign.hpp');reason='V_TABLE_ROLE'},
        [pscustomobject]@{text=$text.Replace('|CXX|1','|CXX|2');reason='V_TABLE_ROLE'},
        [pscustomobject]@{text=$text.Replace('|CXX|0','|HEADER|-');reason='V_TABLE_ROLE'},
        [pscustomobject]@{text=$text.Replace('|CXX|4','|CXX|5');reason='V_TABLE_ROW'},
        [pscustomobject]@{text=$text.Replace('|CXX|3','|CXX|4');reason='V_TABLE_ROLE'}
    )
    $tableRefused=0
    foreach($case in $tableCases){
        $okay=$false
        try{$null=V-ParseTable $case.text}catch{
            if($_.Exception.Message-cne$case.reason){throw};$okay=$true
        }
        V-Need $okay 'PVA_TABLE_KAT_REFUSED';$tableRefused++
    }
    V-Need ($tableRefused-eq6) 'SJC_TABLE_KAT_TOTAL'
    Write-Host 'FLITZ_SNAPSHOT_COMBINED_TRACE_KAT positive=5 refused=23 table_refused=6 project_edges=45 stock_lexical=9 raw=0'
}

function SJC-Budget($extents){
    Require ($extents-is[long[]]) 'SJC_BUDGET_EXTENT'
    Require ($extents.Length-eq8) 'SJC_BUDGET_ROSTER'
    $caps=[long[]]@(67108864L,67108864L,67108864L,67108864L,67108864L,16777216L,16777216L,16777216L)
    $weights=[long[]]@(20L,19L,18L,17L,16L,15L,14L,13L)
    $first=0L;$weighted=0L
    for($i=0;$i-lt8;$i++){
        $v=$extents[$i]
        Require ($v-gt0L -and $v-le$caps[$i]) 'SJC_BUDGET_EXTENT'
        Require ($v-le(132741836L-$first)) 'SJC_BUDGET_FIRST_CAP'
        $first+=$v
    }
    for($i=0;$i-lt8;$i++){
        # The largest exact product is 67108864*20, within Int64.
        # Compare to the remaining fixed cap before each addition.
        $term=[long]$extents[$i]*[long]$weights[$i]
        Require ($term-le(978606795L-$weighted)) 'SJC_BUDGET_WEIGHTED_CAP'
        $weighted+=$term
    }
    return [pscustomobject]@{first=$first;weighted=$weighted}
}
function Test-SJC-Budget{
    $one=[long[]]@(1L,1L,1L,1L,1L,1L,1L,1L)
    $normal=[long[]]@(1048576L,1048576L,1048576L,1048576L,1048576L,2097152L,2097152L,2097152L)
    $exact=[long[]]@(48930318L,18L,1L,1L,1L,1L,1L,1L)
    $a=SJC-Budget $one;$b=SJC-Budget $normal;$c=SJC-Budget $exact
    Require ($a.first-eq8L -and $a.weighted-eq132L -and
        $b.first-eq11534336L -and $b.weighted-eq182452224L -and
        $c.first-eq48930342L -and $c.weighted-eq978606795L) 'SJC_BUDGET_KAT_POSITIVE'
    $bad=@(
        [pscustomobject]@{values=[long[]]@(48930318L,18L,1L,1L,1L,1L,1L,2L);reason='SJC_BUDGET_WEIGHTED_CAP'},
        [pscustomobject]@{values=[long[]]@(1L,1L,1L,1L,1L,1L,1L);reason='SJC_BUDGET_ROSTER'},
        [pscustomobject]@{values=[long[]]@(1L,1L,1L,1L,1L,1L,1L,1L,1L);reason='SJC_BUDGET_ROSTER'},
        [pscustomobject]@{values=[object[]]@(1,1L,1L,1L,1L,1L,1L,1L);reason='SJC_BUDGET_EXTENT'},
        [pscustomobject]@{values=[long[]]@(0L,1L,1L,1L,1L,1L,1L,1L);reason='SJC_BUDGET_EXTENT'},
        [pscustomobject]@{values=[long[]]@(-1L,1L,1L,1L,1L,1L,1L,1L);reason='SJC_BUDGET_EXTENT'},
        [pscustomobject]@{values=[long[]]@(67108865L,1L,1L,1L,1L,1L,1L,1L);reason='SJC_BUDGET_EXTENT'},
        [pscustomobject]@{values=[long[]]@(1L,1L,1L,1L,1L,1L,1L,16777217L);reason='SJC_BUDGET_EXTENT'},
        [pscustomobject]@{values=[long[]]@(67108864L,67108864L,1L,1L,1L,1L,1L,1L);reason='SJC_BUDGET_FIRST_CAP'},
        [pscustomobject]@{values=[long[]]@(67108864L,1L,1L,1L,1L,1L,1L,1L);reason='SJC_BUDGET_WEIGHTED_CAP'}
    )
    $refused=0
    foreach($row in $bad){
        $okay=$false
        try{$null=SJC-Budget $row.values}catch{
            if($_.Exception.Message-cne$row.reason){throw};$okay=$true
        }
        Require $okay 'SJC_BUDGET_KAT_REFUSED';$refused++
    }
    Require ($refused-eq10) 'SJC_BUDGET_KAT_TOTAL'
    Write-Host 'FLITZ_SNAPSHOT_COMBINED_BUDGET_KAT positive=3 refused=10 cap=4294967296 exact_weighted=978606795 prewriter=1 raw=0'
}
function SJC-OutputRoster([string]$out,$stageChains){
    Require ($script:hostMode-ceq'SNAPSHOT_COMBINED' -and
        $script:sourceCustodyMode-ceq'SNAPSHOT_COMBINED') 'SJC_OUTPUT_MODE'
    $want=@('journal-producer.obj','legacy-test.obj','persist-regression.exe','persist.obj',
        'snapshot-journal-producer.exe','snapshot-observer.exe','snapshot-test.obj','transport.obj')
    Repeat-Chains $stageChains
    [string[]]$actual=@(Get-ChildItem -LiteralPath $out -Force | Select-Object -First 9 | ForEach-Object {
        Require (-not$_.PSIsContainer) 'SJC_OUTPUT_CLASS';$_.Name
    })
    [Array]::Sort($actual,[StringComparer]::Ordinal)
    Require ($actual.Count-eq8 -and [string]::Join('|',[string[]]$actual)-ceq[string]::Join('|',[string[]]$want)) 'SJC_OUTPUT_ROSTER'
    Repeat-Chains $stageChains
}
function SJC-CheckOutputBudget([string]$out,$stageChains){
    Require ($script:hostMode-ceq'SNAPSHOT_COMBINED' -and $script:sourceCustodyMode-ceq'SNAPSHOT_COMBINED' -and
        $script:ordinal-eq7 -and $script:directCount-eq8 -and $script:held.Count-eq56 -and
        -not$script:unknownDirect -and $script:openKnown -and $script:auxClosed) 'SJC_BUDGET_SCOPE'
    $roles=@('SNAPSHOT_OBJECT_TRANSPORT','SNAPSHOT_OBJECT_PERSIST','SNAPSHOT_OBJECT_LEGACY',
        'SNAPSHOT_OBJECT_JOURNAL','SNAPSHOT_OBJECT_OBSERVER','IMAGE_SNAPSHOT_PERSIST',
        'IMAGE_SNAPSHOT_JOURNAL','IMAGE_SNAPSHOT_OBSERVER')
    $names=@('transport.obj','persist.obj','legacy-test.obj','journal-producer.obj','snapshot-test.obj',
        'persist-regression.exe','snapshot-journal-producer.exe','snapshot-observer.exe')
    $extents=[long[]]::new(8)
    for($i=0;$i-lt8;$i++){
        $held=$script:held[48+$i]
        $path=[IO.Path]::Combine($out,$names[$i])
        Require ($held.role-ceq$roles[$i] -and $null-ne$held.stream -and
            $held.mark.bytes-is[long] -and $held.mark.bytes-gt0L -and
            [string]::Equals($held.path,$path,[StringComparison]::OrdinalIgnoreCase) -and
            $held.stream.Length-eq$held.mark.bytes) 'SJC_BUDGET_HOLDER'
        Repeat-Chains $held.parents
        Require (Same-Mark $held.mark (Path-Mark $held.path $false)) 'SJC_BUDGET_MARK'
        $extents[$i]=$held.mark.bytes
    }
    $budget=SJC-Budget $extents
    Require ($script:firstBytes-eq(135693620L+$budget.first) -and
        $script:firstBytes-le268435456L -and
        (3316360501L+$budget.weighted)-le4294967296L) 'SJC_BUDGET_BINDING'
    SJC-OutputRoster $out $stageChains
    Write-Host ("FLITZ_SNAPSHOT_COMBINED_PREWRITER_BUDGET outputs=8 first={0} weighted={1} planned_total={2} cap=4294967296 no_extra_hash=1" -f
        $budget.first,$budget.weighted,(3316360501L+$budget.weighted))
}
function SJC-BuildImages($sources,$stock,[string]$stage,[string]$out,[string]$scratch,
        [string[]]$stockRoots,[string[]]$libraryRoots,[hashtable]$compiler,[hashtable]$native,
        $stageChains,$chains){
    $profile=V-Profile
    Require ($script:hostMode-ceq'SNAPSHOT_COMBINED' -and $script:sourceCustodyMode-ceq'SNAPSHOT_COMBINED' -and
        $profile.count-eq17 -and $profile.total-eq215219L -and
        $sources-is[Collections.Generic.Dictionary[string,object]] -and $sources.Count-eq17 -and
        $stock.Count-eq31 -and $script:held.Count-eq48 -and
        $script:directCount-eq0 -and $script:ordinal-eq-1 -and
        $script:vaultStageOwnersKnown -and $script:vaultStaged-eq17 -and
        $script:vaultHttpKnown -and $script:vaultAuxKnown -and $script:openKnown -and
        $script:auxClosed -and $script:localRetired -and $script:eventClose -and
        $stockRoots.Count-eq4 -and $libraryRoots.Count-eq3) 'SJC_BUILD_SCOPE'
    foreach($r in (V-ExactTable)){
        Require ($sources.ContainsKey($r.path) -and $sources[$r.path]-is[pscustomobject] -and
            $null-ne$sources[$r.path].stream -and $sources[$r.path].sha-ceq$r.sha) 'SJC_BUILD_SOURCE_ROLE'
    }
    foreach($secret in @('FLITZ_EVENT_TOKEN','GH_TOKEN','GITHUB_TOKEN')){
        Require (-not$compiler.ContainsKey($secret) -and -not$native.ContainsKey($secret) -and
            $null-eq[Environment]::GetEnvironmentVariable($secret) -and
            -not(Test-Path -LiteralPath ('Env:'+$secret))) 'SJC_BUILD_CREDENTIAL'
    }
    Require ([string]::Equals([IO.Path]::Combine($stage,'out'),$out,[StringComparison]::OrdinalIgnoreCase) -and
        [string]::Equals([IO.Path]::Combine($stage,'scratch'),$scratch,[StringComparison]::OrdinalIgnoreCase)) 'SJC_BUILD_PATHS'
    $projectInclude=[IO.Path]::Combine($stage,'src')
    $spec=@(
        @('TRANSPORT','src/cfapi_standalone_transport.cpp','transport.obj'),
        @('PERSIST','src/clean_native_persistent_vault.cpp','persist.obj'),
        @('LEGACY','tests/test_clean_native_persistent_vault.cpp','legacy-test.obj'),
        @('JOURNAL','tests/test_clean_native_snapshot_journal_producer.cpp','journal-producer.obj'),
        @('OBSERVER','tests/test_clean_native_committed_snapshot.cpp','snapshot-test.obj')
    )
    $objects=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    CI-RepeatAll $stageChains $chains
    $script:phase='SNAPSHOT_COMBINED_COMPILE'
    foreach($v in $spec){
        $script:ordinal++
        Require ($sources.ContainsKey($v[1]) -and $script:ordinal-ge0 -and $script:ordinal-lt5 -and
            $script:ordinal-eq$objects.Count) 'SJC_COMPILE_ROLE'
        $tu=$sources[$v[1]];$obj=[IO.Path]::Combine($out,$v[2])
        Repeat-Chains $stageChains;Require (-not(Test-Path -LiteralPath $obj)) 'SJC_OBJECT_ABSENCE'
        $argv=[Collections.Generic.List[string]]::new()
        foreach($arg in @('/nologo','/c','/std:c++20','/EHsc','/permissive-','/W4','/WX','/MT','/X','/showIncludes','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00')){$argv.Add($arg)}
        foreach($inc in $stockRoots){$argv.Add('/I'+$inc)}
        $argv.Add('/I'+$projectInclude);$argv.Add('/Fo'+$obj);$argv.Add($tu.path)
        $run=Invoke-SnapshotFixed ($stock['CL'].path) ($argv.ToArray()) $scratch $compiler 120000
        Show-Receipt COMPILE $v[0] $run
        V-CheckIncludes $run $v[1] $sources $stockRoots $stageChains
        $run=$null
        Repeat-Chains $stageChains
        $held=Open-Role ('SNAPSHOT_OBJECT_'+$v[0]) $obj 67108864L
        Check-Object $held;$objects.Add($v[0],$held)
        CI-RepeatAll $stageChains $chains
    }
    Require ($objects.Count-eq5 -and $script:held.Count-eq53 -and
        $script:directCount-eq5 -and $script:ordinal-eq4) 'SJC_OBJECT_ROSTER'
    $links=@(@('PERSIST','persist-regression.exe','LEGACY'),
        @('JOURNAL','snapshot-journal-producer.exe','JOURNAL'),
        @('OBSERVER','snapshot-observer.exe','OBSERVER'))
    $images=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    $script:phase='SNAPSHOT_COMBINED_LINK'
    foreach($v in $links){
        $script:ordinal++
        Require ($script:ordinal-eq(5+$images.Count) -and $script:ordinal-le7 -and
            $objects.ContainsKey($v[2])) 'SJC_LINK_ROLE'
        $exe=[IO.Path]::Combine($out,$v[1])
        Repeat-Chains $stageChains;Require (-not(Test-Path -LiteralPath $exe)) 'SJC_IMAGE_ABSENCE'
        $argv=[Collections.Generic.List[string]]::new()
        $objectArgs=@($objects['TRANSPORT'].path,$objects['PERSIST'].path,$objects[$v[2]].path)
        foreach($arg in (@('/NOLOGO','/MACHINE:X64','/SUBSYSTEM:CONSOLE','/ENTRY:wmainCRTStartup','/INCREMENTAL:NO','/DYNAMICBASE','/NXCOMPAT','/MANIFEST:EMBED','/VERBOSE:LIB',
            ('/OUT:'+$exe))+$objectArgs)){$argv.Add($arg)}
        foreach($libRole in @('CLDAPI_LIB','BCRYPT_LIB','ADVAPI32_LIB','LIBCMT','LIBCPMT','LIBVCRUNTIME','OLDNAMES','LIBUCRT','KERNEL32_LIB')){
            Require ($stock.ContainsKey($libRole)) 'SJC_LINK_ROLE';$argv.Add($stock[$libRole].path)
        }
        foreach($libRoot in $libraryRoots){$argv.Add('/LIBPATH:'+$libRoot)}
        $run=Invoke-SnapshotFixed ($stock['LINK'].path) ($argv.ToArray()) $scratch $compiler 120000
        Show-Receipt LINK $v[0] $run
        $searches=@($run.stdout -split '\r?\n' | Where-Object {$_-cmatch '^\s*Searching .+\.lib:$'})
        Require ($searches.Count-gt0 -and $searches.Count-le512) 'SJC_LINK_VERBOSE'
        Write-Host ("FLITZ_SNAPSHOT_COMBINED_LINK_TRACE role={0} searches={1} used_member_rights=UNASSESSED" -f $v[0],$searches.Count)
        $run=$null;$searches=$null
        Repeat-Chains $stageChains
        $image=Open-Role ('IMAGE_SNAPSHOT_'+$v[0]) $exe 16777216L
        Pe-X64 $image 'EXE';$images.Add($v[0],$image)
        CI-RepeatAll $stageChains $chains
    }
    Require ($images.Count-eq3 -and $script:held.Count-eq56 -and
        $script:directCount-eq8 -and $script:ordinal-eq7 -and -not$script:unknownDirect) 'SJC_IMAGE_ROSTER'
    SJC-CheckOutputBudget $out $stageChains
    return ,$images
}
function SJC-SameFields($first,$second,[int]$count){
    if($first-isnot[string[]] -or $second-isnot[string[]] -or
       $first.Length-ne$count -or $second.Length-ne$count -or
       [object]::ReferenceEquals($first,$second)){return $false}
    for($i=0;$i-lt$count;$i++){
        if($first[$i]-cne$second[$i]){return $false}
    }
    return $true
}
function SJC-WrongFields($wrong,$retained,$again){
    if(-not(SJC-SameFields $retained $again 15) -or $wrong-isnot[string[]] -or
       $wrong.Length-ne15 -or [object]::ReferenceEquals($wrong,$retained) -or
       [object]::ReferenceEquals($wrong,$again)){return $false}
    for($i=0;$i-lt15;$i++){
        if($i-ne9){if($wrong[$i]-cne$retained[$i]){return $false}}
        else{
            $first=if($retained[$i][0]-ceq[char]'0'){'1'}else{'0'}
            if($wrong[$i]-cne($first+$retained[$i].Substring(1))){return $false}
        }
    }
    return $true
}
function SJC-ReadDirect($run,[int]$ordinal){
    Require ($script:hostMode-ceq'SNAPSHOT_COMBINED' -and $script:sourceCustodyMode-ceq'SNAPSHOT_COMBINED' -and
        $ordinal-ge8 -and $ordinal-le17 -and $script:ordinal-eq$ordinal -and
        $script:directCount-eq($ordinal+1) -and -not$script:unknownDirect -and
        $run-is[pscustomobject] -and $run.code-is[int]) 'SJC_DIRECT_SCOPE'
    $expected=if($ordinal-eq17){78}else{0}
    if($run.code-ne$expected){
        $finite=$false
        if($run.code-eq78 -and $ordinal-lt17){
            try{
                if($ordinal-le11){$failure=PVA-ReadFiniteHold $run}
                else{
                    $phases=@('PREFLIGHT','PRODUCER','CURRENT','PRIOR','TAIL')
                    $failure=SJR-ReadFiniteHold $run $phases[$ordinal-12]
                }
                Require ($failure-is[pscustomobject] -and $failure.successor-is[bool] -and
                    -not$failure.successor) 'SJC_HOLD_RECEIPT'
                Write-Host $failure.publicLine;$finite=$true
            }catch{$finite=$false}
        }
        if(-not$finite){Write-Host ("FLITZ_SNAPSHOT_COMBINED_DIRECT_HOLD ordinal={0} finite=0 successor=NO" -f $ordinal)}
        throw 'SJC_NATIVE_HOLD'
    }
    if($ordinal-le11){PVA-DirectResult $run $expected}else{SJR-DirectResult $run $expected}
    Write-Host ("FLITZ_SNAPSHOT_COMBINED_DIRECT_NATIVE ordinal={0} code={1} stdout_bytes={2} stderr_bytes={3} natural=1 dual_eof=1 stdout_reader_close=1 stderr_reader_close=1 process_close=1" -f
        $ordinal,$run.code,$run.outBytes,$run.errBytes)
}
# Only this helper owns the per-call argv. Retained arrays are borrowed,
# immutable, independently parsed and never cleared here.
function SJC-CallPhase($images,[int]$ordinal,$prior,$priorAgain,$journal,$journalAgain,$wrong,
        [string]$priorAuthority,[string]$scratch,[hashtable]$native){
    Require ($script:hostMode-ceq'SNAPSHOT_COMBINED' -and $script:sourceCustodyMode-ceq'SNAPSHOT_COMBINED' -and
        $ordinal-ge8 -and $ordinal-le17 -and $script:ordinal-eq($ordinal-1) -and
        $script:directCount-eq$ordinal -and $script:held.Count-eq56 -and -not$script:unknownDirect -and
        $images-is[Collections.Generic.Dictionary[string,object]] -and $images.Count-eq3) 'SJC_PHASE_SCOPE'
    $role=if($ordinal-le11){'PERSIST'}elseif($ordinal-eq13){'JOURNAL'}else{'OBSERVER'}
    Require ($images.ContainsKey($role) -and $null-ne$images[$role].stream) 'SJC_PHASE_IMAGE'
    $switches=@('--produce','--current','--prior-reviewed','--hold-anchor',
        '--preflight','--produce-journal','--retained-current','--reviewed-prior',
        '--reviewed-tail','--retained-current')
    $extent=if($ordinal-in@(8,12)){1}elseif($ordinal-le13){7}else{22}
    if($ordinal-ge9){
        Require ($priorAuthority.Length-eq266 -and (SJC-SameFields $prior $priorAgain 6)) 'SJC_PRIOR_AUTHORITY'
    }
    if($ordinal-ge14){
        Require (SJC-SameFields $journal $journalAgain 15) 'SJC_JOURNAL_AUTHORITY'
    }
    if($ordinal-eq17){Require (SJC-WrongFields $wrong $journal $journalAgain) 'SJC_WRONG_AUTHORITY'}
    $argv=$null;$run=$null;$receipt=$null;$arraysKnown=$true;$complete=$false
    try{
        $argv=[string[]]::new($extent);$argv[0]=$switches[$ordinal-8]
        if($extent-ge7){[Array]::Copy($prior,0,$argv,1,6)}
        if($extent-eq22){
            $fields=$null
            if($ordinal-eq17){$fields=$wrong}else{$fields=$journal}
            Require ($fields-is[string[]] -and $fields.Length-eq15) 'SJC_PHASE_JOURNAL'
            [Array]::Copy($fields,0,$argv,7,15);$fields=$null
        }
        Require (-not[object]::ReferenceEquals($argv,$prior) -and
            -not[object]::ReferenceEquals($argv,$priorAgain) -and
            -not[object]::ReferenceEquals($argv,$journal) -and
            -not[object]::ReferenceEquals($argv,$journalAgain) -and
            -not[object]::ReferenceEquals($argv,$wrong)) 'SJC_ARGV_ALIAS'
        Require (SJC-ArgShape 'SNAPSHOT_COMBINED' $ordinal $argv) 'SJC_ARGV_SHAPE'
        $script:phase='SNAPSHOT_COMBINED_NATIVE';$script:ordinal++
        $run=Invoke-SnapshotFixed $images[$role].path $argv $scratch $native 180000
        SJC-ReadDirect $run $ordinal
        if($ordinal-eq8){$receipt=PVA-ReadProducer $run}
        elseif($ordinal-le11){$m=@('CURRENT','PRIOR_REVIEWED','HOLD_ANCHOR');$receipt=PVA-ReadConsumer $run $m[$ordinal-9]}
        elseif($ordinal-eq12){$receipt=SJR-ReadConsumer $run 'PREFLIGHT'}
        elseif($ordinal-eq13){$receipt=SJR-ReadProducer $run $priorAuthority}
        elseif($ordinal-le16){$m=@('CURRENT','PRIOR','TAIL');$receipt=SJR-ReadConsumer $run $m[$ordinal-14]}
        else{$receipt=SJR-ReadExpectedLastHold $run}
        $run=$null;$complete=$true
    }finally{
        if($null-ne$argv){
            try{[Array]::Clear($argv,0,$argv.Length)}catch{$arraysKnown=$false}
        }
        # A parser may have returned a privately owned producer array before
        # a later local argv retirement failed. If the receipt cannot be
        # returned, discard that known distinct owned array here exactly once.
        # Unknown type/alias/clear never permits a successor or a known claim.
        if((-not$complete -or -not$arraysKnown) -and $receipt-is[pscustomobject]){
            $discardProp=$receipt.PSObject.Properties['privateArguments']
            if($null-ne$discardProp){
                if($discardProp-is[Management.Automation.PSNoteProperty] -and
                    $discardProp.Value-is[string[]]){
                    $discard=$discardProp.Value
                    if([object]::ReferenceEquals($discard,$argv) -or
                        [object]::ReferenceEquals($discard,$prior) -or
                        [object]::ReferenceEquals($discard,$priorAgain) -or
                        [object]::ReferenceEquals($discard,$journal) -or
                        [object]::ReferenceEquals($discard,$journalAgain) -or
                        [object]::ReferenceEquals($discard,$wrong)){$arraysKnown=$false}
                    else{try{[Array]::Clear($discard,0,$discard.Length)}catch{$arraysKnown=$false}}
                    $discard=$null
                }else{$arraysKnown=$false}
            }
            $discardProp=$null;$receipt=$null
        }
        $argv=$null;$run=$null
    }
    Require ($complete -and $arraysKnown -and $receipt-is[pscustomobject]) 'SJC_ARGV_RETIRE'
    return $receipt
}
function SJC-ReceiptShape($receipt,[string]$kind){
    Require ($receipt-is[pscustomobject]) 'SJC_RECEIPT_OBJECT'
    $expected=if($kind-ceq'PRODUCER'){@('publicLine','privateAuthority','privateArguments')}
        elseif($kind-ceq'CONSUMER'){@('publicLine','privateAuthority')}
        elseif($kind-ceq'LAST_HOLD'){@('publicLine','successor')}else{throw 'SJC_RECEIPT_KIND'}
    $names=@($receipt.PSObject.Properties.Name)
    Require ($names.Count-eq$expected.Count) 'SJC_RECEIPT_ROSTER'
    foreach($name in $expected){
        Require ($names-ccontains$name -and $receipt.PSObject.Properties[$name]-is[Management.Automation.PSNoteProperty]) 'SJC_RECEIPT_ROSTER'
    }
    Require ($receipt.publicLine-is[string] -and $receipt.publicLine.Length-gt0 -and
        $receipt.publicLine.Length-le467 -and $receipt.publicLine-cnotmatch '[^\x20-\x7e]') 'SJC_PUBLIC_LINE'
    if($kind-ceq'PRODUCER'){
        Require ($receipt.privateAuthority-is[string] -and $receipt.privateArguments-is[string[]]) 'SJC_PRODUCER_PRIVATE'
    }elseif($kind-ceq'CONSUMER'){
        Require ($null-eq$receipt.privateAuthority) 'SJC_CONSUMER_PRIVATE'
    }else{
        Require ($receipt.successor-is[bool] -and -not$receipt.successor) 'SJC_LAST_HOLD'
    }
}
function SJC-AfterPhase([string]$out,$stageChains,$chains){
    SJC-OutputRoster $out $stageChains
    CI-RepeatAll $stageChains $chains
}
function SJC-RunPhases($images,[string]$out,[string]$scratch,[hashtable]$native,$stageChains,$chains){
    Require ($script:hostMode-ceq'SNAPSHOT_COMBINED' -and $script:sourceCustodyMode-ceq'SNAPSHOT_COMBINED' -and
        $script:ordinal-eq7 -and $script:directCount-eq8 -and $script:held.Count-eq56 -and
        -not$script:unknownDirect) 'SJC_PHASES_SCOPE'
    # Preallocate the exact five managed private array ownership slots.
    $owners=[object[]]::new(5)
    $priorAuthority=$null;$journalAuthority=$null;$receipt=$null;$candidate=$null;$arraysKnown=$true;$complete=$false
    try{
        $receipt=SJC-CallPhase $images 8 $null $null $null $null $null '' $scratch $native
        $candidate=$receipt.PSObject.Properties['privateArguments']
        if($null-ne$candidate -and $candidate-is[Management.Automation.PSNoteProperty] -and
            $candidate.Value-is[string[]]){$owners[0]=$candidate.Value}
        SJC-ReceiptShape $receipt 'PRODUCER'
        $priorAuthority=$receipt.privateAuthority
        Require ([object]::ReferenceEquals($owners[0],$receipt.privateArguments)) 'SJC_PRIOR_OWNER'
        $owners[1]=PVA-Authority $priorAuthority
        Require ($priorAuthority.Length-eq266 -and (SJC-SameFields $owners[0] $owners[1] 6)) 'SJC_PRIOR_AUTHORITY'
        Write-Host $receipt.publicLine;$receipt=$null
        SJC-AfterPhase $out $stageChains $chains
        for($ordinal=9;$ordinal-le12;$ordinal++){
            $receipt=SJC-CallPhase $images $ordinal $owners[0] $owners[1] $null $null $null $priorAuthority $scratch $native
            SJC-ReceiptShape $receipt 'CONSUMER'
            Write-Host $receipt.publicLine;$receipt=$null
            SJC-AfterPhase $out $stageChains $chains
        }
        $receipt=SJC-CallPhase $images 13 $owners[0] $owners[1] $null $null $null $priorAuthority $scratch $native
        $candidate=$receipt.PSObject.Properties['privateArguments']
        if($null-ne$candidate -and $candidate-is[Management.Automation.PSNoteProperty] -and
            $candidate.Value-is[string[]]){$owners[2]=$candidate.Value}
        SJC-ReceiptShape $receipt 'PRODUCER'
        $journalAuthority=$receipt.privateAuthority
        Require ([object]::ReferenceEquals($owners[2],$receipt.privateArguments)) 'SJC_JOURNAL_OWNER'
        $owners[3]=SJR-Authority $journalAuthority $priorAuthority
        Require ($journalAuthority.Length-eq631 -and (SJC-SameFields $owners[2] $owners[3] 15)) 'SJC_JOURNAL_AUTHORITY'
        Write-Host $receipt.publicLine;$receipt=$null
        SJC-AfterPhase $out $stageChains $chains
        for($ordinal=14;$ordinal-le16;$ordinal++){
            $receipt=SJC-CallPhase $images $ordinal $owners[0] $owners[1] $owners[2] $owners[3] $null $priorAuthority $scratch $native
            SJC-ReceiptShape $receipt 'CONSUMER'
            Write-Host $receipt.publicLine;$receipt=$null
            SJC-AfterPhase $out $stageChains $chains
        }
        $owners[4]=SJR-WrongExpectedArguments $journalAuthority $priorAuthority
        Require (SJC-WrongFields $owners[4] $owners[2] $owners[3]) 'SJC_WRONG_AUTHORITY'
        $receipt=SJC-CallPhase $images 17 $owners[0] $owners[1] $owners[2] $owners[3] $owners[4] $priorAuthority $scratch $native
        SJC-ReceiptShape $receipt 'LAST_HOLD'
        Write-Host $receipt.publicLine;$receipt=$null
        SJC-AfterPhase $out $stageChains $chains
        $complete=$true
    }finally{
        # Each known distinct managed array at most once; no string
        # zeroization or child native handle-retirement claim.
        for($i=0;$i-lt5;$i++){
            $owner=$owners[$i]
            if($null-eq$owner){continue}
            if($owner-isnot[string[]]){$arraysKnown=$false;continue}
            $alias=$false
            for($j=0;$j-lt$i;$j++){
                if([object]::ReferenceEquals($owner,$owners[$j])){$alias=$true}
            }
            if($alias){$arraysKnown=$false;continue}
            try{[Array]::Clear($owner,0,$owner.Length)}catch{$arraysKnown=$false}
        }
        try{[Array]::Clear($owners,0,$owners.Length)}catch{$arraysKnown=$false}
        $owner=$null;$owners=$null;$priorAuthority=$null;$journalAuthority=$null;$receipt=$null;$candidate=$null
    }
    Require ($complete -and $arraysKnown -and $script:directCount-eq18 -and $script:ordinal-eq17 -and
        $script:held.Count-eq56 -and -not$script:unknownDirect) 'SJC_PHASES_COMPLETE'
    Write-Host 'FLITZ_SNAPSHOT_COMBINED_PHASES_COMPLETE old_persist=4 preflight=1 journal_producer=1 readonly_observers=3 expected_last_hold=1 private_arrays=5 per_call_arrays=10 raw_authority=0 no_retry=1 no_owner_data=1 native_successor=NO'
}
function SJC-BuildAndRun($sources,$stock,[string]$stage,[string]$out,[string]$scratch,
        [string[]]$stockRoots,[string[]]$libraryRoots,[hashtable]$compiler,[hashtable]$native,
        $stageChains,$chains){
    $images=SJC-BuildImages $sources $stock $stage $out $scratch $stockRoots $libraryRoots $compiler $native $stageChains $chains
    SJC-RunPhases $images $out $scratch $native $stageChains $chains
}

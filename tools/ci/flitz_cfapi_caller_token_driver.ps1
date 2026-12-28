# Original fixed caller-token diagnostic build and observe orchestration.
# Functions only. No acquisition, process or OS operation on import.
# Parent owns exact fixed3 source, stock31, current event and prewriter budget.
function CTM-RepeatAll($stageChains,$chains){
    Repeat-Roles;Repeat-Chains $stageChains;Repeat-Chains $chains
}
function CTM-OutputRoster([string]$out,$stageChains){
    Require ($script:hostMode-ceq'CALLER_TOKEN_METADATA' -and
        $script:sourceCustodyMode-ceq'CALLER_TOKEN_METADATA') 'CTM_OUTPUT_MODE'
    $want=@('caller-token-metadata.exe','token-observe.obj','transport.obj')
    Repeat-Chains $stageChains
    [string[]]$actual=@(Get-ChildItem -LiteralPath $out -Force | Select-Object -First 4 | ForEach-Object{
        Require (-not $_.PSIsContainer) 'CTM_OUTPUT_CLASS';$_.Name
    })
    [Array]::Sort($actual,[StringComparer]::Ordinal)
    Require ($actual.Count-eq3 -and [string]::Join('|',[string[]]$actual)-ceq[string]::Join('|',[string[]]$want)) 'CTM_OUTPUT_ROSTER'
    Repeat-Chains $stageChains
}
function CTM-CheckOutputBudget([string]$out,$stageChains){
    Require ($script:hostMode-ceq'CALLER_TOKEN_METADATA' -and
        $script:sourceCustodyMode-ceq'CALLER_TOKEN_METADATA' -and
        $script:ordinal-eq2 -and $script:directCount-eq3 -and $script:held.Count-eq37 -and
        -not $script:unknownDirect -and $script:openKnown -and $script:auxClosed) 'CTM_OUTPUT_BUDGET_SCOPE'
    $roles=@('TOKEN_OBJECT_TRANSPORT','TOKEN_OBJECT_OBSERVE','IMAGE_TOKEN_METADATA')
    $names=@('transport.obj','token-observe.obj','caller-token-metadata.exe')
    $extents=[long[]]::new(3)
    for($i=0;$i-lt3;$i++){
        $held=$script:held[34+$i];$path=[IO.Path]::Combine($out,$names[$i])
        Require ($held.role-ceq$roles[$i] -and $null-ne$held.stream -and
            $held.mark.bytes-is[long] -and $held.mark.bytes-gt0L -and
            [string]::Equals($held.path,$path,[StringComparison]::OrdinalIgnoreCase) -and
            $held.stream.Length-eq$held.mark.bytes) 'CTM_OUTPUT_BUDGET_HOLDER'
        Repeat-Chains $held.parents
        Require (Same-Mark $held.mark (Path-Mark $held.path $false)) 'CTM_OUTPUT_BUDGET_MARK'
        $extents[$i]=$held.mark.bytes
    }
    $budget=CTM-Budget $extents[0] $extents[1] $extents[2]
    Require ($script:firstBytes-eq$budget.first -and $script:hashBytes-le$budget.weighted) 'CTM_OUTPUT_BUDGET_BINDING'
    CTM-OutputRoster $out $stageChains
    return $budget
}
function CTM-BuildAndObserve($sources,$stock,[string]$stage,[string]$out,[string]$scratch,
        [string[]]$stockRoots,[string[]]$libraryRoots,[hashtable]$compiler,[hashtable]$native,
        $stageChains,$chains){
    $profile=V-Profile
    Require ($script:hostMode-ceq'CALLER_TOKEN_METADATA' -and
        $script:sourceCustodyMode-ceq'CALLER_TOKEN_METADATA' -and
        $profile.count-eq3 -and $profile.total-eq45227L -and
        $sources-is[Collections.Generic.Dictionary[string,object]] -and $sources.Count-eq3 -and
        $stock.Count-eq31 -and $script:held.Count-eq34 -and
        $script:directCount-eq0 -and $script:ordinal-eq-1 -and
        $script:vaultStageOwnersKnown -and $script:vaultStaged-eq3 -and
        $script:vaultHttpKnown -and $script:vaultAuxKnown -and $script:openKnown -and
        $script:auxClosed -and $script:localRetired -and $script:eventClose -and
        $stockRoots.Count-eq4 -and $libraryRoots.Count-eq3 -and $script:prewriterAdmitted) 'CTM_BUILD_SCOPE'
    foreach($r in (V-ExactTable)){
        Require ($sources.ContainsKey($r.path) -and $sources[$r.path]-is[pscustomobject] -and
            $null-ne$sources[$r.path].stream -and $sources[$r.path].sha-ceq$r.sha) 'CTM_BUILD_SOURCE_ROLE'
    }
    foreach($secret in @('FLITZ_EVENT_TOKEN','GH_TOKEN','GITHUB_TOKEN')){
        Require (-not $compiler.ContainsKey($secret) -and -not $native.ContainsKey($secret) -and
            $null-eq[Environment]::GetEnvironmentVariable($secret) -and
            -not(Test-Path -LiteralPath ('Env:'+$secret))) 'CTM_BUILD_CREDENTIAL'
    }
    Require ([string]::Equals([IO.Path]::Combine($stage,'out'),$out,[StringComparison]::OrdinalIgnoreCase) -and
        [string]::Equals([IO.Path]::Combine($stage,'scratch'),$scratch,[StringComparison]::OrdinalIgnoreCase)) 'CTM_BUILD_PATHS'
    $projectInclude=[IO.Path]::Combine($stage,'src')
    $spec=@(
        @('TRANSPORT','src/cfapi_standalone_transport.cpp','transport.obj'),
        @('OBSERVE','tests/test_cfapi_caller_token_metadata.cpp','token-observe.obj')
    )
    $objects=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    # This is the second all34 repeat: V-StageSources already did the first.
    CTM-RepeatAll $stageChains $chains
    $script:phase='CALLER_TOKEN_COMPILE'
    foreach($v in $spec){
        $script:ordinal+=1
        Require ($sources.ContainsKey($v[1]) -and $script:ordinal-ge0 -and $script:ordinal-lt2 -and
            $script:ordinal-eq$objects.Count) 'CTM_COMPILE_ROLE'
        $tu=$sources[$v[1]];$obj=[IO.Path]::Combine($out,$v[2])
        Repeat-Chains $stageChains;Require (-not(Test-Path -LiteralPath $obj)) 'CTM_OBJECT_ABSENCE'
        $argv=[Collections.Generic.List[string]]::new()
        foreach($arg in @('/nologo','/c','/std:c++20','/EHsc','/permissive-','/W4','/WX','/MT','/X','/showIncludes','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00')){$argv.Add($arg)}
        foreach($inc in $stockRoots){$argv.Add('/I'+$inc)}
        $argv.Add('/I'+$projectInclude);$argv.Add('/Fo'+$obj);$argv.Add($tu.path)
        $run=CTM-InvokeFixed ($stock['CL'].path) ($argv.ToArray()) $scratch $compiler 120000
        Show-Receipt COMPILE $v[0] $run
        V-CheckIncludes $run $v[1] $sources $stockRoots $stageChains
        $run=$null
        Repeat-Chains $stageChains
        $held=Open-Role ('TOKEN_OBJECT_'+$v[0]) $obj 8388608L
        Check-Object $held;$objects.Add($v[0],$held)
        CTM-RepeatAll $stageChains $chains
    }
    Require ($objects.Count-eq2 -and $script:held.Count-eq36 -and
        $script:directCount-eq2 -and $script:ordinal-eq1) 'CTM_OBJECT_ROSTER'
    $script:phase='CALLER_TOKEN_LINK';$script:ordinal+=1
    Require ($script:ordinal-eq2) 'CTM_LINK_ROLE'
    $exe=[IO.Path]::Combine($out,'caller-token-metadata.exe')
    Repeat-Chains $stageChains;Require (-not(Test-Path -LiteralPath $exe)) 'CTM_IMAGE_ABSENCE'
    $argv=[Collections.Generic.List[string]]::new()
    $objectArgs=@($objects['TRANSPORT'].path,$objects['OBSERVE'].path)
    foreach($arg in (@('/NOLOGO','/MACHINE:X64','/SUBSYSTEM:CONSOLE','/ENTRY:mainCRTStartup','/INCREMENTAL:NO','/DYNAMICBASE','/NXCOMPAT','/MANIFEST:EMBED','/VERBOSE:LIB',
        ('/OUT:'+$exe))+$objectArgs)){$argv.Add($arg)}
    foreach($libRole in @('CLDAPI_LIB','BCRYPT_LIB','ADVAPI32_LIB','LIBCMT','LIBCPMT','LIBVCRUNTIME','OLDNAMES','LIBUCRT','KERNEL32_LIB')){
        Require ($stock.ContainsKey($libRole)) 'CTM_LINK_LIB';$argv.Add($stock[$libRole].path)
    }
    foreach($libRoot in $libraryRoots){$argv.Add('/LIBPATH:'+$libRoot)}
    $run=CTM-InvokeFixed ($stock['LINK'].path) ($argv.ToArray()) $scratch $compiler 120000
    Show-Receipt LINK TOKEN_METADATA $run
    $searches=@($run.stdout -split '\r?\n' | Where-Object {$_-cmatch '^\s*Searching .+\.lib:$'})
    Require ($searches.Count-gt0 -and $searches.Count-le512) 'CTM_LINK_VERBOSE'
    Write-Host ("FLITZ_CALLER_TOKEN_LINK_TRACE searches={0} used_member_rights=UNASSESSED" -f $searches.Count)
    $run=$null;$searches=$null
    Repeat-Chains $stageChains
    $image=Open-Role 'IMAGE_TOKEN_METADATA' $exe 16777216L
    Pe-X64 $image 'EXE'
    CTM-RepeatAll $stageChains $chains
    $budgetResult=@(CTM-CheckOutputBudget $out $stageChains)
    Require ($budgetResult.Count-eq1 -and $budgetResult[0]-is[pscustomobject]) 'CTM_OUTPUT_BUDGET_RESULT'
    $budget=$budgetResult[0];$budgetResult=$null
    Require ($script:held.Count-eq37 -and $script:directCount-eq3 -and $script:ordinal-eq2 -and
        -not $script:unknownDirect) 'CTM_IMAGE_ROSTER'
    $script:phase='CALLER_TOKEN_OBSERVE';$script:ordinal+=1
    $run=CTM-InvokeFixed $image.path ([string[]]@()) $scratch $native 180000
    $receiptResult=@(CTM-Receipt $run)
    $run=$null
    Require ($receiptResult.Count-eq1 -and $receiptResult[0]-is[pscustomobject]) 'CTM_RECEIPT_RESULT'
    $receipt=$receiptResult[0];$receiptResult=$null
    if($receipt.state-ceq'HOLD'){
        # Typed terminal known direct receipt, no successor, no raw source output.
        return [pscustomobject]@{receipt=$receipt;budget=$budget;success=$false}
    }
    Require ($receipt.state-ceq'OBSERVED' -and $receipt.code-eq0 -and
        $receipt.aliasAuthority-ceq'NO' -and $script:ordinal-eq3 -and
        $script:directCount-eq4 -and -not $script:unknownDirect) 'CTM_NATIVE_RESULT'
    CTM-RepeatAll $stageChains $chains
    CTM-OutputRoster $out $stageChains
    return [pscustomobject]@{receipt=$receipt;budget=$budget;success=$true}
}

# Fixed source-only trace and exact structural table vectors; no file/child/GET.
function CTM-TraceKat{
    V-Need ($script:sourceCustodyMode-ceq'CALLER_TOKEN_METADATA' -and
        $script:hostMode-ceq'CALLER_TOKEN_METADATA') 'CTM_TRACE_MODE'
    $roles=V-ExactTable
    V-Need ($roles.Length-eq3 -and (V-Profile).total-eq45227L) 'CTM_TRACE_TABLE'
    $fake=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach($r in $roles){$fake.Add($r.path,[pscustomobject]@{path=('X:\stage\'+$r.path.Replace('/','\'))})}
    $roots=@('X:\stock\vc','X:\stock\ucrt','X:\stock\shared','X:\stock\um')
    $transport='src/cfapi_standalone_transport.cpp'
    $observe='tests/test_cfapi_caller_token_metadata.cpp'
    $nl=[string][char]10
    $t=@('cfapi_standalone_transport.cpp',
        'Note: including file: X:\stage\src\cfapi_standalone_transport.hpp',
        'Note: including file:  X:\stock\um\windows.h') -join $nl
    $o=$t.Replace('cfapi_standalone_transport.cpp','test_cfapi_caller_token_metadata.cpp').Replace('X:\stage\src\','X:\stage\src/').Replace('X:\stock\um\windows.h','X:\stock\um/windows.h')
    $a=V-Trace $t $transport $fake $roots
    $b=V-Trace $o $observe $fake $roots
    V-Need ($a.project-eq1 -and $a.stock-eq1 -and $b.project-eq1 -and $b.stock-eq1) 'CTM_TRACE_POSITIVE'
    $bad=@(
      [pscustomobject]@{text=$t.Replace('X:\stage\src\','X:\foreign\src\');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
      [pscustomobject]@{text=$t.Replace('X:\stage\src\','X:\stage\src\..\src\');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
      [pscustomobject]@{text=$t.Replace('file: X:\stage','file:   X:\stage');tu=$transport;roots=$roots;reason='V_TRACE_DEPTH'},
      [pscustomobject]@{text=$t.Replace('cfapi_standalone_transport.hpp','foreign.hpp');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
      [pscustomobject]@{text=($t+$nl+'Note: including file: X:\stage\src\cfapi_standalone_transport.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
      [pscustomobject]@{text=('cfapi_standalone_transport.cpp'+$nl+'Note: including file: X:\stock\um\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=$t.Replace('X:\stock\um\windows.h','X:\stock\um-other\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
      [pscustomobject]@{text=$t.Replace('X:\stock\um\windows.h','X:\stock\um\..\um\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_STOCK_SUFFIX'},
      [pscustomobject]@{text=$t;tu=$transport;roots=@($roots[0],$roots[0],$roots[2],$roots[3]);reason='V_TRACE_STOCK_ALIAS'},
      [pscustomobject]@{text=$t;tu=$transport;roots=@($roots[0],$roots[1],$roots[2],'X:\stage\src');reason='V_TRACE_STOCK_ALIAS'},
      [pscustomobject]@{text=($t+$nl+'cfapi_standalone_transport.cpp');tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=$t.Replace('cfapi_standalone_transport.hpp','cfapi_standalone_transport.cpp');tu=$transport;roots=$roots;reason='V_TRACE_PROJECT_KIND'},
      [pscustomobject]@{text=$t;tu='src/foreign.cpp';roots=$roots;reason='V_TRACE_SCOPE'},
      [pscustomobject]@{text=($t+$nl+'warning C4244: unknown');tu=$transport;roots=$roots;reason='V_TRACE_GRAMMAR'},
      [pscustomobject]@{text=$o.Replace('test_cfapi_caller_token_metadata.cpp','foreign.cpp');tu=$observe;roots=$roots;reason='V_TRACE_GRAMMAR'}
    )
    $refused=0
    foreach($case in $bad){
        $okay=$false
        try{$null=V-Trace $case.text $case.tu $fake $case.roots}catch{
            if($_.Exception.Message-cne$case.reason){throw}
            $okay=$true
        }
        V-Need $okay 'CTM_TRACE_REFUSED'
        $refused+=1
    }
    V-Need ($refused-eq15) 'CTM_TRACE_TOTAL'
    $text=(V-Profile).text
    $tableCases=@(
        [pscustomobject]@{text=$text.TrimEnd([char]10);reason='V_TABLE_LINES'},
        [pscustomobject]@{text=$text.Replace('src/cfapi_standalone_transport.hpp','src/foreign.hpp');reason='V_TABLE_ROLE'},
        [pscustomobject]@{text=$text.Replace('|CXX|1','|CXX|0');reason='V_TABLE_ROLE'},
        [pscustomobject]@{text=$text.Replace('|CXX|0','|HEADER|-');reason='V_TABLE_ROLE'},
        [pscustomobject]@{text=$text.Replace('|CXX|1','|CXX|2');reason='V_TABLE_ROW'},
        [pscustomobject]@{text=$text.Replace($roles[1].sha,$roles[0].sha);reason='V_TABLE_IDENTITY'},
        [pscustomobject]@{text=$text.Replace($roles[2].git,('0'*40));reason='V_TABLE_IDENTITY'},
        [pscustomobject]@{text=$text.Replace('|21229|','|21228|');reason='V_TABLE_TOTAL'}
    )
    $tableRefused=0
    foreach($case in $tableCases){
        $okay=$false
        try{$null=V-ParseTable $case.text}catch{
            if($_.Exception.Message-cne$case.reason){throw};$okay=$true
        }
        V-Need $okay 'CTM_TABLE_REFUSED';$tableRefused+=1
    }
    V-Need ($tableRefused-eq8) 'CTM_TABLE_KAT_TOTAL'
    return 'FLITZ_CALLER_TOKEN_TRACE_KAT positive=2 refused=15 table_refused=8 project_edges=2 stock_lexical=2 raw=0'
}

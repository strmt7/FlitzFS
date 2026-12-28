# Original dedicated caller-token native direct owner derivative.
# Functions only. No process or stock acquisition on import.
# Exact old Invoke-Fixed direct custody preserved; fixed role roster narrowed.
function CTM-InvokeFixed([string]$exe,[string[]]$arguments,[string]$cwd,[hashtable]$variables,[int]$milliseconds){
    # Dedicated closed token diagnostic profile. The parent owns exact compile/link vectors.
    Require ($script:hostMode-ceq'CALLER_TOKEN_METADATA') 'CTM_DIRECT_PROFILE'
    $roleOrder=@('CL','CL','LINK','IMAGE_TOKEN_METADATA')
    Require (-not $script:unknownDirect -and $script:ordinal-eq$script:directCount -and
             $script:directCount-ge0 -and $script:directCount-lt$roleOrder.Count -and
             $script:buildWatch.ElapsedMilliseconds-lt900000) 'DIRECT_SCOPE'
    $expectedRole=$roleOrder[$script:directCount]
    $expectedMs=if($expectedRole-cin@('CL','LINK')){120000}else{180000}
    if($expectedRole-ceq'IMAGE_TOKEN_METADATA'){
        Require ($script:ordinal-eq3 -and $null-ne$arguments -and $arguments.Count-eq0) 'CTM_DIRECT_IMAGE_ARGS'
    }
    $r=@($script:held | Where-Object {$_.role-ceq$expectedRole})
    Require ($milliseconds-eq$expectedMs -and $r.Count-eq1 -and $null-ne$r[0].stream -and
             [string]::Equals($exe,$r[0].path,[StringComparison]::OrdinalIgnoreCase)) 'DIRECT_FIXED_ROLE'
    Repeat-Chains $r[0].parents
    Require (Same-Mark $r[0].mark (Path-Mark $r[0].path $false)) 'DIRECT_FIXED_MARK'
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$exe;$start.WorkingDirectory=$cwd;$start.UseShellExecute=$false
    $start.RedirectStandardOutput=$true;$start.RedirectStandardError=$true;$start.CreateNoWindow=$true
    $start.Environment.Clear()
    foreach($k in $variables.Keys){$start.Environment[$k]=[string]$variables[$k]}
    foreach($arg in $arguments){$start.ArgumentList.Add($arg)}
    $p=[Diagnostics.Process]::new();$p.StartInfo=$start
    $script:unknownDirect=$true;$script:directCount++
    $watch=[Diagnostics.Stopwatch]::StartNew()
    Require ($p.Start()) 'DIRECT_START'
    $out=[byte[]]::new(1048577);$err=[byte[]]::new(65537)
    # The property getters select synchronous ownership in Process. Retain the
    # actual reader owners once; BaseStream is borrowed and never disposed here.
    $stdoutReader=$p.StandardOutput;$stderrReader=$p.StandardError
    Require ($null-ne$stdoutReader -and $null-ne$stderrReader -and
             -not [object]::ReferenceEquals($stdoutReader,$stderrReader)) 'DIRECT_READER_OWNERS'
    $states=@(
      [pscustomobject]@{stream=$stdoutReader.BaseStream;buffer=$out;limit=1048576;used=0;eof=$false;task=$null},
      [pscustomobject]@{stream=$stderrReader.BaseStream;buffer=$err;limit=65536;used=0;eof=$false;task=$null}
    )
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
        Require ($watch.ElapsedMilliseconds -lt $milliseconds -and $script:buildWatch.ElapsedMilliseconds-lt900000) 'DIRECT_DEADLINE'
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
        $globalMs=$script:buildWatch.ElapsedMilliseconds;$globalGood=$globalMs-lt900000
        if($globalGood){
            $wait0Called=$true;$wait0Good=$p.WaitForExit(0);$waitGood=$wait0Good
            if(-not $wait0Good){
                $preWaitLocal=$watch.ElapsedMilliseconds;$preWaitGlobal=$script:buildWatch.ElapsedMilliseconds
                $remaining=[Math]::Min([long]$milliseconds-$preWaitLocal,900000L-$preWaitGlobal)
                $bounded=[Math]::Min(250L,$remaining-1L)
                if($bounded-gt0){
                    $waitBound=[int]$bounded;$waitCalled=$true;$waitGood=$p.WaitForExit($waitBound)
                }
            }
        }
    }
    $postLocal=$watch.ElapsedMilliseconds;$postGlobal=$script:buildWatch.ElapsedMilliseconds
    $postGood=$postLocal-lt$milliseconds -and $postGlobal-lt900000
    $retireGood=$localGood -and $globalGood -and $waitGood -and $postGood
    if($waitCalled -or -not $retireGood){
        Write-Host ("CFAPI_STANDALONE_DIRECT_RETIRE_SIGNAL ordinal={0} local_ms={1} aggregate_ms={2} wait0_called={3} wait0_signaled={4} pre_wait_local_ms={5} pre_wait_aggregate_ms={6} wait_ms={7} wait_called={8} bounded_wait_signaled={9} post_local_ms={10} post_aggregate_ms={11} post_within={12} retire_gate={13} stdout_eof=1 stderr_eof=1 has_exited_observed=1" -f
            $script:ordinal,$localMs,$globalMs,[int]$wait0Called,[int]$wait0Good,$preWaitLocal,$preWaitGlobal,$waitBound,[int]$waitCalled,[int]($waitCalled -and $waitGood),$postLocal,$postGlobal,[int]$postGood,[int]$retireGood)
    }
    # Never close a reader with an unknown outstanding read/child. Conversely,
    # after dual EOF and the original process signal, attempt every known owner
    # once even if output decoding or a deadline would subsequently refuse it.
    $naturalKnown=$localGood -and $globalGood -and $waitGood
    Require ($naturalKnown) 'DIRECT_RETIRE'
    $exitKnown=$false;$stdoutClosed=$false;$stderrClosed=$false;$processClosed=$false
    $exitCode=-1
    try{
        $exitCode=$p.ExitCode;$exitKnown=$true
    }catch{
        $exitKnown=$false
    }finally{
        try{
            $stdoutReader.Dispose();$stdoutClosed=$true
        }catch{
            $stdoutClosed=$false
        }finally{
            try{
                $stderrReader.Dispose();$stderrClosed=$true
            }catch{
                $stderrClosed=$false
            }finally{
                try{
                    $p.Dispose();$processClosed=$true
                }catch{
                    $processClosed=$false
                }
            }
        }
    }
    $knownClose=$exitKnown -and $stdoutClosed -and $stderrClosed -and $processClosed
    if($knownClose){$script:unknownDirect=$false}
    $ownerLocal=$watch.ElapsedMilliseconds;$ownerGlobal=$script:buildWatch.ElapsedMilliseconds
    $ownerWithin=$ownerLocal-lt$milliseconds -and $ownerGlobal-lt900000
    Write-Host ("CFAPI_STANDALONE_DIRECT_OWNER_RETIRE ordinal={0} natural_signal=1 stdout_eof=1 stderr_eof=1 exit_known={1} stdout_reader_closed={2} stderr_reader_closed={3} process_closed={4} known_close={5} local_ms={6} aggregate_ms={7} within={8}" -f
        $script:ordinal,[int]$exitKnown,[int]$stdoutClosed,[int]$stderrClosed,[int]$processClosed,[int]$knownClose,$ownerLocal,$ownerGlobal,[int]$ownerWithin)
    Require ($knownClose) 'DIRECT_OWNER_RETIRE'
    # A natural signal and known owner closure do not waive either deadline.
    Require ($retireGood -and $ownerWithin) 'DIRECT_RETIRE'
    $result=[pscustomobject]@{
        code=$exitCode;stdout=$script:utf8.GetString($out,0,$states[0].used);stderr=$script:utf8.GetString($err,0,$states[1].used)
        outBytes=$states[0].used;errBytes=$states[1].used
        naturalKnown=$true;dualEof=$true;stdoutReaderClosed=$true;stderrReaderClosed=$true;processClosed=$true;knownClose=$true
    }
    Require ($script:directBytes -le (67108864L-$result.outBytes-$result.errBytes)) 'DIRECT_AGGREGATE'
    $script:directBytes+=$result.outBytes+$result.errBytes
    return $result
}
# Original exact source-only held-file hash budget. This is not a benchmark,
# whole-process heap limit, loader closure or aggregate external-I/O claim.
function CTM-Budget($object0,$object1,$image){
    Require ($object0-is[long] -and $object1-is[long] -and $image-is[long]) 'CTM_BUDGET_TYPE'
    Require ($object0-ge1L -and $object0-le8388608L -and
        $object1-ge1L -and $object1-le8388608L -and
        $image-ge1L -and $image-le16777216L) 'CTM_BUDGET_OUTPUT'
    $first=135523628L+$object0+$object1+$image
    $weighted=1279596265L+6L*$object0+5L*$object1+4L*$image
    Require ($first-le268435456L -and $weighted-le2147483648L) 'CTM_BUDGET_CAP'
    return [pscustomobject]@{first=$first;weighted=$weighted;hashes=324;held=37;direct=4;compile=2;link=1;native=1}
}
function CTM-PrewriterBudget{
    $q=CTM-Budget 8388608L 8388608L 16777216L
    Require ($q.first-eq169078060L -and $q.weighted-eq1438979817L -and
        $q.hashes-eq324 -and $q.held-eq37 -and $q.direct-eq4) 'CTM_BUDGET_PREWRITER'
    return $q
}
function CTM-BudgetKat{
    $q=CTM-PrewriterBudget
    Require ($q.first-eq169078060L -and $q.weighted-eq1438979817L) 'CTM_BUDGET_KAT_MAX'
    $small=CTM-Budget 1L 1L 1L
    Require ($small.first-eq135523631L -and $small.weighted-eq1279596280L) 'CTM_BUDGET_KAT_MIN'
    $middle=CTM-Budget 100L 200L 300L
    Require ($middle.first-eq135524228L -and $middle.weighted-eq1279599065L) 'CTM_BUDGET_KAT_MIDDLE'
    $invalid=@(
        @(0L,1L,1L),@(1L,0L,1L),@(1L,1L,0L),@(-1L,1L,1L),
        @(8388609L,1L,1L),@(1L,8388609L,1L),@(1L,1L,16777217L),
        @(1,1L,1L),@('1',1L,1L),@(1L,$true,1L)
    )
    $refused=0
    foreach($row in $invalid){
        try{
            $null=CTM-Budget $row[0] $row[1] $row[2]
        }catch{
            Require ($_.Exception.Message-cin@('CTM_BUDGET_TYPE','CTM_BUDGET_OUTPUT')) 'CTM_BUDGET_KAT_CLASS'
            $refused+=1;continue
        }
        throw 'CTM_BUDGET_KAT_ADMITTED'
    }
    Require ($refused-eq10) 'CTM_BUDGET_KAT_TOTAL'
    return 'FLITZ_CFAPI_CALLER_TOKEN_BUDGET_PURE_R0 state=PASS positive=3 refused=10 hashes=324 direct=4 held=37 process=NO native=NO'
}

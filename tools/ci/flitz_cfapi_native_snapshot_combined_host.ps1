# Original fixed dedicated snapshot-combined host extension.
# Load the exact tracked generic host first for unchanged stock/PE/known
# outer closure primitives; its Invoke-Fixed cannot admit this new mode.
# This source defines functions only, no process or host action on import.
function SJC-ArgShape([string]$profile,[int]$ordinal,$arguments){
    if($profile-cne'SNAPSHOT_COMBINED' -or $ordinal-lt8 -or $ordinal-gt17 -or
       $arguments-isnot[string[]]){return $false}
    $switches=@('--produce','--current','--prior-reviewed','--hold-anchor',
        '--preflight','--produce-journal','--retained-current','--reviewed-prior',
        '--reviewed-tail','--retained-current')
    $extent=if($ordinal-in@(8,12)){1}elseif($ordinal-le13){7}else{22}
    if($arguments.Length-ne$extent -or $arguments[0]-cne$switches[$ordinal-8]){return $false}
    if($extent-eq1){return $true}
    $widths=if($extent-eq7){@(16,32,32,32,64,64)}
        else{@(16,32,32,32,64,64,16,32,32,32,32,32,16,32,32,64,64,64,64,64,16)}
    if($widths.Count-ne($extent-1)){return $false}
    for($i=0;$i-lt$widths.Count;$i++){
        $field=$arguments[$i+1];$width=$widths[$i]
        if($null-eq$field -or $field.Length-ne$width -or
           $field-cnotmatch ('\A[0-9a-f]{'+$width+'}\z') -or
           $field-ceq('0'*$width)){return $false}
    }
    if($arguments[2]-ceq$arguments[3] -or $arguments[2]-ceq$arguments[4] -or
       $arguments[3]-ceq$arguments[4] -or $arguments[5]-ceq$arguments[6]){return $false}
    if($extent-eq7){return $true}
    if($arguments[7]-cne$arguments[1] -or $arguments[14]-ceq$arguments[15] -or
       $arguments[16]-ceq$arguments[17] -or $arguments[16]-ceq$arguments[18] -or
       $arguments[17]-ceq$arguments[18] -or $arguments[19]-cne$arguments[5] -or
       $arguments[20]-cne$arguments[6] -or $arguments[21]-cne'0000000000000002'){return $false}
    $ids=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach($slot in @(2,3,4,8,9,10,11)){
        if(-not$ids.Add($arguments[$slot])){return $false}
    }
    # Shape only; the fixed phase driver separately joins exact retained
    # authority strings/independent arrays and the deliberate final clone.
    return $true
}
function SJC-KatArgs([int]$ordinal){
    $prior=[string[]]@( ('a'*16),('b'*32),('c'*32),('d'*32),('e'*64),('f'*64) )
    $journal=[string[]]@( ('a'*16),('e'*32),('f'*32),('1'*32),('2'*32),
        ('3'*32),('4'*16),('5'*32),('6'*32),('7'*64),('8'*64),('9'*64),
        $prior[4],$prior[5],'0000000000000002' )
    $switches=@('--produce','--current','--prior-reviewed','--hold-anchor',
        '--preflight','--produce-journal','--retained-current','--reviewed-prior',
        '--reviewed-tail','--retained-current')
    Require ($ordinal-ge8 -and $ordinal-le17) 'SJC_ARG_KAT_ORDINAL'
    $extent=if($ordinal-in@(8,12)){1}elseif($ordinal-le13){7}else{22}
    $result=[string[]]::new($extent);$result[0]=$switches[$ordinal-8]
    if($extent-ge7){[Array]::Copy($prior,0,$result,1,6)}
    if($extent-eq22){[Array]::Copy($journal,0,$result,7,15)}
    return ,$result
}
function Test-SJC-ArgShape{
    $positive=0;$refused=0
    for($ordinal=8;$ordinal-le17;$ordinal++){
        $good=SJC-KatArgs $ordinal
        Require (SJC-ArgShape 'SNAPSHOT_COMBINED' $ordinal $good) 'SJC_ARG_KAT_POSITIVE';$positive++
        Require (-not(SJC-ArgShape 'snapshot_combined' $ordinal $good)) 'SJC_ARG_KAT_REFUSED';$refused++
        $bad=[string[]]$good.Clone();$bad[0]=$bad[0].ToUpperInvariant()
        Require (-not(SJC-ArgShape 'SNAPSHOT_COMBINED' $ordinal $bad)) 'SJC_ARG_KAT_REFUSED';$refused++
        $short=[string[]]::new($good.Length-1)
        if($short.Length-gt0){[Array]::Copy($good,0,$short,0,$short.Length)}
        Require (-not(SJC-ArgShape 'SNAPSHOT_COMBINED' $ordinal $short)) 'SJC_ARG_KAT_REFUSED';$refused++
        $extra=[string[]]::new($good.Length+1);[Array]::Copy($good,0,$extra,0,$good.Length);$extra[$good.Length]='x'
        Require (-not(SJC-ArgShape 'SNAPSHOT_COMBINED' $ordinal $extra)) 'SJC_ARG_KAT_REFUSED';$refused++
    }
    foreach($ordinal in @(9,14)){
        $good=SJC-KatArgs $ordinal
        for($slot=1;$slot-lt$good.Length;$slot++){
            foreach($change in @('SHORT','UPPER','LF','ZERO')){
                $bad=[string[]]$good.Clone();$field=$bad[$slot]
                if($change-ceq'SHORT'){$bad[$slot]=$field.Substring(1)}
                elseif($change-ceq'UPPER'){$bad[$slot]='A'+$field.Substring(1)}
                elseif($change-ceq'LF'){$bad[$slot]=$field.Substring(1)+[char]10}
                else{$bad[$slot]='0'*$field.Length}
                Require (-not(SJC-ArgShape 'SNAPSHOT_COMBINED' $ordinal $bad)) 'SJC_ARG_KAT_REFUSED';$refused++
            }
        }
    }
    $good=SJC-KatArgs 14
    foreach($pair in @(@(2,3),@(2,4),@(3,4),@(5,6),@(7,8),@(8,2),
        @(8,9),@(14,15),@(16,17),@(19,16),@(21,13))){
        $bad=[string[]]$good.Clone()
        if($pair[0]-eq7){$bad[7]='b'*16}
        else{$bad[$pair[0]]=$good[$pair[1]]}
        Require (-not(SJC-ArgShape 'SNAPSHOT_COMBINED' 14 $bad)) 'SJC_ARG_KAT_REFUSED';$refused++
    }
    Require (-not(SJC-ArgShape 'SNAPSHOT_COMBINED' 14 $null)) 'SJC_ARG_KAT_REFUSED';$refused++
    $objectArgs=[object[]]::new($good.Length);[Array]::Copy($good,0,$objectArgs,0,$good.Length)
    Require (-not(SJC-ArgShape 'SNAPSHOT_COMBINED' 14 $objectArgs)) 'SJC_ARG_KAT_REFUSED';$refused++
    foreach($ordinal in @(7,18)){
        Require (-not(SJC-ArgShape 'SNAPSHOT_COMBINED' $ordinal $good)) 'SJC_ARG_KAT_REFUSED';$refused++
    }
    Require ($positive-eq10 -and $refused-eq163) 'SJC_ARG_KAT_TOTAL'
    Write-Host 'FLITZ_SNAPSHOT_COMBINED_ARG_KAT positive=10 refused=163 raw=0 child=0'
}
function Invoke-SnapshotFixed([string]$exe,[string[]]$arguments,[string]$cwd,[hashtable]$variables,[int]$milliseconds){
    Require ($script:hostMode-ceq'SNAPSHOT_COMBINED' -and
             $script:sourceCustodyMode-ceq'SNAPSHOT_COMBINED') 'DIRECT_PROFILE'
    $roleOrder=@('CL','CL','CL','CL','CL','LINK','LINK','LINK',
        'IMAGE_SNAPSHOT_PERSIST','IMAGE_SNAPSHOT_PERSIST','IMAGE_SNAPSHOT_PERSIST','IMAGE_SNAPSHOT_PERSIST',
        'IMAGE_SNAPSHOT_OBSERVER','IMAGE_SNAPSHOT_JOURNAL','IMAGE_SNAPSHOT_OBSERVER',
        'IMAGE_SNAPSHOT_OBSERVER','IMAGE_SNAPSHOT_OBSERVER','IMAGE_SNAPSHOT_OBSERVER')
    Require (-not $script:unknownDirect -and $script:ordinal-eq$script:directCount -and
             $script:directCount-ge0 -and $script:directCount-lt$roleOrder.Count -and
             $script:buildWatch.ElapsedMilliseconds-lt900000) 'DIRECT_SCOPE'
    $expectedRole=$roleOrder[$script:directCount]
    $expectedMs=if($expectedRole-cin@('CL','LINK')){120000}else{180000}
    if($expectedRole-cin@('IMAGE_SNAPSHOT_PERSIST','IMAGE_SNAPSHOT_JOURNAL','IMAGE_SNAPSHOT_OBSERVER')){
        Require (SJC-ArgShape $script:hostMode $script:ordinal $arguments) 'DIRECT_FIXED_IMAGE_ARGS'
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

# Original fixed CFAPI native host continuation. Source only.
# An independently reviewed fixed event/bootstrap actor holds the exact stock
# shell and supplies all private state/functions before this source is loaded.
# The REST token is not accepted by this continuation or by any child.
# This file defines functions only; it performs no direct or stock action on load.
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
function Archive-Magic($r){
    Require ($r.mark.bytes -ge 8 -and (Same-Mark $r.mark (Path-Mark $r.path $false))) 'ARCHIVE_EXTENT'
    $r.stream.Position=0;$b=[byte[]]::new(8);$r.stream.ReadExactly($b,0,8)
    Require ([Convert]::ToHexString($b) -ceq '213C617263683E0A') 'ARCHIVE_MAGIC'
}
# Closed continuation image arguments only. The caller separately proves each
# prior synthetic phase receipt and owns the private authority token. This
# predicate never authenticates the argument content, invokes a child or logs it.
function Fixed-ContinuationImageArgs([string]$profile,[int]$ordinal,[string[]]$arguments){
    if($null-eq$arguments){return $false}
    if($profile-ceq'WRITEBACK_METADATA'){
        return ($ordinal-eq3 -and $arguments.Count-eq0)
    }
    if($profile-ceq'COLD'){
        if($ordinal-eq4){
            return ($arguments.Count-eq1 -and $arguments[0]-ceq'--produce')
        }
        if($ordinal-ne5 -or $arguments.Count-ne6 -or $arguments[0]-cne'--cold-known'){return $false}
        $widths=@(16,32,32,32,64)
        for($i=1;$i-le5;$i++){
            $value=$arguments[$i]
            if($null-eq$value -or $value.Length-ne$widths[$i-1] -or
               -not [regex]::IsMatch($value,'\A[0-9a-f]+\z')){return $false}
        }
        return $true
    }
    if($profile-ceq'PERSIST'){
        if($ordinal-eq4){return ($arguments.Count-eq1 -and $arguments[0]-ceq'--produce')}
        if($ordinal-lt5 -or $ordinal-gt7 -or $arguments.Count-ne7){return $false}
        $phases=@('--current','--prior-reviewed','--hold-anchor')
        if($arguments[0]-cne$phases[$ordinal-5]){return $false}
        $widths=@(16,32,32,32,64,64)
        for($i=1;$i-le6;$i++){
            $value=$arguments[$i]
            if($null-eq$value -or $value.Length-ne$widths[$i-1] -or
                -not [regex]::IsMatch($value,'\A[0-9a-f]+\z')){return $false}
        }
        return $true
    }
    if($profile-cne'INGEST'){return $false}
    if($ordinal-eq4){
        return ($arguments.Count-eq1 -and $arguments[0]-ceq'--prepare')
    }
    if($ordinal-lt5 -or $ordinal-gt8 -or $arguments.Count-ne2){return $false}
    $phases=@('--ordinary-write','--convert','--ordinary-read','--finish')
    if($arguments[0]-cne$phases[$ordinal-5]){return $false}
    $value=$arguments[1]
    return ($null-ne$value -and $value.Length-eq362 -and
            [regex]::IsMatch($value,'\AFLITZING1[1-4][0-9a-f]{352}\z') -and
            $value.Substring(9,1)-ceq[string]($ordinal-4))
}
# Fixed synthetic controls; invoked explicitly by a new continuation bootstrap.
# No source acquisition, process invocation, authority read or raw token output.
function Test-FixedContinuationImageArgs {
    $cold=@('--cold-known',('a'*16),('b'*32),('c'*32),('d'*32),('e'*64))
    $phases=@('--ordinary-write','--convert','--ordinary-read','--finish')
    $positive=0;$refused=0
    Require (Fixed-ContinuationImageArgs 'COLD' 4 @('--produce')) 'DIRECT_ARGS_KAT'
    $positive++
    Require (Fixed-ContinuationImageArgs 'COLD' 5 $cold) 'DIRECT_ARGS_KAT'
    $positive++
    Require (Fixed-ContinuationImageArgs 'INGEST' 4 @('--prepare')) 'DIRECT_ARGS_KAT'
    $positive++
    for($i=0;$i-lt4;$i++){
        $dummy='FLITZING1'+[string]($i+1)+('a'*352)
        Require (Fixed-ContinuationImageArgs 'INGEST' ($i+5) @($phases[$i],$dummy)) 'DIRECT_ARGS_KAT'
        $positive++
    }
    Require (Fixed-ContinuationImageArgs 'WRITEBACK_METADATA' 3 @()) 'DIRECT_ARGS_KAT'
    $positive++
    $rejects=@(
        [pscustomobject]@{profile='WRITEBACK_METADATA';ordinal=2;arguments=@()},
        [pscustomobject]@{profile='WRITEBACK_METADATA';ordinal=4;arguments=@()},
        [pscustomobject]@{profile='WRITEBACK_METADATA';ordinal=3;arguments=@('--produce')},
        [pscustomobject]@{profile='WRITEBACK_METADATA';ordinal=3;arguments=@('')},
        [pscustomobject]@{profile='WRITEBACK_METADATA';ordinal=3;arguments=$null},
        [pscustomobject]@{profile='writeback_metadata';ordinal=3;arguments=@()},
        [pscustomobject]@{profile='COLD';ordinal=3;arguments=@('--produce')},
        [pscustomobject]@{profile='COLD';ordinal=4;arguments=@('--Produce')},
        [pscustomobject]@{profile='COLD';ordinal=4;arguments=@('--produce','extra')},
        [pscustomobject]@{profile='COLD';ordinal=4;arguments=@()},
        [pscustomobject]@{profile='COLD';ordinal=5;arguments=@('--produce')},
        [pscustomobject]@{profile='COLD';ordinal=6;arguments=$cold},
        [pscustomobject]@{profile='cold';ordinal=5;arguments=$cold},
        [pscustomobject]@{profile='VAULT';ordinal=5;arguments=$cold},
        [pscustomobject]@{profile='INGEST';ordinal=4;arguments=@('--Produce')},
        [pscustomobject]@{profile='INGEST';ordinal=4;arguments=@('--prepare','extra')},
        [pscustomobject]@{profile='INGEST';ordinal=3;arguments=@('--prepare')},
        [pscustomobject]@{profile='INGEST';ordinal=9;arguments=@('--finish',('FLITZING14'+('a'*352)))},
        [pscustomobject]@{profile='INGEST';ordinal=5;arguments=@('--ordinary-write')},
        [pscustomobject]@{profile='INGEST';ordinal=5;arguments=@('--ordinary-write',('FLITZING11'+('a'*351)))},
        [pscustomobject]@{profile='INGEST';ordinal=5;arguments=@('--ordinary-write',('FLITZING11'+('a'*353)))},
        [pscustomobject]@{profile='INGEST';ordinal=5;arguments=@('--ordinary-write',('FLITZING11'+('A'*352)))},
        [pscustomobject]@{profile='INGEST';ordinal=5;arguments=@('--ordinary-write',('flitzing11'+('a'*352)))},
        [pscustomobject]@{profile='INGEST';ordinal=5;arguments=@('--ordinary-write',('FLITZING11'+('a'*351)+([string][char]10)))}
    )
    foreach($row in $rejects){
        Require (-not (Fixed-ContinuationImageArgs $row.profile $row.ordinal $row.arguments)) 'DIRECT_ARGS_KAT'
        $refused++
    }
    for($i=1;$i-le5;$i++){
        [string[]]$changed=$cold.Clone()
        $changed[$i]=$changed[$i].Substring(1)
        Require (-not (Fixed-ContinuationImageArgs 'COLD' 5 $changed)) 'DIRECT_ARGS_KAT'
        $refused++
        [string[]]$changed=$cold.Clone()
        $changed[$i]='A'+$changed[$i].Substring(1)
        Require (-not (Fixed-ContinuationImageArgs 'COLD' 5 $changed)) 'DIRECT_ARGS_KAT'
        $refused++
    }
    for($i=0;$i-lt4;$i++){
        for($j=0;$j-lt4;$j++){
            if($i-eq$j){continue}
            $dummy='FLITZING1'+[string]($j+1)+('a'*352)
            Require (-not (Fixed-ContinuationImageArgs 'INGEST' ($i+5) @($phases[$i],$dummy))) 'DIRECT_ARGS_KAT'
            $refused++
            $dummy='FLITZING1'+[string]($i+1)+('a'*352)
            Require (-not (Fixed-ContinuationImageArgs 'INGEST' ($i+5) @($phases[$j],$dummy))) 'DIRECT_ARGS_KAT'
            $refused++
        }
    }
    # Exact additional PERSIST four-phase argument grammar only. The caller
    # independently admits the private relay values; no raw authority output.
    $persist=@('--current',('a'*16),('b'*32),('c'*32),('d'*32),('e'*64),('f'*64))
    $persistPhases=@('--current','--prior-reviewed','--hold-anchor')
    Require (Fixed-ContinuationImageArgs 'PERSIST' 4 @('--produce')) 'DIRECT_ARGS_KAT'
    $positive++
    for($i=0;$i-lt3;$i++){
        [string[]]$candidate=$persist.Clone();$candidate[0]=$persistPhases[$i]
        Require (Fixed-ContinuationImageArgs 'PERSIST' ($i+5) $candidate) 'DIRECT_ARGS_KAT'
        $positive++
    }
    $persistRejects=@(
        [pscustomobject]@{profile='PERSIST';ordinal=3;arguments=@('--produce')},
        [pscustomobject]@{profile='PERSIST';ordinal=4;arguments=@('--Produce')},
        [pscustomobject]@{profile='PERSIST';ordinal=4;arguments=@('--produce','extra')},
        [pscustomobject]@{profile='PERSIST';ordinal=4;arguments=@()},
        [pscustomobject]@{profile='PERSIST';ordinal=5;arguments=@('--produce')},
        [pscustomobject]@{profile='PERSIST';ordinal=8;arguments=$persist},
        [pscustomobject]@{profile='persist';ordinal=5;arguments=$persist},
        [pscustomobject]@{profile='PERSIST';ordinal=5;arguments=(@('--Current')+@($persist[1..6]))},
        [pscustomobject]@{profile='PERSIST';ordinal=5;arguments=@($persist[0..5])},
        [pscustomobject]@{profile='PERSIST';ordinal=5;arguments=(@($persist)+@('extra'))}
    )
    foreach($row in $persistRejects){
        Require (-not (Fixed-ContinuationImageArgs $row.profile $row.ordinal $row.arguments)) 'DIRECT_ARGS_KAT'
        $refused++
    }
    for($i=1;$i-le6;$i++){
        [string[]]$changed=$persist.Clone();$changed[$i]=$changed[$i].Substring(1)
        Require (-not (Fixed-ContinuationImageArgs 'PERSIST' 5 $changed)) 'DIRECT_ARGS_KAT'
        $refused++
        [string[]]$changed=$persist.Clone();$changed[$i]='A'+$changed[$i].Substring(1)
        Require (-not (Fixed-ContinuationImageArgs 'PERSIST' 5 $changed)) 'DIRECT_ARGS_KAT'
        $refused++
    }
    for($i=0;$i-lt3;$i++){
        for($j=0;$j-lt3;$j++){
            if($i-eq$j){continue}
            [string[]]$changed=$persist.Clone();$changed[0]=$persistPhases[$j]
            Require (-not (Fixed-ContinuationImageArgs 'PERSIST' ($i+5) $changed)) 'DIRECT_ARGS_KAT'
            $refused++
        }
    }
    Require ($positive-eq12 -and $refused-eq86) 'DIRECT_ARGS_KAT_COUNT'
    Write-Host 'CFAPI_STANDALONE_CONTINUATION_ARGS_KAT positive=12 refused=86 process=NO auth=NO'
}
function Invoke-Fixed([string]$exe,[string[]]$arguments,[string]$cwd,[hashtable]$variables,[int]$milliseconds){
    # Only the six exact reviewed caller profiles. The caller supplies each
    # fixed compile/link vector; continuations also check image argument shape.
    $roleOrder=if($script:hostMode-ceq'STANDALONE'){
        @('CL','CL','CL','CL','LINK','LINK','LINK','IMAGE_READ','IMAGE_WRITEBACK','IMAGE_BODY')
    }elseif($script:hostMode-ceq'VAULT'){
        @('CL','CL','CL','LINK','IMAGE_VAULT')
    }elseif($script:hostMode-ceq'COLD'){
        @('CL','CL','CL','LINK','IMAGE_COLD','IMAGE_COLD')
    }elseif($script:hostMode-ceq'INGEST'){
        @('CL','CL','CL','LINK','IMAGE_INGEST','IMAGE_INGEST','IMAGE_INGEST','IMAGE_INGEST','IMAGE_INGEST')
    }elseif($script:hostMode-ceq'WRITEBACK_METADATA'){
        @('CL','CL','LINK','IMAGE_WRITEBACK_METADATA')
    }elseif($script:hostMode-ceq'PERSIST'){
        @('CL','CL','CL','LINK','IMAGE_PERSIST','IMAGE_PERSIST','IMAGE_PERSIST','IMAGE_PERSIST')
    }else{
        throw 'DIRECT_PROFILE'
    }
    Require (-not $script:unknownDirect -and $script:ordinal-eq$script:directCount -and
             $script:directCount-ge0 -and $script:directCount-lt$roleOrder.Count -and
             $script:buildWatch.ElapsedMilliseconds-lt900000) 'DIRECT_SCOPE'
    $expectedRole=$roleOrder[$script:directCount]
    $expectedMs=if($expectedRole-cin@('CL','LINK')){120000}else{180000}
    if($expectedRole-cin@('IMAGE_COLD','IMAGE_INGEST','IMAGE_WRITEBACK_METADATA','IMAGE_PERSIST')){
        Require (Fixed-ContinuationImageArgs $script:hostMode $script:ordinal $arguments) 'DIRECT_FIXED_IMAGE_ARGS'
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
function Check-Object($r){
    $r.stream.Position=0;$head=[byte[]]::new(20);$r.stream.ReadExactly($head,0,20)
    $sections=[BitConverter]::ToUInt16($head,2)
    Require ([BitConverter]::ToUInt16($head,0)-eq34404 -and $sections-gt0 -and
        [BitConverter]::ToUInt16($head,16)-eq0 -and (20L+40L*$sections)-le$r.mark.bytes) 'OBJECT_COFF'
}
function Show-Receipt([string]$kind,[string]$role,$r){
    Require ($r.naturalKnown -and $r.dualEof -and $r.stdoutReaderClosed -and
             $r.stderrReaderClosed -and $r.processClosed -and $r.knownClose) 'DIRECT_RECEIPT_OWNERS'
    Write-Host ("CFAPI_STANDALONE_DIRECT kind={0} role={1} ordinal={2} code={3} stdout_bytes={4} stderr_bytes={5} natural=1 dual_eof=1 managed_dispose=1 caller_readers_closed=1" -f
        $kind,$role,$script:ordinal,$r.code,$r.outBytes,$r.errBytes)
    Require ($r.code-eq0 -and ($r.stdout+$r.stderr)-cnotmatch '(?i)\bwarning [A-Z]+\d{4}:' -and
        ($r.stdout+$r.stderr)-cnotmatch '[\x00-\x08\x0b\x0c\x0e-\x1f]') 'DIRECT_RESULT'
}
function Open-FixedCfapiStock([hashtable]$roles,[string]$pw){
    Require ($script:eventClose -and $roles.Count-eq2 -and $script:held.Count-eq2 -and
             $roles.ContainsKey('PWSH') -and $roles.ContainsKey('SMA') -and
             [string]::Equals($pw,'C:\Program Files\PowerShell\7',[StringComparison]::OrdinalIgnoreCase)) 'STOCK_BOOTSTRAP'
    $vc='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025'
    $bin=Join-Path $vc 'bin\Hostx64\x64'
    $sdk='C:\Program Files (x86)\Windows Kits\10';$inc=Join-Path $sdk 'Include\10.0.26100.0'
    $lib=Join-Path $sdk 'Lib\10.0.26100.0'
    $um=Join-Path $lib 'um\x64';$ucrt=Join-Path $lib 'ucrt\x64';$vclib=Join-Path $vc 'lib\x64'
    $sdkbin=Join-Path $sdk 'bin\10.0.26100.0\x64'
    $includes=@((Join-Path $vc 'include'),(Join-Path $inc 'ucrt'),(Join-Path $inc 'shared'),(Join-Path $inc 'um'))
    $chains=[Collections.Generic.List[object]]::new()
    foreach($path in (@($pw,$bin,$sdkbin,$um,$ucrt,$vclib,(Join-Path $sdk 'Licenses\10.0.26100.0'),'C:\Windows\System32','C:\Windows\System32\drivers')+$includes)){
        foreach($r in (Dir-Chain $path)){$chains.Add($r)}
    }
    Require ($chains.Count -gt 0 -and $chains.Count -le 416) 'DIRECTORY_ROSTER'
    $spec=@(
      @('CL',(Join-Path $bin 'cl.exe'),33554432L,784232L,'d8c46a127d398eba987caecda686ec54f8563774535d364a784aaffac7daadee'),
      @('C1XX',(Join-Path $bin 'c1xx.dll'),67108864L,12583264L,'b81dee743af12f5447d091b132a15613e3ab28aeae69b3c16c708101a7926691'),
      @('SDK_LICENSE',(Join-Path $sdk 'Licenses\10.0.26100.0\sdk_license.rtf'),1048576L,248573L,'0f4a26ac9dc50066f8a1bfeaaf3f092d1b9e4791df5487b9f3c31e7c3dc4d7f5'),
      @('SDK_NOTICES',(Join-Path $sdk 'Licenses\10.0.26100.0\sdk_third_party_notices.rtf'),1048576L,22279L,'ebb6640a8246b39b70322c5cec9aad7a71e86ea7b86c9c604d3a7f3ff1b30e89'),
      @('LINK',(Join-Path $bin 'link.exe'),33554432L,3592544L,'5aaf9365fabd86eb2a7f3fccd85c835e1453c462a93d44270058ba583414c276'),
      @('CFAPI_HEADER',(Join-Path $inc 'um\cfapi.h'),1048576L,36046L,'c50fb112b31a38e91151b84c46fcfefeb395aa12faa60cdc270103cdce7c4ae7'),
      @('WINIOCTL_HEADER',(Join-Path $inc 'um\winioctl.h'),1048576L,576942L,'2eea233e2d0d31b8d84658b8753197a2bbea23157133d99a5aae227c96bae7ae'),
      @('WINDOWS_HEADER',(Join-Path $inc 'um\Windows.h'),2097152L,7511L,'b337d661d03a4abefb7b86a2742ce1ad5d19b57cd8b858bd13e7bbcc1dbeeaaa'),
      @('NTSTATUS_HEADER',(Join-Path $inc 'shared\ntstatus.h'),4194304L,708572L,'966271a59c8af0ebf21c53c9dbd4588de16565bb4cf92799a7f7c9272e43d1b2'),
      @('SDDL_HEADER',(Join-Path $inc 'shared\sddl.h'),1048576L,17824L,'69dbf70f61188aeab9a6be1bbfb291e10d54299fa41baa3fd26362e9cdf793b2'),
      @('ACLAPI_HEADER',(Join-Path $inc 'um\aclapi.h'),1048576L,21344L,'963251e7ffd638a9e93e60e22b0ee95abf858e846dcc49d6b1df61ae0c59270b'),
      @('BCRYPT_HEADER',(Join-Path $inc 'shared\bcrypt.h'),1048576L,79906L,'0cf4c7a0e55aaaeab9bad8f2ab7b2bfdc20da3b51c1ca2c5ad8919529dbc7526'),
      @('CLDAPI_LIB',(Join-Path $um 'CldApi.lib'),16777216L,13084L,'d04c000e707cd70b48e8ea0997b18c9b3dfb84c6d216b2050fdf43d151591994'),
      @('BCRYPT_LIB',(Join-Path $um 'Bcrypt.lib'),16777216L,14576L,'9fe31df255d17b0339391ff80a71bf2c5d442cc301bd2fe6eeea00b626f10785'),
      @('ADVAPI32_LIB',(Join-Path $um 'Advapi32.lib'),16777216L,178306L,'ecafe89a632a35b183c2129d2d8612b31a4d43a9cda78c4b2e3bc6b130ae3c6f'),
      @('CLDAPI_DLL','C:\Windows\System32\cldapi.dll',16777216L,200704L,'70ba42a6b2a6221ba6194e44edfa1681964751163c2235bebe3cdf2ac66a0b87'),
      @('CLDFLT_SYS','C:\Windows\System32\drivers\cldflt.sys',16777216L,606208L,'20438f2994303e60c5fa80f5ee5c292f2e7958eccfa3adfeedd97a3fa7b33ea7'),
      @('C2',(Join-Path $bin 'c2.dll'),67108864L,12683576L,'edec5bd39cd78cf31137e7a387f94753dc69b5a1ed5a16725a61aa1bfbe67580'),
      @('CVTRES',(Join-Path $bin 'cvtres.exe'),67108864L,46536L,'3ff5863a972cfffd3761161d1ae70c2f663723e84c8c37b3a66661c765207c97'),
      @('RC',(Join-Path $sdkbin 'rc.exe'),67108864L,55736L,'9e2ee68da28b3318f50a9f1008d64567a9b402bda384a007a9b71a3f16bd011b'),
      @('MT',(Join-Path $sdkbin 'mt.exe'),67108864L,1976744L,'fa74dd31612c78de40169599640fb955ef9ccb9f2dfabf80f100022ff1b8bc22'),
      @('C1_DLL',(Join-Path $bin 'c1.dll'),67108864L,3511608L,'afc642f7f1f8aa0b872ce021ad5539689425f2b6a8338bdf017063d069ea1f14'),
      @('LIB_EXE',(Join-Path $bin 'lib.exe'),67108864L,23416L,'f465886ec9054770085e19cc6240c3a25c44e91e8be229af98d74b6b8c443c54'),
      @('LIBCMT',(Join-Path $vclib 'libcmt.lib'),67108864L,6516864L,'3e31fc7708c00abdc5f3af055e09b56c846f703754ca85666a4d3493ed2434e8'),
      @('LIBCPMT',(Join-Path $vclib 'libcpmt.lib'),67108864L,24813370L,'38f93a4bc260370875feb1c3ee62e701b368636dca6a6f0718322ab19ecd4acd'),
      @('LIBVCRUNTIME',(Join-Path $vclib 'libvcruntime.lib'),67108864L,2350150L,'4af4da72047bd579ef45a3c75fda7c16ee6e2f441c72e32770b3c113c2595a1f'),
      @('OLDNAMES',(Join-Path $vclib 'oldnames.lib'),67108864L,150126L,'12d4d6b34cf13c22371ce765877fb746b545c01fff4747ea085f772cdc0ba048'),
      @('LIBUCRT',(Join-Path $ucrt 'libucrt.lib'),67108864L,43370172L,'c3a20426b5142bfd0848468a3b95c47440759f0391ef2764e5020672811803cb'),
      @('KERNEL32_LIB',(Join-Path $um 'Kernel32.lib'),67108864L,311908L,'842f5ce7ad8cf5aab7491b791e7968d2be510ae93f4019d3311797289399d221')
    )
    foreach($v in $spec){
        $r=Open-Role $v[0] $v[1] $v[2] $v[3] $v[4]
        Require ($r -is [pscustomobject]) 'ROLE_RESULT';$roles.Add($v[0],$r)
    }
    Require ($roles.Count-eq31 -and $script:held.Count-eq31) 'STOCK_ROSTER'
    foreach($role in @('CL','LINK','CVTRES','RC','MT','LIB_EXE')){Pe-X64 $roles[$role] 'EXE'}
    foreach($role in @('C1XX','C2','C1_DLL','CLDAPI_DLL')){Pe-X64 $roles[$role] 'DLL'}
    foreach($role in @('CLDAPI_LIB','BCRYPT_LIB','ADVAPI32_LIB','LIBCMT','LIBCPMT','LIBVCRUNTIME','OLDNAMES','LIBUCRT','KERNEL32_LIB')){Archive-Magic $roles[$role]}
    Repeat-Roles;Repeat-Chains $chains
    return [pscustomobject]@{
        roles=$roles;chains=$chains;vc=$vc;bin=$bin;sdk=$sdk;inc=$inc;lib=$lib
        um=$um;ucrt=$ucrt;vclib=$vclib;sdkbin=$sdkbin;includes=$includes
    }
}
function Close-FixedCfapiHeld{
    Require (-not $script:closeAttempted) 'HELD_CLOSE_RETRY'
    $script:closeAttempted=$true
    if($script:unknownDirect -or -not $script:openKnown -or -not $script:auxClosed -or
       -not $script:localRetired -or -not $script:eventClose){
        return $false
    }
    $allClosed=$true
    for($i=$script:owned.Count-1;$i-ge0;$i--){
        try{
            Require ($null-ne$script:owned[$i].stream) 'HELD_OWNER_MISSING'
            $script:owned[$i].stream.Dispose()
        }catch{
            $allClosed=$false
        }
    }
    $script:closed=$allClosed
    if(-not $allClosed){return $false}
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

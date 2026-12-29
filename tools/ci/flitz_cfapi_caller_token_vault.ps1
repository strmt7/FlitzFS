# Original dedicated caller-token metadata own-blob transport. Source only.
# No event/network call by importing this text. The sole fixed3 source
# table is bound to the exact separately reviewed current bootstrap event.
$script:callerTokenRoleText=@'
src/cfapi_standalone_transport.cpp|21229|3f05ee1f5791e4ae08c4651aaee59eba186cfec7cb5fbffa8f716144182ddd87|0869efd2b608619da9ef380f597b884e783e99f9|8b6e65e083616a5e61a2179a6d33a4b05a888be9cfdd974847aca52318526d30|CXX|0
src/cfapi_standalone_transport.hpp|4778|ac34c4cd8a2821b284d2635383e31f506798cc774fac25adde7b06a5daceb1a6|9ed0cb42ed6bf34512a28d5ca3e9b32d596d23ea|59177e9c6fa044c9c63aae37f2414724c9b256d89e49d4c53e9fd4a27567d8b6|HEADER|-
tests/test_cfapi_caller_token_metadata.cpp|19220|076fb224cd9f2d51ef894240a3c9ddfd0e5004437f0088b20d3300bdbf9de5df|e27a7e8b20c19c2c01c41a4cd8dd0e89af6b30cd|daa6df097ccf6399bce451a1f9b6cf874c9aa4af7cfc1acc4af2198a74569143|CXX|1
'@
$script:callerTokenRoleText+=[char]10
# Host bootstrap fixes this sole mode before import; never accept an argv-,
# token-, environment- or table-provided selector.
$script:sourceCustodyMode=$script:hostMode
if($script:sourceCustodyMode-cne'CALLER_TOKEN_METADATA'){throw 'V_FIXED_MODE'}
$script:vaultHttpKnown=$true;$script:vaultAuxKnown=$true
$script:vaultRequests=0;$script:vaultReceived=0L;$script:vaultStaged=0
$script:vaultSourceBlocked=$false;$script:vaultPendingStage=-1
function V-Need([bool]$good,[string]$reason){if(-not $good){throw $reason}}
function V-Sha([byte[]]$bytes){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()}
function V-Profile{
    V-Need ($script:hostMode-ceq'CALLER_TOKEN_METADATA' -and
        $script:sourceCustodyMode-ceq'CALLER_TOKEN_METADATA') 'V_FIXED_MODE'
    $fixed=@(
          @('src/cfapi_standalone_transport.cpp','CXX','0'),
          @('src/cfapi_standalone_transport.hpp','HEADER','-'),
          @('tests/test_cfapi_caller_token_metadata.cpp','CXX','1')
    )
    return [pscustomobject]@{count=3;total=45227L;tableBytes=664;tableSha='d8ffaffcdc2d6ffc0b7e7162671a24917e571c5ed5f9ad6095c30bd52490e274';text=$script:callerTokenRoleText;fixed=$fixed}
}
function V-ParseTable([string]$text){
    # Structural validation only; the fixed exact text/strong pin is
    # independently required by V-ExactTable before any request.
    V-Need ($text.Length-gt0 -and $text.Length-le4096 -and $text -cnotmatch '[^\x0a\x20-\x7e]') 'V_TABLE_EXTENT'
    $lines=$text.Split([char]10)
    $profile=V-Profile
    V-Need ($lines.Length-eq($profile.count+1) -and $lines[$profile.count]-ceq'') 'V_TABLE_LINES'
    $fixed=$profile.fixed
    $roles=[Collections.Generic.List[object]]::new()
    $ids=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $strong=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $native256=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $total=0L
    for($i=0;$i-lt$profile.count;$i++){
        $m=[regex]::Match($lines[$i],'\A([A-Za-z0-9._/-]{1,180})\|([1-9][0-9]{0,4})\|([0-9a-f]{64})\|([0-9a-f]{40})\|([0-9a-f]{64})\|(CXX|HEADER)\|(-|[0-1])\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant)
        V-Need $m.Success 'V_TABLE_ROW'
        $path=$m.Groups[1].Value;$n=[int]$m.Groups[2].Value
        $kind=$m.Groups[6].Value;$ordinal=$m.Groups[7].Value
        V-Need ($path-ceq$fixed[$i][0] -and $kind-ceq$fixed[$i][1] -and $ordinal-ceq$fixed[$i][2] -and
            $n-le98304 -and $total-le($profile.total-$n)) 'V_TABLE_ROLE'
        $sha=$m.Groups[3].Value;$git=$m.Groups[4].Value;$g256=$m.Groups[5].Value
        V-Need ($sha-cne('0'*64) -and $git-cne('0'*40) -and $g256-cne('0'*64) -and
            $strong.Add($sha) -and $ids.Add($git) -and $native256.Add($g256)) 'V_TABLE_IDENTITY'
        $roles.Add([pscustomobject]@{path=$path;bytes=$n;sha=$sha;git=$git;git256=$g256;kind=$kind;ordinal=$ordinal})
        $total+=$n
    }
    V-Need ($roles.Count-eq$profile.count -and $total-eq$profile.total -and $ids.Count-eq$profile.count -and $strong.Count-eq$profile.count -and $native256.Count-eq$profile.count) 'V_TABLE_TOTAL'
    return ,$roles.ToArray()
}
function V-ExactTable{
    $profile=V-Profile
    $bytes=[Text.Encoding]::ASCII.GetBytes($profile.text)
    try{
        V-Need ($bytes.Length-eq$profile.tableBytes -and (V-Sha $bytes)-ceq$profile.tableSha) 'V_TABLE_PIN'
        $result=V-ParseTable $profile.text
    }finally{
        try{[Array]::Clear($bytes,0,$bytes.Length)}catch{$script:vaultAuxKnown=$false}
    }
    V-Need $script:vaultAuxKnown 'V_AUX_RETIRE'
    return ,$result
}
function V-CheckBody($role,[byte[]]$body){
    V-Need ($body.Length-eq$role.bytes -and $role.bytes-gt0 -and $role.bytes-le98304 -and
        (V-Sha $body)-ceq$role.sha) 'V_SOURCE_SHA'
    # Same exact native SHA-1/SHA-256 object-prefix geometry as proved R10.
    $prefix=[Text.Encoding]::ASCII.GetBytes(('blob '+$body.Length.ToString([Globalization.CultureInfo]::InvariantCulture)+[char]0))
    $joined=$null
    try{
        $joined=[byte[]]::new($prefix.Length+$body.Length)
        [Array]::Copy($prefix,0,$joined,0,$prefix.Length)
        [Array]::Copy($body,0,$joined,$prefix.Length,$body.Length)
        V-Need ([Convert]::ToHexString([Security.Cryptography.SHA1]::HashData($joined)).ToLowerInvariant()-ceq$role.git -and
            (V-Sha $joined)-ceq$role.git256) 'V_SOURCE_NATIVE'
    }finally{
        try{[Array]::Clear($prefix,0,$prefix.Length)}catch{$script:vaultAuxKnown=$false}
        if($null-ne$joined){try{[Array]::Clear($joined,0,$joined.Length)}catch{$script:vaultAuxKnown=$false}}
        else{$script:vaultAuxKnown=$false}
    }
    V-Need $script:vaultAuxKnown 'V_AUX_RETIRE'
}
# Caller owns aggregate monotonic watch and the already admitted current
# event authority. Only the exact sequential fixed selected-profile role
# requests are permitted. This function never stages, executes or checks out.
function V-GetPinnedRole([int]$index,[string]$token,[Diagnostics.Stopwatch]$watch){
    $profile=V-Profile
    V-Need (-not $script:vaultSourceBlocked -and $script:vaultPendingStage-eq-1 -and
        $script:vaultHttpKnown -and $script:vaultAuxKnown -and $index-ge0 -and $index-lt$profile.count -and
        $index-eq$script:vaultRequests -and $null-ne$watch -and $watch.IsRunning -and
        $watch.ElapsedMilliseconds-lt300000 -and $token.Length-ge16 -and $token.Length-le1024 -and
        $token-cmatch'\A[A-Za-z0-9_.-]+\z') 'V_HTTP_SCOPE'
    $roles=V-ExactTable;$role=$roles[$index]
    V-Need ($script:vaultReceived-le($profile.total-$role.bytes)) 'V_HTTP_AGGREGATE'
    $remaining=[int][Math]::Min(15000L,300000L-$watch.ElapsedMilliseconds)
    V-Need ($remaining-gt0) 'V_HTTP_DEADLINE'
    $url='https://api.github.com/repos/strmt7/FlitzFS/git/blobs/'+$role.git
    $cancel=$null;$handler=$null;$client=$null;$request=$null;$response=$null
    $body=$null;$eof=$null;$ready=$false
    $script:vaultHttpKnown=$false;$script:vaultSourceBlocked=$true;$script:vaultRequests++
    $local=[Diagnostics.Stopwatch]::StartNew()
    try{
        $cancel=[Threading.CancellationTokenSource]::new($remaining)
        $handler=[Net.Http.HttpClientHandler]::new()
        $handler.AllowAutoRedirect=$false;$handler.UseProxy=$false;$handler.UseCookies=$false
        $handler.UseDefaultCredentials=$false;$handler.AutomaticDecompression=[Net.DecompressionMethods]::None
        $handler.MaxResponseHeadersLength=64;$handler.MaxConnectionsPerServer=1
        $client=[Net.Http.HttpClient]::new($handler,$false)
        $client.Timeout=[Threading.Timeout]::InfiniteTimeSpan
        $request=[Net.Http.HttpRequestMessage]::new([Net.Http.HttpMethod]::Get,[Uri]::new($url,[UriKind]::Absolute))
        $request.Headers.Accept.ParseAdd('application/vnd.github.raw+json')
        $request.Headers.AcceptEncoding.ParseAdd('identity')
        $request.Headers.UserAgent.ParseAdd('FlitzFS-Maintained-Source-Custody/1')
        $request.Headers.Add('X-GitHub-Api-Version','2026-03-10')
        $request.Headers.Authorization=[Net.Http.Headers.AuthenticationHeaderValue]::new('Bearer',$token)
        $response=$client.SendAsync($request,[Net.Http.HttpCompletionOption]::ResponseHeadersRead,$cancel.Token).GetAwaiter().GetResult()
        V-Need ($null-ne$response -and $null-ne$response.RequestMessage -and $null-ne$response.Content -and
            [int]$response.StatusCode-eq200 -and $response.RequestMessage.RequestUri.AbsoluteUri-ceq$url -and
            -not $response.Headers.Contains('Link')) 'V_HTTP_METADATA'
        $enc=@($response.Content.Headers.ContentEncoding)
        V-Need ($enc.Count-eq0 -or ($enc.Count-eq1 -and $enc[0]-ceq'identity')) 'V_HTTP_ENCODING'
        $extent=$response.Content.Headers.ContentLength
        V-Need ($null-eq$extent -or $extent-eq$role.bytes) 'V_HTTP_LENGTH'
        # HttpResponseMessage owns HttpContent and its borrowed cached stream.
        $stream=$response.Content.ReadAsStreamAsync($cancel.Token).GetAwaiter().GetResult()
        $body=[byte[]]::new($role.bytes);$offset=0
        while($offset-lt$body.Length){
            V-Need (-not $cancel.IsCancellationRequested -and $local.ElapsedMilliseconds-lt$remaining -and
                $watch.ElapsedMilliseconds-lt300000) 'V_HTTP_DEADLINE'
            $got=$stream.ReadAsync($body,$offset,$body.Length-$offset,$cancel.Token).GetAwaiter().GetResult()
            V-Need ($got-gt0 -and $got-le$body.Length-$offset) 'V_HTTP_TRUNCATED'
            $offset+=$got
        }
        $eof=[byte[]]::new(1)
        V-Need ($stream.ReadAsync($eof,0,1,$cancel.Token).GetAwaiter().GetResult()-eq0) 'V_HTTP_EOF'
        V-CheckBody $role $body
        V-Need (-not $cancel.IsCancellationRequested -and $local.ElapsedMilliseconds-lt$remaining -and
            $watch.ElapsedMilliseconds-lt300000) 'V_HTTP_DEADLINE'
        $ready=$true
    }finally{
        $known=($null-ne$cancel -and $null-ne$handler -and $null-ne$client -and $null-ne$request -and $null-ne$response)
        foreach($owned in @($response,$request,$client,$handler,$cancel)){
            if($null-ne$owned){try{$owned.Dispose()}catch{$known=$false}}
        }
        if($null-ne$eof){try{[Array]::Clear($eof,0,$eof.Length)}catch{$known=$false}}
        if($local.ElapsedMilliseconds-ge$remaining -or $watch.ElapsedMilliseconds-ge300000){$ready=$false}
        if(-not $ready -or -not $known){
            if($null-ne$body){try{[Array]::Clear($body,0,$body.Length)}catch{$known=$false}}
        }
        $script:vaultHttpKnown=$known
    }
    V-Need ($ready -and $script:vaultHttpKnown -and $script:vaultAuxKnown) 'V_HTTP_RETIRE'
    $script:vaultReceived+=$body.Length;$script:vaultPendingStage=$index
    # Caller must stage exact bytes and clear this private body once. No next
    # request until the exact separately held stage completion relation.
    return [pscustomobject]@{role=$role;body=$body}
}
# The separately reviewed caller supplies actual stage custody facts; this
# relation alone performs no file I/O and cannot establish native evidence.
function V-CompleteStage([int]$index,[long]$extent,[string]$sha,[bool]$writerClosed,[bool]$coldRepeat,[bool]$coldClosed,[bool]$bodyCleared,[Diagnostics.Stopwatch]$watch){
    $profile=V-Profile
    V-Need ($null-ne$watch -and $watch.IsRunning -and $watch.ElapsedMilliseconds-lt300000 -and
        $script:vaultSourceBlocked -and $script:vaultHttpKnown -and $script:vaultAuxKnown -and
        $index-ge0 -and $index-lt$profile.count -and $script:vaultPendingStage-eq$index -and
        $script:vaultRequests-eq($index+1) -and $script:vaultStaged-eq$index -and
        $writerClosed -and $coldRepeat -and $coldClosed -and $bodyCleared) 'V_STAGE_STATE'
    $roles=V-ExactTable;$role=$roles[$index]
    V-Need ($extent-eq$role.bytes -and $sha-ceq$role.sha) 'V_STAGE_PIN'
    $script:vaultStaged++;$script:vaultPendingStage=-1;$script:vaultSourceBlocked=$false
}
function V-CompleteRoster([Diagnostics.Stopwatch]$watch){
    $profile=V-Profile
    V-Need ($null-ne$watch -and $watch.IsRunning -and $watch.ElapsedMilliseconds-lt300000 -and
        $script:vaultRequests-eq$profile.count -and $script:vaultReceived-eq$profile.total -and $script:vaultStaged-eq$profile.count -and
        $script:vaultHttpKnown -and $script:vaultAuxKnown -and -not $script:vaultSourceBlocked -and
        $script:vaultPendingStage-eq-1) 'V_SOURCE_ROSTER'
}

# Original maintained native source custody with dedicated caller-token profile.
# Requires the separately reviewed exact generic event/stock/held/direct actor
# and V-ExactTable/V-GetPinnedRole/V-CompleteStage source helper. Loading this
# text does not acquire a source, create a file, run a child or change a ref.
$script:vaultStageOwnersKnown=$true

function V-FixedSourcePath([string]$root,[string]$relative){
    $roles=V-ExactTable
    V-Need (@($roles | Where-Object {$_.path-ceq$relative}).Count-eq1 -and
        $root.Length-gt3 -and $root.Length-le180 -and
        $root-cmatch '\A[A-Za-z]:\\[A-Za-z0-9._+() \\-]+\z' -and
        [string]::Equals([IO.Path]::GetFullPath($root),$root,[StringComparison]::OrdinalIgnoreCase)) 'V_STAGE_ROOT'
    $path=[IO.Path]::Combine($root,$relative.Replace('/','\'))
    V-Need ($path.Length-le240 -and $path.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase) -and
        [string]::Equals([IO.Path]::GetFullPath($path),$path,[StringComparison]::OrdinalIgnoreCase)) 'V_STAGE_PATH'
    return $path
}
function V-ReadColdExact($role,[IO.FileStream]$cold,[byte[]]$expected,[byte[]]$scratch,$mark,[string]$path,$stageChains){
    Repeat-Chains $stageChains
    V-Need ($cold.Length-eq$role.bytes -and $scratch.Length-eq$role.bytes -and
        $expected.Length-eq$role.bytes -and (Same-Mark $mark (Path-Mark $path $false))) 'V_COLD_GEOMETRY'
    $cold.Position=0
    $cold.ReadExactly($scratch,0,$scratch.Length)
    V-Need ($cold.ReadByte()-eq-1 -and $cold.Length-eq$role.bytes) 'V_COLD_EOF'
    V-CheckBody $role $scratch
    for($i=0;$i-lt$scratch.Length;$i++){
        if($scratch[$i]-ne$expected[$i]){throw 'V_COLD_BYTES'}
    }
    Repeat-Chains $stageChains
    V-Need (Same-Mark $mark (Path-Mark $path $false)) 'V_COLD_REPEAT_MARK'
}
# The generic actor owns stage directory creation, stage chain/stock custody,
# held source roster and final disposal. This function owns only the two local
# writer/cold FileStream objects and private byte arrays, not the persistent
# third held read-share stream registered by Open-Role.
function V-StageExactRole([int]$index,$receipt,[string]$root,$stageChains,[Diagnostics.Stopwatch]$watch){
    $priorKnown=$script:vaultStageOwnersKnown -and $script:localRetired
    $body=$null;$role=$null
    $writer=$null;$cold=$null;$scratch=$null;$held=$null
    $writerClosed=$false;$coldClosed=$false;$coldRepeat=$false
    $coldCleared=$false;$bodyCleared=$false;$localGood=$false
    $script:vaultStageOwnersKnown=$false;$script:localRetired=$false
    try{
        # Own any actual returned body before checking the rest of the stage
        # relation. Even a failed scope/role check must retire that private array.
        if($null-ne$receipt -and $receipt.body-is[byte[]]){$body=$receipt.body}
        V-Need ($priorKnown -and $null-ne$body -and
            $null-ne$watch -and $watch.IsRunning -and $watch.ElapsedMilliseconds-lt300000 -and
            $index-ge0 -and $index-lt(V-Profile).count) 'V_STAGE_SCOPE'
        $roles=V-ExactTable;$role=$roles[$index]
        V-Need ($receipt.role.path-ceq$role.path -and $receipt.role.bytes-eq$role.bytes -and
            $receipt.role.sha-ceq$role.sha -and $receipt.role.git-ceq$role.git -and
            $receipt.role.git256-ceq$role.git256 -and $receipt.role.kind-ceq$role.kind -and
            $receipt.role.ordinal-ceq$role.ordinal) 'V_STAGE_ROLE'
        V-CheckBody $role $body
        Repeat-Chains $stageChains
        $path=V-FixedSourcePath $root $role.path
        Repeat-Chains $stageChains
        V-Need (-not (Test-Path -LiteralPath $path)) 'V_STAGE_ABSENT'
        try{
            Repeat-Chains $stageChains
            $writer=[IO.File]::Open($path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
            $writer.Write($body,0,$body.Length)
            $writer.Flush($true)
            V-Need ($writer.Length-eq$role.bytes) 'V_STAGE_WRITE'
        }finally{
            if($null-ne$writer){
                try{$writer.Dispose();$writerClosed=$true}catch{}
            }
        }
        V-Need $writerClosed 'V_STAGE_WRITER_RETIRE'
        Repeat-Chains $stageChains
        $mark=Path-Mark $path $false
        V-Need ($mark.bytes-eq$role.bytes) 'V_STAGE_MARK'
        try{
            Repeat-Chains $stageChains
            $cold=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
            $scratch=[byte[]]::new($role.bytes)
            V-ReadColdExact $role $cold $body $scratch $mark $path $stageChains
            V-ReadColdExact $role $cold $body $scratch $mark $path $stageChains
            $coldRepeat=$true
            # Third distinct FileStream, held by generic source roster through
            # compile/link/native. The cold owner is still live while acquired.
            Repeat-Chains $stageChains
            $held=Open-Role ($script:sourceCustodyMode+'_SOURCE_'+$index) $path 98304L $role.bytes $role.sha
            V-Need ($held-is[pscustomobject] -and $null-ne$held.stream -and
                $held.sha-ceq$role.sha -and (Same-Mark $mark $held.mark) -and
                [string]::Equals($held.path,$path,[StringComparison]::OrdinalIgnoreCase)) 'V_STAGE_HELD'
            Repeat-Chains $stageChains
            V-Need (Same-Mark $mark (Path-Mark $path $false)) 'V_STAGE_HELD_MARK'
        }finally{
            if($null-ne$cold){try{$cold.Dispose();$coldClosed=$true}catch{}}
            if($null-ne$scratch){try{[Array]::Clear($scratch,0,$scratch.Length);$coldCleared=$true}catch{}}
        }
        V-Need ($coldClosed -and $coldRepeat -and $coldCleared -and
            $script:openKnown -and $script:auxClosed -and $script:vaultAuxKnown -and
            $watch.ElapsedMilliseconds-lt300000) 'V_STAGE_COLD_RETIRE'
        Repeat-Chains $stageChains
        V-Need (Same-Mark $mark (Path-Mark $path $false)) 'V_STAGE_COLD_CLOSE_MARK'
        $localGood=$true
    }finally{
        # This is the only retirement of the caller-owned returned byte array.
        # A failed clear/close or missing expected owner cannot unlock a request.
        if($null-ne$body){try{[Array]::Clear($body,0,$body.Length);$bodyCleared=$true}catch{}}
        if($localGood -and $writerClosed -and $coldClosed -and $coldRepeat -and
            $coldCleared -and $bodyCleared -and $watch.ElapsedMilliseconds-lt300000){
            $script:vaultStageOwnersKnown=$true;$script:localRetired=$true
        }
    }
    V-Need ($script:vaultStageOwnersKnown -and $script:localRetired) 'V_STAGE_RETIRE'
    V-CompleteStage $index $role.bytes $role.sha $writerClosed $coldRepeat $coldClosed $bodyCleared $watch
    Write-Host ("FLITZ_{0}_SOURCE_ROLE ordinal={1} bytes={2} writer_flush_close=1 cold_twice_close=1 held_read_share=1 exact_native=1 body_clear=1" -f $script:sourceCustodyMode,$index,$role.bytes)
    return $held
}
function V-StageSources([string]$root,$stageChains,[string]$token,[Diagnostics.Stopwatch]$watch){
    V-Need ($script:vaultStageOwnersKnown -and $script:localRetired -and
        $script:vaultRequests-eq0 -and $script:vaultStaged-eq0 -and
        $null-ne$watch -and $watch.IsRunning -and $watch.ElapsedMilliseconds-lt300000) 'V_STAGE_START'
    $roles=V-ExactTable
    $map=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    for($i=0;$i-lt$roles.Count;$i++){
        $receipt=V-GetPinnedRole $i $token $watch
        $held=V-StageExactRole $i $receipt $root $stageChains $watch
        $receipt=$null
        V-Need ($held-is[pscustomobject] -and -not $map.ContainsKey($roles[$i].path)) 'V_STAGE_MAP'
        $map.Add($roles[$i].path,$held)
    }
    V-CompleteRoster $watch
    V-Need ($map.Count-eq(V-Profile).count -and $script:vaultStageOwnersKnown -and $script:localRetired) 'V_STAGE_ROSTER'
    Repeat-Chains $stageChains;Repeat-Roles;Repeat-Chains $stageChains
    return ,$map
}
function V-ProjectEdges([string]$tu){
    $profile=V-Profile
    V-Need ($profile.count-eq3 -and $script:sourceCustodyMode-ceq'CALLER_TOKEN_METADATA') 'V_TRACE_UNIT'
    if($tu-ceq'src/cfapi_standalone_transport.cpp'){
        return ,@(
            'src/cfapi_standalone_transport.cpp|src/cfapi_standalone_transport.hpp'
        )
    }
    elseif($tu-ceq'tests/test_cfapi_caller_token_metadata.cpp'){
        return ,@(
            'tests/test_cfapi_caller_token_metadata.cpp|src/cfapi_standalone_transport.hpp'
        )
    }
    throw 'V_TRACE_UNIT'
}
# Pure lexical classification. Observed compiler path text is never used in
# a file API. Project roles require exact previously held canonical spelling
# after separator normalization; stock roots are lexical evidence only.
function V-ClassifyIncludePath([string]$raw,$sources,[string[]]$stockRoots,$roles){
    V-Need ($raw.Length-gt3 -and $raw.Length-le240 -and $stockRoots.Count-eq4 -and $roles.Count-eq(V-Profile).count -and
        $raw-cmatch '\A[A-Za-z]:[\\/][A-Za-z0-9._+() \\/-]+\z') 'V_TRACE_PATH'
    $path=$raw.Replace('/','\')
    foreach($r in $roles){
        $known=$sources[$r.path].path
        if([string]::Equals($path,$known,[StringComparison]::OrdinalIgnoreCase)){
            V-Need ($r.kind-ceq'HEADER') 'V_TRACE_PROJECT_KIND'
            return [pscustomobject]@{kind='P';role=$r.path}
        }
    }
    $match=-1
    for($i=0;$i-lt4;$i++){
        $root=$stockRoots[$i]
        V-Need ($root.Length-gt3 -and $root.Length-le220 -and -not $root.EndsWith('\') -and
            $root-cmatch '\A[A-Za-z]:\\[A-Za-z0-9._+() \\-]+\z') 'V_TRACE_STOCK_ROOT'
        if($path.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase)){
            V-Need ($match-eq-1) 'V_TRACE_STOCK_ALIAS'
            $match=$i
            $suffix=$path.Substring($root.Length+1)
            V-Need ($suffix.Length-gt0 -and $suffix.Length-le180) 'V_TRACE_STOCK_SUFFIX'
            foreach($part in $suffix.Split([char]92)){
                V-Need ($part-cmatch '\A[A-Za-z0-9_][A-Za-z0-9._+() -]*\z' -and
                    -not $part.EndsWith('.') -and -not $part.EndsWith(' ') -and
                    $part-notmatch '\A(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\.|\z)') 'V_TRACE_STOCK_SUFFIX'
            }
        }
    }
    V-Need ($match-ge0) 'V_TRACE_OUTSIDE'
    return [pscustomobject]@{kind='S';role=[string]$match}
}
# Refusal-only bounded lexical projection for the first known V_TRACE_OUTSIDE.
# No path resolution, file API, raw path output or acceptance change.
function V-TraceOutsideProjection([string]$raw,[string]$tu,$sources){
    V-Need ($raw.Length-gt3 -and $raw.Length-le240 -and
        $raw-cmatch '\A[A-Za-z]:[\\/][A-Za-z0-9._+() \\/-]+\z' -and
        $tu-cin @('src/cfapi_standalone_transport.cpp','tests/test_cfapi_caller_token_metadata.cpp')) 'V_TRACE_DIAG_SCOPE'
    $path=$raw.Replace('/','\')
    $observer=$sources['tests/test_cfapi_caller_token_metadata.cpp'].path
    $header=$sources['src/cfapi_standalone_transport.hpp'].path
    $os='\tests\test_cfapi_caller_token_metadata.cpp'
    $hs='\src\cfapi_standalone_transport.hpp'
    V-Need ($observer-is[string] -and $header-is[string] -and
        $observer.Length-gt$os.Length -and $header.Length-gt$hs.Length -and
        $observer.EndsWith($os,[StringComparison]::OrdinalIgnoreCase) -and
        $header.EndsWith($hs,[StringComparison]::OrdinalIgnoreCase)) 'V_TRACE_DIAG_SCOPE'
    $root=$observer.Substring(0,$observer.Length-$os.Length)
    V-Need ($root.Length-gt3 -and $root.Length-le220 -and
        $root-cmatch '\A[A-Za-z]:\\[A-Za-z0-9._+() \\-]+\z' -and
        [string]::Equals($root,$header.Substring(0,$header.Length-$hs.Length),[StringComparison]::OrdinalIgnoreCase)) 'V_TRACE_DIAG_SCOPE'
    $exact=$root+'\tests\..\src\cfapi_standalone_transport.hpp'
    $scope=if([string]::Equals($path,$exact,[StringComparison]::OrdinalIgnoreCase)){
        if($tu-ceq'tests/test_cfapi_caller_token_metadata.cpp'){'EXACT_OBSERVER_PARENT_HEADER'}
        else{'EXACT_PARENT_HEADER_OTHER_TU'}
    }elseif($path.StartsWith($root+'\tests\',[StringComparison]::OrdinalIgnoreCase)){'STAGE_TESTS'}
    elseif($path.StartsWith($root+'\src\',[StringComparison]::OrdinalIgnoreCase)){'STAGE_SRC'}
    elseif($path.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase)){'STAGE_OTHER'}
    elseif([string]::Equals($path.Substring(0,2),$root.Substring(0,2),[StringComparison]::OrdinalIgnoreCase)){'SOURCE_DRIVE_OTHER'}
    else{'OTHER_DRIVE'}
    $parts=$path.Split([char]92)
    return [pscustomobject]@{scope=$scope;header=[int]([string]::Equals($parts[$parts.Length-1],'cfapi_standalone_transport.hpp',[StringComparison]::OrdinalIgnoreCase));
        dot=[int]($parts-ccontains'.');dotdot=[int]($parts-ccontains'..');forward=[int]($raw.Contains('/'))}
}
function V-TraceOutsideKat{
    $sources=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    $sources.Add('src/cfapi_standalone_transport.cpp',[pscustomobject]@{path='X:\stage\src\cfapi_standalone_transport.cpp'})
    $sources.Add('src/cfapi_standalone_transport.hpp',[pscustomobject]@{path='X:\stage\src\cfapi_standalone_transport.hpp'})
    $sources.Add('tests/test_cfapi_caller_token_metadata.cpp',[pscustomobject]@{path='X:\stage\tests\test_cfapi_caller_token_metadata.cpp'})
    $roots=[string[]]@('Y:\stock\vc','Y:\stock\ucrt','Y:\stock\shared','Y:\stock\um')
    $roles=V-ExactTable
    $cases=@(
        @('X:\stage\tests\..\src\cfapi_standalone_transport.hpp','OBSERVE','EXACT_OBSERVER_PARENT_HEADER',1,0,1,0,'V_TRACE_OUTSIDE'),
        @('x:/stage/tests/../src/CFAPI_STANDALONE_TRANSPORT.HPP','OBSERVE','EXACT_OBSERVER_PARENT_HEADER',1,0,1,1,'V_TRACE_OUTSIDE'),
        @('X:\stage\tests\..\src\cfapi_standalone_transport.hpp','TRANSPORT','EXACT_PARENT_HEADER_OTHER_TU',1,0,1,0,'V_TRACE_OUTSIDE'),
        @('X:\stage\tests\..\src\.\cfapi_standalone_transport.hpp','OBSERVE','STAGE_TESTS',1,1,1,0,'V_TRACE_OUTSIDE'),
        @('X:\stage\tests\..\..\src\cfapi_standalone_transport.hpp','OBSERVE','STAGE_TESTS',1,0,1,0,'V_TRACE_OUTSIDE'),
        @('X:\stage\tests\..\src\foreign.hpp','OBSERVE','STAGE_TESTS',0,0,1,0,'V_TRACE_OUTSIDE'),
        @('X:\stage\src\foreign.hpp','OBSERVE','STAGE_SRC',0,0,0,0,'V_TRACE_OUTSIDE'),
        @('X:\stage\other\cfapi_standalone_transport.hpp','OBSERVE','STAGE_OTHER',1,0,0,0,'V_TRACE_OUTSIDE'),
        @('X:\stageX\tests\..\src\cfapi_standalone_transport.hpp','OBSERVE','SOURCE_DRIVE_OTHER',1,0,1,0,'V_TRACE_OUTSIDE'),
        @('X:\else\foreign.hpp','OBSERVE','SOURCE_DRIVE_OTHER',0,0,0,0,'V_TRACE_OUTSIDE'),
        @('Y:\else\cfapi_standalone_transport.hpp','OBSERVE','OTHER_DRIVE',1,0,0,0,'V_TRACE_OUTSIDE'),
        @('X:\stage\src\cfapi_standalone_transport.hpp','OBSERVE','STAGE_SRC',1,0,0,0,'PROJECT_HEADER'),
        @('Y:\stock\um\Windows.h','OBSERVE','OTHER_DRIVE',0,0,0,0,'STOCK_ROOT_3')
    )
    $outside=0;$project=0;$stock=0;$count=0
    foreach($row in $cases){
        $tu=if($row[1]-ceq'OBSERVE'){'tests/test_cfapi_caller_token_metadata.cpp'}else{'src/cfapi_standalone_transport.cpp'}
        $p=V-TraceOutsideProjection $row[0] $tu $sources
        V-Need ($p.scope-ceq$row[2] -and $p.header-eq$row[3] -and $p.dot-eq$row[4] -and $p.dotdot-eq$row[5] -and $p.forward-eq$row[6]) 'V_TRACE_DIAG_KAT'
        $reason='OK';$r=$null
        try{$r=V-ClassifyIncludePath $row[0] $sources $roots $roles}catch{$reason=$_.Exception.Message}
        if($row[7]-ceq'V_TRACE_OUTSIDE'){
            V-Need ($reason-ceq'V_TRACE_OUTSIDE' -and $null-eq$r) 'V_TRACE_DIAG_KAT';$outside++
        }elseif($row[7]-ceq'PROJECT_HEADER'){
            V-Need ($reason-ceq'OK' -and $r.kind-ceq'P' -and $r.role-ceq'src/cfapi_standalone_transport.hpp') 'V_TRACE_DIAG_KAT';$project++
        }else{
            V-Need ($row[7]-ceq'STOCK_ROOT_3' -and $reason-ceq'OK' -and $r.kind-ceq'S' -and $r.role-ceq'3') 'V_TRACE_DIAG_KAT';$stock++
        }
        $count++
    }
    V-Need ($count-eq13 -and $outside-eq11 -and $project-eq1 -and $stock-eq1) 'V_TRACE_DIAG_KAT'
    return 'FLITZ_CALLER_TOKEN_TRACE_OUTSIDE_KAT projected=13 old_outside=11 old_project=1 old_stock=1 raw=0 acceptance=UNCHANGED'
}
function V-Trace([string]$stdout,[string]$tu,$sources,[string[]]$stockRoots,[bool]$ReportOutside=$false){
    V-Need ($stdout.Length-gt0 -and $stdout.Length-le1048576 -and $sources.Count-eq(V-Profile).count -and
        $sources.ContainsKey($tu) -and $stockRoots.Count-eq4) 'V_TRACE_SCOPE'
    $roles=V-ExactTable
    foreach($r in $roles){V-Need ($sources.ContainsKey($r.path)) 'V_TRACE_SOURCE_ROSTER'}
    for($i=0;$i-lt4;$i++){
        $root=$stockRoots[$i]
        V-Need ($root.Length-gt3 -and $root.Length-le220 -and -not $root.EndsWith('\') -and
            $root-cmatch '\A[A-Za-z]:\\[A-Za-z0-9._+() \\-]+\z') 'V_TRACE_STOCK_ROOT'
        foreach($r in $roles){
            V-Need (-not $sources[$r.path].path.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase)) 'V_TRACE_STOCK_ALIAS'
        }
        for($j=0;$j-lt$i;$j++){
            V-Need (-not [string]::Equals($stockRoots[$i],$stockRoots[$j],[StringComparison]::OrdinalIgnoreCase) -and
                -not $stockRoots[$i].StartsWith($stockRoots[$j]+'\',[StringComparison]::OrdinalIgnoreCase) -and
                -not $stockRoots[$j].StartsWith($stockRoots[$i]+'\',[StringComparison]::OrdinalIgnoreCase)) 'V_TRACE_STOCK_ALIAS'
        }
    }
    $expected=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach($e in (V-ProjectEdges $tu)){V-Need ($expected.Add($e)) 'V_TRACE_EDGE_ROSTER'}
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $headers=[Collections.Generic.List[string]]::new()
    $stack=[string[]]::new(65);$stack[0]='P|'+$tu
    $depth=0;$stock=0;$project=0;$names=0;$count=0
    $sourceName=$tu.Substring($tu.LastIndexOf('/')+1)
    foreach($line in ($stdout -split '\r?\n')){
        $count++
        V-Need ($count-le1024 -and $line.Length-le512 -and $line-cnotmatch '[\x00-\x08\x0b-\x1f]') 'V_TRACE_EXTENT'
        if($line-ceq''){continue}
        if($line-ceq$sourceName){$names++;continue}
        $m=[regex]::Match($line,'\ANote: including file:( +)([A-Za-z]:[\\/][A-Za-z0-9._+() \\/-]+)\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant)
        V-Need $m.Success 'V_TRACE_GRAMMAR'
        $next=$m.Groups[1].Value.Length
        V-Need ($next-ge1 -and $next-le64 -and $next-le($depth+1) -and
            $null-ne$stack[$next-1] -and $stack[$next-1].Length-gt2) 'V_TRACE_DEPTH'
        $parent=$stack[$next-1]
        if($ReportOutside){
            try{$c=V-ClassifyIncludePath $m.Groups[2].Value $sources $stockRoots $roles}
            catch{
                $failure=$_
                if($failure.Exception.Message-ceq'V_TRACE_OUTSIDE'){
                    try{$diag=V-TraceOutsideProjection $m.Groups[2].Value $tu $sources}
                    catch{$diag=[pscustomobject]@{scope='UNAVAILABLE';header=-1;dot=-1;dotdot=-1;forward=-1}}
                    Write-Host ("FLITZ_CALLER_TOKEN_TRACE_OUTSIDE ordinal={0} line={1} depth={2} scope={3} header_leaf={4} dot={5} dotdot={6} forward_separator={7} raw=0 acceptance=UNCHANGED" -f
                        $script:ordinal,$count,$next,$diag.scope,$diag.header,$diag.dot,$diag.dotdot,$diag.forward)
                }
                throw $failure
            }
        }else{
            $c=V-ClassifyIncludePath $m.Groups[2].Value $sources $stockRoots $roles
        }
        if($c.kind-ceq'P'){
            $edge=$parent.Substring(2)+'|'+$c.role
            V-Need ($parent.StartsWith('P|',[StringComparison]::Ordinal) -and
                $expected.Contains($edge) -and $seen.Add($edge)) 'V_TRACE_EDGE'
            $stack[$next]='P|'+$c.role
            $headers.Add($c.role);$project++
        }else{
            V-Need ($c.kind-ceq'S') 'V_TRACE_CLASS'
            $stack[$next]='S|'+$c.role;$stock++
        }
        $depth=$next
    }
    V-Need ($names-eq1 -and $stock-gt0 -and $stock-le1000 -and
        $project-eq$expected.Count -and $seen.SetEquals($expected)) 'V_TRACE_COUNTS'
    return [pscustomobject]@{project=$project;stock=$stock;headers=$headers.ToArray()}
}
function V-CheckIncludes($run,[string]$tu,$sources,[string[]]$stockRoots,$stageChains){
    V-Need ($run.code-eq0 -and $run.errBytes-eq0) 'V_COMPILE_RESULT'
    $report=($run.naturalKnown-is[bool] -and $run.naturalKnown -and $run.dualEof-is[bool] -and $run.dualEof -and
        $run.stdoutReaderClosed-is[bool] -and $run.stdoutReaderClosed -and $run.stderrReaderClosed-is[bool] -and $run.stderrReaderClosed -and
        $run.processClosed-is[bool] -and $run.processClosed -and $run.knownClose-is[bool] -and $run.knownClose -and
        (($script:ordinal-eq0 -and $tu-ceq'src/cfapi_standalone_transport.cpp') -or
         ($script:ordinal-eq1 -and $tu-ceq'tests/test_cfapi_caller_token_metadata.cpp')))
    $trace=V-Trace $run.stdout $tu $sources $stockRoots $report
    foreach($path in $trace.headers){
        $held=$sources[$path]
        Repeat-Chains $stageChains
        V-Need ($null-ne$held.stream -and (Same-Mark $held.mark (Path-Mark $held.path $false))) 'V_TRACE_HELD_MARK'
    }
    Write-Host ("FLITZ_{0}_INCLUDE ordinal={1} project_edges={2} stock={3} held_exact=1 stock_transitive_lexical_only=1" -f
        $script:sourceCustodyMode,$script:ordinal,$trace.project,$trace.stock)
}

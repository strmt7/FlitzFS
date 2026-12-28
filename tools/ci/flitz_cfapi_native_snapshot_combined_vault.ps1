# Original dedicated snapshot-combined own-blob transport. Source only.
# No event/network call by importing this text. The sole fixed17 source
# table is bound to the exact separately reviewed current bootstrap event.
$script:snapshotRoleText=@'
src/cfapi_standalone_transport.cpp|21229|3f05ee1f5791e4ae08c4651aaee59eba186cfec7cb5fbffa8f716144182ddd87|0869efd2b608619da9ef380f597b884e783e99f9|8b6e65e083616a5e61a2179a6d33a4b05a888be9cfdd974847aca52318526d30|CXX|0
src/cfapi_standalone_transport.hpp|4778|ac34c4cd8a2821b284d2635383e31f506798cc774fac25adde7b06a5daceb1a6|9ed0cb42ed6bf34512a28d5ca3e9b32d596d23ea|59177e9c6fa044c9c63aae37f2414724c9b256d89e49d4c53e9fd4a27567d8b6|HEADER|-
src/clean_cold_reopen.hpp|11763|916e8391e0cd8fc20104f6cef1e62a3384983fe95f37957a586443eba535ca91|541d7825d2a20d694c38cadcee7d6d849cbd03dc|cae50f1b9deb59eb21ffcc9d020dd2d846db3c2746f027e602752c474eeed9a2|HEADER|-
src/clean_committed_readonly_snapshot.hpp|12831|c2f41403472e115666b8ed942494cc17ddae6a11e49572a7f7ee25052df43315|1bab7d680c124860fe0f37001125577be8f15cec|e5f6e3403157b59250fd464f0d93aba4dcd014aff025dd3bb716260d67756448|HEADER|-
src/clean_dirty_writeback_journal.hpp|12117|9f360be3e72d6fbf9e525b1570e72566f14e385f1a793f91cf9decfd66c6f063|0d94d29cc6a78d22db09dad3c26119027df85a3f|37e07a00680e343bbd963a68a930bfd7ce3f8903b8c331169c97a334492282e5|HEADER|-
src/clean_generation.hpp|19670|5be41c2d3a12b5da87502998be1091bfc99a6d90b0e157696467e2df0da120b6|5e71251a6ba5e3928dee4bd1fbec582e8e91f514|9f621baf59b466a2906a5ca02613a799efab422f643bcc98dff13fa7072d48bc|HEADER|-
src/clean_generation_recovery.hpp|8254|07e6e4fdc789732be66930cb22de979fd30a4e2acf37938e9c2a8fa42e0e728d|28cc3ff73f1e021f963ebf8ae680043ec9a75c9f|373ec2497e60435f3f88c7ef0903e4cbf29137cf283c34c62b096d77c1e6cd88|HEADER|-
src/clean_logical_digest.hpp|3526|9ce4469982f8df96c2b6463e629358159937812ceaa63e2766363bd207b2426f|5dcb3ffce7441f081b97799c2207029429821fc3|79b1dca9188000e8e54f24935ea8154a351ebbe8f276a24b282d488418f62033|HEADER|-
src/clean_native_committed_snapshot.hpp|1249|4706c98c732c1c685e20024406367a23b6e34e9feffd237587d0e6fdc2672a43|57db069edea0ca20264ed7c64745f64e285cd37c|ff82af44e83c7df7eba4eb3696ac08dfbeff941c972064a61b17cb72ac07bbee|HEADER|-
src/clean_native_persistent_vault.cpp|33347|4af6f61e4692a0d1e235f1580c691fe4204354537aedc236d8dc22d2f5cbab1f|655838855768fbc01e1772d5907be1694a6181c4|24aaeade9f9d587e2c17c082860bb8342ac5db9118415a30ec9fbf60866e272d|CXX|1
src/clean_native_persistent_vault.hpp|2166|df5a9da26121989e64d0de8646e71554abba406bbb57931071ddfe097d1edf45|f06ac3f3a1e524cf4301f54107b431270f1c6b06|13795c05a4d94a70da5bc0aba35c82f6ffb802f2dd5f305a7e8fec343953dbda|HEADER|-
src/clean_persistent_vault_authority.hpp|19006|8b89079e7dbc5ee4a0107cc2691c53575e810cc603e7f59ad70b650ef575d0ab|c93a0e7b91cc6a928ac074ce4551253da322f7b9|9e72f9594f0d1785ceb657a730da75849581f026b3c02462a109f84a14433b80|HEADER|-
src/clean_snapshot_journal_token.hpp|5544|ae785bcc9b4060b065d02854eb921cfa6651d9864291ff35924be0d0043af3e1|edbd0afa69d7d4b33ceef276c5154e49c0741136|5984acdb68f5dcb2803f9c9aa5e818aeaf7c15f0ad0f01fe16530c3291169311|HEADER|-
src/framed_prefix_block_research.hpp|10403|e42cc1798da4b57ba661be7eaf43aa805c3cfcccec2fac1759f11d73c6a9a382|6c5da94dbe06444e6dfb189c1006cddf29638dcd|3b94e4b0cf7da392382a8f978c6ef81b951a86aa4649a6a9f9c68a70d3788684|HEADER|-
tests/test_clean_native_committed_snapshot.cpp|11268|ab6b382cefe96985f5ca775a30d8465435a7e2526967aadca2c7f31191522f00|c8434be06fc8c3bbb790da2f3c250f338fb400ad|c8cc7176514ba322139469c3dbdaf715f5a03b6781bfa4d402818716013fd17f|CXX|4
tests/test_clean_native_persistent_vault.cpp|12947|175cc99955987c4ffaa26d29e92b4171f4eb35bda43f28f8066627c9fadf19e1|7c566da0e7075ed31ca8476eba2f554ea9e6b795|69b8169b875cf19ea90399baf4ebfcb2188a225625707eec171aedfa9737bd3a|CXX|2
tests/test_clean_native_snapshot_journal_producer.cpp|25121|228059712534b4595104d2cc2c3be8fcf8397d7db73ea11167e96a47bb876c11|17b1b5507cb9f8d7da3962ee288fdf0b7af5ce25|29d1ed2051698084288354fa92c341b1f7b7b81ebf0e58fb1ba16314210b9a4a|CXX|3
'@
$script:snapshotRoleText+=[char]10
# Host bootstrap fixes this sole mode before import; never accept an argv-,
# token-, environment- or table-provided selector.
$script:sourceCustodyMode=$script:hostMode
if($script:sourceCustodyMode-cne'SNAPSHOT_COMBINED'){throw 'V_FIXED_MODE'}
$script:vaultHttpKnown=$true;$script:vaultAuxKnown=$true
$script:vaultRequests=0;$script:vaultReceived=0L;$script:vaultStaged=0
$script:vaultSourceBlocked=$false;$script:vaultPendingStage=-1
function V-Need([bool]$good,[string]$reason){if(-not $good){throw $reason}}
function V-Sha([byte[]]$bytes){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()}
function V-Profile{
    V-Need ($script:hostMode-ceq'SNAPSHOT_COMBINED' -and
        $script:sourceCustodyMode-ceq'SNAPSHOT_COMBINED') 'V_FIXED_MODE'
    $fixed=@(
          @('src/cfapi_standalone_transport.cpp','CXX','0'),
          @('src/cfapi_standalone_transport.hpp','HEADER','-'),
          @('src/clean_cold_reopen.hpp','HEADER','-'),
          @('src/clean_committed_readonly_snapshot.hpp','HEADER','-'),
          @('src/clean_dirty_writeback_journal.hpp','HEADER','-'),
          @('src/clean_generation.hpp','HEADER','-'),
          @('src/clean_generation_recovery.hpp','HEADER','-'),
          @('src/clean_logical_digest.hpp','HEADER','-'),
          @('src/clean_native_committed_snapshot.hpp','HEADER','-'),
          @('src/clean_native_persistent_vault.cpp','CXX','1'),
          @('src/clean_native_persistent_vault.hpp','HEADER','-'),
          @('src/clean_persistent_vault_authority.hpp','HEADER','-'),
          @('src/clean_snapshot_journal_token.hpp','HEADER','-'),
          @('src/framed_prefix_block_research.hpp','HEADER','-'),
          @('tests/test_clean_native_committed_snapshot.cpp','CXX','4'),
          @('tests/test_clean_native_persistent_vault.cpp','CXX','2'),
          @('tests/test_clean_native_snapshot_journal_producer.cpp','CXX','3')
    )
    return [pscustomobject]@{count=17;total=215219L;tableBytes=3782;tableSha='015e10da2ecaa0345edf7878cd1fb5b0048e443dcd74110f47937b435e36c24f';text=$script:snapshotRoleText;fixed=$fixed}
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
        $m=[regex]::Match($lines[$i],'\A([A-Za-z0-9._/-]{1,180})\|([1-9][0-9]{0,4})\|([0-9a-f]{64})\|([0-9a-f]{40})\|([0-9a-f]{64})\|(CXX|HEADER)\|(-|[0-4])\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant)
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

# Original maintained native source custody and VAULT-specific historical build.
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
    V-Need ($profile.count-eq17 -and $script:sourceCustodyMode-ceq'SNAPSHOT_COMBINED') 'V_TRACE_UNIT'
    if($tu-ceq'src/cfapi_standalone_transport.cpp'){
        return ,@(
            'src/cfapi_standalone_transport.cpp|src/cfapi_standalone_transport.hpp'
        )
    }
    elseif($tu-ceq'src/clean_native_persistent_vault.cpp'){
        return ,@(
            'src/clean_native_persistent_vault.cpp|src/clean_native_committed_snapshot.hpp',
            'src/clean_native_committed_snapshot.hpp|src/clean_native_persistent_vault.hpp',
            'src/clean_native_persistent_vault.hpp|src/cfapi_standalone_transport.hpp',
            'src/clean_native_persistent_vault.hpp|src/clean_persistent_vault_authority.hpp',
            'src/clean_persistent_vault_authority.hpp|src/clean_cold_reopen.hpp',
            'src/clean_cold_reopen.hpp|src/clean_generation_recovery.hpp',
            'src/clean_generation_recovery.hpp|src/clean_generation.hpp',
            'src/clean_generation.hpp|src/framed_prefix_block_research.hpp',
            'src/clean_cold_reopen.hpp|src/clean_logical_digest.hpp',
            'src/clean_native_committed_snapshot.hpp|src/clean_committed_readonly_snapshot.hpp',
            'src/clean_committed_readonly_snapshot.hpp|src/clean_dirty_writeback_journal.hpp',
            'src/clean_native_committed_snapshot.hpp|src/clean_snapshot_journal_token.hpp'
        )
    }
    elseif($tu-ceq'tests/test_clean_native_persistent_vault.cpp'){
        return ,@(
            'tests/test_clean_native_persistent_vault.cpp|src/clean_native_persistent_vault.hpp',
            'src/clean_native_persistent_vault.hpp|src/cfapi_standalone_transport.hpp',
            'src/clean_native_persistent_vault.hpp|src/clean_persistent_vault_authority.hpp',
            'src/clean_persistent_vault_authority.hpp|src/clean_cold_reopen.hpp',
            'src/clean_cold_reopen.hpp|src/clean_generation_recovery.hpp',
            'src/clean_generation_recovery.hpp|src/clean_generation.hpp',
            'src/clean_generation.hpp|src/framed_prefix_block_research.hpp',
            'src/clean_cold_reopen.hpp|src/clean_logical_digest.hpp'
        )
    }
    elseif($tu-ceq'tests/test_clean_native_snapshot_journal_producer.cpp'){
        return ,@(
            'tests/test_clean_native_snapshot_journal_producer.cpp|src/clean_native_committed_snapshot.hpp',
            'src/clean_native_committed_snapshot.hpp|src/clean_native_persistent_vault.hpp',
            'src/clean_native_persistent_vault.hpp|src/cfapi_standalone_transport.hpp',
            'src/clean_native_persistent_vault.hpp|src/clean_persistent_vault_authority.hpp',
            'src/clean_persistent_vault_authority.hpp|src/clean_cold_reopen.hpp',
            'src/clean_cold_reopen.hpp|src/clean_generation_recovery.hpp',
            'src/clean_generation_recovery.hpp|src/clean_generation.hpp',
            'src/clean_generation.hpp|src/framed_prefix_block_research.hpp',
            'src/clean_cold_reopen.hpp|src/clean_logical_digest.hpp',
            'src/clean_native_committed_snapshot.hpp|src/clean_committed_readonly_snapshot.hpp',
            'src/clean_committed_readonly_snapshot.hpp|src/clean_dirty_writeback_journal.hpp',
            'src/clean_native_committed_snapshot.hpp|src/clean_snapshot_journal_token.hpp'
        )
    }
    elseif($tu-ceq'tests/test_clean_native_committed_snapshot.cpp'){
        return ,@(
            'tests/test_clean_native_committed_snapshot.cpp|src/clean_native_committed_snapshot.hpp',
            'src/clean_native_committed_snapshot.hpp|src/clean_native_persistent_vault.hpp',
            'src/clean_native_persistent_vault.hpp|src/cfapi_standalone_transport.hpp',
            'src/clean_native_persistent_vault.hpp|src/clean_persistent_vault_authority.hpp',
            'src/clean_persistent_vault_authority.hpp|src/clean_cold_reopen.hpp',
            'src/clean_cold_reopen.hpp|src/clean_generation_recovery.hpp',
            'src/clean_generation_recovery.hpp|src/clean_generation.hpp',
            'src/clean_generation.hpp|src/framed_prefix_block_research.hpp',
            'src/clean_cold_reopen.hpp|src/clean_logical_digest.hpp',
            'src/clean_native_committed_snapshot.hpp|src/clean_committed_readonly_snapshot.hpp',
            'src/clean_committed_readonly_snapshot.hpp|src/clean_dirty_writeback_journal.hpp',
            'src/clean_native_committed_snapshot.hpp|src/clean_snapshot_journal_token.hpp'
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
function V-Trace([string]$stdout,[string]$tu,$sources,[string[]]$stockRoots){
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
        $c=V-ClassifyIncludePath $m.Groups[2].Value $sources $stockRoots $roles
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
    $trace=V-Trace $run.stdout $tu $sources $stockRoots
    foreach($path in $trace.headers){
        $held=$sources[$path]
        Repeat-Chains $stageChains
        V-Need ($null-ne$held.stream -and (Same-Mark $held.mark (Path-Mark $held.path $false))) 'V_TRACE_HELD_MARK'
    }
    Write-Host ("FLITZ_{0}_INCLUDE ordinal={1} project_edges={2} stock={3} held_exact=1 stock_transitive_lexical_only=1" -f
        $script:sourceCustodyMode,$script:ordinal,$trace.project,$trace.stock)
}

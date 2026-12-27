# Original maintained fixed EMIT synthetic callback continuation hosted engineering bootstrap, source only.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$script:utf8=[Text.UTF8Encoding]::new($false,$true)
function Require([bool]$good,[string]$reason){if(-not $good){throw $reason}}
function Sha([byte[]]$bytes){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()}
function Path-MarkRaw([string]$path,[bool]$directory){
    $f=Get-Item -LiteralPath $path -ErrorAction Stop
    Require ($f.PSIsContainer -eq $directory -and ([long]$f.Attributes -band 0x455640L) -eq 0) 'PATH_CLASS'
    Require ([string]::Equals($f.FullName,$path,[StringComparison]::OrdinalIgnoreCase)) 'PATH_NAME'
    if($directory){return [pscustomobject]@{bytes=0L;created=$f.CreationTimeUtc.Ticks;write=0L;attrs=[long]$f.Attributes}}
    [pscustomobject]@{bytes=[long]$f.Length;created=$f.CreationTimeUtc.Ticks;write=$f.LastWriteTimeUtc.Ticks;attrs=[long]$f.Attributes}
}
function Same-Mark($a,$b){
    $a.bytes-eq$b.bytes -and $a.created-eq$b.created -and $a.write-eq$b.write -and $a.attrs-eq$b.attrs
}
function Fixed-LexicalPath([string]$path){
    Require ($path.Length-ge3 -and $path.Length-le240 -and
             $path-cmatch'\A[A-Za-z]:\\(?:[A-Za-z0-9._+() -]+\\)*[A-Za-z0-9._+() -]*\z') 'PATH_LEXICAL'
    $p=[IO.Path]::GetFullPath($path)
    Require ([string]::Equals($p,$path,[StringComparison]::OrdinalIgnoreCase)) 'PATH_LEXICAL'
    return $p
}
function Dir-Chain([string]$path){
    $p=Fixed-LexicalPath $path
    $names=[Collections.Generic.List[string]]::new()
    $rootFound=$false
    # Discover only lexical parent names first. No filesystem observation
    # precedes validation of the root and every ancestor in root-to-leaf order.
    for($i=0;$i-lt32;$i++){
        $names.Add($p)
        $parent=[IO.Directory]::GetParent($p)
        if($null-eq$parent){
            Require ($p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
            $rootFound=$true;break
        }
        $p=Fixed-LexicalPath $parent.FullName
    }
    Require $rootFound 'DIRECTORY_CAP'
    $all=[Collections.Generic.List[object]]::new()
    for($i=$names.Count-1;$i-ge0;$i--){
        $name=$names[$i]
        $all.Add([pscustomobject]@{path=$name;mark=(Path-MarkRaw $name $true)})
    }
    return ,$all.ToArray()
}
function Path-Mark([string]$path,[bool]$directory){
    $p=Fixed-LexicalPath $path
    $parent=[IO.Directory]::GetParent($p)
    if($null-ne$parent){
        $null=Dir-Chain $parent.FullName
    }else{
        Require ($directory -and $p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
    }
    # The leaf is observed only after the closed root-to-parent walk.
    return Path-MarkRaw $p $directory
}
function Repeat-Chains($chains){
    $previous=$null
    foreach($r in $chains){
        $p=Fixed-LexicalPath $r.path
        $parent=[IO.Directory]::GetParent($p)
        if($null-eq$parent){
            Require ($p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
        }else{
            Require ($null-ne$previous -and
                     [string]::Equals($previous,$parent.FullName,[StringComparison]::OrdinalIgnoreCase)) 'DIRECTORY_ORDER'
        }
        Require (Same-Mark $r.mark (Path-MarkRaw $p $true)) 'DIRECTORY_REPEAT'
        $previous=$p
    }
}
# Same closed event and own immutable REST relation as flitz_immutable_push_path.py R1.
# No event path list is inferred from missing fields. Only fixed scopes are accepted.
$script:eventClose=$true
$script:eventCap=2097152
function E-Oid([object]$value,[int]$width){
    $value -is [string] -and $value -cmatch ('\A[a-f0-9]{'+$width+'}\z') -and $value -cne ('0'*$width)
}
function E-Scope($scope){
    Require ($scope.repository -is [string] -and $scope.repository -cin @('strmt7/FlitzZip','strmt7/FlitzFS','strmt7/FlitzRAM') -and
        $scope.workflow -is [string] -and $scope.workflow -cmatch '\A\.github/workflows/[a-z0-9][a-z0-9_-]{0,127}\.ya?ml\z') 'EVENT_REST_SCOPE'
    $width=if($scope.repository-ceq'strmt7/FlitzRAM'){64}else{40}
    Require ((E-Oid $scope.before $width) -and (E-Oid $scope.head $width) -and $scope.before-cne$scope.head) 'EVENT_REST_SCOPE'
    return $width
}
function E-Url($scope){
    [void](E-Scope $scope)
    return ('https://api.github.com/repos/'+$scope.repository+'/commits/'+$scope.head+'?per_page=2&page=1')
}
function E-Get([System.Text.Json.JsonElement]$node,[string]$name){
    Require ($node.ValueKind-eq[System.Text.Json.JsonValueKind]::Object) 'EVENT_JSON_OBJECT'
    $value=[System.Text.Json.JsonElement]::new()
    Require ($node.TryGetProperty($name,[ref]$value)) 'EVENT_JSON_FIELD'
    return $value
}
function E-Has([System.Text.Json.JsonElement]$node,[string]$name){
    Require ($node.ValueKind-eq[System.Text.Json.JsonValueKind]::Object) 'EVENT_JSON_OBJECT'
    $value=[System.Text.Json.JsonElement]::new()
    return $node.TryGetProperty($name,[ref]$value)
}
function E-String([System.Text.Json.JsonElement]$node,[string]$name){
    $value=E-Get $node $name
    Require ($value.ValueKind-eq[System.Text.Json.JsonValueKind]::String) 'EVENT_JSON_STRING'
    return $value.GetString()
}
function E-Flag([System.Text.Json.JsonElement]$node,[string]$name,[bool]$expected){
    $value=E-Get $node $name
    $kind=if($expected){[System.Text.Json.JsonValueKind]::True}else{[System.Text.Json.JsonValueKind]::False}
    return ($value.ValueKind-eq$kind)
}
function E-Number([System.Text.Json.JsonElement]$node,[string]$name){
    $value=E-Get $node $name;$n=0
    Require ($value.ValueKind-eq[System.Text.Json.JsonValueKind]::Number -and $value.TryGetInt32([ref]$n)) 'REST_STATS'
    return $n
}
function E-Only([System.Text.Json.JsonElement]$node,[string]$why){
    Require ($node.ValueKind-eq[System.Text.Json.JsonValueKind]::Array -and $node.GetArrayLength()-eq1) $why
    $only=[System.Text.Json.JsonElement]::new();$count=0
    foreach($item in $node.EnumerateArray()){$only=$item;$count++}
    Require ($count-eq1 -and $only.ValueKind-eq[System.Text.Json.JsonValueKind]::Object) $why
    return $only
}
function E-Shape([System.Text.Json.JsonElement]$root){
    $stack=[Collections.Generic.Stack[object]]::new();$stack.Push(@($root,0));$count=0
    while($stack.Count-gt0){
        $row=$stack.Pop();$node=[System.Text.Json.JsonElement]$row[0];$depth=[int]$row[1]
        $count++;Require ($count-le40000 -and $depth-le32) 'EVENT_JSON_BUDGET'
        if($node.ValueKind-eq[System.Text.Json.JsonValueKind]::Object){
            $names=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
            foreach($prop in $node.EnumerateObject()){
                Require ($prop.Name.Length-le512 -and $names.Add($prop.Name)) 'EVENT_JSON_DUPLICATE'
                Require ($stack.Count-lt40000) 'EVENT_JSON_BUDGET'
                $stack.Push(@($prop.Value,($depth+1)))
            }
        }elseif($node.ValueKind-eq[System.Text.Json.JsonValueKind]::Array){
            foreach($value in $node.EnumerateArray()){
                Require ($stack.Count-lt40000) 'EVENT_JSON_BUDGET'
                $stack.Push(@($value,($depth+1)))
            }
        }elseif($node.ValueKind-eq[System.Text.Json.JsonValueKind]::String){
            Require ($node.GetString().Length-le$script:eventCap) 'EVENT_JSON_STRING'
        }elseif($node.ValueKind-eq[System.Text.Json.JsonValueKind]::Number){
            Require ([double]::IsFinite($node.GetDouble())) 'EVENT_JSON_NUMBER'
        }
    }
    Require ($root.ValueKind-eq[System.Text.Json.JsonValueKind]::Object) 'EVENT_JSON_OBJECT'
}
function E-CheckEvent([System.Text.Json.JsonElement]$row,$scope){
    [void](E-Scope $scope)
    $repo=E-Get $row 'repository';$owner=E-Get $repo 'owner';$sender=E-Get $row 'sender'
    Require ((E-String $row 'before')-ceq$scope.before -and (E-String $row 'after')-ceq$scope.head -and
        (E-String $row 'ref')-ceq'refs/heads/main' -and (E-Flag $row 'created' $false) -and
        (E-Flag $row 'forced' $false) -and (E-Flag $row 'deleted' $false) -and
        (E-String $repo 'full_name')-ceq$scope.repository -and (E-Flag $repo 'private' $false) -and
        (E-String $owner 'login')-ceq'strmt7' -and (E-String $sender 'login')-ceq'strmt7') 'EVENT_EXACT'
    $commit=E-Only (E-Get $row 'commits') 'EVENT_SINGLE_COMMIT';$head=E-Get $row 'head_commit'
    Require ((E-String $commit 'id')-ceq$scope.head -and (E-String $head 'id')-ceq$scope.head -and
        (E-Flag $commit 'distinct' $true) -and (E-Flag $head 'distinct' $true)) 'EVENT_SINGLE_COMMIT'
    foreach($item in @($commit,$head)){
        foreach($key in @('added','removed','modified')){
            Require (-not (E-Has $item $key)) 'EVENT_PATH_ARRAY_SHAPE'
        }
    }
    return 'DOCUMENTED_PATH_ARRAY_ABSENCE_REQUIRES_REST_PROOF'
}
function E-CheckCommit([System.Text.Json.JsonElement]$row,$scope){
    $width=E-Scope $scope;$base='https://api.github.com/repos/'+$scope.repository
    $commit=E-Get $row 'commit';$tree=E-Get $commit 'tree';$treeSha=E-String $tree 'sha'
    Require ((E-String $row 'sha')-ceq$scope.head -and (E-String $row 'url')-ceq($base+'/commits/'+$scope.head) -and
        (E-String $commit 'url')-ceq($base+'/git/commits/'+$scope.head)) 'REST_COMMIT'
    Require ((E-Oid $treeSha $width) -and (E-String $tree 'url')-ceq($base+'/git/trees/'+$treeSha)) 'REST_TREE'
    $parent=E-Only (E-Get $row 'parents') 'REST_PARENT'
    Require ((E-String $parent 'sha')-ceq$scope.before -and
        (E-String $parent 'url')-ceq($base+'/commits/'+$scope.before)) 'REST_PARENT'
    $item=E-Only (E-Get $row 'files') 'REST_FILE_COUNT';$blob=E-String $item 'sha'
    Require ((E-String $item 'filename')-ceq$scope.workflow -and (E-String $item 'status')-ceq'modified' -and
        -not (E-Has $item 'previous_filename') -and (E-Oid $blob $width)) 'REST_FILE'
    $add=E-Number $item 'additions';$del=E-Number $item 'deletions';$changes=E-Number $item 'changes'
    $stats=E-Get $row 'stats'
    Require ($add-ge0 -and $add-le2000000 -and $del-ge0 -and $del-le2000000 -and
        $changes-gt0 -and $changes-le2000000 -and $changes-eq($add+$del) -and
        (E-Number $stats 'additions')-eq$add -and (E-Number $stats 'deletions')-eq$del -and
        (E-Number $stats 'total')-eq$changes) 'REST_STATS'
    return [pscustomobject]@{tree=$treeSha;blob=$blob;additions=$add;deletions=$del;changes=$changes}
}
function E-Validate([byte[]]$bytes,[int]$count,[string]$kind,$scope){
    Require ($count-gt0 -and $count-le$bytes.Length -and $count-le$script:eventCap) 'EVENT_JSON_EXTENT'
    Require (-not ($count-ge3 -and $bytes[0]-eq239 -and $bytes[1]-eq187 -and $bytes[2]-eq191)) 'EVENT_JSON_BOM'
    $options=[System.Text.Json.JsonDocumentOptions]::new();$options.MaxDepth=32
    $options.AllowTrailingCommas=$false;$options.CommentHandling=[System.Text.Json.JsonCommentHandling]::Disallow
    $doc=$null
    try{
        $doc=[System.Text.Json.JsonDocument]::Parse([System.ReadOnlyMemory[byte]]::new($bytes,0,$count),$options)
        E-Shape $doc.RootElement
        if($kind-ceq'EVENT'){$answer=E-CheckEvent $doc.RootElement $scope}
        elseif($kind-ceq'COMMIT'){$answer=E-CheckCommit $doc.RootElement $scope}
        else{throw 'EVENT_JSON_KIND'}
    }finally{
        if($null-ne$doc){try{$doc.Dispose()}catch{$script:eventClose=$false}}
    }
    Require $script:eventClose 'EVENT_MANAGED_RETIRE'
    return $answer
}
function E-ReadEvent([string]$path,$scope){
    $mark=Path-Mark $path $false
    Require ($mark.bytes-gt0 -and $mark.bytes-le1048576) 'EVENT_EXTENT'
    $bytes=[byte[]]::new([int]$mark.bytes);$stream=$null
    try{
        $stream=[IO.FileStream]::new($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
        Require ($stream.Length-eq$mark.bytes -and (Same-Mark $mark (Path-Mark $path $false))) 'EVENT_REPEAT'
        $stream.ReadExactly($bytes,0,$bytes.Length)
        Require ($stream.ReadByte()-eq-1 -and $stream.Length-eq$mark.bytes -and (Same-Mark $mark (Path-Mark $path $false))) 'EVENT_REPEAT'
        $answer=E-Validate $bytes $bytes.Length 'EVENT' $scope
    }finally{
        try{[Array]::Clear($bytes,0,$bytes.Length)}catch{$script:eventClose=$false}
        if($null-eq$stream){$script:eventClose=$false}else{try{$stream.Dispose()}catch{$script:eventClose=$false}}
    }
    Require ($script:eventClose -and $answer-ceq'DOCUMENTED_PATH_ARRAY_ABSENCE_REQUIRES_REST_PROOF') 'EVENT_MANAGED_RETIRE'
}
function E-Header($headers,[string]$name,[bool]$required=$false){
    [Collections.Generic.IEnumerable[string]]$values=$null
    $present=$headers.TryGetValues($name,[ref]$values)
    if(-not $present){Require (-not $required) 'EVENT_REST_HEADER';return $null}
    $list=[Collections.Generic.List[string]]::new()
    foreach($value in $values){
        Require ($value -is [string] -and $list.Count-eq0) 'EVENT_REST_HEADER'
        $list.Add($value)
    }
    Require ($list.Count-eq1) 'EVENT_REST_HEADER'
    return $list[0]
}
function E-Metadata($scope,[int]$status,[string]$url,[string]$contentType,[object]$encoding,[bool]$link){
    Require ($status-eq200 -and $url-ceq(E-Url $scope) -and $contentType.Trim().ToLowerInvariant() -cin @(
        'application/json','application/json;charset=utf-8','application/json; charset=utf-8','application/vnd.github+json',
        'application/vnd.github+json;charset=utf-8','application/vnd.github+json; charset=utf-8') -and
        ($null-eq$encoding -or $encoding-ceq'identity') -and -not $link) 'REST_METADATA'
}
function E-ProveRest($scope,[string]$token){
    $url=E-Url $scope
    Require ($token.Length-ge1 -and $token.Length-le1024 -and $token -cmatch '\A[!-~]+\z') 'EVENT_REST_TOKEN'
    $cap=$script:eventCap;$bytes=[byte[]]::new($cap+1)
    $handler=$null;$client=$null;$request=$null;$response=$null;$cancel=$null
    try{
        $cancel=[Threading.CancellationTokenSource]::new();$cancel.CancelAfter([TimeSpan]::FromSeconds(30))
        $handler=[Net.Http.HttpClientHandler]::new()
        $handler.AllowAutoRedirect=$false;$handler.UseProxy=$false;$handler.UseCookies=$false
        $handler.UseDefaultCredentials=$false;$handler.AutomaticDecompression=[Net.DecompressionMethods]::None
        $handler.MaxResponseHeadersLength=64;$handler.MaxConnectionsPerServer=1
        $client=[Net.Http.HttpClient]::new($handler,$false);$client.Timeout=[TimeSpan]::FromSeconds(30)
        $request=[Net.Http.HttpRequestMessage]::new([Net.Http.HttpMethod]::Get,[Uri]::new($url,[UriKind]::Absolute))
        $request.Headers.Authorization=[Net.Http.Headers.AuthenticationHeaderValue]::new('Bearer',$token)
        foreach($pair in @(@('Accept','application/vnd.github+json'),@('Accept-Encoding','identity'),
            @('User-Agent','Flitz-private-push-path-proof'),@('X-GitHub-Api-Version','2022-11-28'))){
            Require ($request.Headers.TryAddWithoutValidation($pair[0],$pair[1])) 'EVENT_REST_HEADER'
        }
        $response=$client.SendAsync($request,[Net.Http.HttpCompletionOption]::ResponseHeadersRead,$cancel.Token).GetAwaiter().GetResult()
        Require ($null-ne$response -and $null-ne$response.RequestMessage -and $null-ne$response.Content) 'EVENT_REST_RESPONSE'
        $contentType=E-Header $response.Content.Headers 'Content-Type' $true
        $encoding=E-Header $response.Content.Headers 'Content-Encoding'
        E-Metadata $scope ([int]$response.StatusCode) $response.RequestMessage.RequestUri.AbsoluteUri $contentType $encoding ($response.Headers.Contains('Link'))
        $declared=E-Header $response.Content.Headers 'Content-Length'
        Require ($null-eq$declared -or ($declared-cmatch'\A[0-9]{1,10}\z' -and [long]$declared-gt0 -and [long]$declared-le$cap)) 'EVENT_REST_LENGTH'
        # HttpResponseMessage owns HttpContent and its cached read stream. Dispose
        # that single owner below, not the stream separately or twice.
        $stream=$response.Content.ReadAsStreamAsync($cancel.Token).GetAwaiter().GetResult()
        $count=0;$eof=$false
        while($count-lt$bytes.Length){
            Require (-not $cancel.IsCancellationRequested) 'EVENT_REST_DEADLINE'
            $take=[int][Math]::Min(65536,$bytes.Length-$count)
            $got=$stream.ReadAsync($bytes,$count,$take,$cancel.Token).GetAwaiter().GetResult()
            Require ($got-ge0 -and $got-le$take) 'EVENT_REST_READ'
            if($got-eq0){$eof=$true;break}
            $count+=$got
        }
        Require ($eof -and $count-gt0 -and $count-le$cap -and -not $cancel.IsCancellationRequested -and
            ($null-eq$declared -or $count-eq[long]$declared)) 'EVENT_REST_EXTENT'
        $answer=E-Validate $bytes $count 'COMMIT' $scope
    }finally{
        try{[Array]::Clear($bytes,0,$bytes.Length)}catch{$script:eventClose=$false}
        if($null-eq$cancel -or $null-eq$handler -or $null-eq$client -or $null-eq$request -or $null-eq$response){$script:eventClose=$false}
        foreach($resource in @($response,$request,$client,$handler,$cancel)){
            if($null-ne$resource){try{$resource.Dispose()}catch{$script:eventClose=$false}}
        }
    }
    Require $script:eventClose 'EVENT_MANAGED_RETIRE'
    return $answer
}
function B-TokenAbsent{
    ($null-eq[Environment]::GetEnvironmentVariable('FLITZ_EVENT_TOKEN')) -and
        -not(Test-Path -LiteralPath 'Env:FLITZ_EVENT_TOKEN')
}
function B-RemoveToken{
    # Process-only provider assignment removes the entry. On PowerShell 7.5+
    # a .NET string parameter receiving ordinary $null can instead retain
    # an empty entry; empty is not accepted as absence here.
    $env:FLITZ_EVENT_TOKEN=$null
    Require (B-TokenAbsent) 'EVENT_TOKEN_ENV_RETIRE'
}
function B-EnvRemovalKat{
    Require ($null-eq[Environment]::GetEnvironmentVariable('FLITZ_VAULT_ENV_KAT') -and
             -not(Test-Path -LiteralPath 'Env:FLITZ_VAULT_ENV_KAT')) 'EVENT_ENV_KAT_ABSENT'
    try{
        $env:FLITZ_VAULT_ENV_KAT=''
        $probe=[Environment]::GetEnvironmentVariable('FLITZ_VAULT_ENV_KAT')
        Require ($null-ne$probe -and $probe.Length-eq0 -and
                 (Test-Path -LiteralPath 'Env:FLITZ_VAULT_ENV_KAT')) 'EVENT_ENV_KAT_EMPTY'
        $env:FLITZ_VAULT_ENV_KAT='FIXTURE'
        Require ([Environment]::GetEnvironmentVariable('FLITZ_VAULT_ENV_KAT')-ceq'FIXTURE' -and
                 (Test-Path -LiteralPath 'Env:FLITZ_VAULT_ENV_KAT')) 'EVENT_ENV_KAT_VALUE'
        $env:FLITZ_VAULT_ENV_KAT=$null
        Require ($null-eq[Environment]::GetEnvironmentVariable('FLITZ_VAULT_ENV_KAT') -and
                 -not(Test-Path -LiteralPath 'Env:FLITZ_VAULT_ENV_KAT')) 'EVENT_ENV_KAT_REMOVE'
    }finally{
        $probe=$null
        $env:FLITZ_VAULT_ENV_KAT=$null
        Require ($null-eq[Environment]::GetEnvironmentVariable('FLITZ_VAULT_ENV_KAT') -and
                 -not(Test-Path -LiteralPath 'Env:FLITZ_VAULT_ENV_KAT')) 'EVENT_ENV_KAT_RETIRE'
    }
    Write-Host 'FLITZ_VAULT_PROCESS_ENV_KAT empty_present=1 dummy_present=1 removed_null=1 removed_absent=1 final_absent=1 raw=0'
}
# Fixed synthetic typed relation controls; no event read or HTTP request.
function E-KatBytes($value){
    return ,($script:utf8.GetBytes((ConvertTo-Json -InputObject $value -Depth 16 -Compress)))
}
function E-KatRefuse([string]$reason,[byte[]]$body,[string]$kind,$scope){
    $refused=$false
    try{[void](E-Validate $body $body.Length $kind $scope)}catch{
        Require ($_.Exception.Message-ceq$reason) 'EVENT_KAT_REASON'
        $refused=$true
    }
    Require ($refused -and $script:eventClose) 'EVENT_KAT_REFUSAL'
}
function E-KatRefuseMetadata($scope){
    $refused=$false
    try{E-Metadata $scope 200 (E-Url $scope) 'application/json' $null $true}catch{
        Require ($_.Exception.Message-ceq'REST_METADATA') 'EVENT_KAT_REASON'
        $refused=$true
    }
    Require ($refused -and $script:eventClose) 'EVENT_KAT_REFUSAL'
}
function E-Kat{
    $positive=0;$negative=0
    foreach($repo in @('strmt7/FlitzZip','strmt7/FlitzFS','strmt7/FlitzRAM')){
        $width=if($repo-ceq'strmt7/FlitzRAM'){64}else{40}
        $scope=@{repository=$repo;workflow='.github/workflows/flitz-fixture.yml';before=('1'*$width);head=('2'*$width)}
        $base='https://api.github.com/repos/'+$repo
        $event=@{before=$scope.before;after=$scope.head;ref='refs/heads/main';created=$false;forced=$false;deleted=$false
            repository=@{full_name=$repo;private=$false;owner=@{login='strmt7'}};sender=@{login='strmt7'}
            commits=@(@{id=$scope.head;distinct=$true});head_commit=@{id=$scope.head;distinct=$true}}
        $tree=('3'*$width);$blob=('4'*$width)
        $rest=@{sha=$scope.head;url=($base+'/commits/'+$scope.head)
            commit=@{url=($base+'/git/commits/'+$scope.head);tree=@{sha=$tree;url=($base+'/git/trees/'+$tree)}}
            parents=@(@{sha=$scope.before;url=($base+'/commits/'+$scope.before)})
            files=@(@{sha=$blob;filename=$scope.workflow;status='modified';additions=7;deletions=2;changes=9;patch='SYNTHETIC IGNORE'})
            stats=@{additions=7;deletions=2;total=9}}
        $e=E-KatBytes $event;$r=E-KatBytes $rest
        Require ((E-Validate $e $e.Length 'EVENT' $scope)-ceq'DOCUMENTED_PATH_ARRAY_ABSENCE_REQUIRES_REST_PROOF') 'EVENT_KAT_POSITIVE'
        E-Metadata $scope 200 (E-Url $scope) 'application/json; charset=utf-8' $null $false
        $p=E-Validate $r $r.Length 'COMMIT' $scope
        Require ($p.tree-ceq$tree -and $p.blob-ceq$blob -and $p.additions-eq7 -and $p.deletions-eq2 -and $p.changes-eq9) 'EVENT_KAT_POSITIVE'
        $positive+=2
        foreach($which in @('commits','head_commit')){
            $item=if($which-ceq'commits'){$event.commits[0]}else{$event.head_commit}
            foreach($key in @('added','removed','modified')){
                $item[$key]=@()
                try{
                    $bad=E-KatBytes $event
                    E-KatRefuse 'EVENT_PATH_ARRAY_SHAPE' $bad 'EVENT' $scope
                    $negative++
                }finally{$item.Remove($key)}
            }
        }
        $event.forced=$true
        try{
            $bad=E-KatBytes $event
            E-KatRefuse 'EVENT_EXACT' $bad 'EVENT' $scope
            $negative++
        }finally{$event.forced=$false}
        $rest.files[0].filename='.github/workflows/other.yml'
        try{
            $bad=E-KatBytes $rest
            E-KatRefuse 'REST_FILE' $bad 'COMMIT' $scope
            $negative++
        }finally{$rest.files[0].filename=$scope.workflow}
        $rest.files[0].status='renamed'
        try{
            $bad=E-KatBytes $rest
            E-KatRefuse 'REST_FILE' $bad 'COMMIT' $scope
            $negative++
        }finally{$rest.files[0].status='modified'}
        E-KatRefuseMetadata $scope
        $negative++
        $bad=$script:utf8.GetBytes('{"a":1,"a":2}')
        E-KatRefuse 'EVENT_JSON_DUPLICATE' $bad 'EVENT' $scope
        $negative++
    }
    Require ($positive-eq6 -and $negative-eq33 -and $script:eventClose) 'EVENT_KAT_COUNT'
    Write-Host 'FLITZ_IMMUTABLE_PUSH_PS_R1 synthetic_positive=6 refused=33 network=0 raw=0'
}
$script:phase='START';$script:ordinal=-1
$script:held=[Collections.Generic.List[object]]::new()
$script:owned=[Collections.Generic.List[object]]::new()
$script:paths=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$script:openKnown=$true;$script:auxClosed=$true;$script:localRetired=$true;$script:closed=$false
$script:firstBytes=0L;$script:hashes=0;$script:hashBytes=0L
$script:directCount=0;$script:directBytes=0L;$script:unknownDirect=$false
$script:buildWatch=[Diagnostics.Stopwatch]::StartNew()
$script:hostMode='EMIT';$script:closeAttempted=$false;$script:namedMarksRepeated=$false
$script:bootstrapEventProved=$false;$script:bootstrapBlocked=$false
$script:bootstrapHttpKnown=$true;$script:bootstrapAuxKnown=$true
$script:bootstrapRequests=0;$script:bootstrapBytes=0L
# Fixed literal role table inserted only after exact current publication.
$script:bootstrapActorRoles=@(
    [pscustomobject]@{path='tools/ci/flitz_cfapi_native_host.ps1';bytes=28672;sha='d977f15399d5748bb042fd14def198e25eb477b6a3e1cfc02e23b79563bde18c';git='050405e6ed6a45821c90c82ad84b7e03f2c3047b';git256='42ede7fd484c3fd89717daeb847ee7ce8fa9a3b15d31641163e6562dd310a176'},
    [pscustomobject]@{path='tools/ci/flitz_cfapi_native_vault.ps1';bytes=59489;sha='199ae6b24666699c8daccf228c26a017772e50d440e208cba8d8bf78facb9749';git='550765b1e17a25779b3f6d3c996cca2993e784f6';git256='e8f7693deff4389f7b46a6f6a5b682523e70c112de0f3dea8a5e5d48a8e3fe28'},
    [pscustomobject]@{path='tools/ci/flitz_cfapi_native_cold_ingest.ps1';bytes=107260;sha='2684e51f4019ecf3bf450080da0d7590b7164140832d09194a6df73a17cd5940';git='81d770788b1bba99081fcaf55f11c53a28ec31a2';git256='1a7053e5d76e338790fea87dc621793370d4fa6561f4cce9882852f7446a5f5a'},
    [pscustomobject]@{path='tools/ci/flitz_cfapi_native_emit_receipt.ps1';bytes=32404;sha='164f841ef520d7a8e0f43a8c4fc822608d1131292f81d70be5dbf2fe79483e2a';git='45d2189278e48585bf97d3bedcc013166e674ab8';git256='dc8fb8de843d419d6eaf7d341555d92b0add462b768a6c4fc1dd43fb0ec089e5'}
)
$script:bootstrapActorBytes=227825
function Held-Digest($r){
    $stream=$r.stream;$extent=$r.mark.bytes
    Repeat-Chains $r.parents
    Require ($extent -gt 0 -and $extent -le $r.cap -and $stream.Length-eq$extent -and
             (Same-Mark $r.mark (Path-Mark $r.path $false))) 'HELD_GEOMETRY'
    Require ($script:hashes -lt 479 -and $script:hashBytes -le (2147483648L-$extent)) 'HASH_CAP'
    $script:hashes++;$script:hashBytes+=$extent
    $stream.Position=0;$buf=[byte[]]::new(65536)
    $hash=$null;$script:auxClosed=$false
    try{
        $hash=[Security.Cryptography.IncrementalHash]::CreateHash([Security.Cryptography.HashAlgorithmName]::SHA256)
        $left=$extent
        while($left -gt 0){
            $take=[int][Math]::Min($left,$buf.Length)
            $stream.ReadExactly($buf,0,$take);$hash.AppendData($buf,0,$take);$left-=$take
        }
        Require ($stream.ReadByte()-eq -1 -and $stream.Length-eq$extent) 'HELD_EOF'
        $digest=[Convert]::ToHexString($hash.GetHashAndReset()).ToLowerInvariant()
    }finally{
        $cleared=$false;$hashClosed=$false
        try{[Array]::Clear($buf,0,$buf.Length);$cleared=$true}catch{}
        try{if($null-ne$hash){$hash.Dispose();$hashClosed=$true}}catch{}
        if($cleared -and $hashClosed){$script:auxClosed=$true}
    }
    Require $script:auxClosed 'AUXILIARY_RETIRE'
    Repeat-Chains $r.parents
    Require (Same-Mark $r.mark (Path-Mark $r.path $false)) 'HELD_REPEAT_MARK'
    return $digest
}
function Open-Role([string]$role,[string]$path,[long]$cap,[long]$bytes=0,[string]$sha=''){
    Require ($script:held.Count -lt 46 -and $cap -gt 0 -and $cap -le 67108864L) 'ROLE_CAP'
    $p=Fixed-LexicalPath $path
    $parent=[IO.Directory]::GetParent($p)
    Require ($null-ne$parent) 'ROLE_PARENT'
    $parents=Dir-Chain $parent.FullName
    $m=Path-Mark $path $false
    Require ($m.bytes -gt 0 -and $m.bytes -le $cap -and ($bytes -eq 0 -or $m.bytes -eq $bytes)) 'ROLE_EXTENT'
    $r=[pscustomobject]@{role=$role;path=$path;mark=$m;parents=$parents;cap=$cap;stream=$null;sha=''}
    Require ($script:firstBytes -le (268435456L-$m.bytes) -and $script:paths.Add($path)) 'ROLE_AGGREGATE'
    $script:firstBytes+=$m.bytes
    $script:held.Add($r);$script:owned.Add($r)
    $script:openKnown=$false
    Repeat-Chains $r.parents
    Require (Same-Mark $r.mark (Path-Mark $r.path $false)) 'ROLE_PREOPEN_MARK'
    $r.stream=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    $script:openKnown=$true
    $r.sha=Held-Digest $r
    if($bytes -gt 0){Require ($r.sha -ceq $sha) 'ROLE_PIN'}
    $class=if($bytes -gt 0){'PRIOR_EXACT'}else{'OBSERVED_NOMINAL'}
    Write-Host ("CFAPI_STANDALONE_HELD role={0} bytes={1} sha256={2} class={3}" -f $role,$m.bytes,$r.sha,$class)
    return $r
}
function Repeat-Roles{
    foreach($r in $script:held){Require ((Held-Digest $r) -ceq $r.sha) 'ROLE_REPEAT'}
}
function B-ActorExtent([int]$index,$role){
    $paths=@('tools/ci/flitz_cfapi_native_host.ps1','tools/ci/flitz_cfapi_native_vault.ps1','tools/ci/flitz_cfapi_native_cold_ingest.ps1','tools/ci/flitz_cfapi_native_emit_receipt.ps1')
    $extents=@(28672,59489,107260,32404)
    Require ($index-ge0 -and $index-lt4 -and $role-is[pscustomobject] -and
        $role.path-ceq$paths[$index] -and $role.bytes-eq$extents[$index]) 'B_ACTOR_ROLE_EXTENT'
}
function B-CheckActorBody([int]$index,$role,[byte[]]$body){
    B-ActorExtent $index $role
    Require ($body.Length-eq$role.bytes -and $role.bytes-gt0 -and
        (Sha $body)-ceq$role.sha) 'B_SOURCE_SHA'
    # Same exact native SHA-1/SHA-256 object-prefix geometry as proved R10.
    $prefix=[Text.Encoding]::ASCII.GetBytes(('blob '+$body.Length.ToString([Globalization.CultureInfo]::InvariantCulture)+[char]0))
    $joined=$null
    try{
        $joined=[byte[]]::new($prefix.Length+$body.Length)
        [Array]::Copy($prefix,0,$joined,0,$prefix.Length)
        [Array]::Copy($body,0,$joined,$prefix.Length,$body.Length)
        Require ([Convert]::ToHexString([Security.Cryptography.SHA1]::HashData($joined)).ToLowerInvariant()-ceq$role.git -and
            (Sha $joined)-ceq$role.git256) 'B_SOURCE_NATIVE'
    }finally{
        try{[Array]::Clear($prefix,0,$prefix.Length)}catch{$script:bootstrapAuxKnown=$false}
        if($null-ne$joined){try{[Array]::Clear($joined,0,$joined.Length)}catch{$script:bootstrapAuxKnown=$false}}
        else{$script:bootstrapAuxKnown=$false}
    }
    Require $script:bootstrapAuxKnown 'B_AUX_RETIRE'
}
function B-GetPinnedActor([int]$index,[string]$token,[Diagnostics.Stopwatch]$watch){
    Require ($script:bootstrapEventProved -and -not $script:bootstrapBlocked -and
             $script:bootstrapHttpKnown -and $script:bootstrapAuxKnown -and
             $index-ge0 -and $index-lt4 -and $index-eq$script:bootstrapRequests -and
             $null-ne$watch -and $watch.IsRunning -and $watch.ElapsedMilliseconds-lt60000 -and
             $token.Length-ge16 -and $token.Length-le1024 -and $token-cmatch'\A[A-Za-z0-9_.-]+\z') 'B_HTTP_SCOPE'
    $role=$script:bootstrapActorRoles[$index]
    B-ActorExtent $index $role
    Require ($script:bootstrapBytes-le($script:bootstrapActorBytes-$role.bytes)) 'B_HTTP_AGGREGATE'
    $remaining=[int][Math]::Min(15000L,60000L-$watch.ElapsedMilliseconds)
    Require ($remaining-gt0) 'B_HTTP_DEADLINE'
    $url='https://api.github.com/repos/strmt7/FlitzFS/git/blobs/'+$role.git
    $cancel=$null;$handler=$null;$client=$null;$request=$null;$response=$null
    $body=$null;$eof=$null;$ready=$false
    $script:bootstrapHttpKnown=$false;$script:bootstrapBlocked=$true;$script:bootstrapRequests++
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
        $request.Headers.UserAgent.ParseAdd('FlitzFS-Fixed-Actor-Custody/1')
        $request.Headers.Add('X-GitHub-Api-Version','2026-03-10')
        $request.Headers.Authorization=[Net.Http.Headers.AuthenticationHeaderValue]::new('Bearer',$token)
        $response=$client.SendAsync($request,[Net.Http.HttpCompletionOption]::ResponseHeadersRead,$cancel.Token).GetAwaiter().GetResult()
        Require ($null-ne$response -and $null-ne$response.RequestMessage -and $null-ne$response.Content -and
            [int]$response.StatusCode-eq200 -and $response.RequestMessage.RequestUri.AbsoluteUri-ceq$url -and
            -not $response.Headers.Contains('Link')) 'B_HTTP_METADATA'
        $enc=@($response.Content.Headers.ContentEncoding)
        Require ($enc.Count-eq0 -or ($enc.Count-eq1 -and $enc[0]-ceq'identity')) 'B_HTTP_ENCODING'
        $extent=$response.Content.Headers.ContentLength
        Require ($null-eq$extent -or $extent-eq$role.bytes) 'B_HTTP_LENGTH'
        # HttpResponseMessage owns HttpContent and its borrowed cached stream.
        $stream=$response.Content.ReadAsStreamAsync($cancel.Token).GetAwaiter().GetResult()
        $body=[byte[]]::new($role.bytes);$offset=0
        while($offset-lt$body.Length){
            Require (-not $cancel.IsCancellationRequested -and $local.ElapsedMilliseconds-lt$remaining -and
                $watch.ElapsedMilliseconds-lt60000) 'B_HTTP_DEADLINE'
            $got=$stream.ReadAsync($body,$offset,$body.Length-$offset,$cancel.Token).GetAwaiter().GetResult()
            Require ($got-gt0 -and $got-le$body.Length-$offset) 'B_HTTP_TRUNCATED'
            $offset+=$got
        }
        $eof=[byte[]]::new(1)
        Require ($stream.ReadAsync($eof,0,1,$cancel.Token).GetAwaiter().GetResult()-eq0) 'B_HTTP_EOF'
        B-CheckActorBody $index $role $body
        Require (-not $cancel.IsCancellationRequested -and $local.ElapsedMilliseconds-lt$remaining -and
            $watch.ElapsedMilliseconds-lt60000) 'B_HTTP_DEADLINE'
        $ready=$true
    }finally{
        $known=($null-ne$cancel -and $null-ne$handler -and $null-ne$client -and $null-ne$request -and $null-ne$response)
        foreach($owned in @($response,$request,$client,$handler,$cancel)){
            if($null-ne$owned){try{$owned.Dispose()}catch{$known=$false}}
        }
        if($null-ne$eof){try{[Array]::Clear($eof,0,$eof.Length)}catch{$known=$false}}
        if($local.ElapsedMilliseconds-ge$remaining -or $watch.ElapsedMilliseconds-ge60000){$ready=$false}
        if(-not $ready -or -not $known){
            if($null-ne$body){try{[Array]::Clear($body,0,$body.Length)}catch{$known=$false}}
        }
        $script:bootstrapHttpKnown=$known
    }
    Require ($ready -and $script:bootstrapHttpKnown -and $script:bootstrapAuxKnown) 'B_HTTP_RETIRE'
    $script:bootstrapBytes+=$body.Length

    # Parsing is inert and occurs only after the exact response owners retired.
    # All four fixed script blocks are acquired before any is dot-sourced.
    $parsed=$null;$cleared=$false
    try{
        $source=$script:utf8.GetString($body)
        Require ($source.Length-gt0 -and $source[0]-ne[char]0xfeff -and
                 $source-cnotmatch'[\x00\x0d]' -and $source.EndsWith(([string][char]10),[StringComparison]::Ordinal)) 'B_SOURCE_TEXT'
        $parsed=[ScriptBlock]::Create($source)
    }finally{
        try{[Array]::Clear($body,0,$body.Length);$cleared=$true}catch{$script:bootstrapAuxKnown=$false}
        $source=$null
    }
    Require ($null-ne$parsed -and $cleared -and $script:bootstrapAuxKnown -and
             $watch.ElapsedMilliseconds-lt60000) 'B_SOURCE_PARSE_RETIRE'
    $script:bootstrapBlocked=$false
    Write-Host ("FLITZ_CFAPI_FIXED_ACTOR_ROLE ordinal={0} bytes={1} exact_native=1 known_http_close=1 body_clear=1 parsed_only=1" -f $index,$role.bytes)
    return $parsed
}
$decision=78;$token=$null;$continuationLoaded=$false;$vaultLoaded=$false;$phaseLoaded=$false;$receiptLoaded=$false
try{
    Require ($env:FLITZ_NATIVE_FIXTURE_MODE -ceq 'EMIT') 'FIXED_MODE'
    Require ($env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzFS' -and $env:GITHUB_REF -ceq 'refs/heads/main' -and
        $env:GITHUB_ACTIONS -ceq 'true' -and $env:GITHUB_EVENT_NAME -ceq 'push' -and
        $env:GITHUB_ACTOR -ceq 'strmt7' -and $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7' -and
        $env:GITHUB_RUN_ATTEMPT -ceq '1' -and $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and
        $env:RUNNER_OS -ceq 'Windows' -and $env:RUNNER_ARCH -ceq 'X64' -and
        $env:REPOSITORY_PRIVATE -ceq 'false' -and $env:PUSH_FORCED -ceq 'false' -and
        $env:PUSH_DELETED -ceq 'false' -and $env:PUSH_CREATED -ceq 'false' -and
        $env:PUSH_BEFORE -ceq $env:FLITZ_EXPECTED_BEFORE -and $env:PUSH_BEFORE -cmatch '\A[a-f0-9]{40}\z' -and $env:PUSH_BEFORE -cnotmatch '\A0{40}\z' -and
        $env:PUSH_AFTER -ceq $env:GITHUB_SHA -and $env:GITHUB_SHA -cmatch '\A[a-f0-9]{40}\z' -and
        $env:GITHUB_WORKFLOW_SHA -ceq $env:GITHUB_SHA -and
        $env:GITHUB_WORKFLOW_REF -ceq 'strmt7/FlitzFS/.github/workflows/p0-cfapi-native-emit.yml@refs/heads/main') 'EVENT_GATE'
    Require ($env:ImageOS -ceq 'win25-vs2026' -and $env:ImageVersion -ceq '20261213.340.1' -and
        [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture -eq [Runtime.InteropServices.Architecture]::X64 -and
        [Environment]::OSVersion.Version.Build -eq 26100) 'IMAGE_GATE'
    $script:phase='STOCK_SHELL'
    $pw='C:\Program Files\PowerShell\7'
    Require ([string]::Equals($PSHOME,$pw,[StringComparison]::OrdinalIgnoreCase) -and
        [string]::Equals([Environment]::ProcessPath,[IO.Path]::Combine($pw,'pwsh.exe'),[StringComparison]::OrdinalIgnoreCase) -and
        [string]::Equals([Management.Automation.PSObject].Assembly.Location,[IO.Path]::Combine($pw,'System.Management.Automation.dll'),[StringComparison]::OrdinalIgnoreCase)) 'SHELL_PATH'
    $roles=@{}
    $shellSpec=@(
      @('PWSH',(Join-Path $pw 'pwsh.exe'),1048576L,301344L,'d654a4b483453f5dde56c8529100387e3996023dce1c4b414156fdc0cc44b734'),
      @('SMA',(Join-Path $pw 'System.Management.Automation.dll'),33554432L,19674936L,'f650c1e47a91991bb2abea37f1cbd3bc73c17d28c096d91f25896f37e0c34fcf')
    )
    foreach($v in $shellSpec){
        $r=Open-Role $v[0] $v[1] $v[2] $v[3] $v[4]
        Require ($r -is [pscustomobject]) 'ROLE_RESULT';$roles.Add($v[0],$r)
    }
    Require ($roles.Count-eq2 -and $script:held.Count-eq2) 'SHELL_ROLE_ROSTER'
    $eventAssemblies=[Collections.Generic.List[object]]::new()
    foreach($pair in @(@([System.Text.Json.JsonDocument].Assembly.Location,'System.Text.Json.dll'),
        @([Net.Http.HttpClient].Assembly.Location,'System.Net.Http.dll'))){
        $expectedAssembly=[IO.Path]::Combine($pw,$pair[1])
        Require ([string]::Equals($pair[0],$expectedAssembly,[StringComparison]::OrdinalIgnoreCase)) 'EVENT_STOCK_ASSEMBLY_PATH'
        $eventAssemblies.Add([pscustomobject]@{path=$expectedAssembly;mark=(Path-Mark $expectedAssembly $false)})
    }
    $eventChains=Dir-Chain $pw
    $script:phase='EVENT_PURE'
    E-Kat
    B-EnvRemovalKat
    $script:phase='EVENT_DETAIL'
    $eventPath=Fixed-LexicalPath $env:GITHUB_EVENT_PATH
    $scope=@{repository='strmt7/FlitzFS';workflow='.github/workflows/p0-cfapi-native-emit.yml'
        before=$env:PUSH_BEFORE;head=$env:GITHUB_SHA}
    E-ReadEvent $eventPath $scope
    $script:phase='EVENT_REST'
    Repeat-Roles;Repeat-Chains $eventChains
    Require ($null-eq[Environment]::GetEnvironmentVariable('GH_TOKEN') -and $null-eq[Environment]::GetEnvironmentVariable('GITHUB_TOKEN')) 'EVENT_CREDENTIAL_ENV'
    $token=[Environment]::GetEnvironmentVariable('FLITZ_EVENT_TOKEN')
    B-RemoveToken
    Require ($token -is [string] -and $token.Length-ge1 -and $token.Length-le1024 -and $token -cmatch '\A[!-~]+\z') 'EVENT_REST_TOKEN'
    $eventProof=E-ProveRest $scope $token
    foreach($role in $eventAssemblies){
        Require (Same-Mark $role.mark (Path-Mark $role.path $false)) 'EVENT_STOCK_ASSEMBLY_REPEAT'
    }
    Repeat-Roles;Repeat-Chains $eventChains
    Require ($script:eventClose -and $eventAssemblies.Count-eq2) 'EVENT_MANAGED_RETIRE'
    Write-Host ("FLITZ_IMMUTABLE_PUSH_PS_R1 actual=OWN_REST_ONE_PARENT_ONE_MODIFIED_PATH path_arrays=DOCUMENTED_ABSENT tree={0} blob={1} additions={2} deletions={3} changes={4} response_known_retire=1 assembly_nominal=2" -f
        $eventProof.tree,$eventProof.blob,$eventProof.additions,$eventProof.deletions,$eventProof.changes)
    $script:bootstrapEventProved=$true
    $script:phase='FIXED_ACTORS'
    $actorWatch=[Diagnostics.Stopwatch]::StartNew()
    $hostBlock=B-GetPinnedActor 0 $token $actorWatch
    $vaultBlock=B-GetPinnedActor 1 $token $actorWatch
    $phaseBlock=B-GetPinnedActor 2 $token $actorWatch
    $receiptBlock=B-GetPinnedActor 3 $token $actorWatch
    Require ($hostBlock-is[ScriptBlock] -and $vaultBlock-is[ScriptBlock] -and $phaseBlock-is[ScriptBlock] -and $receiptBlock-is[ScriptBlock] -and
             $script:bootstrapRequests-eq4 -and $script:bootstrapBytes-eq$script:bootstrapActorBytes -and
             -not $script:bootstrapBlocked -and $script:bootstrapHttpKnown -and $script:bootstrapAuxKnown) 'B_ACTOR_ROSTER'
    Repeat-Roles;Repeat-Chains $eventChains
    . $hostBlock
    $continuationLoaded=$true
    . $vaultBlock
    $vaultLoaded=$true
    . $phaseBlock
    $phaseLoaded=$true
    . $receiptBlock
    $receiptLoaded=$true
    $hostBlock=$null;$vaultBlock=$null;$phaseBlock=$null;$receiptBlock=$null
    $script:phase='EMIT_PURE'
    Test-FixedContinuationImageArgs
    E-ReceiptKat
    E-TraceKat
    E-DiagnosticKat
    $script:phase='STOCK'
    $stock=Open-FixedCfapiStock $roles $pw
    $chains=$stock.chains;$roles=$stock.roles
    $script:phase='EMIT_STAGE'
    $temp=Fixed-LexicalPath $env:RUNNER_TEMP
    $drive=[IO.DriveInfo]::new([IO.Path]::GetPathRoot($temp))
    Require ($drive.DriveType-eq[IO.DriveType]::Fixed -and $drive.DriveFormat-ceq'NTFS' -and
             $temp-cmatch'\A[A-Za-z]:\\[A-Za-z0-9_.\\ -]+\z' -and $temp.Length-le160) 'TEMP_NTFS'
    $tempChain=Dir-Chain $temp
    foreach($m in $tempChain){$chains.Add($m)}
    $stage=[IO.Path]::Combine($temp,'flitz-cfapi-clean-native-emit-host-r1')
    foreach($name in @('flitz-cfapi-clean-native-emit-host-r1','flitz-cfapi-emit-bridge-r1')){
        Repeat-Chains $tempChain
        Require (-not (Test-Path -LiteralPath ([IO.Path]::Combine($temp,$name)))) 'STAGE_ABSENCE'
    }
    Repeat-Chains $tempChain
    $null=New-Item -ItemType Directory -Path $stage
    $rootChain=Dir-Chain $stage
    $src=Join-Path $stage 'src';$tests=Join-Path $stage 'tests';$out=Join-Path $stage 'out';$scratch=Join-Path $stage 'scratch'
    foreach($path in @($src,$tests,$out,$scratch)){
        Repeat-Chains $rootChain
        Require (-not(Test-Path -LiteralPath $path)) 'STAGE_ABSENCE'
        $null=New-Item -ItemType Directory -Path $path
    }
    $stageChains=[Collections.Generic.List[object]]::new()
    foreach($path in @($src,$tests,$out,$scratch)){
        foreach($m in (Dir-Chain $path)){$stageChains.Add($m)}
    }
    $sourceWatch=[Diagnostics.Stopwatch]::StartNew()
    $sources=V-StageSources $stage $stageChains $token $sourceWatch
    $token=$null
    Require ($sources-is[Collections.Generic.Dictionary[string,object]] -and $sources.Count-eq11) 'V_SOURCE_MAP_ROSTER'
    foreach($role in (V-ExactTable)){
        Require ($sources.ContainsKey($role.path) -and $sources[$role.path]-is[pscustomobject]) 'V_SOURCE_MAP_ROLE'
    }
    Require ($script:held.Count-eq42) 'V_SOURCE_HELD_COUNT'
    Require $script:vaultHttpKnown 'V_SOURCE_HTTP_RETIRE'
    Require $script:vaultAuxKnown 'V_SOURCE_AUX_RETIRE'
    Require $script:vaultStageOwnersKnown 'V_SOURCE_STAGE_RETIRE'
    Require (B-TokenAbsent) 'V_SOURCE_TOKEN_ENV_RETIRE'
    Write-Host 'FLITZ_EMIT_SOURCE_ROSTER map=11 held=42 http=1 aux=1 stage=1 token_env_absent=1'
    Repeat-Roles;Repeat-Chains $stageChains;Repeat-Chains $chains
    $common=@{SystemRoot='C:\Windows';WINDIR='C:\Windows';SystemDrive='C:';PATH=($stock.bin+';'+$stock.sdkbin+';C:\Windows\System32;C:\Windows');TEMP=$scratch;TMP=$scratch;VSLANG='1033'}
    $compiler=$common.Clone();$compiler['LIB']=($stock.vclib+';'+$stock.ucrt+';'+$stock.um);$compiler['LIBPATH']=''
    $native=$common.Clone()
    foreach($k in @('GITHUB_ACTIONS','RUNNER_ENVIRONMENT','GITHUB_REPOSITORY','RUNNER_OS','RUNNER_ARCH','RUNNER_TEMP',
        'GITHUB_REF','GITHUB_EVENT_NAME','GITHUB_RUN_ATTEMPT','GITHUB_ACTOR','GITHUB_TRIGGERING_ACTOR')){
        $native[$k]=[Environment]::GetEnvironmentVariable($k)
    }
    $phaseResult=@(CI-BuildAndRun $sources $roles $stage $out $scratch $stock.includes @($stock.vclib,$stock.ucrt,$stock.um) $compiler $native $stageChains $chains)
    Require ($phaseResult.Count-eq0 -and $script:hostMode-ceq'EMIT' -and
             $script:sourceCustodyMode-ceq'EMIT') 'CI_RESULT_ROSTER'
    $script:phase='FINAL_REPEAT'
    Repeat-Roles;Repeat-Chains $stageChains;Repeat-Chains $chains
    Require ($script:directCount-eq5 -and $script:ordinal-eq4 -and $script:held.Count-eq46 -and
             $script:hashes-eq479 -and $script:hashBytes-le2147483648L -and
             $script:openKnown -and $script:auxClosed -and $script:localRetired -and $script:eventClose -and
             $script:bootstrapHttpKnown -and $script:bootstrapAuxKnown -and $script:vaultHttpKnown -and
             $script:vaultAuxKnown -and $script:vaultStageOwnersKnown -and -not $script:unknownDirect -and
             $script:buildWatch.ElapsedMilliseconds-lt900000) 'FINAL_ROSTER'
    $decision=0
}catch{
    Write-Host ("CFAPI_CLEAN_EMIT_GATE HOLD phase={0} ordinal={1} direct={2} unknown_direct={3}" -f
        $script:phase,$script:ordinal,$script:directCount,[int]$script:unknownDirect)
    $reason=$_.Exception.Message
    if($reason-cmatch'\A[A-Z_]{1,48}\z'){Write-Host ('CFAPI_CLEAN_EMIT_REASON '+$reason)}
    else{Write-Host ('CFAPI_CLEAN_EMIT_EXCEPTION '+$_.Exception.GetType().Name)}
}finally{
    $token=$null
    try{B-RemoveToken}catch{$script:eventClose=$false}
    if($continuationLoaded){
        if($vaultLoaded -and $phaseLoaded -and $receiptLoaded -and $script:bootstrapHttpKnown -and $script:bootstrapAuxKnown -and
           $script:vaultHttpKnown -and $script:vaultAuxKnown -and $script:vaultStageOwnersKnown){
            try{if(-not(Close-FixedCfapiHeld)){$decision=78}}catch{$decision=78}
        }else{$decision=78}
    }elseif(-not $script:unknownDirect -and $script:openKnown -and $script:auxClosed -and
             $script:localRetired -and $script:eventClose -and $script:bootstrapHttpKnown -and $script:bootstrapAuxKnown){
        # Bootstrap-only prior known shell owners, no candidate source loaded.
        $allClosed=$true
        for($i=$script:owned.Count-1;$i-ge0;$i--){
            try{$script:owned[$i].stream.Dispose()}catch{$allClosed=$false}
        }
        $script:closed=$allClosed;$decision=78
    }
}
if($decision-eq0 -and $script:closed -and $script:namedMarksRepeated -and $script:eventClose -and
   $script:buildWatch.ElapsedMilliseconds-lt900000){
    Write-Host 'FLITZ_CFAPI_CLEAN_NATIVE_EMIT_HOST_R1 PASS fixed_actors=4 source_exact=11 stock_exact=31 compile=3 link=1 native=1 direct=5 caller_readers_closed=1 known_managed_retire=1 final_named_marks=46 held_hashes=479 owner_data=0 physical_powerloss=0 fresh_process_handoffs=0 independent_volume=0 rights=UNASSESSED store=UNASSESSED'
    return 0
}
Write-Host ("FLITZ_CFAPI_CLEAN_NATIVE_EMIT_HOST_R1 HOLD direct={0} known_managed_retire={1} named_marks={2} unknown_direct={3} event_known_retire={4}" -f
    $script:directCount,[int]$script:closed,[int]$script:namedMarksRepeated,[int]$script:unknownDirect,[int]$script:eventClose)
return 78

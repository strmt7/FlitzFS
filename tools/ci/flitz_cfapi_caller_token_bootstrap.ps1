# Original dedicated fixed CALLER_TOKEN_METADATA read-only synthetic native CI bootstrap, source only.
# Separate selected profile: exact two-GiB weighted holder cap, no ordinary or combined cap change.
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
# Exact owner singleton event, bounded REST diff and fully joined immutable current native tree.
# Missing event path arrays never establish the changed roster.
$script:eventClose=$true
$script:eventCap=2097152
function E-Oid([object]$value,[int]$width){
    $value -is [string] -and $value -cmatch ('\A[a-f0-9]{'+$width+'}\z') -and $value -cne ('0'*$width)
}
function E-Scope($scope){
    Require ($scope.repository-ceq'strmt7/FlitzFS' -and
             $scope.workflow-ceq'.github/workflows/p0-cfapi-caller-token-metadata.yml' -and
             (E-Oid $scope.before 40) -and (E-Oid $scope.head 40) -and $scope.before-cne$scope.head) 'EVENT_REST_SCOPE'
    return 40
}
function E-Url($scope,[string]$kind){
    [void](E-Scope $scope)
    $base='https://api.github.com/repos/strmt7/FlitzFS'
    if($kind-ceq'COMMIT'){return ($base+'/commits/'+$scope.head+'?per_page=64&page=1')}
    Require ($kind-ceq'TREE' -and (E-Oid $scope.tree 40)) 'EVENT_REST_SCOPE'
    return ($base+'/git/trees/'+$scope.tree+'?recursive=1')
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
function E-Path([string]$path){
    Require ($path.Length-ge1 -and $path.Length-le256 -and
        $path-cmatch'\A[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)*\z' -and
        @($path.Split('/') | Where-Object {$_-ceq'.' -or $_-ceq'..'}).Count-eq0) 'REST_PATH'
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
function E-NativeTree($children){
    Require ($children-is[Collections.Generic.List[object]] -and $children.Count-le8192) 'REST_NATIVE_TREE'
    $bySort=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach($child in $children){
        Require ($child-is[pscustomobject] -and $child.name-cmatch'\A[A-Za-z0-9_.-]+\z' -and
            $child.name-cnotin@('.','..') -and (E-Oid $child.sha 40) -and
            (($child.mode-cin@('100644','100755') -and $child.type-ceq'blob') -or
             ($child.mode-ceq'040000' -and $child.type-ceq'tree'))) 'REST_NATIVE_TREE'
        $key=if($child.type-ceq'tree'){$child.name+'/'}else{$child.name}
        Require (-not $bySort.ContainsKey($key)) 'REST_NATIVE_TREE'
        $bySort.Add($key,$child)
    }
    [string[]]$keys=@($bySort.Keys)
    [Array]::Sort($keys,[StringComparer]::Ordinal)
    $body=[Collections.Generic.List[byte]]::new()
    foreach($key in $keys){
        $child=$bySort[$key]
        $mode=if($child.type-ceq'tree'){'40000'}else{$child.mode}
        $body.AddRange([Text.Encoding]::ASCII.GetBytes($mode+' '+$child.name+[char]0))
        $body.AddRange([Convert]::FromHexString($child.sha))
        Require ($body.Count-le2097152) 'REST_NATIVE_TREE'
    }
    $joined=[Collections.Generic.List[byte]]::new()
    $joined.AddRange([Text.Encoding]::ASCII.GetBytes(('tree '+$body.Count.ToString([Globalization.CultureInfo]::InvariantCulture)+[char]0)))
    $joined.AddRange($body)
    return [Convert]::ToHexString([Security.Cryptography.SHA1]::HashData($joined.ToArray())).ToLowerInvariant()
}
function E-CheckTree([System.Text.Json.JsonElement]$row,$scope){
    [void](E-Scope $scope)
    $base='https://api.github.com/repos/strmt7/FlitzFS/git'
    Require ((E-String $row 'sha')-ceq$scope.tree -and
        (E-String $row 'url')-ceq($base+'/trees/'+$scope.tree) -and (E-Flag $row 'truncated' $false)) 'REST_TREE'
    $items=E-Get $row 'tree'
    Require ($items.ValueKind-eq[System.Text.Json.JsonValueKind]::Array -and
        $items.GetArrayLength()-ge1 -and $items.GetArrayLength()-le8192) 'REST_TREE_COUNT'
    $rows=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    $dirs=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    $dirs.Add('',[Collections.Generic.List[object]]::new())
    foreach($item in $items.EnumerateArray()){
        $path=E-String $item 'path';E-Path $path
        $mode=E-String $item 'mode';$type=E-String $item 'type';$sha=E-String $item 'sha'
        Require ((E-Oid $sha 40) -and -not $rows.ContainsKey($path)) 'REST_TREE_ROLE'
        $split=$path.LastIndexOf('/')
        $parent=if($split-lt0){''}else{$path.Substring(0,$split)}
        $name=if($split-lt0){$path}else{$path.Substring($split+1)}
        $size=0
        if($type-ceq'blob'){
            Require ($mode-cin@('100644','100755') -and (E-String $item 'url')-ceq($base+'/blobs/'+$sha)) 'REST_TREE_ROLE'
            $size=E-Number $item 'size';Require ($size-ge0 -and $size-le134217728) 'REST_TREE_ROLE'
        }elseif($type-ceq'tree'){
            Require ($mode-ceq'040000' -and -not(E-Has $item 'size') -and
                (E-String $item 'url')-ceq($base+'/trees/'+$sha)) 'REST_TREE_ROLE'
            $dirs.Add($path,[Collections.Generic.List[object]]::new())
        }else{throw 'REST_TREE_ROLE'}
        $rows.Add($path,[pscustomobject]@{name=$name;parent=$parent;mode=$mode;type=$type;sha=$sha;bytes=$size})
    }
    foreach($entry in $rows.GetEnumerator()){
        $child=$entry.Value
        Require ($dirs.ContainsKey($child.parent)) 'REST_TREE_ANCESTRY'
        $dirs[$child.parent].Add($child)
    }
    foreach($entry in $dirs.GetEnumerator()){
        $expected=if($entry.Key-ceq''){$scope.tree}else{$rows[$entry.Key].sha}
        Require ((E-NativeTree $entry.Value)-ceq$expected) 'REST_NATIVE_TREE'
    }
    return [pscustomobject]@{tree=$scope.tree;rows=$rows;directories=$dirs.Count}
}
function E-CurrentRole($proof,[string]$path,[int]$bytes,[string]$git){
    E-Path $path
    Require ($proof-is[pscustomobject] -and $proof.rows-is[Collections.Generic.Dictionary[string,object]] -and
        $proof.rows.ContainsKey($path) -and $bytes-gt0 -and (E-Oid $git 40)) 'REST_CURRENT_ROLE'
    $row=$proof.rows[$path]
    Require ($row.mode-ceq'100644' -and $row.type-ceq'blob' -and $row.sha-ceq$git -and
        $row.bytes-eq$bytes) 'REST_CURRENT_ROLE'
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
        elseif($kind-ceq'TREE'){$answer=E-CheckTree $doc.RootElement $scope}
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
function E-Metadata($scope,[string]$kind,[int]$status,[string]$url,[string]$contentType,[object]$encoding,[bool]$link){
    Require ($status-eq200 -and $url-ceq(E-Url $scope $kind) -and $contentType.Trim().ToLowerInvariant() -cin @(
        'application/json','application/json;charset=utf-8','application/json; charset=utf-8','application/vnd.github+json',
        'application/vnd.github+json;charset=utf-8','application/vnd.github+json; charset=utf-8') -and
        ($null-eq$encoding -or $encoding-ceq'identity') -and -not $link) 'REST_METADATA'
}
function E-ProveRest($scope,[string]$kind,[string]$token){
    Require $script:eventClose 'EVENT_MANAGED_RETIRE'
    $url=E-Url $scope $kind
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
        E-Metadata $scope $kind ([int]$response.StatusCode) $response.RequestMessage.RequestUri.AbsoluteUri $contentType $encoding ($response.Headers.Contains('Link'))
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
        $answer=E-Validate $bytes $count $kind $scope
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
function E-Kat{
    $scope=@{repository='strmt7/FlitzFS';workflow='.github/workflows/p0-cfapi-caller-token-metadata.yml'
        before=('1'*40);head=('2'*40);tree='ef9e5122b9230487725c3080abe1af49a15ed8ee'}
    $base='https://api.github.com/repos/strmt7/FlitzFS'
    $leaf='2e19d604c05f63bb0686473ae4e20c99b0d69be7';$workflowFolder='ebd12d1f878b65b8249112c433213bb353491e78';$githubFolder='0574850f3f744091d3ad88b6f13776e37945861e'
    $event=@{before=$scope.before;after=$scope.head;ref='refs/heads/main';created=$false;forced=$false;deleted=$false
        repository=@{full_name=$scope.repository;private=$false;owner=@{login='strmt7'}};sender=@{login='strmt7'}
        commits=@(@{id=$scope.head;distinct=$true});head_commit=@{id=$scope.head;distinct=$true}}
    $rest=@{sha=$scope.head;url=($base+'/commits/'+$scope.head)
        commit=@{url=($base+'/git/commits/'+$scope.head);tree=@{sha=$scope.tree;url=($base+'/git/trees/'+$scope.tree)}}
        parents=@(@{sha=$scope.before;url=($base+'/commits/'+$scope.before)})
        files=@(@{sha=$leaf;filename=$scope.workflow;status='modified';additions=7;deletions=2;changes=9})
        stats=@{additions=7;deletions=2;total=9}}
    $fixtureTree=@{sha=$scope.tree;url=($base+'/git/trees/'+$scope.tree);truncated=$false
        tree=@(@{path='.github';mode='040000';type='tree';sha=$githubFolder;url=($base+'/git/trees/'+$githubFolder)},
               @{path='.github/workflows';mode='040000';type='tree';sha=$workflowFolder;url=($base+'/git/trees/'+$workflowFolder)},
               @{path=$scope.workflow;mode='100644';type='blob';sha=$leaf;size=19;url=($base+'/git/blobs/'+$leaf)})}
    $e=E-KatBytes $event;$r=E-KatBytes $rest;$t=E-KatBytes $fixtureTree
    Require ((E-Validate $e $e.Length 'EVENT' $scope)-ceq'DOCUMENTED_PATH_ARRAY_ABSENCE_REQUIRES_REST_PROOF') 'EVENT_KAT_POSITIVE'
    $p=E-Validate $r $r.Length 'COMMIT' $scope
    Require ($p.tree-ceq$scope.tree -and $p.blob-ceq$leaf -and $p.additions-eq7 -and $p.deletions-eq2 -and $p.changes-eq9) 'EVENT_KAT_POSITIVE'
    $proof=E-Validate $t $t.Length 'TREE' $scope
    Require ($proof.tree-ceq$scope.tree -and $proof.rows.Count-eq3 -and $proof.directories-eq3) 'EVENT_KAT_POSITIVE'
    E-CurrentRole $proof $scope.workflow 19 $p.blob
    foreach($kind in @('COMMIT','TREE')){E-Metadata $scope $kind 200 (E-Url $scope $kind) 'application/json' $null $false}
    $refused=0
    $event.commits[0].added=@()
    try{$bad=E-KatBytes $event;E-KatRefuse 'EVENT_PATH_ARRAY_SHAPE' $bad 'EVENT' $scope;$refused++}
    finally{$event.commits[0].Remove('added')}
    $event.forced=$true
    try{$bad=E-KatBytes $event;E-KatRefuse 'EVENT_EXACT' $bad 'EVENT' $scope;$refused++}
    finally{$event.forced=$false}
    $rest.files[0].filename='NEWS.md'
    try{$bad=E-KatBytes $rest;E-KatRefuse 'REST_FILE' $bad 'COMMIT' $scope;$refused++}
    finally{$rest.files[0].filename=$scope.workflow}
    $oldFiles=$rest.files
    $rest.files=@($oldFiles[0],@{sha=('4'*40);filename='README.md';status='modified';additions=1;deletions=0;changes=1})
    try{$bad=E-KatBytes $rest;E-KatRefuse 'REST_FILE_COUNT' $bad 'COMMIT' $scope;$refused++}
    finally{$rest.files=$oldFiles}
    $rest.files[0].status='added'
    try{$bad=E-KatBytes $rest;E-KatRefuse 'REST_FILE' $bad 'COMMIT' $scope;$refused++}
    finally{$rest.files[0].status='modified'}
    $rest.stats.total=8
    try{$bad=E-KatBytes $rest;E-KatRefuse 'REST_STATS' $bad 'COMMIT' $scope;$refused++}
    finally{$rest.stats.total=9}
    $fixtureTree.truncated=$true
    try{$bad=E-KatBytes $fixtureTree;E-KatRefuse 'REST_TREE' $bad 'TREE' $scope;$refused++}
    finally{$fixtureTree.truncated=$false}
    $fixtureTree.tree[2].sha='5'*40;$fixtureTree.tree[2].url=$base+'/git/blobs/'+$fixtureTree.tree[2].sha
    try{$bad=E-KatBytes $fixtureTree;E-KatRefuse 'REST_NATIVE_TREE' $bad 'TREE' $scope;$refused++}
    finally{$fixtureTree.tree[2].sha=$leaf;$fixtureTree.tree[2].url=$base+'/git/blobs/'+$leaf}
    $oldRows=$fixtureTree.tree
    $fixtureTree.tree=@($oldRows[0],$oldRows[2])
    try{$bad=E-KatBytes $fixtureTree;E-KatRefuse 'REST_TREE_ANCESTRY' $bad 'TREE' $scope;$refused++}
    finally{$fixtureTree.tree=$oldRows}
    $fixtureTree.tree=@($oldRows[0],$oldRows[1],$oldRows[2],$oldRows[2])
    try{$bad=E-KatBytes $fixtureTree;E-KatRefuse 'REST_TREE_ROLE' $bad 'TREE' $scope;$refused++}
    finally{$fixtureTree.tree=$oldRows}
    $bad=$script:utf8.GetBytes('{"a":1,"a":2}')
    E-KatRefuse 'EVENT_JSON_DUPLICATE' $bad 'TREE' $scope;$refused++
    foreach($badRole in @(@(20,$leaf),@(19,('6'*40)))){
        $no=$false
        try{E-CurrentRole $proof $scope.workflow $badRole[0] $badRole[1]}catch{
            Require ($_.Exception.Message-ceq'REST_CURRENT_ROLE') 'EVENT_KAT_REASON';$no=$true
        }
        Require $no 'EVENT_KAT_REFUSAL';$refused++
    }
    foreach($kind in @('COMMIT','TREE')){
        $no=$false
        try{E-Metadata $scope $kind 200 (E-Url $scope $kind) 'application/json' $null $true}catch{
            Require ($_.Exception.Message-ceq'REST_METADATA') 'EVENT_KAT_REASON';$no=$true
        }
        Require $no 'EVENT_KAT_REFUSAL';$refused++
    }
    Require ($refused-eq15 -and $script:eventClose) 'EVENT_KAT_COUNT'
    Write-Host 'FLITZ_CALLER_TOKEN_METADATA_CURRENT_TREE_KAT positive=6 refused=15 native_tree_nodes=3 singleton_workflow=1 network=0 raw=0'
}
$script:phase='START';$script:ordinal=-1
$script:held=[Collections.Generic.List[object]]::new()
$script:owned=[Collections.Generic.List[object]]::new()
$script:paths=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$script:openKnown=$true;$script:auxClosed=$true;$script:localRetired=$true;$script:closed=$false
$script:firstBytes=0L;$script:hashes=0;$script:hashBytes=0L
$script:directCount=0;$script:directBytes=0L;$script:unknownDirect=$false
$script:buildWatch=[Diagnostics.Stopwatch]::StartNew()
$script:hostMode='CALLER_TOKEN_METADATA';$script:closeAttempted=$false;$script:namedMarksRepeated=$false
$script:modeProfile=[pscustomobject]@{source=3;held=34;finalHeld=37;hashes=324;direct=4;compile=2;link=1;native=1;stage='flitz-clean-caller-token-metadata-r1'}
$script:prewriterAdmitted=$false
$script:bootstrapEventProved=$false;$script:bootstrapBlocked=$false
$script:bootstrapHttpKnown=$true;$script:bootstrapAuxKnown=$true
$script:bootstrapRequests=0;$script:bootstrapBytes=0L
# Fixed literal role table inserted only after exact current publication.
$script:bootstrapActorRoles=@(
    [pscustomobject]@{path='tools/ci/flitz_cfapi_native_host.ps1';bytes=27692;sha='ed8a72642abed44fda61053fbfed617432c68fbc759fad3174f38cfc936a4f0e';git='0ff0a072aa5cb2cc3c9099afc5296eb9d557ba7f';git256='6cb545df2357a685298a3da4829177f76219bcefb5fc10daef2facf734ff1f01'},
    [pscustomobject]@{path='tools/ci/flitz_cfapi_caller_token_host.ps1';bytes=10651;sha='f2a6e8b9be363dcc30566ccbcd5fddd2cb4035d8032977c1f65ade0423169c07';git='ef61a21ef5b2cbe2d43728b45ac67b39a99d22a5';git256='e8623fb2fd930405045599d2b7cc08f959194b5ebd8527a65d00142b7a829b21'},
    [pscustomobject]@{path='tools/ci/flitz_cfapi_caller_token_vault.ps1';bytes=33604;sha='5ececd857ca548adea634165b94a3936cc4dc214e7edf1ac8a9f832063b69c80';git='f6d5314f94321d9cff528c8f520e485397053c9e';git256='b2e8f5f78bbdb75b1a1264475a9e2d0433ad687e7ced2a0015a3cd5e57b37db5'},
    [pscustomobject]@{path='tools/ci/flitz_cfapi_caller_token_receipt.ps1';bytes=16574;sha='e102f9fc2c88540f89e18ba85b6593292b64363d193487a592b75bff5435f776';git='3bd4be5c901999eb93a34a787caac3557ed79961';git256='7fcb65869ae9e211caa60702be25ec753c96b69e5e8e9f50205f74cc17a1bb5b'},
    [pscustomobject]@{path='tools/ci/flitz_cfapi_caller_token_driver.ps1';bytes=13914;sha='16828ade2389cfa0f97096efbf267a45b924118aa838b7aa5935a5bb768a1f81';git='1ee00eb0b88bfcfa9c8e3130394b53e0139574b0';git256='33ef54f8007bc43baae100c7cbb352f61e9a62bb098609e4facf2e0c25166061'}
)
$script:bootstrapActorBytes=102435
function Held-Digest($r){
    $stream=$r.stream;$extent=$r.mark.bytes
    Repeat-Chains $r.parents
    Require ($extent -gt 0 -and $extent -le $r.cap -and $stream.Length-eq$extent -and
             (Same-Mark $r.mark (Path-Mark $r.path $false))) 'HELD_GEOMETRY'
    Require ($script:hashes -lt $script:modeProfile.hashes -and $script:hashBytes -le (2147483648L-$extent)) 'HASH_CAP'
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
    Require ($script:held.Count -lt $script:modeProfile.finalHeld -and $cap -gt 0 -and $cap -le 67108864L) 'ROLE_CAP'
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
    $paths=@('tools/ci/flitz_cfapi_native_host.ps1','tools/ci/flitz_cfapi_caller_token_host.ps1','tools/ci/flitz_cfapi_caller_token_vault.ps1','tools/ci/flitz_cfapi_caller_token_receipt.ps1','tools/ci/flitz_cfapi_caller_token_driver.ps1')
    $extents=@(27692,10651,33604,16574,13914)
    Require ($index-ge0 -and $index-lt5 -and $role-is[pscustomobject] -and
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
             $index-ge0 -and $index-lt5 -and $index-eq$script:bootstrapRequests -and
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
    # All five fixed script blocks are acquired before any is dot-sourced.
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
$decision=78;$token=$null;$continuationLoaded=$false;$tokenHostLoaded=$false;$vaultLoaded=$false
$tokenReceiptLoaded=$false;$driverLoaded=$false;$terminalReceipt=$null;$terminalBudget=$null
try{
    Require ($env:FLITZ_NATIVE_FIXTURE_MODE-ceq'CALLER_TOKEN_METADATA' -and
             $script:hostMode-ceq'CALLER_TOKEN_METADATA') 'CALLER_TOKEN_METADATA_MODE'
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
        $env:GITHUB_WORKFLOW_REF -ceq 'strmt7/FlitzFS/.github/workflows/p0-cfapi-caller-token-metadata.yml@refs/heads/main') 'EVENT_GATE'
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
    $scope=@{repository='strmt7/FlitzFS';workflow='.github/workflows/p0-cfapi-caller-token-metadata.yml'
        before=$env:PUSH_BEFORE;head=$env:GITHUB_SHA}
    E-ReadEvent $eventPath $scope
    $script:phase='EVENT_REST'
    Repeat-Roles;Repeat-Chains $eventChains
    Require ($null-eq[Environment]::GetEnvironmentVariable('GH_TOKEN') -and $null-eq[Environment]::GetEnvironmentVariable('GITHUB_TOKEN')) 'EVENT_CREDENTIAL_ENV'
    $token=[Environment]::GetEnvironmentVariable('FLITZ_EVENT_TOKEN')
    B-RemoveToken
    Require ($token -is [string] -and $token.Length-ge1 -and $token.Length-le1024 -and $token -cmatch '\A[!-~]+\z') 'EVENT_REST_TOKEN'
    $eventProof=E-ProveRest $scope 'COMMIT' $token
    $scope['tree']=$eventProof.tree
    $treeProof=E-ProveRest $scope 'TREE' $token
    Require ($treeProof-is[pscustomobject] -and $treeProof.tree-ceq$eventProof.tree -and
             $env:FLITZ_EXPECTED_WORKFLOW_BYTES-cmatch'\A[1-9][0-9]{0,5}\z' -and
             [int]$env:FLITZ_EXPECTED_WORKFLOW_BYTES-le131072) 'REST_CURRENT_WORKFLOW'
    E-CurrentRole $treeProof $scope.workflow ([int]$env:FLITZ_EXPECTED_WORKFLOW_BYTES) $eventProof.blob
    Require ($env:FLITZ_BOOTSTRAP_BYTES-cmatch'\A[1-9][0-9]{0,5}\z' -and
             [int]$env:FLITZ_BOOTSTRAP_BYTES-le65536 -and (E-Oid $env:FLITZ_BOOTSTRAP_GIT1 40)) 'REST_CURRENT_BOOTSTRAP'
    E-CurrentRole $treeProof 'tools/ci/flitz_cfapi_caller_token_bootstrap.ps1' ([int]$env:FLITZ_BOOTSTRAP_BYTES) $env:FLITZ_BOOTSTRAP_GIT1
    foreach($role in $script:bootstrapActorRoles){E-CurrentRole $treeProof $role.path $role.bytes $role.git}
    foreach($role in $eventAssemblies){
        Require (Same-Mark $role.mark (Path-Mark $role.path $false)) 'EVENT_STOCK_ASSEMBLY_REPEAT'
    }
    Repeat-Roles;Repeat-Chains $eventChains
    Require ($script:eventClose -and $eventAssemblies.Count-eq2) 'EVENT_MANAGED_RETIRE'
    Write-Host ("FLITZ_CALLER_TOKEN_METADATA_CURRENT_TREE actual=OWN_REST_ONE_PARENT_SINGLE_WORKFLOW path_arrays=DOCUMENTED_ABSENT tree={0} changed=1 current_workflow=1 tree_rows={1} native_directories={2} known_http_retire=1 assembly_nominal=2" -f
        $eventProof.tree,$treeProof.rows.Count,$treeProof.directories)
    $script:bootstrapEventProved=$true
    $script:phase='FIXED_ACTORS'
    $actorWatch=[Diagnostics.Stopwatch]::StartNew()
    $hostBlock=B-GetPinnedActor 0 $token $actorWatch
    $tokenHostBlock=B-GetPinnedActor 1 $token $actorWatch
    $vaultBlock=B-GetPinnedActor 2 $token $actorWatch
    $tokenReceiptBlock=B-GetPinnedActor 3 $token $actorWatch
    $driverBlock=B-GetPinnedActor 4 $token $actorWatch
    Require ($hostBlock-is[ScriptBlock] -and $tokenHostBlock-is[ScriptBlock] -and $vaultBlock-is[ScriptBlock] -and
             $tokenReceiptBlock-is[ScriptBlock] -and $driverBlock-is[ScriptBlock] -and
             $script:bootstrapRequests-eq5 -and $script:bootstrapBytes-eq$script:bootstrapActorBytes -and
             -not $script:bootstrapBlocked -and $script:bootstrapHttpKnown -and $script:bootstrapAuxKnown) 'B_ACTOR_ROSTER'
    Repeat-Roles;Repeat-Chains $eventChains
    . $hostBlock
    $continuationLoaded=$true
    . $tokenHostBlock
    $tokenHostLoaded=$true
    . $vaultBlock
    $vaultLoaded=$true
    . $tokenReceiptBlock
    $tokenReceiptLoaded=$true
    . $driverBlock
    $driverLoaded=$true
    $hostBlock=$null;$tokenHostBlock=$null;$vaultBlock=$null
    $tokenReceiptBlock=$null;$driverBlock=$null
    $script:phase='CALLER_TOKEN_METADATA_PURE'
    $receiptKat=@(CTM-ReceiptKat)
    Require ($receiptKat.Count-eq1 -and $receiptKat[0]-is[string] -and
        $receiptKat[0]-ceq'FLITZ_CFAPI_CALLER_TOKEN_METADATA_PURE_R0 state=PASS positive=8 refused=122 process=NO native=NO raw=NO alias_authority=NO') 'CTM_RECEIPT_KAT_RESULT'
    Write-Host $receiptKat[0];$receiptKat=$null
    $budgetKat=@(CTM-BudgetKat)
    Require ($budgetKat.Count-eq1 -and $budgetKat[0]-is[string] -and
        $budgetKat[0]-ceq'FLITZ_CFAPI_CALLER_TOKEN_BUDGET_PURE_R0 state=PASS positive=3 refused=10 hashes=324 direct=4 held=37 process=NO native=NO') 'CTM_BUDGET_KAT_RESULT'
    Write-Host $budgetKat[0];$budgetKat=$null
    $traceKat=@(CTM-TraceKat)
    Require ($traceKat.Count-eq1 -and $traceKat[0]-is[string] -and
        $traceKat[0]-ceq'FLITZ_CALLER_TOKEN_TRACE_KAT positive=2 refused=15 table_refused=8 project_edges=2 stock_lexical=2 raw=0') 'CTM_TRACE_KAT_RESULT'
    Write-Host $traceKat[0];$traceKat=$null
    $outsideKat=@(V-TraceOutsideKat)
    Require ($outsideKat.Count-eq1 -and $outsideKat[0]-is[string] -and
        $outsideKat[0]-ceq'FLITZ_CALLER_TOKEN_TRACE_OUTSIDE_KAT projected=13 old_outside=11 old_project=1 old_stock=1 raw=0 acceptance=UNCHANGED') 'CTM_TRACE_OUTSIDE_KAT_RESULT'
    Write-Host $outsideKat[0];$outsideKat=$null
    $currentTable=V-ExactTable
    Require ($currentTable.Count-eq$script:modeProfile.source) 'REST_CURRENT_SOURCE_COUNT'
    foreach($role in $currentTable){E-CurrentRole $treeProof $role.path $role.bytes $role.git}
    Write-Host ("FLITZ_CALLER_TOKEN_METADATA_TRACKED_MODE mode={0} source={1} helper=5 native_tree=1" -f $script:hostMode,$currentTable.Count)
    $currentTable=$null;$treeProof=$null
    $script:phase='STOCK'
    $stock=Open-FixedCfapiStock $roles $pw
    $chains=$stock.chains;$roles=$stock.roles
    $script:phase='CALLER_TOKEN_PREWRITER_BUDGET'
    $beforeWriter=@(CTM-PrewriterBudget)
    Require ($beforeWriter.Count-eq1 -and $beforeWriter[0]-is[pscustomobject] -and
        $beforeWriter[0].first-eq169078060L -and $beforeWriter[0].weighted-eq1438979817L -and
        $beforeWriter[0].hashes-eq324 -and $beforeWriter[0].held-eq37 -and $beforeWriter[0].direct-eq4 -and
        $roles.Count-eq31 -and $script:held.Count-eq31 -and $script:firstBytes-eq135478401L) 'CTM_PREWRITER_BUDGET'
    Write-Host 'FLITZ_CALLER_TOKEN_PREWRITER_BUDGET first_max=169078060 weighted_max=1438979817 cap=2147483648 hashes=324 direct=4'
    $script:prewriterAdmitted=$true;$beforeWriter=$null
    $script:phase=$script:hostMode+'_STAGE'
    $temp=Fixed-LexicalPath $env:RUNNER_TEMP
    $root=[IO.Path]::GetPathRoot($temp)
    Require ($root-cmatch'\A[A-Za-z]:\\\z' -and
             $temp-cmatch'\A[A-Za-z]:\\[A-Za-z0-9_.\\ -]+\z' -and $temp.Length-le160) 'TEMP_ROOT_LEXICAL'
    $rootClass=if([string]::Equals($root,'C:\',[StringComparison]::OrdinalIgnoreCase)){'C'}
        elseif([string]::Equals($root,'D:\',[StringComparison]::OrdinalIgnoreCase)){'D'}else{'OTHER'}
    $fixed=$false;$fsClass='UNOBSERVED';$driveKnown=$false
    try{
        $drive=[IO.DriveInfo]::new($root)
        $fixed=($drive.DriveType-eq[IO.DriveType]::Fixed)
        if($fixed){
            $fs=$drive.DriveFormat
            $fsClass=if($fs-ceq'NTFS'){'NTFS'}elseif($fs-ceq'ReFS'){'REFS'}else{'OTHER'}
        }
        $driveKnown=$true
    }catch{}
    Write-Host ("FLITZ_NATIVE_FIXTURE_ROOT_R1 scope=RUNNER_TEMP root_class={0} drive_known={1} drive_fixed={2} filesystem={3} fallback=NO mount=NO format=NO" -f
        $rootClass,[int]$driveKnown,[int]$fixed,$fsClass)
    Require ($driveKnown -and $fixed -and $fsClass-ceq'NTFS') 'TEMP_NTFS'
    $tempChain=Dir-Chain $temp
    foreach($m in $tempChain){$chains.Add($m)}
    $stage=[IO.Path]::Combine($temp,$script:modeProfile.stage)
    foreach($name in @($script:modeProfile.stage)){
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
    Require ($sources-is[Collections.Generic.Dictionary[string,object]] -and $sources.Count-eq$script:modeProfile.source) 'V_SOURCE_MAP_ROSTER'
    foreach($role in (V-ExactTable)){
        Require ($sources.ContainsKey($role.path) -and $sources[$role.path]-is[pscustomobject]) 'V_SOURCE_MAP_ROLE'
    }
    Require ($script:held.Count-eq$script:modeProfile.held) 'V_SOURCE_HELD_COUNT'
    Require $script:vaultHttpKnown 'V_SOURCE_HTTP_RETIRE'
    Require $script:vaultAuxKnown 'V_SOURCE_AUX_RETIRE'
    Require $script:vaultStageOwnersKnown 'V_SOURCE_STAGE_RETIRE'
    Require (B-TokenAbsent) 'V_SOURCE_TOKEN_ENV_RETIRE'
    Write-Host ("FLITZ_CALLER_TOKEN_METADATA_SOURCE_ROSTER mode={0} map={1} held={2} http=1 aux=1 stage=1 token_env_absent=1" -f
        $script:hostMode,$sources.Count,$script:held.Count)
    # V-StageSources already repeated all34. Only named metadata here; the driver owns the second full repeat.
    Repeat-Chains $stageChains;Repeat-Chains $chains
    $common=@{SystemRoot='C:\Windows';WINDIR='C:\Windows';SystemDrive='C:';PATH=($stock.bin+';'+$stock.sdkbin+';C:\Windows\System32;C:\Windows');TEMP=$scratch;TMP=$scratch;VSLANG='1033'}
    $compiler=$common.Clone();$compiler['LIB']=($stock.vclib+';'+$stock.ucrt+';'+$stock.um);$compiler['LIBPATH']=''
    $native=$common.Clone()
    foreach($k in @('GITHUB_ACTIONS','RUNNER_ENVIRONMENT','GITHUB_REPOSITORY','RUNNER_OS','RUNNER_ARCH','RUNNER_TEMP',
        'GITHUB_REF','GITHUB_EVENT_NAME','GITHUB_RUN_ATTEMPT','GITHUB_ACTOR','GITHUB_TRIGGERING_ACTOR')){
        $native[$k]=[Environment]::GetEnvironmentVariable($k)
    }
    $phaseResult=@(CTM-BuildAndObserve $sources $roles $stage $out $scratch $stock.includes @($stock.vclib,$stock.ucrt,$stock.um) $compiler $native $stageChains $chains)
    Require ($phaseResult.Count-eq1 -and $phaseResult[0]-is[pscustomobject] -and
        $phaseResult[0].receipt-is[pscustomobject] -and $phaseResult[0].budget-is[pscustomobject] -and
        $phaseResult[0].success-is[bool] -and $script:hostMode-ceq'CALLER_TOKEN_METADATA' -and
        $script:sourceCustodyMode-ceq$script:hostMode) 'CTM_RESULT_ROSTER'
    $terminalReceipt=$phaseResult[0].receipt;$terminalBudget=$phaseResult[0].budget
    $observed=$phaseResult[0].success;$phaseResult=$null
    Require ($script:ordinal-eq3 -and $script:directCount-eq4 -and -not $script:unknownDirect) 'CTM_DIRECT_FINAL'
    if(-not $observed){
        Require ($terminalReceipt.state-ceq'HOLD' -and $terminalReceipt.code-eq78 -and
            $terminalReceipt.aliasAuthority-ceq'NO') 'CTM_NATIVE_HOLD_SHAPE'
        Write-Host ("FLITZ_CALLER_TOKEN_METADATA_NATIVE_TYPED HOLD phase={0} error_class={1} error_code={2} token_owner_known={3} alias_authority=NO raw=0 successor=NO" -f
            $terminalReceipt.phase,$terminalReceipt.errorClass,$terminalReceipt.errorCode,$terminalReceipt.ownerRetired)
        throw 'CTM_NATIVE_HOLD'
    }
    Require ($terminalReceipt.state-ceq'OBSERVED' -and $terminalReceipt.code-eq0 -and
        $terminalReceipt.aliasAuthority-ceq'NO' -and $terminalReceipt.accountProvenance-ceq'UNASSESSED') 'CTM_NATIVE_OBSERVED'
    $n=$terminalReceipt.numbers
    Write-Host ("FLITZ_CALLER_TOKEN_METADATA_NATIVE_TYPED OBSERVED class={0} type={1} elevated={2} integrity={3} nonzero_session={4} service={5} user_default_owner={6} groups={7} admin_group={8} effective_admin={9} restricted_groups={10} filtered={11} filtered_extent={12} ui_access={13} appcontainer={14} policy_no_write_up={15} privilege_count={16} enabled={17} enabled_notify={18} high_assigned={19} high_enabled={20} stats_same=1 thread_absent=1 known_token_close=1 account_provenance=UNASSESSED alias_authority=NO child_token_observation_only=1 explicit_token_create=NO explicit_impersonation=NO mapping=NO cfapi=NO owner_data=NO" -f
        $terminalReceipt.shape,$n['type'],$n['elevated'],$terminalReceipt.integrity,$n['nonzero_session'],$n['service'],$n['user_default_owner'],$n['groups'],$terminalReceipt.adminGroup,$n['effective_admin'],$n['restricted_groups'],$n['filtered'],$n['filtered_extent'],$n['ui_access'],$n['appcontainer'],$n['policy_no_write_up'],$n['privilege_count'],$n['enabled'],$n['enabled_notify'],$n['high_assigned'],$n['high_enabled'])
    $n=$null
    $script:phase='FINAL_REPEAT'
    Repeat-Roles;Repeat-Chains $stageChains;Repeat-Chains $chains
    Require ($script:directCount-eq$script:modeProfile.direct -and $script:ordinal-eq($script:modeProfile.direct-1) -and $script:held.Count-eq$script:modeProfile.finalHeld -and
             $script:hashes-eq$script:modeProfile.hashes -and $script:hashBytes-eq$terminalBudget.weighted -and
             $script:hashBytes-le2147483648L -and $script:firstBytes-eq$terminalBudget.first -and
             $script:prewriterAdmitted -and $script:openKnown -and $script:auxClosed -and $script:localRetired -and $script:eventClose -and
             $script:bootstrapHttpKnown -and $script:bootstrapAuxKnown -and $script:vaultHttpKnown -and
             $script:vaultAuxKnown -and $script:vaultStageOwnersKnown -and -not $script:unknownDirect -and
             $script:buildWatch.ElapsedMilliseconds-lt900000) 'FINAL_ROSTER'
    $decision=0
}catch{
    Write-Host ("CFAPI_CLEAN_CALLER_TOKEN_NATIVE_GATE HOLD phase={0} ordinal={1} direct={2} unknown_direct={3}" -f
        $script:phase,$script:ordinal,$script:directCount,[int]$script:unknownDirect)
    $reason=$_.Exception.Message
    if($reason-cmatch'\A[A-Z_]{1,48}\z'){Write-Host ('CFAPI_CLEAN_CALLER_TOKEN_NATIVE_REASON '+$reason)}
    else{Write-Host ('CFAPI_CLEAN_CALLER_TOKEN_NATIVE_EXCEPTION '+$_.Exception.GetType().Name)}
}finally{
    $token=$null
    try{B-RemoveToken}catch{$script:eventClose=$false}
    if($continuationLoaded){
        if($tokenHostLoaded -and $vaultLoaded -and $tokenReceiptLoaded -and $driverLoaded -and
           $script:bootstrapHttpKnown -and $script:bootstrapAuxKnown -and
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
   $script:buildWatch.ElapsedMilliseconds-lt900000 -and $terminalReceipt.state-ceq'OBSERVED'){
    Write-Host ("FLITZ_CFAPI_CALLER_TOKEN_METADATA_NATIVE_R0 PASS fixed_actors=5 source_exact=3 stock_exact=31 compile=2 link=1 native=1 direct=4 caller_readers_closed=1 known_managed_retire=1 final_named_marks=37 held_hashes=324 held_hash_bytes={0} cap=2147483648 prewriter_budget=1 token_observed=1 alias_authority=NO account_provenance=UNASSESSED owner_data=0 physical_powerloss=0 independent_volume=0 rights=UNASSESSED store=UNASSESSED" -f $script:hashBytes)
    return 0
}
Write-Host ("FLITZ_CFAPI_CALLER_TOKEN_METADATA_NATIVE_R0 HOLD direct={0} known_managed_retire={1} named_marks={2} unknown_direct={3} event_known_retire={4}" -f
    $script:directCount,[int]$script:closed,[int]$script:namedMarksRepeated,[int]$script:unknownDirect,[int]$script:eventClose)
return 78

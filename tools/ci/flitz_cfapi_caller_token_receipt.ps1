# Original functions-only token metadata terminal receipt grammar.
# Parent owns the exact direct child and passes only its internally created NoteProperty
# record after natural process signal, dual EOF and known reader/process retirement.
# No source acquisition, process, account, token operation, mapping or CFAPI action.
function CTM-DirectLine($receipt){
    Require (-not [object]::ReferenceEquals($receipt,$null) -and $receipt -is [pscustomobject]) 'CTM_DIRECT_TYPE'
    $properties=@($receipt.PSObject.Properties)
    $names=@('code','stdout','stderr','outBytes','errBytes','naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')
    Require ($properties.Count-eq$names.Count) 'CTM_DIRECT_ROSTER'
    $fields=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    for($i=0;$i-lt$names.Count;$i++){
        $p=$properties[$i]
        Require ($p-is[Management.Automation.PSNoteProperty] -and $p.Name-ceq$names[$i]) 'CTM_DIRECT_PROPERTY'
        $fields.Add($names[$i],$p.Value)
    }
    foreach($name in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
        Require ($fields[$name]-is[bool] -and $fields[$name]) 'CTM_DIRECT_RETIRE'
    }
    Require ($fields['code']-is[int] -and $fields['code']-in@(0,78) -and
        $fields['outBytes']-is[int] -and $fields['errBytes']-is[int] -and
        $fields['stdout']-is[string] -and $fields['stderr']-is[string] -and
        $fields['outBytes']-ge1 -and $fields['outBytes']-le2048 -and $fields['errBytes']-eq0 -and
        $fields['stderr'].Length-eq0 -and $fields['stdout'].Length-eq$fields['outBytes']) 'CTM_DIRECT_OUTPUT'
    $line=$fields['stdout']
    if($line.EndsWith("`r`n",[StringComparison]::Ordinal)){
        $line=$line.Substring(0,$line.Length-2)
    }elseif($line.EndsWith("`n",[StringComparison]::Ordinal)){
        $line=$line.Substring(0,$line.Length-1)
    }else{throw 'CTM_LINE_END'}
    Require ($line.Length-gt0 -and $line-cmatch '\A[ -~]+\z') 'CTM_LINE_ASCII'
    return [pscustomobject]@{code=$fields['code'];line=$line}
}
function CTM-Fields([string[]]$atoms,[string[]]$names){
    Require ($atoms.Count-eq($names.Count+2)) 'CTM_ATOM_COUNT'
    $fields=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    for($i=0;$i-lt$names.Count;$i++){
        $atom=$atoms[$i+2];$prefix=$names[$i]+'='
        Require ($atom.StartsWith($prefix,[StringComparison]::Ordinal) -and $atom.Length-gt$prefix.Length) 'CTM_ATOM_KEY'
        $fields.Add($names[$i],$atom.Substring($prefix.Length))
    }
    return ,$fields
}
function CTM-UInt([string]$value,[int]$max){
    Require ($value-cmatch '\A(?:0|[1-9][0-9]{0,2})\z') 'CTM_DECIMAL'
    $n=[int]::Parse($value,[Globalization.NumberStyles]::None,[Globalization.CultureInfo]::InvariantCulture)
    Require ($n-ge0 -and $n-le$max) 'CTM_COUNT'
    return $n
}
function CTM-Observed($f){
    $classes=@('PREEXISTING_ORDINARY_SHAPE','PREEXISTING_FILTERED_ADMIN_SHAPE','ADMIN_OR_OTHER_SHAPE')
    Require ($f['class']-cin$classes -and $f['integrity']-cin@('MEDIUM','BELOW_MEDIUM','HIGH_OR_ABOVE','MEDIUM_OTHER') -and
        $f['admin_group']-cin@('ABSENT','DENY_ONLY','ENABLED','DISABLED')) 'CTM_ENUM'
    $n=[Collections.Generic.Dictionary[string,int]]::new([StringComparer]::Ordinal)
    foreach($name in @('elevated','nonzero_session','service','user_default_owner','effective_admin','filtered','ui_access','appcontainer','policy_no_write_up')){
        $n.Add($name,(CTM-UInt $f[$name] 1))
    }
    foreach($name in @('groups','restricted_groups','privilege_count','enabled')){
        $n.Add($name,(CTM-UInt $f[$name] 128))
    }
    $n.Add('type',(CTM-UInt $f['type'] 3))
    $n.Add('filtered_extent',(CTM-UInt $f['filtered_extent'] 4))
    $n.Add('enabled_notify',(CTM-UInt $f['enabled_notify'] 1))
    $n.Add('high_assigned',(CTM-UInt $f['high_assigned'] 16))
    $n.Add('high_enabled',(CTM-UInt $f['high_enabled'] 16))
    Require ($n['type']-ge1 -and $n['groups']-ge1 -and
        $n['filtered_extent']-in@(1,4) -and $n['enabled']-le$n['privilege_count'] -and
        $n['enabled_notify']-le$n['enabled'] -and $n['high_assigned']-le$n['privilege_count'] -and
        $n['high_enabled']-le$n['high_assigned'] -and $n['high_enabled']-le$n['enabled']) 'CTM_RELATION'
    foreach($name in @('stats_same','thread_absent','known_token_close')){Require ($f[$name]-ceq'1') 'CTM_TOKEN_RETIRE'}
    Require ($f['account_provenance']-ceq'UNASSESSED') 'CTM_ACCOUNT_SCOPE'
    foreach($name in @('alias_authority','mapping','cfapi','child','mutation','explicit_token_create','explicit_impersonation','owner_data')){
        Require ($f[$name]-ceq'NO') 'CTM_NO_AUTHORITY'
    }
    $common=$n['service']-eq0 -and $n['nonzero_session']-eq1 -and $n['elevated']-eq0 -and
        $f['integrity']-ceq'MEDIUM' -and $n['ui_access']-eq0 -and $n['appcontainer']-eq0 -and
        $n['effective_admin']-eq0 -and $n['policy_no_write_up']-eq1 -and
        $n['high_enabled']-eq0 -and $n['enabled']-eq$n['enabled_notify']
    $ordinary=$common -and $n['type']-eq1 -and $f['admin_group']-ceq'ABSENT' -and
        $n['filtered']-eq0 -and $n['restricted_groups']-eq0 -and $n['high_assigned']-eq0
    $filtered=$common -and $n['type']-eq3 -and $f['admin_group']-ceq'DENY_ONLY' -and $n['filtered']-eq1
    $expected=if($ordinary){'PREEXISTING_ORDINARY_SHAPE'}elseif($filtered){'PREEXISTING_FILTERED_ADMIN_SHAPE'}else{'ADMIN_OR_OTHER_SHAPE'}
    Require ($f['class']-ceq$expected) 'CTM_CLASS_RELATION'
    # Typed facts only. Never return the raw child stdout, raw SID/LUID or a capability.
    return [pscustomobject]@{state='OBSERVED';code=0;shape=$expected;integrity=$f['integrity'];adminGroup=$f['admin_group'];numbers=$n;accountProvenance='UNASSESSED';aliasAuthority='NO'}
}
function CTM-Hold([string[]]$atoms){
    Require ($atoms.Count-ge3 -and $atoms[2].StartsWith('phase=',[StringComparison]::Ordinal)) 'CTM_HOLD_SHAPE'
    $phase=$atoms[2].Substring(6)
    $knownPhases=@('ENV_VALUE','TOKEN_ADMIN_DUPLICATE','TOKEN_ADMIN_EFFECTIVE','TOKEN_ADMIN_EFFECTIVE_SHAPE','TOKEN_ADMIN_SID','TOKEN_ADMIN_SID_SHAPE','TOKEN_ARGC','TOKEN_BOOLEAN_SHAPE','TOKEN_CONTAINER','TOKEN_ELEVATION','TOKEN_EMPTY_GROUP_SHAPE','TOKEN_FILTERED_EXTENT','TOKEN_FILTERED_GUARD','TOKEN_FILTERED_QUERY','TOKEN_FILTERED_REPEAT','TOKEN_FILTERED_VALUE','TOKEN_GROUPS_QUERY','TOKEN_GROUP_COUNT','TOKEN_GROUP_COUNT_EXTENT','TOKEN_GROUP_DUPLICATE','TOKEN_GROUP_FLAGS','TOKEN_GROUP_SID','TOKEN_GROUP_TABLE','TOKEN_HOSTED_SCOPE','TOKEN_INTEGRITY_AUTHORITY','TOKEN_INTEGRITY_EXTENT','TOKEN_INTEGRITY_QUERY','TOKEN_INTEGRITY_SID','TOKEN_NOTIFY_LUID','TOKEN_NOTIFY_ZERO','TOKEN_OPEN','TOKEN_OWNER_EXTENT','TOKEN_OWNER_QUERY','TOKEN_OWNER_RETIRE','TOKEN_OWNER_SID','TOKEN_OWNER_STATE','TOKEN_POLICY','TOKEN_POLICY_SHAPE','TOKEN_PRIVILEGES_COUNT','TOKEN_PRIVILEGES_EXTENT','TOKEN_PRIVILEGES_QUERY','TOKEN_PRIVILEGE_ACTIVE_REMOVED','TOKEN_PRIVILEGE_ALIAS','TOKEN_PRIVILEGE_DUPLICATE','TOKEN_PRIVILEGE_FLAGS','TOKEN_PRIVILEGE_ID','TOKEN_PRIVILEGE_LUID','TOKEN_PRIVILEGE_ZERO','TOKEN_PROCESS_CLOSE','TOKEN_QUERY_EXTENT','TOKEN_SCALAR_EXTENT','TOKEN_SESSION','TOKEN_STATS_FIRST','TOKEN_STATS_LAST','TOKEN_STATS_REPEAT','TOKEN_STATS_SHAPE','TOKEN_THREAD_ACQUIRE_UNKNOWN','TOKEN_THREAD_CLOSE','TOKEN_THREAD_HANDLE','TOKEN_THREAD_PRESENT','TOKEN_THREAD_UNKNOWN','TOKEN_TYPE','TOKEN_UI','TOKEN_USER_EXTENT','TOKEN_USER_QUERY','TOKEN_USER_SID')
    $suffix=@('alias_authority','mapping','cfapi','child','mutation','explicit_token_create','explicit_impersonation','no_successor','owner_retire_known')
    $names=if($phase-ceq'UNEXPECTED'){@('phase')+$suffix}else{@('phase','code')+$suffix}
    $f=CTM-Fields $atoms $names
    Require ($f['phase']-ceq$phase -and ($phase-ceq'UNEXPECTED' -or $phase-cin$knownPhases)) 'CTM_HOLD_PHASE'
    $errorClass=if($phase-ceq'UNEXPECTED'){'UNEXPECTED'}else{
        Require ($f['code']-cmatch '\A0x[0-9a-f]{8}\z') 'CTM_HOLD_CODE'
        'DWORD'
    }
    $errorCode=if($phase-ceq'UNEXPECTED'){'NONE'}else{$f['code'].Substring(2).ToUpperInvariant()}
    Require (($errorClass-ceq'DWORD' -and $errorCode-cmatch'\A[0-9A-F]{8}\z') -or
        ($errorClass-ceq'UNEXPECTED' -and $errorCode-ceq'NONE')) 'CTM_HOLD_TYPED_CODE'
    foreach($name in @('alias_authority','mapping','cfapi','child','mutation','explicit_token_create','explicit_impersonation')){
        Require ($f[$name]-ceq'NO') 'CTM_HOLD_AUTHORITY'
    }
    Require ($f['no_successor']-ceq'1') 'CTM_HOLD_SUCCESSOR'
    $retired=CTM-UInt $f['owner_retire_known'] 1
    return [pscustomobject]@{state='HOLD';code=78;phase=$phase;errorClass=$errorClass;errorCode=$errorCode;ownerRetired=$retired;aliasAuthority='NO'}
}
function CTM-Receipt($receipt){
    $r=CTM-DirectLine $receipt
    $atoms=$r.line.Split([char]' ')
    Require ($atoms.Count-ge2 -and $atoms[0]-ceq'FLITZ_CFAPI_CALLER_TOKEN_METADATA_R1') 'CTM_MARKER'
    if($r.code-eq0){
        Require ($atoms[1]-ceq'OBSERVED') 'CTM_TERMINAL'
        $names=@('class','type','elevated','integrity','nonzero_session','service','user_default_owner','groups','admin_group','effective_admin','restricted_groups','filtered','filtered_extent','ui_access','appcontainer','policy_no_write_up','privilege_count','enabled','enabled_notify','high_assigned','high_enabled','stats_same','thread_absent','known_token_close','account_provenance','alias_authority','mapping','cfapi','child','mutation','explicit_token_create','explicit_impersonation','owner_data')
        $f=CTM-Fields $atoms $names
        return (CTM-Observed $f)
    }
    Require ($r.code-eq78 -and $atoms[1]-ceq'HOLD') 'CTM_TERMINAL'
    return (CTM-Hold $atoms)
}

# Exact synthetic terminal grammar controls. No OS, acquisition, process or mutation.
function CTM-KatOwner([string]$line,[int]$code){
    return [pscustomobject]@{
        code=$code;stdout=$line;stderr='';outBytes=[int]$line.Length;errBytes=[int]0
        naturalKnown=$true;dualEof=$true;stdoutReaderClosed=$true;stderrReaderClosed=$true;processClosed=$true;knownClose=$true
    }
}
function CTM-KatRefuse($receipt){
    try{
        $null=CTM-Receipt $receipt
    }catch{
        Require ($_.Exception.Message-cmatch '\ACTM_[A-Z_]{1,48}\z') 'CTM_KAT_REFUSAL_CLASS'
        return
    }
    throw 'CTM_KAT_ADMITTED'
}
function CTM-ReceiptKat{
    $ordinary='FLITZ_CFAPI_CALLER_TOKEN_METADATA_R1 OBSERVED class=PREEXISTING_ORDINARY_SHAPE type=1 elevated=0 integrity=MEDIUM nonzero_session=1 service=0 user_default_owner=1 groups=4 admin_group=ABSENT effective_admin=0 restricted_groups=0 filtered=0 filtered_extent=1 ui_access=0 appcontainer=0 policy_no_write_up=1 privilege_count=2 enabled=1 enabled_notify=1 high_assigned=0 high_enabled=0 stats_same=1 thread_absent=1 known_token_close=1 account_provenance=UNASSESSED alias_authority=NO mapping=NO cfapi=NO child=NO mutation=NO explicit_token_create=NO explicit_impersonation=NO owner_data=NO'
    $filtered=$ordinary.Replace('class=PREEXISTING_ORDINARY_SHAPE','class=PREEXISTING_FILTERED_ADMIN_SHAPE').Replace('type=1','type=3').Replace('admin_group=ABSENT','admin_group=DENY_ONLY').Replace('filtered=0','filtered=1').Replace('filtered_extent=1','filtered_extent=4')
    $other=$ordinary.Replace('class=PREEXISTING_ORDINARY_SHAPE','class=ADMIN_OR_OTHER_SHAPE').Replace('elevated=0','elevated=1').Replace('integrity=MEDIUM','integrity=HIGH_OR_ABOVE').Replace('admin_group=ABSENT','admin_group=ENABLED').Replace('effective_admin=0','effective_admin=1')
    $holds=@('FLITZ_CFAPI_CALLER_TOKEN_METADATA_R1 HOLD phase=TOKEN_FILTERED_EXTENT code=0x00ab12cd alias_authority=NO mapping=NO cfapi=NO child=NO mutation=NO explicit_token_create=NO explicit_impersonation=NO no_successor=1 owner_retire_known=1','FLITZ_CFAPI_CALLER_TOKEN_METADATA_R1 HOLD phase=UNEXPECTED alias_authority=NO mapping=NO cfapi=NO child=NO mutation=NO explicit_token_create=NO explicit_impersonation=NO no_successor=1 owner_retire_known=0')
    $positive=0;$refused=0
    foreach($line in @($ordinary,$filtered,$other)){
        foreach($end in @("`n","`r`n")){
            $q=CTM-Receipt (CTM-KatOwner ($line+$end) 0)
            Require ($q.state-ceq'OBSERVED' -and $q.code-eq0 -and $q.aliasAuthority-ceq'NO' -and
                $q.accountProvenance-ceq'UNASSESSED' -and $line.Contains('class='+$q.shape+' ')) 'CTM_KAT_OBSERVED'
            $positive+=1
        }
    }
    foreach($line in $holds){
        $q=CTM-Receipt (CTM-KatOwner ($line+"`n") 78)
        $expectedCode=if($line.Contains('phase=UNEXPECTED ')){'NONE'}else{'00AB12CD'}
        Require ($q.state-ceq'HOLD' -and $q.code-eq78 -and $q.aliasAuthority-ceq'NO' -and
            $q.errorCode-ceq$expectedCode) 'CTM_KAT_HOLD'
        $positive+=1
    }
    $atoms=$ordinary.Split([char]' ')
    Require ($atoms.Count-eq35) 'CTM_KAT_ATOMS'
    for($i=2;$i-lt$atoms.Count;$i++){
        $bad=[string[]]$atoms.Clone();$key=$atoms[$i].Split([char]'=')[0];$bad[$i]=$key+'=__'
        CTM-KatRefuse (CTM-KatOwner ([string]::Join(' ',$bad)+"`n") 0);$refused+=1
        $missing=[Collections.Generic.List[string]]::new()
        for($j=0;$j-lt$atoms.Count;$j++){if($j-ne$i){$missing.Add($atoms[$j])}}
        CTM-KatRefuse (CTM-KatOwner ([string]::Join(' ',$missing.ToArray())+"`n") 0);$refused+=1
    }
    $relations=@(
        @('type=1','type=0'),
        @('groups=4','groups=0'),
        @('groups=4','groups=129'),
        @('filtered_extent=1','filtered_extent=0'),
        @('filtered_extent=1','filtered_extent=2'),
        @('privilege_count=2','privilege_count=0'),
        @('enabled=1','enabled=3'),
        @('enabled=1','enabled=0'),
        @('enabled_notify=1','enabled_notify=2'),
        @('high_assigned=0','high_assigned=17'),
        @('high_enabled=0','high_enabled=1'),
        @('high_assigned=0','high_assigned=3'),
        @('class=PREEXISTING_ORDINARY_SHAPE','class=ADMIN_OR_OTHER_SHAPE'),
        @('type=1','type=3'),
        @('admin_group=ABSENT','admin_group=DENY_ONLY'),
        @('effective_admin=0','effective_admin=1'),
        @('filtered=0','filtered=1'),
        @('restricted_groups=0','restricted_groups=1'),
        @('high_assigned=0','high_assigned=1'),
        @('privilege_count=2','privilege_count=02'),
        @('privilege_count=2','privilege_count=+2')
    )
    foreach($pair in $relations){
        Require ($ordinary.Contains($pair[0])) 'CTM_KAT_CONTROL'
        CTM-KatRefuse (CTM-KatOwner ($ordinary.Replace($pair[0],$pair[1])+"`n") 0);$refused+=1
    }
    foreach($line in @($ordinary,($ordinary+"`r"),($ordinary+"`n`n"),($ordinary+" `n"),($ordinary.Replace(' OBSERVED ','  OBSERVED ')+"`n"),($ordinary.Replace(' OBSERVED ',' observed ')+"`n"),($ordinary+" class=ADMIN_OR_OTHER_SHAPE`n"),($ordinary.Replace('type=1 elevated=0','elevated=0 type=1')+"`n"))){
        CTM-KatRefuse (CTM-KatOwner $line 0);$refused+=1
    }
    foreach($line in @($holds[0].Replace('TOKEN_FILTERED_EXTENT','UNKNOWN'),$holds[0].Replace('0x00ab12cd','0xABCD0000'),$holds[0].Replace('no_successor=1','no_successor=0'),$holds[1].Replace('UNEXPECTED','UNEXPECTED code=0x00000000'),$holds[1].Replace('owner_retire_known=0','owner_retire_known=2'))){
        CTM-KatRefuse (CTM-KatOwner ($line+"`n") 78);$refused+=1
    }
    CTM-KatRefuse (CTM-KatOwner ($ordinary+"`n") 78);$refused+=1
    CTM-KatRefuse (CTM-KatOwner ($holds[0]+"`n") 0);$refused+=1
    foreach($name in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
        $q=CTM-KatOwner ($ordinary+"`n") 0;$q.PSObject.Properties[$name].Value=$false
        CTM-KatRefuse $q;$refused+=1
        $q=CTM-KatOwner ($ordinary+"`n") 0;$q.PSObject.Properties[$name].Value='true'
        CTM-KatRefuse $q;$refused+=1
    }
    foreach($name in @('code','outBytes','errBytes')){
        $q=CTM-KatOwner ($ordinary+"`n") 0;$q.PSObject.Properties[$name].Value=[long]$q.PSObject.Properties[$name].Value
        CTM-KatRefuse $q;$refused+=1
    }
    $q=CTM-KatOwner ($ordinary+"`n") 0;$q.stdout=$ordinary;$q.outBytes=[int]($ordinary.Length+1)
    CTM-KatRefuse $q;$refused+=1
    $q=CTM-KatOwner ($ordinary+"`n") 0;$q.stderr='x';$q.errBytes=1
    CTM-KatRefuse $q;$refused+=1
    $q=CTM-KatOwner ($ordinary+"`n") 0;$null=$q.PSObject.Properties.Remove('knownClose')
    CTM-KatRefuse $q;$refused+=1
    CTM-KatRefuse $null;$refused+=1
    CTM-KatRefuse (CTM-KatOwner (('x'*2049)+"`n") 0);$refused+=1
    Require ($positive-eq8 -and $refused-eq122) 'CTM_KAT_TOTALS'
    return 'FLITZ_CFAPI_CALLER_TOKEN_METADATA_PURE_R0 state=PASS positive=8 refused=122 process=NO native=NO raw=NO alias_authority=NO'
}

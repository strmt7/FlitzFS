# Original fixed private persistent native receipt parser and synthetic KAT.
# Functions only. No process, filesystem, HTTP, owner path or generic runner.
# Native success is raw LF. C-runtime terminal error can be exact LF or CRLF.
# Private authority is returned only to an already-retired fixed parent.
function PVA-Need([bool]$good,[string]$reason){
    if(-not $good){throw $reason}
}
function PVA-DirectResult($result,[int]$expectedCode){
    PVA-Need ($expectedCode-in@(0,78) -and $null-ne$result -and $result-is[pscustomobject]) 'PVA_RELAY_DIRECT_SCOPE'
    $expected=@('code','stdout','stderr','outBytes','errBytes','naturalKnown','dualEof',
                'stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')
    $names=@($result.PSObject.Properties.Name)
    PVA-Need ($names.Count-eq$expected.Count) 'PVA_RELAY_DIRECT_ROSTER'
    foreach($name in $expected){PVA-Need ($names-ccontains$name) 'PVA_RELAY_DIRECT_ROSTER'}
    foreach($name in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
        $flag=$result.PSObject.Properties[$name].Value
        PVA-Need ($flag-is[bool] -and $flag) 'PVA_RELAY_UNKNOWN_OWNER'
    }
    PVA-Need ($result.code-is[int] -and $result.code-eq$expectedCode -and
              $result.outBytes-is[int] -and $result.outBytes-ge0 -and $result.outBytes-le1024 -and
              $result.errBytes-is[int] -and $result.errBytes-ge0 -and $result.errBytes-le256 -and
              $result.stdout-is[string] -and $result.stderr-is[string] -and
              $result.stdout.Length-eq$result.outBytes -and $result.stderr.Length-eq$result.errBytes) 'PVA_RELAY_DIRECT_RESULT'
    if($expectedCode-eq0){
        PVA-Need ($result.errBytes-eq0 -and $result.stdout.Length-gt0 -and
                  $result.stdout-cnotmatch '[^\x20-\x7e\n]' -and
                  $result.stdout.EndsWith([string][char]10,[StringComparison]::Ordinal)) 'PVA_RELAY_SUCCESS_TEXT'
    }else{
        PVA-Need ($result.outBytes-eq0 -and $result.errBytes-gt0 -and
                  $result.stderr-cnotmatch '[^\x20-\x7e\r\n]') 'PVA_RELAY_HOLD_TEXT'
    }
}
function PVA-Authority($authority){
    PVA-Need ($authority-is[string] -and $authority.Length-eq266) 'PVA_RELAY_AUTH_EXTENT'
    $pattern='\AFLITZ_PERSIST_AUTH1 ([0-9a-f]{16}) ([0-9a-f]{32}) ([0-9a-f]{32}) ([0-9a-f]{32}) ([0-9a-f]{64}) ([0-9a-f]{64})\n\z'
    $m=[regex]::Match($authority,$pattern,[Text.RegularExpressions.RegexOptions]::CultureInvariant)
    PVA-Need ($m.Success -and $m.Groups.Count-eq7) 'PVA_RELAY_AUTH_TEXT'
    $fields=[string[]]::new(6)
    for($i=0;$i-lt6;$i++){
        $field=$m.Groups[$i+1].Value
        PVA-Need ($field-cne('0'*$field.Length)) 'PVA_RELAY_AUTH_ZERO'
        $fields[$i]=$field
    }
    PVA-Need ($fields[1]-cne$fields[2] -and $fields[1]-cne$fields[3] -and $fields[2]-cne$fields[3] -and
              $fields[4]-cne$fields[5]) 'PVA_RELAY_AUTH_ALIAS'
    $canonical='FLITZ_PERSIST_AUTH1 '+($fields-join ' ')+[string][char]10
    PVA-Need ($canonical-ceq$authority) 'PVA_RELAY_AUTH_CANONICAL'
    return ,$fields
}
function PVA-ExpectedReceipt([string]$phase){
    if($phase-ceq'PRODUCER'){return ('FLITZ_CLEAN_NATIVE_PERSISTENT_PRODUCER_R1 PASS generations=2 identities=11 writer_flush_close=8 cold_reads=16 cold_closes=8 guard_open=18 guard_reads=36 guard_close=18 final_named=26 authority_bytes=266 authority_refused=13 preflight_refused=5 known_close=1 no_delete=1 no_overwrite=1 physical_powerloss=0 provider=0 owner_data=0'+[string][char]10)}
    if($phase-ceq'CURRENT'){return ('FLITZ_CLEAN_NATIVE_PERSISTENT_CURRENT_R1 PASS selected=2 tail=2 mode=RETAINED_CURRENT body_reads=10 metadata_only=3 file_closes=8 final_named=8 fragments=3 logical_compared=135173 second_move_refused=1 no_delete=1 no_fallback=1 known_close=1 prior_flush_evidence=0 provider=0 owner_data=0'+[string][char]10)}
    if($phase-ceq'PRIOR_REVIEWED'){return ('FLITZ_CLEAN_NATIVE_PERSISTENT_PRIOR_R1 PASS selected=1 tail=2 mode=EXPLICIT_READ_ONLY body_reads=10 metadata_only=3 file_closes=8 final_named=8 fragments=3 logical_compared=135173 current_move_refused=1 no_delete=1 no_fallback=1 known_close=1 prior_flush_evidence=0 provider=0 owner_data=0'+[string][char]10)}
    if($phase-ceq'HOLD_ANCHOR'){return ('FLITZ_CLEAN_NATIVE_PERSISTENT_HOLD_R1 PASS deliberate_anchor_hold=1 selected=0 body_reads=10 metadata_only=3 file_closes=8 final_named=8 read_refused=1 move_refused=1 no_delete=1 no_fallback=1 known_close=1 prior_flush_evidence=0 provider=0 owner_data=0'+[string][char]10)}
    throw 'PVA_RELAY_PHASE'
}
function PVA-ReadProducer($result){
    PVA-DirectResult $result 0
    $receipt=PVA-ExpectedReceipt 'PRODUCER'
    PVA-Need ($receipt.Length-eq330 -and $result.outBytes-eq596 -and
              [string]::Equals($result.stdout.Substring(0,330),$receipt,[StringComparison]::Ordinal)) 'PVA_RELAY_PRODUCER_RECEIPT'
    $authority=$result.stdout.Substring(330)
    $arguments=PVA-Authority $authority
    PVA-Need ($arguments-is[string[]] -and $arguments.Length-eq6) 'PVA_RELAY_AUTH_ROSTER'
    return [pscustomobject]@{publicLine=$receipt.Substring(0,329);privateAuthority=$authority;privateArguments=$arguments}
}
function PVA-ReadConsumer($result,[string]$phase){
    PVA-Need ($phase-cin@('CURRENT','PRIOR_REVIEWED','HOLD_ANCHOR')) 'PVA_RELAY_PHASE'
    PVA-DirectResult $result 0
    $receipt=PVA-ExpectedReceipt $phase
    $extent=if($phase-ceq'CURRENT'){289}elseif($phase-ceq'PRIOR_REVIEWED'){290}else{254}
    PVA-Need ($receipt.Length-eq$extent -and $result.outBytes-eq$extent -and
              [string]::Equals($result.stdout,$receipt,[StringComparison]::Ordinal)) 'PVA_RELAY_CONSUMER_RECEIPT'
    return [pscustomobject]@{publicLine=$receipt.Substring(0,$extent-1);privateAuthority=$null}
}
function PVA-ReadFiniteHold($result){
    PVA-DirectResult $result 78
    # Fixed original own native error labels only. Unknown shared transport,
    # unexpected raw output, additional text or malformed geometry remains a
    # typed HOLD at the caller; no arbitrary phase or error string is printed.
    $phases=@('PVA_ABSENCE_UNKNOWN','PVA_ABSENT_PRESENT','PVA_ARGC','PVA_BODY_REPEAT','PVA_COLD_BODY','PVA_COLD_ID','PVA_COMMIT','PVA_CONSUMER_IDS','PVA_CONTROL','PVA_DEPTH','PVA_DESCRIPTOR_FREE','PVA_DUAL_HASH','PVA_EOF','PVA_EXTENT','PVA_EXTERNAL_BODY','PVA_EXTERNAL_CANONICAL','PVA_EXTERNAL_EXTENT','PVA_EXTERNAL_REFUSAL','PVA_EXTERNAL_SEPARATOR','PVA_EXTERNAL_SHAPE','PVA_EXTERNAL_TEXT','PVA_FILE_MARK','PVA_FILE_TYPE','PVA_FIXED_ANCHOR','PVA_FIXED_CHAIN','PVA_FRESH_COUNTS','PVA_GUARD_BODY','PVA_GUARD_CAP','PVA_HEX','PVA_HEX_EXTENT','PVA_ID','PVA_ID_ALIAS','PVA_ID_ANCESTOR','PVA_ID_SCOPE','PVA_INPUT','PVA_OUTER_ID','PVA_PATH','PVA_PIPE','PVA_PREFLIGHT_REFUSAL','PVA_PRODUCER_IDS','PVA_READ','PVA_READ_EXTENT','PVA_ROLE','PVA_ROOT_IDS','PVA_ROSTER','PVA_ROSTER_CAP','PVA_ROSTER_CLOSE','PVA_ROSTER_OPEN','PVA_SEEK','PVA_SELECTION','PVA_STREAM_QUERY','PVA_STREAM_SHAPE','PVA_TEST_CONTROL','PVA_WRITE_ORDER','PVA_WRITTEN_ID')
    $tag='FLITZ_CLEAN_NATIVE_PERSISTENT_R1'
    $unexpected=$tag+' HOLD phase=UNEXPECTED no_retry=1 no_delete=1 known_cleanup=0'
    if($result.stderr-ceq($unexpected+[string][char]10) -or
       $result.stderr-ceq($unexpected+[string][char]13+[string][char]10)){
        return [pscustomobject]@{publicLine='FLITZ_PRIVATE_NATIVE_PERSIST_RELAY_NATIVE_HOLD phase=UNEXPECTED code=NONE no_retry=1 no_delete=1 known_cleanup=0 successor=NO';successor=$false}
    }
    $pattern='\A'+[regex]::Escape($tag)+' HOLD phase=([A-Z][A-Z0-9_]{1,47}) code=(0x[0-9a-f]{8}) no_retry=1 no_delete=1 known_cleanup=0(?:\r\n|\n)\z'
    $m=[regex]::Match($result.stderr,$pattern,[Text.RegularExpressions.RegexOptions]::CultureInvariant)
    PVA-Need ($m.Success -and $m.Groups.Count-eq3) 'PVA_RELAY_HOLD_LINE'
    $phase=$m.Groups[1].Value;$code=$m.Groups[2].Value
    PVA-Need ($phases-ccontains$phase) 'PVA_RELAY_HOLD_PHASE'
    return [pscustomobject]@{
        publicLine=('FLITZ_PRIVATE_NATIVE_PERSIST_RELAY_NATIVE_HOLD phase='+$phase+' code='+$code+
                    ' no_retry=1 no_delete=1 known_cleanup=0 successor=NO')
        successor=$false
    }
}

# Pure authored KAT. This produces fixed synthetic objects only; no native
# process, path, authority file or source/network access occurs.
function PVA-KatResult([int]$code,[string]$stdout,[string]$stderr){
    return [pscustomobject]@{code=$code;stdout=$stdout;stderr=$stderr;outBytes=[int]$stdout.Length;errBytes=[int]$stderr.Length;
        naturalKnown=$true;dualEof=$true;stdoutReaderClosed=$true;stderrReaderClosed=$true;processClosed=$true;knownClose=$true}
}
function PVA-KatRefuse([string]$kind,$value,[string]$reason){
    $refused=$false
    try{
        if($kind-ceq'PRODUCER'){[void](PVA-ReadProducer $value)}
        elseif($kind-ceq'CURRENT'){[void](PVA-ReadConsumer $value 'CURRENT')}
        elseif($kind-ceq'PRIOR_REVIEWED'){[void](PVA-ReadConsumer $value 'PRIOR_REVIEWED')}
        elseif($kind-ceq'HOLD_ANCHOR'){[void](PVA-ReadConsumer $value 'HOLD_ANCHOR')}
        elseif($kind-ceq'FINITE_HOLD'){[void](PVA-ReadFiniteHold $value)}
        elseif($kind-ceq'AUTHORITY'){[void](PVA-Authority $value)}
        else{throw 'PVA_RELAY_KAT_KIND'}
    }catch{
        PVA-Need ($_.Exception.Message-ceq$reason) 'PVA_RELAY_KAT_REASON'
        $refused=$true
    }
    PVA-Need $refused 'PVA_RELAY_KAT_REFUSAL'
    return 1
}
function PVA-ReceiptKat{
    $lf=[string][char]10;$crlf=[string][char]13+$lf
    $token='FLITZ_PERSIST_AUTH1 0123456789abcdef 01010101010101010101010101010101 02020202020202020202020202020202 03030303030303030303030303030303 0404040404040404040404040404040404040404040404040404040404040404 0505050505050505050505050505050505050505050505050505050505050505'+$lf
    $producerLine=PVA-ExpectedReceipt 'PRODUCER'
    $currentLine=PVA-ExpectedReceipt 'CURRENT'
    $priorLine=PVA-ExpectedReceipt 'PRIOR_REVIEWED'
    $holdLine=PVA-ExpectedReceipt 'HOLD_ANCHOR'
    $producerBody=$producerLine+$token
    PVA-Need ($producerLine.Length-eq330 -and $producerBody.Length-eq596 -and $token.Length-eq266 -and
              $currentLine.Length-eq289 -and $priorLine.Length-eq290 -and $holdLine.Length-eq254) 'PVA_RELAY_KAT_GEOMETRY'
    $passed=PVA-ReadProducer (PVA-KatResult 0 $producerBody '')
    $again=PVA-Authority $token
    PVA-Need ($passed.publicLine-ceq$producerLine.Substring(0,329) -and $passed.privateAuthority-ceq$token -and
              $passed.privateArguments-is[string[]] -and $again-is[string[]] -and
              $passed.privateArguments.Length-eq6 -and $again.Length-eq6 -and
              -not[object]::ReferenceEquals($passed.privateArguments,$again)) 'PVA_RELAY_KAT_PRODUCER'
    for($i=0;$i-lt6;$i++){PVA-Need ($passed.privateArguments[$i]-ceq$again[$i]) 'PVA_RELAY_KAT_PRODUCER'}
    $positive=1
    foreach($case in @(@('CURRENT',$currentLine),@('PRIOR_REVIEWED',$priorLine),@('HOLD_ANCHOR',$holdLine))){
        $reply=PVA-ReadConsumer (PVA-KatResult 0 $case[1] '') $case[0]
        PVA-Need ($reply.publicLine-ceq$case[1].Substring(0,$case[1].Length-1) -and
                  $null-eq$reply.privateAuthority) 'PVA_RELAY_KAT_CONSUMER'
        $positive++
    }
    $known='FLITZ_CLEAN_NATIVE_PERSISTENT_R1 HOLD phase=PVA_EXTERNAL_BODY code=0x0000000d no_retry=1 no_delete=1 known_cleanup=0'
    $unexpected='FLITZ_CLEAN_NATIVE_PERSISTENT_R1 HOLD phase=UNEXPECTED no_retry=1 no_delete=1 known_cleanup=0'
    $finite=0
    foreach($ending in @($lf,$crlf)){
        $reply=PVA-ReadFiniteHold (PVA-KatResult 78 '' ($known+$ending))
        PVA-Need ($reply.successor-is[bool] -and -not$reply.successor -and
                  $reply.publicLine-ceq'FLITZ_PRIVATE_NATIVE_PERSIST_RELAY_NATIVE_HOLD phase=PVA_EXTERNAL_BODY code=0x0000000d no_retry=1 no_delete=1 known_cleanup=0 successor=NO') 'PVA_RELAY_KAT_HOLD'
        $finite++
        $reply=PVA-ReadFiniteHold (PVA-KatResult 78 '' ($unexpected+$ending))
        PVA-Need ($reply.successor-is[bool] -and -not$reply.successor -and
                  $reply.publicLine-ceq'FLITZ_PRIVATE_NATIVE_PERSIST_RELAY_NATIVE_HOLD phase=UNEXPECTED code=NONE no_retry=1 no_delete=1 known_cleanup=0 successor=NO') 'PVA_RELAY_KAT_HOLD'
        $finite++
    }
    $refused=0
    foreach($name in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
        foreach($value in @($false,1)){
            $bad=PVA-KatResult 0 $producerBody ''
            $bad.PSObject.Properties[$name].Value=$value
            $refused+=PVA-KatRefuse 'PRODUCER' $bad 'PVA_RELAY_UNKNOWN_OWNER'
        }
    }
    $bad=PVA-KatResult 0 $producerBody '';$bad.PSObject.Properties.Remove('knownClose')
    $refused+=PVA-KatRefuse 'PRODUCER' $bad 'PVA_RELAY_DIRECT_ROSTER'
    $bad=PVA-KatResult 0 $producerBody '';$bad.PSObject.Properties.Add([Management.Automation.PSNoteProperty]::new('extra',$false))
    $refused+=PVA-KatRefuse 'PRODUCER' $bad 'PVA_RELAY_DIRECT_ROSTER'
    $refused+=PVA-KatRefuse 'PRODUCER' $null 'PVA_RELAY_DIRECT_SCOPE'
    foreach($name in @('code','outBytes','errBytes')){
        $bad=PVA-KatResult 0 $producerBody ''
        $bad.PSObject.Properties[$name].Value='0'
        $refused+=PVA-KatRefuse 'PRODUCER' $bad 'PVA_RELAY_DIRECT_RESULT'
    }
    foreach($name in @('stdout','stderr')){
        $bad=PVA-KatResult 0 $producerBody ''
        $bad.PSObject.Properties[$name].Value=1
        $refused+=PVA-KatRefuse 'PRODUCER' $bad 'PVA_RELAY_DIRECT_RESULT'
    }
    $bad=PVA-KatResult 0 $producerBody '';$bad.outBytes--
    $refused+=PVA-KatRefuse 'PRODUCER' $bad 'PVA_RELAY_DIRECT_RESULT'
    $bad=PVA-KatResult 0 $producerBody '';$bad.errBytes++
    $refused+=PVA-KatRefuse 'PRODUCER' $bad 'PVA_RELAY_DIRECT_RESULT'
    $refused+=PVA-KatRefuse 'PRODUCER' (PVA-KatResult 78 $producerBody '') 'PVA_RELAY_DIRECT_RESULT'
    $refused+=PVA-KatRefuse 'PRODUCER' (PVA-KatResult 0 $producerBody 'x') 'PVA_RELAY_SUCCESS_TEXT'
    $refused+=PVA-KatRefuse 'PRODUCER' (PVA-KatResult 0 ($producerBody.Replace($lf,$crlf)) '') 'PVA_RELAY_SUCCESS_TEXT'
    $refused+=PVA-KatRefuse 'PRODUCER' (PVA-KatResult 0 ($producerBody.Substring(0,595)) '') 'PVA_RELAY_SUCCESS_TEXT'
    $refused+=PVA-KatRefuse 'PRODUCER' (PVA-KatResult 0 ($producerBody+$lf) '') 'PVA_RELAY_PRODUCER_RECEIPT'
    $refused+=PVA-KatRefuse 'PRODUCER' (PVA-KatResult 0 ($producerBody.Replace('generations=2','generations=3')) '') 'PVA_RELAY_PRODUCER_RECEIPT'
    $refused+=PVA-KatRefuse 'PRODUCER' (PVA-KatResult 0 ($producerBody.Replace('FLITZ_PERSIST_AUTH1','FLITZ_PERSIST_AUTH2')) '') 'PVA_RELAY_AUTH_TEXT'
    $refused+=PVA-KatRefuse 'AUTHORITY' $null 'PVA_RELAY_AUTH_EXTENT'
    $refused+=PVA-KatRefuse 'AUTHORITY' ($token.Substring(0,265)) 'PVA_RELAY_AUTH_EXTENT'
    $refused+=PVA-KatRefuse 'AUTHORITY' ($token+$lf) 'PVA_RELAY_AUTH_EXTENT'
    $refused+=PVA-KatRefuse 'AUTHORITY' ($token.Replace('FLITZ_PERSIST_AUTH1','FLITZ_PERSIST_AUTH2')) 'PVA_RELAY_AUTH_TEXT'
    $rawFields=PVA-Authority $token
    for($i=0;$i-lt6;$i++){
        $fields=[string[]]($rawFields.Clone());$fields[$i]='0'*$fields[$i].Length
        $refused+=PVA-KatRefuse 'AUTHORITY' ('FLITZ_PERSIST_AUTH1 '+($fields-join ' ')+$lf) 'PVA_RELAY_AUTH_ZERO'
        foreach($badDigit in @('A','g')){
            $fields=[string[]]($rawFields.Clone());$fields[$i]=$badDigit+$fields[$i].Substring(1)
            $refused+=PVA-KatRefuse 'AUTHORITY' ('FLITZ_PERSIST_AUTH1 '+($fields-join ' ')+$lf) 'PVA_RELAY_AUTH_TEXT'
        }
        $fields=[string[]]($rawFields.Clone());$fields[$i]=$fields[$i].Substring(1)
        $refused+=PVA-KatRefuse 'AUTHORITY' ('FLITZ_PERSIST_AUTH1 '+($fields-join ' ')+$lf) 'PVA_RELAY_AUTH_EXTENT'
    }
    foreach($pair in @(@(1,2),@(1,3),@(2,3),@(4,5))){
        $fields=[string[]]($rawFields.Clone());$fields[$pair[1]]=$fields[$pair[0]]
        $refused+=PVA-KatRefuse 'AUTHORITY' ('FLITZ_PERSIST_AUTH1 '+($fields-join ' ')+$lf) 'PVA_RELAY_AUTH_ALIAS'
    }
    $refused+=PVA-KatRefuse 'CURRENT' (PVA-KatResult 0 $priorLine '') 'PVA_RELAY_CONSUMER_RECEIPT'
    $refused+=PVA-KatRefuse 'PRIOR_REVIEWED' (PVA-KatResult 0 $holdLine '') 'PVA_RELAY_CONSUMER_RECEIPT'
    $refused+=PVA-KatRefuse 'HOLD_ANCHOR' (PVA-KatResult 0 $currentLine '') 'PVA_RELAY_CONSUMER_RECEIPT'
    $refused+=PVA-KatRefuse 'CURRENT' (PVA-KatResult 0 ($currentLine+$lf) '') 'PVA_RELAY_CONSUMER_RECEIPT'
    $refused+=PVA-KatRefuse 'FINITE_HOLD' (PVA-KatResult 78 'x' ($known+$lf)) 'PVA_RELAY_HOLD_TEXT'
    $refused+=PVA-KatRefuse 'FINITE_HOLD' (PVA-KatResult 78 '' ($known.Replace('PVA_EXTERNAL_BODY','PVA_UNKNOWN')+$lf)) 'PVA_RELAY_HOLD_PHASE'
    $refused+=PVA-KatRefuse 'FINITE_HOLD' (PVA-KatResult 78 '' ($known.Replace('0x0000000d','0x0000000D')+$lf)) 'PVA_RELAY_HOLD_LINE'
    $refused+=PVA-KatRefuse 'FINITE_HOLD' (PVA-KatResult 78 '' ($known+$lf+$lf)) 'PVA_RELAY_HOLD_LINE'
    $refused+=PVA-KatRefuse 'FINITE_HOLD' (PVA-KatResult 78 '' $known) 'PVA_RELAY_HOLD_LINE'
    $refused+=PVA-KatRefuse 'FINITE_HOLD' (PVA-KatResult 78 '' ($unexpected+' code=0x00000000'+$lf)) 'PVA_RELAY_HOLD_LINE'
    $bad=PVA-KatResult 78 '' ($known+$lf);$bad.stdoutReaderClosed=$false
    $refused+=PVA-KatRefuse 'FINITE_HOLD' $bad 'PVA_RELAY_UNKNOWN_OWNER'
    $refused+=PVA-KatRefuse 'PRODUCER' (PVA-KatResult 0 (('x'*1024)+$lf) '') 'PVA_RELAY_DIRECT_RESULT'
    $phaseRefused=$false
    try{[void](PVA-ReadConsumer (PVA-KatResult 0 $currentLine '') 'OTHER')}catch{
        PVA-Need ($_.Exception.Message-ceq'PVA_RELAY_PHASE') 'PVA_RELAY_KAT_REASON'
        $phaseRefused=$true
    }
    PVA-Need $phaseRefused 'PVA_RELAY_KAT_REFUSAL';$refused++
    [Array]::Clear($passed.privateArguments,0,$passed.privateArguments.Length)
    [Array]::Clear($again,0,$again.Length)
    [Array]::Clear($rawFields,0,$rawFields.Length)
    PVA-Need ($positive-eq4 -and $finite-eq4 -and $refused-eq74) 'PVA_RELAY_KAT_COUNT'
    Write-Host 'FLITZ_PERSISTENT_PRIVATE_RELAY_KAT positive=4 finite_hold=4 refused=74 authority_bytes=266 raw=0 native=0'
}

# Prospective fixed PERSIST build continuation. The shared CI-BuildImage
# owns the exact stock/compiler/link role and project-output checks. No
# native process, path access or acquisition occurs when importing this text.
function PVA-TraceKat{
    V-Need ($script:sourceCustodyMode-ceq'PERSIST' -and $script:hostMode-ceq'PERSIST') 'PVA_TRACE_MODE'
    $roles=V-ExactTable
    V-Need ($roles.Length-eq16 -and (V-Profile).total-eq195229L) 'PVA_TRACE_TABLE'
    $fake=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach($r in $roles){$fake.Add($r.path,[pscustomobject]@{path=('X:\stage\'+$r.path.Replace('/','\'))})}
    $roots=@('X:\stock\vc','X:\stock\ucrt','X:\stock\shared','X:\stock\um')
    $transport='src/cfapi_standalone_transport.cpp'
    $persist='src/clean_native_persistent_vault.cpp'
    $test='tests/test_clean_native_persistent_vault.cpp'
    $nl=[string][char]10
    $t=@('cfapi_standalone_transport.cpp',
        'Note: including file: X:\stage\src\cfapi_standalone_transport.hpp',
        'Note: including file:  X:\stock\um\windows.h',
        'Note: including file:  X:\stage\src\clean_cfapi_directory_path_plan.hpp') -join $nl
    $pLegacy=@('clean_native_persistent_vault.cpp',
        'Note: including file: X:\stage\src\clean_native_persistent_vault.hpp',
        'Note: including file:  X:\stage\src\cfapi_standalone_transport.hpp',
        'Note: including file:   X:\stock\um\windows.h',
        'Note: including file:   X:\stage\src\clean_cfapi_directory_path_plan.hpp',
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
        'Note: including file:    X:\stage\src\clean_cfapi_directory_path_plan.hpp',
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
    $a=V-Trace $t $transport $fake $roots
    $b=V-Trace $p $persist $fake $roots
    $c=V-Trace $testText $test $fake $roots
    V-Need ($a.project-eq2 -and $a.stock-eq1 -and $b.project-eq13 -and $b.stock-eq2 -and
        $c.project-eq9 -and $c.stock-eq2) 'PVA_TRACE_POSITIVE'
    $bad=@(
      [pscustomobject]@{text=(($t -split '\n' | Where-Object {$_ -cnotmatch 'clean_cfapi_directory_path_plan\.hpp$'}) -join $nl);tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=$t.Replace('file:  X:\stage\src\clean_cfapi_directory_path_plan.hpp','file: X:\stage\src\clean_cfapi_directory_path_plan.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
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
      [pscustomobject]@{text=($p+$nl+'Note: including file:  X:\stage\src\clean_snapshot_journal_token.hpp');tu=$persist;roots=$roots;reason='V_TRACE_EDGE'}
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
    V-Need ($refused-eq19) 'PVA_TRACE_TOTAL'
    $text=(V-Profile).text
    $headerRows=@($text.Split([char]10) | Where-Object {$_.StartsWith('src/clean_cfapi_directory_path_plan.hpp|',[StringComparison]::Ordinal)})
    V-Need ($headerRows.Count-eq1) 'V_TABLE_PATH_PLAN_KAT_ROW'
    $tableCases=@(
        [pscustomobject]@{text=$text.Replace($headerRows[0]+$nl,'');reason='V_TABLE_LINES'},
        [pscustomobject]@{text=$text.Replace($headerRows[0]+$nl,$headerRows[0]+$nl+$headerRows[0]+$nl);reason='V_TABLE_LINES'},
        [pscustomobject]@{text=$text.TrimEnd([char]10);reason='V_TABLE_LINES'},
        [pscustomobject]@{text=$text.Replace('src/clean_snapshot_journal_token.hpp','src/foreign.hpp');reason='V_TABLE_ROLE'},
        [pscustomobject]@{text=$text.Replace('|CXX|1','|CXX|2');reason='V_TABLE_ROLE'},
        [pscustomobject]@{text=$text.Replace('|CXX|0','|HEADER|-');reason='V_TABLE_ROLE'}
    )
    $tableRefused=0
    foreach($case in $tableCases){
        $okay=$false
        try{$null=V-ParseTable $case.text}catch{
            if($_.Exception.Message-cne$case.reason){throw};$okay=$true
        }
        V-Need $okay 'PVA_TABLE_KAT_REFUSED';$tableRefused++
    }
    V-Need ($tableRefused-eq6) 'PVA_TABLE_KAT_TOTAL'
    Write-Host 'FLITZ_PERSIST_SNAPSHOT_REGRESSION_TRACE_KAT positive=3 refused=19 table_refused=6 project_edges=24 stock_lexical=5 raw=0'
}

function PVA-ReadActual($run,[int]$ordinal){
    PVA-Need ($script:sourceCustodyMode-ceq'PERSIST' -and $script:hostMode-ceq'PERSIST' -and
        $ordinal-ge4 -and $ordinal-le7 -and $script:ordinal-eq$ordinal -and
        $script:directCount-eq($ordinal+1) -and -not$script:unknownDirect -and
        $null-ne$run -and $run-is[pscustomobject] -and $run.code-is[int]) 'PVA_ACTUAL_DIRECT_SCOPE'
    if($run.code-ne0){
        try{
            $failure=PVA-ReadFiniteHold $run
            PVA-Need ($failure-is[pscustomobject] -and $failure.successor-is[bool] -and
                -not$failure.successor) 'PVA_ACTUAL_HOLD_RECEIPT'
            Write-Host $failure.publicLine
        }catch{Write-Host ("FLITZ_PERSIST_DIRECT_HOLD ordinal={0} finite=0 successor=NO" -f $ordinal)}
        throw 'PVA_ACTUAL_NATIVE_HOLD'
    }
    PVA-DirectResult $run 0
    Write-Host ("FLITZ_PERSIST_DIRECT_NATIVE ordinal={0} code=0 stdout_bytes={1} stderr_bytes=0 natural=1 dual_eof=1 stdout_reader_close=1 stderr_reader_close=1 process_close=1" -f
        $ordinal,$run.outBytes)
}
function PVA-RunPersistent($image,[string]$out,[string]$scratch,[hashtable]$native,$stageChains,$chains){
    PVA-Need ($script:sourceCustodyMode-ceq'PERSIST' -and $script:hostMode-ceq'PERSIST' -and
        $script:ordinal-eq3 -and $script:directCount-eq4 -and $script:held.Count-eq51 -and
        -not$script:unknownDirect -and $image-is[pscustomobject] -and $null-ne$image.stream) 'PVA_ACTUAL_SCOPE'
    $prior=$null;$private=$null;$again=$null;$argv=$null;$run=$null
    $producer=$null;$receipt=$null;$arraysKnown=$true;$phaseComplete=$false
    try{
        $script:phase='PERSIST_PRODUCER';$script:ordinal++
        $run=Invoke-Fixed $image.path @('--produce') $scratch $native 180000
        PVA-ReadActual $run 4
        $producer=PVA-ReadProducer $run
        $run=$null
        $prior=$producer.privateAuthority
        $private=$producer.privateArguments
        $again=PVA-Authority $prior
        PVA-Need ($private-is[string[]] -and $again-is[string[]] -and $private.Length-eq6 -and
            $again.Length-eq6 -and -not[object]::ReferenceEquals($private,$again)) 'PVA_ACTUAL_AUTHORITY'
        for($i=0;$i-lt6;$i++){PVA-Need ($private[$i]-ceq$again[$i]) 'PVA_ACTUAL_AUTHORITY'}
        Write-Host $producer.publicLine;$producer=$null
        CI-OutputRoster $out $stageChains;CI-RepeatAll $stageChains $chains
        $modes=@('CURRENT','PRIOR_REVIEWED','HOLD_ANCHOR')
        $switches=@('--current','--prior-reviewed','--hold-anchor')
        for($j=0;$j-lt3;$j++){
            PVA-Need ($arraysKnown -and $null-eq$argv -and $null-eq$run -and $null-eq$receipt -and
                $script:ordinal-eq(4+$j) -and $script:directCount-eq(5+$j) -and
                $script:held.Count-eq51 -and -not$script:unknownDirect) 'PVA_ACTUAL_PHASE_ORDER'
            for($i=0;$i-lt6;$i++){PVA-Need ($private[$i]-ceq$again[$i]) 'PVA_ACTUAL_AUTHORITY'}
            $script:phase='PERSIST_'+$modes[$j];$script:ordinal++
            $argv=[string[]]::new(7);$argv[0]=$switches[$j]
            for($i=0;$i-lt6;$i++){$argv[$i+1]=$private[$i]}
            PVA-Need (-not[object]::ReferenceEquals($argv,$private) -and
                -not[object]::ReferenceEquals($argv,$again) -and $argv.Length-eq7) 'PVA_ACTUAL_ARGV'
            try{
                $run=Invoke-Fixed $image.path $argv $scratch $native 180000
                PVA-ReadActual $run (5+$j)
                $receipt=PVA-ReadConsumer $run $modes[$j]
                $run=$null
                PVA-Need ($receipt-is[pscustomobject] -and $null-eq$receipt.privateAuthority) 'PVA_ACTUAL_FINAL_AUTHORITY'
            }finally{
                # This distinct per-call array is retired before any next
                # native phase. No retry; clearing references is not zeroization.
                try{[Array]::Clear($argv,0,$argv.Length)}catch{$arraysKnown=$false}
                $argv=$null
            }
            PVA-Need $arraysKnown 'PVA_ACTUAL_ARGV_RETIRE'
            Write-Host $receipt.publicLine;$receipt=$null
            CI-OutputRoster $out $stageChains;CI-RepeatAll $stageChains $chains
        }
        $phaseComplete=$true
    }finally{
        # Own arrays only, at most once each. On an earlier refusal outer held
        # stock/source/image owners remain the generic actor's responsibility.
        if($null-ne$argv){try{[Array]::Clear($argv,0,$argv.Length)}catch{$arraysKnown=$false}}
        if($null-ne$private -and -not[object]::ReferenceEquals($private,$argv)){
            try{[Array]::Clear($private,0,$private.Length)}catch{$arraysKnown=$false}
        }
        if($null-ne$again -and -not[object]::ReferenceEquals($again,$private) -and -not[object]::ReferenceEquals($again,$argv)){
            try{[Array]::Clear($again,0,$again.Length)}catch{$arraysKnown=$false}
        }
        $argv=$null;$private=$null;$again=$null;$producer=$null;$prior=$null;$run=$null;$receipt=$null
    }
    PVA-Need ($arraysKnown -and $phaseComplete) 'PVA_ACTUAL_ARRAY_RETIRE'
    PVA-Need ($script:directCount-eq8 -and $script:ordinal-eq7 -and $script:held.Count-eq51 -and
        -not$script:unknownDirect) 'PVA_ACTUAL_COMPLETE'
    Write-Host 'FLITZ_PERSIST_PHASES_COMPLETE producer=1 current=1 explicit_prior_readonly=1 deliberate_anchor_hold=1 private_relay=3 raw_authority=0 no_retry=1 no_owner_data=1'
}

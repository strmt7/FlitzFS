# Original fixed private native committed-snapshot relay grammar.
# Functions only. No process, filesystem, HTTP, owner path or generic runner.
# Load the exact maintained PERSIST receipt donor first; PVA-Authority
# independently parses the prior private six-field token. No public raw relay.
# The parent retains these private arguments only after all known owners close.
function SJR-Need([bool]$good,[string]$reason){
    if(-not $good){throw $reason}
}
function SJR-DirectResult($result,[int]$expectedCode){
    SJR-Need ($expectedCode-in@(0,78) -and $null-ne$result -and $result-is[pscustomobject]) 'SJR_DIRECT_SCOPE'
    $expected=@('code','stdout','stderr','outBytes','errBytes','naturalKnown','dualEof',
                'stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')
    $names=@($result.PSObject.Properties.Name)
    SJR-Need ($names.Count-eq$expected.Count) 'SJR_DIRECT_ROSTER'
    foreach($name in $expected){SJR-Need ($names-ccontains$name) 'SJR_DIRECT_ROSTER'}
    foreach($name in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
        $flag=$result.PSObject.Properties[$name].Value
        SJR-Need ($flag-is[bool] -and $flag) 'SJR_UNKNOWN_OWNER'
    }
    SJR-Need ($result.code-is[int] -and $result.code-eq$expectedCode -and
              $result.outBytes-is[int] -and $result.outBytes-ge0 -and $result.outBytes-le1099 -and
              $result.errBytes-is[int] -and $result.errBytes-ge0 -and $result.errBytes-le256 -and
              $result.stdout-is[string] -and $result.stderr-is[string] -and
              $result.stdout.Length-eq$result.outBytes -and $result.stderr.Length-eq$result.errBytes) 'SJR_DIRECT_RESULT'
    if($expectedCode-eq0){
        SJR-Need ($result.errBytes-eq0 -and $result.stdout.Length-gt0 -and
                  $result.stdout-cnotmatch '[^\x20-\x7e\n]' -and
                  $result.stdout.EndsWith([string][char]10,[StringComparison]::Ordinal)) 'SJR_SUCCESS_TEXT'
    }else{
        SJR-Need ($result.outBytes-eq0 -and $result.errBytes-gt0 -and
                  $result.stderr-cnotmatch '[^\x20-\x7e\r\n]') 'SJR_HOLD_TEXT'
    }
}
function SJR-Authority($authority,$persistentAuthority){
    $prior=PVA-Authority $persistentAuthority
    SJR-Need ($prior-is[string[]] -and $prior.Length-eq6) 'SJR_PRIOR_ROSTER'
    SJR-Need ($authority-is[string] -and $authority.Length-eq631) 'SJR_TOKEN_EXTENT'
    $pattern='\AFLITZ_SNAPSHOT_JOURNAL1 ([0-9a-f]{16}) ([0-9a-f]{32}) ([0-9a-f]{32}) ([0-9a-f]{32}) ([0-9a-f]{32}) ([0-9a-f]{32}) ([0-9a-f]{16}) ([0-9a-f]{32}) ([0-9a-f]{32}) ([0-9a-f]{64}) ([0-9a-f]{64}) ([0-9a-f]{64}) ([0-9a-f]{64}) ([0-9a-f]{64}) ([0-9a-f]{16})\n\z'
    $m=[regex]::Match($authority,$pattern,[Text.RegularExpressions.RegexOptions]::CultureInvariant)
    SJR-Need ($m.Success -and $m.Groups.Count-eq16) 'SJR_TOKEN_TEXT'
    $fields=[string[]]::new(15)
    for($i=0;$i-lt15;$i++){
        $field=$m.Groups[$i+1].Value
        SJR-Need ($field-cne('0'*$field.Length)) 'SJR_TOKEN_ZERO'
        $fields[$i]=$field
    }
    SJR-Need ($fields[14]-ceq'0000000000000002') 'SJR_TOKEN_GENERATION'
    SJR-Need ($fields[0]-ceq$prior[0]) 'SJR_TOKEN_VOLUME'
    $identities=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach($key in @($prior[1],$prior[2],$prior[3],$fields[1],$fields[2],$fields[3],$fields[4])){
        SJR-Need ($identities.Add($key)) 'SJR_TOKEN_ID_ALIAS'
    }
    SJR-Need ($fields[7]-cne$fields[8]) 'SJR_TOKEN_ID_ALIAS'
    SJR-Need ($fields[9]-cne$fields[10] -and $fields[9]-cne$fields[11] -and
              $fields[10]-cne$fields[11] -and $fields[12]-cne$fields[13]) 'SJR_TOKEN_DIGEST_ALIAS'
    SJR-Need ($fields[12]-ceq$prior[4] -and $fields[13]-ceq$prior[5]) 'SJR_TOKEN_AUTHORITY_JOIN'
    $canonical='FLITZ_SNAPSHOT_JOURNAL1 '+($fields-join ' ')+[string][char]10
    SJR-Need ($canonical-ceq$authority) 'SJR_TOKEN_CANONICAL'
    return ,$fields
}
function SJR-ExpectedReceipt([string]$phase){
    if($phase-ceq'PRODUCER'){return ('FLITZ_CLEAN_NATIVE_SNAPSHOT_JOURNAL_PRODUCER_R1 PASS rows=3 prior_current_verified=1 prior_full_reads=10 prior_metadata_only=3 prior_closes=8 prior_named=8 prior_fragments=3 identities=7 writer_flush_close=3 cold_reads=6 cold_closes=3 initial_named=3 guard_opens=3 guard_reads=6 guard_closes=3 final_named=3 token_bytes=631 authored_digest=1 synthetic_projection=1 known_close=1 no_delete=1 no_overwrite=1 mark=0 physical_powerloss=0 provider=0 owner_data=0 product=0'+[string][char]10)}
    if($phase-ceq'PREFLIGHT'){return ('FLITZ_CLEAN_NATIVE_SNAPSHOT_PREFLIGHT_R1 PASS refused=5 root_open=0 owner_data=0'+[string][char]10)}
    if($phase-ceq'CURRENT'){return ('FLITZ_CLEAN_NATIVE_SNAPSHOT_CURRENT_R1 PASS selected=2 mode=RETAINED_CURRENT tail=2 journal_records=3 identities=15 vault_full=5 journal_full=3 full_reads=16 metadata_only=3 file_closes=11 final_named=11 ranges=6 logical_compared=135237 range_refused=2 moved_from_empty=1 dirty=1 read_only=1 no_delete=1 no_fallback=1 known_close=1 mark=0 reclaim=0 provider=0 owner_data=0 product=0'+[string][char]10)}
    if($phase-ceq'PRIOR'){return ('FLITZ_CLEAN_NATIVE_SNAPSHOT_PRIOR_R1 PASS selected=1 mode=REVIEWED_PRIOR tail=2 journal_records=3 identities=15 vault_full=5 journal_full=3 full_reads=16 metadata_only=3 file_closes=11 final_named=11 ranges=6 logical_compared=135237 range_refused=2 moved_from_empty=1 dirty=1 read_only=1 no_delete=1 no_fallback=1 known_close=1 mark=0 reclaim=0 provider=0 owner_data=0 product=0'+[string][char]10)}
    if($phase-ceq'TAIL'){return ('FLITZ_CLEAN_NATIVE_SNAPSHOT_TAIL_R1 PASS selected=2 mode=REVIEWED_TAIL tail=2 journal_records=3 identities=15 vault_full=5 journal_full=3 full_reads=16 metadata_only=3 file_closes=11 final_named=11 ranges=6 logical_compared=135237 range_refused=2 moved_from_empty=1 dirty=1 read_only=1 no_delete=1 no_fallback=1 known_close=1 mark=0 reclaim=0 provider=0 owner_data=0 product=0'+[string][char]10)}
    throw 'SJR_PHASE'
}
function SJR-ReadProducer($result,$persistentAuthority){
    SJR-DirectResult $result 0
    $receipt=SJR-ExpectedReceipt 'PRODUCER'
    SJR-Need ($receipt.Length-eq468 -and $result.outBytes-eq1099 -and
              [string]::Equals($result.stdout.Substring(0,468),$receipt,[StringComparison]::Ordinal)) 'SJR_PRODUCER_RECEIPT'
    $authority=$result.stdout.Substring(468)
    $arguments=SJR-Authority $authority $persistentAuthority
    SJR-Need ($arguments-is[string[]] -and $arguments.Length-eq15) 'SJR_TOKEN_ROSTER'
    return [pscustomobject]@{publicLine=$receipt.Substring(0,467);privateAuthority=$authority;privateArguments=$arguments}
}
function SJR-ReadConsumer($result,[string]$phase){
    SJR-Need ($phase-cin@('PREFLIGHT','CURRENT','PRIOR','TAIL')) 'SJR_PHASE'
    SJR-DirectResult $result 0
    $receipt=SJR-ExpectedReceipt $phase
    $extent=if($phase-ceq'PREFLIGHT'){81}elseif($phase-ceq'CURRENT'){383}elseif($phase-ceq'PRIOR'){379}else{377}
    SJR-Need ($receipt.Length-eq$extent -and $result.outBytes-eq$extent -and
              [string]::Equals($result.stdout,$receipt,[StringComparison]::Ordinal)) 'SJR_CONSUMER_RECEIPT'
    return [pscustomobject]@{publicLine=$receipt.Substring(0,$extent-1);privateAuthority=$null}
}
function SJR-HoldTag([string]$phase){
    if($phase-ceq'PRODUCER'){return 'FLITZ_CLEAN_NATIVE_SNAPSHOT_JOURNAL_PRODUCER_R1'}
    SJR-Need ($phase-cin@('PREFLIGHT','CURRENT','PRIOR','TAIL')) 'SJR_PHASE'
    return 'FLITZ_CLEAN_NATIVE_SNAPSHOT_R1'
}
function SJR-ReadFiniteHold($result,[string]$phase){
    $tag=SJR-HoldTag $phase
    SJR-DirectResult $result 78
    # Fixed original native labels only; unknown shared transport or raw
    # exception strings are not relayed. This is diagnostic, never admission.
    $common=@('PVA_ABSENCE_UNKNOWN','PVA_ABSENT_PRESENT','PVA_BODY_REPEAT','PVA_CONSUMER_IDS','PVA_DEPTH','PVA_DUAL_HASH','PVA_EOF','PVA_EXTENT','PVA_EXTERNAL_BODY','PVA_EXTERNAL_CANONICAL','PVA_EXTERNAL_EXTENT','PVA_EXTERNAL_SEPARATOR','PVA_EXTERNAL_SHAPE','PVA_EXTERNAL_TEXT','PVA_FILE_MARK','PVA_FILE_TYPE','PVA_FIXED_ANCHOR','PVA_FIXED_CHAIN','PVA_FRESH_COUNTS','PVA_HEX','PVA_HEX_EXTENT','PVA_ID','PVA_ID_ALIAS','PVA_ID_ANCESTOR','PVA_ID_SCOPE','PVA_OUTER_ID','PVA_PATH','PVA_READ','PVA_READ_EXTENT','PVA_ROLE','PVA_ROOT_IDS','PVA_ROSTER','PVA_ROSTER_CAP','PVA_ROSTER_CLOSE','PVA_ROSTER_OPEN','PVA_SEEK','PVA_SELECTION','PVA_STREAM_QUERY','PVA_STREAM_SHAPE')
    $producer=@('SNAP_PRODUCER_AUTHORED_CHAIN','SNAP_PRODUCER_AUTHORED_DIGEST','SNAP_PRODUCER_AUTHORED_REPEAT','SNAP_PRODUCER_COLD_BODY','SNAP_PRODUCER_COLD_ID','SNAP_PRODUCER_CONTROL','SNAP_PRODUCER_COUNTS','SNAP_PRODUCER_DEPTH','SNAP_PRODUCER_DESCRIPTOR_FREE','SNAP_PRODUCER_DIGEST_ALIAS','SNAP_PRODUCER_ENCODE','SNAP_PRODUCER_GROUP_BODY','SNAP_PRODUCER_IDENTITIES','SNAP_PRODUCER_ID_ALIAS','SNAP_PRODUCER_ID_ANCESTOR','SNAP_PRODUCER_ID_SCOPE','SNAP_PRODUCER_OUTER','SNAP_PRODUCER_PIPE','SNAP_PRODUCER_PRIOR_AUTHORITY','SNAP_PRODUCER_PRIOR_BYTES','SNAP_PRODUCER_PRIOR_COUNTS','SNAP_PRODUCER_PRIOR_LOGICAL','SNAP_PRODUCER_ROLE','SNAP_PRODUCER_TOKEN','SNAP_PRODUCER_TOKEN_REPEAT','SNAP_PRODUCER_VAULT_IDS','SNAP_PRODUCER_WRITE_ORDER','SNAP_PRODUCER_WRITTEN_ID')
    $observer=@('SNAP_ARGC','SNAP_CAPTURE_COUNTS','SNAP_FIXED_JOURNAL_STAGE','SNAP_FRESH_COUNTS','SNAP_JOURNAL_EXTERNAL_BODY','SNAP_JOURNAL_ROOT_ID','SNAP_JOURNAL_ROW_ID','SNAP_JOURNAL_TOKEN','SNAP_MODE','SNAP_PIPE','SNAP_PREFLIGHT_REFUSAL','SNAP_TEST_CONTROL')
    $unexpected=$tag+' HOLD phase=UNEXPECTED no_retry=1 no_delete=1 known_cleanup=0 successor=NO'
    if($result.stderr-ceq($unexpected+[string][char]10) -or
       $result.stderr-ceq($unexpected+[string][char]13+[string][char]10)){
        return [pscustomobject]@{publicLine=('FLITZ_PRIVATE_NATIVE_SNAPSHOT_RELAY_HOLD fixture='+$phase+' phase=UNEXPECTED code=NONE no_retry=1 no_delete=1 known_cleanup=0 successor=NO');successor=$false}
    }
    if($phase-cin@('CURRENT','PRIOR','TAIL')){
        $pattern='\AFLITZ_CLEAN_NATIVE_SNAPSHOT_R1 HOLD phase=PORTABLE_SELECTION reason=([1-7]) journal=([0-6]) vault=([0-9]) no_retry=1 no_delete=1 native_handles_known_close=1 process_close=UNOBSERVED successor=NO(?:\r\n|\n)\z'
        $m=[regex]::Match($result.stderr,$pattern,[Text.RegularExpressions.RegexOptions]::CultureInvariant)
        if($m.Success){
            SJR-Need ($m.Groups.Count-eq4) 'SJR_HOLD_LINE'
            $reason=[int]$m.Groups[1].Value;$journal=[int]$m.Groups[2].Value;$vault=[int]$m.Groups[3].Value
            SJR-Need (($reason-eq4 -or $journal-eq0) -and ($reason-eq5 -or $vault-eq0)) 'SJR_HOLD_REASON'
            return [pscustomobject]@{publicLine=('FLITZ_PRIVATE_NATIVE_SNAPSHOT_RELAY_HOLD fixture='+$phase+
                ' phase=PORTABLE_SELECTION reason='+$reason+' journal='+$journal+' vault='+$vault+
                ' no_retry=1 no_delete=1 native_handles_known_close=1 caller_process_close=1 successor=NO');successor=$false}
        }
    }
    $pattern='\A'+[regex]::Escape($tag)+' HOLD phase=([A-Z][A-Z0-9_]{1,63}) code=(0x[0-9a-f]{8}) no_retry=1 no_delete=1 known_cleanup=0 successor=NO(?:\r\n|\n)\z'
    $m=[regex]::Match($result.stderr,$pattern,[Text.RegularExpressions.RegexOptions]::CultureInvariant)
    SJR-Need ($m.Success -and $m.Groups.Count-eq3) 'SJR_HOLD_LINE'
    $label=$m.Groups[1].Value;$code=$m.Groups[2].Value
    SJR-Need (($common-ccontains$label) -or
              ($phase-ceq'PRODUCER' -and $producer-ccontains$label) -or
              ($phase-cne'PRODUCER' -and $observer-ccontains$label)) 'SJR_HOLD_PHASE'
    return [pscustomobject]@{publicLine=('FLITZ_PRIVATE_NATIVE_SNAPSHOT_RELAY_HOLD fixture='+$phase+
        ' phase='+$label+' code='+$code+' no_retry=1 no_delete=1 known_cleanup=0 successor=NO');successor=$false}
}
# This is a new private argument array for the exact final negative only.
# It never modifies the caller's retained token or creates authority.
function SJR-WrongExpectedArguments($authority,$persistentAuthority){
    $fields=SJR-Authority $authority $persistentAuthority
    $copy=[string[]]($fields.Clone())
    $first=if($copy[9][0]-ceq[char]'0'){'1'}else{'0'}
    $copy[9]=$first+$copy[9].Substring(1)
    $changed='FLITZ_SNAPSHOT_JOURNAL1 '+($copy-join ' ')+[string][char]10
    $checked=SJR-Authority $changed $persistentAuthority
    SJR-Need ($checked-is[string[]] -and $checked.Length-eq15 -and $checked[9]-cne$fields[9]) 'SJR_NEGATIVE_ARGUMENTS'
    for($i=0;$i-lt15;$i++){
        if($i-ne9){SJR-Need ($checked[$i]-ceq$fields[$i]) 'SJR_NEGATIVE_ARGUMENTS'}
    }
    return ,$checked
}
function SJR-ReadExpectedLastHold($result){
    SJR-DirectResult $result 78
    $line='FLITZ_CLEAN_NATIVE_SNAPSHOT_R1 HOLD phase=SNAP_JOURNAL_EXTERNAL_BODY code=0x0000000d no_retry=1 no_delete=1 known_cleanup=0 successor=NO'
    SJR-Need ($result.stderr-ceq($line+[string][char]10) -or
              $result.stderr-ceq($line+[string][char]13+[string][char]10)) 'SJR_EXPECTED_LAST_HOLD'
    return [pscustomobject]@{publicLine='FLITZ_PRIVATE_NATIVE_SNAPSHOT_RELAY_EXPECTED_LAST_HOLD deliberate_wrong_expected=1 phase=SNAP_JOURNAL_EXTERNAL_BODY code=0x0000000d no_retry=1 no_delete=1 no_fallback=1 known_cleanup=0 successor=NO';successor=$false}
}

# Pure authored KAT only: no owner path, native process or network.
function SJR-KatResult([int]$code,[string]$stdout,[string]$stderr){
    return [pscustomobject]@{code=$code;stdout=$stdout;stderr=$stderr;
        outBytes=$stdout.Length;errBytes=$stderr.Length;naturalKnown=$true;dualEof=$true;
        stdoutReaderClosed=$true;stderrReaderClosed=$true;processClosed=$true;knownClose=$true}
}
function SJR-KatRefuse([scriptblock]$action,[string]$expectedLabel){
    try{$null=&$action}catch{
        SJR-Need ($_.Exception.Message-ceq$expectedLabel) 'SJR_KAT_WRONG_REASON'
        return 1
    }
    throw 'SJR_KAT_ACCEPTED'
}
function SJR-KatToken([string[]]$fields){
    return ('FLITZ_SNAPSHOT_JOURNAL1 '+($fields-join ' ')+[string][char]10)
}
function SJR-ReceiptKat{
    $prior='FLITZ_PERSIST_AUTH1 0123456789abcdef 01010101010101010101010101010101 02020202020202020202020202020202 03030303030303030303030303030303 0404040404040404040404040404040404040404040404040404040404040404 0505050505050505050505050505050505050505050505050505050505050505'+[string][char]10
    $token='FLITZ_SNAPSHOT_JOURNAL1 0123456789abcdef 04040404040404040404040404040404 05050505050505050505050505050505 06060606060606060606060606060606 07070707070707070707070707070707 11111111111111111111111111111111 1020304050607080 21212121212121212121212121212121 31313131313131313131313131313131 219f899d958496896ffa24bbdf048c9527b27dd1acf08b1a2c107600eeef4619 42c7de0cc0f645134c9e08bcff6d7c24c6ec4c807bdec4ef9d6281f2edb173ea df7d3af9660bd95c16390761946103f1815f946d46d48a88ffa562a6df1fc974 0404040404040404040404040404040404040404040404040404040404040404 0505050505050505050505050505050505050505050505050505050505050505 0000000000000002'+[string][char]10
    $lf=[string][char]10;$crlf=[string][char]13+$lf
    $fields=SJR-Authority $token $prior
    SJR-Need ($fields-is[string[]] -and $fields.Length-eq15 -and
              (SJR-KatToken $fields)-ceq$token) 'SJR_KAT_TOKEN'
    $receipt=SJR-ExpectedReceipt 'PRODUCER'
    $success=SJR-KatResult 0 ($receipt+$token) ''
    $producer=SJR-ReadProducer $success $prior
    SJR-Need ($producer.publicLine-ceq$receipt.Substring(0,467) -and
              $producer.privateAuthority-ceq$token -and $producer.privateArguments-is[string[]] -and
              ($producer.privateArguments-join ' ')-ceq($fields-join ' ') -and
              $producer.publicLine-cnotmatch 'FLITZ_SNAPSHOT_JOURNAL1') 'SJR_KAT_PRODUCER'
    $positive=1
    foreach($phase in @('PREFLIGHT','CURRENT','PRIOR','TAIL')){
        $body=SJR-ExpectedReceipt $phase
        $result=SJR-ReadConsumer (SJR-KatResult 0 $body '') $phase
        SJR-Need ($result.publicLine-ceq$body.Substring(0,$body.Length-1) -and
                  $null-eq$result.privateAuthority) 'SJR_KAT_CONSUMER'
        $positive++
    }
    $nativePrefix='FLITZ_CLEAN_NATIVE_SNAPSHOT_R1 HOLD phase='
    $producerPrefix='FLITZ_CLEAN_NATIVE_SNAPSHOT_JOURNAL_PRODUCER_R1 HOLD phase='
    $holdSuffix=' no_retry=1 no_delete=1 known_cleanup=0 successor=NO'
    $finite=@(
        ,@('PRODUCER',($producerPrefix+'SNAP_PRODUCER_COUNTS code=0x0000000d'+$holdSuffix+$lf))
        ,@('CURRENT',($nativePrefix+'SNAP_JOURNAL_ROW_ID code=0x0000000d'+$holdSuffix+$crlf))
        ,@('PRIOR',($nativePrefix+'UNEXPECTED'+$holdSuffix+$lf))
        ,@('TAIL',($nativePrefix+'PORTABLE_SELECTION reason=4 journal=3 vault=0 no_retry=1 no_delete=1 native_handles_known_close=1 process_close=UNOBSERVED successor=NO'+$lf))
        ,@('CURRENT',($nativePrefix+'PORTABLE_SELECTION reason=5 journal=0 vault=7 no_retry=1 no_delete=1 native_handles_known_close=1 process_close=UNOBSERVED successor=NO'+$crlf))
    )
    foreach($case in $finite){
        $result=SJR-ReadFiniteHold (SJR-KatResult 78 '' $case[1]) $case[0]
        SJR-Need ($result.successor-is[bool] -and -not$result.successor -and
                  $result.publicLine.EndsWith('successor=NO',[StringComparison]::Ordinal)) 'SJR_KAT_HOLD'
        $positive++
    }
    $last=$nativePrefix+'SNAP_JOURNAL_EXTERNAL_BODY code=0x0000000d'+$holdSuffix
    foreach($ending in @($lf,$crlf)){
        $result=SJR-ReadExpectedLastHold (SJR-KatResult 78 '' ($last+$ending))
        SJR-Need (-not$result.successor -and $result.publicLine-cmatch 'deliberate_wrong_expected=1') 'SJR_KAT_LAST'
        $positive++
    }
    $negative=SJR-WrongExpectedArguments $token $prior
    SJR-Need ($negative[9]-cne$fields[9] -and (SJR-KatToken $fields)-ceq$token -and
              $negative[9].Substring(1)-ceq$fields[9].Substring(1)) 'SJR_KAT_NEGATIVE_ARGUMENTS'
    $positive++

    $refused=0
    for($i=0;$i-lt15;$i++){
        $bad=[string[]]($fields.Clone());$bad[$i]='0'*$bad[$i].Length
        $badToken=SJR-KatToken $bad
        $refused+=(SJR-KatRefuse {SJR-Authority $badToken $prior} 'SJR_TOKEN_ZERO')
    }
    $changes=@(
        ,@(14,'0000000000000003','SJR_TOKEN_GENERATION')
        ,@(0,'1123456789abcdef','SJR_TOKEN_VOLUME')
        ,@(2,$fields[1],'SJR_TOKEN_ID_ALIAS')
        ,@(1,('01'*16),'SJR_TOKEN_ID_ALIAS')
        ,@(8,$fields[7],'SJR_TOKEN_ID_ALIAS')
        ,@(10,$fields[9],'SJR_TOKEN_DIGEST_ALIAS')
        ,@(13,$fields[12],'SJR_TOKEN_DIGEST_ALIAS')
        ,@(12,('06'*32),'SJR_TOKEN_AUTHORITY_JOIN')
        ,@(13,('06'*32),'SJR_TOKEN_AUTHORITY_JOIN')
    )
    foreach($case in $changes){
        $bad=[string[]]($fields.Clone());$bad[$case[0]]=$case[1];$badToken=SJR-KatToken $bad
        $refused+=(SJR-KatRefuse {SJR-Authority $badToken $prior} $case[2])
    }
    $textCases=@(
        ,@($token.Substring(0,$token.Length-1),'SJR_TOKEN_EXTENT')
        ,@(($token.Substring(0,$token.Length-1)+$crlf),'SJR_TOKEN_EXTENT')
        ,@(($token+'x'),'SJR_TOKEN_EXTENT')
        ,@(('f'+$token.Substring(1)),'SJR_TOKEN_TEXT')
        ,@(($token.Substring(0,23)+[string][char]9+$token.Substring(24)),'SJR_TOKEN_TEXT')
        ,@(($token.Substring(0,24)+'z'+$token.Substring(25)),'SJR_TOKEN_TEXT')
    )
    foreach($case in $textCases){
        $badToken=$case[0];$refused+=(SJR-KatRefuse {SJR-Authority $badToken $prior} $case[1])
    }
    $priorFields=PVA-Authority $prior
    $priorFields[2]=$priorFields[1]
    $badPrior='FLITZ_PERSIST_AUTH1 '+($priorFields-join ' ')+$lf
    $refused+=(SJR-KatRefuse {SJR-Authority $token $badPrior} 'PVA_RELAY_AUTH_ALIAS')

    foreach($flag in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
        foreach($invalid in @($false,1)){
            $bad=SJR-KatResult 0 ($receipt+$token) ''
            $bad.PSObject.Properties[$flag].Value=$invalid
            $refused+=(SJR-KatRefuse {SJR-ReadProducer $bad $prior} 'SJR_UNKNOWN_OWNER')
        }
    }
    $bad=SJR-KatResult 0 ($receipt+$token) ''
    $bad.PSObject.Properties.Remove('knownClose')
    $refused+=(SJR-KatRefuse {SJR-ReadProducer $bad $prior} 'SJR_DIRECT_ROSTER')
    $bad=SJR-KatResult 0 ($receipt+$token) ''
    $bad.PSObject.Properties.Add([System.Management.Automation.PSNoteProperty]::new('extra',$true))
    $refused+=(SJR-KatRefuse {SJR-ReadProducer $bad $prior} 'SJR_DIRECT_ROSTER')
    $refused+=(SJR-KatRefuse {SJR-ReadProducer 0 $prior} 'SJR_DIRECT_SCOPE')
    $bad=SJR-KatResult 78 ($receipt+$token) ''
    $refused+=(SJR-KatRefuse {SJR-ReadProducer $bad $prior} 'SJR_DIRECT_RESULT')
    $bad=SJR-KatResult 0 ($receipt+$token) '';$bad.outBytes--
    $refused+=(SJR-KatRefuse {SJR-ReadProducer $bad $prior} 'SJR_DIRECT_RESULT')
    $bad=SJR-KatResult 0 ([string][char]0x80+($receipt+$token).Substring(1)) ''
    $refused+=(SJR-KatRefuse {SJR-ReadProducer $bad $prior} 'SJR_SUCCESS_TEXT')
    $bad=SJR-KatResult 0 ($receipt+$token) 'x'
    $refused+=(SJR-KatRefuse {SJR-ReadProducer $bad $prior} 'SJR_SUCCESS_TEXT')

    $bad=SJR-KatResult 0 ('f'+($receipt+$token).Substring(1)) ''
    $refused+=(SJR-KatRefuse {SJR-ReadProducer $bad $prior} 'SJR_PRODUCER_RECEIPT')
    $bad=SJR-KatResult 0 ($receipt+'f'+$token.Substring(1)) ''
    $refused+=(SJR-KatRefuse {SJR-ReadProducer $bad $prior} 'SJR_TOKEN_TEXT')
    $bad=SJR-KatResult 0 (SJR-ExpectedReceipt 'CURRENT') ''
    $refused+=(SJR-KatRefuse {SJR-ReadConsumer $bad 'PRIOR'} 'SJR_CONSUMER_RECEIPT')
    $refused+=(SJR-KatRefuse {SJR-ReadConsumer $bad 'OTHER'} 'SJR_PHASE')

    $portableSuffix=' no_retry=1 no_delete=1 native_handles_known_close=1 process_close=UNOBSERVED successor=NO'
    $holdCases=@(
        ,@('CURRENT',($nativePrefix+'UNKNOWN_LABEL code=0x0000000d'+$holdSuffix+$lf),'SJR_HOLD_PHASE')
        ,@('PRODUCER',($nativePrefix+'SNAP_JOURNAL_ROW_ID code=0x0000000d'+$holdSuffix+$lf),'SJR_HOLD_LINE')
        ,@('CURRENT',($nativePrefix+'SNAP_JOURNAL_ROW_ID code=0X0000000D'+$holdSuffix+$lf),'SJR_HOLD_LINE')
        ,@('CURRENT',($last+$lf+'x'+$lf),'SJR_HOLD_LINE')
        ,@('CURRENT',($nativePrefix+'PORTABLE_SELECTION reason=0 journal=0 vault=0'+$portableSuffix+$lf),'SJR_HOLD_LINE')
        ,@('CURRENT',($nativePrefix+'PORTABLE_SELECTION reason=2 journal=3 vault=0'+$portableSuffix+$lf),'SJR_HOLD_REASON')
        ,@('CURRENT',($nativePrefix+'PORTABLE_SELECTION reason=4 journal=0 vault=7'+$portableSuffix+$lf),'SJR_HOLD_REASON')
        ,@('PREFLIGHT',($nativePrefix+'PORTABLE_SELECTION reason=4 journal=3 vault=0'+$portableSuffix+$lf),'SJR_HOLD_LINE')
    )
    foreach($case in $holdCases){
        $bad=SJR-KatResult 78 '' $case[1]
        $refused+=(SJR-KatRefuse {SJR-ReadFiniteHold $bad $case[0]} $case[2])
    }
    $bad=SJR-KatResult 78 '' ($nativePrefix+'SNAP_JOURNAL_ROW_ID code=0x0000000d'+$holdSuffix+$lf)
    $refused+=(SJR-KatRefuse {SJR-ReadExpectedLastHold $bad} 'SJR_EXPECTED_LAST_HOLD')
    $bad=SJR-KatResult 78 '' ($last.Replace('0x0000000d','0x00000005')+$lf)
    $refused+=(SJR-KatRefuse {SJR-ReadExpectedLastHold $bad} 'SJR_EXPECTED_LAST_HOLD')
    SJR-Need ($positive-eq13 -and $refused-eq64) 'SJR_KAT_COUNTS'
    return 'FLITZ_PRIVATE_NATIVE_SNAPSHOT_RELAY_PURE state=PASS positive=13 refused=64 private_token_bytes=631 producer_relay_bytes=1099 process=NO native=NO raw_relay=NO'
}

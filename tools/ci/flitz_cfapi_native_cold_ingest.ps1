# Original private bounded direct receipt/authority relay. Functions only.
# No launcher, filesystem, network, shell reconstruction or host action.
# Caller must capture returned private object; never echo/pipeline its output.
function A-Require($good,[string]$reason){
    if ($good -isnot [bool] -or -not $good){throw $reason}
}
function A-AsciiLines($result,[int]$count){
    # Only Invoke-Fixed's exact reviewed return profile: no trust in truthy
    # non-Boolean values or guessed closure when either reader is unknown.
    A-Require ($null -ne $result -and $result -is [pscustomobject] -and $count -in @(1,2)) 'A_RESULT'
    $expected=@('code','stdout','stderr','outBytes','errBytes','naturalKnown','dualEof',
                'stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')
    $names=@($result.PSObject.Properties.Name)
    A-Require ($names.Count-eq$expected.Count) 'A_RESULT_ROSTER'
    foreach($name in $expected){A-Require ($names-ccontains$name) 'A_RESULT_ROSTER'}
    foreach($name in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
        $flag=$result.PSObject.Properties[$name].Value
        A-Require ($flag-is[bool] -and $flag) 'A_UNKNOWN_DIRECT_OWNER'
    }
    A-Require ($result.code-is[int] -and $result.code-eq0 -and
               $result.outBytes-is[int] -and $result.errBytes-is[int] -and $result.errBytes-eq0 -and
               $result.stdout-is[string] -and $result.stderr-is[string] -and $result.stderr.Length-eq0) 'A_DIRECT_RESULT'
    $stdout=$result.stdout
    A-Require ($stdout.Length-gt0 -and $stdout.Length-le2048 -and $stdout.Length-eq$result.outBytes -and
               [regex]::IsMatch($stdout,'\A[\x20-\x7e\n]+\z',[System.Text.RegularExpressions.RegexOptions]::CultureInvariant) -and $stdout.EndsWith([string][char]10,[StringComparison]::Ordinal)) 'A_STDOUT_ASCII'
    $split=$stdout.Split([char]10)
    A-Require ($split.Length-eq($count+1) -and $split[$count].Length-eq0) 'A_STDOUT_LINES'
    for($i=0;$i-lt$count;$i++){A-Require ($split[$i].Length-gt0) 'A_STDOUT_EMPTY'}
    # Preserve the exact array object rather than writing each line separately.
    return ,$split
}
function A-CheckIngestAuthority($token,[int]$stage){
    A-Require ($stage-ge1 -and $stage-le4 -and $token-is[string] -and $token.Length-eq362 -and
               [regex]::IsMatch($token,'\AFLITZING1[1-4][0-9a-f]{352}\z',[System.Text.RegularExpressions.RegexOptions]::CultureInvariant)) 'A_INGEST_AUTH_TEXT'
    A-Require ($token.Substring(9,1)-ceq([string]$stage)) 'A_INGEST_AUTH_STAGE'
    $volume=$token.Substring(10,16)
    A-Require ($volume-cne('0'*16)) 'A_INGEST_AUTH_VOLUME'
    $keyCount=if($stage-eq1){3}elseif($stage-eq2){4}else{7}
    $valueCount=if($stage-eq1){1}elseif($stage-eq2){5}else{7}
    $keys=[string[]]::new(7);$values=[string[]]::new(7)
    for($i=0;$i-lt7;$i++){
        $key=$token.Substring(26+32*$i,32)
        $keys[$i]=$key
        if($i-lt$keyCount){
            A-Require ($key-cne('0'*32)) 'A_INGEST_AUTH_KEY'
            for($j=0;$j-lt$i;$j++){A-Require ($keys[$j]-cne$key) 'A_INGEST_AUTH_ALIAS'}
        }else{A-Require ($key-ceq('0'*32)) 'A_INGEST_AUTH_FUTURE_KEY'}
        $value=$token.Substring(250+16*$i,16)
        $values[$i]=$value
        if($i-lt$valueCount){
            A-Require ($value-cne('0'*16)) 'A_INGEST_AUTH_VALUE'
            if($i-ge2){A-Require ([regex]::IsMatch($value.Substring(0,1),'\A[0-7]\z',[System.Text.RegularExpressions.RegexOptions]::CultureInvariant)) 'A_INGEST_AUTH_POSITIVE'}
        }else{A-Require ($value-ceq('0'*16)) 'A_INGEST_AUTH_FUTURE_VALUE'}
    }
    if($stage-ge2){A-Require ($values[0]-cne$values[1]) 'A_INGEST_AUTH_LEGACY_ALIAS'}
    if($stage-ge3){A-Require ([string]::CompareOrdinal($values[6],$values[5])-ge0) 'A_INGEST_AUTH_POST_USN_ORDER'}
    return [pscustomobject]@{volume=$volume;keys=$keys;values=$values;keyCount=$keyCount;valueCount=$valueCount}
}
function A-CheckIngestTransition($before,$after,[int]$stage){
    A-Require ($stage-ge1 -and $stage-le4) 'A_INGEST_STAGE'
    $new=A-CheckIngestAuthority $after $stage
    if($stage-eq1){A-Require ($null-eq$before) 'A_INGEST_PREPARE_PRIOR';return}
    $old=A-CheckIngestAuthority $before ($stage-1)
    A-Require ($old.volume-ceq$new.volume) 'A_INGEST_TRANSITION_VOLUME'
    for($i=0;$i-lt$old.keyCount;$i++){
        A-Require ($old.keys[$i]-ceq$new.keys[$i]) 'A_INGEST_TRANSITION_KEY'
    }
    for($i=0;$i-lt$old.valueCount;$i++){
        A-Require ($old.values[$i]-ceq$new.values[$i]) 'A_INGEST_TRANSITION_VALUE'
    }
}
function A-Allocation($text,[bool]$observed){
    A-Require ($text-is[string] -and $text.Length-ge1 -and $text.Length-le19 -and
               [regex]::IsMatch($text,'\A(?:0|[1-9][0-9]{0,18})\z',[System.Text.RegularExpressions.RegexOptions]::CultureInvariant)) 'A_ALLOCATION_TEXT'
    $amount=0L
    A-Require ([long]::TryParse($text,[Globalization.NumberStyles]::None,[Globalization.CultureInfo]::InvariantCulture,[ref]$amount)) 'A_ALLOCATION_NUMBER'
    A-Require ($amount-ge0 -and ($observed -or $amount-eq0)) 'A_ALLOCATION_OBSERVATION'
    return $amount
}
function A-ReadIngestReceipt($result,[int]$ordinal,$prior){
    A-Require ($ordinal-ge0 -and $ordinal-le4) 'A_INGEST_ORDINAL'
    $markers=@(
        'FLITZ_CFAPI_ORDINARY_INGEST_PREPARE_R1 PASS root_registered=1 disconnected=1 view_empty=1 vault_empty=1 own_dirs=3 known_close=1 authority_bytes=362 authority_refused=16',
        'FLITZ_CFAPI_ORDINARY_INGEST_WRITE_R1 PASS ordinary_create_new=1 logical=135173 eof_short=4101 writer_flush_close=1 settled_cold_close=1 same_id_acl=1 positive_usn=1 known_close=1 authority_bytes=362 authority_refused=16',
        'FLITZ_CFAPI_ORDINARY_INGEST_CONVERT_R1 PASS original_capture=1 view_reads=4 immutable_g0=1 payload=65829 manifest=416 commit=192 complete_encoded=66437 writer_flush_close=3 cold_reads_close=3 guard_reads=11 guard_closes=3 share_denials=23 same_held_id_acl=1 capture_usn_repeat=1 conversion_held_usn_repeat=1 conversion_api_usn_output=NOT_REQUESTED convert_once=1 mark_in_sync_only=1 compare_usn=0 full_ondisk=135173 modified=0 reclaim=0 disconnected=1 known_close=1 authority_bytes=362 authority_refused=16',
        'FLITZ_CFAPI_ORDINARY_INGEST_READ_R1 PASS ordinary_open_read=1 logical=135173 eof_short=4101 full_ondisk=135173 modified=0 same_id_acl=1 positive_usn_repeat=1 disconnected=1 known_close=1 authority_bytes=362 authority_refused=16',
        'FLITZ_CFAPI_ORDINARY_INGEST_FINISH_R1 PASS full_hydrated_clean_before=1 unregister_once=1 survivor_same_id_acl_bytes=1 post_vault=1 guard_reads=9 guard_closes=3 fresh_named_vault_reads_close=3 share_denials=3 logical=135173 eof_short=4101 known_close=1 no_delete=1 no_overwrite=1 no_force=1 dehydrate=0 provider_connection=0 network=0 distinct_volume=0 physical_powerloss=0 medium_store=0 owner_data=0 authority_refused=16'
    )
    $lineCount=if($ordinal-eq4){1}else{2}
    $lines=A-AsciiLines $result $lineCount
    $needsView=$ordinal-gt0
    $needsVault=$ordinal-in@(2,4)
    $prefix=[regex]::Escape($markers[$ordinal])
    $pattern='\A'+$prefix+' view_file_alloc_observed=('+[string][int]$needsView+
             ') view_file_alloc=([0-9]{1,19}) vault_body_alloc_observed=('+[string][int]$needsVault+
             ') vault_body_alloc=([0-9]{1,19})\z'
    $match=[regex]::Match($lines[0],$pattern,[System.Text.RegularExpressions.RegexOptions]::CultureInvariant)
    A-Require ($match.Success -and $match.Groups.Count-eq5) 'A_INGEST_MARKER'
    $viewAmount=A-Allocation ($match.Groups[2].Value) $needsView
    $vaultAmount=A-Allocation ($match.Groups[4].Value) $needsVault
    # Public marker is now closed exact text + only canonical allocation
    # numbers and typed observation bits. Keep the token entirely separate.
    $next=$null
    if($ordinal-lt4){
        A-CheckIngestTransition $prior $lines[1] ($ordinal+1)
        $next=$lines[1]
    }else{
        $previous=A-CheckIngestAuthority $prior 4
        A-Require ($previous.keyCount-eq7 -and $previous.valueCount-eq7) 'A_INGEST_FINISH_AUTH'
    }
    return [pscustomobject]@{publicLine=$lines[0];privateAuthority=$next;
        viewFileAllocationObserved=$needsView;viewFileAllocation=$viewAmount;
        vaultBodyAllocationObserved=$needsVault;vaultBodyAllocation=$vaultAmount}
}
function A-CheckColdAuthority($token){
    A-Require ($token-is[string] -and $token.Length-eq197 -and
               [regex]::IsMatch($token,'\AFLITZ_COLD_AUTH1 [0-9a-f]{16} [0-9a-f]{32} [0-9a-f]{32} [0-9a-f]{32} [0-9a-f]{64}\z',[System.Text.RegularExpressions.RegexOptions]::CultureInvariant)) 'A_COLD_AUTH_TEXT'
    $fields=$token.Split([char]32)
    A-Require ($fields.Length-eq6 -and $fields[0]-ceq'FLITZ_COLD_AUTH1' -and
               $fields[1]-cne('0'*16) -and $fields[2]-cne('0'*32) -and
               $fields[3]-cne('0'*32) -and $fields[4]-cne('0'*32) -and
               $fields[5]-cne('0'*64) -and $fields[2]-cne$fields[3] -and
               $fields[2]-cne$fields[4] -and $fields[3]-cne$fields[4]) 'A_COLD_AUTH_FIELDS'
    # Five individually bounded hex arguments, not a joined command line.
    return ,([string[]]@($fields[1],$fields[2],$fields[3],$fields[4],$fields[5]))
}
function A-ReadColdProducer($result){
    $lines=A-AsciiLines $result 2
    A-Require ($lines[0]-ceq'FLITZ_CLEAN_NATIVE_COLD_PRODUCER_R1 PASS fixtures=5 body_roles=24 ticket_bytes=1024 identities=32 writer_flush_close=25 cold_reads=50 cold_closes=25 guard_reads=40 guard_closes=20 authority_bytes=198 authority_refused=11 known_close=1 no_delete=1 no_overwrite=1 physical_powerloss=0 provider=0 owner_data=0') 'A_COLD_PRODUCER_MARKER'
    $arguments=A-CheckColdAuthority $lines[1]
    A-Require ($arguments.Length-eq5) 'A_COLD_ARGUMENTS'
    return [pscustomobject]@{publicLine=$lines[0];privateAuthority=$lines[1];privateArguments=$arguments}
}
function A-ReadColdReader($result,$prior){
    $arguments=A-CheckColdAuthority $prior
    A-Require ($arguments.Length-eq5) 'A_COLD_READER_PRIOR'
    $lines=A-AsciiLines $result 1
    A-Require ($lines[0]-ceq'FLITZ_CLEAN_NATIVE_COLD_READER_R1 PASS fixtures=5 present=24 absent=6 ticket_bytes=1024 identities=32 full_reads=44 orphan_metadata=3 selections=4 deliberate_hold=1 hold_reader_refused=1 fragments=12 logical_compared=540692 file_closes=25 authority_refused=11 known_close=1 prior_flush_evidence=0 no_delete=1 physical_powerloss=0 provider=0 owner_data=0') 'A_COLD_READER_MARKER'
    return [pscustomobject]@{publicLine=$lines[0];privateAuthority=$null}
}

# Original bounded finite native diagnostic derivative. Requires the exact
# previously source-reviewed A-Require function. No launcher or raw log.
# A positive return is ONLY an already-retired failed native result.
function A-ReadFiniteHold($result,$fixture){
    A-Require ($fixture-is[string] -and $fixture-cin@('COLD','INGEST') -and $null-ne$result -and $result-is[pscustomobject]) 'A_HOLD_SCOPE'
    $expected=@('code','stdout','stderr','outBytes','errBytes','naturalKnown','dualEof',
                'stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')
    $names=@($result.PSObject.Properties.Name)
    A-Require ($names.Count-eq$expected.Count) 'A_HOLD_RESULT_ROSTER'
    foreach($name in $expected){A-Require ($names-ccontains$name) 'A_HOLD_RESULT_ROSTER'}
    foreach($name in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
        $flag=$result.PSObject.Properties[$name].Value
        A-Require ($flag-is[bool] -and $flag) 'A_HOLD_UNKNOWN_OWNER'
    }
    A-Require ($result.code-is[int] -and $result.code-eq78 -and
               $result.outBytes-is[int] -and $result.outBytes-eq0 -and
               $result.errBytes-is[int] -and $result.stdout-is[string] -and $result.stdout.Length-eq0 -and
               $result.stderr-is[string] -and $result.stderr.Length-eq$result.errBytes -and
               $result.errBytes-ge1 -and $result.errBytes-le256) 'A_HOLD_DIRECT_RESULT'
    # Shared and fixture-specific phases are closed literals extracted from
    # the exact native transport and private fixture source, not regex authority.
    $shared=@('ACL_FREE','ACL_READ','ACL_SCOPE','BASIC','DESCRIPTOR','DESCRIPTOR_FREE','DIR_ATTR','DIR_CAP','DIR_CREATE','DIR_DISTINCT','DIR_HELD','DIR_NAMED','DIR_TYPE','ENV_VALUE','EXTENT','FILE_OPEN','FILE_STANDARD_STATE','GENERATION_BIRTH','GENERATION_CREATOR_ID','GENERATION_EOF','GENERATION_EOF_READ','GENERATION_EXTENT_CAP','GENERATION_FLUSH','GENERATION_READ','GENERATION_READ_BUFFER','GENERATION_READ_DIGEST','GENERATION_READ_EXTENT','GENERATION_READ_HANDLE','GENERATION_READ_MARK','GENERATION_READ_REPEAT','GENERATION_REPEAT_BYTES','GENERATION_REPEAT_MARK','GENERATION_REPEAT_READ','GENERATION_SEEK','GENERATION_WRITE','GENERATION_WRITE_BUFFER','GENERATION_WRITE_EXTENT','GENERATION_WRITE_HANDLE','HANDLE_CLOSE','HANDLE_STATE','HASH_CLOSE','HASH_DATA','HASH_INPUT_CAP','HASH_INPUT_POINTER','HASH_OPEN','ID_QUERY','ID_ZERO','INITIAL_ACL_FREE','INITIAL_ACL_READ','LOCAL_FIXED','MEMBER_CLOSE','MEMBER_OPEN','MEMBER_ROSTER','NTFS_ONLY','ORDINARY','OWN_DIR_NAMED','ROOT_LEXICAL','SID_FREE','SID_TEXT','STANDARD','TOKEN_ELEVATION','TOKEN_ELEVATION_SHAPE','TOKEN_LEVEL','TOKEN_LEVEL_EXTENT','TOKEN_LEVEL_RID','TOKEN_LEVEL_SID','TOKEN_OPEN','TOKEN_OWNER','TOKEN_OWNER_EXTENT','TOKEN_OWNER_SID','TOKEN_TYPE','TOKEN_TYPE_SHAPE','TOKEN_USER','TOKEN_USER_CAP','TOKEN_USER_EXTENT','TOKEN_USER_SID','VOLUME_FS','VOLUME_ROOT')
    if($fixture-ceq'COLD'){
        $tag='FLITZ_CLEAN_NATIVE_COLD_R1'
        $phases=@('COLD_ABSENCE_UNKNOWN','COLD_ANCESTORS','COLD_ANCESTOR_ALIAS','COLD_AUTH_CANONICAL','COLD_AUTH_CONTROL','COLD_AUTH_EXTENT','COLD_AUTH_HEX','COLD_AUTH_ID','COLD_AUTH_KAT','COLD_AUTH_REFUSAL','COLD_AUTH_REFUSALS','COLD_AUTH_TEXT','COLD_AUTH_WIDTH','COLD_BIRTH_BYTES','COLD_BIRTH_ID','COLD_BIRTH_MARK','COLD_COMMIT_KAT','COLD_COMMIT_PROOF','COLD_DESCRIPTOR_FREE','COLD_EXPECTED_ABSENT','COLD_EXPECTED_FIXTURE_LABEL','COLD_EXTENT','COLD_FILE_FINAL_MARK','COLD_FILE_ID','COLD_FILE_REPEAT','COLD_FIRST_EOF','COLD_FIRST_EXTENT','COLD_FIRST_READ','COLD_FIRST_SEEK','COLD_FIXED_PATH','COLD_FIXTURE','COLD_FIXTURE_ID','COLD_GUARD_BODY','COLD_GUARD_ID','COLD_GUARD_MARK','COLD_GUARD_PROOF','COLD_GUARD_SCOPE','COLD_HOLD_NO_READER','COLD_HOLD_READER','COLD_ID_ALIAS','COLD_ID_SCOPE','COLD_INPUT_ANCHOR','COLD_INPUT_COMMIT','COLD_LOGICAL_DIGEST','COLD_LOGICAL_FRAGMENT','COLD_MALFORMED_KAT','COLD_NATIVE_ID','COLD_OBSERVED_DIGEST','COLD_OBSERVED_REPEAT','COLD_ORPHAN_BODY','COLD_ORPHAN_EXTENT','COLD_OUTER_ID','COLD_PERSIST_INPUT','COLD_PRODUCER_COUNTS','COLD_PRODUCER_ROLES','COLD_READER_MOVE','COLD_READER_SECOND_MOVE','COLD_READ_FINAL_MARK','COLD_READ_HANDLE','COLD_READ_INITIAL_MARK','COLD_REOPEN_COUNTS','COLD_ROLE','COLD_ROLE_MASK','COLD_ROLE_PROOF','COLD_ROSTER','COLD_ROSTER_CAP','COLD_ROSTER_CLOSE','COLD_ROSTER_OPEN','COLD_SELECTED_AUTHORITY','COLD_SELECTION_DECISION','COLD_SELECTION_FIXTURE','COLD_TEST_ARGC','COLD_TEST_CONTROL','COLD_TEST_PIPE','COLD_TICKET_EXPECTED','COLD_TICKET_FILE_ID','COLD_TICKET_KAT','COLD_TICKET_MARK','COLD_TICKET_PARENT_ID','COLD_WRITER_ID')
    }else{
        $tag='FLITZ_CFAPI_ORDINARY_INGEST_R1'
        $phases=@('INGEST_ABSENCE_PATH','INGEST_ABSENCE_UNKNOWN','INGEST_ALLOCATION','INGEST_ANCESTOR_ALIAS','INGEST_APP_READ_COUNT','INGEST_AUTH_ALIAS','INGEST_AUTH_CANONICAL','INGEST_AUTH_CONTROL','INGEST_AUTH_CONVERT_KAT','INGEST_AUTH_EXTENT','INGEST_AUTH_FIELD','INGEST_AUTH_HEX','INGEST_AUTH_KEY','INGEST_AUTH_LEGACY_ALIAS','INGEST_AUTH_POSITIVE','INGEST_AUTH_POST_USN_ORDER','INGEST_AUTH_PREPARE_KAT','INGEST_AUTH_READ_KAT','INGEST_AUTH_REFUSALS','INGEST_AUTH_STAGE','INGEST_AUTH_TAIL','INGEST_AUTH_TEXT','INGEST_AUTH_U64','INGEST_AUTH_UNEXPECTED_ACCEPT','INGEST_AUTH_WIDTH','INGEST_AUTH_WRITE_KAT','INGEST_BLOCKER_MARK','INGEST_BODY_CAP','INGEST_CAPTURE_BEFORE','INGEST_CAPTURE_REPEAT','INGEST_CAPTURE_USN','INGEST_CLEAN_REPEAT','INGEST_CLOUD_TAG','INGEST_COMMIT_AUTHORITY','INGEST_CONVERT','INGEST_CONVERT_COUNTS','INGEST_CONVERT_USN','INGEST_DESCRIPTOR_CLOSE','INGEST_EXPECTED_ABSENT','INGEST_FILE_MARK','INGEST_FINAL_CONVERT_USN','INGEST_FINISH_COUNTS','INGEST_FIXED_PATH','INGEST_FULL_RANGE','INGEST_FULL_RANGE_TOTAL','INGEST_G0_BYTES','INGEST_G0_COMMIT','INGEST_GUARD_ALIAS','INGEST_GUARD_COMPLETE','INGEST_GUARD_COUNT','INGEST_GUARD_DIGEST','INGEST_GUARD_ORDER','INGEST_GUARD_PRIOR','INGEST_GUARD_READ','INGEST_GUARD_READ_ROLE','INGEST_IDENTITY_BOUND','INGEST_ID_ALIAS','INGEST_ID_BIRTH','INGEST_LAST_CAPTURE','INGEST_LEGACY_ID_BEFORE','INGEST_LEGACY_ID_QUERY','INGEST_LEGACY_ID_REPEAT','INGEST_LOGICAL_BYTES','INGEST_MAPPING_MARK','INGEST_MAP_CREATE','INGEST_MAP_UNMAP','INGEST_MAP_VIEW','INGEST_MODIFIED_RANGE','INGEST_NATIVE_ID','INGEST_NATIVE_KEY','INGEST_ORDINARY_BIRTH','INGEST_ORDINARY_STAMP','INGEST_ORIGINAL_KAT','INGEST_PARENT_CHAIN','INGEST_PLACEHOLDER_CLEAN_FULL','INGEST_PLACEHOLDER_EXTENT','INGEST_PLACEHOLDER_INFO','INGEST_PLACEHOLDER_MARK','INGEST_POST_CONVERT_USN','INGEST_POST_VAULT_DIGEST','INGEST_POST_VAULT_MARK','INGEST_POST_VAULT_OWNER','INGEST_POST_VAULT_REPEAT','INGEST_PREUNREGISTER','INGEST_PRIVATE_PIPE','INGEST_RANGE','INGEST_RANGE_EXTENT','INGEST_READ','INGEST_READ_EOF','INGEST_READ_EXTENT','INGEST_READ_SCOPE','INGEST_READ_SEEK','INGEST_REGISTER','INGEST_ROOT_ID_POLICY','INGEST_ROOT_INFO_EXTENT','INGEST_ROOT_LEGACY','INGEST_ROOT_REGISTERED','INGEST_ROSTER','INGEST_ROSTER_BOUND','INGEST_ROSTER_CLOSE','INGEST_ROSTER_OPEN','INGEST_SETTLED_WRITER_ID','INGEST_SHARING_UNEXPECTED_ERROR','INGEST_SHARING_UNEXPECTED_SUCCESS','INGEST_TAG','INGEST_TEST_ARGC','INGEST_TEST_CONTROL','INGEST_TIMESTAMP','INGEST_UNREGISTER','INGEST_USN_BOUND','INGEST_USN_EXTENT','INGEST_USN_ID_BEFORE','INGEST_USN_READ','INGEST_USN_RECORD','INGEST_USN_V2_EXTENT','INGEST_USN_V2_ID','INGEST_USN_V3_EXTENT','INGEST_USN_V3_ID','INGEST_USN_VERSION','INGEST_VAULT_ALLOCATION','INGEST_VAULT_COLD_BYTES','INGEST_VAULT_COLD_ID','INGEST_VAULT_INPUT','INGEST_VAULT_MARK','INGEST_VAULT_ROLE','INGEST_VAULT_WRITTEN','INGEST_VOLUME')
    }
    # Win32 fixture success uses raw LF WriteFile. Its C-runtime error line
    # may use either exact LF or exact CRLF. No general normalization.
    $pattern='\A'+[regex]::Escape($tag)+' HOLD phase=([A-Z][A-Z0-9_]{1,47}) code=(0x[0-9a-f]{8}) no_retry=1 no_delete=1 known_cleanup=0(?:\r\n|\n)\z'
    $match=[regex]::Match($result.stderr,$pattern,[System.Text.RegularExpressions.RegexOptions]::CultureInvariant)
    A-Require ($match.Success -and $match.Groups.Count-eq3) 'A_HOLD_LINE'
    $phase=$match.Groups[1].Value;$code=$match.Groups[2].Value
    A-Require (($shared-ccontains$phase) -or ($phases-ccontains$phase)) 'A_HOLD_PHASE'
    return [pscustomobject]@{
        publicLine=('FLITZ_PRIVATE_NATIVE_RELAY_NATIVE_HOLD fixture='+$fixture+' phase='+$phase+
            ' code='+$code+' no_retry=1 no_delete=1 known_cleanup=0 successor=NO')
        successor=$false
    }
}

# Original source-specific fixed COLD and INGEST continuation. Functions only;
# the separate exact bootstrap owns current event, fixed source role fetch,
# root/chain creation and all held-role retirement. No generic process or
# HTTP implementation here. Private receipt content never goes to the log.
function CI-TraceKat{
    $profile=V-Profile
    V-Need ($script:sourceCustodyMode-cin@('COLD','INGEST')) 'CI_PROFILE'
    $roles=V-ExactTable
    $fake=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach($r in $roles){$fake.Add($r.path,[pscustomobject]@{path=('X:\stage\'+$r.path.Replace('/','\'))})}
    $roots=@('X:\stock\vc','X:\stock\ucrt','X:\stock\shared','X:\stock\um')
    $nl=[string][char]10
    $transport='src/cfapi_standalone_transport.cpp'
    $t=@('cfapi_standalone_transport.cpp',
        'Note: including file: X:\stage\src\cfapi_standalone_transport.hpp',
        'Note: including file:  X:\stock\um\windows.h') -join $nl
    if($script:sourceCustodyMode-ceq'COLD'){
        $unit='src/clean_native_cold_process.cpp';$test='tests/test_clean_native_cold_process.cpp'
        $implementation='clean_native_cold_process.cpp';$testName='test_clean_native_cold_process.cpp'
        $project=8;$duplicateDepth=5
        $v=@('clean_native_cold_process.cpp',
            'Note: including file: X:\stage\src\clean_native_cold_process.hpp',
            'Note: including file:  X:\stage\src\cfapi_standalone_transport.hpp',
            'Note: including file:   X:\stock\um\windows.h',
            'Note: including file:  X:\stage\src\clean_cold_ticket.hpp',
            'Note: including file:   X:\stage\src\clean_cold_reopen.hpp',
            'Note: including file:    X:\stage\src\clean_generation_recovery.hpp',
            'Note: including file:     X:\stage\src\clean_generation.hpp',
            'Note: including file:      X:\stage\src\framed_prefix_block_research.hpp',
            'Note: including file:       X:\stock\vc\array',
            'Note: including file:    X:\stage\src\clean_logical_digest.hpp') -join $nl
    }else{
        $unit='src/clean_ordinary_ingest.cpp';$test='tests/test_cfapi_clean_ordinary_ingest.cpp'
        $implementation='clean_ordinary_ingest.cpp';$testName='test_cfapi_clean_ordinary_ingest.cpp'
        $project=6;$duplicateDepth=3
        $v=@('clean_ordinary_ingest.cpp',
            'Note: including file: X:\stage\src\clean_ordinary_ingest.hpp',
            'Note: including file:  X:\stage\src\cfapi_standalone_transport.hpp',
            'Note: including file:   X:\stock\um\windows.h',
            'Note: including file:  X:\stage\src\clean_generation_recovery.hpp',
            'Note: including file:   X:\stage\src\clean_generation.hpp',
            'Note: including file:    X:\stage\src\framed_prefix_block_research.hpp',
            'Note: including file:     X:\stock\vc\array',
            'Note: including file:  X:\stage\src\clean_logical_digest.hpp') -join $nl
    }
    $w=$v.Replace($implementation,$testName).Replace('X:\stage\src\','X:\stage\src/').Replace('X:\stock\vc\array','X:\stock\vc/array')
    $a=V-Trace $t $transport $fake $roots
    $b=V-Trace $v $unit $fake $roots
    $c=V-Trace $w $test $fake $roots
    V-Need ($a.project-eq1 -and $a.stock-eq1 -and $b.project-eq$project -and $b.stock-eq2 -and
        $c.project-eq$project -and $c.stock-eq2) 'CI_TRACE_KAT_POSITIVE'
    # Exact first-open graph: the already included pragma-once generation
    # edge from logical_digest is not a second opened header. A differing
    # actual compiler trace is a finite refusal, not a generic exception.
    $duplicate=$v+$nl+'Note: including file:'+(' '*$duplicateDepth)+'X:\stage\src\clean_generation.hpp'
    $missing=($v -split '\n' | Where-Object {$_ -cnotmatch 'clean_logical_digest\.hpp$'}) -join $nl
    $bad=@(
        [pscustomobject]@{text=$t.Replace('X:\stage\src\','X:\foreign\src\');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
        [pscustomobject]@{text=$t.Replace('X:\stage\src\','X:\stage\src\..\src\');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
        [pscustomobject]@{text=$t.Replace('file: X:\stage','file:   X:\stage');tu=$transport;roots=$roots;reason='V_TRACE_DEPTH'},
        [pscustomobject]@{text=($t+$nl+'Note: including file: X:\stage\src\cfapi_standalone_transport.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
        [pscustomobject]@{text=$t.Replace('X:\stock\um\windows.h','X:\stock\um\..\um\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_STOCK_SUFFIX'},
        [pscustomobject]@{text=$t;tu=$transport;roots=@($roots[0],$roots[0],$roots[2],$roots[3]);reason='V_TRACE_STOCK_ALIAS'},
        [pscustomobject]@{text=$t;tu=$transport;roots=@($roots[0],$roots[1],$roots[2],'X:\stage\src');reason='V_TRACE_STOCK_ALIAS'},
        [pscustomobject]@{text=($t+$nl+'cfapi_standalone_transport.cpp');tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
        [pscustomobject]@{text=($t+$nl+'warning C4244: unknown');tu=$transport;roots=$roots;reason='V_TRACE_GRAMMAR'},
        [pscustomobject]@{text=$t.Replace('cfapi_standalone_transport.hpp','cfapi_standalone_transport.cpp');tu=$transport;roots=$roots;reason='V_TRACE_PROJECT_KIND'},
        [pscustomobject]@{text=$t.Replace('windows.h','NUL.h');tu=$transport;roots=$roots;reason='V_TRACE_STOCK_SUFFIX'},
        [pscustomobject]@{text=$duplicate;tu=$unit;roots=$roots;reason='V_TRACE_EDGE'},
        [pscustomobject]@{text=$missing;tu=$unit;roots=$roots;reason='V_TRACE_COUNTS'},
        [pscustomobject]@{text=$v.Replace('X:\stage\src\clean_generation.hpp','X:\stage\src\clean_logical_digest.hpp');tu=$unit;roots=$roots;reason='V_TRACE_EDGE'}
    )
    $refused=0
    foreach($case in $bad){
        $okay=$false
        try{$null=V-Trace $case.text $case.tu $fake $case.roots}catch{
            if($_.Exception.Message-cne$case.reason){throw}
            $okay=$true
        }
        V-Need $okay 'CI_TRACE_KAT_REFUSED';$refused++
    }
    V-Need ($refused-eq14) 'CI_TRACE_KAT_TOTAL'
    # Exercise exact structural role-table grammar separately from actual
    # strong table pin. No script table or host mode is ever changed.
    $text=$profile.text
    $tableCases=@(
        [pscustomobject]@{text=$text.TrimEnd([char]10);reason='V_TABLE_LINES'},
        [pscustomobject]@{text=$text.Replace('src/cfapi_standalone_transport.cpp','src/foreign.cpp');reason='V_TABLE_ROLE'},
        [pscustomobject]@{text=$text.Replace('|CXX|0','|CXX|1');reason='V_TABLE_ROLE'},
        [pscustomobject]@{text=$text.Replace('|CXX|0','|HEADER|-');reason='V_TABLE_ROLE'}
    )
    $tableRefused=0
    foreach($case in $tableCases){
        $okay=$false
        try{$null=V-ParseTable $case.text}catch{
            if($_.Exception.Message-cne$case.reason){throw};$okay=$true
        }
        V-Need $okay 'CI_TABLE_KAT_REFUSED';$tableRefused++
    }
    V-Need ($tableRefused-eq4) 'CI_TABLE_KAT_TOTAL'
    if($script:sourceCustodyMode-ceq'INGEST'){
        # Closed fixed 362-character stage authority grammar; no actual
        # native USN or file identity is published or read.
        $keys=('01'*16)+('02'*16)+('03'*16)+('04'*16)+('05'*16)+('06'*16)+('07'*16)
        $base='FLITZING130123456789abcdef'+$keys+
              '00000000000000080000000000000009000000000000000a000000000000000b000000000000000c000000000000000d'
        $greater=$base+'000000000000000e'
        $equal=$base+'000000000000000d'
        foreach($sample in @($greater,$equal)){
            $proof=A-CheckIngestAuthority $sample 3
            V-Need ($proof-is[pscustomobject] -and $proof.keyCount-eq7 -and $proof.valueCount-eq7) 'CI_INGEST_USN_KAT'
        }
        $cases=@(
          [pscustomobject]@{token=($base+'000000000000000c');reason='A_INGEST_AUTH_POST_USN_ORDER'},
          [pscustomobject]@{token=($base+'0000000000000000');reason='A_INGEST_AUTH_VALUE'},
          [pscustomobject]@{token=($base+'8000000000000000');reason='A_INGEST_AUTH_POSITIVE'}
        )
        $usnRefused=0
        foreach($case in $cases){
            $okay=$false
            try{$null=A-CheckIngestAuthority $case.token 3}catch{
                if($_.Exception.Message-cne$case.reason){throw}
                $okay=$true
            }
            V-Need $okay 'CI_INGEST_USN_KAT_REFUSED';$usnRefused++
        }
        V-Need ($usnRefused-eq3) 'CI_INGEST_USN_KAT_TOTAL'
        Write-Host 'FLITZ_INGEST_USN_KAT positive=2 refused=3 api_output=NOT_REQUESTED raw=0'
    }
    Write-Host ("FLITZ_{0}_TRACE_KAT positive=3 refused=14 table_refused=4 project_edges={1} stock_lexical=5 raw=0 first_open=1" -f
        $script:sourceCustodyMode,(1+2*$project))
}
function CI-RepeatAll($stageChains,$chains){
    Repeat-Chains $stageChains;Repeat-Chains $chains;Repeat-Roles;Repeat-Chains $stageChains;Repeat-Chains $chains
}
function CI-OutputRoster([string]$out,$stageChains){
    $mode=$script:sourceCustodyMode
    V-Need ($mode-cin@('COLD','INGEST') -and $script:hostMode-ceq$mode) 'CI_PROFILE'
    $want=if($mode-ceq'COLD'){@('cold.exe','cold.obj','test.obj','transport.obj')}else{@('ingest.exe','ingest.obj','test.obj','transport.obj')}
    Repeat-Chains $stageChains
    $actual=@(Get-ChildItem -LiteralPath $out -Force | Select-Object -First 5 | ForEach-Object {
        V-Need (-not $_.PSIsContainer) 'CI_OUTPUT_CLASS';$_.Name
    } | Sort-Object -CaseSensitive)
    V-Need ($actual.Count-eq4 -and [string]::Join('|',[string[]]$actual)-ceq[string]::Join('|',[string[]]$want)) 'CI_OUTPUT_ROSTER'
    Repeat-Chains $stageChains
}
function CI-BuildImage($sources,$stock,[string]$stage,[string]$out,[string]$scratch,
        [string[]]$stockRoots,[string[]]$libraryRoots,[hashtable]$compiler,[hashtable]$native,
        $stageChains,$chains){
    $mode=$script:sourceCustodyMode;$profile=V-Profile
    V-Need ($mode-cin@('COLD','INGEST') -and $script:hostMode-ceq$mode -and
        $sources-is[Collections.Generic.Dictionary[string,object]] -and $sources.Count-eq$profile.count -and
        $stock.Count-eq31 -and $script:held.Count-eq(31+$profile.count) -and
        $script:directCount-eq0 -and $script:ordinal-eq-1 -and
        $script:vaultStageOwnersKnown -and $script:vaultStaged-eq$profile.count -and
        $script:vaultHttpKnown -and $script:vaultAuxKnown -and $script:openKnown -and
        $script:auxClosed -and $script:localRetired -and $script:eventClose -and
        $stockRoots.Count-eq4 -and $libraryRoots.Count-eq3) 'CI_BUILD_SCOPE'
    foreach($r in (V-ExactTable)){
        V-Need ($sources.ContainsKey($r.path) -and $sources[$r.path]-is[pscustomobject] -and
            $null-ne$sources[$r.path].stream -and $sources[$r.path].sha-ceq$r.sha) 'CI_BUILD_SOURCE_ROLE'
    }
    foreach($secret in @('FLITZ_EVENT_TOKEN','GH_TOKEN','GITHUB_TOKEN')){
        V-Need (-not $compiler.ContainsKey($secret) -and -not $native.ContainsKey($secret) -and
            $null-eq[Environment]::GetEnvironmentVariable($secret) -and
            -not(Test-Path -LiteralPath ('Env:'+$secret))) 'CI_BUILD_CREDENTIAL'
    }
    V-Need ([string]::Equals([IO.Path]::Combine($stage,'out'),$out,[StringComparison]::OrdinalIgnoreCase) -and
        [string]::Equals([IO.Path]::Combine($stage,'scratch'),$scratch,[StringComparison]::OrdinalIgnoreCase)) 'CI_BUILD_PATHS'
    $projectInclude=[IO.Path]::Combine($stage,'src')
    $spec=if($mode-ceq'COLD'){
        @(@('TRANSPORT','src/cfapi_standalone_transport.cpp','transport.obj'),
          @('COLD','src/clean_native_cold_process.cpp','cold.obj'),
          @('TEST','tests/test_clean_native_cold_process.cpp','test.obj'))
    }else{
        @(@('TRANSPORT','src/cfapi_standalone_transport.cpp','transport.obj'),
          @('INGEST','src/clean_ordinary_ingest.cpp','ingest.obj'),
          @('TEST','tests/test_cfapi_clean_ordinary_ingest.cpp','test.obj'))
    }
    $objects=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    CI-RepeatAll $stageChains $chains
    $script:phase=$mode+'_COMPILE'
    foreach($v in $spec){
        $script:ordinal++
        V-Need ($sources.ContainsKey($v[1]) -and $script:ordinal-ge0 -and $script:ordinal-lt3) 'CI_COMPILE_ROLE'
        $tu=$sources[$v[1]];$obj=[IO.Path]::Combine($out,$v[2])
        Repeat-Chains $stageChains;V-Need (-not(Test-Path -LiteralPath $obj)) 'CI_OBJECT_ABSENCE'
        $argv=[Collections.Generic.List[string]]::new()
        foreach($arg in @('/nologo','/c','/std:c++20','/EHsc','/permissive-','/W4','/WX','/MT','/X','/showIncludes','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00')){$argv.Add($arg)}
        foreach($inc in $stockRoots){$argv.Add('/I'+$inc)}
        $argv.Add('/I'+$projectInclude);$argv.Add('/Fo'+$obj);$argv.Add($tu.path)
        $run=Invoke-Fixed ($stock['CL'].path) ($argv.ToArray()) $scratch $compiler 120000
        Show-Receipt COMPILE $v[0] $run
        V-CheckIncludes $run $v[1] $sources $stockRoots $stageChains
        $run=$null
        Repeat-Chains $stageChains
        $held=Open-Role ($mode+'_OBJECT_'+$v[0]) $obj 67108864L
        Check-Object $held;$objects.Add($v[0],$held)
        CI-RepeatAll $stageChains $chains
    }
    V-Need ($objects.Count-eq3 -and $script:held.Count-eq(34+$profile.count) -and
        $script:directCount-eq3 -and $script:ordinal-eq2) 'CI_OBJECT_ROSTER'
    $script:phase=$mode+'_LINK';$script:ordinal++
    $imageName=if($mode-ceq'COLD'){'cold.exe'}else{'ingest.exe'}
    $exe=[IO.Path]::Combine($out,$imageName)
    Repeat-Chains $stageChains;V-Need (-not(Test-Path -LiteralPath $exe)) 'CI_IMAGE_ABSENCE'
    $argv=[Collections.Generic.List[string]]::new()
    foreach($arg in @('/NOLOGO','/MACHINE:X64','/SUBSYSTEM:CONSOLE','/ENTRY:wmainCRTStartup','/INCREMENTAL:NO','/DYNAMICBASE','/NXCOMPAT','/MANIFEST:EMBED','/VERBOSE:LIB',
        ('/OUT:'+$exe),$objects['TRANSPORT'].path,$objects[$mode].path,$objects['TEST'].path)){$argv.Add($arg)}
    foreach($libRole in @('CLDAPI_LIB','BCRYPT_LIB','ADVAPI32_LIB','LIBCMT','LIBCPMT','LIBVCRUNTIME','OLDNAMES','LIBUCRT','KERNEL32_LIB')){
        V-Need ($stock.ContainsKey($libRole)) 'CI_LINK_ROLE';$argv.Add($stock[$libRole].path)
    }
    foreach($libRoot in $libraryRoots){$argv.Add('/LIBPATH:'+$libRoot)}
    $run=Invoke-Fixed ($stock['LINK'].path) ($argv.ToArray()) $scratch $compiler 120000
    Show-Receipt LINK $mode $run
    $searches=@($run.stdout -split '\r?\n' | Where-Object {$_-cmatch '^\s*Searching .+\.lib:$'})
    V-Need ($searches.Count-gt0 -and $searches.Count-le512) 'CI_LINK_VERBOSE'
    Write-Host ("FLITZ_{0}_LINK_TRACE searches={1} used_member_rights=UNASSESSED" -f $mode,$searches.Count)
    $run=$null;$searches=$null
    Repeat-Chains $stageChains
    $image=Open-Role ('IMAGE_'+$mode) $exe 16777216L
    Pe-X64 $image 'EXE'
    V-Need ($script:held.Count-eq(35+$profile.count) -and $script:directCount-eq4 -and $script:ordinal-eq3) 'CI_IMAGE_ROSTER'
    CI-OutputRoster $out $stageChains;CI-RepeatAll $stageChains $chains
    return $image
}
function CI-ReadNative($run,[string]$mode,[int]$ordinal){
    V-Need ($mode-ceq$script:sourceCustodyMode -and $mode-ceq$script:hostMode -and
        $mode-cin@('COLD','INGEST') -and $ordinal-eq$script:ordinal -and
        $null-ne$run -and $run-is[pscustomobject] -and $run.code-is[int] -and
        $run.outBytes-is[int] -and $run.outBytes-ge0 -and $run.outBytes-le1048576 -and
        $run.errBytes-is[int] -and $run.errBytes-ge0 -and $run.errBytes-le65536 -and
        -not $script:unknownDirect) 'CI_DIRECT_OWNERS'
    foreach($name in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
        $flag=$run.PSObject.Properties[$name].Value
        V-Need ($flag-is[bool] -and $flag) 'CI_DIRECT_OWNERS'
    }
    Write-Host ("FLITZ_{0}_DIRECT_NATIVE ordinal={1} code={2} stdout_bytes={3} stderr_bytes={4} natural=1 dual_eof=1 stdout_reader_close=1 stderr_reader_close=1 process_close=1" -f
        $mode,$ordinal,$run.code,$run.outBytes,$run.errBytes)
    if($run.code-ne0){
        # Only exact finite, already retired native error records may be
        # emitted. Parser rejects unknown or extra bytes; no raw output.
        try{
            $failure=A-ReadFiniteHold $run $mode
            V-Need ($failure-is[pscustomobject] -and $failure.successor-is[bool] -and -not $failure.successor) 'CI_HOLD_RECEIPT'
            Write-Host $failure.publicLine
        }catch{Write-Host ("FLITZ_{0}_DIRECT_HOLD ordinal={1} finite=0 successor=NO" -f $mode,$ordinal)}
        throw 'CI_NATIVE_HOLD'
    }
}
function CI-RunCold($image,[string]$out,[string]$scratch,[hashtable]$native,$stageChains,$chains){
    V-Need ($script:sourceCustodyMode-ceq'COLD' -and $script:hostMode-ceq'COLD' -and
        $script:ordinal-eq3 -and $script:directCount-eq4 -and $script:held.Count-eq46) 'CI_COLD_SCOPE'
    $prior=$null;$private=$null;$again=$null;$argv=$null;$run=$null;$producer=$null
    $arraysKnown=$true;$phaseComplete=$false
    try{
        $script:phase='COLD_PRODUCER';$script:ordinal++
        $run=Invoke-Fixed $image.path @('--produce') $scratch $native 180000
        CI-ReadNative $run 'COLD' 4
        $producer=A-ReadColdProducer $run
        $run=$null
        $prior=$producer.privateAuthority
        $private=[string[]]$producer.privateArguments
        $again=A-CheckColdAuthority $prior
        V-Need ($private.Length-eq5 -and $again.Length-eq5 -and
            -not[object]::ReferenceEquals($private,$again)) 'CI_COLD_AUTHORITY'
        for($i=0;$i-lt5;$i++){V-Need ($private[$i]-ceq$again[$i]) 'CI_COLD_AUTHORITY'}
        Write-Host $producer.publicLine
        $producer=$null
        CI-OutputRoster $out $stageChains;CI-RepeatAll $stageChains $chains
        $script:phase='COLD_READER';$script:ordinal++
        $argv=[string[]](@('--cold-known')+@($private))
        V-Need (-not[object]::ReferenceEquals($argv,$private) -and
            -not[object]::ReferenceEquals($argv,$again)) 'CI_COLD_AUTHORITY'
        $run=Invoke-Fixed $image.path $argv $scratch $native 180000
        CI-ReadNative $run 'COLD' 5
        $read=A-ReadColdReader $run $prior
        $run=$null;$prior=$null
        V-Need ($null-eq$read.privateAuthority) 'CI_COLD_FINAL_AUTHORITY'
        Write-Host $read.publicLine;$read=$null
        CI-OutputRoster $out $stageChains;CI-RepeatAll $stageChains $chains
        $phaseComplete=$true
    }finally{
        # Own arrays only, at most once each even on an earlier refusal. These
        # are managed references: clearing slots is not string zeroization.
        # All other body/cursor owners are already the generic direct actor's.
        if($null-ne$argv){try{[Array]::Clear($argv,0,$argv.Length)}catch{$arraysKnown=$false}}
        if($null-ne$private -and -not[object]::ReferenceEquals($private,$argv)){
            try{[Array]::Clear($private,0,$private.Length)}catch{$arraysKnown=$false}
        }
        if($null-ne$again -and -not[object]::ReferenceEquals($again,$private) -and -not[object]::ReferenceEquals($again,$argv)){
            try{[Array]::Clear($again,0,$again.Length)}catch{$arraysKnown=$false}
        }
        $argv=$null;$private=$null;$again=$null;$producer=$null;$prior=$null;$run=$null
    }
    V-Need ($arraysKnown -and $phaseComplete) 'CI_COLD_ARRAY_RETIRE'
    V-Need ($script:directCount-eq6 -and $script:ordinal-eq5 -and $script:held.Count-eq46) 'CI_COLD_COMPLETE'
    Write-Host 'FLITZ_COLD_PHASES_COMPLETE producer=1 fresh_direct_reader=1 private_relay=1 raw_authority=0 no_retry=1 no_owner_data=1'
}
function CI-RunIngest($image,[string]$out,[string]$scratch,[hashtable]$native,$stageChains,$chains){
    V-Need ($script:sourceCustodyMode-ceq'INGEST' -and $script:hostMode-ceq'INGEST' -and
        $script:ordinal-eq3 -and $script:directCount-eq4 -and $script:held.Count-eq44) 'CI_INGEST_SCOPE'
    $modes=@('--prepare','--ordinary-write','--convert','--ordinary-read','--finish')
    $phases=@('INGEST_PREPARE','INGEST_WRITE','INGEST_CONVERT','INGEST_READ','INGEST_FINISH')
    $prior=$null
    for($i=0;$i-lt5;$i++){
        $script:phase=$phases[$i];$script:ordinal++
        if($i-eq0){
            V-Need ($null-eq$prior) 'CI_INGEST_PRIOR'
            $argv=[string[]]@($modes[$i])
        }else{
            $check=A-CheckIngestAuthority $prior $i
            V-Need ($check-is[pscustomobject]) 'CI_INGEST_PRIOR'
            $check=$null
            $argv=[string[]]@($modes[$i],$prior)
        }
        try{$run=Invoke-Fixed $image.path $argv $scratch $native 180000}
        finally{[Array]::Clear($argv,0,$argv.Length);$argv=$null}
        CI-ReadNative $run 'INGEST' ($i+4)
        $receipt=A-ReadIngestReceipt $run $i $prior
        $run=$null;$prior=$null
        if($i-lt4){
            $prior=$receipt.privateAuthority
            $check=A-CheckIngestAuthority $prior ($i+1)
            V-Need ($check-is[pscustomobject]) 'CI_INGEST_NEXT'
            $check=$null
        }else{V-Need ($null-eq$receipt.privateAuthority) 'CI_INGEST_FINAL_AUTHORITY'}
        Write-Host $receipt.publicLine;$receipt=$null
        CI-OutputRoster $out $stageChains;CI-RepeatAll $stageChains $chains
    }
    V-Need ($null-eq$prior -and $script:directCount-eq9 -and $script:ordinal-eq8 -and $script:held.Count-eq44) 'CI_INGEST_COMPLETE'
    Write-Host 'FLITZ_INGEST_PHASES_COMPLETE prepare=1 ordinary_write=1 convert=1 ordinary_read=1 finish=1 private_relay=4 raw_authority=0 no_retry=1 no_owner_data=1'
}
function CI-BuildAndRun($sources,$stock,[string]$stage,[string]$out,[string]$scratch,
        [string[]]$stockRoots,[string[]]$libraryRoots,[hashtable]$compiler,[hashtable]$native,
        $stageChains,$chains){
    $image=CI-BuildImage $sources $stock $stage $out $scratch $stockRoots $libraryRoots $compiler $native $stageChains $chains
    if($script:sourceCustodyMode-ceq'COLD'){CI-RunCold $image $out $scratch $native $stageChains $chains}
    elseif($script:sourceCustodyMode-ceq'INGEST'){CI-RunIngest $image $out $scratch $native $stageChains $chains}
    else{throw 'CI_PROFILE'}
}

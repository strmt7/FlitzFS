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
        'Note: including file:  X:\stock\um\windows.h',
        'Note: including file:  X:\stage\src\clean_cfapi_directory_path_plan.hpp') -join $nl
    if($script:sourceCustodyMode-ceq'COLD'){
        $unit='src/clean_native_cold_process.cpp';$test='tests/test_clean_native_cold_process.cpp'
        $implementation='clean_native_cold_process.cpp';$testName='test_clean_native_cold_process.cpp'
        $project=9;$duplicateDepth=5
        $v=@('clean_native_cold_process.cpp',
            'Note: including file: X:\stage\src\clean_native_cold_process.hpp',
            'Note: including file:  X:\stage\src\cfapi_standalone_transport.hpp',
            'Note: including file:   X:\stock\um\windows.h',
            'Note: including file:   X:\stage\src\clean_cfapi_directory_path_plan.hpp',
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
        $project=7;$duplicateDepth=3
        $v=@('clean_ordinary_ingest.cpp',
            'Note: including file: X:\stage\src\clean_ordinary_ingest.hpp',
            'Note: including file:  X:\stage\src\cfapi_standalone_transport.hpp',
            'Note: including file:   X:\stock\um\windows.h',
            'Note: including file:   X:\stage\src\clean_cfapi_directory_path_plan.hpp',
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
    V-Need ($a.project-eq2 -and $a.stock-eq1 -and $b.project-eq$project -and $b.stock-eq2 -and
        $c.project-eq$project -and $c.stock-eq2) 'CI_TRACE_KAT_POSITIVE'
    # Exact first-open graph: the already included pragma-once generation
    # edge from logical_digest is not a second opened header. A differing
    # actual compiler trace is a finite refusal, not a generic exception.
    $duplicate=$v+$nl+'Note: including file:'+(' '*$duplicateDepth)+'X:\stage\src\clean_generation.hpp'
    $missing=($v -split '\n' | Where-Object {$_ -cnotmatch 'clean_logical_digest\.hpp$'}) -join $nl
    $bad=@(
        [pscustomobject]@{text=(($t -split '\n' | Where-Object {$_ -cnotmatch 'clean_cfapi_directory_path_plan\.hpp$'}) -join $nl);tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
        [pscustomobject]@{text=$t.Replace('file:  X:\stage\src\clean_cfapi_directory_path_plan.hpp','file: X:\stage\src\clean_cfapi_directory_path_plan.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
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
    V-Need ($refused-eq16) 'CI_TRACE_KAT_TOTAL'
    # Exercise exact structural role-table grammar separately from actual
    # strong table pin. No script table or host mode is ever changed.
    $text=$profile.text
    $headerRows=@($text.Split([char]10) | Where-Object {$_.StartsWith('src/clean_cfapi_directory_path_plan.hpp|',[StringComparison]::Ordinal)})
    V-Need ($headerRows.Count-eq1) 'V_TABLE_PATH_PLAN_KAT_ROW'
    $tableCases=@(
        [pscustomobject]@{text=$text.Replace($headerRows[0]+$nl,'');reason='V_TABLE_LINES'},
        [pscustomobject]@{text=$text.Replace($headerRows[0]+$nl,$headerRows[0]+$nl+$headerRows[0]+$nl);reason='V_TABLE_LINES'},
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
    V-Need ($tableRefused-eq6) 'CI_TABLE_KAT_TOTAL'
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
    Write-Host ("FLITZ_{0}_TRACE_KAT positive=3 refused=16 table_refused=6 project_edges={1} stock_lexical=5 raw=0 first_open=1" -f
        $script:sourceCustodyMode,(2+2*$project))
}
function CI-RepeatAll($stageChains,$chains){
    Repeat-Chains $stageChains;Repeat-Chains $chains;Repeat-Roles;Repeat-Chains $stageChains;Repeat-Chains $chains
}
function CI-OutputRoster([string]$out,$stageChains){
    $mode=$script:sourceCustodyMode
    V-Need ($mode-cin@('COLD','INGEST','WRITEBACK_METADATA','PERSIST') -and $script:hostMode-ceq$mode) 'CI_PROFILE'
    $want=if($mode-ceq'COLD'){@('cold.exe','cold.obj','test.obj','transport.obj')}
    elseif($mode-ceq'INGEST'){@('ingest.exe','ingest.obj','test.obj','transport.obj')}
    elseif($mode-ceq'PERSIST'){@('persist.exe','persist.obj','test.obj','transport.obj')}
    else{@('cfapi-writeback-metadata.exe','test.obj','transport.obj')}
    Repeat-Chains $stageChains
    $actual=@(Get-ChildItem -LiteralPath $out -Force | Select-Object -First ($want.Count+1) | ForEach-Object {
        V-Need (-not $_.PSIsContainer) 'CI_OUTPUT_CLASS';$_.Name
    } | Sort-Object -CaseSensitive)
    V-Need ($actual.Count-eq$want.Count -and [string]::Join('|',[string[]]$actual)-ceq[string]::Join('|',[string[]]$want)) 'CI_OUTPUT_ROSTER'
    Repeat-Chains $stageChains
}
function CI-MetadataDiagnosticRows([string]$stdout,[string]$stderr,[string]$body,[string]$header,[string[]]$stockRoots){
    Require ($stdout.Length-le1048576 -and $stderr.Length-le65536 -and
        $body.Length-gt0 -and $body.Length-le240 -and $header.Length-gt0 -and $header.Length-le240 -and $stockRoots.Count-eq4) 'META_DIAG_SCOPE'
    $bodyName=[IO.Path]::GetFileName($body)
    $headerName=[IO.Path]::GetFileName($header)
    Require ($bodyName-cmatch '\A[A-Za-z0-9._-]{1,120}\z' -and $headerName-cmatch '\A[A-Za-z0-9._-]{1,120}\z' -and
        -not [string]::Equals($bodyName,$headerName,[StringComparison]::OrdinalIgnoreCase)) 'META_DIAG_NAMES'
    $rootKinds=@('STOCK_VC','STOCK_UCRT','STOCK_SHARED','STOCK_UM')
    $stockNames=@{'xutility'='XUTILITY';'xmemory'='XMEMORY';'vector'='VECTOR';'algorithm'='ALGORITHM';'array'='ARRAY';
        'span'='SPAN';'xstring'='XSTRING';'type_traits'='TYPE_TRAITS';'memory'='MEMORY';'utility'='UTILITY';
        'xtr1common'='XTR1COMMON';'yvals_core.h'='YVALS_CORE';'corecrt.h'='CORECRT';'vcruntime.h'='VCRUNTIME';
        'stdint.h'='STDINT';'stddef.h'='STDDEF';'windows.h'='WINDOWS';'winnt.h'='WINNT';'minwindef.h'='MINWINDEF'}
    for($i=0;$i-lt4;$i++){
        Require ($stockRoots[$i].Length-gt3 -and $stockRoots[$i].Length-le240 -and
            $stockRoots[$i]-cmatch '\A[A-Za-z]:\\[A-Za-z0-9._+() \\-]+\z' -and -not $stockRoots[$i].EndsWith('\')) 'META_DIAG_ROOT'
        for($j=0;$j-lt$i;$j++){
            Require (-not $stockRoots[$i].StartsWith($stockRoots[$j]+'\',[StringComparison]::OrdinalIgnoreCase) -and
                -not $stockRoots[$j].StartsWith($stockRoots[$i]+'\',[StringComparison]::OrdinalIgnoreCase) -and
                -not [string]::Equals($stockRoots[$i],$stockRoots[$j],[StringComparison]::OrdinalIgnoreCase)) 'META_DIAG_ROOT_ALIAS'
        }
    }
    $locPattern='\A(?<file>[^\r\n]{1,260})\((?<line>[1-9][0-9]{0,5})(?:,(?<col>[1-9][0-9]{0,5}))?\):[ \t]+(?<sev>fatal error|error|warning)[ \t]+(?<code>[CD][0-9]{4}):'
    $toolPattern='\A(?:cl|cl\.exe)[ \t]*:[ \t]*(?:Command line )?(?<sev>fatal error|error|warning)[ \t]+(?<code>[CD][0-9]{4}):'
    $candidatePattern='(?:fatal error|error|warning)[ \t]+[A-Z]{1,3}[0-9]{4}:'
    $opts=[Text.RegularExpressions.RegexOptions]::CultureInvariant
    $timeout=[TimeSpan]::FromMilliseconds(100)
    $rows=[Collections.Generic.List[object]]::new()
    $unparsed=0;$total=0
    foreach($part in @([pscustomobject]@{key='STDOUT';body=$stdout},[pscustomobject]@{key='STDERR';body=$stderr})){
        foreach($recordLine in ($part.body -split '\r?\n')){
            $total++
            Require ($total-le4096 -and $recordLine.Length-le4096 -and
                $recordLine-cnotmatch '[\x00-\x08\x0b-\x1f]') 'META_DIAG_LINE_CAP'
            $m=[Text.RegularExpressions.Regex]::Match($recordLine,$locPattern,$opts,$timeout)
            $kind='OTHER';$leaf='NONE';$lineNo=0;$colNo=0
            if($m.Success){
                $candidate=$m.Groups['file'].Value.Replace('/','\')
                $baseName=$candidate.Substring($candidate.LastIndexOf('\')+1)
                if([string]::Equals($candidate,$body,[StringComparison]::OrdinalIgnoreCase)){$kind='BODY_FULL'}
                elseif([string]::Equals($candidate,$header,[StringComparison]::OrdinalIgnoreCase)){$kind='HEADER_FULL'}
                elseif([string]::Equals($candidate,$bodyName,[StringComparison]::OrdinalIgnoreCase)){$kind='BODY_BASENAME'}
                elseif([string]::Equals($candidate,$headerName,[StringComparison]::OrdinalIgnoreCase)){$kind='HEADER_BASENAME'}
                else{
                    for($i=0;$i-lt4;$i++){
                        if($candidate.StartsWith($stockRoots[$i]+'\',[StringComparison]::OrdinalIgnoreCase)){
                            $relative=$candidate.Substring($stockRoots[$i].Length+1)
                            $safe=$relative.Length-le120 -and $relative-cmatch '\A[A-Za-z0-9._+() -]+(?:\\[A-Za-z0-9._+() -]+)*\z'
                            if($safe){
                                foreach($component in ($relative -split '\\')){
                                    if($component-in@('.','..')){$safe=$false}
                                }
                            }
                            if($safe){
                                $kind=$rootKinds[$i]
                                if($stockNames.ContainsKey($relative)){$leaf=$stockNames[$relative]}
                                else{$leaf='OTHER_STOCK'}
                            }
                            break
                        }
                    }
                    if($kind-ceq'OTHER'){
                        # Distinguish filename-only lexical clues from proven source paths.
                        if([string]::Equals($baseName,$bodyName,[StringComparison]::OrdinalIgnoreCase)){$kind='BODY_TAIL_LEXICAL'}
                        elseif([string]::Equals($baseName,$headerName,[StringComparison]::OrdinalIgnoreCase)){$kind='HEADER_TAIL_LEXICAL'}
                        elseif($candidate-ceq$baseName -and $stockNames.ContainsKey($baseName)){$kind='STOCK_BASENAME_LEXICAL';$leaf=$stockNames[$baseName]}
                    }
                }
                if($kind-cne'OTHER'){
                    $lineNo=[int]$m.Groups['line'].Value
                    if($m.Groups['col'].Success){$colNo=[int]$m.Groups['col'].Value}
                }
            }else{
                $m=[Text.RegularExpressions.Regex]::Match($recordLine,$toolPattern,$opts,$timeout)
                if($m.Success){$kind='CL'}
            }
            if($m.Success){
                Require ($rows.Count-lt16) 'META_DIAG_ROW_CAP'
                $severity=switch -CaseSensitive ($m.Groups['sev'].Value){
                    'fatal error'{'FATAL'}
                    'error'{'ERROR'}
                    'warning'{'WARNING'}
                    default{throw 'META_DIAG_SEVERITY'}
                }
                $conversion='NOT_C4244'
                if($m.Groups['code'].Value-ceq'C4244'){
                    $conversion='UNKNOWN'
                    $tail=$recordLine.Substring($m.Index+$m.Length)
                    $cp=[Text.RegularExpressions.Regex]::Match($tail,
                        "\A[ \t]*'(?:=|argument|initializing|return|conversion|assignment)':[ \t]*conversion from '([^'\r\n]{1,32})' to '([^'\r\n]{1,32})',[ \t]*possible loss of data[ \t]*\z",$opts,$timeout)
                    if($cp.Success){
                        $pair=$cp.Groups[1].Value+'|'+$cp.Groups[2].Value
                        $conversion=switch -CaseSensitive ($pair){
                            'int|unsigned char'{'INT_TO_UCHAR'}
                            'int|char'{'INT_TO_CHAR'}
                            'unsigned int|unsigned char'{'UINT_TO_UCHAR'}
                            'int|unsigned short'{'INT_TO_USHORT'}
                            'unsigned int|unsigned short'{'UINT_TO_USHORT'}
                            'int|short'{'INT_TO_SHORT'}
                            '__int64|int'{'I64_TO_INT'}
                            'unsigned __int64|unsigned int'{'U64_TO_UINT'}
                            'unsigned __int64|unsigned long'{'U64_TO_ULONG'}
                            'size_t|DWORD'{'SIZE_TO_DWORD'}
                            'size_t|unsigned int'{'SIZE_TO_UINT'}
                            'size_t|unsigned long'{'SIZE_TO_ULONG'}
                            'wchar_t|char'{'WCHAR_TO_CHAR'}
                            'wchar_t|unsigned char'{'WCHAR_TO_UCHAR'}
                            default{'UNKNOWN'}
                        }
                    }
                }
                $rows.Add([pscustomobject]@{stream=$part.key;kind=$kind;leaf=$leaf;severity=$severity;code=$m.Groups['code'].Value;line=$lineNo;column=$colNo;conversion=$conversion})
            }elseif([Text.RegularExpressions.Regex]::IsMatch($recordLine,$candidatePattern,$opts,$timeout)){
                $unparsed++
            }
        }
    }
    [pscustomobject]@{rows=$rows.ToArray();unparsed=$unparsed;lines=$total}
}
function CI-MetadataDiagnosticKat{
    $body='X:\private\tests\test_cfapi_standalone_writeback_metadata.cpp'
    $header='X:\private\src\cfapi_standalone_transport.hpp'
    $stockRoots=@('X:\sdk\vc','X:\sdk\ucrt','X:\sdk\shared','X:\sdk\um')
    $o=@(
        ('Note: including file: '+$header),
        ($body+'(123): error C2872: private text'),
        "X:/private/src/cfapi_standalone_transport.hpp(5,2): warning C4244: 'argument': conversion from 'unsigned int' to 'unsigned char', possible loss of data",
        'cl : Command line warning D9002: private text',
        'Y:\other\unlisted.h(12): fatal error C1001: private text',
        'test_cfapi_standalone_writeback_metadata.cpp(4): error C2065: private text',
        "X:\sdk\vc\xutility(321): warning C4244: '=': conversion from 'int' to 'unsigned char', possible loss of data",
        "X:/sdk/ucrt/corecrt.h(15,9): warning C4244: 'return': conversion from 'size_t' to 'DWORD', possible loss of data",
        'X:\sdk\vc\..\xutility(2): warning C4244: unknown',
        'xmemory(22): warning C4244: private text',
        'Y:\lexical\test_cfapi_standalone_writeback_metadata.cpp(9): warning C4100: private text',
        'X:\sdk\um\unlisted.h(45): error C2220: private text',
        'wrong(0): error C9999: malformed location',
        'wrong(1): error X1234: malformed code'
    ) -join ([string][char]10)
    $e='cfapi_standalone_transport.hpp(6): warning C4100: private text'
    $r=CI-MetadataDiagnosticRows $o $e $body $header $stockRoots
    Require ($r.rows.Count-eq12 -and $r.unparsed-eq2 -and $r.lines-eq15) 'META_DIAG_KAT_COUNT'
    $want=@('STDOUT|BODY_FULL|NONE|ERROR|C2872|123|0|NOT_C4244',
        'STDOUT|HEADER_FULL|NONE|WARNING|C4244|5|2|UINT_TO_UCHAR',
        'STDOUT|CL|NONE|WARNING|D9002|0|0|NOT_C4244','STDOUT|OTHER|NONE|FATAL|C1001|0|0|NOT_C4244',
        'STDOUT|BODY_BASENAME|NONE|ERROR|C2065|4|0|NOT_C4244',
        'STDOUT|STOCK_VC|XUTILITY|WARNING|C4244|321|0|INT_TO_UCHAR',
        'STDOUT|STOCK_UCRT|CORECRT|WARNING|C4244|15|9|SIZE_TO_DWORD',
        'STDOUT|OTHER|NONE|WARNING|C4244|0|0|UNKNOWN',
        'STDOUT|STOCK_BASENAME_LEXICAL|XMEMORY|WARNING|C4244|22|0|UNKNOWN',
        'STDOUT|BODY_TAIL_LEXICAL|NONE|WARNING|C4100|9|0|NOT_C4244',
        'STDOUT|STOCK_UM|OTHER_STOCK|ERROR|C2220|45|0|NOT_C4244',
        'STDERR|HEADER_BASENAME|NONE|WARNING|C4100|6|0|NOT_C4244')
    for($i=0;$i-lt$want.Count;$i++){
        $v=$r.rows[$i]
        Require (('{0}|{1}|{2}|{3}|{4}|{5}|{6}|{7}' -f $v.stream,$v.kind,$v.leaf,$v.severity,$v.code,$v.line,$v.column,$v.conversion)-ceq$want[$i]) 'META_DIAG_KAT_ROW'
    }
    foreach($bad in @([pscustomobject]@{body=(('cl : error C1001: x' + [char]10)*17);reason='META_DIAG_ROW_CAP'},
        [pscustomobject]@{body=('x'*4097);reason='META_DIAG_LINE_CAP'},
        [pscustomobject]@{body=('x'+[char]0);reason='META_DIAG_LINE_CAP'})){
        $refused=$false
        try{$null=CI-MetadataDiagnosticRows $bad.body '' $body $header $stockRoots}catch{
            if($_.Exception.Message-cne$bad.reason){throw}
            $refused=$true
        }
        Require ($refused) 'META_DIAG_KAT_REFUSED'
    }
    $refused=$false
    try{$null=CI-MetadataDiagnosticRows '' '' $body $header @($stockRoots[0],$stockRoots[0],$stockRoots[2],$stockRoots[3])}catch{
        if($_.Exception.Message-cne'META_DIAG_ROOT_ALIAS'){throw}
        $refused=$true
    }
    Require ($refused) 'META_DIAG_KAT_REFUSED'
    Write-Host 'CFAPI_STANDALONE_META_DIAG_KAT_R3 parsed=12 unparsed=2 refusals=4 raw=0'
}

function CI-BuildImage($sources,$stock,[string]$stage,[string]$out,[string]$scratch,
        [string[]]$stockRoots,[string[]]$libraryRoots,[hashtable]$compiler,[hashtable]$native,
        $stageChains,$chains){
    $mode=$script:sourceCustodyMode;$profile=V-Profile
    $tuCount=if($mode-ceq'WRITEBACK_METADATA'){2}else{3}
    V-Need ($mode-cin@('COLD','INGEST','WRITEBACK_METADATA','PERSIST') -and $script:hostMode-ceq$mode -and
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
    }elseif($mode-ceq'INGEST'){
        @(@('TRANSPORT','src/cfapi_standalone_transport.cpp','transport.obj'),
          @('INGEST','src/clean_ordinary_ingest.cpp','ingest.obj'),
          @('TEST','tests/test_cfapi_clean_ordinary_ingest.cpp','test.obj'))
    }elseif($mode-ceq'PERSIST'){
        @(@('TRANSPORT','src/cfapi_standalone_transport.cpp','transport.obj'),
          @('PERSIST','src/clean_native_persistent_vault.cpp','persist.obj'),
          @('TEST','tests/test_clean_native_persistent_vault.cpp','test.obj'))
    }else{
        @(@('TRANSPORT','src/cfapi_standalone_transport.cpp','transport.obj'),
          @('TEST','tests/test_cfapi_standalone_writeback_metadata.cpp','test.obj'))
    }
    $objects=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    CI-RepeatAll $stageChains $chains
    $script:phase=$mode+'_COMPILE'
    foreach($v in $spec){
        $script:ordinal++
        V-Need ($sources.ContainsKey($v[1]) -and $script:ordinal-ge0 -and $script:ordinal-lt$tuCount) 'CI_COMPILE_ROLE'
        $tu=$sources[$v[1]];$obj=[IO.Path]::Combine($out,$v[2])
        Repeat-Chains $stageChains;V-Need (-not(Test-Path -LiteralPath $obj)) 'CI_OBJECT_ABSENCE'
        $argv=[Collections.Generic.List[string]]::new()
        foreach($arg in @('/nologo','/c','/std:c++20','/EHsc','/permissive-','/W4','/WX','/MT','/X','/showIncludes','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00')){$argv.Add($arg)}
        foreach($inc in $stockRoots){$argv.Add('/I'+$inc)}
        $argv.Add('/I'+$projectInclude);$argv.Add('/Fo'+$obj);$argv.Add($tu.path)
        $run=Invoke-Fixed ($stock['CL'].path) ($argv.ToArray()) $scratch $compiler 120000
        if($mode-ceq'WRITEBACK_METADATA' -and $v[0]-ceq'TEST' -and $run.code-ne0){
            foreach($flag in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
                A-Require ($run.PSObject.Properties[$flag].Value-is[bool] -and
                    $run.PSObject.Properties[$flag].Value) 'META_DIAG_DIRECT_OWNER'
            }
            V-Need ($run.code-is[int] -and $run.code-ne0 -and $run.outBytes-is[int] -and $run.errBytes-is[int] -and
                $run.stdout-is[string] -and $run.stderr-is[string] -and $script:ordinal-eq1 -and $script:directCount-eq2 -and
                $objects.Count-eq1 -and $script:held.Count-eq36 -and -not $script:unknownDirect -and
                $script:openKnown -and $script:auxClosed -and $script:localRetired -and $script:eventClose) 'META_DIAG_ROSTER'
            Write-Host ("CFAPI_STANDALONE_DIRECT kind=COMPILE role=TEST ordinal=1 code={0} stdout_bytes={1} stderr_bytes={2} natural=1 dual_eof=1 managed_dispose=1 caller_readers_closed=1" -f
                $run.code,$run.outBytes,$run.errBytes)
            CI-RepeatAll $stageChains $chains
            $d=CI-MetadataDiagnosticRows $run.stdout $run.stderr $tu.path $sources['src/cfapi_standalone_transport.hpp'].path $stockRoots
            foreach($vrow in $d.rows){
                Write-Host ("FLITZ_WRITEBACK_METADATA_DIAG_ROW_R1 stream={0} location={1} stock_leaf={2} severity={3} code={4} line={5} column={6} conversion={7}" -f
                    $vrow.stream,$vrow.kind,$vrow.leaf,$vrow.severity,$vrow.code,$vrow.line,$vrow.column,$vrow.conversion)
            }
            Write-Host ("FLITZ_WRITEBACK_METADATA_DIAG_SUMMARY_R1 rc={0} parsed={1} unparsed={2} lines={3} raw=0 successors=0" -f
                $run.code,$d.rows.Count,$d.unparsed,$d.lines)
            throw 'DIRECT_RESULT'
        }
        Show-Receipt COMPILE $v[0] $run
        V-CheckIncludes $run $v[1] $sources $stockRoots $stageChains
        $run=$null
        Repeat-Chains $stageChains
        $held=Open-Role ($mode+'_OBJECT_'+$v[0]) $obj 67108864L
        Check-Object $held;$objects.Add($v[0],$held)
        CI-RepeatAll $stageChains $chains
    }
    V-Need ($objects.Count-eq$tuCount -and $script:held.Count-eq(31+$tuCount+$profile.count) -and
        $script:directCount-eq$tuCount -and $script:ordinal-eq($tuCount-1)) 'CI_OBJECT_ROSTER'
    $script:phase=$mode+'_LINK';$script:ordinal++
    $imageName=if($mode-ceq'COLD'){'cold.exe'}elseif($mode-ceq'INGEST'){'ingest.exe'}elseif($mode-ceq'PERSIST'){'persist.exe'}else{'cfapi-writeback-metadata.exe'}
    $exe=[IO.Path]::Combine($out,$imageName)
    Repeat-Chains $stageChains;V-Need (-not(Test-Path -LiteralPath $exe)) 'CI_IMAGE_ABSENCE'
    $argv=[Collections.Generic.List[string]]::new()
    $objectArgs=if($mode-ceq'WRITEBACK_METADATA'){@($objects['TRANSPORT'].path,$objects['TEST'].path)}
    else{@($objects['TRANSPORT'].path,$objects[$mode].path,$objects['TEST'].path)}
    foreach($arg in (@('/NOLOGO','/MACHINE:X64','/SUBSYSTEM:CONSOLE','/ENTRY:wmainCRTStartup','/INCREMENTAL:NO','/DYNAMICBASE','/NXCOMPAT','/MANIFEST:EMBED','/VERBOSE:LIB',
        ('/OUT:'+$exe))+$objectArgs)){$argv.Add($arg)}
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
    V-Need ($script:held.Count-eq(32+$tuCount+$profile.count) -and $script:directCount-eq($tuCount+1) -and $script:ordinal-eq$tuCount) 'CI_IMAGE_ROSTER'
    CI-OutputRoster $out $stageChains;CI-RepeatAll $stageChains $chains
    return $image
}
function CI-ReadNative($run,[string]$mode,[int]$ordinal){
    V-Need ($mode-ceq$script:sourceCustodyMode -and $mode-ceq$script:hostMode -and
        $mode-cin@('COLD','INGEST','WRITEBACK_METADATA') -and $ordinal-eq$script:ordinal -and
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
    # This one profile has the original multi-line finite writeback receipt;
    # the caller separately verifies it after exactly these same six owners.
    if($mode-ceq'WRITEBACK_METADATA'){return}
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
        $script:ordinal-eq3 -and $script:directCount-eq4 -and $script:held.Count-eq47) 'CI_COLD_SCOPE'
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
    V-Need ($script:directCount-eq6 -and $script:ordinal-eq5 -and $script:held.Count-eq47) 'CI_COLD_COMPLETE'
    Write-Host 'FLITZ_COLD_PHASES_COMPLETE producer=1 fresh_direct_reader=1 private_relay=1 raw_authority=0 no_retry=1 no_owner_data=1'
}
function CI-RunIngest($image,[string]$out,[string]$scratch,[hashtable]$native,$stageChains,$chains){
    V-Need ($script:sourceCustodyMode-ceq'INGEST' -and $script:hostMode-ceq'INGEST' -and
        $script:ordinal-eq3 -and $script:directCount-eq4 -and $script:held.Count-eq45) 'CI_INGEST_SCOPE'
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
    V-Need ($null-eq$prior -and $script:directCount-eq9 -and $script:ordinal-eq8 -and $script:held.Count-eq45) 'CI_INGEST_COMPLETE'
    Write-Host 'FLITZ_INGEST_PHASES_COMPLETE prepare=1 ordinary_write=1 convert=1 ordinary_read=1 finish=1 private_relay=4 raw_authority=0 no_retry=1 no_owner_data=1'
}
function CI-MetadataTraceKat{
    V-Need ($script:sourceCustodyMode-ceq'WRITEBACK_METADATA' -and
        $script:hostMode-ceq'WRITEBACK_METADATA') 'CI_META_PROFILE'
    CI-MetadataDiagnosticKat
    $roles=V-ExactTable
    $fake=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach($r in $roles){$fake.Add($r.path,[pscustomobject]@{path=('X:\stage\'+$r.path.Replace('/','\'))})}
    $roots=@('X:\stock\vc','X:\stock\ucrt','X:\stock\shared','X:\stock\um')
    $transport='src/cfapi_standalone_transport.cpp'
    $test='tests/test_cfapi_standalone_writeback_metadata.cpp'
    $nl=[string][char]10
    $t=@('cfapi_standalone_transport.cpp','Note: including file: X:\stage\src\cfapi_standalone_transport.hpp',
        'Note: including file:  X:\stock\um\windows.h',
        'Note: including file:  X:\stage\src\clean_cfapi_directory_path_plan.hpp') -join $nl
    $w=$t.Replace('cfapi_standalone_transport.cpp','test_cfapi_standalone_writeback_metadata.cpp').Replace('X:\stage\src\','X:\stage\src/')
    $a=V-Trace $t $transport $fake $roots;$b=V-Trace $w $test $fake $roots
    V-Need ($a.project-eq2 -and $a.stock-eq1 -and $b.project-eq2 -and $b.stock-eq1) 'CI_META_TRACE_KAT_POSITIVE'
    $bad=@(
        [pscustomobject]@{text=(($t -split '\n' | Where-Object {$_ -cnotmatch 'clean_cfapi_directory_path_plan\.hpp$'}) -join $nl);tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
        [pscustomobject]@{text=$t.Replace('file:  X:\stage\src\clean_cfapi_directory_path_plan.hpp','file: X:\stage\src\clean_cfapi_directory_path_plan.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
        [pscustomobject]@{text=$t.Replace('X:\stage\src\','X:\foreign\src\');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
        [pscustomobject]@{text=$t.Replace('X:\stage\src\','X:\stage\tests\..\src\');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
        [pscustomobject]@{text=$t.Replace('file: X:\stage','file:   X:\stage');tu=$transport;roots=$roots;reason='V_TRACE_DEPTH'},
        [pscustomobject]@{text=$t.Replace('cfapi_standalone_transport.hpp','cfapi_standalone_transport.cpp');tu=$transport;roots=$roots;reason='V_TRACE_PROJECT_KIND'},
        [pscustomobject]@{text=($t+$nl+'Note: including file: X:\stage\src\cfapi_standalone_transport.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
        [pscustomobject]@{text=('cfapi_standalone_transport.cpp'+$nl+'Note: including file: X:\stock\um\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
        [pscustomobject]@{text=$w.Replace('X:\stock\um\windows.h','X:\stock\um\..\um\windows.h');tu=$test;roots=$roots;reason='V_TRACE_STOCK_SUFFIX'},
        [pscustomobject]@{text=$w.Replace('X:\stock\um\windows.h','X:\stock\um-other\windows.h');tu=$test;roots=$roots;reason='V_TRACE_OUTSIDE'},
        [pscustomobject]@{text=$t;tu=$transport;roots=@($roots[0],$roots[0],$roots[2],$roots[3]);reason='V_TRACE_STOCK_ALIAS'},
        [pscustomobject]@{text=($t+$nl+'warning C4244: unknown');tu=$transport;roots=$roots;reason='V_TRACE_GRAMMAR'},
        [pscustomobject]@{text=($w+$nl+'x'+[char]0);tu=$test;roots=$roots;reason='V_TRACE_EXTENT'},
        [pscustomobject]@{text=$w;tu='tests/test_cfapi_standalone_writeback.cpp';roots=$roots;reason='V_TRACE_SCOPE'}
    )
    $refused=0
    foreach($case in $bad){
        $okay=$false
        try{$null=V-Trace $case.text $case.tu $fake $case.roots}catch{
            if($_.Exception.Message-cne$case.reason){throw};$okay=$true
        }
        V-Need $okay 'CI_META_TRACE_KAT_REFUSED';$refused++
    }
    V-Need ($refused-eq14) 'CI_META_TRACE_KAT_TOTAL'
    Write-Host 'FLITZ_WRITEBACK_METADATA_TRACE_KAT positive=2 refused=14 project_edges=4 stock_lexical=2 raw=0'
}
# Bounded exact finite receipt of the single metadata writeback image. This
# is not a new process runner: the existing direct owner is already retired.
function CI-MetadataReceipt($run){
    V-Need ($script:sourceCustodyMode-ceq'WRITEBACK_METADATA' -and
        $script:hostMode-ceq'WRITEBACK_METADATA' -and $null-ne$run -and $run-is[pscustomobject] -and
        $run.code-is[int] -and $run.code-in@(0,78) -and $run.stdout-is[string] -and
        $run.stderr-is[string] -and $run.errBytes-is[int] -and $run.errBytes-eq0 -and $run.stderr.Length-eq0 -and
        $run.outBytes-is[int] -and $run.outBytes-ge1 -and $run.outBytes-le65536 -and
        $run.stdout.Length-eq$run.outBytes) 'CI_META_STREAM'
    foreach($name in @('naturalKnown','dualEof','stdoutReaderClosed','stderrReaderClosed','processClosed','knownClose')){
        $flag=$run.PSObject.Properties[$name].Value
        V-Need ($flag-is[bool] -and $flag) 'CI_META_OWNER'
    }
    $raw=$run.stdout
    V-Need ($raw-cnotmatch '[^\x20-\x7e\r\n]') 'CI_META_ASCII'
    # C stdio on Windows may supply CRLF. Admit a single exact line-ending
    # representation, never mixed CR/LF, and retain the original byte count.
    if($raw.Contains([string][char]13)){
        $crs=@($raw.ToCharArray() | Where-Object {$_-eq[char]13}).Count
        $lfs=@($raw.ToCharArray() | Where-Object {$_-eq[char]10}).Count
        V-Need ($crs-eq$lfs -and $crs-ge1) 'CI_META_LINE_STYLE'
        $normalized=$raw.Replace(([string][char]13+[string][char]10),[string][char]10)
        V-Need (-not $normalized.Contains([string][char]13)) 'CI_META_LINE_STYLE'
    }else{$normalized=$raw}
    V-Need ($normalized.EndsWith([string][char]10,[StringComparison]::Ordinal)) 'CI_META_FINAL_LF'
    $split=$normalized.Split([char]10)
    V-Need ($split.Length-ge2 -and $split.Length-le65 -and $split[-1]-ceq'') 'CI_META_LINES'
    $patterns=[ordered]@{
        'CFAPI_FETCH_DIAG'='\ACFAPI_FETCH_DIAG ordinal=[0-9]{1,10} entered=[0-9]{1,10} done=[0-9]{1,10} phase=[0-9]{1,10} generation=[0-9]{1,10} active_class=[0-9]{1,10} owns=[0-9]{1,10} bounded=[0-9]{1,10} off=-?[0-9]{1,19} len=-?[0-9]{1,19} reason=(?:PENDING|ACCEPTED|IDENTITY|RANGE|ACTIVE_CAP|CAP|DEADLINE|PRIOR_BAD|PHASE|PROCESS_INFO_MISSING|PROCESS_INFO_EXTENT|PROCESS_PID|BACKING|POST_READ_BAD|POST_READ_DEADLINE|TRANSFER|POST_TRANSFER_BAD|POST_TRANSFER_DEADLINE|EXCEPTION|INVALID) data_attempt=[0-9]{1,10} data_hr=0x[0-9a-f]{8} negative_attempt=[0-9]{1,10} negative_hr=0x[0-9a-f]{8}\z'
        'CFAPI_FETCH_DIAG_TOTAL'='\ACFAPI_FETCH_DIAG_TOTAL observed=([0-9]{1,10}) slots=([0-8]) overflow=([01]) active_now=([0-8])\z'
        'CFAPI_FULL_READ_DIAG'='\ACFAPI_FULL_READ_DIAG phase=[0-9]{1,10} generation=[0-9]{1,10} first_ok=[0-9]{1,10} first_bytes=[0-9]{1,10} first_error=0x[0-9a-f]{8} eof_attempt=[0-9]{1,10} eof_ok=[0-9]{1,10} eof_bytes=[0-9]{1,10} eof_error=0x[0-9a-f]{8} exact_plain=[0-9]{1,10}\z'
        'CFAPI_RANGE'='\ACFAPI_RANGE stage=(initial|partial|hydrated|reclaimed|rehydrated) ondisk=(-?[0-9]{1,19}) range_bytes=(-?[0-9]{1,19}) ranges=([0-9]{1,10}) allocation=(-?[0-9]{1,19}) probe_coverage=(-?[0-9]{1,19}) modified=0\z'
        'CFAPI_WB_LEASE_MAP_DIAG'='\ACFAPI_WB_LEASE_MAP_DIAG same_physical=[01] same_cf_file=[01] same_cf_root=[01] before_disk=-?[0-9]{1,19} after_disk=-?[0-9]{1,19} before_allocation=-?[0-9]{1,19} after_allocation=-?[0-9]{1,19} before_modified=-?[0-9]{1,19} after_modified=-?[0-9]{1,19} before_ranges=[0-9]{1,10} after_ranges=[0-9]{1,10} before_cover=-?[0-9]{1,19} after_cover=-?[0-9]{1,19} calls_before=[0-9] calls_now=[0-9] active=[0-9] no_map_access=1\z'
        'CFAPI_WB_LEASE_EXISTING'='\ACFAPI_WB_LEASE_EXISTING handles_read_write_delete=3 denied_exclusive=3 known_handle_close=3 writable_view_only=1 denied_mapping_exclusive=1 known_unmap=1 no_map_access=1 mapped_dirty_full=1\z'
        'CFAPI_WB_LEASE_LATER'='\ACFAPI_WB_LEASE_LATER stage=(?:pre_vault|pre_update|post_update|pre_reclaim) denied_read=1 denied_write=1 denied_delete=1 same_held_id_acl=1\z'
        'CFAPI_WB_METADATA_KAT'='\ACFAPI_WB_METADATA_KAT wire=248 text=496 exact=1 refused=24 authentication=0\z'
        'CFAPI_TOKEN'='\ACFAPI_TOKEN type=([123]) elevated=([01]) integrity_rid=([0-9]{1,10}) medium_non_elevated=([01])\z'
        'CFAPI_PLATFORM'='\ACFAPI_PLATFORM build=[0-9]{1,10} revision=[0-9]{1,10} integration=[0-9]{1,10}\z'
        'CFAPI_BACKING_SLOTS_READY'='\ACFAPI_BACKING_SLOTS_READY holders=8 same_file_id=1 separate_positions=1 cold_hash_each=1 read_share_only=1 encoded=200 logical=65536 backing_allocation=[0-9]{1,19}\z'
        'CFAPI_ACL_ACE'='\ACFAPI_ACL_ACE ordinal=([0-7]) type=(ALLOW|OTHER|INVALID) flags=(INHERITED_ONLY|NONE|OTHER|INVALID) mask=(FILE_ALL|OTHER|INVALID) sid=(USER|SYSTEM|OTHER|INVALID)\z'
        'CFAPI_ACL_INITIAL'='\ACFAPI_ACL_INITIAL shape=([01]) owner=(USER|ADMINISTRATORS|SYSTEM|TOKEN_DEFAULT_OTHER|OTHER|INVALID) owner_is_token_default=([01]) dacl_protected=([01]) ace_count_class=(TWO|OTHER_BOUNDED|OVER_CAP|INVALID) exact_two_acl=([01])\z'
        'CFAPI_OWNER_REPAIR'='\ACFAPI_OWNER_REPAIR original_default_only=1 exact_dacl_unchanged=1 known_close=1\z'
        'CFAPI_WB_METADATA_CHILD'='\ACFAPI_WB_METADATA_CHILD attempted=1 natural0=1 process_thread_closed=1 image_closed=1 attribute_only=1 exact_creation_lastwrite=1 before_capture_usn=1 usn_same_diagnostic=([01]) metadata_exclusion_claim=0\z'
        'CFAPI_WB_DIRTY'='\ACFAPI_WB_DIRTY edit_bytes=4096 modified=65536 modified_cover=4096 ranges=1 cache=65536 writer_close=1 same_file=1 exact_g1=1 usn_nonzero=1 usn_repeat=1 mapped_dirty_full=1 known_unmap=1\z'
        'CFAPI_WB_VAULT'='\ACFAPI_WB_VAULT g0_payload=200 g0_manifest=176 g1_payload=200 g1_manifest=232 both_create_new_flush_known_close_cold=1 old_retained=1 g1_read_slots=8\z'
        'CFAPI_WB_LEASE_UPDATE'='\ACFAPI_WB_LEASE_UPDATE continuous_share_none=1 null_comparator=1 usn_compare=0 observed_pre_post_nonzero_repeat=1 identity_g1=1 mark_in_sync=1 modified_zero=1 full_g1=1 no_dehydrate=1 known_capture_close=1\z'
        'CFAPI_WB_SLOT_RETIRE'='\ACFAPI_WB_SLOT_RETIRE g0=8 g1=8 cold_repeat_each=1 known_close_each=1 after_disconnect=1 active=0\z'
        'CFAPI_WB_POST_VAULT'='\ACFAPI_WB_POST_VAULT g0_payload=1 g0_manifest=1 g1_payload=1 g1_manifest=1 exact_independent_cold_close_each=1 survivor_same_id_owner_g1_close=1\z'
        'CFAPI_WB_METADATA_PASS'='\ACFAPI_WB_METADATA_PASS child_process=1 exact_creation_lastwrite=1 checks=15 continuous_capture_data_exclusion=1 null_metadata_update=1 durable_payload_both=1 durable_timestamp_authority=0 no_metadata_cas=1 no_metadata_exclusion=1\z'
        'FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA PASS'='\AFLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA PASS logical=65536 encoded_each=200 g0_sha=91421ddc434954065ee25c14556ee6e12b2f179d641f4c09b6249886939db353 g1_sha=f3fb79af731492f8bef10f46697934e894f1a4af2396a906f86516dd31661db4 g0_packed_sha=0383fdf28153aa213ccc37ee5f0b1d8c528f9f53de5e8eba0a1e921a055b0497 g1_packed_sha=dcb868d8e5db919d1b67e491bd3b11349273d7c9eddab293099eef255d0a2de9 fetch_calls=([1-8]) transfer_success=\1 cancelled=0 dirty_capture=1 durable_both=1 nonzero_usn_compare=0 lease_data_exclusion=1 preexisting_denials=4 later_denials=12 clean_identity_g1=1 reclaim_clean=1 rehydrate_g1=1 unregistered=1 survivor=1 post_vault=1 local_ntfs=1 same_volume=1 distinct_volume=0 network_provider=0 custom_driver=0 physical_cold=0 medium_non_elevated=([01]) store_eligible=0\z'
        'FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD'='\AFLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD phase=[A-Za-z0-9_]{1,48} code=0x[0-9a-f]{8} registered=[0-9]{1,10} connected=[0-9]{1,10} unregistered=[0-9]{1,10} fetch_calls=[0-9]{1,10} transfer_success=[0-9]{1,10} cancelled=[0-9]{1,10} callback_hr=0x[0-9a-f]{8} retention=process_exit_no_cleanup_claim\z'
        'CFAPI_WB_METADATA_HOLD'='\ACFAPI_WB_METADATA_HOLD attempted=([01]) child_created=([01]) known_natural=([01]) known_process_owners_close=([01]) known_image_close=([01]) child_class=([0-4]) child_success_receipt=([01]) chosen_repeats=(1[0-5]|[0-9]) metadata_exclusion_claim=0 durable_timestamp_authority=0 no_retry=1\z'
        'CFAPI_WB_RETENTION'='\ACFAPI_WB_RETENTION dirty_write_may_have_occurred=([01]) vault_committed=([01]) identity_update_may_have_occurred=([01]) identity_switched=([01]) clean_confirmed=([01]) reclaim_may_have_occurred=([01]) no_delete_requested=1 no_retry=1\z'
        'FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD UNEXPECTED'='\AFLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD phase=UNEXPECTED known_cleanup=0\z'
    }
    $matchesByKind=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    $kinds=[Collections.Generic.List[string]]::new()
    for($i=0;$i-lt($split.Length-1);$i++){
        $line=$split[$i]
        V-Need ($line.Length-gt0 -and $line.Length-le1024) 'CI_META_LINE_EXTENT'
        $found=$null;$match=$null
        foreach($kind in $patterns.Keys){
            $m=[regex]::Match($line,$patterns[$kind],[Text.RegularExpressions.RegexOptions]::CultureInvariant)
            if($m.Success){
                V-Need ($null-eq$found) 'CI_META_AMBIGUOUS'
                $found=$kind;$match=$m
            }
        }
        V-Need ($null-ne$found -and $null-ne$match) 'CI_META_ROW'
        if(-not $matchesByKind.ContainsKey($found)){
            $matchesByKind.Add($found,[Collections.Generic.List[object]]::new())
        }
        $matchesByKind[$found].Add($match);$kinds.Add($found)
    }
    $countKind={param([string]$name)if($matchesByKind.ContainsKey($name)){return $matchesByKind[$name].Count};return 0}
    $final='FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA PASS'
    $hold='FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD'
    $unexpected='FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD UNEXPECTED'
    if($run.code-ne0){
        V-Need ((&$countKind $final)-eq0 -and (&$countKind 'CFAPI_WB_METADATA_PASS')-le1) 'CI_META_HOLD_STATE'
        if($kinds[-1]-ceq$unexpected){
            V-Need ((&$countKind $unexpected)-eq1 -and (&$countKind $hold)-eq0 -and
                (&$countKind 'CFAPI_WB_METADATA_HOLD')-eq0 -and (&$countKind 'CFAPI_WB_RETENTION')-eq0) 'CI_META_HOLD_ROSTER'
            return [pscustomobject]@{positive=$false;publicLine='FLITZ_WRITEBACK_METADATA_NATIVE_HOLD phase=UNEXPECTED known_cleanup=0 successor=NO'}
        }
        V-Need ($kinds.Count-ge3 -and $kinds[$kinds.Count-3]-ceq$hold -and
            $kinds[$kinds.Count-2]-ceq'CFAPI_WB_METADATA_HOLD' -and $kinds[-1]-ceq'CFAPI_WB_RETENTION' -and
            (&$countKind $hold)-eq1 -and (&$countKind 'CFAPI_WB_METADATA_HOLD')-eq1 -and
            (&$countKind 'CFAPI_WB_RETENTION')-eq1 -and (&$countKind $unexpected)-eq0) 'CI_META_HOLD_ROSTER'
        $hm=[regex]::Match($matchesByKind[$hold][0].Value,
            '\AFLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD phase=([A-Z0-9_]{1,48}) code=(0x[0-9a-f]{8}) ')
        V-Need $hm.Success 'CI_META_HOLD_PHASE'
        $phase='ORIGINAL_OR_OTHER'
        $allowed=@('META_AUTH_ALIAS','META_AUTH_CANONICAL','META_AUTH_G0','META_AUTH_KEY','META_AUTH_NUMBERS','META_AUTH_ROOT','META_AUTH_SESSION','META_CHECK_ORDER','META_CHILD_ANCESTRY','META_CHILD_CALLBACK','META_CHILD_CLOSE_UNKNOWN','META_CHILD_CREATED','META_CHILD_DEADLINE','META_CHILD_DIRTY','META_CHILD_DIR_IDS','META_CHILD_EXIT','META_CHILD_NOT_SUCCESS','META_CHILD_OPEN_UNKNOWN','META_CHILD_SET_ONCE','META_CHILD_TIMES','META_CHILD_WAIT_UNKNOWN','META_COMMAND_EXTENT','META_CREATE_CHILD','META_HOSTED_SCOPE','META_IMAGE_ALIAS','META_IMAGE_EXTENT','META_IMAGE_HELD','META_IMAGE_NAMED','META_IMAGE_SCOPE','META_IMAGE_VOLUME','META_KAT_ADMISSION','META_KAT_COUNT','META_KAT_WIRE','META_MODULE_EXTENT','META_PARENT_ALIVE','META_PARENT_ELEVATION','META_PARENT_ELEVATION_VALUE','META_PARENT_IMAGE','META_PARENT_IMAGE_ID','META_PARENT_LEVEL','META_PARENT_LEVEL_EXTENT','META_PARENT_LEVEL_PTR','META_PARENT_LEVEL_VALUE','META_PARENT_OPEN','META_PARENT_PHASE','META_PARENT_ROUNDTRIP','META_PARENT_SELF','META_PARENT_STAT','META_PARENT_STAT_EXTENT','META_PARENT_TOKEN','META_PARENT_TYPE','META_PARENT_TYPE_VALUE','META_PARENT_USER','META_PARENT_USER_EXTENT','META_PARENT_USER_ID','META_PARENT_USER_PTR','META_PID','META_POSITIVE','META_PROCESS_BIRTH','META_PROCESS_TIME','META_SELF_STAT','META_SELF_TOKEN','META_SNAPSHOT_ID','META_TEXT_CHAR','META_TEXT_EXTENT','META_TEXT_MAGIC','META_TIME_POSITIVE','META_WIRE_BOUND','META_WIRE_EXTENT','WB_META_AFTER_CHILD','WB_META_CAPTURE_REPEAT','WB_META_FINAL_GATE','WB_META_FINAL_VIEW','WB_META_POST_DEHYDRATE','WB_META_POST_UPDATE','WB_META_POST_UPDATE_REPEAT','WB_META_PRE_DEHYDRATE','WB_META_PRE_UNREGISTER','WB_META_PRE_UPDATE','WB_META_PRE_VAULT','WB_META_RECLAIM_ADMIT','WB_META_RECLAIM_REPEAT','WB_META_REHYDRATED','WB_META_SURVIVOR_OPEN','WB_META_SURVIVOR_REPEAT','WB_META_UNREGISTER_GATE')
        if($hm.Groups[1].Value-cin$allowed){$phase=$hm.Groups[1].Value}
        $meta=$matchesByKind['CFAPI_WB_METADATA_HOLD'][0]
        $flags=@(1..7 | ForEach-Object {[int]$meta.Groups[$_].Value})
        $attempt=$flags[0];$created=$flags[1];$natural=$flags[2];$owners=$flags[3];$image=$flags[4];$childClass=$flags[5];$success=$flags[6]
        $repeats=[int]$meta.Groups[8].Value
        V-Need ($created-le$attempt -and $natural-le$created -and $owners-le$natural -and $image-le$owners -and
            ($childClass-eq0 -or $natural-eq1) -and ($success-eq0 -or ($image-eq1 -and $childClass-eq1)) -and
            ($repeats-eq0 -or $success-eq1)) 'CI_META_HOLD_FLAGS'
        $ret=$matchesByKind['CFAPI_WB_RETENTION'][0];$retflags=@(1..6 | ForEach-Object {[int]$ret.Groups[$_].Value})
        for($i=1;$i-lt6;$i++){V-Need ($retflags[$i]-le$retflags[$i-1]) 'CI_META_RETENTION_FLAGS'}
        return [pscustomobject]@{positive=$false;publicLine=("FLITZ_WRITEBACK_METADATA_NATIVE_HOLD phase={0} code={1} child_class={2} known_natural={3} process_owners_close={4} image_close={5} chosen_repeats={6} dirty_may_exist={7} durable_both={8} update_may_have_occurred={9} reclaim_may_have_occurred={10} no_retry=1 no_delete=1 successor=NO" -f
            $phase,$hm.Groups[2].Value,$childClass,$natural,$owners,$image,$repeats,$retflags[0],$retflags[1],$retflags[2],$retflags[5])}
    }
    V-Need (($kinds[-1]-ceq$final) -and (&$countKind $final)-eq1 -and
        (&$countKind $hold)-eq0 -and (&$countKind $unexpected)-eq0 -and
        (&$countKind 'CFAPI_WB_METADATA_HOLD')-eq0 -and (&$countKind 'CFAPI_WB_RETENTION')-eq0) 'CI_META_PASS_ROSTER'
    # For success the exact source order includes one ACL observation when the
    # newly created placeholder already belongs to the user, or the three
    # verified observations around the original default-owner-only repair.
    $repair=(&$countKind 'CFAPI_OWNER_REPAIR')
    V-Need ($repair-in@(0,1)) 'CI_META_ACL_REPAIR'
    $aclGroups=1+2*$repair
    V-Need ((&$countKind 'CFAPI_ACL_INITIAL')-eq$aclGroups -and
        (&$countKind 'CFAPI_ACL_ACE')-eq(2*$aclGroups)) 'CI_META_ACL_COUNTS'
    $ace=$matchesByKind['CFAPI_ACL_ACE'];$acl=$matchesByKind['CFAPI_ACL_INITIAL']
    $initialOwner=$null;$initialProtected=$null
    for($i=0;$i-lt$aclGroups;$i++){
        $x=$acl[$i]
        V-Need ($x.Groups[1].Value-ceq'1' -and $x.Groups[5].Value-ceq'TWO' -and
            $x.Groups[6].Value-ceq'1') 'CI_META_ACL_SHAPE'
        for($j=0;$j-lt2;$j++){
            $y=$ace[2*$i+$j]
            V-Need ($y.Groups[1].Value-ceq[string]$j -and $y.Groups[2].Value-ceq'ALLOW' -and
                $y.Groups[3].Value-ceq'INHERITED_ONLY' -and $y.Groups[4].Value-ceq'FILE_ALL' -and
                $y.Groups[5].Value-cin@('USER','SYSTEM')) 'CI_META_ACL_ACE'
            if($i-ne0){V-Need ($y.Value-ceq$ace[$j].Value) 'CI_META_ACL_DACL_REPEAT'}
        }
        V-Need ($ace[2*$i].Groups[5].Value-cne$ace[2*$i+1].Groups[5].Value) 'CI_META_ACL_SIDS'
        if($i-eq0){$initialOwner=$x.Groups[2].Value;$initialProtected=$x.Groups[4].Value}
        V-Need ($x.Groups[4].Value-ceq$initialProtected) 'CI_META_ACL_CONTROL_REPEAT'
        if($repair-eq1 -and $i-lt2){
            V-Need ($initialOwner-cin@('ADMINISTRATORS','SYSTEM','TOKEN_DEFAULT_OTHER') -and
                $x.Groups[2].Value-ceq$initialOwner -and $x.Groups[3].Value-ceq'1') 'CI_META_ACL_DEFAULT_OWNER'
        }else{V-Need ($x.Groups[2].Value-ceq'USER') 'CI_META_ACL_USER_OWNER'}
    }
    V-Need ((&$countKind 'CFAPI_RANGE')-eq5 -and (&$countKind 'CFAPI_FULL_READ_DIAG')-eq3 -and
        (&$countKind 'CFAPI_WB_LEASE_LATER')-eq4 -and (&$countKind 'CFAPI_FETCH_DIAG_TOTAL')-eq1) 'CI_META_PASS_COUNTS'
    $pass=$matchesByKind[$final][0];$fetch=[int]$pass.Groups[1].Value;$medium=[int]$pass.Groups[2].Value
    V-Need ((&$countKind 'CFAPI_FETCH_DIAG')-eq$fetch) 'CI_META_FETCH_COUNT'
    $expectedKinds=[Collections.Generic.List[string]]::new()
    foreach($kind in @('CFAPI_TOKEN','CFAPI_PLATFORM','CFAPI_WB_METADATA_KAT','CFAPI_BACKING_SLOTS_READY')){$expectedKinds.Add($kind)}
    for($i=0;$i-lt$aclGroups;$i++){
        $expectedKinds.Add('CFAPI_ACL_ACE');$expectedKinds.Add('CFAPI_ACL_ACE');$expectedKinds.Add('CFAPI_ACL_INITIAL')
    }
    if($repair-eq1){$expectedKinds.Add('CFAPI_OWNER_REPAIR')}
    foreach($kind in @('CFAPI_RANGE','CFAPI_RANGE','CFAPI_FULL_READ_DIAG','CFAPI_RANGE',
        'CFAPI_WB_LEASE_MAP_DIAG','CFAPI_WB_LEASE_EXISTING','CFAPI_WB_METADATA_CHILD',
        'CFAPI_WB_LEASE_LATER','CFAPI_WB_DIRTY','CFAPI_WB_VAULT','CFAPI_WB_LEASE_LATER',
        'CFAPI_WB_LEASE_LATER','CFAPI_WB_LEASE_UPDATE','CFAPI_WB_LEASE_LATER','CFAPI_RANGE',
        'CFAPI_FULL_READ_DIAG','CFAPI_RANGE','CFAPI_FULL_READ_DIAG','CFAPI_WB_SLOT_RETIRE',
        'CFAPI_WB_POST_VAULT','CFAPI_WB_METADATA_PASS')){$expectedKinds.Add($kind)}
    for($i=0;$i-lt$fetch;$i++){$expectedKinds.Add('CFAPI_FETCH_DIAG')}
    $expectedKinds.Add('CFAPI_FETCH_DIAG_TOTAL');$expectedKinds.Add($final)
    V-Need ($kinds.Count-eq$expectedKinds.Count -and
        [string]::Join('|',$kinds.ToArray())-ceq[string]::Join('|',$expectedKinds.ToArray())) 'CI_META_PASS_ORDER'
    $later=$matchesByKind['CFAPI_WB_LEASE_LATER']
    $stages=@('pre_vault','pre_update','post_update','pre_reclaim')
    for($i=0;$i-lt4;$i++){
        V-Need ($later[$i].Value-ceq('CFAPI_WB_LEASE_LATER stage='+$stages[$i]+' denied_read=1 denied_write=1 denied_delete=1 same_held_id_acl=1')) 'CI_META_LATER_STAGE'
    }
    $rangeRows=$matchesByKind['CFAPI_RANGE'];$rangeStages=@('initial','partial','hydrated','reclaimed','rehydrated')
    $partialDisk=0L
    for($i=0;$i-lt5;$i++){
        $x=$rangeRows[$i]
        $disk=[long]$x.Groups[2].Value;$rangeBytes=[long]$x.Groups[3].Value
        $ranges=[long]$x.Groups[4].Value;$allocation=[long]$x.Groups[5].Value;$cover=[long]$x.Groups[6].Value
        V-Need ($x.Groups[1].Value-ceq$rangeStages[$i] -and $disk-ge0 -and $disk-le65536 -and
            $rangeBytes-eq$disk -and $ranges-ge0 -and $ranges-le32 -and $allocation-ge0 -and
            $cover-ge0 -and $cover-le4096 -and $cover-le$disk) 'CI_META_RANGE_GEOMETRY'
        if($i-in@(0,3)){V-Need ($disk-eq0 -and $ranges-eq0 -and $cover-eq0) 'CI_META_RANGE_EMPTY'}
        elseif($i-eq1){
            V-Need ($disk-ge4096 -and $ranges-ge1 -and $cover-eq4096) 'CI_META_RANGE_PARTIAL'
            $partialDisk=$disk
        }else{V-Need ($disk-eq65536 -and $ranges-ge1 -and $cover-eq4096) 'CI_META_RANGE_FULL'}
    }
    $full=$matchesByKind['CFAPI_FULL_READ_DIAG']
    $fullPhase=@(2,3,0);$fullGeneration=@(0,1,1)
    for($i=0;$i-lt3;$i++){
        V-Need ($full[$i].Value-ceq("CFAPI_FULL_READ_DIAG phase={0} generation={1} first_ok=1 first_bytes=65536 first_error=0x00000000 eof_attempt=1 eof_ok=1 eof_bytes=0 eof_error=0x00000000 exact_plain=1" -f
            $fullPhase[$i],$fullGeneration[$i])) 'CI_META_FULL_READ'
    }
    $fetchRows=$matchesByKind['CFAPI_FETCH_DIAG'];$phaseCounts=[int[]]::new(4);$lastPhase=0
    for($i=0;$i-lt$fetch;$i++){
        $m=[regex]::Match($fetchRows[$i].Value,
            '\ACFAPI_FETCH_DIAG ordinal=([0-7]) entered=1 done=1 phase=([123]) generation=([01]) active_class=[0-7] owns=1 bounded=1 off=([0-9]{1,5}) len=([0-9]{1,5}) reason=ACCEPTED data_attempt=1 data_hr=0x00000000 negative_attempt=0 negative_hr=0x00000000\z')
        V-Need $m.Success 'CI_META_FETCH_ACCEPTED'
        $phase=[int]$m.Groups[2].Value;$g=[int]$m.Groups[3].Value
        $off=[int]$m.Groups[4].Value;$len=[int]$m.Groups[5].Value
        V-Need ([int]$m.Groups[1].Value-eq$i -and $phase-ge$lastPhase -and $g-eq[int]($phase-eq3) -and
            $off-ge0 -and $off-lt65536 -and $len-gt0 -and $len-le(65536-$off) -and
            ($off%4096)-eq0 -and ($len%4096)-eq0) 'CI_META_FETCH_GEOMETRY'
        $phaseCounts[$phase]++;$lastPhase=$phase
    }
    V-Need ($phaseCounts[1]-ge1 -and $phaseCounts[3]-ge1 -and
        (($partialDisk-lt65536 -and $phaseCounts[2]-ge1)-or($partialDisk-eq65536 -and $phaseCounts[2]-eq0))) 'CI_META_FETCH_PHASES'
    $map=$matchesByKind['CFAPI_WB_LEASE_MAP_DIAG'][0]
    $beforeDirtyCalls=$phaseCounts[1]+$phaseCounts[2]
    V-Need ($map.Value-ceq("CFAPI_WB_LEASE_MAP_DIAG same_physical=1 same_cf_file=1 same_cf_root=1 before_disk=65536 after_disk=65536 before_allocation=65536 after_allocation=65536 before_modified=4096 after_modified=65536 before_ranges=1 after_ranges=1 before_cover=4096 after_cover=4096 calls_before={0} calls_now={0} active=0 no_map_access=1" -f
        $beforeDirtyCalls)) 'CI_META_MAP_RELATION'
    $total=$matchesByKind['CFAPI_FETCH_DIAG_TOTAL'][0]
    V-Need ([long]$total.Groups[1].Value-eq$fetch -and [int]$total.Groups[2].Value-eq$fetch -and
        [int]$total.Groups[3].Value-eq0 -and [int]$total.Groups[4].Value-eq0) 'CI_META_FETCH_TOTAL'
    $token=$matchesByKind['CFAPI_TOKEN'][0];$elev=[int]$token.Groups[2].Value;$integrity=[uint64]$token.Groups[3].Value
    $expectedMedium=[int]($elev-eq0 -and $integrity-ge8192 -and $integrity-lt12288)
    V-Need ($integrity-le4294967295L -and [int]$token.Groups[4].Value-eq$expectedMedium -and $medium-eq$expectedMedium) 'CI_META_TOKEN_RELATION'
    $sameUsn=[int]$matchesByKind['CFAPI_WB_METADATA_CHILD'][0].Groups[1].Value
    return [pscustomobject]@{positive=$true;publicLine=("FLITZ_WRITEBACK_METADATA_NATIVE_PASS exact_creation_lastwrite=1 child_natural0=1 child_owner_close=1 chosen_repeats=15 data_lease=1 null_compare=1 usn_same_diagnostic={0} durable_payload_both=1 durable_timestamp_authority=0 no_metadata_cas=1 no_metadata_exclusion=1 rehydrate=1 survivor=1 fetch={1} medium_non_elevated={2} distinct_volume=0 store=0 no_retry=1" -f $sameUsn,$fetch,$medium)}
}
# Authored synthetic receipt controls, not new native evidence. The old
# R3 finite row vocabulary is combined with the new source's exact metadata
# rows, then mutated. No raw captured stream or authority is emitted.
function CI-MetadataKatReplace([string]$body,[string]$old,[string]$next){
    V-Need ($old.Length-gt0) 'CI_META_KAT_REPLACE'
    $at=$body.IndexOf($old,[StringComparison]::Ordinal)
    V-Need ($at-ge0) 'CI_META_KAT_REPLACE'
    V-Need ($body.IndexOf($old,$at+1,[StringComparison]::Ordinal)-lt0) 'CI_META_KAT_REPLACE'
    return ($body.Substring(0,$at)+$next+$body.Substring($at+$old.Length))
}
function CI-MetadataKatRun([string]$body,[int]$code){
    return [pscustomobject]@{code=$code;outBytes=[int]$body.Length;errBytes=0;stdout=$body;stderr='';
        naturalKnown=$true;dualEof=$true;stdoutReaderClosed=$true;stderrReaderClosed=$true;
        processClosed=$true;knownClose=$true}
}
function CI-MetadataKatRefusal($run,[string]$reason){
    $refused=$false
    try{$null=CI-MetadataReceipt $run}catch{$refused=($_.Exception.Message-ceq$reason)}
    V-Need $refused 'CI_META_KAT_REFUSAL'
}
function CI-MetadataReceiptKat{
    V-Need ($script:hostMode-ceq'WRITEBACK_METADATA' -and
        $script:sourceCustodyMode-ceq'WRITEBACK_METADATA') 'CI_META_KAT_SCOPE'
    $lf=[string][char]10;$crlf=[string][char]13+$lf
    $sample=@'
CFAPI_TOKEN type=1 elevated=1 integrity_rid=12288 medium_non_elevated=0
CFAPI_PLATFORM build=26100 revision=33828 integration=1552
CFAPI_WB_METADATA_KAT wire=248 text=496 exact=1 refused=24 authentication=0
CFAPI_BACKING_SLOTS_READY holders=8 same_file_id=1 separate_positions=1 cold_hash_each=1 read_share_only=1 encoded=200 logical=65536 backing_allocation=200
CFAPI_ACL_ACE ordinal=0 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=USER
CFAPI_ACL_ACE ordinal=1 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=SYSTEM
CFAPI_ACL_INITIAL shape=1 owner=ADMINISTRATORS owner_is_token_default=1 dacl_protected=0 ace_count_class=TWO exact_two_acl=1
CFAPI_ACL_ACE ordinal=0 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=USER
CFAPI_ACL_ACE ordinal=1 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=SYSTEM
CFAPI_ACL_INITIAL shape=1 owner=ADMINISTRATORS owner_is_token_default=1 dacl_protected=0 ace_count_class=TWO exact_two_acl=1
CFAPI_ACL_ACE ordinal=0 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=USER
CFAPI_ACL_ACE ordinal=1 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=SYSTEM
CFAPI_ACL_INITIAL shape=1 owner=USER owner_is_token_default=0 dacl_protected=0 ace_count_class=TWO exact_two_acl=1
CFAPI_OWNER_REPAIR original_default_only=1 exact_dacl_unchanged=1 known_close=1
CFAPI_RANGE stage=initial ondisk=0 range_bytes=0 ranges=0 allocation=0 probe_coverage=0 modified=0
CFAPI_RANGE stage=partial ondisk=4096 range_bytes=4096 ranges=1 allocation=65536 probe_coverage=4096 modified=0
CFAPI_FULL_READ_DIAG phase=2 generation=0 first_ok=1 first_bytes=65536 first_error=0x00000000 eof_attempt=1 eof_ok=1 eof_bytes=0 eof_error=0x00000000 exact_plain=1
CFAPI_RANGE stage=hydrated ondisk=65536 range_bytes=65536 ranges=1 allocation=65536 probe_coverage=4096 modified=0
CFAPI_WB_LEASE_MAP_DIAG same_physical=1 same_cf_file=1 same_cf_root=1 before_disk=65536 after_disk=65536 before_allocation=65536 after_allocation=65536 before_modified=4096 after_modified=65536 before_ranges=1 after_ranges=1 before_cover=4096 after_cover=4096 calls_before=3 calls_now=3 active=0 no_map_access=1
CFAPI_WB_LEASE_EXISTING handles_read_write_delete=3 denied_exclusive=3 known_handle_close=3 writable_view_only=1 denied_mapping_exclusive=1 known_unmap=1 no_map_access=1 mapped_dirty_full=1
CFAPI_WB_METADATA_CHILD attempted=1 natural0=1 process_thread_closed=1 image_closed=1 attribute_only=1 exact_creation_lastwrite=1 before_capture_usn=1 usn_same_diagnostic=1 metadata_exclusion_claim=0
CFAPI_WB_LEASE_LATER stage=pre_vault denied_read=1 denied_write=1 denied_delete=1 same_held_id_acl=1
CFAPI_WB_DIRTY edit_bytes=4096 modified=65536 modified_cover=4096 ranges=1 cache=65536 writer_close=1 same_file=1 exact_g1=1 usn_nonzero=1 usn_repeat=1 mapped_dirty_full=1 known_unmap=1
CFAPI_WB_VAULT g0_payload=200 g0_manifest=176 g1_payload=200 g1_manifest=232 both_create_new_flush_known_close_cold=1 old_retained=1 g1_read_slots=8
CFAPI_WB_LEASE_LATER stage=pre_update denied_read=1 denied_write=1 denied_delete=1 same_held_id_acl=1
CFAPI_WB_LEASE_LATER stage=post_update denied_read=1 denied_write=1 denied_delete=1 same_held_id_acl=1
CFAPI_WB_LEASE_UPDATE continuous_share_none=1 null_comparator=1 usn_compare=0 observed_pre_post_nonzero_repeat=1 identity_g1=1 mark_in_sync=1 modified_zero=1 full_g1=1 no_dehydrate=1 known_capture_close=1
CFAPI_WB_LEASE_LATER stage=pre_reclaim denied_read=1 denied_write=1 denied_delete=1 same_held_id_acl=1
CFAPI_RANGE stage=reclaimed ondisk=0 range_bytes=0 ranges=0 allocation=0 probe_coverage=0 modified=0
CFAPI_FULL_READ_DIAG phase=3 generation=1 first_ok=1 first_bytes=65536 first_error=0x00000000 eof_attempt=1 eof_ok=1 eof_bytes=0 eof_error=0x00000000 exact_plain=1
CFAPI_RANGE stage=rehydrated ondisk=65536 range_bytes=65536 ranges=1 allocation=65536 probe_coverage=4096 modified=0
CFAPI_FULL_READ_DIAG phase=0 generation=1 first_ok=1 first_bytes=65536 first_error=0x00000000 eof_attempt=1 eof_ok=1 eof_bytes=0 eof_error=0x00000000 exact_plain=1
CFAPI_WB_SLOT_RETIRE g0=8 g1=8 cold_repeat_each=1 known_close_each=1 after_disconnect=1 active=0
CFAPI_WB_POST_VAULT g0_payload=1 g0_manifest=1 g1_payload=1 g1_manifest=1 exact_independent_cold_close_each=1 survivor_same_id_owner_g1_close=1
CFAPI_WB_METADATA_PASS child_process=1 exact_creation_lastwrite=1 checks=15 continuous_capture_data_exclusion=1 null_metadata_update=1 durable_payload_both=1 durable_timestamp_authority=0 no_metadata_cas=1 no_metadata_exclusion=1
CFAPI_FETCH_DIAG ordinal=0 entered=1 done=1 phase=1 generation=0 active_class=0 owns=1 bounded=1 off=8192 len=4096 reason=ACCEPTED data_attempt=1 data_hr=0x00000000 negative_attempt=0 negative_hr=0x00000000
CFAPI_FETCH_DIAG ordinal=1 entered=1 done=1 phase=2 generation=0 active_class=0 owns=1 bounded=1 off=0 len=8192 reason=ACCEPTED data_attempt=1 data_hr=0x00000000 negative_attempt=0 negative_hr=0x00000000
CFAPI_FETCH_DIAG ordinal=2 entered=1 done=1 phase=2 generation=0 active_class=1 owns=1 bounded=1 off=12288 len=53248 reason=ACCEPTED data_attempt=1 data_hr=0x00000000 negative_attempt=0 negative_hr=0x00000000
CFAPI_FETCH_DIAG ordinal=3 entered=1 done=1 phase=3 generation=1 active_class=0 owns=1 bounded=1 off=0 len=65536 reason=ACCEPTED data_attempt=1 data_hr=0x00000000 negative_attempt=0 negative_hr=0x00000000
CFAPI_FETCH_DIAG_TOTAL observed=4 slots=4 overflow=0 active_now=0
FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA PASS logical=65536 encoded_each=200 g0_sha=91421ddc434954065ee25c14556ee6e12b2f179d641f4c09b6249886939db353 g1_sha=f3fb79af731492f8bef10f46697934e894f1a4af2396a906f86516dd31661db4 g0_packed_sha=0383fdf28153aa213ccc37ee5f0b1d8c528f9f53de5e8eba0a1e921a055b0497 g1_packed_sha=dcb868d8e5db919d1b67e491bd3b11349273d7c9eddab293099eef255d0a2de9 fetch_calls=4 transfer_success=4 cancelled=0 dirty_capture=1 durable_both=1 nonzero_usn_compare=0 lease_data_exclusion=1 preexisting_denials=4 later_denials=12 clean_identity_g1=1 reclaim_clean=1 rehydrate_g1=1 unregistered=1 survivor=1 post_vault=1 local_ntfs=1 same_volume=1 distinct_volume=0 network_provider=0 custom_driver=0 physical_cold=0 medium_non_elevated=0 store_eligible=0
'@
    $sample+=$lf
    $noRepair=CI-MetadataKatReplace $sample ('CFAPI_ACL_ACE ordinal=0 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=USER'+$lf+'CFAPI_ACL_ACE ordinal=1 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=SYSTEM'+$lf+'CFAPI_ACL_INITIAL shape=1 owner=ADMINISTRATORS owner_is_token_default=1 dacl_protected=0 ace_count_class=TWO exact_two_acl=1'+$lf+'CFAPI_ACL_ACE ordinal=0 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=USER'+$lf+'CFAPI_ACL_ACE ordinal=1 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=SYSTEM'+$lf+'CFAPI_ACL_INITIAL shape=1 owner=ADMINISTRATORS owner_is_token_default=1 dacl_protected=0 ace_count_class=TWO exact_two_acl=1'+$lf) ''
    $noRepair=CI-MetadataKatReplace $noRepair ('CFAPI_OWNER_REPAIR original_default_only=1 exact_dacl_unchanged=1 known_close=1'+$lf) ''
    $noPhase2=$sample
    $noPhase2=CI-MetadataKatReplace $noPhase2 ('CFAPI_FETCH_DIAG ordinal=1 entered=1 done=1 phase=2 generation=0 active_class=0 owns=1 bounded=1 off=0 len=8192 reason=ACCEPTED data_attempt=1 data_hr=0x00000000 negative_attempt=0 negative_hr=0x00000000'+$lf) ''
    $noPhase2=CI-MetadataKatReplace $noPhase2 ('CFAPI_FETCH_DIAG ordinal=2 entered=1 done=1 phase=2 generation=0 active_class=1 owns=1 bounded=1 off=12288 len=53248 reason=ACCEPTED data_attempt=1 data_hr=0x00000000 negative_attempt=0 negative_hr=0x00000000'+$lf) ''
    $noPhase2=CI-MetadataKatReplace $noPhase2 'CFAPI_FETCH_DIAG ordinal=3 ' 'CFAPI_FETCH_DIAG ordinal=1 '
    $noPhase2=CI-MetadataKatReplace $noPhase2 'stage=partial ondisk=4096 range_bytes=4096' 'stage=partial ondisk=65536 range_bytes=65536'
    $noPhase2=CI-MetadataKatReplace $noPhase2 'calls_before=3 calls_now=3' 'calls_before=1 calls_now=1'
    $noPhase2=CI-MetadataKatReplace $noPhase2 'CFAPI_FETCH_DIAG_TOTAL observed=4 slots=4' 'CFAPI_FETCH_DIAG_TOTAL observed=2 slots=2'
    $noPhase2=CI-MetadataKatReplace $noPhase2 'fetch_calls=4 transfer_success=4' 'fetch_calls=2 transfer_success=2'
    # Separate hypothetical already-retired child-denial receipt.
    $boundary=$sample.IndexOf('CFAPI_WB_METADATA_CHILD ',[StringComparison]::Ordinal)
    V-Need ($boundary-gt0) 'CI_META_KAT_HOLD'
    $hold=$sample.Substring(0,$boundary)+('CFAPI_FETCH_DIAG ordinal=0 entered=1 done=1 phase=1 generation=0 active_class=0 owns=1 bounded=1 off=8192 len=4096 reason=ACCEPTED data_attempt=1 data_hr=0x00000000 negative_attempt=0 negative_hr=0x00000000'+$lf+'CFAPI_FETCH_DIAG ordinal=1 entered=1 done=1 phase=2 generation=0 active_class=0 owns=1 bounded=1 off=0 len=8192 reason=ACCEPTED data_attempt=1 data_hr=0x00000000 negative_attempt=0 negative_hr=0x00000000'+$lf+'CFAPI_FETCH_DIAG ordinal=2 entered=1 done=1 phase=2 generation=0 active_class=1 owns=1 bounded=1 off=12288 len=53248 reason=ACCEPTED data_attempt=1 data_hr=0x00000000 negative_attempt=0 negative_hr=0x00000000'+$lf+'CFAPI_FETCH_DIAG_TOTAL observed=3 slots=3 overflow=0 active_now=0'+$lf+'FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD phase=META_CHILD_NOT_SUCCESS code=0x0000004d registered=1 connected=1 unregistered=0 fetch_calls=3 transfer_success=3 cancelled=0 callback_hr=0x00000000 retention=process_exit_no_cleanup_claim'+$lf+'CFAPI_WB_METADATA_HOLD attempted=1 child_created=1 known_natural=1 known_process_owners_close=1 known_image_close=1 child_class=2 child_success_receipt=0 chosen_repeats=0 metadata_exclusion_claim=0 durable_timestamp_authority=0 no_retry=1'+$lf+'CFAPI_WB_RETENTION dirty_write_may_have_occurred=1 vault_committed=0 identity_update_may_have_occurred=0 identity_switched=0 clean_confirmed=0 reclaim_may_have_occurred=0 no_delete_requested=1 no_retry=1'+$lf)
    $unexpected=('CFAPI_FETCH_DIAG_TOTAL observed=0 slots=0 overflow=0 active_now=0'+$lf+'FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD phase=UNEXPECTED known_cleanup=0'+$lf)
    $bases=@{sample=$sample;noRepair=$noRepair;noPhase2=$noPhase2;hold=$hold;unexpected=$unexpected}
    $passed=0;$finite=0;$refusals=0
    foreach($key in @('sample','noRepair','noPhase2','hold','unexpected')){
        $code=if($key-cin@('hold','unexpected')){78}else{0}
        foreach($body in @($bases[$key],$bases[$key].Replace($lf,$crlf))){
            $test=CI-MetadataReceipt (CI-MetadataKatRun $body $code)
            V-Need ($test-is[pscustomobject] -and $test.positive-is[bool] -and
                $test.publicLine-is[string] -and $test.positive-eq($code-eq0)) 'CI_META_KAT_RESULT'
            if($code-eq0){
                V-Need ($test.publicLine.StartsWith('FLITZ_WRITEBACK_METADATA_NATIVE_PASS ',[StringComparison]::Ordinal)) 'CI_META_KAT_RESULT'
                $passed++
            }else{
                V-Need ($test.publicLine.StartsWith('FLITZ_WRITEBACK_METADATA_NATIVE_HOLD ',[StringComparison]::Ordinal) -and
                    $test.publicLine.EndsWith('successor=NO',[StringComparison]::Ordinal)) 'CI_META_KAT_RESULT'
                $finite++
            }
        }
    }
    # Each mutation has one exact predicate, not an arbitrary catch-all.
    # missing-final-lf
    $changed=CI-MetadataKatReplace ($bases['sample']) ('FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA PASS logical=65536 encoded_each=200 g0_sha=91421ddc434954065ee25c14556ee6e12b2f179d641f4c09b6249886939db353 g1_sha=f3fb79af731492f8bef10f46697934e894f1a4af2396a906f86516dd31661db4 g0_packed_sha=0383fdf28153aa213ccc37ee5f0b1d8c528f9f53de5e8eba0a1e921a055b0497 g1_packed_sha=dcb868d8e5db919d1b67e491bd3b11349273d7c9eddab293099eef255d0a2de9 fetch_calls=4 transfer_success=4 cancelled=0 dirty_capture=1 durable_both=1 nonzero_usn_compare=0 lease_data_exclusion=1 preexisting_denials=4 later_denials=12 clean_identity_g1=1 reclaim_clean=1 rehydrate_g1=1 unregistered=1 survivor=1 post_vault=1 local_ntfs=1 same_volume=1 distinct_volume=0 network_provider=0 custom_driver=0 physical_cold=0 medium_non_elevated=0 store_eligible=0'+$lf) 'FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA PASS logical=65536 encoded_each=200 g0_sha=91421ddc434954065ee25c14556ee6e12b2f179d641f4c09b6249886939db353 g1_sha=f3fb79af731492f8bef10f46697934e894f1a4af2396a906f86516dd31661db4 g0_packed_sha=0383fdf28153aa213ccc37ee5f0b1d8c528f9f53de5e8eba0a1e921a055b0497 g1_packed_sha=dcb868d8e5db919d1b67e491bd3b11349273d7c9eddab293099eef255d0a2de9 fetch_calls=4 transfer_success=4 cancelled=0 dirty_capture=1 durable_both=1 nonzero_usn_compare=0 lease_data_exclusion=1 preexisting_denials=4 later_denials=12 clean_identity_g1=1 reclaim_clean=1 rehydrate_g1=1 unregistered=1 survivor=1 post_vault=1 local_ntfs=1 same_volume=1 distinct_volume=0 network_provider=0 custom_driver=0 physical_cold=0 medium_non_elevated=0 store_eligible=0'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_FINAL_LF';$refusals++
    # mixed-line-style
    $changed=CI-MetadataKatReplace ($bases['sample']) ('CFAPI_TOKEN type=1 elevated=1 integrity_rid=12288 medium_non_elevated=0'+$lf) ('CFAPI_TOKEN type=1 elevated=1 integrity_rid=12288 medium_non_elevated=0'+$crlf)
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_LINE_STYLE';$refusals++
    # unknown-row
    $changed=CI-MetadataKatReplace ($bases['sample']) ('CFAPI_PLATFORM build=26100 revision=33828 integration=1552'+$lf) ('CFAPI_PLATFORM build=26100 revision=33828 integration=1552'+$lf+'CFAPI_UNKNOWN token=1'+$lf)
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_ROW';$refusals++
    # trailing-space
    $changed=CI-MetadataKatReplace ($bases['sample']) ('CFAPI_PLATFORM build=26100 revision=33828 integration=1552'+$lf) ('CFAPI_PLATFORM build=26100 revision=33828 integration=1552 '+$lf)
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_ROW';$refusals++
    # duplicate-tag
    $changed=CI-MetadataKatReplace ($bases['sample']) ('CFAPI_WB_METADATA_KAT wire=248 text=496 exact=1 refused=24 authentication=0'+$lf) ('CFAPI_WB_METADATA_KAT wire=248 text=496 exact=1 refused=24 authentication=0'+$lf+'CFAPI_WB_METADATA_KAT wire=248 text=496 exact=1 refused=24 authentication=0'+$lf)
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_PASS_ORDER';$refusals++
    # bad-acl-repair
    $changed=CI-MetadataKatReplace ($bases['sample']) ('CFAPI_OWNER_REPAIR original_default_only=1 exact_dacl_unchanged=1 known_close=1'+$lf) ''
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_ACL_COUNTS';$refusals++
    # no-repair-user-shape
    $changed=CI-MetadataKatReplace ($bases['noRepair']) 'owner=USER owner_is_token_default=0 dacl_protected=0 ace_count_class=TWO exact_two_acl=1' 'owner=OTHER owner_is_token_default=0 dacl_protected=0 ace_count_class=TWO exact_two_acl=1'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_ACL_USER_OWNER';$refusals++
    # acl-sid-duplicate
    $changed=CI-MetadataKatReplace ($bases['noRepair']) 'ordinal=1 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=SYSTEM' 'ordinal=1 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=USER'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_ACL_SIDS';$refusals++
    # acl-flags
    $changed=CI-MetadataKatReplace ($bases['noRepair']) 'ordinal=0 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=USER' 'ordinal=0 type=ALLOW flags=NONE mask=FILE_ALL sid=USER'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_ACL_ACE';$refusals++
    # acl-repair-protection
    $changed=CI-MetadataKatReplace ($bases['sample']) 'owner=USER owner_is_token_default=0 dacl_protected=0 ace_count_class=TWO exact_two_acl=1' 'owner=USER owner_is_token_default=0 dacl_protected=1 ace_count_class=TWO exact_two_acl=1'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_ACL_CONTROL_REPEAT';$refusals++
    # acl-ordinal
    $changed=CI-MetadataKatReplace ($bases['noRepair']) 'ordinal=0 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=USER' 'ordinal=1 type=ALLOW flags=INHERITED_ONLY mask=FILE_ALL sid=USER'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_ACL_ACE';$refusals++
    # wrong-contention-stage
    $changed=CI-MetadataKatReplace ($bases['sample']) 'CFAPI_WB_LEASE_LATER stage=pre_update ' 'CFAPI_WB_LEASE_LATER stage=pre_vault '
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_LATER_STAGE';$refusals++
    # range-mismatch
    $changed=CI-MetadataKatReplace ($bases['sample']) 'stage=partial ondisk=4096 range_bytes=4096' 'stage=partial ondisk=4096 range_bytes=4095'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_RANGE_GEOMETRY';$refusals++
    # range-cover
    $changed=CI-MetadataKatReplace ($bases['sample']) 'stage=partial ondisk=4096 range_bytes=4096 ranges=1 allocation=65536 probe_coverage=4096' 'stage=partial ondisk=4096 range_bytes=4096 ranges=1 allocation=65536 probe_coverage=0'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_RANGE_PARTIAL';$refusals++
    # range-empty
    $changed=CI-MetadataKatReplace ($bases['sample']) 'stage=reclaimed ondisk=0 range_bytes=0 ranges=0 allocation=0 probe_coverage=0' 'stage=reclaimed ondisk=4096 range_bytes=4096 ranges=1 allocation=0 probe_coverage=0'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_RANGE_EMPTY';$refusals++
    # full-read-short
    $changed=CI-MetadataKatReplace ($bases['sample']) 'phase=3 generation=1 first_ok=1 first_bytes=65536' 'phase=3 generation=1 first_ok=1 first_bytes=65535'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_FULL_READ';$refusals++
    # fetch-bad-ordinal
    $changed=CI-MetadataKatReplace ($bases['sample']) 'CFAPI_FETCH_DIAG ordinal=2 entered' 'CFAPI_FETCH_DIAG ordinal=1 entered'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_FETCH_GEOMETRY';$refusals++
    # fetch-unaligned
    $changed=CI-MetadataKatReplace ($bases['sample']) 'off=12288 len=53248' 'off=12289 len=53248'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_FETCH_GEOMETRY';$refusals++
    # fetch-overrun
    $changed=CI-MetadataKatReplace ($bases['sample']) 'off=12288 len=53248' 'off=12288 len=57344'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_FETCH_GEOMETRY';$refusals++
    # fetch-error
    $changed=CI-MetadataKatReplace ($bases['sample']) 'off=12288 len=53248 reason=ACCEPTED data_attempt=1 data_hr=0x00000000' 'off=12288 len=53248 reason=ACCEPTED data_attempt=1 data_hr=0x80000001'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_FETCH_ACCEPTED';$refusals++
    # fetch-wrong-generation
    $changed=CI-MetadataKatReplace ($bases['sample']) 'ordinal=3 entered=1 done=1 phase=3 generation=1' 'ordinal=3 entered=1 done=1 phase=3 generation=0'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_FETCH_GEOMETRY';$refusals++
    # missing-phase2
    $changed=CI-MetadataKatReplace ($bases['noPhase2']) 'stage=partial ondisk=65536 range_bytes=65536' 'stage=partial ondisk=4096 range_bytes=4096'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_FETCH_PHASES';$refusals++
    # map-count-drift
    $changed=CI-MetadataKatReplace ($bases['sample']) 'calls_before=3 calls_now=3 active=0' 'calls_before=3 calls_now=4 active=0'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_MAP_RELATION';$refusals++
    # fetch-total-mismatch
    $changed=CI-MetadataKatReplace ($bases['sample']) 'observed=4 slots=4 overflow=0 active_now=0' 'observed=4 slots=3 overflow=0 active_now=0'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_FETCH_TOTAL';$refusals++
    # token-rel
    $changed=CI-MetadataKatReplace ($bases['sample']) 'CFAPI_TOKEN type=1 elevated=1 integrity_rid=12288 medium_non_elevated=0' 'CFAPI_TOKEN type=1 elevated=0 integrity_rid=8192 medium_non_elevated=0'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_TOKEN_RELATION';$refusals++
    # digest-mutation
    $changed=CI-MetadataKatReplace ($bases['sample']) 'g1_sha=f3fb79af731492f8bef10f46697934e894f1a4af2396a906f86516dd31661db4' 'g1_sha=e3fb79af731492f8bef10f46697934e894f1a4af2396a906f86516dd31661db4'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 0) 'CI_META_ROW';$refusals++
    # hold-child-success-lie
    $changed=CI-MetadataKatReplace ($bases['hold']) 'child_class=2 child_success_receipt=0 chosen_repeats=0' 'child_class=2 child_success_receipt=1 chosen_repeats=0'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 78) 'CI_META_HOLD_FLAGS';$refusals++
    # hold-retention-lie
    $changed=CI-MetadataKatReplace ($bases['hold']) 'vault_committed=0 identity_update_may_have_occurred=0' 'vault_committed=0 identity_update_may_have_occurred=1'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 78) 'CI_META_RETENTION_FLAGS';$refusals++
    # hold-after-retention
    $changed=CI-MetadataKatReplace ($bases['hold']) ('CFAPI_WB_RETENTION dirty_write_may_have_occurred=1 vault_committed=0 identity_update_may_have_occurred=0 identity_switched=0 clean_confirmed=0 reclaim_may_have_occurred=0 no_delete_requested=1 no_retry=1'+$lf) ('CFAPI_WB_RETENTION dirty_write_may_have_occurred=1 vault_committed=0 identity_update_may_have_occurred=0 identity_switched=0 clean_confirmed=0 reclaim_may_have_occurred=0 no_delete_requested=1 no_retry=1'+$lf+'CFAPI_FETCH_DIAG_TOTAL observed=0 slots=0 overflow=0 active_now=0'+$lf)
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 78) 'CI_META_HOLD_ROSTER';$refusals++
    # hold-flag-natural
    $changed=CI-MetadataKatReplace ($bases['hold']) 'known_natural=1 known_process_owners_close=1' 'known_natural=0 known_process_owners_close=1'
    CI-MetadataKatRefusal (CI-MetadataKatRun $changed 78) 'CI_META_HOLD_FLAGS';$refusals++
    $badRun=CI-MetadataKatRun $sample 1
    CI-MetadataKatRefusal $badRun 'CI_META_STREAM';$refusals++
    $badRun=CI-MetadataKatRun $sample 0;$badRun.stdoutReaderClosed=$false
    CI-MetadataKatRefusal $badRun 'CI_META_OWNER';$refusals++
    $badRun=CI-MetadataKatRun $sample 0;$badRun.stderr='x';$badRun.errBytes=1
    CI-MetadataKatRefusal $badRun 'CI_META_STREAM';$refusals++
    $badRun=CI-MetadataKatRun $sample 0;$badRun.outBytes--
    CI-MetadataKatRefusal $badRun 'CI_META_STREAM';$refusals++
    V-Need ($passed-eq6 -and $finite-eq4 -and $refusals-eq34) 'CI_META_KAT_COUNTS'
    Write-Host 'FLITZ_WRITEBACK_METADATA_RECEIPT_KAT PASS positive=6 finite_hold=4 refused=34 no_native=1 raw_output=0'
}
function CI-RunMetadata($image,[string]$out,[string]$scratch,[hashtable]$native,$stageChains,$chains){
    V-Need ($script:sourceCustodyMode-ceq'WRITEBACK_METADATA' -and $script:hostMode-ceq'WRITEBACK_METADATA' -and
        $script:ordinal-eq2 -and $script:directCount-eq3 -and $script:held.Count-eq38 -and
        $image.path-ceq[IO.Path]::Combine($out,'cfapi-writeback-metadata.exe')) 'CI_META_NATIVE_SCOPE'
    $script:phase='WRITEBACK_METADATA_NATIVE';$script:ordinal++
    # The only direct outer image argv is empty; its exact C++ source owns the
    # one nested fixed same-image attribute-only child, not this PS runner.
    $run=Invoke-Fixed $image.path ([string[]]@()) $scratch $native 180000
    CI-ReadNative $run 'WRITEBACK_METADATA' 3
    $receipt=CI-MetadataReceipt $run;$run=$null
    V-Need ($receipt-is[pscustomobject] -and $receipt.positive-is[bool] -and
        $receipt.publicLine-is[string]) 'CI_META_RECEIPT'
    Write-Host $receipt.publicLine
    V-Need $receipt.positive 'CI_META_NATIVE_HOLD'
    $receipt=$null
    CI-OutputRoster $out $stageChains;CI-RepeatAll $stageChains $chains
    V-Need ($script:directCount-eq4 -and $script:ordinal-eq3 -and $script:held.Count-eq38) 'CI_META_NATIVE_COMPLETE'
    Write-Host 'FLITZ_WRITEBACK_METADATA_PHASE_COMPLETE source=4 compile=2 link=1 outer_native=1 nested_child=1 exact_owner_retire=1 raw=0 no_retry=1 no_owner_data=1'
}
function CI-BuildAndRun($sources,$stock,[string]$stage,[string]$out,[string]$scratch,
        [string[]]$stockRoots,[string[]]$libraryRoots,[hashtable]$compiler,[hashtable]$native,
        $stageChains,$chains){
    $image=CI-BuildImage $sources $stock $stage $out $scratch $stockRoots $libraryRoots $compiler $native $stageChains $chains
    if($script:sourceCustodyMode-ceq'COLD'){CI-RunCold $image $out $scratch $native $stageChains $chains}
    elseif($script:sourceCustodyMode-ceq'INGEST'){CI-RunIngest $image $out $scratch $native $stageChains $chains}
    elseif($script:sourceCustodyMode-ceq'WRITEBACK_METADATA'){CI-RunMetadata $image $out $scratch $native $stageChains $chains}
    elseif($script:sourceCustodyMode-ceq'PERSIST'){PVA-RunPersistent $image $out $scratch $native $stageChains $chains}
    else{throw 'CI_PROFILE'}
}

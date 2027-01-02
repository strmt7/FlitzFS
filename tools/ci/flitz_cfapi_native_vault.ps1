# Original maintained-source own-blob transport. Source-only component:
# no event/network call by importing this text. Five exact bounded profiles;
# source table pins must be joined to the current reviewed bootstrap event.
$script:vaultRoleText=@'
src/cfapi_standalone_transport.cpp|22937|d061df6d936086a95988af12ae030eaaeecaa2f3b8679c304c413269b1a0fba6|b717d8f6ab7565bf9ec2c5b86b72d7d99fe554af|e6937fc5541961434ae1a94acef4f2c4fd135c355692d1baa25606b3013af5e1|CXX|0
src/cfapi_standalone_transport.hpp|8209|96f9bf423e3b428dfa44ff4b85930e1755360058b659cf097ce2c1b3b9dd87c7|22242bafe02993b43b77bdf370838761905e8050|854c53efa4c30ceed458bbe3c6b7f2250f1c067ae6d7e63c16e620b0410e353f|HEADER|-
src/clean_cfapi_directory_path_plan.hpp|5556|bffe432eadc6b479c00863594512b8d7e60e767763bec45a8979974ddd080992|a804d3bcd1bb69f9e39ec99a6f196c72e1844a97|1dd8d72484c25db4111e730bfd09657b7a41ab4a11afd1011fe4da650cf6a226|HEADER|-
src/clean_generation.hpp|19670|5be41c2d3a12b5da87502998be1091bfc99a6d90b0e157696467e2df0da120b6|5e71251a6ba5e3928dee4bd1fbec582e8e91f514|9f621baf59b466a2906a5ca02613a799efab422f643bcc98dff13fa7072d48bc|HEADER|-
src/clean_generation_recovery.hpp|8254|07e6e4fdc789732be66930cb22de979fd30a4e2acf37938e9c2a8fa42e0e728d|28cc3ff73f1e021f963ebf8ae680043ec9a75c9f|373ec2497e60435f3f88c7ef0903e4cbf29137cf283c34c62b096d77c1e6cd88|HEADER|-
src/clean_native_vault_transaction.cpp|24980|89d246f90d12f3567365826a839366e28c12179f9bac56d68d90294ee519ee10|efde14244dbaaf13d8fa15a7da99756070ab12b4|27adc6e1cd3cd2509fc87e7eab55bff64e7d62626ba9e38ff854a9c485b20958|CXX|1
src/clean_native_vault_transaction.hpp|7281|9956f37cb92eea4ee9f3a9efee84662bafb89951d75833cf46291c1a1a8612be|fa515135481cd3564161cd4f8297e533cb15c7bd|fc03fc67f2c2bb95b2ec00da6de437956a6d73d5d299533577f84085c3446e57|HEADER|-
src/framed_prefix_block_research.hpp|10403|e42cc1798da4b57ba661be7eaf43aa805c3cfcccec2fac1759f11d73c6a9a382|6c5da94dbe06444e6dfb189c1006cddf29638dcd|3b94e4b0cf7da392382a8f978c6ef81b951a86aa4649a6a9f9c68a70d3788684|HEADER|-
tests/test_clean_native_vault_transaction.cpp|14659|713dc0761f1b35c2240b1e3231dcabcd9cca0c809e4f445665bc505ffb150aab|38f84e2d867a7b6119856bd4bdd52e9b5359f5e6|24a9ed07cfeeeef869712c46bd0370f6335146786d65e33fca9ffb24e20aa5fa|CXX|2
'@
$script:vaultRoleText+=[char]10
$script:coldRoleText=@'
src/cfapi_standalone_transport.cpp|22937|d061df6d936086a95988af12ae030eaaeecaa2f3b8679c304c413269b1a0fba6|b717d8f6ab7565bf9ec2c5b86b72d7d99fe554af|e6937fc5541961434ae1a94acef4f2c4fd135c355692d1baa25606b3013af5e1|CXX|0
src/cfapi_standalone_transport.hpp|8209|96f9bf423e3b428dfa44ff4b85930e1755360058b659cf097ce2c1b3b9dd87c7|22242bafe02993b43b77bdf370838761905e8050|854c53efa4c30ceed458bbe3c6b7f2250f1c067ae6d7e63c16e620b0410e353f|HEADER|-
src/clean_cfapi_directory_path_plan.hpp|5556|bffe432eadc6b479c00863594512b8d7e60e767763bec45a8979974ddd080992|a804d3bcd1bb69f9e39ec99a6f196c72e1844a97|1dd8d72484c25db4111e730bfd09657b7a41ab4a11afd1011fe4da650cf6a226|HEADER|-
src/clean_cold_reopen.hpp|11763|916e8391e0cd8fc20104f6cef1e62a3384983fe95f37957a586443eba535ca91|541d7825d2a20d694c38cadcee7d6d849cbd03dc|cae50f1b9deb59eb21ffcc9d020dd2d846db3c2746f027e602752c474eeed9a2|HEADER|-
src/clean_cold_ticket.hpp|8784|1de168689e765da8ea7a7a9dc155f16d87042dfc6413e370e9872b20a4eecad4|b087b74691de2692dc6536534b58bcd744e09758|d29122cf4a6b15e4d482093b58a2d23967e1aed2e963f32ccde759435046bc19|HEADER|-
src/clean_generation.hpp|19670|5be41c2d3a12b5da87502998be1091bfc99a6d90b0e157696467e2df0da120b6|5e71251a6ba5e3928dee4bd1fbec582e8e91f514|9f621baf59b466a2906a5ca02613a799efab422f643bcc98dff13fa7072d48bc|HEADER|-
src/clean_generation_recovery.hpp|8254|07e6e4fdc789732be66930cb22de979fd30a4e2acf37938e9c2a8fa42e0e728d|28cc3ff73f1e021f963ebf8ae680043ec9a75c9f|373ec2497e60435f3f88c7ef0903e4cbf29137cf283c34c62b096d77c1e6cd88|HEADER|-
src/clean_logical_digest.hpp|3526|9ce4469982f8df96c2b6463e629358159937812ceaa63e2766363bd207b2426f|5dcb3ffce7441f081b97799c2207029429821fc3|79b1dca9188000e8e54f24935ea8154a351ebbe8f276a24b282d488418f62033|HEADER|-
src/clean_native_cold_process.cpp|40382|089d05384fed918e2b645cd6f78222e160478fb205fd2940b68f9e91706e9cdf|84af5271b390d4206486ae4492127c12855537e7|0fcc092110949fd497ed54f0ebb0a7a4f62ef198ee482e1c22c17452fc2d2ab4|CXX|1
src/clean_native_cold_process.hpp|2920|a1c544aaa0589afed4136adab288ba4f4856d4b6bb8f4074aed6378bc791548f|f4dddd22a8ebcfb3919ab69882463c393a7cf93f|fe1cd4ceec60ec65f1c4f63edcc72092d79692d0eb990461bea3736507ea4c7d|HEADER|-
src/framed_prefix_block_research.hpp|10403|e42cc1798da4b57ba661be7eaf43aa805c3cfcccec2fac1759f11d73c6a9a382|6c5da94dbe06444e6dfb189c1006cddf29638dcd|3b94e4b0cf7da392382a8f978c6ef81b951a86aa4649a6a9f9c68a70d3788684|HEADER|-
tests/test_clean_native_cold_process.cpp|9372|65f2c954e58cf1aa823771ed7e71755f53b0ccd244fac18c0479afe351aea7eb|ac3bfe03340e8b128d83ad4f15488cd98f8cbc6b|99748dce640bf8e642dbf6bbb9681b82561e3e0ba1ebf93536ad458b2e450a1c|CXX|2
'@
$script:coldRoleText+=[char]10
$script:ingestRoleText=@'
src/cfapi_standalone_transport.cpp|22937|d061df6d936086a95988af12ae030eaaeecaa2f3b8679c304c413269b1a0fba6|b717d8f6ab7565bf9ec2c5b86b72d7d99fe554af|e6937fc5541961434ae1a94acef4f2c4fd135c355692d1baa25606b3013af5e1|CXX|0
src/cfapi_standalone_transport.hpp|8209|96f9bf423e3b428dfa44ff4b85930e1755360058b659cf097ce2c1b3b9dd87c7|22242bafe02993b43b77bdf370838761905e8050|854c53efa4c30ceed458bbe3c6b7f2250f1c067ae6d7e63c16e620b0410e353f|HEADER|-
src/clean_cfapi_directory_path_plan.hpp|5556|bffe432eadc6b479c00863594512b8d7e60e767763bec45a8979974ddd080992|a804d3bcd1bb69f9e39ec99a6f196c72e1844a97|1dd8d72484c25db4111e730bfd09657b7a41ab4a11afd1011fe4da650cf6a226|HEADER|-
src/clean_generation.hpp|19670|5be41c2d3a12b5da87502998be1091bfc99a6d90b0e157696467e2df0da120b6|5e71251a6ba5e3928dee4bd1fbec582e8e91f514|9f621baf59b466a2906a5ca02613a799efab422f643bcc98dff13fa7072d48bc|HEADER|-
src/clean_generation_recovery.hpp|8254|07e6e4fdc789732be66930cb22de979fd30a4e2acf37938e9c2a8fa42e0e728d|28cc3ff73f1e021f963ebf8ae680043ec9a75c9f|373ec2497e60435f3f88c7ef0903e4cbf29137cf283c34c62b096d77c1e6cd88|HEADER|-
src/clean_logical_digest.hpp|3526|9ce4469982f8df96c2b6463e629358159937812ceaa63e2766363bd207b2426f|5dcb3ffce7441f081b97799c2207029429821fc3|79b1dca9188000e8e54f24935ea8154a351ebbe8f276a24b282d488418f62033|HEADER|-
src/clean_ordinary_ingest.cpp|53577|a99ea6b161e62ec5b0e130dbacd19ceaaa9c588c1a6f6e205cd4337538aba1fb|d494bda07a644b7e823c025715b6a157270e1df6|55fc05fe11b30ebdd20620ef55027adfff21327efcafc64f464d5bc67c532b19|CXX|1
src/clean_ordinary_ingest.hpp|2344|5970acba1c78ee46f64091ec815fc94e27ade372e7e6bca640e4878977bedf6b|746b7ccb43b099eda245e12a6f3ea88fc8d62d8b|5d6a89d877e4990e1b7900e291357c1bb0bf0d4f533e0e397fc0afc71341120f|HEADER|-
src/framed_prefix_block_research.hpp|10403|e42cc1798da4b57ba661be7eaf43aa805c3cfcccec2fac1759f11d73c6a9a382|6c5da94dbe06444e6dfb189c1006cddf29638dcd|3b94e4b0cf7da392382a8f978c6ef81b951a86aa4649a6a9f9c68a70d3788684|HEADER|-
tests/test_cfapi_clean_ordinary_ingest.cpp|7062|96a1bac6ffe313b3ab942919982607acc5b5a65a49ba0269bf8c0e3d7c7609ce|9e151794ccecefc38995662d23e91e3473b27fc5|da143bc619bd20169fada783c7f58aae52d99d1395a2feb5b375c4ac41bd08d4|CXX|2
'@
$script:ingestRoleText+=[char]10
$script:persistRoleText=@'
src/cfapi_standalone_transport.cpp|22937|d061df6d936086a95988af12ae030eaaeecaa2f3b8679c304c413269b1a0fba6|b717d8f6ab7565bf9ec2c5b86b72d7d99fe554af|e6937fc5541961434ae1a94acef4f2c4fd135c355692d1baa25606b3013af5e1|CXX|0
src/cfapi_standalone_transport.hpp|8209|96f9bf423e3b428dfa44ff4b85930e1755360058b659cf097ce2c1b3b9dd87c7|22242bafe02993b43b77bdf370838761905e8050|854c53efa4c30ceed458bbe3c6b7f2250f1c067ae6d7e63c16e620b0410e353f|HEADER|-
src/clean_cfapi_directory_path_plan.hpp|5556|bffe432eadc6b479c00863594512b8d7e60e767763bec45a8979974ddd080992|a804d3bcd1bb69f9e39ec99a6f196c72e1844a97|1dd8d72484c25db4111e730bfd09657b7a41ab4a11afd1011fe4da650cf6a226|HEADER|-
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
tests/test_clean_native_persistent_vault.cpp|12947|175cc99955987c4ffaa26d29e92b4171f4eb35bda43f28f8066627c9fadf19e1|7c566da0e7075ed31ca8476eba2f554ea9e6b795|69b8169b875cf19ea90399baf4ebfcb2188a225625707eec171aedfa9737bd3a|CXX|2
'@
$script:persistRoleText+=[char]10
$script:metadataRoleText=@'
src/cfapi_standalone_transport.cpp|22937|d061df6d936086a95988af12ae030eaaeecaa2f3b8679c304c413269b1a0fba6|b717d8f6ab7565bf9ec2c5b86b72d7d99fe554af|e6937fc5541961434ae1a94acef4f2c4fd135c355692d1baa25606b3013af5e1|CXX|0
src/cfapi_standalone_transport.hpp|8209|96f9bf423e3b428dfa44ff4b85930e1755360058b659cf097ce2c1b3b9dd87c7|22242bafe02993b43b77bdf370838761905e8050|854c53efa4c30ceed458bbe3c6b7f2250f1c067ae6d7e63c16e620b0410e353f|HEADER|-
src/clean_cfapi_directory_path_plan.hpp|5556|bffe432eadc6b479c00863594512b8d7e60e767763bec45a8979974ddd080992|a804d3bcd1bb69f9e39ec99a6f196c72e1844a97|1dd8d72484c25db4111e730bfd09657b7a41ab4a11afd1011fe4da650cf6a226|HEADER|-
tests/test_cfapi_standalone_writeback_metadata.cpp|90438|9cf5b654950a42a04afab21916aa4b16e5a87a6ec2486b811310e873d0eb958c|cfb2a9b9aa95dd761db3bc28ebcfc6f2d3626d93|4c83998546feeb9285d6552ab88725e8865c774e14febba63638383b72d4ae82|CXX|1
'@
$script:metadataRoleText+=[char]10
# Host bootstrap fixes this mode before import; never accept an argv-, token-,
# environment- or table-provided selector. A changed mode cannot acquire more.
$script:sourceCustodyMode=$script:hostMode
if($script:sourceCustodyMode-cnotin@('VAULT','COLD','INGEST','WRITEBACK_METADATA','PERSIST')){throw 'V_FIXED_MODE'}
$script:vaultHttpKnown=$true;$script:vaultAuxKnown=$true
$script:vaultRequests=0;$script:vaultReceived=0L;$script:vaultStaged=0
$script:vaultSourceBlocked=$false;$script:vaultPendingStage=-1
function V-Need([bool]$good,[string]$reason){if(-not $good){throw $reason}}
function V-Sha([byte[]]$bytes){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()}
function V-Profile{
    V-Need ($script:hostMode-ceq$script:sourceCustodyMode -and
        $script:sourceCustodyMode-cin@('VAULT','COLD','INGEST','WRITEBACK_METADATA','PERSIST')) 'V_FIXED_MODE'
    # The only selectors are the five exact bootstrap-fixed source modes.
    if($script:sourceCustodyMode-ceq'VAULT'){
        $fixed=@(
          @('src/cfapi_standalone_transport.cpp','CXX','0'),
          @('src/cfapi_standalone_transport.hpp','HEADER','-'),
          @('src/clean_cfapi_directory_path_plan.hpp','HEADER','-'),
          @('src/clean_generation.hpp','HEADER','-'),
          @('src/clean_generation_recovery.hpp','HEADER','-'),
          @('src/clean_native_vault_transaction.cpp','CXX','1'),
          @('src/clean_native_vault_transaction.hpp','HEADER','-'),
          @('src/framed_prefix_block_research.hpp','HEADER','-'),
          @('tests/test_clean_native_vault_transaction.cpp','CXX','2')
        )
        return [pscustomobject]@{count=9;total=121949L;tableBytes=1991;tableSha='901379d8df722f36e746f5a9257deb7dfed4318782020a9ad51d52aac7969605';text=$script:vaultRoleText;fixed=$fixed}
    }
    if($script:sourceCustodyMode-ceq'COLD'){
        $fixed=@(
          @('src/cfapi_standalone_transport.cpp','CXX','0'),
          @('src/cfapi_standalone_transport.hpp','HEADER','-'),
          @('src/clean_cfapi_directory_path_plan.hpp','HEADER','-'),
          @('src/clean_cold_reopen.hpp','HEADER','-'),
          @('src/clean_cold_ticket.hpp','HEADER','-'),
          @('src/clean_generation.hpp','HEADER','-'),
          @('src/clean_generation_recovery.hpp','HEADER','-'),
          @('src/clean_logical_digest.hpp','HEADER','-'),
          @('src/clean_native_cold_process.cpp','CXX','1'),
          @('src/clean_native_cold_process.hpp','HEADER','-'),
          @('src/framed_prefix_block_research.hpp','HEADER','-'),
          @('tests/test_clean_native_cold_process.cpp','CXX','2')
        )
        return [pscustomobject]@{count=12;total=151776L;tableBytes=2612;tableSha='926f88554b89bc1daa32ddd319010675a35595bd3de9e64593d26560aef83539';text=$script:coldRoleText;fixed=$fixed}
    }
    if($script:sourceCustodyMode-ceq'WRITEBACK_METADATA'){
        $fixed=@(
          @('src/cfapi_standalone_transport.cpp','CXX','0'),
          @('src/cfapi_standalone_transport.hpp','HEADER','-'),
          @('src/clean_cfapi_directory_path_plan.hpp','HEADER','-'),
          @('tests/test_cfapi_standalone_writeback_metadata.cpp','CXX','1')
        )
        return [pscustomobject]@{count=4;total=127140L;tableBytes=897;tableSha='771cc30dc862826da4bdf48b027e952837930ed725cc0bb41c64db152f108d49';text=$script:metadataRoleText;fixed=$fixed}
    }
    if($script:sourceCustodyMode-ceq'PERSIST'){
        $fixed=@(
          @('src/cfapi_standalone_transport.cpp','CXX','0'),
          @('src/cfapi_standalone_transport.hpp','HEADER','-'),
          @('src/clean_cfapi_directory_path_plan.hpp','HEADER','-'),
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
          @('tests/test_clean_native_persistent_vault.cpp','CXX','2')
        )
        return [pscustomobject]@{count=16;total=189525L;tableBytes=3540;tableSha='2a480ba27d68607b6a382f341196cb1f77cf22495cf6568ea22777bc06fa7f85';text=$script:persistRoleText;fixed=$fixed}
    }
    $fixed=@(
      @('src/cfapi_standalone_transport.cpp','CXX','0'),
      @('src/cfapi_standalone_transport.hpp','HEADER','-'),
      @('src/clean_cfapi_directory_path_plan.hpp','HEADER','-'),
      @('src/clean_generation.hpp','HEADER','-'),
      @('src/clean_generation_recovery.hpp','HEADER','-'),
      @('src/clean_logical_digest.hpp','HEADER','-'),
      @('src/clean_ordinary_ingest.cpp','CXX','1'),
      @('src/clean_ordinary_ingest.hpp','HEADER','-'),
      @('src/framed_prefix_block_research.hpp','HEADER','-'),
      @('tests/test_cfapi_clean_ordinary_ingest.cpp','CXX','2')
    )
    return [pscustomobject]@{count=10;total=141538L;tableBytes=2183;tableSha='33bda97e2642076b12e0bbc8cbe5326bf8ad2e672f61894fcde532e89665c679';text=$script:ingestRoleText;fixed=$fixed}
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
        $m=[regex]::Match($lines[$i],'\A([A-Za-z0-9._/-]{1,180})\|([1-9][0-9]{0,4})\|([0-9a-f]{64})\|([0-9a-f]{40})\|([0-9a-f]{64})\|(CXX|HEADER)\|(-|[0-2])\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant)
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
    $transport='src/cfapi_standalone_transport.cpp'
    $header='src/cfapi_standalone_transport.hpp'
    $pathPlan=$header+'|src/clean_cfapi_directory_path_plan.hpp'
    if($tu-ceq$transport){return ,@(($transport+'|'+$header),$pathPlan)}
    if($profile.count-eq4){
        V-Need ($script:sourceCustodyMode-ceq'WRITEBACK_METADATA' -and
            $tu-ceq'tests/test_cfapi_standalone_writeback_metadata.cpp') 'V_TRACE_UNIT'
        return ,@(($tu+'|'+$header),$pathPlan)
    }
    if($profile.count-eq9){
        $vault='src/clean_native_vault_transaction.cpp'
        $vaultHeader='src/clean_native_vault_transaction.hpp'
        $test='tests/test_clean_native_vault_transaction.cpp'
        V-Need ($tu-ceq$vault -or $tu-ceq$test) 'V_TRACE_UNIT'
        return ,@(
            ($tu+'|'+$vaultHeader),($vaultHeader+'|'+$header),$pathPlan,
            ($vaultHeader+'|src/clean_generation_recovery.hpp'),
            'src/clean_generation_recovery.hpp|src/clean_generation.hpp',
            'src/clean_generation.hpp|src/framed_prefix_block_research.hpp'
        )
    }
    # The exact pinned headers all use pragma once; stock documented first
    # include opens each one. The second static generation include from
    # clean_logical_digest.hpp is already admitted via recovery.hpp; it is
    # not a new opened header. A different actual trace is a typed HOLD,
    # never a blanket duplicate/parent-edge or missing-role waiver.
    if($script:sourceCustodyMode-ceq'PERSIST'){
        $unit='src/clean_native_persistent_vault.hpp'
        V-Need ($profile.count-eq16 -and $tu-cin@('src/clean_native_persistent_vault.cpp','tests/test_clean_native_persistent_vault.cpp')) 'V_TRACE_UNIT'
        if($tu-ceq'src/clean_native_persistent_vault.cpp'){
            return ,@(
                ($tu+'|src/clean_native_committed_snapshot.hpp'),
                'src/clean_native_committed_snapshot.hpp|src/clean_native_persistent_vault.hpp',
                ($unit+'|'+$header),$pathPlan,
                ($unit+'|src/clean_persistent_vault_authority.hpp'),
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
        return ,@(
            ($tu+'|'+$unit),($unit+'|'+$header),$pathPlan,
            ($unit+'|src/clean_persistent_vault_authority.hpp'),
            'src/clean_persistent_vault_authority.hpp|src/clean_cold_reopen.hpp',
            'src/clean_cold_reopen.hpp|src/clean_generation_recovery.hpp',
            'src/clean_generation_recovery.hpp|src/clean_generation.hpp',
            'src/clean_generation.hpp|src/framed_prefix_block_research.hpp',
            'src/clean_cold_reopen.hpp|src/clean_logical_digest.hpp'
        )
    }
    if($profile.count-eq12){
        $unit='src/clean_native_cold_process.hpp'
        V-Need ($tu-cin@('src/clean_native_cold_process.cpp','tests/test_clean_native_cold_process.cpp')) 'V_TRACE_UNIT'
        return ,@(
            ($tu+'|'+$unit),($unit+'|'+$header),$pathPlan,
            ($unit+'|src/clean_cold_ticket.hpp'),
            'src/clean_cold_ticket.hpp|src/clean_cold_reopen.hpp',
            'src/clean_cold_reopen.hpp|src/clean_generation_recovery.hpp',
            'src/clean_generation_recovery.hpp|src/clean_generation.hpp',
            'src/clean_generation.hpp|src/framed_prefix_block_research.hpp',
            'src/clean_cold_reopen.hpp|src/clean_logical_digest.hpp'
        )
    }
    $unit='src/clean_ordinary_ingest.hpp'
    V-Need ($profile.count-eq10 -and $tu-cin@('src/clean_ordinary_ingest.cpp','tests/test_cfapi_clean_ordinary_ingest.cpp')) 'V_TRACE_UNIT'
    return ,@(
        ($tu+'|'+$unit),($unit+'|'+$header),$pathPlan,
        ($unit+'|src/clean_generation_recovery.hpp'),
        'src/clean_generation_recovery.hpp|src/clean_generation.hpp',
        'src/clean_generation.hpp|src/framed_prefix_block_research.hpp',
        ($unit+'|src/clean_logical_digest.hpp')
    )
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
function V-CheckNative($run){
    V-Need ($run.outBytes-le65536 -and $run.errBytes-eq0 -and $run.stdout-cnotmatch '[\x00-\x08\x0b\x0c\x0e-\x1f]') 'V_NATIVE_STREAM'
    $rows=@($run.stdout -split '\r?\n' | Where-Object {$_-cne''})
    if($run.code-ne0){
        if($run.code-eq78 -and $rows.Count-eq1){
            $m=[regex]::Match($rows[0],'\AFLITZ_CLEAN_NATIVE_VAULT_R1 HOLD phase=([A-Z_]{1,48}) code=(0x[0-9a-f]{8}) no_retry=1 no_delete=1 known_cleanup=0\z')
            if($m.Success){
                Write-Host ("FLITZ_VAULT_NATIVE_HOLD phase={0} code={1} no_retry=1 no_delete=1" -f $m.Groups[1].Value,$m.Groups[2].Value)
            }
        }
        throw 'V_NATIVE_RESULT'
    }
    $token='FLITZ_CLEAN_NATIVE_VAULT_R1 TOKEN elevation=1 integrity=12288 type=1'
    $pass='FLITZ_CLEAN_NATIVE_VAULT_R1 PASS vaults=2 identities=15 roles=12 created_bytes=266236 '+
        'writers_flush_close=12 cold_birth=12 snapshot_reads=28 guard_reads=14 guard_repeats=14 '+
        'guard_denials=8 independent_read_handles=54 full_read_passes=68 max_simultaneous=6 decisions_prior=4 '+
        'decisions_next=1 deliberate_hold=1 refused_unselected_next=1 logical_compares=7 logical_bytes=946211 '+
        'stream_digest_kats=11 stream_refusals=4 logical_fragment_cap=65536 '+
        'known_close=1 no_delete=1 no_overwrite=1 physical_powerloss=0 restart=0 owner_data=0 provider=0 store=0'
    V-Need ($rows.Count-eq2 -and $rows[0]-ceq$token -and $rows[1]-ceq$pass) 'V_NATIVE_RESULT'
    Write-Host $token
    Write-Host $pass
}

# Exact synthetic lexical trace controls; no path API, file or native process.
function V-TraceKat{
    V-Need ($script:sourceCustodyMode-ceq'VAULT') 'V_FIXED_MODE'
    $roles=V-ExactTable
    $fake=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach($r in $roles){$fake.Add($r.path,[pscustomobject]@{path=('X:\stage\'+$r.path.Replace('/','\'))})}
    $roots=@('X:\stock\vc','X:\stock\ucrt','X:\stock\shared','X:\stock\um')
    $transport='src/cfapi_standalone_transport.cpp'
    $vault='src/clean_native_vault_transaction.cpp'
    $test='tests/test_clean_native_vault_transaction.cpp'
    $t=@('cfapi_standalone_transport.cpp',
        'Note: including file: X:\stage\src\cfapi_standalone_transport.hpp',
        'Note: including file:  X:\stock\um\windows.h',
        'Note: including file:  X:\stage\src\clean_cfapi_directory_path_plan.hpp') -join ([string][char]10)
    $v=@('clean_native_vault_transaction.cpp',
        'Note: including file: X:\stage\src\clean_native_vault_transaction.hpp',
        'Note: including file:  X:\stage\src\cfapi_standalone_transport.hpp',
        'Note: including file:   X:\stock\um\windows.h',
        'Note: including file:   X:\stage\src\clean_cfapi_directory_path_plan.hpp',
        'Note: including file:  X:\stage\src\clean_generation_recovery.hpp',
        'Note: including file:   X:\stage\src\clean_generation.hpp',
        'Note: including file:    X:\stage\src\framed_prefix_block_research.hpp',
        'Note: including file:     X:\stock\vc\array') -join ([string][char]10)
    $w=$v.Replace('clean_native_vault_transaction.cpp','test_clean_native_vault_transaction.cpp').Replace('X:\stage\src\','X:\stage\src/').Replace('X:\stock\vc\array','X:\stock\vc/array')
    $a=V-Trace $t $transport $fake $roots
    $b=V-Trace $v $vault $fake $roots
    $c=V-Trace $w $test $fake $roots
    V-Need ($a.project-eq2 -and $a.stock-eq1 -and $b.project-eq6 -and $b.stock-eq2 -and
        $c.project-eq6 -and $c.stock-eq2) 'V_TRACE_KAT_POSITIVE'
    $nl=[string][char]10
    $bad=@(
      [pscustomobject]@{text=(($t -split '\n' | Where-Object {$_ -cnotmatch 'clean_cfapi_directory_path_plan\.hpp$'}) -join $nl);tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=$t.Replace('file:  X:\stage\src\clean_cfapi_directory_path_plan.hpp','file: X:\stage\src\clean_cfapi_directory_path_plan.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
      [pscustomobject]@{text=$t.Replace('X:\stage\src\','X:\foreign\src\');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
      [pscustomobject]@{text=$t.Replace('X:\stage\src\','X:\stage\src\..\src\');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
      [pscustomobject]@{text=$t.Replace('file: X:\stage','file:   X:\stage');tu=$transport;roots=$roots;reason='V_TRACE_DEPTH'},
      [pscustomobject]@{text=$t.Replace('cfapi_standalone_transport.hpp','clean_native_vault_transaction.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
      [pscustomobject]@{text=($t+$nl+'Note: including file: X:\stage\src\cfapi_standalone_transport.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
      [pscustomobject]@{text=('cfapi_standalone_transport.cpp'+$nl+'Note: including file: X:\stock\um\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=$t.Replace('X:\stock\um\windows.h','X:\stock\um\..\um\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_STOCK_SUFFIX'},
      [pscustomobject]@{text=$t.Replace('X:\stock\um\windows.h','X:\stock\um-other\windows.h');tu=$transport;roots=$roots;reason='V_TRACE_OUTSIDE'},
      [pscustomobject]@{text=$t;tu=$transport;roots=@($roots[0],$roots[0],$roots[2],$roots[3]);reason='V_TRACE_STOCK_ALIAS'},
      [pscustomobject]@{text=$t;tu=$transport;roots=@($roots[0],$roots[1],$roots[2],'X:\stage\src');reason='V_TRACE_STOCK_ALIAS'},
      [pscustomobject]@{text=($t+$nl+'cfapi_standalone_transport.cpp');tu=$transport;roots=$roots;reason='V_TRACE_COUNTS'},
      [pscustomobject]@{text=($t+$nl+'warning C4244: unknown');tu=$transport;roots=$roots;reason='V_TRACE_GRAMMAR'},
      [pscustomobject]@{text=$t.Replace('cfapi_standalone_transport.hpp','cfapi_standalone_transport.cpp');tu=$transport;roots=$roots;reason='V_TRACE_PROJECT_KIND'},
      [pscustomobject]@{text=('cfapi_standalone_transport.cpp'+$nl+'Note: including file: X:\stock\um\windows.h'+$nl+'Note: including file:  X:\stage\src\cfapi_standalone_transport.hpp');tu=$transport;roots=$roots;reason='V_TRACE_EDGE'},
      [pscustomobject]@{text=($t+$nl+'x'+[char]0);tu=$transport;roots=$roots;reason='V_TRACE_EXTENT'},
      [pscustomobject]@{text=($t+$nl+('x'*513));tu=$transport;roots=$roots;reason='V_TRACE_EXTENT'},
      [pscustomobject]@{text=('cfapi_standalone_transport.cpp'+$nl+'Note: including file:'+(' '*65)+'X:\stage\src\cfapi_standalone_transport.hpp');tu=$transport;roots=$roots;reason='V_TRACE_DEPTH'},
      [pscustomobject]@{text=$t.Replace('windows.h','NUL.h');tu=$transport;roots=$roots;reason='V_TRACE_STOCK_SUFFIX'},
      [pscustomobject]@{text=$t;tu='src/cfapi_standalone_transport.hpp';roots=$roots;reason='V_TRACE_UNIT'}
    )
    $refused=0
    foreach($case in $bad){
        $okay=$false
        try{$null=V-Trace $case.text $case.tu $fake $case.roots}catch{
            if($_.Exception.Message-cne$case.reason){throw}
            $okay=$true
        }
        V-Need $okay 'V_TRACE_KAT_REFUSED'
        $refused++
    }
    V-Need ($refused-eq21) 'V_TRACE_KAT_TOTAL'
    Write-Host 'FLITZ_VAULT_TRACE_KAT positive=3 refused=21 project_edges=14 stock_lexical=5 raw=0'
}
function V-KnownDirect($run,[string]$kind,[string]$role){
    V-Need ($null-ne$run -and $run.naturalKnown -and $run.dualEof -and
        $run.stdoutReaderClosed -and $run.stderrReaderClosed -and $run.processClosed -and
        $run.knownClose -and -not $script:unknownDirect -and
        $run.outBytes-ge0 -and $run.outBytes-le1048576 -and $run.errBytes-ge0 -and
        $run.errBytes-le65536) 'V_DIRECT_OWNERS'
    V-Need ($kind-cin@('COMPILE','LINK','NATIVE') -and $role-cin@('TRANSPORT','VAULT','TEST')) 'V_DIRECT_ROLE'
    Write-Host ("FLITZ_VAULT_DIRECT kind={0} role={1} ordinal={2} code={3} stdout_bytes={4} stderr_bytes={5} natural=1 dual_eof=1 stdout_reader_close=1 stderr_reader_close=1 process_close=1" -f
        $kind,$role,$script:ordinal,$run.code,$run.outBytes,$run.errBytes)
}
function V-OutputRoster([string]$out,$stageChains){
    Repeat-Chains $stageChains
    $want=@('test.obj','transport.obj','vault.exe','vault.obj')
    $actual=@(Get-ChildItem -LiteralPath $out -Force | Select-Object -First 5 | ForEach-Object {
        V-Need (-not $_.PSIsContainer) 'V_OUTPUT_CLASS'
        $_.Name
    } | Sort-Object -CaseSensitive)
    V-Need ($actual.Count-eq4 -and [string]::Join('|',[string[]]$actual)-ceq[string]::Join('|',[string[]]$want)) 'V_OUTPUT_ROSTER'
    Repeat-Chains $stageChains
}
# Only after exact authenticated event, fixed stock and 9 source roles
# and removal of the local/API token. Generic outer owner remains responsible
# for all held source/stock/output closures and final positive receipt.
function V-BuildVault($sources,$stock,[string]$stage,[string]$out,[string]$scratch,
        [string[]]$stockRoots,[string[]]$libraryRoots,[hashtable]$compiler,[hashtable]$native,
        $stageChains,$chains){
    V-Need ($script:sourceCustodyMode-ceq'VAULT') 'V_FIXED_MODE'
    V-Need ($sources.Count-eq9 -and $stock.Count-eq31 -and $script:held.Count-eq40 -and
        $script:directCount-eq0 -and $script:ordinal-eq-1 -and $script:hostMode-ceq'VAULT' -and
        $script:vaultStageOwnersKnown -and $script:vaultStaged-eq9 -and
        $script:vaultHttpKnown -and $script:vaultAuxKnown -and
        $script:openKnown -and $script:auxClosed -and $script:localRetired -and $script:eventClose -and
        $stockRoots.Count-eq4 -and $libraryRoots.Count-eq3) 'V_BUILD_SCOPE'
    foreach($secret in @('FLITZ_EVENT_TOKEN','GH_TOKEN','GITHUB_TOKEN')){
        V-Need (-not $compiler.ContainsKey($secret) -and -not $native.ContainsKey($secret) -and
            $null-eq[Environment]::GetEnvironmentVariable($secret)) 'V_BUILD_CREDENTIAL'
    }
    V-Need ([string]::Equals([IO.Path]::Combine($stage,'out'),$out,[StringComparison]::OrdinalIgnoreCase) -and
        [string]::Equals([IO.Path]::Combine($stage,'scratch'),$scratch,[StringComparison]::OrdinalIgnoreCase)) 'V_BUILD_PATHS'
    $projectInclude=[IO.Path]::Combine($stage,'src')
    $spec=@(
        @('TRANSPORT','src/cfapi_standalone_transport.cpp','transport.obj'),
        @('VAULT','src/clean_native_vault_transaction.cpp','vault.obj'),
        @('TEST','tests/test_clean_native_vault_transaction.cpp','test.obj')
    )
    $objects=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    Repeat-Chains $stageChains;Repeat-Chains $chains;Repeat-Roles;Repeat-Chains $stageChains;Repeat-Chains $chains
    $script:phase='VAULT_COMPILE'
    foreach($v in $spec){
        $script:ordinal++
        V-Need ($sources.ContainsKey($v[1]) -and $script:ordinal-ge0 -and $script:ordinal-lt3) 'V_COMPILE_ROLE'
        $source=$sources[$v[1]]
        $obj=[IO.Path]::Combine($out,$v[2])
        Repeat-Chains $stageChains
        V-Need (-not (Test-Path -LiteralPath $obj)) 'V_OBJECT_ABSENCE'
        $argv=[Collections.Generic.List[string]]::new()
        foreach($arg in @('/nologo','/c','/std:c++20','/EHsc','/permissive-','/W4','/WX','/MT','/X','/showIncludes','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00')){$argv.Add($arg)}
        foreach($inc in $stockRoots){$argv.Add('/I'+$inc)}
        $argv.Add('/I'+$projectInclude);$argv.Add('/Fo'+$obj);$argv.Add($source.path)
        $run=Invoke-Fixed ($stock['CL'].path) ($argv.ToArray()) $scratch $compiler 120000
        Show-Receipt COMPILE $v[0] $run
        V-CheckIncludes $run $v[1] $sources $stockRoots $stageChains
        Repeat-Chains $stageChains
        $held=Open-Role ('VAULT_OBJECT_'+$v[0]) $obj 67108864L
        Check-Object $held
        $objects.Add($v[0],$held)
        Repeat-Chains $stageChains;Repeat-Chains $chains;Repeat-Roles;Repeat-Chains $stageChains;Repeat-Chains $chains
    }
    V-Need ($objects.Count-eq3 -and $script:held.Count-eq43 -and $script:directCount-eq3 -and $script:ordinal-eq2) 'V_OBJECT_ROSTER'
    $script:phase='VAULT_LINK';$script:ordinal++
    $exe=[IO.Path]::Combine($out,'vault.exe')
    Repeat-Chains $stageChains
    V-Need (-not (Test-Path -LiteralPath $exe)) 'V_IMAGE_ABSENCE'
    $argv=[Collections.Generic.List[string]]::new()
    foreach($arg in @('/NOLOGO','/MACHINE:X64','/SUBSYSTEM:CONSOLE','/ENTRY:wmainCRTStartup','/INCREMENTAL:NO','/DYNAMICBASE','/NXCOMPAT','/MANIFEST:EMBED','/VERBOSE:LIB',('/OUT:'+$exe),
        $objects['TRANSPORT'].path,$objects['VAULT'].path,$objects['TEST'].path)){$argv.Add($arg)}
    foreach($libRole in @('CLDAPI_LIB','BCRYPT_LIB','ADVAPI32_LIB','LIBCMT','LIBCPMT','LIBVCRUNTIME','OLDNAMES','LIBUCRT','KERNEL32_LIB')){
        V-Need ($stock.ContainsKey($libRole)) 'V_LINK_ROLE'
        $argv.Add($stock[$libRole].path)
    }
    foreach($libRoot in $libraryRoots){$argv.Add('/LIBPATH:'+$libRoot)}
    $run=Invoke-Fixed ($stock['LINK'].path) ($argv.ToArray()) $scratch $compiler 120000
    Show-Receipt LINK VAULT $run
    $searches=@($run.stdout -split '\r?\n' | Where-Object {$_-cmatch '^\s*Searching .+\.lib:$'})
    V-Need ($searches.Count-gt0 -and $searches.Count-le512) 'V_LINK_VERBOSE'
    Write-Host ("FLITZ_VAULT_LINK_TRACE searches={0} used_member_rights=UNASSESSED" -f $searches.Count)
    Repeat-Chains $stageChains
    $image=Open-Role 'IMAGE_VAULT' $exe 16777216L
    Pe-X64 $image 'EXE'
    V-Need ($script:held.Count-eq44 -and $script:directCount-eq4 -and $script:ordinal-eq3) 'V_IMAGE_ROSTER'
    V-OutputRoster $out $stageChains
    Repeat-Chains $stageChains;Repeat-Chains $chains;Repeat-Roles;Repeat-Chains $stageChains;Repeat-Chains $chains
    $script:phase='VAULT_NATIVE';$script:ordinal++
    $run=Invoke-Fixed $image.path @() $scratch $native 180000
    V-KnownDirect $run 'NATIVE' 'VAULT'
    V-CheckNative $run
    V-OutputRoster $out $stageChains
    Repeat-Chains $stageChains;Repeat-Chains $chains;Repeat-Roles;Repeat-Chains $stageChains;Repeat-Chains $chains
    V-Need ($script:held.Count-eq44 -and $script:directCount-eq5 -and $script:ordinal-eq4 -and
        $script:vaultStageOwnersKnown -and $script:vaultHttpKnown -and $script:vaultAuxKnown -and
        $script:openKnown -and $script:auxClosed -and $script:localRetired -and $script:eventClose) 'V_FINAL_ROSTER'
    return [pscustomobject]@{stock=31;source=9;objects=3;images=1;compile=3;link=1;native=1;direct=5;held=44}
}

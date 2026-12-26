#pragma once
// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.
// Authored C1 typed wire and local event controls. No supervisor launch,
// backing file, provider, driver or native mapping.
#include "h10_transfer_stage_c1_transport.hpp"
namespace flitzfs::detail::h10_c1 {
inline bool control_cases() {
  const std::wstring seed(64,L'b');
  const std::string report=
    "FLITZ_H10_STAGE_B2 state=PASS synthetic_only=YES seed_retained=YES seed_bytes=67109376 seed_read_calls=390"
    " seed_read_bytes=402656256 inherited=9 share_conflict=1 provider_alias_refusal=1 trace_rights_denials=3"
    " natural_worker_exit=0 local_drive=R drive_type=FIXED exact_volume=YES exact_guest=YES"
    " parent_reads=36 patch_at=65520 patch_bytes=4096 parent_write_calls=1 parent_flush=1"
    " letter_removed=YES independent_r_absence=YES native_retired=YES provider_retired=YES carrier_closed=YES"
    " bridge_parent_closed=YES known_backing_closes=4 observed_checkpoint=EXACT independent_cold=YES trace_rows=40"
    " audit_rows=8 ready_rows=10 stop_rows=20 nonempty_writes=5 sequence_delta=5"
    " generation_delta=10 named_before=2 named_after=3 named_final=7 lower_before=4"
    " lower_after=5 lower_final=12 cleanup=3 close=3 union_intervals=2"
    " changed_bytes=4096 init_raw_bytes=4096 final_raw_bytes=8192 cold_read_calls=20 cold_read_bytes=16384"
    " cold_native_reads=25 cold_pieces=65 free_export=YES export_writes=65 export_native_writes=1025"
    " export_pieces=65 export_guest_reads=18 export_readonly_attach_retired=YES trace_sha256=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa seed_sha256=bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    " final_raw_blake3=cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc final_logical_blake3=dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd export_sha256=eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee guest_sha256=192ec98fe8e76f0e128709bbc7c3241db4b8c8af8a01c5a6dbd8e93c7241d350 backing_delete=NO"
    " provider=STOCK_DOKAN mount=LOCAL product=NO physical=UNASSESSED retail=UNASSESSED\n";
  Inputs input{{L"C:\\synthetic\\stage",L"\\\\?\\Volume{12345678-9abc-def0-1234-56789abcdef0}\\",
      L"{12345678-9abc-def0-1234-56789abcdef0}",L"1048576",L"66060288",L"012345"},
      L"\\\\?\\Volume{12345678-9abc-def0-1234-56789abcdef0}\\",seed};
  const auto authority=hash_authority(input);
  if(!authority||!report_valid(report,seed))return false;
  unsigned authority_changes=0,authority_refusals=0;
  for(unsigned i=0;i<8;++i){
    auto bad=input;
    if(i<6)bad.args[i]+=L"x";
    else if(i==6)bad.volume+=L"x";
    else bad.seed_hex+=L"x";
    const auto changed=hash_authority(bad);
    if(!changed||*changed==*authority)return false;
    ++authority_changes;
  }
  for(const auto& bad_value:{std::wstring{},std::wstring(L"quoted\""),std::wstring(L"control\n"),std::wstring(1025,L'x')}){
    auto bad=input;bad.args[0]=bad_value;
    if(hash_authority(bad))return false;
    ++authority_refusals;
  }
  const auto set=[&](unsigned i,std::string_view value){
    auto bad=report;
    const auto key=" "+std::string(report_keys[i])+"=";
    const auto at=bad.find(key);
    if(at==bad.npos)return std::string{};
    const auto begin=at+key.size(),end=bad.find_first_of(" \n",begin);
    if(end==bad.npos)return std::string{};
    bad.replace(begin,end-begin,value);return bad;
  };
  unsigned key_refusals=0,fixed_refusals=0,numeric_refusals=0,digest_refusals=0,relational=0,framing=0;
  for(unsigned i=0;i<report_keys.size();++i){
    auto bad=report;const auto at=bad.find(" "+std::string(report_keys[i])+"=");
    if(at==bad.npos)return false;
    bad[at+1]='x';
    if(report_valid(bad,seed))return false;
    ++key_refusals;
    if(!report_fixed[i].empty()){
      if(report_valid(set(i,"NOPE"),seed))return false;
      ++fixed_refusals;
    }
  }
  for(unsigned i=29;i<=50;++i){
    if(report_valid(set(i,"01"),seed))return false;
    ++numeric_refusals;
  }
  for(unsigned i=58;i<=63;++i){
    if(report_valid(set(i,std::string(64,'0')),seed))return false;
    ++digest_refusals;
  }
  constexpr std::array<std::pair<unsigned,std::string_view>,12> relations{{
    {31,"20"},{32,"41"},{34,"6"},{35,"11"},{36,"3"},{39,"5"},
    {42,"4"},{49,"8191"},{44,"6"},{45,"0"},{50,"65537"},{30,"257"}}};
  for(const auto& [i,value]:relations){
    if(report_valid(set(i,value),seed))return false;
    ++relational;
  }
  for(unsigned i=0;i<4;++i){
    auto bad=report;
    if(i==0)bad.pop_back();
    if(i==1)bad.push_back('\n');
    if(i==2)bad.insert(bad.size()-1,1,' ');
    if(i==3)bad[0]='X';
    if(report_valid(bad,seed))return false;
    ++framing;
  }
  const auto side=encode_report(report,*authority,seed);
  if(!side||decode_report(*side,*authority,seed)!=std::optional<std::string>{report})return false;
  const auto payload=terminal_payload(*side,*authority);
  if(!payload)return false;
  unsigned side_refusals=0;
  const std::array<std::size_t,9> offsets{0,8,12,16,47,48,report_at+report.size()-1,
      report_at+report.size(),Side{}.size()-1};
  for(const auto i:offsets){
    auto bad=*side;bad[i]^=std::byte{1};
    if(decode_report(bad,*authority,seed))return false;
    ++side_refusals;
  }
  w::Attempt attempt{};attempt[0]=std::byte{1};
  const w::Birth supervisor{7,9};
  const auto ready=w::frame(w::Kind::ready,attempt,supervisor,*authority);
  const auto terminal=w::frame(w::Kind::terminal,attempt,supervisor,*payload);
  w::Page page{};a::copy_bytes(page,0,ready);
  if(!w::page_exact(page,ready,w::Frame{}))return false;
  unsigned page_refusals=0;
  for(auto off:std::array<std::size_t,3>{w::frame_bytes,a::side_at,w::section_bytes-1}){
    auto bad=page;bad[off]^=std::byte{1};
    if(w::page_exact(bad,ready,w::Frame{}))return false;
    ++page_refusals;
  }
  a::copy_bytes(page,w::frame_bytes,terminal);a::copy_bytes(page,a::side_at,*side);
  if(!a::page_exact(page,ready,terminal,*side))return false;
  unsigned local=0,active_disconnect=0;
  const auto guid=input.volume;
  {
    auto channel=Channel::create_fixture(guid);
    if(!channel)return false;
    auto relay=channel->take_relay();auto wake=w::new_event();
    auto observer=std::make_unique<FixedCarrierResidentObserver>(channel);
    if(!relay||!wake.valid()||channel->take_relay())return false;
    ++local;
    if(relay->advance(Stage::starting,Stage::retired)||channel->stage()!=Stage::starting)return false;
    ++local;
    if(channel->request_fixture_patch())return false;
    ++local;
    if(observer->request_retirement())return false;
    ++local;
    if(!observer->begin(wake.get())||observer->begin(wake.get())||
       !w::wait_exact(relay->begin_event(),0,WAIT_OBJECT_0))return false;
    ++local;
    if(!relay->advance(Stage::starting,Stage::attached)||observer->observe().local_root!=L"R:\\"||
       observer->observe().volume_location!=guid||
       !channel->request_fixture_patch()||channel->request_fixture_patch()||
       !w::wait_exact(relay->patch_event(),0,WAIT_OBJECT_0))return false;
    ++local;
    if(observer->request_retirement())return false;
    ++local;
    if(!relay->advance(Stage::attached,Stage::patch_complete)||!observer->request_retirement()||
       observer->request_retirement()||!w::wait_exact(relay->stop_event(),0,WAIT_OBJECT_0))return false;
    ++local;
    if(!relay->advance(Stage::patch_complete,Stage::retiring)||!observer->observe().local_root.empty()||
       !observer->observe().volume_location.empty()||!channel->acknowledge_fixture_retiring()||
       channel->acknowledge_fixture_retiring()||!w::wait_exact(relay->retire_ack_event(),0,WAIT_OBJECT_0))return false;
    ++local;
    if(!relay->advance(Stage::retiring,Stage::retired)||channel->retire_local())return false;
    ++local;
    observer.reset();
    if(channel->retire_local())return false;
    ++local;
    relay.reset();
    if(!channel->retire_local()||!wake.close())return false;
  }
  {
    auto channel=Channel::create_fixture(guid);
    if(!channel)return false;
    ControllerSession session(channel);
    if(session.start_relay())return false;
    ++local;
    auto invalid=input;invalid.args[0].clear();
    if(session.prepare(invalid))return false;
    ++local;
    if(session.prepare(input))return false;
    ++local;
    if(session.start_relay())return false;
    ++local;
    if(relay_gate(true,false,false,false,true,true,true)||
       !relay_gate(true,true,false,false,true,true,true))return false;
    ++local;
  }
  {
    auto channel=Channel::create_fixture(guid);
    if(!channel)return false;
    auto relay=channel->take_relay();auto wake=w::new_event();
    auto observer=std::make_unique<FixedCarrierResidentObserver>(channel);
    if(!relay||!wake.valid()||!observer->begin(wake.get())||
       !relay->advance(Stage::starting,Stage::attached))return false;
    observer.reset();
    // Only local observer notification retired; no STOP or provider action.
    if(channel->stage()!=Stage::attached||!w::wait_exact(relay->stop_event(),0,WAIT_TIMEOUT)||
       channel->retire_local()||!wake.close())return false;
    relay.reset();++active_disconnect;
  }
  return authority_changes==8&&authority_refusals==4&&key_refusals==70&&fixed_refusals==43&&
      numeric_refusals==22&&digest_refusals==6&&relational==12&&framing==4&&side_refusals==9&&
      page_refusals==3&&local==16&&active_disconnect==1;
}
} // namespace flitzfs::detail::h10_c1

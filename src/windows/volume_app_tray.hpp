#pragma once

namespace flitzfs::detail {

class TrayRegistration final {
 public:
  bool establish(auto add,auto set_version,auto erase) noexcept {
    state_=add()?State::registered:State::absent;
    if(registered()) {
      if(set_version())state_=State::usable;
      else remove(erase);
    }
    return usable();
  }

  void remove(auto erase) noexcept {
    if(!registered())return;
    state_=State::registered;
    if(erase())state_=State::absent;
  }

  void shell_restarted() noexcept {state_=State::absent;}
  bool registered() const noexcept {return state_!=State::absent;}
  bool usable() const noexcept {return state_==State::usable;}

 private:
  // An icon whose version setup or removal failed still needs cleanup.
  enum class State {absent,registered,usable};
  State state_=State::absent;
};

} // namespace flitzfs::detail

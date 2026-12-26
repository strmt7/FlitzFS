#pragma once
#include <windows.h>
#include <cstdint>
#include <filesystem>
#include <string>

namespace flitzfs {
enum class VolumeFileAction { create_new, open_existing };
enum class VolumeFileKind { legacy_volume, fixed_carrier };
struct VolumeFileRequest {
  VolumeFileAction action;
  std::filesystem::path path;
  // Existing aggregate callers retain the legacy route. The fixed carrier is
  // a distinct format, never a fallback for an old .flfs volume.
  VolumeFileKind kind=VolumeFileKind::legacy_volume;
};

// The fixed-carrier route is intentionally a separate resident-worker observer
// interface. The separately held supervisor, not this application controller,
// owns the provider, backing handles and native retirement.
// A factory may construct/connect an observer only, never begin native work.
// Calls here must be bounded and nonblocking with respect to native work;
// false means admission/transport is uncertain, not proven rollback. Destruction
// disconnects the local observer only: never request detach, terminate a worker,
// delete/release backing or claim retirement. No shipping implementation yet.
enum class FixedCarrierObserverState { starting, attached, retiring, retired, unknown };
struct FixedCarrierObserverSnapshot {
  FixedCarrierObserverState state=FixedCarrierObserverState::unknown;
  std::wstring volume_location;
  std::int32_t status=0;
  // Attached only: the exact local fixed-drive root, separately checked by
  // the held supervisor against volume_location. Never a path fallback.
  std::wstring local_root;
};
class FixedCarrierObserver {
 public:
  virtual ~FixedCarrierObserver()=default;
  virtual bool begin(HANDLE state_changed) noexcept=0;
  virtual bool request_retirement() noexcept=0;
  // 'retired' is reserved for the held, independently observed one-shot worker
  // receipt with exact cold checkpoint. No inference from path disappearance,
  // elapsed time, connection loss, process exit alone or a native API status.
  virtual FixedCarrierObserverSnapshot observe()=0;
};

enum class VolumeAttachmentState { unavailable, empty, starting, attached, detached, blocked };
struct VolumeAttachmentView {
  VolumeAttachmentState state=VolumeAttachmentState::unavailable;
  std::wstring location;
  std::int32_t status=0;
  bool persistent=false;
  bool integrity_warning=false;
  std::wstring backing_path;
  bool mount_path_check_available=false;
  bool fixed_carrier=false;
  // Fixed attached views expose the checked local root in location and the
  // matching immutable volume GUID separately. Other states expose neither.
  std::wstring fixed_volume_guid;
  bool operator==(const VolumeAttachmentView&) const = default;
  bool retained() const noexcept {
    return state!=VolumeAttachmentState::unavailable && state!=VolumeAttachmentState::empty;
  }
  bool can_request_detach() const noexcept {
    return state==VolumeAttachmentState::attached ||
        (state==VolumeAttachmentState::blocked && mount_path_check_available);
  }
};

// Owned and called only by the volume application worker. The notification
// handle survives this backend and every native session that uses it.
class VolumeAttachment {
 public:
  virtual ~VolumeAttachment()=default;
  virtual bool retains_volume() const noexcept=0;
  virtual VolumeAttachmentView refresh()=0;
  virtual void attach(HANDLE state_changed)=0;
  virtual void detach()=0;
  virtual void discard()=0;
};
}

#include "protected_stripe_image.hpp"
#include "store_read_scope.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <new>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace flitzfs::detail {
namespace {
using Bytes=std::vector<std::byte>;
using Layout=ProtectedStripeLayout;
constexpr std::uint64_t stripe_data_units=kProtectedStripeDataUnits,minimum_unit=4096;
constexpr std::size_t root_bytes=128,descriptor_hashes=64;
constexpr std::size_t packed_descriptor_bytes=descriptor_hashes+(stripe_data_units+1)*Digest{}.size();
static_assert(packed_descriptor_bytes<=minimum_unit);
constexpr std::string_view root_magic="FLTXSP01",compact_root_magic="FLTXSP02",packed_root_magic="FLTXSP03";
constexpr std::string_view descriptor_magic="FLTXSD01";
constexpr auto maximum_io=static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());

[[noreturn]] void fail(const char* why) {throw std::runtime_error(why);}

std::uint64_t get64(std::span<const std::byte> bytes,std::size_t offset) noexcept {
  std::uint64_t result=0;
  for(unsigned i=0;i<8;++i)result|=std::to_integer<std::uint64_t>(bytes[offset+i])<<(8*i);
  return result;
}
void put64(std::span<std::byte> bytes,std::size_t offset,std::uint64_t value) noexcept {
  for(unsigned i=0;i<8;++i)bytes[offset+i]=static_cast<std::byte>((value>>(8*i))&255);
}
template<std::size_t N>std::array<std::byte,N> field(std::span<const std::byte> bytes,std::size_t offset) {
  std::array<std::byte,N> result{};
  std::copy_n(bytes.subspan(offset,N).begin(),N,result.begin());
  return result;
}
void write_magic(std::span<std::byte> bytes,std::string_view magic) {
  std::ranges::copy(std::as_bytes(std::span(magic)),bytes.begin());
}
bool has_magic(std::span<const std::byte> bytes,std::string_view magic) {
  return std::ranges::equal(bytes.first(magic.size()),std::as_bytes(std::span(magic)));
}
bool zero(std::span<const std::byte> bytes) {
  return std::ranges::all_of(bytes,[](auto b){return b==std::byte{};});
}
void write_checksum(std::span<std::byte> bytes) noexcept {
  const auto digest=record_digest(bytes.first(bytes.size()-Digest{}.size()));
  std::ranges::copy(digest,bytes.end()-digest.size());
}
bool matches_checksum(std::span<const std::byte> bytes) noexcept {
  const auto offset=bytes.size()-Digest{}.size();
  return field<32>(bytes,offset)==record_digest(bytes.first(offset));
}
std::uint64_t blocks(const Layout& layout) noexcept {
  return 1+(layout.logical_bytes-1)/layout.unit;
}
std::uint64_t stripes(const Layout& layout) noexcept {
  return 1+(blocks(layout)-1)/stripe_data_units;
}
bool packs_descriptors(const Layout& layout) noexcept {
  return layout.format==ProtectedStripeFormat::packed_descriptors;
}
std::uint64_t descriptors_per_unit(const Layout& layout) noexcept {
  return packs_descriptors(layout)?layout.unit/packed_descriptor_bytes:1;
}
Layout make_layout(StoreIdentity id,std::uint64_t logical,std::uint64_t unit,std::uint64_t limit,
    ProtectedStripeFormat format) {
  if(id==StoreIdentity{} || !logical || limit>maximum_io ||
      unit<minimum_unit || unit>kStoreCommitUnit || !std::has_single_bit(unit))
    fail("invalid protected image geometry");
  if(format==ProtectedStripeFormat::compact_roots && unit==kStoreCommitUnit)format=ProtectedStripeFormat::legacy;
  Layout layout{id,logical,0,unit,format==ProtectedStripeFormat::legacy?kStoreCommitUnit:unit,format};
  const auto prefix=2*layout.root_slot_bytes;
  if(limit<prefix)fail("protected image capacity");
  const auto stripe_count=stripes(layout);
  const auto data=blocks(layout),extra=stripe_count+1+(stripe_count-1)/descriptors_per_unit(layout);
  const auto available=(limit-prefix)/unit;
  if(data>available || extra>available-data)fail("protected image capacity");
  layout.physical_bytes=prefix+(data+extra)*unit;
  return layout;
}

void read_backing(const StoreByteIo& io,std::uint64_t offset,std::span<std::byte> bytes) {
  StoreCaptureReadScope::require_active();
  io.read_exact(offset,bytes);
  StoreCaptureReadScope::require_active();
}
bool read_copy(const StoreByteIo& io,std::uint64_t offset,std::span<std::byte> bytes) {
  try {read_backing(io,offset,bytes);return true;}
  catch(const std::bad_alloc&){throw;}
  catch(const StoreCaptureInterrupted&){throw;}
  catch(const std::exception&){return false;}
}
std::array<std::byte,root_bytes> make_root(const Layout& layout) {
  std::array<std::byte,root_bytes> root{};
  write_magic(root,packs_descriptors(layout)?packed_root_magic:
      layout.format==ProtectedStripeFormat::compact_roots?compact_root_magic:root_magic);
  put64(root,8,layout.unit);
  put64(root,16,layout.logical_bytes);
  put64(root,24,layout.physical_bytes);
  std::ranges::copy(layout.identity,root.begin()+32);
  write_checksum(root);
  return root;
}
std::optional<Layout> read_root(const StoreByteIo& io,std::uint64_t offset,std::uint64_t limit,bool probing=false) {
  std::array<std::byte,root_bytes> root{};
  if(offset>io.extent() || root.size()>io.extent()-offset)return {};
  if(!read_copy(io,offset,root) || !matches_checksum(root))return {};
  if(probing && !has_magic(root,"FLTXSP"))return {};
  const auto unit=get64(root,8);
  const bool compact=has_magic(root,compact_root_magic),legacy=has_magic(root,root_magic),
      packed=has_magic(root,packed_root_magic);
  const auto spacing=compact || packed?unit:kStoreCommitUnit;
  if(probing && (compact || legacy || packed) && offset!=spacing)return {};
  if((!legacy && !compact && !packed) || (compact && unit>=kStoreCommitUnit) || (offset && offset!=spacing) ||
      !zero(std::span(root).subspan(48,48)))
    fail("unsupported intact protected image root");
  const auto format=packed?ProtectedStripeFormat::packed_descriptors:
      compact?ProtectedStripeFormat::compact_roots:ProtectedStripeFormat::legacy;
  const auto candidate=make_layout(field<16>(root,32),get64(root,16),unit,limit,format);
  if(candidate.physical_bytes!=get64(root,24) || candidate.physical_bytes!=io.extent())
    fail("protected image root extent differs");
  return candidate;
}
std::pair<Layout,bool> load_roots(const StoreByteIo& io,std::uint64_t limit) {
  if(io.extent()<2*minimum_unit || io.extent()>limit)fail("protected image extent");
  const auto first=read_root(io,0,limit);
  std::optional<Layout> second;
  if(first)second=read_root(io,first->root_slot_bytes,limit);
  else {
    for(auto offset=minimum_unit;offset<=kStoreCommitUnit;offset*=2) {
      if(auto recovered=read_root(io,offset,limit,true)) {
        if(second)fail("ambiguous protected image peer");
        second=std::move(recovered);
      }
    }
  }
  if(!first && !second)fail("no protected image recovery root");
  if(first && second && *first!=*second)fail("conflicting protected image roots");
  return {first?*first:*second,!(first && second)};
}
void merge_xor(std::span<std::byte> output,std::span<const std::byte> input) noexcept {
  for(std::size_t i=0;i<output.size();++i)output[i]^=input[i];
}
struct Stripe {
  const Layout& layout;
  std::uint64_t index;
  std::uint64_t first_data() const noexcept {return index*stripe_data_units;}
  std::uint64_t count() const noexcept {return (std::min)(stripe_data_units,blocks(layout)-first_data());}
  std::uint64_t data_at(std::uint64_t slot) const noexcept {
    return 2*layout.root_slot_bytes+
        (index*(stripe_data_units+1)+index/descriptors_per_unit(layout)+slot)*layout.unit;
  }
  std::uint64_t parity_at() const noexcept {return data_at(count()+!packs_descriptors(layout));}
  std::size_t descriptor_bytes() const noexcept {return packs_descriptors(layout)?packed_descriptor_bytes:layout.unit;}
  std::uint64_t descriptor_offset() const noexcept {
    return index%descriptors_per_unit(layout)*packed_descriptor_bytes;
  }
  std::uint64_t descriptor_at() const noexcept {
    if(!packs_descriptors(layout))return data_at(count());
    const auto slots=descriptors_per_unit(layout);
    const auto end=(std::min)(stripes(layout),(index/slots+1)*slots);
    return Stripe{layout,end-1}.parity_at()+layout.unit+descriptor_offset();
  }
  bool ends_descriptor_unit() const noexcept {
    return packs_descriptors(layout) && (index+1==stripes(layout) || (index+1)%descriptors_per_unit(layout)==0);
  }
  std::uint64_t logical_at(std::uint64_t slot) const noexcept {return (first_data()+slot)*layout.unit;}
  std::uint64_t logical_size(std::uint64_t slot) const noexcept {
    return (std::min)(layout.unit,layout.logical_bytes-logical_at(slot));
  }
};

void initialize_descriptor(std::span<std::byte> descriptor,const Stripe& stripe) {
  std::ranges::fill(descriptor,std::byte{});
  write_magic(descriptor,descriptor_magic);
  put64(descriptor,8,stripe.index);
  std::ranges::copy(stripe.layout.identity,descriptor.begin()+16);
  put64(descriptor,32,stripe.count());
}
bool valid_descriptor(std::span<const std::byte> bytes,const Stripe& stripe) {
  const auto end=descriptor_hashes+stripe.count()*Digest{}.size();
  return matches_checksum(bytes) && has_magic(bytes,descriptor_magic) && get64(bytes,8)==stripe.index &&
      field<16>(bytes,16)==stripe.layout.identity && get64(bytes,32)==stripe.count() &&
      zero(bytes.subspan(40,24)) && zero(bytes.subspan(end,bytes.size()-end-Digest{}.size()));
}
Digest data_digest(std::span<const std::byte> descriptor,std::uint64_t slot) {
  return field<32>(descriptor,descriptor_hashes+slot*Digest{}.size());
}
bool check_data(std::span<const std::byte> bytes,std::span<const std::byte> descriptor,std::uint64_t slot) noexcept {
  return record_digest(bytes)==data_digest(descriptor,slot);
}
bool read_descriptor(const StoreByteIo& io,const Stripe& stripe,std::span<std::byte> descriptor,
    std::span<std::byte> scratch={},std::span<std::byte> audit_parity={}) {
  auto record=descriptor.first(stripe.descriptor_bytes());
  const auto padding=descriptor.subspan(record.size());
  std::ranges::fill(padding,std::byte{});
  if(read_copy(io,stripe.descriptor_at(),record) && valid_descriptor(record,stripe))return false;
  read_backing(io,stripe.parity_at(),descriptor);
  const bool audit=!audit_parity.empty();
  if(audit)std::ranges::copy(descriptor,audit_parity.begin());
  std::array<Digest,kProtectedStripeDataUnits> observed{};
  Bytes temporary;
  if(scratch.empty()) {
    temporary.resize(stripe.layout.unit);
    scratch=temporary;
  }
  for(std::uint64_t i=0;i<stripe.count();++i) {
    read_backing(io,stripe.data_at(i),scratch);
    if(audit) {
      if(!zero(scratch.subspan(stripe.logical_size(i))))fail("protected image nonzero tail");
      observed[i]=record_digest(scratch);
    }
    merge_xor(descriptor,scratch);
  }
  if(!valid_descriptor(record,stripe) || !zero(padding))fail("unrecoverable protected stripe descriptor");
  if(audit) {
    // The restored descriptor checks the same data used for reconstruction.
    for(std::uint64_t i=0;i<stripe.count();++i)
      if(observed[i]!=data_digest(descriptor,i))fail("damaged data in protected image verification");
    if(!read_copy(io,stripe.parity_at(),scratch) || !std::ranges::equal(scratch,audit_parity))
      fail("damaged parity in protected image verification");
  }
  return true;
}
void recover_data(const StoreByteIo& io,const Stripe& stripe,std::uint64_t missing,
    std::span<const std::byte> descriptor,std::span<std::byte> bytes,std::span<std::byte> scratch) {
  read_backing(io,stripe.parity_at(),bytes);
  merge_xor(bytes,descriptor);
  for(std::uint64_t i=0;i<stripe.count();++i) {
    if(i==missing)continue;
    read_backing(io,stripe.data_at(i),scratch);
    if(!check_data(scratch,descriptor,i))fail("more than one protected data unit is unavailable");
    merge_xor(bytes,scratch);
  }
  if(!check_data(bytes,descriptor,missing))fail("unrecoverable protected data unit");
}
struct StripeBuffers {
  explicit StripeBuffers(std::size_t unit):descriptor(unit),payload(2*unit),parity(unit) {}
  Bytes descriptor,payload,parity;
};

// Verify a newly written stripe against its source before publishing any root.
void verify_new_stripe(const StoreByteIo& stored,const Stripe& stripe,StripeBuffers& buffers,
    const StoreByteIo& source) {
  auto& [descriptor,payload,parity]=buffers;
  const auto unit=stripe.layout.unit;
  if(read_descriptor(stored,stripe,descriptor,std::span(payload).first(unit)))
    fail("damaged descriptor in newly sealed image");
  std::ranges::copy(descriptor,parity.begin());
  // Retain the checked digests so the descriptor buffer can hold each source unit.
  std::array<Digest,kProtectedStripeDataUnits> checksums;
  for(std::uint64_t slot=0;slot<stripe.count();++slot)checksums[slot]=data_digest(descriptor,slot);
  for(std::uint64_t i=0;i<stripe.count();) {
    const auto units=(std::min)(std::uint64_t{2},stripe.count()-i);
    const auto records=std::span(payload).first(units*unit);
    const bool paired=units==2 && read_copy(stored,stripe.data_at(i),records);
    for(std::uint64_t at=0;at<units;++at) {
      const auto slot=i+at;
      const auto data=records.subspan(at*unit,unit);
      if((!paired && !read_copy(stored,stripe.data_at(slot),data)) || record_digest(data)!=checksums[slot])
        fail("damaged data in protected image verification");
      const auto length=stripe.logical_size(slot);
      if(!zero(data.subspan(length)))fail("protected image nonzero tail");
      auto source_bytes=std::span(descriptor).first(length);
      source.read_exact(stripe.logical_at(slot),source_bytes);
      if(!std::ranges::equal(source_bytes,data.first(length)))fail("new protected image differs from the source");
      merge_xor(parity,data);
    }
    i+=units;
  }
  if(!read_copy(stored,stripe.parity_at(),descriptor) || !std::ranges::equal(descriptor,parity))
    fail("damaged parity in protected image verification");
}

bool verify_stripe(const StoreByteIo& stored,const Stripe& stripe,StripeBuffers& buffers) {
  auto& [descriptor,payload,parity]=buffers;
  auto data=std::span(payload).first(stripe.layout.unit);
  auto scratch=std::span(payload).last(stripe.layout.unit);
  if(read_descriptor(stored,stripe,descriptor,scratch,parity))return true;
  bool damaged=false;
  std::ranges::copy(descriptor,parity.begin());
  const auto account=[&](std::uint64_t slot,std::span<const std::byte> bytes) {
    if(!zero(bytes.subspan(stripe.logical_size(slot))))fail("protected image nonzero tail");
    merge_xor(parity,bytes);
  };
  const auto audit_one=[&](std::uint64_t slot) {
    if(!read_copy(stored,stripe.data_at(slot),data) || !check_data(data,descriptor,slot)) {
      if(damaged)fail("damaged data in protected image verification");
      recover_data(stored,stripe,slot,descriptor,data,scratch);
      damaged=true;
    }
    account(slot,data);
  };
  for(std::uint64_t i=0;i<stripe.count();) {
    if(i+1==stripe.count()) {
      audit_one(i);
      ++i;
      continue;
    }
    // Both contiguous units keep their own digest and tail check. If the
    // combined read fails, verify individual units to identify a lost one.
    if(read_copy(stored,stripe.data_at(i),payload)) {
      const auto first_valid=check_data(data,descriptor,i);
      const auto second_valid=check_data(scratch,descriptor,i+1);
      if(first_valid && second_valid) {
        account(i,data);
        account(i+1,scratch);
      }else {
        if(damaged || (!first_valid && !second_valid))fail("damaged data in protected image verification");
        const auto missing=first_valid?i+1:i;
        const auto checked=first_valid?data:scratch;
        const auto failed=first_valid?scratch:data;
        // Recovery uses the checked half as scratch after accounting for it.
        account(first_valid?i:i+1,checked);
        recover_data(stored,stripe,missing,descriptor,failed,checked);
        account(missing,failed);
        damaged=true;
      }
    }else {
      audit_one(i);
      audit_one(i+1);
    }
    i+=2;
  }
  if(!read_copy(stored,stripe.parity_at(),scratch) || !std::ranges::equal(scratch,parity)) {
    if(damaged)fail("damaged parity in protected image verification");
    damaged=true;
  }
  return damaged;
}
} // namespace

struct ProtectedStripeImage::Lease {
  StoreByteIo& io;
  Lease(StoreByteIo& backing,bool writable):io(backing) {
    if(!(writable?io.acquire_writer():io.acquire_exclusive_use()))fail("protected image backing is already owned");
  }
  ~Lease(){io.release_writer();}
  Lease(const Lease&)=delete;
  Lease& operator=(const Lease&)=delete;
};
ProtectedStripeImage::ProtectedStripeImage(std::shared_ptr<StoreByteIo> backing,Layout layout,
    std::uint64_t maximum,bool degraded):backing_(std::move(backing)),layout_(layout),
    physical_limit_(maximum),degraded_(degraded) {}

std::uint64_t ProtectedStripeImage::projected_occupied(StoreIdentity id,std::uint64_t logical,
    std::uint32_t failure_unit,std::uint64_t physical_limit,ProtectedStripeFormat format) {
  return make_layout(id,logical,(std::max<std::uint64_t>)(minimum_unit,failure_unit),
      physical_limit,format).physical_bytes;
}
std::shared_ptr<ProtectedStripeImage> ProtectedStripeImage::open(std::shared_ptr<StoreByteIo> backing,
    std::uint64_t physical_limit) {
  if(!backing)fail("missing protected image backing");
  const auto [layout,degraded]=load_roots(*backing,physical_limit);
  return std::shared_ptr<ProtectedStripeImage>(
      new ProtectedStripeImage(std::move(backing),layout,physical_limit,degraded));
}
struct ProtectedStripeImage::SealWork::Impl {
  enum class Phase { reserve,copy,flush,verify,first_root,second_root,ready };

  static Layout prepare_layout(const StoreByteIo& source,const StoreByteIo& output,
      StoreIdentity id,std::uint64_t maximum,ProtectedStripeFormat format) {
    if(output.extent() || !valid_store_io_contract(output.contract()))
      fail("protected image requires an empty qualified target");
    return make_layout(id,source.extent(),(std::max<std::uint64_t>)(minimum_unit,output.contract().write_failure_unit_bytes),
        maximum,format);
  }
  Impl(std::shared_ptr<StoreByteIo> source,std::shared_ptr<StoreByteIo> target,StoreIdentity id,std::uint64_t maximum,
      ProtectedStripeFormat format)
      :input(std::move(source)),output(std::move(target)),input_lease(*input,false),output_lease(*output,true),
       limit(maximum),layout(prepare_layout(*input,*output,id,maximum,format)),buffers(layout.unit),
       descriptor_unit(packs_descriptors(layout)?layout.unit:0) {}

  void copy_stripe(const Stripe& stripe) {
    auto& [descriptor,payload,parity]=buffers;
    initialize_descriptor(descriptor,stripe);
    std::ranges::fill(parity,std::byte{});
    // Copy adjacent private data units together. The same two units serve
    // as separate data and scratch buffers during independent verification.
    for(std::uint64_t i=0;i<stripe.count();) {
      const auto units=(std::min)(std::uint64_t{2},stripe.count()-i);
      const auto records=std::span(payload).first(units*layout.unit);
      const auto offset=stripe.logical_at(i);
      const auto length=(std::min)(units*layout.unit,layout.logical_bytes-offset);
      input->read_exact(offset,records.first(length));
      std::ranges::fill(records.subspan(length),std::byte{});
      for(std::uint64_t at=0;at<units;++at) {
        const auto data=records.subspan(at*layout.unit,layout.unit);
        std::ranges::copy(record_digest(data),std::span(descriptor).subspan(descriptor_hashes+(i+at)*Digest{}.size(),Digest{}.size()).begin());
        merge_xor(parity,data);
      }
      output->write_exact(stripe.data_at(i),records);
      i+=units;
    }
    const auto record=std::span(descriptor).first(stripe.descriptor_bytes());
    write_checksum(record);
    merge_xor(parity,descriptor);
    if(packs_descriptors(layout)) {
      const auto offset=stripe.descriptor_offset();
      if(!offset)std::ranges::fill(descriptor_unit,std::byte{});
      std::ranges::copy(record,std::span(descriptor_unit).subspan(offset,record.size()).begin());
    }else output->write_exact(stripe.descriptor_at(),descriptor);
    output->write_exact(stripe.parity_at(),parity);
    if(stripe.ends_descriptor_unit())output->write_exact(stripe.parity_at()+layout.unit,descriptor_unit);
  }

  bool step() {
    const auto contract=output->contract();
    if(!valid_store_io_contract(contract) || contract.write_failure_unit_bytes>layout.unit)
      fail("protected image contract changed during sealing");
    switch(phase) {
      case Phase::reserve: {
        output->admit_write(2*layout.root_slot_bytes);
        const Bytes reservation(layout.root_slot_bytes);
        output->write_exact(0,reservation);
        output->write_exact(layout.root_slot_bytes,reservation);
        phase=Phase::copy;
        break;
      }
      case Phase::copy: {
        const Stripe stripe{layout,next_stripe};
        output->admit_write(stripe.parity_at()+(1+stripe.ends_descriptor_unit())*layout.unit);
        copy_stripe(stripe);
        if(++next_stripe==stripes(layout))phase=Phase::flush;
        break;
      }
      case Phase::flush:
        output->flush();
        if(output->extent()!=layout.physical_bytes || input->extent()!=layout.logical_bytes ||
            !valid_store_io_contract(output->contract()) || output->contract().write_failure_unit_bytes>layout.unit)
          fail("protected image backing changed during sealing");
        next_stripe=0;
        phase=Phase::verify;
        break;
      case Phase::verify:
        verify_new_stripe(*output,{layout,next_stripe++},buffers,*input);
        if(next_stripe==stripes(layout))phase=Phase::first_root;
        break;
      case Phase::first_root:
        output->write_exact(0,make_root(layout));
        output->flush();
        phase=Phase::second_root;
        break;
      case Phase::second_root:
        output->write_exact(layout.root_slot_bytes,make_root(layout));
        output->flush();
        published=ProtectedStripeImage::open(output,limit);
        if(published->layout_!=layout || published->degraded())fail("protected image publication did not verify");
        phase=Phase::ready;
        break;
      case Phase::ready:
        break;
    }
    return phase==Phase::ready;
  }

  std::shared_ptr<StoreByteIo> input,output;
  Lease input_lease,output_lease;
  std::uint64_t limit;
  Layout layout;
  StripeBuffers buffers;
  Bytes descriptor_unit;
  std::uint64_t next_stripe=0;
  Phase phase=Phase::reserve;
  std::shared_ptr<ProtectedStripeImage> published;
};

ProtectedStripeImage::SealWork::SealWork(std::unique_ptr<Impl> value) noexcept:impl_(std::move(value)) {}
ProtectedStripeImage::SealWork::SealWork(SealWork&&) noexcept=default;
ProtectedStripeImage::SealWork& ProtectedStripeImage::SealWork::operator=(SealWork&&) noexcept=default;
ProtectedStripeImage::SealWork::~SealWork()=default;

ProtectedStripeImage::SealWork ProtectedStripeImage::begin_seal(std::shared_ptr<StoreByteIo> source,
    std::shared_ptr<StoreByteIo> target,StoreIdentity id,std::uint64_t physical_limit,ProtectedStripeFormat format) {
  if(!source || !target || source==target)fail("protected sealing requires separate owned backings");
  return SealWork(std::make_unique<SealWork::Impl>(std::move(source),std::move(target),id,physical_limit,format));
}
bool ProtectedStripeImage::SealWork::advance() {
  if(!impl_)fail("protected sealing is unavailable");
  try {return impl_->step();}
  catch(...){impl_.reset();throw;}
}
bool ProtectedStripeImage::SealWork::can_continue_preparation() const noexcept {
  return impl_ && (impl_->phase==Impl::Phase::copy || impl_->phase==Impl::Phase::verify);
}
std::shared_ptr<ProtectedStripeImage> ProtectedStripeImage::SealWork::finish() {
  if(!impl_ || !impl_->published)fail("protected sealing is incomplete");
  auto result=std::move(impl_->published);
  impl_.reset();
  return result;
}

std::shared_ptr<ProtectedStripeImage> ProtectedStripeImage::seal(std::shared_ptr<StoreByteIo> source,
    std::shared_ptr<StoreByteIo> target,StoreIdentity id,std::uint64_t physical_limit,ProtectedStripeFormat format) {
  auto build=begin_seal(std::move(source),std::move(target),id,physical_limit,format);
  while(!build.advance()) {}
  return build.finish();
}
Digest ProtectedStripeImage::data_checksum(std::uint64_t index,std::uint64_t slot,
    std::uint64_t cache_generation) const {
  {
    std::lock_guard lock(cache_mutex_);
    const auto hit=std::ranges::find(checked_,index,&CheckedStripe::stripe);
    if(cache_generation==cache_generation_ && hit!=checked_.end()) {
      std::rotate(checked_.begin(),hit,hit+1);
      return checked_.front().checksums[slot];
    }
  }

  const Stripe stripe{layout_,index};
  Bytes descriptor(layout_.unit);
  if(read_descriptor(*backing_,stripe,descriptor))degraded_.store(true,std::memory_order_release);
  CheckedStripe loaded{index};
  for(std::uint64_t i=0;i<stripe.count();++i)loaded.checksums[i]=data_digest(descriptor,i);
  {
    std::lock_guard lock(cache_mutex_);
    if(cache_generation==cache_generation_ && std::ranges::find(checked_,index,&CheckedStripe::stripe)==checked_.end()) {
      std::move_backward(checked_.begin(),checked_.end()-1,checked_.end());
      checked_.front()=loaded;
    }
  }
  return loaded.checksums[slot];
}
void ProtectedStripeImage::read_block(std::uint64_t block,std::size_t first,std::span<std::byte> output) const {
  StoreCaptureReadScope::require_active();
  std::uint64_t generation;
  {
    std::lock_guard lock(cache_mutex_);
    const auto hit=std::ranges::find(blocks_,block,&CheckedBlock::ordinal);
    if(hit!=blocks_.end()) {
      std::ranges::copy(std::span(hit->bytes).subspan(first,output.size()),output.begin());
      std::rotate(blocks_.begin(),hit,hit+1);
      return;
    }
    generation=cache_generation_;
  }

  const Stripe stripe{layout_,block/stripe_data_units};
  const auto slot=block%stripe_data_units;
  const auto expected=data_checksum(stripe.index,slot,generation);
  Bytes data(layout_.unit);
  if(!read_copy(*backing_,stripe.data_at(slot),data) || record_digest(data)!=expected) {
    Bytes descriptor(layout_.unit),scratch(layout_.unit);
    (void)read_descriptor(*backing_,stripe,descriptor,scratch);
    if(data_digest(descriptor,slot)!=expected)fail("protected stripe descriptor changed");
    recover_data(*backing_,stripe,slot,descriptor,data,scratch);
    degraded_.store(true,std::memory_order_release);
  }
  std::ranges::copy(std::span(data).subspan(first,output.size()),output.begin());
  {
    std::lock_guard lock(cache_mutex_);
    if(generation==cache_generation_ && std::ranges::find(blocks_,block,&CheckedBlock::ordinal)==blocks_.end()) {
      auto& victim=blocks_.back();
      victim.bytes.swap(data);
      victim.ordinal=block;
      std::rotate(blocks_.begin(),blocks_.end()-1,blocks_.end());
    }
  }
}

void ProtectedStripeImage::read_exact(std::uint64_t offset,std::span<std::byte> output) const {
  if(offset>extent() || output.size()>extent()-offset)fail("protected image read outside logical bounds");
  while(!output.empty()) {
    const auto first=offset%layout_.unit;
    const auto length=(std::min<std::uint64_t>)(output.size(),layout_.unit-first);
    read_block(offset/layout_.unit,first,output.first(length));
    output=output.subspan(length);
    offset+=length;
  }
}
void ProtectedStripeImage::verify_stripes() const {
  StripeBuffers buffers(layout_.unit);
  for(std::uint64_t n=0;n<stripes(layout_);++n) {
    if(verify_stripe(*backing_,{layout_,n},buffers))degraded_.store(true,std::memory_order_release);
  }
}
void ProtectedStripeImage::verify_all() const {
  {
    std::lock_guard lock(cache_mutex_);
    ++cache_generation_;
    checked_.fill({});
    for(auto& block:blocks_)block.ordinal=UINT64_MAX;
  }
  const auto [checked,damaged]=load_roots(*backing_,physical_limit_);
  if(checked!=layout_)fail("protected image roots changed");
  if(damaged)degraded_.store(true,std::memory_order_release);
  verify_stripes();
}
void ProtectedStripeImage::write_exact(std::uint64_t,std::span<const std::byte>) {fail("protected image is immutable");}
void ProtectedStripeImage::admit_write(std::uint64_t) {fail("protected image is immutable");}
void ProtectedStripeImage::flush() {fail("protected image is immutable");}

}

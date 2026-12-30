#include "p1_ready_go_fixture17_authority_r0.hpp"
#include "clean_file_core.hpp"
#include "clean_generation_recovery.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>

namespace fx = flitzfs::p1_fixture17;
namespace cg = flitzfs::clean_generation;
namespace core = flitzfs::clean_product;
namespace recovery = cg::recovery;

namespace {
void need(bool good) {
    if (!good)
        throw std::runtime_error("NEW17_AUTHORITY_HOLD");
}
bool same(cg::View a, cg::View b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), b.end());
}
std::string digest_text(const cg::Digest& value) {
    constexpr std::string_view hex = "0123456789abcdef";
    std::string out;
    out.reserve(64U);
    for (const auto b : value) {
        out.push_back(hex[b >> 4U]);
        out.push_back(hex[b & 15U]);
    }
    return out;
}
cg::Digest text_hash(std::string_view text) {
    return cg::sha256(cg::View(reinterpret_cast<const cg::Byte*>(text.data()), text.size()));
}
std::string narrow_hex(const fx::Text64& row) {
    need(row.extent <= row.body.size());
    return std::string(row.body.data(),row.extent);
}
std::string op_text(fx::Op op) {
    switch (op) {
        case fx::Op::create: return "create";
        case fx::Op::inspect: return "inspect";
        case fx::Op::restore: return "restore";
    }
    throw std::runtime_error("NEW17_OP");
}
void file_wires() {
    std::size_t files=0U, bytes=0U;
    for (std::size_t i=0U;i<fx::role_count;++i) {
        const auto b=fx::body(i);
        if (fx::roles[i].directory) {
            need(!b);
            continue;
        }
        need(b && b->size()==fx::roles[i].extent && cg::sha256(*b)==fx::roles[i].body);
        ++files;
        bytes+=b->size();
    }
    need(files==20U && bytes==132992U);
    const cg::Digest zero{};
    for (std::size_t i=0U;i<3U;++i) {
        const auto in=fx::body(9U+i);
        const auto manifest=fx::body(17U+3U*i);
        const auto payload=fx::body(18U+3U*i);
        const auto commit=fx::body(19U+3U*i);
        need(in && manifest && payload && commit);
        const auto candidate=core::build_candidate(*in,1U,zero);
        // Actual first-party portable encoder vs independently frozen bytes;
        // the commit is already externally pinned, not issued with fake I/O.
        need(same(candidate.manifest,*manifest) && same(candidate.payload,*payload));
        const auto expected=fx::roles[19U+3U*i].body;
        const auto r=recovery::decode(*commit,expected);
        need(r.generation==1U && r.logical==in->size() &&
             r.manifest_extent==manifest->size() && r.payload_extent==payload->size() &&
             r.manifest_sha==cg::sha256(*manifest) && r.payload_sha==cg::sha256(*payload) &&
             r.previous_commit==zero && r.previous_manifest==zero);
        const auto decoded=core::open_candidate(*manifest,*payload,
            core::ExpectedAnchor{1U,r.manifest_sha,zero});
        need(decoded.size()==in->size());
        for (std::size_t pos=0U;pos<in->size();) {
            const auto count=std::min(cg::chunk_bytes,in->size()-pos);
            const auto out=core::read_range(decoded,pos,count);
            need(same(out,in->subspan(pos,count)));
            pos+=count;
        }
    }
    const auto corrupt_commit=fx::body(14U), corrupt=fx::body(13U), original=fx::body(21U);
    need(corrupt_commit && corrupt && original && corrupt->size()==original->size());
    const auto rec=recovery::decode(*corrupt_commit,fx::roles[14U].body);
    need(cg::sha256(*corrupt)!=rec.payload_sha &&
         cg::sha256(*original)==rec.payload_sha &&
         (*corrupt)[0U]==static_cast<cg::Byte>((*original)[0U]^1U) &&
         std::equal(corrupt->begin()+1,corrupt->end(),original->begin()+1,original->end()));
    // Independent EMPTY wire/stream matches the old fixed18 hash authority;
    // no authority is inferred for the other historical input bytes.
    need(fx::roles[17U].body==fx::model::roles[18U].body &&
         fx::roles[19U].body==fx::model::roles[20U].body &&
         fx::steps[0U].out==fx::model::steps[0U].out);
}
void step_shape() {
    constexpr std::wstring_view root=L"C:\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef";
    constexpr std::wstring_view image=L"C:\\flitz-private.exe";
    constexpr std::string_view empty_sha="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
    constexpr std::array<std::string_view,8U> reasons{{
        "CLEAN_WIN_DIRECTORY_CREATE_NEW","CORE_OR_ALLOCATION","CORE_OR_ALLOCATION",
        "CLEAN_WIN_RESTORE_TARGET_EXISTS_OR_UNKNOWN","CLEAN_WIN_OPEN","CLEAN_WIN_BUNDLE_RELATION",
        "CLEAN_WIN_BUNDLE_RELATION","CLEAN_WIN_DIGEST_TEXT"}};
    fx::Mask prior=fx::initial_mask;
    std::size_t stdout_bytes=0U,stderr_bytes=0U;
    for (std::size_t i=0U;i<fx::direct_count;++i) {
        const auto& step=fx::steps[i];
        const auto a=fx::fixed_argv(image,root,i);
        need(a && a->argc==step.arguments.argc && a->rows[0U]==image &&
             prior==step.before && (step.before&step.after)==step.before);
        const auto op=op_text(step.arguments.op);
        need(std::wstring(op.begin(),op.end())==a->rows[1U]);
        const auto expected_bundle=fx::role_path(root,step.arguments.bundle);
        need(expected_bundle.has_value());
        const auto expected_text=narrow_hex(step.arguments.expected);
        if (step.arguments.op==fx::Op::create) {
            const auto expected_input=fx::role_path(root,step.arguments.source);
            need(expected_input && a->rows[2U]==*expected_input &&
                 a->rows[3U]==*expected_bundle && a->rows[4U].empty());
        } else {
            need(a->rows[2U]==*expected_bundle &&
                 a->rows[3U]==std::wstring(expected_text.begin(),expected_text.end()));
            if (step.arguments.op==fx::Op::restore) {
                const auto expected_target=fx::role_path(root,step.arguments.destination);
                need(expected_target && a->rows[4U]==*expected_target);
            } else
                need(a->rows[4U].empty());
        }
        std::string stream;
        if (i<fx::positive_count) {
            const auto fixture=i/3U;
            const auto logical=fx::roles[9U+fixture].extent;
            const auto anchor=digest_text(fx::roles[19U+3U*fixture].body);
            stream="FLITZ_CLEAN_WINDOWS COMPLETE operation="+op+" logical="+std::to_string(logical)+
                " expected="+anchor+" known_close=YES overwrite=NO physical_durability=UNASSESSED store=NO\r\n";
            need(step.code==0 && step.out.extent==stream.size() && step.out.body==text_hash(stream) &&
                 step.err.extent==0U && step.err.body==fx::model::digest(empty_sha));
        } else {
            stream="FLITZ_CLEAN_WINDOWS HOLD reason="+std::string(reasons[i-fx::positive_count])+" owner=KNOWN\r\n";
            need(step.code==78 && step.err.extent==stream.size() && step.err.body==text_hash(stream) &&
                 step.out.extent==0U && step.out.body==fx::model::digest(empty_sha) && step.before==step.after);
        }
        stdout_bytes+=step.out.extent;
        stderr_bytes+=step.err.extent;
        for (std::size_t id=0U;id<fx::role_count;++id) {
            if (!fx::roles[id].directory || (step.after&fx::bit(id))==0U)
                continue;
            const auto m=fx::members(step.after,id);
            need(m && m->count<=4U);
            std::size_t count=0U;
            for (std::size_t role=1U;role<fx::role_count;++role) {
                if (fx::roles[role].parent!=id || (step.after&fx::bit(role))==0U)
                    continue;
                const auto leaf=fx::leaf(fx::roles[role].relative);
                const auto kind=fx::roles[role].directory?fx::roster::MemberKind::directory:fx::roster::MemberKind::file;
                bool found=false;
                for (std::size_t j=0U;j<m->count;++j)
                    if (m->rows[j].name==leaf && m->rows[j].kind==kind)
                        found=true;
                need(found);
                ++count;
            }
            need(count==m->count);
        }
        prior=step.after;
    }
    need(prior==fx::final_mask && stdout_bytes+stderr_bytes==2382U);
    for (std::size_t i=fx::role_count;i<fx::none;++i) {
        need(fx::role_path(root,i).has_value() && !fx::body(i));
    }
    need(!fx::fixed_argv(image,root,fx::direct_count) &&
         !fx::fixed_argv(image,L"C:\\other",0U) &&
         !fx::fixed_argv(L"",root,0U) &&
         !fx::role_path(root,fx::none) && !fx::role_path(root,0U) &&
         !fx::members(0U,0U) && !fx::members(fx::initial_mask|fx::bit(6U+11U),0U) &&
         !fx::members(fx::initial_mask,6U) && !fx::members(fx::initial_mask,9U) &&
         !fx::members(fx::final_mask| (fx::Mask{1}<<fx::role_count),0U));
}
} // namespace
int main() {
    try {
        file_wires();
        step_shape();
        std::puts("FLITZ_FS_NEW17_FIXTURE_AUTHORITY_R0 PASS roles=29 files=20 bytes=132992 wire=3 "
                  "directs=17 positives=9 refusals=8 streams=2382 forbidden=9 prior_fixed18=UNCHANGED "
                  "native=NO runtime=NO");
        return 0;
    } catch (const std::exception&) {
        std::fputs("FLITZ_FS_NEW17_FIXTURE_AUTHORITY_R0 HOLD\n",stderr);
        return 1;
    }
}

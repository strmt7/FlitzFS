// Original fixed synthetic shifted edit mechanism / independent oracle tests.
// R0a input identities frozen before metrics. No persisted envelope or product.
#include "clean_shift_edit_research_oracle.hpp"
#include "clean_generation.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace ed=flitzfs::clean_shift_edit_research;
namespace cg=flitzfs::clean_generation;
using ed::Byte;using ed::Bytes;using ed::View;using ed::Fault;
constexpr auto cap=ed::named_bytes;
struct Identity{std::string_view name;std::size_t a,b;std::string_view a_sha,b_sha;};
constexpr std::array<Identity,81U> identities{{
    {"tiny-high",1U,1U,
     "a8100ae6aa1940d0b663bb31cd466142ebbdbd5187131b92d93818987832eb89","a8100ae6aa1940d0b663bb31cd466142ebbdbd5187131b92d93818987832eb89"},
    {"tiny-high-different",1U,1U,
     "a8100ae6aa1940d0b663bb31cd466142ebbdbd5187131b92d93818987832eb89","aa687b58b0e73e2e383f8c500d75b591e188efe0168b3ffbcd3771caaa6dd4c7"},
    {"shift",64U,45U,
     "bb7d30cc3725cb327f99f56256cf4fe8e7d69155cbad113369e58ffe5dcddc85","d4071fbdd94a42a3c64520f6dd31c0b904bd9ce577ad7a70cff17347acc223bd"},
    {"insert-delete",64U,50U,
     "bb7d30cc3725cb327f99f56256cf4fe8e7d69155cbad113369e58ffe5dcddc85","295a507cd3cb32b64ace306039f84d8fa68ad1d8dc96dd9fd71f5ea443cd1534"},
    {"unequal-tail",64U,17U,
     "bb7d30cc3725cb327f99f56256cf4fe8e7d69155cbad113369e58ffe5dcddc85","58aad429eb0e0b684317aab474bfb9c04b8fe5f5da4491774ab364f171923df1"},
    {"repeated",24U,19U,
     "9d908ecfb6b256def8b49a7c504e6c889c4b0e41fe6ce3e01863dd7b61a20aa0","d6fd62f5ce537d90ea3ea45841b17f34d727bcbc4128748cba14fb87c0ffd9d1"},
    {"no-match",24U,16U,
     "9d908ecfb6b256def8b49a7c504e6c889c4b0e41fe6ce3e01863dd7b61a20aa0","5ac6a5945f16500911219129984ba8b387a06f24fe383ce4e81a73294065461b"},
    {"min7",16U,8U,
     "5dfbabeedf318bf33c0927c43d7630f51b82f351740301354fa3d7fc51f0132e","cb091b01c1f6aaeab4536e41c819c5d179f85cb555bdeaa5a71b0d6f4de34a73"},
    {"min8",16U,8U,
     "5dfbabeedf318bf33c0927c43d7630f51b82f351740301354fa3d7fc51f0132e","66840dda154e8a113c31dd0ad32f7f3a366a80e8136979d8f5a101d3d29d6f72"},
    {"literal-tie",8U,10U,
     "66840dda154e8a113c31dd0ad32f7f3a366a80e8136979d8f5a101d3d29d6f72","ce3ad05d60447b459c1d0605a7c697d32b29ba78c9d8012479bac741bdcdab0f"},
    {"repeat-offset-tie",34U,16U,
     "f13b696bf9d5d3d7c4dbaad87db393c103211fdd7f960e948fadca5b24c3c53e","5dfbabeedf318bf33c0927c43d7630f51b82f351740301354fa3d7fc51f0132e"},
    {"cross-copy-prefix-tail",64U,52U,
     "bb7d30cc3725cb327f99f56256cf4fe8e7d69155cbad113369e58ffe5dcddc85","f79bebe82444541985fb33a8561263203d0efe891f91ac43425ed385c7d4f142"},
    {"reverse-no-chain",64U,64U,
     "bb7d30cc3725cb327f99f56256cf4fe8e7d69155cbad113369e58ffe5dcddc85","e50d43e0643fe0037611ed199c8e14390df6d462044f76087b6fb8f60da47541"},
    {"partial-only",3U,4U,
     "039058c6f2c0cb492c533b0a4d14ef77cc0f78abccced5287d84a1a2011cfb81","46cd629d36e2632077ad2dae3168de74cf8dc6ca74b9030edf3e2d9e024c403f"},
    {"fixed-random-0",29U,12U,
     "16a326f78c2f94401051ebfecad477e2a2e58d4dc392a6a2d6d4b4aa361a4f58","07ec1f60569940ca89368f50e1613c1e2ace347845137e8f8b2e2000eac7169a"},
    {"fixed-random-1",45U,47U,
     "b7f0e134d53d1082143a4d82c126f4ea1b4bb77a3d318ba61b857fd8e53eeb08","1ba9dba8430e3aa54187152fed3f478ea16db1f333532b0bbd4605a432d74cf0"},
    {"fixed-random-2",38U,30U,
     "d8043c285cd70e22ccbd16fafe525c080dfa2dc822ca5df9c92c4165f9e80688","b492a3e94364d2e16199d3bcd8f994f57338e524d537131a0c4ae601c7973849"},
    {"fixed-random-3",39U,11U,
     "7aef259f50f270e77f2c8f4ac2cbac2e8376c79c8dbc7ac1bc261987977065fb","9fc86c02afddc2fae4e62608fad8ab42079b6c147e2f6b4a009b1bfb57c6d48d"},
    {"fixed-random-4",46U,48U,
     "ea6751781df8777160bed9db4b60abfde650e48badd3713ae84f21e63ce851ea","cc0a7304e9d236fa216584b16abc74eef6661e56ba9ab253d39ee0073f258f83"},
    {"fixed-random-5",29U,43U,
     "bc1297fbb282421a79b0c5786adb57f593b0cb8f6bb01a9d8989072a9ba73a43","5f8dcd1419e7239624a31e50e2fd2261c629091e71bb2681829447ea261b09de"},
    {"fixed-random-6",43U,19U,
     "c8362802c70592a00559f0837bbc0e3aa0d51a9e109f9ddb48154f02b4fa0fd6","418c60ca6c6935192725ac0cd45a9eec3080043620cadb5b70f62bf180038136"},
    {"fixed-random-7",11U,13U,
     "906403f5e9dfffc3a081466a28ff94fe60ba3e020a7adf94343a9dd32940a8df","1a765c3f6d0df9246fb417f436291cb5ef0c090dbc9dca273ef9e6bb52296d09"},
    {"fixed-random-8",17U,39U,
     "3c0778bfbd1d2aaf29bc6649ab6971ce8a2ffbabb59c422934485f6e496ebee6","2597fd8f571ac549d7877aa43780f033d1799e592ecdea0b5923d8e1e082f4d2"},
    {"fixed-random-9",44U,15U,
     "c82fcc919f7e3ea6ba9c1cfdf92fc71e24d48b584dfd9801cfb22b91defd3057","9985b4534017f1e5ed30871a1dff5ea3979e4c18fba1de6a3d06622d4f281651"},
    {"fixed-random-10",36U,38U,
     "59c2bdbc46b7c3ce2ec936c401580069f656ff291cf3f5ce31eacd9792cda6f4","36bbe6ed9a5dbcaa6c46e566dff8faf52c1b7160dad9791ab4b9228dd80e81eb"},
    {"fixed-random-11",8U,38U,
     "0077c4a5427d13d78dc0f59a8fed19a7b381ba140b98bf7e0faa9cab0dfe8943","bcfb333f53af32d377f8ed4baf5dc6832b8fd61d9222743f32d3ed3151b38015"},
    {"fixed-random-12",35U,16U,
     "7a43a2deff7a1e9060afe06383f2fa5a061e13aba091207860f263b1cfae3774","097278aa940f53a9c376bce1e4e85da7c033d5e816479329e828a8e4f213be6c"},
    {"fixed-random-13",8U,10U,
     "31281eee1861d49e56a11692ab857ab87caa229bc5cde7746568ce23d513ae14","6466d4c334574c98bfe95d31a5af88d85bb90e8ee1b4ecf9a2bff4926b3ec262"},
    {"fixed-random-14",32U,28U,
     "4bba578a887acfbe8b90dff1d718edc9365218b950c21ee14f1e724b6fdecbb4","6b3375516ce12f99df883230aafbdb4b6b49d51d15b3119a59dddcf42187e049"},
    {"fixed-random-15",44U,10U,
     "7c3bff8ffbea931b8465aec0881dc4f257a85d7a4eac93b28a801e5d41a4da8c","b1e4edf881a1312b172523bf3404ceca915e9a89255cbf96fa728f72d9bdf8a9"},
    {"fixed-random-16",23U,25U,
     "3ff2253f8df4acd70110f52e56d07868b8ecf04750dc4b3dfbbd5ba16659facc","2f274e2312c288179f29bdc2ab49cc7e8c0a3583c18819b2692aaadeae258e5c"},
    {"fixed-random-17",28U,43U,
     "65d74ed6698ad04eac21f0e021b4b340c1d2810b9065b7e45374a3bfba910bf5","25fb23c7c9300eefa39ef29beebc645755b39a7ef3ae5fcb80e301294325206b"},
    {"fixed-random-18",8U,11U,
     "f924892a93d080b8da08b79227247eb0595797ff280d27c763c897daf7b092d1","507df2d0556aeeae0d8700385d210b2e93dea9a83604d6c73644b8fc6a19c2c7"},
    {"fixed-random-19",9U,11U,
     "d5610cf98e7743e41ab7c5cf85dac65febfc5500013f129868647903c59eb9f5","f736ddabab37bc16d4445fbf428ca243fbe94c24fd10516fb59a000b0f71a5e0"},
    {"fixed-random-20",35U,16U,
     "9413c92c69d80dc846806ce67e3772800c4e0ce7afbcea893ddc81c05d3cd2dc","34153993d06fd36f053bee4d79100e077be4cc349a3a0ea609142038c2878160"},
    {"fixed-random-21",33U,19U,
     "54f534298c502e52d4b1cf0d7c6967bac1ccf00b85f64e7b805c7fef74d2b08a","ba2155a1796bd13e79868cb802d7d3db4454b1f74dcc018b1979bd93d2b560cd"},
    {"fixed-random-22",41U,43U,
     "ef72a2979acdc2cce1d1629b48afd3df079ff469f90592e40f3dc7abae8fdd1a","b7161b8edef74850bcd6bf0a1fc7cd5807145c680437bfa202118d32f53e9ded"},
    {"fixed-random-23",9U,45U,
     "b23177aa173277f244308f391817b8b6326d9718f93b5a9ffc6dc44b0508fe5e","bfadd3cd0baea0e8333ad64b01e0a857b185babf2ae532fec474c3e1daaf77da"},
    {"fixed-random-24",33U,11U,
     "536329e2746649a36c0521eff470692b9cfc908e9a055baf54bd2d769456e0c3","e19f850f5b462076ea8083385c374200a1ea792e0ea2d1e0bea7249cb0b1e041"},
    {"fixed-random-25",38U,40U,
     "3dedabd7d0f3cfe19d5e64a96c0a513f51169c24330d8ad493274f30aafc1390","13a4ce0487a7d1dfc6be014afa315a8517c89d8b8aaae67e53579a9061f7f880"},
    {"fixed-random-26",47U,23U,
     "1b8cac12faefaf773eee09eac11555bf589c43f4f26a2073417323350506aef4","4b8f0982a41d40f12974790901fd07225ad97469995ad10d3170482f50bc2638"},
    {"fixed-random-27",43U,13U,
     "eca3b520d653260b0b3d58640686e0c7f2c5f973d2bb2d4d98a1b7296ffb0602","34b7974c07028ec6d749e318242c074d9c6608750c57c550e5c6b9403828674b"},
    {"fixed-random-28",22U,24U,
     "719f479cb6528ffb98cc6348557499e79882f1d932f0e1e6cebf21084e109e9e","d61bb23432ec7462287dfa954b4e378b5de84457ee21185a3741e72ed508c113"},
    {"fixed-random-29",45U,16U,
     "9d48edc8db5f85ff9251b3c46ae8f4bd6b98bdf2416f1f0fdc598e15126190da","2248ad12dc5a72403f756d9c8c5989593b5d816e457e55689ba6e886827b5e70"},
    {"fixed-random-30",40U,12U,
     "2400835c85c0d3ae2271158e7da26b5b329a60add2ded15fe8e8d9d78e20e8b5","da50d371f6e5c03ae29146bf46f9b9b8f1eebb8e697aa485bd50e289ed54ab65"},
    {"fixed-random-31",41U,43U,
     "66e484df2a9f464958cdf1f6ccfc9f2cc8d03f40edd3b1fe5d1f13f61080e766","102ddd4bf0ba8cbe88457b6df3a178bf0938a26fdb6ed02276109ef55d4af647"},
    {"fixed-random-32",35U,36U,
     "f4a87dcda57a9ebf53b59667f506a03605f652acde6e32a163307f0ea172dad1","2180ac210f7b660df281edac7a1b09295f8ea9fab80fcd85b60663a57bb700e0"},
    {"fixed-random-33",37U,11U,
     "225973107aac287c1fdf42f94326f5b80bb513bab7fe3b5e766d38b57037209b","3923de638b7d50b9ae7aac9692483cb366070adfe00362fb955945442f5ed03a"},
    {"fixed-random-34",34U,36U,
     "792e338a656008415cd14d986590ce11dce3d4f5d0fefa89578b8422d379b805","123cadb2e5959d0fa8cef03850be4de11de552df25d5da87cd87dbc1276053eb"},
    {"fixed-random-35",41U,38U,
     "94ea46b67d6936da259038ee25b72ba4ef370e1d95eb72564ea6376d9fcc3056","eb1efb74cd5f39efe047800e7fcf16442efd517129cc5ad6bd07d3d8783db8f6"},
    {"fixed-random-36",35U,12U,
     "354618a43742c8e7aae868137c835615eb22c76ab70a64992d4f12d043ee355d","220e8b1b8eb029bff5036f1718d6d0d48eb1658f64655f9678afc235ca8d7091"},
    {"fixed-random-37",16U,18U,
     "08359c2a0491c6577876836d6e00d8d678e7335fa93bd032aaf49bb322d9c595","29bd23cfcd3a3647ac6dec8caf00f8a5dd274b9a8ff9f6654dee11efcadb8ac2"},
    {"fixed-random-38",28U,43U,
     "c2a3b025ba69752e58c3857c48b7ca5de4d4d082ad3a4bcfd2678fe94063a54d","5f0c7ab160ad45de2c69314e80637000d8afdf5ecd849d3115720550912ded77"},
    {"fixed-random-39",19U,14U,
     "c9568c7a8f06c6d13af3c1fbea2cc56c26f2319286a3e2fd324aa6302f3ca298","080d79efe923bc6aa577d3ac03467a7bb0709425799c3d41ba4d3c73d0a0a6a2"},
    {"fixed-random-40",48U,50U,
     "c928c611bcb784c7492c60944521660650635b1dd287cee6c9aacadd5d8beaa2","29562fef74f81c6c40d1f49807d8a3a46f181dd2a63269825a492c46e96d7f75"},
    {"fixed-random-41",21U,48U,
     "5a075b62ddba942e344ba54cd7b4051592b3ab98f085474d873c021b0de39c96","2e1045c29bc6ee5fdd73e1a4bdcacf72d75a52f2a82c1b7a94e9ea842f66e8e5"},
    {"fixed-random-42",20U,21U,
     "86418dbac0916d8c90d97693d3c5ce6301bb35c1e83be9cd7cad5162daed4a3b","bdfe5e35c8745435ea03fcd9538cce56740405f392879effb6c2ed1d515b8481"},
    {"fixed-random-43",48U,50U,
     "0293db01fdfcfb3b1c39fd247636f9781440326b35e4a141b6736f49d8935045","e005ef68341294fee3130a4de2c43f7c7c444743888bc6663c58aa7bf5e38aeb"},
    {"fixed-random-44",32U,8U,
     "2e6ffd86334a45fcfa81e5f463470125e6450466b84e13a55d5c439fbd14cb41","e9b2859d3a8331b543142e18bede221854485866702a66d8460efb355a081599"},
    {"fixed-random-45",12U,16U,
     "271874ba3808aa37ba9e6a14274a82709ae262a11b5ba47ae3d5b92518baf92a","7cb25f5cac64d654935e27045a2f6b6a7d4e1ec47ee1a8a6181e77ac7bf695e9"},
    {"fixed-random-46",12U,14U,
     "4efcb7cb15bbb5a47817c3cd4171d59afe2e8f03e3edb24459b19022e8a390be","b411cca03b089920d596fd307a62555ed04d68e4e12c6e345c9503f81e75c54a"},
    {"fixed-random-47",41U,42U,
     "56a19bdfd6aa5f2d9c29f7a519a924522e9d02f515303449643d4a5868a2dddf","3e3ae90c5e4423e2197627e957cc00e9a55b95501deae9a6aa73465b100f3206"},
    {"fixed-random-48",32U,16U,
     "8628e970685c689077fdfadb49b4b5a14596d980188cf5904dd07d0749a3b154","46423aec889a847bfb541606ca1b088ae31b119ef33824e660e0b3d35813d145"},
    {"fixed-random-49",29U,31U,
     "4481bfce9ea51b73f752cfe9d6ff349c2231fa34e58d88def2d899cc8b50f91d","85064aa3ca1c8b752a26395ef462da550b695392aa0d1af48bb5e46dc77f42af"},
    {"fixed-random-50",11U,28U,
     "7b7b3b28dd7da20558fabf5abdf3c996a034a21938c183b9af27243d0b4a12c0","a3507ee1bec519e861510b2ba6b202ff10548c74814b23bb97964a7259bb9e5e"},
    {"fixed-random-51",26U,18U,
     "24fa0f231260a450a56b6bf9d082dc2fca3ea83aa516e0fe99d8a58ccfdbf991","1b21f9cb947692634bdb4dd484d6a719b6c53a440439b76a7a7302ec2f22a1d6"},
    {"fixed-random-52",11U,13U,
     "c7143488722ffdcc6424cb05e1d232d1806309867d4ffb643c0d52a1cf4f6f04","36aeef21a6908f1c6d628fd23f3b51f80f964a8b4861ba3c8a02874de28c5755"},
    {"fixed-random-53",17U,19U,
     "866001f5c55370a51505e7cf41a1b78c6b47809761e30f9dfcdb2e67d33f482e","43d5b15f76fa164cb37edd7b6b68f3d75ca00b1fc13971eee96dca1b885e7fa7"},
    {"fixed-random-54",32U,19U,
     "3d7d623545df60bc13a58023db861895f9833959430e82ade783c0c2d108a772","ef8551a1ace546dbd5e1f71091ce96608f4d98550879355982504f63d32e384e"},
    {"fixed-random-55",26U,28U,
     "257e3af0c80a79ccc7a995aa358a09ebc89871aabdccb7dec775f6e7f18345bc","9ecb9aacd78dd145d15fbf23e7a1cc129b8f6e196a233b57cc1eb28301450404"},
    {"fixed-random-56",44U,47U,
     "70ba714e50ecdbaad6a7d88b07bc5fc5fcacd5d0d3709e663acff7693b7051b2","87bd1cb0e6787140ee5018cf8a61ba9685815ab30685f4182a44edf07a5601d3"},
    {"fixed-random-57",48U,21U,
     "bd528007594af1130ad4cc74574ef7e8b5130b7836782fafb9d496730411a941","79c0abce4f1e0432c9b17a79cf92fadc48aeaa2a02b97d1de3572d416d841704"},
    {"fixed-random-58",42U,44U,
     "fe397173c71998b13d0172d5ea4a159d441165bddfbc6bb24c01573265cecb74","b6425a62c380ba98f63e0ddc27255ad71cba2743f983e6f601b7626ae5efd503"},
    {"fixed-random-59",26U,8U,
     "603b371e03afb952577d41e88cfc694dee2a353ca41ce0fb12a1149a539e0bd3","a33f33abc5453dfd4592c47026e5f76e4c25e6e00863d71c510496630651e64b"},
    {"fixed-random-60",42U,15U,
     "9902f7b0a21e13804a91564ed5a52dc769aa38d0e3629f907ffeee4b2d67b706","58f8560f0dadb192a945f54cebd945461d9ab86164f91b2b71137d9e2b78ebf7"},
    {"fixed-random-61",27U,29U,
     "9c6621861905a861de0bacc679bd749f97428c3ad6257be087ee46c1bc3a31d3","031ca382551982a4d8716f66b5afd74840f59d168ac335ab54b9f9f1d79c4654"},
    {"fixed-random-62",35U,48U,
     "b3eaee8a74b59f899955c0915cf0494120bf29e8423ad29622f50652d08f5282","dcd278404a127cd0e19d9ceb2f5e7815a9fd038e668bc6e713e2be16f69a7320"},
    {"fixed-random-63",40U,21U,
     "1f591bc42d577fea1252a08cf0c639f5f4dbd641f24d2d309feba2423062e90f","326281e3a623e8fabdd76b5e629a408f45f50fbb8fdfa5c65793e27960a4684e"},
    {"max-offset",65536U,8U,
     "42902be993eab2245b68ff496419b01cc38bdaf5a2ee4885a2e97b32e4ecdd3b","66840dda154e8a113c31dd0ad32f7f3a366a80e8136979d8f5a101d3d29d6f72"},
    {"full-copy",65536U,65536U,
     "77007cd74a06dc54e5114d01a41d2721679d5668a0c20022fe102c87ad4d65b8","77007cd74a06dc54e5114d01a41d2721679d5668a0c20022fe102c87ad4d65b8"},
    {"full-literal",1U,65536U,
     "6e340b9cffb37a989ca544e6bb780a2c78901d3fb33738768511a30617afa01d","71189f7fb6aed638640078fba3a35fda6c39c8962e74dcc75935aac948da9063"}
}};
struct Row{std::string name;Bytes a,b;};
void check(bool good,const char* why){if(!good)throw std::runtime_error(why);}
std::string hex(const cg::Digest& digest){
    constexpr std::string_view alphabet="0123456789abcdef";
    std::string out;out.reserve(64U);
    for(Byte b:digest){out.push_back(alphabet[static_cast<std::size_t>(b>>4U)]);out.push_back(alphabet[static_cast<std::size_t>(b&15U)]);}
    return out;
}
template<class F>Bytes sequence(std::size_t n,F fn){
    Bytes out(n);for(std::size_t i=0U;i<n;++i)out[i]=static_cast<Byte>(fn(i));return out;
}
Bytes concat(std::initializer_list<View> parts){
    std::size_t n=0U;for(auto p:parts)n+=p.size();Bytes out;out.reserve(n);
    for(auto p:parts)out.insert(out.end(),p.begin(),p.end());
    return out;
}
Bytes copy(View p){return Bytes(p.begin(),p.end());}
std::vector<Row> inputs(){
    const auto seq=sequence(64U,[](std::size_t i){return (17U*i+31U)&255U;});
    const auto dis=sequence(16U,[](std::size_t i){return i+1U;});
    const Bytes zeros(24U,0U),prefix{201U,202U,203U},suffix{204U,205U},insert{211U,212U,213U},
          high{255U},end{254U},one{201U},two{202U};
    const View a(seq),d(dis);
    std::vector<Row> rows;
    rows.reserve(identities.size());
    rows.push_back({"tiny-high",high,high});rows.push_back({"tiny-high-different",high,end});
    rows.push_back({"shift",seq,concat({prefix,a.subspan(5U,40U),suffix})});
    rows.push_back({"insert-delete",seq,concat({a.first(18U),insert,a.subspan(22U,29U)})});
    rows.push_back({"unequal-tail",seq,copy(a.subspan(20U,17U))});
    rows.push_back({"repeated",zeros,Bytes(19U,0U)});
    rows.push_back({"no-match",zeros,Bytes(16U,255U)});
    rows.push_back({"min7",dis,concat({d.first(7U),high})});
    rows.push_back({"min8",dis,copy(d.first(8U))});
    rows.push_back({"literal-tie",copy(d.first(8U)),concat({high,d.first(8U),end})});
    rows.push_back({"repeat-offset-tie",concat({d,one,d,two}),dis});
    rows.push_back({"cross-copy-prefix-tail",seq,concat({a.subspan(4U,24U),one,a.subspan(30U,27U)})});
    rows.push_back({"reverse-no-chain",seq,Bytes(seq.rbegin(),seq.rend())});
    rows.push_back({"partial-only",Bytes{1U,2U,3U},Bytes{3U,2U,1U,3U}});
    std::uint32_t state=0x94b37e21U;
    auto rng=[&](){state^=state<<13U;state^=state>>17U;state^=state<<5U;return state;};
    auto low=[&](std::size_t){return rng()&15U;};
    for(std::size_t i=0U;i<64U;++i){
        auto first=sequence(8U+rng()%41U,low);Bytes second;
        if(i%3U==0U){
            const auto at=static_cast<std::size_t>(rng())%(first.size()-7U);
            const auto n=1U+rng()%12U;const auto tail=sequence(n,low);const Bytes start{251U};
            second=concat({start,View(first).subspan(at,8U),tail});
        }else if(i%3U==1U){
            second=first;const auto at=static_cast<std::size_t>(rng())%second.size();second[at]=static_cast<Byte>(second[at]^1U);
            const Bytes start{253U},finish{254U};second=concat({start,second,finish});
        }else second=sequence(8U+rng()%41U,low);
        rows.push_back({"fixed-random-"+std::to_string(i),std::move(first),std::move(second)});
    }
    Bytes largest(ed::chunk_bytes,0U);
    for(std::size_t i=0U;i<8U;++i)largest[ed::chunk_bytes-8U+i]=static_cast<Byte>(i+1U);
    const auto last=copy(d.first(8U));const Bytes all(ed::chunk_bytes,165U);
    rows.push_back({"max-offset",std::move(largest),last});
    rows.push_back({"full-copy",all,all});
    rows.push_back({"full-literal",Bytes{0U},Bytes(ed::chunk_bytes,255U)});
    return rows;
}
void identity(const std::vector<Row>& inputs){
    check(inputs.size()==identities.size(),"fixture roster");std::size_t na=0U,nb=0U;
    for(std::size_t i=0U;i<inputs.size();++i){
        const auto& row=inputs[i];const auto& wanted=identities[i];
        check(row.name==wanted.name&&row.a.size()==wanted.a&&row.b.size()==wanted.b&&
              hex(cg::sha256(View(row.a)))==wanted.a_sha&&hex(cg::sha256(View(row.b)))==wanted.b_sha,"fixture identity");
        na+=row.a.size();nb+=row.b.size();
    }
    check(na==133486U&&nb==133065U,"fixture total");
}
template<class F>void refused(F fn,Fault why,std::size_t& total){
    bool seen=false;try{fn();}catch(const ed::Refusal& e){seen=true;check(e.why()==why,"finite reason");}
    check(seen,"missing refusal");++total;
}
void mechanism(const std::vector<Row>& rows,std::size_t& total,std::size_t& strict){
    for(std::size_t i=0U;i<rows.size();++i){
        const auto& row=rows[i];const auto a=View(row.a),b=View(row.b);
        const auto actual=ed::analyze(a,b,cap,true);
        check(actual.materialized&&actual.wire.size()==actual.cost&&actual.cost<=b.size()+3U,"plan extent");
        if(i<78U){
            const auto independent=ed::oracle::exhaustive(a,b);
            ed::Work w{};const auto matches=ed::detail::matches(a,b,w,nullptr);
            check(matches==independent.matches&&actual.wire==independent.wire,"direct oracle");
        }else if(i==78U)check(actual.wire==Bytes({1U,7U,0U,248U,255U}),"max offset KAT");
        else if(i==79U)check(actual.wire==Bytes({1U,255U,255U,0U,0U}),"full copy KAT");
        else{
            Bytes literal(ed::chunk_bytes+3U,255U);literal[0]=0U;
            check(actual.wire==literal,"full literal KAT");
        }
        check(ed::decode_canonical(a,actual.wire,b.size(),cap)==row.b,"canonical cold");
        if(i==9U)check(actual.cost==13U&&actual.wire.front()==0U,"literal tie");
        ++total;
    }
    const auto a=View(rows[8U].a),b=View(rows[8U].b);
    const auto probe=ed::probe(a,b,b.size(),cap);
    check(probe.cost==5U&&probe.offered&&probe.wire.empty(),"strict probe");
    const auto selected=ed::materialize_selected(a,b,probe.cost,b.size(),cap);
    check(selected.offered&&selected.cost==probe.cost&&selected.work==probe.work&&
          selected.wire==Bytes({1U,7U,0U,0U,0U}),"strict materialize");
    ++strict;
    for(std::size_t price:{std::size_t{4U},std::size_t{5U}}){
        const auto keep=ed::probe(a,b,price,cap);check(!keep.offered&&keep.wire.empty()&&keep.cost==5U,"strict keep");++strict;
    }
}
void controls(const std::vector<Row>& rows,std::size_t& count){
    const auto a=View(rows[8U].a),hi=View(rows[78U].a),one=View(rows[0U].a);
    auto bad=[&](View base,Bytes wire,std::size_t n,Fault why){
        refused([&]{(void)ed::decode(base,wire,n,cap);},why,count);
    };
    bad(one,{},1U,Fault::extent);bad(one,{0U,0U},1U,Fault::extent);
    bad(one,{2U,0U,0U},1U,Fault::token_kind);
    bad(one,{0U,0U,0U},1U,Fault::literal_truncated);
    bad(one,{0U,1U,0U,1U},1U,Fault::target_remain);
    bad(a,{1U,6U,0U,0U,0U},7U,Fault::copy_minimum);
    bad(a,{1U,7U,0U,0U},8U,Fault::token_truncated);
    bad(hi,{1U,7U,0U,255U,255U},8U,Fault::copy_base);
    bad(a,{1U,7U,0U,12U,0U},8U,Fault::copy_base);
    bad(a,{1U,7U,0U,0U,0U},9U,Fault::decode_end);
    bad(a,{1U,7U,0U,0U,0U,0U,0U,0U,1U},8U,Fault::target_remain);
    bad(a,{1U,7U,0U,0U,0U,0U},8U,Fault::token_header);
    const auto& tie=rows[9U];const Bytes alt{0U,0U,0U,255U,1U,7U,0U,0U,0U,0U,0U,0U,254U};
    check(ed::decode(tie.a,alt,tie.b.size(),cap)==tie.b,"equal noncanonical structural");
    refused([&]{(void)ed::decode_canonical(tie.a,alt,tie.b.size(),cap);},Fault::canonical,count);
    const auto b=View(rows[8U].b);const Bytes huge(ed::chunk_bytes+1U,0U);
    refused([&]{(void)ed::analyze(a,b,cap-1U,false);},Fault::budget,count);
    refused([&]{(void)ed::analyze({},b,cap,false);},Fault::extent,count);
    refused([&]{(void)ed::analyze(a,huge,cap,false);},Fault::extent,count);
    refused([&]{(void)ed::probe(a,b,0U,cap);},Fault::extent,count);
    refused([&]{(void)ed::probe(a,b,b.size()+1U,cap);},Fault::extent,count);
    refused([&]{(void)ed::materialize_selected(a,b,6U,b.size(),cap);},Fault::canonical,count);
    refused([&]{(void)ed::materialize_selected(a,b,5U,5U,cap);},Fault::extent,count);
    const std::atomic_bool stop{true};const Bytes valid{1U,7U,0U,0U,0U};
    refused([&]{(void)ed::analyze(a,b,cap,false,&stop);},Fault::cancelled,count);
    refused([&]{(void)ed::decode(a,valid,b.size(),cap,&stop);},Fault::cancelled,count);
    refused([&]{(void)ed::decode(a,valid,b.size(),cap-1U);},Fault::budget,count);
}
} // namespace

int main(){
    try{
        const auto rows=inputs();identity(rows);
        std::size_t total=0U,strict=0U,denied=0U;mechanism(rows,total,strict);controls(rows,denied);identity(rows);
        check(total==81U&&strict==3U&&denied==23U,"typed roster");
        std::cout<<"ED_SHIFT_MECHANISM_OK cases="<<total<<" exhaustive=78 max=3 identity_pre_post=81"
                 <<" strict="<<strict<<" refused="<<denied<<" named="<<ed::named_bytes
                 <<" persisted=NO product=NO corpus=NO device=NO\n";
        return 0;
    }catch(...){std::cerr<<"ED_SHIFT_MECHANISM_HOLD\n";return 78;}
}

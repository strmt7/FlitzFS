#!/usr/bin/env python3
# License scope: only copyrightable newly authored original expression owned
# by Efstratios Mitridis in this file is designated under
# LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
# interfaces, dependencies, data, historical grants and combined products
# remain under their independently applicable terms. No title, distribution
# or commercial release approval is asserted.
"""Exact owner-hosted Windows x64/ARM64 H10 C4e synthetic independent anchor only."""
import hashlib
import importlib.machinery
import importlib.util
import json
import os
from pathlib import Path
import platform
import re
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import threading
import xml.etree.ElementTree as ET

VERSION = "4.5.2"
PROFILES = {
    "X64": ("x64",0x8664,("amd64","x86_64"),"cmake-4.5.2-windows-x86_64",
            56586402,"146cb18047db605762c0ac1297fc52236d6d03ac0b866a40bbd680534d96d01d"),
    "ARM64": ("ARM64",0xAA64,("arm64","aarch64"),"cmake-4.5.2-windows-arm64",
              54265917,"696fd67ef8458fa2884e2f04062045d042be4cd6eff7340bb1103dda5cdeca81"),
}
WORKFLOW="strmt7/FlitzFS/.github/workflows/p0-fixed-carrier-independent-anchor-stage-c4e.yml@refs/heads/main"
CHECKOUT="p0-fixed-carrier-independent-anchor-stage-c4e"
HELPER={(23773,"d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),
        (24276,"8ba2b2cb7a8a5648033723d114fb84f27d3171cdd9f30e1b3db75876aa12691a")}
MIB=1024**2
GIB=1024**3
STAGE="initial"
PASS_MARKER=b"FLITZ_H10_C4E_NATIVE_ANCHOR state=PASS protected_bytes=32768 anchor_plaintext=4096 created_synthetic=4 known_creator_retirements=4 independently_selected_anchor=YES read_only_child=1 natural_children=5 inherited_handles=4 wrong_holder=1 wrong_carrier=1 wrong_owner=1 wrong_acl=1 negative_retirement=UNASSESSED marker_clean_candidate=YES journal_witness_from_anchor=YES anchor_last=YES owner_only_creation_acl=YES protected_dacl=YES descriptor_frees_known=YES reads=26 writes=20 flushes=20 event_closes=46 file_closes=30 directory_closes=25 share_conflicts=12 anchor_protect=4 anchor_unprotect=6 anchor_known_frees=10 witness_protect=8 witness_unprotect=10 witness_known_frees=18 security_geometry_controls=36 wire_controls=90 dummy_data_io=0 synthetic_seal=YES prior_native_retirement=NO writable_admission=NO profile_changes=NO acl_repair=NO coherent_rollback=UNASSESSED provider=NO mount=NO physical=NO\n"
CORE_TUS=(
    "src/catalog.cpp",
    "src/catalog_manifest.cpp",
    "src/compression_probe.cpp",
    "src/container.cpp",
    "src/dense_volume_backing.cpp",
    "src/extent_codec.cpp",
    "src/fixed_file_carrier_seed.cpp",
    "src/gpu_batch.cpp",
    "src/gpu_lz4_slab.cpp",
    "src/gpu_lz4_verify.cpp",
    "src/gpu_lz4_window.cpp",
    "src/gpu_match.cpp",
    "src/gpu_recovery.cpp",
    "src/indexed_coherence.cpp",
    "src/indexed_names.cpp",
    "src/lz4_worker_wire.cpp",
    "src/match_worker_wire.cpp",
    "src/mount_plan.cpp",
    "src/native_filesystem.cpp",
    "src/native_group_anchor.cpp",
    "src/native_group_codec.cpp",
    "src/native_group_lz4.cpp",
    "src/native_group_read.cpp",
    "src/native_group_read_wire.cpp",
    "src/native_hybrid_backing.cpp",
    "src/native_indexed_volume.cpp",
    "src/native_lz4_decode.cpp",
    "src/native_lz4_decode_wire.cpp",
    "src/native_maintenance.cpp",
    "src/native_name_index.cpp",
    "src/native_security.cpp",
    "src/native_session.cpp",
    "src/native_volume_file.cpp",
    "src/new_file_writer.cpp",
    "src/object_store.cpp",
    "src/optimization_state.cpp",
    "src/ordinary_inspection.cpp",
    "src/paged_store.cpp",
    "src/process_budget.cpp",
    "src/projection.cpp",
    "src/protected_stripe_image.cpp",
    "src/read_only_file.cpp",
    "src/record_digest.cpp",
    "src/store_codec.cpp",
    "src/store_file.cpp",
    "src/uniform_lz4_batch.cpp",
    "src/uniform_lz4_wire.cpp",
    "src/volume_head.cpp",
    "src/windows_path.cpp",
    "src/worker_wire.cpp",
)
OFF_FLAGS=(
    "BUILD_SHARED_LIBS",
    "FLITZFS_WITH_LZ4",
    "FLITZFS_REQUIRE_LZ4",
    "FLITZFS_WITH_ZSTD",
    "FLITZFS_REQUIRE_ZSTD",
    "FLITZFS_BUILD_TESTS",
    "FLITZFS_BUILD_LEGACY_MIGRATION_RESEARCH",
    "FLITZFS_BUILD_BLOCK_RESEARCH",
    "FLITZFS_BUILD_FIXED_CARRIER_RESEARCH",
    "FLITZFS_BUILD_PORTABLE_RECEIPT_RESEARCH",
    "FLITZFS_BUILD_HOSTED_DOKAN_CARRIER",
    "FLITZFS_BUILD_STORE_COMPARISON",
    "FLITZFS_BUILD_STORE_CRASH_PROBE",
    "FLITZFS_BUILD_LEGACY_CODEC_RESEARCH",
    "FLITZFS_BUILD_VOLUME_APP",
    "FLITZFS_BUILD_EXPLORER_APP",
    "FLITZFS_EXPLORER_FILE_BACKING",
    "FLITZFS_BUILD_WINFSP",
    "FLITZFS_BUILD_NATIVE_WRITE_CONTROL",
    "FLITZFS_BUILD_MOUNT_PROBE",
    "FLITZFS_BUILD_WRITE_PROBE",
    "FLITZFS_BUILD_RAM_HOST_PROBE",
    "FLITZFS_BUILD_GPU_RAM_PROBE",
    "FLITZFS_BUILD_HIP_ROUTE_PROBE",
    "FLITZFS_CPU_SIMD",
    "FLITZFS_BOUNDED_DIGEST_COMPARISON",
    "FLITZFS_REGISTER_INTEGRATION_FIXTURES",
)
ROLE_PINS=(
    (".gitattributes",415,"1a7c058f3648ee7d947217ba83d5329821ef94a0a159034d56321403a2e78983",423,"87d5b635972b760f83016e171afd43006d736e868c23abc094d0573b34d561eb"),
    ("CMakeLists.txt",136486,"48e94db9ceb2b6b17e5ada7afba43a4f4363755f48b16c406bf9261931b3a90f",138446,"2ef5e6a29bb83c0b2898cfd435bec0bb3b338d76561473b61d8183c968a0582a"),
    ("LICENSES/Flitz-Noncommercial-1.0.txt",5540,"e842a14275498f8bf5ae15f0f4f97cc84eca676f4648c7db4565543878c8d722",5572,"f7ebdf1128738af97e02c5e78a1361660606a3cff6acd5057d74c52d6f70f1b3"),
    ("LICENSING.md",46213,"57218397fff6e097f1695323cdc56a11c0042ad0b41f249b090e665a0b933a0b",46858,"e6b9388b0d4d3f9c5532b0393357642218da4c178a384ce90506be3a3b0650a5"),
    ("cmake/WindowsAsanRuntime.cmake",3611,"dbe4777503cdc4ceab21405a524a878ab85aa5a035ab4a9f0efc9daa72ebf70f",3693,"a3830a8432e0f6c732f12b43f559b760582b280902f224671b2e50437801f8dd"),
    ("include/flitzfs/catalog.hpp",2804,"6dae53e8b43e7d0b3b88845451f450251f8d7e4bfec7350223d10813da8a1c35",2875,"bbee69571b94014382b665dbc0e4dd964ee5b284b381981c75f430b20b9618a7"),
    ("include/flitzfs/catalog_error.hpp",520,"6157a869d28ada37d370cc60813b4da25ba884a0e9ea32d11c91354007d4b892",534,"e1f4eed64cf90e142d5bf048b5c3639969ceb65d2900b2a11c0c08e154eed2b4"),
    ("include/flitzfs/catalog_manifest.hpp",1065,"49882c56741dd4df562424552c1f97578ea05a0f496881021c10c558bc0d2168",1085,"01093958eb20f077e87134b4c16f27ea056689cd13ea6df70f0b821dbef41df3"),
    ("include/flitzfs/compression_probe.hpp",2742,"db142966304def873a5706030fe09839abda3539cba6438b98618a1dee9237d7",2797,"86daea8f33cdf2a4921e0cf60dbc49e23e5e1a58970d433efca199904dabc5a0"),
    ("include/flitzfs/container.hpp",4287,"54b0c9aa094bcb0e3d407bd3fecea73e54d5b2ff6c75dba537a45bdf6598068a",4387,"21e5278f8cc27b42ec0bebe347e7cb3944732c67018e2d362339efb32e286f3f"),
    ("include/flitzfs/directory_order.hpp",896,"5208d6cde54e07eb79ef6ca2bf39d7aefec5bab984f7ebdbf38b8a7041c2fea3",917,"16b3738260131f7f04c5c5a42c53df4bc01b95d8f12c7d722340ffd771fcfd1f"),
    ("include/flitzfs/gpu_anchor_match.hpp",10883,"53cc99e2109ac90f85c7cf47906390c872846f87efc27de722c942897af5011c",11148,"1e1d61428d5ebe44224ce32c495acd9ffd8e368f88cac888c7245fdc8335dd1a"),
    ("include/flitzfs/gpu_batch.hpp",5565,"0b5b07aa0aef8bd2806b71b70f0034156c5f6806f187e283b52ca5fedf471407",5680,"1fea78b8cf3fc7e0e8c1b74fa36048fc79fa7dd494c1acad98766daf47cd06c6"),
    ("include/flitzfs/gpu_lz4_layout.hpp",3720,"485c933493c7a0af3c45d5e06467c501ac84deade8230b5c7105cedb8143e3d0",3801,"29abc1d97fa1dda51b3d5ead2bb7f41b0244198296230fad518be0212fc7a42a"),
    ("include/flitzfs/gpu_lz4_slab.hpp",1092,"4611e65eb579ec58f66f0fe6b79a5fb6757624d52a2ab6f3caec4b4f3b435a2d",1111,"220989b8830c62b076b4846f0387a9d2c8efaf9068180127dd64bdf935463485"),
    ("include/flitzfs/gpu_lz4_uniform.hpp",4638,"8416e86fe62480f844f2ced80cc400c7b9acc2036c961acfd0a416a82bdf77f8",4732,"a2add0c663465d1ebaad3df7fadf0774c1e9b1e3bfbca9bbf298217815296268"),
    ("include/flitzfs/gpu_lz4_verify.hpp",735,"4bf5eb86feb59c7955e208da11792b85e4d0d6fd44b807e382e998d38cd4b659",748,"a71634411d2755473d0b582e923d8a15ccc12c3d86d8e821d981a8e1fe0286f1"),
    ("include/flitzfs/gpu_lz4_window.hpp",2963,"fa7cb2594258544387ae8f80aae116a1ce271957f06fd8913f8d2bee51510b8a",3021,"3f7212001cbd2865a0ada316d0177ed18dfbc2033f4293b16d75d6493a54b731"),
    ("include/flitzfs/gpu_match.hpp",1486,"783a4d49f67049972ca528b1567ccdb7d059d42b0c30918860926dda3b6a8441",1516,"3c88ed4d2cdc807fa5ea9bbc86c8b9533c79bc6f415df92177c59080f134c65b"),
    ("include/flitzfs/gpu_match_layout.hpp",2008,"308947245b0b399e71e3b6c4e3f39b182f7737745fbdad85ce87a7a6d0c6e52b",2047,"15fd41f7b5638e9fbd4ec67bb651987a51d82154c097c9bc1c8a555cd42987d9"),
    ("include/flitzfs/gpu_match_protocol.hpp",2565,"dcce230cedd6142361bd59dedaef32134b26015cbc14666fb43196b77e27f9eb",2632,"c978606dd3339666bf3067f8d4c40cd924e390e480d88305d030e1c8b3647192"),
    ("include/flitzfs/gpu_protocol.hpp",875,"33ef33887dccb38a2a1acb4a6a2e74716030f664f480ec309af5d38d330a2aad",895,"a0c3b5e1170b45ad788c2baebe5323712bcef450f9d4aa681317ef5c5da4e159"),
    ("include/flitzfs/gpu_recovery.hpp",5437,"8842353a70b23ef5149cb5fdd097f19550cd9b3f5d695114defcbfaca48444d6",5546,"0fc19943befa5f427dc1d910ed5243813bc858975af8de164d6a02568cb83999"),
    ("include/flitzfs/indexed_coherence.hpp",8976,"e31f9a985177b3376f0f2db1a1c64cf33ecdc752a58c7cf2f6b483c08c8694e4",9136,"9e33bbb924cc906bd53fbb6e9e7c245bed33aea1ea7c5cfaa27e70f33d042ffb"),
    ("include/flitzfs/lz4_worker_wire.hpp",3042,"66638d887e5aa54cb7a8cbd0b1d7e069fce5409fb385a20969eecf13114e15cb",3098,"6d0585ad1e2da8a1967014e2648ab229b0451500aa39d9835b49773c779ac0f8"),
    ("include/flitzfs/match_worker_wire.hpp",1321,"4d42417c5ace54a896c1248727e6080e1ae9dae814a88574affab470e2091a7d",1344,"14bd702f1c9826fcde6837e8545dc96da1742929ba648d88272f1a7e7272664e"),
    ("include/flitzfs/mount_plan.hpp",868,"194aaf37d2c900a9d9564e4f4ab7ce722a8bb02b3c4a67a23ca55c065a0976dd",889,"cacdd3fed3ec02efbd00f7a986f7d2dabf05465b09009caf04d5f75d5ea0e914"),
    ("include/flitzfs/native_filesystem.hpp",58521,"1168cf4e3f627668ba11c92960547da6eaa34c46dc3c4fdb309ae5b6bbd4b1b7",59469,"d2ca95141e3496f41d0cc526272bfa4d75ef6d65d4328ef71a7db0359eccea63"),
    ("include/flitzfs/native_hybrid_backing.hpp",5991,"61ed026461ca43b7db51de231219548eea315d6cbf5103d157a2341567060081",6104,"43cbd1e0267e37908f40438052a50719bf4ee931033c52217a31f826a4084ec1"),
    ("include/flitzfs/native_maintenance.hpp",10864,"86f2669f3549fd03f9d7f86b040fd4d574865d1cacfa95f7c8f6529259a13fc9",11042,"1294898c1dc6386dfb24c4cd6e4116464ca728aaacea6f0d339ea3e8988851be"),
    ("include/flitzfs/native_session.hpp",71672,"bf504fd17cab25cb40f4295f5c584d9d358dd0293eb086af81f7eba878d90ba9",72727,"0c116c16eda40f73189d4f69897a3f0e8672fafa5b903c9b1fc063508e6651d2"),
    ("include/flitzfs/native_volume_file.hpp",18203,"194521b8fef5ef50426c682e5735be948b18e238fbac200f20e67ab24c13625d",18475,"7cc6e312189eacc4a026c44e63c2814a04e73685a7cce2f29b1c16a223a94feb"),
    ("include/flitzfs/object_store.hpp",20927,"e249089748968b42f274e746933fffa6a667d978a9e0e680c710a28fa2e2ca0d",21285,"7e5370bc847ee5a98d1cd6c9c49580901c6000219e6f6e043064c10035e2feb2"),
    ("include/flitzfs/optimization_state.hpp",7895,"6020526faf90efa22fe04eb5408938db312e3aa13e1211e573fa062932143ba2",8036,"9f222a8fc1dbeef8dec169ac3026b9f0cfd92ffc6adfb4faa07a6882ecfcd19a"),
    ("include/flitzfs/ordinary_inspection.hpp",1435,"0762d0e41846948739b746b989666dff51c66ec40937f9210ff9c0fec93ce17c",1464,"e495137472257580700584bae185977a4fb3baa0b0992a4795748d96aec9c7ac"),
    ("include/flitzfs/paged_store.hpp",38967,"59829aec1a1d9ceac19af58ca035944f4bac4a6d90ad3605de124ff0bc5893e4",39618,"d4adb1a98d9125524c605b0a65218c40abe4f53ff66e2d3ba0025c89b0b6a5bc"),
    ("include/flitzfs/process_budget.hpp",1632,"4ab3b7997fd88d4b4734e163c0cb3c3b10d4c959d5f713678ed1d8747cfad885",1665,"37425ce8ed9e2f13238e3af66f8350b4ec2d713255074eb2d2f1c53615e69325"),
    ("include/flitzfs/projection.hpp",3079,"783ec11fc0c71e3a68712582923225a1eb967da3b0ce29c64edbf9fdf5334de7",3140,"30f62113f49d64aa3af22f6b79b2ac00594f656eba73cafafa68c96bf092a996"),
    ("include/flitzfs/read_only_file.hpp",3413,"7061b18e81a29ffed68c7604ab1a8543d2875619ab4a4c412b58a09292f01548",3487,"433e16ec75c30606d09fe5e7863d42921431c360ed591bbb73ae0fe1793f451d"),
    ("include/flitzfs/uniform_lz4_batch.hpp",3550,"32096c5e2c8e3607145230faacfd15c055f70e70ae39d3386a16401f343c60e0",3630,"6218bffab50336119e911429340b54a14fd64f3ac6cca9699973b70b6d5e9dd4"),
    ("include/flitzfs/uniform_lz4_sweep.hpp",4753,"1675268461a3a5f0b0eb02bde0112a7d236a1673f5e0499fccb9a0a8561fa034",4841,"426522d0b09068c6e4e0c9baefa5aa8c487117cea55cffcfddbfd64f42fae9df"),
    ("include/flitzfs/uniform_lz4_wire.hpp",3939,"8b1a6bba3f6b8e34424e11bb237fd2e77f366b64859ac68e348dcf03c57fe49f",4011,"cd920ebae00a439664c5f4451f4b02df07a65eeea58e95a8561027ea6d81de4f"),
    ("include/flitzfs/volume_head.hpp",10219,"2ec46b9b6d6c4d98b1dde31113425dd5b92c4de07164b707da755ed587e90401",10383,"1fcd8075d4ebb79565e1060999cea40487153a57b891fa326c539b940a6049aa"),
    ("include/flitzfs/windows_path.hpp",385,"2b93951822313b5c4e4efbc91465db367565e3b29fc4d5c1384a76325eb975bb",394,"b15d3795afb94d067082a01bd840143471d14b4c974e0d3aef8ce1a79eee284f"),
    ("include/flitzfs/worker_wire.hpp",2611,"cfbda5e82387a8f03c73ba3ffd25d2beba0b4af74c81b2fca59e2cbada8f1c71",2665,"7732671a5ab2402f587b6d8bcde07cd027c94fd8736aa24536306df579dbf561"),
    ("src/byte_planes.hpp",2012,"2ab842c8995518830fbcd0767b4bd1e23f8bcce0fb15ecb21bf0a4a2fc87071b",2063,"5fae096210b7d5f20635cbe41a21e68faa8842b113e808f8b1567deb2b155cc6"),
    ("src/catalog.cpp",6592,"cd07c8bf61d068f025f79ecd231b8c3616a7c926db2778a0ba3e1d4e91092801",6747,"2ea315095d578e3cac8ee5a5440b4b4507c763c64c34bf16bca8bc73e50b40e6"),
    ("src/catalog_manifest.cpp",4527,"3e0b003d7e9a125151461429a67ba6482892afcdc9841b11844ec55f256da127",4628,"12363272f59fcea1776419043c0a7bee4da4d447218c1de77e4239bc4fa7992a"),
    ("src/compression_probe.cpp",5055,"c57e444c7a8c16bad5046c978c172338320c24566b32e4ebbbfc5c101a2051bb",5144,"cb947b051f7ac6cece41756a5baf2e945a2788eae3d7056688cd8c332f6dfaa5"),
    ("src/container.cpp",21556,"1ff6d4aeb9451044186013a9be8b002750ae5ca5d8c74b7757be371231be1961",22034,"a656c925ac8d8214663f54e1cfbfa38e055a5f71c7eb1812ba81687d99516565"),
    ("src/dense_allocation_placement.hpp",3221,"d6416dd4d0d359fa237176c3ad04eeb1de343c9104d5a441296d9b3789e967f8",3297,"ad6c3949306208220acec038f806bf11219fc5a613cf88ecc2da837472804bd5"),
    ("src/dense_volume_backing.cpp",77685,"6b54a683f69d791452f8e2ea3a33f134dc2abc542d08b2d2e905d4b9d4100792",79319,"e7754447aa5184510f6207695e9223fc7fc9f374cb21de1e2c880b002b1f70a3"),
    ("src/dense_volume_backing.hpp",11126,"d08423af77c5de55fbb257d94f81bc1607f3fd64a999ade45358832cc90ad2c0",11291,"9c4b94c66a23449fd441ff2a91550007e1cc88251842a5804c9b30547bd5893c"),
    ("src/extent_codec.cpp",11354,"0c7ae78a08c469d47e80200e5584452122aa4fd0dc11c4a8445e6c72c6a245b8",11588,"a7c13951f82e726a29b776b1d8bfe8056e41efc708a42fe69d43bab9cb2f8c23"),
    ("src/extent_codec.hpp",1122,"6ff1299edc17250937e8a6363f2caaf28666a9e30b13f231b37ee45d982b6179",1147,"53b87803f374b9c8ee98386cd27b741f2157dda27ea9c85a2611487870ecfcc1"),
    ("src/extent_size.hpp",616,"f6f2ffddeaab8822de485a8fcb879f0d3bce8ecd0dcd7d7269dc882569dbbcbc",635,"ff528268994d476b999ab485659014ca50b4464862473ed8bd21e3d50a74feac"),
    ("src/fixed_file_carrier.hpp",27461,"9305791388abcbf2be2b27b0b16286e79d2251f7286a743fb9b9ebecd1c4c9c7",28040,"4e456b3f073adacd4539d2da0113a8e0b518333c4d4fcdab95ff4d93cc4f8860"),
    ("src/fixed_file_carrier_seed.cpp",34407,"583eeb8e0b0ed5586b5b8780e8c5bbf9994ace44875bc78eca627690df46f13f",35116,"835e21d356a103fb98209db204c812eaabd71652b0dbc4a348c7c26f9d08762c"),
    ("src/folded_checkpoint.hpp",887,"3cbdcab278ceb21098c40111da310435a9bdb8c4fc223f0e8a17176ec0aec78f",914,"3b08f1d788fc4a4a276c85124ebaa3efee4674d632da3dd3a529bc9d1cd85e08"),
    ("src/gpu/native_group_decode.hpp",6828,"d82b1508a2e2202a814c7320536e4ebae342b44b90d9075695683cd7ddecafb5",6995,"4cb30672a795eae9e8ad21c75de9b22866dfd5ed9ca647f3ff47efc8f533389c"),
    ("src/gpu/native_lz4_decode_layout.hpp",2827,"fb273f8f257077933c363472d1057f31e39914e063f7190929ff0f05ceb6791d",2907,"98002ad7fcdd39666b2c572a0d27cb70fa8a26c68d72137f65cfe1ba03a4b407"),
    ("src/gpu_batch.cpp",10297,"9ce483ea0456458dbb97e1068a9431a7c0a0e535dd6a8c98122fa663ec2d7528",10477,"478d46e6c750d9584bf758a6ccf2d6b57f177f2e0df4bd768a2f2d40aa748156"),
    ("src/gpu_lz4_slab.cpp",4541,"67beae3f73f6eaeba22d3792bc47d0fc4e0b521b34069e8c66cfa4b14402a538",4630,"e3445e9ea36c9b5128d149d38a2996e2ed9eef1deee18c4b27c6ae79382cd1e0"),
    ("src/gpu_lz4_verify.cpp",2273,"aaf14cf4d86b6bef201dff7a5dd1d161d7b91e7375e7571e667072f81f44a226",2323,"b08cf89c0609af9a5a86b9cac1e527a951575d08b66f1f2c147880c7a67959e3"),
    ("src/gpu_lz4_window.cpp",7076,"c149a4048a00c98cfaf7f4a7c200f49538959a1901f8fd10da09fe6d7421c41c",7209,"3d1fc5430b8b726b1a0f8a55a585f4471aded62891bad9920d9690d24ce29499"),
    ("src/gpu_match.cpp",3725,"4f29e57917f7e4af2ed68710b20f4f38c35ea2bc90878b1756244a495ee54cb6",3808,"c6894651194fbd5c8b8c9eaee059b1dc282f86388bd1e61199d82e3b83f53346"),
    ("src/gpu_match_canonical.hpp",1828,"646bf9fee205d359bbe046b2e1a058a86b91f485abdd0e18aaf6e3028d5e3944",1863,"626be54124ab526401e684f824edabbe7a1e0d27ab2a8793e94a300c0a84d3d8"),
    ("src/gpu_recovery.cpp",8882,"78d94fb80b5fd021afecb7c10e97f026453deaa6a0c31f6c83c0fa5c7f90d3b1",9060,"dfb8f0b982d90a5de822651012e6e1e8f3c742b2288db8fabc64f9a4a19626d1"),
    ("src/gpu_request_id.hpp",266,"03c62aee4f2316bfb09cfb0ade487eb3c4f0283353eff474a4a1649a1b495053",273,"65a3840028bf94895c9a352532441b6152539a1c9b724ae2171d50ee7b59db72"),
    ("src/indexed_coherence.cpp",24907,"23b8fdeb2f16aa5379ce18221a5770f1e0545f0aedf255150d7a037f140e2dc4",25352,"e4b682a305a1fb7ca0309ff355da2e6ebf072ff603df8fd900ea8f5a6af0859b"),
    ("src/indexed_names.cpp",4649,"41efbf790138d81d24ac18f872315e67a89389b715d321ea9536de286be417f6",4766,"5eb64d422806cc02b8429dc69ffac765ce3f6053075b1aafa0c69c27aeb6c470"),
    ("src/indexed_names.hpp",946,"99937ed2b3304b806bbe4d6a28c1b4d59837897e45de4b3e57cea1647b003ae0",973,"f817d898fb49dbae67d532a2ba19c12c0df74ef1bfaff39d4036c967b9d9484f"),
    ("src/indexed_ordinal_ranges.inc",3591,"e41268f10b538ad8c19f5ce1901e5e095da1417c7b0ce8c9e6e2aa08f8a00920",3729,"b2cda35430a9cde06563224c867360d41e7b4e43141009062964bbc28206d7ba"),
    ("src/lz4_version.hpp",357,"2df9f7ebb4b7908655f8447c5c4c11a5967c02b867415444acf6ab6762ba42f3",366,"e499562191fc3a2b2d8be951c2905b8176787ea8bc5cee15ae726be8bd5ddea4"),
    ("src/lz4_worker_wire.cpp",10752,"820813b416afe19c2d3afeceb2945ebe4f308de0aeaec933f6fe9d8d662e45b8",10962,"6d250bdd13ce01abb356a58c96afc0d8b6e5452ba50aad30120e7358f2defa5d"),
    ("src/match_worker_wire.cpp",6050,"e0442012644297447c7d31fe7b5ad4f81811b95f7497127e53571e82b7f6cb75",6170,"0d91d830600c0cc95f88248bcc599b92d5df515552fdd2ddedfea75e898ac262"),
    ("src/mount_plan.cpp",1009,"4c05d12e1e3f0b2ce958719f9133a83cbaae90870f469e325e652213c27d0f65",1034,"4bb85c878ecca328510e7b8fd7d0988528a62d486bb480f8deb5e211561d741a"),
    ("src/native_capture.hpp",2709,"770f49ffa6b84a49c06609fc4ece11a4ddd240274cca78611d1e97c42dfa77ea",2772,"a162d5a6753ef890b88d1b2b3dcc171db7330b0311e9f1a435661aba7d069761"),
    ("src/native_creation_validation.hpp",1179,"b90e067503c73ef299b7ba58e0f9a93ab40aae20c3ce486de17689b2ada89718",1208,"9dfa3bf58ede74e786b16a04e57fdedf7f8c65094232d50b2bc8a690c5cf249a"),
    ("src/native_filesystem.cpp",185100,"2829ea0d2741d6c6601693989ffca1781acc2908513a568ea9a30f2bc2c97bbd",188375,"0d0a9b7fb738d2a7b23c62da777e754fdddc64d6aa36423dbfcef66a46b5446d"),
    ("src/native_group_anchor.cpp",42178,"35e8c685b1f3c9fef17ea6f06e6996a6012b329ee6bb45afd8cb725ab438c68f",42984,"44d498406f5674128a6b377be87341e0e5f724600925366a5c6d35e0ad8f1daf"),
    ("src/native_group_anchor.hpp",8268,"8d8d456024732dee94c4918f2f99e0a4bbcba73085a59f14c8c0283341e059d8",8430,"0df749f1a574f783a31e7f8db6f270d0a07f48394919774d009a52b9e6340542"),
    ("src/native_group_codec.cpp",51370,"13df68cb81e013284ded8ffad3f9f16b4a9b6d3ea4964f18a627d666325ce6f3",52472,"3ba0b1d63dbd8475437e9d13e40fc279e88e7c11fa6e1df13f152b8c0fdd90cc"),
    ("src/native_group_codec.hpp",7678,"a5ccb374d2f6b9b3e44b3915a59553a277a23a4feef3a938ed67a56a8df2736e",7820,"b124530affb39c9e66e2177c6c8fbe92ef88aa7cf9eb2bf4dd3140c9692c2bfb"),
    ("src/native_group_lz4.cpp",4195,"b08c979109a648a7122339a67d9e07c162c3ad8d058939ac766fe0ecfea02719",4300,"9eca31cc92ad0a5d47cb72d0102b2b3cac8fa9054bb299298189d8b912bb642e"),
    ("src/native_group_lz4.hpp",878,"ed96fd4bdc1273b1d6410884e535bc121c47bfe83946626b244a5103aad32688",898,"337cb060e2e19fae8507a59b62526a3d7012630f9cc1264f4e365eb4f490ca2e"),
    ("src/native_group_ordinal.hpp",2437,"8f95dd4f503c944fc90db9ca801e64b2c43fb7e6a5efccadb2c7a7c177604fab",2494,"22ad09a72bcdff4d76d19275f3d44a1e15169c8c655deb2e8208ed54beec5aee"),
    ("src/native_group_read.cpp",4324,"9070e35a9a1407d2c4349d1fb5680899668df3c41c04db9b4876805a3b5663c2",4420,"c288f6a844584ad523a670771b75cfb7ed61158edefd5c9a46a655b66212bbef"),
    ("src/native_group_read.hpp",3879,"33081c049cda1a2996651dd863d9976fd64e09aefac42f2380879cfbc7480b11",3982,"e28967e3180aec6d0c916bea8fc958019a9e4853a8a7be1139920316c1a9f833"),
    ("src/native_group_read_wire.cpp",12330,"5f8dc3659a9936c7154f4b8a258723e22a9f9a41b32849b537e8f17c3c45191b",12559,"73b42e6d44ea29512804ce123343fde70365bc6112f5cb736edf3208c930a9fe"),
    ("src/native_group_read_wire.hpp",2604,"5054c62415298c2a5da778cb8798759fda4f069a129b255425744ebdda792ddd",2667,"b857e490f7f65b2da64beabef1030a15d23050b1aa17afcc02a72de1dec1ada3"),
    ("src/native_hybrid_backing.cpp",35005,"8a5c10859057574301ba8d3e9b4d0a184e2485f19a25135139df68ea3d676902",35717,"e79673a937efead86445d979d730e2cb925c305ff0742dd21f94745ff960c751"),
    ("src/native_indexed_volume.cpp",193727,"bdf5866c15282cedfad082db709eda9e19c4c82ef6e086a016076df6a58898eb",197681,"3cb0b892fbce2f218618b62434d5bca26bbc4aa2f7155db12a6f6208b98a20a2"),
    ("src/native_indexed_volume.hpp",19848,"ce3d218af7f26be31f0b32867effd3b201b0ee3fab98bd648f0f06f3b8e8c3cc",20249,"8a2d57fcf8596712eb4e4d7451163422c5c5d4d773bd2034d78e41969dc13d6b"),
    ("src/native_lz4_decode.cpp",3686,"74866dbacb085a18cec7040c43752e1e6dcbc933ea9bef4b9db9b424212ae3bf",3764,"d27879e9ffe3341c7fb675f64952926c41286f5605e8eef894b3a01b3b66d72d"),
    ("src/native_lz4_decode.hpp",1389,"87256a244b6f476eb198793e9c5af4535bd895c05bd7cb6907781480576597c6",1427,"b41d4bf98abf6c5de8867515f23c82330279d31799009bdf91a782a603badd05"),
    ("src/native_lz4_decode_wire.cpp",13245,"76e938084f15c574bf38b32c87cf3ec3099e9bbdef3a8373537a0eb71793e35f",13525,"fb1ab05096dffe8ad69de85dda1824c824a6b033408acc0a2a1872ef14d20931"),
    ("src/native_lz4_decode_wire.hpp",3203,"8fb91603c7b5b362f4626e5faa7240d21c79d27285b61f901062ed4274cf0aea",3279,"ff8ebeb89b79003f400b6dc26fb911dfbefc95eeb287b3c966d69a21e52f4bf3"),
    ("src/native_lz4_read.hpp",1558,"b934315cd553dd7f033e0f318a4c8bd95a00d2c59a74350938a940b95eec49ea",1605,"39e3b8fd9ee628e4920f7a828a6d0fe987c5fc0c24d3a1b260165ca4989eabd5"),
    ("src/native_maintenance.cpp",119319,"6b264ae389dd84a686c62703b6d71d96cc58743f8502eff49e4b3842a206fe01",121575,"85603dc1930523576a36747994eb74f7236b6a8eb9feefccd49fa4549bfe45f0"),
    ("src/native_maintenance_source.hpp",3847,"fc2d66d241f85fc52bab11131bdd455159d49fef4b5c84f9687a2361d5c3b862",3932,"4150819b8066f27f07993e890c09ea57fa66b75ac70e86af7eb651ebd055ef60"),
    ("src/native_name_index.cpp",35032,"6c757dfeab1d5196c94813c61b091f33e614b2b83786c04444034aa3f510cc12",35851,"992b0db359c81c3695791e28d25bde9053b8447dcb0cc887751e4bbf48539546"),
    ("src/native_name_index.hpp",5688,"95ee1630f7dd2f1074562d09c553f7ace92debaff5a8fc80e7a9c625cff7fa53",5807,"9d72c07da5c826073e495ac7e8bec628e2e71474fe3c6ce10d0b456cb67429c7"),
    ("src/native_object_storage.hpp",10201,"97252637158b36fac101b933da4238bbaa3471b9efea5fbff30b89fa60cff9c5",10370,"174d67122fc1938d6c1ad5464a213b3b3905e014a512b0390c550e71ee98484a"),
    ("src/native_security.cpp",2112,"f0496976f7f6dc5a31f3d902199d81f553c55c6b59db8dabf8683ca1336f7268",2156,"5f1e4aa724da72a35e01bf49e98614f35a83828c62b68d39c44226fada63993e"),
    ("src/native_session.cpp",147781,"26ade4172f42390dedd416da5c260c4e6c1352d45871d94136c6d2d36c5dd4d3",150394,"802262ff363e3675e3f33ed5d3c026822518dd0ee4b7bccf65dbb65329862cba"),
    ("src/native_volume_file.cpp",71885,"9bf3186262b68d587c6b423924bd3cb55bcc5bcadd36ad03befc27a9fa78f893",73208,"f52a46a9dd84c20b9bc39abf18ebf0638705f56e2f4425ece73998f377077a46"),
    ("src/native_volume_file_geometry.hpp",3250,"dfb24c6104c2eea1acfd4409547d642c40234aac84499b2a343059482d8fa1d7",3311,"9a7b6b9f9dfcca9a1238bd4fcd2451afa90d5aebb18944fdf47baaea3cd9f77c"),
    ("src/native_volume_file_reclaimer.hpp",8079,"903e1c575d8107f5ad4b30b9c2f32cf1af525264d4c75f387734e09a19254cc5",8206,"886809e141ab63b5f7761635746d4f57a0a9391974a0e4932efc0587cd989e1c"),
    ("src/new_file_writer.cpp",4115,"806b946d8d282c34d34cba9f19254e43927c533bb63b569bf2a44967d2d26a88",4233,"a98d2fea23c5979cdc108b30485d14fcffd5d5e3b71d4c82caaf4de89ad33b1d"),
    ("src/new_file_writer.hpp",709,"6a7475f9c3b23ec7a34d4f4dfddd644e3865a2a0e000f550ef26cf54accd4c67",740,"456d5a40fe2a3aa3658b088c4eef5dee87dcf01bfda5b72e2c19e94a16645ecc"),
    ("src/object_store.cpp",48304,"557a00a085297dbbcda5fdd1db61e2ab4efe24743d837fed572a1eeba1f473f7",49177,"3a5b8c5d004582f6f59a731c166ef1d8e5c7c07ef9a3ef35fabf53d0f1d724a1"),
    ("src/optimization_feature_wire.hpp",592,"315019d15fe0466f6e147a86da7ce78880b00c2b2d0b5ff82966028ff00b2c7a",605,"48f4d9e0a4dd85ef4d5bb3f0ada9070fa9d8cbfb439fc21157f19c52db06b536"),
    ("src/optimization_state.cpp",37191,"1a4865c04333ade62bc7f486c3f3ba4e012735cd6af4b9c67e9d06f04d51a585",37826,"957cc92c9ffa615b04f8d04e25f7839de1bce4ebc691a47407ef309ca39aee23"),
    ("src/ordinary_inspection.cpp",2464,"21f339a21d4eae987984b55fcdd2fff0b8a6f3ddd089f6182cd45ce497436aa1",2498,"ee913061c2b1ed3d7107e80b44911e5e5f1864babc15104a4ab188842ec721ba"),
    ("src/ordinary_inspection_internal.hpp",802,"b0253dc21ec791a3b895eda56ef03939b1b4df393838b2019c90e7433322fb41",816,"7cbc83cceaf241159589b200db84cd72d476a701f853d017fa1691fab90bfa8f"),
    ("src/paged_physical_inspection.hpp",8184,"fa064b9b5e00c731c381605fb7baf46a3f7893335aa2fcb8496b1913d923e5fa",8325,"10f54e8809d2d5f5677f07f1e85aba6b6bc2aa973045f678badbff186ad271d3"),
    ("src/paged_root_geometry.hpp",1162,"fb078d105c83d3878ef5908ac23f3655e3241bac6a13f7a424b664046349eb5d",1194,"d5da011cdce9a93cfd53fbef559663cc9dd7f420225604fe5b3e21ffb7a7b6b1"),
    ("src/paged_store.cpp",229583,"50a150f475363a330156f722cbb85f3d503873cc8e30467e455485fe3d6235a9",234117,"bc3b1c8a91b42418bb3090dc9f2af7a35f49d459cd5a3aa3b4f493adcb94d448"),
    ("src/process_budget.cpp",2780,"591a878760b9bbad3809249d5ff18ddf9ba64d3378618272309bc5daae314c28",2836,"f1282ea2d49139ad952d02a2dbf7999c78f14ffda04f3ed0020214a241abe470"),
    ("src/projection.cpp",7717,"1872292a04bc6ed5b8b07f055b9dd13effe319b325d75c35d155e5bc628c47bb",7873,"8a92cacec7ec6476f62cfb7f3b21510d99fdba02bc9922c3fafe6391ea665a52"),
    ("src/protected_stripe_image.cpp",28081,"891b93065dd8f5e850b3e90deabdd554a80ae698125b4c2aff5522ac959afbc9",28678,"4f83c1ae739947c1df3309d5328104c658e8bbdb737bf5c2f80efbb0d3f9e3ce"),
    ("src/protected_stripe_image.hpp",3992,"82adcc3d609f0252c278d1abad37e581175c888587eef63f2cadab4825ff0e8a",4083,"368bad515535288257f16ea97a826ea1537c6927787a36949f42d0e7c3427d92"),
    ("src/read_only_file.cpp",7954,"07db0db8a0ecd0b599e793d9e0d21d8573b019ce5960522b23f5f4bdbe1208f8",8138,"6e9efee765baac6dcf93c2595956968a1cef14b10e355b0cedfcf0e16ce9fd56"),
    ("src/record_digest.cpp",561,"b68ca2a3b9da77944069f9f93deb553d6b5dadbe91c5f07cdf19599249c3c238",575,"94890dd139f77e01bdaebcd59fe8ec7f71239e4c6103e412de0c09231590b134"),
    ("src/record_digest.hpp",344,"dbde2f3e8f2618a066ae352a61c1f30e5c3f8abf5731cc083740119177866dfe",355,"56d0004bec8ceb5829218a2c7858029d8b05d59967dad038009af8096f8b4686"),
    ("src/repeat_bytes.hpp",821,"f44cf41e1e630045c81d198e7c67fb846675ce228a61bcbbdc7c5b496884818c",841,"0171a220b6f87e6c257669c0937ac32529d2455ebd70cba543a6a9aee03f8e21"),
    ("src/store_codec.cpp",34955,"884bd8bcbc2fbe0d8a12e6f7e49f117e4452a326501de206b909e3326ae3184a",35683,"4650f24979e4c52d98590937d05ea8acb546cc90408f5d6cbc96c525756b378c"),
    ("src/store_codec.hpp",6459,"c379bc7660742b15bbcb1d0887d61299a0b853441d28c6b0680f666d8910aa00",6579,"ae7d042c46609275251d245ba50d8c38d941501b529abfbde1cc3cc73cfabf94"),
    ("src/store_file.cpp",68422,"bf3b0514e6d3cf1c5ff8164699fafbe42f140382892bec7a211c85aec653bb8e",69766,"a6df8cdea6edc58191ba1b24a0f2fae96f82dbe62654a8db07e3b849b8311f4c"),
    ("src/store_file.hpp",4828,"8d4ad6d75c91bba44f8379535355f90beed83fe8a82ce94762593c92e90dde49",4922,"e31b0b59e11210469fdbc6676fdacfc44569a20a534eacf111e50929b7da5e0f"),
    ("src/store_read_scope.hpp",1270,"36221dcdd187025ae53b19428d812ff2d797da98bf33ca94cd6540d1bdefb5b9",1308,"a68c4373dd18ccc99e94d3f01491666f16c1e0dc66971d1c098e24fc46e6b254"),
    ("src/store_zstd_budget.hpp",1215,"0fe6ec644a253db38a902bd10214eaff2528c8bbc41e26dab2c9e39a4d6313e3",1247,"08a368ef86ed3fec75bf292a01d175e5ac8afdea48b01f102795257595e84f18"),
    ("src/uniform_lz4_batch.cpp",7507,"04741a7f5fbfb0cfc7c6386e3fd174d9c39dbf6dc843155737cdf1dc9d159970",7659,"9254e585b3376ebd8765e28b6bfb2214d8ddc8f88af7bfc5a70b2bd1aa31492c"),
    ("src/uniform_lz4_wire.cpp",15885,"a62f8494444153e65e2b634beeddc4c9048db9b0fb29047e35f86bc9088ee8f7",16153,"bd5bad1d1622a8fa10dcf2eccd5b084560a295e77c39c0036f9f553895b8eb6f"),
    ("src/volume_head.cpp",34489,"b2fc649d1a50567c946a1999eeed250f8e0519e56b10f2ba273f4a4e1934619e",35068,"86566ae35d865ca8213d4b559329017d13fe4ca1f508ae769b374875f2d2c7c9"),
    ("src/windows/fixed_carrier_output_transfer.hpp",7503,"906d2d8eb6fa5b2277300b830aaa2237e14e76a1ae15521495d8fad231b909fd",7660,"cb985a0da43306c7749adba42959e7ba8eda7b00fd8e5e051bc37e7b1e066c3f"),
    ("src/windows/fixed_carrier_worker_transport.hpp",38103,"c37299a884ede50c89968e3aa23540df7abb742dac1cca9ccb8b33f589eaf288",38846,"8fe630a206f4c5adb9afa4ea6c9ff1d2bbf5f6ff174ee223e92c86790f32cf44"),
    ("src/windows/maintenance_backing.hpp",3911,"3082466799506a97e4d11bc8695ef873e96aade0d7bfd5b6cbe9b8769ada2dde",4019,"7449aa9c933bb6cbc287c9fb64319b6e505ae7ee8192bbd31707c9662fb18b80"),
    ("src/windows/positioned_file_io.hpp",4097,"d457f9761beb350a96c494ef5c0717f768227045af92b563f15ed90e929ebb2b",4197,"b43edeaa60586cf39647aad4397dad4fd1d894f3c53268dfaa6fb9ac8ef1146e"),
    ("src/windows/volume_file_lifetime.hpp",1147,"95f6f771bbeb0181a4f2bc4a6a52b400ef3d019a8c5fb9df0d752f40ae6dd10f",1185,"1bf226fc042f5d3a40bd8ef0633d1c7b89837519ca815ebc99b567f27fb96126"),
    ("src/windows_path.cpp",2423,"88238686bd2cab543ddb823ecd0b2bac1b5cc6a1616ac655ac8d4e9c8746ac81",2480,"8c83b276324e32bde4ae6dfdde4c811c938da423070c885dc0b18780da99ad4e"),
    ("src/worker_wire.cpp",7356,"ecca198b2eb318a67089b173d5b6f0865bd3eb197db3c85250f5d4f45fc22dfe",7488,"75c2b170cfcef550cac6dad7b7ad2346c8ac57941ffb4e4ff7562a813c29352f"),
    ("src/zstd_frame.hpp",892,"c31ea8537b3898c8b31eb68a84c1e8bf23f25e2f6071c9f00222b4f9f6695fe9",910,"53f125bf90c4395c34365a75e961ae2babdf0be93ee1467dd74974421934fdb1"),
    ("tests/blake3_vectors.hpp",2840,"84e2f578b1a057d94e4c9abe0c6e0eeb565c22c3d3e1901045e49bfec78bf3bd",2883,"8cb071deb3a601ecfb193461502684ce1b6700ece4d0a5cc4f273b7806e92f2c"),
    ("tests/h10_c4_durable_receipt.hpp",20422,"04b7355838b342479d32cef6aec2c6cafc65e85d23887b3231fbecb422f268ec",20772,"28753fd4b441b760f8a62997127376b5f93ccfe06aa8e09f5275e1032f5a9bd5"),
    ("tests/h10_c4b_journal_transport.hpp",10061,"7b5b71e7e3e0be8e7f2200b51c77aeb01cb056777de9ec0073d69708aa1069aa",10234,"203da447290d2ea1d2d5a79f0e1a49c2f138615ab170051fc9b017ea391425d3"),
    ("tests/h10_c4b_native_journal.hpp",38566,"9d75c6e4862bc800099fc3616ec67e5a2de136653e5d00805bcd1adc705aaa4f",39226,"3178e0db43dd74ac5dcc15dbeba8b0135d247a29e232c0b57e9d52bdedab4151"),
    ("tests/h10_c4d_native_protected_witness.hpp",20465,"662359ec8a25c1f5388ef7882267df380f7a6d9237fa2d31a396a55a04d41f42",20837,"3577a8fbc10e9b05ba5b08503d37b2f17cb0f58031292dfe8904087080715d11"),
    ("tests/h10_c4d_native_witness_scenario.hpp",18536,"14552ad6d496f37c4750455b8d0b8c94e0920e44e19ad8ddbb322643f01113b5",18854,"0d88365091f30bc827e0dbbc501f43342eb5e7477f9bffe03f514bdb6413d4d3"),
    ("tests/h10_c4d_witness_model.hpp",15210,"0e3be9f6306c8e533c02c1144df6e5e3c7bbc9e8b6a894c13fe355c4367b80ea",15491,"4c91056bacb1f9ad5934ac37177361a19d078bc2f864264a669331003e3cdbc8"),
    ("tests/h10_c4e_anchor_model.hpp",20935,"459eae0f64817243e81fda879ef6f215da9292cb6ccb9f4b90424793ae8aa7c6",21328,"bb441c124ff78db53939132fd197a88d7499c2081c82034ad91461a57c1c3f4b"),
    ("tests/h10_c4e_anchor_transport.hpp",11144,"9e4de6cdb0253e38867d770cc11bf04fbe3d2fb98f393b27590dc5dad35f384d",11319,"be6d953c1eaf08cc742b2eb816dd8ae7534ceca7d55122f4be85becba09535ed"),
    ("tests/h10_c4e_native_anchor.hpp",34824,"2575529b432b46c0e816d7f6abc973afc64ae4b4f5f66f79aa1e094e44d329da",35420,"edb735b6da9942bde580ce4ba3369db79d2fc4f476cdf2f0abeae695edeada4e"),
    ("tests/h10_c4e_native_anchor_scenario.hpp",24347,"6bbed439835043ace28568a3dbea3cc5c948223afc1a187a665e4b7f6867eb3d",24731,"aa5b492862c8211297b82ab95b78d662b274a64a0a0681297e606f1e1171559f"),
    ("tests/h10_transfer_output_stage_b1.hpp",26032,"28cc9a6c707781051ec40226449624b8d404e2f110e593670805c136f43b59db",26481,"5b77706729f61f00aef8bd705a2d0ec6e8eb1fd53d2203476840111726bddfab"),
    ("tests/h10_transfer_stage_a.hpp",30225,"d0dcc75d21b0e3f38fe01c1c1ebc839ed6eac9d0097af505ca3eba97a8e6fe6a",30844,"594d9ab6219276ab9360d33ede3e1c1d7f39c7b95d319294d4d0f034e057fd93"),
    ("tests/h10c4e/CMakeLists.txt",4095,"86272c59d35f6981cf54c296a88e080886dde7be28db35c3bd144948645beb1a",4172,"8f486008a791174d7009b8d0599384fa434d283cc4d41506af3f647f688a1822"),
    ("tests/hosted_h10_c4e_anchor_model_controls.cpp",25593,"0e2db3fe4c27f088d72d60225c5ea589bdde7d935832b2db82f6a6cd0fb7261b",26071,"f2113e1d7e35569424f1d38b654c1f066c65c959ccf4cd3924513f89cee7fee5"),
    ("tests/hosted_h10_c4e_native_anchor.cpp",28807,"6348c36009c7980bb243f3288d711a2699f7858d1ae48c41e181968a6e673c43",29305,"97c4545fe5731bbfd6ad7e654598fdea9428ec2b4813364c083a108102994606"),
    ("third_party/blake3/LICENSE_A2",11361,"00fcc7a934ddbc9ece2a7cc063ac788e284b703b1d705ccbba72d462aa97921e",11563,"3da8137480af96e14b27ac9474c6a76a0102596493e5ab075ba98c7ffc64d552"),
    ("third_party/blake3/LICENSE_A2LLVM",12267,"a5695f57ea0c221e0e8b7d784ff774c35e88c3d3270353646a925880bb3492cc",12486,"b944109ea368e9bf114cb87a21a7ccf11edb6621fe0bd8357ae51dced0afbbb3"),
    ("third_party/blake3/LICENSE_CC0",7048,"a2010f343487d3f7618affe54f789f5487602331c0a8d03f49e9a7c547cf0499",7169,"f4e7f373b9b996950337e8d41a4a2939c2d90b7725e9baf3d5084a22717ad328"),
    ("third_party/blake3/c/blake3.c",28945,"b118ddf7cf9e6e5ef3fded72dcb1acf9dfdc4ea923cbe4605900ad6ee9afe1af",29596,"8d5332f5a6d6f8b50c9598d7ce3bea3fa57f4f831258164df4a6c5f72f0b1004"),
    ("third_party/blake3/c/blake3.h",2923,"46d19744aa113945880479fbbb7405e60f0be6ab6a64cc9a7f516206a97bbeea",3009,"7fb4f9019658f1bfe9b9151081f1fbbe3efd27c8135b902963f837cbdd081430"),
    ("third_party/blake3/c/blake3_dispatch.c",9189,"134f21550138c0af6312925c988aeee35df287e4119e8ad1d206fccdb2238fe3",9521,"848e6405067c7036a07963174dbca69702f689c8011bb2589f48bcc5c0605246"),
    ("third_party/blake3/c/blake3_impl.h",12054,"d388dca3574602c8849805ea3c8c0a12d082ac0e428756f305e111942f099af4",12387,"984691acb6d9f09f491baee57e8f89f66931e5aa27e76c8023056f33589f5fad"),
    ("third_party/blake3/c/blake3_portable.c",5889,"2bc25b0dad67b4329d0b49cfa075ab2b0d04e424addbddc4e9c389c52a192524",6049,"abddd44072ff36b41766ebc42bfac9c19d5c304fa6420e0e418d419dd67a4971"),
    ("third_party/blake3/provenance.json",3286,"2c15297cf25f3374c0f8d49efc420e4df6a9e8d6073d67c3e2e966e59d1ed82e",3380,"f1d4b71797c34f9a5710ceaaf7d06427ee257eed0ff1eab26281a3c05a22f4dd"),
    ("third_party/blake3/test_vectors/test_vectors.json",31922,"dcb91ea8accc77e6d6e632af7cdc1a99a9f3ae78cf648da595c7d064db32f624",32139,"a44da60f3b729087c08fb13e1edfbe84d2dbbdc225bfa8c0467bec45ab349a29"),
    ("tools/ci/prepare_hosted_tools.py",23773,"d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15",24276,"8ba2b2cb7a8a5648033723d114fb84f27d3171cdd9f30e1b3db75876aa12691a"),
    ("tools/ci/verify_blake3_sources.py",2065,"1da2e518eb639cc6a9b2d58c32027fd4a48d0ac788faaf18641a2ff4bd68bf0c",2096,"d559a3e497390b3eee526bdf16156d9a3f530322030e6333711db6450ed73be2"),
)

def need(ok):
    if not ok:
        raise RuntimeError("H10 Stage C4e hosted admission refused")

def held_bytes(path, maximum, single=True, role="helper"):
    # CPython Windows path stat and descriptor fstat need not expose the same
    # executable mode or ctime semantics. Compare one native identity domain.
    import ctypes as c
    from ctypes import wintypes as w

    def checked(ok, check, api=False):
        if not ok:
            detail = f" win32={c.get_last_error()}" if api else ""
            raise RuntimeError(f"H10 held role={role} check={check}{detail}")

    checked(role in ("python", "helper", "cmake", "ctest", "configure", "independent-anchor-exe", "git"), "role")
    path = Path(path)
    name = str(path)
    checked(path.is_absolute() and path.resolve(strict=True)==path
            and re.fullmatch(r"[A-Za-z]:\\[^:\x00-\x1f*?\"<>|]+", name) is not None, "path")
    old = path.lstat()
    checked(stat.S_ISREG(old.st_mode) and not old.st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT
            and 0<old.st_size<=maximum and (not single or old.st_nlink==1), "path-type")

    class Basic(c.Structure):
        _fields_ = [("created",c.c_int64),("access",c.c_int64),("written",c.c_int64),
                    ("changed",c.c_int64),("attributes",w.DWORD)]

    class Standard(c.Structure):
        _fields_ = [("allocation",c.c_int64),("size",c.c_int64),("links",w.DWORD),
                    ("delete_pending",c.c_ubyte),("directory",c.c_ubyte)]

    class Id(c.Structure):
        _fields_ = [("volume",c.c_uint64),("file",c.c_ubyte*16)]

    checked((c.sizeof(Basic),c.sizeof(Standard),c.sizeof(Id))==(40,24,24), "abi")
    kernel = c.WinDLL("kernel32.dll",winmode=0x800,use_last_error=True)
    def bind(fn,args,result):
        fn.argtypes=args
        fn.restype=result
        return fn
    create = bind(kernel.CreateFileW,[w.LPCWSTR,w.DWORD,w.DWORD,c.c_void_p,w.DWORD,w.DWORD,w.HANDLE],w.HANDLE)
    close = bind(kernel.CloseHandle,[w.HANDLE],w.BOOL)
    kind = bind(kernel.GetFileType,[w.HANDLE],w.DWORD)
    info = bind(kernel.GetFileInformationByHandleEx,[w.HANDLE,c.c_int,c.c_void_p,w.DWORD],w.BOOL)
    final = bind(kernel.GetFinalPathNameByHandleW,[w.HANDLE,w.LPWSTR,w.DWORD,w.DWORD],w.DWORD)
    read = bind(kernel.ReadFile,[w.HANDLE,c.c_void_p,w.DWORD,c.POINTER(w.DWORD),c.c_void_p],w.BOOL)
    bad = c.c_void_p(-1).value

    def opened():
        # GENERIC_READ, FILE_SHARE_READ only, OPEN_EXISTING, OPEN_REPARSE_POINT.
        # Neither data mutation nor deletion/rename sharing is requested.
        handle = create(name,0x80000000,1,None,3,0x00200000,None)
        checked(handle is not None and handle != bad, "open-read-only",True)
        return handle

    def snapshot(handle):
        checked(kind(handle)==1, "disk-file")
        b, s, i = Basic(), Standard(), Id()
        for cls, buf in ((0,b),(1,s),(18,i)):
            checked(info(handle,cls,c.byref(buf),c.sizeof(buf)),f"info-{cls}",True)
        checked(not b.attributes&0x410 and not s.directory and not s.delete_pending
                and 0<s.size<=maximum and s.size==old.st_size and s.links>0
                and (not single or s.links==1) and any(i.file), "file-type-size-id")
        output = c.create_unicode_buffer(32768)
        count = final(handle,output,len(output),0)
        checked(count>0, "final-path-api",True)
        checked(count<len(output) and output.value.startswith("\\\\?\\")
                and os.path.normcase(output.value[4:])==os.path.normcase(name), "final-path")
        # Access time is not a content/namespace change. Creation, write,
        # native metadata change, attributes, exact extent/link count and the
        # full 128-bit file ID/volume stay identical on both held handles.
        return (i.volume,bytes(i.file),b.created,b.written,b.changed,b.attributes,
                s.size,s.links,s.delete_pending,s.directory)

    first = opened()
    second = None
    try:
        initial = snapshot(first)
        remaining = initial[6]
        chunks = []
        buf = c.create_string_buffer(MIB)
        got = w.DWORD()
        while remaining:
            request = min(remaining,MIB)
            checked(read(first,buf,request,c.byref(got),None), "bounded-read-api",True)
            checked(0<got.value<=request, "bounded-read")
            chunks.append(buf.raw[:got.value])
            remaining -= got.value
        checked(read(first,buf,1,c.byref(got),None), "eof-api",True)
        checked(got.value==0, "eof")
        second = opened()
        checked(snapshot(first)==snapshot(second)==initial
                and path.resolve(strict=True)==path, "repeated-native-identity")
        raw = b"".join(chunks)
        checked(len(raw)==initial[6], "exact-byte-count")
        return raw
    finally:
        closed_second = second is None or bool(close(second))
        closed_first = bool(close(first))
        checked(closed_first and closed_second, "close")

def digest(raw):
    return hashlib.sha256(raw).hexdigest()

def native_pe(path,maximum,expected_machine,single=True,role="python"):
    need(expected_machine in (0x8664,0xAA64))
    raw = held_bytes(path,maximum,single,role)
    def pe_ok(ok,check):
        if not ok:
            raise RuntimeError(f"H10 PE role={role} check={check}")
    pe_ok(len(raw)>=128 and raw[:2]==b"MZ","dos")
    off = struct.unpack_from("<I",raw,60)[0]
    pe_ok(64<=off<=len(raw)-26 and raw[off:off+4]==b"PE\0\0","header")
    machine,sections=struct.unpack_from("<HH",raw,off+4)
    optional=struct.unpack_from("<H",raw,off+20)[0]
    print(f"H10_TOOL_PE role={role} bytes={len(raw)} machine={machine:04X} sections={sections} optional={optional}",flush=True)
    pe_ok(machine==expected_machine and 1<=sections<=96 and 2<=optional<=len(raw)-off-24,"native-machine-extent")
    pe_ok(struct.unpack_from("<H",raw,off+24)[0]==0x20B,"pe32plus")
    return dict(bytes=len(raw),sha256=digest(raw),machine=f"{machine:04X}")

# Exact maintained portability observer import geometry, specialized only
# to the two admitted native machines and no delay-import mode.
def require(condition,message):
    if not condition:raise RuntimeError(message)

def span(data,offset,size):
    require(0<=offset<=len(data) and 0<=size<=len(data)-offset,"executable range is outside file")
    return data[offset:offset+size]

def number(data,offset,fmt):
    return struct.unpack(fmt,span(data,offset,struct.calcsize(fmt)))[0]

def journal_import_names(data, expected_machine):
    """Retain the admitted portable PE import geometry; restrict native x64/ARM64."""
    require(span(data,0,2)==b"MZ","expected DOS/PE header")
    pe=number(data,0x3c,"<I")
    require(span(data,pe,4)==b"PE\0\0","expected PE signature")
    require(expected_machine in (0x8664,0xAA64) and number(data,pe+4,"<H")==expected_machine,"expected exact native PE")
    sections=number(data,pe+6,"<H")
    optional_size=number(data,pe+20,"<H")
    optional=pe+24
    require(1<=sections<=96 and optional_size>=240,"PE section/optional header budget differs")
    span(data,optional,optional_size)
    require(number(data,optional,"<H")==0x20b,"expected PE32+")
    require(number(data,optional+68,"<H")==3,"expected native console subsystem")
    require(number(data,optional+108,"<I")>=14,"PE loader directory table missing")
    section_start=optional+optional_size
    span(data,section_start,sections*40)
    def rva(value,size):
        candidates=[]
        for i in range(sections):
            base=section_start+i*40
            virtual=number(data,base+12,"<I")
            raw_size=number(data,base+16,"<I")
            raw_offset=number(data,base+20,"<I")
            if virtual<=value and value-virtual<=raw_size and size<=raw_size-(value-virtual):
                candidates.append(raw_offset+value-virtual)
        require(len(candidates)==1,"PE RVA has no unique file-backed section")
        span(data,candidates[0],size)
        return candidates[0]
    table = optional + 112

    def dll_name(name_rva):
        value = bytearray()
        for index in range(256):
            byte = span(data, rva(name_rva + index, 1), 1)[0]
            if byte == 0:
                require(bool(value), "empty PE import name")
                return bytes(value).decode("ascii").lower()
            value.append(byte)
        raise RuntimeError("PE import name exceeds budget")

    def imports(index, width, name_offset):
        table_rva = number(data, table + index * 8, "<I")
        table_size = number(data, table + index * 8 + 4, "<I")
        if not table_rva and not table_size:
            return []
        require(table_rva != 0 and width <= table_size <= 65536, "PE imports exceed budget")
        start = rva(table_rva, table_size)
        names = []
        for entry in range(min(table_size // width, 256)):
            descriptor = span(data, start + entry * width, width)
            if descriptor == bytes(width):
                return names
            if index == 13:
                require(number(descriptor, 0, "<I") == 1, "delay import must use RVAs")
            names.append(dll_name(number(descriptor, name_offset, "<I")))
        raise RuntimeError("PE import directory lacks bounded terminator")

    require(number(data,table+13*8,"<I")==0 and number(data,table+13*8+4,"<I")==0,
            "PE delay-load dependencies are not admitted")
    return imports(1, 20, 12), imports(13, 32, 4)


def journal_loader(exe,expected_machine,exe_pin):
    data=held_bytes(exe,64*MIB,role="independent-anchor-exe")
    need(len(data)==exe_pin["bytes"] and digest(data)==exe_pin["sha256"])
    names,delayed=journal_import_names(data,expected_machine)
    os_roles={"kernel32.dll","advapi32.dll","bcrypt.dll","crypt32.dll"}
    need(len(names)==len(os_roles)==4 and set(names)==os_roles and not delayed)
    return sorted(set(names))

def normal_directory(path):
    path=Path(path)
    need(path.is_absolute() and path.resolve(strict=True)==path)
    st=path.lstat()
    need(stat.S_ISDIR(st.st_mode) and not st.st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT)
    return path

def checked_metadata(path):
    return held_bytes(path,4*MIB,role="configure").decode("utf-8","strict")

def verify_platform(directory,platform_name):
    directory=normal_directory(directory)
    cache=checked_metadata(directory/"CMakeCache.txt")
    need(re.findall(r"(?m)^CMAKE_GENERATOR_PLATFORM:INTERNAL=([^\r\n]+)\r?$",cache)==[platform_name])
    prefix=directory/"CMakeFiles"/VERSION
    c=checked_metadata(prefix/"CMakeCCompiler.cmake")
    cpp=checked_metadata(prefix/"CMakeCXXCompiler.cmake")
    need(re.findall(r'(?m)^set\(CMAKE_C_COMPILER_ARCHITECTURE_ID "([^"]+)"\)\r?$',c)==[platform_name])
    need(re.findall(r'(?m)^set\(CMAKE_CXX_COMPILER_ARCHITECTURE_ID "([^"]+)"\)\r?$',cpp)==[platform_name])

def exact_cmake_scope(directory,source):
    cache=checked_metadata(directory/"CMakeCache.txt")
    for flag in OFF_FLAGS:
        need(re.findall(r"(?m)^"+re.escape(flag)+r":BOOL=([^\r\n]+)\r?$",cache)==["OFF"])
    need(re.findall(r"(?m)^FLITZFS_PORTABLE_CPU:BOOL=([^\r\n]+)\r?$",cache)==["ON"])
    need(re.findall(r"(?m)^CMAKE_MSVC_RUNTIME_LIBRARY:STRING=([^\r\n]+)\r?$",cache)==["MultiThreaded"])
    home=re.findall(r"(?m)^CMAKE_HOME_DIRECTORY:INTERNAL=([^\r\n]+)\r?$",cache)
    need(len(home)==1 and Path(home[0]).resolve(strict=True)==source)
    for name in ("FLITZFS_DOKAN_SDK","FLITZFS_WINFSP_SDK",
                 "FLITZFS_INSTALLED_AMD_PACKAGE_DIR","FLITZFS_INSTALLED_AMD_MANIFEST_SHA256"):
        need(re.findall(r"(?m)^"+re.escape(name)+r":(?:PATH|STRING)=([^\r\n]*)\r?$",cache)==[""])

def project_roster(directory,checkout):
    # Observe the actual generated MSVC source item roster, not the
    # compiler system-header closure, loader closure or all project targets.
    specifications=(
        ("core/flitzfs_core.vcxproj",CORE_TUS),
        ("core/flitzfs_blake3.vcxproj",("third_party/blake3/c/blake3.c",
          "third_party/blake3/c/blake3_dispatch.c","third_party/blake3/c/blake3_portable.c")),
        ("flitzfs_h10_c4e_native_anchor.vcxproj",("tests/hosted_h10_c4e_native_anchor.cpp",)),
    )
    receipt=[]
    for name,expected in specifications:
        raw=held_bytes(directory/name,4*MIB,role="configure")
        need(b"\x00" not in raw and b"<!DOCTYPE" not in raw.upper() and b"<!ENTITY" not in raw.upper())
        project=ET.fromstring(raw)
        need(project.tag=="{http://schemas.microsoft.com/developer/msbuild/2003}Project")
        actual=[]
        for item in project.findall("{*}ItemGroup/{*}ClCompile"):
            include=item.attrib.get("Include","")
            need(include and "$(" not in include and "%(" not in include)
            path=Path(include)
            need(path.is_absolute() and path.resolve(strict=True)==path)
            actual.append(path.relative_to(checkout).as_posix())
        need(len(actual)==len(set(actual)) and sorted(actual)==sorted(expected))
        receipt.append({"project":name,"translation_units":len(actual),
                        "project_bytes":len(raw),"project_sha256":digest(raw)})
    return receipt

def bounded_direct(argv,cwd,timeout,maximum):
    # Direct process only, no shell. Both drain threads retain at most the
    # fixed per-stream bound while continuing to observe EOF; no success or
    # successor follows a timeout, overflow or missing dual EOF.
    need(0<maximum<=4096 and 0<timeout<=900)
    proc=subprocess.Popen(argv,cwd=cwd,stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,stderr=subprocess.PIPE,close_fds=True)
    rows={}
    def drain(name,stream):
        buf=bytearray();extent=0;bad=False;eof=False
        try:
            while True:
                block=stream.read(4096)
                if not block:
                    eof=True;break
                extent+=len(block)
                if extent>maximum:bad=True
                if not bad:buf.extend(block)
        except (OSError,ValueError):
            bad=True
        rows[name]=(bytes(buf),extent,bad,eof)
    threads=[threading.Thread(target=drain,args=(name,stream),daemon=True)
             for name,stream in (("stdout",proc.stdout),("stderr",proc.stderr))]
    for thread in threads:thread.start()
    try:
        rc=proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        print("H10_C4E_DIRECT state=HOLD cause=wait-timeout direct_exit=UNASSESSED dual_eof=UNASSESSED",flush=True)
        raise RuntimeError("direct retirement unconfirmed") from None
    for thread in threads:thread.join(timeout=3)
    need(all(not t.is_alive() for t in threads) and set(rows)=={"stdout","stderr"})
    stdout,out_bytes,out_bad,out_eof=rows["stdout"]
    stderr,err_bytes,err_bad,err_eof=rows["stderr"]
    proc.stdout.close();proc.stderr.close()
    need(out_eof and err_eof and not out_bad and not err_bad and out_bytes==len(stdout) and err_bytes==len(stderr))
    return rc,stdout,stderr

def direct_text(git,argv,cwd,empty=False):
    rc,stdout,stderr=bounded_direct([str(git),*argv],cwd,30,4096)
    need(rc==0 and not stderr)
    if empty:need(not stdout)
    return stdout.decode("utf-8","strict").splitlines()

def source_identity(git,checkout,head):
    need(direct_text(git,["rev-parse","HEAD"],checkout)==[head])
    direct_text(git,["diff","--quiet","HEAD","--"],checkout,True)
    direct_text(git,["ls-files","--others"],checkout,True)

def source_roles(checkout):
    observed={}
    previous=None
    for name,lf_bytes,lf_sha,crlf_bytes,crlf_sha in ROLE_PINS:
        need(previous is None or previous<name)
        previous=name
        path=checkout/Path(name)
        raw=held_bytes(path,MIB)
        selected=(len(raw),digest(raw))
        need(selected in ((lf_bytes,lf_sha),(crlf_bytes,crlf_sha)))
        observed[name]=selected
    need(len(observed)==172)
    return observed

def context(e):
    head=e.get("FLITZ_EXPECTED_HEAD","");arch=e.get("FLITZ_H10_ARCH","")
    return (re.fullmatch(r"[a-f0-9]{40}",head) is not None and arch in PROFILES and
        e.get("GITHUB_SHA")==head and e.get("GITHUB_WORKFLOW_SHA")==head and
        e.get("GITHUB_ACTIONS")=="true" and e.get("GITHUB_REPOSITORY")=="strmt7/FlitzFS" and
        e.get("GITHUB_REF")=="refs/heads/main" and e.get("GITHUB_EVENT_NAME")=="push" and
        e.get("GITHUB_WORKFLOW_REF")==WORKFLOW and e.get("GITHUB_ACTOR")=="strmt7" and
        e.get("GITHUB_TRIGGERING_ACTOR")=="strmt7" and e.get("GITHUB_RUN_ATTEMPT")=="1" and
        e.get("RUNNER_ENVIRONMENT")=="github-hosted" and e.get("RUNNER_OS")=="Windows" and
        e.get("RUNNER_ARCH")==arch and e.get("FLITZ_PUBLIC_REPO")=="false")

def context_controls():
    head="a"*40
    base=dict(FLITZ_EXPECTED_HEAD=head,FLITZ_H10_ARCH="X64",GITHUB_SHA=head,GITHUB_WORKFLOW_SHA=head,
        GITHUB_ACTIONS="true",GITHUB_REPOSITORY="strmt7/FlitzFS",GITHUB_REF="refs/heads/main",
        GITHUB_EVENT_NAME="push",GITHUB_WORKFLOW_REF=WORKFLOW,GITHUB_ACTOR="strmt7",
        GITHUB_TRIGGERING_ACTOR="strmt7",GITHUB_RUN_ATTEMPT="1",RUNNER_ENVIRONMENT="github-hosted",
        RUNNER_OS="Windows",RUNNER_ARCH="X64",FLITZ_PUBLIC_REPO="false")
    need(context(base) and context(dict(base,FLITZ_H10_ARCH="ARM64",RUNNER_ARCH="ARM64")))
    for name,bad in (("GITHUB_ACTOR","collaborator"),("GITHUB_TRIGGERING_ACTOR","STRMT7"),
        ("GITHUB_EVENT_NAME","workflow_dispatch"),("GITHUB_WORKFLOW_REF",WORKFLOW+"\n"),
        ("GITHUB_SHA","b"*40),("GITHUB_WORKFLOW_SHA","b"*40),("FLITZ_EXPECTED_HEAD","A"*40),
        ("GITHUB_RUN_ATTEMPT","2"),("RUNNER_ENVIRONMENT","self-hosted"),("RUNNER_OS","Linux"),
        ("FLITZ_PUBLIC_REPO","true"),("RUNNER_ARCH","ARM64")):
        need(not context(dict(base,**{name:bad})))

def validated_pass_marker(stdout):
    need(type(stdout) is bytes and stdout in (PASS_MARKER,PASS_MARKER.replace(b"\n",b"\r\n")))
    return PASS_MARKER

def marker_controls():
    need(validated_pass_marker(PASS_MARKER)==validated_pass_marker(PASS_MARKER.replace(b"\n",b"\r\n"))==PASS_MARKER)
    invalid=(b"",PASS_MARKER[:-1],PASS_MARKER+b"\n",b" "+PASS_MARKER,
             PASS_MARKER.replace(b"provider=NO",b"provider=YES"),
             PASS_MARKER.replace(b"mount=NO",b"mount=YES"),
             PASS_MARKER.replace(b"writable_admission=NO",b"writable_admission=YES"),
             PASS_MARKER.replace(b"coherent_rollback=UNASSESSED",b"coherent_rollback=YES"),
             PASS_MARKER.replace(b"negative_retirement=UNASSESSED",b"negative_retirement=YES"),
             PASS_MARKER.replace(b"\n",b"\r"))
    need(len(set(invalid))==10 and PASS_MARKER not in invalid)
    for raw in invalid:
        try:
            validated_pass_marker(raw)
        except RuntimeError:
            pass
        else:
            need(False)
    print("H10_C4E_MARKER_CONTROLS state=PASS positive=2 refused=10",flush=True)

def direct_fixture(exe,work,machine,exe_pin):
    argument="--h10-stage-c4e-anchor"
    need(native_pe(exe,64*MIB,machine,role="independent-anchor-exe")==exe_pin)
    rc,stdout,stderr=bounded_direct([str(exe),argument],work,900,4096)
    print(f"H10_C4E_DIRECT argument={argument} rc={rc} dual_eof=YES stdout_bytes={len(stdout)} "
          f"stdout_sha256={digest(stdout)} stderr_bytes={len(stderr)} stderr_sha256={digest(stderr)} "
          "process_tree=UNASSESSED",flush=True)
    need(native_pe(exe,64*MIB,machine,role="independent-anchor-exe")==exe_pin)
    if rc!=0 or stderr:
        if rc==78 and not stdout and re.fullmatch(
                rb"FLITZ_H10_C4E_NATIVE_ANCHOR state=HOLD phase=[a-z-]{1,64} child_phase=[a-z-]{1,64}"
                rb" retirement=UNKNOWN\r?\n",stderr):
            print(stderr.decode("ascii").strip(),flush=True)
        raise RuntimeError("H10 C4e direct native independent anchor fixture HOLD")
    print(validated_pass_marker(stdout).decode("ascii"),end="",flush=True)

def main():
    global STAGE
    e=os.environ;context_controls();need(context(e));marker_controls()
    head=e["FLITZ_EXPECTED_HEAD"];arch=e["FLITZ_H10_ARCH"]
    platform_name,machine,python_arches,prefix,archive_bytes,archive_sha=PROFILES[arch]
    need(sys.platform=="win32" and platform.machine().lower() in python_arches)
    need(sys.version_info[:3]==(3,15,3) and sys.flags.dont_write_bytecode and sys.flags.isolated and sys.flags.no_site)
    print("H10_C4E_HOST_CONTEXT state=PASS positive=2 negative=12",flush=True)
    STAGE="exact-source"
    checkout=normal_directory(Path(e["GITHUB_WORKSPACE"]).resolve(strict=True)/CHECKOUT)
    src=Path(__file__).resolve(strict=True)
    need(src==checkout/"tools/ci/qualify_hosted_independent_anchor_stage_c4e.py" and Path.cwd().resolve()==checkout)
    python=native_pe(Path(sys.executable).resolve(strict=True),64*MIB,machine,single=False)
    git=Path(r"C:\Program Files\Git\bin\git.exe")
    need(git.resolve(strict=True)==git);git_pin=held_bytes(git,64*MIB,role="git")
    source_identity(git,checkout,head)
    source_pin=held_bytes(src,MIB,role="helper")
    exact_roles=source_roles(checkout)
    path=src.with_name("prepare_hosted_tools.py");raw=held_bytes(path,MIB)
    need((len(raw),digest(raw)) in HELPER)
    # Exact existing reviewed owner-authored helper source only. No cached
    # bytecode or source reopen for execution.
    module_name="flitzfs_exact_hosted_tools"
    cache=path.parent/"__pycache__"
    need(not os.path.lexists(cache))
    class PinnedHostedHelperLoader(importlib.machinery.SourceFileLoader):
        def get_code(self,fullname):
            need(fullname==module_name and self.name==module_name and self.path==str(path))
            return self.source_to_code(raw,self.path)
    loader=PinnedHostedHelperLoader(module_name,str(path))
    spec=importlib.util.spec_from_file_location(module_name,path,loader=loader)
    need(spec is not None and spec.loader is loader and spec.origin==str(path) and spec.name==module_name)
    bounded=importlib.util.module_from_spec(spec)
    need(bounded.__name__==module_name and bounded.__spec__ is spec and bounded.__loader__ is loader and
         bounded.__file__==str(path))
    loader.exec_module(bounded)
    need(bounded.__name__==module_name and bounded.__spec__ is spec and bounded.__loader__ is loader and
         bounded.__file__==str(path) and not os.path.lexists(cache) and held_bytes(path,MIB)==raw)
    temporary=normal_directory(Path(e["RUNNER_TEMP"]).resolve(strict=True))
    need(shutil.disk_usage(temporary).free>=5*GIB)
    STAGE="exact-cmake"
    owned=Path(tempfile.mkdtemp(prefix="flitzfs-tool-h10-c4e-"+arch.lower()+"-",dir=temporary)).resolve()
    need(owned.parent==temporary and not any(c in str(owned) for c in ("\r","\n")))
    url="https://github.com/Kitware/CMake/releases/download/v4.5.2/"+prefix+".zip"
    archive,download=bounded.download_with_retry(url,owned/"package.zip",archive_bytes,archive_sha)
    need((download["url"],download["bytes"],download["sha256"])==(url,archive_bytes,archive_sha))
    tools,details=bounded.extract_pinned_zip(archive,owned/"unpacked",archive_bytes,archive_sha)
    need(tools==owned/"unpacked"/prefix and details["package_prefix"]==prefix)
    binary=normal_directory(tools/"bin");selected={}
    for role in ("cmake","ctest"):
        p=binary/(role+".exe")
        before=native_pe(p,128*MIB,machine,role=role)
        banner=bounded.tool_version(p,VERSION)
        need(banner==role+" version "+VERSION and native_pe(p,128*MIB,machine,role=role)==before)
        selected[role]={**before,"banner":banner}
    need(held_bytes(path,MIB)==raw)
    cmake=binary/"cmake.exe";cmake_pin={k:v for k,v in selected["cmake"].items() if k!="banner"}
    def run_cmake(args):
        need(native_pe(cmake,128*MIB,machine,role="cmake")==cmake_pin)
        result=subprocess.run([str(cmake),*args],cwd=checkout,stdin=subprocess.DEVNULL,
            check=False,timeout=600)
        need(result.returncode==0 and native_pe(cmake,128*MIB,machine,role="cmake")==cmake_pin)
    print(json.dumps({"schema":"flitzfs.hosted-h10-stage-c4e-cmake.v1","head":head,"arch":arch,
        "pythonMachine":python["machine"],"version":VERSION,"archiveBytes":archive_bytes,"archiveSha256":archive_sha,
        "archiveEntries":details["archive_entries"],"extractedFiles":details["extracted_files"],
        "extractedBytes":details["extracted_bytes"],"inventory":details["windows_cmake_files"],
        "roles":selected,"publisherAuthentication":"not_proven_by_stock_receipt"},sort_keys=True),flush=True)
    # Standalone explicit target referencing the maintained core. No
    # provider, driver, package installation, GPU or external codec source.
    STAGE="exact-standalone-build"
    build=owned/"build";work=owned/"run";source=normal_directory(checkout/"tests/h10c4e")
    need(not os.path.lexists(build) and not os.path.lexists(work))
    run_cmake(["-S",str(source),"-B",str(build),"-A",platform_name,
        "-DCMAKE_POLICY_DEFAULT_CMP0091=NEW","-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded"])
    verify_platform(build,platform_name)
    exact_cmake_scope(build,source)
    roster=project_roster(build,checkout)
    run_cmake(["--build",str(build),"--config","Release","--target","flitzfs_h10_c4e_native_anchor",
        "--parallel","2","--","/nr:false"])
    verify_platform(build,platform_name)
    exact_cmake_scope(build,source)
    need(project_roster(build,checkout)==roster)
    print(json.dumps({"schema":"flitzfs.hosted-h10-stage-c4e-project-roster.v1","head":head,
        "arch":arch,"source_roles":len(exact_roles),"off_flags":len(OFF_FLAGS),
        "projects":roster,"scope":"CLCOMPILE_ITEM_ROSTER_NOT_SYSTEM_DEPENDENCY_CLOSURE"},
        sort_keys=True),flush=True)
    exe=normal_directory(build/"Release")/"flitzfs_h10_c4e_native_anchor.exe"
    exe_pin=native_pe(exe,64*MIB,machine,role="independent-anchor-exe")
    names=journal_loader(exe,machine,exe_pin)
    print(json.dumps(dict(schema="flitzfs.hosted-h10-stage-c4e-exe.v1",head=head,arch=arch,exe=exe_pin,
        normal_imports=names,delay_imports=[],subsystem="CONSOLE",loader_closure="UNASSESSED",provider="NO",mount="NO"),
        sort_keys=True),flush=True)
    work.mkdir(exist_ok=False);normal_directory(work)
    STAGE="synthetic-native-independent-anchor"
    direct_fixture(exe,work,machine,exe_pin)
    STAGE="source-repeat"
    source_identity(git,checkout,head)
    need(source_roles(checkout)==exact_roles and held_bytes(src,MIB)==source_pin and
         held_bytes(path,MIB)==raw and held_bytes(git,64*MIB,role="git")==git_pin and
         not os.path.lexists(cache) and native_pe(exe,64*MIB,machine,role="independent-anchor-exe")==exe_pin)
    print(f"FLITZ_FS_HOSTED_H10_STAGE_C4E state=PASS source=EXACT roles={len(exact_roles)} "
          "synthetic_native_independent_anchor=YES independently_selected_anchor=YES clean_candidate_only=YES native_worker_mount=NO "
          "retail=UNASSESSED no_owner_host=YES",flush=True)

if __name__=="__main__":
    try:
        main()
    except Exception:
        print(f"FLITZ_FS_HOSTED_H10_STAGE_C4E state=HOLD stage={STAGE}",flush=True)
        raise

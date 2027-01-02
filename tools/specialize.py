"""Specialize only audited bodies from the user's local translated game."""
import hashlib
from pathlib import Path
import re
import sys

# Fingerprints exclude line ending differences and function declarations.
WMA = {
    "00302441": "3686dbdac46e11c6431e975e2a54b1a3087a1497dc0c6213c7d27579b2afcd60",
    "003028AD": "9a3d7c05e721d95d328ad84719350e7dec600178697d924f1cf044f1747f1b9e",

    "0030297D": "bc050c0b39fa26abd64d8d6147c84398ba7d959f21676b8ef3a07377c40dde29",
    "00302AFA": "fa0846406a955d9e3209aa65ad3b324543e1aa851b29d7b9670144b217faa0fc",
    "00302BC1": "ca9efb6e118226410d577f855f65d98af0ba95200a367cd199cf4fcb43c11617",
    "00302EF3": "e5be0b56cfc8d5e4c4e2d1ea931bdc3deff9dbe078ab3f1101a69fc543f66372",
}

MATH = {"00031E10": "native/graphics/td_automesh",
        "001A9170": "native/traffic/td_avoidance", "0002C0D0": "native/traffic/td_unit",
        "00114270": "native/physics/td_bounds", "00106500": "native/physics/td_impulse",
        "001066A0": "native/physics/td_velocity", "00106590": "native/physics/td_torque",
        "00011570": "native/math/td_sign", "00031330": "native/math/td_direction",
        "00013CA0": "native/physics/td_transform", "001B2230": "native/physics/td_ray", "001B24A0": "native/physics/td_nearest",
        "000116A0": "native/td_copy", "00013C60": "native/td_dot", "000340E0": "native/td_lerp",
        "001D7040": "td_draw_state", "00011640": "td_normalize", "001B0FE0": "td_face_normal",
        "001AD510": "native/graphics/td_sector", "001AD5E0": "td_visibility", "001B0F00": "td_point", "001B1050": "td_triangle", "001B23F0": "td_planes",
        "001CF153": "td_matrix", "001B2940": "td_grid"}

# Native dispatchers have recursive guest callbacks. Their synthetic fixtures
# compare complete guest side effects without invoking an external callback twice.
DISPATCH = {
    "00011510": (0, "addfe9410bd047957ca311e7b94da3411d6fa4043797a530b90185289a4a2a91"),
    "000114E0": (0, "99be7a5cb313b79655d9f1a8ef94195d782d281a74a33d18fc08d7064ba82135"),
    "000FAD30": (9, "42d852a75f70a5b79db0479fb765a9dbc8e111bb304a76b44f0dd10546cbd862"),
    "000F9C00": (9, "f900c87d01c1e0fef7da5e222d09a083b69473bf5c9c5000bad1dbb8173900c0"),
    "000FB810": (9, "600edf492192caac1ca342cadf4b500b5dcf72c4cfcc0893183aa6f228ea5cac"),
    "001E0950": (19, "9511a96ba1b38256e1f3a26e6c9abb0c45e831511b4769a5484d9210771b4311"),
    "00243450": (27, "c7ad84debc955600ea1824cf88ab4b26efa763734b40e77a5a04975e55ed3476"),
    "002434C0": (27, "60895ca2edcfa9257516bfd691e4f14b719abb092f40ac21afca90ba4f3427a2"),
    "000FF030": (9, "95d515c57bd3c9dd15b1a623d09871a6eac60ccdfde69a5b2da1c9b088e95305"),
    "000FF090": (9, "a3ec84e7cc209b4221b8a2c4d1b57e736f8668f39180e466e24b0f6c293ab641"),
    "00106630": (10, "72461aec793f38acc005fa832eccd9ca9c9587e70b734497c3400c405958afe2"),
    "00106600": (10, "3e07e2e74e951b2151b4313aff8b3886f06c8b34248e3f2feffeced461526250"),
    "00104840": (10, "0319a42f06a1d66f58d50ec1aecca5898f8a58f98a4715768ecbfb4054003c5f"),
    "00109E40": (10, "c7985500e2d8fd0faa9bde68d18af76833cb8eb659993d7cdde9f6ac31d42587"),
    "00111AC0": (10, "74eaa4df64afa8419b8a9cc44a739b0da7c9a62c97d1707e45e917c152a5a49d"),
    "00121B50": (11, "6244b301762731ca0bfdb1861c73e717dbad6da5271d309718c6832956f23035"),
    "0010E610": (10, "330173b883f7c324abbb15c4125b3e0c21b4628e9a32a304767cb435331a0222"),
    "00102B80": (10, "8b4e0030ed1841d3bea0b1f0b4c38c043c169e20bfbe81cec43189a1a6070f61"),
    "00013C10": (0, "e6518670d3599dfdd0d2cd8896dd960dead75afa6048eea6781b29b766c3c111"),
    "00038BC0": (2, "ea47617a5253842adffd8ea63a0ea37e8d3addb0bb6a336555155a8878444902"),
    "0003B060": (2, "317036e894d7a53406f99be4afc9c93a585452775bb4b5e7a49a8538f3ecf1bb"),
    "00013BD0": (0, "79d0acd92484da7763eb613d0bcb615c0d7d58da2ae0b50de859a8ff750c6301"),
    "000328B0": (2, "1590fcb99aa58aa032d6ebcba2203f027d31256df94b38e6cbdddbe4073a9820"),
    "000328F0": (2, "9e8f08d34d392ce076abc4d22d9d727987cd4da96e9606826d97bbce2fbe20e7"),
    "00040AE0": (2, "13118950c8e7db90ae6510d61d42da64dd2534ac9eb7d83522a57275a7bac8cc"),
    "0003FE10": (2, "507eda5cb4764d47985d01af6aa46be61d7c78c9be92e141c854fa1d88267797"),
    "00013D10": (0, "62e41d70ef16cb871d34cbcdd7000f0d094aecd431fb106d36089a6dd4a5d4fe"),
    "00019FB0": (0, "b2b71cf6d454e0b282d93573f32193d11e08c75fa579b0aa610ef701be43af75"),
    "00048680": (3, "89ad5ac77b00a0a23787e75f26bb18c6a7525a0c5a68dc06ae071bec05eb7ab0"),
    "00011000": (0, "fff550ffef4c5a256c6738e63e822c24f9a8855ff1a27877f997b40289c6b938"),
    "00110AD0": (10, "5685192b746adc919a3212300ec1610fe3fcb84a0188ed59bb378390179e3a62"),
    "001A6610": (15, "790b3012b52183091e4cdaea4ea5f3ae29e30a7382926a121180182652820c38"),
    "001A4150": (15, "3a87ce57e8dfe51f9c10e69c0e5b4cc052f930d3be60a25b48ccfef04ad47dea"),
    "001A6860": (15, "207239de49fbca018f7de5c1481eb401fa9c03ddc848d916cee522b8e3c64847"),
    "00109040": (10, "3166a6f553a14a4232b73c7263e5f6a5bf150d4b3009ffcc82606c3408368e80"),
    "00108F90": (10, "04f29a51eb0f4093e185c4477a155d575a3c71ae61b633e802d35e39161f92a9"),
    "000115C0": (0, "8f4e3b0cd9ea97d724550d6360928049482e61f048870affc448a92098c7ede4"),
    "000FF160": (9, "319a53a701ea31c4d75810abd80f735c3260ca3e3e6d0f0f6398f1a2f54ef6ff"),
    "00011610": (0, "b886bd648d499a93eb0374b0a93129ad1f840f3a7f84d40a073c87e16b6f03b8"),
    "001A75A0": (15, "90aac274809de0863b4cae6522e6396056d0578f83d73de758defc81af6eff1b"),
    "0010A9D0": (10, "39e3dd76f1b2bf4528dbc1337bd1563f95e059cadf53b4bbcd8e1d8eee3be2a5"),
    "0010ABC0": (10, "4841862a73fefcb1a12a945da97e226c48b2bd28786f2508be4103512333a39e"),
    "000FF0E0": (9, "ecccd5cc3f0cf35126a1a468955f1fc3e7199818eae31900a570cb5dd7d20b5d"),
    "00121C00": (11, "e82acfecfb1540b384fed68b8833d72c0a79cb0c9088bdd4f1b275672c1e521f"),
    "0017A530": (14, "933162bd2878070a9bd66da031c63e6c276675fcc4d1ed54e23e2512ebb3712c"),
    "00192D20": (14, "50f3d7c407f0363f6f73fa7718afef0c3f69414471d29b46daa5cbf82816b162"),
    "000116E0": (0, "541fa6a5eac62478642d2c85290e407ae7135f8e107d0b85274f6532c6ad86e0"),
    "001295B0": (11, "a2ce47bda89fad8ee7a380f497ee5068966e3950f6147b5cf90f7c6ffe6b3439"),
    "001A20F0": (15, "451ff4a8ed137b71b7d5d07116b0373a16395465a7b9dc98705ed778a59702b0"),
    "00111CD0": (10, "e3b9a60fd981b4d3a8e483f0bd541236d4c770a9dbfbfd0269fdb481d84c38af"),
    "001AA720": (15, "15429cc1ea8c2d9eaa2ff970b66a9b12fb7b099ea21366aefd221bbec6ff63e5"),
    "00110AF0": (10, "7344a154db1dca18a190f39c241eb60c42f3b98a57f9895f472f2aeefe27a949"),
    "00114E60": (10, "7418629317b5a86bce1e4ddbcb3a15eb3afcf52bf476bfb199f5f59e147134a4"),
    "001E0650": (19, "e65ad2f2b942ccfad1e18693e28777e2013d92bf8507d2b23fb890e1ddedbad4"),
    "001E1450": (20, "52418fe97b5ff7d3ee75a292af54bfa9a11a1b28c0cd456940e9c11555f85076"),
    "001E14D0": (20, "a9aaa0d8c23611629cf3a6e049fe24c6f1ac6ee3a14deef2c0f096dcfdc15366"),
    "001E1530": (20, "84638d5051d07681f29cd28859eefaa21bdcbf3aeb8c1b9efdd5673c34a061f2"),
    "001E15E0": (20, "9cdee3b0cdf22625f8ad650e9b490f9bb4118f15736b6042b64c7d0bb7785551"),
    "001E1630": (20, "6d0b62b2b11e2933ff0b0e860afdf7feb12a6271056c791d68cd1d817c7a8192"),
    "001E1690": (20, "65841333e7e2259ff2e084635fb643da85eaef2dc80250aed3d2ad3613e58ff7"),
}
DISPATCH_UNITS = (
    "dispatch_fast.c",
    "traffic/rival_ai.c",
    "traffic/traffic_ps.c",
    "physics/suspension_ps.c",
    "traffic/ai_traffic.c",
    "physics/broadphase_ps.c",
    "physics/impact_ps.c",
    "physics/tires_ps.c",
    "physics/chassis_ps.c",
    "physics/boost_score.h",
    "physics/part_pose.h",
    "traffic/traffic_step.h",
    "physics/contact_step.h",
    "physics/world_step.h",
    "physics/vehicle_step.c",
    "math/td_frame_tree.h",
    "math/scene_vectors.h",
    "physics/contact_vectors.h",
    "physics/sweep_sort.h",
    "graphics/quad_packets.h",
)

AUDITED = {
    **{va: value[1] for va, value in DISPATCH.items()},
    "00031AB0": "18dae629d75b572074f2af7d81ead49f80000289dd6220d5c51e573b0f9f24f5",
    "00031E10": "721f05d43c05b657c64fce7a5da25af62f542476d6c57d2d7d914097bc454c09",
    "00031E70": "782a4358447c4f0cf7d2d1352b46504536ecb33583cf235c52480a45c013e1ab",
    "001AD510": "5d55de6294eb347d1b708c2ace4aeffc2278b259675e3678fa3d5f939ba4758f",
    "001A9170": "758c76826108e6db05f214a21a3f09ed9dc92c21159bde24c66a5d227a7f9d07",
    "0002C0D0": "62a470c6c2f95fbfa84fd936030828649cd55c554cebdf29fd7fc8231485d043",
    "00114270": "51eebd0b5e7e6e1dbaa9c5e2f7fd017425ea9c9c33fb7edf9639856a6c187841",
    "00106500": "304d62297c61e1bb64362f5f5b915a05a635b629f3e4ced7daf91bbb0046a5c8",
    "001066A0": "4a9748804f0da878bdd48c9c89a4dfe9bc0016da85cccf4e2c13ba9896d3299c",
    "00106590": "51da5788bc940fea302a150bc4a0c6fe14f196cdb713089328496a395e542d7c",
    "00011570": "b8fc86b3e9db4391c482165f22605c93da5c2282c7304a463cc5b15f7a4fafe2",
    "00031330": "6560944240aefa91abaf3353e36ade5493161a2fde0809c71a03a8c4bab2b2f9",
    "00013CA0": "39234dc6ff278b9516b0c2e906d4af9320ae0214b2da6b0879a36e67feaa9224",
    "001B2230": "0ca5f1443348122099e66c617eac8b23e68647d3c9fdd2e2628a8de083422b4f",
    "001B24A0": "00b99543c7f5dbbb9c0ab1051ca02c75e3a2242e69f9185a0683f89e8741b551",
    "000116A0": "70bb47e0d95bb281c6bc67544d512f4ea001a07ffaf8150a68d975842838a23f",
    "00013C60": "b774ce9e59c4cb5afd1fafc84119b2a39cabaf99b4d50fae63fd95f9fefff917",
    "000340E0": "0745301646a84adcdeab1cf925bf9c0357063e8ffa32e6380f1d3724f8e6fbbc",
    "001D7040": "94f2b64740eb91f7e6d3ba778fad1922a815cf69c424bba256aabc399df0a77d",
    "00011640": "3ade6c6ef2d0b2b6101f4a7722e7d7e0f159826e10cb1588791417de1cff467d",
    "001B0FE0": "93166e2e1fcba646855cb1e4d9a4989fc3ed21a5103f9d742ad41f604069ba47",
    "0003FA20": "cc84ccac8d3d957f3cb6d67f343ac267e39700c157685dfd37dbb6d2dea0b741",
    "001AD5E0": "877e4393d3c7d406118b391d82b22dd1db56de18f2e13e1ea52710279bbf54a5",
    "0017F7E0": "d3ea0850c56415c16aaa9f26bcba46dbbbf43a4273d9e7a53a9f07244e5924b6",
    "001AFF70": "ecbe616a4ffbee2375364ecea8843246131d2fd782632d59d6978abe9933ffb8",
    "001B2940": "d7ef85e21947b653441b5bc1ab74e3420506024c7a15d67d7b8d36b2be09e76b",
    "001CF153": "021be11b92a673f21f927ce524692db7f981d334a7e57149e0fd3cfff4a75fc8",
    "001B0F00": "19de98a53c85c1bf432051d9a23f0b8a02ea862b580481ab2a5c8d0ebef8a265",
    "001B1050": "751db9c79179159c8b2d2cddaa5ad0d5fad2dab012392a29f8af587d22177d1a",
    "001B23F0": "413ae2c534dc588b87a304407fe6d55a7f7c27a6dd6b55e634353baad05efd5c",
    **WMA,
    "0003A840": "e93e6d4b68ca8f5fe00eacb7172e3ec29ee8e8ab44271593a19f25b1fec2572e",
    "00044170": "7b3d41bec93a41325ffe2b7403934bce0d15fbaff006f7995665e04b41bd33b3",
    "001C7710": "984ebe94bf65fc27ba7fb397cfb3c51f56524fe6c06db8bdc266a01bd50d6844",
    "00034130": "04bee662f310910e70b1f85c770c0bd0c1383ea7137bc80259b1380a983d7452",
    "001ADA40": "ad5621a1469c3966942680cd25da163ac54ba8dcee0758a9b0222824f8398268",
    # Keep 003065CA callbacks on the original path.
    "0030780D": "bef108e37fcd551ecd5dfd9b1bc7771e3218692834b54af1cf25827b748efd98",
    # 003098B5 and 0030C891 intentionally stay on the translated path.
    "000367C0": "b893545be8927c2a35796b9db91d6f0f0c412172f50cccbec6148009d64c4439",
    "0030B61B": "31f755ea769ea78335fd4708b14c80f4db3d0ee60a3929bb829b26e0255fac9c",
    "0030B817": "a777687e1137dc9bc0a824db96c416c380ad345e770cce1e0c35d91063a6c991",
    "00307617": "bebe4d9eae91ab26087ba86a60f8e0e94e877adda38a901c2da548f9822f2199",
    "002CD892": "ddce0345ee768720cef5498d17696cddf2266a9ac384dcdcb2337bef19b7d58b",
}


CHUNKS = {
    **{va: value[0] for va, value in DISPATCH.items()},
    "00031AB0": 2, "00031E70": 2,
    "0017F7E0": 14, "001AFF70": 16,
    "0003FA20": 2,
    **{va: {"00031E10": 2, "001A9170": 15, "0002C0D0": 2,
            "00114270": 10, "00106500": 10,
            "001066A0": 10, "00106590": 10,
            "00011570": 0, "00031330": 2,
            "00013CA0": 0, "001B2230": 16, "001B24A0": 16,
            "000116A0": 0, "00013C60": 0, "000340E0": 2,
            "001D7040": 19, "00011640": 0, "001CF153": 18, "001AD510": 15, "001AD5E0": 15}.get(va, 16) for va in MATH},
    **{va: 89 for va in WMA},
    "0003A840": 2, "00044170": 3, "001C7710": 17,
    "00034130": 2, "000367C0": 2, "001ADA40": 15,
    "002CD892": 86, "00307617": 89, "0030B61B": 89,
    "0030B817": 89, "0030780D": 89,
}


def emit(path, data):
    if not path.exists() or path.read_text(encoding="utf-8") != data:
        path.write_text(data, encoding="utf-8", newline="\n")


def paired(body):
    # Only adjacent self-broadcasts qualify. Keep the shuffle itself so that
    # calls, stores and final register snapshots see all four guest lanes.
    if "loc_0003FA20:" in body:
        # The four unpack operations interleave each pair of world rows.
        for half, first in (("LOW", 0), ("HIGH", 2)):
            op = f"XMM_UNPACK_{half}("
            if body.count(op) != 2:
                raise ValueError("Changed reflection matrix transpose")
            body = body.replace(op, f"td_ps_interleave({first}, ")
        return body
    if "loc_0017F7E0:" in body:
        if body.count("XMM_XOR(xmm0, XMM_MEM(esi))") != 1:
            raise ValueError("Unexpected race update sign mask")
        return body.replace("XMM_XOR(", "td_ps_sign(")
    if "loc_001AFF70:" in body:
        if body.count("XMM_ADD(") != 2 or body.count("XMM_SUB(") != 2:
            raise ValueError("Unexpected bounding volume operations")
        return body.replace("XMM_ADD(", "td_ps_op(TD_PS_ADD, ").replace(
            "XMM_SUB(", "td_ps_op(TD_PS_SUB, ")

    expected = 5 if "loc_00034130:" in body else 21 if "loc_000367C0:" in body else 0
    if not expected:
        return body

    def multiply(m):
        if m["b"] == m["y"]:
            op = "TD_PS_MUL"
        elif m["b"] == m["x"]:
            op = "TD_PS_MUL_LEFT"
        else:
            raise ValueError("Unexpected broadcast operand")
        return f'{m["lead"]}td_ps_op({op}, {m["x"]}, {m["y"]});'

    body, count = re.subn(
        r"(?P<lead>(?P<b>xmm\d) = XMM_SHUFFLE\((?P=b), (?P=b), 0\); /\* shufps \*/\n"
        r"    xmm\d = )XMM_MUL\((?P<x>xmm\d), (?P<y>xmm\d|XMM_MEM\([^\n]+?\))\);",
        multiply, body)
    if count != expected:
        raise ValueError("Changed race update broadcast count")
    return body


def point_writer(body):
    # Only the live, hash-checked 00044170 producer. Its four runs form
    # one draw. The register and scratch result still count the omitted
    # per-run headers, which are replaced with equal-sized tail padding.
    def choose(before, after, fast):
        nonlocal body
        lo = body.index(before) + len(before)
        hi = body.index(after, lo)
        body = (body[:lo] + "\n    if (points) {\n        " + fast +
                "\n    } else {" + body[lo:hi] + "    }\n" + body[hi:])

    choose("    t_edx = t_eax;", "    t_esi = t_ebx + 0x10;",
           "t_edx += 12;")
    choose("loc_000441D0: ;", "    TD_STREAM_WRITE32(span_t_esp,t_esp + 0x10, 0);",
           "TD_STREAM_WRITE32(span_t_esp,t_esp + 0x38,t_edx-4+4*point_runs);")
    body = body.replace("loc_00044421: ;",
                        "loc_00044421: ;\n    if (points) goto loc_00044439;")
    body = body.replace("loc_00044426: ;", """loc_00044426: ;
    if (points) {
        t_ecx=TD_STREAM_READ32(span_t_esp,t_esp + 0x38);
        ++point_runs;
        goto loc_00044439;
    }""")
    choose("    t_eax = MEM_READ32(0x35FB48);", "    POP32(t_esp, t_edi);",
           "t_edx=td_points_end(points,point_start,t_edx,point_runs);")
    return body


def specialize(body, audit=False, reference=False, traffic=False):
    if reference and "loc_001AD569:" in body:
        # The front cull must still match unless the independent rear
        # predicate admitted the record on the original tape.
        edge = "loc_001AD569: ;"
        body = body.replace(edge, edge +
            "\n    if (!eax) eax=TD_GET(edi,uint8_t,td_rear_include(_xr_cpu,edi,8));")
    race = "loc_0017F7E0:" in body or "loc_001AFF70:" in body
    traffic = traffic or race
    if not reference and traffic:
        body = paired(body)
    if not reference and "loc_0030780D:" in body:
        body = body.replace("(int32_t)recomp_fist(fp_top(), g_fp_control_word, 32)",
                            "td_pcm_round(fp_top(), g_fp_control_word)")
    # Cache live register values across loops. Keep x87 state in the runtime.
    # Publish and reload at every external edge, including REP helpers.
    regs = [] if reference else sorted(set(re.findall(
        r"\b(?:e(?:ax|bx|cx|dx|si|di|sp)|x?mm[0-7])\b", body)))
    init = "".join(f"__auto_type t_{k}=g_{k};\n" for k in regs)
    publish = "".join(f"g_{k}=t_{k};" for k in regs)
    reload = "".join(f"t_{k}=g_{k};" for k in regs)
    if regs:
        # Indirect-call recovery uses the pre-push stack, not the last
        # published context. Keep the snapshot in sync with the local ESP.
        body = body.replace("_icall_esp = g_esp;", "_icall_esp = esp;")
        body = re.sub(r"\b("+"|".join(regs)+r")\b", r"t_\1", body)
    if not reference and re.search(r"MEM_(?:READ|WRITE)S?(?:16|32|F)\(ebp ", body):
        # One checked stack page for repeated aligned frame accesses.
        init += "TdPage page=td_page(_xr_cpu,g_esp);\n"
        reload += "page=td_page(_xr_cpu,g_esp);"
        body = re.sub(r"\bMEM_(READ|WRITE)(S?)(16|32|F)\((ebp [+-] [x0-9A-F-]+)(?=[,)])",
                      r"TD_FRAME_\1\2\3(\4", body)
    # The independent replay continues to use the generic XMM primitives.
    if traffic and not reference:
        for op in ("MUL", "ADD", "SUB"):
            body = body.replace("XMM_" + op + "(", "td_vec_" + op + "(")
    if not reference:
        # The stack and sequential input and output buffers tend
        # to stay on one page each. Never reuse a pointer across a call.
        streams = ("t_esi", "t_edi", "t_edx", "t_esp", "t_ecx", "t_eax")
        for reg in streams + (("t_ebx",) if race else ()):
            pat = (r"\bMEM_(READ|WRITE)(S?)(16|32|F)\((" + reg +
                   r"(?: [+-] -?(?:0x[0-9A-Fa-f]+|[0-9]+))?)(?=[,)])")
            # A vector-heavy loop can have few scalar references to ESP.
            stack_vectors = traffic and reg == "t_esp" and "XMM_MEM(t_esp +" in body
            if not stack_vectors and len(re.findall(pat, body)) < (3 if reg == "t_esi" else 4):
                continue
            slot = "span_" + reg
            init += f"TdPage {slot}={{0}};\n"
            reload += f"{slot}=(TdPage){{0}};"
            body = re.sub(pat, rf"TD_STREAM_\1\2\3({slot},\4", body)
    if traffic and "TdPage span_t_esp=" in init:
        body = body.replace("XMM_MEM(t_esp + ", "TD_STACK_LOAD(t_esp + ")
        body = body.replace("XMM_STORE(t_esp + ", "TD_STACK_STORE(t_esp + ")

    if traffic and not reference and "loc_00044170:" in body:
        # Strided vector pairs can straddle a page. Check each address,
        # including the negative displacement, and remap on callbacks.
        init += "TdPage vectors={0};\n"
        reload += "vectors=(TdPage){0};"
        body = re.sub(r"XMM_MEM\((t_edi(?: \+ -16)?)\)", r"TD_VECTOR_LOAD(vectors,\1)", body)
        if not audit:
            # Preserve the last quartet for the translated register/flag tail.
            init += ("TdParticleRange inactive;\n"
                     "uint8_t *points; uint32_t point_start; unsigned point_runs;\n")
            body = point_writer(body)
            body = body.replace("loc_00044196: ;", "loc_00044196: ;\n"
                                "    inactive=td_particle_range(_xr_cpu,t_ebx,t_esp,t_eax);\n"
                                "    point_start=t_eax; point_runs=0;\n"
                                "    points=inactive.groups?td_points_begin(_xr_cpu,t_eax):NULL;")
            body = body.replace("loc_000441F1: ;", """loc_000441F1: ; {
    unsigned left=TD_STREAM_READ32(span_t_esp,t_esp+0x1C);
    unsigned skip=td_skip_particles(&inactive,t_esi,left);
    if (skip) {
        t_esi+=skip*0x90u;
        TD_STREAM_WRITE32(span_t_esp,t_esp+0x18,t_esi);
        TD_STREAM_WRITE32(span_t_esp,t_esp+0x1C,left-skip);
    }
}""")
    if traffic and not reference and "loc_001C7710:" in body:
        # Fixed and indexed records in the same guest work array.
        init += "TdPage records={0};\n"
        reload += "records=(TdPage){0};"
        body = re.sub(r"MEM_WRITE32\(((?:t_eax \+ )?0x752F[0-9A-F]{2}),",
                      r"TD_STREAM_WRITE32(records,\1,", body)

    # Fuse only the pure, separately audited math kernels. Replay their
    # original operations inside the parent's tape. All other external
    # calls (especially draw submissions) must still run exactly once.
    child = ("00011640" if "loc_001B0FE0:" in body else
             "001CF153" if "loc_0003FA20:" in body else
             "001B23F0" if "loc_001AD5E0:" in body or "loc_001AD510:" in body else None)
    # Dynamic objects use two passes over the same 28-byte list.
    # Keep the callback registers across material and shader changes.
    material = "loc_00031AB0:" in body
    wheel = "loc_00031E70:" in body

    def edge(m):
        call = m[0]
        if not reference and material and call == "RECOMP_ABI_CALL(0x001D7D10u, sub_001D7D10);":
            call = "td_vehicle_mesh(_xr_cpu);"
        if not audit and wheel and call == "RECOMP_ABI_CALL(0x00031AB0u, sub_00031AB0);":
            call = "TD_MATH_CHILD(00031AB0);"
        if not audit and "loc_00034130:" in body:
            for leaf in ("000116A0", "00013C60", "000340E0"):
                if call == f"RECOMP_ABI_CALL(0x{leaf}u, sub_{leaf});":
                    call = f"TD_MATH_CHILD({leaf});"
        if child and call == f"RECOMP_ABI_CALL(0x{child}u, sub_{child});":
            mode = "reference" if reference else "record" if audit else "fast"
            call = f"{mode}_{child}({'tape' if audit else ''});"
        elif audit:
            target = "_icall_target" if "ICALL" in call else "_jt" if "ITAIL" in call else "0"
            call = f"TD_EDGE({target}, {call[:-1]});"
        return "do {" + publish + call + reload + "} while (0);"
    body = re.sub(r"(?:RECOMP_ABI_CALL|RECOMP_ICALL_SAFE_AT|RECOMP_ITAIL|xr_recomp_rep_(?:move|store))\([^;]+;", edge, body)
    body = body.replace("return;", "{"+publish+"return;}")
    return body.replace("XR_RECOMP_CONTEXT();", "XR_RECOMP_CONTEXT();\n"+init)


def video(unit, out):
    # Input comes only from the local translation. Keep jump-table and
    # unrelated shared entry points outside this direct call graph.
    bodies = dict(re.findall(r"void sub_(\w+)\(void\)\n\{\n(.*?)\n\}", unit, re.S))
    excluded = {"002CD892", "002CD4CB", "002D2A18", "002D3044",
                "002D275E", "002D296C", "002D2EFD", "002D2FC2"}
    keys = [k for k in bodies if k == "002CCB1C" or
            "002CD199" <= k <= "002D43F6" and k not in excluded]
    digest = hashlib.sha256("".join(k + bodies[k] for k in keys).encode()).hexdigest()
    if digest != "a7df8e75a4e1d10dac2ed892ef254aa9b7cb7a27a6e1f8bdcd8dbd131e3374f2":
        raise ValueError("XMV translation changed, use -NoHle")
    emit(out / "td_video.inc", "".join(f"TD_VIDEO({k})\n" for k in keys))
    header = ('#define RECOMP_GENERATED_CODE\n#define XR_RECOMP_CACHED_CONTEXT 1\n'
              '#include "recomp_types.h"\n#include "recomp_funcs.h"\n'
              '#include "xr_mmx_pack.h"\n#include "video_native.h"\n'
              '#define TD_VIDEO(id) void td_##id(CPUContext *);\n#include "td_video.inc"\n')
    parts = [header for _ in range(4)]
    for i, k in enumerate(keys):
        sig = f"void sub_{k}(void)\n{{\n"
        unit = unit.replace(sig, sig.replace("sub_", "td_original_"))
        if k in ("002CF71D", "002D0798"):
            continue  # Native picture dispatcher and bit reservoir.
        if k == "002D087C":
            parts[i % 4] += '#include "video_vlc.h"\n'
            continue
        b = bodies[k]
        if "CALL" not in b and "xr_recomp_rep_" not in b:
            b = specialize(b)
        # One context for the picture. Keep ABI publication at the I/O,
        # mixer, presentation and external engine boundaries.
        b = b.replace("XR_RECOMP_CONTEXT();", "")
        def direct(m):
            va = m[1]
            if va not in keys or va == "002CDA91":
                return m[0]
            return f"td_{va}(_xr_cpu)"
        b = re.sub(r"RECOMP_ABI_CALL\(0x(\w+)u, sub_\1\)", direct, b)
        parts[i % 4] += f"void td_{k}(CPUContext *_xr_cpu){{\n{b}\n}}\n"
    for i, source in enumerate(parts):
        emit(out / f"td_video_{i}.c", source)
    return unit


def radio(unit):
    # Keep the playlist update, jump table, pause commands and XMO calls
    # intact. Publish the guest pause and exit edges to the music voice.
    sig = "void sub_00154A70(void)\n{\n"
    if unit.count(sig) != 1:
        raise ValueError("Missing unique race radio update")
    body = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
    expected = "601840902ed7c1514327a5b3df353ef4fc435699c87270c483d966afa50bf560"
    if hashlib.sha256(body.encode()).hexdigest() != expected:
        raise ValueError("Changed race radio update, try -NoHle")
    enter = "    MEM_WRITE32(ebp + 0x5F4, 9);"
    leave = "loc_00154F4E: ;"
    if body.count(enter) != 3 or body.count(leave) != 1:
        raise ValueError("Unexpected impact transition")
    patched = body.replace(enter, enter + "\n    td_radio_edge(ebp,false);", 1)
    patched = patched.replace(leave, leave + "\n    td_radio_edge(ebp,true);")
    proto = "extern void td_radio_edge(uint32_t, bool);\n"
    unit = unit.replace(sig + body, proto + sig + patched)
    # A stream can finish during the pause. Re-enter the guest's normal
    # end handling before 001CE9F0 can change its terminal state to playing.
    sig = "void sub_00152F30(void)\n{\n"
    expected = "925c0db3ae0273a3284c9aff821702c8e019ac1b2e398e9d9920b4dfd13e404b"
    if unit.count(sig) != 1:
        raise ValueError("Missing unique playlist update")
    body = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
    point = "loc_00152FD7: ;\n"
    if hashlib.sha256(body.encode()).hexdigest() != expected or body.count(point) != 1:
        raise ValueError("Changed playlist update, try -NoHle")
    proto = "extern unsigned td_radio_finished(uint32_t, uint32_t);\n"
    guard = "    if (td_radio_finished(edi, MEM_READ32(edi + 0x53C))) goto loc_0015303B;\n"
    return unit.replace(sig + body, proto + sig + body.replace(point, point + guard))


def display(unit, chunk):
    # Select the game's own wide camera and split screen paths. Keep
    # the device mode selection and shared EEPROM intact. The wide
    # flag only belongs to the title camera after device creation.
    if chunk == 17:
        addr = "001C8A60"
        expected = "5832a68dc3239059af868319edbe8ca377f672735dfa04f5bdca50eee8dd58fc"
        marker = "loc_001C8BC4: ;\n"
        proto = 'extern void xr_telemetry_note(const char *,...);\n#include <stdatomic.h>\n'
        extra = """    {
        static atomic_bool sampled;
        if (!atomic_load_explicit(&sampled,memory_order_relaxed)
            && MEM_READ32(edi+0x74)==0x3fe38e39u) {
            float sx=MEM_READF(edi+0x50), sy=MEM_READF(edi+0x54);
            if (sx>0 && sy>0 && !atomic_exchange(&sampled,1))
                xr_telemetry_note("telemetry=td_camera addr=%08x m00=%08x m11=%08x wide=%u",
                    edi,MEM_READ32(edi+0x50),MEM_READ32(edi+0x54),
                    sy>sx*1.7777f && sy<sx*1.7779f);
        }
    }
"""
    else:
        addr = "0002F380"
        expected = "46c9a90d0a8580e657efa4244fa2ced3f284a0766bf07b4c24464cc5f04ca196"
        marker = "    MEM_WRITEF(esi + 0x100, xmm0.f[0]); /* movss */\n"
        extra = "    td_projection(MEM_READ32(esi + 0x104), MEM_READ32(esi + 0x100));\n"
        proto = "extern void td_projection(uint32_t, uint32_t);\n"
    sig = "void sub_" + addr + "(void)\n{\n"
    body = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
    if hashlib.sha256(body.encode()).hexdigest() != expected or body.count(marker) != 1:
        raise ValueError("Changed camera setup, try -NoHle")
    patched = body.replace(marker, marker + extra)
    if chunk == 2:
        point = "loc_0002F380: ;\n"
        patched = patched.replace(point, point + "    MEM_WRITE8(edi + 0xD, 1);\n")
    return unit.replace(sig + body, proto + sig + patched)


def nonindexed(unit):
    # The clean immediate path mirrors the inactive stream validator and
    # the final MMX burst without calling the translated device functions.
    for va, expected in (
        ("003591F0", "c46c2a1316817eb216f67e2fa2ee428a42fc7912d86adf49c028b73c52fc022a"),
        ("0034FCF0", "2370f44cd07dd8ce648396cfd09ceba2702c064992866d06187db0a40154e90e")):
        sig = f"void sub_{va}(void)\n{{\n"
        part = unit.split(sig)
        if len(part) != 2 or hashlib.sha256((part[1].split("\n}", 1)[0] + "\n").encode()).hexdigest() != expected:
            raise ValueError(f"Changed immediate ABI {va}, try -NoHle")
    # Device setup and the first possible ring wrap remain on the
    # translated paths. Inline skips only a single packed reservation.
    for va, digest, entry, code in (
        ("0034FF30", "779f6c6e1a3ca7f0d1469a8f41ad0c367c6bc3d2ac6572b03dfc3afa7869fba6",
         "0034FF88", """    if (td_arrays(_xr_cpu,esp,eax)) {
        POP32(esp,edi);
        POP32(esp,esi);
        POP32(esp,ebx);
        esp+=16;
        return;
    }
"""),
        ("0034FD80", "9a2f8183b9bdf292e34fac0d2cc09c1b3c9598e2f62b67ae40ef4586b26e48dd",
         "0034FDAC", """    uint32_t td_tail=td_inline(_xr_cpu,ebp,eax);
    if (td_tail) {
        eax=td_tail;
        goto loc_0034FEED;
    }
""")):
        sig = f"void sub_{va}(void)\n{{\n"
        if unit.count(sig) != 1:
            raise ValueError(f"Missing draw entry {va}")
        body = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
        if hashlib.sha256(body.encode()).hexdigest() != digest:
            raise ValueError(f"Changed draw ABI {va}, try -NoHle")
        start = f"loc_{entry}: ;\n"
        patched = body.replace(start, start + code)
        if va == "0034FD80":
            proto = "extern uint32_t td_inline(CPUContext *,uint32_t,uint32_t);\n"
            trailer = "    MEM_WRITE32(eax, 0x417FC);\n    MEM_WRITE32(eax + 4, 0);"
            if body.count(trailer) != 1:
                raise ValueError("Missing inline draw trailer")
            patched = patched.replace(trailer, "    if (!td_tail) {\n" + trailer + "\n    }")
        else:
            proto = "extern bool td_arrays(CPUContext *,uint32_t,uint32_t);\n"
        unit = unit.replace(sig + body, proto + sig + patched)
    return unit


def indexed(unit):
    # The sector fast path bypasses this stream check only on clean input.
    setup = unit.split("void sub_00359040(void)\n{\n")
    if len(setup) != 2 or hashlib.sha256((setup[1].split("\n}", 1)[0] + "\n").encode()).hexdigest() != (
            "616cc4aecec694d9c88c170aa05128949fba9e255f3eaf6231c035fd8d5968b3"):
        raise ValueError("Changed stream setup ABI, try -NoHle")
    # Keep device setup, DMA ring wrap and post-draw notification at the
    # original call boundaries. Only replace the contiguous U16 writer.
    sig = "void sub_00350000(void)\n{\n"
    if unit.count(sig) != 1:
        raise ValueError("Missing indexed draw entry")
    body = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
    expected = "ed6743510b629466b50862a7fc7e45c78fd586979b0bebec121fe6a5560781c3"
    if hashlib.sha256(body.encode()).hexdigest() != expected:
        raise ValueError("Changed indexed draw ABI, try -NoHle")
    start, end = "loc_0035006B: ;\n", "loc_0035029A: ;\n"
    code = """    uint32_t td_draw_end = td_indexed(_xr_cpu, ebp, eax);
    if (td_draw_end) {
        ebx = td_draw_end & ~1u;
        goto loc_0035029A;
    }
"""
    proto = "extern uint32_t td_indexed(CPUContext *,uint32_t,uint32_t);\n"
    proto += "extern bool td_indexed_ready(CPUContext *);\n"
    proto += "extern void td_indexed_check(CPUContext *,uint32_t,uint32_t);\n"
    # Weakly typed jump labels in generated C also target this epilogue.
    trailer = "    MEM_WRITE32(ebx, 0x417FC);\n    MEM_WRITE32(ebx + 4, 0);"
    if body.count(trailer) != 1:
        raise ValueError("Missing indexed draw trailer")
    patched = body.replace(start, start + code).replace(
        trailer, "    if (!(td_draw_end & 1u)) {\n" + trailer + "\n    }")
    patched = patched.replace(end, end + "    if (!td_draw_end) td_indexed_check(_xr_cpu,ebp,ebx);\n")
    # Direct atomic callbacks enter without the 001D7D10 wrapper, which
    # already tried this route. Preserve the entire prologue on decline.
    entry = "loc_00350000: ;\n"
    patched = patched.replace(entry, entry +
        "    if (MEM_READ32(esp)!=0x001d7d29u && td_indexed_ready(_xr_cpu)) return;\n")
    return unit.replace(sig + body, proto + sig + patched)


def rear_visibility(unit, chunk):
    # Port guest objects are compiled once for both RPX targets. Query
    # the actual link target, not a preprocessor setting on port_guest.
    proto = ("extern bool hal_xr_rear_enabled(void) __attribute__((weak));\n"
             "extern bool td_rear_include(CPUContext *,unsigned,unsigned);\n")
    for key, va, digest, marker, extra in (
        (2, "000314F0", "5bc1a624f99e9c2cc90f6772142e719d46213c49613ae48ec288d15d3fe01b66",
         "loc_00031538: ;", "if (!eax && td_rear_include(_xr_cpu,esp+0x10,1)) eax=1;"),
        (15, "001A4710", "6a5cac302eea7e118d23f832fef5682c3c7667b229b989b9bcefa4b51f94aff6",
         "loc_001A49F9: ;", "if (!eax && td_rear_include(_xr_cpu,esp+0x40,1)) eax=1;"),
        (15, "001AD7A0", "5d683f7d4c02edc67ccb62fa6ba56c1eabb90729b3042d99ac004078d712b36f",
         "    ebx = ebx & 3;", "if (!ebx && td_rear_include(_xr_cpu,MEM_READ32(ebp+0x7c+4*edi),4)) ebx=1;"),
    ):
        if key != chunk:
            continue
        sig = f"void sub_{va}(void)\n{{\n"
        original = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
        if (unit.count(sig) != 1 or original.count(marker) != 1 or
                hashlib.sha256(original.encode()).hexdigest() != digest):
            raise ValueError(f"Changed rear culling ABI {va}, try -NoHle")
        patched = original.replace(marker, marker + "\n    " + extra)
        unit = unit.replace(sig + original, proto + sig + patched)
        proto = ""
    return unit


def dispatch_kernels(includes, fixtures, originals):
    headers = ''.join(f'#include "native/{name}"\n' for name in DISPATCH_UNITS)
    includes += [headers, "static bool td_dispatch_install(void) {\n"]
    for va in DISPATCH:
        includes.append(f'    if (!xr_register_hle_hook(0x{va}u,sub_{va})) return false;\n')
    includes.append("    return true;\n}\n")
    fixtures.append('#include "../tools/dispatch_probe.h"\n')
    # Route only the real external boundaries to deterministic test callbacks.
    fixtures.append('#undef RECOMP_ICALL_SAFE_AT\n'
                    '#define RECOMP_ICALL_SAFE_AT(v,sp,site) td_probe_callback(_xr_cpu,v,site)\n')
    fixtures.append('#undef RECOMP_ABI_CALL\n'
                    '#define RECOMP_ABI_CALL(va,fn) td_probe_direct(_xr_cpu,va)\n')
    fixtures.append(headers)
    for va in DISPATCH:
        fixtures.append(f'static void oracle_{va}(void);\n')
    for va, body in originals.items():
        if va in ("00243450", "002434C0"):
            # The synthetic endpoint sort cases all supply this comparator.
            body = re.sub(r"RECOMP_ICALL_SAFE_AT\(_icall_target, _icall_esp, 0x[0-9A-F]+u\)",
                          "oracle_00110AD0()", body)
        for child in DISPATCH:
            body = body.replace(f'RECOMP_ABI_CALL(0x{child}u, sub_{child})', f'oracle_{child}()')
        fixtures.append('static __attribute__((noinline,optimize("O1"))) void oracle_' +
                        va + '(void){\n' + body + '}\n')
    fixtures.append('bool td_dispatch_case(unsigned va,bool native){\n    switch(va){\n')
    for va in DISPATCH:
        fixtures.append(f'    case 0x{va}: if(native) sub_{va}(); else oracle_{va}(); return true;\n')
    fixtures.append('    default: return false;\n    }\n}\n')


def main(src, out):
    if out.resolve().is_relative_to(Path(__file__).resolve().parents[1]) or out.resolve() == src.resolve():
        raise ValueError("Use a private build directory outside the repository and input tree")
    out.mkdir(parents=True, exist_ok=True)
    emit(out / "recomp_0012.c", radio((src / "recomp_0012.c").read_text(encoding="utf-8")))
    draws = (src / "recomp_0094.c").read_text(encoding="utf-8")
    phase = Path(__file__).resolve().parents[1] / "src/native/td_phase.h"
    emit(out / "td_phase.h", phase.read_text(encoding="utf-8"))
    def instrument(unit):
        for va, slot in (("000171A0",3), ("00351A30",4), ("00351BD0",4)):
            signature = f"void sub_{va}(void)\n{{\n"
            if signature in unit:
                unit = unit.replace(signature, '#include "td_phase.h"\n' + signature +
                                    f"    TD_PHASE({slot});\n", 1)
        return unit
    emit(out / "recomp_0094.c", instrument(nonindexed(indexed(draws))))
    includes = ['#include "recomp_funcs.h"\nextern void td_renderer_mesh(void); extern void td_vehicle_mesh(CPUContext *);\n']
    checks = []
    # Generate independent reference functions only in the private tree.
    # The test binary never links the game or calls into its main loop.
    fixtures = ['#include "recomp_funcs.h"\n#include "native/td_dot.h"\n']
    hooks = []
    originals = {}
    if AUDITED.keys() != CHUNKS.keys():
        raise ValueError("Missing HLE chunk mapping")
    # Catch duplicate guest/native symbols before compiling the large units.
    project = (Path(__file__).resolve().parents[1] / "CMakeLists.txt").read_text(encoding="utf-8")
    selected = re.search(r"foreach\(chunk\s+([0-9\s]+)\)", project)
    expected_chunks = sorted(set(CHUNKS.values()))
    linked = sorted(expected_chunks + [12, 94])  # radio and draw patches above
    if not selected or sorted(map(int, selected.group(1).split())) != linked:
        raise ValueError(f"Update CMake HLE chunk selection to {linked}")
    for chunk in expected_chunks:
        name = f"recomp_{chunk:04}.c"
        unit = (src / name).read_text(encoding="utf-8")
        for va, expected in AUDITED.items():
            if chunk != CHUNKS[va]:
                continue
            sig = "void sub_" + va + "(void)\n{\n"
            if unit.count(sig) != 1:
                raise ValueError(f"Missing unique sub_{va}, try -NoHle")
            body = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
            if hashlib.sha256(body.encode()).hexdigest() != expected:
                raise ValueError(f"Changed sub_{va}, try -NoHle")
            unit = unit.replace(sig, sig.replace("sub_", "td_original_"))
            if va in DISPATCH:
                originals[va] = body
                continue
            if va in WMA or va in ("00307617", "002CD892"):
                continue
            if va in MATH:
                # Include the same hand-written kernel under the live and
                # recording accessors. Replay uses the original translation.
                header = f'#include "{MATH[va]}.h"\n'
                mode = f"{Path(MATH[va]).name.upper()}_RECORD"
                includes.append(header)
                if va in {"00011570", "001A9170", "0002C0D0", "00114270", "00106500", "001066A0", "00106590", "00031330"}:
                    fixtures.append(header)
                    fixtures.append("static __attribute__((noinline,optimize(\"O1\"))) void oracle_" + va + "(void){\n" + body + "}\n")
                checks.append(f"#define {mode} 1\n{header}#undef {mode}\n")
            else:
                includes.append("static void fast_" + va + "(void){\n" + specialize(body, traffic=chunk in (2, 3, 15, 17)) + "}\n")
            for tag in (("reference",) if va in MATH else ("record", "reference")):
                checks.append("static void " + tag + "_" + va + "(TdTape *tape){\n" +
                              specialize(body, True, tag == "reference", traffic=chunk in (2, 3, 15, 17)) + "}\n")
            hooks.append(f"TD_KERNEL({va})\n")
        if chunk in (2, 15):
            unit = rear_visibility(unit, chunk)
        if chunk == 15:
            sig = "void sub_001AE340(void)\n{\n"
            scene = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
            if hashlib.sha256(scene.encode()).hexdigest() != (
                    "d910c0b7295a41cf09a4a355c3bc072d67ca4dacc6eee77dcdabd4b3943b2087"):
                raise ValueError("Changed player camera ABI, try -NoHle")
            start, end = "loc_001AE45F: ;", "loc_001AE49F: ;"
            pose = start + ("\n    if (!ebx && hal_xr_rear_enabled && hal_xr_rear_enabled())"
                            " td_rear_pose(_xr_cpu);")
            proto = ("extern void td_rear_pose(CPUContext *);\n"
                     "extern void td_rear_end(CPUContext *);\n")
            patched = scene.replace(start, pose).replace(end, end + "\n    td_rear_end(_xr_cpu);")
            unit = unit.replace(sig + scene, proto + sig + patched)
        if chunk == 19:
            sig = "void sub_001D7D30(void)\n{\n"
            original = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
            if unit.count(sig) != 1 or hashlib.sha256(original.encode()).hexdigest() != (
                    "ed98b1f532c98ce09b04c3059df1951d4e213aa661b11dc9b80372185b681700"):
                raise ValueError("Changed array draw wrapper")
            call = "RECOMP_ABI_CALL(0x0034FF30u, sub_0034FF30);"
            patched = original.replace(call, "if (!td_arrays_ready(_xr_cpu)) { " + call + " }")
            unit = unit.replace(sig + original, "extern bool td_arrays_ready(CPUContext *);\n" + sig + patched)
            sig = "void sub_001D7D50(void)\n{\n"
            original = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
            if unit.count(sig) != 1 or hashlib.sha256(original.encode()).hexdigest() != (
                    "2c2940969bfebd4ebbddcbcb7b84670c5600ef4a5cb1bcb32c84d6df763918cf"):
                raise ValueError("Changed immediate wrapper, try -NoHle")
            call = "RECOMP_ABI_CALL(0x0034FD80u, sub_0034FD80);"
            patched = original.replace(call, "if (!td_inline_ready(_xr_cpu)) { " + call + " }")
            unit = unit.replace(sig + original, "extern bool td_inline_ready(CPUContext *);\n" + sig + patched)
            sig = "void sub_001D7D10(void)\n{\n"
            original = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
            if unit.count(sig) != 1 or hashlib.sha256(original.encode()).hexdigest() != (
                    "34289bff9da2ccfdf0c1cdb4cd5e2de5958a967b98975a63bd3556fd6c6e5e90"):
                raise ValueError("Changed geometry ABI, try -NoHle")
            unit = unit.replace(sig, sig.replace("sub_", "td_original_"))
        sig = "void sub_0034E9A0(void)\n{\n"
        if sig in unit:
            original = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
            if hashlib.sha256(original.encode()).hexdigest() != (
                    "b04acb74b42a1e0417bc481308df72627aab3ebc942e5e0a4411142009876d0b"):
                raise ValueError("Unknown D3D combiner constant ABI")
            # A zero XOR nibble means this stage references the changed
            # constant. Walk only matches in ascending FIFO order.
            patched = original
            for bank in (0, 1):
                start = patched.index("    _fa =", patched.index(
                    ("ecx ^ MEM_READ32(edi * 4" if not bank else "ecx ^ MEM_READ32(ebx + 0xE8")))
                end = patched.index("    ebx = MEM_READ32(ebp + -4);" if not bank else
                                    "    ecx = MEM_READ32(edi * 4", start)
                assert patched[start:end].count("MEM_WRITE32(eax,") == 8
                patched = patched[:start] + f"""
    {{
        uint32_t m = ecx | (ecx >> 1);
        m = ~(m | (m >> 2)) & 0x11111111u;
        while (m) {{
            unsigned off = __builtin_ctz(m) + {32 * bank};
            MEM_WRITE32(0x35FB80u + off, esi);
            MEM_WRITE32(eax, 0x40A60u + off);
            MEM_WRITE32(eax + 4, esi);
            eax += 8;
            m &= m - 1;
        }}
    }}
""" + patched[end:]
            unit = unit.replace(sig + original, sig + patched)
        if chunk in (2, 17):
            unit = display(unit, chunk)
        if chunk == 86:
            unit = video(unit, out)
        unit = instrument(unit)
        emit(out / name, unit)
    dispatch_kernels(includes, fixtures, originals)
    emit(out / "td_kernels.inc", "".join(includes))
    emit(out / "td_fixtures.inc", "".join(fixtures))
    emit(out / "td_checks.inc", "".join(checks))
    emit(out / "td_hooks.inc", "".join(hooks))


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))

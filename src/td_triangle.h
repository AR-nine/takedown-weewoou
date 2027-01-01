/* Sphere against triangle, 001B1050. Included once with checked RAM and
 * once under TD_CHECK with memory and call tracing. The translated body
 * stays independent. The guest observes the scratch words, high lanes,
 * and intermediate registers at each edge. Keep SSE rounding points. */
#ifdef TD_TRIANGLE_RECORD
#define TD_TRI_CALL(id) TD_EDGE(0, RECOMP_ABI_CALL(0x##id##u, sub_##id))
static void record_001B1050(TdTape *tape) {
#else
#define TD_TRI_CALL(id) RECOMP_ABI_CALL(0x##id##u, sub_##id)
static void fast_001B1050(void) {
#endif
    XR_RECOMP_CONTEXT();
    uint32_t frame = g_ebp;
    PUSH32(g_esp, frame);
    frame = g_esp;
    g_ebp = g_seh_ebp = frame;
    const uint32_t base = (frame & ~15u) - 0x70;
    g_esp = base + 4;
    TdPage span_t_esp = {0};
#define TD_TRI_RD(offset) TD_STREAM_READF(span_t_esp, base + (offset))
#define TD_TRI_WR(offset,v) TD_STREAM_WRITEF(span_t_esp, base + (offset), v)
#define TD_TRI_LOAD(offset) TD_STACK_LOAD(base + (offset))
#define TD_TRI_STORE(offset,v) TD_STACK_STORE(base + (offset), v)

    /* Translate the three vertices into sphere space and obtain the
     * normal from the original guest normalizer (including degenerate
     * triangles). The output pointer may alias any of the inputs. */
    g_eax = MEM_READ32(frame + 8);
    RecompXmm center = XMM_MEM(g_edi);
    RecompXmm delta = XMM_MEM(g_eax);
    TD_TRI_STORE(0x30, td_vec_SUB(delta,center));
    delta = XMM_MEM(g_ecx);
    TD_TRI_STORE(0x20, td_vec_SUB(delta,center));
    delta = XMM_MEM(g_edx);
    PUSH32(g_esp, g_esi);
    delta = td_vec_SUB(delta,center);
    PUSH32(g_esp, g_edx);
    g_esi = base + 0x60;
    TD_TRI_STORE(0x40, delta);
    g_xmm0 = center;
    g_xmm1 = delta;
    PUSH32(g_esp, 0x001B108Bu);
    TD_TRI_CALL(001B0FE0);
    span_t_esp = (TdPage){0};

    RecompXmm normal = XMM_MEM(g_eax);
    RecompXmm r2 = XMM_SCALAR(MEM_READF(g_edi + 12));
    g_eax = MEM_READ32(frame + 12);
    RecompXmm r3 = TD_TRI_LOAD(0x30);
    XMM_STORE(g_eax, normal);

    /* Plane separation, then contact at a vertex. A shuffle by 0x39
     * twice rotates by two lanes, encoded by a single 0x4e shuffle. */
    RecompXmm product = td_vec_MUL(r3,normal);
    RecompXmm r4 = XMM_SHUFFLE(product,product,0x4e);
    g_ecx = base + 0x18;
    TD_TRI_WR(0x18, (product.f[0]+product.f[1])+product.f[2]);
    RecompXmm r0 = XMM_SCALAR(TD_TRI_RD(0x18));
    r2.f[0] *= r2.f[0];
    g_esp += 4;
    RecompXmm r1 = XMM_SCALAR(r0.f[0]*r0.f[0]);
    TD_TRI_WR(0x1c, r2.f[0]);
    if (r1.f[0] > r2.f[0]) goto miss;

#define TD_TRI_VERTEX(out,offset,vertex) do { \
        RecompXmm relative = (vertex); \
        r0 = td_vec_MUL(relative,relative); \
        r1 = XMM_SHUFFLE(r0,r0,0x39); \
        r3 = XMM_SHUFFLE(r0,r0,0x4e); \
        r0.f[0] = (r0.f[0]+r0.f[1])+r0.f[2]; \
        (out) = base + (offset); \
        TD_TRI_WR(offset,r0.f[0]); \
        if (r2.f[0] >= TD_TRI_RD(offset)) goto hit; \
    } while (0)
    TD_TRI_VERTEX(g_edx,0x18,r3);
    TD_TRI_VERTEX(g_eax,0x14,TD_TRI_LOAD(0x20));
    TD_TRI_VERTEX(g_ecx,0x08,TD_TRI_LOAD(0x40));
#undef TD_TRI_VERTEX

    /* Keep the three dot-product calls as guest boundaries. Publish
     * the packed state once before the first and remap after each. */
    g_xmm0 = r0; g_xmm1 = r1; g_xmm2 = r2; g_xmm3 = r3; g_xmm4 = r4;
#define TD_TRI_DOT(ret) do { \
        g_ebp = g_seh_ebp = frame; \
        PUSH32(g_esp,ret); \
        TD_TRI_CALL(00013C60); \
        span_t_esp = (TdPage){0}; \
    } while (0)
    g_eax = base + 0x20;
    g_ecx = base + 0x30;
    TD_TRI_DOT(0x001B1183u);
    g_eax = base + 0x40;
    g_ecx = base + 0x20;
    TD_TRI_WR(0x10,g_xmm0.f[0]);
    TD_TRI_DOT(0x001B1196u);
    g_eax = base + 0x30;
    g_ecx = base + 0x40;
    TD_TRI_WR(0x0c,g_xmm0.f[0]);
    TD_TRI_DOT(0x001B11A9u);
#undef TD_TRI_DOT

    /* Reject outside the nearest vertex's wedge. The ordered tests
     * intentionally leave unordered cases on the original paths. */
    r0 = g_xmm0;
    r4 = g_xmm4;
    r3 = XMM_SCALAR(TD_TRI_RD(0x14));
    r2 = XMM_SCALAR(TD_TRI_RD(0x18));
    r1 = XMM_SCALAR(TD_TRI_RD(0x08));
    if (r3.f[0] >= r2.f[0]) {
        if (r2.f[0] >= r1.f[0]) {
            if (r0.f[0] > r1.f[0]) {
                r4 = XMM_SCALAR(TD_TRI_RD(0x0c));
                if (r4.f[0] > r1.f[0]) goto miss;
            }
        } else {
            r4 = XMM_SCALAR(TD_TRI_RD(0x10));
            if (r4.f[0] > r2.f[0] && r0.f[0] > r2.f[0]) goto miss;
        }
    } else {
        if (r1.f[0] >= r3.f[0]) {
            r1 = XMM_SCALAR(TD_TRI_RD(0x10));
            if (r1.f[0] > r3.f[0]) {
                r1 = XMM_SCALAR(TD_TRI_RD(0x0c));
                if (r1.f[0] > r3.f[0]) goto miss;
            }
        } else if (r0.f[0] > r1.f[0]) {
            r1 = XMM_SCALAR(TD_TRI_RD(0x0c));
            if (r1.f[0] > TD_TRI_RD(0x08)) goto miss;
        }
        r1 = XMM_SCALAR(TD_TRI_RD(0x08));
    }

    /* Lanes xyz cover edges AB, BC and CA. Repack only those lanes
     * so the fourth lane retains its guest scratch value. */
    TD_TRI_WR(0x30,r2.f[0]);
    TD_TRI_WR(0x28,r2.f[0]);
    r2 = XMM_SCALAR(TD_TRI_RD(0x0c));
    TD_TRI_WR(0x50,r2.f[0]);
    TD_TRI_WR(0x44,r2.f[0]);
    TD_TRI_WR(0x68,r2.f[0]);
    TD_TRI_WR(0x20,r3.f[0]);
    TD_TRI_WR(0x34,r3.f[0]);
    TD_TRI_WR(0x38,r1.f[0]);
    r3 = TD_TRI_LOAD(0x30);
    TD_TRI_WR(0x24,r1.f[0]);
    r1 = XMM_SCALAR(TD_TRI_RD(0x10));
    r4 = TD_TRI_LOAD(0x20);
    TD_TRI_WR(0x48,r0.f[0]);
    TD_TRI_WR(0x54,r0.f[0]);
    TD_TRI_WR(0x60,r0.f[0]);
    TD_TRI_WR(0x40,r1.f[0]);
    r2 = TD_TRI_LOAD(0x40);
    TD_TRI_WR(0x58,r1.f[0]);
    TD_TRI_WR(0x64,r1.f[0]);

    r0 = td_vec_SUB(r3,r2);
    r1 = td_vec_SUB(r4,r2);
    r3 = td_vec_SUB(td_vec_MUL(r3,r4),td_vec_MUL(r2,r2));
    r2 = TD_TRI_LOAD(0x60);
    TD_TRI_STORE(0x40,r3);
    r3 = TD_TRI_LOAD(0x50);
    r2 = td_vec_ADD(td_vec_MUL(r2,r1),td_vec_MUL(r3,r0));
    r3 = XMM_SCALAR(TD_TRI_RD(0x1c));
    TD_TRI_STORE(0x50,r2);
    TD_TRI_WR(0x1c,r3.f[0]);
    g_edx = base + 0x1c;
    r2 = XMM_SCALAR(TD_TRI_RD(0x1c));
    r2 = XMM_SHUFFLE(r2,r2,0);
    r1 = td_vec_MUL(r1,r2);
    g_eax = base + 0x1c;
    TD_TRI_WR(0x1c,r3.f[0]);
    r2 = XMM_SCALAR(TD_TRI_RD(0x1c));
    r2 = XMM_SHUFFLE(r2,r2,0);
    r0 = td_vec_ADD(td_vec_MUL(r0,r2),r1);
    TD_TRI_STORE(0x60,r0);
#pragma GCC unroll 3
    for (unsigned lane=0; lane<3; ++lane) {
        r0 = XMM_SCALAR(TD_TRI_RD(0x40+4*lane));
        if (r0.f[0] > TD_TRI_RD(0x60+4*lane)) {
            r1 = XMM_SCALAR(TD_TRI_RD(0x50+4*lane));
            if (r1.f[0] >= r0.f[0]) goto miss;
        }
    }
hit:
    SET_LO8(g_eax,1);
    goto finish;
miss:
    SET_LO8(g_eax,0);
finish:
    g_xmm0 = r0; g_xmm1 = r1; g_xmm2 = r2; g_xmm3 = r3; g_xmm4 = r4;
    POP32(g_esp, g_esi);
    g_esp = frame;
    POP32(g_esp, frame);
    g_esp += 4;
#undef TD_TRI_STORE
#undef TD_TRI_LOAD
#undef TD_TRI_WR
#undef TD_TRI_RD
#undef TD_TRI_CALL
}

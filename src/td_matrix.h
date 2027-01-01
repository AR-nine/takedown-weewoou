/* Included twice by the specializer. The instrumented version records
 * every original read even where a normal RAM row is reused. */
#ifdef TD_MATRIX_RECORD
static void record_001CF153(TdTape *tape){
    tape->math_calls++;
#else
static void fast_001CF153(void){
#endif
    XR_RECOMP_CONTEXT();
    uint32_t left=MEM_READ32(g_esp+8),right=MEM_READ32(g_esp+12);
    const uint8_t *pa=xr_vector_span(_xr_cpu,left,64,XR_ACCESS_READ);
    const uint8_t *pb=xr_vector_span(_xr_cpu,right,64,XR_ACCESS_READ);
    float b[4][4],a[2][4];
    RecompXmm rows[4];
    /* Only coalesce ordinary, checked RAM. For an unusual mapping, use
     * the original bus order including the four reads of each left row. */
    for(unsigned i=0;i<4;i++){
        if(pa&&pb){
            RecompXmm lhs;
            memcpy(&lhs,pa+i*16,16);
            for(unsigned j=0;j<4;j++)a[i&1][j]=lhs.f[j];
            if(!i)for(unsigned j=0;j<4;j++){
                RecompXmm rhs;
                memcpy(&rhs,pb+j*16,16);
                for(unsigned k=0;k<4;k++)b[j][k]=rhs.f[k];
            }
#ifdef TD_MATRIX_RECORD
            for(unsigned j=0;j<4;j++){
                (void)XMM_MEM(left+i*16);
                (void)XMM_MEM(right+j*16);
            }
#endif
        }else{
            for(unsigned j=0;j<4;j++){
                RecompXmm lhs=XMM_MEM(left+i*16);
                RecompXmm rhs=XMM_MEM(right+j*16);
                a[i&1][j]=lhs.f[j];
                for(unsigned k=0;k<4;k++)b[j][k]=rhs.f[k];
            }
        }
        /* MMIO rows can change between reads. Use the row-local right
         * operand before fetching the next one on the slow path. */
        if(pa&&pb) {
            if(i&1)td_matrix_pair(&rows[i-1],a,b);
        } else {
            const float *v=a[i&1];
            for(unsigned j=0;j<4;j++)
                rows[i].f[j]=((v[0]*b[0][j]+v[1]*b[1][j])+v[2]*b[2][j])+v[3]*b[3][j];
        }
    }
    for(unsigned k=0;k<4;k++){
        g_xmm0.f[k]=a[1][2]*b[2][k];
        g_xmm1.f[k]=a[1][3]*b[3][k];
    }
    g_xmm2=rows[0];g_xmm3=rows[1];g_xmm4=rows[2];g_xmm5=rows[3];
    /* In-place products are legal. Publish only after all reads. */
    g_ecx=MEM_READ32(g_esp+4);
    for(unsigned i=0;i<4;i++)XMM_STORE(g_ecx+16*i,rows[i]);
    g_eax=MEM_READ32(g_esp+4);
    g_esp+=16;
}

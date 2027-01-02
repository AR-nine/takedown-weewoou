#pragma once
/* Eight-byte sweep endpoints are compared by their leading float.
 * The comparator has no equality case. Use the original partition order
 * even on ties, signed zero and unordered values. Other sort clients may
 * call back into the game and keep their original implementation. */
#ifndef TD_SYNTHETIC
void td_original_00243450(void);
void td_original_002434C0(void);
#endif

typedef struct {
    uint8_t *data;
    unsigned origin;
} TdSweepRows;

static bool td_sweep_rows(CPUContext *_xr_cpu,TdSweepRows *out,unsigned base,unsigned n){
    if(!n||n>65536||base<4096||(base&3)||base>=XR_KERNEL_DATA_BASE||
       8*n>XR_KERNEL_DATA_BASE-base||esp<384||esp>=XR_KERNEL_DATA_BASE-20||
       (base<esp+20&&base+8*n>esp-384))return false;
    XrMemory *mem=_xr_cpu->thread->memory;
    out->origin=base;
    out->data=xr_ram_span(mem,base,8*n);
    return out->data&&xr_ram_read_span(mem,base,8*n)==out->data;
}

static inline int td_sweep_cmp(CPUContext *_xr_cpu,TdSweepRows rows,
                               unsigned left,unsigned right,unsigned ret){
    /* Retain the return address and arguments without three guest calls. */
    MEM_WRITE32(esp-4,right);MEM_WRITE32(esp-8,left);MEM_WRITE32(esp-12,ret);
    const uint8_t *p=rows.data+(right-rows.origin);
    const uint8_t *q=rows.data+(left-rows.origin);
    union {uint32_t u;float f;} a,b;
    a.u=xr_ram_scalar_read(p,4);b.u=xr_ram_scalar_read(q,4);
    xmm0=XMM_SCALAR(a.f);ecx=left;
    eax=a.f>b.f?UINT32_MAX:1;
    return (int32_t)eax;
}

static inline void td_exchange(CPUContext *_xr_cpu,TdSweepRows rows,
                               unsigned left,unsigned right,bool partition){
    uint8_t *a=rows.data+(left-rows.origin),*b=rows.data+(right-rows.origin);
    uint8_t temp[8];
    SET_LO8(edx,partition?b[7]:a[7]);
    if(!partition)SET_LO8(ebx,b[7]);
    memcpy(temp,a,8);memcpy(a,b,8);memcpy(b,temp,8);
    eax=right+8;
}

static inline void td_small_sweep(CPUContext *_xr_cpu,TdSweepRows rows){
    unsigned first=MEM_READ32(esp+4);
    ecx=first;
    PUSH32(esp,g_seh_ebp);PUSH32(esp,edi);
    unsigned last=eax;
    if(last>first){
        PUSH32(esp,ebx);PUSH32(esp,esi);
        do{
            unsigned best=first;
            for(unsigned p=first+8;p<=last;p+=8)
                if(td_sweep_cmp(_xr_cpu,rows,p,best,0x243476)>0)best=p;
            eax=last;
            if(best!=last)td_exchange(_xr_cpu,rows,best,last,false);
            ecx=first;
            last-=8;
        }while(last>first);
        POP32(esp,esi);POP32(esp,ebx);
    }
    POP32(esp,edi);esp+=8;
}

void sub_00243450(void){
    XR_RECOMP_CONTEXT();
    unsigned first=MEM_READ32(esp+4);
    TdSweepRows rows;
    if(MEM_READ32(esp+8)==8&&MEM_READ32(esp+12)==0x110ad0&&
       eax>=first&&!((eax-first)&7)&&td_sweep_rows(_xr_cpu,&rows,first,1+(eax-first)/8)){
        td_small_sweep(_xr_cpu,rows);
        return;
    }
#ifndef TD_SYNTHETIC
    td_original_00243450();
#endif
}

/* Guest scratch records the pending larger partitions. The smaller
 * partition is always processed first so the stack is logarithmic. */
static inline void td_push_partition(CPUContext *_xr_cpu,unsigned lo,unsigned hi){
    ecx=MEM_READ32(esp+24);
    MEM_WRITE32(esp+32+4*ecx,lo);MEM_WRITE32(esp+152+4*ecx,hi);
    ++ecx;MEM_WRITE32(esp+24,ecx);
}

TD_NATIVE_ENTRY(002434C0){
    unsigned count=MEM_READ32(esp+8),lo=MEM_READ32(esp+4);
    if(count<2){eax=count;esp+=4;return;}
    TdSweepRows rows;
    if(MEM_READ32(esp+12)!=8||MEM_READ32(esp+16)!=0x110ad0||
       !td_sweep_rows(_xr_cpu,&rows,lo,count)){
#ifndef TD_SYNTHETIC
        td_original_002434C0();
#endif
        return;
    }
    esp-=256;
    PUSH32(esp,g_seh_ebp);PUSH32(esp,ebx);PUSH32(esp,esi);PUSH32(esp,edi);
    unsigned hi=lo+8*(count-1);
    MEM_WRITE32(esp+24,0);
    for(;;){
        MEM_WRITE32(esp+16,lo);MEM_WRITE32(esp+20,hi);
        count=1+(hi-lo)/8;
        edx=0;
        if(count<=8){
            PUSH32(esp,0x110ad0);PUSH32(esp,8);PUSH32(esp,lo);
            eax=hi;ebx=lo;esi=hi;
            PUSH32(esp,0x243524);
            td_small_sweep(_xr_cpu,rows);
            esp+=12;
        }else{
            unsigned pivot=lo+8*(count/2);
            if(td_sweep_cmp(_xr_cpu,rows,lo,pivot,0x243561)>0)
                td_exchange(_xr_cpu,rows,lo,pivot,false);
            if(td_sweep_cmp(_xr_cpu,rows,lo,hi,0x243593)>0)
                td_exchange(_xr_cpu,rows,lo,hi,false);
            if(td_sweep_cmp(_xr_cpu,rows,pivot,hi,0x2435c5)>0)
                td_exchange(_xr_cpu,rows,pivot,hi,false);
            unsigned left=lo,right=hi;
            for(;;){
                do{
                    left+=8;
                    if(left==pivot)left+=8;
                }while(left<=hi&&td_sweep_cmp(_xr_cpu,rows,left,pivot,
                        left<pivot?0x243603:0x243623)<0);
                do{right-=8;}
                while(right>pivot&&td_sweep_cmp(_xr_cpu,rows,right,pivot,0x24363f)>0);
                if(left>right)break;
                if(left!=right){
                    td_exchange(_xr_cpu,rows,left,right,true);
                    MEM_WRITE32(esp+28,0);
                }
                if(right==pivot)pivot=left;
            }
            if(right==pivot)right-=8;
            if(right>lo)td_sweep_cmp(_xr_cpu,rows,right,pivot,right>pivot?0x2436a1:0x2436c3);
            edx=hi;ecx=hi-left;edi=right-lo;
            if((int32_t)edi>=(int32_t)ecx){
                if(lo<right)td_push_partition(_xr_cpu,lo,right);
                if(left<hi){lo=left;continue;}
            }else{
                if(left<hi)td_push_partition(_xr_cpu,left,hi);
                if(lo<right){hi=right;continue;}
            }
        }
        eax=MEM_READ32(esp+24)-1;
        MEM_WRITE32(esp+24,eax);
        if((int32_t)eax<0)break;
        lo=MEM_READ32(esp+32+4*eax);
        hi=MEM_READ32(esp+152+4*eax);
    }
    POP32(esp,edi);POP32(esp,esi);POP32(esp,ebx);
    esp+=264;
}

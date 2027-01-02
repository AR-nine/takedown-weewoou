#include "td_pcm_ahead.h"
#include "td_assets.h"
#include "xr_cafe_platform.h"
#include "hal/gx2_wiiu.h"
#include <coreinit/event.h>
#include <coreinit/core.h>
#include <coreinit/thread.h>
#include <coreinit/memdefaultheap.h>
#include <stdatomic.h>
#include <string.h>

/* One producer and one guest decoder per track. Group whole packets so
 * neither a file read nor a checksum wraps around the end of the ring. */
enum { BLOCK=256*1024, MIN_SLOTS=16, MAX_SLOTS=24, MARGIN=16*1024*1024 };
struct TdPcmAhead {
    XrThread *worker;
    FILE *file;
    const PcmRecord *records;
    unsigned count;
    uint8_t *buffer;
    OSEvent data,space;
    atomic_bool stop,done;
    atomic_uint published,consumed;
    unsigned slots,core;
    unsigned end[MAX_SLOTS]; /* exclusive packet number */
    unsigned next,offset,waits;
    bool pinned;
};

static int fill(void *arg) {
    TdPcmAhead *a=arg;
    unsigned block=0,first=0;
    a->core=OSGetCoreId(); /* published with the first verified slot */
    while(first<a->count) {
        while(block-atomic_load_explicit(&a->consumed,memory_order_acquire)==a->slots) {
            if(atomic_load(&a->stop))goto out;
            OSWaitEvent(&a->space);
        }
        if(atomic_load(&a->stop))break;
        unsigned slot=block%a->slots;
        uint8_t *p=a->buffer+slot*BLOCK;
        /* Bound the initial wait to a single packet. */
        unsigned end=first,size=0;
        while(end<a->count) {
            unsigned bytes=4*a->records[end].frames;
            if(bytes>BLOCK-size)break;
            size+=bytes;
            ++end;
            if(!block)break;
        }
        if(end==first)break;
        size_t got=fread(p,1,size,a->file);
        unsigned valid=first,offset=0;
        while(valid<end) {
            const PcmRecord *r=&a->records[valid];
            unsigned bytes=4*r->frames;
            if(bytes>got-offset || td_crc32(p+offset,bytes)!=r->output)break;
            offset+=bytes;
            ++valid;
        }
        /* A short read or a corrupt slice must not discard the verified
         * packets in front of it or expose any bytes past the failure. */
        if(valid>first) {
            a->end[slot]=valid;
            atomic_store_explicit(&a->published,++block,memory_order_release);
            OSSignalEvent(&a->data);
        }
        if(valid!=end)break;
        first=end;
    }
out:
    atomic_store(&a->done,true);
    OSSignalEvent(&a->data);
    return 0;
}

TdPcmAhead *td_pcm_start(FILE *file,const PcmRecord *records,unsigned count) {
    if(!file||!records||!count||count>4097)return NULL;
    for(unsigned i=0;i<count;i++)if(records[i].frames>15*2048)return NULL;
    unsigned budget=hal_gx2_heap_budget();
    if(budget && budget<MIN_SLOTS*BLOCK+MARGIN)return NULL;
    /* Cemu may expose no heap statistics. Keep a real margin allocated
     * during the capacity probe in that case. */
    void *reserve=budget?NULL:MEMAllocFromDefaultHeapEx(MARGIN,4096);
    if(!budget&&!reserve)return NULL;
    TdPcmAhead *a=MEMAllocFromDefaultHeapEx(sizeof *a,64);
    if(a) {
        memset(a,0,sizeof *a);
        /* Preserve the 4 MiB path on fragmented or constrained heaps. */
        a->slots=MAX_SLOTS;
        if(!budget||budget>=MAX_SLOTS*BLOCK+MARGIN)
            a->buffer=MEMAllocFromDefaultHeapEx(MAX_SLOTS*BLOCK,4096);
        if(!a->buffer){
            a->slots=MIN_SLOTS;
            a->buffer=MEMAllocFromDefaultHeapEx(MIN_SLOTS*BLOCK,4096);
        }
    }
    if(reserve)MEMFreeToDefaultHeap(reserve);
    if(!a)return NULL;
    if(a->buffer) {
        a->file=file;
        a->records=records;
        a->count=count;
        atomic_init(&a->stop,false);
        atomic_init(&a->done,false);
        atomic_init(&a->published,0);
        atomic_init(&a->consumed,0);
        OSInitEvent(&a->data,FALSE,OS_EVENT_MODE_AUTO);
        OSInitEvent(&a->space,FALSE,OS_EVENT_MODE_AUTO);
        /* One priority below the AX worker. No SD access in a callback. */
        a->worker=xr_thread_start_affinity(fill,a,65536,16,OS_THREAD_ATTRIB_AFFINITY_CPU0);
        if(a->worker)return a;
        MEMFreeToDefaultHeap(a->buffer);
    }
    MEMFreeToDefaultHeap(a);
    return NULL;
}

const uint8_t *td_pcm_peek(TdPcmAhead *a,unsigned packet) {
    if(packet!=a->next||packet>=a->count)return NULL;
    unsigned block=atomic_load_explicit(&a->consumed,memory_order_relaxed);
    if(block==atomic_load_explicit(&a->published,memory_order_acquire)) {
        if(packet)++a->waits;
        /* Recheck publication after observing done. The last release may
         * have raced the empty observation above. */
        while(!atomic_load(&a->done) && block==atomic_load(&a->published))
            OSWaitEvent(&a->data);
        if(block==atomic_load(&a->published))return NULL;
    }
    a->pinned=true;
    return a->buffer+(block%a->slots)*BLOCK+a->offset;
}

void td_pcm_release(TdPcmAhead *a) {
    if(!a->pinned)return;
    a->pinned=false;
    unsigned block=atomic_load_explicit(&a->consumed,memory_order_relaxed);
    unsigned slot=block%a->slots;
    a->offset+=4*a->records[a->next].frames;
    if(++a->next==a->end[slot]) {
        a->offset=0;
        atomic_store_explicit(&a->consumed,block+1,memory_order_release);
        OSSignalEvent(&a->space);
    }
}

bool td_pcm_take(TdPcmAhead *a,unsigned packet,uint8_t *head,unsigned bytes,uint8_t *tail) {
    if(packet!=a->next||packet>=a->count||a->pinned)return false;
    unsigned size=4*a->records[packet].frames;
    if(bytes>size||(bytes&&!head)||(bytes<size&&!tail))return false;
    const uint8_t *p=td_pcm_peek(a,packet);
    if(!p)return false;
    if(bytes)memcpy(head,p,bytes);
    if(bytes<size)memcpy(tail,p+bytes,size-bytes);
    td_pcm_release(a);
    return true;
}

TdPcmStats td_pcm_stats(const TdPcmAhead *a) {
    unsigned blocks=atomic_load(&a->published);
    return (TdPcmStats){blocks,a->waits,blocks-atomic_load(&a->consumed),
                        a->slots,blocks?a->core:UINT32_MAX};
}

bool td_pcm_stop(TdPcmAhead *a) {
    if(!a)return true;
    atomic_store(&a->stop,true);
    OSSignalEvent(&a->space);
    if(!xr_thread_join(&a->worker,NULL))return false;
    MEMFreeToDefaultHeap(a->buffer);
    MEMFreeToDefaultHeap(a);
    return true;
}

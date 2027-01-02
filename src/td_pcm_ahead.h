#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>

/* Only inner 128-byte ASF fragments are plain reads. Preserve the last
 * callback for its return status and all wrap/EOF cases for the guest. */
static inline unsigned td_asf_interior(uint32_t offset,uint32_t remaining,
        unsigned room,uint32_t ring,uint32_t limit) {
    if(!ring || !remaining || !room || offset>=limit)return 0;
    unsigned n=remaining-1;
    if(n>=room)n=room-1;
    unsigned contiguous=ring-offset%ring;
    if(n>contiguous)n=contiguous;
    if(n>limit-offset)n=limit-offset;
    return n&~127u;
}

typedef struct { uint32_t source,frames,output; } PcmRecord;
typedef struct TdPcmAhead TdPcmAhead;
typedef struct { unsigned blocks,waits,ready,slots,core; } TdPcmStats;

/* The reader borrows both the file and its immutable packet table until
 * joined. NULL leaves the file at offset zero for synchronous playback. */
TdPcmAhead *td_pcm_start(FILE *file,const PcmRecord *records,unsigned count);
/* One consumer. The next verified packet stays pinned until release or
 * shutdown. Repeated peeks of the same packet return the same bytes. */
const uint8_t *td_pcm_peek(TdPcmAhead *reader,unsigned packet);
void td_pcm_release(TdPcmAhead *reader);
bool td_pcm_take(TdPcmAhead *reader,unsigned packet,uint8_t *head,unsigned bytes,
                 uint8_t *tail);
TdPcmStats td_pcm_stats(const TdPcmAhead *reader);
bool td_pcm_stop(TdPcmAhead *reader);

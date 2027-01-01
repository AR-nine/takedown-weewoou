#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>

typedef struct { uint32_t source,frames,output; } PcmRecord;
typedef struct TdPcmAhead TdPcmAhead;
typedef struct { unsigned blocks,waits,ready; } TdPcmStats;

/* The reader borrows both the file and its immutable packet table until
 * joined. NULL leaves the file at offset zero for synchronous playback. */
TdPcmAhead *td_pcm_start(FILE *file,const PcmRecord *records,unsigned count);
bool td_pcm_take(TdPcmAhead *reader,unsigned packet,uint8_t *head,unsigned bytes,
                 uint8_t *tail);
TdPcmStats td_pcm_stats(const TdPcmAhead *reader);
bool td_pcm_stop(TdPcmAhead *reader);

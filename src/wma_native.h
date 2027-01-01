#pragma once
#include <stdint.h>

typedef struct TDWma TDWma;
TDWma *td_wma_open(uint32_t rate,uint32_t avg_bytes,uint32_t align,uint32_t channels,
                   uint32_t samples,uint32_t flags);
void td_wma_close(TDWma *w);
int td_wma_feed(TDWma *w,const uint8_t *data,unsigned length);
unsigned td_wma_available(TDWma *w);
unsigned td_wma_read(TDWma *w,uint8_t *le,unsigned frames);

#pragma once
#include <stdbool.h>
#include <stdint.h>
bool td_wmv_frame(uint32_t stream,unsigned w,unsigned h,unsigned config,
                  const uint8_t *data,unsigned bytes,uint8_t *dst[3]);
void td_wmv_reset(void);

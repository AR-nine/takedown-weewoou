#pragma once
#include <stdint.h>
#include <stdbool.h>
bool td_decode_picture(uint32_t stream,unsigned w,unsigned h,unsigned config,
                       const uint8_t *data,unsigned bytes,uint8_t *dst[3]);

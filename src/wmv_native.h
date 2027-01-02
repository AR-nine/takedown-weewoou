#pragma once
#include <stdint.h>
#include <stdbool.h>
bool td_decode_picture(uint32_t stream,unsigned w,unsigned h,unsigned config,
                       const uint8_t *data,unsigned bytes,uint8_t *dst[3]);
bool td_movie_hardware(void);
bool td_movie_rgb(const uint8_t *const planes[3],unsigned width,unsigned height,
                  uint8_t *dst,unsigned pitch);

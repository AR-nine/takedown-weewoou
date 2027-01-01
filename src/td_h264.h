#pragma once
#include <stdbool.h>
#include <stdint.h>

/* One owner, as for td_decode_picture. Each call consumes a single Annex B
 * access unit and writes tight Y, U and V planes on success. */
bool td_h264_begin(unsigned width, unsigned height);
bool td_h264_frame(const uint8_t *annex_b, unsigned length, uint8_t *dst[3]);
void td_h264_close(void);

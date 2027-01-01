#pragma once
#include <stdint.h>
#include <stdio.h>

void td_cache_init(void);
void td_install_textures(void);
FILE *td_cache_open(const char *relative);
uint32_t td_crc32(const uint8_t *data, unsigned length);
uint32_t td_xmv_crc(const uint8_t *data, unsigned length);
uint32_t td_video_key(void);

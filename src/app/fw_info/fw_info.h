#pragma once

#include <stdint.h>

#ifndef FW_GIT_TAG
#define FW_GIT_TAG "unknown"
#endif

#ifndef FW_GIT_HASH
#define FW_GIT_HASH "0000000"
#endif

#define FW_INFO_MAGIC 0xDEADBEEFu

typedef struct {
    uint32_t magic;
    char tag[32];
    char commit[16];
} fw_info_t;

extern const fw_info_t fw_info;

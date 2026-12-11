#include "fw_git_defs.h"
#include "fw_info.h"

const fw_info_t fw_info __attribute__((used, section(".fw_info"))) = {
        .magic = FW_INFO_MAGIC,
        .tag = FW_GIT_TAG,
        .commit = FW_GIT_HASH,
};

/* Read before the display/settings task starts, after NVS storage is ready. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "nvs.h"
#define MUSE_OFFLINE_MODE_KEY "offline_mode"
static inline bool muse_offline_boot_selected(void){
    nvs_handle_t handle;
    uint8_t mode=0;
    if(nvs_open("muse",NVS_READONLY,&handle)!=ESP_OK)return false;
    bool found=nvs_get_u8(handle,MUSE_OFFLINE_MODE_KEY,&mode)==ESP_OK;
    nvs_close(handle);
    return found && mode>=1 && mode<=3;
}

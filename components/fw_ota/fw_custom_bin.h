#pragma once

#include "fw_ota.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool valid;
    bool is_bruce;
    char project_name[32];
    char version[32];
    uint32_t size;
} FwCustomBinInfo;

/** Inspect whatever ESP32-S3 app image is currently flashed in ota_1 (0x600000). */
bool fw_custom_bin_get_ota1_info(FwCustomBinInfo* out);

/** Validate a .bin file on SD card for flashing into ota_1 (0x600000).
 *  Requires a valid ESP32-S3 app descriptor (rejects bootloaders / merged 0x0 images)
 *  and size <= ota_1 partition size (0x5F0000). */
bool fw_custom_bin_inspect_file(
    const char* path,
    FwCustomBinInfo* out,
    char* err,
    size_t err_size);

/** Flash a validated SD .bin file into ota_1 (0x600000) from an internal-DRAM-stack
 *  worker without altering Momentum (ota_0), NVS (0x9000), or otadata (0xBF0000). */
bool fw_custom_bin_flash_ota1(
    const char* path,
    FwOtaProgressCb progress,
    void* progress_ctx,
    char* err,
    size_t err_size);

/** Boot whatever valid firmware is installed in ota_1 (delegates to fw_dualboot_start_bruce
 *  when ota_1 holds bruce_mntm_db1). Reboot succeeds and does not return. */
bool fw_custom_bin_boot_ota1(char* err, size_t size);

#ifdef __cplusplus
}
#endif

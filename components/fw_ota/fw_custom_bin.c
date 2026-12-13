#include "fw_custom_bin.h"
#include "fw_dualboot.h"

#include <stdio.h>
#include <string.h>
#include <furi.h>
#include <storage/storage.h>
#include <esp_app_desc.h>
#include <esp_app_format.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#define TAG "FwCustomBin"
#define CUSTOM_BIN_CHUNK_SIZE 8192u
#define CUSTOM_BIN_STACK_BYTES 8192u

static void set_err(char* err, size_t err_size, const char* msg) {
    if(err && err_size) {
        snprintf(err, err_size, "%s", msg);
    }
}

static bool check_dualboot_partitions(const esp_partition_t** out_ota1, char* err, size_t err_size) {
#ifndef MOMENTUM_DUALBOOT
    (void)out_ota1;
    set_err(err, err_size, "Dual Boot partition layout required.");
    return false;
#else
    const esp_partition_t* current = esp_ota_get_running_partition();
    const esp_partition_t* ota1 = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, "ota_1");
    const esp_partition_t* own_nvs = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "nvs");
    const esp_partition_t* otadata = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, "otadata");

    if(!current || current->address != 0x10000 || current->size != 0x5F0000 || !ota1 ||
       ota1->address != 0x600000 || ota1->size != 0x5F0000 || !own_nvs || !otadata) {
        set_err(err, err_size, "Wrong partition layout.\nFlash Dual Boot bundle.");
        return false;
    }
    if(out_ota1) *out_ota1 = ota1;
    return true;
#endif
}

bool fw_custom_bin_get_ota1_info(FwCustomBinInfo* out) {
    if(!out) return false;
    memset(out, 0, sizeof(*out));

#ifdef MOMENTUM_DUALBOOT
    const esp_partition_t* ota1 = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, "ota_1");
    if(!ota1) return false;

    esp_image_header_t header;
    esp_app_desc_t desc;
    if(esp_partition_read(ota1, 0, &header, sizeof(header)) != ESP_OK) return false;
    if(header.magic != ESP_IMAGE_HEADER_MAGIC || header.chip_id != ESP_CHIP_ID_ESP32S3) {
        return false;
    }
    if(esp_ota_get_partition_description(ota1, &desc) != ESP_OK ||
       desc.magic_word != ESP_APP_DESC_MAGIC_WORD) {
        return false;
    }

    out->valid = true;
    strncpy(out->project_name, desc.project_name, sizeof(out->project_name) - 1);
    strncpy(out->version, desc.version, sizeof(out->version) - 1);
    if(!out->project_name[0]) snprintf(out->project_name, sizeof(out->project_name), "Custom FW");
    out->is_bruce = (strcmp(out->project_name, "bruce_mntm_db1") == 0);
    return true;
#else
    return false;
#endif
}

bool fw_custom_bin_inspect_file(
    const char* path,
    FwCustomBinInfo* out,
    char* err,
    size_t err_size) {
    if(out) memset(out, 0, sizeof(*out));
    if(!path || !path[0]) {
        set_err(err, err_size, "No .bin path selected.");
        return false;
    }

    const esp_partition_t* ota1 = NULL;
    if(!check_dualboot_partitions(&ota1, err, err_size)) return false;

    Storage* storage = furi_record_open(RECORD_STORAGE);
    FileInfo fi;
    if(storage_common_stat(storage, path, &fi) != FSE_OK || fi.size == 0) {
        furi_record_close(RECORD_STORAGE);
        set_err(err, err_size, "Cannot read .bin file.");
        return false;
    }
    if(fi.size > ota1->size) {
        furi_record_close(RECORD_STORAGE);
        set_err(err, err_size, "File exceeds 5.9 MiB\nota_1 limit.");
        return false;
    }

    uint8_t hdr[sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) +
                sizeof(esp_app_desc_t)];
    File* f = storage_file_alloc(storage);
    bool ok = false;
    do {
        if(!storage_file_open(f, path, FSAM_READ, FSOM_OPEN_EXISTING)) {
            set_err(err, err_size, "Failed to open .bin file.");
            break;
        }
        if(storage_file_read(f, hdr, sizeof(hdr)) != sizeof(hdr)) {
            set_err(err, err_size, "Truncated .bin header.");
            break;
        }
        const esp_image_header_t* ih = (const esp_image_header_t*)hdr;
        if(ih->magic != ESP_IMAGE_HEADER_MAGIC) {
            set_err(err, err_size, "Not an ESP32 firmware\n(missing 0xE9 magic).");
            break;
        }
        if(ih->chip_id != ESP_CHIP_ID_ESP32S3) {
            set_err(err, err_size, "Not built for ESP32-S3.");
            break;
        }
        const esp_app_desc_t* ad =
            (const esp_app_desc_t*)(hdr + sizeof(esp_image_header_t) +
                                    sizeof(esp_image_segment_header_t));
        if(ad->magic_word != ESP_APP_DESC_MAGIC_WORD) {
            set_err(err, err_size, "Not an app .bin\n(do not use 0x0 merged/\nbootloader files).");
            break;
        }
        if(out) {
            out->valid = true;
            out->size = (uint32_t)fi.size;
            strncpy(out->project_name, ad->project_name, sizeof(out->project_name) - 1);
            strncpy(out->version, ad->version, sizeof(out->version) - 1);
            if(!out->project_name[0]) snprintf(out->project_name, sizeof(out->project_name), "Custom FW");
            if(!out->version[0]) snprintf(out->version, sizeof(out->version), "app");
            out->is_bruce = (strcmp(out->project_name, "bruce_mntm_db1") == 0);
        }
        ok = true;
    } while(0);

    storage_file_close(f);
    storage_file_free(f);
    furi_record_close(RECORD_STORAGE);
    return ok;
}

typedef enum {
    CustomOpFlashOta1 = 0,
    CustomOpBootOta1 = 1,
} CustomOpKind;

typedef struct {
    CustomOpKind op;
    char path[256];
    FwOtaProgressCb progress;
    void* progress_ctx;
    char err[128];
    bool ok;
} CustomOpRequest;

static DRAM_ATTR StackType_t custom_worker_stack[CUSTOM_BIN_STACK_BYTES / sizeof(StackType_t)];
static DRAM_ATTR StaticTask_t custom_worker_tcb;
static DRAM_ATTR StaticSemaphore_t custom_worker_lock_buf;
static DRAM_ATTR StaticSemaphore_t custom_worker_done_buf;
static DRAM_ATTR CustomOpRequest custom_req;
static SemaphoreHandle_t custom_worker_lock;
static SemaphoreHandle_t custom_worker_done;
static TaskHandle_t custom_worker_task_handle;

static void do_flash_ota1(CustomOpRequest* req) {
    const esp_partition_t* ota1 = NULL;
    if(!check_dualboot_partitions(&ota1, req->err, sizeof(req->err))) return;

    Storage* storage = furi_record_open(RECORD_STORAGE);
    FileInfo fi;
    if(storage_common_stat(storage, req->path, &fi) != FSE_OK || fi.size == 0 ||
       fi.size > ota1->size) {
        furi_record_close(RECORD_STORAGE);
        set_err(req->err, sizeof(req->err), "Invalid .bin file size.");
        return;
    }

    const uint32_t total = (uint32_t)fi.size;
    File* f = storage_file_alloc(storage);
    esp_ota_handle_t handle = 0;
    uint8_t* chunk = NULL;
    bool ok = false;

    do {
        if(!storage_file_open(f, req->path, FSAM_READ, FSOM_OPEN_EXISTING)) {
            set_err(req->err, sizeof(req->err), "Open .bin failed.");
            break;
        }
        if(esp_ota_begin(ota1, fi.size, &handle) != ESP_OK) {
            set_err(req->err, sizeof(req->err), "esp_ota_begin failed.");
            handle = 0;
            break;
        }
        chunk = heap_caps_malloc(CUSTOM_BIN_CHUNK_SIZE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if(!chunk) {
            set_err(req->err, sizeof(req->err), "Out of internal RAM.");
            break;
        }

        ok = true;
        uint32_t written = 0;
        if(req->progress) req->progress(0, total, req->progress_ctx);
        while(written < total) {
            size_t want = (total - written) > CUSTOM_BIN_CHUNK_SIZE ? CUSTOM_BIN_CHUNK_SIZE :
                                                                     (size_t)(total - written);
            size_t r = storage_file_read(f, chunk, want);
            if(r == 0) {
                set_err(req->err, sizeof(req->err), "SD read error.");
                ok = false;
                break;
            }
            if(esp_ota_write(handle, chunk, r) != ESP_OK) {
                set_err(req->err, sizeof(req->err), "Flash write error.");
                ok = false;
                break;
            }
            written += (uint32_t)r;
            if(req->progress) req->progress(written, total, req->progress_ctx);
        }
    } while(0);

    if(chunk) free(chunk);
    storage_file_close(f);
    storage_file_free(f);
    furi_record_close(RECORD_STORAGE);

    if(ok && handle) {
        if(esp_ota_end(handle) != ESP_OK) {
            set_err(req->err, sizeof(req->err), "Image checksum/SHA invalid.");
            ok = false;
        }
        handle = 0;
    } else if(handle) {
        esp_ota_abort(handle);
        handle = 0;
    }

    req->ok = ok;
}

static void do_boot_ota1(CustomOpRequest* req) {
    const esp_partition_t* ota1 = NULL;
    if(!check_dualboot_partitions(&ota1, req->err, sizeof(req->err))) return;

    FwCustomBinInfo info;
    if(!fw_custom_bin_get_ota1_info(&info) || !info.valid) {
        set_err(req->err, sizeof(req->err), "No valid firmware in ota_1.");
        return;
    }
    if(esp_ota_set_boot_partition(ota1) == ESP_OK) {
        esp_restart();
    }
    set_err(req->err, sizeof(req->err), "Boot switch failed.\nMomentum is unchanged.");
}

static void custom_worker_task(void* arg) {
    (void)arg;
    for(;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if(custom_req.op == CustomOpFlashOta1) {
            do_flash_ota1(&custom_req);
        } else {
            do_boot_ota1(&custom_req);
        }
        xSemaphoreGive(custom_worker_done);
    }
}

static bool ensure_custom_worker(void) {
    if(custom_worker_task_handle) return true;
    custom_worker_lock = xSemaphoreCreateMutexStatic(&custom_worker_lock_buf);
    custom_worker_done = xSemaphoreCreateBinaryStatic(&custom_worker_done_buf);
    if(!custom_worker_lock || !custom_worker_done) return false;
    custom_worker_task_handle = xTaskCreateStatic(
        custom_worker_task,
        "custom_bin",
        sizeof(custom_worker_stack),
        NULL,
        5,
        custom_worker_stack,
        &custom_worker_tcb);
    return custom_worker_task_handle != NULL;
}

bool fw_custom_bin_flash_ota1(
    const char* path,
    FwOtaProgressCb progress,
    void* progress_ctx,
    char* err,
    size_t err_size) {
    FwCustomBinInfo info;
    if(!fw_custom_bin_inspect_file(path, &info, err, err_size)) {
        return false;
    }
    if(!ensure_custom_worker()) {
        set_err(err, err_size, "Flash worker unavailable.");
        return false;
    }
    if(xSemaphoreTake(custom_worker_lock, 0) != pdTRUE) {
        set_err(err, err_size, "Dual Boot worker is busy.");
        return false;
    }

    memset(&custom_req, 0, sizeof(custom_req));
    custom_req.op = CustomOpFlashOta1;
    strncpy(custom_req.path, path, sizeof(custom_req.path) - 1);
    custom_req.progress = progress;
    custom_req.progress_ctx = progress_ctx;

    xTaskNotifyGive(custom_worker_task_handle);
    xSemaphoreTake(custom_worker_done, portMAX_DELAY);
    bool ok = custom_req.ok;
    if(!ok) {
        set_err(err, err_size, custom_req.err[0] ? custom_req.err : "Flash failed.");
    } else if(err && err_size) {
        err[0] = '\0';
    }
    xSemaphoreGive(custom_worker_lock);
    return ok;
}

bool fw_custom_bin_boot_ota1(char* err, size_t size) {
    FwCustomBinInfo info;
    if(!fw_custom_bin_get_ota1_info(&info) || !info.valid) {
        set_err(err, size, "No valid firmware\ninstalled in ota_1.");
        return false;
    }
    if(info.is_bruce) {
        return fw_dualboot_start_bruce(err, size);
    }
    if(!ensure_custom_worker()) {
        set_err(err, size, "Boot worker unavailable.");
        return false;
    }
    if(xSemaphoreTake(custom_worker_lock, 0) != pdTRUE) {
        set_err(err, size, "Dual Boot worker is busy.");
        return false;
    }

    memset(&custom_req, 0, sizeof(custom_req));
    custom_req.op = CustomOpBootOta1;
    xTaskNotifyGive(custom_worker_task_handle);
    xSemaphoreTake(custom_worker_done, portMAX_DELAY);
    set_err(err, size, custom_req.err[0] ? custom_req.err : "Boot failed.");
    xSemaphoreGive(custom_worker_lock);
    return false;
}

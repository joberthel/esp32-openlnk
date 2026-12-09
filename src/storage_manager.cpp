#include "storage_manager.h"
#include "app_settings.h"
#include "config.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "diskio_impl.h"
#include "diskio_sdmmc.h"
#include "esp_idf_version.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "sdmmc_cmd.h"

namespace {
constexpr const char *kVfsBasePath = "/sd";
constexpr int kMaxOpenFiles = 4;
constexpr uint32_t kDosMutexTimeoutMs = 2000;
// Max DOS 6.22 FAT16 partition size: ~2046 MiB (4,190,208 sectors, 32 KB clusters)
constexpr uint32_t kFat16PartitionStartLba = 2048UL;
constexpr uint32_t kFat16MaxPartitionSectors = 4190208UL;
constexpr uint32_t kFlashEraseSize = 4096UL;
constexpr uint32_t kFlashSectorSize = 512UL;

uint8_t g_flash_erase_buf[kFlashEraseSize];
StorageManager *g_flash_diskio_owner = nullptr;

sdmmc_card_t *g_sd_part_card = nullptr;
uint32_t g_sd_part_start_lba = 0;
uint32_t g_sd_part_sectors = 0;

DSTATUS sdPartDiskInit(BYTE pdrv) {
    (void)pdrv;
    return (g_sd_part_card != nullptr) ? 0 : STA_NOINIT;
}

DSTATUS sdPartDiskStatus(BYTE pdrv) {
    (void)pdrv;
    return (g_sd_part_card != nullptr) ? 0 : STA_NOINIT;
}

DRESULT sdPartDiskRead(BYTE pdrv, BYTE *buff, DWORD sector, UINT count) {
    (void)pdrv;
    if (g_sd_part_card == nullptr || buff == nullptr) {
        return RES_PARERR;
    }
    if (count == 0) {
        return RES_OK;
    }
    if (sector > g_sd_part_sectors || count > (g_sd_part_sectors - sector)) {
        return RES_PARERR;
    }
    return (sdmmc_read_sectors(g_sd_part_card, buff, g_sd_part_start_lba + sector, count) == ESP_OK)
               ? RES_OK
               : RES_ERROR;
}

DRESULT sdPartDiskWrite(BYTE pdrv, const BYTE *buff, DWORD sector, UINT count) {
    (void)pdrv;
    if (g_sd_part_card == nullptr || buff == nullptr) {
        return RES_PARERR;
    }
    if (count == 0) {
        return RES_OK;
    }
    if (sector > g_sd_part_sectors || count > (g_sd_part_sectors - sector)) {
        return RES_PARERR;
    }
    return (sdmmc_write_sectors(g_sd_part_card, buff, g_sd_part_start_lba + sector, count) == ESP_OK)
               ? RES_OK
               : RES_ERROR;
}

DRESULT sdPartDiskIoctl(BYTE pdrv, BYTE cmd, void *buff) {
    (void)pdrv;
    if (g_sd_part_card == nullptr) {
        return RES_NOTRDY;
    }
    switch (cmd) {
        case CTRL_SYNC:
            return RES_OK;
        case GET_SECTOR_SIZE:
            if (buff != nullptr) {
                *static_cast<WORD *>(buff) = kFlashSectorSize;
            }
            return RES_OK;
        case GET_BLOCK_SIZE:
            if (buff != nullptr) {
                *static_cast<DWORD *>(buff) = 1;
            }
            return RES_OK;
        case GET_SECTOR_COUNT:
            if (buff != nullptr) {
                *static_cast<DWORD *>(buff) = g_sd_part_sectors;
            }
            return RES_OK;
        default:
            return RES_PARERR;
    }
}

DSTATUS flashDiskInit(BYTE pdrv) {
    (void)pdrv;
    return (g_flash_diskio_owner != nullptr && StorageManager::flashIsPresent(g_flash_diskio_owner))
               ? 0
               : STA_NOINIT;
}

DSTATUS flashDiskStatus(BYTE pdrv) {
    (void)pdrv;
    return (g_flash_diskio_owner != nullptr && StorageManager::flashIsPresent(g_flash_diskio_owner))
               ? 0
               : STA_NOINIT;
}

DRESULT flashDiskRead(BYTE pdrv, BYTE *buff, DWORD sector, UINT count) {
    (void)pdrv;
    if (g_flash_diskio_owner == nullptr || buff == nullptr) {
        return RES_PARERR;
    }
    if (count == 0) {
        return RES_OK;
    }
    return StorageManager::flashReadBlocks(buff, sector, count, g_flash_diskio_owner)
               ? RES_OK
               : RES_ERROR;
}

DRESULT flashDiskWrite(BYTE pdrv, const BYTE *buff, DWORD sector, UINT count) {
    (void)pdrv;
    if (g_flash_diskio_owner == nullptr || buff == nullptr) {
        return RES_PARERR;
    }
    if (count == 0) {
        return RES_OK;
    }
    return StorageManager::flashWriteBlocks(buff, sector, count, g_flash_diskio_owner)
               ? RES_OK
               : RES_ERROR;
}

DRESULT flashDiskIoctl(BYTE pdrv, BYTE cmd, void *buff) {
    (void)pdrv;
    if (g_flash_diskio_owner == nullptr) {
        return RES_NOTRDY;
    }
    switch (cmd) {
        case CTRL_SYNC:
            return RES_OK;
        case GET_SECTOR_SIZE:
            if (buff != nullptr) {
                *static_cast<WORD *>(buff) = kFlashSectorSize;
            }
            return RES_OK;
        case GET_BLOCK_SIZE:
            if (buff != nullptr) {
                *static_cast<DWORD *>(buff) = kFlashEraseSize / kFlashSectorSize;
            }
            return RES_OK;
        case GET_SECTOR_COUNT:
            if (buff != nullptr) {
                const esp_partition_t *part = esp_partition_find_first(
                    ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "dosflash");
                *static_cast<DWORD *>(buff) = (part != nullptr) ? (part->size / kFlashSectorSize) : 0;
            }
            return RES_OK;
        default:
            return RES_PARERR;
    }
}


bool isValidDosChar(char c) {
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
        return true;
    }
    switch (c) {
        case '_':
        case '-':
        case '$':
        case '~':
        case '!':
        case '#':
        case '%':
        case '&':
        case '(':
        case ')':
        case '@':
        case '^':
            return true;
        default:
            return false;
    }
}

void writeU32Le(uint8_t *dst, uint32_t v) {
    dst[0] = static_cast<uint8_t>(v & 0xFFU);
    dst[1] = static_cast<uint8_t>((v >> 8) & 0xFFU);
    dst[2] = static_cast<uint8_t>((v >> 16) & 0xFFU);
    dst[3] = static_cast<uint8_t>((v >> 24) & 0xFFU);
}

bool removeRecursive(const String &full_path) {
    struct stat st {};
    if (stat(full_path.c_str(), &st) != 0) {
        return false;
    }
    if (!S_ISDIR(st.st_mode)) {
        return unlink(full_path.c_str()) == 0;
    }

    DIR *dir = opendir(full_path.c_str());
    if (dir == nullptr) {
        return false;
    }

    bool ok = true;
    struct dirent *ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        String child = full_path + "/" + ent->d_name;
        if (!removeRecursive(child)) {
            ok = false;
        }
    }
    closedir(dir);

    if (rmdir(full_path.c_str()) != 0) {
        ok = false;
    }
    return ok;
}
}  // namespace

bool StorageManager::flashIsPresent(void *ctx) {
    auto *self = static_cast<StorageManager *>(ctx);
    return (self != nullptr && self->flash_part_ != nullptr && self->flash_sectors_ > 0);
}

bool StorageManager::flashReadBlocks(uint8_t *dst, uint32_t start_block, uint32_t block_count, void *ctx) {
    auto *self = static_cast<StorageManager *>(ctx);
    if (self == nullptr || self->flash_part_ == nullptr || dst == nullptr) {
        return false;
    }
    if (block_count == 0) {
        return true;
    }
    if (start_block >= self->flash_sectors_ || block_count > (self->flash_sectors_ - start_block)) {
        return false;
    }
    size_t offset = static_cast<size_t>(start_block) * kFlashSectorSize;
    size_t bytes = static_cast<size_t>(block_count) * kFlashSectorSize;
    return esp_partition_read(self->flash_part_, offset, dst, bytes) == ESP_OK;
}

bool StorageManager::flashWriteBlocks(const uint8_t *src, uint32_t start_block, uint32_t block_count, void *ctx) {
    auto *self = static_cast<StorageManager *>(ctx);
    if (self == nullptr || self->flash_part_ == nullptr || src == nullptr) {
        return false;
    }
    if (block_count == 0) {
        return true;
    }
    if (start_block >= self->flash_sectors_ || block_count > (self->flash_sectors_ - start_block)) {
        return false;
    }

    constexpr uint32_t kSectorsPerErase = kFlashEraseSize / kFlashSectorSize;  // 8
    uint32_t cur_sector = start_block;
    uint32_t remaining = block_count;
    const uint8_t *cur_src = src;

    while (remaining > 0) {
        uint32_t erase_idx = cur_sector / kSectorsPerErase;
        uint32_t offset_in_erase = cur_sector % kSectorsPerErase;
        uint32_t sectors_this = kSectorsPerErase - offset_in_erase;
        if (sectors_this > remaining) {
            sectors_this = remaining;
        }

        size_t part_off = static_cast<size_t>(erase_idx) * kFlashEraseSize;
        if (esp_partition_read(self->flash_part_, part_off, g_flash_erase_buf, kFlashEraseSize) != ESP_OK) {
            return false;
        }

        size_t byte_off = static_cast<size_t>(offset_in_erase) * kFlashSectorSize;
        size_t byte_len = static_cast<size_t>(sectors_this) * kFlashSectorSize;

        if (memcmp(g_flash_erase_buf + byte_off, cur_src, byte_len) != 0) {
            memcpy(g_flash_erase_buf + byte_off, cur_src, byte_len);
            if (esp_partition_erase_range(self->flash_part_, part_off, kFlashEraseSize) != ESP_OK) {
                return false;
            }
            if (esp_partition_write(self->flash_part_, part_off, g_flash_erase_buf, kFlashEraseSize) != ESP_OK) {
                return false;
            }
        }

        cur_sector += sectors_this;
        remaining -= sectors_this;
        cur_src += byte_len;
    }
    return true;
}

bool StorageManager::begin(char drive_letter, bool read_only) {
    if (mutex_ == nullptr) {
        mutex_ = xSemaphoreCreateMutexStatic(&mutex_buf_);
    }
    return reinitCard(drive_letter, read_only);
}

bool StorageManager::reinitCard(char drive_letter, bool read_only) {
    if (!lock(5000)) {
        return false;
    }

    drive_letter_ = SettingsStore::normalizeDriveLetter(drive_letter);
    read_only_ = read_only;

    if (upload_fp_ != nullptr) {
        fclose(upload_fp_);
        upload_fp_ = nullptr;
    }
    web_io_active_ = false;

    deinitFatFsBridgeLocked();
    if (card_initialized_) {
        olnk_esp32_sd_deinit(&sd_drive_);
        card_initialized_ = false;
    }
    backend_ = StorageBackend::NONE;
    flash_part_ = nullptr;
    flash_sectors_ = 0;

    olnk_esp32_sdspi_cfg_t spi_cfg;
    olnk_esp32_sd_opts_t sd_opts;
    olnk_esp32_sdspi_cfg_default(
        &spi_cfg,
        OPENLNK_SD_MOSI_PIN,
        OPENLNK_SD_MISO_PIN,
        OPENLNK_SD_SCK_PIN,
        OPENLNK_SD_CS_PIN
    );
    spi_cfg.max_freq_khz = OPENLNK_SD_MAX_FREQ_KHZ;

    olnk_esp32_sd_opts_default(&sd_opts);
    sd_opts.write_protected = read_only_;

    olnk_status_t st = olnk_esp32_sd_init_sdspi(&sd_drive_, &spi_cfg, &sd_opts);
    if (st == OLNK_OK) {
        backend_ = StorageBackend::SD_CARD;
        card_initialized_ = true;
        refreshDriveSetLocked();
        initFatFsBridgeLocked();

        Serial.printf("[storage] SD initialized: raw_sectors=%lu, dos_ready=%d, label='%s', fs='%s'\n",
                      static_cast<unsigned long>(sd_drive_.raw_sectors),
                      sd_drive_.info.ready ? 1 : 0,
                      sd_drive_.info.volume_label,
                      sd_drive_.info.filesystem_type);

        unlock();
        return true;
    }

    Serial.printf("[storage] SD card init failed (status=%d), checking internal flash fallback...\n",
                  static_cast<int>(st));

    flash_part_ = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "dosflash");
    if (flash_part_ != nullptr && flash_part_->size >= (64UL * 1024UL)) {
        flash_sectors_ = flash_part_->size / kFlashSectorSize;
        olnk_esp32_sd_block_ops_t bops {};
        bops.read_blocks = flashReadBlocks;
        bops.write_blocks = flashWriteBlocks;
        bops.is_present = flashIsPresent;
        bops.total_blocks = flash_sectors_;
        bops.ctx = this;

        if (olnk_esp32_sd_init_custom(&sd_drive_, &bops, &sd_opts) == OLNK_OK) {
            backend_ = StorageBackend::INTERNAL_FLASH;
            card_initialized_ = true;
            refreshDriveSetLocked();
            initFatFsBridgeLocked();

            if (!sd_drive_.info.ready) {
                Serial.println("[storage] Internal flash 'dosflash' is unformatted — formatting as FAT12...");
                String fmt_err;
                if (!formatInternalFlashLocked(DEFAULT_VOLUME_LABEL, fmt_err)) {
                    Serial.printf("[storage] Auto-format failed: %s\n", fmt_err.c_str());
                }
            }

            Serial.printf("[storage] Internal flash fallback ready: %lu KB (%lu sectors), dos_ready=%d, label='%s', fs='%s'\n",
                          static_cast<unsigned long>((flash_sectors_ * kFlashSectorSize) / 1024UL),
                          static_cast<unsigned long>(flash_sectors_),
                          sd_drive_.info.ready ? 1 : 0,
                          sd_drive_.info.volume_label,
                          sd_drive_.info.filesystem_type);

            unlock();
            return true;
        }
    }

    olnk_esp32_drive_set_init(&drive_set_);
    raw_ops_ = olnk_esp32_drive_set_ops(&drive_set_);
    unlock();
    return false;
}

bool StorageManager::lock(uint32_t timeout_ms) {
    if (mutex_ == nullptr) {
        return false;
    }
    return xSemaphoreTake(mutex_, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void StorageManager::unlock() {
    if (mutex_ != nullptr) {
        xSemaphoreGive(mutex_);
    }
}

void StorageManager::refreshDriveSetLocked() {
    olnk_esp32_drive_set_init(&drive_set_);
    if (card_initialized_) {
        uint8_t unit = static_cast<uint8_t>(drive_letter_ - 'A');
        olnk_esp32_drive_set_attach(&drive_set_, unit, &sd_drive_);
    }
    raw_ops_ = olnk_esp32_drive_set_ops(&drive_set_);
}

void StorageManager::setReadOnly(bool read_only) {
    if (!lock(3000)) {
        return;
    }
    read_only_ = read_only;
    if (card_initialized_) {
        sd_drive_.opts.write_protected = read_only_;
    }
    unlock();
}

void StorageManager::setDriveLetter(char drive_letter) {
    if (!lock(3000)) {
        return;
    }
    drive_letter_ = SettingsStore::normalizeDriveLetter(drive_letter);
    refreshDriveSetLocked();
    unlock();
}

bool StorageManager::initFatFsBridgeLocked() {
    if (!card_initialized_) {
        return false;
    }
    if (backend_ == StorageBackend::SD_CARD && sd_drive_.card == nullptr) {
        return false;
    }
    if (backend_ == StorageBackend::INTERNAL_FLASH && flash_part_ == nullptr) {
        return false;
    }
    if (vfs_registered_) {
        return true;
    }

    BYTE pdrv = 0xFF;
    if (ff_diskio_get_drive(&pdrv) != ESP_OK || pdrv == 0xFF) {
        Serial.println("[storage] ERROR: No free FatFs pdrv slot");
        return false;
    }

    pdrv_ = pdrv;
    drv_str_[0] = static_cast<char>('0' + pdrv_);
    drv_str_[1] = ':';
    drv_str_[2] = '\0';

    if (backend_ == StorageBackend::SD_CARD) {
        ff_diskio_register_sdmmc(pdrv_, sd_drive_.card);
    } else {
        static const ff_diskio_impl_t kFlashDiskio = {
            flashDiskInit,
            flashDiskStatus,
            flashDiskRead,
            flashDiskWrite,
            flashDiskIoctl,
        };
        g_flash_diskio_owner = this;
        ff_diskio_register(pdrv_, &kFlashDiskio);
    }

    FATFS *fs = nullptr;
    esp_err_t err = ESP_FAIL;
#if defined(ESP_IDF_VERSION) && defined(ESP_IDF_VERSION_VAL) && \
    (ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 3, 0))
    esp_vfs_fat_conf_t vfs_cfg = {};
    vfs_cfg.base_path = kVfsBasePath;
    vfs_cfg.fat_drive = drv_str_;
    vfs_cfg.max_files = kMaxOpenFiles;
    err = esp_vfs_fat_register_cfg(&vfs_cfg, &fs);
#else
    err = esp_vfs_fat_register(kVfsBasePath, drv_str_, kMaxOpenFiles, &fs);
#endif

    if (err != ESP_OK || fs == nullptr) {
        Serial.printf("[storage] ERROR: esp_vfs_fat_register failed (0x%x)\n", err);
        ff_diskio_unregister(pdrv_);
        pdrv_ = 0xFF;
        return false;
    }

    fatfs_ptr_ = fs;
    vfs_registered_ = true;
    fatfs_mounted_ = false;
    fatfs_dirty_ = true;
    return true;
}

void StorageManager::deinitFatFsBridgeLocked() {
    if (!vfs_registered_) {
        return;
    }
    unmountFatFsLocked();
    esp_vfs_fat_unregister_path(kVfsBasePath);
    if (pdrv_ != 0xFF) {
        ff_diskio_unregister(pdrv_);
        pdrv_ = 0xFF;
    }
    fatfs_ptr_ = nullptr;
    vfs_registered_ = false;
    fatfs_dirty_ = false;
}

bool StorageManager::ensureFatFsMountedLocked() {
    if (!card_initialized_) {
        return false;
    }
    if (!vfs_registered_ && !initFatFsBridgeLocked()) {
        return false;
    }
    if (fatfs_mounted_ && !fatfs_dirty_) {
        return true;
    }

    if (fatfs_mounted_) {
        f_mount(nullptr, drv_str_, 0);
        fatfs_mounted_ = false;
    }

    FRESULT res = f_mount(static_cast<FATFS *>(fatfs_ptr_), drv_str_, 1);
    if (res != FR_OK) {
        Serial.printf("[storage] FatFs mount failed (FR=%d)\n", static_cast<int>(res));
        return false;
    }

    fatfs_mounted_ = true;
    fatfs_dirty_ = false;
    return true;
}

void StorageManager::unmountFatFsLocked() {
    if (vfs_registered_ && fatfs_mounted_) {
        f_mount(nullptr, drv_str_, 0);
        fatfs_mounted_ = false;
    }
}

void StorageManager::notifyDosMediaChangedLocked() {
    if (card_initialized_) {
        olnk_esp32_sd_notify_media_changed(&sd_drive_);
        // Also refresh OpenLNK cached drive info/VBR
        olnk_drive_info_t info {};
        if (raw_ops_.get_drive_info != nullptr) {
            uint8_t unit = static_cast<uint8_t>(drive_letter_ - 'A');
            raw_ops_.get_drive_info(unit, &info, raw_ops_.user_data);
        }
    }
}

bool StorageManager::isDosReady() {
    if (!lock(1000)) {
        return false;
    }
    bool ready = card_initialized_ && sd_drive_.info.ready;
    unlock();
    return ready;
}

StorageStats StorageManager::getStats() {
    StorageStats stats;
    stats.backend = backend_;
    stats.drive_letter = drive_letter_;
    stats.read_only = read_only_;

    if (!lock(2000)) {
        return stats;
    }

    stats.card_present = card_initialized_;
    if (!card_initialized_) {
        stats.health = SdHealth::NO_CARD;
        unlock();
        return stats;
    }

    stats.card_bytes = static_cast<uint64_t>(sd_drive_.raw_sectors) * 512ULL;
    stats.fat16_ready = sd_drive_.info.ready;
    stats.health = sd_drive_.info.ready ? SdHealth::READY : SdHealth::NOT_FAT16;

    if (sd_drive_.info.ready) {
        stats.volume_total_bytes = static_cast<uint64_t>(sd_drive_.volume_sectors) * 512ULL;
        stats.filesystem_type = String(sd_drive_.info.filesystem_type);
        stats.filesystem_type.trim();
        stats.volume_label = String(sd_drive_.info.volume_label);
        stats.volume_label.trim();
    }

    if (!web_io_active_ && ensureFatFsMountedLocked()) {
        FATFS *fs = nullptr;
        DWORD free_clusters = 0;
        if (f_getfree(drv_str_, &free_clusters, &fs) == FR_OK && fs != nullptr) {
            uint64_t total_clusters = static_cast<uint64_t>(fs->n_fatent - 2);
            uint64_t cluster_bytes = static_cast<uint64_t>(fs->csize) * 512ULL;
            stats.volume_total_bytes = total_clusters * cluster_bytes;
            stats.volume_free_bytes = static_cast<uint64_t>(free_clusters) * cluster_bytes;
        }
#if FF_USE_LABEL
        char lbl[24] = {0};
        DWORD vsn = 0;
        if (f_getlabel(drv_str_, lbl, &vsn) == FR_OK && lbl[0] != '\0') {
            stats.volume_label = String(lbl);
            stats.volume_label.trim();
        }
#endif
    }

    unlock();
    return stats;
}

bool StorageManager::sanitizeRelPath(const String &input, String &out) {
    String p = input;
    p.replace("\\", "/");
    p.trim();
    if (p.length() == 0) {
        out = "/";
        return true;
    }
    if (!p.startsWith("/")) {
        p = "/" + p;
    }
    // Reject path traversal
    if (p.indexOf("..") >= 0) {
        return false;
    }
    // Collapse duplicate slashes
    while (p.indexOf("//") >= 0) {
        p.replace("//", "/");
    }
    // Strip trailing slash except root
    while (p.length() > 1 && p.endsWith("/")) {
        p.remove(p.length() - 1);
    }
    out = p;
    return true;
}

String StorageManager::normalizeDosName(const String &raw_name) {
    // Strip any path prefix just in case
    int slash = raw_name.lastIndexOf('/');
    int bslash = raw_name.lastIndexOf('\\');
    int cut = max(slash, bslash);
    String name = (cut >= 0) ? raw_name.substring(cut + 1) : raw_name;
    name.trim();

    int dot = name.lastIndexOf('.');
    String base_raw = (dot > 0) ? name.substring(0, dot) : name;
    String ext_raw = (dot > 0) ? name.substring(dot + 1) : "";

    String base;
    for (size_t i = 0; i < base_raw.length() && base.length() < 8; ++i) {
        char c = static_cast<char>(toupper(static_cast<unsigned char>(base_raw[i])));
        if (isValidDosChar(c)) {
            base += c;
        }
    }
    if (base.length() == 0) {
        base = "FILE";
    }

    String ext;
    for (size_t i = 0; i < ext_raw.length() && ext.length() < 3; ++i) {
        char c = static_cast<char>(toupper(static_cast<unsigned char>(ext_raw[i])));
        if (isValidDosChar(c)) {
            ext += c;
        }
    }

    return ext.length() > 0 ? (base + "." + ext) : base;
}

bool StorageManager::listDirectory(const String &rel_path, std::vector<FileEntry> &out, String &err) {
    out.clear();
    String clean;
    if (!sanitizeRelPath(rel_path, clean)) {
        err = "Invalid path";
        return false;
    }
    if (!lock(3000)) {
        err = "SD card busy";
        return false;
    }
    if (!ensureFatFsMountedLocked()) {
        err = "SD card not mounted (FAT16 required)";
        unlock();
        return false;
    }

    String full = String(kVfsBasePath) + clean;
    DIR *dir = opendir(full.c_str());
    if (dir == nullptr) {
        err = "Failed to open directory";
        unlock();
        return false;
    }

    struct dirent *ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        String child_path = (clean == "/") ? (String(kVfsBasePath) + "/" + ent->d_name)
                                           : (full + "/" + ent->d_name);
        struct stat st {};
        FileEntry fe;
        fe.name = String(ent->d_name);
        fe.is_dir = (ent->d_type == DT_DIR);
        fe.size = 0;
        if (stat(child_path.c_str(), &st) == 0) {
            fe.is_dir = S_ISDIR(st.st_mode);
            if (!fe.is_dir && st.st_size > 0) {
                fe.size = static_cast<uint64_t>(st.st_size);
            }
        }
        out.push_back(fe);
    }
    closedir(dir);

    unlock();
    return true;
}

bool StorageManager::deletePath(const String &rel_path, String &err) {
    String clean;
    if (!sanitizeRelPath(rel_path, clean) || clean == "/") {
        err = "Invalid path";
        return false;
    }
    if (!lock(5000)) {
        err = "SD card busy";
        return false;
    }
    if (!ensureFatFsMountedLocked()) {
        err = "SD card not ready";
        unlock();
        return false;
    }

    String full = String(kVfsBasePath) + clean;
    bool ok = removeRecursive(full);
    if (!ok) {
        err = "Delete failed";
    }

    // Flush FatFs completely and inform DOS
    unmountFatFsLocked();
    notifyDosMediaChangedLocked();

    unlock();
    return ok;
}

bool StorageManager::movePath(const String &src_rel, const String &dst_rel, String &err) {
    String clean_src;
    String clean_dst;
    if (!sanitizeRelPath(src_rel, clean_src) || clean_src == "/" ||
        !sanitizeRelPath(dst_rel, clean_dst) || clean_dst == "/") {
        err = "Invalid path";
        return false;
    }

    int last_slash = clean_dst.lastIndexOf('/');
    String dst_parent = (last_slash > 0) ? clean_dst.substring(0, last_slash) : "/";
    String norm_name = normalizeDosName(clean_dst.substring(last_slash + 1));
    clean_dst = (dst_parent == "/") ? ("/" + norm_name) : (dst_parent + "/" + norm_name);

    if (clean_src == clean_dst) {
        return true;
    }
    if (clean_dst.startsWith(clean_src + "/")) {
        err = "Cannot move folder into itself";
        return false;
    }

    if (!lock(5000)) {
        err = "SD card busy";
        return false;
    }
    if (!ensureFatFsMountedLocked()) {
        err = "Storage not ready";
        unlock();
        return false;
    }

    String full_src = String(kVfsBasePath) + clean_src;
    String full_dst = String(kVfsBasePath) + clean_dst;

    struct stat st {};
    if (stat(full_src.c_str(), &st) != 0) {
        err = "Source not found";
        unlock();
        return false;
    }
    if (stat(full_dst.c_str(), &st) == 0) {
        err = "Target already exists";
        unlock();
        return false;
    }

    bool ok = (rename(full_src.c_str(), full_dst.c_str()) == 0);
    if (!ok) {
        err = "Move failed";
    }

    unmountFatFsLocked();
    notifyDosMediaChangedLocked();

    unlock();
    return ok;
}

bool StorageManager::createDirectory(const String &rel_path, String &err) {
    String clean;
    if (!sanitizeRelPath(rel_path, clean) || clean == "/") {
        err = "Invalid folder name";
        return false;
    }

    int last_slash = clean.lastIndexOf('/');
    String parent = (last_slash > 0) ? clean.substring(0, last_slash) : "/";
    String name = normalizeDosName(clean.substring(last_slash + 1));

    if (!lock(5000)) {
        err = "SD card busy";
        return false;
    }
    if (!ensureFatFsMountedLocked()) {
        err = "SD card not ready";
        unlock();
        return false;
    }

    String norm_parent;
    if (!ensureDirChainLocked(parent, norm_parent, err)) {
        unmountFatFsLocked();
        unlock();
        return false;
    }

    String normalized = (norm_parent == "/") ? ("/" + name) : (norm_parent + "/" + name);
    String full = String(kVfsBasePath) + normalized;
    bool ok = (mkdir(full.c_str(), 0755) == 0);
    if (!ok) {
        err = (errno == EEXIST) ? "Folder already exists" : "Failed to create folder";
    }

    unmountFatFsLocked();
    notifyDosMediaChangedLocked();

    unlock();
    return ok;
}

bool StorageManager::updateVbrLabelLocked(const char padded_label[11]) {
    if (!card_initialized_ || !sd_drive_.info.ready) {
        return false;
    }
    uint8_t sec[512];
    if (backend_ == StorageBackend::SD_CARD) {
        if (sd_drive_.card == nullptr ||
            sdmmc_read_sectors(sd_drive_.card, sec, sd_drive_.partition_lba, 1) != ESP_OK) {
            return false;
        }
        if (sec[38] == 0x29U) {
            memcpy(&sec[43], padded_label, 11);
            if (sdmmc_write_sectors(sd_drive_.card, sec, sd_drive_.partition_lba, 1) != ESP_OK) {
                return false;
            }
        }
    } else if (backend_ == StorageBackend::INTERNAL_FLASH) {
        if (!flashReadBlocks(sec, sd_drive_.partition_lba, 1, this)) {
            return false;
        }
        if (sec[38] == 0x29U) {
            memcpy(&sec[43], padded_label, 11);
            if (!flashWriteBlocks(sec, sd_drive_.partition_lba, 1, this)) {
                return false;
            }
        }
    } else {
        return false;
    }
    memcpy(sd_drive_.info.volume_label, padded_label, 11);
    sd_drive_.info.volume_label[11] = '\0';
    return true;
}

bool StorageManager::setVolumeLabel(const char *label, String &err) {
    char clean[12] = {0};
    SettingsStore::sanitizeVolumeLabel(label, clean);

    if (!lock(5000)) {
        err = "SD card busy";
        return false;
    }
    if (!card_initialized_) {
        err = "No SD card inserted";
        unlock();
        return false;
    }

    bool ok = true;
    if (ensureFatFsMountedLocked()) {
#if FF_USE_LABEL
        char arg[20] = {0};
        snprintf(arg, sizeof(arg), "%s%s", drv_str_, clean);
        FRESULT res = f_setlabel(arg);
        if (res != FR_OK) {
            Serial.printf("[storage] f_setlabel('%s') failed: FR=%d\n", arg, static_cast<int>(res));
            ok = false;
            err = "FatFs label update failed";
        }
#endif
        unmountFatFsLocked();
    }

    // Pad label with spaces to 11 chars for FAT16 VBR BPB
    char padded[11];
    memset(padded, ' ', sizeof(padded));
    size_t len = strlen(clean);
    if (len > 11) {
        len = 11;
    }
    memcpy(padded, clean, len);

    if (sd_drive_.info.ready) {
        updateVbrLabelLocked(padded);
    }

    notifyDosMediaChangedLocked();
    unlock();
    return ok;
}

bool StorageManager::formatInternalFlashLocked(const char *label, String &err) {
    if (flash_part_ == nullptr || flash_sectors_ == 0) {
        err = "Internal flash partition not available";
        return false;
    }

    web_io_active_ = true;
    unmountFatFsLocked();

    if (!vfs_registered_ && !initFatFsBridgeLocked()) {
        web_io_active_ = false;
        err = "Failed to initialize FatFs bridge";
        return false;
    }

    uint8_t *work = static_cast<uint8_t *>(malloc(4096));
    if (work == nullptr) {
        web_io_active_ = false;
        err = "Out of memory during format";
        return false;
    }

    MKFS_PARM opt = {};
    opt.fmt = FM_FAT | FM_SFD;  // Super-floppy FAT12 for ~832 KB internal flash
    opt.n_fat = 2;
    opt.align = 0;
    opt.n_root = 128;
    opt.au_size = 512;

    FRESULT res = f_mkfs(drv_str_, &opt, work, 4096);
    free(work);

    if (res != FR_OK) {
        web_io_active_ = false;
        err = String("f_mkfs failed (FR=") + String(static_cast<int>(res)) + ")";
        return false;
    }

    sd_drive_.info.ready = false;
    notifyDosMediaChangedLocked();

    char clean_lbl[12] = {0};
    SettingsStore::sanitizeVolumeLabel(label, clean_lbl);
    if (clean_lbl[0] != '\0') {
        if (ensureFatFsMountedLocked()) {
#if FF_USE_LABEL
            char arg[20] = {0};
            snprintf(arg, sizeof(arg), "%s%s", drv_str_, clean_lbl);
            f_setlabel(arg);
#endif
            unmountFatFsLocked();
        }
        char padded[11];
        memset(padded, ' ', sizeof(padded));
        memcpy(padded, clean_lbl, strlen(clean_lbl));
        updateVbrLabelLocked(padded);
        notifyDosMediaChangedLocked();
    }

    web_io_active_ = false;
    return true;
}

bool StorageManager::formatAsFat16(const char *label, String &err, uint32_t size_mb) {
    if (!lock(10000)) {
        err = "SD card busy";
        return false;
    }
    if (!card_initialized_) {
        err = "No storage device detected";
        unlock();
        return false;
    }
    if (backend_ == StorageBackend::INTERNAL_FLASH) {
        bool ok = formatInternalFlashLocked(label, err);
        unlock();
        return ok;
    }
    if (sd_drive_.card == nullptr) {
        err = "No SD card detected";
        unlock();
        return false;
    }
    if (sd_drive_.raw_sectors <= (kFat16PartitionStartLba + 4096UL)) {
        err = "SD card too small";
        unlock();
        return false;
    }

    web_io_active_ = true;
    unmountFatFsLocked();

    // 1. Write a clean MBR with a single FAT16 primary partition (<= 2 GiB)
    uint32_t avail = sd_drive_.raw_sectors - kFat16PartitionStartLba;
    uint32_t max_part_sectors = (avail > kFat16MaxPartitionSectors) ? kFat16MaxPartitionSectors : avail;
    uint32_t part_sectors = max_part_sectors;
    if (size_mb > 0U) {
        uint32_t clamped_mb = (size_mb < 16U) ? 16U : ((size_mb > 2046U) ? 2046U : size_mb);
        uint32_t req_sectors = clamped_mb * 2048UL;
        if (req_sectors < part_sectors) {
            part_sectors = req_sectors;
        }
    }

    uint8_t mbr[512];
    memset(mbr, 0, sizeof(mbr));
    // Partition entry 0 at offset 0x1BE
    uint8_t *pe = &mbr[0x1BE];
    pe[0] = 0x00;  // Not bootable
    pe[1] = 0xFE;  // CHS start (LBA-based)
    pe[2] = 0xFF;
    pe[3] = 0xFF;
    pe[4] = (part_sectors <= 65535UL) ? 0x04U : 0x06U;  // FAT16 (<= 32 MB) or FAT16B (> 32 MB, <= 2 GB)
    pe[5] = 0xFE;  // CHS end
    pe[6] = 0xFF;
    pe[7] = 0xFF;
    writeU32Le(&pe[8], kFat16PartitionStartLba);
    writeU32Le(&pe[12], part_sectors);
    mbr[510] = 0x55;
    mbr[511] = 0xAA;

    if (sdmmc_write_sectors(sd_drive_.card, mbr, 0, 1) != ESP_OK) {
        web_io_active_ = false;
        err = "Failed to write MBR";
        unlock();
        return false;
    }

    // Zero the first 64 sectors of the new partition so old VBR/FAT signatures don't confuse parsers
    uint8_t zero[512];
    memset(zero, 0, sizeof(zero));
    for (uint32_t i = 0; i < 64; ++i) {
        sdmmc_write_sectors(sd_drive_.card, zero, kFat16PartitionStartLba + i, 1);
    }

    // 2. Format partition with FatFs as FAT16 inside the <=2 GiB partition window
    if (!vfs_registered_ && !initFatFsBridgeLocked()) {
        web_io_active_ = false;
        err = "Failed to initialize FatFs bridge";
        unlock();
        return false;
    }

    uint8_t *work = static_cast<uint8_t *>(malloc(4096));
    if (work == nullptr) {
        web_io_active_ = false;
        err = "Out of memory during format";
        unlock();
        return false;
    }

    static const ff_diskio_impl_t kSdPartDiskio = {
        sdPartDiskInit,
        sdPartDiskStatus,
        sdPartDiskRead,
        sdPartDiskWrite,
        sdPartDiskIoctl,
    };
    g_sd_part_card = sd_drive_.card;
    g_sd_part_start_lba = kFat16PartitionStartLba;
    g_sd_part_sectors = part_sectors;
    ff_diskio_register(pdrv_, &kSdPartDiskio);

    // Use largest valid FAT16 cluster size (>= 4200 clusters) to keep the FAT small for fast DOS DIR
    uint32_t au_size = 32768U;
    while (au_size > 512U && (part_sectors / (au_size / 512U)) < 4200U) {
        au_size /= 2U;
    }

    MKFS_PARM opt = {};
    opt.fmt = FM_FAT | FM_SFD;  // Format the partition window directly without touching LBA 0 MBR
    opt.n_fat = 2;
    opt.align = 0;
    opt.n_root = 512;
    opt.au_size = au_size;

    FRESULT res = f_mkfs(drv_str_, &opt, work, 4096);

    // Always restore normal SDMMC diskio driver on pdrv_ before returning
    ff_diskio_register_sdmmc(pdrv_, sd_drive_.card);
    g_sd_part_card = nullptr;
    g_sd_part_start_lba = 0;
    g_sd_part_sectors = 0;
    free(work);

    if (res != FR_OK) {
        Serial.printf("[storage] f_mkfs failed: FR=%d\n", static_cast<int>(res));
        web_io_active_ = false;
        err = String("f_mkfs failed (FR=") + String(static_cast<int>(res)) + ")";
        unlock();
        return false;
    }

    // FM_SFD writes BPB_HiddSec = 0; patch it to the partition start LBA for MS-DOS compatibility
    uint8_t vbr[512];
    if (sdmmc_read_sectors(sd_drive_.card, vbr, kFat16PartitionStartLba, 1) == ESP_OK) {
        writeU32Le(&vbr[28], kFat16PartitionStartLba);
        if (sdmmc_write_sectors(sd_drive_.card, vbr, kFat16PartitionStartLba, 1) != ESP_OK) {
            Serial.println("[storage] WARN: Failed to write patched BPB_HiddSec in VBR");
        }
    } else {
        Serial.println("[storage] WARN: Failed to read VBR to patch BPB_HiddSec");
    }

    // 3. Re-parse partition & VBR in OpenLNK SD HAL
    sd_drive_.info.ready = false;
    notifyDosMediaChangedLocked();

    // 4. Apply volume label if provided
    char clean_lbl[12] = {0};
    SettingsStore::sanitizeVolumeLabel(label, clean_lbl);
    if (clean_lbl[0] != '\0') {
        if (ensureFatFsMountedLocked()) {
#if FF_USE_LABEL
            char arg[20] = {0};
            snprintf(arg, sizeof(arg), "%s%s", drv_str_, clean_lbl);
            f_setlabel(arg);
#endif
            unmountFatFsLocked();
        }
        char padded[11];
        memset(padded, ' ', sizeof(padded));
        memcpy(padded, clean_lbl, strlen(clean_lbl));
        updateVbrLabelLocked(padded);
        notifyDosMediaChangedLocked();
    }

    web_io_active_ = false;
    Serial.printf("[storage] Formatted FAT16 partition (%lu sectors, au=%lu B, label='%s')\n",
                  static_cast<unsigned long>(part_sectors),
                  static_cast<unsigned long>(au_size),
                  clean_lbl);
    unlock();
    return true;
}

bool StorageManager::beginDownload(const String &rel_path, FILE **out_fp, uint64_t *out_size, String &err) {
    *out_fp = nullptr;
    *out_size = 0;

    String clean;
    if (!sanitizeRelPath(rel_path, clean) || clean == "/") {
        err = "Invalid file path";
        return false;
    }
    if (!lock(5000)) {
        err = "SD card busy";
        return false;
    }
    if (!ensureFatFsMountedLocked()) {
        err = "SD card not ready";
        unlock();
        return false;
    }

    String full = String(kVfsBasePath) + clean;
    struct stat st {};
    if (stat(full.c_str(), &st) != 0 || S_ISDIR(st.st_mode)) {
        err = "File not found";
        unlock();
        return false;
    }

    FILE *fp = fopen(full.c_str(), "rb");
    if (fp == nullptr) {
        err = "Failed to open file";
        unlock();
        return false;
    }

    web_io_active_ = true;
    *out_fp = fp;
    *out_size = (st.st_size > 0) ? static_cast<uint64_t>(st.st_size) : 0ULL;
    // Mutex stays held until endDownload() to prevent DOS writing during read
    return true;
}

void StorageManager::endDownload(FILE *fp) {
    if (fp != nullptr) {
        fclose(fp);
    }
    web_io_active_ = false;
    unlock();
}

bool StorageManager::ensureDirChainLocked(const String &clean_dir, String &normalized_dir, String &err) {
    if (clean_dir == "/") {
        normalized_dir = "/";
        return true;
    }

    normalized_dir = "";
    int start = 1;
    while (start < static_cast<int>(clean_dir.length())) {
        int slash = clean_dir.indexOf('/', start);
        String seg = (slash >= 0) ? clean_dir.substring(start, slash) : clean_dir.substring(start);
        start = (slash >= 0) ? (slash + 1) : static_cast<int>(clean_dir.length());
        if (seg.length() == 0) {
            continue;
        }

        String norm_seg = normalizeDosName(seg);
        normalized_dir += "/" + norm_seg;
        String full = String(kVfsBasePath) + normalized_dir;

        struct stat st {};
        if (stat(full.c_str(), &st) == 0) {
            if (!S_ISDIR(st.st_mode)) {
                err = "Target path is not a directory";
                return false;
            }
        } else if (mkdir(full.c_str(), 0755) != 0 && errno != EEXIST) {
            err = "Failed to create folder";
            return false;
        }
    }

    if (normalized_dir.length() == 0) {
        normalized_dir = "/";
    }
    return true;
}

bool StorageManager::beginUpload(const String &dir_path, const String &raw_filename, String &final_name, String &err) {
    String clean_dir;
    if (!sanitizeRelPath(dir_path, clean_dir)) {
        err = "Invalid target directory";
        return false;
    }

    final_name = normalizeDosName(raw_filename);

    if (!lock(5000)) {
        err = "SD card busy";
        return false;
    }
    if (!ensureFatFsMountedLocked()) {
        err = "SD card not ready";
        unlock();
        return false;
    }

    String normalized_dir;
    if (!ensureDirChainLocked(clean_dir, normalized_dir, err)) {
        unlock();
        return false;
    }

    if (upload_fp_ != nullptr) {
        fclose(upload_fp_);
        upload_fp_ = nullptr;
    }

    upload_full_path_ = (normalized_dir == "/")
                            ? (String(kVfsBasePath) + "/" + final_name)
                            : (String(kVfsBasePath) + normalized_dir + "/" + final_name);

    upload_fp_ = fopen(upload_full_path_.c_str(), "wb");
    if (upload_fp_ == nullptr) {
        err = "Failed to create file";
        unlock();
        return false;
    }

    web_io_active_ = true;
    unlock();
    return true;
}

bool StorageManager::writeUploadChunk(const uint8_t *data, size_t len, String &err) {
    if (len == 0) {
        return true;
    }
    if (!lock(5000)) {
        err = "SD card busy";
        return false;
    }
    if (upload_fp_ == nullptr) {
        err = "No active upload";
        unlock();
        return false;
    }

    size_t written = fwrite(data, 1, len, upload_fp_);
    if (written != len) {
        err = "Write error (SD card full?)";
        unlock();
        return false;
    }

    unlock();
    return true;
}

bool StorageManager::endUpload(bool abort_upload, String &err) {
    if (!lock(5000)) {
        err = "SD card busy";
        return false;
    }

    bool ok = true;
    if (upload_fp_ != nullptr) {
        if (fflush(upload_fp_) != 0) {
            ok = false;
        }
        fclose(upload_fp_);
        upload_fp_ = nullptr;
    }

    if (abort_upload && upload_full_path_.length() > 0) {
        unlink(upload_full_path_.c_str());
    }
    upload_full_path_ = "";

    // Flush & unmount FatFs so DOS sees all sectors cleanly
    unmountFatFsLocked();
    web_io_active_ = false;
    notifyDosMediaChangedLocked();

    unlock();
    return ok;
}

/* =========================================================================
 * Mutex-Protected OpenLNK Storage Vtable
 * ========================================================================= */

olnk_storage_ops_t StorageManager::openlnkStorageOps() {
    olnk_storage_ops_t ops {};
    ops.drive_count = cbDriveCount;
    ops.get_drive_info = cbGetDriveInfo;
    ops.media_check = cbMediaCheck;
    ops.build_bpb = cbBuildBpb;
    ops.read_sectors = cbReadSectors;
    ops.write_sectors = cbWriteSectors;
    ops.set_media_id = cbSetMediaId;
    ops.user_data = this;
    return ops;
}

uint8_t StorageManager::cbDriveCount(void *ud) {
    auto *self = static_cast<StorageManager *>(ud);
    if (self == nullptr || !self->lock(kDosMutexTimeoutMs)) {
        return 0U;
    }
    uint8_t cnt = (self->raw_ops_.drive_count != nullptr)
                      ? self->raw_ops_.drive_count(self->raw_ops_.user_data)
                      : 0U;
    self->unlock();
    return cnt;
}

uint16_t StorageManager::cbGetDriveInfo(uint8_t unit, olnk_drive_info_t *out, void *ud) {
    auto *self = static_cast<StorageManager *>(ud);
    if (self == nullptr || self->web_io_active_) {
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    if (!self->lock(kDosMutexTimeoutMs)) {
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    uint16_t st = self->web_io_active_
                      ? OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY)
                      : self->raw_ops_.get_drive_info(unit, out, self->raw_ops_.user_data);
    self->unlock();
    return st;
}

uint16_t StorageManager::cbMediaCheck(
    uint8_t unit,
    uint8_t md,
    uint8_t *ms,
    olnk_drive_info_t *info,
    void *ud
) {
    auto *self = static_cast<StorageManager *>(ud);
    if (self == nullptr || self->web_io_active_) {
        if (ms != nullptr) {
            *ms = static_cast<uint8_t>(OLNK_MEDIA_UNSURE);
        }
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    if (!self->lock(kDosMutexTimeoutMs)) {
        if (ms != nullptr) {
            *ms = static_cast<uint8_t>(OLNK_MEDIA_UNSURE);
        }
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    uint16_t st = self->web_io_active_
                      ? OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY)
                      : self->raw_ops_.media_check(unit, md, ms, info, self->raw_ops_.user_data);
    self->unlock();
    return st;
}

uint16_t StorageManager::cbBuildBpb(uint8_t unit, uint8_t md, olnk_dos_bpb_t *bpb, void *ud) {
    auto *self = static_cast<StorageManager *>(ud);
    if (self == nullptr || self->web_io_active_) {
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    if (!self->lock(kDosMutexTimeoutMs)) {
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    uint16_t st = self->web_io_active_
                      ? OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY)
                      : self->raw_ops_.build_bpb(unit, md, bpb, self->raw_ops_.user_data);
    self->unlock();
    return st;
}

uint16_t StorageManager::cbReadSectors(
    uint8_t unit,
    uint32_t lba,
    uint16_t cnt,
    uint8_t *buf,
    uint16_t *xfer,
    void *ud
) {
    auto *self = static_cast<StorageManager *>(ud);
    if (self == nullptr || self->web_io_active_) {
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    if (!self->lock(kDosMutexTimeoutMs)) {
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    uint16_t st = self->web_io_active_
                      ? OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY)
                      : self->raw_ops_.read_sectors(unit, lba, cnt, buf, xfer, self->raw_ops_.user_data);
    self->unlock();
    return st;
}

uint16_t StorageManager::cbWriteSectors(
    uint8_t unit,
    uint32_t lba,
    uint16_t cnt,
    const uint8_t *buf,
    uint16_t *xfer,
    bool ver,
    void *ud
) {
    auto *self = static_cast<StorageManager *>(ud);
    if (self == nullptr || self->web_io_active_) {
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    if (!self->lock(kDosMutexTimeoutMs)) {
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    if (self->web_io_active_) {
        self->unlock();
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }

    // Invalidate FatFs cache before raw DOS write so Web UI always remounts fresh state
    self->unmountFatFsLocked();
    self->fatfs_dirty_ = true;

    uint16_t st = self->raw_ops_.write_sectors(unit, lba, cnt, buf, xfer, ver, self->raw_ops_.user_data);
    self->unlock();
    return st;
}

uint16_t StorageManager::cbSetMediaId(
    uint8_t unit,
    const olnk_generic_ioctl_mid_t *mid,
    void *ud
) {
    auto *self = static_cast<StorageManager *>(ud);
    if (self == nullptr || self->web_io_active_) {
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    if (!self->lock(kDosMutexTimeoutMs)) {
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }
    if (self->web_io_active_) {
        self->unlock();
        return OLNK_DOS_MAKE_ERROR(OLNK_DOS_ERR_DRIVE_NOT_READY);
    }

    self->unmountFatFsLocked();
    self->fatfs_dirty_ = true;

    uint16_t st = self->raw_ops_.set_media_id(unit, mid, self->raw_ops_.user_data);
    self->unlock();
    return st;
}

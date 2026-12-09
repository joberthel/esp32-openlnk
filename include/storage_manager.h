#pragma once

#include <Arduino.h>
#include <esp_partition.h>
#include <openlnk_esp32.h>
#include <stdint.h>
#include <vector>

enum class StorageBackend {
    NONE,
    SD_CARD,
    INTERNAL_FLASH,
};

enum class SdHealth {
    NO_CARD,
    NOT_FAT16,
    READY,
};

struct FileEntry {
    String name;
    bool is_dir;
    uint64_t size;
};

struct StorageStats {
    StorageBackend backend = StorageBackend::NONE;
    SdHealth health = SdHealth::NO_CARD;
    bool card_present = false;
    bool fat16_ready = false;
    bool read_only = false;
    uint64_t card_bytes = 0;
    uint64_t volume_total_bytes = 0;
    uint64_t volume_free_bytes = 0;
    String volume_label;
    String filesystem_type;
    char drive_letter = 'C';
};

class StorageManager {
public:
    bool begin(char drive_letter, bool read_only);
    bool reinitCard(char drive_letter, bool read_only);

    void setReadOnly(bool read_only);
    void setDriveLetter(char drive_letter);

    // Returns mutex-protected storage vtable for olnk_esp32_server_init()
    olnk_storage_ops_t openlnkStorageOps();

    // Status & metadata
    StorageStats getStats();
    bool isCardPresent() const { return card_initialized_; }
    bool isDosReady();

    // Web File Manager operations (paths relative to root, e.g. "/" or "/GAMES")
    bool listDirectory(const String &rel_path, std::vector<FileEntry> &out, String &err);
    bool deletePath(const String &rel_path, String &err);
    bool movePath(const String &src_rel, const String &dst_rel, String &err);
    bool createDirectory(const String &rel_path, String &err);
    bool setVolumeLabel(const char *label, String &err);
    bool formatAsFat16(const char *label, String &err, uint32_t size_mb = 0);

    // Streaming file download (caller must finish with endDownload)
    bool beginDownload(const String &rel_path, FILE **out_fp, uint64_t *out_size, String &err);
    void endDownload(FILE *fp);

    // Streaming file upload (caller must finish with endUpload)
    bool beginUpload(const String &dir_path, const String &raw_filename, String &final_name, String &err);
    bool writeUploadChunk(const uint8_t *data, size_t len, String &err);
    bool endUpload(bool abort_upload, String &err);

    // Normalize arbitrary filename into a clean 8.3 DOS name
    static String normalizeDosName(const String &raw_name);
    static bool sanitizeRelPath(const String &input, String &out);

    // Internal Flash block I/O callbacks for OpenLNK & FatFs
    static bool flashReadBlocks(uint8_t *dst, uint32_t start_block, uint32_t block_count, void *ctx);
    static bool flashWriteBlocks(const uint8_t *src, uint32_t start_block, uint32_t block_count, void *ctx);
    static bool flashIsPresent(void *ctx);

private:
    bool lock(uint32_t timeout_ms = 5000);
    void unlock();

    bool initFatFsBridgeLocked();
    void deinitFatFsBridgeLocked();
    bool ensureFatFsMountedLocked();
    void unmountFatFsLocked();
    bool ensureDirChainLocked(const String &clean_dir, String &normalized_dir, String &err);
    void notifyDosMediaChangedLocked();
    void refreshDriveSetLocked();
    bool updateVbrLabelLocked(const char padded_label[11]);
    bool formatInternalFlashLocked(const char *label, String &err);

    // Static C callbacks for olnk_storage_ops_t wrapper
    static uint8_t cbDriveCount(void *ud);
    static uint16_t cbGetDriveInfo(uint8_t unit, olnk_drive_info_t *out, void *ud);
    static uint16_t cbMediaCheck(uint8_t unit, uint8_t md, uint8_t *ms, olnk_drive_info_t *info, void *ud);
    static uint16_t cbBuildBpb(uint8_t unit, uint8_t md, olnk_dos_bpb_t *bpb, void *ud);
    static uint16_t cbReadSectors(uint8_t unit, uint32_t lba, uint16_t cnt, uint8_t *buf, uint16_t *xfer, void *ud);
    static uint16_t cbWriteSectors(uint8_t unit, uint32_t lba, uint16_t cnt, const uint8_t *buf, uint16_t *xfer, bool ver, void *ud);
    static uint16_t cbSetMediaId(uint8_t unit, const olnk_generic_ioctl_mid_t *mid, void *ud);

    olnk_esp32_sd_drive_t sd_drive_{};
    olnk_esp32_drive_set_t drive_set_{};
    olnk_storage_ops_t raw_ops_{};

    StorageBackend backend_ = StorageBackend::NONE;
    const esp_partition_t *flash_part_ = nullptr;
    uint32_t flash_sectors_ = 0;

    StaticSemaphore_t mutex_buf_{};
    SemaphoreHandle_t mutex_ = nullptr;

    bool card_initialized_ = false;
    bool vfs_registered_ = false;
    bool fatfs_mounted_ = false;
    bool fatfs_dirty_ = false;
    volatile bool web_io_active_ = false;

    uint8_t pdrv_ = 0xFF;
    char drv_str_[4] = "0:";
    void *fatfs_ptr_ = nullptr;

    char drive_letter_ = 'C';
    bool read_only_ = false;

    FILE *upload_fp_ = nullptr;
    String upload_full_path_;
};

/*
 * butterfi_config.c
 */

#include <zephyr/logging/log.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/fs/nvs.h>
#include <zephyr/storage/flash_map.h>
#include <pm_config.h>
#include "butterfi_config.h"

LOG_MODULE_REGISTER(butterfi_config, LOG_LEVEL_INF);

static struct nvs_fs fs;
static bool nvs_ready;   /* true once nvs_mount() has succeeded */

int butterfi_config_load(void)
{
    int ret;
    struct flash_pages_info info;
    const struct flash_area *fa;

    /* Mount NVS on the dedicated butterfi_storage partition (Partition
     * Manager), NOT the DTS storage_partition — the latter overlaps
     * settings_storage, where Sidewalk keeps its registration/time-sync key
     * store, and this NVS instance would corrupt it on mount. */
    ret = flash_area_open(PM_BUTTERFI_STORAGE_ID, &fa);
    if (ret < 0) {
        LOG_ERR("Open butterfi_storage failed: %d", ret);
        return ret;
    }
    fs.flash_device = flash_area_get_device(fa);
    fs.offset       = fa->fa_off;
    flash_area_close(fa);

    ret = flash_get_page_info_by_offs(fs.flash_device, fs.offset, &info);
    if (ret < 0) {
        LOG_ERR("Flash page info failed: %d", ret);
        return ret;
    }

    fs.sector_size  = info.size;
    fs.sector_count = 3U;

    ret = nvs_mount(&fs);
    if (ret < 0) {
        LOG_ERR("NVS mount failed: %d", ret);
        return ret;
    }
    nvs_ready = true;
    return 0;
}

void butterfi_config_clear(void)
{
    /* nvs_clear() erases the whole butterfi_storage partition, including
     * NVS_ID_MAINT_GEN — so a Sidewalk factory reset (the only caller) re-arms
     * the one-time settings_storage wipe on the next boot. That is intentional:
     * a factory reset should also drop any stale maintenance state. nvs_clear()
     * also leaves fs unmounted, so writes fail until reboot — the caller
     * (on_factory_reset) sys_reboot()s immediately, so that is fine today. */
    nvs_clear(&fs);
    nvs_ready = false;
    LOG_WRN("Config cleared");
}

int butterfi_config_get_maint_gen(uint32_t *gen)
{
    ssize_t len;

    if (gen == NULL) {
        return -EINVAL;
    }

    /* Fail closed: if NVS never mounted, an unmounted nvs_read returns
     * -EACCES, and reporting gen=0 here would run the (unrecordable)
     * maintenance wipe on every boot forever. Return the error instead so the
     * caller skips the wipe. */
    if (!nvs_ready) {
        return -EIO;
    }

    *gen = 0;
    len = nvs_read(&fs, NVS_ID_MAINT_GEN, gen, sizeof(*gen));
    if (len == -ENOENT) {
        *gen = 0;   /* never written yet — a legitimate 0 */
        return 0;
    }
    if (len != (ssize_t)sizeof(*gen)) {
        return (len < 0) ? (int)len : -EIO;
    }
    return 0;
}

int butterfi_config_set_maint_gen(uint32_t gen)
{
    int ret;

    if (!nvs_ready) {
        return -EIO;
    }

    ret = nvs_write(&fs, NVS_ID_MAINT_GEN, &gen, sizeof(gen));
    return (ret < 0) ? ret : 0;
}

int butterfi_config_save_pending_mfg(const uint8_t *data, size_t len)
{
    ssize_t ret;

    if (!nvs_ready) {
        return -EIO;
    }

    ret = nvs_write(&fs, NVS_ID_PENDING_MFG, data, len);
    return (ret < 0) ? (int)ret : 0;
}

ssize_t butterfi_config_read_pending_mfg(uint8_t *buf, size_t cap)
{
    if (!nvs_ready) {
        return -EIO;
    }

    /* nvs_read rejects (-EINVAL) any read longer than a sector minus two
     * 8-byte ATEs; nvs_write's limit is smaller still, so this cap loses
     * nothing. */
    cap = MIN(cap, fs.sector_size - 2 * 8U);
    return nvs_read(&fs, NVS_ID_PENDING_MFG, buf, cap);
}

int butterfi_config_clear_pending_mfg(void)
{
    if (!nvs_ready) {
        return -EIO;
    }

    return nvs_delete(&fs, NVS_ID_PENDING_MFG);
}

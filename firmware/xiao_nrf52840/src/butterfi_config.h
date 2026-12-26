/*
 * butterfi_config.h
 *
 * ButterFi's own small NVS store (the butterfi_storage partition): the
 * one-time-maintenance generation marker and a pending Sidewalk credential.
 */

#ifndef BUTTERFI_CONFIG_H
#define BUTTERFI_CONFIG_H

#include <zephyr/kernel.h>

/* NVS key IDs. 1-4 held the retired school_id / device_name / content_pkg /
 * provisioned settings (never used); don't reuse them, old boards may still
 * carry those records. */
#define NVS_ID_MAINT_GEN     5   /* u32: one-time-maintenance generation */
#define NVS_ID_PENDING_MFG   6   /* Sidewalk credential to copy into mfg_storage at next boot */

/**
 * Mount the ButterFi NVS store. Returns 0 on success.
 */
int butterfi_config_load(void);

/**
 * Erase all stored config (factory reset).
 */
void butterfi_config_clear(void);

/**
 * Read/write the one-time-maintenance generation marker. Used to run a
 * migration step (e.g. wiping a flash region) exactly once per firmware that
 * bumps the generation. Returns 0 on success. get sets *gen to 0 if unset.
 */
int butterfi_config_get_maint_gen(uint32_t *gen);
int butterfi_config_set_maint_gen(uint32_t gen);

/**
 * Pending Sidewalk credential. Sidewalk write-protects mfg_storage at start-up
 * until the next reset, so a credential sent over USB is parked here and
 * copied into mfg_storage early in the next boot. save returns 0 on success;
 * read returns the length, or -ENOENT if none is pending.
 */
int butterfi_config_save_pending_mfg(const uint8_t *data, size_t len);
ssize_t butterfi_config_read_pending_mfg(uint8_t *buf, size_t cap);
int butterfi_config_clear_pending_mfg(void);

#endif /* BUTTERFI_CONFIG_H */

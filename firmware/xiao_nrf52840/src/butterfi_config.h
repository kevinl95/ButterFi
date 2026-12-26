/*
 * butterfi_config.h
 *
 * ButterFi's own small NVS store (the butterfi_storage partition). Today it
 * holds only the one-time-maintenance generation marker.
 */

#ifndef BUTTERFI_CONFIG_H
#define BUTTERFI_CONFIG_H

#include <zephyr/kernel.h>

/* NVS key IDs. 1-4 held the retired school_id / device_name / content_pkg /
 * provisioned settings (never used); don't reuse them, old boards may still
 * carry those records. */
#define NVS_ID_MAINT_GEN     5   /* u32: one-time-maintenance generation */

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

#endif /* BUTTERFI_CONFIG_H */

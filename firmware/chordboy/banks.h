/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_BANKS_H
#define CHORDBOY_BANKS_H
#include "persistence.h"
#include "seq.h"
#define CB_FACTORY_COUNT 10u
#define CB_USER_BANK_COUNT 16u
#define CB_BANK_NAME_SIZE 17u
#define CB_SLOT_SIZE 176u
#define CB_ORIGIN_SIZE 36u
#define CB_STORE_ORIGIN 4u
#define CB_STORE_SLOT0 16u
#define CB_SLOT_ST_BASE 10u
/* Felucca's unchanged A/B algorithm, with an app-only address/count hook. */
#define CB_STORAGE_COUNT 27u /* + CBRT routing at slot index 16: 0xC0000 / 0xC1000 */
#define CB_SLOT_SECTOR(obj,copy) (0xA0000u+((obj)-CB_SLOT_ST_BASE)*8192u+(copy)*4096u)
typedef struct { char name[CB_BANK_NAME_SIZE]; uint32_t fingerprint; } cb_bank_origin_t;
typedef struct { cb_bank_t bank; char name[CB_BANK_NAME_SIZE]; uint8_t occupied; } cb_bank_slot_t;
typedef struct {
    cb_bank_t undo;
    cb_bank_origin_t origin, undo_origin;
    uint8_t has_undo;
} cb_bank_library_t;
extern const char cb_factory_names[CB_FACTORY_COUNT][CB_BANK_NAME_SIZE];
extern const uint8_t cb_factory_payload[CB_FACTORY_COUNT][CB_BANK_ENCODED_SIZE];
uint32_t cb_bank_fingerprint(const cb_bank_t *);
uint8_t cb_bank_modified(const cb_bank_library_t *, const cb_bank_t *);
cb_result_t cb_library_load(cb_bank_library_t *, cb_core_t *, const cb_bank_t *, const char *);
cb_result_t cb_library_undo(cb_bank_library_t *, cb_core_t *);
void cb_library_origin(cb_bank_library_t *, const cb_bank_t *, const char *);
void cb_user_bank_name(uint8_t, char *);
cb_result_t cb_slot_encode(const cb_bank_slot_t *, uint8_t *, uint32_t);
cb_result_t cb_slot_decode(cb_bank_slot_t *, const uint8_t *, uint32_t);
cb_result_t cb_slot_read(uint8_t, cb_bank_slot_t *);
cb_result_t cb_slot_write(uint8_t, const cb_bank_slot_t *);
cb_result_t cb_origin_encode(const cb_bank_origin_t *, uint8_t *, uint32_t);
cb_result_t cb_origin_decode(cb_bank_origin_t *, const uint8_t *, uint32_t);
cb_result_t cb_origin_read(cb_bank_origin_t *);
cb_result_t cb_origin_write(const cb_bank_origin_t *);
uint8_t cb_store_object_valid(uint8_t);
uint16_t cb_store_object_size(uint8_t);
#endif

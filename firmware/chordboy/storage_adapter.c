/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Calibration stays in OBJ_SETTINGS/CBC. ChordBoy never interprets Felucca
 * project data: tagged CBKB/CBS1 records occupy project pairs 0 and 1. */
#if !defined(CHORDBOY_HOST) && FELUCCA_FLASH
static uint32_t cb_store_platform_object(uint8_t object) {
    if(object>=CB_STORE_SLOT0) return CB_SLOT_ST_BASE+object-CB_STORE_SLOT0;
    if(object==CB_STORE_ORIGIN) return OBJ_PROJECT0+2;
    if(object==CB_STORE_SEQ) return OBJ_PROJECT0+3; /* former project3: 0x9D000 / 0x9E000 */
    if(object==CB_STORE_ROUTE) return CB_SLOT_ST_BASE+CB_USER_BANK_COUNT; /* 0xC0000 / 0xC1000 */
    if(object==CB_STORE_PATCH0 || object==CB_STORE_PATCH1) return OBJ_UPRESET0+object-CB_STORE_PATCH0;
    return OBJ_PROJECT0+object;
}
#endif
int cb_store_read(uint8_t object, void *p, uint32_t n)
{
#if !defined(CHORDBOY_HOST) && FELUCCA_FLASH
    if(!flash_ok || !cb_store_object_valid(object)) return -1;
    return st_load(cb_store_platform_object(object),p,n);
#else
    (void)object; (void)p; (void)n; return -1;
#endif
}
int cb_store_write(uint8_t object, const void *p, uint32_t n)
{
#if !defined(CHORDBOY_HOST) && FELUCCA_FLASH
    if(!flash_ok || !cb_store_object_valid(object)) return -1;
    {
        int rc; uint32_t f=irq_save();
        uint32_t allowed=(1u<<panel.btn[B_SAVE])|(1u<<panel.btn[B_GLO]);
        if (!cb_platform_quiet() || cb_platform_audio_revision()!=cb_audio_seen || cb_core.held || cb_physical_pads || cb_seq_player.playing || song.playing ||
            cb_qw!=cb_qr || cb_overflow || mi_w!=mi_r || midi_in_overflow ||
            usb.ota_req || usb.uboot_req || fm1_in.notes || fm1_in.notes_pressed ||
            (fm1_in.buttons & ~allowed) || (fm1_in.pressed & ~allowed)) {
            irq_restore(f); return -1;
        }
        cb_flash_busy=1;
        irq_restore(f);
        rc=st_save(cb_store_platform_object(object),p,n);
        f=irq_save(); cb_flash_busy=0; irq_restore(f);
        return rc;
    }
#else
    (void)object; (void)p; (void)n; return -1;
#endif
}

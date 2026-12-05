/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* ChordBoy object transfer on Felucca's bounded/checksummed SysEx framing.
 * No flash action in USB/ISR. A 10 s lease prevents autosave during a snapshot.
 * Protocol cmd 0x60, response 0x61. See docs/PERSISTENCE.md. */
static uint8_t cb_transfer[CB_PATCH_BANK_SIZE];
#ifndef CB_PATCH_BACKUP
#define CB_PATCH_BACKUP 0
#endif
static uint16_t cb_backup_size(uint8_t object)
{
#if !CB_PATCH_BACKUP
    if(object==CB_STORE_PATCH0 || object==CB_STORE_PATCH1) return 0;
#endif
    return cb_store_object_size(object);
}
static uint16_t cb_transfer_size, cb_transfer_pos;
static uint8_t cb_transfer_object, cb_transfer_write;
static uint32_t cb_transfer_crc, cb_transfer_ms;
static int ota_send_msg(uint32_t cmd, const uint8_t *body, uint32_t n);
static uint8_t cb_backup_command(uint8_t cmd, const uint8_t *p, uint32_t n)
{
    uint8_t reply[32]={CB_INVALID,0,0,0,0,0};
    uint32_t now=fm1_ms, count=0; uint16_t off=0;
    if(cmd!=0x60) return 0;
    if(n>=2) reply[1]=p[1];
    if(n<2 || !cb_backup_size(p[1])) goto done;
    if(cb_backup_busy && now-cb_transfer_ms>10000u) cb_backup_busy=0;
    if(p[0]==0 && n==4) {
        int length; off=cb_get16(p+2);
        if(!off) {
            if(p[1]==CB_STORE_BANK) {
                cb_bank_t current;uint32_t f=cb_platform_lock();current=cb_core.bank;cb_platform_unlock(f);
                length=cb_bank_serialize(&current,cb_transfer,sizeof cb_transfer)==CB_OK?(int)CB_BANK_ENCODED_SIZE:-1;
            } else if(p[1]==CB_STORE_ORIGIN) {
                cb_bank_origin_t origin;uint32_t f=cb_platform_lock();origin=cb_library.origin;cb_platform_unlock(f);
                length=cb_origin_encode(&origin,cb_transfer,sizeof cb_transfer)==CB_OK?(int)CB_ORIGIN_SIZE:-1;
            } else if(p[1]==CB_STORE_ROUTE) {
                cb_route_t route[CB_ROUTE_COUNT];uint32_t f=cb_platform_lock();memcpy(route,cb_settings.route,sizeof route);cb_platform_unlock(f);
                length=cb_route_encode(route,cb_transfer,sizeof cb_transfer)==CB_OK?(int)CB_ROUTE_SIZE:-1;
            } else if(p[1]==CB_STORE_SEQ) {
                uint32_t f=cb_platform_lock();memcpy(cb_seq_saving,cb_seqs,sizeof cb_seq_saving);cb_platform_unlock(f);
                length=cb_seq_store_encode(cb_seq_saving,cb_transfer,sizeof cb_transfer)==CB_OK?(int)CB_SEQ_STORE_SIZE:-1;
            } else if(p[1]>=CB_STORE_SLOT0) {
                cb_bank_slot_t slot={.occupied=0};cb_slot_read((uint8_t)(p[1]-CB_STORE_SLOT0),&slot);
                length=cb_slot_encode(&slot,cb_transfer,sizeof cb_transfer)==CB_OK?(int)CB_SLOT_SIZE:-1;
            } else length=cb_store_read(p[1],cb_transfer,sizeof cb_transfer);
            cb_transfer_size=length<0?0:(uint16_t)length;
            cb_transfer_object=p[1]; cb_transfer_write=0; cb_backup_busy=1;
        }
        if(!cb_backup_busy || cb_transfer_write || cb_transfer_object!=p[1] || off>cb_transfer_size) goto done;
        count=cb_transfer_size-off; if(count>24) count=24;
        memcpy(reply+6,cb_transfer+off,count);
        cb_put16(reply+2,cb_transfer_size); cb_put16(reply+4,off);
        reply[0]=CB_OK;
    } else if(p[0]==1 && n==8) {
        uint16_t size=cb_get16(p+2);
        if(size!=cb_backup_size(p[1])) goto done;
        cb_transfer_size=size; cb_transfer_pos=0; cb_transfer_object=p[1];
        cb_transfer_crc=cb_get32(p+4); cb_transfer_write=1; cb_backup_busy=1;
        reply[0]=CB_OK;
    } else if(p[0]==2 && n>4 && n<=28) {
        off=cb_get16(p+2);
        if(!cb_backup_busy || !cb_transfer_write || cb_transfer_object!=p[1] ||
           off!=cb_transfer_pos || off+n-4>cb_transfer_size) goto done;
        memcpy(cb_transfer+off,p+4,n-4); cb_transfer_pos=(uint16_t)(off+n-4); reply[0]=CB_OK;
    } else if(p[0]==3 && n==2) {
        cb_bank_t bank; cb_settings_t settings; cb_bank_slot_t slot; cb_bank_origin_t origin; cb_result_t valid;
        cb_route_t route[CB_ROUTE_COUNT];
        { uint32_t f=cb_platform_lock(); settings=cb_settings; cb_platform_unlock(f); } /* session restore keeps the matrix */
        if(!cb_backup_busy || !cb_transfer_write || cb_transfer_object!=p[1] ||
           cb_transfer_pos!=cb_transfer_size || cb_record_crc(cb_transfer,cb_transfer_size)!=cb_transfer_crc) goto done;
#if CB_PATCH_BACKUP
        if(p[1]==CB_STORE_PATCH0 || p[1]==CB_STORE_PATCH1) valid=cb_patch_bank_valid(cb_transfer,cb_transfer_size)?CB_OK:CB_INVALID;
        else
#endif
        valid=p[1]==CB_STORE_BANK?cb_bank_deserialize(&bank,cb_transfer,cb_transfer_size):
            p[1]==CB_STORE_SESSION?cb_settings_decode(&settings,cb_transfer,cb_transfer_size):
            p[1]==CB_STORE_ORIGIN?cb_origin_decode(&origin,cb_transfer,cb_transfer_size):
            p[1]==CB_STORE_SEQ?cb_seq_store_decode(cb_seq_saving,cb_transfer,cb_transfer_size):
            p[1]==CB_STORE_ROUTE?cb_route_decode(route,cb_transfer,cb_transfer_size):
            cb_slot_decode(&slot,cb_transfer,cb_transfer_size);
        if(valid!=CB_OK) goto done;
        if(cb_bank_request || cb_bank_action || cb_bank_done || !cb_platform_quiet() || cb_platform_audio_revision()!=cb_audio_seen || now-cb_autosave.audio<1000u || cb_core.held || cb_physical_pads || cb_seq_player.playing) {
            reply[0]=CB_BUSY; goto done;
        }
        if(cb_store_write(p[1],cb_transfer,cb_transfer_size)) { reply[0]=CB_IO_ERROR; goto done; }
        if(p[1]==CB_STORE_BANK) {
            uint32_t f=cb_platform_lock(); cb_restored_bank=bank; cb_bank_restore_pending=1; cb_platform_unlock(f);
        }
#if CB_PATCH_BACKUP
        else if(p[1]==CB_STORE_PATCH0 || p[1]==CB_STORE_PATCH1) cb_patch_bank_publish(p[1],cb_transfer,cb_transfer_size);
#endif
        else if(p[1]==CB_STORE_SESSION) {
            cb_bank_t latest;
            cb_result_t loaded=cb_persistence_load_bank(&latest);
            cb_bank_origin_t saved_origin={.fingerprint=0};cb_origin_read(&saved_origin);
            uint32_t f=cb_platform_lock(); cb_restored_settings=settings;cb_restored_origin=saved_origin;
            if(loaded==CB_OK) cb_restored_bank=latest;
            else if(!cb_bank_restore_pending) cb_restored_bank=cb_core.bank;
            cb_restore_done=1; cb_platform_unlock(f);
        } else if(p[1]==CB_STORE_ROUTE) {
            uint32_t f=cb_platform_lock();memcpy(cb_restored_route,route,sizeof route);
            cb_route_restore_pending=1;cb_platform_unlock(f);
        } else if(p[1]==CB_STORE_SEQ) {
            uint32_t f=cb_platform_lock();memcpy(cb_seqs,cb_seq_saving,sizeof cb_seq_saving);
            cb_seq_dirty=0;cb_seq_cursor=0;cb_platform_unlock(f);
        } else if(p[1]==CB_STORE_ORIGIN) {
            uint32_t f=cb_platform_lock();cb_library.origin=origin;
            if(cb_restore_done) cb_restored_origin=origin;
            cb_platform_unlock(f);
        } else {
            uint32_t f=cb_platform_lock();
            cb_text_copy(cb_slot_names[p[1]-CB_STORE_SLOT0],slot.occupied?slot.name:"",CB_BANK_NAME_SIZE);
            cb_platform_unlock(f);
        }
        cb_backup_busy=0; cb_transfer_write=0; reply[0]=CB_OK;
    } else if(p[0]==4 && n==2) { cb_backup_busy=0; cb_transfer_write=0; reply[0]=CB_OK; }
    cb_transfer_ms=now;
done:
    ota_send_msg(0x61,reply,6+count);
    return 1;
}
static void cb_backup_poll(void)
{
    if(cb_backup_busy && fm1_ms-cb_transfer_ms>10000u) cb_backup_busy=0;
}
#define FELUCCA_APP_SYSEX(cmd,p,n) cb_backup_command(cmd,p,n)

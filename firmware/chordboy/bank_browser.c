/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Included by app.c: events/control own the library; main loop owns flash.
 * Main-loop results are published under the same lock as session restore. */
static cb_bank_library_t cb_library;
static char cb_slot_names[CB_USER_BANK_COUNT][CB_BANK_NAME_SIZE];
static uint8_t cb_slot_corrupt[CB_USER_BANK_COUNT];
static uint8_t cb_bank_index, cb_bank_confirm, cb_bank_request, cb_bank_done, cb_bank_action;
static uint8_t cb_bank_request_index;
static uint32_t cb_bank_confirm_at;
static cb_bank_slot_t cb_bank_work;
static cb_bank_origin_t cb_restored_origin;
static cb_result_t cb_bank_result;
enum { CB_BANK_LOAD=1, CB_BANK_STORE, CB_BANK_CLEAR, CB_BANK_UNDO };
static const char *cb_bank_highlight(void) {
    if(cb_bank_index<CB_FACTORY_COUNT) return cb_factory_names[cb_bank_index];
    return cb_slot_names[cb_bank_index-CB_FACTORY_COUNT];
}
static void cb_bank_browser_init(void) {
    unsigned i;cb_bank_slot_t slot;
    cb_library=(cb_bank_library_t){.has_undo=0};cb_origin_read(&cb_library.origin);
    cb_bank_index=cb_bank_confirm=cb_bank_request=cb_bank_done=cb_bank_action=0;
    for(i=0;i<CB_USER_BANK_COUNT;i++) {
        cb_slot_names[i][0]=0;
        cb_result_t r=cb_slot_read((uint8_t)i,&slot);
        cb_slot_corrupt[i]=r==CB_INVALID;
        if(r==CB_OK && slot.occupied)
            cb_text_copy(cb_slot_names[i],slot.name,CB_BANK_NAME_SIZE);
    }
}
static void cb_bank_message(cb_result_t r,const char *ok) {
    cb_text_copy(cb_snapshot.message,r==CB_OK?ok:r==CB_BUSY?"BANK: RELEASE KEYS / WAIT":
        r==CB_UNAVAILABLE?"BANK: EMPTY / NO UNDO":"BANK: FAILED",sizeof cb_snapshot.message);
}
static void cb_bank_queue(uint8_t action,uint32_t ms) {
    if(cb_bank_request || cb_bank_done || cb_bank_action || cb_backup_busy || cb_restore_done || cb_bank_restore_pending) {
        cb_bank_message(CB_BUSY,"");return;
    }
    if(action==CB_BANK_UNDO) {
        cb_result_t r;cb_bank_confirm=0;r=cb_library_undo(&cb_library,&cb_core);
        if(r==CB_OK) { cb_snapshot.settings_dirty=1; cb_seqs[0]=cb_seq_undo; cb_seq_dirty=1; cb_seq_cursor=0; }
        cb_bank_message(r,"LOAD UNDONE");return;
    }
    if(action==CB_BANK_STORE || action==CB_BANK_CLEAR) {
        if(cb_bank_index<CB_FACTORY_COUNT) { cb_text_copy(cb_snapshot.message,"SELECT A USER SLOT",sizeof cb_snapshot.message);return; }
        if(action==CB_BANK_CLEAR && !cb_bank_highlight()[0]) { cb_bank_message(CB_UNAVAILABLE,"");return; }
        if(cb_bank_highlight()[0] && (cb_bank_confirm!=action || ms-cb_bank_confirm_at>3000u)) {
            cb_bank_confirm=action;cb_bank_confirm_at=ms;
            cb_text_copy(cb_snapshot.message,action==CB_BANK_STORE?"HOLD SAVE AGAIN: OVERWRITE":"REC AGAIN: CLEAR",sizeof cb_snapshot.message);return;
        }
    }
    cb_bank_confirm=0;
    if(cb_core.held || cb_physical_pads || cb_seq_player.playing) {
        cb_text_copy(cb_snapshot.message,cb_seq_player.playing?"BANK: STOP THE SEQUENCE":"BANK: RELEASE KEYS / WAIT",sizeof cb_snapshot.message);
        return;
    }
    cb_bank_work=(cb_bank_slot_t){.occupied=0};
    if(action==CB_BANK_STORE) {
        cb_bank_work.bank=cb_core.bank;cb_bank_work.occupied=1;
        cb_user_bank_name((uint8_t)(cb_bank_index-CB_FACTORY_COUNT),cb_bank_work.name);
    }
    cb_bank_request_index=cb_bank_index;cb_bank_request=action;
    cb_text_copy(cb_snapshot.message,"BANK: WAITING FOR QUIET",sizeof cb_snapshot.message);
}
static void cb_bank_finish(void) {
    uint8_t action=cb_bank_action;
    if(!cb_bank_done) return;
    cb_bank_done=0;cb_bank_action=0;
    if(cb_bank_result==CB_OK) {
        if(action==CB_BANK_LOAD) {
            cb_bank_result=cb_library_load(&cb_library,&cb_core,&cb_bank_work.bank,cb_bank_work.name);
            if(cb_bank_result==CB_OK) { /* a bank brings its sequence; factory banks have none */
                cb_seq_undo=cb_seqs[0];
                if(cb_bank_request_index<CB_FACTORY_COUNT) cb_seq_clear(&cb_seqs[0]);
                else cb_seqs[0]=cb_seqs[1+cb_bank_request_index-CB_FACTORY_COUNT];
                cb_seq_dirty=1; cb_seq_cursor=0;
            }
        } else {
            uint8_t slot=(uint8_t)(cb_bank_request_index-CB_FACTORY_COUNT);
            cb_slot_corrupt[slot]=0;
            cb_text_copy(cb_slot_names[slot],cb_bank_work.name,CB_BANK_NAME_SIZE);
            if(action==CB_BANK_STORE) { cb_library_origin(&cb_library,&cb_bank_work.bank,cb_bank_work.name); cb_seqs[1+slot]=cb_seqs[0]; }
            else cb_seq_clear(&cb_seqs[1+slot]);
            cb_seq_dirty=1;
        }
    }
    if(cb_bank_result==CB_OK && action!=CB_BANK_CLEAR) cb_snapshot.settings_dirty=1;
    if(action==CB_BANK_LOAD && cb_bank_request_index>=CB_FACTORY_COUNT &&
       (cb_bank_result==CB_INVALID || cb_bank_result==CB_UNAVAILABLE))
    {
        cb_slot_names[cb_bank_request_index-CB_FACTORY_COUNT][0]=0;
        cb_slot_corrupt[cb_bank_request_index-CB_FACTORY_COUNT]=cb_bank_result==CB_INVALID;
    }
    cb_bank_message(cb_bank_result,action==CB_BANK_LOAD?"BANK LOADED":action==CB_BANK_STORE?"BANK STORED":"SLOT CLEARED");
}
/* Called main-loop, after updating the shared quiet/service clock. Pending requests also guard
 * normal autosave until their control-boundary result has been consumed. */
static void cb_bank_browser_service(uint32_t ms) {
    uint32_t f=cb_platform_lock(); uint8_t action=cb_bank_request,index=cb_bank_request_index;
    uint8_t busy=cb_backup_busy || cb_restore_done || cb_bank_restore_pending || cb_core.held || cb_physical_pads || cb_seq_player.playing ||
        cb_qw!=cb_qr || cb_overflow || !cb_platform_quiet() || cb_platform_audio_revision()!=cb_audio_seen ||
        ms-cb_autosave.audio<1000u ||
        (action!=CB_BANK_LOAD && cb_autosave.wrote && ms-cb_autosave.write<2000u) || (cb_app_buttons & ~((1u<<CB_BTN_SAVE)|(1u<<CB_BTN_GLO)));
    if(!action || cb_bank_done || busy) { cb_platform_unlock(f);return; }
    cb_bank_action=action;cb_bank_request=0;cb_platform_unlock(f);
    if(action==CB_BANK_LOAD) {
        if(index<CB_FACTORY_COUNT) {
            cb_bank_result=cb_bank_deserialize(&cb_bank_work.bank,cb_factory_payload[index],CB_BANK_ENCODED_SIZE);
            cb_text_copy(cb_bank_work.name,cb_factory_names[index],CB_BANK_NAME_SIZE);cb_bank_work.occupied=1;
        } else {
            cb_bank_result=cb_slot_read((uint8_t)(index-CB_FACTORY_COUNT),&cb_bank_work);
            if(cb_bank_result==CB_OK && !cb_bank_work.occupied) cb_bank_result=CB_UNAVAILABLE;
        }
    } else cb_bank_result=cb_slot_write((uint8_t)(index-CB_FACTORY_COUNT),&cb_bank_work);
    f=cb_platform_lock();
    if(action!=CB_BANK_LOAD) { cb_autosave.wrote=1;cb_autosave.write=ms; }
    cb_bank_done=1;cb_platform_unlock(f);
}
static void cb_bank_screen(void) {
    unsigned i,start=cb_bank_index<2?0:cb_bank_index-2;
    const char *highlight=cb_bank_highlight();
    if(start>CB_FACTORY_COUNT+CB_USER_BANK_COUNT-5) start=CB_FACTORY_COUNT+CB_USER_BANK_COUNT-5;
    cb_snapshot.bank_row_start=(uint8_t)start;cb_snapshot.bank_row_count=5;
    cb_snapshot.bank_corrupt=cb_bank_index>=CB_FACTORY_COUNT && cb_slot_corrupt[cb_bank_index-CB_FACTORY_COUNT];
    for(i=0;i<5;i++) {
        unsigned index=start+i;
        const char *name=index<CB_FACTORY_COUNT?cb_factory_names[index]:cb_slot_names[index-CB_FACTORY_COUNT];
        cb_snapshot.bank_row_state[i]=index<CB_FACTORY_COUNT?1:cb_slot_corrupt[index-CB_FACTORY_COUNT]?2:!!name[0];
        cb_text_copy(cb_snapshot.bank_rows[i],name,17);
        if(!name[0]) cb_user_bank_name((uint8_t)(index-CB_FACTORY_COUNT),cb_snapshot.bank_rows[i]);
    }
    cb_snapshot.bank_index=cb_bank_index;cb_snapshot.bank_factory=cb_bank_index<CB_FACTORY_COUNT;
    cb_snapshot.bank_occupied=!!highlight[0];cb_snapshot.bank_can_undo=cb_library.has_undo;
    cb_snapshot.bank_confirm=cb_bank_confirm;cb_snapshot.bank_pending=!!(cb_bank_request || cb_bank_action || cb_bank_done);
    cb_text_copy(cb_snapshot.bank_name,highlight,CB_BANK_NAME_SIZE);
    if(!highlight[0]) cb_user_bank_name((uint8_t)(cb_bank_index-CB_FACTORY_COUNT),cb_snapshot.bank_name);
    cb_text_copy(cb_snapshot.bank_origin,cb_library.origin.name[0]?cb_library.origin.name:"CUSTOM KEYS",CB_BANK_NAME_SIZE);
    cb_snapshot.bank_modified=cb_library.origin.name[0] && cb_library.origin.fingerprint!=cb_current_bank_fingerprint;
}

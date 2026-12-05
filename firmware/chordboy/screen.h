/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_SCREEN_H
#define CHORDBOY_SCREEN_H
#include "types.h"
typedef enum { CB_VIEW_PERFORMANCE, CB_VIEW_ARP_PARAMS, CB_VIEW_STRUM_PARAMS,
    CB_VIEW_SOUND, CB_VIEW_FX, CB_VIEW_OPTIONS, CB_VIEW_CONFIRM, CB_VIEW_UPDATE, CB_VIEW_BANKS, CB_VIEW_IDLE, CB_VIEW_SEQ, CB_VIEW_ROUTING } cb_view_t;
/* Read-only snapshot, copied at a control boundary. No pointers into live voices.
 * Renderer never edits a bank, owns a note, reads MMIO, or writes storage. */
typedef struct {
    uint32_t notice_id;
    uint8_t toast; /* renderer-derived transient visibility */
    uint32_t revision, held_pads, sounding_pads, manual_pads;
    cb_view_t view;
    uint8_t selected_pad, physical_root, active, bank_dirty, settings_dirty, held_oct;
    cb_pad_memory_t memory;
    cb_notes_t preview, sounding;
    uint8_t owned_pitch_bits[16]; /* all 128 actual pitches, also for range-expanded modes */
    char chord_name[24], engine_name[20], preset_name[24], message[48];
    cb_mode_t mode;
    cb_arp_t arp;
    cb_strum_t strum;
    uint16_t bpm;
    uint8_t option_index, motion, atmosphere, latch;
    uint8_t bare_key, velocity, midi_channel, midi_in_channel, midi_out, clock_source, reset_armed, about_index;
    uint8_t fx_page, sound_modified, fx_confirm, user_slot, fx_save_slot; /* slot 1..32, 0 factory */
    char fx_title[16], fx_labels[4][12], fx_values[4][20], fx_prompt[48];
    int16_t fx_raw[4], fx_min[4], fx_max[4];
    char bank_name[17], bank_origin[17];
    uint8_t bank_index, bank_factory, bank_occupied, bank_can_undo, bank_confirm, bank_pending, bank_modified;
    uint8_t bank_corrupt, bank_row_start, bank_row_count;
    char bank_rows[5][17];
    uint8_t bank_row_state[5]; /* 0 empty, 1 occupied, 2 corrupt */
    uint8_t sound_browser; /* 0 focused editor, 1 patches, 2 engines */
    char sound_rows[5][24];
    uint8_t sound_row_count, sound_row_selected, sound_row_user[5];
    char sound_labels[4][12], sound_values[4][20];
    int16_t sound_raw[4], sound_min[4], sound_max[4];
    int16_t fx[4]; /* Felucca part 0: distortion, chorus, delay, reverb */
    /* Sequencer: steps are key 0..26, CB_SEQ_REST or CB_SEQ_TIE. */
    uint8_t seq_playing, seq_armed, seq_pos, seq_cursor, seq_length, seq_rate, seq_clear_armed;
    uint8_t seq_steps[64];
    char seq_cursor_name[24];
    cb_route_t route[CB_ROUTE_COUNT];
    uint8_t route_dest, route_cursor;
} cb_screen_t;
#endif

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_IDENTITY_H
#define CHORDBOY_IDENTITY_H
#define CHORDBOY_ID "FM-1_938"
#define CHORDBOY_VERSION "ChordBoy 0.5"
#define CHORDBOY_USB_MAKER "ChordBoy"
#define CHORDBOY_USB_PRODUCT "ChordBoy FM-1"
#define CHORDBOY_PACKAGE "chordboy.fwsc"
/* Task 2444 wires these into app-only build/USB/OTA; loader and VID/PID stay Felucca. */
#define CHORDBOY_USB_MAKER_UTF16 {18, 3, 'C', 0, 'h', 0, 'o', 0, 'r', 0, 'd', 0, 'B', 0, 'o', 0, 'y', 0}
#define CHORDBOY_USB_PRODUCT_UTF16 {28, 3, 'C', 0, 'h', 0, 'o', 0, 'r', 0, 'd', 0, 'B', 0, 'o', 0, 'y', 0, ' ', 0, 'F', 0, 'M', 0, '-', 0, '1', 0}
#endif

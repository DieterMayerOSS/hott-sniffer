/*
 * hott-sniffer - Graupner HoTT protocol definitions
 *
 * Protocol constants and frame layout derived from msrc
 * (https://github.com/dgatf/msrc), Copyright (C) Daniel Gorbea, GPL-3.0,
 * and from the Graupner "Sensorenschnittstelle V4.3" specification.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <stdint.h>

/* Bus: 19200 baud, 8N1, single-wire half-duplex, not inverted */
#define HOTT_BAUD 19200

/* Request bytes (transmitter -> sensor), 2-byte poll */
#define HOTT_BINARY_REQUEST 0x80 /* followed by module ID */
#define HOTT_TEXT_REQUEST   0x7F /* followed by (addr << 4) | key */

/* Frame delimiters (sensor -> transmitter) */
#define HOTT_BINARY_START 0x7C
#define HOTT_TEXT_START   0x7B
#define HOTT_END          0x7D

/* Response frame lengths */
#define HOTT_BINARY_LEN 45  /* binary sensor frame */
#define HOTT_TEXT_LEN   173 /* text-mode frame: 0x7B, esc, beeps, 8x21, 0x7D, crc */

/* Module IDs (binary mode: 2nd request byte; also byte 1 of the response) */
#define HOTT_MOD_VARIO 0x89
#define HOTT_MOD_GPS   0x8A
#define HOTT_MOD_ESC   0x8C /* Air ESC */
#define HOTT_MOD_GAM   0x8D /* General Air Module */
#define HOTT_MOD_EAM   0x8E /* Electric Air Module */

/* Text-mode key codes (low nibble of the 2nd request byte) */
#define HOTT_KEY_LEFT  0x7
#define HOTT_KEY_RIGHT 0xE
#define HOTT_KEY_UP    0xD
#define HOTT_KEY_DOWN  0xB
#define HOTT_KEY_SET   0x9

/*
 * Air ESC binary frame (45 bytes) - byte offsets used by the decoder.
 * Scaling: voltage/current in 0.1 units, RPM in 10-rpm steps,
 * capacity in 10-mAh steps, temperatures with a +20 offset.
 */
#define ESC_OFF_INPUT_VOLT 6  /* uint16 LE, 0.1 V */
#define ESC_OFF_CAPACITY   10 /* uint16 LE, 10 mAh */
#define ESC_OFF_ESC_TEMP   12 /* uint8, value - 20 = degC */
#define ESC_OFF_CURRENT    14 /* uint16 LE, 0.1 A */
#define ESC_OFF_RPM        18 /* uint16 LE, value * 10 = rpm */

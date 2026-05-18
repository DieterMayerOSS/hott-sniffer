/*
 * hott-sniffer - passive Graupner HoTT telemetry bus sniffer for RP2040
 *
 * Listens (RX only, never drives the line) on the single-wire HoTT bus,
 * frames the byte stream by idle gaps, decodes polls and sensor responses,
 * verifies checksums and reports timing. Decoded output goes to USB-CDC.
 *
 * HoTT protocol decoding derived from msrc (https://github.com/dgatf/msrc),
 * Copyright (C) Daniel Gorbea, GPL-3.0.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hott.h"

#define HOTT_UART    uart0
#define HOTT_RX_PIN  1    /* tap the HoTT signal line onto this GPIO */
#define FRAME_GAP_US 3000 /* idle gap (us) that delimits one bus message */
#define BUF_MAX      192

static bool last_was_poll;

static const char *module_name(uint8_t id) {
    switch (id) {
        case HOTT_MOD_VARIO: return "Vario";
        case HOTT_MOD_GPS:   return "GPS";
        case HOTT_MOD_ESC:   return "Air ESC";
        case HOTT_MOD_GAM:   return "GAM";
        case HOTT_MOD_EAM:   return "EAM";
        default:             return "unknown";
    }
}

static const char *key_name(uint8_t k) {
    switch (k) {
        case HOTT_KEY_LEFT:  return "LEFT";
        case HOTT_KEY_RIGHT: return "RIGHT";
        case HOTT_KEY_UP:    return "UP";
        case HOTT_KEY_DOWN:  return "DOWN";
        case HOTT_KEY_SET:   return "SET";
        default:             return "?";
    }
}

static uint8_t checksum(const uint8_t *buf, int len) {
    uint16_t sum = 0;
    for (int i = 0; i < len; i++) sum += buf[i];
    return (uint8_t)sum;
}

static uint16_t le16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}

static void handle_message(const uint8_t *buf, int len, uint32_t gap_us, uint32_t max_ib_us) {
    uint64_t ms = time_us_64() / 1000;
    printf("[%8llu ms] gap=%-7lu ", (unsigned long long)ms, (unsigned long)gap_us);

    /* 2-byte poll from the transmitter */
    if (len == 2 && buf[0] == HOTT_BINARY_REQUEST) {
        printf("POLL binary  module=0x%02X (%s)\n", buf[1], module_name(buf[1]));
        last_was_poll = true;
        return;
    }
    if (len == 2 && buf[0] == HOTT_TEXT_REQUEST) {
        printf("POLL text    addr=0x%X key=0x%X (%s)\n",
               buf[1] >> 4, buf[1] & 0x0F, key_name(buf[1] & 0x0F));
        last_was_poll = true;
        return;
    }

    /* Binary sensor response */
    if (len == HOTT_BINARY_LEN && buf[0] == HOTT_BINARY_START) {
        bool crc_ok = checksum(buf, HOTT_BINARY_LEN - 1) == buf[HOTT_BINARY_LEN - 1];
        printf("RESP binary  %s", module_name(buf[1]));
        if (last_was_poll) printf("  reply=%lu us", (unsigned long)gap_us);
        if (buf[1] == HOTT_MOD_ESC) {
            printf("  V=%.1f I=%.1f RPM=%u Tesc=%dC cap=%umAh",
                   le16(buf + ESC_OFF_INPUT_VOLT) / 10.0f,
                   le16(buf + ESC_OFF_CURRENT) / 10.0f,
                   (unsigned)(le16(buf + ESC_OFF_RPM) * 10u),
                   buf[ESC_OFF_ESC_TEMP] - 20,
                   (unsigned)(le16(buf + ESC_OFF_CAPACITY) * 10u));
        }
        printf("  CRC=%s maxIB=%lu us\n", crc_ok ? "ok" : "BAD", (unsigned long)max_ib_us);
        last_was_poll = false;
        return;
    }

    /* Text-mode response: 8 rows x 21 chars */
    if (len == HOTT_TEXT_LEN && buf[0] == HOTT_TEXT_START) {
        bool crc_ok = checksum(buf, HOTT_TEXT_LEN - 1) == buf[HOTT_TEXT_LEN - 1];
        printf("RESP text    esc=%u", buf[1]);
        if (last_was_poll) printf("  reply=%lu us", (unsigned long)gap_us);
        printf("  CRC=%s maxIB=%lu us\n", crc_ok ? "ok" : "BAD", (unsigned long)max_ib_us);
        for (int row = 0; row < 8; row++) {
            char line[22];
            for (int c = 0; c < 21; c++) line[c] = buf[3 + row * 21 + c] & 0x7F; /* strip inverse bit */
            line[21] = '\0';
            printf("                |%s|\n", line);
        }
        last_was_poll = false;
        return;
    }

    /* Anything else: raw hex dump */
    printf("UNKNOWN %d byte:", len);
    for (int i = 0; i < len; i++) printf(" %02X", buf[i]);
    printf("\n");
    last_was_poll = false;
}

int main(void) {
    stdio_init_all();

    gpio_set_function(HOTT_RX_PIN, GPIO_FUNC_UART);
    uart_init(HOTT_UART, HOTT_BAUD);
    uart_set_format(HOTT_UART, 8, 1, UART_PARITY_NONE);
    uart_set_fifo_enabled(HOTT_UART, false); /* per-byte arrival timestamps */

    sleep_ms(2500); /* let USB-CDC enumerate */
    printf("\n=== hott-sniffer ===\n");
    printf("Passive listen on GPIO%d, %d baud 8N1\n\n", HOTT_RX_PIN, HOTT_BAUD);

    uint8_t buf[BUF_MAX];
    int len = 0;
    uint64_t first_byte_us = 0, last_byte_us = 0, prev_msg_end_us = 0;
    uint32_t max_ib_us = 0;

    while (true) {
        if (uart_is_readable(HOTT_UART)) {
            uint8_t b = uart_getc(HOTT_UART);
            uint64_t now = time_us_64();
            if (len == 0) {
                first_byte_us = now;
            } else {
                uint32_t ib = (uint32_t)(now - last_byte_us);
                if (ib > max_ib_us) max_ib_us = ib;
            }
            if (len < BUF_MAX) buf[len++] = b;
            last_byte_us = now;
        } else if (len > 0 && (time_us_64() - last_byte_us) > FRAME_GAP_US) {
            uint32_t gap = prev_msg_end_us ? (uint32_t)(first_byte_us - prev_msg_end_us) : 0;
            handle_message(buf, len, gap, max_ib_us);
            prev_msg_end_us = last_byte_us;
            len = 0;
            max_ib_us = 0;
        }
    }
}

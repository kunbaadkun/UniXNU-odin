// SPDX-License-Identifier: BSD-2-Clause-Patent
// Host tests for FtsProtocol: a scripted mock bus records every transaction and replays the
// controller's answers, so the framing the vendor driver uses is asserted byte by byte without
// hardware.
//   cc -std=c11 -Wall -Wextra -Werror -o /tmp/fts-protocol-tests package/FtsProtocol.c package/FtsProtocolTests.c
#include <stdio.h>
#include <string.h>
#include "FtsProtocol.h"

#define LOG_TRANSACTIONS 32
#define LOG_BYTES 1024
#define SCRIPT_RESPONSES 16

static uint8_t g_log[LOG_TRANSACTIONS][LOG_BYTES];
static size_t g_log_len[LOG_TRANSACTIONS];
static int g_log_count;

static uint8_t g_script[SCRIPT_RESPONSES][LOG_BYTES];
static size_t g_script_len[SCRIPT_RESPONSES];
static unsigned g_script_heads[SCRIPT_RESPONSES];   /* 1 = the response carries a dummy byte */
static unsigned g_script_count, g_script_next;

static unsigned g_ms_delays, g_us_delays;

static void script_reset(void) {
    g_log_count = 0;
    memset(g_log_len, 0, sizeof g_log_len);
    g_script_count = 0;
    g_script_next = 0;
    g_ms_delays = g_us_delays = 0;
}

static void script_reply(const uint8_t *bytes, size_t len, int with_dummy) {
    unsigned slot = g_script_count++;
    g_script[slot][0] = 0;                 // dummy byte position
    memcpy(&g_script[slot][with_dummy ? 1 : 0], bytes, len);
    g_script_len[slot] = len + (with_dummy ? 1 : 0);
    g_script_heads[slot] = with_dummy ? 1u : 0u;
}

static int mock_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len, int keep_cs) {
    unsigned slot;
    (void)ctx; (void)keep_cs;
    if (tx != NULL) {
        if (g_log_count >= LOG_TRANSACTIONS || len > LOG_BYTES) return -1;
        memcpy(g_log[g_log_count], tx, len);
        g_log_len[g_log_count] = len;
        g_log_count++;
        return 0;
    }
    if (g_script_next >= g_script_count) return -1;
    slot = g_script_next++;
    if (len != g_script_len[slot]) return -1;
    memcpy(rx, g_script[slot], len);
    return 0;
}

static void mock_delay_us(void *ctx, unsigned us) { (void)ctx; (void)us; g_us_delays++; }
static void mock_delay_ms(void *ctx, unsigned ms) { (void)ctx; (void)ms; g_ms_delays++; }

static struct fts_bus g_bus = { NULL, mock_xfer, mock_delay_us, mock_delay_ms };

static int failures = 0;
static void check(int condition, const char *what) {
    if (!condition) { printf("FAIL: %s\n", what); failures++; }
}
static int last_transaction_equals(const uint8_t *expected, size_t len) {
    if (g_log_count == 0 || g_log_len[g_log_count - 1] != len) return 0;
    return memcmp(g_log[g_log_count - 1], expected, len) == 0;
}

/* Independent reference for the CRC-8 spec the vendor implements. */
static uint8_t reference_crc8_9b(const uint8_t *data, size_t size) {
    uint8_t r = 0;
    for (size_t i = 0; i < size; i++) {
        r = (uint8_t)(r ^ data[i]);
        for (int b = 0; b < 8; b++) {
            r = (uint8_t)((r & 0x80u) ? (uint8_t)((r << 1) ^ 0x9Bu) : (uint8_t)(r << 1));
        }
    }
    return r;
}

static uint8_t ftb[FTS_FW_OFF_PAGE_COUNTS + 64];

static void build_ftb(uint8_t chip_low, uint8_t chip_high, uint32_t sec0, uint32_t sec1,
                      uint32_t sec2, uint32_t sec3, uint32_t pages_code, uint32_t pages_panel,
                      uint32_t pages_cx) {
    memset(ftb, 0, sizeof ftb);
    ftb[FTS_FW_OFF_SIGNATURE] = 0x55; ftb[FTS_FW_OFF_SIGNATURE + 1] = 0xAA;
    ftb[FTS_FW_OFF_SIGNATURE + 2] = 0x55; ftb[FTS_FW_OFF_SIGNATURE + 3] = 0xAA;
    ftb[FTS_FW_OFF_VERSION] = 1;
    ftb[FTS_FW_OFF_TARGET] = chip_low;
    ftb[FTS_FW_OFF_TARGET + 1] = chip_high;
    ftb[FTS_FW_OFF_SEC0_SIZE] = (uint8_t)sec0; ftb[FTS_FW_OFF_SEC0_SIZE + 1] = (uint8_t)(sec0 >> 8);
    ftb[FTS_FW_OFF_SEC1_SIZE] = (uint8_t)sec1; ftb[FTS_FW_OFF_SEC1_SIZE + 1] = (uint8_t)(sec1 >> 8);
    ftb[FTS_FW_OFF_SEC2_SIZE] = (uint8_t)sec2; ftb[FTS_FW_OFF_SEC2_SIZE + 1] = (uint8_t)(sec2 >> 8);
    ftb[FTS_FW_OFF_SEC3_SIZE] = (uint8_t)sec3; ftb[FTS_FW_OFF_SEC3_SIZE + 1] = (uint8_t)(sec3 >> 8);
    ftb[FTS_FW_OFF_PAGE_COUNTS] = (uint8_t)pages_code;
    ftb[FTS_FW_OFF_PAGE_COUNTS + 4] = (uint8_t)pages_panel;
    ftb[FTS_FW_OFF_PAGE_COUNTS + 8] = (uint8_t)pages_cx;
}

int main(void) {
    script_reset();

    /* 1. Interrupt clear must match the vendor's raw frame exactly (fts.c:2544-2546). */
    check(fts_clear_interrupt(&g_bus) == FTS_OK, "clear interrupt succeeds");
    {
        const uint8_t expected[] = { 0xFA, 0x20, 0x00, 0x00, 0x29, 0x02 };
        check(last_transaction_equals(expected, sizeof expected), "IER clear frame");
    }

    /* 2. Hardware register read: command frame then a receive carrying a dummy byte. */
    {
        const uint8_t id[2] = { FTS_DCHIP_ID_0, FTS_DCHIP_ID_1 };
        uint8_t lo = 0, hi = 0;
        script_reset();
        script_reply(id, sizeof id, 1);
        check(fts_read_chip_id(&g_bus, &lo, &hi) == FTS_OK, "chip id accepted");
        check(lo == 0x36 && hi == 0x40, "SALIXP identity decoded past the dummy byte");
        {
            const uint8_t expected[] = { 0xFB, 0x20, 0x00, 0x00, 0x00 };
            check(g_log_count == 1 && last_transaction_equals(expected, sizeof expected),
                  "read issued the 5-byte address frame first");
        }
    }

    /* 3. A mismatched chip is refused rather than reported as success. */
    {
        const uint8_t wrong[2] = { 0x36, 0x48 };
        uint8_t lo = 0, hi = 0;
        script_reset();
        script_reply(wrong, sizeof wrong, 1);
        check(fts_read_chip_id(&g_bus, &lo, &hi) == FTS_ERR_NODEV, "other FTM5 parts refused");
    }

    /* 4. System reset writes the boot-from-flash value. */
    script_reset();
    check(fts_system_reset(&g_bus, FTS_SYSTEM_RESET_BOOT_FLASH) == FTS_OK, "reset write");
    {
        const uint8_t expected[] = { 0xFA, 0x20, 0x00, 0x00, 0x24, 0x81 };
        check(last_transaction_equals(expected, sizeof expected), "reset frame 0x81");
    }
    script_reset();
    check(fts_system_reset(&g_bus, FTS_SYSTEM_RESET_HOLD_M3) == FTS_OK, "M3 hold");
    {
        const uint8_t expected[] = { 0xFA, 0x20, 0x00, 0x00, 0x24, 0x01 };
        check(last_transaction_equals(expected, sizeof expected), "M3 hold frame 0x01");
    }

    /* 5. SPI4 bring-up: five writes in the documented order, then a sleep. */
    script_reset();
    check(fts_spi4_mode_set(&g_bus) == FTS_OK, "spi4 mode set");
    check(g_log_count == 5, "spi4 sequence length");
    {
        const uint8_t e0[] = { 0xFA, 0x20, 0x00, 0x00, 0x32, 0x10 };
        const uint8_t e1[] = { 0xFA, 0x20, 0x00, 0x00, 0x34, 0x02 };
        const uint8_t e2[] = { 0xFA, 0x20, 0x00, 0x00, 0x3E, 0x07 };
        const uint8_t e3[] = { 0xFA, 0x20, 0x00, 0x00, 0x3D, 0x30 };
        const uint8_t e4[] = { 0xFA, 0x20, 0x00, 0x00, 0x2D, 0x02 };
        check(memcmp(g_log[0], e0, 6) == 0, "GPIO dir");
        check(memcmp(g_log[1], e1, 6) == 0, "GPIO pullup");
        check(memcmp(g_log[2], e2, 6) == 0, "GPIO cfg3 before cfg0");
        check(memcmp(g_log[3], e3, 6) == 0, "GPIO cfg0");
        check(memcmp(g_log[4], e4, 6) == 0, "ICR SPI4 mask last");
        check(g_ms_delays == 1, "one millisecond settle after the remux");
    }

    /* 6. FIFO read: eight bytes, remaining count from byte 7. */
    {
        uint8_t first[8] = { (uint8_t)(FTS_EVT_CONTROLLER_READY << 4), 0, 0, 0, 0, 0, 0, 0 };
        uint8_t events[8];
        unsigned remaining = 99;
        script_reset();
        script_reply(first, sizeof first, 1);
        check(fts_fifo_read_events(&g_bus, events, 1, &remaining) == 1, "one event read");
        check(events[0] == first[0], "event byte preserved");
        check(remaining == 0, "no events pending");
        first[7] = 5;
        script_reset();
        script_reply(first, sizeof first, 1);
        check(fts_fifo_read_events(&g_bus, events, 1, &remaining) == 1, "single slot read");
        check(remaining == 5, "pending events reported to the caller");
    }

    /* 7. Controller-ready wait succeeds on the matching event id. */
    {
        uint8_t ready[8] = { (uint8_t)(FTS_EVT_CONTROLLER_READY << 4), 0, 0, 0, 0, 0, 0, 0 };
        script_reset();
        script_reply(ready, sizeof ready, 1);
        check(fts_wait_controller_ready(&g_bus) == FTS_OK, "ready event accepted");
    }

    /* 8. Sys info read: 208 bytes past a dummy, framebuffer opcode. */
    {
        uint8_t payload[FTS_SYS_INFO_SIZE];
        for (unsigned i = 0; i < sizeof payload; i++) payload[i] = (uint8_t)i;
        script_reset();
        script_reply(payload, sizeof payload, 1);
        uint8_t out[FTS_SYS_INFO_SIZE];
        check(fts_read_sys_info(&g_bus, out, 0) == FTS_OK, "sys info read");
        check(out[0] == 0 && out[207] == 207, "dummy byte dropped, tail preserved");
        {
            const uint8_t expected[] = { 0xA7, 0x00, 0x00 };
            check(last_transaction_equals(expected, sizeof expected) ||
                  memcmp(g_log[0], expected, sizeof expected) == 0, "framebuffer read frame");
        }
    }

    /* 9. .ftb validation and area arithmetic. */
    build_ftb(FTS_DCHIP_ID_0, FTS_DCHIP_ID_1, 16, 8, 4, 0, 20, 10, 5);
    {
        uint32_t payload = 0;
        uint32_t code_words, cx_start, config_start;
        check(fts_ftb_check(ftb, sizeof ftb, &payload) == FTS_OK, "valid header accepted");
        check(payload == 28, "payload size is the sum of the sections");
        fts_ftb_area_words(ftb, &code_words, &cx_start, &config_start);
        check(code_words == FTS_FLASH_ADDR_CODE, "code area starts at zero");
        check(cx_start == (20u + 10u) * (FTS_FLASH_PAGE_SIZE / 4u), "CX start from page counts");
        check(config_start == (20u + 10u + 5u) * (FTS_FLASH_PAGE_SIZE / 4u), "config start");
    }
    build_ftb(0x36, 0x48, 16, 8, 4, 0, 20, 10, 5);
    check(fts_ftb_check(ftb, sizeof ftb, NULL) == FTS_ERR_NODEV, "wrong target chip refused");
    build_ftb(FTS_DCHIP_ID_0, FTS_DCHIP_ID_1, 9999, 0, 0, 0, 0, 0, 0);
    check(fts_ftb_check(ftb, sizeof ftb, NULL) == FTS_ERR_FORMAT, "oversized section refused");
    build_ftb(FTS_DCHIP_ID_0, FTS_DCHIP_ID_1, 16, 8, 4, 0, 0, 0, 0);
    {
        uint32_t code_words, cx_start, config_start;
        ftb[FTS_FW_OFF_SIGNATURE] = 0x00;
        check(fts_ftb_check(ftb, sizeof ftb, NULL) == FTS_ERR_FORMAT, "bad signature refused");
        ftb[FTS_FW_OFF_SIGNATURE] = 0x55;
        fts_ftb_area_words(ftb, &code_words, &cx_start, &config_start);
        check(cx_start == FTS_FLASH_ADDR_CX && config_start == FTS_FLASH_ADDR_CONFIG,
              "zero page counts fall back to the fixed bases");
    }

    /* 10. CRC-8 with polynomial 0x9B matches an independent implementation. */
    {
        const uint8_t data[] = { 0x01, 0x80, 0x02, 0x00, 0xAA, 0x55, 0x36, 0x40 };
        uint8_t crc = 0;
        check(fts_crc8(data, sizeof data, &crc) == FTS_OK, "crc8 runs");
        check(crc == reference_crc8_9b(data, sizeof data), "crc8 matches the 0x9B spec");
        check(fts_crc8((const uint8_t *)"123456789", 9, &crc) == FTS_OK &&
              crc == reference_crc8_9b((const uint8_t *)"123456789", 9), "crc8 check string");
    }

    /* 11. Super-resolution point decoding, in the 10800x24000 axis space this board reports. */
    {
        struct fts_touch t;
        uint8_t event[8] = { 0x30, 0x21, 0x23, 0x01, 0x56, 0x04, 0xAB, 0xCD };
        check(fts_decode_point(event, &t) == FTS_OK, "decode runs");
        check(t.x == 0x0123u && t.y == 0x0456u, "16-bit x and y from the super-resolution path");
        check(t.id == 2u && t.type == 1u, "contact id and type split out of byte 1");
        check(t.major == (((0x30u & 0x0Cu) << 2) | (0xABu >> 4)), "major axis formula");
        check(t.minor == (((0xCDu & 0xC0u) >> 2) | (0xABu & 0x0Fu)), "minor axis formula");
        event[2] = 0xFF; event[3] = 0xFF;
        check(fts_decode_point(event, &t) == FTS_OK && t.x == FTS_AXIS_X_MAX - 1u,
              "x clamped into the reported axis space");
    }

    /* 12. Bad arguments are refused without touching the bus. */
    script_reset();
    check(fts_read_hw_reg(&g_bus, FTS_REG_CHIP_ID, NULL, 4) == FTS_ERR_PARAM, "null output refused");
    check(g_log_count == 0, "no transaction for a refused call");

    if (failures) { printf("%d check(s) failed\n", failures); return 1; }
    printf("fts protocol: all checks passed\n");
    return 0;
}

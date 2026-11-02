// SPDX-License-Identifier: BSD-2-Clause-Patent
// Host tests for the odin board-fact helpers. No hardware, no IOKit: this only checks the
// arithmetic and the guards that stop a probe from substituting another SoC's values.
//   cc -std=c11 -Wall -Wextra -Werror -o /tmp/odin-board-tests package/OdinBoardTests.c && /tmp/odin-board-tests
#include <assert.h>
#include <stdio.h>
#include "OdinTouchBoard.h"
#include "OdinDisplayBoard.h"

static int failures = 0;
static void check(int condition, const char *what) {
    if (!condition) { printf("FAIL: %s\n", what); failures++; }
}

int main(void) {
    /* TLMM helper arithmetic is offset-based; the stride itself is flagged unverified, so the
     * test only pins the arithmetic shape rather than the absolute numbers. */
    check(tb_tlmm_ctl(0) == 0, "gpio 0 control offset");
    check(tb_tlmm_io(1) == TB_GPIO_STRIDE + 4u, "gpio 1 config offset is ctl + 4");
    check(tb_tlmm_io(23) - tb_tlmm_ctl(23) == 4u, "irq gpio config sits one word after control");

    /* The board refuses to proceed while required inputs are missing. */
    check(tb_inputs_complete() == 0, "touch inputs must still report incomplete");
    check(TB_GCC_BASE == 0ULL, "GCC base must stay a required input for SM8350");
    check(TB_GPIO_SPI_MISO == 0, "SPI pin numbers must not be inherited from SM8550");
    check(TB_PANEL_X == 1080 && TB_PANEL_Y == 2400, "panel geometry");

    /* Backlight DCS scaling: clamps at both ends and is monotonic. */
    check(db_backlight_to_dcs(0) == 0, "below minimum reads zero");
    check(db_backlight_to_dcs(DB_BL_MIN) == 0, "at minimum reads zero");
    check(db_backlight_to_dcs(DB_BL_MAX) == 255, "at maximum reads full");
    check(db_backlight_to_dcs(DB_BL_MAX + 100) == 255, "above maximum clamps");
    uint8_t low = db_backlight_to_dcs(1000), high = db_backlight_to_dcs(3000);
    check(low < high, "brightness mapping is monotonic");

    /* Scanout capacity derived from the vendor splash region. */
    uint32_t frame = DB_WIDTH * DB_HEIGHT * DB_STRIDE_BYTES_PER_PIXEL;
    check(frame == 10368000u, "one RGBA frame");
    check(DB_SPLASH_SIZE / frame == 3u, "splash holds three frames");
    check(db_lines_for_buffers(3) == 3, "three-buffer chain allowed");
    check(db_lines_for_buffers(4) == 0, "four-buffer chain refused");

    /* Reported-but-unreproduced values must stay gated. */
    check(db_reported_inputs_reviewed() == 0, "display porch values still unreviewed");

    if (failures) { printf("%d check(s) failed\n", failures); return 1; }
    printf("odin board facts: all checks passed\n");
    return 0;
}

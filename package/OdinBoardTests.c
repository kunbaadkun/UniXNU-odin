// SPDX-License-Identifier: BSD-2-Clause-Patent
// Host tests for the odin board-fact helpers. No hardware, no IOKit: this checks the register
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
    /* TLMM geometry quoted from pinctrl-lahaina.c: REG_BASE 0x100000, 0x1000 per pin. */
    check(tb_pin_ctl(0) == 0x100000u, "gpio 0 control offset");
    check(tb_pin_io(0) == 0x100004u, "gpio 0 io offset is ctl + 4");
    check(tb_pin_ctl(48) == 0x130000u, "gpio 48 (first SPI pin) control offset");
    check(tb_pin_ctl(51) == 0x133000u, "gpio 51 (chip select) control offset");
    check(tb_pin_intr_cfg(23) == 0x117008u, "gpio 23 (touch irq) interrupt config offset");
    check(tb_pin_intr_status(23) == 0x11700cu, "interrupt status sits four bytes above its config");
    check(TB_TLMM_BASE == 0x0f000000ULL, "TLMM base is the lahaina node, not the SM8550 value");

    /* Drive strength encoding (mA/2)-1 over even 2..16, rejecting anything outside that set. */
    check(tb_drv_field(2) == 0u, "2 mA encodes as 0");
    check(tb_drv_field(6) == 2u, "6 mA encodes as 2 (SPI pins)");
    check(tb_drv_field(8) == 3u, "8 mA encodes as 3 (touch active state)");
    check(tb_drv_field(16) == 7u, "16 mA is the top of the field");
    check(tb_drv_field(7) == 0xFFFFFFFFu, "odd milliamps refused");
    check(tb_drv_field(0) == 0xFFFFFFFFu, "zero refused instead of wrapping");

    /* CTL composition: mux [5:2], drive [8:6], bias [1:0], output enable bit 9. */
    uint32_t spi = tb_ctl_value(TB_FUNC_QUP11_MUX, TB_SPI_BIAS_ODIN, TB_SPI_DRIVE_MA, 0);
    check(spi == ((1u << 2) | (2u << 6) | 1u), "qup11 on an SPI pin: mux 1, 6 mA, pull-down");
    uint32_t ts_irq = tb_ctl_value(TB_FUNC_GPIO_MUX, TB_TS_BIAS_ACTIVE, TB_TS_DRIVE_ACTIVE_MA, 0);
    check(ts_irq == (3u << 6), "touch irq pin as plain gpio at 8 mA with bias disabled");
    check(tb_ctl_value(1, 0, 5, 0) == 0xFFFFFFFFu, "an invalid drive strength poisons the compose");
    check((tb_ctl_value(0, 0, 2, 1) & (1u << TB_OE_SHIFT)) != 0u, "output enable sets bit 9");

    /* Interrupt routing uses the KPSS value for this generation. */
    uint32_t intr = tb_intr_cfg(2, 1, 1);
    check((intr & (1u << TB_INT_ENABLE_SHIFT)) != 0u, "enable bit set");
    check(((intr >> TB_INT_ROUTING_SHIFT) & 7u) == TB_INT_ROUTING_KPSS, "KPSS routing value");

    /* Bus wiring constants. */
    check(TB_GPIO_SPI_CS == 51 && tb_spi_pins[TB_SPI_PIN_COUNT - 1] == 51u, "CS is the split-out pin");
    check(TB_SE_IRQ == 356 && TB_WRAPPER_SMMU_SID == 0x43, "SE11 interrupt and wrapper stream id");
    check(TB_GPI_DMA_SMMU_SID == 0x56, "GPI DMA stream id");
    check(TB_PANEL_X == 1080 && TB_PANEL_Y == 2400, "panel geometry");

    /* Clock facts landed, so the gate is now open; the remaining unknown is orientation only. */
    check(tb_inputs_complete() == 1, "touch inputs complete");
    check(TB_GCC_BASE == 0x100000ULL && TB_GCC_SIZE == 0x1f0000ULL, "GCC window quoted");
    check(TB_SE_CFG_REG == 0x1839cu && TB_SE_RCG_REG == 0x183a0u && TB_SE_VOTE_BIT == 25u,
          "SER11 branch, RCG and vote bit quoted");
    check(TB_UFS_GDSC == 0x75004u && TB_GPU_GX_GDSC == 0x3d9100cu, "power domain addresses quoted");
    check(TB_AXIS_X_MAX == 10800u && TB_AXIS_Y_MAX == 24000u, "odin reports a ten times panel space");
    check(TB_AXIS_SCALE * TB_PANEL_X == TB_AXIS_X_MAX && TB_AXIS_SCALE * TB_PANEL_Y == TB_AXIS_Y_MAX,
          "axis space is exactly ten times the panel geometry");
    check(TB_SUPER_RESOLUTION == 1 && TB_FW_NAME[0] == 's', "super resolution and firmware name present");

    /* Backlight DCS scaling: clamps at both ends and is monotonic. */
    check(db_backlight_to_dcs(0) == 0, "below minimum reads zero");
    check(db_backlight_to_dcs(DB_BL_MIN) == 0, "at minimum reads zero");
    check(db_backlight_to_dcs(DB_BL_MAX) == 255, "at maximum reads full");
    check(db_backlight_to_dcs(DB_BL_MAX + 100) == 255, "above maximum clamps");
    check(db_backlight_to_dcs(1000) < db_backlight_to_dcs(3000), "brightness mapping is monotonic");

    /* Scanout capacity derived from the vendor splash region. */
    uint32_t frame = DB_WIDTH * DB_HEIGHT * DB_STRIDE_BYTES_PER_PIXEL;
    check(frame == 10368000u, "one RGBA frame");
    check(DB_SPLASH_SIZE / frame == 3u, "splash holds three frames");
    check(db_lines_for_buffers(3) == 3, "three-buffer chain allowed");
    check(db_lines_for_buffers(4) == 0, "four-buffer chain refused");

    check(db_reported_inputs_reviewed() == 0, "display porch values still unreviewed");

    if (failures) { printf("%d check(s) failed\n", failures); return 1; }
    printf("odin board facts: all checks passed\n");
    return 0;
}

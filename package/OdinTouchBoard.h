// SPDX-License-Identifier: BSD-2-Clause-Patent
// odin (SM8350) touch controller board facts and the pure helpers around them.
//
// Nothing here touches hardware: OdinTouchProbe.c owns the MMIO, this file states the
// board. Every constant carries its source and a verification mark:
//   [V] read directly by this port from a vendor file quoted below
//   [R] reported by the extraction pass over the same tree, not yet reproduced line by line
// Source tree: Inkypen79/kernel_xiaomi_odin @ lineage-23.2 (a8182d2e0fe29a8fbd78fae66a6b1818a5df205f),
// arch/arm64/boot/dts/vendor/qcom/{odin-sm8350.dtsi, lahaina-qupv3.dtsi, lahaina.dtsi, odin-pinctrl.dtsi}.
//
// Controller: FocalTech over SPI, compatible "st,spi" (NOT the Novatek NT36532 protocol of
// the catalog's ShengNovatekTouch). A FtsProtocol implementation is required; the transport
// contract is the nvt_bus-style full-duplex xfer plus delay callback from docs/porting/input.
#ifndef ODIN_TOUCH_BOARD_H
#define ODIN_TOUCH_BOARD_H
#include <stdint.h>

/* ---- serial engine and its bus ------------------------------------------------------ */
#define TB_SE_BASE 0x00a8c000ULL   /* [V] lahaina-qupv3.dtsi:570 spi@a8c000 reg = <0xa8c000 0x4000> */
#define TB_SE_SIZE 0x4000ULL       /* [V] same */
#define TB_SE_NAME "qupv3_se11_spi"/* [V] label on the same line */
#define TB_WRAPPER_BASE 0x00ac0000ULL /* [V] lahaina-qupv3.dtsi:420 qupv3_1_geni_se@ac0000 */
#define TB_WRAPPER_SIZE 0x2000ULL  /* [V] reg of that node */
#define TB_SE_IRQ 356              /* [V] lahaina-qupv3.dtsi:583 interrupts = <GIC_SPI 356 ...> */
#define TB_SE_SPI_MAX_HZ 50000000u /* [V] bus capability, line 584 */
#define TB_DEV_SPI_HZ 7000000u     /* [V] odin-sm8350.dtsi:112 spi-max-frequency of fts@0 */
#define TB_SE_CLOCKS "se-clk, m-ahb, s-ahb" /* [V] lines 576-579 */
/* GCC clock ids the SE needs. These are enum names from dt-bindings/clock, not offsets; the
 * register translation must come from gcc-lahaina.c (see REQUIRED below). [V] the names:
 * GCC_QUPV3_WRAP1_S3_CLK (yes, S3 for SE11), GCC_QUPV3_WRAP_1_M_AHB_CLK, GCC_QUPV3_WRAP_1_S_AHB_CLK */
#define TB_SE_CLK_NAME "GCC_QUPV3_WRAP1_S3_CLK"
#define TB_M_AHB_CLK_NAME "GCC_QUPV3_WRAP_1_M_AHB_CLK"
#define TB_S_AHB_CLK_NAME "GCC_QUPV3_WRAP_1_S_AHB_CLK"
/* REQUIRED: GCC base, the vote/halt offsets for those three clocks and the SE RCG layout for
 * SM8350. The SM8550 port uses GCC 0x100000 with enable_reg 0x52008 and per-clock halt
 * offsets; none of that is valid here until quoted from gcc-lahaina.c. */
#define TB_GCC_BASE 0x00000000ULL  /* REQUIRED */
/* GPI DMA for this SE, from lines 587-589: dmas = <&gpi_dma1 0 3 1 64 0>, <&gpi_dma1 1 3 1 64 0>;
 * tx and rx, controller gpi_dma1, SE index 3 in that wrapper. */
#define TB_GPI_CTRL 1              /* [V] gpi_dma1 */
#define TB_GPI_SE 3                /* [V] third argument of both dmas cells */
#define TB_GPI_TX_CH 0
#define TB_GPI_RX_CH 1

/* ---- controller pins and supplies --------------------------------------------------- */
#define TB_GPIO_IRQ 23             /* [V] odin-sm8350.dtsi:87 interrupts = <23 0x2008>, fts,irq-gpio */
#define TB_GPIO_IRQ_FLAGS 0x2008u  /* [V] same: falling edge with pull-up encoding */
#define TB_GPIO_RESET 22           /* [V] odin-sm8350.dtsi:202-211 ts_reset_suspend drives gpio22 */
#define TB_DRIVE_2MA 2             /* [V] odin-pinctrl.dtsi:211 drive-strength = <2> on gpio22/23 */
#define TB_SUSPEND_MUX "gpio"      /* [V] ts_reset_suspend / ts_int_suspend mux function */
/* REQUIRED: the four SPI lines. pinctrl-0 of the SE is the group qupv3_se11_spi_active
 * (lahaina-qupv3.dtsi:581); that group's pin numbers are defined in the lahaina pinctrl
 * table, which this port has not read yet. Do not reuse the SM8550 numbers (44..47). */
#define TB_GPIO_SPI_MISO 0         /* REQUIRED */
#define TB_GPIO_SPI_MOSI 0         /* REQUIRED */
#define TB_GPIO_SPI_CLK 0          /* REQUIRED */
#define TB_GPIO_SPI_CS 0           /* REQUIRED */
#define TB_AVDD_GPIO 132           /* [V] touch_avddsource_vreg, xiaomi-sm8350-common.dtsi:79-86 */
#define TB_VDD_RAIL "L2C"          /* [V] odin-sm8350.dtsi:93 vdd-supply = <&L2C>, 1800000 uV */

/* ---- TLMM --------------------------------------------------------------------------- */
#define TB_TLMM_BASE 0x0f000000ULL /* [V] lahaina.dtsi:2124 tlmm: pinctrl@f000000 (SM8550 uses
                                    * 0xf100000; do not copy that value) */
/* REQUIRED: per-pin register stride, mux bit/width, drive-strength bits and the function
 * slot index for the SPI group on SM8350. Quote from drivers/pinctrl/qcom/pinctrl-msm.c
 * plus the lahaina pingroup table before enabling tb_tlmm_* below. */
#define TB_GPIO_STRIDE 0x1000u     /* UNVERIFIED for SM8350, mirrors the SM8550 port */

/* ---- panel coupling --------------------------------------------------------------- */
#define TB_PANEL_X 1080            /* [V] display/dsi-panel-k8-42-02-0a-dsc-cmd.dtsi timing@0 */
#define TB_PANEL_Y 2400            /* [V] same */
#define TB_TE_GPIO 82              /* [V] xiaomi-sm8350-common.dtsi:279-288 TE <&tlmm 82 0> */
#define TB_PANEL_RESET_GPIO 24     /* [V] same file, reset <&tlmm 24 0> */
#define TB_MATRIX_X 0              /* REQUIRED: fts,* dead/edge zone filter arrays encode the
                                    * sensor matrix; decode them from odin-sm8350.dtsi:130-158
                                    * before publishing coordinates. */
#define TB_MATRIX_Y 0              /* REQUIRED */
#define TB_ORIENTATION 0           /* REQUIRED: portrait-native assumed until measured */

static inline uint32_t tb_tlmm_ctl(unsigned gpio) { return (uint32_t)gpio * TB_GPIO_STRIDE; }
static inline uint32_t tb_tlmm_io(unsigned gpio) { return (uint32_t)gpio * TB_GPIO_STRIDE + 4u; }

/* True when the board facts a probe needs are all present. Callers must refuse to touch
 * hardware while this reports missing inputs, instead of substituting SM8550 values. */
static inline int tb_inputs_complete(void) {
    return TB_GCC_BASE != 0 && TB_GPIO_SPI_MISO != 0 && TB_GPIO_SPI_MOSI != 0 &&
           TB_GPIO_SPI_CLK != 0 && TB_GPIO_SPI_CS != 0 && TB_MATRIX_X != 0 && TB_MATRIX_Y != 0;
}

#endif /* ODIN_TOUCH_BOARD_H */

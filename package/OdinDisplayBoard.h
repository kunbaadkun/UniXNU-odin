// SPDX-License-Identifier: BSD-2-Clause-Patent
// odin (SM8350) display board facts: panel model, timings, DSC parameters, GPIOs, rails and
// the scanout region. Pure data and helpers, no hardware access.
//
// Source tree: Inkypen79/kernel_xiaomi_odin @ lineage-23.2 (a8182d2e0fe29a8fbd78fae66a6b1818a5df205f)
//   display/dsi-panel-k8-42-02-0a-dsc-cmd.dtsi   (1901 lines read for this file)
//   display/lahaina-sde-common.dtsi, display/lahaina-sde-display.dtsi
//   odin-sm8350.dtsi, xiaomi-sm8350-common.dtsi, lahaina.dtsi
// Marks: [V] verified by this port from the named file, [R] reported by the extraction pass
// over the same tree but not reproduced line by line yet.
#ifndef ODIN_DISPLAY_BOARD_H
#define ODIN_DISPLAY_BOARD_H
#include <stdint.h>

/* ---- panel identity ------------------------------------------------------------- */
#define DB_PANEL_NODE "dsi_k8_42_02_0a_dsc_cmd"   /* [V] panel dtsi:2 */
#define DB_PANEL_LABEL "xiaomi 42 02 0a cmd mode dsc dsi panel" /* [V] line 3 */
#define DB_PANEL_MODE_CMD 1                       /* [V] dsi_cmd_mode, line 22 region */
#define DB_PANEL_BPP 24                           /* [V] line 7 */
#define DB_PANEL_PHYS_MM_X 70                     /* [V] line 26 */
#define DB_PANEL_PHYS_MM_Y 154                    /* [V] line 27 */

/* ---- timing modes --------------------------------------------------------------- */
/* The panel is 1080x2400, not the 2560x1080 the marketing sheet implies. All three
 * modes share the horizontal blanking and only change vertical porch. */
#define DB_WIDTH 1080                             /* [V] line 52 */
#define DB_HEIGHT 2400                            /* [V] line 53 */
#define DB_H_FRONT 40                             /* [V] line 54 */
#define DB_H_BACK 20                              /* [V] line 55 */
#define DB_H_PULSE 10                             /* [V] line 56 */
#define DB_CLK_HZ 1100000000u                      /* [V] timing@0 clock-rate */

#define DB_MODE_60_FPS 60                          /* [V] line 51 */
#define DB_MODE_60_V_BACK 2000                     /* [V] line 58 */
#define DB_MODE_60_V_FRONT 2704                    /* [V] line 59 */
#define DB_MODE_60_V_PULSE 2                       /* [V] line 60 */
#define DB_MODE_90_FPS 90                          /* [R] timing@1 */
#define DB_MODE_90_V_BACK 1000                     /* [R] timing@1 */
#define DB_MODE_90_V_FRONT 1336                    /* [R] timing@1 */
#define DB_MODE_120_FPS 120                        /* [R] timing@2 */
#define DB_MODE_120_V_BACK 500                     /* [R] timing@2 */
#define DB_MODE_120_V_FRONT 652                    /* [R] timing@2 */

/* ---- DSC ------------------------------------------------------------------------ */
#define DB_DSC_VERSION 0x11                        /* [V] line 245 */
#define DB_DSC_SCR_VERSION 0x00                    /* [V] line 246 */
#define DB_DSC_SLICE_WIDTH 1080                    /* [V] line 248 */
#define DB_DSC_SLICE_HEIGHT 12                     /* [V] line 247 */
#define DB_DSC_SLICE_PER_PKT 2                     /* [V] line 249 */
#define DB_DSC_BIT_PER_COMPONENT 10                /* [V] line 250 */
#define DB_DSC_BIT_PER_PIXEL 8                      /* [V] line 251 */

/* ---- backlight ------------------------------------------------------------------ */
/* DCS-controlled (no dedicated backlight IC): brightness is written into the panel.
 * The range comes from the odin overlay, so the scale is 0..4093 in panel units. */
#define DB_BL_CONTROL_DCS 1                        /* [R] xiaomi-sm8350-common.dtsi:279-288 */
#define DB_BL_MIN 2                                /* [R] same */
#define DB_BL_MAX 4095                             /* [R] same */
#define DB_BL_SCALE 4095                           /* [V] DCS 0x51 uses 8-bit, so the driver
                                                    * must scale panel units into 0..255 */
static inline uint8_t db_backlight_to_dcs(uint32_t value) {
    if (value <= DB_BL_MIN) return 0;
    if (value >= DB_BL_MAX) return 255;
    return (uint8_t)(((value - DB_BL_MIN) * 255u + (DB_BL_MAX - DB_BL_MIN) / 2) /
                     (DB_BL_MAX - DB_BL_MIN));
}

/* ---- GPIOs ---------------------------------------------------------------------- */
#define DB_TE_GPIO 82                              /* [R] xiaomi-sm8350-common.dtsi:279-288 */
#define DB_RESET_GPIO 24                           /* [R] same; also the pinctrl group with
                                                    * gpio24/42/75/83 (odin-pinctrl.dtsi:4-22) */
#define DB_AVDD_GPIO 12                            /* [R] display_panel_avdd, 5500000 uV fixed,
                                                    * display/lahaina-sde-display.dtsi:22-35 */

/* ---- controller windows --------------------------------------------------------- */
/* [R] display/lahaina-sde-common.dtsi. Not reproduced by this port yet; confirm before the
 * display driver reads them. The kernel side is the SDE driver, the UniXNU path takes the
 * frame over from firmware GOP, so these matter mainly for firmware and timing probes. */
#define DB_MDP_BASE 0x0ae00000ULL
#define DB_MDP_SIZE 0x84000ULL
#define DB_VBIF_BASE 0x0aeb0000ULL
#define DB_VBIF_SIZE 0x2008ULL
#define DB_DSI0_BASE 0x0ae94000ULL
#define DB_DSI0_SIZE 0x400ULL
#define DB_DSI_PHY0_BASE 0x0ae94400ULL
#define DB_DSI_PHY0_SIZE 0x800ULL
#define DB_RSCC_BASE 0x0af20000ULL
#define DB_RSCC_SIZE 0x4d68ULL
#define DB_DSI1_DISABLED 1                         /* [V] odin-sm8350.dtsi:425-427 */

/* ---- scanout ------------------------------------------------------------------- */
/* [V] lahaina.dtsi:484-487 splash_memory: reg = <0x0 0xea600000 0x0 0x02300000>,
 * label "cont_splash_region". 35 MiB covers 1080x2400 RGBA (about 9.9 MiB) with room for
 * two additional buffers, so firmware can keep a triple-buffered scanout in this region. */
#define DB_SPLASH_BASE 0xea600000ULL
#define DB_SPLASH_SIZE 0x02300000ULL

/* Pixel format is a firmware handoff fact, not a vendor DT fact: set it from the GOP mode
 * the firmware publishes and record the observation in the porting record. */
#define DB_STRIDE_BYTES_PER_PIXEL 4                /* assumption, must be observed */

static inline uint32_t db_frame_bytes(uint32_t pixels_per_frame) {
    return pixels_per_frame * DB_STRIDE_BYTES_PER_PIXEL;
}
static inline uint32_t db_lines_for_buffers(uint32_t buffers) {
    /* How many whole frames fit in the splash region; used to bound the swap chain. */
    return (uint32_t)(DB_SPLASH_SIZE / (DB_WIDTH * DB_HEIGHT * DB_STRIDE_BYTES_PER_PIXEL)) >=
                   buffers ? buffers : 0;
}

/* True when every reported [R] value has been reproduced; callers must not claim a mode
 * until the display record cites the file and line for the porch values it uses. */
static inline int db_reported_inputs_reviewed(void) { return 0; }

#endif /* ODIN_DISPLAY_BOARD_H */

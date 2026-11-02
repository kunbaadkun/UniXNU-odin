# Xiaomi Mi MIX 4 (odin, SM8350) — port inputs

Step 1 of [Port a device](https://unixnu.com/porting/steps). Every value below is either
stock-source evidence or an explicit missing input. Hardware addresses and partition
geometry must come from the target board; nothing here is inferred from a similar chip.

Status legend: `confirmed` = read from a source named in the row; `needs-device` = only
obtainable from the board; `needs-port` = work this port must write.

## Corrections

The board codename is **`odin`**, not `huanxian`. Evidence:
`MiCode/Xiaomi_Kernel_OpenSource` README row `odin-r-oss | MIX 4 | Android R |
LA.UM.9.14.r1-16700-LAHAINA.0`, and `odin-sm8350.dtsi` in the SM8350 device-tree tree.
Downstream SoC name is **`lahaina`**. Repositories, files and firmware paths in this port
follow that name.

## Sources of record used instead of the device

No device access was needed for the items marked `quoted` below. They come from the vendor
tree `Inkypen79/kernel_xiaomi_odin` branch `lineage-23.2` (LineageOS-maintained odin kernel,
Linux 5.4, base tag `LA.UM.9.14.r1-16700-LAHAINA.0`), path
`arch/arm64/boot/dts/vendor/qcom/`.

| Fact | Value | Citation |
| --- | --- | --- |
| Board model string | `Odin based on Qualcomm Technologies, Inc SM8350` | odin-sm8350-overlay.dts:7 |
| compatible | `qcom,lahaina-mtp`, `qcom,lahaina`, `qcom,mtp` | odin-sm8350-overlay.dts:8 |
| qcom,board-id | `<0x10008 0>` | odin-sm8350-overlay.dts:9 |
| xiaomi,board-id | `<0x7 0>` | odin-sm8350-overlay.dts:10 |
| CPU affinity | `0x0, 0x100, 0x200, 0x300, 0x400, 0x500, 0x600, 0x700` | lahaina.dtsi:63-207 |
| CPU compatible | all eight are `qcom,kryo` in the vendor tree | lahaina.dtsi:65 |
| freq-domain split | cpu0-3 domain 0, cpu4-6 domain 1, cpu7 domain 2 | lahaina.dtsi:69-207 |
| cpu-release-addr | `<0x0 0x90000000>` on every core | lahaina.dtsi:68 |
| GIC | `arm,gic-v3` at 0x17a00000 len 0x10000; GICR at 0x17a60000 len 0x100000; stride 0x20000; #interrupt-cells = **3**; PPI 9 | lahaina.dtsi interrupt-controller@17a00000 |
| cmd-db | 0x80860000 len 0x20000, `no-map` | lahaina.dtsi memory@80860000 |
| Touch controller | FocalTech `fts@0`, compatible `st,spi`, on `&qupv3_se11_spi`, `reg = <0x0>`, IRQ `<&tlmm 23 0x2008>`, 7 MHz SPI, avdd + `L2C`, panel `<&dsi_k8_42_02_0a_dsc_cmd>` | odin-sm8350.dtsi:81-112 |
| Touch wrapper | `xiaomi_touch`, compatible `xiaomi-touch` | odin-sm8350.dtsi:22-26 |
| Panel | `dsi_k8_42_02_0a_dsc_cmd` (DSC, command mode) | odin-sm8350.dtsi:94 |
| Display supplies | `display_prim_vddi`, `display_prim_vddd` | odin-sm8350.dtsi:36-46 |
| Hall sensor key | `hall_key` on `<&tlmm 80 GPIO_ACTIVE_LOW>` | odin-sm8350.dtsi:12-19 |
| Fingerprint | `goodix,fingerprint`, reset `<&tlmm 39>`, irq `<&tlmm 38>` | odin-sm8350.dtsi:28-32 (out of scope) |
| UFS host | `compatible = "qcom,ufshc"` present | lahaina.dtsi:3039 (address pending) |
| PIL framework | `qcom,pil-tz-generic` / `qcom,pil-tz-scm-pas` nodes, ADSP/SLPI/CDSP rpmsg + QRTR | lahaina.dtsi:2895, 4235-4300, 4408+ |
| SoC include chain | odin → odin-pinctrl + xiaomi-sm8350-common + odin-audio-overlay + camera/odin-sm8350-camera-sensor → lahaina-pmic-overlay + display/lahaina-sde-display-mtp + lahaina-thermal-overlay | odin-sm8350.dtsi:6-9, xiaomi-sm8350-common.dtsi:4-6 |

Two consequences worth noting. Xiaomi built odin on the **MTP** reference base with an
explicit `xiaomi,board-id`, so the platform-id problem that usually blocks BSP drivers is
mild here. And the vendor GIC declares **3-cell** interrupt specifiers while the SM8550 port
declares 4 — that has to be settled against `ArmCpu` before enabling anything, not by
copying the SM8550 value.


| Item | Value | Status | Source |
| --- | --- | --- | --- |
| Codename | `odin` | quoted | MiCode Xiaomi_Kernel_OpenSource README (`odin-r-oss`) |
| Models | 2106118C (CN) / 2106118C0? — verify | needs-device | `ro.product.device`, `ro.product.model` |
| SoC | Qualcomm SM8350-AC (Snapdragon 888 Plus) | confirmed | spec sheet |
| MSM/APQ variant | MSM (integrated X60 modem) | confirmed | 5G device |
| CPU layout | 1x Cortex-X1 (Kryo 680 Prime) + 3x Cortex-A78 (Gold) + 4x Cortex-A78 (Silver) | confirmed | downstream `kona` CPU nodes |
| CPU affinity ids (`reg`) | 0x0, 0x100 .. 0x700 | quoted | lahaina.dtsi:63-207 |
| ARM timer frequency | 19.2 MHz (XBL supplies it; vendor cpus node has no timebase-frequency) | needs-verify | Qualcomm convention, confirm on live DTB |
| GIC | arm,gic-v3 @0x17a00000 (+GICR @0x17a60000, stride 0x20000, 3 cells) | quoted | lahaina.dtsi |
| RAM | 8 GB / 12 GB LPDDR5 by SKU | confirmed | spec sheet |
| Memory base / reserved regions | REQUIRED | needs-device | `/proc/iomem`, `/memblock`, stock DT `/memory` + `reserved-memory` |
| Storage | UFS 3.1, 128/256/512 GB | confirmed | spec sheet |
| UFS controller clocks/phy | REQUIRED | needs-device | downstream `ufshc` node + `qcom,ufshc` props |
| SMMU | arm,mmu-500 (verify generation) | needs-device | `/proc/device-tree/` `iommu@*` compatible |

## Display, input, camera

| Item | Value | Status | Source |
| --- | --- | --- | --- |
| Panel | 6.86 in flexible OLED, 2560x1080, 120 Hz | confirmed | spec sheet |
| Panel driver IC + DSI timings | REQUIRED | needs-device | downstream `qcom,mdss_dsi_*` / panel dtsi |
| Backlight | PWM / DC toggle, PMIC channel REQUIRED | needs-device | panel dtsi `qcom,mdss_fb` + `qcom,bl-pmic` |
| Touch IC + bus | FocalTech `st,spi` on QUPv3 SE11 SPI, IRQ tlmm 23 | quoted | odin-sm8350.dtsi:81-112 |
| Under-panel front camera | present | confirmed | spec sheet — not in scope for this port |
| Fingerprint (ultrasonic) | present | confirmed | not in scope, no Darwin driver |

## Wireless, audio, power

| Item | Value | Status | Source |
| --- | --- | --- | --- |
| Wi-Fi chip | REQUIRED — SM8350 platforms ship WCN6855/6856 (ath11k), not WCN7850 (ath12k) | needs-device | `lspci`/`dmesg`, DT wifi node |
| Bluetooth | REQUIRED (uart/sdio + firmware path) | needs-device | DT + `/sys/firmware/devicetree` |
| Audio | ADSP + WCD codec + SmartPA model REQUIRED | needs-device | `qcom,audio-card` dts node |
| Battery / gauge | 4500 mAh, gauge and charger IC model REQUIRED | needs-device | `qcom,battery` dts, `/sys/class/power_supply` |
| Charging | 120 W proprietary — out of scope, basic charge only | needs-port decision | — |
| PMIC set | PM8350 / PM8350B / PMI632 + RPMh — verify | needs-device | `/proc/device-tree/` pmic nodes |
| Modem (X60) | out of scope for first milestone | needs-port decision | — |

## Software baselines

| Item | Value | Status | Source |
| --- | --- | --- | --- |
| Stock Android | Android 11 -> 12/13/14, MIUI 12.5 up | confirmed | spec sheet / OTA history |
| Kernel | Linux 5.4 (Kona GQI) | needs-device | `uname -r` |
| Firmware versions to pin | `aboot`, `aop`, `tz`, `hyp`, `wpss`, GPU ZAP | needs-device | `/proc/version`, firmware partitions |
| Boot image header version | REQUIRED | needs-device | `unpack_bootimg --info boot.img` |
| Partition geometry / `super` layout | REQUIRED | needs-device | `fastboot getvar all`, `/proc/partitions`, `lpdump` |
| AVB state | unlocked BL + vbmeta verification disabled | needs-device | `fastboot getvar unlocked` |

## Missing-input collection commands

Run these on the device with a working Android shell (adb over USB), and save raw output
into this repository under `facts/`. The DT extraction is the one that unblocks steps 5 and 6.

```sh
# 1. device identity and firmware state
adb shell getprop | grep -E 'product.(device|model|name)|bootloader|build.version'
adb shell cat /proc/device-tree/model /proc/device-tree/compatible
fastboot getvar product; fastboot getvar unlocked; fastboot getvar current-slot

# 2. full live devicetree -> dts (primary hardware evidence)
adb root
adb shell "dtc -I fs -O dts /proc/device-tree" > facts/live-dtb.dts
adb shell cat /proc/iomem > facts/iomem.txt
adb shell cat /proc/meminfo > facts/meminfo.txt
adb shell cat /sys/firmware/memblock/system.map > facts/memblock.txt

# 3. stock partition images for offline DTB/DTBO analysis (do not flash anything yet)
adb shell su -c 'dd if=/dev/block/bootdevice/by-name/dtbo of=/sdcard/dtbo.img'
adb shell su -c 'dd if=/dev/block/bootdevice/by-name/vendor_boot of=/sdcard/vendor_boot.img'
adb shell su -c 'dd if=/dev/block/bootdevice/by-name/boot of=/sdcard/boot.img'
lpdump > facts/super-layout.txt

# 4. peripherals
adb shell dmesg > facts/dmesg.txt
adb shell "ls -R /sys/bus/spi/devices /sys/bus/i2c/devices" > facts/buses.txt
adb shell cat /sys/class/power_supply/*/uevent > facts/power.txt
```

Then extract the panel, touch, Wi-Fi, UFS, SMMU and PMIC nodes from `facts/live-dtb.dts`
into `dts/odin.dts`, and record each substitution in `porting.toml`.

## Shared-support gaps for SM8350 (step 2 result)

The component catalog lists SM8550/`sheng` implementations only. For this board:

| Capability | Catalog entry | Verdict for SM8350 |
| --- | --- | --- |
| GIC + generic timer | `ArmCpu` | reuse, `hardware` scope is GICv3 |
| Device-tree platform expert | `ArmDTPlatform` | reuse |
| XNU loader | `DarwinBoot` | reuse (firmware scope) |
| GOP framebuffer | `GopFramebuffer` | reuse once firmware publishes GOP |
| PM4 encode / firmware HFI | `AdrenoPM4`, `AdrenoFirmware` | partial: PM4 kit covers packet type 4/7, A6xx paths and A660 layouts are `needs-port` |
| GPU kernel driver | `Adreno740` only | **needs-port**: A660 driver component |
| GPU platform ops | `Sm8550Platform` | **needs-port**: `Sm8350Platform` |
| Metal frontend | `AdrenoMetal` | reuse after a working A660 user-client ABI |
| SMMU | `ArmSmmu4K` | verify MMU generation on this board |
| UFS transport | `ShengUfs` (SM8550) | **needs-port**: SM8350 UFS component |
| Touch | `ShengNovatekTouch` (NT36532/SPI) | **needs-port**: after touch IC identification |
| Wi-Fi | `Ath12kWifi` (WCN7850/QCN9274) | **needs-port or new component**: SM8350 ships ath11k-class parts |
| SPI/I2C host | `QcomGeniSpi` | verify GENI revision on SM8350 |
| OS profile | `ipados-17.7.11-21H461` | first target; `arm64e` (26/27) deferred |

## Decisions recorded

- First OS target is `ipados-17.7.11-21H461`, the only profile every needed component lists
  in `os_abi`, and the profile the existing SM8350 ports (`haydn`) run.
- No `UniXNU-sm8350-common` exists upstream, so this port creates it
  (`../UniXNU-sm8350-common`) rather than borrowing SM8550 resources.
- Out of scope for the first milestone: cellular modem, camera pipeline, fingerprint,
  NFC, 120 W charging. Recorded as limits in `porting.toml`.

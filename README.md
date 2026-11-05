# UniXNU-odin

小米 MIX 4（`odin`，SM8350-AC / 骁龙 888+）的 UniXNU 设备仓库，首个系统目标 `ipados-17.7.11-21H461`（arm64e）。

| 文档 | 内容 |
| --- | --- |
| [docs/bringup-zh.md](docs/bringup-zh.md) | 实机准备、无人值守采集、首启与回滚 |
| [FACTS.md](FACTS.md) | 硬件事实、引用来源、推导与仍未取回的输入 |
| [porting.toml](porting.toml) | 13 个结构化移植领域与证据 |
| [board.toml](board.toml) | 板级身份、组件、内核与 ADT 配置 |

## 开机链路

| # | 阶段 | 产物 | 状态 | 位置 |
| --- | --- | --- | --- | --- |
| 0 | 设备输入 | `facts/`、userdata 几何、DRAM、根卷 UUID | 已齐（2026-11-05 实测） | [scripts/collect-device-inputs.sh](scripts/collect-device-inputs.sh) |
| 1 | 共享 SoC 支持 | `UniXNU-sm8350-common@e660225` | 完成 | [feeds.toml](feeds.toml) |
| 2 | 板级仓库与 ADT | `board.toml`、`dts/odin.dts` | 完成（`example = true` 锁住 release） | [board.toml](board.toml) |
| 3 | 依赖解析 | `unixnu.lock` 9 个固定源 | 完成 | [unixnu.lock](unixnu.lock) |
| 4 | 固件 | `SILICIUM_UEFI.fd` | 板级输入齐全（`Binaries/odin` 94 模块、`odin.toml`、BootShim、mkbootimg、`DSDT.aml` 撰写并逐描述符核对），预检五条全绿；未编译：只差把 Mu 树铺在 `odinPkg` 外围 | [uefi-odin](https://github.com/qine233/uefi-odin) |
| 5 | 内核 | `odin_defconfig` + 60 个补丁 | 预检通过到构建边界 | [configs/odin_defconfig](configs/odin_defconfig) |
| 6 | 根文件系统 | `userdata-root.img` | 未构建：等内核与固件产物 | [docs/bringup-zh.md](docs/bringup-zh.md) |
| 7 | 首启 | `fastboot boot boot.img` | 未开始 | [docs/bringup-zh.md](docs/bringup-zh.md) |

## 子系统进度

状态口径：`源码` 已写、`主机` 主机测试通过、`设备` 实机验证通过。

| 子系统 | 实现 | 主机 | 设备 | 主要缺口 |
| --- | --- | --- | --- | --- |
| UFS 传输层 | `OdinUfsTransport.c` | 通过 | 未验证 | 实机 UTRD/门铃时序 |
| UFS SMMU 接管 | `OdinUfsSmmu.c` | 通过 | 未验证 | 需要 SM8350 组件承载（任务 15） |
| UFS 内核组件 | 未开始 | — | — | `ShengUfs` 是 SM8550 专用，需 fork |
| GCC 时钟 | `OdinClocks.c` | 通过 | 未验证 | 分支族已确认，缺上机读数 |
| 电源轨 | `OdinPowerBoard.c` | 通过 | 未验证 | PMIC 写入路径（RPMh/SPMI）未实现 |
| 面板上下电 | `OdinPowerBoard.c` | 通过 | 未验证 | k8 供电序列已转录 |
| DSI 背光 | `OdinDisplayBacklight.c` | 通过 | 未验证 | DCS 写通道在固件侧 |
| 触摸 SPI 总线 | `OdinTouchBus.c` | 通过 | 未验证 | GENI SE11 实机握手 |
| FocalTech 协议 | `FtsProtocol.c` | 通过 | 未验证 | 实际 IC 型号与 `.ftb` 固件 |
| 触摸管线/上报 | `OdinTouchPipeline.c`、`OdinTouchReport.c` | 通过 | 未验证 | 屏幕方向需实测 |
| GPU PM4 构造 | `OdinGpuPm4.c` | 通过 | 未验证 | 真实 ringbuffer 提交 |
| GPU 电源与时钟 | `OdinGpuPowerBoard.c` | 通过 | 未验证 | GDSC 切换后实测读数 |
| GPU GMU 启动 | 未开始 | — | — | 任务 13：`a6xx_gmu.c` 序列 |
| 固件 ACPI | `uefi-odin/ACPI` | 清单完成 | — | `odin/DSDT.aml` 只能从本机取 |
| 网络 | 未开始 | — | — | QCA6490 走 PCIe0；组件不存在 |
| 音频 | 未开始 | — | — | 不在首启里程碑 |
| CPU / SMP | 8 核补丁 | 干跑通过 | 未验证 | 实机接入次核 |

## 设备实测

2026-11-05 与 11-06，本机 11b5d7c3；正式版 shell 被 SELinux 拦截，改用一次性 `fastboot boot` recovery 只读采集，不写任何分区。

| 项 | 实测值 | 用途 |
| --- | --- | --- |
| 机型 / ROM | 2106118C，`missi:17/CP2A.260605.016`，user，bootloader 已解锁 | 身份 |
| eUFS | Samsung KLUEG8UHDC-B0E1 rev 0200，逻辑块 4096 B | 存储 |
| userdata | sda33，4K LBA 2967552..61844474（58876923 块） | `board.toml [userdata]` |
| boot_a | sde12，192 MiB，sha256 `e0c67f73…` | 回滚备份 |
| DRAM | 8 GB SKU；DT 7.897 GiB（8 GiB 窗口内），MemTotal 7378824 kB | ADT 单段 8 GiB |
| 面板 | `qcom,mdss_dsi_k8_42_02_0a_dsc_cmd`，`mi,panel-id <0x4b38 0x420200>`，1 片/包 | 面板 XML 与 DSC |
| xbl_a | 8 MiB，sha256 `14ef0bd6…`，内含 2564096 B 的 EDK II 卷（偏移 0x93000） | `Binaries/odin` 来源 |
| boot 头 | `header_version = 3`（偏移 40 的 u32），kernel/tags/page 字段在 v3 移到 vendor_boot | `board.toml [bootimg]` |
| 根卷 UUID | 04769D26-2CA0-4825-B443-E2E5F88300F2（IPSW System 卷） | `board.toml [payload.adt]` |
| 采集方法 | `fastboot boot twrp-3.7.0_11-0-odinx.img` 后 root adb 读取；UUID 用 `diskutil apfs list` | [FACTS.md](FACTS.md) |

## 主机测试

```sh
sh package/run-tests.sh
```

| 套件 | 固定的事实 |
| --- | --- |
| `board-facts` | UFS/ICE/HWKM/PHY 地址、lane、流 ID、IRQ、布局与门控 |
| `touch-bus` | GENI SE11 的 FIFO/DMA 计数与引脚控制 |
| `fts-protocol` | 逐字节命令帧、ready 事件整字节比较、错误传播 |
| `clocks` | GCC 分支族与 GPU 源时钟投票位 |
| `reservations` | 保留区表与 splash 区间 |
| `touch-report` | 报文到面板坐标，10 指上限与掌压过滤 |
| `touch-pipeline` | 上电顺序、`A0` 扫描模式、批量事件与重初始化 |
| `display-bl` | 0x51 两字节序、反相 DBV、首帧延迟、范围检查 |
| `gpu-pm4` | type-3/4/7 编码、保护模式配对、ME_INIT 长度 |
| `power-board` | 8 条电源轨、父轨约束、面板 k8 序列 |
| `gpu-power` | 分阶段上电、投票位、GDSC 状态判定 |
| `ufs-transport` | UTRD 字段、响应头、adopt 顺序、失败隔离 |
| `ufs-smmu` | SMR/S2CR/CBAR 规划、接管复位、拒绝路径 |

## 闸门

| 闸门 | 当前值 | 解除条件 | 位置 |
| --- | --- | --- | --- |
| `example` | `true` | 实机首启有设备证据 | `board.toml [board]` |
| `unique_chip_id` | `required` | 每次构建用 `--unique-chip-id` 传入，不入库 | `board.toml [payload.adt]` |
| `root_match_volume_uuid` | 已设（04769D26…） | 已满足：IPSW 的 System 卷 | `board.toml [payload.adt]` |
| `boot-manifest-hash` | 已设（开发期 SHA-384） | 生产切到 `CONFIG_XNU_OWNER_BOOT_MANIFEST` | `board.toml [adt.chosen.bytes]` |
| `CONFIG_XNU_NATIVE_UFS` | 未设 | SM8350 UFS 组件可编译 | `configs/odin_defconfig` |
| `CONFIG_XNU_NATIVE_ADRENO` | 未设 | A660 驱动组件可编译 | `configs/odin_defconfig` |
| `[userdata]` 几何 | 已填（2967552..61844474） | 2026-11-05 实测，重分区后需重测 | `board.toml` |

运行期门控（任一不满足即拒绝，不会带病继续）：

| 门控 | 作用 |
| --- | --- |
| `ub_transport_ready()` | UFS 控制器时钟分支允许传输 |
| `ub_geometry_ready()` | UFS 几何已由板级常量填充 |
| `ub_windows_open()` | SMMU 窗口可用 |
| `opb_enable()` | 子轨必须等待 `pm8350_s12` 父轨 |
| `otp_start()` | 控制器未完成 bring-up 时拒绝扫描 |
| `ogp_branch_on()` | GPU 上电按 AHB→CX→GX→GPU→SMMU 顺序 |

## 缺口

| 缺口 | 只来自设备的原因 | 获取方式 |
| --- | --- | --- |
| Mu-Silicium 树本体 | 板级仓库只放 odin 的差异：`odin.toml`、BootShim、mkbootimg、`DSDT.asl/.aml`、子模块与 package 路径都已补齐 | 把 Mu 检出铺在 `uefi-odin/Platforms/Xiaomi/odinPkg` 外围，再 `--uefi ../uefi-odin` 构建 |
| `.ftb` 刷写后的回读 | 固件文件已取到（`facts/st_fts_k8.ftb`），但写入需要真机 flash | 首次刷写运行时观察 |
| 触摸方向 | 板上没有 rotation 属性 | 实机四角点按 |
| 零售固件 URL/哈希 | MIX 4 只发中国区包（`CNXM`），官方列 MD5 不列 SHA-256，CDN 无法确认对应版本的地址 | 确认后写入 `board.toml [firmware.image]`；`[firmware] preflight` 已按文档顺序就位，取到即生效 |

## 构建与检查

| 目的 | 命令 | 期望 |
| --- | --- | --- |
| 主机测试 | `sh package/run-tests.sh` | 13 行 `all checks passed` |
| CI 主机测试 | `.github/workflows/host-tests.yml` | 每次 push 重跑同一套件 |
| 移植记录 | `python3.13 ../UniXNU/scripts/porting-record.py check --device .` | `odin: 13 structured areas checked` |
| 结构预检 | 临时副本中 `example=false` 后 `scripts/package.sh --check --os ipados-17.7.11-21H461` | `check done: 60 patches` |
| 设备采集 | `scripts/collect-device-inputs.sh` | 退出码 0，打印 LBA 区间 |
| UEFI 二进制生成 | `UNIXNU_UEFI=../uefi-odin python3 scripts/import-odin-uefi.py --image facts/xbl_a.img` | `94 AArch64 modules; 51 raw files` |
| 板级预检（`[firmware] preflight` 五条） | `UNIXNU_UEFI=../uefi-odin python3 scripts/download-odin-firmware.py && python3 scripts/extract-odin-firmware.py --delete-archive && python3 scripts/import-odin-uefi.py && python3 scripts/check-odin-firmware.py && python3 scripts/check-odin-dsdt.py --require` | 五条都退出 0，末行 `check-odin-dsdt: 16 devices (8 CPUs, 8 peripherals), 18 register windows and 5 interrupts verified`；未钉住归档时前两条如实报告走本机 dump |
| DSDT 复核（单独跑） | `python3 scripts/check-odin-dsdt.py` | 无 acpica 或无 `facts/` 时打印 `skipped` 并退出 0；有则重编译、对照设备树、验证 round trip |
| 完整打包 | `scripts/package.sh --os 17 --uefi ../uefi-odin` | 被 `example = true` 拒绝，直到首启有证据 |

主机 `python3` 为 3.9 时没有 `tomllib`，用 `/opt/homebrew/bin/python3.13` 或按
[docs/bringup-zh.md](docs/bringup-zh.md) 建立 PATH 替身。

## 范围外（首启里程碑）

蜂窝基带、相机、屏下指纹、NFC、120 W 充电。

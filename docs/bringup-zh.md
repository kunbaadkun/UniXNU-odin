# odin 实机准备与无人值守操作手册

适用：小米 MIX 4（`odin`，SM8350-AC）。本文只覆盖“把实机必需输入取回来”和“把首启前的检查跑完”，
不代替 [UniXNU 移植文档](https://unixnu.com/porting/)。硬件依据与推导过程见 [FACTS.md](../FACTS.md)。

## 红线

| 项 | 规则 |
| --- | --- |
| 设备 | 只操作自有设备；引导器未解锁时先走官方解锁流程 |
| 刷写范围 | 只写 `boot` 与 `userdata`；`persist`、`modem`、`misc`、`xbl` 等分区不动 |
| 不入库 | `Binaries/odin`、`DSDT.aml`、`.ftb`、`facts/`、`UNIXNU_UNIQUE_CHIP_ID` 永不提交 |
| 身份 | 采集脚本会核对 `ro.product.device`，不是 `odin` 直接拒绝（已实测会拒绝 `clover`） |
| 回滚 | 首次 `fastboot boot` 前，把本机 `boot` 分区原样备份到仓库外 |

## 阶段与命令

| 阶段 | 命令 | 期望 | 失败时 |
| --- | --- | --- | --- |
| A 设备输入 | `scripts/collect-device-inputs.sh` | 退出码 0，打印 `first_lba/last_lba` | 退出码 2：换有 root 的 Android 或 recovery 再跑 |
| B 根卷 UUID | 见下文“根卷 UUID” | 36 字符 UUID | UUID 必须属于所选 IPSW 的 OS 卷 |
| C 内核与用户态输入 | `scripts/package.sh --check --os 17` | 见下文“预检” | 按提示补齐 `board.toml` |
| D 固件输入 | 见 [uefi-odin PORTING](https://github.com/qine233/uefi-odin/blob/main/Platforms/Xiaomi/odinPkg/PORTING-odin.md) | `Binaries/odin/`、`odin/DSDT.aml` 就位 | 缺 `Binaries/odin` 时固件不可编译 |
| E 首次实机 | `fastboot boot out/.../boot.img` | 固件菜单/串口输出 | 记录最后输出后回 bootloader |

## A. 采集设备输入

```sh
adb devices                       # 必须只有一个设备，且就是 odin
scripts/collect-device-inputs.sh
```

脚本只读，写出下列文件（`facts/` 已在 `.gitignore` 中）：

| 文件 | 内容 | 用途 |
| --- | --- | --- |
| `userdata-geometry.txt` | 块节点、512 字节单位 start/size、换算后的 4096 字节 LBA | 填 `board.toml [userdata]` |
| `dt-memory.txt` | `memory@80000000/reg` 的原始 32 位字 | 确认 DRAM 容量，改 `dts/odin.dts` |
| `by-name.txt`、`partitions.txt` | 分区表 | 核对 GUID/分区布局 |
| `ufs-identity.txt` | UFS 厂商/型号/版本 | 确认 UFS 3.1 与 2 lane |
| `meminfo.txt`、`iomem.txt` | 内核视角的内存 | 与保留区表交叉核对 |
| `dmesg.txt` | 启动日志 | 查 `qca6490`、`fts`、`ufshcd` 实际绑定 |
| `live-dtb.dts` | 设备上的实时设备树（有 `dtc` 时） | 最强的板级证据 |
| `cmdline.txt` | 内核命令行 | 核对 `earlycon` 地址 |

需要手填的只有一项：

```toml
[userdata]
first_lba = <脚本输出>
last_lba = <脚本输出>
lba_bytes = 4096
```

若脚本提示未对齐 4096，不要填入；先查 `logical_block_size` 与分区表。

## 根卷 UUID

在 macOS 上，从所选 IPSW 里解出 OS 磁盘镜像并挂载：

```sh
diskutil apfs list            # 找到该镜像容器下的 Root 卷，抄 Volume UUID
```

写入 `board.toml`：

```toml
[payload.adt]
root_match_volume_uuid = "<UUID>"
```

它是文件派生值，不需要设备。改完必须重新生成 payload 与 boot 镜像。

## DRAM 容量

XBL 通过设备树传出，`MemTotal` 是内核扣除保留区后的值，不能直接用。

| SKU | `dt-memory.txt` 应为 | `dts/odin.dts` 的 `reg` |
| --- | --- | --- |
| 8 GB | `80000000 00000000 00000002 00000000` | `<0 0x80000000 0x2 0x0>`（现值） |
| 12 GB | 第二对 32 位字为 `0x3` | 改为 `<0 0x80000000 0x3 0x0>` |

`hyp_mem` 在 `0x80000000/0x600000`，可用窗口不等于整段，但 ADT 只发布一个连续内存节点，
保留区由保留区表单独表达。

## 固件输入（不可入库）

| 输入 | 来源 | 放置位置 |
| --- | --- | --- |
| `Binaries/odin/QcomPkg/Drivers/*.inf` | 本机 stock UEFI/FV 提取 | 固件检出目录内 |
| `odin/DSDT.aml` + `Decompiled/DSDT.dsl` | `adb pull /sys/firmware/acpi/tables/DSDT`，或解 FV | `uefi-odin/ACPI/Platforms/Xiaomi/odin/`（仅本地） |
| `RawFiles/Panel_k8_42_02_0a_dsc_*.xml` | 由供应商面板描述生成 | `Binaries/odin/RawFiles/` |
| 零售固件包 URL 与哈希 | 官方发布页 | `board.toml [firmware.image]` |
| `.ftb` 触摸固件 | 供应商 `firmware` 分区 | 只在刷写时读取，不入库 |

DSDT 的完整流程（含 `iasl -d` 与回编译校验）见 [uefi-odin/ACPI/README.md](https://github.com/qine233/uefi-odin/blob/main/ACPI/README.md)。

## 预检

主机 `python3` 若是 3.9（无 `tomllib`），先做一个 3.13 的替身：

```sh
mkdir -p "$TMPDIR/pybin"
ln -sf /opt/homebrew/bin/python3.13 "$TMPDIR/pybin/python3"
export PATH="$TMPDIR/pybin:$PATH"
```

已提交的板子 `example = true`，直接跑会被正确拒绝：

```sh
scripts/package.sh --check --os 17
# unixnu: ... is an EXAMPLE device repository (example = true in board.toml)
```

结构预检要在临时副本里抬掉该标志，不要改工作区：

```sh
cp -R . ../UniXNU-odin-probe
sed -i '' 's/^example = true/example = false/' ../UniXNU-odin-probe/board.toml
(cd ../UniXNU-odin-probe && scripts/package.sh --check --os ipados-17.7.11-21H461)
# 期望：check done: 60 patches, configuration odin_defconfig, OS ipados-17.7.11-21H461
rm -rf ../UniXNU-odin-probe
```

## 主机测试与记录

```sh
sh package/run-tests.sh
# 13 行 "...: all checks passed"

python3.13 ../UniXNU/scripts/porting-record.py check --device .
# odin: 13 structured areas checked
```

## 首次实机

1. 备份原 `boot`：

   ```sh
   adb shell su -c 'dd if=/dev/block/by-name/boot of=/sdcard/boot-stock.img'
   adb pull /sdcard/boot-stock.img ~/odin-boot-stock.img
   ```

2. 进 bootloader 确认身份：

   ```sh
   adb reboot bootloader
   fastboot devices
   fastboot getvar product          # 必须为 odin
   fastboot getvar unlocked         # 必须为 yes
   ```

3. 一次性启动，不写分区：

   ```sh
   fastboot boot out/odin/ipados-17.7.11-21H461/<config>/boot/boot.img
   ```

4. 失败时：长按电源回 bootloader，`fastboot reboot bootloader`，保留最后的固件/串口输出。
   回滚不需要刷机——`fastboot boot` 不修改分区。

串口与日志结论落点：`FACTS.md` 的 “Verification actually run”；每条设备证据带 40 位 revision
写进 `porting.toml`，状态从 `host-verified` 升到 `device-verified`。

## 采集结果对照表

| 采集项 | 写入位置 | 校验 |
| --- | --- | --- |
| userdata 几何 | `board.toml [userdata]` | 8 字节对齐；`userdata.py --dry-run` 容量不超分区 |
| 根卷 UUID | `board.toml [payload.adt]` | `./unixnu status --json` 的 ADT 里出现 `root-matching` |
| DRAM | `dts/odin.dts` memory `reg` | `dtc -I fs` 后与设备树一致 |
| UFS 型号 | `FACTS.md` | 与 `OdinUfsBoard.h` 的 2 lane / 0xE0 一致 |
| Wi-Fi | `FACTS.md` | dmesg 出现 `qca6490`，不是 `wil6210` |
| 触摸方向 | `FACTS.md` | 实机点按四角与实际坐标比对 |

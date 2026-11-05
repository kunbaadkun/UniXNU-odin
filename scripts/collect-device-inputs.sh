#!/bin/sh
# Collect the inputs that only this unit can supply, and print the board.toml lines they fill.
# Reads only: no partition is written and nothing is flashed. Raw output goes to facts/, which is
# ignored by git; the derived numbers go into board.toml by hand.
#
#   scripts/collect-device-inputs.sh            # adb must see the odin unit
#
# Exit status: 0 complete, 2 partial (device visible but a block node was not readable), 1 refused.
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
facts=$repo/facts
mkdir -p "$facts"

say() { printf '%s\n' "$*"; }
die() { printf 'collect: %s\n' "$*" >&2; exit 1; }

command -v adb >/dev/null 2>&1 || die "adb is not installed"
adb get-state >/dev/null 2>&1 || die "adb sees no device; connect odin over USB"

# The only device this repository describes. A different product means a different GPT, DRAM size
# and panel; collecting it would write plausible numbers into the wrong board.
product=$(adb shell getprop ro.product.device 2>/dev/null | tr -d '\r')
[ "$product" = "odin" ] || die "connected device reports product '${product:-unknown}', not odin; nothing collected"

model=$(adb shell getprop ro.product.model | tr -d '\r')
sku=$(adb shell getprop ro.boot.hardware.sku | tr -d '\r')
release=$(adb shell getprop ro.build.version.release | tr -d '\r')
say "collect: ${model:-?} (${product}), sku '${sku}', Android ${release}"

sh_out() { adb shell "$1" 2>/dev/null | tr -d '\r' || true; }
save() { sh_out "$1" > "$facts/$2"; }

save 'cat /proc/cmdline' cmdline.txt
save 'cat /proc/meminfo' meminfo.txt
save 'cat /proc/iomem' iomem.txt
save 'cat /proc/partitions' partitions.txt
save 'ls -l /dev/block/by-name' by-name.txt
save 'cat /sys/class/scsi_device/*/device/vendor /sys/class/scsi_device/*/device/model /sys/class/scsi_device/*/device/rev' ufs-identity.txt
save 'cat /sys/firmware/devicetree/base/model' dt-model.txt
save 'cat /sys/firmware/devicetree/base/compatible' dt-compatible.txt
save 'od -An -tx4 /sys/firmware/devicetree/base/memory@80000000/reg' dt-memory.txt
save 'dmesg' dmesg.txt

# A live device tree is the strongest hardware evidence, but dtc is absent from most Android
# builds. When it is present, keep the text; otherwise the runbook says how to get it offline.
if adb shell 'command -v dtc' 2>/dev/null | grep -q .; then
    sh_out 'dtc -I fs -O dts /sys/firmware/devicetree/base' > "$facts/live-dtb.dts" || true
    say "collect: live device tree -> facts/live-dtb.dts"
fi

# userdata geometry. The symlink resolves to the block node; start/size are in 512-byte units and
# must both divide by eight for the 4096-byte LBA the ADT and userdata.py use.
status=0
link=$(sh_out 'readlink -f /dev/block/by-name/userdata')
if [ -z "$link" ]; then
    adb root >/dev/null 2>&1 || true
    sleep 1
    link=$(sh_out 'readlink -f /dev/block/by-name/userdata')
fi
if [ -z "$link" ]; then
    say "collect: cannot resolve /dev/block/by-name/userdata; run on a rooted build (adb root or su)"
    status=2
else
    node=${link##*/}
    start=$(sh_out "cat /sys/class/block/$node/start")
    size=$(sh_out "cat /sys/class/block/$node/size")
    disk=$(printf '%s\n' "$node" | sed 's/[0-9][0-9]*$//')
    [ "$disk" = "$node" ] && disk=$(printf '%s\n' "$node" | sed 's/-[0-9][0-9]*$//')
    lbs=$(sh_out "cat /sys/class/block/$disk/queue/logical_block_size")
    if [ -z "$start" ] || [ -z "$size" ]; then
        say "collect: $node exists but start/size are unreadable"
        status=2
    else
        first=$((start / 8))
        last=$(((start + size) / 8 - 1))
        {
            printf 'node %s\n' "$node"
            printf 'start_512 %s\n' "$start"
            printf 'size_512 %s\n' "$size"
            printf 'logical_block_size %s\n' "${lbs:-unknown}"
            printf 'first_lba %s\n' "$first"
            printf 'last_lba %s\n' "$last"
            printf 'lba_bytes 4096\n'
        } > "$facts/userdata-geometry.txt"
        say ""
        say "userdata        $node  start=$start size=$size (512-byte units, logical block ${lbs:-?})"
        if [ $((start % 8)) -ne 0 ] || [ $((size % 8)) -ne 0 ]; then
            say "WARNING: not aligned to 4096 bytes; do not copy these into board.toml"
        fi
        say ""
        say "board.toml:"
        say "[userdata]"
        say "first_lba = $first"
        say "last_lba = $last"
        say "lba_bytes = 4096"
    fi
fi

dram=$(sh_out 'grep MemTotal /proc/meminfo' | tr -s ' ')
say ""
say "DRAM            ${dram:-unreadable (MemTotal in /proc/meminfo)}"
say "memory node     $(sh_out 'od -An -tx4 /sys/firmware/devicetree/base/memory@80000000/reg')"
say "                (base and size as XBL passes them; MemTotal is after kernel reservations)"
say "meminfo, iomem, partitions, by-name, UFS identity and the device tree are in facts/"
exit $status

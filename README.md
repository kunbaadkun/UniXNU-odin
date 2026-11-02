# UniXNU-huanxian

Device repository for the **Xiaomi Mi MIX 4** (`huanxian`, Qualcomm SM8350 / Snapdragon 888+)
targeting `ipados-17.7.11-21H461` through UniXNU.

Read [FACTS.md](FACTS.md) first: it is the step-1 hardware inventory, the list of inputs that
still need the board, and the shared-support gap analysis for SM8350.

## Current state

| Step | Status |
| --- | --- |
| 1 Collect device inputs | Skeleton complete; on-device extraction pending (`facts/` empty) |
| 2 Choose shared support | `UniXNU-sm8350-common` created by this port; commit not pinned |
| 3 Create device repository | Scaffolded from the template, `REQUIRED_` inputs open, `board.example` still true |
| 4 Resolve and inspect | Not run against a pinned SoC commit yet |
| 5 Hardware description and firmware | `uefi-huanxian` not created |
| 6 Driver adaptation | Blocked on four SM8350 components (GPU, GPU platform ops, UFS, input/Wi-Fi) |
| 7 Build and boot | Blocked on steps 4-6 |
| 8 Complete and publish | Blocked |

The component catalog ships SM8550/`sheng` implementations for GPU (`Adreno740`,
`Sm8550Platform`), storage (`ShengUfs`), touch (`ShengNovatekTouch`) and Wi-Fi
(`Ath12kWifi`). None covers SM8350 hardware, so those four are port work rather than
selection choices. See FACTS.md for the full table.

## Out of scope for the first milestone

Cellular modem, camera pipeline, under-display fingerprint, NFC and 120 W charging.

## Build

Once the SoC commit is pinned and the firmware repository exists:

```sh
scripts/package.sh --check --os 17
scripts/package.sh --os 17 --uefi ../uefi-huanxian
```

From the main UniXNU checkout, the record check is:

```sh
python3 scripts/porting-record.py check --device ../UniXNU-huanxian
```

Follow [Port a device](https://unixnu.com/porting/) in order; this repository is not a
shortcut past any of its steps.

# Wi-Fi and Bluetooth (Qualcomm QCC2072)

Wi-Fi uses ath12k. Bluetooth runs over UART14 with `hci_uart`. Both radios work on the stable kernel. The open problem in this area is Wi-Fi during sleep, covered in [sleep and power](08-sleep-power.md).

## 1. Bluetooth controller identified as QCC2072

| | |
|---|---|
| **Status** | Live |
| **Symptom** | A Bluetooth firmware warning at boot. The driver loaded WCN7850 firmware (`hmtbtfw11`), and the controller stayed on ROM patch 0x7b40. |
| **Cause** | The device tree declares the controller as a WCN7850. Changing only its compatible string to `qcom,qcc2072-bt` makes the kernel select the ORN firmware (`ornbtfw11.tlv`, `ornnv11.bin`, `ornbcscal11.bin`). Those files are already in linux-firmware. |
| **Change** | Hook [`34-vivobook-s3607na-bluetooth`](../files/etc/boot/hooks/pre.d/34-vivobook-s3607na-bluetooth) selects `/etc/kernel/vivobook-s3607na/qcc2072/…dtb`. |
| **Persists** | The hook checks the tree hashes, the three firmware files and the `hci_uart` alias. On any mismatch it only warns. |
| **Verified** | 12-15, on a test boot and after a cold start: patch 0xa23d and ORNE 00391 load, and the kernel logs "QCA setup on UART is completed". **Pairing and Bluetooth audio have not been tested.** |
| **Upstream** | Part of [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756) (open) |

## 2. Wi-Fi board data that matches this exact card

| | |
|---|---|
| **Status** | Live |
| **Symptom** | None visible. The driver was using board data generated from a related card. |
| **Cause** | linux-firmware-atheros 20261124 has no board record for this card (subsystem 105b:e14f, chip 33, board 255). Omarchy's `ath12k-board-fallback` generates one from a related card (105b:e15a). Upstream linux-firmware commit 1719b915 (2026-11-30) has the exact record. `firmware-2.bin` (build 00277) already matches upstream. |
| **Change** | `/usr/lib/firmware/updates/ath12k/QCC2072/hw1.0/board.bin` (125,352 bytes), taken from that upstream commit. The fallback package stays installed. |
| **Persists** | ath12k reads `board-2.bin` first, so a future linux-firmware with the exact record takes over automatically. The fallback helper leaves a file it did not write alone. |
| **Verified** | Exact board lookup and association; 5745 MHz HE at 80 MHz. No speed or 6 GHz gain was measured. |
| **Upstream** | Already in linux-firmware. The Zenbook A16 equivalent is [zenbook-a16-linux#35](https://github.com/fixitfoundry/zenbook-a16-linux/pull/35) (open). |

## 3. Regulatory domain stuck at `00` (not fixed)

| | |
|---|---|
| **Status** | Diagnosed, no change made |
| **Symptom** | The system-wide country is set (the Omarchy installer sets it from the time zone), but the adapter reports country `00`. 6 GHz is advertised but marked no-IR, so it cannot be used. |
| **Cause** | A BIOS table (SMBIOS type 248, flag 2) tells ath12k to use worldwide rules. The Omarchy kernel is built without `CONFIG_ATH_REG_DYNAMIC_USER_REG_HINTS`, so ath12k ignores a user country hint. The exact board data does not change this. |
| **Possible fix** | A kernel built with `CONFIG_ATH_REG_DYNAMIC_USER_REG_HINTS=y`. Not tried. |

## Drafted, not installed

- An ath12k patch that returns ENODATA instead of an impossible transmit power of 16,379 dBm (a raw firmware value of 32,759, halved). Tested offline only.
- A PCIe power-register diagnostic for the Wi-Fi L2 timeout during sleep. Never run on hardware.

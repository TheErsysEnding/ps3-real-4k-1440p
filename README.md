# PS3 Real 4K / 1440p

**True, unscaled native `3840×2160 @ 24 Hz` (4K UHD), `2560×1440 @ 50 Hz`, `2560×1440 @ 30 Hz`, `1280×720 @ 120 Hz` (zero overclock), and `1920×1080 @ 93.7 Hz` over HDMI on a real PlayStation 3 — RAM-only, zero flash writes.**

<p align="center">
  <img src="images/icon0-patcher.png" alt="TEE 4K / 1440p Hybrid RAM Patcher" width="320" />
</p>

👉 **Download the ready-to-install `.pkg` (v1.20, including optional Auto-Boot VSH plugin) from [GitHub Releases](https://github.com/TheErsysEnding/ps3-real-4k-1440p/releases).**

---

> [!CAUTION]
> **Hardware Compatibility, Untested Consoles & HDMI Wear Warning — Read Before Use!**
>
> - **Tested on ONE console only:** All modes were developed and verified **exclusively on a single PS3 Slim (`CECH-2504`, Evilnat 4.93 D-PEX + Cobra 8.5, Panasonic `MN8647091` HDMI transmitter)**. This has **NOT** been tested on any other PS3 models, motherboard revisions, or firmware versions!
> - **PS3 Fat consoles (`SiI9132` HDMI transmitter) & older revisions:** Fat models may **not be able to reach the higher HDMI pixel clocks (`216 MHz` / `225 MHz`) at all**.
> - **Higher HDMI failure / wear risk on Fat consoles:** PS3 Fat consoles are already significantly more susceptible to **HDMI transmitter defects**. Pushing a higher-than-stock HDMI pixel clock (`216–225 MHz` vs. stock `148.5 MHz`) increases electrical/thermal stress and **can accelerate wear or cause HDMI defects**, especially on Fat models! On Fat consoles (or if you want zero HDMI overclock), stick to **`1440p @ 30 Hz (Safe)`** or **`720p @ 120 Hz`**, which both run at **100 % stock `148.5 MHz`**.
> - **Use strictly at your own risk.** Never flash LV1 — this patcher is **100 % RAM-only** (zero `/dev_flash` or `/dev_blind` writes).

> [!WARNING]
> **Apps & Games Must Be Explicitly Adapted!**
>
> - **Standard retail PS3 games will NOT automatically run in 1440p or 4K.** Games and applications must be **explicitly adapted** to request the redirected Hybrid resolution slots (`1600×1080` / `1440×1080`) and allocate a true `2560×1440` or `3840×2160` RSX framebuffer with matching pitch.
> - **Best suited for:**
>   - **Homebrew games** — e.g. **TEEpy Birds**, verified live at **4K @ 24 FPS**, **1440p @ 50 FPS**, **1080p @ 93.7 FPS**, and **720p @ 120 FPS** (stock GPU/HDMI clocks!).
>   - **Homebrew media players** — such as **[TEE Vanced PS3](https://github.com/TheErsysEnding/TEE-Vanced-PS3)** and especially the upcoming **[TEE Media Player PS3](https://github.com/TheErsysEnding/TEE-Media-Player-PS3)** with **4K HEVC / VP9 (and H.264) support**!

---

## Verified Modes (Live on Real PS3 Slim CECH-2504)

| Mode | Active Signal | HDMI Pixel Clock | Mode Type | Display Recommendation |
|---|---|---|---|---|
| **1440p @ 50 Hz** | `2560×1440 @ 50.00 Hz` (`2880×1500`) | `216.0 MHz` *(HDMI OC)* | **Hybrid** *(XMB stays stock `1080p60`)* | **PC Monitor** *(many TVs have issues with `1440p50`!)* |
| **4K UHD @ 24 Hz** | `3840×2160 @ 24.00 Hz` (`4088×2202`) | `216.0 MHz` *(HDMI OC)* | **Hybrid** *(XMB stays stock `1080p60`)* | **TVs & Monitors** |
| **1440p @ 30 Hz (Safe)** | `2560×1440 @ 30.00 Hz` (`3300×1500`) | **`148.5 MHz` (Stock PLL)** | **Hybrid** *(XMB stays stock `1080p60`)* | **Safe / PS3 Fat (`SiI9132`)** |
| **720p @ 120 Hz** | `1280×720 @ 120.00 Hz` (`1650×750` CEA) | **`148.5 MHz` (Stock PLL)** | **Native Fullscreen** *(`1080p60` stays fallback)* | **120 Hz TVs & Monitors — 0 % Overclock!** |
| **1080p @ 93.7 Hz** | `1920×1080 @ 93.73 Hz` (`2128×1128`) | `225.0 MHz` *(HDMI OC)* | **Native Fullscreen** *(`720p60` stays fallback)* | **PC Monitor** *(highest verified 1080p clock)* |
| **Stock Restore** | `1920×1080 @ 60 Hz` & `1280×720 @ 60 Hz` | `148.5 MHz` (Stock) | **Original** | Restores LV1 & VSH immediately without reboot |

> [!TIP]
> **Important Usage Notes:**
> - **Re-select resolution after patching:** Even though switching often works automatically, **re-select `1080p`** (or **`720p`** when using `720p @ 120 Hz`) once in PS3 **Display Settings** after applying a patch to ensure a clean handshake.
> - **TVs vs. Monitors:** Many TVs reject or glitch on **`1440p @ 50 Hz`** (and `1080p @ 93.7 Hz`). Those modes are much better suited for **PC monitors**; on TVs, prefer **`4K @ 24 Hz`** or **`720p @ 120 Hz`**.

---

## Why Not Native 1440p / 4K in the XMB? (Driver & Memory Container Limits)

We decrypted `vsh.self` locally and tested patching the XMB's own hardcoded `1920×1080` resolution getters (`GetDisplayRes @ 0x004382A4/B0`, `GetSurfaceSize @ 0x0043859C/A4`), the central `resId → (W, H)` table (`0x0069E690`), and the XMB surface configs (`0x0070EE54+`) live in RAM to `2560×1440`.

**Result:** The XMB graphics thread deadlocked during framebuffer reallocation (black screen while XMB audio kept playing; LV1 `Active Head 0` never switched out of `720p`; shutting down triggered the standard 3-beep LV2 shutdown watchdog, completely normal again after reboot).

**Why this happens (and why flashing `vsh.self` wouldn't fix it either):**
1. **Tight LV2 VSH Memory Container:** Unlike games/apps (which get the full **256 MB RSX VRAM** + ~213 MB RAM), `vsh.self` runs in a tiny, kernel-enforced container (~18 MB XDR RAM + small display VRAM pool built strictly for `1080p` double-buffering = `16.6 MB`). A `1440p` double-buffer (`29.5 MB`) or `4K` double-buffer (`66.4 MB` + wave/blur targets ≈ 90–110 MB) simply overflows the XMB's budget.
2. **Closed-Source XMB Driver / RSX Tile Constraints (`vsh.self` / `paf` / `libgcm`):** `vsh.self` (7.3 MB PPC binary) has numerous internal `≤ 1080p` assumptions across `cellVideoOutConfigure`, RSX tiled memory pitch alignments (`0x2000` max 2048 px vs. `0x2800`/`0x4000`), the 3D XMB wave (`lines.qrc`), and in-game XMB overlays. Because `vsh.self` runs 1:1 from RAM, flashing it does not bypass these driver or kernel-container limits.
3. **Why Hybrid Mode + Native High-Hz Are Optimal:** Hybrid Mode keeps the XMB butter-smooth and flicker-free at `1080p60` inside its native container, while adapted homebrew apps/games get **full 256 MB RSX VRAM** for true unscaled **`1440p @ 50 Hz`** and **`4K @ 24 Hz`** — and **`720p @ 120 Hz` / `1080p @ 93.7 Hz`** fit cleanly inside the XMB's existing VRAM budget so they work fullscreen everywhere!

👉 **Full technical breakdown, exact LV1/VSH memory map, PLL math, HDMI clock sweep (`148.5 → 259.2 MHz`), and Homebrew Developer Guide:** see **[TECHNICAL-DEEP-DIVE.md](TECHNICAL-DEEP-DIVE.md)**.

---

## How Hybrid Mode Solved the Full-Resolution Content Wall

Earlier experiments patched only the LV1 timing table, leaving the XMB and apps stuck inside a `1920×1080` window (and causing severe flickering on the right/bottom edges of the XMB).

**The breakthrough (Hybrid Mode):**
1. **LV1 `vid=11` (`1080p60`) stays 100 % stock** so the XMB remains completely sharp and flicker-free in `1920×1080 @ 60 Hz` (the XMB itself lives in a tiny fixed VSH VRAM/XDR container built for `≤ 1080p`).
2. **LV1 `vid=12` (`1080p50`, unrestricted in Game/App mode)** and its dedicated RSX VPLL slot **`A[3]/B[3]`** are patched in RAM to the desired high-res timing (`1440p50`, `4K24`, `1440p30`, `720p120`, or `1080p93`).
3. **`vsh.self` resolution routing tables** (`resId=10` `1600×1080` and/or `resId=11` `1440×1080`) are patched via Cobra PS3MAPI in RAM to route directly to `vid=12` with the true `2560×1440` or `3840×2160` dimensions.
4. When a compatible homebrew app (like **TEE Vanced**, **TEEpy Birds**, or the upcoming **TEE Media Player PS3**) initializes its RSX display buffers using that slot, the PS3 seamlessly switches from the `1080p60` XMB into **true unscaled native 1440p or 4K** with full 256 MB RSX VRAM — and switches cleanly back to `1080p60` when exiting to the XMB.

---

## TEE 4K / 1440p / 120Hz Hybrid Patcher (`.pkg` v1.20)

- **Modern 1080p RSX GUI** with live LV1 & VSH telemetry (active `vid`, current `vid=12` timing, HDMI PLL clock, VSH PID, slot routing status, Auto-Boot status, CPU/RSX temperatures).
- **Safety checks before every write:** Verifies Evilnat 4.93 LV1 + VSH signatures, refuses to overwrite `vid=12` while active, and performs 100 % byte-for-byte readback verification on every patched register.
- **Optional Auto-Boot VSH Plugin (`tee_hires_boot.sprx`, bundled inside the PKG):**
  - Press **`□` (Square)** in the app to toggle Auto-Boot ON/OFF for your chosen profile.
  - Automatically backs up `/dev_hdd0/boot_plugins.txt` → `/dev_hdd0/boot_plugins.txt.bak` and adds `tee_hires_boot.sprx` cleanly (0 % flash writes).
  - Applies your profile in RAM on every boot after XMB init, shows a native XMB notification, and exits its thread (`0 %` idle CPU).
  - **USB Emergency Kill-Switch:** Place an empty file named `disable_tee_hires` on any FAT32 USB stick to skip Auto-Boot immediately on startup.

### Controls
- **D-Pad ↑ / ↓:** Select profile (`1440p50`, `4K24`, `1440p30`, `720p120`, `1080p93`, `Stock`)
- **D-Pad ← / → or L1 / R1:** Select Hybrid target slots (`Both`, `1600×1080 only`, `1440×1080 only`)
- **`✕`:** Apply selected profile immediately (RAM-only)
- **`□`:** Toggle Auto-Boot ON/OFF for the selected profile
- **`△`:** Refresh live LV1/VSH telemetry
- **`○`:** Exit to XMB

### Installation
1. Download **`TEE-4K-1440p-Patcher.pkg`** from [Releases](https://github.com/TheErsysEnding/ps3-real-4k-1440p/releases).
2. Copy to USB or `/dev_hdd0/packages/` and install via **Package Manager → Install Package Files**.
3. Requires **Evilnat 4.93 CFW + Cobra 8.5** with CFW syscalls enabled.

---

## Documents & Source Code

| File / Folder | Contents |
|---|---|
| **[TECHNICAL-DEEP-DIVE.md](TECHNICAL-DEEP-DIVE.md)** | **Complete technical reference:** HDMI `MN8647091` clock sweep (`148.5–259.2 MHz`), why `1080p120` is hardware-impossible, XMB driver & LV2 VRAM container analysis (`vsh.self` disassembly), exact Evilnat 4.93 LV1/VSH pokes, and **Homebrew Developer Guide** |
| [app/ps3-hires-patcher/](app/ps3-hires-patcher/) | Complete C source for the **TEE 4K / 1440p / 120Hz Patcher** GUI app (`main.c`), LV1/PS3MAPI engine (`ps3_hires_patcher.h`), VSH Auto-Boot plugin (`boot_plugin.c`), and asset/PKG build scripts |
| [MEASUREMENTS.md](MEASUREMENTS.md) | **Plain-language walkthrough:** early measurements, sweeps, and display chain analysis |
| [HOW-TO.md](HOW-TO.md) | **Step-by-step webMAN guide:** manual LV1 timing pokes |
| [PS3-1440P-FINDINGS.md](PS3-1440P-FINDINGS.md) | Technical findings, tested hypotheses, and display chain breakdown |
| [LV1-1440P-PAYLOAD-PLAN.md](LV1-1440P-PAYLOAD-PLAN.md) | Original LV1 payload research notes |
| [FULL-CONTENT-FINDINGS.md](FULL-CONTENT-FINDINGS.md) | Analysis of the RSX scanout width vs. timing layer |
| [app/tee-vanced-1440p-test.patch](app/tee-vanced-1440p-test.patch) | App-side patch example: TEE Vanced with 2560×1440 display buffers |

## Not Included

Console-specific dumps (`FLASH-NOR`, `LV1`, `LV2`, `RAM`, `dev_flash*`, `eid_root_key`, `metldr`, logs) and Sony SDK binaries stay strictly local and are excluded by `.gitignore`.

## Links & Support

- **All my projects:** https://linktr.ee/theersyending
- **TEE Media Player PS3 (upcoming 4K HEVC / VP9 / H.264 player):** https://github.com/TheErsysEnding/TEE-Media-Player-PS3
- **TEE Vanced PS3:** https://github.com/TheErsysEnding/TEE-Vanced-PS3
- **Support the server** for my upcoming game project: https://bero-host.de/spenden/x8atfjdyolqr

### Thanks

- **MrRenicon** — for the first donation. 🙏

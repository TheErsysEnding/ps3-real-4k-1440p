# Technical Deep Dive — PS3 Real 4K / 1440p / 120Hz (Evilnat 4.93 D-PEX)

Complete hardware-verified documentation of the LV1 video timing tables, RSX two-stage VPLL formula, HDMI 1.3a clock ceiling measurements, `vsh.self` Hybrid routing, why native 1440p/4K XMB fails at the driver/container level, and how homebrew developers can support these modes.

> All measurements and addresses below were verified live on a **PS3 Slim (`CECH-2504`, Evilnat 4.93 D-PEX + Cobra 8.5, Panasonic `MN8647091` HDMI 1.3a transmitter)**. Offsets are firmware-specific (`4.93 D-PEX`).

---

## 1. HDMI 1.3a Transmitter & Pixel Clock Sweep (`MN8647091`)

Every point below was tested live on real hardware via LV1 `vid=12` + RSX VPLL `A[3]/B[3]`:

| Mode | Active × Total Raster | Pixel Clock | RSX VPLL (`VCO / P`) | Live Result |
|---|---|---|---|---|
| **720p @ 120.00 Hz** *(CEA VIC 47)* | `1280×720` (`1650×750`) | **`148.50 MHz`** *(Stock!)* | `594 MHz / 4` (`P=2`) | **100 % clean — true 120 FPS in TEEpy Birds with 0 % GPU/HDMI OC!** |
| **1440p @ 30.00 Hz** *(Safe)* | `2560×1440` (`3300×1500`) | **`148.50 MHz`** *(Stock!)* | `594 MHz / 4` (`P=2`) | **100 % clean — no HDMI OC; safest option for PS3 Fat (`SiI9132`)** |
| **1440p @ 50.00 Hz** | `2560×1440` (`2880×1500`) | **`216.00 MHz`** | `432 MHz / 2` (`P=1`) | **100 % clean — true 50 FPS in TEE Vanced & TEEpy Birds (Monitor)** |
| **4K UHD @ 24.00 Hz** | `3840×2160` (`4088×2202`) | **`216.00 MHz`** | `432 MHz / 2` (`P=1`) | **100 % clean — true unscaled 4K @ 24 FPS in TEE Vanced & TEEpy Birds** |
| **1080p @ 90.00 Hz** | `1920×1080` (`2128×1128`) | **`216.00 MHz`** | `432 MHz / 2` (`P=1`) | **100 % clean — fullscreen XMB (`~66–79 FPS`) & apps** |
| **1080p @ 93.73 Hz** | `1920×1080` (`2128×1128`) | **`225.00 MHz`** | `450 MHz / 2` (`P=1`) | **100 % clean — exact `93.73 FPS` in TEEpy Birds!** |
| 1080p @ 100.05 Hz *(tight blank)* | `1920×1080` (`2000×1102`) | `220.50 MHz` | `441 MHz / 2` (`P=1`) | Blackscreen (`H_blank=80`, `V_blank=22` too tight for HDMI 1.3a Data Islands) |
| 1080p @ 99.97 Hz *(tight blank)* | `1920×1080` (`2048×1099`) | `225.00 MHz` | `450 MHz / 2` (`P=1`) | Blackscreen (`H_blank=128`, `V_blank=19` too tight despite proven `225 MHz` clock) |
| 1080p @ 100.00 Hz *(CVT-RB)* | `1920×1080` (`2080×1125`) | `234.00 MHz` | `468 MHz / 2` (`P=1`) | Blackscreen — exceeds `MN8647091` TMDS ceiling |
| 1440p @ 55–59.94 Hz | `2560×1440` (`2880×1500`) | `237.6–259.2 MHz` | — | TMDS snow / blackscreen — hard HDMI transmitter limit |
| **1080p @ 120 Hz** *(theoretical)* | `1920×1080` (`2000×1111`–`2200×1125`) | `266.6–297.0 MHz` | — | **Physically impossible** on PS3 HDMI 1.3a hardware (~40–70 MHz above ceiling) |

### Key Hardware Conclusions
1. **True `MN8647091` Pixel Clock Ceiling:** **`225.0 MHz`** is the highest verified clean pixel clock on this Slim unit (`216.0 MHz` gives extra margin and is used for `1440p50` and `4K24`).
2. **HDMI Blanking Floor:** HDMI 1.3a audio/InfoFrame Data Islands require sufficient horizontal and vertical blanking (`H_blank ≥ ~160–208 px`, `V_blank ≥ ~30–48 lines`). Overly tight CVT-RB v2 blanking (`H_blank = 80–128`, `V_blank = 19–22`) causes receiver blackscreens even at a proven-good `225 MHz` clock.
3. **12-bit CRTC Horizontal Counter Limit:** `h_tot` must stay `< 4096` (`4K24` uses `h_tot = 4088`, `0x0FF7`, which fits cleanly inside 12 bits).
4. **PS3 Fat Warning (`SiI9132`):** Older Silicon Image `SiI9132` transmitters on Fat PS3s have tighter tolerances and are historically much more prone to HDMI failures. Pushing `216–225 MHz` increases electrical/thermal stress and **may not work at all or may accelerate HDMI transmitter wear/failure** on Fat consoles. Fat users should only use **`1440p @ 30 Hz (Safe)`** or **`720p @ 120 Hz`**, which both run at **100 % stock `148.5 MHz`**.

---

## 2. Why the XMB Itself Cannot Run Natively in 1440p / 4K (Driver & Memory Container Analysis)

A common question is: *"Why use Hybrid Mode (`1080p60` XMB + `1440p50`/`4K24` apps)? Can't we just patch `vsh.self` in `/dev_flash` so the XMB itself renders in 1440p or 4K?"*

We decrypted `dev_flash/vsh/module/vsh.self` (Evilnat 4.93 D-PEX) locally and tested patching the XMB's own resolution functions **live in RAM** (note: everything in `vsh.self` lives 1:1 in RAM at runtime, so flashing offers zero advantage over RAM testing).

### Exact `vsh.self` Findings (`VA = file_offset + 0x10000`)
1. **XMB Resolution & Surface Size Getters (`paf` statically linked inside `vsh.self`):**
   - `GetDisplayRes` (`0x004382C0`, inner switch at `0x004382A4` / `0x004382B0`):
     ```ppc
     0x004382A4: 38 00 07 80   li  r0, 1920   ; 1080p width
     0x004382B0: 38 00 04 38   li  r0, 1080   ; 1080p height
     ```
   - `GetSurfaceSize` (`0x004385D4`, inner switch at `0x0043859C` / `0x004385A4`):
     ```ppc
     0x0043859C: 38 00 07 80   li  r0, 1920   ; 1080p surface width
     0x004385A4: 38 00 04 38   li  r0, 1080   ; 1080p surface height
     ```
   - Caller at `0x003AA7BC` / `0x003AA850` passes these dimensions into the RSX viewport / surface setup (`0x003797D4`).
   - Central `resId → (width, height)` table at `0x0069E690` (`resId=1 → 1920×1080`) and 6 XMB surface config entries at `0x0070EE54..0x0070F0A0`.

### Live RAM Test Result (`2560×1440` XMB)
When we patched all of the above (`0x4382A4/B0`, `0x43859C/A4`, `0x69E694`, `0x70EE5C..F0A0`, and `resId=1` → `vid=12 2560×1440`) cleanly in RAM and switched from `720p` to `1080p`:
- **Audio continued playing** (no kernel panic / no RSX hardware crash), **but the screen stayed black**.
- Live LV1 readback (`0x376920`) showed `Active Head 0` **never even switched to `vid=12`** (it remained on `vid=9, 1280×720, pitch=0x1400`).
- Shutting down triggered the standard LV2 shutdown watchdog (**1 beep + 3 beeps**): the `vsh.self` graphics thread deadlocked during surface reallocation and did not answer the clean-shutdown signal within ~10 seconds. After reboot, everything returned to 100 % normal.

### Root Causes (Three Independent Layers)
1. **Tight Fixed VSH Memory Container (LV2 Kernel):**
   - Games and homebrew apps receive the full **256 MB RSX local VRAM** + **~213 MB XDR RAM**.
   - By design, `vsh.self` (the XMB) runs inside a tiny, kernel-enforced system container (**~18 MB XDR RAM**, normally >90 % utilized, plus a small fixed RSX display buffer pool sized strictly for `≤ 1920×1080`).
   - Double-buffer RGBA32 VRAM footprint alone:
     - `1920×1080` = **`16.6 MB`** *(fits)*
     - `2560×1440` = **`29.5 MB`** *(exceeds XMB display pool!)*
     - `3840×2160` = **`66.4 MB`** *(plus XMB wave/blur render targets ≈ 90–110 MB!)*
2. **XMB Graphics Driver & RSX Tiled Memory Constraints (`vsh.self` / `paf` / `libgcm`):**
   - `vsh.self` is a 7.3 MB closed-source PowerPC binary with numerous hardcoded `≤ 1080p` assumptions across `cellVideoOutConfigure`, RSX tiled memory pitch alignments (`0x2000` = 8192 bytes max 2048 px wide vs. `0x2800` for 2560 px / `0x4000` for 3840 px), XMB wave renderer (`lines.qrc`), font/icon caches, and in-game XMB overlay budgets.
   - Even patching `vsh.self` in `/dev_flash` would NOT bypass either the LV2 container size or these internal `paf`/`libgcm` constraints — and even if rewritten from scratch, the 3D XMB wave already drops to ~66–78 FPS at `1080p` and would crawl at ~10–15 FPS in 4K.
3. **Why Hybrid Mode + Native High-Hz Are the Optimal Architecture:**
   - **Hybrid Mode (`1440p50`, `4K24`, `1440p30`):** Keeps the XMB at rock-solid, flicker-free stock `1080p60` inside its native 16.6 MB budget, while launching adapted apps/games directly into unscaled `2560×1440` or `3840×2160` with full **256 MB RSX VRAM** and proper `0x2800`/`0x4000` pitch!
   - **High-Refresh Modes (`720p @ 120 Hz`, `1080p @ 93.7 Hz`):** Stay `≤ 1920×1080`, so they fit cleanly inside the XMB's existing VRAM pool and work fullscreen in **both** the XMB and games!

---

## 3. Exact Evilnat 4.93 LV1 & VSH Memory Map

### 3.1 Live Read-Only LV1 Mirrors
- `0x3768A8`: Active CRTC `[h_act - 1][h_tot - 1]`
- `0x3768B8`: Active CRTC `[v_act - 1][v_tot - 1]`
- `0x376920`: Active Head 0 PS3AV `[u32 vid][u32 src_w][u32 src_h][u32 pitch]`
- **Safety Rule:** NEVER overwrite `vid=12` (`0x13EE00..0x13EE28`, `0x13F420..0x13F4A0`) while `active_vid == 12`!

### 3.2 RSX Two-Stage VPLL Formula (`A[i]` @ `0x13F400`, `B[i]` @ `0x13F478`)
Each 12-byte PLL entry stores `[float32 freq_mhz][0x00][u8 N1][u8 M1][u8 N2][u8 M2][u8 P][0x0000]`:
```text
f_pix = 54.0 MHz * (N1 / M1) * (N2 / M2) / (2^P)
```
- **Both** `freq_mhz` (IEEE-754 float) and `(N1, M1, N2, M2, P)` **must** be updated in **both** Table A (`f1 ≈ 130–250 MHz`) and Table B (`f1 ≈ 320–490 MHz`), keeping `VCO ≈ 432–616 MHz`.
- `clk_map` at `0x13F4E0` MUST remain stock (`0x0204020403050204`: `vid=9 → 02`, `vid=11 → 03`, `vid=12 → 05`). Changing `clk_map` for `vid=9` causes blackscreens because `sysmgr` expects `vid=12` for `148.5+ MHz` (`clk_idx=0x05`).
- Keep `vid=12` descriptor refresh (`0x13F280`) at stock `50.0f` (`0x42480000`) — `sysmgr` rejects unknown refresh floats; actual output refresh rate is governed solely by `f_pix / (h_tot * v_tot)`.

### 3.3 `vid=12` + `A[3]/B[3]` Verified 64-bit LV1 Pokes
- **`1440p @ 50.00 Hz` (`2880×1500 @ 216.0 MHz`):**
  - CRTC: `0x13EE00=000009FF00000B3F`, `0x13EE08=00000A5700000A83`, `0x13EE10=0000059F000005DB`, `0x13EE18=000005A4000005A3`, `0x13EE20=000005A804CD04B7`, `0x13EE28=04B7048B05A805A3`
  - Desc: `0x13F280=4248000000000000`, `0x13F288=0000000100000A00`, `0x13F290=000005A000000001`
  - PLL `216.0 MHz`: `0x13F420=0903000043580000`, `0x13F428=000E041007010000`, `0x13F498=0903000043580000`, `0x13F4A0=001C04100E010000`
- **`4K UHD @ 24.00 Hz` (`4088×2202 @ 216.0 MHz`):**
  - CRTC: `0x13EE00=00000EFF00000FF7`, `0x13EE08=00000F3F00000F6B`, `0x13EE10=0000086F00000899`, `0x13EE18=0000087400000873`, `0x13EE20=00000878074A0734`, `0x13EE28=0734070808780873`
  - Desc: `0x13F280=4248000000000000`, `0x13F288=0000000100000F00`, `0x13F290=0000087000000001`
  - PLL `216.0 MHz`: same as `1440p50`
- **`1440p @ 30.00 Hz` (`3300×1500 @ 148.5 MHz` Stock PLL):**
  - CRTC: `0x13EE00=000009FF00000CE3`, `0x13EE08=00000A5700000A83`, `0x13EE10=0000059F000005DB`, `0x13EE18=000005A4000005A3`, `0x13EE20=000005A803FB03E5`, `0x13EE28=03E503B905A805A3`
  - Desc: `0x13F280=4248000000000000`, `0x13F288=0000000100000A00`, `0x13F290=000005A000000001`
  - PLL Stock `148.5 MHz`: `0x13F420=0903000043148000`, `0x13F428=0009021609020000`, `0x13F498=0903000043148000`, `0x13F4A0=0012020B09020000`
- **`720p @ 120.00 Hz` (`1650×750` Sony CEA 720p CRTC @ `148.5 MHz` Stock PLL):**
  - CRTC: `0x13EE00=000004FF00000671`, `0x13EE08=0000056D00000595`, `0x13EE10=000002CF000002ED`, `0x13EE18=000002D5000002D4`, `0x13EE20=000002D902480234`, `0x13EE28=0234020C02D902D4`
  - Desc: `0x13F280=4248000000000000`, `0x13F288=0000000100000500`, `0x13F290=000002D000000001`
  - PLL Stock `148.5 MHz`: same as above
- **`1080p @ 93.73 Hz` (`2128×1128 @ 225.0 MHz`):**
  - CRTC: `0x13EE00=0000077F0000084F`, `0x13EE08=000007AF000007DB`, `0x13EE10=0000043700000467`, `0x13EE18=0000043C0000043B`, `0x13EE20=00000440037D0367`, `0x13EE28=0367033B0440043B`
  - Desc: `0x13F280=4248000000000000`, `0x13F288=0000000100000780`, `0x13F290=0000043800000001`
  - PLL `225.0 MHz`: `0x13F420=0903000043610000`, `0x13F428=000F041409010000`, `0x13F498=0903000043610000`, `0x13F4A0=0019040C09010000`

### 3.4 `vsh.self` Routing Slots (Patched via Cobra PS3MAPI `syscall 8, 0x7777`)
- `resId=1` (`1080p`): `0x0069A008` & `0x0069E990` (kept Stock `vid=11 1920×1080` in Hybrid & `720p120`; set to `vid=12 1920×1080` only in `1080p93`)
- `resId=2` (`720p`): `0x00699FB0` & `0x0069E938` (set to `vid=12 1280×720` only in `720p120`; kept Stock `vid=9 1280×720` in all other modes)
- `resId=10` (`1600×1080`): `0x0069A110`, `0x0069A13C`, `0x0069EA98`, `0x0069EAC4` → `0000000C <W> <H> 00000000`
- `resId=11` (`1440×1080`): `0x0069A1EC`, `0x0069A218`, `0x0069EB74`, `0x0069EBA0` → `0000000C <W> <H> 00000000`

---

## 4. Developer Guide: Adapting Homebrew Games & Media Players

Because `resId=1` (`1080p`) stays stock for the XMB in Hybrid Mode, **existing unmodified apps/games continue to run normally at `1080p60`**. To opt into true native `1440p` or `4K`:

1. **Auto-detect the active Hybrid mode** by reading the optional marker file written by the patcher:
   - Path: `/dev_hdd0/tmp/ps3_himode_active`
   - Contents: `1440p50`, `4k24`, `1440p30`, `720p120`, or `1080p93` (deleted on Stock Restore).
2. **Configure Video Out using the redirected Hybrid slot:**
   - Pass `CELL_VIDEO_OUT_RESOLUTION_1600x1080` (`10`) or `CELL_VIDEO_OUT_RESOLUTION_1440x1080` (`11`) to `cellVideoOutConfigure()`.
   - When the patcher is active, VSH routes that call straight to `vid=12` with the true `2560×1440` or `3840×2160` scanout!
3. **Allocate a true high-resolution RSX display buffer & pitch:**
   - **`1440p` (`2560×1440` RGBA32):** `pitch = 2560 * 4 = 10240 (0x2800)` (64-byte aligned, RSX-tile friendly), `~14.75 MB` per buffer (`~29.5 MB` double-buffered).
   - **`4K UHD` (`3840×2160` RGBA32):** `pitch = 4096 * 4 = 16384 (0x4000)` (or `3840 * 4 = 15360 = 0x3C00` linear; `0x4000` recommended for RSX), `~33–35 MB` per buffer (`~66–70 MB` double-buffered).
   - Update your RSX viewport (`cellGcmSetViewport`) and scissor (`cellGcmSetScissor`) to `2560×1440` or `3840×2160`!
4. **Bonus for `720p @ 120 Hz` & `1080p @ 93.7 Hz`:**
   - RSX VBlank interrupts track the active CRTC refresh rate directly — any app using `CELL_GCM_FLIP_VSYNC` automatically paces to **120.00 FPS** (at 720p) or **93.73 FPS** (at 1080p) with zero code changes!

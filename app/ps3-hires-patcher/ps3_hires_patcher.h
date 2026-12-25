#pragma once

// ps3_hires_patcher.h — RAM-only 1440p / 4K / 120Hz / 93Hz LV1 + VSH patcher for Evilnat 4.93 (Cobra 8.5)
// ZERO flash writes. Verifies firmware signatures and active display mode before any write,
// and reads back every modified LV1 qword and VSH slot to confirm 100% integrity.

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <cell/cell_fs.h>
#include "syscall.h"

// ---- Auto-Boot Plugin & Config Paths (100% HDD / RAM-only, ZERO flash writes!) ----
#define TEE_AUTOBOOT_PLUGIN_PATH "/dev_hdd0/game/TEEH00001/USRDIR/tee_hires_boot.sprx"
#define TEE_AUTOBOOT_CFG_PATH    "/dev_hdd0/game/TEEH00001/USRDIR/autoboot.cfg"
#define TEE_BOOT_PLUGINS_TXT     "/dev_hdd0/boot_plugins.txt"
#define TEE_BOOT_PLUGINS_BAK     "/dev_hdd0/boot_plugins.txt.bak"

// ---- PS3MAPI over Cobra Syscall 8 (0x7777) ----
#define SYSCALL8_OPCODE_PS3MAPI              0x7777ULL
#define PS3MAPI_OPCODE_GET_ALL_PROC_PID      0x0021ULL
#define PS3MAPI_OPCODE_GET_PROC_NAME_BY_PID  0x0022ULL
#define PS3MAPI_OPCODE_GET_PROC_MEM          0x0031ULL
#define PS3MAPI_OPCODE_SET_PROC_MEM          0x0032ULL

static inline int32_t ps3mapiGetAllProcPid(uint32_t pids[16])
{
   memset(pids, 0, sizeof(uint32_t) * 16);
   return (int32_t)scCall3(SYSCALL_COBRA, SYSCALL8_OPCODE_PS3MAPI,
                           PS3MAPI_OPCODE_GET_ALL_PROC_PID,
                           (uint64_t)(uintptr_t)pids);
}

static inline int32_t ps3mapiGetProcName(uint32_t pid, char name[256])
{
   memset(name, 0, 256);
   return (int32_t)scCall4(SYSCALL_COBRA, SYSCALL8_OPCODE_PS3MAPI,
                           PS3MAPI_OPCODE_GET_PROC_NAME_BY_PID,
                           (uint64_t)pid,
                           (uint64_t)(uintptr_t)name);
}

static inline int32_t ps3mapiGetProcMem(uint32_t pid, uint64_t addr, void *buf, uint32_t size)
{
   return (int32_t)scCall6(SYSCALL_COBRA, SYSCALL8_OPCODE_PS3MAPI,
                           PS3MAPI_OPCODE_GET_PROC_MEM,
                           (uint64_t)pid, addr,
                           (uint64_t)(uintptr_t)buf, (uint64_t)size);
}

static inline int32_t ps3mapiSetProcMem(uint32_t pid, uint64_t addr, const void *buf, uint32_t size)
{
   return (int32_t)scCall6(SYSCALL_COBRA, SYSCALL8_OPCODE_PS3MAPI,
                           PS3MAPI_OPCODE_SET_PROC_MEM,
                           (uint64_t)pid, addr,
                           (uint64_t)(uintptr_t)buf, (uint64_t)size);
}

// ---- Profiles & Hybrid Slot Routing ----
typedef enum {
   PROFILE_1440P50 = 0,
   PROFILE_4K24    = 1,
   PROFILE_1440P30 = 2,
   PROFILE_720P120 = 3,
   PROFILE_1080P93 = 4,
   PROFILE_STOCK   = 5,
   PROFILE_COUNT   = 6
} HiResProfile;

typedef enum {
   SLOTS_BOTH     = 0,  // resId=10 (1600x1080) + resId=11 (1440x1080)
   SLOTS_1600ONLY = 1,  // resId=10 (1600x1080) only
   SLOTS_1440ONLY = 2,  // resId=11 (1440x1080) only
   SLOTS_COUNT    = 3
} HybridSlotMode;

typedef enum {
   DETECTED_UNKNOWN = 0,
   DETECTED_STOCK,
   DETECTED_1440P50,
   DETECTED_4K24,
   DETECTED_1440P30,
   DETECTED_720P120,
   DETECTED_1080P93,
   DETECTED_CUSTOM
} DetectedMode;

typedef struct {
   uint32_t vid;
   uint32_t w;
   uint32_t h;
   uint32_t flags;
} VshResSlot;

typedef struct {
   int          lv1Ok;          // 1 if LV1 peek works & Evilnat 4.93 table signature matches
   int          vshOk;          // 1 if PS3MAPI found vsh.self & table signature matches
   uint32_t     vshPid;

   uint32_t     activeVid;      // Head 0 active PS3AV vid (11=1080p60, 12=vid12, 9=720p, ...)
   uint32_t     activeW;
   uint32_t     activeH;

   uint32_t     vid11W;
   uint32_t     vid11H;
   int          vid11IsStock;

   uint32_t     vid12W;
   uint32_t     vid12H;
   uint32_t     vid12HTot;
   uint32_t     vid12VTot;
   float        pll3Mhz;        // from A[3] 0x13F424 float
   DetectedMode detectedLv1;

   VshResSlot   vshRes1;        // 1080p slot (0x0069A008)
   VshResSlot   vshRes2;        // 720p slot  (0x00699FB0)
   VshResSlot   vshRes10;       // 1600x1080 slot (0x0069A110)
   VshResSlot   vshRes11;       // 1440x1080 slot (0x0069A1EC)

   int          cpuTempC;       // -1 if unavailable
   int          rsxTempC;       // -1 if unavailable
} HiResStatus;

typedef struct {
   uint64_t addr;
   uint64_t val;
} Lv1Poke;

// ---- Known Evilnat 4.93 LV1 Signatures (0x13EE00 = vid=12 h_act-1 / h_tot-1) ----
#define LV1_SIG_VID12_STOCK    0x0000077F00000A4FULL
#define LV1_SIG_VID12_1440P50  0x000009FF00000B3FULL
#define LV1_SIG_VID12_4K24     0x00000EFF00000FF7ULL
#define LV1_SIG_VID12_1440P30  0x000009FF00000CE3ULL
#define LV1_SIG_VID12_720P120  0x000004FF00000671ULL
#define LV1_SIG_VID12_1080P93  0x0000077F0000084FULL

#define LV1_SIG_VID11_STOCK    0x0000077F00000897ULL
#define LV1_SIG_CLKMAP_STOCK   0x0204020403050204ULL

// ---- LV1 vid=11 Stock 1080p60 + A[1]/B[1] + clk_map (always kept/restored stock!) ----
static const Lv1Poke kLv1StockBase[] = {
   // vid=11 CRTC (1920x1080 @ 59.94 Hz, 2200x1125)
   { 0x13EDC8ULL, 0x0000077F00000897ULL },
   { 0x13EDD0ULL, 0x000007D700000803ULL },
   { 0x13EDD8ULL, 0x0000043700000464ULL },
   { 0x13EDE0ULL, 0x0000043C0000043BULL },
   { 0x13EDE8ULL, 0x0000044003A1038BULL },
   { 0x13EDF0ULL, 0x038B035F0440043BULL },
   // vid=11 Descriptor
   { 0x13F268ULL, 0x426FC28F00000000ULL },
   { 0x13F270ULL, 0x0000000100000780ULL },
   { 0x13F278ULL, 0x0000043800000000ULL },
   // PLL A[1]/B[1] Stock 148.35 MHz
   { 0x13F408ULL, 0x070300004314599AULL },
   { 0x13F410ULL, 0x00320D1407020000ULL },
   { 0x13F480ULL, 0x0D0300004314599AULL },
   { 0x13F488ULL, 0x003207140D020000ULL },
   // clk_map Stock (vid=9 -> 02, vid=11 -> 03, vid=12 -> 05)
   { 0x13F4E0ULL, 0x0204020403050204ULL },
};

// ---- LV1 vid=12 + A[3]/B[3] tables per profile ----
static const Lv1Poke kLv1Vid12_1440p50[] = {
   { 0x13EE00ULL, 0x000009FF00000B3FULL },
   { 0x13EE08ULL, 0x00000A5700000A83ULL },
   { 0x13EE10ULL, 0x0000059F000005DBULL },
   { 0x13EE18ULL, 0x000005A4000005A3ULL },
   { 0x13EE20ULL, 0x000005A804CD04B7ULL },
   { 0x13EE28ULL, 0x04B7048B05A805A3ULL },
   { 0x13F280ULL, 0x4248000000000000ULL },
   { 0x13F288ULL, 0x0000000100000A00ULL },
   { 0x13F290ULL, 0x000005A000000001ULL },
   // A[3]/B[3] 216.0 MHz (VCO=432, P=1)
   { 0x13F420ULL, 0x0903000043580000ULL },
   { 0x13F428ULL, 0x000E041007010000ULL },
   { 0x13F498ULL, 0x0903000043580000ULL },
   { 0x13F4A0ULL, 0x001C04100E010000ULL },
};

static const Lv1Poke kLv1Vid12_4k24[] = {
   { 0x13EE00ULL, 0x00000EFF00000FF7ULL },
   { 0x13EE08ULL, 0x00000F3F00000F6BULL },
   { 0x13EE10ULL, 0x0000086F00000899ULL },
   { 0x13EE18ULL, 0x0000087400000873ULL },
   { 0x13EE20ULL, 0x00000878074A0734ULL },
   { 0x13EE28ULL, 0x0734070808780873ULL },
   { 0x13F280ULL, 0x4248000000000000ULL },
   { 0x13F288ULL, 0x0000000100000F00ULL },
   { 0x13F290ULL, 0x0000087000000001ULL },
   // A[3]/B[3] 216.0 MHz (VCO=432, P=1)
   { 0x13F420ULL, 0x0903000043580000ULL },
   { 0x13F428ULL, 0x000E041007010000ULL },
   { 0x13F498ULL, 0x0903000043580000ULL },
   { 0x13F4A0ULL, 0x001C04100E010000ULL },
};

static const Lv1Poke kLv1Vid12_1440p30[] = {
   { 0x13EE00ULL, 0x000009FF00000CE3ULL },
   { 0x13EE08ULL, 0x00000A5700000A83ULL },
   { 0x13EE10ULL, 0x0000059F000005DBULL },
   { 0x13EE18ULL, 0x000005A4000005A3ULL },
   { 0x13EE20ULL, 0x000005A803FB03E5ULL },
   { 0x13EE28ULL, 0x03E503B905A805A3ULL },
   { 0x13F280ULL, 0x4248000000000000ULL },
   { 0x13F288ULL, 0x0000000100000A00ULL },
   { 0x13F290ULL, 0x000005A000000001ULL },
   // A[3]/B[3] Stock 148.5 MHz
   { 0x13F420ULL, 0x0903000043148000ULL },
   { 0x13F428ULL, 0x0009021609020000ULL },
   { 0x13F498ULL, 0x0903000043148000ULL },
   { 0x13F4A0ULL, 0x0012020B09020000ULL },
};

// Exact Sony CEA-861 720p CRTC (1280x720, 1650x750) @ Stock 148.50 MHz -> EXACT 120.0000 Hz!
static const Lv1Poke kLv1Vid12_720p120[] = {
   { 0x13EE00ULL, 0x000004FF00000671ULL },
   { 0x13EE08ULL, 0x0000056D00000595ULL },
   { 0x13EE10ULL, 0x000002CF000002EDULL },
   { 0x13EE18ULL, 0x000002D5000002D4ULL },
   { 0x13EE20ULL, 0x000002D902480234ULL },
   { 0x13EE28ULL, 0x0234020C02D902D4ULL },
   { 0x13F280ULL, 0x4248000000000000ULL },
   { 0x13F288ULL, 0x0000000100000500ULL },
   { 0x13F290ULL, 0x000002D000000001ULL },
   // A[3]/B[3] Stock 148.50 MHz (zero HDMI overclock!)
   { 0x13F420ULL, 0x0903000043148000ULL },
   { 0x13F428ULL, 0x0009021609020000ULL },
   { 0x13F498ULL, 0x0903000043148000ULL },
   { 0x13F4A0ULL, 0x0012020B09020000ULL },
};

// Live-verified 1920x1080 @ 93.73 Hz (2128x1128, H_blank=208, V_blank=48) @ 225.0 MHz!
static const Lv1Poke kLv1Vid12_1080p93[] = {
   { 0x13EE00ULL, 0x0000077F0000084FULL },
   { 0x13EE08ULL, 0x000007AF000007DBULL },
   { 0x13EE10ULL, 0x0000043700000467ULL },
   { 0x13EE18ULL, 0x0000043C0000043BULL },
   { 0x13EE20ULL, 0x00000440037D0367ULL },
   { 0x13EE28ULL, 0x0367033B0440043BULL },
   { 0x13F280ULL, 0x4248000000000000ULL },
   { 0x13F288ULL, 0x0000000100000780ULL },
   { 0x13F290ULL, 0x0000043800000001ULL },
   // A[3]/B[3] 225.0 MHz (VCO=450, P=1)
   { 0x13F420ULL, 0x0903000043610000ULL },
   { 0x13F428ULL, 0x000F041409010000ULL },
   { 0x13F498ULL, 0x0903000043610000ULL },
   { 0x13F4A0ULL, 0x0019040C09010000ULL },
};

static const Lv1Poke kLv1Vid12_Stock[] = {
   { 0x13EE00ULL, 0x0000077F00000A4FULL },
   { 0x13EE08ULL, 0x0000098F000009BBULL },
   { 0x13EE10ULL, 0x0000043700000464ULL },
   { 0x13EE18ULL, 0x0000043C0000043BULL },
   { 0x13EE20ULL, 0x00000440047D0467ULL },
   { 0x13EE28ULL, 0x0467043B0440043BULL },
   { 0x13F280ULL, 0x4248000000000000ULL },
   { 0x13F288ULL, 0x0000000100000780ULL },
   { 0x13F290ULL, 0x0000043800000001ULL },
   // A[3]/B[3] Stock 148.5 MHz
   { 0x13F420ULL, 0x0903000043148000ULL },
   { 0x13F428ULL, 0x0009021609020000ULL },
   { 0x13F498ULL, 0x0903000043148000ULL },
   { 0x13F4A0ULL, 0x0012020B09020000ULL },
};

static inline float bitsToFloat(uint32_t u)
{
   union { uint32_t u; float f; } cvt;
   cvt.u = u;
   return cvt.f;
}

static inline int isKnownLv1Vid12Sig(uint64_t val)
{
   return val == LV1_SIG_VID12_STOCK   ||
          val == LV1_SIG_VID12_1440P50 ||
          val == LV1_SIG_VID12_4K24    ||
          val == LV1_SIG_VID12_1440P30 ||
          val == LV1_SIG_VID12_720P120 ||
          val == LV1_SIG_VID12_1080P93;
}

static inline int verifyVshSignature(uint32_t pid)
{
   uint32_t s2 = 0, s1 = 0, s10 = 0, s11 = 0, s1b = 0;
   if (ps3mapiGetProcMem(pid, 0x00699F98ULL, &s2,  4) != 0) return 0;
   if (ps3mapiGetProcMem(pid, 0x00699FF0ULL, &s1,  4) != 0) return 0;
   if (ps3mapiGetProcMem(pid, 0x0069A0F8ULL, &s10, 4) != 0) return 0;
   if (ps3mapiGetProcMem(pid, 0x0069A1D4ULL, &s11, 4) != 0) return 0;
   if (ps3mapiGetProcMem(pid, 0x0069E978ULL, &s1b, 4) != 0) return 0;
   return (s2 == 2 && s1 == 1 && s10 == 10 && s11 == 11 && s1b == 1);
}

static inline uint32_t findVshProcessPid(void)
{
   uint32_t pids[16];
   if (ps3mapiGetAllProcPid(pids) == 0) {
      for (int i = 0; i < 16; i++) {
         if (pids[i] == 0) continue;
         char name[256];
         if (ps3mapiGetProcName(pids[i], name) == 0) {
            if (strstr(name, "vsh") != NULL || strstr(name, "VSH") != NULL) {
               if (verifyVshSignature(pids[i])) return pids[i];
            }
         }
      }
      for (int i = 0; i < 16; i++) {
         if (pids[i] != 0 && verifyVshSignature(pids[i])) return pids[i];
      }
   }
   if (verifyVshSignature(0x01000300U)) return 0x01000300U;
   return 0;
}

static inline void readHiResStatus(HiResStatus *st)
{
   memset(st, 0, sizeof(*st));
   st->cpuTempC = -1;
   st->rsxTempC = -1;

   uint32_t rawCpu = 0, rawRsx = 0;
   if (getConsoleTemperature(THERMAL_ZONE_CPU, &rawCpu) == 0) st->cpuTempC = getTemperatureCelsius(rawCpu);
   if (getConsoleTemperature(THERMAL_ZONE_RSX, &rawRsx) == 0) st->rsxTempC = getTemperatureCelsius(rawRsx);

   uint64_t v12H = peekLv1(0x13EE00ULL);
   uint64_t v12V = peekLv1(0x13EE10ULL);
   uint64_t v11H = peekLv1(0x13EDC8ULL);
   uint64_t clkMap = peekLv1(0x13F4E0ULL);

   if (isKnownLv1Vid12Sig(v12H) && clkMap == LV1_SIG_CLKMAP_STOCK) {
      st->lv1Ok = 1;
      st->vid12W    = (uint32_t)((v12H >> 32) & 0xFFFFU) + 1U;
      st->vid12HTot = (uint32_t)(v12H & 0xFFFFU) + 1U;
      st->vid12H    = (uint32_t)((v12V >> 32) & 0xFFFFU) + 1U;
      st->vid12VTot = (uint32_t)(v12V & 0xFFFFU) + 1U;

      uint64_t v11V = peekLv1(0x13EDD8ULL);
      st->vid11W = (uint32_t)((v11H >> 32) & 0xFFFFU) + 1U;
      st->vid11H = (uint32_t)((v11V >> 32) & 0xFFFFU) + 1U;
      st->vid11IsStock = (v11H == LV1_SIG_VID11_STOCK);

      uint64_t pll3 = peekLv1(0x13F420ULL);
      st->pll3Mhz = bitsToFloat((uint32_t)(pll3 & 0xFFFFFFFFULL));

      uint64_t act0 = peekLv1(0x376920ULL);
      uint64_t act1 = peekLv1(0x376928ULL);
      st->activeVid = (uint32_t)(act0 >> 32);
      st->activeW   = (uint32_t)(act0 & 0xFFFFFFFFULL);
      st->activeH   = (uint32_t)(act1 >> 32);

      if      (v12H == LV1_SIG_VID12_STOCK)   st->detectedLv1 = DETECTED_STOCK;
      else if (v12H == LV1_SIG_VID12_1440P50) st->detectedLv1 = DETECTED_1440P50;
      else if (v12H == LV1_SIG_VID12_4K24)    st->detectedLv1 = DETECTED_4K24;
      else if (v12H == LV1_SIG_VID12_1440P30) st->detectedLv1 = DETECTED_1440P30;
      else if (v12H == LV1_SIG_VID12_720P120) st->detectedLv1 = DETECTED_720P120;
      else if (v12H == LV1_SIG_VID12_1080P93) st->detectedLv1 = DETECTED_1080P93;
      else                                    st->detectedLv1 = DETECTED_CUSTOM;
   }

   uint32_t pid = findVshProcessPid();
   if (pid != 0) {
      st->vshPid = pid;
      st->vshOk  = 1;
      (void)ps3mapiGetProcMem(pid, 0x0069A008ULL, &st->vshRes1,  sizeof(VshResSlot));
      (void)ps3mapiGetProcMem(pid, 0x00699FB0ULL, &st->vshRes2,  sizeof(VshResSlot));
      (void)ps3mapiGetProcMem(pid, 0x0069A110ULL, &st->vshRes10, sizeof(VshResSlot));
      (void)ps3mapiGetProcMem(pid, 0x0069A1ECULL, &st->vshRes11, sizeof(VshResSlot));
   }
}

static inline int applyLv1TableVerified(const Lv1Poke *list, size_t count)
{
   for (size_t i = 0; i < count; i++) {
      pokeLv1(list[i].addr, list[i].val);
   }
   for (size_t i = 0; i < count; i++) {
      if (peekLv1(list[i].addr) != list[i].val) return -1;
   }
   return 0;
}

static inline int writeVshSlotVerified(uint32_t pid, uint64_t addr, const VshResSlot *slot)
{
   if (ps3mapiSetProcMem(pid, addr, slot, sizeof(VshResSlot)) != 0) return -1;
   VshResSlot rb;
   memset(&rb, 0, sizeof(rb));
   if (ps3mapiGetProcMem(pid, addr, &rb, sizeof(VshResSlot)) != 0) return -2;
   if (memcmp(&rb, slot, sizeof(VshResSlot)) != 0) return -3;
   return 0;
}

static inline void writeModeMarkerFile(HiResProfile profile)
{
   const char *path = "/dev_hdd0/tmp/ps3_himode_active";
   if (profile == PROFILE_STOCK) {
      (void)cellFsUnlink(path);
      return;
   }
   const char *tag = "1440p50\n";
   if (profile == PROFILE_4K24)    tag = "4k24\n";
   if (profile == PROFILE_1440P30) tag = "1440p30\n";
   if (profile == PROFILE_720P120) tag = "720p120\n";
   if (profile == PROFILE_1080P93) tag = "1080p93\n";

   int fd = -1;
   if (cellFsOpen(path, CELL_FS_O_CREAT | CELL_FS_O_WRONLY | CELL_FS_O_TRUNC, &fd, NULL, 0) == CELL_FS_SUCCEEDED) {
      uint64_t written = 0;
      (void)cellFsWrite(fd, tag, strlen(tag), &written);
      (void)cellFsClose(fd);
   }
}

// Applies the selected profile in RAM only.
// Returns 0 on verified success, negative on safety refusal / error, writing a German status message to msgOut.
static inline int applyHiResProfile(HiResProfile profile, HybridSlotMode slotMode, char *msgOut, size_t msgCap)
{
   HiResStatus st;
   readHiResStatus(&st);

   if (!st.lv1Ok) {
      snprintf(msgOut, msgCap, "Abbruch: LV1-Signatur nicht erkannt (CFW-Syscalls aktiv? Evilnat 4.93?)");
      return -1;
   }
   if (!st.vshOk || st.vshPid == 0) {
      snprintf(msgOut, msgCap, "Abbruch: vsh.self ueber PS3MAPI nicht gefunden (Cobra 8.5 aktiv?)");
      return -2;
   }
   if (st.activeVid == 12) {
      snprintf(msgOut, msgCap, "Sicherheitsstopp: vid=12 aktiv! Erst im XMB auf Standard 1080p60/720p60 wechseln.");
      return -3;
   }

   // Step 1: Always ensure vid=11 (1080p60) + A[1]/B[1] + clk_map are 100% stock
   if (applyLv1TableVerified(kLv1StockBase, sizeof(kLv1StockBase) / sizeof(kLv1StockBase[0])) != 0) {
      snprintf(msgOut, msgCap, "Fehler: LV1 Basis-Readback fehlgeschlagen (vid=11 Stock).");
      return -4;
   }

   // Step 2: Patch LV1 vid=12 + A[3]/B[3] for target profile
   const Lv1Poke *tbl = kLv1Vid12_Stock;
   size_t tblCount = sizeof(kLv1Vid12_Stock) / sizeof(kLv1Vid12_Stock[0]);
   uint32_t targetW = 1920, targetH = 1080;

   if (profile == PROFILE_1440P50) {
      tbl = kLv1Vid12_1440p50;
      tblCount = sizeof(kLv1Vid12_1440p50) / sizeof(kLv1Vid12_1440p50[0]);
      targetW = 2560; targetH = 1440;
   } else if (profile == PROFILE_4K24) {
      tbl = kLv1Vid12_4k24;
      tblCount = sizeof(kLv1Vid12_4k24) / sizeof(kLv1Vid12_4k24[0]);
      targetW = 3840; targetH = 2160;
   } else if (profile == PROFILE_1440P30) {
      tbl = kLv1Vid12_1440p30;
      tblCount = sizeof(kLv1Vid12_1440p30) / sizeof(kLv1Vid12_1440p30[0]);
      targetW = 2560; targetH = 1440;
   } else if (profile == PROFILE_720P120) {
      tbl = kLv1Vid12_720p120;
      tblCount = sizeof(kLv1Vid12_720p120) / sizeof(kLv1Vid12_720p120[0]);
      targetW = 1280; targetH = 720;
   } else if (profile == PROFILE_1080P93) {
      tbl = kLv1Vid12_1080p93;
      tblCount = sizeof(kLv1Vid12_1080p93) / sizeof(kLv1Vid12_1080p93[0]);
      targetW = 1920; targetH = 1080;
   }

   if (applyLv1TableVerified(tbl, tblCount) != 0) {
      snprintf(msgOut, msgCap, "Fehler: LV1 vid=12 / PLL Readback fehlgeschlagen!");
      return -5;
   }

   // Step 3: Patch VSH resolution tables cleanly per mode
   const VshResSlot stock1080   = { 11, 1920, 1080, 0 };
   const VshResSlot stock720    = {  9, 1280,  720, 0 };
   const VshResSlot stock1600_a = { 11, 1600, 1080, 3 };
   const VshResSlot stock1600_b = { 12, 1600, 1080, 3 };
   const VshResSlot stock1440_a = { 11, 1440, 1080, 3 };
   const VshResSlot stock1440_b = { 12, 1440, 1080, 3 };
   const VshResSlot hiResSlot   = { 12, targetW, targetH, 0 };

   // resId=1 (1080p): Stock 1080p60 for Hybrid/720p120/Stock; vid=12 1920x1080 ONLY for 1080p93
   const VshResSlot *res1Target = (profile == PROFILE_1080P93) ? &hiResSlot : &stock1080;
   if (writeVshSlotVerified(st.vshPid, 0x0069A008ULL, res1Target) != 0 ||
       writeVshSlotVerified(st.vshPid, 0x0069E990ULL, res1Target) != 0) {
      snprintf(msgOut, msgCap, "Fehler: VSH resId=1 (1080p) Readback fehlgeschlagen!");
      return -6;
   }

   // resId=2 (720p): vid=12 1280x720 ONLY for 720p120; Stock vid=9 720p60 for all other modes
   const VshResSlot *res2Target = (profile == PROFILE_720P120) ? &hiResSlot : &stock720;
   if (writeVshSlotVerified(st.vshPid, 0x00699FB0ULL, res2Target) != 0 ||
       writeVshSlotVerified(st.vshPid, 0x0069E938ULL, res2Target) != 0) {
      snprintf(msgOut, msgCap, "Fehler: VSH resId=2 (720p) Readback fehlgeschlagen!");
      return -7;
   }

   // Hybrid sub-slots (resId=10 1600x1080 & resId=11 1440x1080)
   int isHybridMode = (profile == PROFILE_1440P50 || profile == PROFILE_4K24 || profile == PROFILE_1440P30);
   int patch10 = (profile == PROFILE_1080P93) || (isHybridMode && (slotMode == SLOTS_BOTH || slotMode == SLOTS_1600ONLY));
   int patch11 = (profile == PROFILE_1080P93) || (isHybridMode && (slotMode == SLOTS_BOTH || slotMode == SLOTS_1440ONLY));

   const VshResSlot *s10a = patch10 ? &hiResSlot : &stock1600_a;
   const VshResSlot *s10b = patch10 ? &hiResSlot : &stock1600_b;
   const VshResSlot *s11a = patch11 ? &hiResSlot : &stock1440_a;
   const VshResSlot *s11b = patch11 ? &hiResSlot : &stock1440_b;

   if (writeVshSlotVerified(st.vshPid, 0x0069A110ULL, s10a) != 0 ||
       writeVshSlotVerified(st.vshPid, 0x0069A13CULL, s10b) != 0 ||
       writeVshSlotVerified(st.vshPid, 0x0069EA98ULL, s10a) != 0 ||
       writeVshSlotVerified(st.vshPid, 0x0069EAC4ULL, s10b) != 0 ||
       writeVshSlotVerified(st.vshPid, 0x0069A1ECULL, s11a) != 0 ||
       writeVshSlotVerified(st.vshPid, 0x0069A218ULL, s11b) != 0 ||
       writeVshSlotVerified(st.vshPid, 0x0069EB74ULL, s11a) != 0 ||
       writeVshSlotVerified(st.vshPid, 0x0069EBA0ULL, s11b) != 0) {
      snprintf(msgOut, msgCap, "Fehler: VSH Hybrid-Slot Readback fehlgeschlagen!");
      return -8;
   }

   writeModeMarkerFile(profile);

   if (profile == PROFILE_1440P50) {
      snprintf(msgOut, msgCap, "1440p @ 50 Hz gepatcht! Tipp: 1080p sicherheitshalber neu waehlen (Monitor empfohlen).");
   } else if (profile == PROFILE_4K24) {
      snprintf(msgOut, msgCap, "4K UHD @ 24 Hz gepatcht! Tipp: 1080p sicherheitshalber einmal neu auswaehlen.");
   } else if (profile == PROFILE_1440P30) {
      snprintf(msgOut, msgCap, "1440p @ 30 Hz (Safe) gepatcht! Tipp: 1080p sicherheitshalber einmal neu waehlen.");
   } else if (profile == PROFILE_720P120) {
      snprintf(msgOut, msgCap, "720p @ 120 Hz gepatcht! Jetzt 720p in den Anzeige-Einstellungen auswaehlen.");
   } else if (profile == PROFILE_1080P93) {
      snprintf(msgOut, msgCap, "1080p @ 93,7 Hz gepatcht! Jetzt 1080p in den Anzeige-Einstellungen neu auswaehlen.");
   } else {
      snprintf(msgOut, msgCap, "Stock 1080p60 & 720p60 komplett wiederhergestellt & 100%% verifiziert!");
   }
   return 0;
}

// ---- Auto-Boot Config + /dev_hdd0/boot_plugins.txt Management (HDD-only, 0% Flash!) ----
typedef struct {
   int            enabled;
   HiResProfile   profile;
   HybridSlotMode slots;
   int            inBootPluginsTxt;
} AutoBootConfig;

static inline int fsFileExists(const char *path)
{
   CellFsStat st;
   return cellFsStat(path, &st) == CELL_FS_SUCCEEDED;
}

static inline int fsReadWholeText(const char *path, char *buf, size_t cap)
{
   if (cap < 2) return -1;
   buf[0] = '\0';
   int fd = -1;
   if (cellFsOpen(path, CELL_FS_O_RDONLY, &fd, NULL, 0) != CELL_FS_SUCCEEDED) return -1;
   uint64_t total = 0;
   while (total + 1 < cap) {
      uint64_t got = 0;
      if (cellFsRead(fd, buf + total, cap - 1 - total, &got) != CELL_FS_SUCCEEDED || got == 0) break;
      total += got;
   }
   (void)cellFsClose(fd);
   buf[total] = '\0';
   return (int)total;
}

static inline int fsWriteWholeText(const char *path, const char *buf)
{
   int fd = -1;
   if (cellFsOpen(path, CELL_FS_O_CREAT | CELL_FS_O_WRONLY | CELL_FS_O_TRUNC, &fd, NULL, 0) != CELL_FS_SUCCEEDED) {
      return -1;
   }
   size_t len = strlen(buf);
   uint64_t written = 0;
   int rc = (cellFsWrite(fd, buf, len, &written) == CELL_FS_SUCCEEDED && written == len) ? 0 : -2;
   (void)cellFsClose(fd);
   return rc;
}

static inline int isPluginInBootPluginsTxt(void)
{
   char buf[4096];
   if (fsReadWholeText(TEE_BOOT_PLUGINS_TXT, buf, sizeof(buf)) < 0) return 0;
   return strstr(buf, "tee_hires_boot.sprx") != NULL;
}

static inline void readAutoBootConfig(AutoBootConfig *cfg)
{
   memset(cfg, 0, sizeof(*cfg));
   cfg->profile = PROFILE_1440P50;
   cfg->slots   = SLOTS_BOTH;
   cfg->inBootPluginsTxt = isPluginInBootPluginsTxt();

   char buf[512];
   if (fsReadWholeText(TEE_AUTOBOOT_CFG_PATH, buf, sizeof(buf)) <= 0) return;

   int en = 0, pr = 0, sl = 0;
   const char *p = buf;
   while (*p) {
      if      (strncmp(p, "enabled=", 8) == 0) en = p[8] - '0';
      else if (strncmp(p, "profile=", 8) == 0) pr = p[8] - '0';
      else if (strncmp(p, "slots=",   6) == 0) sl = p[6] - '0';
      while (*p && *p != '\n') p++;
      if (*p == '\n') p++;
   }
   if (pr < 0 || pr >= PROFILE_STOCK) pr = PROFILE_1440P50;
   if (sl < 0 || sl >= SLOTS_COUNT)   sl = SLOTS_BOTH;
   cfg->enabled = (en == 1 && cfg->inBootPluginsTxt);
   cfg->profile = (HiResProfile)pr;
   cfg->slots   = (HybridSlotMode)sl;
}

static inline int updateBootPluginsTxt(int addEntry)
{
   char oldBuf[4096];
   int hasOld = (fsReadWholeText(TEE_BOOT_PLUGINS_TXT, oldBuf, sizeof(oldBuf)) >= 0);

   if (hasOld && !fsFileExists(TEE_BOOT_PLUGINS_BAK)) {
      (void)fsWriteWholeText(TEE_BOOT_PLUGINS_BAK, oldBuf);
   }

   char newBuf[4096];
   size_t outPos = 0;
   int lineCount = 0;
   newBuf[0] = '\0';

   if (hasOld) {
      const char *p = oldBuf;
      while (*p) {
         const char *start = p;
         while (*p && *p != '\n' && *p != '\r') p++;
         size_t len = (size_t)(p - start);
         while (*p == '\r' || *p == '\n') p++;

         while (len > 0 && (*start == ' ' || *start == '\t')) { start++; len--; }
         while (len > 0 && (start[len - 1] == ' ' || start[len - 1] == '\t')) len--;
         if (len == 0) continue;

         char line[512];
         if (len >= sizeof(line)) len = sizeof(line) - 1;
         memcpy(line, start, len);
         line[len] = '\0';
         if (strstr(line, "tee_hires_boot.sprx") != NULL) continue;

         if (outPos + len + 2 < sizeof(newBuf)) {
            memcpy(newBuf + outPos, line, len);
            outPos += len;
            newBuf[outPos++] = '\n';
            newBuf[outPos] = '\0';
            lineCount++;
         }
      }
   }

   if (addEntry) {
      if (lineCount >= 7) return -10;
      size_t plen = strlen(TEE_AUTOBOOT_PLUGIN_PATH);
      if (outPos + plen + 2 >= sizeof(newBuf)) return -11;
      memcpy(newBuf + outPos, TEE_AUTOBOOT_PLUGIN_PATH, plen);
      outPos += plen;
      newBuf[outPos++] = '\n';
      newBuf[outPos] = '\0';
   }

   return fsWriteWholeText(TEE_BOOT_PLUGINS_TXT, newBuf);
}

static inline const char *getProfileShortName(HiResProfile p)
{
   switch (p) {
      case PROFILE_1440P50: return "1440p @ 50 Hz";
      case PROFILE_4K24:    return "4K @ 24 Hz";
      case PROFILE_1440P30: return "1440p @ 30 Hz";
      case PROFILE_720P120: return "720p @ 120 Hz";
      case PROFILE_1080P93: return "1080p @ 93,7 Hz";
      default:              return "Stock 1080p60";
   }
}

static inline int setAutoBootEnabled(int enable, HiResProfile profile, HybridSlotMode slots, char *msgOut, size_t msgCap)
{
   if (!enable || profile == PROFILE_STOCK) {
      (void)cellFsUnlink(TEE_AUTOBOOT_CFG_PATH);
      if (updateBootPluginsTxt(0) != 0) {
         snprintf(msgOut, msgCap, "Hinweis: autoboot.cfg geloescht, aber boot_plugins.txt nicht beschreibbar.");
         return -1;
      }
      snprintf(msgOut, msgCap, "Auto-Boot DEAKTIVIERT (sauber aus /dev_hdd0/boot_plugins.txt entfernt).");
      return 0;
   }

   if (!fsFileExists(TEE_AUTOBOOT_PLUGIN_PATH)) {
      snprintf(msgOut, msgCap, "Fehler: tee_hires_boot.sprx fehlt im App-Ordner (PKG neu installieren!).");
      return -2;
   }

   char cfgText[128];
   snprintf(cfgText, sizeof(cfgText), "enabled=1\nprofile=%d\nslots=%d\n", (int)profile, (int)slots);
   if (fsWriteWholeText(TEE_AUTOBOOT_CFG_PATH, cfgText) != 0) {
      snprintf(msgOut, msgCap, "Fehler: Konnte autoboot.cfg nicht schreiben.");
      return -3;
   }

   int brc = updateBootPluginsTxt(1);
   if (brc == -10) {
      snprintf(msgOut, msgCap, "Fehler: boot_plugins.txt hat schon 7 Plugins (Cobra-Limit).");
      return -4;
   } else if (brc != 0) {
      snprintf(msgOut, msgCap, "Fehler: Konnte /dev_hdd0/boot_plugins.txt nicht aktualisieren.");
      return -5;
   }

   snprintf(msgOut, msgCap, "Auto-Boot AN: %s startet ab jetzt automatisch bei jedem Boot!", getProfileShortName(profile));
   return 0;
}

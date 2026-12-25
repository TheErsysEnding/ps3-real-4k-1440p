// TEE 4K / 1440p / 120Hz Hybrid Patcher v1.10 — Modern 1080p PS3 Homebrew GUI
// RAM-only LV1 + VSH patcher for Evilnat 4.93 (Cobra 8.5):
// Supports 1440p50 Hybrid, 4K24 Hybrid, 1440p30 Safe, Native 720p 120Hz (Stock PLL),
// 1080p 93.7Hz (225 MHz), and instant Stock Restore.

#include <sys/process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "app.h"
#include "gfx.h"
#include "font.h"
#include "pad.h"
#include "ui/label.h"
#include "ui/slice.h"
#include "ui/console-glyphs.h"
#include "ps3_hires_patcher.h"

SYS_PROCESS_PARAM(1001, 0x10000)

// Embedded Manrope fonts (linked from prebuilt PPU objects)
extern const unsigned char manropeRegularData[];
extern const unsigned int  manropeRegularDataSize;
extern const unsigned char manropeSemiBoldData[];
extern const unsigned int  manropeSemiBoldDataSize;
extern const unsigned char manropeBoldData[];
extern const unsigned int  manropeBoldDataSize;

// ---- Theme Palette (Obsidian + Warm Ember Gold/Orange) ----
#define COL_BG_DARK        0xFF0A0C12u
#define COL_CARD_IDLE      0xE6131722u
#define COL_CARD_FOCUS     0xF51C2334u
#define COL_CARD_SIDE      0xE8111520u
#define COL_BORDER_IDLE    0x33FFFFFFu
#define COL_BORDER_SUBTLE  0x24FFFFFFu
#define COL_ACCENT_ORANGE  0xFFFF8A1Eu
#define COL_ACCENT_GOLD    0xFFFFC145u
#define COL_ACCENT_CYAN    0xFF38D9F5u
#define COL_ACCENT_GREEN   0xFF34D399u
#define COL_ACCENT_PURPLE  0xFFC084FCu
#define COL_ACCENT_RED     0xFFF87171u
#define COL_TEXT_PRIMARY   0xFFF5F7FCu
#define COL_TEXT_SECONDARY 0xFFA3AFC2u
#define COL_TEXT_MUTED     0xFF727F96u
#define COL_TEXT_DARK      0xFF0A0C12u

// ---- Procedural UI Textures ----
static GfxTexture gBgTex;
static GfxTexture gCardFillTex;
static GfxTexture gCardBorderTex;
static GfxTexture gPillTex;
static int gGlyphsLoaded = 0;

static Font gFontReg;
static Font gFontSemi;
static Font gFontBold;
static Font *fReg  = NULL;
static Font *fSemi = NULL;
static Font *fBold = NULL;

static float clampf01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

static float sdRoundBox(float px, float py, float bx, float by, float r)
{
   float qx = fabsf(px) - (bx - r);
   float qy = fabsf(py) - (by - r);
   float ox = qx > 0.0f ? qx : 0.0f;
   float oy = qy > 0.0f ? qy : 0.0f;
   float inD = (qx > qy ? qx : qy);
   if (inD > 0.0f) inD = 0.0f;
   return sqrtf(ox * ox + oy * oy) + inD - r;
}

static GfxTexture makeRoundedFillTexture(int size, float radius)
{
   GfxTexture tex;
   memset(&tex, 0, sizeof(tex));
   uint32_t *pix = (uint32_t *)malloc((size_t)size * (size_t)size * 4);
   if (!pix) return tex;

   float half = (float)size * 0.5f;
   for (int y = 0; y < size; y++) {
      for (int x = 0; x < size; x++) {
         float d = sdRoundBox((float)x + 0.5f - half, (float)y + 0.5f - half, half - 1.0f, half - 1.0f, radius);
         float a = clampf01(0.5f - d);
         uint32_t alpha = (uint32_t)(a * 255.0f + 0.5f);
         pix[y * size + x] = (alpha << 24) | 0x00FFFFFFu;
      }
   }
   tex.offset = uploadGfxTexture(pix, size, size, size * 4);
   tex.w = size;
   tex.h = size;
   tex.pitch = size * 4;
   free(pix);
   return tex;
}

static GfxTexture makeRoundedBorderTexture(int size, float radius, float thickness)
{
   GfxTexture tex;
   memset(&tex, 0, sizeof(tex));
   uint32_t *pix = (uint32_t *)malloc((size_t)size * (size_t)size * 4);
   if (!pix) return tex;

   float half = (float)size * 0.5f;
   for (int y = 0; y < size; y++) {
      for (int x = 0; x < size; x++) {
         float d = sdRoundBox((float)x + 0.5f - half, (float)y + 0.5f - half, half - 1.5f, half - 1.5f, radius);
         float outer = clampf01(0.5f - d);
         float inner = clampf01(0.5f - (d + thickness));
         float a = clampf01(outer - inner);
         uint32_t alpha = (uint32_t)(a * 255.0f + 0.5f);
         pix[y * size + x] = (alpha << 24) | 0x00FFFFFFu;
      }
   }
   tex.offset = uploadGfxTexture(pix, size, size, size * 4);
   tex.w = size;
   tex.h = size;
   tex.pitch = size * 4;
   free(pix);
   return tex;
}

static GfxTexture makeAmbientBackgroundTexture(void)
{
   const int W = 240, H = 135;
   GfxTexture tex;
   memset(&tex, 0, sizeof(tex));
   uint32_t *pix = (uint32_t *)malloc((size_t)W * (size_t)H * 4);
   if (!pix) return tex;

   for (int y = 0; y < H; y++) {
      float fy = (float)y / (float)(H - 1);
      for (int x = 0; x < W; x++) {
         float fx = (float)x / (float)(W - 1);
         float r = 10.0f + (1.0f - fy) * 5.0f;
         float g = 12.0f + (1.0f - fy) * 6.0f;
         float b = 18.0f + (1.0f - fy) * 10.0f;

         float dx1 = (fx - 0.14f) * 1.55f;
         float dy1 = (fy - 0.10f) * 1.35f;
         float g1  = expf(-(dx1 * dx1 + dy1 * dy1) * 4.2f);
         r += g1 * 56.0f; g += g1 * 24.0f; b += g1 * 6.0f;

         float dx2 = (fx - 0.88f) * 1.45f;
         float dy2 = (fy - 0.86f) * 1.35f;
         float g2  = expf(-(dx2 * dx2 + dy2 * dy2) * 3.8f);
         r += g2 * 10.0f; g += g2 * 22.0f; b += g2 * 48.0f;

         float dx3 = (fx - 0.82f) * 1.8f;
         float dy3 = (fy - 0.12f) * 1.8f;
         float g3  = expf(-(dx3 * dx3 + dy3 * dy3) * 6.5f);
         r += g3 * 22.0f; g += g3 * 14.0f; b += g3 * 4.0f;

         uint32_t ri = (uint32_t)(r > 255.0f ? 255.0f : r);
         uint32_t gi = (uint32_t)(g > 255.0f ? 255.0f : g);
         uint32_t bi = (uint32_t)(b > 255.0f ? 255.0f : b);
         pix[y * W + x] = 0xFF000000u | (ri << 16) | (gi << 8) | bi;
      }
   }
   tex.offset = uploadGfxTexture(pix, W, H, W * 4);
   tex.w = W;
   tex.h = H;
   tex.pitch = W * 4;
   free(pix);
   return tex;
}

static void drawRoundedPanel(int x, int y, int w, int h, uint32_t fillColor, uint32_t borderColor)
{
   SpriteRegion src = { 0, 0, gCardFillTex.w, gCardFillTex.h };
   if ((fillColor >> 24) > 0 && gCardFillTex.offset) {
      NineSlice ns;
      initNineSlice(&ns, gCardFillTex, x, y, w, h, src, 20, 20);
      ns.tint = fillColor;
      drawNineSlice(&ns);
   }
   if ((borderColor >> 24) > 0 && gCardBorderTex.offset) {
      NineSlice nb;
      initNineSlice(&nb, gCardBorderTex, x, y, w, h, src, 20, 20);
      nb.tint = borderColor;
      drawNineSlice(&nb);
   }
}

static void drawPill(int x, int y, int w, int h, uint32_t fillColor)
{
   if (!gPillTex.offset || (fillColor >> 24) == 0) return;
   SpriteRegion src = { 0, 0, gPillTex.w, gPillTex.h };
   NineSlice ns;
   initNineSlice(&ns, gPillTex, x, y, w, h, src, 14, 14);
   ns.tint = fillColor;
   drawNineSlice(&ns);
}

static uint32_t withAlpha(uint32_t argb, uint32_t a)
{
   if (a > 255u) a = 255u;
   return (argb & 0x00FFFFFFu) | (a << 24);
}

static void initFontsSafe(void)
{
   gFontReg  = openFontMemory(manropeRegularData,  manropeRegularDataSize);
   gFontSemi = openFontMemory(manropeSemiBoldData, manropeSemiBoldDataSize);
   gFontBold = openFontMemory(manropeBoldData,     manropeBoldDataSize);

   if (!gFontReg.open)  gFontReg  = openSystemFont(FONT_SANS);
   if (!gFontSemi.open) gFontSemi = gFontReg.open ? gFontReg : openSystemFont(FONT_SANS);
   if (!gFontBold.open) gFontBold = gFontSemi.open ? gFontSemi : openSystemFont(FONT_SANS);

   fReg  = &gFontReg;
   fSemi = &gFontSemi;
   fBold = &gFontBold;
}

static void termFontsSafe(void)
{
   if (gFontBold.open && gFontBold.buffer != gFontSemi.buffer && gFontBold.buffer != gFontReg.buffer) closeFont(&gFontBold);
   if (gFontSemi.open && gFontSemi.buffer != gFontReg.buffer) closeFont(&gFontSemi);
   if (gFontReg.open) closeFont(&gFontReg);
}

// ---- Profile Metadata (6 Live-Verified Profiles) ----
typedef struct {
   const char *title;
   const char *badge;
   uint32_t    badgeBg;
   uint32_t    badgeFg;
   uint32_t    accent;
   const char *spec;
   const char *desc;
} ProfileInfo;

static const ProfileInfo kProfiles[PROFILE_COUNT] = {
   {
      "1440p @ 50 Hz  (Hybrid)",
      "MONITOR",
      0xFFFB923Cu, COL_TEXT_DARK, COL_ACCENT_ORANGE,
      "2560 x 1440 @ 50,00 Hz  |  216,0 MHz  |  XMB bleibt 1080p60",
      "Besser fuer Monitore (TVs machen bei 1440p50 oft Probleme). Ideal fuer TEE Vanced & TEEpy Birds."
   },
   {
      "4K UHD @ 24 Hz  (Hybrid)",
      "4K UHD",
      0xFFFACC15u, COL_TEXT_DARK, COL_ACCENT_GOLD,
      "3840 x 2160 @ 24,00 Hz  |  216,0 MHz  |  XMB bleibt 1080p60",
      "Echtes unskaliertes 4K Kino-Signal fuer TVs & Monitore. Danach 1080p kurz neu auswaehlen."
   },
   {
      "1440p @ 30 Hz  (Hybrid Safe)",
      "SAFE / FAT",
      0xFF38D9F5u, COL_TEXT_DARK, COL_ACCENT_CYAN,
      "2560 x 1440 @ 30,00 Hz  |  148,5 MHz Stock-Takt  |  XMB bleibt 1080p60",
      "Kein HDMI-Overclock noetig. Maximale Kompatibilitaet fuer PS3 Fat (SiI9132) & aeltere Kabel."
   },
   {
      "720p @ 120 Hz  (Native CEA)",
      "120 FPS",
      0xFF34D399u, COL_TEXT_DARK, COL_ACCENT_GREEN,
      "1280 x 720 @ 120,00 Hz  |  148,5 MHz Stock-Takt  |  Kein Overclock",
      "Echte 120 FPS im Vollbild (danach 720p auswaehlen). 1080p bleibt sicherer 60 Hz Fallback."
   },
   {
      "1080p @ 93,7 Hz  (High-Hz)",
      "93 FPS · MON",
      0xFFC084FCu, COL_TEXT_DARK, COL_ACCENT_PURPLE,
      "1920 x 1080 @ 93,73 Hz  |  225,0 MHz  |  Vollbild-XMB & 1080p-Games",
      "Hoechster stabiler Full-HD-Takt (fuer Monitore; danach 1080p neu waehlen). 720p = 60 Hz Fallback."
   },
   {
      "Stock 1080p60 & 720p60 wiederherstellen",
      "ORIGINAL",
      0xFF334155u, COL_TEXT_PRIMARY, 0xFF94A3B8u,
      "Original LV1 vid=11/12 + Original VSH-Tabellen (1080p60 & 720p60)",
      "Entfernt jeden temporaeren RAM-Patch sofort wieder ohne Neustart der Konsole."
   }
};

static const char *kSlotModeNames[SLOTS_COUNT] = {
   "Beide Slots (1600x1080 + 1440x1080)",
   "Nur 1600x1080 (resId 10)",
   "Nur 1440x1080 (resId 11)"
};

// ---- Persistent UI Labels ----
typedef struct {
   Label brandBadge;
   Label appTitle;
   Label appSub;
   Label ramPill;
   Label statusPill;

   Label cardTitle[PROFILE_COUNT];
   Label cardBadge[PROFILE_COUNT];
   Label cardSpec[PROFILE_COUNT];
   Label cardDesc[PROFILE_COUNT];
   Label cardActiveTag;
   Label cardBootTag;

   Label slotHeader;
   Label slotValue;
   Label slotHint;

   Label teleTitle;
   Label teleKey[8];
   Label teleVal[8];

   Label safeTitle;
   Label safeLine[6];

   Label toastLbl;

   Label footNav;
   Label footSlot;
   Label footApply;
   Label footAutoBoot;
   Label footRefresh;
   Label footExit;
} AppLabels;

static AppLabels L;
static HiResStatus gStatus;
static AutoBootConfig gAutoBoot;
static int gSelected = PROFILE_1440P50;
static int gSlotMode = SLOTS_BOTH;

static int  gToastFrames = 0;
static int  gToastError  = 0;
static char gToastText[256] = "";
static uint32_t gStatusPillColor = 0xFF334155u;

static int isProfileActiveInStatus(int idx, const HiResStatus *st)
{
   if (!st->lv1Ok || !st->vshOk) return 0;
   int anyHybrid = (st->vshRes10.vid == 12 && st->vshRes10.w >= 2560) ||
                   (st->vshRes11.vid == 12 && st->vshRes11.w >= 2560);
   int is720Routed  = (st->vshRes2.vid == 12 && st->vshRes2.w == 1280);
   int is1080Routed = (st->vshRes1.vid == 12 && st->vshRes1.w == 1920);

   if (idx == PROFILE_1440P50) return st->detectedLv1 == DETECTED_1440P50 && anyHybrid;
   if (idx == PROFILE_4K24)    return st->detectedLv1 == DETECTED_4K24    && anyHybrid;
   if (idx == PROFILE_1440P30) return st->detectedLv1 == DETECTED_1440P30 && anyHybrid;
   if (idx == PROFILE_720P120) return st->detectedLv1 == DETECTED_720P120 && is720Routed;
   if (idx == PROFILE_1080P93) return st->detectedLv1 == DETECTED_1080P93 && is1080Routed;
   if (idx == PROFILE_STOCK)   return st->detectedLv1 == DETECTED_STOCK   && !anyHybrid && !is720Routed && !is1080Routed;
   return 0;
}

static void refreshTelemetryLabels(void)
{
   readHiResStatus(&gStatus);
   readAutoBootConfig(&gAutoBoot);

   char buf[128];

   if (!gStatus.lv1Ok || !gStatus.vshOk) {
      setLabelText(&L.statusPill, "SYSCALLS / FW FEHLER");
      setLabelColor(&L.statusPill, COL_TEXT_PRIMARY);
      gStatusPillColor = 0xFF991B1Bu;
   } else if (isProfileActiveInStatus(PROFILE_1440P50, &gStatus)) {
      setLabelText(&L.statusPill, "AKTIV: 1440p 50 Hz");
      setLabelColor(&L.statusPill, COL_TEXT_DARK);
      gStatusPillColor = COL_ACCENT_ORANGE;
   } else if (isProfileActiveInStatus(PROFILE_4K24, &gStatus)) {
      setLabelText(&L.statusPill, "AKTIV: 4K 24 Hz");
      setLabelColor(&L.statusPill, COL_TEXT_DARK);
      gStatusPillColor = COL_ACCENT_GOLD;
   } else if (isProfileActiveInStatus(PROFILE_1440P30, &gStatus)) {
      setLabelText(&L.statusPill, "AKTIV: 1440p 30 Hz");
      setLabelColor(&L.statusPill, COL_TEXT_DARK);
      gStatusPillColor = COL_ACCENT_CYAN;
   } else if (isProfileActiveInStatus(PROFILE_720P120, &gStatus)) {
      setLabelText(&L.statusPill, "AKTIV: 720p 120 Hz");
      setLabelColor(&L.statusPill, COL_TEXT_DARK);
      gStatusPillColor = COL_ACCENT_GREEN;
   } else if (isProfileActiveInStatus(PROFILE_1080P93, &gStatus)) {
      setLabelText(&L.statusPill, "AKTIV: 1080p 93,7 Hz");
      setLabelColor(&L.statusPill, COL_TEXT_DARK);
      gStatusPillColor = COL_ACCENT_PURPLE;
   } else if (isProfileActiveInStatus(PROFILE_STOCK, &gStatus)) {
      setLabelText(&L.statusPill, "STOCK 1080p60");
      setLabelColor(&L.statusPill, COL_TEXT_PRIMARY);
      gStatusPillColor = 0xFF283244u;
   } else {
      setLabelText(&L.statusPill, "BENUTZERDEFINIERT");
      setLabelColor(&L.statusPill, COL_TEXT_PRIMARY);
      gStatusPillColor = 0xFF4C1D95u;
   }

   // Row 0: Aktiver Ausgang
   if (gStatus.lv1Ok) {
      snprintf(buf, sizeof(buf), "vid=%u  (%u x %u)", gStatus.activeVid, gStatus.activeW, gStatus.activeH);
      setLabelText(&L.teleVal[0], buf);
      setLabelColor(&L.teleVal[0], (gStatus.activeVid == 12) ? COL_ACCENT_RED : COL_ACCENT_GREEN);
   } else {
      setLabelText(&L.teleVal[0], "Nicht lesbar (LV1 aus)");
      setLabelColor(&L.teleVal[0], COL_ACCENT_RED);
   }

   // Row 1: LV1 vid=12 Profil
   if (gStatus.lv1Ok) {
      const char *nm = "Custom";
      if (gStatus.detectedLv1 == DETECTED_STOCK)   nm = "Stock 1080p50";
      if (gStatus.detectedLv1 == DETECTED_1440P50) nm = "1440p @ 50 Hz";
      if (gStatus.detectedLv1 == DETECTED_4K24)    nm = "4K UHD @ 24 Hz";
      if (gStatus.detectedLv1 == DETECTED_1440P30) nm = "1440p @ 30 Hz";
      if (gStatus.detectedLv1 == DETECTED_720P120) nm = "720p @ 120 Hz";
      if (gStatus.detectedLv1 == DETECTED_1080P93) nm = "1080p @ 93,7 Hz";
      snprintf(buf, sizeof(buf), "%s (%ux%u)", nm, gStatus.vid12W, gStatus.vid12H);
      setLabelText(&L.teleVal[1], buf);
      setLabelColor(&L.teleVal[1], (gStatus.detectedLv1 == DETECTED_STOCK) ? COL_TEXT_SECONDARY : COL_ACCENT_GOLD);
   } else {
      setLabelText(&L.teleVal[1], "--");
      setLabelColor(&L.teleVal[1], COL_TEXT_MUTED);
   }

   // Row 2: LV1 HDMI Takt A[3]/B[3]
   if (gStatus.lv1Ok) {
      int mhz10 = (int)(gStatus.pll3Mhz * 10.0f + 0.5f);
      snprintf(buf, sizeof(buf), "%d,%d MHz  (%ux%u total)", mhz10 / 10, mhz10 % 10, gStatus.vid12HTot, gStatus.vid12VTot);
      setLabelText(&L.teleVal[2], buf);
      setLabelColor(&L.teleVal[2], (mhz10 > 1600) ? COL_ACCENT_ORANGE : COL_ACCENT_GREEN);
   } else {
      setLabelText(&L.teleVal[2], "--");
      setLabelColor(&L.teleVal[2], COL_TEXT_MUTED);
   }

   // Row 3: VSH 1080p / 720p Routing
   if (gStatus.vshOk) {
      if (gStatus.vshRes1.vid == 12) {
         snprintf(buf, sizeof(buf), "1080p -> vid=12 (93,7 Hz) | 720p Stock");
         setLabelColor(&L.teleVal[3], COL_ACCENT_PURPLE);
      } else if (gStatus.vshRes2.vid == 12) {
         snprintf(buf, sizeof(buf), "720p -> vid=12 (120 Hz) | 1080p Stock");
         setLabelColor(&L.teleVal[3], COL_ACCENT_GREEN);
      } else {
         snprintf(buf, sizeof(buf), "1080p60 & 720p60 Stock (XMB sicher)");
         setLabelColor(&L.teleVal[3], COL_ACCENT_GREEN);
      }
      setLabelText(&L.teleVal[3], buf);
   } else {
      setLabelText(&L.teleVal[3], "--");
      setLabelColor(&L.teleVal[3], COL_TEXT_MUTED);
   }

   // Row 4: VSH Prozess
   if (gStatus.vshOk) {
      snprintf(buf, sizeof(buf), "vsh.self  (PID 0x%08X)", gStatus.vshPid);
      setLabelText(&L.teleVal[4], buf);
      setLabelColor(&L.teleVal[4], COL_ACCENT_GREEN);
   } else {
      setLabelText(&L.teleVal[4], "PS3MAPI nicht gefunden");
      setLabelColor(&L.teleVal[4], COL_ACCENT_RED);
   }

   // Row 5: VSH Slot 1600x1080 (resId 10)
   if (gStatus.vshOk) {
      if (gStatus.vshRes10.vid == 12 && gStatus.vshRes10.w >= 1920) {
         snprintf(buf, sizeof(buf), "Aktiv -> %ux%u (vid=12)", gStatus.vshRes10.w, gStatus.vshRes10.h);
         setLabelColor(&L.teleVal[5], COL_ACCENT_ORANGE);
      } else {
         snprintf(buf, sizeof(buf), "Stock (%ux%u, vid=%u)", gStatus.vshRes10.w, gStatus.vshRes10.h, gStatus.vshRes10.vid);
         setLabelColor(&L.teleVal[5], COL_TEXT_SECONDARY);
      }
      setLabelText(&L.teleVal[5], buf);
   } else {
      setLabelText(&L.teleVal[5], "--");
      setLabelColor(&L.teleVal[5], COL_TEXT_MUTED);
   }

   // Row 6: VSH Slot 1440x1080 (resId 11)
   if (gStatus.vshOk) {
      if (gStatus.vshRes11.vid == 12 && gStatus.vshRes11.w >= 1920) {
         snprintf(buf, sizeof(buf), "Aktiv -> %ux%u (vid=12)", gStatus.vshRes11.w, gStatus.vshRes11.h);
         setLabelColor(&L.teleVal[6], COL_ACCENT_ORANGE);
      } else {
         snprintf(buf, sizeof(buf), "Stock (%ux%u, vid=%u)", gStatus.vshRes11.w, gStatus.vshRes11.h, gStatus.vshRes11.vid);
         setLabelColor(&L.teleVal[6], COL_TEXT_SECONDARY);
      }
      setLabelText(&L.teleVal[6], buf);
   } else {
      setLabelText(&L.teleVal[6], "--");
      setLabelColor(&L.teleVal[6], COL_TEXT_MUTED);
   }

   // Row 7: Auto-Boot Status & Temperaturen
   if (gAutoBoot.enabled) {
      if (gStatus.cpuTempC >= 0 && gStatus.rsxTempC >= 0) {
         snprintf(buf, sizeof(buf), "AN (%s)  |  %d/%d C", getProfileShortName(gAutoBoot.profile), gStatus.cpuTempC, gStatus.rsxTempC);
      } else {
         snprintf(buf, sizeof(buf), "AN (%s)", getProfileShortName(gAutoBoot.profile));
      }
      setLabelText(&L.teleVal[7], buf);
      setLabelColor(&L.teleVal[7], COL_ACCENT_GREEN);
   } else {
      if (gStatus.cpuTempC >= 0 && gStatus.rsxTempC >= 0) {
         snprintf(buf, sizeof(buf), "AUS (nur manuell)  |  %d/%d C", gStatus.cpuTempC, gStatus.rsxTempC);
      } else {
         snprintf(buf, sizeof(buf), "AUS (nur manuell)");
      }
      setLabelText(&L.teleVal[7], buf);
      setLabelColor(&L.teleVal[7], COL_TEXT_SECONDARY);
   }
}

static void showToast(const char *msg, int isError)
{
   snprintf(gToastText, sizeof(gToastText), "%s", msg);
   gToastError  = isError;
   gToastFrames = 360; // ~6 seconds at 60 fps
   setLabelText(&L.toastLbl, gToastText);
   setLabelColor(&L.toastLbl, isError ? 0xFFFEE2E2u : 0xFFECFDF5u);
}

static void mkLabel(Label *l, Font *f, int x, int y, int w, int sz, uint32_t col, const char *text)
{
   initLabel(l, f, x, y, w, 0, sz, col, TEXT_NOWRAP, text);
}

static void initAllLabels(void)
{
   // Header
   mkLabel(&L.brandBadge, fBold, 0, 0, AUTO, 25, COL_TEXT_DARK,      "TEE 4K");
   mkLabel(&L.appTitle,   fBold, 214, 46, 880, 40, COL_TEXT_PRIMARY,   "PS3 4K / 1440p / 120Hz Patcher  v1.2");
   mkLabel(&L.appSub,     fReg,  214, 96, 920, 20, COL_TEXT_SECONDARY, "RAM-Patcher + Auto-Boot-Plugin fuer Evilnat 4.93  |  0% Flash-Risiko");
   mkLabel(&L.ramPill,    fBold, 0, 0, AUTO, 18, COL_ACCENT_GREEN,   "NUR RAM  |  KEIN FLASH");
   mkLabel(&L.statusPill, fBold, 0, 0, AUTO, 19, COL_TEXT_PRIMARY,   "PRUEFE...");

   // 6 Profile cards
   for (int i = 0; i < PROFILE_COUNT; i++) {
      mkLabel(&L.cardTitle[i], fBold, 0, 0, 740, 24, COL_TEXT_PRIMARY,   kProfiles[i].title);
      mkLabel(&L.cardBadge[i], fBold, 0, 0, AUTO, 16, kProfiles[i].badgeFg, kProfiles[i].badge);
      mkLabel(&L.cardSpec[i],  fSemi, 0, 0, 1000, 18, kProfiles[i].accent, kProfiles[i].spec);
      mkLabel(&L.cardDesc[i],  fReg,  0, 0, 1020, 17, COL_TEXT_SECONDARY, kProfiles[i].desc);
   }
   mkLabel(&L.cardActiveTag, fBold, 0, 0, AUTO, 16, COL_ACCENT_GREEN, "AKTIV");
   mkLabel(&L.cardBootTag,   fBold, 0, 0, AUTO, 16, COL_ACCENT_GOLD,  "AUTO-BOOT");

   // Slot routing selector (y = 856..936)
   mkLabel(&L.slotHeader, fBold, 106, 868, 490, 20, COL_TEXT_PRIMARY,   "Hybrid-Zielslots (L1/R1 oder Links/Rechts):");
   mkLabel(&L.slotValue,  fBold, 0, 0, AUTO, 20, COL_ACCENT_GOLD,    kSlotModeNames[gSlotMode]);
   mkLabel(&L.slotHint,   fReg,  106, 900, 1030, 17, COL_TEXT_SECONDARY, "Gilt fuer 1440p/4K Hybrid: leitet gewaehlte App-Slots automatisch auf die Zielaufloesung um.");

   // Right column: Telemetry (y = 170..616)
   mkLabel(&L.teleTitle, fBold, 1230, 188, 580, 24, COL_TEXT_PRIMARY, "Live-Systemstatus (RAM)");
   static const char *kKeys[8] = {
      "Aktiver Ausgang:",
      "LV1 Profil (vid=12):",
      "LV1 HDMI-Takt:",
      "XMB-Routing:",
      "VSH-Prozess:",
      "Slot 1600x1080:",
      "Slot 1440x1080:",
      "Auto-Boot / Temp:"
   };
   for (int i = 0; i < 8; i++) {
      mkLabel(&L.teleKey[i], fSemi, 1230, 244 + i * 45, 215, 18, COL_TEXT_SECONDARY, kKeys[i]);
      mkLabel(&L.teleVal[i], fSemi, 1448, 244 + i * 45, 376, 18, COL_TEXT_PRIMARY,   "--");
   }

   // Right column: Important Tips & Safety card (y = 632..936)
   mkLabel(&L.safeTitle,   fBold, 1230, 650, 580, 22, COL_ACCENT_GOLD, "Wichtige Hinweise & Sicherheit");
   mkLabel(&L.safeLine[0], fSemi, 1230, 694, 590, 17, COL_ACCENT_ORANGE, "- Nach Patch: 1080p sicherheitshalber einmal neu auswaehlen!");
   mkLabel(&L.safeLine[1], fReg,  1244, 720, 580, 16, COL_TEXT_SECONDARY, "(Meist klappt es automatisch; bei 720p 120 Hz bitte 720p waehlen.)");
   mkLabel(&L.safeLine[2], fSemi, 1230, 756, 590, 17, COL_ACCENT_GOLD,   "- TV vs. Monitor: 1440p 50 Hz macht bei vielen TVs Probleme!");
   mkLabel(&L.safeLine[3], fReg,  1244, 782, 580, 16, COL_TEXT_SECONDARY, "(1440p50 & 1080p93 sind fuer Monitore; fuer TVs: 4K24 / 720p120.)");
   mkLabel(&L.safeLine[4], fReg,  1230, 822, 590, 17, COL_TEXT_SECONDARY, "- Auto-Boot (Quadrat): laedt Profil per Cobra-Plugin (0% Flash).");
   mkLabel(&L.safeLine[5], fReg,  1230, 854, 590, 17, COL_TEXT_SECONDARY, "- USB-Notaus: leere Datei 'disable_tee_hires' auf USB ueberspringt.");

   // Toast
   mkLabel(&L.toastLbl, fBold, 0, 0, 1640, 20, COL_TEXT_PRIMARY, "");

   // Footer hints
   mkLabel(&L.footNav,      fSemi, 0, 0, AUTO, 18, COL_TEXT_SECONDARY, "Profil");
   mkLabel(&L.footSlot,     fSemi, 0, 0, AUTO, 18, COL_TEXT_SECONDARY, "Slot");
   mkLabel(&L.footApply,    fBold, 0, 0, AUTO, 18, COL_TEXT_PRIMARY,   "Jetzt patchen");
   mkLabel(&L.footAutoBoot, fBold, 0, 0, AUTO, 18, COL_ACCENT_GOLD,    "Auto-Boot AN/AUS");
   mkLabel(&L.footRefresh,  fSemi, 0, 0, AUTO, 18, COL_TEXT_SECONDARY, "Neu lesen");
   mkLabel(&L.footExit,     fSemi, 0, 0, AUTO, 18, COL_TEXT_SECONDARY, "Beenden");
}

static void freeAllLabels(void)
{
   freeLabel(&L.brandBadge);
   freeLabel(&L.appTitle);
   freeLabel(&L.appSub);
   freeLabel(&L.ramPill);
   freeLabel(&L.statusPill);
   for (int i = 0; i < PROFILE_COUNT; i++) {
      freeLabel(&L.cardTitle[i]);
      freeLabel(&L.cardBadge[i]);
      freeLabel(&L.cardSpec[i]);
      freeLabel(&L.cardDesc[i]);
   }
   freeLabel(&L.cardActiveTag);
   freeLabel(&L.cardBootTag);
   freeLabel(&L.slotHeader);
   freeLabel(&L.slotValue);
   freeLabel(&L.slotHint);
   freeLabel(&L.teleTitle);
   for (int i = 0; i < 8; i++) {
      freeLabel(&L.teleKey[i]);
      freeLabel(&L.teleVal[i]);
   }
   freeLabel(&L.safeTitle);
   for (int i = 0; i < 6; i++) freeLabel(&L.safeLine[i]);
   freeLabel(&L.toastLbl);
   freeLabel(&L.footNav);
   freeLabel(&L.footSlot);
   freeLabel(&L.footApply);
   freeLabel(&L.footAutoBoot);
   freeLabel(&L.footRefresh);
   freeLabel(&L.footExit);
}

static int drawFooterGlyph(ConsoleGlyph g, int x, int centerY, int h)
{
   if (gGlyphsLoaded) {
      GfxTexture tex = getConsoleGlyph(g);
      if (tex.offset && tex.h > 0) {
         int w = tex.w * h / tex.h;
         drawGfxTexture(x, centerY - h / 2, w, h, tex, 0.0f, 0.0f, 1.0f, 1.0f, 0xFFFFFFFFu, GFX_FILTER_LINEAR);
         return x + w + 10;
      }
   }
   drawPill(x, centerY - 12, 24, 24, 0xFF334155u);
   return x + 32;
}

static void drawScene(uint32_t frame)
{
   // 1. Background
   clearGfx(COL_BG_DARK);
   if (gBgTex.offset) {
      drawGfxTexture(0, 0, 1920, 1080, gBgTex, 0.0f, 0.0f, 1.0f, 1.0f, 0xFFFFFFFFu, GFX_FILTER_LINEAR);
   }

   fillGfxRectangle(76, 148, 1768, 2, 0x26FFFFFFu);

   // 2. Header
   drawPill(76, 50, 118, 64, COL_ACCENT_ORANGE);
   drawLabelAt(&L.brandBadge, 76 + (118 - L.brandBadge.tt.tex.w) / 2, getCenteredLabelY(&L.brandBadge, 50, 64) - 2);
   drawLabel(&L.appTitle);
   drawLabel(&L.appSub);

   int stW = L.statusPill.tt.tex.w + 40;
   if (stW < 210) stW = 210;
   int stX = 1844 - stW;
   drawPill(stX, 58, stW, 46, gStatusPillColor);
   drawLabelAt(&L.statusPill, stX + (stW - L.statusPill.tt.tex.w) / 2, getCenteredLabelY(&L.statusPill, 58, 46) - 2);

   int ramW = L.ramPill.tt.tex.w + 36;
   int ramX = stX - ramW - 14;
   drawPill(ramX, 58, ramW, 46, 0x2E10B981u);
   drawLabelAt(&L.ramPill, ramX + (ramW - L.ramPill.tt.tex.w) / 2, getCenteredLabelY(&L.ramPill, 58, 46) - 2);

   float pulse = 0.5f + 0.5f * sinf((float)frame * 0.085f);
   uint32_t glowAlpha = (uint32_t)(195.0f + pulse * 60.0f);

   // 3. Left Column: 6 Profile Cards (x=76, w=1090, y=170..844)
   const int cardX = 76;
   const int cardW = 1090;
   const int cardH = 104;
   const int cardGap = 10;
   int y = 170;

   for (int i = 0; i < PROFILE_COUNT; i++) {
      int focused = (i == gSelected);
      int active  = isProfileActiveInStatus(i, &gStatus);

      uint32_t fill   = focused ? COL_CARD_FOCUS : COL_CARD_IDLE;
      uint32_t border = focused ? withAlpha(kProfiles[i].accent, glowAlpha)
                                : (active ? 0x8034D399u : COL_BORDER_IDLE);

      if (focused) {
         drawRoundedPanel(cardX - 4, y - 3, cardW + 8, cardH + 6,
                          withAlpha(kProfiles[i].accent, (uint32_t)(22.0f + pulse * 16.0f)), 0);
      }
      drawRoundedPanel(cardX, y, cardW, cardH, fill, border);

      if (focused || active) {
         uint32_t barCol = focused ? kProfiles[i].accent : COL_ACCENT_GREEN;
         drawPill(cardX + 14, y + 15, 6, cardH - 30, barCol);
      }

      int textX = cardX + 36;
      drawLabelAt(&L.cardTitle[i], textX, y + 11);

      int bw = L.cardBadge[i].tt.tex.w + 26;
      int bx = cardX + cardW - bw - 20;
      drawPill(bx, y + 12, bw, 28, kProfiles[i].badgeBg);
      drawLabelAt(&L.cardBadge[i], bx + (bw - L.cardBadge[i].tt.tex.w) / 2, getCenteredLabelY(&L.cardBadge[i], y + 12, 28) - 2);

      int nextRightX = bx;
      if (active) {
         int aw = L.cardActiveTag.tt.tex.w + 24;
         int ax = nextRightX - aw - 10;
         drawPill(ax, y + 12, aw, 28, 0x3834D399u);
         drawLabelAt(&L.cardActiveTag, ax + (aw - L.cardActiveTag.tt.tex.w) / 2, getCenteredLabelY(&L.cardActiveTag, y + 12, 28) - 2);
         nextRightX = ax;
      }
      if (gAutoBoot.enabled && (int)gAutoBoot.profile == i) {
         int gw = L.cardBootTag.tt.tex.w + 24;
         int gx = nextRightX - gw - 10;
         drawPill(gx, y + 12, gw, 28, 0x38FFC145u);
         drawLabelAt(&L.cardBootTag, gx + (gw - L.cardBootTag.tt.tex.w) / 2, getCenteredLabelY(&L.cardBootTag, y + 12, 28) - 2);
      }

      drawLabelAt(&L.cardSpec[i], textX, y + 46);
      drawLabelAt(&L.cardDesc[i], textX, y + 73);

      y += cardH + cardGap;
   }

   // 4. Slot Routing Control Bar (x=76, y=856, w=1090, h=80)
   drawRoundedPanel(76, 856, 1090, 80, COL_CARD_SIDE, COL_BORDER_IDLE);
   drawLabel(&L.slotHeader);
   int svW = L.slotValue.tt.tex.w + 30;
   int svX = 76 + 1090 - svW - 20;
   drawPill(svX, 864, svW, 34, 0x2AFFC145u);
   drawLabelAt(&L.slotValue, svX + (svW - L.slotValue.tt.tex.w) / 2, getCenteredLabelY(&L.slotValue, 864, 34) - 2);
   drawLabel(&L.slotHint);

   // 5. Right Column: Live Telemetry Card (x=1198, y=170, w=646, h=446)
   drawRoundedPanel(1198, 170, 646, 446, COL_CARD_SIDE, COL_BORDER_IDLE);
   drawLabel(&L.teleTitle);
   fillGfxRectangle(1230, 226, 582, 2, COL_BORDER_SUBTLE);
   for (int i = 0; i < 8; i++) {
      if (i > 0) fillGfxRectangle(1230, 236 + i * 45, 582, 1, 0x14FFFFFFu);
      drawLabel(&L.teleKey[i]);
      drawLabel(&L.teleVal[i]);
   }

   // 6. Right Column: Important Hints & Safety Card (x=1198, y=632, w=646, h=304)
   drawRoundedPanel(1198, 632, 646, 304, COL_CARD_SIDE, 0x44FFC145u);
   drawLabel(&L.safeTitle);
   fillGfxRectangle(1230, 682, 582, 2, COL_BORDER_SUBTLE);
   for (int i = 0; i < 6; i++) drawLabel(&L.safeLine[i]);

   // 7. Toast notification banner
   if (gToastFrames > 0 && gToastText[0] != '\0') {
      uint32_t alpha = (gToastFrames < 30) ? (uint32_t)(gToastFrames * 255 / 30) : 255u;
      int tw = L.toastLbl.tt.tex.w + 64;
      if (tw < 560) tw = 560;
      if (tw > 1760) tw = 1760;
      int tx = (1920 - tw) / 2;
      int ty = 948;
      uint32_t bg = gToastError ? withAlpha(0xFF7F1D1Du, (alpha * 238u) / 255u)
                                : withAlpha(0xFF065F46u, (alpha * 238u) / 255u);
      uint32_t bd = gToastError ? withAlpha(COL_ACCENT_RED, alpha)
                                : withAlpha(COL_ACCENT_GREEN, alpha);
      drawRoundedPanel(tx, ty, tw, 48, bg, bd);
      moveLabel(&L.toastLbl, tx + (tw - L.toastLbl.tt.tex.w) / 2, getCenteredLabelY(&L.toastLbl, ty, 48) - 2);
      drawLabelAlpha(&L.toastLbl, (int)alpha);
   }

   // 8. Footer bar
   fillGfxRectangle(76, 1008, 1768, 1, 0x22FFFFFFu);
   int fx = 86;
   int fy = 1038;

   fx = drawFooterGlyph(GLYPH_DPAD_UP, fx, fy, 25);
   fx = drawFooterGlyph(GLYPH_DPAD_DOWN, fx - 4, fy, 25);
   drawLabelAt(&L.footNav, fx, getCenteredLabelY(&L.footNav, fy - 16, 32) - 2);
   fx += L.footNav.tt.tex.w + 34;

   fx = drawFooterGlyph(GLYPH_L1, fx, fy, 23);
   fx = drawFooterGlyph(GLYPH_R1, fx - 4, fy, 23);
   drawLabelAt(&L.footSlot, fx, getCenteredLabelY(&L.footSlot, fy - 16, 32) - 2);
   fx += L.footSlot.tt.tex.w + 36;

   fx = drawFooterGlyph(GLYPH_CROSS, fx, fy, 25);
   drawLabelAt(&L.footApply, fx, getCenteredLabelY(&L.footApply, fy - 16, 32) - 2);
   fx += L.footApply.tt.tex.w + 36;

   fx = drawFooterGlyph(GLYPH_SQUARE, fx, fy, 25);
   drawLabelAt(&L.footAutoBoot, fx, getCenteredLabelY(&L.footAutoBoot, fy - 16, 32) - 2);
   fx += L.footAutoBoot.tt.tex.w + 36;

   fx = drawFooterGlyph(GLYPH_TRIANGLE, fx, fy, 25);
   drawLabelAt(&L.footRefresh, fx, getCenteredLabelY(&L.footRefresh, fy - 16, 32) - 2);
   fx += L.footRefresh.tt.tex.w + 36;

   fx = drawFooterGlyph(GLYPH_CIRCLE, fx, fy, 25);
   drawLabelAt(&L.footExit, fx, getCenteredLabelY(&L.footExit, fy - 16, 32) - 2);
}

int main(int argc, char **argv)
{
   (void)argc;
   (void)argv;

   appRegisterExitCallback();
   initRtc();

   if (initGfx(GFX_VSYNC_ON) != 0) return 1;
   if (initFont() != 0) { termGfx(); return 1; }
   initFontsSafe();
   initPad();

   gGlyphsLoaded  = (loadConsoleGlyphs() == 0);
   gBgTex         = makeAmbientBackgroundTexture();
   gCardFillTex   = makeRoundedFillTexture(64, 18.0f);
   gCardBorderTex = makeRoundedBorderTexture(64, 18.0f, 3.0f);
   gPillTex       = makeRoundedFillTexture(48, 14.0f);

   initAllLabels();
   refreshTelemetryLabels();

   if      (isProfileActiveInStatus(PROFILE_4K24,    &gStatus)) gSelected = PROFILE_4K24;
   else if (isProfileActiveInStatus(PROFILE_1440P30, &gStatus)) gSelected = PROFILE_1440P30;
   else if (isProfileActiveInStatus(PROFILE_720P120, &gStatus)) gSelected = PROFILE_720P120;
   else if (isProfileActiveInStatus(PROFILE_1080P93, &gStatus)) gSelected = PROFILE_1080P93;
   else                                                         gSelected = PROFILE_1440P50;

   uint32_t frame = 0;
   while (!appExitRequested) {
      appPoll();
      updatePad();

      if (!appSystemMenuOpen) {
         if (isPadButtonPressed(PAD_BTN_UP)) {
            gSelected = (gSelected + PROFILE_COUNT - 1) % PROFILE_COUNT;
         }
         if (isPadButtonPressed(PAD_BTN_DOWN)) {
            gSelected = (gSelected + 1) % PROFILE_COUNT;
         }
         if (isPadButtonPressed(PAD_BTN_LEFT) || isPadButtonPressed(PAD_BTN_L1)) {
            gSlotMode = (gSlotMode + SLOTS_COUNT - 1) % SLOTS_COUNT;
            setLabelText(&L.slotValue, kSlotModeNames[gSlotMode]);
         }
         if (isPadButtonPressed(PAD_BTN_RIGHT) || isPadButtonPressed(PAD_BTN_R1)) {
            gSlotMode = (gSlotMode + 1) % SLOTS_COUNT;
            setLabelText(&L.slotValue, kSlotModeNames[gSlotMode]);
         }
         if (isPadButtonPressed(PAD_BTN_TRIANGLE)) {
            refreshTelemetryLabels();
            showToast("Live-Status aus LV1 & VSH neu eingelesen.", 0);
         }
         if (isPadButtonPressed(PAD_BTN_CROSS)) {
            char msg[256];
            int rc = applyHiResProfile((HiResProfile)gSelected, (HybridSlotMode)gSlotMode, msg, sizeof(msg));
            refreshTelemetryLabels();
            showToast(msg, rc != 0);
         }
         if (isPadButtonPressed(PAD_BTN_SQUARE)) {
            char msg[256];
            int rc = 0;
            if (gSelected == PROFILE_STOCK || (gAutoBoot.enabled && (int)gAutoBoot.profile == gSelected && (int)gAutoBoot.slots == gSlotMode)) {
               rc = setAutoBootEnabled(0, (HiResProfile)gSelected, (HybridSlotMode)gSlotMode, msg, sizeof(msg));
            } else {
               rc = setAutoBootEnabled(1, (HiResProfile)gSelected, (HybridSlotMode)gSlotMode, msg, sizeof(msg));
            }
            refreshTelemetryLabels();
            showToast(msg, rc != 0);
         }
         if (isPadButtonPressed(PAD_BTN_CIRCLE)) {
            requestAppExit();
         }
      }

      if (gToastFrames > 0) gToastFrames--;

      if ((frame % 120u) == 119u && !appSystemMenuOpen) {
         refreshTelemetryLabels();
      }

      beginGfxFrame();
      drawScene(frame);
      endGfxFrame();
      frame++;
   }

   finishGfx();
   freeAllLabels();
   freeGfxTexture(&gBgTex);
   freeGfxTexture(&gCardFillTex);
   freeGfxTexture(&gCardBorderTex);
   freeGfxTexture(&gPillTex);
   if (gGlyphsLoaded) freeConsoleGlyphs();
   termFontsSafe();
   termFont();
   termGfx();
   return 0;
}

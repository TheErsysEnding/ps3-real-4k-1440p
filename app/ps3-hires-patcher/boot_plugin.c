// tee_hires_boot.sprx — Brick-safe Cobra VSH Auto-Boot Plugin for TEE 4K/1440p/120Hz Patcher
// Loaded from /dev_hdd0/boot_plugins.txt (0% flash writes!).
// Waits until XMB is ready, checks USB safety kill-switch, reads autoboot.cfg,
// verifies Evilnat 4.93 LV1 + VSH signatures, applies the RAM-only patch with full readback,
// shows a native XMB notification, and exits its worker thread cleanly (0% idle CPU).

#include <sys/prx.h>
#include <sys/ppu_thread.h>
#include <sys/timer.h>
#include <stdio.h>
#include <string.h>

#include "vsh.h"
#include "thread.h"
#include "ps3_hires_patcher.h"

SYS_MODULE_INFO(TeeHiResBoot, 0, 1, 2);
SYS_MODULE_START(_start);
SYS_MODULE_STOP(_stop);

static void bootWorkerThread(uint64_t arg)
{
   (void)arg;

   // Wait until XMB is initialized (up to 60s) so display init & vshNotify are ready
   int ticks = 0;
   while (!isXmbReady()) {
      sys_timer_usleep(500000); // 500 ms
      if (++ticks >= 120) {
         exitThread();
         return;
      }
   }

   // Give webMAN / other boot plugins 1.5 seconds to settle
   sys_timer_usleep(1500000);

   // USB emergency kill-switch: creating an empty file named "disable_tee_hires"
   // on any USB stick skips auto-boot immediately (even without editing boot_plugins.txt!)
   if (fsFileExists("/dev_usb000/disable_tee_hires") ||
       fsFileExists("/dev_usb001/disable_tee_hires")) {
      vshNotify("TEE Patcher: Auto-Boot per USB uebersprungen");
      exitThread();
      return;
   }

   // Read saved Auto-Boot configuration
   AutoBootConfig cfg;
   readAutoBootConfig(&cfg);
   if (!cfg.enabled || cfg.profile >= PROFILE_STOCK) {
      exitThread();
      return;
   }

   // Apply RAM-only patch with full LV1 + VSH signature & readback verification
   char errBuf[256];
   int rc = applyHiResProfile(cfg.profile, cfg.slots, errBuf, sizeof(errBuf));

   char note[160];
   if (rc == 0) {
      snprintf(note, sizeof(note), "TEE Auto-Boot: %s aktiv (RAM)", getProfileShortName(cfg.profile));
   } else {
      snprintf(note, sizeof(note), "TEE Auto-Boot uebersprungen (rc=%d)", rc);
   }
   vshNotify(note);

   exitThread();
}

int _start(uint64_t arg)
{
   (void)arg;
   sys_ppu_thread_t tid;
   spawnThread(&tid, bootWorkerThread, 0, THREAD_PRIORITY_DEFAULT, THREAD_STACK_SIZE_16KB, "tee-hires-boot");
   exitLoaderThread();
   return SYS_PRX_RESIDENT;
}

int _stop(void)
{
   prxFinalizeSelf();
   exitLoaderThread();
   return SYS_PRX_STOP_OK;
}

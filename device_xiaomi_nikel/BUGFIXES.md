# BUGFIXES — nikel (Redmi Note 4 MTK) on LineageOS 15.1

English on purpose (public repo).

## 11. Pattern/PIN "wrong" + fingerprint dead after tee1 was replaced (2026-11)

### Symptoms
- Enroll succeeds, but `locksettings verify --old <pattern>` always fails
  silently; unlocking with the correct pattern says "wrong pattern".
- TEE gatekeeper TA (`tlTeeGatekeeper` UUID 05060000, V005) loads and closes
  cleanly on every call, but writes no throttle/failure records and never
  creates the SFS root container (`/data/misc/mcregistr/00000000.rootcont`).
- mcDriverDaemon at startup:
  `Product ID is t-base-Mediatek-Armv8-Android-302C-V009-20160503_140233_47`
  followed by two `(null)` lines (daemon's compatibility table does not know
  V009), then
  `ERROR: Cannot open /data/misc/mcregistr/07050500000000000000000000000000.tlbin`
  (the SFS trustlet is generated at runtime by the RTM; it never is here).

### Update 2026-11-27 — major correction after MIUI reflash test
Flashing MIUI (nikel_global 9.3.21) on the SAME device (same tee1/tee2, still
SHIFT V009) restored BOTH pattern unlock AND fingerprint. Conclusion: the TEE
OS in tee1 is NOT the root cause — V009 pairs fine with the nikel userspace
stack (daemon V006 + TA V005 + gatekeeper HAL). The remaining difference
between working MIUI and broken LOS 15.1 is the KERNEL side: MIUI runs the
nikel kernel (gud 302c driver V006 + nikel dtb), while the 15.1 build runs
the SHIFT kernel (gud V010 + SHIFT dtb). Next experiment: build the 15.1
boot.img with the nikel kernel (V006 driver + nikel dtb from
/mnt/System/ROM-nikel/android_kernel_xiaomi_nikel) and keep the 15.1 system.

(Side note from the same test: after LOS, /nvdata carries LOS SELinux labels
(system_file); MIUI enforcing then fails to mount the modem FS (ccci_fsd
stopped, IMEI unknown, SIM NOT_READY). Fix: `chcon -R u:object_r:nvdata_file:s0
/nvdata` from a root recovery. Harmless for LOS, which is permissive.)

### Root cause (original hypothesis — partially wrong, kept for the record)
The device's `tee1`/`tee2` partitions contain **SHIFT5me's TEE OS
(t-base 302C-V009)**, not nikel's. ROM flashing (MIUI, Lineage, LOS 14.1)
never writes the TEE partitions, so the mismatch survives every reflash:

    14.1 (works):   tee1 nikel (V005/V006 era) <-> gud 302c driver V006 <-> userspace V006
    15.1 (broken):  tee1 SHIFT V009              <-> gud 302c driver V010 <-> userspace V006

Experiments on the affected device:
- `gud` V006 driver + TEE OS V009  -> driver fails to initialize, TEE dead,
  bootloop (init watchdog reboot after ~170 s; no "MobiCore t-base-..." boot
  banner). Restored by reflashing the stock 15.1 boot image.
- `gud` V010 driver + TEE OS V009  -> TEE alive, enroll works, verify fails
  (this BUGFIXES entry).

The nikel TEE OS image is not shipped by Xiaomi in any fastboot ROM or OTA
(checked nikel_global 9.3.21 / V10.2.1.0 images and the MIUI recovery zips:
no tee1/tee2). A stock dump from any nikel device is required; TEE
partitions are never written by ROM flashing, so a dump from any nikel
(still MIUI, already LOS, whatever) contains the original TEE.

### Fix (pending part)
1. Obtain `tee1` + `tee2` stock nikel dumps (5 MiB each) from another nikel
   device (e.g. via TWRP `adb pull` of
   `/dev/block/platform/mtk-msdc.0/11230000.msdc0/by-name/tee1` and `tee2`).
   Verify they are nikel's (expect V006-era strings, NOT `302C-V009`).
2. Flash `tee1` + `tee2` (fastboot or dd from a custom recovery).
3. Flash the 15.1 boot image built with the nikel `gud/302c` V006 driver
   (prebuilt: `nikel-lineage-boot-V006.img` in nikel_build/) or build it:
   copy `drivers/misc/mediatek/gud/{Kconfig,Makefile,Makefile.include,302c}`
   from an nikel kernel tree (e.g.
   `/mnt/System/ROM-nikel/android_kernel_xiaomi_nikel`) over the SHIFT
   kernel tree and rebuild (`CONFIG_TRUSTONIC_TEE_VERSION="302c"` is already
   in nikel_defconfig; the V006 `ops.c` needs `set_cpus_allowed_ptr` +
   `&CPU_MASK_CPU0` on 3.18.60).
4. Wipe data, set a new pattern, verify.

### Related fixes already in this tree (15.1)
- `mcDriverDaemon`: the patched daemon (md5 6edae50d..., TA storage in
  `/data/misc/mcregistr`) ships from `goodix/`; the stock daemon entry was
  removed from `proprietary-files-nikel.txt` (PM deletes /data/app/mcRegistry
  at every boot).
- `service mobicore` is defined only in
  `goodix/system/etc/init/nikel-fp.rc`; the ramdisk duplicate in
  `rootdir/init.nikel.rc` was removed (it shadowed the patched daemon).
- `ld.mc` (Kinibi on-device trustlet linker) must be nikel's blob
  (md5 da91bbd0...), shipped via PRODUCT_COPY_FILES from `goodix/`;
  `patches/build/make/0001-kinibi-remove-aosp-ld-mc-nikel-ships-its-own.patch`
  removes Android 8.1's own mclinker `ld.mc` from PRODUCT_PACKAGES.
  (Without this the TEE links trustlets with the wrong linker; the symptom
  is the same "enroll ok, verify fails".)

## 12. Pattern/PIN fixed via software gatekeeper; fingerprint still blocked by kernel (2026-11-29)

### Ground truth from MIUI (the working reference)
MIUI 9.3.21 was flashed (boot+system, `fastboot flash` from the global images
folder) and re-tested with a data wipe: pattern, fingerprint and (after the
nvdata label fix) IMEI all worked. Key observation: on MIUI, `/data/app/
mcRegistry/` contains ONLY `TbStorage/05060000.../` — no `00000000.rootcont`
and no generated `07050500...tlbin`. This DISPROVES the SFS/rootcont storage
theory from §11: the Kinibi gatekeeper TA works fine without any rootcont
file. The userspace TEE stack on MIUI is byte-identical to ours (same md5s:
mcDriverDaemon 6edae50d, ld.mc da91bbd0, gatekeeper HALs, TAs), so the
difference is NOT userspace either.

### The actual fix for pattern/PIN: software gatekeeper fallback
On LOS 15.1 the HIDL gatekeeper HAL (`android.hardware.gatekeeper@1.0-service`
+ `gatekeeper.mt6797.so`) loads the Kinibi TA `tlTeeGatekeeper` fine, but
`gatekeeperd` verify always fails silently (TA session opens and closes in
3-5 ms, no error). Android 8.1's `gatekeeperd` has a built-in software
fallback (`system/core/gatekeeperd/gatekeeperd.cpp`: "falling back to software
GateKeeper" when `IGatekeeper::getService()` fails).

This is now the DEFAULT in the tree: `device.mk` no longer builds/installs
`android.hardware.gatekeeper@1.0-service` (PRODUCT_PACKAGES entry removed),
so the service never starts and gatekeeperd falls back automatically. On an
already-flashed device the same effect is achieved by renaming (reversible):

```
mv /system/vendor/etc/init/android.hardware.gatekeeper@1.0-service.rc{,.bak}
mv /system/vendor/bin/hw/android.hardware.gatekeeper@1.0-service{,.bak}
mv /system/vendor/lib64/hw/gatekeeper@1.0-impl.so{,.bak}
mv /system/vendor/lib/hw/gatekeeper@1.0-impl.so{,.bak}
```

After reboot, logcat shows `gatekeeperd: falling back to software GateKeeper`,
pattern/PIN enroll+verify work normally (scrypt-based, no TEE). This is the
standard AOSP configuration for devices without a working TEE gatekeeper.

### Dual SIM (fixed in tree)
`system.prop` now sets `persist.radio.multisim.config=dsds` (was `ss`). The
stock modem (MOLY.LR11.W1603_MD_MP_V13.18.P90, md1img partition) is dual-SIM
capable; with `ss` only slot 1 was served (SIM2 invisible, IMEI2 showed the
same value as IMEI1 via iphonesubinfo - a framework reporting quirk; Settings
shows the correct per-slot IMEIs from nvdata). With `dsds` both slots
register (`gsm.sim.state=READY,READY`, two operators in
`gsm.sim.operator.numeric`). On an already-flashed device:
`setprop persist.radio.multisim.config dsds` (persist prop, survives reboot).

### Fingerprint on 15.1: ROOT CAUSE FOUND via TEE tracing (2026-11-29)
Earlier notes blamed "gud/302d + Kinibi V009 kernel mismatch". That was WRONG
twice over:

1. The SHIFT V010 kernel image (strings on the decompressed Image) contains
   `../drivers/misc/mediatek/gud/302c/gud/MobiCoreDriver/mem.c` - V010 uses
   gud **302c**, the same driver as nikel/MIUI (diff nikel vs SHIFT 302c is
   only set_cpus_allowed_ptr for 3.18.60 + extra TlcTui files). No driver
   mismatch exists.
2. strace of the enroll path shows goodixfingerprintd (pid) registers the
   TCI buffers directly on /dev/mobicore-user (MC_IO_REG_WSM nr 6, then
   MC_IO_UNREG_WSM nr 7) while mcDriverDaemon performs the actual TA invoke
   loop on /dev/mobicore (MC_IO_RESOLVE_WSM nr 0xf, LOCK/UNLOCK nr 8/9,
   YIELD nr 3 x ~2300, NSIQ nr 4 x ~870). **Every ioctl returns 0** - the
   kernel/driver layer is healthy. The TEE MobiCore logger (dmesg, tag
   `[378:mc_log]`) then shows the real failure from inside the TA:

     [GF_TA][DEBUG][gf_ta] [gf_ta_enroll] enter, group_id:0
     [GF_TA][ERR][gf_ta] [gf_ta_enroll] token authenticate failed
     [GF_TA][DEBUG][gf_ta] [gf_ta_enroll] exit, err:1058

So enroll was rejected by the Goodix TA because the **gatekeeper auth token
could not be authenticated**. With the software gatekeeper active, tokens are
generated by SoftGateKeeperDevice in userspace (scrypt) and the TA (which
validates them against the TEE-held key, same mechanism on MIUI) can never
accept them. The 00000422/1058 and 000003eb codes seen in TeeGpClient are the
TA's own response codes relayed back, not kernel errors.

### Why the HW gatekeeper never worked on this build (the real bug)
With HW gatekeeper "active" (pre-2026-11-29) gatekeeperd verify failed
silently. Re-enabling the HAL on 2026-11-29 exposed the true cause in logcat:

    E android.hardware.gatekeeper@1.0-service: Could not get passthrough
      implementation for android.hardware.gatekeeper@1.0::IGatekeeper/default.
    W hwservicemanager: getTransport: Cannot find entry
      android.hardware.gatekeeper@1.0::IGatekeeper/default in either
      framework or device manifest.
    W gatekeeperd: falling back to software GateKeeper

The SHIFT tree shipped only the passthrough *service* binary, never the
`android.hardware.gatekeeper@1.0-impl.so` (the AOSP shim in
hardware/interfaces/gatekeeper/1.0/default/Gatekeeper.cpp that wraps the
legacy libhardware module via hw_get_module("gatekeeper") ->
gatekeeper.mt6797.so -> Kinibi tlTeeGatekeeper TA), AND the device manifest
entry for android.hardware.gatekeeper was removed ("software gatekeeper
until Trustonic"). The HW gatekeeper therefore never registered - not once,
on any boot of this ROM.

### Fix in the tree (gatekeeper HW restored)
- `device.mk`: PRODUCT_PACKAGES re-adds `android.hardware.gatekeeper@1.0-service`
  and adds `android.hardware.gatekeeper@1.0-impl` (AOSP shim; builds from
  hardware/interfaces/gatekeeper/1.0/default).
- `manifest.xml`: android.hardware.gatekeeper entry restored
  (transport passthrough arch 32+64).
- `system.prop`: `ro.hardware.gatekeeper=mt6797` was already correct.
- `goodix/vendor/{lib,lib64}/hw/gatekeeper.mt6797.so`: already shipped.

On the device (until the next build is flashed), the same can be tested by
pushing the impl .so to /system/vendor/lib64/hw/ and re-adding the manifest
entry. NOTE: any lockscreen credential enrolled while the software
gatekeeper was active must be re-enrolled after switching to HW - a HW
verify of a software-enrolled handle fails (different token format).

If the HW gatekeeper path works (verify succeeds, logcat shows no "falling
back to software"), the fingerprint enroll token becomes TEE-signed and the
Goodix TA "token authenticate failed" should disappear. If it does not, the
remaining variable is inside the tlTeeGatekeeper TA interaction, traceable
with the same tools (strace + MobiCore dmesg logger).

### Fingerprint event delivery: the MIUI gf lib never starts its receiver (2026-11-29, deep trace)
After the gatekeeper fix above, the Goodix TA accepted enroll (token
authentication passed - the MobiCore dmesg logger showed
`[GF_TA][gf_ta_enroll] exit, err:0` and `onEnrollResult(rem=11..0)` in
logcat), but the Settings UI still showed nothing. A full runtime trace
(strace of goodixfingerprintd, the @2.1-service and fingerprintd, plus the
MobiCore TEE logger and REA/Ghidra analysis of the MIUI blobs) pinned the
break inside the MIUI Goodix userspace stack:

1. The daemon (goodixfingerprintd) produces results and sends them via
   binder to the registered IGoodixFingerprintDaemonCallback.
2. The gf lib (gf_fingerprint.default.so) loads, `set_notify` stores the
   wrapper's callback correctly (verified: `stored=wrap_notify OK`), but
   the lib NEVER calls BpGoodixFingerprintDaemon::init() (no reference to
   the symbol in the binary; at runtime the HAL service has a single
   thread - no daemon event receiver). init() is what creates the receiver
   thread and registers the callback proxy with the daemon.
3. Calling init() from the wrapper with a fake callback crashes in
   RefBase::incStrong (sp<> needs a real RefBase object); the gf lib's own
   GoodixFingerprintDaemonCallbackProxy is internal and not reachable.
4. GoodixBinderDiednotify::binderDied (REA pseudocode) only rebinds
   g_service - it never re-registers the callback, so a daemon restart
   also breaks delivery until the HAL service is restarted.

Status: fingerprint enroll/verify now pass the TEE (gatekeeper HW +
token auth OK - the original 1058/00000422 is GONE), but the MIUI gf lib
event receiver is never started, so results never reach the framework.
The remaining work is to start that receiver (call init() with the gf
lib's own proxy, or patch the gf lib), which needs the MIUI source or a
binary patch - not possible from the wrapper alone. Pattern/PIN (HW
gatekeeper) and dual-SIM are fully working in the tree.

### Fingerprint receiver: gf lib init path is broken on 8.1 (2026-11-30, patch attempt)
After the gatekeeper fix, enroll passes the TEE (`err:0`, `rem=11..0`) but
results never reach the UI. REA + strace + LD_PRELOAD hook experiments
showed:
- The gf lib creates GoodixFingerprintDaemonCallbackProxy (hook on its ctor
  fires) but NEVER calls setDevice() or BpGoodixFingerprintDaemon::init()
  on it - the daemon event receiver thread is never started.
- Calling init() from the proxy ctor hook crashes in
  BpGoodixFingerprintDaemon::init()+148 (sp<> on a not-yet-fully-
  constructed proxy / null g_service).
- Calling setDevice()+init() from a setDevice hook is impossible: the gf
  lib never calls setDevice either.
- The gf lib's GoodixBinderDiednotify::binderDied only rebinds g_service,
  never re-registers the callback.
Conclusion: the MIUI gf lib's init path is incomplete for Android 8.1
(MIUI 7.1 lib on 8.1). A binary patch adding setDevice+init at the right
point (after open, with a fully constructed proxy) is the remaining
option, but every attempt so far crashed - the lib needs its source or a
careful Ghidra patch. Pattern/PIN (HW gatekeeper) and dual-SIM are fully
working; fingerprint is blocked at this last userspace step.

### Fingerprint HAL 2.1 full implementation (2026-11-30, WORKING)
The fingerprint UI delivery is fixed by a full HAL 2.1 implementation
(`device/xiaomi/nikel/goodix/fingerprint/`) that talks to the Goodix
daemon via `libgoodixfingerprintd_binder.so` - no gf lib 2.0 wrapper, no
LD_PRELOAD hook:
- `fingerprint.goodix.so` (HIDL 2.1 `IBiometricsFingerprint`) + service
  `android.hardware.biometrics.fingerprint@2.1-service.goodix` (links the
  HAL .cpp directly, `registerAsService`).
- `get_daemon()`: dlopen the gf lib, read its `HMI` global (the
  `hw_module_t`), call `HMI.methods->open()` - this runs the gf lib's
  internal `getService()` (which crashes if called in isolation) and
  creates the `BpGoodixFingerprintDaemon` + callback proxy + setDevice.
  Then read `g_service`/`g_device` globals.
- `setNotify()`: register a REAL local binder callback with the daemon and
  start the libbinder thread pool (see the next section for the full
  reconstruction of the daemon callback protocol).
- `forward_notify()`: converts incoming daemon callback events
  (`fingerprint_msg_t`: enroll/removed/authenticated/acquired/error/
  enumerated) to the HAL 2.1 `IBiometricsFingerprintClientCallback`
  (onEnrollResult/onRemoved/onAuthenticated/onAcquired/onError/
  onEnumerate).
- Preload `libkeymaster_messages.so` (RTLD_GLOBAL) before the binder lib -
  `libkeymaster1.so` needs its symbols.
### Fingerprint UI delivery FIXED: daemon callback reconstructed (2026-11-30, FINAL)
The MIUI `GoodixFingerprintDaemonCallbackProxy` (C1Ev) approach never
delivered events: it is a remote-proxy style object whose `asBinder()`
returns null, so `BpGoodixFingerprintDaemon::init()` sent
`writeStrongBinder(null)` and the daemon stored a NULL callback - events
were logged by the daemon but never transacted (proven by a BRK patch on
`BnGoodixFingerprintDaemonCallback::onTransact` that never fired). A
plain `BBinder` subclass crashed in `IInterface::asBinder` (vtable
mismatch - `init()` requires an `IInterface`-derived object).
The fix is a full reconstruction of the daemon callback interface in the
tree (`IGoodixFingerprintDaemonCallback.h`), reverse-engineered from
`libgoodixfingerprintd_binder.so` (no public source exists - checked
GitHub):
- descriptor `android.hardware.fingerprint.IGoodixFingerprintDaemonCallback`
  (string literal at .rodata 0x27598).
- 9 methods / transaction codes 1..9 from the mangled symbols and the
  jump table in `BnGoodixFingerprintDaemonCallback::onTransact`
  (@ 0x12248): 1 onEnrollResult(devId, fid, gid, remaining),
  2 onAcquired(devId, info), 3 onAuthenticated(devId, fid, gid, hatLen,
  hat[hatLen]), 4 onError(devId, error), 5 onRemoved(devId, fid, gid),
  6 onEnumerate(devId, fids[], gids[], count), 7 onTestCmd, 8 onHbdData,
  9 onHbdKey. Each handler does `checkInterface` first.
- `GoodixCallback : BnGoodixFingerprintDaemonCallback` (a REAL local
  `BBinder` with a valid `IInterface` base) overrides the methods and
  forwards to `forward_notify()`; `BnInterface<IGoodixFingerprintDaemon-
  Callback>::onAsBinder()` returns the local binder so
  `init(g_service, &sp<>)` gives the daemon a valid handle.
- `setNotify()` calls `android::ProcessState::self()->startThreadPool()`
  after `init()` - the main thread serves /dev/hwbinder only, a libbinder
  looper thread (`Binder:<pid>_1`) is required to receive the daemon's
  transactions.
Verified on device (full chain): framework sees `Fingerprint HAL id: 256`,
`set_notify_callback` OK, `setActiveGroup(0, /data/system/users/0/fpdata)`
ret=0, enroll shows UI progress
(`callback: enroll fid=... rem=11..0`), unlock works
(`authenticate -> onTransact code=3 -> authenticated fid=... ->
notify: authenticated`), fingerprints persist in
`data/system/users/0/settings_fingerprint.xml`.
`ro.hardware.fingerprint=goodix` (build.prop). The old
`fingerprint.mt6797` wrapper + `gf_init_hook.so` are no longer loaded.

### IMEI on 15.1 (known limitation)
`iphonesubinfo` on 8.1 has no getMeid; slot 1 returns the same IMEI as slot
0. MIUI shows the same (IMEI empty until the nvdata SELinux label fix:
`chcon -R u:object_r:nvdata_file:s0 /nvdata` from TWRP). After a data wipe
the label fix must be re-applied.
## 13. Ghost touch on capacitive nav keys fixed via TP debounce (2026-11-30)
Symptom: recent/home/back ghost-presses whenever the modem scans (after
boot, airplane mode toggle, cell reselect). Reproduced on LOS 15.1 with
the same signature as the LOS 14.1 investigation: real kernel touch
events (getevent) at fixed key-zone coordinates x=160/540/920 with
y=2100 (out of range, ABS_Y max is 1920), 8-10 ms pulses, starting
<1 s after the modem re-scan. The stock FocalTech panel (ft5x0x,
tpd_firmware_version=0,0 - firmware not readable, replacement panel)
emits these; `tpd_em_debounce_time` was 0, so they passed straight
through to the virtualkeys mapping (virtualkeys.mtk-tpd maps
MENU@160/HOME@540/BACK@920 at y=2100).
Fix: `init.nikel.rc` sets `tpd_em_debounce_time 30` on boot (raised from
20 ms after an occasional longer ghost slipped through). Verified on
device: airplane toggle with 149 radio URCs -> 0 ghost events (baseline:
6 ghosts); real home press (271 ms) and swipe (145 ms) still pass.

## 14. Accelerometer offset fixed: clear BMI160 HW offset + ignore HAL NVRAM cali (2026-11-30)
Symptom: accelerometer read a constant offset of ~(8.6, 0.4, 7.5) m/s² on
top of gravity (magnitude 19.2 instead of 9.8, wrong for every
orientation); the same chip under MIUI showed only an axis swap with
correct magnitude. Root cause was two layers, both in the BMI160 stack:
1. The vendor driver defines SW_CALIBRATION, so
   BMI160_ACC_ResetCalibration() never wrote the hardware offset
   registers (0x71-0x77, accel x/y/z + enable bits; the values are
   NVM-backed images that survive power cycles). Stale offsets from the
   MIUI calibration were applied to every sample.
2. The MTK sensor HAL restores an accelerometer calibration from NVRAM
   ("NVRAM: write calibration done") and pushes it into the driver via
   WriteCalibration; that stored calibration was written while the phone
   was not flat, so it offsets every sample by up to ~1g.
Fix (kernel overlay patch 0015-nikel-bmi160-reset-hw-offset.patch):
ResetCalibration always zeroes the full 0x71-0x77 block, and
WriteCalibration discards HAL calibration writes (dat = 0). Verified on
device: flat on the table now reads (-0.55, 0.17, 10.15) m/s² (was
(8.6, 0.4, 17.1)); reference phone reads (-0.15, 0.03, 9.50).

## 15. Compass 180 degrees wrong fixed: yas537 identity axis conversion (2026-11-30)
Symptom: the compass pointed roughly opposite to the real heading (yaw
~158-180 degrees off) while a reference phone facing the same direction
was correct. The YAS537 magnetometer driver takes its axis conversion
from the device tree `cust_mag@0 direction = <0x2>`, and in
hwmsen_get_convert() direction 2 is sign(-,-,+) - a 180 degree rotation
about Z. The yamaha537 is mounted in the standard orientation, so the
conversion must be the identity (direction 0).
Fix (kernel overlay 0016-nikel-mag-direction-identity.patch): the DT
direction is set to 0 and yas537.c forces the identity conversion
regardless of the DT value. Verified on device: the rotation vector is
now ~identity when the phone faces the same direction as the reference
phone, and the compass heading matches.

## 16. No 3G/LTE, stuck on EDGE fixed: enable RIL LTE support + radio capability switch (2026-12-02)
Symptom: mobile data only ever attached on GSM/EDGE even though both SIM
slots and the network support LTE (SIM1 Telkomsel 2G/3G/LTE, SIM2 2G/LTE).
Root cause is two-layered, both in the vendor RIL:
1. `librilutilsmtk.so` exports `isLteSupport()` which is literally
   `atoi(property_get("ro.boot.opt_lte_support", "0"))`. nikel's LK does
   not pass that property, so `isLteSupport()` returned 0 and the RIL only
   ever sent `AT+ERAT=2,0` (2G-only) - the modem never scanned 3G/LTE.
2. With `ro.telephony.disable_rc_switch=true` the framework's radio
   capability switch was a no-op (the SHIFT RIL "fails" the requests when
   `isLteSupport()` is 0, and the retries keep the radio off). That also
   made the framework filter the preferred network type 9 (global) down to
   0 because the modem's advertised RAF (65544) has no LTE bit in AOSP's
   encoding.
Fix (device tree only, no RIL blob change):
- BoardConfig.mk: add `androidboot.opt_lte_support=1` to
  BOARD_KERNEL_CMDLINE (androidboot.* arg, kept within the LK budget) so
  `ro.boot.opt_lte_support=1` and `isLteSupport()` returns 1.
- system.prop: `ro.telephony.disable_rc_switch=false` so the capability
  switch runs; with `isLteSupport()=1` the requests now succeed
  ("Already in requested configuration") and the framework negotiates the
  LTE-capable RAT (RIL sends `AT+ERAT=6,4`).
Verified on device: `gsm.network.type=Unknown,LTE`, data
`IN_SERVICE` on `14(LTE)`, ccmni0 gets an IP and 8.8.8.8 pings 3/3.
Requires a boot.img rebuild (cmdline) plus the system.prop change.

## 17. Fingerprint broken after kernel rebuild fixed: restore goodix pinctrl/IRQ in DT (2026-12-02)
Symptom: after a kernel rebuild the fingerprint stopped working - the HAL
returned SYS_EINVAL (-22) and `startAuthentication failed` in a loop.
Root cause: the goodix fingerprint HAL opens /dev/goodix_fp, created by the
goodix kernel driver. The driver's GF_IOC_INIT needs an IRQ, but the live DT
node `soc/fingerprint@` (compatible mediatek,goodix-fp) had lost its
pinctrl/interrupts, so gf_irq = 0, GF_IOC_INIT failed, and the daemon's
GF_IOC_REMOVE deleted /dev/goodix_fp. The HAL then could not open it and
g_service stayed NULL.
The kernel tree is re-extracted on every build, and the base
SHIFT5me_mt6797.dts has a bare `goodix_fp: fingerprint@ { compatible = ... }`
with no pinctrl; the pinctrl states live in SHIFT5me.dts (not compiled for
nikel), so the accel/mag kernel rebuild silently dropped them.
Fix (kernel overlay 0017-nikel-fingerprint.patch): the
`goodix_fp: fingerprint@` node gets pinctrl-names/pinctrl-0..5
(fingerprint_irq, miso_spi, miso_pullhigh, miso_pulllow, reset_high,
reset_low), interrupt-parent=<&eintc>, interrupts=<86 1>, debounce=<86 0>,
and the pinctrl states are added under &pio. Verified on device: /dev/goodix_fp
is created, the HAL opens it, and enroll/unlock work again.

## 18. Fingerprint still fails after pinctrl fix: GPIO86 IRQ conflict with nikel_fpc_irq (2026-12-02)
Symptom: after 0017 the goodix HAL got further (gf_hal_device_open reached
get_fw_info/reset_chip/download_cfg) but GF_IOC_INIT still failed with
"GF_IOC_INIT ioctl failed" and /dev/goodix_fp was removed.
Root cause: two drivers claim the same GPIO86 IRQ. The goodix fingerprint
node (soc/fingerprint@) has interrupts=<86 1>, and the FPC1145 helper
nikel_fpc_irq (soc/fpc_interrupt@0, added by 0012) also has
interrupts=<86 1> and fpc,irq-gpio=<&pio 0x56 0x0>. /proc/interrupts shows
"mt-eint 9 fpc_irq" already held by nikel_fpc_irq, so the goodix driver's
request_threaded_irq(86) returns EBUSY and GF_IOC_INIT fails.
Fix (merged into kernel overlay 0017-nikel-fingerprint.patch): set
soc/fpc_interrupt@0 status="disabled" so nikel_fpc_irq no longer claims
GPIO86; the goodix driver then owns the IRQ and GF_IOC_INIT succeeds.
(0017 and the former 0018 are now one fingerprint patch; 0018 is now the
volume-wake kpd patch.)
(The FPC1145 is not present on this unit; the goodix sensor is the one that
responds to the HAL.)

## 19. LTE/4G missing from "Preferred network type" dropdown (2026-12-02)
Symptom: Settings > Mobile networks > Preferred network type only lists 3G and
2G for both SIMs, no LTE/4G, even though the modem registers and camps on LTE
(gsm.network.type=LTE, mRilDataRadioTechnology=14(LTE)). After the user set the
3-card to 3G (mode 0) and the card had no 3G, it fell back to 2G and LTE could
not be re-selected because the option is absent.
Root cause: the dropdown is built by com.android.phone.MobileNetworkSettings
(packages/services/Telephony). For a GSM phone it picks the entries array based
on R.bool.config_enabled_lte; that bool is declared false in
packages/services/Telephony/res/values/config.xml, so it selects
enabled_networks_except_lte_choices (no LTE/4G entry). The modem and the RIL are
fine - preferred_network_mode is already 9 (LTE_GSM_WCDMA_AUTO) for all slots.
Fix (device overlay): overlay/packages/services/Telephony/res/values/config.xml
sets config_enabled_lte=true, so the list is built from
enabled_networks_choices / enabled_networks_4g_choices and LTE/4G reappears.
(An earlier attempt to override gsm.baseband.capability was reverted: the RIL
advertises the modem capability, not that property, so it had no effect.)

## 20. Hotspot / WiFi tethering missing from Settings (2026-12-02)
Symptom: no "Hotspot & tethering" entry in Settings > Network & Internet, so the
WiFi hotspot could not be enabled.
Root cause: the AOSP default config_tether_wifi_regexs is empty and the device
overlay did not set it. ConnectivityManager.isTetheringSupported() therefore
returns false, and TetherPreferenceController.isAvailable() hides the entry.
The MTK WiFi driver (CONSYS_MT6797) brings the softAP up on wlan0 (no separate
hostapd service; wifi.interface=wlan0), so the regex must match wlan0.
Fix (device overlay): overlay/frameworks/base/core/res/res/values/config.xml
sets config_tether_wifi_regexs to ap\\d (the MTK softAP comes up as ap0, not
wlan0), plus config_tether_usb_regexs=rndis\\d and
config_tether_bluetooth_regexs=bnep\\d/bt-pan/bt-dun (values mirror the
known-good nikel device tree). isTetheringSupported() becomes true and the
"Hotspot & tethering" menu appears; the hotspot can then be turned on.

## 21. Enable optional features via device overlay (2026-12-02)
Added to overlay/frameworks/base/core/res/res/values/config.xml:
- config_enableMultiUserUI=true + config_multiuserMaximumUsers=4
- config_enableWifiDisplay=true (Miracast/Cast)
- config_defaultNotificationColor=#ff00ff00, LedOn=500, LedOff=2000
Added to overlay/lineage-sdk/lineage/res/res/values/config.xml:
- config_deviceHardwareWakeKeys=64 (volume rocker wakes; power key failing)
Kernel (overlay 0018-nikel-kpd-volume-wake.patch): the MTK kpd driver
(drivers/input/keyboard/mediatek/kpd.c) never registered a wakeup source and
disabled the keypad on suspend (kpd_pdrv_suspend -> enable_kpd(0)), so volume
keys could not wake from deep sleep. The patch adds
device_init_wakeup(&pdev->dev, true) + device_init_wakeup(&input->dev, true)
and keeps the keypad enabled during suspend. Volume up/down now wake the device.
LED notification/charging already enabled via config_deviceLightCapabilities=11.
Not enabled (verified unsupported / not present):
- config_show_camera_laser_sensor: no laser/ToF (vl53) sensor on nikel. The
  rear S5K3L8 has PDAF (phase detection), which is a sensor-driver feature and
  works automatically - it is NOT the laser-sensor bool.
- config_wifi_wakeup_available: the MTK WiFi driver exposes no wakeup
  (wlan0 device power/wakeup empty), so WiFi wake-on would not function.
- config_supportDoubleTapWake (DT2W): removed. The framework flag was set, but
  the MTK power HAL does not implement setFeature(DOUBLE_TAP_TO_WAKE) (no-op),
  and the glance_gesture driver requires the SCP DSP + firmware, which is not
  present on this device. See section 26.

## 26. Double-tap to wake (DT2W) not feasible on this ROM (2026-12-05)

Tried to enable DT2W (config_supportDoubleTapWake). The framework flag and the
Settings.Secure double_tap_to_wake=1 were already set, and the DT has
glance_gesture@0 / wake_gesture@0 nodes, but the feature cannot work:
- The MTK power HAL (vendor.mediatek.hardware.power@1.1-service) does not
  implement setFeature(POWER_FEATURE_DOUBLE_TAP_TO_WAKE) - the binary has no
  reference to it, so the framework's nativeSetFeature is a no-op.
- The mediatek,glance_gesture driver (situation/glance_gesture) is not built
  (MTK_GLGHUB=n) and, even if enabled, it requires the SCP sensor hub
  (sensor_get_data_from_hub(ID_GLANCE_GESTURE)) and MTK_TINYSYS_SCP_SUPPORT.
- The SCP is a MediaTek DSP that needs firmware, which is not present on this
  device (vendor from SHIFT does not ship it).
So enabling the kernel configs alone would not help. Removed
config_supportDoubleTapWake from the framework overlay (it only caused a no-op
call and a false impression that DT2W was enabled).

## 22. Custom boot animation from a video (2026-12-05)

Replaced the stock story boot animation with a custom 9.8 s seamless loop
rendered from a 1080x1920 30 fps MP4. Installed via the existing
`TARGET_BOOTANIMATION` in BoardConfig.mk (bootanimation/bootanimation.zip).

Two non-obvious pitfalls that made the first attempts look like a slideshow
(images flashing in random order, not smooth):

1. Frame format / rate: this device's bootanimation is tuned for **JPEG frames
   at 15 fps, 1080x1920** (the stock zip is JPEG @ 15 fps). 1080x1920 PNG
   frames (~650 KB each) are too heavy to decode at 30/20 fps during boot
   (CPU ~1.2 GHz, `interactive`), so frames were dropped. Lowering PNG fps did
   not help because the bottleneck was PNG decode, not the content rate.
   Fix: render JPEG frames (`ffmpeg -vf fps=15 -q:v 4`) and set
   `desc.txt` to `1080 1920 15`.

2. Frame file names must be **zero-padded** (`000.jpg`, `001.jpg`, ...).
   bootanimation sorts entries alphabetically, so `1.jpg, 10.jpg, 100.jpg...`
   played out of order (looked like random stills). Zero-padded names sort
   correctly.

desc.txt used:
    1080 1920 15
    p 0 0 part0

Build on the device for testing:
    adb root && adb remount
    adb push bootanimation.zip /system/media/bootanimation.zip
    adb shell chmod 644 /system/media/bootanimation.zip
    adb reboot

## 23. 1 GB swap (zram) for the 2 GB RAM variant (2026-12-05)

nikel has a 2 GB RAM variant (MemTotal ~2.7 GB) that can get tight. Added a
1 GB compressed RAM swap via zram in rootdir/fstab.mt6797:

    /dev/block/zram0  none  swap  defaults  zramsize=1073741824

Why zram and not a disk swap file:
- /data is encrypted (FDE, `encryptable=.../metadata`), so a swap file there
  is not viable (it would live inside the encrypted partition and could not be
  enabled before /data is decrypted).
- There is no free partition for a dedicated swap partition, and repartitioning
  is unsafe (the forbidden bootloader/modem/NVRAM partitions are adjacent).
- zram is the standard Android swap: LZ4-compressed pages in RAM
  (CONFIG_ZRAM=y, CONFIG_ZRAM_LZ4_COMPRESS=y). 1 GB zram typically holds
  ~2-3 GB of data, so it is faster and flash-friendlier than disk swap.

init (fs_mgr) reads `zramsize=` and sets /sys/block/zram0/disksize, then
mkswap + swapon at boot. Verified manually: `echo 1073741824 >
/sys/block/zram0/disksize; mkswap /dev/block/zram0; swapon /dev/block/zram0`
shows 1048572k swap in /proc/swaps.

## 24. Off-charging (KPOC): no battery UI, device heats up (2026-12-05/06)

Symptom: with the device powered off and the charger plugged in, the MI boot
logo appears and stays (no charging animation). Worse, the device gets hot in
this state.
What was tried (all documented so nobody repeats it):
1. AOSP `service charger` (as root): it launches, inits the display and healthd
   reports charging, but it draws to the MTK triple-buffered fb0 (virtual_size
   1088x5760 = 3 x 1920) and the image is never scanned out, so the screen is
   blank. The AOSP charger is not compatible with this MTK framebuffer.
2. MTK `kpoc_charger` from the SHIFT5me base ROM (native mt6797, Android 8.1),
   with its libshowlogo.so / libsysenv_system.so. It detects charging correctly
   (usb/online=1, ADC_Charger_Voltage ~4850 > 2499) but then crashes with
   SIGSEGV inside libshowlogo while building the render surface (MTK
   gralloc/fb0 incompatibility in charger mode). init restarts it every ~5 s,
   and that crash/restart loop keeps the SoC and display busy, which is what
   heats the device.
3. Adding a /logo symlink and the logo fstab entry did not help (the crash is
   the gralloc render surface, not the logo data).
4. The Sony mt6757 kpoc_charger (from another device) must NOT be used - it is a
   different chipset and segfaults immediately.
Final decision: disable KPOC entirely so a powered-off device + charger boots
straight to Android (no stuck logo, no heat). Set off-mode-charge=0 in the LK
env via /proc/lk_env (the MTK sysenv driver, backing store = the para
partition, mmcblk0p2):
    echo off-mode-charge=0 > /proc/lk_env      # root, once
This is the same fix used on LOS 14.1 and it is PERMANENT (LK reads the para env
with a valid CRC; a raw dd to para is overwritten by LK, but /proc/lk_env is
not). rootdir/init.nikel.rc also re-applies it on every boot
(`on boot: write /proc/lk_env off-mode-charge=0`) so it survives a fresh para /
anyone else's build. With off-mode-charge=0 the device boots normally to the
homescreen when charged while off; charging still works (the PMIC charges
regardless of the OS). The kpoc_charger / blank_backlight service definitions are
kept but `disabled` (not started), so the KPOC animation can be re-enabled later
by setting off-mode-charge=1 and starting kpoc_charger.
Note: do NOT try to make SELinux Enforcing on this build - it was developed in
Permissive and the vendor MTK sepolicy is incomplete; `setenforce 1` causes an
OOM/panic reboot (wpa_supplicant retry loop). Stay Permissive. This is a minor
feature - every other hardware/firmware bug is fixed and verified.

## 25. SD card not detected: msdc1 probe fails on missing insert_cfg pinctrl (2026-12-05)

Symptom: an inserted microSD card was not readable - no /storage/sdcard1, no
mmcblk1 in /proc/partitions, only mmc0 (internal eMMC) in /sys/class/mmc_host.
The card itself was fine; the SD host controller never probed.
Root cause: the mtk-msdc driver (drivers/mmc/host/mediatek/mt6797/msdc_io.c)
requires a pinctrl state named "insert_cfg" for removable hosts (pdev->id==1,
host_function==MSDC_SD) to put the card-detect pin in EINT mode. The nikel.dts
msdc1@11240000 node only had the MTK-specific pinctl/pinctl_sdr* properties and
no pinctrl-names, so pinctrl_lookup_state(pinctrl, "insert_cfg") failed and
probe returned -1 ("Cannot find pinctrl insert_cfg!"). Other MT6797 devices
(e.g. SHIFT5me.dts) define pinctrl-names="default","insert_cfg" plus the
mmc1_ins_cfg node; nikel was missing both.
Fix (kernel overlay 0019-nikel-msdc1-insert-cfg.patch): add
pinctrl-names="default","insert_cfg" with pinctrl-0/pinctrl-1 to the msdc1 node
and add the mmc1_pins_insert_default / mmc1_pins_insert_cfg pinctrl nodes under
&pio (card-detect GPIO67 as EINT6, matching the cd-gpios=<&pio 0x43 0x0> and
msdc1_ins@0 interrupts=<0x43 0x8>). Verified the DTS compiles (DTC nikel.dtb).

Follow-up: with probe fixed the card was detected (mmcblk1, 31GB) but every read
timed out (CMD13 error -110) because the node forced SDR104 @ 200MHz. The same
0019 patch now also drops the sd-uhs-sdr12/25/50/104 modes and lowers
max-frequency to 50MHz (0x2faf080), forcing plain high-speed so the card can be
read. (If 50MHz is still marginal, drop to 25MHz / 0x17d7840.)

## 27. exFAT SD card support (2026-12-05)

With the msdc1 fix (0019) the card is detected and readable at 50MHz, but the
stock SHIFT kernel has no exFAT driver (only FAT/VFAT/MSDOS), so Android reports
the volume "unmountable" and offers to format. The card is exFAT (LABEL="disk",
32GB) with important data - do NOT format.
Fix (kernel overlay 0020-nikel-exfat.patch): add the Samsung exfat-linux driver
(fs/exfat/, already 3.18-adapted, taken from the sibling
android_kernel_xiaomi_nikel tree) and wire it in:
- fs/Kconfig: source "fs/exfat/Kconfig"
- fs/Makefile: obj-$(CONFIG_EXFAT_FS) += exfat/
- nikel_defconfig: CONFIG_EXFAT_FS=y
Also enabled NTFS (CONFIG_NTFS_FS=y; driver already in fs/ntfs/) in the same
0020 patch, so exFAT, NTFS and FAT32 (CONFIG_FAT_FS/VFAT already on) are all
readable.
Note: the MTK vold mounts exFAT as filesystem type "sdfat" (not "exfat"), so the
driver's file_system_type.name was changed to "sdfat" to match; without this vold
fails with "failed to mount ... No such device" (request_module fs-sdfat).
Verified: fs/exfat/ compiles cleanly (LD exfat.o) and 0020 applies on a pristine
tree. After rebuild the exFAT card mounts and the data is accessible.

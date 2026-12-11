#!/bin/bash
#
# nikel: fix TEE gatekeeper / pattern-lock brokenness in a LineageOS 15.1
# device tree (device/xiaomi/nikel).
#
# Root cause (see Redmi-Note-4-nikel-on-Lineage-Os-15.1 README + 15.1 session
# notes 2026-11-26):
#   1. PackageManagerService.reconcileApps() deletes /data/app/mcRegistry
#      (the Kinibi TEE's TA storage) at every systemReady, so nothing the
#      gatekeeper / Goodix TAs persist ever survives a boot.
#   2. The tree therefore carries a same-length patched mcDriverDaemon
#      (md5 6edae50d…) whose TA storage paths point at /data/misc/mcregistr,
#      shipped at /system/bin and started by /system/etc/init/nikel-fp.rc.
#   3. BUT rootdir/init.nikel.rc defines its own `service mobicore`
#      (/vendor/bin/mcDriverDaemon = UNPATCHED stock-MIUI daemon). The
#      ramdisk rc parses before /system/etc/init is late-imported, so the
#      duplicate definition silently shadows nikel-fp.rc's service: the
#      unpatched daemon runs, its storage is wiped by PM every boot, and
#      pattern/PIN verification always fails ("wrong pattern") even right
#      after a successful enroll.
#
# This script makes the device tree consistent with the working 14.1 recipe:
#   - init.nikel.rc:  drop the shadowing `service mobicore`, the
#                     `start mobicore` trigger and the /data/app/mcRegistry
#                     mkdirs (nikel-fp.rc owns all of it now)
#   - init.mt6797.rc: drop the /data/app/mcRegistry mkdirs
#   - proprietary-files-nikel.txt: drop the unpatched daemon entry
#
# Idempotent: re-running on an already-fixed tree changes nothing.
#
# Usage:  bash nikel_fix_tee_gatekeeper.sh <device-tree-dir>
#         (default: $LOS_DIR/device/xiaomi/nikel)

set -u

TREE="${1:-${LOS_DIR:-$HOME/lineage}/device/xiaomi/nikel}"
[ -d "$TREE" ] || { echo "device tree not found: $TREE" >&2; exit 1; }
cd "$TREE" || exit 1

say() { printf '[fix-tee] %s\n' "$*"; }

# --- sanity: the patched daemon + nikel-fp.rc must exist --------------------
if [ ! -f goodix/system/bin/mcDriverDaemon ]; then
    say "ERROR: goodix/system/bin/mcDriverDaemon missing — this tree is too old."
    say "       Sync the newer device tree (with goodix/) first."
    exit 1
fi
MD5=$(md5sum goodix/system/bin/mcDriverDaemon | cut -d' ' -f1)
case "$MD5" in
    6edae50d*) say "patched daemon present (md5 $MD5)" ;;
    *) say "WARNING: goodix daemon md5 = $MD5 (expected 6edae50d…); continuing" ;;
esac
[ -f goodix/system/etc/init/nikel-fp.rc ] || {
    say "ERROR: goodix/system/etc/init/nikel-fp.rc missing"; exit 1; }

# --- 1. init.nikel.rc: remove shadowing service + trigger + old mkdirs ------
f=rootdir/init.nikel.rc
if [ -f "$f" ] && grep -q "^service mobicore /vendor/bin/mcDriverDaemon" "$f"; then
    cp "$f" "$f.bak-fixtee"
    # drop the whole `service mobicore /vendor/bin/...` block (up to its attrs)
    sed -i '/^service mobicore \/vendor\/bin\/mcDriverDaemon/,/^    oneshot$/d' "$f"
    # drop the post-fs trigger that started it
    sed -i '/^# after mount_all (on fs, init.mt6797.rc)/,/^    start mobicore$/d' "$f"
    # drop the PM-vulnerable storage mkdirs
    sed -i '/^    mkdir \/data\/app\/mcRegistry/d' "$f"
    say "init.nikel.rc: shadowing mobicore service / old mkdirs removed"
else
    say "init.nikel.rc: already clean (no shadowing service found)"
fi

# --- 2. init.mt6797.rc: remove /data/app/mcRegistry mkdirs ------------------
f=rootdir/init.mt6797.rc
if [ -f "$f" ] && grep -q "^    mkdir /data/app/mcRegistry" "$f"; then
    cp "$f" "$f.bak-fixtee"
    sed -i '/^    mkdir \/data\/app\/mcRegistry/d' "$f"
    say "init.mt6797.rc: /data/app/mcRegistry mkdirs removed"
else
    say "init.mt6797.rc: already clean"
fi

# --- 3. proprietary-files-nikel.txt: drop the unpatched daemon --------------
f=proprietary-files-nikel.txt
if [ -f "$f" ] && grep -q "^bin/mcDriverDaemon:vendor/bin/mcDriverDaemon" "$f"; then
    cp "$f" "$f.bak-fixtee"
    sed -i '/^bin\/mcDriverDaemon:vendor\/bin\/mcDriverDaemon$/d' "$f"
    say "proprietary-files-nikel.txt: unpatched daemon entry removed"
else
    say "proprietary-files-nikel.txt: already clean"
fi

# --- 4. verify --------------------------------------------------------------
say "--- verification ---"
if grep -q "service mobicore" rootdir/init.nikel.rc rootdir/init.mt6797.rc 2>/dev/null; then
    say "WARNING: another `service mobicore` still exists in the ramdisk rc files:"
    grep -n "service mobicore" rootdir/init.nikel.rc rootdir/init.mt6797.rc 2>/dev/null
    say "(the one in goodix/system/etc/init/nikel-fp.rc must be the ONLY definition)"
else
    say "OK: no ramdisk mobicore service — nikel-fp.rc's (patched daemon) wins"
fi
grep -q "^bin/mcDriverDaemon" proprietary-files-nikel.txt \
    && say "WARNING: unpatched daemon still referenced in proprietary-files-nikel.txt" \
    || say "OK: unpatched daemon no longer shipped"
grep -q "mkdir /data/misc/mcregistr" goodix/system/etc/init/nikel-fp.rc \
    && say "OK: nikel-fp.rc creates /data/misc/mcregistr (PM-safe TA storage)" \
    || say "WARNING: nikel-fp.rc does not create /data/misc/mcregistr"

say "done. Rebuild the ROM; before setting a new pattern/PIN wipe"
say "/data/misc/keystore + /data/system/locksettings* (or wipe data)."

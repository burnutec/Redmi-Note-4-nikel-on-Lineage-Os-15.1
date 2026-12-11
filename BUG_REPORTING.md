# Bug reporting guide — nikel (LineageOS 15.1)

This is an unofficial port. A report is actionable only when we can see the
exact build, the device variant, and the logs from the failing boot.

**Read this page before opening an issue.** Reports without the requested
information will be labeled `needs-logs` and may be closed.

> Short version: one issue per device, attach `pstore`, `last_kmsg`, `dmesg`,
> `logcat` and the TWRP log, and remove IMEI / serial / phone number / MAC /
> Wi-Fi name from the files. Never upload `nvram`, `nvdata`, `proinfo`,
> `tee1/tee2`, `preloader` or `lk` dumps.

## Before you open an issue

- [ ] I am using the latest build from the
      [Releases page](https://github.com/CoreXGT/RedmiNote4-nikel-LineageOS15.1/releases).
- [ ] I checked the ZIP checksum (SHA256 or MD5) and it matches the release.
- [ ] I searched the existing issues (open and closed); this is not a duplicate.
- [ ] I used **TWRP → Wipe → Format Data** and typed `yes` before flashing,
      not just Wipe / factory reset.
- [ ] The flash finished without an error. If it did not, I saved a screenshot
      or the TWRP log.
- [ ] I did not install Magisk, GApps, Xposed or other mods while reproducing
      the problem (or I list them in the report).
- [ ] I removed IMEI, serial numbers, phone numbers, MAC addresses and Wi-Fi
      names from the logs.

## 0. Verify the ZIP checksum

The hash on the Releases page is a **value to compare**, not a checksum file.
`sha256sum -c <zip>` fails with
`no properly formatted checksum lines found` because `-c` expects a text file
containing `<hash>  <filename>` lines, not the ZIP itself.

The commands below use the 20261206 build as an example; substitute the hash
and filename shown on the Release page for your download.

Print the hash and compare it with the Release page:

```bash
sha256sum /path/to/lineage-15.1-*-nikel.zip
```

Or let `sha256sum` do the comparison (use the path where you saved the file):

```bash
echo "e7c69f180760d865e763c6b36a6e89fa6e016d6afde58c9a31262bf7c35642a3  /path/to/lineage-15.1-20261206-UNOFFICIAL-nikel.zip" | sha256sum -c -
# expected: /path/to/lineage-15.1-...zip: OK
```

Or create a checksum file:

```bash
echo "e7c69f180760d865e763c6b36a6e89fa6e016d6afde58c9a31262bf7c35642a3  /path/to/lineage-15.1-20261206-UNOFFICIAL-nikel.zip" > nikel.sha256
sha256sum -c nikel.sha256
```

The 20261206 build has SHA256
`e7c69f180760d865e763c6b36a6e89fa6e016d6afde58c9a31262bf7c35642a3`.
Always use the hash shown on the Release page for the build you downloaded;
a rebuilt ZIP has a different hash.

Windows:

```powershell
certutil -hashfile lineage-15.1-20261206-UNOFFICIAL-nikel.zip SHA256
# or: Get-FileHash -Algorithm SHA256 .\lineage-15.1-20261206-UNOFFICIAL-nikel.zip
```

## 1. What to include

1. **Build**: ZIP filename, SHA256/MD5, and where it was downloaded from.
2. **Device**: 2/16, 3/32, 3/64 or 4/64 GB variant; previous ROM/MIUI version;
   TWRP version.
3. **Steps**: what you flashed, whether you formatted data, and whether the
   flash finished without error.
4. **Symptom**: reboot loop, stuck at logo, black screen, touch dead but the
   phone is alive, etc. Say whether it recovers after a reboot and whether
   touch works in TWRP.
5. **Logs**: the files listed in the sections below.

You may write the description in English or Indonesian. Logs are
language-neutral.

## 2. Bootloop / device does not boot

A bootloop means the phone restarts repeatedly (the logo appears again). If the
screen stays black but the phone vibrates or is detected by a PC, say so — that
is a different symptom.

### 2a. Capture from TWRP (preferred)

Boot into TWRP, connect USB, and run these commands on a PC:

```bash
adb devices
adb shell 'ls -l /sys/fs/pstore'

# pstore: the kernel log from the previous boot (panic / watchdog / TEE)
adb pull /sys/fs/pstore ./pstore

# MediaTek ram console (previous boot)
adb shell 'cat /proc/last_kmsg' > last_kmsg.txt

# TWRP's own log (mount errors, flash errors)
adb pull /tmp/recovery.log ./recovery-twrp.log
adb pull /cache/recovery/last_log ./last_log.txt   # only if it exists
```

If `adb pull /sys/fs/pstore` fails, try:

```bash
adb shell 'tar -czf /sdcard/pstore.tgz -C /sys/fs/pstore .'
adb pull /sdcard/pstore.tgz
```

If TWRP asks for your pattern/password, enter it so `/data` can be mounted.
Then also collect:

```bash
adb pull /data/system/dropbox ./dropbox       # system_server crashes, last kmsg
adb pull /data/tombstones ./tombstones        # native crashes
```

If `/data` cannot be mounted at all, write that in the issue. That is useful
information by itself.

### 2b. Capture from Android if adb comes up

If the phone stays alive long enough for adb, capture before it reboots:

```bash
adb wait-for-device
adb shell dmesg > dmesg.txt
adb shell 'logcat -d -b all' > logcat.txt
```

If it reboots during the capture, run the command again immediately.

### 2c. What we look for

| Finding in the log | Likely meaning |
|---|---|
| `E1001`, `E3004`, aborted flash, wrong checksum | The system image was not written completely, or the ZIP is corrupted |
| `Failed to mount /data`, `vold`, `crypt`, `encryption` | `/data` was not formatted (old FDE footer) |
| Reboot around 170 s, no `MobiCore` / `t-base` line | Possible gud/TEE mismatch |
| No `[KERNEL/LCM]` / `nt35532` line, black screen | Panel variant not driven by this kernel |
| Repeated `system_server` crash / tombstone | Missing blob or HAL problem |

Do not guess from the symptom alone — the log decides which one it is.

## 3. Touchscreen dead after screen lock

First answer these questions in the issue:

- Is the display backlight on, or is the screen black?
- Is the phone still alive (notification sound, adb, clock running)?
- Does touch work again after a reboot?
- Does touch work in TWRP?
- Does it happen after the first lock only, or every time?

If adb is not enabled and the touchscreen is dead, connect a **USB OTG mouse**
and use it to enable Developer options → USB debugging. Then reproduce the
problem and capture:

```bash
adb root
adb shell dmesg > dmesg.txt
adb shell 'logcat -d -b all' > logcat.txt
adb shell 'cat /proc/tp_info; cat /proc/tp_lockdown_info' > tp.txt
adb shell 'cat /proc/cmdline' > cmdline.txt
```

Reproduce the lock/unlock, then capture the end of the kernel log:

```bash
adb shell dmesg | tail -200
adb shell getevent -lt
```

Touch the screen while `getevent` runs. Press `Ctrl+C` to stop. Also save the
hardware/variant lines:

```bash
adb shell 'dmesg | grep -iE "lcm|nt35532|nt35596|tianma|mobicore|t-base|tpd_|fts_|i2c"'
```

What we look for:

| Finding | Likely meaning |
|---|---|
| `tpd_suspend enter` and `tpd_resume enter` present, no I2C errors, but `getevent` shows nothing | The touch controller does not send events after resume — firmware/panel batch |
| `i2c write error`, `Read touchdata failed` | The touch controller does not answer after power-off/reset |
| No `tpd_resume enter` | The kernel did not resume the touch device — PM/suspend path |
| Kernel panic/oops in `pstore` around screen-off | Kernel crash during suspend — attach the stack |
| Touch works in TWRP | Hardware is fine; the problem is in the ROM/kernel path |

Compare `/proc/tp_info` with a working device. It shows the panel vendor
(`BOEN` or `O-FLIM`) and the touch firmware version.

## 4. Flash failed / ZIP will not install

- Save the TWRP log **before rebooting**:
  TWRP → Advanced → Copy Log to SD, or `adb pull /tmp/recovery.log`.
- Include the exact error line (for example `E1001`, `E3004`, `assert failed`).
- Check the ZIP checksum on the PC (see §0 — `sha256sum -c` needs a checksum
  file, not the ZIP):
  - Linux: `sha256sum lineage-*.zip`
  - Windows: `certutil -hashfile lineage-*.zip SHA256`
- Say which TWRP version and which ROM was installed before.
- Do not retry with a different device's firmware.

## 5. Privacy — redact before uploading

Logs can contain IMEI, serial numbers, phone numbers, MAC addresses, Wi-Fi
names, and account identifiers. Remove or replace them before attaching files.

**Never upload** dumps of `nvram`, `nvdata`, `proinfo`, `devinfo`, `tee1/tee2`,
`preloader` or `lk`. They contain device-specific calibration, IMEI or keys,
are not needed for these bugs, and must not be flashed from another device.

Attach `.txt` or `.zip` files. Do not paste thousands of lines into the issue
text. If GitHub rejects an attachment, upload the file to a cloud drive and
post the link — but keep personal data out of it.

## 6. After you open the issue

- One issue per device/problem. Do not open a second issue for the same
  symptom; add a comment instead.
- Maintainers may add `needs-logs` and ask for a missing file. The issue will
  be closed if the logs never arrive.
- Duplicate reports will be closed with a link to the main issue. A short
  "same here" comment plus your own variant/log is still useful.
- A fix is only claimed after it has been tested on the affected hardware.

## 7. Quick reference

```bash
# Bootloop: from TWRP
adb pull /sys/fs/pstore ./pstore
adb shell 'cat /proc/last_kmsg' > last_kmsg.txt
adb pull /tmp/recovery.log ./recovery.log

# Running ROM: general
adb root
adb shell dmesg > dmesg.txt
adb shell 'logcat -d -b all' > logcat.txt

# Running ROM: touch/variant
adb shell 'cat /proc/tp_info; cat /proc/tp_lockdown_info' > tp.txt
adb shell 'dmesg | grep -iE "lcm|nt35532|nt35596|tianma|mobicore|t-base|tpd_|fts_|i2c"'
adb shell getevent -lt
```

# LineageOS 15.1 for Redmi Note 4 MTK (nikel)

Unofficial port of LineageOS 15.1 (Android 8.1) to the Xiaomi Redmi Note 4
MediaTek version (codename nikel, MT6797 Helio X20).
This project aims at resurrecting a long forgotten phone with a very capable SOC.

## Goal
A daily-usable Android 8.1 for nikel, built on SHIFTPHONES' open
MT6797 Oreo kernel, with nikel's own drivers ported on top.

## Notes
if you want Google play services (Playstore, etc..) install <a href="https://opengapps.org/?arch=arm64&api=8.1">Open GApps</a> with twrp, if not here's some alternative:<br>
<a href="https://f-droid.org/">F-Droid</a> is the app distribution ecosystem for Android where your user freedom comes first.<br>
<a href="https://auroraoss.com/files">Aurora Store</a> The most popular Google Play alternative, free and Open Source interface, simple and secure.

# Status

<table>
<tr>
</tr>
<tr>
<td>

| Names | status | note |
|---|---|---|
| Display | ✅ |  |
| Touch | ✅ |  |
| Sound | ✅ |  |
| Wi-Fi | ✅ |  |
| Bluetooth | ✅ |  |
| GPS | ✅ |  |
| Sensors | ✅ |  |
| 2G/LTE data | ✔️ | 3G untested |
| IMEI | ✅ |  |
| Compass (YAS537) | ✅ |  |
| IR blaster | ❓ | untested |
| capacitive-key light | ✅ |  |
| Fingerprint | ⚠️ | FPC1145->partial<br> Goodix ->works |
| Camera (Front/Back) | ✅ |  |
| flash/flashlight | ✅ |  |
| dual-SIM | ✅ |  |
| Call | ❌ | never work since 7.1 |
| USSD | ✅ |  |
| Hotspot | ⚠️ | 2.4 Ghz only, 5 Ghz not working yet |
| Miracast/Cast| ❓ | untested |
| FM/AM Radio | ❓ | untested |
| SDCARD | ✅ | FAT, FAT32, EXFAT, NTFS |


</td>
<td>

| Names | status | note |
|---|---|---|
| Video playback / MDP | ✅ |  |
| Fingerprint enroll + unlock (Goodix) | ✅ | works |
| fingerprint survives reboots | ✅ |  |
| Tap to wake | ❌ |  |
| Bckup menu in setting | ⚠️ | it show nothing |
| Front camera resolution | ⚠️ | it wrong but camera work |
| Off-charging | ⚠️ | No charging animation: with the charger connected while powered off, the phone boots straight to Android (off-mode-charge=0); the PMIC still charges. See [BUGFIXES §24](device_xiaomi_nikel/BUGFIXES.md). |

</td>
</tr>
</table>


## Reporting bugs

This is an unofficial port; a report without logs cannot be diagnosed.
Please read **[BUG_REPORTING.md](BUG_REPORTING.md)** first, then open a
[bug report](https://github.com/CoreXGT/RedmiNote4-nikel-LineageOS15.1/issues/new?template=bug_report.yml).

Include the exact build (ZIP filename + SHA256/MD5), the device variant
(RAM/storage), the previous ROM, the TWRP version, whether you used
**Format Data** (not just Wipe), and the logs listed in the guide
(`pstore`, `last_kmsg`, `dmesg`, `logcat`, TWRP log).

Never upload `nvram`, `nvdata`, `proinfo`, `devinfo`, `tee1/tee2`,
`preloader` or `lk` dumps, and remove IMEI/serial/phone number/MAC/Wi-Fi
name from the logs.

## Credits
- SHIFTPHONES: kernel and vendor base (SHIFT5me)
- LineageOS project
- Mainline Linux yamaha-yas530 driver (YAS537 support)
- IR Blaster fix from Ruben's nikel defconfig
- Burnutec for the idea

## Note
Proprietary vendor files are not included in this repository.

## Dev. Notes:
The lowest end of devices has been used in development, meaning the 2+16GB and 3+32GB variants, this proves how capable these devices were,
and the poor decison from Mediatek's part on not supporting this chip longer or at all, as history shows it.
Planned for later: Aquire 4+64GB high end model for testing.

## Warning
Flash at your own risk. Only boot, system (and logo) are written by this ROM.
Never flash preloader, lk, modem, tee or nvram partitions from other devices.
Back up nvram/nvdata before trying anything.

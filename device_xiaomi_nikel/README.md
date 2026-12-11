# Redmi-Note-4-nikel-on-Lineage-Os-15.1
This project aims at resurrecting a long forgotten phone with a very capable SOC.

# LineageOS 15.1 for Redmi Note 4 MTK (nikel)

Unofficial port of LineageOS 15.1 (Android 8.1) to the Xiaomi Redmi Note 4
MediaTek version (codename nikel, MT6797 Helio X20).

## Goal
A daily-usable Android 8.1 for nikel, built on SHIFTPHONES' open
MT6797 Oreo kernel, with nikel's own drivers ported on top.

## Status (V11)
Working:
- Display, touch, capacitive keys, notification LED
- Sound (speaker, headphones), microphone
- Wi-Fi, Bluetooth, charging, MTP, GPU
- SIM, network registration, 2G data, IMEI/baseband
- Rotation (BMI160), light sensor (LTR-579)
- Custom boot logo and boot animation

## Status (V12)
Working:
- Magnetometer now works , needs refinement.
- Proximity sensor.

## Status (V13)
Working:
- Magnetometer (YAS537): calibrates itself after a figure-8 motion,
  reads Earth's field correctly (~50 µT)
- The pressure sensor that SHIFT's sensor program reported is now hidden;
  the Redmi Note 4 has no barometer
- Light under the capacitive keys, and its settings
- IR Blaster now works.  

Note: after every reboot the compass needs one figure-8 motion before it is accurate.

## Status (V14)
Adds Fingerprint support, since the devices were shipped with multiple type of sensors. 
The rom only supports the FPC1145 sensor for now.

## Status (V15)
Video playback / MDP fixed.

## Status (V16)
- Fingerprint (FPC1145) works: enroll + unlock. 
Kernel driver nikel_fpc_irq, MIUI’s HAL behind a 2.1 wrapper.
Enrollment uses MIUI’s built-in token-check bypass until the hardware gatekeeper/keymaster are in use.
On every new reboot PIN or swipe need to be entered , next unlock will unlock by the fingerprint reader.

## Status (V17)
Camera, flash , Front Camera works.
Flash as Flashlight works.
No AutoFocus yet, in progress.
Fingerptint reader now survives Wipes and Reboots.

Not working yet: calls, 3G/LTE.

## Credits
- SHIFTPHONES: kernel and vendor base (SHIFT5me)
- LineageOS project
- Mainline Linux yamaha-yas530 driver (YAS537 support)
- IR Blaster fix from Ruben's nikel defconfig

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

## TEE / gatekeeper notes (Kinibi, trustonic t-base 302C)
- The `mobicore` service is defined ONLY in `/system/etc/init/nikel-fp.rc`
  (patched mcDriverDaemon, TA storage in /data/misc/mcregistr — PM keeps
  deleting /data/app/mcRegistry at every boot, see the 14.1 BUGFIXES 10b-f).
  A duplicate `service mobicore` in the ramdisk init.nikel.rc silently shadows
  it (ramdisk parses first) and brings the bug back: enroll succeeds, verify
  always fails ("wrong pattern" even with the correct pattern).
- `/system/bin/ld.mc` MUST be MIUI nikel's binary (md5 da91bbd0…), shipped
  from goodix/ via PRODUCT_COPY_FILES. Android 8.1's core_minimal.mk installs
  AOSP's own mclinker as `ld.mc` (md5 ed347ec0…), which silently replaces
  nikel's: the TEE then links trustlets with the wrong linker — gatekeeper
  enroll writes key files but verifyChallenge never matches, and the TA's
  secure storage (rootcont) is never created. Android 7.1 did not install
  ld.mc, which is why the 14.1 build worked without a patch.
  patches/build/make/0001-kinibi-remove-aosp-ld-mc-nikel-ships-its-own.patch
  removes the AOSP module from PRODUCT_PACKAGES so the blob wins.

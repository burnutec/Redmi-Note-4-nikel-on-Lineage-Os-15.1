#
# Copyright (C) 2026 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

LOCAL_PATH := $(call my-dir)

ifeq ($(TARGET_DEVICE),nikel)

# Mountpoints for nikel's NVRAM/calibration partitions. SHIFT's Oreo binaries
# expect them under /vendor, which on nikel is the read-only /system/vendor,
# so the empty directories must already exist in the system image.
include $(CLEAR_VARS)
LOCAL_MODULE := nikel_vendor_mountpoints
LOCAL_MODULE_CLASS := ETC
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := etc/nikel_vendor_mountpoints.txt
LOCAL_MODULE_PATH := $(TARGET_OUT_VENDOR)/etc
LOCAL_POST_INSTALL_CMD := \
    mkdir -p $(addprefix $(TARGET_OUT_VENDOR)/,nvdata nvcfg protect_f protect_s persist)
include $(BUILD_PREBUILT)

# Boot logo (MTK logo partition), flashed by the ROM zip: see releasetools.py
# $(call add-radio-file,radio/logo.bin)

# Goodix fingerprint firmware (goodixfp.*) lives in the /firmware/image
# partition (MIUI). The kernel goodix driver and the TA load it from
# /etc/firmware; link each image there. See BUGFIXES.md #10b (LOS 14.1).
GOODIX_IMAGES := \
    goodixfp.b00 goodixfp.b01 goodixfp.b02 goodixfp.b03 \
    goodixfp.b04 goodixfp.b05 goodixfp.b06 goodixfp.mdt
GOODIX_SYMLINKS := $(addprefix $(TARGET_OUT_ETC)/firmware/,$(notdir $(GOODIX_IMAGES)))
$(GOODIX_SYMLINKS): $(LOCAL_INSTALLED_MODULE)
	@echo "Goodix firmware link: $@"
	@mkdir -p $(dir $@)
	@rm -rf $@
	$(hide) ln -sf /firmware/image/$(notdir $@) $@
ALL_DEFAULT_INSTALLED_MODULES += $(GOODIX_SYMLINKS)

# Sub-directories last: their Android.mk files change LOCAL_PATH
include $(call all-makefiles-under,$(LOCAL_PATH))

endif

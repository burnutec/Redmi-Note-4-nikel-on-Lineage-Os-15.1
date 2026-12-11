LOCAL_PATH := device/xiaomi/nikel/goodix
include $(CLEAR_VARS)
LOCAL_MODULE := gf_init_hook
LOCAL_SRC_FILES := gf_init_hook.c
LOCAL_MODULE_RELATIVE_PATH := hw
LOCAL_PROPRIETARY_MODULE := true
LOCAL_SHARED_LIBRARIES := liblog libdl
include $(BUILD_SHARED_LIBRARY)

# nikel: HAL 2.1 fingerprint lives 2 levels deep (goodix/fingerprint/).
# all-makefiles-under only globs one level (device/xiaomi/nikel/*/Android.mk),
# so include it explicitly from here.
include $(LOCAL_PATH)/fingerprint/Android.mk

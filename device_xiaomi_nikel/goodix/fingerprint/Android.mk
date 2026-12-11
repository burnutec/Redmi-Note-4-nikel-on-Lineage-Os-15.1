LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := fingerprint.goodix
LOCAL_MODULE_RELATIVE_PATH := hw
LOCAL_PROPRIETARY_MODULE := true
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := goodix_fingerprint.cpp
LOCAL_SHARED_LIBRARIES := \
    libbase libbinder libhardware libhidlbase libhidltransport liblog libutils \
    android.hardware.biometrics.fingerprint@2.1
include $(BUILD_SHARED_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := android.hardware.biometrics.fingerprint@2.1-service.goodix
LOCAL_MODULE_RELATIVE_PATH := hw
LOCAL_PROPRIETARY_MODULE := true
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := \
    service.cpp \
    goodix_fingerprint.cpp
LOCAL_C_INCLUDES := frameworks/native/libs/binder/include
LOCAL_SHARED_LIBRARIES := \
    libbase libbinder libhardware libhidlbase libhidltransport liblog libutils \
    android.hardware.biometrics.fingerprint@2.1
LOCAL_INIT_RC := android.hardware.biometrics.fingerprint@2.1-service.goodix.rc
include $(BUILD_EXECUTABLE)
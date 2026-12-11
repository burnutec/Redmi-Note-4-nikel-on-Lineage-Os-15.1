/*
 * nikel: Goodix fingerprint HAL 2.1 service.
 * Creates the GoodixFingerprint instance directly (linked in) and
 * registers it. No passthrough .so loading (hw_get_module) needed.
 *
 * Copyright (C) 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */
#define LOG_TAG "goodix-fp-service"
#include <android/log.h>
#include <hidl/HidlSupport.h>
#include <hidl/HidlTransportSupport.h>
#include <android/hardware/biometrics/fingerprint/2.1/IBiometricsFingerprint.h>
#include "goodix_fingerprint.h"

using android::hardware::biometrics::fingerprint::V2_1::IBiometricsFingerprint;
using android::hardware::biometrics::fingerprint::V2_1::implementation::GoodixFingerprint;
using android::hardware::configureRpcThreadpool;
using android::hardware::joinRpcThreadpool;
using android::sp;

int main() {
    ALOGI("goodix fingerprint HAL 2.1 service starting");
    android::sp<IBiometricsFingerprint> bio = new GoodixFingerprint();
    if (bio == nullptr) {
        ALOGE("Can't create GoodixFingerprint instance");
        return 1;
    }
    configureRpcThreadpool(1, true /*callerWillJoin*/);
    bio->registerAsService();
    joinRpcThreadpool();
    return 0;  // should never get here
}
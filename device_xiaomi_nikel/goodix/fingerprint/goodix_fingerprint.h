/*
 * nikel: Goodix fingerprint HAL 2.1 - direct binder client.
 *
 * Talks to goodixfingerprintd via IGoodixFingerprintDaemon binder
 * (libgoodixfingerprintd_binder.so), no gf lib 2.0 wrapper. Implements
 * android.hardware.biometrics.fingerprint@2.1.
 *
 * Copyright (C) 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef NIKEL_GOODIX_FINGERPRINT_H
#define NIKEL_GOODIX_FINGERPRINT_H

#include <android/hardware/biometrics/fingerprint/2.1/IBiometricsFingerprint.h>
#include <android/hardware/biometrics/fingerprint/2.1/IBiometricsFingerprintClientCallback.h>
#include <android/hardware/biometrics/fingerprint/2.1/types.h>
#include <hidl/MQDescriptor.h>
#include <hidl/Status.h>
#include <hidl/HidlSupport.h>
#include <android/log.h>
#include <memory>
#include <mutex>
#include <thread>

namespace android {
namespace hardware {
namespace biometrics {
namespace fingerprint {
namespace V2_1 {
namespace implementation {

using ::android::sp;
using ::android::hardware::hidl_string;
using ::android::hardware::hidl_vec;
using ::android::hardware::Return;
using ::android::hardware::Void;
using ::android::hardware::biometrics::fingerprint::V2_1::IBiometricsFingerprintClientCallback;
using ::android::hardware::biometrics::fingerprint::V2_1::RequestStatus;
using ::android::hardware::biometrics::fingerprint::V2_1::FingerprintAcquiredInfo;
using ::android::hardware::biometrics::fingerprint::V2_1::FingerprintError;

struct GoodixFingerprint : public IBiometricsFingerprint {
    GoodixFingerprint();
    ~GoodixFingerprint();

    Return<uint64_t> setNotify(const sp<IBiometricsFingerprintClientCallback>& cb) override;
    Return<uint64_t> preEnroll() override;
    Return<RequestStatus> enroll(const hidl_array<uint8_t, 69>& hat, uint32_t gid, uint32_t timeoutSec) override;
    Return<RequestStatus> postEnroll() override;
    Return<uint64_t> getAuthenticatorId() override;
    Return<RequestStatus> cancel() override;
    Return<RequestStatus> enumerate() override;
    Return<RequestStatus> remove(uint32_t gid, uint32_t fid) override;
    Return<RequestStatus> setActiveGroup(uint32_t gid, const hidl_string& storePath) override;
    Return<RequestStatus> authenticate(uint64_t operationId, uint32_t gid) override;

private:
    sp<IBiometricsFingerprintClientCallback> mCallback;
    std::mutex mLock;
    uint64_t mDeviceId = 0;
    bool mReceiverStarted = false;
};

}  // namespace implementation
}  // namespace V2_1
}  // namespace fingerprint
}  // namespace biometrics
}  // namespace hardware
}  // namespace android

#endif  // NIKEL_GOODIX_FINGERPRINT_H
/*
 * nikel: Reconstructed IGoodixFingerprintDaemonCallback for the MIUI
 * Goodix fingerprint daemon (goodixfingerprintd). The original header is
 * not shipped; everything below was reconstructed from
 * libgoodixfingerprintd_binder.so:
 *
 *  - descriptor string literal                (.rodata 0x27598)
 *  - method names / signatures                (mangled symbols)
 *  - transaction codes 1..9 + Parcel layout   (BnGoodixFingerprintDaemonCallback::onTransact @ 0x12248)
 *
 * Transaction protocol (all codes: checkInterface, then args in order):
 *   1 onEnrollResult(long devId, int fid, int gid, int remaining)
 *   2 onAcquired(long devId, int acquiredInfo)
 *   3 onAuthenticated(long devId, int fid, int gid, int hatLen, byte[hatLen] hat)
 *   4 onError(long devId, int error)
 *   5 onRemoved(long devId, int fid, int gid)
 *   6 onEnumerate(long devId, int n1, int[n1] fids, int n2, int[n2] gids)
 *   7 onTestCmd(long devId, int cmd, int dataLen, byte[dataLen] data)
 *   8 onHbdData(long devId, int a, int b, int n, int[n] values)
 *   9 onHbdKey(long devId, int key)
 *
 * Field order verified against GoodixFingerprintDaemonCallbackProxy
 * implementations (msg union layout: gid@+8, fid@+12, third@+16).
 *
 * Copyright (C) 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef NIKEL_IGOODIX_FP_DAEMON_CALLBACK_H
#define NIKEL_IGOODIX_FP_DAEMON_CALLBACK_H

#include <binder/Binder.h>
#include <binder/IInterface.h>
#include <binder/Parcel.h>
#include <stdint.h>

namespace android {

class IGoodixFingerprintDaemonCallback : public IInterface {
public:
    static const String16 descriptor;

    enum {
        ON_ENROLL_RESULT = IBinder::FIRST_CALL_TRANSACTION,
        ON_ACQUIRED,
        ON_AUTHENTICATED,
        ON_ERROR,
        ON_REMOVED,
        ON_ENUMERATE,
        ON_TEST_CMD,
        ON_HBD_DATA,
        ON_HBD_KEY,
    };

    IGoodixFingerprintDaemonCallback() {}
    virtual ~IGoodixFingerprintDaemonCallback() {}

    const String16& getInterfaceDescriptor() const { return descriptor; }

    /* Default bodies return NO_ERROR so the Bn side stays concrete; the
     * HAL's GoodixCallback overrides the ones it forwards to the framework. */
    virtual status_t onEnrollResult(uint64_t deviceId, uint32_t fingerId,
                                    uint32_t groupId, uint32_t remaining) {
        (void)deviceId; (void)fingerId; (void)groupId; (void)remaining;
        return NO_ERROR;
    }
    virtual status_t onAcquired(uint64_t deviceId, uint32_t acquiredInfo) {
        (void)deviceId; (void)acquiredInfo;
        return NO_ERROR;
    }
    virtual status_t onAuthenticated(uint64_t deviceId, uint32_t fingerId,
                                     uint32_t groupId, const uint8_t* hat,
                                     uint32_t hatLen) {
        (void)deviceId; (void)fingerId; (void)groupId; (void)hat; (void)hatLen;
        return NO_ERROR;
    }
    virtual status_t onError(uint64_t deviceId, uint32_t error) {
        (void)deviceId; (void)error;
        return NO_ERROR;
    }
    virtual status_t onRemoved(uint64_t deviceId, uint32_t fingerId,
                               uint32_t groupId) {
        (void)deviceId; (void)fingerId; (void)groupId;
        return NO_ERROR;
    }
    virtual status_t onEnumerate(uint64_t deviceId, const uint32_t* fingerIds,
                                 const uint32_t* groupIds, uint32_t count) {
        (void)deviceId; (void)fingerIds; (void)groupIds; (void)count;
        return NO_ERROR;
    }
    virtual status_t onTestCmd(uint64_t deviceId, uint32_t cmd,
                               const uint8_t* data, uint32_t dataLen) {
        (void)deviceId; (void)cmd; (void)data; (void)dataLen;
        return NO_ERROR;
    }
    virtual status_t onHbdData(uint64_t deviceId, uint32_t a, uint32_t b,
                               const uint32_t* values, uint32_t count) {
        (void)deviceId; (void)a; (void)b; (void)values; (void)count;
        return NO_ERROR;
    }
    virtual status_t onHbdKey(uint64_t deviceId, uint32_t key) {
        (void)deviceId; (void)key;
        return NO_ERROR;
    }
};

/* Bn side: receives the daemon's transactions and dispatches to the
 * interface methods. Parcel layout is identical to the blob's
 * BnGoodixFingerprintDaemonCallback::onTransact (@ 0x12248). */
class BnGoodixFingerprintDaemonCallback
        : public BnInterface<IGoodixFingerprintDaemonCallback> {
public:
    virtual status_t onTransact(uint32_t code, const Parcel& data,
                                Parcel* reply, uint32_t flags);
};

}  // namespace android

#endif  // NIKEL_IGOODIX_FP_DAEMON_CALLBACK_H

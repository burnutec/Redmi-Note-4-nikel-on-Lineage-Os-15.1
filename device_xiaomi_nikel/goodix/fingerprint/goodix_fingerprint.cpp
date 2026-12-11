/*
 * nikel: Goodix fingerprint HAL 2.1 - direct binder client.
 *
 * Talks to goodixfingerprintd via IGoodixFingerprintDaemon binder
 * (libgoodixfingerprintd_binder.so), no gf lib 2.0 wrapper.
 *
 * Copyright (C) 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */
#define LOG_TAG "goodix-fp-hal"
#include "goodix_fingerprint.h"
#include "goodix_binder.h"

#include <dlfcn.h>
#include <android/log.h>
#include <cutils/properties.h>
#include <hardware/hardware.h>
#include <hardware/fingerprint.h>
#include <binder/ProcessState.h>
#include "IGoodixFingerprintDaemonCallback.h"

#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define ALOGV(...) __android_log_print(ANDROID_LOG_VERBOSE, LOG_TAG, __VA_ARGS__)

namespace android {
namespace hardware {
namespace biometrics {
namespace fingerprint {
namespace V2_1 {
namespace implementation {

/* ---- daemon binder function pointers (resolved from the binder lib) ---- */
typedef void (*setdevice_fn)(void* self, void* dev);
typedef int (*init_fn)(void* daemon, void* callback);
typedef uint64_t (*preenroll_fn)(void* daemon);
typedef int (*enroll_fn)(void* daemon, const uint8_t* hat, int hat_len, int gid, int timeout);
typedef int (*postenroll_fn)(void* daemon);
typedef uint64_t (*getauthid_fn)(void* daemon);
typedef int (*stopenroll_fn)(void* daemon);
typedef int (*enumerate_fn)(void* daemon);
typedef int (*remove_fn)(void* daemon, int gid, int fid);
typedef int (*setactivegroup_fn)(void* daemon, int gid, const char* path, int path_len);
typedef int (*authenticate_fn)(void* daemon, uint64_t op_id, int gid);

static void* g_binder_lib = nullptr;
static setdevice_fn p_setdevice = nullptr;
static init_fn p_init = nullptr;
static preenroll_fn p_preenroll = nullptr;
static enroll_fn p_enroll = nullptr;
static postenroll_fn p_postenroll = nullptr;
static getauthid_fn p_getauthid = nullptr;
static stopenroll_fn p_stopenroll = nullptr;
static enumerate_fn p_enumerate = nullptr;
static remove_fn p_remove = nullptr;
static setactivegroup_fn p_setactivegroup = nullptr;
static authenticate_fn p_authenticate = nullptr;
static void* g_service = nullptr;
static void* g_device = nullptr;
static void* g_fp_device = nullptr;  /* fingerprint_device_t* from open() */

static bool load_binder() {
    if (g_binder_lib) return true;
    /* libgoodixfingerprintd_binder.so -> libkeymaster1.so needs symbols from
     * libkeymaster_messages.so; preload it RTLD_GLOBAL so the binder lib
     * resolves. */
    void* km = dlopen("/vendor/lib64/libkeymaster_messages.so",
                      RTLD_NOW | RTLD_GLOBAL);
    if (!km) ALOGE("preload libkeymaster_messages: %s", dlerror());
    g_binder_lib = dlopen("/vendor/lib64/libgoodixfingerprintd_binder.so",
                          RTLD_NOW | RTLD_GLOBAL);
    if (!g_binder_lib) {
        ALOGE("dlopen binder lib: %s", dlerror());
        return false;
    }
    *(void**)(&p_init) = dlsym(g_binder_lib,
        "_ZN7android25BpGoodixFingerprintDaemon4initERKNS_2spINS_32IGoodixFingerprintDaemonCallbackEEE");
    /* setDevice lives in the gf lib, not the binder lib - looked up in
     * get_daemon(). Not required here. */
    *(void**)(&p_preenroll) = dlsym(g_binder_lib,
        "_ZN7android25BpGoodixFingerprintDaemon9preEnrollEv");
    *(void**)(&p_enroll) = dlsym(g_binder_lib,
        "_ZN7android25BpGoodixFingerprintDaemon6enrollEPKhlii");
    *(void**)(&p_postenroll) = dlsym(g_binder_lib,
        "_ZN7android25BpGoodixFingerprintDaemon10postEnrollEv");
    *(void**)(&p_getauthid) = dlsym(g_binder_lib,
        "_ZN7android25BpGoodixFingerprintDaemon18getAuthenticatorIdEv");
    *(void**)(&p_stopenroll) = dlsym(g_binder_lib,
        "_ZN7android25BpGoodixFingerprintDaemon14stopEnrollmentEv");
    *(void**)(&p_enumerate) = dlsym(g_binder_lib,
        "_ZN7android25BpGoodixFingerprintDaemon9enumerateEv");
    *(void**)(&p_remove) = dlsym(g_binder_lib,
        "_ZN7android25BpGoodixFingerprintDaemon6removeEii");
    *(void**)(&p_setactivegroup) = dlsym(g_binder_lib,
        "_ZN7android25BpGoodixFingerprintDaemon14setActiveGroupEiPKhl");
    *(void**)(&p_authenticate) = dlsym(g_binder_lib,
        "_ZN7android25BpGoodixFingerprintDaemon12authenticateEmj");
    if (!p_init) {
        ALOGE("binder lib missing symbols");
        return false;
    }
    return true;
}

/* ---- get the daemon service (BpGoodixFingerprintDaemon) ---- */
static void* get_daemon() {
    if (g_service) return g_service;
    /* The gf lib's HMI global is its hw_module_t (HAL_MODULE_INFO_SYM).
     * Call HMI.methods->open() - this runs getService() internally (which
     * crashes if called in isolation), creating the BpGoodixFingerprintDaemon
     * + callback proxy + setDevice. Then read g_service. */
    void* gf = dlopen("/vendor/lib64/hw/gf_fingerprint.default.so",
                      RTLD_NOW | RTLD_GLOBAL);
    if (!gf) { ALOGE("dlopen gf: %s", dlerror()); return nullptr; }

    /* hw_module_t layout: uint32_t tag; uint32_t module_api_version;
     * const hw_module_methods_t* methods; ... */
    struct hw_module_t* hmi = (struct hw_module_t*)dlsym(gf, "HMI");
    if (!hmi || !hmi->methods || !hmi->methods->open) {
        ALOGE("HMI/methods/open not found");
        return nullptr;
    }
    void* device = nullptr;
    int ret = hmi->methods->open(hmi, "fingerprint", (hw_device_t**)&device);
    ALOGI("gf open: ret=%d device=%p", ret, device);
    if (ret || !device) return nullptr;
    g_fp_device = device;  /* fingerprint_device_t* for set_notify */

    void** g_service_ptr = (void**)dlsym(gf, "g_service");
    void** g_device_ptr = (void**)dlsym(gf, "g_device");
    if (g_service_ptr) g_service = *g_service_ptr;
    if (g_device_ptr) g_device = *g_device_ptr;
    *(void**)(&p_setdevice) = dlsym(gf,
        "_ZN7android36GoodixFingerprintDaemonCallbackProxy9setDeviceEP21gf_fingerprint_device");
    ALOGI("get_daemon: g_service=%p g_device=%p setdevice=%p",
          g_service, g_device, (void*)p_setdevice);
    return g_service;
}

GoodixFingerprint::GoodixFingerprint() {
    if (!load_binder()) {
        ALOGE("failed to load binder lib");
        return;
    }
    g_service = get_daemon();
    ALOGI("GoodixFingerprint created: service=%p", g_service);
}

GoodixFingerprint::~GoodixFingerprint() {
}

/* ---- forward gf lib fingerprint_msg_t to HAL 2.1 callback ---- */
static sp<IBiometricsFingerprintClientCallback> g_callback;
static uint64_t g_device_id = 0x0100;

static void forward_notify(const fingerprint_msg_t* in) {
    if (!g_callback.get()) return;
    fingerprint_msg_t msg = *in;
    switch (msg.type) {
    case FINGERPRINT_TEMPLATE_ENROLLING:
        ALOGI("notify: enroll fid=%d gid=%d remaining=%d",
              msg.data.enroll.finger.fid, msg.data.enroll.finger.gid,
              msg.data.enroll.samples_remaining);
        g_callback->onEnrollResult(g_device_id, msg.data.enroll.finger.fid,
                                   msg.data.enroll.finger.gid,
                                   msg.data.enroll.samples_remaining);
        break;
    case FINGERPRINT_TEMPLATE_REMOVED:
        ALOGI("notify: removed fid=%d gid=%d remaining=%d",
              msg.data.removed.finger.fid, msg.data.removed.finger.gid,
              msg.data.removed.remaining_templates);
        g_callback->onRemoved(g_device_id, msg.data.removed.finger.fid,
                              msg.data.removed.finger.gid,
                              msg.data.removed.remaining_templates);
        break;
    case FINGERPRINT_AUTHENTICATED:
        ALOGI("notify: authenticated fid=%d gid=%d",
              msg.data.authenticated.finger.fid,
              msg.data.authenticated.finger.gid);
        g_callback->onAuthenticated(g_device_id,
                                    msg.data.authenticated.finger.fid,
                                    msg.data.authenticated.finger.gid,
                                    hidl_vec<uint8_t>());
        break;
    case FINGERPRINT_ACQUIRED:
        ALOGI("notify: acquired info=%d", msg.data.acquired.acquired_info);
        g_callback->onAcquired(g_device_id,
                               (FingerprintAcquiredInfo)msg.data.acquired.acquired_info,
                               0);
        break;
    case FINGERPRINT_ERROR:
        ALOGI("notify: error=%d", msg.data.error);
        g_callback->onError(g_device_id, (FingerprintError)msg.data.error, 0);
        break;
    case FINGERPRINT_TEMPLATE_ENUMERATING:
        ALOGI("notify: enumerate fid=%d gid=%d remaining=%d",
              msg.data.enumerated.finger.fid, msg.data.enumerated.finger.gid,
              msg.data.enumerated.remaining_templates);
        g_callback->onEnumerate(g_device_id, msg.data.enumerated.finger.fid,
                                msg.data.enumerated.finger.gid,
                                msg.data.enumerated.remaining_templates);
        break;
    default:
        ALOGI("notify: type=%d (unhandled)", msg.type);
        break;
    }
}

}  // namespace implementation
}  // namespace V2_1
}  // namespace fingerprint
}  // namespace biometrics
}  // namespace hardware
}  // namespace android (chain closed; Bn definitions below at android scope)

namespace android {

/* ---- descriptor (string literal from blob .rodata @ 0x27598) ---- */
const String16 IGoodixFingerprintDaemonCallback::descriptor(
        String16("android.hardware.fingerprint.IGoodixFingerprintDaemonCallback"));

/* ---- Bn side: decode the daemon's transactions (codes 1..9), same Parcel
 * layout as the blob's BnGoodixFingerprintDaemonCallback::onTransact ---- */
status_t BnGoodixFingerprintDaemonCallback::onTransact(
        uint32_t code, const Parcel& data, Parcel* reply, uint32_t flags) {
    ALOGV("callback: onTransact code=%u", code);
    if (!data.checkInterface(this)) {
        ALOGE("callback: bad interface token (code=%u)", code);
        return PERMISSION_DENIED;
    }
    sp<IGoodixFingerprintDaemonCallback> self(this);
    switch (code) {
    case IGoodixFingerprintDaemonCallback::ON_ENROLL_RESULT: {
        uint64_t deviceId = data.readInt64();
        uint32_t fingerId = data.readInt32();
        uint32_t groupId = data.readInt32();
        uint32_t remaining = data.readInt32();
        self->onEnrollResult(deviceId, fingerId, groupId, remaining);
        break;
    }
    case IGoodixFingerprintDaemonCallback::ON_ACQUIRED: {
        uint64_t deviceId = data.readInt64();
        uint32_t info = data.readInt32();
        self->onAcquired(deviceId, info);
        break;
    }
    case IGoodixFingerprintDaemonCallback::ON_AUTHENTICATED: {
        uint64_t deviceId = data.readInt64();
        uint32_t fingerId = data.readInt32();
        uint32_t groupId = data.readInt32();
        uint32_t hatLen = data.readInt32();
        const uint8_t* hat = (const uint8_t*)data.readInplace(hatLen);
        self->onAuthenticated(deviceId, fingerId, groupId, hat, hatLen);
        break;
    }
    case IGoodixFingerprintDaemonCallback::ON_ERROR: {
        uint64_t deviceId = data.readInt64();
        uint32_t error = data.readInt32();
        self->onError(deviceId, error);
        break;
    }
    case IGoodixFingerprintDaemonCallback::ON_REMOVED: {
        uint64_t deviceId = data.readInt64();
        uint32_t fingerId = data.readInt32();
        uint32_t groupId = data.readInt32();
        self->onRemoved(deviceId, fingerId, groupId);
        break;
    }
    case IGoodixFingerprintDaemonCallback::ON_ENUMERATE: {
        uint64_t deviceId = data.readInt64();
        uint32_t n1 = data.readInt32();
        const uint32_t* fids = (const uint32_t*)data.readInplace((size_t)n1 * 4);
        uint32_t n2 = data.readInt32();
        const uint32_t* gids = (const uint32_t*)data.readInplace((size_t)n2 * 4);
        self->onEnumerate(deviceId, fids, gids, n2);
        break;
    }
    case IGoodixFingerprintDaemonCallback::ON_TEST_CMD: {
        uint64_t deviceId = data.readInt64();
        uint32_t cmd = data.readInt32();
        uint32_t len = data.readInt32();
        const uint8_t* buf = (const uint8_t*)data.readInplace(len);
        self->onTestCmd(deviceId, cmd, buf, len);
        break;
    }
    case IGoodixFingerprintDaemonCallback::ON_HBD_DATA: {
        uint64_t deviceId = data.readInt64();
        uint32_t a = data.readInt32();
        uint32_t b = data.readInt32();
        uint32_t n = data.readInt32();
        const uint32_t* vals = (const uint32_t*)data.readInplace((size_t)n * 4);
        self->onHbdData(deviceId, a, b, vals, n);
        break;
    }
    case IGoodixFingerprintDaemonCallback::ON_HBD_KEY: {
        uint64_t deviceId = data.readInt64();
        uint32_t key = data.readInt32();
        self->onHbdKey(deviceId, key);
        break;
    }
    default:
        return BBinder::onTransact(code, data, reply, flags);
    }
    return NO_ERROR;
}

}  // namespace android (Bn definitions end)

namespace android {
namespace hardware {
namespace biometrics {
namespace fingerprint {
namespace V2_1 {
namespace implementation {

/* ---- the local Bn object registered with the daemon. The MIUI
 * GoodixFingerprintDaemonCallbackProxy cannot be used here: it is a
 * remote-proxy style object whose asBinder() returns null, so the daemon
 * stored a NULL callback and never delivered events. This class is a REAL
 * local binder object, so writeStrongBinder() gives the daemon a valid
 * handle that arrives here. */
class GoodixCallback : public BnGoodixFingerprintDaemonCallback {
public:
    status_t onEnrollResult(uint64_t deviceId, uint32_t fingerId,
                            uint32_t groupId, uint32_t remaining) override {
        fingerprint_msg_t msg = {};
        msg.type = FINGERPRINT_TEMPLATE_ENROLLING;
        msg.data.enroll.finger.fid = fingerId;
        msg.data.enroll.finger.gid = groupId;
        msg.data.enroll.samples_remaining = remaining;
        ALOGI("callback: enroll fid=%u gid=%u rem=%u", fingerId, groupId,
              remaining);
        forward_notify(&msg);
        return NO_ERROR;
    }
    status_t onAcquired(uint64_t deviceId, uint32_t info) override {
        fingerprint_msg_t msg = {};
        msg.type = FINGERPRINT_ACQUIRED;
        msg.data.acquired.acquired_info = (fingerprint_acquired_info_t)info;
        ALOGI("callback: acquired info=%u", info);
        forward_notify(&msg);
        return NO_ERROR;
    }
    status_t onAuthenticated(uint64_t deviceId, uint32_t fingerId,
                             uint32_t groupId, const uint8_t* hat,
                             uint32_t hatLen) override {
        fingerprint_msg_t msg = {};
        msg.type = FINGERPRINT_AUTHENTICATED;
        msg.data.authenticated.finger.fid = fingerId;
        msg.data.authenticated.finger.gid = groupId;
        ALOGI("callback: authenticated fid=%u gid=%u hatLen=%u", fingerId,
              groupId, hatLen);
        forward_notify(&msg);
        return NO_ERROR;
    }
    status_t onError(uint64_t deviceId, uint32_t error) override {
        fingerprint_msg_t msg = {};
        msg.type = FINGERPRINT_ERROR;
        msg.data.error = (fingerprint_error_t)error;
        ALOGI("callback: error=%u", error);
        forward_notify(&msg);
        return NO_ERROR;
    }
    status_t onRemoved(uint64_t deviceId, uint32_t fingerId,
                       uint32_t groupId) override {
        /* blob Proxy leaves remaining_templates unset; use 0 so the
         * framework's RemovalClient finishes after this event */
        fingerprint_msg_t msg = {};
        msg.type = FINGERPRINT_TEMPLATE_REMOVED;
        msg.data.removed.finger.fid = fingerId;
        msg.data.removed.finger.gid = groupId;
        msg.data.removed.remaining_templates = 0;
        ALOGI("callback: removed fid=%u gid=%u", fingerId, groupId);
        forward_notify(&msg);
        return NO_ERROR;
    }
    status_t onEnumerate(uint64_t deviceId, const uint32_t* fingerIds,
                         const uint32_t* groupIds, uint32_t count) override {
        /* forward one event per entry; the framework finishes the
         * enumerate client when it sees fid=0/gid=0 */
        for (uint32_t i = 0; i < count; i++) {
            fingerprint_msg_t msg = {};
            msg.type = FINGERPRINT_TEMPLATE_ENUMERATING;
            msg.data.enumerated.finger.fid = fingerIds ? fingerIds[i] : 0;
            msg.data.enumerated.finger.gid = groupIds ? groupIds[i] : 0;
            msg.data.enumerated.remaining_templates = count - i;
            ALOGI("callback: enum[%u] fid=%u gid=%u", i,
                  msg.data.enumerated.finger.fid,
                  msg.data.enumerated.finger.gid);
            forward_notify(&msg);
        }
        if (count == 0) {
            fingerprint_msg_t msg = {};
            msg.type = FINGERPRINT_TEMPLATE_ENUMERATING;
            forward_notify(&msg);
        }
        return NO_ERROR;
    }
    status_t onTestCmd(uint64_t deviceId, uint32_t cmd, const uint8_t* data,
                       uint32_t dataLen) override {
        ALOGI("callback: testCmd cmd=%u len=%u", cmd, dataLen);
        return NO_ERROR;
    }
    status_t onHbdData(uint64_t deviceId, uint32_t a, uint32_t b,
                       const uint32_t* values, uint32_t count) override {
        ALOGI("callback: hbdData a=%u b=%u n=%u", a, b, count);
        return NO_ERROR;
    }
    status_t onHbdKey(uint64_t deviceId, uint32_t key) override {
        ALOGI("callback: hbdKey=%u", key);
        return NO_ERROR;
    }
};

/* keep the callback alive for the process lifetime; the daemon holds a
 * binder handle to it and may transact at any time */
static sp<IGoodixFingerprintDaemonCallback> g_local_callback;

Return<uint64_t> GoodixFingerprint::setNotify(
        const sp<IBiometricsFingerprintClientCallback>& cb) {
    std::lock_guard<std::mutex> l(mLock);
    mCallback = cb;
    g_callback = cb;
    mDeviceId = 0x0100;  /* arbitrary non-zero device id */
    g_device_id = mDeviceId;
    ALOGI("setNotify: deviceId=%llu", (unsigned long long)mDeviceId);

    /* Register our forward callback with the gf lib's device so the proxy's
     * callbacks reach the HAL 2.1 framework callback. Set this BEFORE init
     * so the notify is ready when the receiver starts. */
    if (g_fp_device) {
        fingerprint_device_t* dev = (fingerprint_device_t*)g_fp_device;
        if (dev->set_notify) {
            int ret = dev->set_notify(dev, forward_notify);
            ALOGI("setNotify: gf set_notify ret=%d", ret);
        }
    }

    /* Register our REAL local Bn callback with the daemon via init(). The
     * daemon then holds a binder handle to it and transacts events
     * (codes 1..9) which arrive at BnGoodixFingerprintDaemonCallback::
     * onTransact -> GoodixCallback -> forward_notify -> framework. */
    if (!mReceiverStarted && g_service && p_init) {
        sp<GoodixCallback> cb = new GoodixCallback();
        sp<IGoodixFingerprintDaemonCallback> iface = cb;
        int ret = p_init(g_service, &iface);
        mReceiverStarted = true;
        ALOGI("setNotify: GoodixCallback registered, init ret=%d", ret);
        /* keep a process-lifetime reference so the binder node stays valid */
        g_local_callback = iface;
        /* the daemon transacts on /dev/binder; a libbinder looper thread is
         * required to receive the calls (main thread serves /dev/hwbinder) */
        android::ProcessState::self()->startThreadPool();
    }
    return mDeviceId;
}

Return<uint64_t> GoodixFingerprint::preEnroll() {
    if (!g_service) return 0;
    uint64_t challenge = p_preenroll(g_service);
    ALOGI("preEnroll: challenge=%llu", (unsigned long long)challenge);
    return challenge;
}

Return<RequestStatus> GoodixFingerprint::enroll(
        const hidl_array<uint8_t, 69>& hat, uint32_t gid, uint32_t timeoutSec) {
    if (!g_service) return RequestStatus::SYS_EINVAL;
    int ret = p_enroll(g_service, hat.data(), 69, gid, timeoutSec);
    ALOGI("enroll: gid=%u timeout=%u ret=%d", gid, timeoutSec, ret);
    return RequestStatus::SYS_OK;
}

Return<RequestStatus> GoodixFingerprint::postEnroll() {
    if (!g_service) return RequestStatus::SYS_EINVAL;
    int ret = p_postenroll(g_service);
    ALOGI("postEnroll: ret=%d", ret);
    return RequestStatus::SYS_OK;
}

Return<uint64_t> GoodixFingerprint::getAuthenticatorId() {
    if (!g_service) return 0;
    uint64_t id = p_getauthid(g_service);
    ALOGI("getAuthenticatorId: %llu", (unsigned long long)id);
    return id;
}

Return<RequestStatus> GoodixFingerprint::cancel() {
    if (!g_service) return RequestStatus::SYS_EINVAL;
    int ret = p_stopenroll(g_service);
    ALOGI("cancel: ret=%d", ret);
    return RequestStatus::SYS_OK;
}

Return<RequestStatus> GoodixFingerprint::enumerate() {
    if (!g_service) return RequestStatus::SYS_EINVAL;
    int ret = p_enumerate(g_service);
    ALOGI("enumerate: ret=%d", ret);
    return RequestStatus::SYS_OK;
}

Return<RequestStatus> GoodixFingerprint::remove(uint32_t gid, uint32_t fid) {
    if (!g_service) return RequestStatus::SYS_EINVAL;
    int ret = p_remove(g_service, gid, fid);
    ALOGI("remove: gid=%u fid=%u ret=%d", gid, fid, ret);
    return RequestStatus::SYS_OK;
}

Return<RequestStatus> GoodixFingerprint::setActiveGroup(
        uint32_t gid, const hidl_string& storePath) {
    if (!g_service) return RequestStatus::SYS_EINVAL;
    int ret = p_setactivegroup(g_service, gid, storePath.c_str(), storePath.size());
    ALOGI("setActiveGroup: gid=%u path=%s ret=%d", gid, storePath.c_str(), ret);
    return RequestStatus::SYS_OK;
}

Return<RequestStatus> GoodixFingerprint::authenticate(
        uint64_t operationId, uint32_t gid) {
    if (!g_service) return RequestStatus::SYS_EINVAL;
    int ret = p_authenticate(g_service, operationId, gid);
    ALOGI("authenticate: opId=%llu gid=%u ret=%d",
          (unsigned long long)operationId, gid, ret);
    return RequestStatus::SYS_OK;
}

}  // namespace implementation
}  // namespace V2_1
}  // namespace fingerprint
}  // namespace biometrics
}  // namespace hardware
}  // namespace android
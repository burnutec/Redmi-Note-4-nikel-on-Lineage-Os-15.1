/*
 * nikel: minimal declarations for the MIUI Goodix binder client.
 * Extracted from libgoodixfingerprintd_binder.so (readelf symbols).
 * The real headers are not shipped; these match the mangled names.
 */
#ifndef NIKEL_GOODIX_BINDER_H
#define NIKEL_GOODIX_BINDER_H

#include <cstdint>
#include <memory>

namespace android {

struct IBinder;
struct IGoodixFingerprintDaemon;
struct IGoodixFingerprintDaemonCallback;

template<typename T> class sp;

/* GoodixFingerprintDaemonCallbackProxy - created via its ctor from the
 * binder lib. Holds a device pointer set by setDevice(). */
struct GoodixFingerprintDaemonCallbackProxy {
    void* vtable;
    void* mRefs;
    void* mDevice;
};

/* BpGoodixFingerprintDaemon - client proxy to the daemon.
 * Created by interface_cast / getService; we only need the vtable methods. */
struct BpGoodixFingerprintDaemon {
    void* vtable;
    void* mRefs;
    void* mRemote;
};

}  // namespace android

#endif  // NIKEL_GOODIX_BINDER_H
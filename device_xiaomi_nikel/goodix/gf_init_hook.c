/* nikel: LD_PRELOAD hook - start the daemon event receiver.
 *
 * The MIUI gf lib never calls BpGoodixFingerprintDaemon::init() (in MIUI
 * 7.1 fingerprintd did it, HAL 2.0). On 8.1 fingerprintd is AOSP and
 * never calls it, so the daemon event receiver never starts and enroll
 * results never reach the framework (BUGFIXES.md 12).
 *
 * Fix: the wrapper calls nikel_start_receiver() from wrap_set_notify -
 * the moment the device is fully ready. We create a REAL
 * GoodixFingerprintDaemonCallbackProxy (exported ctor in the binder lib -
 * a proper RefBase), setDevice() it, and init() the daemon with it.
 *
 * Build: aarch64 .so, LD_PRELOAD via setenv in the fps_hal .rc.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>
#include <stdarg.h>

typedef void (*proxy_ctor_fn)(void *self);
typedef void (*setdevice_fn)(void *self, void *dev);
typedef void (*init_fn)(void *daemon, void *callback);

static void logmsg(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    FILE *f = fopen("/data/fpc/nikel_hook.log", "a");
    if (f) { fprintf(f, "%s\n", buf); fclose(f); }
}

/* Called by the wrapper from wrap_set_notify - device fully ready here. */
void nikel_start_receiver(void) {
    static int done = 0;
    if (done) return;
    done = 1;

    void *gf = dlopen("/vendor/lib64/hw/gf_fingerprint.default.so",
                      RTLD_NOW | RTLD_NOLOAD);
    void *blib = dlopen("/vendor/lib64/libgoodixfingerprintd_binder.so",
                        RTLD_NOW | RTLD_GLOBAL);
    void *g_service = NULL, *g_device = NULL;
    proxy_ctor_fn proxy_ctor = NULL;
    setdevice_fn setdevice = NULL;
    init_fn init = NULL;

    if (gf) {
        g_service = dlsym(gf, "g_service");
        g_device = dlsym(gf, "g_device");
        setdevice = (setdevice_fn)dlsym(gf,
            "_ZN7android36GoodixFingerprintDaemonCallbackProxy9setDeviceEP21gf_fingerprint_device");
    }
    if (blib) {
        proxy_ctor = (proxy_ctor_fn)dlsym(blib,
            "_ZN7android36GoodixFingerprintDaemonCallbackProxyC1Ev");
        init = (init_fn)dlsym(blib,
            "_ZN7android25BpGoodixFingerprintDaemon4initERKNS_2spINS_32IGoodixFingerprintDaemonCallbackEEE");
    }

    logmsg("start_receiver: g_service=%p g_device=%p proxy_ctor=%p setdevice=%p init=%p",
           g_service, g_device, (void *)proxy_ctor, (void *)setdevice, (void *)init);

    if (!g_service || !g_device || !proxy_ctor || !setdevice || !init) {
        logmsg("start_receiver: missing pieces, aborting");
        return;
    }

    /* Create a real proxy (proper RefBase) on the heap. */
    void *proxy = calloc(1, 256);
    proxy_ctor(proxy);
    logmsg("proxy created: %p", proxy);
    setdevice(proxy, g_device);
    logmsg("setDevice done");
    /* init() takes const sp<IGoodixFingerprintDaemonCallback>& - an sp is
     * { T* ptr; RefBase* refs; }. Build it manually: mRefs lives at
     * offset 0x10 in RefBase. */
    struct { void *ptr; void *refs; } sp = { proxy, (char *)proxy + 0x10 };
    init(g_service, &sp);
    logmsg("init done - receiver should be running");
}

__attribute__((constructor)) static void init(void) {
    logmsg("hook loaded (pid %d)", getpid());
}
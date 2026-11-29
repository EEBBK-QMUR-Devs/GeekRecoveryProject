// Minimal P0 recovery debug payload. Replaces TWRP's /system/bin/recovery
// while keeping TWRP init/adbd/ueventd; enables adb and logs to /tmp/grp.log.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#if __has_include(<sys/system_properties.h>)
#include <sys/system_properties.h>
#define HAVE_ANDROID_PROP 1
#else
#define HAVE_ANDROID_PROP 0
#endif

static int logfd = -1;

static void logmsg(const char* msg) {
    if (logfd < 0) logfd = open("/tmp/grp.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (logfd < 0) return;
    dprintf(logfd, "[grp-recovery] %s\n", msg);
    fsync(logfd);
}

static void on_signal(int sig) {
    logmsg("signal received, exiting");
    _exit(0);
}

int main(void) {
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    logmsg("start");

#if HAVE_ANDROID_PROP
    int rc = __system_property_set("sys.usb.config", "adb");
    logmsg(rc == 0 ? "set sys.usb.config=adb" : "set sys.usb.config failed");
    __system_property_set("sys.usb.state", "adb");
#else
    logmsg("no property API");
#endif

    // Keep the service alive; init will restart if it exits.
    for (;;) {
        sleep(5);
        logmsg("alive");
    }
    return 0;
}

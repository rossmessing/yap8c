// The core as tools/netplay.py uses it, on a Mac: it logs a digest of each tick, and wakes RetroArch's main loop, which without a
// window nothing else does.
#define retro_run real_run
#include "../src/libretro/libretro.cpp"
#undef retro_run
#import <Foundation/Foundation.h>
#include <pthread.h>
#include <unistd.h>

extern "C" RETRO_API void retro_run(void)
{
    real_run();
    const Core &c = s_machine->core();
    uint32_t h = 2166136261u, b = 0;
    for (size_t i = 0; i < sizeof c.ram; ++i) h = (h ^ c.ram[i]) * 16777619u;
    for (int16_t x : c.heard) h = (h ^ uint32_t(x)) * 16777619u;
    for (int p = 0; p < 2; ++p) b |= uint32_t(c.input[p]) << 8 * p;
    char line[64];
    std::snprintf(line, sizeof line, "u %u %08x %u", unsigned(c.ticks), unsigned(h), unsigned(b));
    say(RETRO_LOG_INFO, line);
}

static volatile bool going = true;
static pthread_t waker;
static void *wake(void *x) { while (going) { usleep(2000); CFRunLoopWakeUp(CFRunLoopGetMain()); } return x; }
__attribute__((constructor)) static void begin()
{
    [[[NSProcessInfo processInfo] beginActivityWithOptions:NSActivityUserInitiated | NSActivityLatencyCritical reason:@"test"] retain];
    pthread_create(&waker, nullptr, wake, nullptr);
}
__attribute__((destructor)) static void end() { going = false; pthread_join(waker, nullptr); }

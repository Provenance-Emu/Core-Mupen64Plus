// Smoke test for the prebuilt Mupen64Plus core: boots a tiny generated ROM with the
// core's dummy plugins, checks that the CPU runs and vertical interrupts arrive at the
// expected rate, then saves a state, replays from it and checks the replay is exact.
//
// The ROM's IPL3 (run from SP DMEM after the HLE PIF boot) sets VI_V_INTR and VI_V_SYNC
// so vertical interrupts start, then loops forever incrementing a word at RDRAM 0x00100000.
//
// Provenance supplies SDL (Cores/Mupen64Plus/Sources/Compatibility/SDL) and the
// frontend hooks (new_vi, event_*, VidExt_*, screenshots); this file stands in for both.

#define M64P_CORE_PROTOTYPES 1
#include <mupen64plus/api/m64p_types.h>
#include <mupen64plus/api/m64p_frontend.h>
#include <mupen64plus/api/m64p_config.h>
#include <mupen64plus/api/m64p_debugger.h>
#include <mupen64plus/main/version.h>

#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define FAIL(...) do { fprintf(stderr, "FAIL: " __VA_ARGS__); fputc('\n', stderr); exit(1); } while (0)

// MARK: - SDL, as Provenance's SDLStubs.m provides it

typedef uint32_t Uint32;
typedef struct { pthread_mutex_t m; } SDL_mutex;
typedef struct { pthread_cond_t c; } SDL_cond;
typedef struct { pthread_t t; int (*fn)(void *); void *data; int status; } SDL_Thread;

SDL_mutex *SDL_CreateMutex(void) { SDL_mutex *m = calloc(1, sizeof *m); pthread_mutex_init(&m->m, NULL); return m; }
int SDL_LockMutex(SDL_mutex *m) { return pthread_mutex_lock(&m->m); }
int SDL_UnlockMutex(SDL_mutex *m) { return pthread_mutex_unlock(&m->m); }
void SDL_DestroyMutex(SDL_mutex *m) { if (m) { pthread_mutex_destroy(&m->m); free(m); } }
SDL_cond *SDL_CreateCond(void) { SDL_cond *c = calloc(1, sizeof *c); pthread_cond_init(&c->c, NULL); return c; }
int SDL_CondWait(SDL_cond *c, SDL_mutex *m) { return pthread_cond_wait(&c->c, &m->m); }
int SDL_CondSignal(SDL_cond *c) { return pthread_cond_signal(&c->c); }
void SDL_DestroyCond(SDL_cond *c) { if (c) { pthread_cond_destroy(&c->c); free(c); } }
static void *thread_main(void *p) { SDL_Thread *t = p; t->status = t->fn(t->data); return NULL; }
SDL_Thread *SDL_CreateThread(int (*fn)(void *), const char *name, void *data)
{
    (void)name;
    SDL_Thread *t = calloc(1, sizeof *t);
    t->fn = fn; t->data = data;
    if (pthread_create(&t->t, NULL, thread_main, t)) { free(t); return NULL; }
    return t;
}
void SDL_WaitThread(SDL_Thread *t, int *status)
{
    if (!t) return;
    pthread_join(t->t, NULL);
    if (status) *status = t->status;
    free(t);
}
Uint32 SDL_GetTicks(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (Uint32)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}
void SDL_Delay(Uint32 ms) { usleep(ms * 1000); }
Uint32 SDL_WasInit(Uint32 flags) { (void)flags; return 0; }
void SDL_Quit(void) {}

// MARK: - Frontend hooks, as PVMupenBridge provides them

m64p_error OverrideVideoFunctions(m64p_video_extension_functions *f) { (void)f; return M64ERR_SUCCESS; }
int VidExt_InFullscreenMode(void) { return 0; }
int VidExt_VideoRunning(void) { return 0; }
void ScreenshotRomOpen(void) {}
void TakeScreenshot(int frame) { (void)frame; }
int event_set_core_defaults(void) { return 1; }
void event_initialize(void) {}
void event_sdl_keydown(int keysym, int keymod) { (void)keysym; (void)keymod; }
void event_sdl_keyup(int keysym, int keymod) { (void)keysym; (void)keymod; }
int event_gameshark_active(void) { return 0; }
void event_set_gameshark(int active) { (void)active; }

// MARK: - The run, driven from new_vi()

enum { RUN = 60, SAVE_AT = 30, RECORD = 10, LOAD_AT = RUN + 20, COUNTER = 0x100000 };

static char state_path[256];
static unsigned vi_count;
static uint32_t counters[RUN + RECORD + 40];
static uint32_t recorded[RECORD], replayed[RECORD];
static unsigned saved_at, loaded_at, replay_count;
static int phase; // 0 run, 1 save requested, 2 recording after save, 3 load requested, 4 replaying

static uint32_t counter(void)
{
    const uint32_t *dram = DebugMemGetPointer(M64P_DBG_PTR_RDRAM);
    return dram ? dram[COUNTER / 4] : 0;
}

void new_vi(void)
{
    uint32_t now = counter();
    if (vi_count < sizeof counters / sizeof counters[0]) counters[vi_count] = now;
    vi_count++;

    switch (phase) {
    case 0:
        if (vi_count == SAVE_AT) {
            if (CoreDoCommand(M64CMD_STATE_SAVE, 1, state_path) != M64ERR_SUCCESS) FAIL("state save request");
            phase = 1;
        }
        break;
    case 1: // the save runs at this VI's interrupt, after new_vi
        saved_at = vi_count;
        phase = 2;
        break;
    case 2:
        recorded[vi_count - saved_at - 1] = now;
        if (vi_count - saved_at == RECORD) phase = 5;
        break;
    case 5:
        if (vi_count >= LOAD_AT) {
            if (CoreDoCommand(M64CMD_STATE_LOAD, 0, state_path) != M64ERR_SUCCESS) FAIL("state load request");
            phase = 3;
        }
        break;
    case 3:
        loaded_at = vi_count;
        phase = 4;
        break;
    case 4:
        replayed[replay_count++] = now;
        if (replay_count == RECORD) {
            phase = 6;
            CoreDoCommand(M64CMD_STOP, 0, NULL);
        }
        break;
    }
    if (vi_count > LOAD_AT + 200) { CoreDoCommand(M64CMD_STOP, 0, NULL); }
}

static void debug_message(void *context, int level, const char *message)
{
    (void)context;
    if (level <= M64MSG_WARNING) fprintf(stderr, "core[%d]: %s\n", level, message);
}

static void put32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = (uint8_t)v; }

static void watchdog(int sig)
{
    (void)sig;
    static const char msg[] = "smoke: FAIL: no progress within 120 s (VIs stopped?)\n";
    write(2, msg, sizeof msg - 1);
    _exit(1);
}

int main(void)
{
    // The run's own stop depends on VIs arriving, so bound it by wall-clock time too.
    signal(SIGALRM, watchdog);
    alarm(120);
    char dir[] = "/tmp/m64p-smoke-XXXXXX";
    if (!mkdtemp(dir)) FAIL("mkdtemp");
    snprintf(state_path, sizeof state_path, "%s/smoke.st", dir);

    if (CoreStartup(FRONTEND_API_VERSION, dir, dir, NULL, debug_message, NULL, NULL) != M64ERR_SUCCESS)
        FAIL("CoreStartup");
    m64p_handle core;
    if (ConfigOpenSection("Core", &core) != M64ERR_SUCCESS) FAIL("ConfigOpenSection");
    int cached_interpreter = 1, off = 0;
    ConfigSetParameter(core, "R4300Emulator", M64TYPE_INT, &cached_interpreter);
    ConfigSetParameter(core, "OnScreenDisplay", M64TYPE_BOOL, &off);

    size_t size = 0x100000;
    uint8_t *rom = calloc(1, size);
    put32(rom + 0x00, 0x80371240); // big-endian (.z64) magic
    put32(rom + 0x04, 0x0000000F); // clock rate
    put32(rom + 0x08, 0x80000400); // entry point (unused: IPL3 never jumps there)
    memcpy(rom + 0x20, "PROVENANCE SMOKE    ", 20);
    rom[0x3B] = 'N'; rom[0x3E] = 'E';
    static const uint32_t ipl3[] = {
        0x3C0AA440, // lui   t2, 0xA440        VI registers
        0x340C0002, // ori   t4, zero, 2
        0xAD4C000C, // sw    t4, 0x0C(t2)      VI_V_INTR below V_SYNC (the HLE PIF boot leaves 0x3FF)
        0x340B020D, // ori   t3, zero, 525     NTSC lines
        0xAD4B0018, // sw    t3, 0x18(t2)      VI_V_SYNC: starts vertical interrupts
        0x3C08A010, // lui   t0, 0xA010        RDRAM 0x00100000, uncached
        0x8D090000, // loop: lw t1, 0(t0)
        0x25290001, //       addiu t1, t1, 1
        0xAD090000, //       sw t1, 0(t0)
        0x09000016, //       j loop (0xA4000058)
        0x00000000, //       nop
    };
    for (size_t i = 0; i < sizeof ipl3 / sizeof ipl3[0]; i++) put32(rom + 0x40 + 4 * i, ipl3[i]);

    if (CoreDoCommand(M64CMD_ROM_OPEN, (int)size, rom) != M64ERR_SUCCESS) FAIL("ROM_OPEN");
    // A NULL library attaches the core's built-in dummy plugin (in this order, as Provenance does).
    static const m64p_plugin_type plugins[] = { M64PLUGIN_GFX, M64PLUGIN_AUDIO, M64PLUGIN_INPUT, M64PLUGIN_RSP };
    for (size_t i = 0; i < sizeof plugins / sizeof plugins[0]; i++)
        if (CoreAttachPlugin(plugins[i], NULL) != M64ERR_SUCCESS) FAIL("attach dummy plugin %d", plugins[i]);
    if (CoreDoCommand(M64CMD_EXECUTE, 0, NULL) != M64ERR_SUCCESS) FAIL("EXECUTE");
    for (size_t i = 0; i < sizeof plugins / sizeof plugins[0]; i++) CoreDetachPlugin(plugins[i]);
    CoreDoCommand(M64CMD_ROM_CLOSE, 0, NULL);
    CoreShutdown();

    if (phase != 6) FAIL("run stopped in phase %d after %u VIs", phase, vi_count);
    // The CPU runs: the counter moves on every VI.
    for (unsigned i = 1; i < RUN; i++)
        if (counters[i] <= counters[i - 1]) FAIL("counter stalled at VI %u (%u -> %u)", i, counters[i - 1], counters[i]);
    // Roughly constant work per VI: NTSC is 93.75 MHz / 2 / 60 = 781,250 cycles a frame,
    // and the 4-instruction loop advances a few times per hundred cycles.
    uint32_t first = counters[11] - counters[10];
    for (unsigned i = 11; i < RUN; i++) {
        uint32_t step = counters[i] - counters[i - 1];
        if (step < first - first / 50 || step > first + first / 50)
            FAIL("VI %u advanced %u, VI 11 advanced %u", i, step, first);
    }
    if (first < 10000) FAIL("only %u loop iterations per VI", first);
    // Loading the state replays exactly what followed the save.
    for (unsigned i = 0; i < RECORD; i++)
        if (recorded[i] != replayed[i])
            FAIL("replay frame %u: %u after load, %u after save", i, replayed[i], recorded[i]);
    if (recorded[0] == replayed[RECORD - 1]) FAIL("replay did not advance");

    remove(state_path);
    rmdir(dir);
    printf("ok: %u VIs, %u loop iterations per VI, %u replayed frames matched (saved at VI %u, loaded at VI %u)\n",
           vi_count, first, RECORD, saved_at, loaded_at);
    return 0;
}

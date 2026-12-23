#include "platform.h"

#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <orbis/Pad.h>
#include <orbis/SystemService.h>
#include <orbis/UserService.h>
#include <orbis/libkernel.h>
#include <string.h>
#include <sys/ioctl.h>

#include "input.h"

extern "C" {
// Exportadas por libkernel, sin declarar en las cabeceras de OpenOrbis.
int32_t sceKernelGetCpuTemperature(uint64_t *celsius);
int *__error(void);
long goldhenSyscall(long number, long cmd, void *data);
}

// Llamada indirecta (rax = 0), igual que GoldHEN_Plugins_SDK (licencia MIT).
// Devuelve el resultado, o -errno si falla.
__asm__(".text\n"
        ".globl goldhenSyscall\n"
        "goldhenSyscall:\n"
        "  xorl %eax, %eax\n"
        "  movq %rcx, %r10\n"
        "  syscall\n"
        "  jae 1f\n"
        "  negq %rax\n"
        "1: retq\n");

namespace platform {
namespace {

constexpr long kGoldhenSyscall = 500;
constexpr long kCmdJailbreak = 2, kCmdUnjailbreak = 3;

// Misma disposicion que struct jailbreak_backup del SDK de GoldHEN.
struct JailbreakBackup {
    uint32_t uid, ruid, rgid, groups;
    uint64_t paid, caps[2];
    void *prison, *cdir, *jdir, *rdir;
};
JailbreakBackup g_backup;
bool g_privileged = false;

SDL_Window *g_window = nullptr;
SDL_Surface *g_surface = nullptr;
int g_pad = -1;

int devOpen(const char *path) { return sceKernelOpen(path, 0, 0); }
void devClose(int fd) { sceKernelClose(fd); }
int devIoctl(int fd, unsigned long req, void *arg) { return ioctl(fd, req, arg); }
int devError() { return *__error(); }
int cpuTemperature(int *celsius) {
    uint64_t t = 0; // 8 bytes a cero: valido aunque la funcion escriba solo 4
    const int rc = sceKernelGetCpuTemperature(&t);
    *celsius = static_cast<int>(t);
    return rc;
}

} // namespace

bool initVideo() {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
        return false;
    g_window = SDL_CreateWindow("PS4 Suite", SDL_WINDOWPOS_UNDEFINED,
                                SDL_WINDOWPOS_UNDEFINED, Canvas::kWidth, Canvas::kHeight, 0);
    g_surface = g_window ? SDL_GetWindowSurface(g_window) : nullptr;
    return g_surface && g_surface->w >= Canvas::kWidth && g_surface->h >= Canvas::kHeight &&
           g_surface->format->BytesPerPixel == 4;
}

// La superficie de SDL esta en RAM y se conserva entre cuadros; al presentar
// se copia a la memoria de video.
Canvas canvas() { return Canvas(static_cast<uint32_t *>(g_surface->pixels), g_surface->pitch / 4); }

void present() { SDL_UpdateWindowSurface(g_window); }

bool initPad() {
    OrbisUserServiceInitializeParams p;
    p.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&p);
    int32_t user = 0;
    if (sceUserServiceGetInitialUser(&user) < 0 || scePadInit() != 0)
        return false;
    g_pad = scePadOpen(user, ORBIS_PAD_PORT_TYPE_STANDARD, 0, nullptr);
    return g_pad >= 0;
}

uint32_t heldButtons() {
    static const struct { uint32_t pad, action; } kMap[] = {
        {ORBIS_PAD_BUTTON_UP, input::Up},             {ORBIS_PAD_BUTTON_DOWN, input::Down},
        {ORBIS_PAD_BUTTON_LEFT, input::Left},         {ORBIS_PAD_BUTTON_RIGHT, input::Right},
        {ORBIS_PAD_BUTTON_L1, input::L1},             {ORBIS_PAD_BUTTON_R1, input::R1},
        {ORBIS_PAD_BUTTON_L2, input::L2},             {ORBIS_PAD_BUTTON_R2, input::R2},
        {ORBIS_PAD_BUTTON_CROSS, input::Cross},       {ORBIS_PAD_BUTTON_CIRCLE, input::Circle},
        {ORBIS_PAD_BUTTON_SQUARE, input::Square},     {ORBIS_PAD_BUTTON_TRIANGLE, input::Triangle},
        {ORBIS_PAD_BUTTON_OPTIONS, input::Options},   {ORBIS_PAD_BUTTON_L3, input::L3},
    };
    OrbisPadData d;
    memset(&d, 0, sizeof d);
    if (g_pad < 0 || scePadReadState(g_pad, &d) < 0 || !d.connected)
        return 0;
    uint32_t held = 0;
    for (const auto &m : kMap)
        if (d.buttons & m.pad)
            held |= m.action;
    return held;
}

int requestPrivileges() {
    const long rc = goldhenSyscall(kGoldhenSyscall, kCmdJailbreak, &g_backup);
    g_privileged = rc == 0;
    return static_cast<int>(rc);
}

void sleepFrame() { sceKernelUsleep(16000); }

void exitApp() {
    if (g_privileged)
        goldhenSyscall(kGoldhenSyscall, kCmdUnjailbreak, &g_backup);
    sceSystemServiceLoadExec("exit", nullptr);
    for (;;)
        sceKernelUsleep(100000);
}

const fan::Backend &fanBackend() {
    static const fan::Backend b = {devOpen, devIoctl, devClose, devError, cpuTemperature};
    return b;
}

} // namespace platform

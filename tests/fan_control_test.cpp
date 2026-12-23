// Pruebas de PC con un controlador simulado:  make test
#include "fan_control.h"
#include <stdio.h>
#include <string.h>

using namespace fan;
static uint8_t dev[kTableSize];
static int writes, openRc, setStatus, cpuRc, failures;
static bool ignoreWrites;

static int fOpen(const char *) { return openRc; }
static void fClose(int) {}
static int fErr() { return 5; }
static int fCpu(int *t) { *t = 61; return cpuRc; }
static int fIoctl(int, unsigned long req, void *arg) {
    uint8_t *b = static_cast<uint8_t *>(arg);
    if (req == kIoctlGetTable) { memcpy(b, dev, kTableSize); return 0; }
    if (req == kIoctlSetTable) {
        writes++;
        if (setStatus) { b[0] = setStatus; return 0; }
        if (!ignoreWrites) memcpy(dev, b, kTableSize);
        return 0;
    }
    if (req == kIoctlGetTemp) { b[16] = 0x80; b[17] = 58; return 0; }
    return -1;
}
static const Backend be = {fOpen, fIoctl, fClose, fErr, fCpu};
static void reset(int target = 79) {
    for (size_t i = 0; i < kTableSize; i++) dev[i] = 0x10 + i;
    dev[0] = dev[1] = dev[2] = 0; dev[kTargetOffset] = target;
    writes = setStatus = cpuRc = 0; ignoreWrites = false; openRc = 3;
}
#define CHECK(c) do { if (!(c)) { failures++; printf("FALLO linea %d: %s\n", __LINE__, #c); } } while (0)

int main() {
    { reset(); Controller c(be); CHECK(c.open() == Result::Ok);
      CHECK(writes == 0); CHECK(c.initial().target() == 79);
      uint8_t before[kTableSize]; memcpy(before, dev, kTableSize);
      CHECK(c.setTarget(68) == Result::Ok); CHECK(dev[5] == 68);
      for (size_t i = 0; i < kTableSize; i++) if (i != 5) CHECK(dev[i] == before[i]);
      CHECK(c.restoreInitial() == Result::Ok); CHECK(!memcmp(before, dev, kTableSize)); }
    { reset(); Controller c(be); c.open();
      for (int t = -300; t <= 400; t++) {
          writes = 0; bool ok = t >= 60 && t <= 79;
          CHECK((c.setTarget(t) == Result::Ok) == ok); CHECK(writes == (ok ? 1 : 0)); } }
    { reset(0); Controller c(be); CHECK(c.open() == Result::ImplausibleTable);
      CHECK(c.setTarget(68) == Result::ImplausibleTable);
      CHECK(c.restoreInitial() == Result::ImplausibleTable); CHECK(writes == 0); }
    { reset(); openRc = -2; Controller c(be); CHECK(c.open() == Result::NotOpen);
      CHECK(c.lastError() == -2); CHECK(c.setTarget(68) == Result::NotOpen);
      openRc = 3; CHECK(c.open() == Result::Ok); }
    { reset(); Controller c(be); c.open(); setStatus = 7;
      CHECK(c.setTarget(68) == Result::WriteFailed); CHECK(c.lastError() == 7); }
    { reset(); Controller c(be); c.open(); ignoreWrites = true;
      CHECK(c.setTarget(68) == Result::VerifyFailed); }
    { reset(); Controller c(be); int t = 0; CHECK(c.readTemperature(&t) && t == 61);
      cpuRc = -1; CHECK(!c.readTemperature(&t)); c.open();
      CHECK(c.readTemperature(&t) && t == 58); }
    printf(failures ? "%d fallos\n" : "Todas las pruebas pasaron\n", failures);
    return failures != 0;
}

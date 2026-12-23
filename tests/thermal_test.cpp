#include "thermal_state.h"
#include <stdio.h>
#include <string.h>
using namespace thermal;
static uint8_t dev[fan::kTableSize];
static int writes, openRc = 3, failures;
static int fOpen(const char *) { return openRc; }
static void fClose(int) {}
static int fErr() { return 5; }
static int fCpu(int *t) { *t = 61; return 0; }
static int fIoctl(int, unsigned long r, void *a) {
    if (r == fan::kIoctlGetTable) memcpy(a, dev, sizeof dev);
    if (r == fan::kIoctlSetTable) { memcpy(dev, a, sizeof dev); writes++; }
    return 0;
}
static const fan::Backend be = {fOpen, fIoctl, fClose, fErr, fCpu};
#define CHECK(c) do { if (!(c)) { failures++; printf("FALLO linea %d: %s\n", __LINE__, #c); } } while (0)
int main() {
    for (const Profile &p : kProfiles) CHECK(p.target >= fan::kMinTarget && p.target <= fan::kMaxTarget);
    dev[5] = 79;
    { State s; fan::Controller fc(be); start(s, fc);
      CHECK(s.device == fan::Result::Ok && s.applied == 79 && s.selected == 79 && s.temperature == 61);
      const int up[] = {65, 70, 75, 79};
      for (int t : up) { handle(s, fc, input::R2); CHECK(s.selected == t); }
      const int down[] = {75, 70, 65, 79};
      for (int t : down) { handle(s, fc, input::L2); CHECK(s.selected == t); }
      handle(s, fc, input::Up); CHECK(s.selected == 79);
      for (int i = 0; i < 50; i++) handle(s, fc, input::Down);
      CHECK(s.selected == 60); CHECK(writes == 0 && dev[5] == 79); // elegir no aplica
      handle(s, fc, input::Up); handle(s, fc, input::Cross);
      CHECK(dev[5] == 61 && s.applied == 61 && writes == 1); CHECK(profileFor(61) == -1);
      handle(s, fc, input::R2); CHECK(s.selected == 65);
      handle(s, fc, input::Triangle); CHECK(dev[5] == 79 && s.selected == 79 && s.applied == 79); }
    { dev[5] = 50; State s; fan::Controller fc(be); start(s, fc); // ajuste previo de otra app
      CHECK(s.applied == 50 && s.selected == 60); }
    { writes = 0; openRc = -2; State s; fan::Controller fc(be); start(s, fc);
      handle(s, fc, input::Cross); handle(s, fc, input::Triangle);
      CHECK(writes == 0 && s.messageKind == MessageKind::Bad); }
    { input::Input in; CHECK(in.update(input::Cross) == 0); in.update(0); CHECK(in.update(input::Cross) == input::Cross);
      int n = 0; for (int i = 0; i < 200; i++) n += in.update(input::Cross) != 0;
      CHECK(n == 0); in.update(0);
      n = 0; for (int i = 0; i < 60; i++) n += in.update(input::Up) != 0;
      CHECK(n == 7); }
    printf(failures ? "%d fallos\n" : "Todas las pruebas pasaron\n", failures);
    return failures != 0;
}

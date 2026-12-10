#include "C:/Users/sunda/build/moonlight-mic-input-prototype/app/streaming/pendingmicrophonetoast.h"
#include <cstdio>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
int main() {
  PendingMicrophoneToast t;
  CHECK(!t.pending()); t.set("first",5000,100); CHECK(t.pending() && !t.expired(30099));
  CHECK(t.expired(30100)); t.clear(); CHECK(!t.pending());
  t.set("old",5000,42); t.set("new",5000,50); CHECK(t.message()=="new" && t.durationMs()==5000);
  // Model one loop: apply pending recovery first, then display if still pending.
  t.set("old failure",5000,100); bool recoverySucceeded=true;
  if (recoverySucceeded) t.clear(); bool displayed=t.pending(); CHECK(!displayed);
  t.set("old failure",5000,100); recoverySucceeded=false;
  if (recoverySucceeded) t.clear(); else t.set("new failure",5000,101);
  displayed=t.pending(); CHECK(displayed && t.message()=="new failure");
  t.clear(); t.set("wrap",5000,0xfffffff0u); CHECK(!t.expired(0x10u)); CHECK(t.expired(0x7520u));
  { PendingMicrophoneToast session; session.set("pending",5000,0); }
  std::puts("PASS bounded toast slot and modeled recovery ordering");
}

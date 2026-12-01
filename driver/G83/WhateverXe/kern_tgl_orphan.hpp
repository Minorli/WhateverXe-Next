// Bounded, read-only observation of the native event-timeout loop.
// The native IGAccelEventMachine::eventTimeout either returns a channel to
// restart or NULL, and after a render-domain reset the software port can keep
// an active context that does not own the timed-out stamp index, so the same
// index times out every ~5 s while the ring is empty. This layer records what
// the loop sees so a completion rule can later be written from data instead of
// inferred. It never writes stamps, never changes admission and never fabricates
// completions.
#ifndef kern_tgl_orphan_hpp
#define kern_tgl_orphan_hpp
#include <stdint.h>
namespace TGLOrphan {
constexpr unsigned Indices=64,LogSlots=8;
// One episode = one (submitted,completion) pair observed across consecutive
// timeouts of the same index.
struct Episode {
 uint64_t first,last;
 uint32_t idx,sent,done,timeouts;
};
struct Table {
 uint64_t calls,invalidIdx,loops,logNext;
 // Raw hop values of the latest observation; self-validates the offsets at
 // runtime (all three must be kernel-space pointers during a real episode).
 uint64_t accelSeen,stampsSeen,slotSeen;
 uint32_t lastIdx,lastSent,lastDone;
 Episode current[Indices];
 Episode log[LogSlots];
};
inline bool isLoop(const Episode &e,uint64_t minNs) {
 return e.timeouts>=3 && e.last-e.first>=minNs;
}
inline void logEpisode(Table &t,const Episode &e,uint64_t minNs) {
 if (isLoop(e,minNs)) ++t.loops;
 t.log[t.logNext%LogSlots]=e;
 ++t.logNext;
}
// Records one timeout observation for idx (caller guards 0<=idx<Indices).
// A new pair closes the previous episode. Returns the current episode's
// timeout count.
inline uint32_t observe(Table &t,uint32_t idx,uint32_t sent,uint32_t done,
 uint64_t now,uint64_t minNs) {
 auto &e=t.current[idx];
 if (e.timeouts!=0 && e.sent==sent && e.done==done) {
  ++e.timeouts;e.last=now;
  return e.timeouts;
 }
 if (e.timeouts!=0) logEpisode(t,e,minNs);
 e.idx=idx;e.sent=sent;e.done=done;e.timeouts=1;e.first=now;e.last=now;
 return 1;
}
}
#endif

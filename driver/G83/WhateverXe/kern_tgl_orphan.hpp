// Bounded observation of the native event-timeout loop plus the guarded
// orphan-completion rule. After a render-domain reset the software port can
// keep an active context that does not own the timed-out stamp index; the
// native event machine then restarts the same channel every few seconds while
// holding the accelerator lock, and the loop has no terminal state. The rule
// below only completes the event machine's own bookkeeping for work the reset
// already destroyed: the same (submitted, completion) pair seen by at least
// three timeouts over at least ten seconds, a gap of 1..2, the engine ring
// idle, and no active or pending context owning the index. It never touches a
// live job and never fabricates GPU execution.
#ifndef kern_tgl_orphan_hpp
#define kern_tgl_orphan_hpp
#include <stdint.h>
namespace TGLOrphan {
constexpr unsigned Indices=64,LogSlots=8;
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
 uint64_t armed,completions,lastReason;
 uint64_t schedSeen,streamerSeen;
 uint32_t typeSeen,lutSeen;
 Episode current[Indices];
 Episode log[LogSlots];
};
// Reason bits for the last decision (0 = completed).
enum Reason : uint64_t {
 ArmedOff=1<<0, Young=1<<1, Gap=1<<2, Display=1<<3, Sim=1<<4,
 NoStreamer=1<<5, Owner=1<<6, RingBusy=1<<7, RingUnreadable=1<<8, UnusableIdx=1<<9,
};
constexpr uint32_t MinTimeouts=3;
// Client-teardown sites recovered from the 2026-12-02 16:47 stackspin
// (IOServiceTerminateThread -> eventTimeout+0x70 -> checkForProgress+0xA4).
// The three callers of finishEvent during a teardown, their event offset in
// the context object and the hardware-context slots it holds. Return
// addresses are relative to the accelerator kext base (verified against the
// local 16.0.32 binary: GL 0x6953C+0x33, CL 0x567A+0x33, queue 0x2F236+0x29).
struct Site { uint32_t ra,eventOffset,hwOffset[2]; };
constexpr Site Sites[] {
 {0x6956F,0x5D0,{0x1298,0}},
 {0x56AD, 0x5D0,{0x1128,0}},
 {0x2F25F,0x5C8,{0x6A8,0x6B0}},
};
constexpr unsigned SiteCount=sizeof(Sites)/sizeof(Sites[0]);
inline int siteIndex(uint64_t relativeRA) {
 for(unsigned i=0;i<SiteCount;++i) if(Sites[i].ra==relativeRA) return static_cast<int>(i);
 return -1;
}
// A teardown mark: the thread currently inside a marked finishEvent, its
// event and the hardware contexts it is about to destroy.
struct Mark { void *thread,*event,*hwctx[2]; };
struct Marks { Mark m[16]; };
inline bool dyingContext(const Mark *mark,const void *c) {
 return mark && c && (c==mark->hwctx[0] || c==mark->hwctx[1]);
}
inline bool ownerBlocks(bool owns,bool dying) { return owns && !dying; }
// 2026-12-02 12:01 storm: stuck indices showed submitted-completion gaps of
// 3, 4, 5, 8, 37 and 189, so any positive gap is a candidate; the reference
// Fix 1 rule also only requires submitted-slot > 0.
constexpr uint64_t MinStuckNs=10000000000ULL;
inline bool isLoop(const Episode &e,uint64_t minNs) {
 return e.timeouts>=3 && e.last-e.first>=minNs;
}
inline void logEpisode(Table &t,const Episode &e,uint64_t minNs) {
 if (isLoop(e,minNs)) ++t.loops;
 t.log[t.logNext%LogSlots]=e;
 ++t.logNext;
}
// Records one timeout observation for idx (caller guards 0<=idx<Indices).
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
// Ring idle exactly as the native event machine compares it.
inline bool ringIdle(uint32_t head,uint32_t tail) {
 return (head&0x1FFFFC)==(tail&0x1FFFF8);
}
// Guard evaluation for one candidate. Every input is decided by the caller.
struct Guards {
 bool armed {},stuck {},gapOK {},display {},sim {};
 bool streamer {},owner {},ringIdle {},ringUnreadable {};
};
inline uint64_t reason(const Guards &g) {
 uint64_t r=0;
 if (!g.armed) r|=ArmedOff;
 if (!g.stuck) r|=Young;
 if (!g.gapOK) r|=Gap;
 if (g.display) r|=Display;
 if (g.sim) r|=Sim;
 if (!g.streamer) r|=NoStreamer;
 if (g.owner) r|=Owner;
 if (g.ringUnreadable) r|=RingUnreadable;
 else if (!g.ringIdle) r|=RingBusy;
 return r;
}
inline bool complete(const Guards &g) { return reason(g)==0; }
}
#endif

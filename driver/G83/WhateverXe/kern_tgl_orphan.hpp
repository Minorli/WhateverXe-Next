// Bounded observation of the native event-timeout loop plus the guarded
// orphan-completion rule. After a render-domain reset the software port can
// keep an active context that does not own the timed-out stamp index; the
// native event machine then restarts the same channel every few seconds while
// holding the accelerator lock, and the loop has no terminal state. The rule
// below only completes the event machine's own bookkeeping for work the reset
// already destroyed: the same (submitted, completion) pair seen by at least
// three timeouts over at least ten seconds, a positive gap (v10.1), the engine
// ring idle, and no active or pending context owning the index (or, inside a
// marked teardown, only the context being destroyed; v10.3). These guards do
// not prove that the work was destroyed rather than retained in a native
// queue: see the external review in docs/G83-Storm-Investigation-20261203.md.
#ifndef kern_tgl_orphan_hpp
#define kern_tgl_orphan_hpp
#include <stdint.h>
namespace TGLOrphan {
constexpr unsigned Indices=64,LogSlots=8,SettledSlots=8;
struct Episode {
 uint64_t first,last;
 uint32_t idx,sent,done,timeouts;
 // Consecutive timeout cycles whose only change was our own post-reset
 // submission (see observe below). Not part of the published blob layout
 // consumers rely on: it trails the fields they already read.
 uint32_t resumed;
};
// One settled stamp (round 3, for the hardware verdict). kind: KindStorm,
// or the port(s) whose dying owner admitted the teardown exemption. After the
// write, sampleSettled() re-reads the slot: a value below `written` means the
// GPU later wrote an older stamp, i.e. work the rule treated as destroyed was
// retained and executed. `slot` 0 = sampling ended (window over, or the
// index's stamp table, slot or submitted count changed).
enum Kind : uint32_t { KindStorm=1, KindTeardownActive=2, KindTeardownPending=4 };
struct Settled {
 uint64_t ns,slot,stamps,firstRegressionNs;
 uint32_t idx,written,doneBefore,kind,lowest,regressed,samples,pad;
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
 // Appended in round 3; the fields above keep their offsets for existing
 // decoders. completions = stormCompletions + teardownCompletions.
 uint64_t stormCompletions,teardownCompletions,regressions,samples,settledNext;
 Settled settled[SettledSlots];
 // Appended after the round-3 fields so every earlier offset stays valid:
 // times the native timeout returned NULL for the current episode (IOAF logs
 // GPURestartSkipped "no channel associated with stamp_idx 1/12/15 ...").
 // A native "no channel" is the same evidence a reset gives: no channel will
 // run this stamp. Two of them plus every other guard admit settlement
 // without a reset (2026-12-18 10:05: 0 resets, 131 s stuck, watchdog panic).
 uint32_t nativeNulls[Indices];
};
// Reason bits for the last decision (0 = completed). UnusableIdx: an
// event-machine hop (accel, stamps, submitted, slot) was unreadable. Before
// the external review these cases were reported as NoStreamer, and a ring
// that was never read (no streamer) was reported as RingBusy.
enum Reason : uint64_t {
 ArmedOff=1<<0, Young=1<<1, Gap=1<<2, Display=1<<3, Sim=1<<4,
 NoStreamer=1<<5, Owner=1<<6, RingBusy=1<<7, RingUnreadable=1<<8, UnusableIdx=1<<9,
 // The active/pending owner could not be established (hop unreadable, or the
 // scheduler slot is not the solved getActiveContexts).
 OwnerUnknown=1<<10,
 // The slot, its pointer or the submitted count changed between the guard
 // reads and the write.
 Changed=1<<11,
 // Another evaluation held the table; this one went native unobserved.
 Contended=1<<12,
 // No successful WEX reset was recorded inside this episode (first timeout
 // .. now); required unless the teardown exemption admitted the owner.
 NoReset=1<<13,
 // -wex-no-orphan-storm: only the teardown exemption may settle a stamp.
 StormOff=1<<14,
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
// Install-time verification of a teardown call site against the loaded
// accelerator image (maintainer, 2026-12-03; byte layout confirmed on the
// local 16.0.32 binary): at RL the call to finishEvent has just returned, so
// RL-5 holds E8 with a displacement that lands on finishOffset, and RL-10
// holds `movl $reason,%edx`. Internal calls are not relocated by the loader,
// so literal checks are valid. A missing or moved site must keep the rule
// uninstalled, never guess.
struct SiteCall { uint32_t ra,reasonImm; };
constexpr SiteCall SiteCalls[] {
 {0x6956F,0x41}, // IGAccelGLContext::contextStop
 {0x56AD, 0x42}, // IGAccelCLContext::contextStop
 {0x2F25F,0x41}, // IGAccelCommandQueue::commandQueueStop
};
// One list of return addresses: the runtime marks (Sites) and the install
// check (SiteCalls) must name the same sites in the same order.
constexpr bool sitesAgree(unsigned i=0) {
 return sizeof(SiteCalls)/sizeof(SiteCalls[0])==SiteCount &&
  (i>=SiteCount || (Sites[i].ra==SiteCalls[i].ra && sitesAgree(i+1)));
}
static_assert(sitesAgree(),"teardown site tables must list the same return addresses");
inline bool verifySite(const SiteCall &c,uint64_t finishOffset,
 bool (*read8)(void *,uint64_t,uint8_t &),void *ctx) {
 uint8_t op {};
 if (!read8(ctx,c.ra-5,op) || op!=0xE8) return false;
 uint8_t disp[4] {};
 for (unsigned i=0;i<4;++i) if (!read8(ctx,c.ra-4+i,disp[i])) return false;
 const int32_t rel=static_cast<int32_t>(static_cast<uint32_t>(disp[0])|
  (static_cast<uint32_t>(disp[1])<<8)|(static_cast<uint32_t>(disp[2])<<16)|
  (static_cast<uint32_t>(disp[3])<<24));
 if ((static_cast<int64_t>(c.ra)-5+5+rel)!=static_cast<int64_t>(finishOffset)) return false;
 uint8_t imm[5] {};
 for (unsigned i=0;i<5;++i) if (!read8(ctx,c.ra-10+i,imm[i])) return false;
 return imm[0]==0xBA && imm[1]==static_cast<uint8_t>(c.reasonImm) && imm[2]==0 && imm[3]==0 && imm[4]==0;
}
// 2026-12-02 12:01 storm: stuck indices showed submitted-completion gaps of
// 3, 4, 5, 8, 37 and 189, so any positive gap is a candidate; the reference
// Fix 1 rule also only requires submitted-slot > 0.
constexpr uint64_t MinStuckNs=10000000000ULL;
// The teardown exemption keeps the bound of its source, community Fix 2 in
// upstream #44 (1 <= submitted - completed <= 2; its one actuation had 1).
constexpr int32_t MaxTeardownGap=2;
inline bool isLoop(const Episode &e,uint64_t minNs) {
 return e.timeouts>=3 && e.last-e.first>=minNs;
}
inline void logEpisode(Table &t,const Episode &e,uint64_t minNs) {
 if (isLoop(e,minNs)) ++t.loops;
 t.log[t.logNext%LogSlots]=e;
 ++t.logNext;
}
// Records one timeout observation for idx (caller guards 0<=idx<Indices).
constexpr uint64_t ResetCycleNs=60000000000ULL;
// An episode is only contiguous while observations keep arriving. A quiet gap
// longer than one reset cycle means the index went idle in between, so the old
// `first` must not be reused: otherwise an identical (sent,done) pair seen hours
// later would satisfy the elapsed-time half of isLoop on its very first repeat
// and read as "stuck". Stale state across a long gap is the same class of defect
// as ForbiddenItlwm #147 (queue numbers surviving a firmware restart).
constexpr uint64_t StaleEpisodeNs=ResetCycleNs;
inline uint32_t observe(Table &t,uint32_t idx,uint32_t sent,uint32_t done,
 uint64_t now,uint64_t minNs) {
 auto &e=t.current[idx];
 if (e.timeouts!=0 && now>=e.last && now-e.last>StaleEpisodeNs) {
  // Expired: close what we have and start over below.
  logEpisode(t,e,minNs);
  e.timeouts=0;
 }
 if (e.timeouts!=0) {
  if (e.sent==sent && e.done==done) {
   ++e.timeouts;e.last=now;
   return e.timeouts;
  }
  // A successful WEX reset increments `submitted` and submits a fresh stamp.
  // Inside a restart loop that arrives once per cycle, so a strict "same
  // pair" test would restart the episode forever and the stuck test could
  // never pass (2026-12-07: 83 evaluations, all Young, while the recovery
  // records showed resetOK=1 every ~11 s). No client work completed here
  // (`done` unchanged), the count only grew by our own post-reset
  // submissions: the episode continues instead of restarting. A real
  // completion still restarts it.
  if (done==e.done && sent>e.sent && now>=e.last && now-e.last<=ResetCycleNs) {
   if (e.resumed!=0xFFFFFFFFU) ++e.resumed;
   ++e.timeouts;e.last=now;e.sent=sent;
   return e.timeouts;
  }
 }
 if (e.timeouts!=0) logEpisode(t,e,minNs);
 e.idx=idx;e.sent=sent;e.done=done;e.timeouts=1;e.first=now;e.last=now;e.resumed=0;
 // The trailing per-index array (not part of the published Episode layout):
 // a new episode starts with no native-NULL evidence.
 if (idx<Indices) __atomic_store_n(&t.nativeNulls[idx],0U,__ATOMIC_RELAXED);
 return 1;
}
// Called after the native eventTimeout ran and returned NULL while the same
// stuck episode is current: IOAF will log GPURestartSkipped ("no channel
// associated with stamp_idx N") and retry later. Counted only inside the live
// episode so a later, different submission starts clean (observe resets it).
inline bool sameEpisode(const Episode &e,uint32_t sent,uint32_t done) {
 return e.timeouts!=0 && e.sent==sent && e.done==done;
}
inline void noteNativeNull(Table &t,uint32_t idx,uint64_t now) {
 if (idx>=Indices) return;
 const auto &e=t.current[idx];
 if (e.timeouts==0) return;
 if (!(now>=e.last && now-e.last<=StaleEpisodeNs)) return;
 __atomic_fetch_add(&t.nativeNulls[idx],1U,__ATOMIC_RELAXED);
}
// Ring idle exactly as the native event machine compares it.
inline bool ringIdle(uint32_t head,uint32_t tail) {
 return (head&0x1FFFFC)==(tail&0x1FFFF8);
}
// Guard evaluation for one candidate. Every input is decided by the caller.
struct Guards {
 bool armed {},stuck {},gapOK {},display {},sim {};
 bool streamer {},owner {},ringIdle {},ringUnreadable {};
 bool ownerUnknown {};
 bool resetSeen {},teardownExempt {};
 // A WEX-observed reset inside the episode plus a genuinely idle ring means
 // the owning client's queued work was destroyed by that reset: the stamp
 // bookkeeping may be settled even though the client is alive. The 60 s
 // post-write sampling (regressions) is the safety net for this branch.
 bool resetSettled {};
 // The native timeout returned NULL for this episode at least twice while the
 // work stayed stuck (GPURestartSkipped "no channel associated"): no reset
 // happened, but no channel exists to run the stamp either.
 bool noChannel {};
 bool stormOff {};
};
inline uint64_t reason(const Guards &g) {
 uint64_t r=0;
 if (!g.armed) r|=ArmedOff;
 if (!g.stuck && !g.noChannel) r|=Young;
 if (!g.gapOK) r|=Gap;
 if (g.display) r|=Display;
 if (g.sim) r|=Sim;
 if (!g.streamer) r|=NoStreamer;
 if (g.owner && !g.resetSettled) r|=Owner;
 if (g.ownerUnknown) r|=OwnerUnknown;
 if (!g.resetSeen && !g.teardownExempt && !g.noChannel) r|=NoReset;
 if (g.stormOff && !g.teardownExempt) r|=StormOff;
 if (g.ringUnreadable) r|=RingUnreadable;
 else if (!g.ringIdle) r|=RingBusy;
 return r;
}
inline bool complete(const Guards &g) { return reason(g)==0; }

// Exact AppleIntelTGLGraphics 16.0.32 layout consumed by the decision
// (557756b event-machine fields, 22acd7d accelerator/scheduler hops, dfa1ed6
// LUT reader). Offsets of the IGAccelEventMachine `machine`:
namespace Off {
constexpr uint64_t MachineAccel=0x10,MachineStamps=0x28,MachineSent=0x104,SentStride=24;
constexpr uint64_t AccelFlags=0x1190,AccelDisplayLo=0x11A0,AccelDisplayHi=0x11A4,AccelScheduler=0x1250;
constexpr uint64_t LutSCI=0xA0280,Lut=0xA0290,SchedStreamers=0xCA0,SchedActiveSlot=0x198;
// The accelerator's MMIO base (validated by the CSB12 intake: TGLCSBIO reads
// bar from owner+0x1240). The previous streamer+0x50 guess made every ring
// read unreadable while a real storm ran (2026-12-04 16:19, RingUnreadable).
constexpr uint64_t AccelBar=0x1240,BarTail=0x30,BarHead=0x34,ContextChannel=0xB8,ChannelIndex=0x20;
// Legacy engine ring bases inside the MMIO bar (RCS, BCS, VCS0/1, VECS0/1).
constexpr uint64_t RingBase[6] {0x2000,0x22000,0x1C0000,0x1C4000,0x1C8000,0x1CC000};
constexpr uint64_t FlagSim=0x20,FlagSCI=0x18000;
}
// Code anchors inside eventTimeout that tie the constants above to the
// binary (validation/upstream-109-anchor-audit-20261113.json): the two LUT
// LEAs are RIP-relative inside the kext, so the kext loader does not relocate
// their displacements and the bytes are compared literally.
struct Anchor { uint32_t offset; uint8_t bytes[7]; uint8_t length; };
constexpr uint32_t TimeoutEntry=0x15F22;
constexpr Anchor TimeoutAnchors[] {
 {0x15F5D,{0x48,0x8D,0x35,0x1C,0xA3,0x08,0x00},7}, // lea LutSCI(%rip),%rsi
 {0x15F67,{0x48,0x8D,0x1D,0x22,0xA3,0x08,0x00},7}, // lea Lut(%rip),%rbx
 {0x15F7B,{0x48,0x8B,0xB8,0x50,0x12,0x00,0x00},7}, // mov 0x1250(%rax),%rdi
};
inline uint64_t ripTarget(const Anchor &a) {
 int32_t disp=static_cast<int32_t>(static_cast<uint32_t>(a.bytes[3])|static_cast<uint32_t>(a.bytes[4])<<8|
  static_cast<uint32_t>(a.bytes[5])<<16|static_cast<uint32_t>(a.bytes[6])<<24);
 return static_cast<uint64_t>(static_cast<int64_t>(a.offset)+a.length+disp);
}
template<class Read> bool anchorsMatch(Read read) {
 for (auto &a:TimeoutAnchors)
  for (unsigned i=0;i<a.length;++i) {
   uint8_t b {};
   if (!read(a.offset+i,b) || b!=a.bytes[i]) return false;
  }
 return true;
}
struct Config {
 uint64_t accelBase;   // accelerator kext base (0 = not installed)
 bool killSwitch;      // -wex-no-orphan-complete
 uint64_t activeContexts; // solved IGScheduler5::getActiveContexts (0 = unknown)
 uint64_t lastResetNs;    // last resetOK recorded by wrapTGLRecovery (0 = none)
 const uint64_t *indexResetNs; // [Indices]: last resetOK whose affected channel had that index
 bool stormOff;           // -wex-no-orphan-storm (case B disabled, teardown kept)
};
// A successful reset inside the episode: after its first timeout and not in
// the future of this evaluation.
inline bool resetInside(const Episode &e,uint64_t resetNs,uint64_t now) {
 return resetNs && resetNs>=e.first && resetNs<=now;
}
// The reset of this index's own channel may precede the episode by at most
// MinStuckNs: WEX recovery increments that index's submitted count and
// submits a stamp, so if the stamp never arrives the stuck pair is new.
inline bool ownResetBefore(const Episode &e,uint64_t resetNs,uint64_t now) {
 return resetNs && resetNs<=now && resetNs+MinStuckNs>=e.first;
}
struct Decision { bool complete; uint64_t reason; };

// Owner of `idx` among the native active/pending contexts. An empty port is
// a known non-owner; a context whose channel or index cannot be read is
// Unknown, never "does not own".
enum class Owns : uint8_t { No, Yes, Unknown };
template<class Env> Owns owns(Env &env,void *ctx,uint32_t idx) {
 if (!ctx) return Owns::No;
 uint64_t ch {};uint32_t si {};
 if (!env.u64(reinterpret_cast<uint64_t>(ctx)+Off::ContextChannel,ch) || !ch ||
  !env.u32(ch+Off::ChannelIndex,si)) return Owns::Unknown;
 return si==idx ? Owns::Yes : Owns::No;
}
inline const Mark *markOf(const Marks &marks,void *self) {
 if (!self) return nullptr;
 for (auto &m:marks.m)
  if (__atomic_load_n(&m.thread,__ATOMIC_ACQUIRE)==self) return &m;
 return nullptr;
}

// One eventTimeout(machine, idx) evaluation. Env supplies kernel reads
// (false = unreadable), the clock, the current thread, the native
// getActiveContexts call, the slot store and signalStampUpdate. Returns
// complete=true only after it has written the slot and signalled; the caller
// then returns NULL ("no channel") instead of running the native timeout.
// complete=false: nothing was written and the native timeout must run.
template<class Env> Decision evaluate(Env &env,Table &t,const Marks &marks,const Config &c,
 uint64_t machine,int idx) {
 if (!machine || idx<0 || idx>=static_cast<int>(Indices)) return {false,0};
 ++t.calls;
 uint64_t accel {},stamps {},slot {},flags {};
 uint32_t sent {},done {};
 const bool hops=env.u64(machine+Off::MachineAccel,accel) && accel &&
  env.u64(machine+Off::MachineStamps,stamps) && stamps &&
  env.u32(machine+Off::MachineSent+static_cast<uint64_t>(idx)*Off::SentStride,sent) &&
  env.u64(stamps+static_cast<uint64_t>(idx)*8,slot) && slot &&
  env.u32(slot,done);
 if (!hops) {
  ++t.invalidIdx;
  t.lastReason=UnusableIdx;
  return {false,UnusableIdx};
 }
 t.accelSeen=accel;t.stampsSeen=stamps;t.slotSeen=slot;
 t.lastIdx=static_cast<uint32_t>(idx);
 t.lastSent=sent;t.lastDone=done;
 const uint64_t now=env.now();
 observe(t,static_cast<uint32_t>(idx),sent,done,now,MinStuckNs);
 Guards g {};
 g.resetSeen=resetInside(t.current[idx],c.lastResetNs,now) ||
  (c.indexResetNs && ownResetBefore(t.current[idx],
   __atomic_load_n(&c.indexResetNs[idx],__ATOMIC_ACQUIRE),now));
 g.armed=!c.killSwitch && c.accelBase;
 g.stormOff=c.stormOff;
 g.stuck=isLoop(t.current[idx],MinStuckNs);
 // nativeNulls>=2 lives in the current episode only; combined with the rest
 // of the guards below it substitutes for the reset linkage.
 g.noChannel=__atomic_load_n(&t.nativeNulls[idx],__ATOMIC_RELAXED)>=2;
 const int32_t gap=static_cast<int32_t>(sent-done);
 g.gapOK=gap>=1;
 // Same bypasses as the native timeout: display range and simulation.
 uint32_t displayLo {},displayHi {};
 const bool flagsOK=env.u64(accel+Off::AccelFlags,flags);
 if (env.u32(accel+Off::AccelDisplayLo,displayLo) && env.u32(accel+Off::AccelDisplayHi,displayHi))
  g.display=static_cast<int32_t>(displayLo)<=idx && idx<=static_cast<int32_t>(displayHi);
 else g.display=true;
 g.sim=!flagsOK || (flags&Off::FlagSim);
 uint64_t sched {},streamer {};
 uint8_t type {};
 const uint64_t lut=c.accelBase+((flagsOK&&(flags&Off::FlagSCI))?Off::LutSCI:Off::Lut)+static_cast<uint64_t>(idx);
 const bool lutOK=flagsOK && env.u8(lut,type);
 const bool schedOK=lutOK && env.u64(accel+Off::AccelScheduler,sched) && sched;
 const bool streamerOK=schedOK && type<8 && env.u64(sched+Off::SchedStreamers+8ULL*type,streamer) && streamer;
 t.schedSeen=sched;t.streamerSeen=streamer;
 t.typeSeen=type;
 t.lutSeen=(lutOK?1U:0U)|(schedOK?2U:0U)|(streamerOK?4U:0U);
 g.streamer=streamerOK;
 // Not read is reported as unreadable, never as a busy ring.
 g.ringUnreadable=true;
 bool exemptActive=false,exemptPending=false;
 if (g.streamer) {
  // Active/pending contexts exactly as the native timeout obtains them,
  // through the scheduler vtable, but only when that slot is the solved
  // getActiveContexts: otherwise the ports are unknown, not empty.
  uint64_t vt {},fn {};
  void *active=nullptr,*pending=nullptr;
  const bool portsOK=c.activeContexts && env.u64(sched,vt) && vt &&
   env.u64(vt+Off::SchedActiveSlot,fn) && fn==c.activeContexts;
  if (portsOK)
   env.activeContexts(fn,sched,static_cast<uint32_t>(type),&active,&pending);
  // A dying context's own stamp is legitimate to settle: the teardown owns
  // those buffers and nobody will consume the completion. Only threads
  // currently inside a marked finishEvent qualify (2026-12-02 16:47
  // stackspin: the teardown blocked in eventTimeout -> checkForProgress).
  const Mark *td=markOf(marks,env.thread());
  const Owns ownsActive=owns(env,active,static_cast<uint32_t>(idx));
  const Owns ownsPending=owns(env,pending,static_cast<uint32_t>(idx));
  g.ownerUnknown=!portsOK || ownsActive==Owns::Unknown || ownsPending==Owns::Unknown;
  g.owner=ownerBlocks(ownsActive==Owns::Yes,dyingContext(td,active))||
   ownerBlocks(ownsPending==Owns::Yes,dyingContext(td,pending));
  // The exemption was used: an owner exists and every owner is dying.
  exemptActive=!g.owner && ownsActive==Owns::Yes && dyingContext(td,active);
  exemptPending=!g.owner && ownsPending==Owns::Yes && dyingContext(td,pending);
  g.teardownExempt=exemptActive || exemptPending;
  if (g.teardownExempt && gap>MaxTeardownGap) g.gapOK=false;
  uint64_t bar {};
  if (type<6 && env.u64(accel+Off::AccelBar,bar) && bar) {
   const uint64_t ring=bar+Off::RingBase[type];
   uint32_t head {},tail {};
   if (env.u32(ring+Off::BarHead,head) && env.u32(ring+Off::BarTail,tail)) {
    g.ringIdle=ringIdle(head,tail);
    g.ringUnreadable=false;
   } else g.ringUnreadable=true;
  } else g.ringUnreadable=true;
 }
 g.resetSettled=g.resetSeen && g.streamer && g.ringIdle && !g.ringUnreadable;
 const uint64_t why=reason(g);
 t.lastReason=why;
 t.armed=g.armed;
 if (why) return {false,why};
 // Re-read every value the decision rests on immediately before the write.
 // Progress on the slot means the work is alive; a newer submission must not
 // be overwritten with an older `submitted`. The remaining window is the few
 // instructions to the store, far below any GPU execution time.
 uint64_t stamps2 {},slot2 {};uint32_t sent2 {},done2 {};
 const bool same=env.u64(machine+Off::MachineStamps,stamps2) && stamps2==stamps &&
  env.u64(stamps+static_cast<uint64_t>(idx)*8,slot2) && slot2==slot &&
  env.u32(machine+Off::MachineSent+static_cast<uint64_t>(idx)*Off::SentStride,sent2) && sent2==sent &&
  env.u32(slot,done2) && done2==done;
 if (!same) {
  t.lastReason=Changed;
  return {false,Changed};
 }
 env.store32(slot,sent);
 env.signal(accel,1ULL<<static_cast<unsigned>(idx));
 ++t.completions;
 if (g.teardownExempt) ++t.teardownCompletions; else ++t.stormCompletions;
 Settled &r=t.settled[t.settledNext%SettledSlots];
 r={};
 r.slot=slot;r.stamps=stamps;r.idx=static_cast<uint32_t>(idx);
 r.written=sent;r.doneBefore=done;r.lowest=sent;
 r.kind=g.teardownExempt ? ((exemptActive ? KindTeardownActive : 0U)|(exemptPending ? KindTeardownPending : 0U)) : KindStorm;
 __atomic_store_n(&r.ns,now,__ATOMIC_RELEASE);
 ++t.settledNext;
 return {true,0};
}
// Re-read settled slots for SampleWindowNs after the write. Writes only the
// table, under the caller's gate. Called from both wrappers with the event
// machine they received; a record of another machine is left alone.
constexpr uint64_t SampleWindowNs=60000000000ULL;
template<class Env> void sampleSettled(Env &env,Table &t,uint64_t machine,uint64_t now) {
 for (auto &r:t.settled) {
  if (!r.slot) continue;
  if (now<r.ns || now-r.ns>SampleWindowNs) {r.slot=0;continue;}
  uint64_t stamps {},slot {};uint32_t sent {},value {};
  if (!env.u64(machine+Off::MachineStamps,stamps) || stamps!=r.stamps) continue;
  if (!env.u64(stamps+static_cast<uint64_t>(r.idx)*8,slot) || slot!=r.slot ||
      !env.u32(machine+Off::MachineSent+static_cast<uint64_t>(r.idx)*Off::SentStride,sent) ||
      static_cast<int32_t>(sent-r.written)<0) {r.slot=0;continue;}   // index reused or reset
  if (!env.u32(slot,value)) continue;
  ++r.samples;++t.samples;
  if (static_cast<int32_t>(value-r.written)<0) {
   if (!r.regressed++) {r.firstRegressionNs=now;++t.regressions;}
   if (static_cast<int32_t>(value-r.lowest)<0) r.lowest=value;
  }
 }
}

// Serialises evaluations: the episode table and audit fields are shared by
// every thread that reaches eventTimeout. A busy gate is never waited on.
struct Gate { uint32_t busy; };
template<class Env> Decision evaluateExclusive(Env &env,Gate &gate,Table &t,const Marks &marks,
 const Config &c,uint64_t machine,int idx) {
 uint32_t expected=0;
 if (!__atomic_compare_exchange_n(&gate.busy,&expected,1U,false,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED))
  return {false,Contended};
 const Decision d=evaluate(env,t,marks,c,machine,idx);
 if (machine && t.completions) sampleSettled(env,t,machine,env.now());
 __atomic_store_n(&gate.busy,0U,__ATOMIC_RELEASE);
 return d;
}
// finishEvent path: no gate traffic unless the newest settled record is
// inside the window. A busy gate skips this sample (never waits).
template<class Env> void sampleExclusive(Env &env,Gate &gate,Table &t,uint64_t machine) {
 if (!machine || !__atomic_load_n(&t.completions,__ATOMIC_RELAXED)) return;
 const uint64_t next=__atomic_load_n(&t.settledNext,__ATOMIC_RELAXED);
 const uint64_t newest=__atomic_load_n(&t.settled[(next+SettledSlots-1)%SettledSlots].ns,__ATOMIC_ACQUIRE);
 const uint64_t now=env.now();
 if (!newest || now<newest || now-newest>SampleWindowNs) return;
 uint32_t expected=0;
 if (!__atomic_compare_exchange_n(&gate.busy,&expected,1U,false,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED))
  return;
 sampleSettled(env,t,machine,now);
 __atomic_store_n(&gate.busy,0U,__ATOMIC_RELEASE);
}

// finishEvent entry: mark the current thread when the caller is one of the
// teardown sites, recording the hardware contexts the event's owner holds.
// Returns the claimed mark (released by leave) or nullptr.
template<class Env> Mark *enter(Env &env,Marks &marks,uint64_t accelBase,uint64_t ra,void *event) {
 if (!accelBase || !event) return nullptr;
 const int site=ra>accelBase ? siteIndex(ra-accelBase) : -1;
 if (site<0) return nullptr;
 const auto &s=Sites[site];
 const uint64_t object=reinterpret_cast<uint64_t>(event)-s.eventOffset;
 void *self=env.thread();
 if (!self) return nullptr;
 Mark *mine=nullptr;
 for (auto &m:marks.m) {
  void *expected=nullptr;
  if (__atomic_compare_exchange_n(&m.thread,&expected,self,false,__ATOMIC_ACQ_REL,__ATOMIC_RELAXED)) {mine=&m;break;}
 }
 if (!mine) return nullptr;
 mine->event=event;
 for (unsigned i=0;i<2;++i) {
  uint64_t ctx {};
  mine->hwctx[i]=nullptr;
  if (s.hwOffset[i] && env.u64(object+s.hwOffset[i],ctx))
   mine->hwctx[i]=reinterpret_cast<void *>(ctx);
 }
 return mine;
}
inline void leave(Mark *mine) {
 if (!mine) return;
 mine->event=nullptr;mine->hwctx[0]=mine->hwctx[1]=nullptr;
 __atomic_store_n(&mine->thread,static_cast<void *>(nullptr),__ATOMIC_RELEASE);
}
}
#endif

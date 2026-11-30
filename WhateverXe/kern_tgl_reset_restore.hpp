// Startup-only Gen12 register state that a render-domain reset (GDRST) clears
// and Apple's reset lists do not restore. Intel TGL PRM Vol14 requires the
// driver to reprogram these after a render reset; upstream issue #163 reports
// that the missing reprogramming is why these hangs never recover. The values
// are taken from a golden snapshot of the clean boot instead of hard-coded
// constants, so a donor version change cannot silently target wrong bits.
//
// Whitelist registers and constants cross-checked against the #109 port in
// SaqibAlMalik/WhateverXe e0aff600 and the vendored kern_tgl_gpurec.hpp:
// RCS FORCE_TO_NONPRIV 0x24D0..0x24FC are in _rcsResetRegisters but not in
// populateResetRegisterList's default table, so the native restore writes the
// pre-reset value and once wiped they stay wiped.
//
// This is a restore of state the driver itself programmed, under the recovery
// path's own conditions. It never fabricates completions, never touches stamps
// and never rewrites the ring lists.
#ifndef kern_tgl_reset_restore_hpp
#define kern_tgl_reset_restore_hpp
#include <stdint.h>
namespace TGLResetRestore {
constexpr unsigned WhitelistCount=9;
constexpr uint32_t WhitelistReg[WhitelistCount] {0x24D0,0x24D4,0x24D8,0x24DC,0x24E0,
 0x24F0,0x24F4,0x24F8,0x24FC};
constexpr uint32_t RcuModeReg=0x14800; // bit0 selects the CCS (startup-only)
constexpr uint32_t GsyncReg=0xB0A0;    // colored GSYNC (startup-only)
constexpr uint32_t LncfCount=32;
// Byte-addressed MMIO, one 32-bit register per index (i915 GEN9_LNCFCMOCS).
constexpr uint32_t lncfReg(unsigned i) { return 0xB020U + 4U*i; }
template<class Read>
inline void readLncf(Read &read, uint32_t (&values)[LncfCount]) {
 for(unsigned i=0;i<LncfCount;++i)values[i]=read(lncfReg(i));
}
constexpr uint32_t RcuInit=0x10000;    // initModeRegisters' masked RCU_MODE value
constexpr uint32_t GsyncReserved=0xFF800001;
constexpr uint32_t ReadFailed=0xFFFFFFFF;
struct Snapshot {
 uint32_t whitelist[WhitelistCount],rcu,gsync,lncf[LncfCount];
 bool valid;
};
// w[n]=WhitelistReg[n], rcu=RcuModeReg, gsync=GsyncReg, lncf[n]=lncfReg(n).
inline bool sample(const uint32_t *whitelist,uint32_t rcu,uint32_t gsync,
 const uint32_t *lncf,Snapshot &out) {
 out.valid=false;
 for(unsigned i=0;i<WhitelistCount;++i) {
  if(whitelist[i]==ReadFailed)return false;
  out.whitelist[i]=whitelist[i];
 }
 if(rcu==ReadFailed || gsync==ReadFailed || (gsync&GsyncReserved))return false;
 out.rcu=rcu;out.gsync=gsync;
 for(unsigned i=0;i<LncfCount;++i) {
  if(lncf[i]==ReadFailed)return false;
  out.lncf[i]=lncf[i];
 }
 out.valid=true;return true;
}
struct Plan {
 uint32_t whitelistMask; // bit n selects WhitelistReg[n]
 bool rcu,gsync;
 uint32_t lncfMask;      // bit n selects lncfReg(n)
 uint32_t writes() const {return __builtin_popcount(whitelistMask)+unsigned(rcu)+
  unsigned(gsync)+__builtin_popcount(lncfMask);}
};
// A failed read (all ones) declines the whole pass: a partial view must never
// become a write source. RCU_MODE is compared on the CCS-enable bit only and
// written as initModeRegisters' exact masked value.
inline Plan plan(const Snapshot &golden,const uint32_t *whitelist,uint32_t rcu,
 uint32_t gsync,const uint32_t *lncf) {
 Plan p{};
 if(!golden.valid)return p;
 for(unsigned i=0;i<WhitelistCount;++i)
  if(whitelist[i]!=ReadFailed && whitelist[i]!=golden.whitelist[i])p.whitelistMask|=1U<<i;
 p.rcu=rcu!=ReadFailed && (rcu&1)!=(golden.rcu&1);
 p.gsync=gsync!=ReadFailed && !(gsync&GsyncReserved) && gsync!=golden.gsync;
 for(unsigned i=0;i<LncfCount;++i)
  if(lncf[i]!=ReadFailed && lncf[i]!=golden.lncf[i])p.lncfMask|=1U<<i;
 return p;
}
struct Result {
 uint32_t written,verified,failed;
 Plan plan;
 bool declined;
};
// Reads everything once, applies the plan, verifies every write by readback.
// A degenerate all-ones read declines before any write.
template<class Read,class Write>
Result restore(const Snapshot &golden,Read read,Write write) {
 Result r{};
 r.plan.whitelistMask=0;r.plan.rcu=r.plan.gsync=false;r.plan.lncfMask=0;
 if(!golden.valid) {r.declined=true;return r;}
 uint32_t whitelist[WhitelistCount],lncf[LncfCount];
 for(unsigned i=0;i<WhitelistCount;++i)whitelist[i]=read(WhitelistReg[i]);
 const uint32_t rcu=read(RcuModeReg),gsync=read(GsyncReg);
 readLncf(read, lncf);
 for(unsigned i=0;i<WhitelistCount;++i)if(whitelist[i]==ReadFailed){r.declined=true;return r;}
 if(rcu==ReadFailed || gsync==ReadFailed){r.declined=true;return r;}
 for(unsigned i=0;i<LncfCount;++i)if(lncf[i]==ReadFailed){r.declined=true;return r;}
 r.plan=plan(golden,whitelist,rcu,gsync,lncf);
 for(unsigned i=0;i<WhitelistCount;++i)if(r.plan.whitelistMask&(1U<<i)) {
  ++r.written;write(WhitelistReg[i],golden.whitelist[i]);
  if(read(WhitelistReg[i])==golden.whitelist[i])++r.verified;else ++r.failed;
 }
 if(r.plan.rcu) {
  const uint32_t value=RcuInit|(golden.rcu&1);
  ++r.written;write(RcuModeReg,value);
  if((read(RcuModeReg)&1)==(value&1))++r.verified;else ++r.failed;
 }
 if(r.plan.gsync) {
  ++r.written;write(GsyncReg,golden.gsync);
  if(read(GsyncReg)==golden.gsync)++r.verified;else ++r.failed;
 }
 for(unsigned i=0;i<LncfCount;++i)if(r.plan.lncfMask&(1U<<i)) {
  ++r.written;write(lncfReg(i),golden.lncf[i]);
  if(read(lncfReg(i))==golden.lncf[i])++r.verified;else ++r.failed;
 }
 return r;
}
// One pass per recovery. The golden snapshot must come from a clean boot
// before any recovery ran; a declined or failed pass is not retried silently.
inline bool passWanted(bool enabled,bool goldenValid,uint32_t pending) {
 return enabled && goldenValid && pending!=0;
}
}
#endif

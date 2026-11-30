#include "kern_tgl_reset_restore.hpp"
#include <cassert>
#include <cstring>
#include <map>
using namespace TGLResetRestore;
struct Fake {
 std::map<uint32_t,uint32_t> mem;
 bool dropWrites=false,onesReads=false;
 uint32_t read(uint32_t reg) const {
  assert((reg & 3U)==0);
  if(onesReads)return ReadFailed;
  auto it=mem.find(reg);return it==mem.end()?0:it->second;
 }
 void write(uint32_t reg,uint32_t value) {
  assert((reg & 3U)==0);
  if(!dropWrites)mem[reg]=value;
 }
 void setGoldenShape(uint32_t seed) {
  for(unsigned i=0;i<WhitelistCount;++i)mem[WhitelistReg[i]]=seed+i;
  mem[RcuModeReg]=RcuInit|(seed&1);
  mem[GsyncReg]=(seed&1)?4:0; // only the documented Disable bit may be set
  for(unsigned i=0;i<LncfCount;++i)mem[0xB020+4*i]=seed*7+i;
 }
};
Snapshot goldenFrom(Fake &f) {
 uint32_t w[WhitelistCount],l[LncfCount];
 for(unsigned i=0;i<WhitelistCount;++i)w[i]=f.read(WhitelistReg[i]);
 auto read=[&](uint32_t addr){return f.read(addr);};
 readLncf(read,l);
 Snapshot s{};
 sample(w,f.read(RcuModeReg),f.read(GsyncReg),l,s);
 return s;
}
int main() {
 // Sampling refuses any failed or reserved-bit read and copies clean values.
 for(unsigned bad=0;bad<WhitelistCount+2+LncfCount;++bad) {
  Fake f;f.setGoldenShape(3);
  if(bad<WhitelistCount)f.mem[WhitelistReg[bad]]=ReadFailed;
  else if(bad==WhitelistCount)f.mem[RcuModeReg]=ReadFailed;
  else if(bad==WhitelistCount+1)f.mem[GsyncReg]=ReadFailed;
  else f.mem[0xB020+4*(bad-WhitelistCount-2)]=ReadFailed;
  Snapshot s=goldenFrom(f);
  assert(!s.valid);
 }
 {
  Fake f;f.setGoldenShape(3);f.mem[GsyncReg]=0x80000000U;
  assert(!goldenFrom(f).valid);
 }
 {
  Fake f;f.setGoldenShape(5);
  Snapshot s=goldenFrom(f);
  assert(s.valid && s.whitelist[0]==5 && s.rcu==(RcuInit|1) && s.gsync==4 && s.lncf[31]==5*7+31);
 }
 // An unchanged world plans nothing and writes nothing.
 {
  Fake f;f.setGoldenShape(3);Snapshot golden=goldenFrom(f);
  auto r=restore(golden,[&](uint32_t g){return f.read(g);},[&](uint32_t g,uint32_t v){f.write(g,v);});
  assert(!r.declined && r.plan.writes()==0 && r.written==0 && r.verified==0 && r.failed==0);
 }
 // A wiped world plans per register and every write verifies.
 {
  Fake f;f.setGoldenShape(3);Snapshot golden=goldenFrom(f);
  for(unsigned i=0;i<WhitelistCount;++i)f.mem[WhitelistReg[i]]=0xE000;
  f.mem[RcuModeReg]=RcuInit; // bit0 cleared by the reset
  f.mem[GsyncReg]=0;
  for(unsigned i=0;i<LncfCount;++i)f.mem[0xB020+4*i]=0;
  auto r=restore(golden,[&](uint32_t g){return f.read(g);},[&](uint32_t g,uint32_t v){f.write(g,v);});
  assert(!r.declined && r.failed==0);
  assert(r.plan.whitelistMask==(1U<<WhitelistCount)-1);
  assert(r.plan.rcu && r.plan.gsync && r.plan.lncfMask==(LncfCount==32?0xFFFFFFFFU:0));
  assert(r.written==WhitelistCount+2+LncfCount && r.verified==r.written);
  for(unsigned i=0;i<WhitelistCount;++i)assert(f.mem[WhitelistReg[i]]==golden.whitelist[i]);
  assert((f.mem[RcuModeReg]&1)==(golden.rcu&1) && f.mem[RcuModeReg]==(RcuInit|(golden.rcu&1)));
  // A second pass in the repaired world is a no-op.
  auto again=restore(golden,[&](uint32_t g){return f.read(g);},[&](uint32_t g,uint32_t v){f.write(g,v);});
  assert(again.plan.writes()==0 && again.written==0);
 }
 // Gen12 LNCFCMOCS31 is the last dword before GSYNC. Exercise the real
 // startup reader, differential restore and readback against independent offsets.
 {
  Fake f;f.setGoldenShape(3);
  const auto golden=goldenFrom(f);
  f.mem[0xB024]=0;f.mem[0xB09C]=0;
  unsigned writes=0;
  const auto result=restore(golden,[&](uint32_t g){return f.read(g);},
   [&](uint32_t g,uint32_t v){
    assert((g==0xB024 && v==22) || (g==0xB09C && v==52));
    ++writes;f.write(g,v);
   });
  assert(writes==2 && result.verified==2 && result.plan.lncfMask==0x80000002U);
  assert(f.read(0xB0A0)==4);
  f.mem[0xB024]=0;f.mem[0xB09C]=ReadFailed;
  const auto refused=restore(golden,[&](uint32_t g){return f.read(g);},
   [](uint32_t,uint32_t){assert(false && "must reject before the first write");});
  assert(refused.declined && refused.written==0);
 }
 // A write that does not stick is counted as failed, not verified.
 {
  Fake f;f.setGoldenShape(9);Snapshot golden=goldenFrom(f);
  f.mem[WhitelistReg[2]]=0;f.mem[WhitelistReg[4]]=0;
  auto r=restore(golden,[&](uint32_t g){return f.read(g);},[&](uint32_t g,uint32_t v){if(g!=WhitelistReg[2])f.write(g,v);});
  assert(r.written==2 && r.verified==1 && r.failed==1);
 }
 // A failed read declines before writing anything.
 {
  Fake f;f.setGoldenShape(9);Snapshot golden=goldenFrom(f);
  f.mem[0xB03C]=0;f.onesReads=true;
  auto r=restore(golden,[&](uint32_t g){return f.read(g);},[&](uint32_t g,uint32_t v){f.write(g,v);});
  assert(r.declined && r.written==0);
 }
 // A snapshot with reserved GSYNC bits is never restored from.
 {
  Fake f;f.setGoldenShape(9);Snapshot golden=goldenFrom(f);golden.valid=false;
  auto r=restore(golden,[&](uint32_t g){return f.read(g);},[&](uint32_t g,uint32_t v){f.write(g,v);});
  assert(r.declined && r.written==0);
 }
 // RCU_MODE is compared on the CCS-enable bit, not on the whole value.
 {
  Fake f;f.setGoldenShape(4);Snapshot golden=goldenFrom(f);
  f.mem[RcuModeReg]=0x30000; // bit0 matches; other bits differ
  auto r=restore(golden,[&](uint32_t g){return f.read(g);},[&](uint32_t g,uint32_t v){f.write(g,v);});
  assert(!r.plan.rcu && r.written==0);
 }
 // One pass per recovery; no golden or no pending means no pass.
 assert(passWanted(true,true,1) && !passWanted(true,true,0));
 assert(!passWanted(false,true,1) && !passWanted(true,false,1));
}

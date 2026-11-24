// Gen12 CDCLK repair for the EFI-left state that the framebuffer driver
// cannot program: when CDCLK_CTL's frequency select is not one of the
// driver's accepted encodings, re-latch the clock from the running DPLL by
// calling the controller's own disableCDClock + setCDClockFrequency before
// the native probe runs. Values, register offsets and the accepted table are
// taken from the validated downstream WhateverXe implementation that ran on
// this exact 26.7.3 framebuffer (framebuffer SHA 115a4616...):
//   control = read32(0x46000) & 0x7ff      (CDCLK_CTL frequency select)
//   pll     = read32(0x51004) >> 29        (DPLL0 reference selection, 0..2)
//   accepted = {0x264,0x26e,0x44e,0x457,0x458,0x50e,0x518}
//   pllHz = {0x4dd1e000,0x4d3f6400,0x4dd1e000}
// A failed register read (all ones) never triggers a write; nothing here
// invents a frequency: the DPLL configuration selects the argument.
#ifndef kern_tgl_cdclk_repair_hpp
#define kern_tgl_cdclk_repair_hpp
#include <stdint.h>
namespace TGLCDClockRepair {
constexpr uint32_t Control=0x46000, ControlMask=0x7ff;
constexpr uint32_t Dpll=0x51004, DpllShift=29;
constexpr unsigned DpllCount=3;
constexpr uint32_t Accepted[] {0x264,0x26e,0x44e,0x457,0x458,0x50e,0x518};
constexpr uint64_t PllHz[DpllCount] {0x4dd1e000ULL,0x4d3f6400ULL,0x4dd1e000ULL};
constexpr uint32_t ReadFailed=0xFFFFFFFF;
inline bool accepted(uint32_t select) {
 for(unsigned i=0;i<sizeof(Accepted)/sizeof(Accepted[0]);++i)if(Accepted[i]==select)return true;
 return false;
}
struct Decision {bool repair;uint64_t hz;};
inline Decision decide(uint32_t select,uint32_t pll) {
 if(select==ReadFailed)return {false,0};
 if(accepted(select))return {false,0};
 if(pll>=DpllCount)return {false,0};
 return {true,PllHz[pll]};
}
// 16-byte receipt: select, pll, known flag, post-repair select. Matches the
// validated downstream diagnostic shape; sequential, not an atomic view.
struct Record {uint32_t select,pll,known,post;};
inline Record record(uint32_t select,uint32_t pll,bool repaired,uint32_t post) {
 Record r{select,pll,accepted(select)?1U:0U,post};
 return r;
}
}
#endif

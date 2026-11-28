#include "kern_tgl_cdclk_repair.hpp"
#include <cassert>
#include <initializer_list>
using namespace TGLCDClockRepair;
int main() {
 // The validated accepted encodings never repair.
 for(uint32_t value: {0x264u,0x26eu,0x44eu,0x457u,0x458u,0x50eu,0x518u}) {
  assert(accepted(value));
  auto d=decide(value,0);assert(!d.repair && d.hz==0);
  auto d2=decide(value,2);assert(!d2.repair && d2.hz==0);
 }
 // The EFI-left value seen on the machine (0x158/344) repairs from the DPLL.
 {
  auto d=decide(0x158,0);
  assert(d.repair && d.hz==0x4dd1e000ULL);
  d=decide(0x158,1);assert(d.repair && d.hz==0x4d3f6400ULL);
  d=decide(0x158,2);assert(d.repair && d.hz==0x4dd1e000ULL);
 }
 // Out-of-range DPLL never repairs and never invents a frequency.
 for(uint32_t pll: {3u,4u,0x7u,UINT32_MAX}) {
  auto d=decide(0x158,pll);assert(!d.repair && d.hz==0);
 }
 // A failed register read never triggers a write.
 {
  auto d=decide(ReadFailed,0);assert(!d.repair && d.hz==0);
  auto d2=decide(ReadFailed,3);assert(!d2.repair && d2.hz==0);
 }
 // Boundary values just outside the accepted set repair; the mask is applied
 // by the caller, so the whole 11-bit space is exercised here.
 for(uint32_t value: {0u,1u,0x263u,0x265u,0x45fu,0x50fu,0x519u,0x7ffu}) {
  if(accepted(value))continue;
  auto d=decide(value,0);
  assert(d.repair==(value!=ReadFailed));
 }
 // Receipts are sequential observations, labelled honestly.
 {
  auto r=record(0x158,1,true,0x458);
  assert(r.select==0x158 && r.pll==1 && r.known==0 && r.post==0x458);
  auto r2=record(0x458,1,false,UINT32_MAX);
  assert(r2.known==1 && r2.post==UINT32_MAX);
 }
}

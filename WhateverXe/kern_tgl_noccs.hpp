// Intel Gen12 LP PRM Vol14 "SVSM: Dual Context - Invalidate hang": the
// scheduler must keep RCS and CCS from running in parallel. Apple's
// accelerator personality overrides the code default via the
// EnableMultiContext key, so compute contexts run on the CCS against the
// documented restriction (upstream issue #163). Renaming the key makes
// populateAccelConfig read its own default 0; the driver then takes its
// existing "Multi-Context (Compute Command Streamer) Disabled!" path and
// compute runs on the RCS, as on Linux i915 for this generation.
#ifndef kern_tgl_noccs_hpp
#define kern_tgl_noccs_hpp
#include <stddef.h>
#include <stdint.h>
#include <string.h>
namespace TGLNoCCS {
// Same length including the terminating NUL so the rename cannot disturb
// any neighbouring literal in the donor's __cstring section.
constexpr char Key[]="EnableMultiContext";
constexpr char Replacement[]="WEXDisableMultiCtx";
constexpr size_t Length=sizeof(Key);
static_assert(sizeof(Key)==sizeof(Replacement),"key rename must preserve length");
// Offset of the sole standalone key string, or Size when absent, ambiguous
// or truncated. A match must start at a literal boundary; the key includes
// its NUL so no right-hand boundary check is needed.
inline size_t site(const void *base,size_t size) {
 const auto *bytes=static_cast<const uint8_t *>(base);
 size_t found=size;
 if(size<Length)return size;
 for(size_t i=0;i+Length<=size;++i) {
  if(bytes[i]!=Key[0] || memcmp(bytes+i,Key,Length))continue;
  if(i && bytes[i-1])continue;
  if(found!=size)return size;
  found=i;
 }
 return found;
}
}
#endif

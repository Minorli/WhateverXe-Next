#include "kern_tgl_noccs.hpp"
#include <cassert>
#include <cstring>
#include <string>
#include <vector>
int main() {
 using namespace TGLNoCCS;
 static_assert(Length==19,"key length with NUL");
 // Exact standalone key at several offsets, including the very end. A real
 // __cstring literal is preceded by the previous literal's NUL.
 for(size_t front: {size_t(0),size_t(1),size_t(7),size_t(64)}) {
  std::vector<uint8_t> image(front+Length,0x41);
  if(front)image[front-1]=0;
  memcpy(image.data()+front,Key,Length);
  assert(site(image.data(),image.size())==front);
 }
 // An image too small for the key reports no site.
 {
  std::vector<uint8_t> image(Length-1,0);
  memcpy(image.data(),Key,Length-1);
  assert(site(image.data(),image.size())==image.size());
  assert(site(image.data(),0)==0);
 }
 // A second occurrence makes the target ambiguous and must be refused.
 {
  std::vector<uint8_t> image(4*Length,0x55);
  memcpy(image.data()+Length,Key,Length);
  memcpy(image.data()+2*Length+1,Key,Length);
  assert(site(image.data(),image.size())==image.size());
 }
 // A match that starts inside a longer literal is not the personality key.
 {
  std::vector<uint8_t> image(3*Length+4,0);
  memcpy(image.data()+2,Key,Length);
  image[1]='X';
  assert(site(image.data(),image.size())==image.size());
 }
 // The rename preserves the byte length and the NUL terminator.
 {
  std::vector<uint8_t> image(Length+8,0xCC);
  memcpy(image.data()+3,Key,Length);
  image[2]=0;
  const auto at=site(image.data(),image.size());
  assert(at==3);
  memcpy(image.data()+at,Replacement,Length);
  assert(image[at+Length-1]==0);
  assert(memcmp(image.data()+at,Key,Length));
  assert(std::string(reinterpret_cast<char *>(image.data()+at))=="WEXDisableMultiCtx");
  assert(image[at+Length]==0xCC);
 }
 // A NUL-terminated literal directly before the key is a valid boundary.
 {
  std::vector<uint8_t> image(64,0);
  memcpy(image.data()+31,Key,Length);
  image[30]=0;
  assert(site(image.data(),image.size())==31);
 }
}

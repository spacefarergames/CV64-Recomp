#include "common/rt64_hd_foliage_texel.h"
#include <array>
#include <cassert>
#include <cstdio>
using namespace RT64::HD;
int main(){
 std::array<uint8_t,4096> memory{};
 memory[0]=0xf8;memory[1]=1;
 assert((foliageTexel(memory.data(),0,2,0,1,0,0,0,0)==std::array<uint8_t,4>{255,0,0,255}));
 memory[8^4]=0x07;memory[9^4]=0xc1;
 assert((foliageTexel(memory.data(),0,2,0,1,0,0,0,1)==std::array<uint8_t,4>{0,255,0,255}));
 memory.fill(0);memory[0]=10;memory[1]=180;memory[2048]=30;memory[2049]=255;
 assert((foliageTexel(memory.data(),0,3,0,1,0,0,0,0)==std::array<uint8_t,4>{10,180,30,255}));
 memory[12]=40;memory[13]=120;memory[2060]=25;memory[2061]=90;
 assert((foliageTexel(memory.data(),0,3,0,1,0,0,0,1)==std::array<uint8_t,4>{40,120,25,90}));
 memory.fill(0);memory[0]=0x20;memory[2048+18*8]=0x07;memory[2049+18*8]=0xc1;
 assert((foliageTexel(memory.data(),2,0,0,1,1,0x8000,0,0)==std::array<uint8_t,4>{0,255,0,255}));
 memory[2048+18*8]=100;memory[2049+18*8]=77;
 assert((foliageTexel(memory.data(),2,0,0,1,1,0xc000,0,0)==std::array<uint8_t,4>{100,100,100,77}));
 memory[0]=0x8f;
 assert((foliageTexel(memory.data(),3,1,0,1,0,0,0,0)==std::array<uint8_t,4>{136,136,136,255}));
 assert((foliageTexel(memory.data(),3,0,0,1,0,0,1,0)==std::array<uint8_t,4>{255,255,255,255}));
 memory[0]=70;memory[1]=20;
 assert((foliageTexel(memory.data(),3,2,0,1,0,0,0,0)==std::array<uint8_t,4>{70,70,70,20}));
 assert(foliageTexel(memory.data(),1,2,0,1,0,0,0,0)[3]==0);
 assert(foliageGreenPixel(40,100,25)&&!foliageGreenPixel(100,65,30)&&!foliageGreenPixel(90,90,90));
 assert(!foliageActorOwner(0)&&!foliageActorOwner(6)&&!foliageActorOwner(0x175));
 assert(foliageActorOwner(0x70)&&foliageActorOwner(0x80)&&foliageActorOwner(0x128));
 puts("Foliage texels PASS: RGBA16/32, odd rows, CI4 palettes, IA coverage, green mask and actor exclusion");
}

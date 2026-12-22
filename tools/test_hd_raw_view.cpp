#include "common/rt64_raw_view.h"
#include <cassert>
#include <cstdio>
struct Tile {unsigned fmt=2,siz=0,line=16,tmem=0,palette=1,cms=2,cmt=2,masks=0,maskt=0,shifts=0,shiftt=0,uls=0,ult=0,lrs=1024,lrt=64;};
int main(){Tile t;auto key=RT64::rawTextureViewHash(0x005d382e2a757131ull,257,17,0x8000,t);assert(key==0x151f6ba86c4d994aull);t.palette=2;assert(RT64::rawTextureViewHash(0x005d382e2a757131ull,257,17,0x8000,t)==0x72dab3d592a57511ull);t.palette=1;assert(RT64::rawTextureViewHash(0x005d382e2a757131ull,256,17,0x8000,t)!=key);puts("Raw view context/palette/size separation and Python identity parity PASS");}

// Sons du compte a rebours : duree, crete, fin sans clic. Lit la forme d'onde dans le zip donne.
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, s) _aligned_malloc(s, a)
#endif
extern "C"{
#include "../chips/chips_common.h"
#include "../chips/z80.h"
#include "../chips/clk.h"
#include "../chips/mem.h"
#define NAMCO_PACMAN
#include "../chips/namco.h"
}
#include "../roms.h"
#include "../bruits.h"
int main(){uint8_t rom[256];for(int i=0;i<256;i++)rom[i]=(uint8_t)(7.5+7*std::sin(i%32*6.2832/32));int bad=0;
 for(int go=0;go<2;go++){auto n=go?Bruits::join(Bruits::note(660,4,0),Bruits::note(880,14,0)):Bruits::note(440,9,0);auto dry=Bruits::render(rom,n,1,1,.5,.35);auto s=Bruits::hall(dry,.9f,go?.9f:.55f);
  auto crest=[&](size_t a,size_t b){int t=0;for(size_t i=a*88;i<b*88&&i<s.size();i++)t=std::max(t,std::abs((int)s[i]));return t;};int len=(int)(s.size()/88);
  printf("%s : %d ms, crete %d, 100-150 ms %d, 300-350 %d, 500-550 %d, 10 dernieres ms %d\n",go?"reprise":"compte",len,crest(0,len),crest(100,150),crest(300,350),crest(500,550),crest(len-10,len));if(crest(0,len)>32000||crest(len-10,len)>400||!crest(300,350))bad=1;}
 return bad;}

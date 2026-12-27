// Ecoute les bruits du jeu avec la vraie ROM (lue sur place) et note les sprites du premier intermede. N'affiche que du texte.
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, s) _aligned_malloc(s, a)
#endif
#include <set>
#include <string>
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
static Bytes r[10];static Game G;
int main(int c,char**v){FILE*f=fopen(v[1],"rb");Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,c<3);if(!e.empty())return puts(e.c_str()),1;
 namco_t*M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);if(!G.boot(M))return puts("demarrage rate"),1;Bruits B(G);
 struct{const char*n;int cell,bit;}L[]={{"pastille 1",0x4EBC,1},{"pastille 2",0x4EBC,2},{"fruit",0x4EBC,4},{"fantome",0x4EBC,8},{"mort",0x4EBC,16},{"fin mort",0x4EBC,32},{"vie",0x4E9C,1},{"piece",0x4E9C,2}};
 for(auto&q:L){auto n=B.listen(q.cell,q.bit);printf("%-10s %3zu images :",q.n,n.size());for(size_t i=0;i<n.size();i+=std::max<size_t>(1,n.size()/8)){auto&t=n[i];int b=0;for(int j=1;j<3;j++)if(t.vol[j]>t.vol[b])b=j;printf(" v%d o%d %.0fHz/%d",b,t.wave[b],t.freq[b]*96000./1048576,t.vol[b]);}puts("");}
 Sounds S;S.make(r[8].data());B.fill(S,r[8].data());for(int i=0;i<=Sounds::COUNT;i++){auto&p=i<Sounds::COUNT?S.pcm[i]:S.other;int m=0;double s=0;for(int x:p){m=std::max(m,abs(x));s+=(double)x*x;}printf("%-10ls %4zu ms crete %d moyenne %.0f\n",i<Sounds::COUNT?Sounds::file(i):L"autre",p.size()/2*1000/44100,m,sqrt(s/std::max<size_t>(1,p.size())));}
 printf("ROM remise %d\n",!memcmp(M->rom_cpu,G.rom,sizeof G.rom));if(c>2)return 0;
 printf("partie %d\n",G.start(1,false));for(int i=0;i<900&&!(G.ram(0x4E00)==3&&G.ram(0x4E04)==3);i++)namco_exec(M,16500);
 G.ram(0x4E13)=1;G.ram(0x4E0E)=244;std::string was;for(int i=0;i<1500;i++){namco_exec(M,16500);if(G.ram(0x4E04)<0x20&&i<500&&G.ram(0x4E04)<0x10)continue;std::string o;char b[40];for(int s=1;s<7;s++){int code=G.ram(0x4FF0+s*2),col=G.ram(0x4FF1+s*2),x=M->sprite_coords[s*2],y=M->sprite_coords[s*2+1];if(!col||x<8)continue;snprintf(b,40," [%02x%s%s c%02x %d,%d]",code>>2,code&1?"v":"",code&2?"h":"",col,x,y);o+=b;}
  if(i%24==0||(i>700&&i<740))printf("%d st%02x%s\n",i,G.ram(0x4E04),o.c_str());}
}

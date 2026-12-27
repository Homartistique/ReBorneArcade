// Le record ecrit par setHigh doit s'afficher comme celui que la borne ecrit elle-meme. Lit le zip sur place.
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
#include "../game.h"
static Bytes r[10];static Game G;
int main(int c,char**v){FILE*f=fopen(v[1],"rb");if(!f)return 1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);load_zip(z,r,true);
 namco_t*M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);if(!G.boot(M))return puts("demarrage rate"),1;int bad=0;
 for(int from:{0,50,100,12340}){G.load(*G.pristine);G.start(1,false);G.setHigh(from);uint8_t want[8];memcpy(want,&G.vram(0x43EC),8);bool same=true;
  for(int i=0;i<900;i++){namco_exec(M,16500);if(G.high()==from)same&=!memcmp(want,&G.vram(0x43EC),8);}
  int now=G.high(),score=G.score(0);uint8_t rom[8],me[8];memcpy(rom,&G.vram(0x43EC),8);G.setHigh(now);memcpy(me,&G.vram(0x43EC),8);bool ok=!memcmp(rom,me,8)&&same&&now==(score>from?score:from);bad+=!ok;printf("%s depart %d, points %d, record %d, affichage",ok?"ok  ":"RATE",from,score,now);for(int i=7;i>=0;i--)printf(" %02x/%02x",rom[i],me[i]);puts("");}
 printf("%d echec(s)\n",bad);return bad;}

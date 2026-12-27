// Evenements du neon et lecture des murs, avec la vraie borne : fantome, fruit, fin de niveau, mort, et personne dans un mur. Lit le zip sur place.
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
#include "../neon.h"
static Bytes r[10];static Game G;
int main(int c,char**v){FILE*f=fopen(v[1],"rb");if(!f)return 1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);load_zip(z,r,true);
 namco_t*M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);if(!G.boot(M))return puts("demarrage rate"),1;int bad=0;
 G.load(*G.pristine);G.start(1,false);for(int i=0;i<400&&G.ram(0x4E04)!=3;i++)namco_exec(M,16500);
 int forced=0,wrong=0,inWall=0,seen=0;unsigned rnd=7;int before[6]={};int ghosts=0,fruits=0,levels=0,charges=0,deaths=0,st=-1,eat=0,fx=0,die=0,score=0;static uint32_t img[224*288];
 int walls=0;for(int y=2;y<34;y++){for(int x=0;x<28;x++){bool w=Neon::wall(M,x,y);walls+=w;putchar(w?'#':'.');}puts("");}
 for(int i=0;i<40000;i++){static Neon N;N.power=2;size_t L0=N.lights.size(),K0=N.rims.size();
  if(i%7==0){rnd=rnd*1103515245+12345;namco_input_clear(M,~0u);uint32_t dir[4]={NAMCO_INPUT_P1_UP,NAMCO_INPUT_P1_DOWN,NAMCO_INPUT_P1_LEFT,NAMCO_INPUT_P1_RIGHT};namco_input_set(M,dir[rnd>>16&3]);}
  G.ram(0x4E14)=3;if(i%9000==4000)G.ram(0x4E0E)=0x45;if(i%9000==8000)G.ram(0x4E0E)=0xF3;
  int T=i%1500;bool play=G.ram(0x4E04)==3&&!G.ram(0x4DA5);if(play&&T==600){G.ram(0x4DA6)=1;for(int k=0;k<4;k++)G.ram(0x4DA7+k)=1;G.ram(0x4DCB)=0x68;G.ram(0x4DCC)=1;G.ram(0x4DD0)=0;}
  if(play&&(T==700||T==760)&&G.ram(0x4DA7)){for(int k:{0,1}){G.ram(0x4D08+k)=G.ram(0x4D00+k);G.ram(0x4D39+k)=G.ram(0x4D31+k);}forced++;}
  if(play&&G.ram(0x4DD4)&&G.ram(0x4DD2)&&i%40==0){G.ram(0x4D08)=G.ram(0x4DD2);G.ram(0x4D09)=G.ram(0x4DD3);}
  namco_exec(M,16500);N.watch(G,1/60.f);int s=G.ram(0x4E04),e=G.ram(0x4DA4),f=G.ram(0x4EBC),d=G.ram(0x4DA5),q=G.score(0);
  if(G.ram(0x4E00)!=3)break;
  if(s==3&&!d)for(int k=0;k<5;k++){int y=G.ram(k<4?0x4D00+2*k:0x4D08),x=G.ram(k<4?0x4D01+2*k:0x4D09);int c=(int)(Neon::X(x))/8,r=(int)(Neon::Y(y))/8;seen++;if(Neon::wall(M,c,r)&&!(c>=10&&c<18&&r>=15&&r<20)){if(inWall++<5)printf("mur ? perso %d en %d,%d (memoire y %d x %d)\n",k,c,r,y,x);}}
  if(N.lights.size()>L0&&N.lights[L0].rgb==0x3A78FF){ghosts++;if(q<=score&&ghosts<9)printf("eclair fantome, serie %d, points %d puis %d\n",G.ram(0x4DD0),score,q);if(d)wrong++;}if(N.lights.size()>L0&&N.lights.back().rgb==N.accent)charges++;
  if((f&4)&&!(fx&4)){fruits++;printf("bruit fruit : +%d points, pac en %d,%d\n",q-score,G.ram(0x4D09),G.ram(0x4D08));}if(d&&!die)deaths++;if(s!=st&&s==0x0C)levels++;
  if(i%50==0){for(auto&p:img)p=0x2121FF;N.tint(img,M);}st=s;eat=e;fx=f;die=d;score=q;}
 printf("cases : maison %02x, dehors %02x, ligne 2 %02x ; provoques %d, eclairs a tort %d\n",M->video_ram[0x40+(27-13)*32+15],M->video_ram[0x40+(27-1)*32+9],M->video_ram[0x40+(27-13)*32],forced,wrong);printf("murs %d cases ; fantomes %d, fruits %d, niveaux %d, pastilles %d, morts %d ; dans un mur %d / %d\n",walls,ghosts,fruits,levels,charges,deaths,inWall,seen);return inWall!=0;}

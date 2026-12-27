// Compare le sprite calcule pour chaque joueur a celui que la borne choisit et affiche. Lit le zip sur place.
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, s) _aligned_malloc(s, a)
#endif
#include <random>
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
static Bytes r[10];static namco_t*M;
struct Bot{std::mt19937 g;uint8_t d=2;int t=0;uint8_t go(){if(t--<=0){t=5+g()%30;d=1<<(g()%4);}return d;}};
static void play(bool swapRoles){Game G;G.boot(M);G.start(1,false,true);Bot a,b;b.g.seed(9);long n[4]={},bad=0,badPos=0,ghostTag=0,pow=0,twice=0,seen=0;int seenDir=0;
 for(int i=0;i<60*150;i++){if(G.ram(0x4E04)==3){G.ram(0x4E14)=3;if(i%900==400){for(int k=0;k<5;k++)G.ram(0x4DA6+k)=1;G.ram(0x4DCB)=0;G.ram(0x4DCC)=1;}}
  G.duoFrame(a.go(),b.go());
  // le joueur en memoire apres l'image precedente : la borne vient d'ecrire son sprite dans les registres
  int slot=0;for(int k=1;k<7;k++)if(M->main_ram[0x3F0+k*2+1]==9)slot=k;
  bool normal=M->hide_pac;auto&h=G.duo.s.shown[0];
  if(normal&&slot&&h.on&&!G.duo.s.swapped){seen++;if(slot!=5)pow++;int dir=G.ram(0x4D30);n[dir&3]++;seenDir|=1<<dir;
   if(M->main_ram[0x3F0+slot*2]!=h.shape&&bad++<5)printf(" ecart image %d : borne %02x, calcul %02x, dir %d\n",i,M->main_ram[0x3F0+slot*2],h.shape,dir);if(M->sprite_coords[slot*2]!=(uint8_t)(h.x+7)||M->sprite_coords[slot*2+1]!=(uint8_t)(8-h.y))badPos++;}
  G.duo.draw();
  // chaque joueur affiche une fois, dans sa couleur, a sa place
  if(normal&&G.duo.s.shown[0].on&&G.duo.s.shown[1].on){int c=0;for(int y=0;y<224;y++)for(int x=0;x<288;x++)c+=(M->fb[y*512+x]&0x20)!=0;if((c<40||c>200)&&twice++<5)printf(" image %d : %d pixels verts, positions %d,%d %d,%d etat %02x\n",i,c,G.duo.s.shown[0].y,G.duo.s.shown[0].x,G.duo.s.shown[1].y,G.duo.s.shown[1].x,G.ram(0x4E04));}
  for(int y=0;y<224;y++)for(int x=0;x<288;x++){uint8_t v=M->fb[y*512+x];if((v&0x20)&&(v&31)!=9)ghostTag++;}
 }
 printf("images comparees %ld (droite %ld bas %ld gauche %ld haut %ld), pendant un power-up %ld\n sprites differents %ld, positions differentes %ld, pixels verts hors Pac-Man %ld, images avec un vert manquant ou double %ld\n",seen,n[0],n[1],n[2],n[3],pow,bad,badPos,ghostTag,twice);}
int main(int c,char**v){FILE*f=fopen(v[1],"rb");if(!f)return puts("zip absent"),1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,true);if(!e.empty())return puts(e.c_str()),1;
 M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);play(false);}

// Duree des sons et des arrets sur image a 75, 100 et 125 %, en temps reel.
#define _CRT_RAND_S
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, s) _aligned_malloc(s, a)
#endif
#include <deque>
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
#include "../online.h"
#include <unistd.h>
static Bytes r[10];
static void make(Game&G){namco_t*M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);if(!G.boot(M)){puts("demarrage rate");exit(1);}M->no_video=true;}
struct Bot{std::mt19937 g;uint8_t d=2;int t=0;uint8_t go(){if(t--<=0){t=5+g()%30;d=1<<(g()%4);}return d;}};
static int px(Game&G,int p,int a){return p==G.duo.s.swapped?G.ram(0x4D08+a):G.duo.s.other[a];}

// Un fantome bleu pose sur un joueur : le jeu ne doit pas s'arreter, les points s'affichent et le son se termine.
static void eat(double sp){static Game G;static bool one=false;if(!one){one=true;make(G);}G.load(*G.pristine);G.setSpeed(sp);G.start(1,false,true);Bot a,b;b.g.seed(99);int n=0,shown=0,drawn=0,hid=0,moved=0,longest=0,run=0,still=0;double snd=0;int py=0,px0=0;
 for(int i=0;i<9000;i++){int st=G.ram(0x4E04);bool set=false;if(st==3){G.ram(0x4E14)=3;if(i%200==50&&!G.duo.s.swapped&&G.ram(0x4DAC)==0){for(int k=0;k<5;k++)G.ram(0x4DA6+k)=1;G.ram(0x4DCB)=0x40;G.ram(0x4DCC)=1;int p=(i/200)&1;for(int k=0;k<2;k++){G.ram(0x4D00+k)=px(G,p,k);G.ram(0x4D31+k)=p?G.duo.s.other[2+k]:G.ram(0x4D39+k);G.ram(0x4D0A+k)=G.ram(0x4D31+k);}}}
  int was=G.duo.s.pop.left;G.duoFrame(a.go(),b.go());auto&P=G.duo.s.pop;if(P.left==50&&was!=50){n++;if(n<4)printf("  points : sprite %02x couleur %02x, a %d,%d du joueur\n",P.shape>>2,P.color,std::min(abs(P.y-px(G,0,0)),abs(P.y-px(G,1,0))),std::min(abs(P.x-px(G,0,1)),abs(P.x-px(G,1,1))));}
  if(P.left>0){shown++;if(!G.duo.s.shown[0].on||!G.duo.s.shown[1].on)hid++;int y=px(G,0,0),x=px(G,0,1);if(y!=py||x!=px0)moved++;py=y;px0=x;if(G.m->sound.voice[2].volume||G.m->sound.voice[1].volume||G.m->sound.voice[0].volume)snd+=16.5/G.rate();
   if(P.left==40){G.m->no_video=false;namco_decode(G.m);static uint8_t A[sizeof G.m->fb];memcpy(A,G.m->fb,sizeof A);auto k=P;P.left=0;G.duo.draw();static uint8_t B[sizeof A];memcpy(B,G.m->fb,sizeof B);P=k;namco_decode(G.m);G.duo.draw();int d=0;for(size_t q=0;q<sizeof A;q++)d+=B[q]!=G.m->fb[q];drawn+=d;G.m->no_video=true;}}
  if(G.duo.eating()){run++;if(run>longest)longest=run;}else run=0;}
 printf("fantomes manges a deux, %3.0f %% : %d, arret le plus long %d image, points affiches %d images, joueur cache %d, joueur 1 en mouvement %d, pixels des points %d par fantome\n",sp*100,n,longest,shown,hid,moved,n?drawn/n:0);}
int main(int c,char**v){FILE*f=fopen(v[1],"rb");Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);load_zip(z,r,true);static Game G;make(G);
 auto hash=[&]{uint32_t h=0;for(auto&q:G.m->sound.voice)h=h*31+q.frequency*(q.volume?1:0)+q.volume;return h;};
 for(double q:{1.,1.25})eat(q);
 for(int duo=0;duo<2;duo++)for(double sp:{.75,1.,1.25}){G.load(*G.pristine);G.setSpeed(sp);G.start(1,false,duo);Bot x,y;x.g.seed(11);y.g.seed(3);
  double t=0,music=0,freeze=0,death0=0,siren=0;int deaths=0,eats=0,stopF=0,maxStop=0,siChg=0;bool dead=false;double eatT=0,eat0=0;bool eat=false;uint32_t last=0;double tot=0,anim=0,ready=0;
  for(int i=0;i<30000&&!G.over();i++){double rt=16.5/G.rate();if(duo)G.duoFrame(x.go(),y.go());else{G.apply();namco_input_clear(G.m,~0u);namco_input_set(G.m,x.go());namco_exec(G.m,16500);}t+=rt;
   if(G.ram(0x4ECC)&&t<9000)music=t;uint32_t h=hash();bool play=G.ram(0x4E00)==3&&G.ram(0x4E04)==3&&!G.ram(0x4DA5)&&!G.ram(0x4DA4);if(play&&t>9000){siren+=rt;siChg+=h!=last;}last=h;
   bool d=G.ram(0x4E00)==3&&(G.ram(0x4DA5)||G.ram(0x4E04)==10);if(d&&!dead){death0=t;deaths++;}if(d&&G.ram(0x4DA5)>=6&&h)anim+=rt;if(!d&&dead)tot+=t-death0;dead=d;
   bool e=G.ram(0x4DA4)&&!G.ram(0x4DA5);if(e&&!eat){eats++;eat0=t;}if(e)stopF++;if(!e&&eat)eatT+=t-eat0;eat=e;if(G.duo.s.pop.left==50)maxStop++;}
  printf("%s %3.0f %% : musique %.0f ms, sirene %.1f changements/s, morts %d : %.0f ms chacune dont son %.0f ms, fantomes %d arret %.0f ms, images figees %d, points affiches %d\n",duo?"a deux":"solo  ",sp*100,music,siChg*1000/siren,deaths,tot/std::max(1,deaths),anim/std::max(1,deaths),eats,eatT/std::max(1,eats),stopF,maxStop);}}

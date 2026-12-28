// Vraie ROM, lue sur place : demo pacman.zip. Un niveau enregistre se rejoue a l'identique sur une borne neuve ; statistiques ; depart a un niveau choisi.
#define _CRT_RAND_S
#include <cstdio>
#include <cstdlib>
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
#include "../demo.h"
#include "../progress.h"
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, s) _aligned_malloc(s, a)
#endif
static Bytes r[10];static int bad=0;static void ck(const char*what,bool ok){printf("  %s : %s\n",ok?"ok":"RATE",what);bad+=!ok;}
static void make(Game&G){namco_t*M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);if(!G.boot(M)){puts("demarrage rate");exit(1);}M->no_video=true;}
struct Bot{std::mt19937 g;uint8_t d=2;int t=0;uint8_t go(){if(t--<=0){t=5+g()%30;d=1<<(g()%4);}return d;}};
static uint64_t mark(Game&G){uint64_t h=1469598103934665603ull;auto add=[&](const uint8_t*p,int n){while(n--)h=(h^*p++)*1099511628211ull;};add(G.m->main_ram,0x3F0);add(G.m->video_ram,0x400);add(G.m->color_ram,0x400);return h;}
// Joue avec un robot. Pour finir vite, on declare a un pas donne que 243 pastilles sont mangees ; la relecture fait la meme chose au meme pas.
static void round(int level,bool easy,double speed,int seed){Game G;make(G);G.load(*G.pristine);G.setSpeed(speed);G.start(1,easy,false,nullptr,level);Recorder R;R.reset();Progress P;P.begin();Bot b;b.g.seed(seed);uint8_t a=0;int n=0,from=-1,poke=25000+seed*37,dead=0,wasDead=0,dots=0;bool ok=false;double clock=0;
 for(;n<400000&&!ok&&!G.over();n++){if(n%7==0)a=b.go();const double real=1/G.rate()/1000;ok=R.step(G,a);if(R.live&&from<0)from=n;if(from>=0&&!ok)clock+=n>from?real:0;P.watch(G,real);const int d=G.ram(0x4DA5)!=0;dead+=d&&!wasDead;wasDead=d;G.ram(0x4E14)=3;if(from>=0&&n==from+poke){dots=G.ram(0x4E0E);G.ram(0x4E0E)=0xF3;}}
 char name[96];snprintf(name,sizeof name,"niveau %d %s %.0f %%, %d vies perdues",level,easy?"facile":"normale",speed*100,dead);if(!ok){ck((std::string(name)+" : niveau fini").c_str(),false);return;}
 ck((std::string(name)+" : bon depart").c_str(),R.demo.head.level==level&&G.level()==level);const uint64_t end=mark(G);auto file=R.demo.pack();Demo D;ck("  fichier relu",D.unpack(file));auto broken=file;broken[900]^=1;Demo X;ck("  fichier abime refuse",!X.unpack(broken));broken=file;broken.pop_back();ck("  fichier coupe refuse",!X.unpack(broken));
 Game F;make(F);Player S;S.start(F,D);int k=0;bool same=false;while(S.on){S.step(F);if(k==0||k<=poke-0){F.ram(0x4E14)=3;}else F.ram(0x4E14)=3;if(k==poke-1)F.ram(0x4E0E)=0xF3;k++;if(F.ram(0x4E04)==0x0C&&!same)same=mark(F)==end;}
 ck("  meme temps au meme pas",S.right);ck("  meme memoire a la fin",same);printf("     %s, fichier de %d octets, pastilles comptees %d (borne %d), fantomes %d, vies %d, %d s\n",std::to_string(D.head.ms/1000.).c_str(),(int)file.size(),P.count[Progress::DOTS],dots,P.count[Progress::GHOSTS],P.count[Progress::LOST],P.count[Progress::SECONDS]);}
int main(int c,char**v){setvbuf(stdout,0,_IONBF,0);if(c<2)return 1;FILE*f=fopen(v[1],"rb");if(!f)return puts("zip absent"),1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,true);if(!e.empty())return puts(e.c_str()),1;
 round(1,false,1,1);round(1,true,1.25,2);round(3,false,.75,3);round(6,true,1,4);round(21,false,1.25,5);round(255,false,1,6);
 {Game G;make(G);G.start(1,false,false,nullptr,256);for(int i=0;i<20000&&G.ram(0x4E04)!=3;i++)G.tick(0);int n=0;for(int i=0x40;i<0x3C0;i++)n+=G.m->video_ram[i]==0x10||G.m->video_ram[i]==0x14;ck("depart au 256, avec son bug",G.level()==256&&n<200);G.load(*G.pristine);G.start(1,false);for(int i=0;i<20000&&G.ram(0x4E04)!=3;i++)G.tick(0);ck("puis partie normale au niveau 1",G.level()==1&&!G.first);}
 printf(bad?"%d defaut(s)\n":"tout est bon\n",bad);return bad!=0;}

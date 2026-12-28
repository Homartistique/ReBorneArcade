// Sur le meme PC : enchainer une partie a deux avec reglages, puis une partie solo, et la jauge de la super-pastille. Vraie ROM, lue sur place : local pacman.zip.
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
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, s) _aligned_malloc(s, a)
#endif
static Bytes r[10];static int bad=0;static void ck(const char*what,bool ok){if(!ok){bad++;printf("  RATE : %s\n",what);}}
static void make(Game&G){namco_t*M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);if(!G.boot(M)){puts("demarrage rate");exit(1);}M->no_video=true;}
struct Bot{std::mt19937 g;uint8_t d=2;int t=0;uint8_t go(){if(t--<=0){t=5+g()%30;d=1<<(g()%4);}return d;}};

static uint64_t mark(Game&G){uint64_t h=1469598103934665603ull;for(int i=0;i<0x3C0;i++)h=(h^G.m->main_ram[i])*1099511628211ull;for(int i=0;i<1024;i++)h=(h^G.m->video_ram[i])*1099511628211ull;for(int i=0;i<0x4000;i++)h=(h^G.m->rom_cpu[i])*1099511628211ull;return h;}
static void leave(Game&G){Game::Record r=G.record();G.load(*G.pristine);G.setRecord(r);}
// Comme le programme : borne neuve, partie a deux jusqu'au bout, retour au menu, puis solo.
static void chain(Rules q,bool easy,bool quit){static Game F;static bool made=false;if(!made)make(F),made=true;Game G;make(G);G.load(*G.pristine);G.start(1,easy&&q.mode==Rules::NORMAL,true,&q);Bot a,b;bool end=false;int n=0;
 for(;n<60*1500&&!end;n++){if(quit&&n==2000)break;G.duoFrame(a.go(),b.go());end=G.over();}ck("la partie finit",quit||end);const int s0=G.result(0),s1=G.result(1);
 if(quit)G.abort();else leave(G);ck("retour au menu",G.ram(0x4E00)==Game::ATTRACT&&!G.duo.s.on);
 F.load(*F.pristine);for(auto*g:{&G,&F}){g->setSpeed(1);g->start(1,false);g->setHigh(0);}ck("trois vies",G.ram(0x4E6F)==3);ck("niveau 1",G.ram(0x4E13)==0);ck("difficulte",G.ram(0x4E73)==F.ram(0x4E73)&&G.ram(0x4E74)==F.ram(0x4E74));ck("programme d'origine",!memcmp(G.m->rom_cpu,F.m->rom_cpu,0x4000));
 if(!quit)ck("solo identique a une borne neuve",mark(G)==mark(F));printf(" mode %d %s : %d images, resultat %d-%d, puis solo ok\n",q.mode,quit?"abandonne":"finie",n,s0,s1);}
// Jauge : 4DCB part de 4DBD, descend sans remonter et finit avec l'effet.
static void gauge(int level,bool easy,bool duo){Game G;make(G);Rules q;q.level=level;G.start(1,easy,duo,duo?&q:nullptr);int turn=0;auto one=[&]{const uint8_t a=turn++/8&1?1:8;if(duo)G.duoFrame(a,0);else{namco_input_clear(G.m,~0u);G.m->in0|=Duo::stick(a);namco_exec(G.m,16500);}};for(int i=0;i<60*20&&G.ram(0x4E04)!=3;i++)one();for(int i=0;i<30;i++)one();
 /* un joueur est pose sur une super-pastille */const int c=0x64;if(duo)G.duo.use(false);G.ram(0x4D39)=(c-0x40)%32+0x20;G.ram(0x4D3A)=(c-0x40)/32+0x20;G.ram(0x4D08)=((c-0x40)%32<<3)+4;G.ram(0x4D09)=(((c-0x40)/32+2)<<3)+4;int first=0,last=0,n=0,up=0,total=0,flash=0;
 for(int i=0;i<60*30;i++){one();if(!G.ram(0x4DA6)||G.ram(0x4DA5)||G.ram(0x4E04)!=3){if(n)break;continue;}int l=G.ram(0x4DCB)|G.ram(0x4DCC)<<8;if(!n++){first=l;total=G.ram(0x4DBD)|G.ram(0x4DBE)<<8;}else if(l>last)up++;last=l;flash+=l<256&&l&32;}
 printf(" niveau %d %s%s : duree %d, jauge de %d a %d en %d images (%.1f s), clignote %d\n",level,easy?"facile":"normale",duo?" a deux":"",total,first,last,n,n/60.6,flash);if(total>=60){ck("part pleine",first<=total&&first>=total*95/100);ck("ne remonte pas",!up);}}
int main(int c,char**v){setvbuf(stdout,0,_IONBF,0);if(c<2)return 1;FILE*f=fopen(v[1],"rb");if(!f)return puts("zip absent"),1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,true);if(!e.empty())return puts(e.c_str()),1;
 puts("== jauge");gauge(1,false,false);gauge(1,true,false);gauge(1,false,true);gauge(5,false,true);gauge(5,true,true);gauge(17,false,true);
 puts("== enchainements");Rules n;n.lives=1;n.level=3;chain(n,true,false);chain(n,false,true);Rules w;w.mode=1;w.rounds[1]=2;chain(w,true,false);chain(w,false,true);Rules d;d.mode=2;d.rounds[2]=3;chain(d,true,false);chain(d,false,true);
 printf(bad?"%d defaut(s)\n":"tout est bon\n",bad);return bad!=0;}

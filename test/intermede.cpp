// Passer un intermede : seul, a deux, puis en ligne avec retard et pertes. Vraie ROM, lue sur place : intermede pacman.zip.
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
struct Pkt{double at;std::vector<uint8_t>b;};

// Amene la partie juste avant la fin du niveau, puis compare le niveau suivant selon que l'intermede est passe (au bout de wait images) ou non.
struct End{uint8_t video[2048];int at,lives,lv,scene;bool ok;uint8_t pos[10],step[3];};
static End play(int level,bool duo,int wait){static Game G;static bool made=false;if(!made)make(G),made=true;G.load(*G.pristine);Rules q;q.level=duo?level:1;G.start(1,false,duo,duo?&q:nullptr);End e{};uint8_t bits=0;auto one=[&]{if(duo)G.duoFrame(bits,bits);else namco_exec(G.m,16700);bits=0;};
 for(int i=0;i<60*20&&G.ram(0x4E04)!=3;i++)one();if(!duo)G.ram(0x4E13)=level-1;G.ram(0x4E0E)=0xF4;int seen=0,i=0;bool ended=false;for(;i<60*40;i++){one();if(G.scene()&&seen++==wait){if(duo)bits=Game::SKIP;else G.skipScene();}if(G.ram(0x4E04)==0x23)ended=true;if(ended&&G.ram(0x4E04)==3)break;}
 e.ok=ended;e.at=i;e.scene=seen;for(int a=0;a<3;a++)e.step[a]=G.ram(0x4E06+a);e.lives=G.ram(0x4E14);e.lv=G.ram(0x4E13);memcpy(e.video,G.m->video_ram,1024);memcpy(e.video+1024,G.m->color_ram,1024);memcpy(e.pos,&G.ram(0x4D00),10);
 for(int k=0;k<1200;k++)one();e.ok&=G.ram(0x4E00)==3;for(int a=0;a<3;a++)e.ok&=!G.ram(0x4E06+a);return e;}
static void solo(int level,bool duo){End n=play(level,duo,1<<20);for(int w:{0,1,7,25,60,130,220,300,400,470}){End e=play(level,duo,w);if(w>=n.scene)continue;int d=0;for(int i=0;i<2048;i++)d+=e.video[i]!=n.video[i];ck("niveau suivant",e.ok&&e.lv==n.lv&&e.lives==n.lives);ck("meme ecran",d<=4);ck("memes places",!memcmp(e.pos,n.pos,10));ck("etapes a zero",!(e.step[0]|e.step[1]|e.step[2]));ck("intermede raccourci",e.scene<=w+2);if(d>4||e.scene>w+2)printf("   attente %d : %d cases, scene %d\n",w,d,e.scene);}
 printf(" niveau %d %s : intermede de %d images, passe a 10 moments\n",level,duo?"a deux":"seul",n.scene);}
// votes : 1 l'hote, 2 l'invite, 3 les deux.
static void net(int votes,double lat,double loss,int seed){Game A,B;make(A);make(B);Rules q;q.level=2;A.start(1,false,true,&q);B.start(1,false,true,&q);A.m->rom_cpu[0x08E2]=B.m->rom_cpu[0x08E2]=24;Session S(&A,0),T(&B,1);Session*s[2]={&S,&T};std::mt19937 g(seed);auto U=[&]{return g()/4294967296.0;};std::vector<Pkt>w[2];Bot x,y;x.g.seed(seed);y.g.seed(seed+1);S.delay=T.delay=2;double f[2]={};int sc[2]={},scenes=0,longest=0,run=0;
 for(int i=0;i<60*70;i++){double t=i*16.5;for(int k=0;k<2;k++){auto&q=w[k];for(size_t j=0;j<q.size();)if(q[j].at<=t){s[k]->read(q[j].b.data(),(int)q[j].b.size(),lat/16.5);q.erase(q.begin()+j);}else j++;}
  for(int k=0;k<2;k++){Game&G=k?B:A;sc[k]=G.scene()?sc[k]+1:0;if(sc[k]==(k?70:30)&&votes>>k&1)s[k]->pass();}if(A.scene()){if(!run)scenes++;longest=std::max(longest,++run);}else run=0;
  for(int k=0;k<2;k++){f[k]+=s[k]->pace();while(f[k]>=1){f[k]-=1;if(!s[k]->step((k?y:x).go()))break;}std::vector<uint8_t>b;s[k]->write(b);if(U()>=loss)w[!k].push_back({t+lat+U()*20,b});}}
 for(int i=0;i<40;i++)for(int k=0;k<2;k++){std::vector<uint8_t>b;s[k]->write(b);s[!k]->read(b.data(),(int)b.size(),1);}S.replay();T.replay();while(S.frame<T.frame)if(!S.step(0))break;while(T.frame<S.frame)if(!T.step(0))break;
 for(int k=0;k<2;k++){std::vector<uint8_t>b;S.write(b);T.read(b.data(),(int)b.size(),1);b.clear();T.write(b);S.read(b.data(),(int)b.size(),1);S.replay();T.replay();}
 bool same=S.frame==T.frame&&!memcmp(A.m->main_ram,B.m->main_ram,0x3C0)&&!memcmp(A.m->video_ram,B.m->video_ram,1024);ck("deux PC identiques",same&&!S.desync&&!T.desync);ck("un intermede au moins",scenes>0);ck(votes==3?"passe quand les deux valident":"pas passe si un seul valide",votes==3?longest<130:longest>400);
 printf(" valident %d, %g ms, pertes %g %% : %d intermede(s), le plus long %d images, retours %ld et %ld, memes parties %d\n",votes,lat,loss*100,scenes,longest,S.rollbacks,T.rollbacks,same);}
int main(int c,char**v){setvbuf(stdout,0,_IONBF,0);if(c<2)return 1;FILE*f=fopen(v[1],"rb");if(!f)return puts("zip absent"),1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,true);if(!e.empty())return puts(e.c_str()),1;
 puts("== sur ce PC");for(bool d:{false,true})for(int l:{2,5,9})solo(l,d);
 puts("== en ligne");net(3,20,0,1);net(3,110,.12,2);net(1,60,.05,3);net(2,60,.05,4);
 printf(bad?"%d defaut(s)\n":"tout est bon\n",bad);return bad!=0;}

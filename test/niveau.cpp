// Vraie ROM, lue sur place : niveau pacman.zip. Fruits de la barre du bas, yeux du mode facile, chrono arrete a GAME OVER, etat du niveau 256.
#define _CRT_RAND_S
#include <cstdio>
#include <cstdlib>
#include <map>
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
#include "../status.h"
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, s) _aligned_malloc(s, a)
#endif
static Bytes r[10];static int bad=0;static void ck(const char*what,bool ok){printf("  %s : %s\n",ok?"ok":"RATE",what);bad+=!ok;}
static void make(Game&G){namco_t*M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);if(!G.boot(M)){puts("demarrage rate");exit(1);}M->no_video=true;}
struct Bot{std::mt19937 g;uint8_t d=2;int t=0;uint8_t go(){if(t--<=0){t=5+g()%30;d=1<<(g()%4);}return d;}};
static void one(Game&G,uint8_t a){namco_input_clear(G.m,~0u);G.m->in0|=Duo::stick(a);namco_exec(G.m,16500);}
static void picture(Game&G,uint32_t*img){namco_decode(G.m);for(int y=0;y<288;y++)for(int x=0;x<224;x++){uint32_t c=G.m->hw_colors[G.m->fb[(223-x)*NAMCO_FRAMEBUFFER_WIDTH+y]&31];img[y*224+x]=(c&0xff)<<16|(c&0xff00)|(c>>16&0xff);}}
// Va au niveau voulu, compte a partir de 0, comme apres un niveau reussi.
static void go(Game&G,int level){G.ram(0x4E13)=(uint8_t)(level-1);G.ram(0x4E04)=0x22;for(int i=0;i<900&&!(G.ram(0x4E04)==3&&i>5);i++)one(G,0);}
static void fruits(Game&G){static uint32_t img[224*288],mine[224*288];int wrong=0;for(int i=0;i<900&&G.ram(0x4E04)!=3;i++)one(G,0);auto v=Status::fruits(G.m);ck("huit fruits",v.size()==8);for(auto&f:v)printf("   niveaux %d a %d\n",f.from,f.to);
 for(int l=1;l<=24;l++){go(G,l);picture(G,img);Menu N;std::fill(mine,mine+224*288,0u);N.img=mine;N.m=G.m;const int n=std::min(l+1,7),x=208-16*n;Status::fruit(N,Status::of(v,l+1),x,272);int d=0;for(int j=0;j<16;j++)for(int i=0;i<16;i++)d+=(img[(272+j)*224+x+i]&0xFFFFFF)!=(mine[(272+j)*224+x+i]&0xFFFFFF);if(d)printf("   niveau %d : %d points differents\n",l+1,d),wrong++;}ck("memes fruits que la borne, niveaux 2 a 25",!wrong);}
// Le dernier avis donne avant que la borne ne decide doit etre sa decision.
static void eyes(bool duo){Game G;make(G);Rules q;G.start(1,true,duo,duo?&q:nullptr);Bot a,b;b.g.seed(9);int good[4]={},miss[4]={},shown=0,total=0,turned=0;Eyes::Turn told[4];bool wait[4]={};int late[4]={};std::map<int,int>why;
 for(int f=0;f<60*600;f++){G.ram(0x4E14)=3;if(duo)G.duoFrame(a.go(),b.go());else one(G,a.go());Eyes e{G.m,G.duo.s.on};if(G.ram(0x4E04)!=3||G.ram(0x4DA5)){for(auto&t:told)t.dir=Eyes::AS_IS;memset(wait,0,sizeof wait);continue;}
  for(int g=0;g<4;g++){const int y=G.ram(0x4D0A+2*g),x=G.ram(0x4D0B+2*g);const bool live=G.ram(0x4DA0+g)==1&&!G.ram(0x4DA7+g)&&!G.ram(0x4DAC+g);if(!live||G.ram(0x4DB1+g)){told[g].dir=Eyes::AS_IS;wait[g]=false;continue;}
   if(wait[g]){if(--late[g]==0){wait[g]=false;const int real=G.ram(0x4D2C+g)&3;if(real==told[g].dir)good[g]++;else{miss[g]++;why[g*1000+(G.ram(0x4DC1)&1)*100+G.ram(0x4DB6)*10+(G.m->color_ram[Eyes::cell(y,x)]==0x1A)]++;}}continue;}
   if(told[g].dir!=Eyes::AS_IS&&y==told[g].y&&x==told[g].x){wait[g]=true;late[g]=2;continue;}
   Eyes::Turn t=e.next(g);total++;shown+=t.dir!=Eyes::AS_IS;turned+=t.dir!=Eyes::AS_IS&&t.dir!=(G.ram(0x4D2C+g)&3);if(t.y==y&&t.x==x)t.dir=Eyes::AS_IS;told[g]=t;}}
 int ok=0,no=0;for(int g=0;g<4;g++){printf("   fantome %d : %d justes, %d faux\n",g+1,good[g],miss[g]);ok+=good[g];no+=miss[g];}for(auto&w:why)printf("   faux %04d : %d\n",w.first,w.second);printf("   yeux orientes %d %% du temps, autrement que la borne %d %%\n",100*shown/std::max(1,total),100*turned/std::max(1,total));ck(duo?"virages annonces, a deux":"virages annonces, seul",ok>500&&no*100<=ok*2);}
static void ending(){Game G;make(G);G.start(1,false);Bot a;int st=-1,n=0;bool seen=false,early=false;for(int f=0;f<60*900&&!G.over();f++,n++){one(G,a.go());if(G.ending()&&!G.over()){seen=true;early|=G.ram(0x4E14)>0;}if(G.ram(0x4E04)!=st&&!G.over()){st=G.ram(0x4E04);if(G.ram(0x4E14)==0)printf(" %X@%d",st,n);}}printf("\n");ck("GAME OVER repere",seen&&!early);}
static void last(){Game G;make(G);G.start(1,false);static uint8_t ref[0x400];auto count=[&]{int pellets=0,diff=0;for(int i=0x40;i<0x3C0;i++){uint8_t v=G.m->video_ram[i];pellets+=v==0x10||v==0x14;if((ref[i]&0xC0)==0xC0||(v&0xC0)==0xC0)diff+=v!=ref[i];}printf("   niveau %d : %d cases de murs changees, %d pastilles, il en faut 244\n",G.ram(0x4E13)+1,diff,pellets);return diff;};
 for(int i=0;i<900&&G.ram(0x4E04)!=3;i++)one(G,0);go(G,1);memcpy(ref,G.m->video_ram,sizeof ref);go(G,254);const int before=count();
 // Le 255 fini pour de vrai : les etapes 1E a 22, ou le jeu pose sa question, sont bien vues avant le 256.
 G.ram(0x4E0E)=0xF4;bool asked=false;for(int i=0;i<2400&&!(G.level()>Game::LAST&&G.ram(0x4E04)==3);i++){one(G,0);const int st=G.ram(0x4E04);asked|=G.level()==Game::LAST&&st>=0x1E&&st<=0x22;}ck("question posee avant le 256",asked);const int after=count();ck("le 255 est entier",!before);ck("le 256 garde son bug",after>100);}
int main(int c,char**v){setvbuf(stdout,0,_IONBF,0);if(c<2)return 1;FILE*f=fopen(v[1],"rb");if(!f)return puts("zip absent"),1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,true);if(!e.empty())return puts(e.c_str()),1;
 puts("== fruits");{Game G;make(G);G.start(1,false);fruits(G);}puts("== yeux");eyes(false);eyes(true);puts("== fin");ending();puts("== niveau 256");last();
 printf(bad?"%d defaut(s)\n":"tout est bon\n",bad);return bad!=0;}

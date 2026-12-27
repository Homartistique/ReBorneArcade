// Niveau Pord avec la vraie ROM, lue sur place : pord pacman.zip. Regles de la manche, puis deux machines avec un faux reseau.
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
static int pos(Game&G,int e,int a){return (e!=0)==G.duo.s.swapped?G.ram(0x4D08+a):G.duo.s.other[a];}
static int dots(Game&G){int n=0;for(int i=0x40;i<0x3C0;i++){int c=G.m->video_ram[i];n+=c==0x10||c==0x14;}return n;}
// Une direction qui rapproche Pord de Pac-Man, avec un peu de hasard.
static uint8_t chase(Game&G,Bot&b){if(b.g()%5==0)return b.go();int dy=pos(G,0,0)-pos(G,1,0),dx=pos(G,0,1)-pos(G,1,1);return abs(dy)>abs(dx)?(dy<0?1:8):(dx>0?2:4);}
// Deux pas par image, et la borne coupe les virages en diagonale : 4 points au plus.
// fin : 0 = Pac-Man est attrape ou non, au hasard ; 1 = on finit le niveau pour lui ; 2 = super-pastille posee sur lui
static void round_(bool easy,int seed,int fin,int level){Game G;make(G);G.start(1,easy,true);Bot a,b;a.g.seed(seed);b.g.seed(seed+1);bool pressed=false,ended=false,eaten=false,blueSeen=false;int top=0,n0=-1,lives=0,s0=0,s1=0,lv=0,wall=0,fast=0,prevStage=0,played=0,lost=0,stage=0;long still=0,moves=0;Pord seen{};uint16_t ptr=0;
 for(int i=0;i<60*400;i++){Pord&p=G.duo.s.pord;int st=G.ram(0x4E04);if(!p.stage&&!ended&&st==3){G.ram(0x4E14)=3;if(G.ram(0x4E13)<level){if(i%300==200)G.ram(0x4E0E)=0xF3;}else if(!pressed){pressed=true;G.duoFrame(Pord::KEY,0);continue;}else if(i%300==200)G.ram(0x4E0E)=0xF3;}
  if(p.stage==Pord::ROUND&&p.live&&st==3){played++;if(fin==1&&played==40)G.ram(0x4E0E)=0xF3;if(fin==2&&played==30){for(int k=0;k<5;k++)G.ram(0x4DA6+k)=1;G.ram(0x4DCB)=0;G.ram(0x4DCC)=4;}}
  int before=dots(G),pac0=G.score(!p.who),pord0=G.score(p.who),pills=G.ram(0x4E0E);int oy=pos(G,1,0),ox=pos(G,1,1);uint8_t x=a.go(),y=p.round()?chase(G,b):b.go();bool in=p.stage==Pord::ROUND&&st==3;
  if(in&&p.who==0)std::swap(x,y);G.duoFrame(x,y);Pord&q=G.duo.s.pord;
  if(q.stage!=prevStage){if(q.stage==Pord::INTRO){lives=G.ram(0x4E14);s0=G.score(0);s1=G.score(1);lv=G.ram(0x4E13);ptr=G.ram(0x4E0A);n0=i;}
   if(q.stage==Pord::RESULT)seen=q;if(prevStage==Pord::RESULT&&!q.stage){ended=true;stage=i;ck("vies",G.ram(0x4E14)==lives);ck("scores",G.score(0)==s0&&G.score(1)==s1);}prevStage=q.stage;}
  if(in&&q.stage==Pord::ROUND&&G.ram(0x4E04)==3){moves++;ck("Pord ne marque pas",G.score(q.who)==pord0);ck("pastilles comptees",dots(G)-before==pills-G.ram(0x4E0E)||pills==0xF3);
   int gone=0;for(int g=0;g<4;g++)if(!(q.keep>>g&1))gone+=G.ram(0x4D00+2*g)<2||G.ram(0x4D00+2*g)>253;ck("deux fantomes hors ecran",gone==2);int d=abs(pos(G,1,0)-oy)+abs(pos(G,1,1)-ox);if(d<200&&!q.away)top=std::max(top,d);if(d>4&&d<200&&!q.away)fast++;still+=!d;
   int cy=pos(G,1,0)>>3,cx=(pos(G,1,1)>>3)-2,o=0x4040+cx*32+cy;if(o>=0x4040&&o<0x43C0&&G.vram(o)>=0xC0)wall++;blueSeen|=q.scared;eaten|=q.away;(void)pac0;}
  lost|=q.caught;if(ended&&G.ram(0x4E04)==3){ck("niveau d'apres",G.ram(0x4E13)==lv+2);ck("difficulte d'apres",G.ram(0x4E0A)==(uint8_t)(ptr+2)||G.ram(0x4E13)>18);ck("vies au niveau d'apres",G.ram(0x4E14)==lives);int gh=0;for(int g=0;g<4;g++)gh+=G.ram(0x4D00+2*g)>2;ck("quatre fantomes",gh==4);ck("plein de pastilles",dots(G)>230);break;}}
 ck("manche terminee",ended);ck("Pord jamais dans un mur",!wall);ck("pas de saut",!fast);if(fin==1)ck("niveau fini",!lost);if(fin==2)ck("Pord a eu peur",blueSeen);
 printf(" niveau %d %s, fin %d : Pord dirige par J%d, fantomes %x, %d images de jeu, attrape %d, bleu %d, mange %d, immobile %ld/%ld, pas le plus grand %d, annonce a %d, retour a %d\n",level+1,easy?"facile":"normale",fin,seen.who+1,seen.keep,played,lost,blueSeen,eaten,still,moves,top,n0,stage);}
struct Pkt{double at;std::vector<uint8_t>b;};
static void net(double lat,double jit,double loss,int seed){Game A,B;make(A);make(B);A.start(1,true,true);B.start(1,true,true);Session S(&A,0),T(&B,1);Session*s[2]={&S,&T};std::mt19937 g(seed);auto U=[&]{return g()/4294967296.0;};std::vector<Pkt>w[2];Bot x,y;x.g.seed(seed);y.g.seed(seed+1);S.delay=T.delay=2;double f[2]={};int seenA=0,seenB=0,rounds=0,was=0;
 // niveaux tres courts, pareils des deux cotes : la borne passe au suivant apres 24 pastilles
 A.m->rom_cpu[0x08E2]=B.m->rom_cpu[0x08E2]=24;
 for(int i=0;i<60*150;i++){double t=i*16.5;for(int k=0;k<2;k++){auto&q=w[k];for(size_t j=0;j<q.size();)if(q[j].at<=t){s[k]->read(q[j].b.data(),(int)q[j].b.size(),lat/16.5);q.erase(q.begin()+j);}else j++;}
  if(i%1500==600)S.pord();
  for(int k=0;k<2;k++){f[k]+=s[k]->pace();while(f[k]>=1){f[k]-=1;if(!s[k]->step((k?y:x).go()))break;}std::vector<uint8_t>b;s[k]->write(b);if(U()>=loss)w[!k].push_back({t+lat+U()*jit,b});}
  seenA|=1<<A.duo.s.pord.stage;seenB|=1<<B.duo.s.pord.stage;if(A.duo.s.pord.stage==Pord::ROUND&&was!=Pord::ROUND)rounds++;was=A.duo.s.pord.stage;}
 for(int i=0;i<40;i++)for(int k=0;k<2;k++){std::vector<uint8_t>b;s[k]->write(b);s[!k]->read(b.data(),(int)b.size(),1);}S.replay();T.replay();while(S.frame<T.frame)if(!S.step(0))break;while(T.frame<S.frame)if(!T.step(0))break;
 for(int k=0;k<2;k++){std::vector<uint8_t>b;S.write(b);T.read(b.data(),(int)b.size(),1);b.clear();T.write(b);S.read(b.data(),(int)b.size(),1);S.replay();T.replay();}
 bool same=S.frame==T.frame&&!memcmp(A.m->main_ram,B.m->main_ram,0x3C0)&&!memcmp(A.m->video_ram,B.m->video_ram,1024)&&A.duo.s.pord.stage==B.duo.s.pord.stage;ck("au moins une manche Pord",rounds>0);ck("deux PC identiques",same&&!S.desync&&!T.desync);
 printf(" %g ms +%g, pertes %g %% : %d images, retours en arriere %ld et %ld, etapes vues %x et %x, manches Pord %d, niveau %d, memes parties %d\n",lat,jit,loss*100,S.frame,S.rollbacks,T.rollbacks,seenA,seenB,rounds,A.ram(0x4E13)+1,same);}
int main(int c,char**v){if(c<2)return 1;FILE*f=fopen(v[1],"rb");if(!f)return puts("zip absent"),1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,true);if(!e.empty())return puts(e.c_str()),1;
 puts("== regles");for(int lv:{0,1,4,9})for(int fin=0;fin<3;fin++)round_(lv&1,31*lv+7*fin+3,fin,lv);
 puts("== reseau");net(20,5,0,1);net(60,30,.05,2);net(110,60,.15,3);
 printf(bad?"%d defaut(s)\n":"tout est bon\n",bad);return bad!=0;}

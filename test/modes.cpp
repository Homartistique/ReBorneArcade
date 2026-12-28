// Essai des trois modes en ligne avec la vraie ROM, lue sur place : modes pacman.zip.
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
static uint8_t to(Game&G,int e,int y,int x,Bot&b,bool flee=false){if(b.g()%6==0)return b.go();int dy=y-pos(G,e,0),dx=x-pos(G,e,1);if(flee)dy=-dy,dx=-dx;return abs(dy)>abs(dx)?(dy<0?1:8):(dx>0?2:4);}
// Partie normale : vies et niveau de depart, compares a une partie qui atteint ce niveau toute seule.
static void normal(int lives,int level,bool easy){Game G,H;make(G);make(H);Rules q;q.lives=lives;q.level=level;G.start(1,easy,true,&q);H.start(1,easy,true);
 for(int i=0;i<60*20&&G.ram(0x4E04)!=3;i++)G.duoFrame(0,0);for(int i=0;i<60*600;i++){H.ram(0x4E14)=3;if(H.ram(0x4E04)==3){if(H.ram(0x4E13)==level-1)break;H.ram(0x4E0E)=0xF4;}H.duoFrame(0,0);if(i%6000==5999)printf("  attente : etat %x niveau %d\n",H.ram(0x4E04),H.ram(0x4E13)+1);}
 ck("vies",G.ram(0x4E14)==lives&&G.ram(0x4E15)==lives-1);ck("niveau",G.ram(0x4E13)==level-1&&H.ram(0x4E13)==level-1);ck("vitesses",G.ram(0x4E0A)==H.ram(0x4E0A)&&G.ram(0x4DBD)==H.ram(0x4DBD)&&G.ram(0x4DBE)==H.ram(0x4DBE));ck("fruits en bas",!memcmp(G.m->video_ram,H.m->video_ram,0x12));ck("labyrinthe",dots(G)>=243);
 int gone=0;for(int i=0;i<60*400;i++){static Bot a,b;G.duoFrame(a.go(),b.go());if(G.over()){gone=1;break;}}ck("fin apres la derniere vie",gone);printf(" %d vies, niveau %d %s : ok\n",lives,level,easy?"facile":"normale");}
// Plus long trajet en 40 images sous la super-pastille : [0] le joueur sans pouvoir, [1] le geant.
static int farthest[2];struct Pace{int d[40]={},n=0,sum=0;void add(int v,bool giant){if(v<0||v>3){*this=Pace();return;}sum+=v-d[n%40];d[n++%40]=v;if(n>=40)farthest[giant]=std::max(farthest[giant],sum);}};
static void match(int mode,int rounds,int ghosts,int seed,bool still){Game G;make(G);Rules q;q.mode=mode;q.rounds[mode]=rounds;q.ghosts[mode]=ghosts;G.start(1,false,true,&q);Bot a,b;a.g.seed(seed);b.g.seed(seed+1);Match&k=G.duo.s.match;Pace pace[2];
 int fruit=0,drawn=0,seen=0,wall=0,fast=0,power=0,kills=0,fills=0,bumps=0,blue=0,timeouts=0,clear=0,played=0,ghostKills=0,frames=0,was=1,out=-1,hunters=0,pts[2]={};bool done=false;uint8_t p0=0;
 for(int i=0;i<60*1500&&!done;i++,frames++){int st=G.ram(0x4E04);bool in=k.live&&st==3&&!G.ram(0x4DA4)&&!G.ram(0x4DA5)&&k.stage==Match::ROUND;int o[2][2],n0=dots(G),e0=G.ram(0x4E0E),t0=k.clock,b0=k.bump[0];p0=k.power;for(int e=0;e<2;e++)for(int j=0;j<2;j++)o[e][j]=pos(G,e,j);
  uint8_t x,y;if(still){x=y=0;}else if(k.duel()){x=k.power==2?a.go():k.power?to(G,0,o[1][0],o[1][1],a):i/600%2?to(G,0,o[1][0],o[1][1],a):a.go();y=k.power==1?b.go():k.power?to(G,1,o[0][0],o[0][1],b):b.go();}else{x=a.go();y=to(G,1,o[0][0],o[0][1],b);if(k.hunter()==0)std::swap(x,y);if(seed%2&&played++%700==600&&in){G.ram(0x4E0E)=0xF4;clear++;}}
  if(k.duel()&&in&&!still&&k.clock==1200){G.ram(0x4E0E)=Match::BOARD;in=false;}if(k.duel()&&in&&k.clock==1600){G.ram(0x4DD4)=10;G.ram(0x4DD2)=0x94;G.ram(0x4DD3)=0x80;G.duo.use(false);G.duo.place(0x94,0x7E,2,0,1);x=2;k.bump[0]=k.bump[1]=0;fruit=6;in=false;for(int j=0;j<2;j++)o[0][j]=pos(G,0,j);}if(k.duel()&&in&&!still&&k.clock%900==700){int c=Duo::corners()[0];for(int j=0;j<4;j++)if(G.m->video_ram[Duo::corners()[j]]==0x14)c=Duo::corners()[j];/* un joueur est pose sur la super-pastille */bool e=k.round&1;G.duo.use(e);G.ram(0x4D39)=(c-0x40)%32+0x20;G.ram(0x4D3A)=(c-0x40)/32+0x20;G.ram(0x4D08)=((c-0x40)%32<<3)+4;G.ram(0x4D09)=(((c-0x40)/32+2)<<3)+4;G.duo.use(false);in=false;for(int e=0;e<2;e++)for(int j=0;j<2;j++)o[e][j]=pos(G,e,j);}
  if(fruit&&--fruit)x=2;const bool full=k.duel()&&!still&&st==3&&(k.clock==1200)&&!in;G.duoFrame(x,y);if(full&&k.live){fills++;ck("labyrinthe rempli",dots(G)>=235);}if(fruit==1&&k.live){fills++;ck("le fruit remplit le labyrinthe",dots(G)>=234);}if(fruit)in=false;if(k.power&&!p0)power++;
  if(k.power&&k.clock%40==0&&!G.duo.special()){G.m->no_video=false;namco_decode(G.m);G.duo.draw();G.m->no_video=true;int size[2]={};for(int e=0;e<2;e++){int a0=999,a1=-1;for(int a=0;a<224;a++)for(int b=0;b<288;b++)if(G.m->fb[a*NAMCO_FRAMEBUFFER_WIDTH+b]&(e?Duo::GREEN:Duo::FIRST)){a0=std::min(a0,a);a1=std::max(a1,a);}size[e]=a1-a0+1;}ck("geant deux fois plus grand",size[k.power-1]>=2*9&&size[k.power-1]<=32&&size[2-k.power]<=16);drawn++;}if(k.bump[0]&&!b0)bumps++;if(k.power)blue++;for(int e=0;e<2;e++)pace[e].add(in&&k.power&&k.power==p0?abs(pos(G,e,0)-o[e][0])+abs(pos(G,e,1)-o[e][1]):-1,k.power==e+1);
  if(in&&G.ram(0x4E04)==3&&k.stage==Match::ROUND){seen|=1<<k.round;int gone=0;for(int g=0;g<4;g++)if(!(G.duo.kept()>>g&1))gone+=G.ram(0x4D00+2*g)<2||G.ram(0x4D00+2*g)>253;ck("fantomes en trop hors ecran",gone==4-ghosts);
   if(!G.ram(0x4DA4)&&!G.ram(0x4DA5)&&!G.duo.s.pord.away)for(int e=0;e<2;e++){int d=abs(pos(G,e,0)-o[e][0])+abs(pos(G,e,1)-o[e][1]);if(d>4&&d<200)fast++;int cy=pos(G,e,0)>>3,cx=(pos(G,e,1)>>3)-2,at=0x4040+cx*32+cy;if(at>=0x4040&&at<0x43C0&&G.vram(at)>=0xC0)wall++;}
   if(k.duel()){int big=0;for(int c=0;c<4;c++)big+=G.m->video_ram[Duo::corners()[c]]==0x14;ck("une super-pastille au plus",big<=1);if(dots(G)<=n0+4)ck("pastilles comptees",n0-dots(G)==G.ram(0x4E0E)-e0);if(int g=G.ram(0x4DA5)?0:G.ram(0x4DA4)){(void)g;ghostKills++;ck("seul le geant mange un fantome",k.power==G.duo.s.swapped+1);}}else ck("points du fantome",true);ck("chrono",!k.duel()||k.clock==t0+1);}
  if(k.stage!=was){if(k.stage==Match::RESULT){hunters|=1<<k.hunter();out=k.winner;if(out==2)timeouts++;if(k.duel()&&p0&&out==p0-1)kills++;}was=k.stage;}
  if(G.over())done=true;}
 ck("partie finie",done);ck("dans les murs",!wall);ck("pas de saut",!fast);if(!still&&mode==Rules::VERSUS){ck("toutes les manches",seen==(1<<rounds)-1);ck("chacun fantome",hunters==3);ck("manches gagnees",k.wins[0]+k.wins[1]==rounds);}
 if(mode==Rules::DUEL)ck("vainqueur",still?timeouts==rounds:k.wins[0]>rounds/2||k.wins[1]>rounds/2||k.round==rounds-1);for(int p=0;p<2;p++)pts[p]=G.score(p);
 printf(" %s, %d manches, %d fantomes%s : %d images, manches jouees %x, gagnees %d-%d, points %d-%d, super %d, joueurs manges %d, fantomes manges %d, labyrinthe rempli %d, chocs %d, geant dessine %d fois, temps ecoule %d, niveaux finis %d\n",mode==1?"versus":"Pastille Royale",rounds,ghosts,still?" (immobiles)":"",frames,seen,k.wins[0],k.wins[1],pts[0],pts[1],power,kills,ghostKills,fills,bumps,drawn,timeouts,clear);}
struct Pkt{double at;std::vector<uint8_t>b;};
static void net(int mode,double lat,double jit,double loss,int seed){Game A,B;make(A);make(B);Rules q;q.mode=mode;q.rounds[mode]=mode==1?6:9;q.ghosts[mode]=3;q.level=5;A.start(1,!mode,true,&q);B.start(1,!mode,true,&q);Session S(&A,0),T(&B,1);Session*s[2]={&S,&T};std::mt19937 g(seed);auto U=[&]{return g()/4294967296.0;};std::vector<Pkt>w[2];Bot x,y;x.g.seed(seed);y.g.seed(seed+1);S.delay=T.delay=2;double f[2]={};int powers=0,was=0;
 for(int i=0;i<60*150;i++){double t=i*16.5;for(int k=0;k<2;k++){auto&q=w[k];for(size_t j=0;j<q.size();)if(q[j].at<=t){s[k]->read(q[j].b.data(),(int)q[j].b.size(),lat/16.5);q.erase(q.begin()+j);}else j++;}
  for(int k=0;k<2;k++){f[k]+=s[k]->pace();while(f[k]>=1){f[k]-=1;if(!s[k]->step((k?y:x).go()))break;}std::vector<uint8_t>b;s[k]->write(b);if(U()>=loss)w[!k].push_back({t+lat+U()*jit,b});}
  if(A.duo.s.match.power&&!was)powers++;was=A.duo.s.match.power;if(S.finished()&&T.finished())break;}
 for(int i=0;i<40;i++)for(int k=0;k<2;k++){std::vector<uint8_t>b;s[k]->write(b);s[!k]->read(b.data(),(int)b.size(),1);}S.replay();T.replay();while(S.frame<T.frame)if(!S.step(0))break;while(T.frame<S.frame)if(!T.step(0))break;
 for(int k=0;k<2;k++){std::vector<uint8_t>b;S.write(b);T.read(b.data(),(int)b.size(),1);b.clear();T.write(b);S.read(b.data(),(int)b.size(),1);S.replay();T.replay();}
 bool same=S.frame==T.frame&&!memcmp(A.m->main_ram,B.m->main_ram,0x3C0)&&!memcmp(A.m->video_ram,B.m->video_ram,1024)&&A.duo.s.match.stage==B.duo.s.match.stage&&A.duo.s.match.clock==B.duo.s.match.clock;ck("deux PC identiques",same&&!S.desync&&!T.desync);if(S.finished()&&T.finished())ck("meme resultat",S.finalScore[0]==T.finalScore[0]&&S.finalScore[1]==T.finalScore[1]);
 printf(" mode %d, %g ms +%g, pertes %g %% : %d images, retours en arriere %ld et %ld, manche %d, gagnees %d-%d, super %d, finie %d, memes parties %d\n",mode,lat,jit,loss*100,S.frame,S.rollbacks,T.rollbacks,A.duo.s.match.round+1,A.duo.s.match.wins[0],A.duo.s.match.wins[1],powers,S.finished(),same);}
int main(int c,char**v){setvbuf(stdout,0,_IONBF,0);if(c<2)return 1;FILE*f=fopen(v[1],"rb");if(!f)return puts("zip absent"),1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,true);if(!e.empty())return puts(e.c_str()),1;
 puts("== normale");normal(1,1,false);normal(5,3,true);normal(3,9,false);normal(2,20,false);
 puts("== versus");match(1,2,1,1,false);match(1,4,2,2,false);match(1,10,3,3,false);
 puts("== Pastille Royale");for(int g=0;g<5;g++)match(2,3+2*(g%4),g,g+6,false);match(2,9,4,31,false);match(2,9,1,44,false);match(2,3,0,1,true);printf(" trajet en 40 images : sans pouvoir %d, geant %d points\n",farthest[0],farthest[1]);ck("sans pouvoir, un peu plus lent",farthest[0]>=46&&farthest[0]<=50&&farthest[0]<farthest[1]);
 puts("== reseau");net(0,40,20,.05,4);net(1,20,5,0,1);net(1,90,50,.1,2);net(2,20,5,0,3);net(2,60,30,.05,4);net(2,110,60,.15,5);
 printf(bad?"%d defaut(s)\n":"tout est bon\n",bad);return bad!=0;}

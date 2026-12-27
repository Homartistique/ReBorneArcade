// Deux Pac-Man : regles, puis deux machines reliees par un faux reseau (retard, pertes, desordre). Lit le zip sur place.
#define _CRT_RAND_S
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <random>
#include <thread>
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
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, s) _aligned_malloc(s, a)
#undef far
#endif
static Bytes r[10];
static void make(Game&G){namco_t*M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);if(!G.boot(M)){puts("demarrage rate");exit(1);}M->no_video=true;}
struct Bot{std::mt19937 g;uint8_t d=2;int t=0;uint8_t go(){if(t--<=0){t=5+g()%30;d=1<<(g()%4);}return d;}};
static int px(Game&G,int p,int a){return p==G.duo.s.swapped?G.ram(0x4D08+a):G.duo.s.other[a];}
static void rules(bool easy){Game G;make(G);printf("== regles, %s : lancement %d\n",easy?"facile":"normale",G.start(1,easy,true));Bot a,b;b.g.seed(easy?17:7);a.g.seed(easy?3:5);
 int minGap=999,deaths=0,p2deaths=0,eat2=0,rounds=0,i=0,far=0,st=0,off=0;long blocked=0;int life=G.ram(0x4E14),top=0,lvl=0;int s0=0,s1=0;
 for(;i<60*900;i++){uint8_t ps=G.ram(0x4E04);int dead=G.ram(0x4DA5);G.duoFrame(a.go(),b.go());if(i>400&&G.over())break;
  if(G.ram(0x4E04)==3&&ps!=3){rounds++;if(rounds<4)printf(" manche %d : j1 (%02x,%02x) j2 (%02x,%02x) vies %d\n",rounds,px(G,0,0),px(G,0,1),px(G,1,0),px(G,1,1),G.ram(0x4E14));}
  if(G.ram(0x4E04)==3){st++;int dy=abs(px(G,0,0)-px(G,1,0)),dx=abs(px(G,0,1)-px(G,1,1));int g=dy>dx?dy:dx;if(g<minGap)minGap=g;if(g<=12)blocked++;
   if(!dead&&G.ram(0x4DA5)){deaths++;if(G.duo.s.swapped)p2deaths++;}
   for(int p=0;p<2;p++){int y=(px(G,p,0)>>3),x=(px(G,p,1)>>3)-2;int o=0x4040+x*32+y;uint8_t c=G.vram(o);if(c>=0xC0)off++;}
   int d=0;for(int g=0;g<4;g++)d+=G.ram(0x4DE0+4*g)!=G.ram(0x4D39)||G.ram(0x4DE1+4*g)!=G.ram(0x4D3A);far+=d>0&&d<4;}
  if(G.ram(0x4E13)>lvl)lvl=G.ram(0x4E13);if(G.ram(0x4E04)==3&&G.score(1)>s1)eat2++;s0=std::max(s0,G.score(0));s1=std::max(s1,G.score(1));}
 (void)life;(void)top;printf(" %d images, %d manches, morts %d dont j2 %d, scores %d / %d (j2 marque %d fois), pastilles %d\n ecart mini %d px, images au contact %ld, dans un mur %d, cibles partagees %d/%d, fin %d\n",i,rounds,deaths,p2deaths,s0,s1,eat2,G.ram(0x4E0E),minGap,blocked,off,far,st,G.over());}
static void more(){Game G;make(G);G.start(1,false,true);Bot a,b;b.g.seed(99);int e[2]={0,0},ls[2]={0,0},swapdraw=0,lv=0,scene=0,i=0,stuck=0,last=0;bool ok=true;
 for(;i<60*240;i++){int st=G.ram(0x4E04);if(st==3){G.ram(0x4E14)=3;if(i%600==599)G.ram(0x4E0E)=0xF3;if(i%200==50){for(int k=0;k<5;k++)G.ram(0x4DA6+k)=1;G.ram(0x4DCB)=0x40;G.ram(0x4DCC)=1;
   // un fantome bleu pose sur un joueur, en alternance
   if(!G.duo.s.swapped&&G.ram(0x4DAC)==0){int p=(i/200)&1;for(int k=0;k<2;k++){G.ram(0x4D00+k)=px(G,p,k);G.ram(0x4D31+k)=p?G.duo.s.other[2+k]:G.ram(0x4D39+k);G.ram(0x4D0A+k)=G.ram(0x4D31+k);}}}}
  G.duoFrame(a.go(),b.go());for(int p=0;p<2;p++){int v=G.score(p);if(v-ls[p]>=200&&v-ls[p]<2000)e[p]++;ls[p]=v;}
  if(G.ram(0x4DA4)&&G.duo.s.swapped)swapdraw++;if(G.ram(0x4E04)>=0x20)scene++;if(G.ram(0x4E13)>lv){lv=G.ram(0x4E13);printf(" niveau %d a %.0f s\n",lv+1,i*.0165);}
  int q=G.ram(0x4E04);stuck=q==last?stuck+1:0;last=q;if(q!=3&&stuck>1500){printf(" BLOQUE etat %02x\n",q);ok=false;break;}}
 printf("== niveaux et fantomes : %d images, niveau %d, fantomes manges j1 %d j2 %d, images figees sur j2 %d, images d'intermede/passage %d, ok %d, scores %d %d\n",i,lv+1,e[0],e[1],swapdraw,scene,ok,G.score(0),G.score(1));}
static void fakeStun(int port,int*stop){SOCKET k=socket(AF_INET,SOCK_DGRAM,0);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(port);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);if(bind(k,(sockaddr*)&a,sizeof a))puts("bind");
#ifdef _WIN32
 u_long nb=1;ioctlsocket(k,FIONBIO,&nb);
#else
 fcntl(k,F_SETFL,O_NONBLOCK);
#endif
 while(!*(volatile int*)stop){uint8_t b[100];socklen_t_ l=sizeof a;int n=recvfrom(k,(char*)b,100,0,(sockaddr*)&a,&l);if(n<20){usleep(2000);continue;}uint8_t o[32];memcpy(o,b,20);o[0]=1;o[1]=1;o[3]=12;uint8_t t[12]={0,0x20,0,8,0,1};uint16_t p=ntohs(a.sin_port)^0x2112;t[6]=p>>8;t[7]=p;uint8_t ip[4];memcpy(ip,&a.sin_addr,4);for(int i=0;i<4;i++)t[8+i]=ip[i]^b[4+i];memcpy(o+20,t,12);sendto(k,(const char*)o,32,0,(sockaddr*)&a,l);}closesocket(k);}
static void link(){Game A,B;make(A);make(B);int stop=0;std::thread t1(fakeStun,45101,&stop),t2(fakeStun,45102,&stop);Online H(&A),J(&B);for(Online*o:{&H,&J}){o->stunHost[0]=o->stunHost[1]="127.0.0.1";o->stunPort[0]="45101";o->stunPort[1]="45102";}
 H.easy=true;H.speed=2;printf("== connexion : ouverture %d %d\n",H.open(true),J.open(false));Bot x,y;y.g.seed(4);bool p1=false,p2=false;int rounds=0;double t=0,over=0;
 for(int i=0;i<9000;i++){usleep(700);H.tick(.0165,x.go(),1.25);J.tick(.0165,y.go(),1.25);t+=.0165;
  if(H.state==Online::WAIT_CODE&&J.state==Online::WAIT_CODE&&!p1){printf(" code %s\n",H.code.c_str());printf(" faux code refuse %d [%s], propre code refuse %d [%s]\n",!J.paste("bonjour"),J.note.c_str(),!H.paste(H.code),H.note.c_str());p1=J.paste("tiens : "+H.code+" a toute");printf(" invitation %d, reponse %s\n",p1,J.code.c_str());}
  if(p1&&!p2&&t>4){p2=H.paste(J.code);printf(" reponse acceptee %d\n",p2);}
  if(H.state==Online::PICK&&J.state==Online::PICK){static bool once=false;static double since=t;if(!once){once=true;printf(" connectes a %.1f s\n",t);}if(t>since+1&&!J.ready){J.setColor(3);}if(t>since+2){if(!J.ready)printf(" couleur vue par l hote %d\n",H.col[1]);J.again();H.again();}}
  if(H.started&&J.started){H.started=J.started=false;rounds++;printf(" manche %d a %.1f s, reglages recus facile %d vitesse %d, couleur %d/%d\n",rounds,t,J.easy,J.speed,H.col[1],J.col[1]);if(rounds==2)over=t;}
  // on ecourte : derniere vie des la premiere manche (meme image chez les deux)
  if(H.state==Online::DONE&&J.state==Online::DONE&&rounds==1){printf(" fin : scores %d/%d et %d/%d, aller-retour %.0f ms\n",H.score[0],H.score[1],J.score[0],J.score[1],H.rtt()*1000);J.setColor(5);H.again();J.again();}
  if(rounds==2&&t>over+5&&H.state==Online::PLAY){H.close();}
  if(J.state==Online::LOST){printf(" depart de l'hote vu : %s\n",J.lost.c_str());break;}
  if(H.state==Online::LOST){printf(" hote : %s\n",H.lost.c_str());break;}}
 printf(" etats finaux %d %d, manches %d\n",H.state,J.state,rounds);stop=1;t1.join();t2.join();
 // paquets hostiles sur l'analyse d'un message de jeu
 Session S(&A,0);std::mt19937 g(1);for(int i=0;i<200000;i++){uint8_t b[90];int n=g()%90;for(int k=0;k<n;k++)b[k]=g()%3?0:g();if(n>12&&g()%2)b[12]=n-23;S.read(b,n,1);}
 int good=0;for(int i=0;i<200000;i++){std::string s=H.code.size()?H.code:J.code;for(int k=0;k<3;k++)s[g()%s.size()]=g();Code c;good+=Code::parse(s,c);}printf(" paquets et codes abimes : ok, %d codes abimes acceptes sur 200000\n",good);}
struct Pkt{double at;std::vector<uint8_t>b;};
// Mesure ce que voit chaque joueur : a-coups du Pac-Man distant (pas de plus de 3 px entre deux images affichees).
static void net(double lat,double jit,double loss,int seed,bool burst){static Game A,B;static bool made=false;if(!made){make(A);make(B);made=true;}A.load(*A.pristine);B.load(*B.pristine);
 A.start(1,true,true);B.start(1,true,true);Session S(&A,0),T(&B,1);std::mt19937 g(seed);auto U=[&]{return g()/4294967296.0;};std::vector<Pkt>w[2];Bot x,y;x.g.seed(seed);y.g.seed(seed+1);
 int d=(int)ceil((lat+jit*.5)/16.5-.3);S.delay=T.delay=d<1?1:d>4?4:d;double f[2]={0,0},px_[2]={},py[2]={};bool was[2]={};long stall=0,shown=0,raw=0,smooth=0;int worstRaw=0,worstSm=0;double rx[2]={},ry[2]={};bool bad=false;
 for(int i=0;i<60*100;i++){double t=i*16.5;Session*s[2]={&S,&T};if(burst&&i%600==300)bad=true;if(i%600==306)bad=false;
  for(int k=0;k<2;k++){auto&q=w[k];for(size_t j=0;j<q.size();)if(q[j].at<=t){s[k]->read(q[j].b.data(),(int)q[j].b.size(),lat/16.5);q.erase(q.begin()+j);}else j++;}
  for(int k=0;k<2;k++){if(k&&i<42)continue;f[k]+=s[k]->pace()*(k?1.005:1);bool st=false;while(f[k]>=1){f[k]-=1;st=s[k]->step((k?y:x).go());if(!st){stall++;break;}}
   if(st&&i>400){auto&h=s[k]->g->duo.s.shown[!k];double yy=h.y+lround(s[k]->errY),xx=h.x+lround(s[k]->errX);
    if(h.on&&was[k]){int a=abs(h.y-ry[k])+abs(h.x-rx[k]),b=abs(yy-py[k])+abs(xx-px_[k]);if(a<40&&b<48){shown++;raw+=a>3;smooth+=b>3;worstRaw=std::max(worstRaw,a);worstSm=std::max(worstSm,b);}}was[k]=h.on;ry[k]=h.y;rx[k]=h.x;py[k]=yy;px_[k]=xx;}
   std::vector<uint8_t>b;s[k]->write(b);if(U()>=loss&&!bad)w[!k].push_back({t+lat+U()*jit,b});}}
 for(int i=0;i<40;i++){for(int k=0;k<2;k++){Session*s[2]={&S,&T};std::vector<uint8_t>b;s[k]->write(b);s[!k]->read(b.data(),b.size(),1);}}S.replay();T.replay();
 int fr=std::min(S.frame,T.frame);while(S.frame<T.frame)S.step(0);while(T.frame<S.frame)T.step(0);for(int k=0;k<2;k++){std::vector<uint8_t>b;S.write(b);T.read(b.data(),b.size(),1);b.clear();T.write(b);S.read(b.data(),b.size(),1);S.replay();T.replay();}
 bool same=!memcmp(A.m->main_ram,B.m->main_ram,0x3C0)&&!memcmp(A.m->video_ram,B.m->video_ram,1024);
 printf("== %g ms +%g, pertes %g %%%s : retard touches %d, images %d, attentes %ld, sauts bruts %ld (max %d px), sauts affiches %ld (max %d px), desaccord %d%d, memes parties %d\n",lat,jit,loss*100,burst?" + coupures 100 ms":"",S.delay,fr,stall,raw,worstRaw,smooth,worstSm,S.desync,T.desync,same);}
int main(int c,char**v){
#ifdef _WIN32
 WSADATA wsa;WSAStartup(MAKEWORD(2,2),&wsa);
#endif
 FILE*f=fopen(v[1],"rb");if(!f)return puts("zip absent"),1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,true);if(!e.empty())return puts(e.c_str()),1;
 printf("etat sauve %zu octets\n",sizeof(Game::Save));if(c>2){link();return 0;}more();rules(false);rules(true);for(int bu=0;bu<2;bu++){net(20,5,0,1,bu);net(40,20,.02,4,bu);net(60,30,.05,2,bu);net(110,60,.15,3,bu);}}

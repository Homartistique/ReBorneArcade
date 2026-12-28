// Reseau local simule sur un seul PC : liste des parties, jointure, adresse tapee, messages abimes.
// Deux Pac-Man : regles, puis deux machines reliees par un faux reseau (retard, pertes, desordre). Lit le zip sur place.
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
#include <thread>
#include <chrono>
static double T0=0;static std::vector<Online*> all;
static void run(double sec){for(int i=0;i<sec*200;i++){for(auto*o:all)o->tick(.005,2,1);std::this_thread::sleep_for(std::chrono::microseconds(1500));}} // horloge acceleree 3 fois
static void ck(const char*n,bool ok){printf("%s %s\n",ok?"ok   ":"RATE ",n);if(!ok)T0++;}
int main(int c,char**v){
#ifdef _WIN32
 WSADATA wsa;WSAStartup(MAKEWORD(2,2),&wsa);
#endif
 FILE*f=fopen(v[1],"rb");if(!f)return 1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);load_zip(z,r,false);
 static Game A,B,C;make(A);make(B);make(C);Online H(&A),J(&B),K(&C);all={&H,&J,&K};for(auto*o:all){o->stunHost[0]=o->stunHost[1]="127.0.0.1";o->stunPort[0]="45901";o->stunPort[1]="45902";}
 H.user="ALEXANDRA-MAX";H.machine="ORDINATEUR1";J.user="LEO";J.machine="PORTABLE";K.user="MARIE";K.machine="PC-3";H.easy=true;H.speed=2;
 H.open(true);J.open(false);run(1.5);ck("partie trouvee",J.found.size()==1&&J.found[0].user=="ALEXANDRA-MAX"&&J.found[0].machine=="ORDINATEUR1"&&J.found[0].easy&&J.found[0].speed==2);printf("  %s [%s] %s:%d\n",J.found[0].user.c_str(),J.found[0].machine.c_str(),Online::ipText(J.found[0].at.ip).c_str(),J.found[0].at.port);
 K.open(true);run(1.5);ck("deux parties",J.found.size()==2);ck("un createur ne liste rien",H.found.empty()&&K.found.empty());K.close();run(5.5);ck("partie fermee retiree",J.found.size()==1);
 ck("jointure",J.join(J.found[0].id));run(1);ck("connectes",H.state==Online::PICK&&J.state==Online::PICK);ck("noms",H.friendUser=="LEO"&&H.friendMachine=="PORTABLE"&&J.friendUser=="ALEXANDRA-MAX");ck("reglages",J.easy&&J.speed==2);
 K.open(false);run(2);ck("partie prise plus visible",K.found.empty());K.close();
 ck("couleurs differentes",H.col[0]==6&&H.col[1]==0&&J.col[0]==6);J.setColor(4);J.setColor(6);run(.3);ck("couleur prise refusee",J.col[1]==4&&H.col[1]==4);J.again();run(.5);ck("on attend l'hote",H.state==Online::PICK&&H.friendReady&&!J.friendReady);H.col[0]=4;H.ready=true;run(.5);ck("doublon : l'invite change",H.state==Online::PICK&&J.col[1]==5&&!J.ready);J.again();run(1);ck("choix du mode",H.state==Online::MODE&&J.state==Online::MODE);{Rules q;q.mode=2;q.rounds[2]=7;q.ghosts[2]=0;H.setRules(q,false,2);J.setRules(Rules{},true,0);run(.3);ck("l'invite voit les reglages",J.rules.mode==2&&J.rules.rounds[2]==7&&J.rules.ghosts[2]==0&&!J.easy&&J.speed==2);q.mode=0;q.lives=5;H.setRules(q,true,1);J.launch();run(.3);ck("l'invite ne lance pas",H.state==Online::MODE&&J.state==Online::MODE);H.launch();}run(.3);ck("en jeu, couleurs",H.state==Online::PLAY&&J.state==Online::PLAY&&H.col[1]==5&&J.col[0]==4);run(5);ck("toujours en jeu",H.state==Online::PLAY&&J.state==Online::PLAY||H.state==Online::DONE);J.close();run(.5);ck("depart vu",H.state==Online::LOST);H.close();
 // adresse tapee
 H.open(true);J.open(false);ck("ip fausses refusees",!J.joinIp("1.2.3")&&!J.joinIp("300.1.1.1")&&!J.joinIp("1.2.3.4.5")&&!J.joinIp("")&&!J.joinIp("0.0.0.0")&&!J.joinIp("1..2.3"));ck("ip tapee",J.joinIp("127.0.0.1"));run(1.5);ck("connectes par ip",H.state==Online::PICK&&J.state==Online::PICK);J.close();H.close();
 J.open(false);J.joinIp("127.0.0.9");run(5);ck("personne a cette ip",J.note.find("PERSONNE")==0&&!J.searching());
 // createur disparu juste avant la jointure
 H.open(true);run(1.2);uint32_t id=J.found.empty()?0:J.found[0].id;H.close();ck("jointure d'un absent",J.join(id));run(8);ck("retour a la liste",J.state==Online::OPENING||J.state==Online::WAIT_CODE);printf("  %s\n",J.note.c_str());
 // le createur a colle un code internet mort, puis un voisin arrive
 H.open(true);run(7.5);ck("code cree sans internet",H.code.size()==39);run(1.5);ck("rejoint quand meme",!J.found.empty()&&J.join(J.found[0].id));run(1);ck("connectes",H.state==Online::PICK&&J.state==Online::PICK);J.close();H.close();
 // messages abimes
 H.open(true);J.open(false);SOCKET k=socket(AF_INET,SOCK_DGRAM,0);std::mt19937 g(5);for(int i=0;i<60000;i++){uint8_t b[80];int n=g()%80;for(auto&x:b)x=g();b[0]='P';b[1]='M';b[2]=6;static const uint8_t ty[]={16,17,5,6,1};b[3]=ty[g()%5];sockaddr_in a{};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(0x7F000001);a.sin_port=htons(51980+g()%4);sendto(k,(const char*)b,n,0,(sockaddr*)&a,sizeof a);if(i%50==0)for(auto*o:all)o->tick(.0005,0,1);}
 bool clean=true;for(auto&x:J.found)for(auto&s:{x.user,x.machine})for(char ch:s)if((uint8_t)ch<32||(uint8_t)ch>90||s.size()>26)clean=false;ck("messages abimes",clean&&J.found.size()<=32&&H.state<Online::LINKING);printf("  %zu fausses parties\n",J.found.size());closesocket(k);run(6);ck("liste nettoyee",J.found.size()==1);
 printf("%g echec(s)\n",T0);return T0>0;}

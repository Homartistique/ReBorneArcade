// Vies du mode facile : la routine Z80 de game.h donne une vie a chaque palier de 7500 points, meme apres 100 000. Sans la ROM.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
extern "C"{
#include "../chips/chips_common.h"
#define CHIPS_IMPL
#include "../chips/z80.h"
}
static uint8_t mem[65536];
static void run(z80_t&z){uint64_t p=z80_prefetch(&z,0x100);for(int i=0;i<4000;i++){p=z80_tick(&z,p);if(p&Z80_MREQ){uint16_t a=Z80_GET_ADDR(p);if(p&Z80_RD){Z80_SET_DATA(p,mem[a]);}else if(p&Z80_WR)mem[a]=Z80_GET_DATA(p);}if(z.pc>=0x10D&&z.pc<0x110)return;}puts("bloque");}
int main(int c,char**v){std::ifstream f(c>1?v[1]:"game.h");std::stringstream b;b<<f.rdbuf();std::string t=b.str();size_t i=t.find("life[] = {")+10;std::vector<uint8_t>r;while(t[i]!='}'){r.push_back((uint8_t)strtol(&t[i],0,16));i+=4;if(t[i]==',')i++;}
 if(r.size()>64)return printf("taille %zu\n",r.size()),1;int bad=0;unsigned rnd=5;static const int add[]={10,50,200,400,800,1600,100,300,500,700,1000,2000,3000,5000};
 for(int game=0;game<40;game++){memset(mem,0,sizeof mem);memcpy(mem+0xF40,r.data(),r.size());const uint8_t go[]={0x31,0,0x50,0x11,0x82,0x4E,0x21,0,0,0xCD,0x40,0x0F,0,0};mem[0x100]=0x31;memcpy(mem+0x100,go,sizeof go);
  const uint8_t bonus[]={0x13,0x6B,0x62,0x1B,0xCB,0x46,0xC0,0xCB,0xC6,0x21,0x00,0x60,0x34,0xC9};memcpy(mem+0x2B33,bonus,sizeof bonus); // meme regle que la borne : rien si le bit 0 est deja mis
  int score=0,lives=0;while(score<350000){rnd=rnd*1103515245+12345;score+=add[(rnd>>16)%14];int q=score;for(int k=0;k<3;k++){mem[0x4E80+k]=(uint8_t)(q%10|(q/10%10)<<4);q/=100;}int th=score/1000%100;mem[0x107]=0;mem[0x108]=(uint8_t)(th/10<<4|th%10);z80_t z;z80_init(&z);run(z);if(mem[0x6000]!=(uint8_t)(lives=score/7500)){if(bad++<5)printf("score %d : %d vies au lieu de %d\n",score,mem[0x6000],lives);break;}}}
 puts(bad?"RATE":"paliers de 7500 : tout est bon");return bad!=0;}

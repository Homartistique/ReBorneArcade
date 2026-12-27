// Dessine les ecrans : couleurs a deux, prets en ligne, fin, record, pseudo (3 fois plus grand), dans un fichier PPM.
#include <cstdio>
#include <cstdlib>
extern "C"{
#include "../chips/chips_common.h"
#include "../chips/z80.h"
#include "../chips/clk.h"
#include "../chips/mem.h"
#define NAMCO_PACMAN
#include "../chips/namco.h"
}
#include "../roms.h"
#include "../menu.h"
static Bytes r[10];static Game G;static Online L(&G);
int main(int c,char**v){FILE*f=fopen(v[1],"rb");Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,false);if(!e.empty())return puts(e.c_str()),1;
 namco_t*M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);Menu N;N.name=L"ALEXANDRA-MAX";N.high[1]=12340;N.easy=1;int n=8;std::vector<uint32_t>o((size_t)224*n*288);static uint32_t img[224*288];
 L.user="ALEXANDRA-MAX";L.friendUser="LEO";N.t=N.born=100;
 for(int i=0;i<n;i++){N.t+=.13;L.state=i==2||i==3?Online::PICK:i==4?Online::DONE:Online::OFF;N.naming=false;N.screen=Menu::MAIN;
  if(i==0){N.draw(img,M,L);N.t+=.7;}if(i==1)N.screen=Menu::COLOR;if(i==2)N.screen=Menu::COLOR;if(i==3){N.screen=Menu::COLOR;L.ready=true;}if(i==2)L.friendReady=true;if(i==3)L.friendReady=false;if(i==4){N.screen=Menu::END;L.ready=false;N.ends[0]=5290;N.ends[1]=5790;}
  if(i==5||i==6){N.screen=Menu::RECORD;N.reached=48210;N.shown=N.t-(i==5?1.5:2.6);}if(i==7){N.rename();}
  N.draw(img,M,L);for(int y=0;y<288;y++)for(int x=0;x<224;x++){uint32_t p=img[y*224+x];int a=p&0xFFFFFF?255-(p>>24):0;auto q=[&](int s,int b){return ((p>>s&255)*a+b*(255-a))/255;};o[(size_t)y*224*n+i*224+x]=q(16,24)<<16|q(8,24)<<8|q(0,34);}}
 f=fopen(v[2],"wb");fprintf(f,"P6 %d 288 255\n",224*n);for(uint32_t p:o){fputc(p>>16&255,f);fputc(p>>8&255,f);fputc(p&255,f);}fclose(f);}

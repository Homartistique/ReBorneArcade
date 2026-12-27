// Dessine la fenetre en verre et ses panneaux sans Windows : fond.ppm -> sortie.ppm (planche), et mesure les temps.
#include "../panel.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
static float u_;
int main(int n,char**a){FILE*f=fopen(a[1],"rb");int W,H;if(!f||fscanf(f,"P6 %d %d 255",&W,&H)!=2)return 1;fgetc(f);std::vector<uint32_t>src((size_t)W*H);for(auto&v:src){int r=fgetc(f),g=fgetc(f),b=fgetc(f);v=r<<16|g<<8|b;}fclose(f);
 float s=n>3?atof(a[3]):1;int w=(int)(484*s),h=(int)(652*s);Canvas sheet;std::vector<uint32_t>out((size_t)(w*4)*(h*2),0xFF404040);sheet.p=out.data();sheet.w=w*4;sheet.h=h*2;double worst=0;
 for(int k=0;k<8;k++){Glass g;g.day=k==2||k==5||k==6;g.veil=k==3?0:k==7?1:.5f;std::vector<uint32_t>crop((size_t)w*h);for(int y=0;y<h;y++)for(int x=0;x<w;x++)crop[(size_t)y*w+x]=src[(size_t)std::min(H-1,y+150)*W+std::min(W-1,x+330)];
  g.prepare(w,h,s,34*s);g.source(crop.data(),w,h,s,Glass::fogOf(k%3*.5f),Glass::cleanOf(k%3*.5f));u_=k%3*.5f;g.render();Canvas c{g.out.data(),w,h};
  for(int i=0;i<9;i++)for(int j=0;j<12;j++){c.round((60+i*42)*s,(90+j*44)*s,30*s,30*s,8*s,0x2121FF,1,2*s);c.round((52+i*42)*s,(80+j*44)*s,5*s,5*s,0,0xFFB8AE,1);}c.round(200*s,500*s,30*s,30*s,15*s,0xFFE000,1);
  Interface u;u.s=s;u.blur=u_;u.set.smart=k%2;u.set.neon=k%3;u.day=g.day;u.set.theme=k%3;u.set.audio=k%3;const wchar_t*z[]={L"Z",L"Q",L"S",L"D"},*r[]={L"↑",L"←",L"↓",L"→"};for(int i=0;i<4;i++){u.caps[0][i]=z[i];u.caps[1][i]=r[i];}if(k==5)u.listen=2;u.set.shy=k!=5;
  if(k==1||k==2||k==3||k==5)u.show(true);if(k==4)u.show(true);if(k==6||k==7)u.confirm(k==6?L"Quitter la partie\u00A0?":L"Quitter le jeu\u00A0?",k==6?L"Ta partie en cours sera perdue.":L"");if(k==0)u.hot=Interface::CLOSE;
  int steps=k==4?7:60;for(int i=0;i<steps;i++)u.step(1/60.f);auto t=std::chrono::steady_clock::now();u.draw(c,0,0,w,h,34*s);double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();worst=std::max(worst,ms);
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){uint32_t v=g.out[(size_t)y*w+x];uint32_t&d=out[(size_t)(y+k/4*h)*w*4+k%4*w+x];int al=v>>24;uint32_t b=crop[(size_t)y*w+x]|0xFF000000;d=al==255?v:v+Glass::mul(b,255-al);}}
 printf("panneaux : %.1f ms au pire\n",worst);
 f=fopen(a[2],"wb");fprintf(f,"P6 %d %d 255\n",sheet.w,sheet.h);for(uint32_t v:out){fputc(v>>16&255,f);fputc(v>>8&255,f);fputc(v&255,f);}fclose(f);}

// Fantomes manges en serie : hauteur du bruit, niveau et trainee du son 3D. Vraie ROM, lue sur place : serie pacman.zip. N'affiche que des mesures.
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
#include "../online.h"
#include "../espace.h"
#include "../neon.h"
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, s) _aligned_malloc(s, a)
#endif
static Bytes r[10];static int bad=0;static void ck(const char*what,bool ok){if(!ok){bad++;printf("  RATE : %s\n",what);}}
static Game G;static std::vector<float>voice[3];static std::vector<uint8_t>flag;
static void heard(const float*,int n,void*){for(int i=0;i<n;i++){for(int k=0;k<3;k++)voice[k].push_back(G.m->sound.split[k][i]);flag.push_back(G.m->sound.series);}}
static void make(){namco_t*M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=heard;d.audio.num_samples=256;d.audio.sample_rate=44100;d.audio.volume=1;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 G.m=M;namco_init(M,&d);if(!G.boot(M)){puts("demarrage rate");exit(1);}M->no_video=true;}
// Pac-Man mange une vraie super-pastille : tous les points en deviennent une, le temps d'en croiser une.
static uint8_t steer=0; // direction du joystick, pour ne pas rester contre un mur
static void stick(){namco_input_clear(G.m,~0u);if(steer)namco_input_set(G.m,steer==1?NAMCO_INPUT_P1_UP:steer==2?NAMCO_INPUT_P1_LEFT:steer==4?NAMCO_INPUT_P1_DOWN:NAMCO_INPUT_P1_RIGHT);}
template<class F>static void pellet(F one){std::vector<int>at;for(int i=0x40;i<0x3C0;i++)if(G.m->video_ram[i]==0x10){at.push_back(i);G.m->video_ram[i]=0x14;}G.ram(0x4DCC)=0;int i=0;for(;i<300&&!G.ram(0x4DCC);i++){steer=1<<(i/12*7%4);one();}steer=0;for(int a:at)if(G.m->video_ram[a]==0x14)G.m->video_ram[a]=0x10;ck("super-pastille mangee",i<300);}
static void series(bool duo){printf("%s\n",duo?"a deux":"seul");Rules q;G.load(*G.pristine);G.start(1,false,duo,duo?&q:nullptr);auto one=[&]{if(duo)G.duoFrame(steer,steer);else stick(),namco_exec(G.m,16500);};
 for(int i=0;i<60*20&&G.ram(0x4E04)!=3;i++)one();for(int i=0;i<30;i++)one();voice[0].clear();voice[1].clear();voice[2].clear();flag.clear();
 std::vector<uint32_t>first;int stray=0;
 for(int q=0;q<8;q++){const int g=q%4;for(int i=0;i<600&&(G.ram(0x4DA4)||G.ram(0x4EBC)&8);i++)one();if(q==3||q==6)pellet(one);
  G.ram(0x4DA6)=1;G.ram(0x4DCB)=0xFF;G.ram(0x4DCC)=3;G.ram(0x4DA7+g)=1;G.ram(0x4DAC+g)=0;G.ram(0x4DA0+g)=1;for(int c=0;c<2;c++){G.ram(0x4D00+2*g+c)=G.ram(0x4D08+c);G.ram(0x4D0A+2*g+c)=G.ram(0x4D12+c);G.ram(0x4D31+2*g+c)=G.ram(0x4D39+c);}
  std::vector<uint32_t>f;int from=-1,to=0,most=0;for(int i=0;i<200;i++){one();auto&s=G.m->sound;if(s.series){if(from<0)from=i;to=i;most=std::max(most,(int)s.series);if(s.voice[2].volume)f.push_back(s.voice[2].frequency);}if(from>=0&&!s.series&&!(G.ram(0x4EBC)&8))break;if(!s.series&&i>150)break;}
  printf("  fantome %d : compte de la borne %d, bruit pendant %d images, serie %d\n",q+1,G.ram(0x4DD0),from<0?0:to-from+1,most);ck("serie = rang du fantome",most==std::min(6,q+1));if(!q)first=f;else{int n=(int)std::min(f.size(),first.size()),diff=0;for(int i=0;i<n;i++)diff+=f[i]!=first[i];stray+=diff;ck("meme bruit d'origine sous la hauteur",n>5&&diff<=n/8);}}
 // sans super-pastille, la serie repart de zero
 for(int i=0;i<200&&G.ram(0x4DA4);i++)one();G.ram(0x4DCB)=1;G.ram(0x4DCC)=0;for(int i=0;i<10;i++)one();ck("la serie se termine",!G.m->sound.chain);
 // hauteur entendue : passages par zero du bruit
 double z[7]={};for(int k=1;k<=6;k++){int c=0,n=0;for(size_t i=1;i<flag.size();i++)if(flag[i]==k&&flag[i-1]==k){n++;c+=(voice[2][i]>=0)!=(voice[2][i-1]>=0);}z[k]=n?c*22050./n:0;}printf("  hauteur moyenne : %.0f %.0f %.0f %.0f %.0f %.0f Hz\n",z[1],z[2],z[3],z[4],z[5],z[6]);for(int k=2;k<=6;k++)ck("de plus en plus aigu",z[k]>z[k-1]*1.04);
 static Espace E;for(int mode=0;mode<3;mode++)for(int on=0;on<2;on++){E=Espace();E.mode=mode;double e[7]={},pk=0,over=0;int n[7]={};double after=0;int m=0,since=1<<20,last=0;for(size_t i=0;i<flag.size();i++){E.series=on?flag[i]:0;E.place(2,0,0);float in[3]={0,0,voice[2][i]},o[2];E.mix(in,o);pk=std::max(pk,(double)std::max(std::fabs(o[0]),std::fabs(o[1])));over+=std::fabs(o[0])>1;double p=(o[0]*o[0]+o[1]*o[1])/2;if(flag[i]){e[flag[i]]+=p;n[flag[i]]++;since=0;last=flag[i];}else if(++since>4410&&since<17640&&last){after+=p;m++;}}
  printf("  mode %d %s : niveau",mode,on?"avec":"sans");for(int k=1;k<=6;k++)printf(" %.1f",10*std::log10(e[k]/std::max(1,n[k])+1e-12));printf(" dB, 100 a 400 ms apres %.1f dB, crete %.2f, trop fort %.0f\n",10*std::log10(after/std::max(1,m)+1e-12),pk,over);ck("jamais sature",over==0);}}
// Fichiers a ecouter, fabriques sur le PC de la personne avec sa ROM : ils y restent. Le jeu entier s'entend, comme dans une partie (memes places que place() et rebound() de main.cpp).
static void listen(const std::string&dir,const std::string&tag){ // tag : debut du nom des fichiers
 struct Take{const char*name;int mode;bool on;};static const Take take[]={{"Son normal",0,true},{"Son 3D",1,true},{"Son 3D acoustique",2,true}};
 for(auto&t:take){static Espace E;static Terrain T;static std::vector<int16_t>o;E=Espace();E.mode=t.mode;o.clear();G.load(*G.pristine);G.start(1,false,false,nullptr);auto one=[&]{for(int h=0;h<2;h++){if(!t.on)G.m->sound.series_next=0;stick();namco_exec(G.m,8250);}};for(int i=0;i<60*20&&G.ram(0x4E04)!=3;i++)one();for(int i=0;i<20;i++)one();
  for(auto&k:voice)k.clear();flag.clear();static bool on;on=t.on;size_t done=0;int turn=0;
  auto pour=[&]{auto side=[](float x){return(128-x)/104;};auto front=[](float y){return(140-y)/112;};float y=G.ram(0x4D08),x=G.ram(0x4D09);int b=0,best=1<<20;for(int g=0;g<4;g++){int d=abs(G.ram(0x4D00+2*g)-(int)y)+abs(G.ram(0x4D01+2*g)-(int)x);if(d<best)best=d,b=g;}
   E.place(2,side(x),front(y));E.place(0,0,.2f);E.place(1,side(G.ram(0x4D01+2*b)),front(G.ram(0x4D00+2*b)));
   if(t.mode==2&&!(turn++%4)){for(int r=2;r<34;r++)for(int c=0;c<28;c++)T.cell[r][c]=Neon::wall(G.m,c,r)?Terrain::STONE:Terrain::AIR;auto X=[](float v){return std::min(27.9f,std::max(.1f,(float)Neon::X((int)v)/8));};auto Y=[](float v){return std::min(33.9f,std::max(2.1f,(float)Neon::Y((int)v)/8));};float u=X(x),w=Y(y);Acoustics n,f;n.trace(T,u,w,u,w);f.trace(T,X(G.ram(0x4D01+2*b)),Y(G.ram(0x4D00+2*b)),u,w);n.last=std::min(1.5f,n.last);E.room(0,n);E.room(1,f);}
   for(;done<flag.size();done++){E.series=on?flag[done]:0;float in[3]={voice[0][done],voice[1][done],voice[2][done]},q[2];E.mix(in,q);for(float v:q)o.push_back((int16_t)(std::max(-1.f,std::min(1.f,v*.8f))*32000));}};
  auto calm=[&](int n){for(int i=0;i<n;i++){one();pour();}};
  calm(25);for(int q=0;q<6;q++){const int g=q%4;if(q==3)pellet([&]{one();pour();});
   // le fantome est repose sur Pac-Man jusqu'a ce que la borne le voie touche
   for(int w=0;w<30&&!G.ram(0x4DA4);w++){G.ram(0x4DA6)=1;G.ram(0x4DCB)=0xFF;G.ram(0x4DCC)=3;for(int u=g;u<4;u++)G.ram(0x4DA7+u)=1;G.ram(0x4DAC+g)=0;G.ram(0x4DA0+g)=1;for(int c=0;c<2;c++){G.ram(0x4D00+2*g+c)=G.ram(0x4D08+c);G.ram(0x4D0A+2*g+c)=G.ram(0x4D12+c);G.ram(0x4D31+2*g+c)=G.ram(0x4D39+c);}one();pour();}
   calm(105);printf("%d%s ",(int)G.m->sound.chain,G.ram(0x4DA5)?" MORT":"");ck("fantome compte",!on||G.m->sound.chain==q+1);}
  calm(60);int pk=0;for(int x:o)pk=std::max(pk,abs(x));printf(" %s : %.1f s, crete %d\n",t.name,o.size()/88200.,pk);
  if(FILE*f=fopen((dir+"/"+tag+t.name+".wav").c_str(),"wb")){auto w=[&](uint32_t v,int n){fwrite(&v,1,n,f);};uint32_t n=(uint32_t)o.size()*2;fwrite("RIFF",1,4,f);w(36+n,4);fwrite("WAVEfmt ",1,8,f);w(16,4);w(1,2);w(2,2);w(44100,4);w(176400,4);w(4,2);w(16,2);fwrite("data",1,4,f);w(n,4);fwrite(o.data(),2,o.size(),f);fclose(f);}}}
int main(int c,char**v){if(c<2)return 1;FILE*f=fopen(v[1],"rb");if(!f)return 1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);load_zip(z,r,true);make();if(c>2){listen(v[2],c>3?v[3]:"");return bad;}series(false);series(true);
 // fini, stable : bruit fort sans arret pendant 8 s, puis silence
 static Espace E;for(int mode=1;mode<3;mode++){E=Espace();E.mode=mode;E.series=6;double pk=0;for(int i=0;i<44100*8;i++){float in[3]={0,0,(i/40)%2?.33f:-.33f},o[2];E.mix(in,o);pk=std::max(pk,(double)std::fabs(o[0]));}E.series=0;double rest=0;for(int i=0;i<44100*4;i++){float in[3]={},o[2];E.mix(in,o);if(i>44100*3)rest=std::max(rest,(double)std::fabs(o[0]));}printf("force 8 s, mode %d : crete %.2f, reste apres 3 s %.5f\n",mode,pk,rest);ck("stable",pk<3&&rest<.001);}
 puts(bad?"DES RATES":"tout est bon");return bad;}

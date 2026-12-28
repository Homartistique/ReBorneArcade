// Pac-Man borne d'arcade : la machine d'origine, avec un menu de depart (difficulte, vitesse, commandes).
#define _CRT_RAND_S
#include <algorithm>
using std::min;using std::max;
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mmsystem.h>
#include <dwmapi.h>
#include <cmath>
extern "C"{
#include "chips/chips_common.h"
#include "chips/z80.h"
#include "chips/clk.h"
#include "chips/mem.h"
#define NAMCO_PACMAN
#include "chips/namco.h"
}
#include "roms.h"
#include "online.h"
#include "menu.h"
#include "status.h"
#include "demo.h"
#include "sons.h"
#include "bruits.h"
#include "espace.h"
#include "glass.h"
#include "neon.h"
#include "update.h"
#include "window.h"
#ifdef TEST
static const bool CHECK=false;
#else
static const bool CHECK=true;
#endif
static namco_t* M;static HWND W;static bool quit=false,paused=false;static uint32_t img[288*224];
// Une seule direction a la fois, comme un joystick : la derniere pressee gagne (la ROM donnerait toujours priorite a la gauche).
struct Stick{uint32_t held=0,tap=0;double age=0;int order[4]={},n=0;
  void down(uint32_t d){if(held&d)return;held|=d;tap=d;age=0;for(int i=0;i<4;i++)if(d==1u<<i)order[i]=++n;}
  void up(uint32_t d){held&=~d;}
  void clear(){held=tap=0;}
  uint32_t now()const{int b=-1;for(int i=0;i<4;i++)if(held>>i&1&&(b<0||order[i]>order[b]))b=i;return b>=0?1u<<b:tap;}
  void used(double dt=1){age+=dt;if(age>.034)tap=0;}};
static Stick keys,keys2;static Game G;static Menu N;static Online L(&G);static bool inMenu=true,together=false;static Game::Record best;static double shownAt=-99,clock_=0;static std::wstring ini;
// ---- son : 16 blocs de 256 echantillons
static const int NB=16,NS=256;static HWAVEOUT wo;static WAVEHDR wh[NB];static short wb[NB][NS*2];static Espace E3;static int wi=0;
static void prime();static float level=.64f; // volume, au carre : l'oreille l'entend plus regulier
// D'ou vient chaque voix : jingles au centre, sirene du fantome le plus proche, bruits de Pac-Man (du sien en ligne, du milieu a deux).
// Son 3D acoustique : les murs du niveau affiche renvoient les bruits. L'oreille est Pac-Man (x, y), ghost est le fantome le plus proche.
static float rebound(float x,float y,int ghost){static Terrain T;static Acoustics near_,far_;static int turn=0;if(turn++%4)return far_.muffle; // toutes les 23 ms ; FD : case vide, dans la maison des fantomes
  for(int r=2;r<34;r++)for(int c=0;c<28;c++)T.cell[r][c]=Neon::wall(M,c,r)&&M->video_ram[0x40+(27-c)*32+r-2]!=0xFD?Terrain::STONE:Terrain::AIR;
  auto X=[](float v){return min(27.9f,max(.1f,Neon::X((int)v)/8));};auto Y=[](float v){return min(33.9f,max(2.1f,Neon::Y((int)v)/8));};float u=X(x),v=Y(y),gx=X(G.ram(0x4D01+2*ghost)),gy=Y(G.ram(0x4D00+2*ghost));
  static float at[4]={-9,-9,-9,-9};float to[4]={u,v,gx,gy},moved=0;for(int i=0;i<4;i++)moved+=std::fabs(to[i]-at[i]);if(moved<.2f)return far_.muffle;memcpy(at,to,sizeof at);
  near_.trace(T,u,v,u,v);far_.trace(T,gx,gy,u,v);near_.last=min(1.5f,near_.last);E3.room(0,near_);E3.room(1,far_);return far_.muffle;}
static void place(){E3.mode=V.ui.set.heard();E3.series=M->sound.series;if(!E3.mode)return;auto side=[](float x){return(128-x)/104;};auto front=[](float y){return(140-y)/112;};
  float y=G.ram(0x4D08),x=G.ram(0x4D09);if(together){float Y=G.duo.s.other[0],X=G.duo.s.other[1];if(L.state==Online::OFF){y=(y+Y)/2;x=(x+X)/2;}else if((G.duo.entity(L.me)!=0)!=G.duo.s.swapped){y=Y;x=X;}}
  E3.place(2,side(x),front(y));bool song=G.ram(0x4ECC)||G.ram(0x4EDC)||G.ram(0x4E04)!=3;int best=1<<20,b=0;for(int g=0;g<4;g++){int d=abs(G.ram(0x4D00+2*g)-(int)y)+abs(G.ram(0x4D01+2*g)-(int)x);if(d<best){best=d;b=g;}}
  float muffled=E3.mode==2&&!song?rebound(L.state==Online::OFF?(float)G.ram(0x4D09):x,L.state==Online::OFF?(float)G.ram(0x4D08):y,b):0;
  E3.place(0,0,.2f);if(song)E3.place(1,0,.2f);else E3.place(1,side(G.ram(0x4D01+2*b)),front(G.ram(0x4D00+2*b)),muffled);}
static void audio(const float*,int n,void*){if(!wo||G.silent)return;bool dry=true;for(int i=0;i<NB;i++)if(wh[i].dwFlags&WHDR_INQUEUE)dry=false;if(dry)prime(); // file vide apres un a-coup : on reprend un peu d'avance
  WAVEHDR&h=wh[wi];if(h.dwFlags&WHDR_INQUEUE)return; // file pleine : on saute
  place();for(int i=0;i<n;i++){float in[3]={M->sound.split[0][i],M->sound.split[1][i],M->sound.split[2][i]},o[2];E3.mix(in,o);for(int e=0;e<2;e++){float v=o[e]*32000*level;wb[wi][i*2+e]=(short)(v>32767?32767:v<-32767?-32767:v);}}waveOutWrite(wo,&h,sizeof h);wi=(wi+1)%NB;}
static void audioInit(){WAVEFORMATEX f{WAVE_FORMAT_PCM,2,44100,176400,4,16,0};if(waveOutOpen(&wo,WAVE_MAPPER,&f,0,0,0)){wo=0;return;}
  for(int i=0;i<NB;i++){wh[i].lpData=(char*)wb[i];wh[i].dwBufferLength=NS*4;waveOutPrepareHeader(wo,&wh[i],sizeof wh[i]);}}
// avance de 5 blocs de silence, apres un arret du son (menu, pause)
static void prime(){if(!wo)return;E3.hush();for(int i=0;i<5;i++){WAVEHDR&h=wh[wi];if(h.dwFlags&WHDR_INQUEUE)return;memset(wb[wi],0,sizeof wb[wi]);waveOutWrite(wo,&h,sizeof h);wi=(wi+1)%NB;}}
// ---- sons du menu : une deuxieme sortie, que Windows melange a celle du jeu
static Sounds S;static HWAVEOUT so;static WAVEHDR sh;
static std::vector<int16_t> said;
static bool clicked=false; // pendant un clic, les petits bruits deviennent celui de la validation
static void play(Sounds::Id i,float gain=1){if(clicked&&(i==Sounds::MOVE||i==Sounds::CHANGE))i=Sounds::OK;if(!so||level<=0||S.pcm[i].empty())return;waveOutReset(so);if(sh.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(so,&sh,sizeof sh);sh={};static bool ka=false;ka=i==Sounds::MOVE&&!ka;said=ka&&!S.other.empty()?S.other:S.pcm[i];gain*=level*1.25f;for(auto&v:said)v=(int16_t)(v*gain>32767?32767:v*gain<-32768?-32768:v*gain);sh.lpData=(char*)said.data();sh.dwBufferLength=(DWORD)said.size()*2;if(!waveOutPrepareHeader(so,&sh,sizeof sh))waveOutWrite(so,&sh,sizeof sh);}
// ---- touches de chaque joueur : haut, gauche, bas, droite
static int bound[2][4];
static const uint32_t WAY[4]={NAMCO_INPUT_P1_UP,NAMCO_INPUT_P1_LEFT,NAMCO_INPUT_P1_DOWN,NAMCO_INPUT_P1_RIGHT};
static uint32_t way(int p,WPARAM w){for(int i=0;i<4;i++)if(bound[p][i]==(int)w)return WAY[i];return 0;}
static std::wstring keyName(int v){switch(v){case VK_UP:return L"↑";case VK_LEFT:return L"←";case VK_DOWN:return L"↓";case VK_RIGHT:return L"→";case VK_SPACE:return tr(L"Espace");case VK_SHIFT:return tr(L"Maj");case VK_CONTROL:return tr(L"Ctrl");case VK_TAB:return L"Tab";}
  if(v>=VK_NUMPAD0&&v<=VK_NUMPAD9)return std::wstring(L"n")+(wchar_t)(L'0'+v-VK_NUMPAD0);UINT c=MapVirtualKeyW(v,MAPVK_VK_TO_CHAR)&0x7FFF;if(c>32)return std::wstring(1,(wchar_t)c);
  wchar_t t[32]={};GetKeyNameTextW(MapVirtualKeyW(v,MAPVK_VK_TO_VSC)<<16,t,32);return t[0]?t:L"?";}
static void nameKeys(){for(int p=0;p<2;p++)for(int i=0;i<4;i++)V.ui.caps[p][i]=keyName(bound[p][i]);const int a[4]={VK_UP,VK_LEFT,VK_DOWN,VK_RIGHT};for(int p=0;p<2;p++){bool all=true;for(int i=0;i<4;i++)all&=bound[p][i]==a[i];bool letters=true;std::wstring n;for(auto i:{0,1,2,3}){std::wstring c=V.ui.caps[p][i];letters&=c.size()==1&&c[0]>='0'&&c[0]<='Z';n+=(i?L" ":L"")+c;}N.pads[p]=all?L"← ↑ ↓ →":letters?n:tr(L"PERSO");}}
// ---- pause : demandee, ou le temps d'un reglage ou d'une question ; jamais en ligne
static bool playing(){return !inMenu;}
static bool measuring=false;static const double BEAT=.8;static double resume_=0; // reprise : trois temps de BEAT secondes
// ---- niveau, fruits et chrono, pendant une partie normale. En ligne, la liste des fruits n'arrete pas le jeu.
static Status T;
#ifdef TEST
static const char*const forcedLevel=getenv("LEVEL"); // la ROM maison ne lance pas de partie
static bool leveled(){return !inMenu&&(forcedLevel||(G.ram(0x4E00)==Game::PLAY&&!G.duo.s.match.on()));}
static int levelNow(){return forcedLevel?atoi(forcedLevel):G.level();}
#else
static bool leveled(){return !inMenu&&G.ram(0x4E00)==Game::PLAY&&!G.duo.s.match.on();}
static int levelNow(){return G.level();}
#endif
static bool greeting(){return L.state==Online::PLAY&&clock_<shownAt+6&&!G.duo.s.match.duel();} // « TU ES LE VERT », sur la meme rangee
static bool browsing(){return T.open&&L.state==Online::OFF;}
static bool halted(){return playing()&&L.state==Online::OFF&&(paused||browsing()||resume_>0||V.ui.opened()||V.ui.asking()||V.busy());}
// Pause : le plateau s'assombrit et le mot PAUSE clignote. held : secondes de pause ; dim : voile, de 0 a 1.
static double held_=0;static float dim_=0;
static Recorder REC;static Player SHOW; // enregistrement du niveau en cours, demo affichee
static std::wstring banner(){if(V.ui.opened()||V.ui.asking())return L"";if(playing()&&paused)return std::fmod(held_,1)<.6?tr(L"PAUSE"):L"";if(playing()&&SHOW.on)return tr(L"DÉMO");if(playing()&&L.state==Online::PLAY){wchar_t t[48];swprintf(t,48,L"%d MS",(int)(L.rtt()*1000));return L.lossPercent()?std::wstring(t)+L" "+std::to_wstring(L.lossPercent())+tr(L"% PERDUS"):t;}return L"";}
static bool windowsLight(){DWORD v=0,n=4;return RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,0,&v,&n)==ERROR_SUCCESS&&v;}
static uint32_t windowsAccent(){DWORD v=0,n=4;if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\DWM",L"AccentColor",RRF_RT_REG_DWORD,0,&v,&n)==ERROR_SUCCESS&&(v&0xFFFFFF))return (v&255)<<16|(v&0xFF00)|(v>>16&255);BOOL o;if(SUCCEEDED(DwmGetColorizationColor(&v,&o))&&(v&0xFFFFFF))return v&0xFFFFFF;return 0x0A84FF;} // rangee en bleu, vert, rouge
static bool autoLight=false;
// De jour, seuls les textes trop clairs pour un fond blanc sont fonces. Personnages, fruits, points et murs gardent les couleurs de la borne.
static uint32_t dayText(uint32_t c){int r=c>>16&255,g=c>>8&255,b=c&255;if(!(c&0xFFFFFF))return c;uint32_t a=c&0xFF000000;if(r>0xC0&&g>0xC0&&b>0xC0)return a|0x34343F;if(r>0xC0&&g>0xC0&&b<0x60)return a|0xE6A200;
  int l=(r*77+g*150+b*29)>>8;if(l<135)return c;float k=118.f/l;return a|(uint32_t)(r*k)<<16|(uint32_t)(g*k)<<8|(uint32_t)(b*k);}
static void dayLight(bool game,bool below,bool lives){static uint8_t text[288*224];memset(text,1,sizeof text);
  if(!game){for(int i=0;i<288*224;i++)if(N.actor[i])text[i]=0;}
  else{for(int r=2;r<36;r++)for(int c=0;c<28;c++){int code=r<34?M->video_ram[0x40+(27-c)*32+r-2]:0;bool on=r<34?code>=0x26&&code<=0x5F:below||(lives&&c>=4&&c<12);if(!on)for(int j=0;j<8;j++)memset(text+(r*8+j)*224+c*8,0,8);} // 26 a 5F : chiffres, lettres et signes de la borne
    for(int i=0;i<8;i++){int py=M->sprite_coords[i*2]-31+(i<=2?1:0),px=272-M->sprite_coords[i*2+1];for(int v=0;v<16;v++)for(int u=0;u<16;u++){int X=223-(py+v),Y=px+u;if(X>=0&&X<224&&Y>=0&&Y<288)text[Y*224+X]=0;}}}
#ifdef TEST
  if(game&&getenv("LABY"))memset(text,0,34*8*224);
#endif
  for(int i=0;i<288*224;i++)if(text[i])img[i]=dayText(img[i]);}
static int colourOf(bool second){return L.state!=Online::OFF?L.col[second]:second?N.color:N.first;}
// Couleur d'un personnage.
static uint32_t tintOf(int entity){return entity&&G.duo.s.pord.round()?Pord::RGB:Menu::rgb(colourOf(G.duo.owner(entity)!=0));}
#ifdef TEST
// Essai : un labyrinthe invente, car la ROM maison n'a pas de murs.
static uint32_t maze[224*288];
static void inventMaze(){auto box=[](int x,int y,int w,int h,int r){for(int j=0;j<h;j++)for(int i=0;i<w;i++){float u=max(0.f,max(r-i-.5f,i+.5f-(w-r))),v=max(0.f,max(r-j-.5f,j+.5f-(h-r)));float d=u>0&&v>0?r-sqrtf(u*u+v*v):(float)min(min(i,w-1-i),min(j,h-1-j))+.5f;if(d>=0&&d<1)maze[(y+j)*224+x+i]=0x2121FF;}};
  box(0,24,224,248,8);box(3,27,218,242,6);for(int m=0;m<2;m++){auto two=[&](int x,int y,int w,int h){box(m?224-x-w:x,y,w,h,4);};two(20,44,24,16);two(60,44,32,16);two(20,76,24,8);two(60,76,8,56);two(20,100,24,40);two(60,148,8,32);two(20,156,24,24);two(60,196,32,8);two(20,196,24,40);two(60,220,32,28);}
  box(108,28,8,32,3);box(84,76,56,8,4);box(108,84,8,24,3);box(84,124,56,32,2);box(87,127,50,26,1);box(84,172,56,8,4);box(108,204,8,44,3);for(int i=104;i<120;i++)for(int j=124;j<126;j++)maze[j*224+i]=0xFFB8FF;
  for(int y=36;y<264;y+=8)for(int x=12;x<216;x+=8){bool f=true;for(int j=-5;j<7;j++)for(int i=-5;i<7;i++)if(maze[(y+j)*224+x+i]==0x2121FF)f=false;if(f)for(int j=0;j<2;j++)for(int i=0;i<2;i++)maze[(y+j)*224+x+i]=0xFFB897;}}
#endif
static int onlineColour=6,onlineSpeed=1;static bool onlineEasy=false;static Rules onlineRules;static std::wstring windowsName;static double frame_=1/60.;static Neon FX;
static void updateLine(),updates(),finish(bool),applaud(),settings(bool);static bool holding();
// Ce qui eclaire le verre : les murs, lus dans les cases de la borne (les personnages qui passent devant n'y changent rien) ; au menu, les textes et personnages colores.
static uint32_t wallTint(uint32_t c);
static void shine(){static uint32_t plan[224*288],live[224*288];const bool all=inMenu;memset(plan,0,sizeof plan);if(all)memset(live,0,sizeof live);
  static uint8_t tiled[224*288];memset(tiled,0,sizeof tiled);if(!inMenu)for(int r=0;r<36;r++)for(int c=0;c<28;c++){if(r<2||r>=34){for(int j=0;j<8;j++)memset(tiled+(r*8+j)*224+c*8,1,8);continue;}int at=0x40+(27-c)*32+r-2,code=M->video_ram[at];const uint8_t*pal=&M->palette_cache[(M->pal_select<<8)|(M->clut_select<<7)]+(M->color_ram[at]&31)*4;bool w=Neon::wall(M,c,r);
    for(int j=0;j<8;j++)for(int i=0;i<8;i++)if(int v=N.tilePx(code,i,j)){size_t q=(size_t)(r*8+j)*224+c*8+i;tiled[q]=1;uint32_t k=M->hw_colors[pal[v]&31];if(w)plan[q]=wallTint((k&255)<<16|(k&0xFF00)|(k>>16&255));}}
#ifdef TEST
  if(!inMenu)for(int i=0;i<224*288;i++){if(maze[i]){plan[i]=maze[i]==0x2121FF||maze[i]==0xFFB8FF?wallTint(maze[i]):0;tiled[i]=1;}}
#endif
  if(all)for(int i=0;i<224*288;i++)if(uint32_t c=img[i];!tiled[i]&&(c&0xFFFFFF)){int r=c>>16&255,g=c>>8&255,b=c&255;if(max(r,max(g,b))-min(r,min(g,b))>0x58)live[i]=c;}
  FX.halo.read(plan,all?live:nullptr);}
// Une petite lueur autour de chaque joueur, sous le plateau, dans sa couleur. Rien quand il n'est pas affiche.
static __attribute__((noinline)) void auras(Picture&p){
  const bool duo=G.duo.s.on;
  for(int i=0;i<(duo?2:1);i++){
    float x=Neon::X(duo?G.duo.spot[i][0]:(int)G.ram(0x4D09)),y=Neon::Y(duo?G.duo.spot[i][1]:(int)G.ram(0x4D08));uint32_t c=duo?tintOf(i):0xFFFF00;
#ifdef TEST
    if(getenv("LABY")){static volatile float at[2]={111,219};x=at[0];y=at[1];}
#endif
    const int mark=i?Duo::GREEN:Duo::FIRST;int n=0;
    for(int v=-7;v<=7;v++)for(int u=-7;u<=7;u++){int X=(int)x+u,Y=(int)y+v;if(X<0||X>=224||Y<0||Y>=288)continue;if(duo?(M->fb[(223-X)*NAMCO_FRAMEBUFFER_WIDTH+Y]&mark)!=0:(img[Y*224+X]&0xFFFFFF)==0xFFFF00)n++;}
#ifdef TEST
    if(V.check){x=(float)(30+std::fmod(clock_*70,160));y=(float)(60+std::fmod(clock_*45,190));n=99;} // la lueur se promene pendant la verification
#endif
    if(n<8)continue;Picture::Aura&a=p.aura[p.auras++];a.x=x;a.y=y;a.rgb=c;a.power=(FX.power==1?.32f:.52f)*(1-FX.dark);
  }}
// Trainees : les quatre fantomes dehors et vivants (bleus quand ils fuient), puis les joueurs, la ou auras() vient de les trouver.
static Trail trails[6];
static __attribute__((noinline)) void follow(Picture&p){
  const bool on=!inMenu&&FX.power&&G.ram(0x4E00)==3&&G.ram(0x4E04)==3&&!G.ram(0x4DA5);const float dt=halted()?0.f:(float)frame_,force=(FX.power==1?.42f:.62f)*(V.day>.5f?1.2f:1);static const uint32_t team[4]={0xFF0000,0xFFB8FF,0x00FFFF,0xFFB852};
  for(int i=0;i<4;i++){const bool out=on&&G.ram(0x4DA0+i)==1&&!G.ram(0x4DAC+i)&&G.ram(0x4D00+2*i),blue=G.ram(0x4DA7+i);int x=(int)Neon::X(G.ram(0x4D01+2*i)),y=(int)Neon::Y(G.ram(0x4D00+2*i));trails[i].follow(out,x,y,blue?0x4040FF:team[i],force,dt,true);}
  const bool duo=G.duo.s.on;for(int i=0;i<2;i++){const Picture::Aura*a=nullptr;for(int j=0;j<p.auras;j++)if(duo?p.aura[j].rgb==tintOf(i):i==0)a=&p.aura[j];int x=a?(int)a->x:0,y=a?(int)a->y:0;trails[4+i].follow(on&&a,x,y,a?a->rgb:0,force,dt,i&&G.duo.pord());}
#ifdef TEST
  if(getenv("LABY")&&!inMenu){static const uint32_t c[5]={0xFF0000,0xFFB8FF,0x00FFFF,0xFFB852,0xFFFF00};static const int at[5][4]={{111,115,0,1},{99,141,-1,0},{123,141,1,0},{51,151,-1,0},{111,219,1,0}};int q=V.check?(int)std::fmod(clock_*60,100):0;for(int i=0;i<5;i++)for(int j=0;j<40;j++){const int back=39-j-q;trails[i].follow(true,at[i][0]-at[i][2]*back,at[i][1]-at[i][3]*back,c[i],force,.0133f,i<4);}}
#endif
  p.trails=trails;}
// Murs : bleus au premier niveau, comme sur la borne, puis une couleur par niveau. Le clignotement blanc de fin de niveau ne change pas.
static uint32_t wallTint(uint32_t c){static const uint32_t v[7]={0,0x9A40FF,0x00A890,0xE030A0,0xE87010,0x28A838,0x1890F0};int r=c>>16&255,g=c>>8&255,b=c&255,n=(G.level()-1)%7;
#ifdef TEST
  static const char*forced=getenv("NIVEAU");if(forced)n=atoi(forced)%7;
#endif
  return n&&b>0xC0&&r<0x60&&g<0x60?v[n]:c;}
static void paintWalls(){
  for(int r=2;r<34;r++)for(int c=0;c<28;c++)if(Neon::wall(M,c,r)){const int code=M->video_ram[0x40+(27-c)*32+r-2];for(int j=0;j<8;j++)for(int i=0;i<8;i++)if(N.tilePx(code,i,j)){uint32_t&o=img[(r*8+j)*224+c*8+i];o=wallTint(o);}}
#ifdef TEST
  if(getenv("LABY"))for(int i=0;i<224*288;i++)if(maze[i]==0x2121FF&&img[i]==0x2121FF)img[i]=wallTint(img[i]);
#endif
}
// F10 en ligne : par-dessus l'image de la borne arretee.
static void pordDraw(){Pord p=G.duo.s.pord;
#ifdef TEST
  if(const char*e=getenv("PORD")){p.stage=Pord::INTRO;p.t=(uint16_t)atoi(e);p.keep=6;p.who=0;L.friendUser="MAXIMILIEN";}
#endif
  if(!p.frozen())return;const bool here=L.state==Online::OFF,mine=here||L.me==p.who;std::wstring who=here?std::wstring(Menu::colorName(colourOf(p.who!=0))):mine?N.name:std::wstring(L.friendUser.begin(),L.friendUser.end());
  if(p.stage==Pord::INTRO)N.pordIntro(img,M,p,who,mine,V.day>.5f,dayText);else N.overlay(img,M,tr(p.caught?L"PORD A GAGNÉ !":L"PORD A PERDU !"),140,Pord::RGB);}
// seen : la plus grande image deja entendue, car le jeu en ligne revient parfois un peu en arriere.
static void pordSounds(){static int seen=0;const Pord&p=G.duo.s.pord;if(p.stage!=Pord::INTRO){seen=0;return;}
  const struct{int at;Sounds::Id id;}when[]={{Pord::SHOW,Sounds::TICK},{Pord::SHOW+Pord::EACH,Sounds::TICK},{Pord::SHOW+2*Pord::EACH,Sounds::TICK},{Pord::SHOW+3*Pord::EACH,Sounds::TICK},{Pord::LEAVE,Sounds::BACK},{Pord::SAY,Sounds::PLAYER},{Pord::POINT,Sounds::GO}};
  for(auto&w:when)if(seen<w.at&&p.t>=w.at)play(w.id);seen=max(seen,(int)p.t);}
// Versus et Pastille Royale. Sur le meme PC, chaque joueur est nomme par sa couleur.
static void matchDraw(){Match k=G.duo.s.match;
#ifdef TEST
  if(getenv("MANCHE")){k.mode=2;k.rounds=5;k.round=2;k.wins[0]=k.wins[1]=1;k.clock=2000;k.stage=atoi(getenv("MANCHE"))?Match::RESULT:Match::ROUND;k.winner=1;L.friendUser="LEO";L.col[1]=0;}
#endif
  if(!k.on())return;const std::wstring pal(L.friendUser.begin(),L.friendUser.end()),one=Menu::colorName(colourOf(false)),two=Menu::colorName(colourOf(true));const bool here=L.state==Online::OFF;const std::wstring who[2]={here?one:L.me?pal:N.name,here?two:L.me?N.name:pal};const uint32_t c[2]={Menu::rgb(colourOf(false)),Menu::rgb(colourOf(true))};N.match(img,M,k,here?-1:L.me,who,c,V.day>.5f?dayText:[](uint32_t v){return v;});}
static void matchSounds(){static int seen=0,stage=0,power=0;const Match&k=G.duo.s.match;if(!k.on()){seen=stage=power=0;return;}
  if(k.stage!=stage){stage=k.stage;if(stage==Match::RESULT)play((L.state==Online::OFF?k.winner!=Match::NOBODY:k.winner==L.me)?Sounds::PLAYER:Sounds::BACK);}if(k.power!=power){power=k.power;if(power)play(Sounds::GO);}
  const int left=k.duel()&&k.live&&k.stage==Match::ROUND?k.seconds():99;if(left<=10&&left!=seen)play(Sounds::TICK);seen=left;}
// Le joueur sans super-pastille devient bleu, avec un bord a sa couleur.
static uint32_t paleOf(int e,int X,int Y,uint32_t own){const int mark=e?Duo::GREEN:Duo::FIRST;auto in=[&](int a,int b){return a>=0&&a<224&&b>=0&&b<288&&(M->fb[a*NAMCO_FRAMEBUFFER_WIDTH+b]&mark);};return in(X-1,Y)&&in(X+1,Y)&&in(X,Y-1)&&in(X,Y+1)?0x2121FF:own;}
// Intermede : comment le passer. En ligne, il faut l'accord des deux.
static void sceneDraw(){bool on=G.scene()&&!measuring;
#ifdef TEST
  on|=getenv("INTERMEDE")!=nullptr;
#endif
  if(!on)return;auto say=[](const std::wstring&s,int y,uint32_t c){N.overlay(img,M,s,y,V.day>.5f?dayText(c):c);};const bool line=L.state==Online::PLAY;const int pass=line?G.duo.s.pass:0,own=1<<L.me;
  if(pass&own){say(tr(L"EN ATTENTE DE TON AMI"),248,Menu::CYAN);return;}if(pass)say(tr(L"TON AMI VEUT PASSER!"),232,Menu::CYAN);if(!line||clock_>=shownAt+6)say(tr(L"CLIC OU ENTRÉE: PASSER"),248,Menu::GREY);}
// Duree restante de la super-pastille : la borne la compte en 4DCB, a partir de la duree du niveau (4DBD).
static Gauge fuel(){static int most=1;Gauge g;const bool game=!inMenu&&G.ram(0x4E00)==3;const int left=game&&G.ram(0x4E04)==3&&!G.ram(0x4DA5)&&G.ram(0x4DA6)?G.ram(0x4DCB)|G.ram(0x4DCC)<<8:0;
  static int was=0;if(left){if(!was||left>most)most=max(1,G.ram(0x4DBD)|G.ram(0x4DBE)<<8);most=max(most,left);g.left=(left*Gauge::WIDE+most-1)/most;g.show=true;}was=left;
#ifdef TEST
  if(const char*e=getenv("JAUGE"))if(!inMenu){g.left=(int)(Gauge::WIDE*(V.check?1-std::fmod(clock_*.2,1):atof(e)));g.show=true;}
#endif
  return g;}
// Voile sombre du plateau, sous la question s'il y en a une ; la liste des fruits reste claire.
static void shade(uint32_t*top){const uint32_t c=(uint32_t)lround(255*(1-.55*dim_))<<24|0x000001;for(int y=24;y<Status::TOP;y++)for(int x=0;x<224;x++){uint32_t&o=top[y*224+x];if(!(o&0xFFFFFF)&&!T.covers(x,y))o=c;}}
static void draw(){
  const bool still=playing()&&paused;held_=still?held_+frame_:0;dim_=!playing()?0:V.still?(float)still:still?min(1.f,dim_+(float)frame_*6):max(0.f,dim_-(float)frame_*6);
  // l'ecran de la borne est tourne de 90 degres
  if(inMenu)N.draw(img,M,L);else for(int py=0;py<288;py++)for(int px=0;px<224;px++){uint8_t f=M->fb[(223-px)*NAMCO_FRAMEBUFFER_WIDTH+py];uint32_t c=M->hw_colors[f&31];if((f&(Duo::GREEN|Duo::FIRST))&&(c&0xff)>0xC0&&(c>>16&0xff)<0x80&&((c>>8&0xff)>0xC0||(f&Duo::GREEN&&G.duo.pord()))){const int e=(f&Duo::GREEN)!=0;uint32_t v=tintOf(e);if(G.duo.s.match.duel()&&G.duo.weak(e))v=paleOf(e,223-px,py,v);c=(v&0xff)<<16|(v&0xff00)|(v>>16&0xff);}img[py*224+px]=(c&0xff)<<16|(c&0xff00)|(c>>16&0xff);}
  if(leveled())Status::blank(img);
  if(!inMenu&&L.state==Online::PLAY){if(greeting())N.overlay(img,M,std::wstring(tr(L"TU ES LE "))+Menu::colorName(L.col[L.me]),272,Menu::rgb(L.col[L.me]));if(L.stallSince>=0&&L.now>L.stallSince+.6)N.overlay(img,M,tr(L"ATTENTE DE TON AMI"),140,Menu::CYAN);}
#ifdef TEST
  if(getenv("LABY")&&!inMenu){if(getenv("VIES")){for(int i=0;i<256;i++)if(int u=i%16-8,v=i/16-8;u*u+v*v<36)N.icon[i]=0xFFFF00;N.known=true;G.ram(0x4E15)=(uint8_t)atoi(getenv("VIES"));}if(!maze[24*224+100])inventMaze();memcpy(img,maze,sizeof maze);const int at[5][3]={{104,212,0xFFFF00},{104,108,0xFF0000},{92,134,0xFFB8FF},{116,134,0x00FFFF},{44,144,0xFFB852}};for(auto&a:at)for(int j=0;j<14;j++)for(int i=0;i<14;i++){float u=i-6.5f,v=j-6.5f;if(u*u+v*v<46&&!(&a==&at[0]&&u>0&&fabsf(v)<u))img[(a[1]+j)*224+a[0]+i]=a[2];}}
  // Essai : des carres qui bougent, car la ROM maison affiche une image fixe.
  if(V.check&&!inMenu)for(int q=0;q<5;q++){int X=(int)(clock_*(40+q*13)+q*50)%208,Y=(int)(clock_*(q*17)+q*60)%272;for(int j=0;j<14;j++)for(int i=0;i<14;i++)img[(Y+j)*224+X+i]=q==2?0x60FFB8FF:0xFFE000>>q;}
#endif
  // A deux en meme temps, la borne croit a une partie a un joueur et annonce « PLAYER ONE » : on ne l'affiche pas. Tour a tour, l'annonce reste utile.
  if(!inMenu&&together){static const char who[]="PLAYER@ONE";bool said_=true;for(int i=0;i<10;i++)said_&=M->video_ram[0x40+(27-(9+i))*32+12]==(uint8_t)who[i];if(said_)for(int y=112;y<120;y++)memset(img+y*224+72,0,80*4);}
  if(!inMenu)paintWalls();
  if(leveled()&&L.state==Online::PLAY&&G.level()==Game::LAST&&G.ram(0x4E04)>=0x0C)N.overlay(img,M,tr(L"BIEN JOUÉ !"),140,Menu::YELLOW);
  if(!inMenu)pordDraw(),matchDraw(),sceneDraw();
  const bool few=inMenu||!N.lives(img,M,G.ram(0x4E15));
  bool light=V.day>.5f;if(light)dayLight(!inMenu,greeting(),!few);if(leveled()){if(!greeting())T.bar(N,img,M,levelNow(),frame_,light?dayText:[](uint32_t c){return c;});T.list(N,img,M,levelNow(),(float)frame_,V.still);}if(!inMenu&&resume_>0){double q=resume_/BEAT;int d=min(3,(int)std::ceil(q));N.count(img,M,d,(float)(d-q),light?0xE6A200:0xFFFF00);}static uint32_t strip[288*224];std::wstring b=banner();if(!b.empty()){memset(strip,0,224*8*4);N.img=strip;N.m=M;N.text(b,0,0,light?0x50505E:0xC4C4D0);}
  FX.power=V.ui.set.quick?0:V.ui.set.neon;if(FX.power)shine();
  if(!inMenu){if(!halted()&&!V.busy())FX.watch(G,(float)frame_);FX.tint(img);}else{FX.clear();FX.white=N.screen==Menu::RECORD&&N.fresh?(float)N.shine():0;}
  Picture p;p.game=img;p.gauge=fuel();p.strip=b.empty()?nullptr:strip;p.stripW=min(224,8*(int)b.size());p.fx=V.ui.set.quick?nullptr:&FX;if(FX.power&&!inMenu)auras(p);if(p.fx)follow(p);Interface&u=V.ui;float dt=(float)frame_;u.full=V.full;updateLine();u.step(dt);static uint32_t top[288*224];const bool asked=u.ask.v>.004f||u.asking();if(asked){if(!inMenu)N.t+=frame_;N.question(top,M,u.question,u.detail,u.kind,u.choice==Interface::YES?0:u.choice==Interface::NO?1:2,u.ask.v);p.ask=top;}if(dim_>0){if(!asked)memset(top,0,sizeof top);shade(top);p.ask=top;}
  static float day=-1,veil=-1;float to=u.set.theme==1||(u.set.theme==0&&autoLight)?1.f:0.f,vt=1-u.set.bright;if(day<0){day=to;veil=vt;}day=std::fabs(to-day)<.01f?to:day+(to-day)*min(1.f,dt*9);veil=std::fabs(vt-veil)<.004f?vt:veil+(vt-veil)*min(1.f,dt*18);V.solid=u.set.quick;V.shy=u.set.shy;V.live=u.set.shy&&!u.set.quick;V.still=u.set.quick||!u.set.moves;
  // Automatique : plus il y a de details derriere, plus c'est flou. Rien d'autre ne change : au meme pourcentage, le rendu est le meme a la main.
  static float blur=-1;float fog=u.set.blur;if(u.set.smart){fog=min(1.f,.22f+V.busy_*1.15f);}if(blur<0)blur=fog;blur=std::fabs(fog-blur)<.012f?fog:blur+(fog-blur)*min(1.f,dt*6);if(!u.set.smart&&u.drag==Interface::BLUR)blur=fog;u.blur=blur;V.look(std::round(veil*200)/200,day,std::round(blur*100)/100);V.paint(p,dt);}
static void put(const wchar_t*k,int v){WritePrivateProfileStringW(L"Pac-Man",k,std::to_wstring(v).c_str(),ini.c_str());}
static int get(const wchar_t*k,int def,int lo,int hi){return min(hi,max(lo,(int)GetPrivateProfileIntW(L"Pac-Man",k,def,ini.c_str())));}
static const wchar_t*const KEYS[8]={L"j1_haut",L"j1_gauche",L"j1_bas",L"j1_droite",L"j2_haut",L"j2_gauche",L"j2_bas",L"j2_droite"};
// Reglages des parties a deux, en ligne (ligne_) et sur ce PC (deux_).
static void keepRules(const std::wstring&n,const Rules&r){auto o=[&](const wchar_t*k,int v){put((n+k).c_str(),v);};o(L"mode",r.mode);o(L"vies",r.lives);o(L"niveau",r.level);o(L"manches_versus",r.rounds[1]);o(L"manches_duel",r.rounds[2]);o(L"fantomes_versus",r.ghosts[1]);o(L"fantomes_duel",r.ghosts[2]);}
static void readRules(const std::wstring&n,Rules&r,int modes){auto i=[&](const wchar_t*k,int d,int a,int b){return(uint8_t)get((n+k).c_str(),d,a,b);};const uint8_t m=i(L"mode",0,0,modes-1);r.lives=i(L"vies",3,1,Rules::LIVES);r.level=i(L"niveau",1,1,Rules::LEVELS);r.rounds[1]=i(L"manches_versus",4,2,10);r.rounds[2]=i(L"manches_duel",5,3,9);r.ghosts[1]=i(L"fantomes_versus",2,1,3);r.ghosts[2]=i(L"fantomes_duel",2,0,4);r.tidy();r.mode=m;}
static void save(){Settings&o=V.ui.set;put(L"facile",N.easy!=0);put(L"vitesse",N.speed);put(L"mode",N.mode);put(L"couleur",N.color);put(L"couleur1",N.first);put(L"couleur_ligne",onlineColour);keepRules(L"ligne_",onlineRules);put(L"ligne_facile",onlineEasy);put(L"ligne_vitesse",onlineSpeed);keepRules(L"deux_",N.duo);put(L"record_normale",N.high[0]);put(L"record_facile",N.high[1]);put(L"chrono_total",T.total);for(int i=0;i<Progress::COUNTS;i++)put(Progress::key(i),N.did.count[i]);put(L"clarte",(int)lround(o.bright*100));put(L"volume",(int)lround(o.volume*100));put(L"theme",o.theme);put(L"audio",o.audio);put(L"verre_direct",o.shy);put(L"flou",(int)lround(o.blur*100));put(L"flou_auto",o.smart);put(L"neon",o.neon);put(L"performance",o.quick);put(L"animations",o.moves);put(L"images",o.fps);put(L"langue",o.lang);for(int i=0;i<8;i++)put(KEYS[i],bound[i/4][i%4]);}
static void setVolume(float v){V.ui.set.volume=v;level=v*v;N.mute=v<=0;}
static void muteKey(){static float was=.8f;float v=V.ui.set.volume;if(v>0){was=v;setVolume(0);}else setVolume(was);save();play(Sounds::CHANGE);}
static void swapKeys(){for(int i=0;i<4;i++)std::swap(bound[0][i],bound[1][i]);nameKeys();save();play(Sounds::CHANGE);}
// Temps par niveau : section [Niveaux] de l'ini, cles n12 (Normale) et f12 (Facile), en millisecondes. Demos : un fichier par niveau.
static std::wstring demos;                            // dossier, vide pendant une mesure
static std::wstring levelKey(bool easy,int level){return(easy?L"f":L"n")+std::to_wstring(level);}
static std::wstring demoFile(bool easy,int level){return demos+levelKey(easy,level)+L".demo";}
static void loadLevels(){static wchar_t all[32768];const DWORD n=GetPrivateProfileSectionW(L"Niveaux",all,32768,ini.c_str());
  for(const wchar_t*p=all;p<all+n&&*p;p+=wcslen(p)+1){wchar_t kind;int level;unsigned ms;if(swscanf(p,L"%lc%d=%u",&kind,&level,&ms)!=3||(kind!=L'n'&&kind!=L'f')||level<1||level>Progress::LEVELS)continue;const bool easy=kind==L'f';N.did.best[easy][level]=ms;N.did.demo[easy][level]=!demos.empty()&&GetFileAttributesW(demoFile(easy,level).c_str())!=INVALID_FILE_ATTRIBUTES;}}
static bool writeFile(const std::wstring&n,const std::vector<uint8_t>&b){HANDLE f=CreateFileW(n.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(f==INVALID_HANDLE_VALUE)return false;DWORD g=0;const bool ok=WriteFile(f,b.data(),(DWORD)b.size(),&g,0)&&g==b.size();CloseHandle(f);return ok;}
// Un niveau fini : on ne garde que le meilleur temps, avec sa demo.
static void keepLevel(Demo&d){const bool easy=d.head.easy!=0;const int level=d.head.level;if(level<1||level>=Progress::LEVELS)return;uint32_t&best=N.did.best[easy][level];if(best&&best<=d.head.ms)return;
  best=max(1u,d.head.ms);WritePrivateProfileStringW(L"Niveaux",levelKey(easy,level).c_str(),std::to_wstring(best).c_str(),ini.c_str());if(demos.empty())return;CreateDirectoryW(demos.c_str(),0);N.did.demo[easy][level]=writeFile(demoFile(easy,level),d.pack());}
// Langue du jeu : celle des reglages, sinon celle de Windows, sinon l'anglais.
static void speak(){int l=V.ui.set.lang;Lang::now()=l?l-1:Lang::ofWindows(GetUserDefaultUILanguage());}
static void loadSettings(){Settings&o=V.ui.set;T.total=get(L"chrono_total",0,0,1)!=0;N.easy=get(L"facile",0,0,1);N.speed=get(L"vitesse",1,0,2);N.mode=get(L"mode",0,0,3);N.color=get(L"couleur",0,0,Menu::COLORS-1);N.first=get(L"couleur1",6,0,Menu::COLORS-1);if(N.first==N.color)N.first=(N.color+1)%Menu::COLORS;onlineColour=get(L"couleur_ligne",6,0,Menu::COLORS-1);readRules(L"ligne_",onlineRules,Rules::MODES);onlineEasy=get(L"ligne_facile",N.easy,0,1);onlineSpeed=get(L"ligne_vitesse",N.speed,0,2);readRules(L"deux_",N.duo,Rules::MODES+1);N.high[0]=get(L"record_normale",0,0,999990);N.high[1]=get(L"record_facile",0,0,999990);for(int i=0;i<Progress::COUNTS;i++)N.did.count[i]=get(Progress::key(i),0,0,2000000000);loadLevels();o.bright=get(L"clarte",50,0,100)/100.f;setVolume(get(L"volume",80,0,100)/100.f);o.theme=get(L"theme",0,0,2);o.audio=get(L"audio",0,0,2);o.shy=get(L"verre_direct",1,0,1);o.blur=get(L"flou",50,0,100)/100.f;o.smart=get(L"flou_auto",1,0,1);o.neon=get(L"neon",1,0,2);o.quick=get(L"performance",0,0,1);o.moves=get(L"animations",1,0,1);o.fps=get(L"images",0,0,1000);o.lang=get(L"langue",0,0,Lang::COUNT);speak();
  // Par defaut, les lettres placees comme ZQSD, quel que soit le clavier.
  const int d[8]={(int)MapVirtualKeyW(0x11,MAPVK_VSC_TO_VK),(int)MapVirtualKeyW(0x1E,MAPVK_VSC_TO_VK),(int)MapVirtualKeyW(0x1F,MAPVK_VSC_TO_VK),(int)MapVirtualKeyW(0x20,MAPVK_VSC_TO_VK),VK_UP,VK_LEFT,VK_DOWN,VK_RIGHT};
  bool swap=get(L"joueur1_fleches",0,0,1);for(int i=0;i<8;i++)bound[i/4][i%4]=get(KEYS[i],d[swap?i^4:i],1,254);nameKeys();}
// Records : une partie seul (ou tour a tour) compte, a deux non. Un par difficulte, gardes dans ReBorneArcade.ini.
static bool counting=false;static int before_=0;
static bool solo=false,training=false;static int launched=1; // solo : un seul joueur, ses niveaux et statistiques comptent ; training : partie lancee depuis le profil, sans high score
static void keepHigh(){if(!counting||inMenu)return;int v=G.high();if(v>N.high[N.easy!=0]&&v<=999990){N.high[N.easy!=0]=v;}}
static void playName(const std::wstring&raw){N.setName(raw);std::string o;for(wchar_t c:N.name)if(c<128)o+=(char)c;L.user=Online::clean(o,26);}
static void rename(bool ok){N.naming=false;std::wstring v=N.draft;while(!v.empty()&&v.back()==L' ')v.pop_back();while(!v.empty()&&v[0]==L' ')v.erase(0,1);if(!ok)return;WritePrivateProfileStringW(L"Pac-Man",L"pseudo",v.empty()?nullptr:v.c_str(),ini.c_str());playName(v.empty()?windowsName:v);}
static void play(int players,bool duo=false){keys.clear();keys2.clear();save();G.setSpeed(N.factor());N.screen=Menu::MAIN;if(duo)G.load(*G.pristine),G.setSpeed(N.factor());if(G.start(players,N.easy&&(!duo||N.duo.mode==Rules::NORMAL),duo,duo?&N.duo:nullptr)||!CHECK){inMenu=false;T.begin();solo=players==1&&!duo;training=false;launched=1;REC.reset();if(solo)N.did.begin();counting=!duo;before_=N.high[N.easy!=0];G.setHigh(before_);together=duo;prime();}else G.abort();}
// Depuis le profil : jouer a partir d'un niveau, ou voir la demo de son meilleur temps.
static void enter(){inMenu=paused=together=counting=false;T.begin();REC.reset();N.screen=Menu::PROFILE;prime();}
static void train(int level){if(!N.did.open(N.easy!=0,level))return;keys.clear();keys2.clear();save();best=G.record();G.load(*G.pristine);G.setSpeed(N.factor());if(!G.start(1,N.easy!=0,false,nullptr,level)&&CHECK){G.abort();return;}
  G.setHigh(N.high[N.easy!=0]);solo=training=true;launched=level;N.did.begin();enter();}
static bool readFile(const std::wstring&n,Bytes&b);
static void watch(int level){Bytes b;Demo d;const bool easy=N.easy!=0;if(!N.did.demo[easy][level])return;if(!readFile(demoFile(easy,level),b)||!d.unpack(b)||d.head.level!=level){N.did.demo[easy][level]=false;play(Sounds::ERR);return;}
  best=G.record();SHOW.start(G,d);solo=false;training=true;launched=level;keys.clear();keys2.clear();play(Sounds::OK);enter();}
static void toMenu(bool abort){const bool back=training&&!inMenu;keepHigh();if((counting||solo)&&!inMenu)save();counting=solo=training=SHOW.on=false;if(back){G.load(*G.pristine);G.setRecord(best);inMenu=true;paused=false;keys.clear();keys2.clear();N.screen=Menu::PROFILE;return;}if(abort)G.abort();else if(together){const Game::Record r=G.record();G.load(*G.pristine);G.setRecord(r);} /* les reglages de la partie a deux ne restent pas */inMenu=true;together=false;paused=false;keys.clear();keys2.clear();N.screen=Menu::MAIN;}
// ---- en ligne : la partie part d'une borne neuve, on retrouve son record en revenant
static void openOnline(bool host){best=G.record();L.easy=onlineEasy;L.speed=onlineSpeed;counting=false;N.screen=Menu::LINK;N.typed.clear();N.pickId=0;if(!L.open(host)){L.state=Online::LOST;L.lost="RÉSEAU INDISPONIBLE";}L.rules=onlineRules;L.col[!host]=onlineColour;L.col[host]=onlineColour?0:6;}
static void leaveOnline(){L.close();G.load(*G.pristine);G.setRecord(best);toMenu(false);}
static void copyCode(){if(L.code.empty()||!OpenClipboard(W))return;EmptyClipboard();HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,L.code.size()+1);if(h){memcpy(GlobalLock(h),L.code.c_str(),L.code.size()+1);GlobalUnlock(h);if(!SetClipboardData(CF_TEXT,h))GlobalFree(h);}CloseClipboard();}
static void pasteCode(){std::string t;if(OpenClipboard(W)){if(HGLOBAL h=GetClipboardData(CF_TEXT)){if(const char*p=(const char*)GlobalLock(h)){t.assign(p,strnlen(p,min<size_t>(GlobalSize(h),20000)));GlobalUnlock(h);}}CloseClipboard();}
  size_t a=t.find_first_not_of(" \t\r\n"),b=t.find_last_not_of(" \t\r\n");std::string ip=a==std::string::npos?"":t.substr(a,b-a+1);
  if(L.me&&Online::parseIp(ip)){N.typed=ip;play(L.joinIp(ip)?Sounds::OK:Sounds::ERR);return;}
  if(L.paste(t))play(Sounds::OK);else if(L.state<Online::PICK)play(Sounds::ERR);}
static void enterLink(){if(!L.me||L.state==Online::LINKING||L.state==Online::LOST)return;bool ok;if(!N.typed.empty())ok=L.joinIp(N.typed);else if(!L.found.empty())ok=L.join(L.found[N.picked(L)].id);else return;play(ok?Sounds::OK:Sounds::ERR);}
static void online(double dt){static std::string copied;
  uint32_t a=keys.now(),b=keys2.now();if(L.tick(dt,(uint8_t)((a?a:b)&15),Menu::factorOf(L.speed))){keys.used();keys2.used();}
  static Online::State was=Online::OFF;static size_t games=0;static std::string note;
  if(L.state!=was){if(L.state==Online::PICK||L.state==Online::MODE)play(Sounds::LINKED);if(L.state==Online::MODE)N.line=0;else if(L.state==Online::LOST||(was==Online::LINKING&&L.state==Online::OPENING))play(Sounds::ERR);}
  if(L.me&&L.state<=Online::WAIT_CODE&&L.found.size()>games)play(Sounds::PLAYER);else if(L.note!=note&&!L.note.empty()&&was==L.state)play(Sounds::ERR);
  was=L.state;games=L.found.size();note=L.note;
  if(L.state==Online::PICK)N.screen=Menu::COLOR;else if(L.state==Online::MODE)N.screen=Menu::MODES;
  if(L.code!=copied){copied=L.code;copyCode();}
  if(L.started){L.started=false;G.setSpeed(Menu::factorOf(L.speed));inMenu=false;together=true;paused=false;shownAt=clock_;T.begin();prime();}
  if(L.state==Online::PLAY){namco_decode(M);G.duo.draw(!L.me,(int)lround(L.s->errY),(int)lround(L.s->errX));pordSounds();matchSounds();
    }
  else if(L.state==Online::DONE){if(!inMenu){inMenu=true;N.screen=Menu::END;N.total=T.time;N.ends[0]=L.score[0];N.ends[1]=L.score[1];}}
  else if(L.state==Online::LOST){if(!inMenu)inMenu=true;N.screen=Menu::LINK;}}
static int called=0; // F10 sur ce PC
// Passer l'intermede : tout de suite sur ce PC, ou une demande en ligne.
static bool passing=false;
static void passScene(){if(inMenu||halted()||!G.scene())return;if(L.state==Online::PLAY){if(!L.s||L.s->skips||G.duo.s.pass>>L.me&1)return;L.s->pass();}else if(together)passing=true;else G.skipScene();play(Sounds::CHANGE);}
// Partie sans deuxieme joueur en meme temps (seul, tour a tour) ou demo : la borne avance par pas de Game::QUANTUM, puis on dessine une fois.
static void alone(double dt){static double us=0;us+=dt*1e6*G.rate();const uint8_t a=(keys.now()?keys.now():keys2.now())&15;keys.used(dt);keys2.used(dt); // le joueur 2 (tour a tour) a le meme joystick, comme sur une borne debout
  const bool any=us>=Game::QUANTUM,demo=SHOW.on;M->no_video=true;for(;us>=Game::QUANTUM&&(!demo||SHOW.on);us-=Game::QUANTUM){const double real=Game::QUANTUM/G.rate()/1e6;if(demo)SHOW.step(G);else if(solo){if(REC.step(G,a))keepLevel(REC.demo);N.did.watch(G,real);}else G.tick(a);}M->no_video=false;if(any)namco_decode(M);
  if(demo){if(!SHOW.on)toMenu(false);return;}if(counting)N.did.count[Progress::HIGHEST]=max(N.did.count[Progress::HIGHEST],solo&&G.ram(0x4E00)==Game::PLAY?G.level():0);keepHigh();if(CHECK&&G.over())finish(false);}
static void lap(double dt){const int level=G.level();const double exact=SHOW.on?SHOW.us:solo&&(REC.live||REC.done==level)?REC.us:solo?0:-1;T.tick(G.duo.s.on?0:G.ram(0x4E09)&1,level,G.ram(0x4E04),dt,exact<0?exact:exact/1e6);}
static void step(){static LARGE_INTEGER f,l;LARGE_INTEGER t;if(!f.QuadPart){QueryPerformanceFrequency(&f);QueryPerformanceCounter(&l);}QueryPerformanceCounter(&t);double dt=(double)(t.QuadPart-l.QuadPart)/f.QuadPart;l=t;if(dt>.05)dt=.05;
  // Apres une pause, les reglages ou la question pour quitter : 3, 2, 1 avant de rendre la main. Une nouvelle pause annule le compte.
  {static bool held=false;bool now=playing()&&L.state==Online::OFF&&(paused||browsing()||V.ui.opened()||V.ui.asking());if(now||!playing()||L.state!=Online::OFF)resume_=0;else if(held&&!measuring){resume_=3*BEAT;play(Sounds::TICK);}else if(resume_>0&&!V.busy()){int a=(int)std::ceil(resume_/BEAT);resume_=max(0.,resume_-dt);int b=(int)std::ceil(resume_/BEAT);if(b!=a)play(b?Sounds::TICK:Sounds::GO);}held=now;}
#ifdef TEST
  if(getenv("FRUITS"))T.open=true;if(const char*e=getenv("CHRONO"))T.time=T.laps[0].time=atof(e);
#endif
  if(!leveled()||V.ui.opened()||V.ui.asking())T.open=false;if(!inMenu)G.eyes();if(!inMenu&&!halted()&&!G.ending())lap(dt);
  frame_=dt;{static bool was=false;bool now=halted();if(was&&!now)prime();was=now;}clock_+=dt;if(inMenu){N.t+=dt;int l=N.letters();updates();if(!holding())N.born+=dt;if(N.letters()!=l&&N.opening())play(Sounds::MOVE,.6f);}if(L.state!=Online::OFF)online(dt);
  else if(!inMenu&&!halted()&&together){static double fr=0;fr=min(4.,fr+dt*1e6/16500*G.rate());while(fr>=1){fr--;{uint32_t a=keys.now()&15,z=keys2.now()&15;if(called){called--;a|=Pord::KEY;}if(passing){passing=false;a|=Game::SKIP;z|=Game::SKIP;}G.duoFrame((uint8_t)a,(uint8_t)z);}keys.used();keys2.used();if(G.over()){finish(false);break;}}if(!inMenu){if(G.duo.s.match.on()||G.duo.s.pord.stage)namco_decode(M);G.duo.draw();pordSounds();matchSounds();}}
  else if(!inMenu&&!halted())alone(dt);
  applaud();
  // Limite d'images par seconde : le jeu avance a chaque rafraichissement, le dessin attend son tour. Le retard se reporte, pour tomber juste en moyenne.
  static double since=0,due=0;since+=dt;if(int n=V.ui.limit();n<V.ui.hz){due+=dt;if(due<1./n-.0015)return;due=min(due-1./n,1./n);}frame_=since;since=0;Perf::Span q(P_,Perf::DRAW);draw();}
static void fullscreen(){V.fullscreen();}
static uint32_t key(WPARAM w){switch(w){case VK_UP:return NAMCO_INPUT_P1_UP;case VK_DOWN:return NAMCO_INPUT_P1_DOWN;case VK_LEFT:return NAMCO_INPUT_P1_LEFT;case VK_RIGHT:return NAMCO_INPUT_P1_RIGHT;}return 0;}
static uint32_t key2(WPARAM w){switch(w){case 'Z':case 'W':return NAMCO_INPUT_P1_UP;case 'S':return NAMCO_INPUT_P1_DOWN;case 'Q':case 'A':return NAMCO_INPUT_P1_LEFT;case 'D':return NAMCO_INPUT_P1_RIGHT;}return 0;}
static void setColor(int c,int who){if(L.state==Online::OFF){int&o=who?N.color:N.first;if(c==(who?N.first:N.color)||c==o)return;o=c;}else{if(L.ready||!L.free(c))return;L.setColor(c);onlineColour=c;}play(Sounds::CHANGE);}
// Change une ligne de reglages : en solo, a deux sur ce PC, ou en ligne chez l'hote.
static void setRule(int row,int d){if(N.screen==Menu::PROFILE){if((d<0)!=(N.easy!=0)){N.easy=d<0;play(Sounds::CHANGE);}return;}if(L.state==Online::OFF){bool easy=N.easy!=0;Rules none,&r=N.screen==Menu::SOLO?none:N.duo;if(N.screen==Menu::SOLO)none.mode=Rules::TURNS;const int skip=N.screen==Menu::SOLO;
    if(Menu::shift(row+skip,d,r,easy,N.speed,Rules::MODES+1))play(Sounds::CHANGE);N.easy=easy;N.line=min(row,skip?Menu::ALONE-1:Menu::lines(r)-1);return;}
  if(L.me||L.go)return;Rules r=L.rules;bool easy=L.easy;int speed=L.speed;if(!Menu::shift(row,d,r,easy,speed))return;L.setRules(r,easy,speed);onlineRules=L.rules;onlineEasy=easy;onlineSpeed=speed;N.line=min(row,Menu::lines(L.rules)-1);play(Sounds::CHANGE);}
// Couleur suivante, en sautant celle de l'autre joueur.
static void turnColor(int d,int who){int n=Menu::COLORS,o=L.state==Online::OFF?(who?N.first:N.color):L.col[!L.me],c=((L.state==Online::OFF?(who?N.color:N.first):L.col[L.me])+d+n)%n;if(c==o)c=(c+d+n)%n;setColor(c,who);}
// ---- mises a jour : verifiees au lancement, avant le bonjour, ou depuis les reglages
static Update U;static bool offered=false,wanted=false;static std::wstring ignored;static double askedAt=0;
static bool holding(){return N.born<=0&&((U.state==Update::CHECKING&&clock_-askedAt<1.8)||V.ui.asking());} // sans reponse rapide de GitHub, le menu n'attend pas
static std::wstring wide(const std::string&v){return std::wstring(v.begin(),v.end());}
static void offer(){offered=true;V.ui.confirm(tr(L"NOUVELLE MISE À JOUR"),L"V"+wide(U.version)+tr(L", METTRE À JOUR ?"),Menu::OFFER,Interface::YES);keys.clear();keys2.clear();play(Sounds::MOVE);}
// Fin d'une partie sur ce PC : le record, le resultat a deux, ou le menu. abort : la borne est encore en jeu.
static bool trained=false;static int players_=1; // la partie qui vient de finir, pour rejouer la meme
static void finish(bool abort){N.total=T.time;if(together){N.ends[0]=G.result(0);N.ends[1]=G.result(1);toMenu(abort);N.screen=Menu::END;return;}keepHigh();const int now=N.high[N.easy!=0],score=max(G.score(0),solo?0:G.score(1));N.fresh=counting&&now>before_;players_=solo?1:2;trained=training;toMenu(abort);N.screen=Menu::RECORD;N.reached=N.fresh?now:score;N.shown=N.t;}
// Niveau 255 fini : apres le clignotement du labyrinthe, on propose le 256 et son bug. En ligne, un simple message, car le jeu ne peut pas s'arreter.
static bool completed(){const int st=G.ram(0x4E04);return leveled()&&levelNow()==Game::LAST&&st>=0x1E&&st<=0x22;}
static void applaud(){static bool said=false;if(inMenu){said=false;return;}if(said||SHOW.on||launched>Game::LAST||L.state!=Online::OFF||V.ui.asking()||!(completed()||(leveled()&&levelNow()>Game::LAST)))return;
  said=true;N.total=T.time;settings(false);V.ui.confirm(tr(L"BIEN JOUÉ !"),tr(L"FAIRE LE NIVEAU 256"),Menu::DONE_,Interface::YES);keys.clear();keys2.clear();play(Sounds::PLAYER);}
static void updates(){Interface&u=V.ui;int s=U.state;bool calm=inMenu&&L.state==Online::OFF&&N.screen==Menu::MAIN&&!u.opened()&&!u.asking()&&!N.naming&&!V.busy();
  if(s==Update::FOUND&&calm&&(wanted||(!offered&&wide(U.version)!=ignored))){wanted=false;offer();}
  if(u.asking()&&u.kind==Menu::WAIT_){if(s==Update::LOADING)u.detail=std::to_wstring((int)U.percent)+L"%";else if(s==Update::BROKEN)u.confirm(tr(L"MISE À JOUR RATÉE"),tr(L"RÉESSAIE PLUS TARD"),Menu::NOTE_),play(Sounds::ERR);
    else if(s==Update::READY){save();if(U.restart())DestroyWindow(W);else u.confirm(tr(L"MISE À JOUR FAITE"),tr(L"RELANCE LE JEU"),Menu::NOTE_);}}}
static void updateLine(){Interface&u=V.ui;const std::wstring v=wide("Version " VERSION);bool free=inMenu&&L.state==Online::OFF;switch(U.state){
  case Update::CHECKING:u.news=tr(L"Vérification…");u.action=L"";break;case Update::LATEST:u.news=v+tr(L", à jour");u.action=tr(L"Vérifier");break;case Update::FAILED:u.news=tr(L"Vérification impossible");u.action=tr(L"Réessayer");break;
  case Update::FOUND:u.news=tr(L"Version ")+wide(U.version)+(free?tr(L" disponible"):tr(L" : reviens au menu"));u.action=free?tr(L"Installer"):L"";break;case Update::LOADING:u.news=tr(L"Téléchargement…");u.action=L"";break;default:u.news=v;u.action=tr(L"Vérifier");}}
static void askQuit(){if(!inMenu&&SHOW.on){play(Sounds::BACK);toMenu(false);return;}V.ui.confirm(inMenu?tr(L"QUITTER LE JEU ?"):tr(L"QUITTER LA PARTIE ?"),inMenu?L"":L.state!=Online::OFF?tr(L"TON AMI SERA PRÉVENU"):tr(L"ELLE SERA PERDUE"));keys.clear();keys2.clear();play(Sounds::MOVE);}
static void back(){play(Sounds::BACK);if(L.state!=Online::OFF)leaveOnline();else if(N.screen==Menu::COLOR){N.screen=Menu::MODES;N.line=0;}else if(N.screen==Menu::RECORD&&trained)N.screen=Menu::PROFILE;else{save();toMenu(false);}}
// Choix d'un niveau. En defilement rapide, le bruit est plus doux et espace, pour ne pas crepiter.
static void pickLevel(int n,bool wheel=false){static double last=-9;if(n==N.level)return;N.level=n;N.hover.act=Menu::NONE;const double gap=clock_-last;const bool fast=wheel||gap<.2;if(fast&&gap<.11)return;last=clock_;play(Sounds::MOVE,fast?.3f:1);}
// Une touche dans les menus ; un clic de souris passe aussi par ici.
static void menuKey(WPARAM w){
  if(N.naming){if(w==VK_RETURN){rename(true);play(Sounds::OK);}else if(w==VK_ESCAPE){rename(false);play(Sounds::BACK);}else if(w==VK_BACK&&!N.draft.empty()){N.draft.pop_back();play(Sounds::MOVE);}else if(w==VK_F11)fullscreen();return;}
  if(w==VK_F11){fullscreen();return;}if(N.opening()){N.skip();return;}
  bool line=N.screen==Menu::LINK;uint32_t d=line?key(w):key(w)|key2(w);
  if(N.screen==Menu::PROFILE){const uint32_t k=d|way(0,w);if(w==VK_ESCAPE){play(Sounds::BACK);save();N.screen=Menu::MAIN;}else if(w==VK_TAB){N.stats=!N.stats;play(Sounds::MOVE);}else if(N.stats)return;else if(w=='D'){if(N.hasDemo())watch(N.level);}
    else if(w==VK_RETURN){play(N.did.open(N.easy!=0,N.level)?Sounds::OK:Sounds::ERR);train(N.level);}else if(k&(NAMCO_INPUT_P1_LEFT|NAMCO_INPUT_P1_RIGHT))setRule(0,k&NAMCO_INPUT_P1_RIGHT?1:-1);
    else{const int go=w==VK_PRIOR?-9:w==VK_NEXT?9:w==VK_HOME?-Progress::LEVELS:w==VK_END?Progress::LEVELS:k&NAMCO_INPUT_P1_UP?-1:k&NAMCO_INPUT_P1_DOWN?1:0;if(go)pickLevel(abs(go)==Progress::LEVELS?(go<0?1:(int)Progress::LEVELS):N.ring.step(N.level,go,clock_));}return;}
  if((N.screen==Menu::COLOR||(N.screen==Menu::END&&L.state!=Online::OFF))&&w!=VK_RETURN&&w!=VK_ESCAPE){bool duo=L.state==Online::OFF;for(int p=0;p<(duo?2:1);p++){uint32_t k=duo?way(p,w):d|way(0,w);int m=k==NAMCO_INPUT_P1_RIGHT?1:k==NAMCO_INPUT_P1_LEFT?-1:0;if(m)turnColor(m,p);}if(duo&&w=='C'&&!way(0,w)&&!way(1,w))swapKeys();return;}
  if(N.screen==Menu::MODES||N.screen==Menu::SOLO){const bool here=L.state==Online::OFF,solo=N.screen==Menu::SOLO;const uint32_t k=d|way(0,w);if(w==VK_ESCAPE)back();else if(!here&&(L.me||L.go))return;else if(w==VK_RETURN){play(Sounds::OK);save();if(!here)L.launch();else if(solo)play(1);else if(N.duo.mode==Rules::TURNS)play(2);else N.screen=Menu::COLOR;}else if(w=='M'&&solo)muteKey();else if(k&(NAMCO_INPUT_P1_UP|NAMCO_INPUT_P1_DOWN)){const int n=solo?Menu::ALONE:Menu::lines(here?N.duo:L.rules);N.line=(N.line+(k==NAMCO_INPUT_P1_DOWN?1:n-1))%n;play(Sounds::MOVE);}else if(k)setRule(N.line,k==NAMCO_INPUT_P1_RIGHT?1:-1);return;}
  if(d&&(N.screen==Menu::END||N.screen==Menu::RECORD))return;
  if(d&&line){int n=(int)L.found.size();if(L.me&&n&&L.state<Online::LINKING){int i=N.picked(L)+(d==NAMCO_INPUT_P1_DOWN?1:d==NAMCO_INPUT_P1_UP?n-1:0);uint32_t id=L.found[i%n].id;if(id!=N.pickId){N.pickId=id;play(Sounds::MOVE);}N.typed.clear();}return;}
  if(d){int m=N.mode,j=N.join;N.move(d==NAMCO_INPUT_P1_DOWN?1:d==NAMCO_INPUT_P1_UP?-1:0,d==NAMCO_INPUT_P1_RIGHT?1:d==NAMCO_INPUT_P1_LEFT?-1:0);if(m!=N.mode||j!=N.join)play(Sounds::MOVE);return;}
  switch(N.screen){
  case Menu::MODES:case Menu::SOLO:case Menu::PROFILE:break;
  case Menu::CHOICE:if(w==VK_RETURN){play(Sounds::OK);openOnline(!N.join);}else if(w==VK_ESCAPE){play(Sounds::BACK);N.screen=Menu::MAIN;}break;
  case Menu::LINK:if(w==VK_ESCAPE)back();else if(w==VK_RETURN)enterLink();else if(w=='V')pasteCode();else if(w=='C'){copyCode();if(!L.code.empty())play(Sounds::CHANGE);}
    else if(w==VK_BACK&&!N.typed.empty()){N.typed.pop_back();play(Sounds::MOVE);}break;
  case Menu::COLOR:if(w==VK_RETURN){if(L.state==Online::OFF){play(Sounds::OK);play(1,true);}else if(!L.ready){play(Sounds::OK);save();L.again();}}else if(w==VK_ESCAPE)back();break;
  case Menu::RECORD:if(w==VK_RETURN){play(Sounds::OK);if(trained)train(launched);else play(players_);}else if(w==VK_ESCAPE)back();break;
  case Menu::END:if(w==VK_RETURN){if(L.state==Online::OFF){play(Sounds::OK);play(1,true);}else if(!L.ready){play(Sounds::OK);save();L.again();}}else if(w==VK_ESCAPE)back();break;
  case Menu::MAIN:if(w==VK_RETURN){play(Sounds::OK);save();N.line=0;N.screen=N.mode==3?Menu::PROFILE:N.mode==2?Menu::CHOICE:N.mode==1?Menu::MODES:Menu::SOLO;}
    else if(w=='M')muteKey();else if(w==VK_ESCAPE)askQuit();break;}
}
// ---- onglet de reglages et questions
static void settings(bool on){if(on==V.ui.opened())return;V.ui.show(on);N.hover.act=Menu::NONE;keys.clear();keys2.clear();play(on?Sounds::OK:Sounds::BACK);if(!on)save();}
static void answer(bool yes,bool never=false){Interface&u=V.ui;if(u.kind==Menu::WAIT_)return;u.ask.to=0;if(u.kind==Menu::NOTE_){play(Sounds::BACK);return;}
  if(u.kind==Menu::OFFER){if(yes){play(Sounds::OK);U.load();u.confirm(tr(L"TÉLÉCHARGEMENT"),L"0%",Menu::WAIT_);}else{if(never){ignored=wide(U.version);WritePrivateProfileStringW(L"Pac-Man",L"maj_ignoree",ignored.c_str(),ini.c_str());}play(Sounds::BACK);}return;}
  if(u.kind==Menu::DONE_){play(yes?Sounds::OK:Sounds::BACK);if(!yes)finish(true);return;}
  if(!yes){play(Sounds::BACK);return;}if(inMenu){DestroyWindow(W);return;}play(Sounds::BACK);if(L.state!=Online::OFF)leaveOnline();else toMenu(true);}
static void learn(int v){int&l=V.ui.listen;if(v==VK_ESCAPE){l=-1;play(Sounds::BACK);return;}int&me=bound[l/4][l%4];for(auto&p:bound)for(int&k:p)if(&k!=&me&&k==v)k=me;me=v;l=-1;nameKeys();save();play(Sounds::OK);} // une touche deja prise est echangee
static void screenRate(){MONITORINFOEXW m{};m.cbSize=sizeof m;DEVMODEW d{};d.dmSize=sizeof d;if(GetMonitorInfoW(MonitorFromWindow(W,MONITOR_DEFAULTTONEAREST),&m)&&EnumDisplaySettingsW(m.szDevice,ENUM_CURRENT_SETTINGS,&d)&&d.dmDisplayFrequency>1)V.ui.hz=(int)d.dmDisplayFrequency;}
static void slideTo(int id,int x){Interface&u=V.ui;float v=u.slide(id,x);if(id==Interface::BRIGHT)u.set.bright=v;else if(id==Interface::BLUR){u.set.blur=v;u.set.smart=false;}else if(id==Interface::FPS)u.limitTo(v);else setVolume(v);}
static void panelClick(int id,int x){Interface&u=V.ui;Settings&o=u.set;
  if(id>=Interface::KEY0&&id<=Interface::KEY7){int k=id-Interface::KEY0;u.listen=u.listen==k?-1:k;play(Sounds::MOVE);return;}u.listen=-1;
  switch(id){case Interface::GEAR:settings(!u.opened());break;case Interface::FULL:play(Sounds::CHANGE);V.fullscreen();break;case Interface::MINI:SendMessageW(W,WM_SYSCOMMAND,SC_MINIMIZE,0);break;case Interface::CLOSE:settings(false);askQuit();break;
  case Interface::FPS:screenRate();case Interface::BRIGHT:case Interface::BLUR:case Interface::VOLUME:u.drag=id;SetCapture(W);slideTo(id,x);break;
  case Interface::SMART:o.smart=!o.smart;if(!o.smart)o.blur=u.blur;save();play(Sounds::CHANGE);break;case Interface::NEON0:case Interface::NEON1:case Interface::NEON2:if(!o.quick){o.neon=id-Interface::NEON0;save();play(Sounds::CHANGE);}break;
  case Interface::THEME:o.theme=(o.theme+1)%3;save();play(Sounds::CHANGE);break;case Interface::AUDIO:if(!o.quick){o.audio=(o.audio+1)%3;save();play(Sounds::CHANGE);}break;
  case Interface::LANG0:case Interface::LANG1:o.lang=(o.lang+(id==Interface::LANG1?1:Lang::COUNT))%(Lang::COUNT+1);speak();nameKeys();save();play(Sounds::CHANGE);break;
  case Interface::QUICK:o.quick=!o.quick;V.again();save();play(Sounds::CHANGE);break;case Interface::MOVES:if(!o.quick){o.moves=!o.moves;save();play(Sounds::CHANGE);}break;
  case Interface::SHY:if(!o.quick){o.shy=!o.shy;save();play(Sounds::CHANGE);}break;case Interface::SWAP:swapKeys();break;case Interface::YES:answer(true);break;case Interface::NO:answer(false);break;case Interface::NEVER:answer(false,true);break;case Interface::INSIDE:if(u.asking()&&u.kind==Menu::NOTE_)answer(false);break;
  case Interface::UPDATE:play(Sounds::OK);if(U.state==Update::FOUND){wanted=true;settings(false);}else U.check();break;}}
static void askKey(WPARAM w){Interface&u=V.ui;uint32_t d=key(w)|key2(w);if(w==VK_ESCAPE&&u.kind==Menu::DONE_)return;if(w==VK_ESCAPE||w=='N')answer(false);else if(w=='O'||w=='Y')answer(true);else if(w==VK_RETURN||w==VK_SPACE)answer(u.choice==Interface::YES,u.choice==Interface::NEVER);else if(u.kind==Menu::OFFER&&d&(NAMCO_INPUT_P1_UP|NAMCO_INPUT_P1_DOWN)){u.choice=u.choice==Interface::NEVER?Interface::YES:Interface::NEVER;play(Sounds::MOVE);}else if(d&(NAMCO_INPUT_P1_LEFT|NAMCO_INPUT_P1_RIGHT)||w==VK_TAB){u.choice=u.choice==Interface::YES?Interface::NO:Interface::YES;play(Sounds::MOVE);}}
static void panelKey(WPARAM w){Interface&u=V.ui;if(u.listen>=0){if(w!=VK_LWIN&&w!=VK_RWIN&&w!=VK_F11)learn((int)w);}else if(w==VK_ESCAPE||w==VK_RETURN)settings(false);else if(w==VK_F11)V.fullscreen();else if(w=='M')muteKey();}
static POINT spot(LPARAM l){int k,x,y;V.area(k,x,y);int mx=(short)LOWORD(l)-x,my=(short)HIWORD(l)-y;return mx<0||my<0?POINT{-1,-1}:POINT{mx/k,my/k};} // point de la borne sous la souris
static Menu::Zone under(LPARAM l){POINT p=spot(l);return N.at(p.x,p.y);}
static bool onLevel(LPARAM l){POINT p=spot(l);return leveled()&&!greeting()&&T.on(p.x,p.y);}
static bool onTime(LPARAM l){POINT p=spot(l);return leveled()&&!greeting()&&!T.open&&T.onTime(p.x,p.y);}
static void showFruits(bool on){if(on==T.open)return;T.open=on;keys.clear();keys2.clear();play(on?Sounds::OK:Sounds::BACK);}
static void mouse(LPARAM l,bool click){if(N.naming){if(click){rename(true);play(Sounds::OK);}return;}if(N.opening()){if(click)N.skip();return;}Menu::Zone z=under(l);bool moved=z.act!=N.hover.act||z.arg!=N.hover.arg;N.hover=z;
  if(z.act==Menu::JOIN){if(N.join!=z.arg){N.join=z.arg;if(!click)play(Sounds::MOVE);}}else if(moved&&!click&&z.act!=Menu::NONE)play(Sounds::MOVE);
  if(z.act==Menu::PLACE&&(moved||click))N.mode=z.arg;
  if(!click||z.act==Menu::NONE)return;
  if(z.act==Menu::KEY)menuKey(z.arg);
  else if(z.act==Menu::JOIN||z.act==Menu::PLACE)menuKey(VK_RETURN);
  else if(z.act==Menu::NAME)N.rename(),play(Sounds::OK);
  else if(z.act==Menu::RULE)setRule(z.arg/2,z.arg&1?1:-1);
  else if(z.act==Menu::LEVEL)pickLevel(z.arg);
  else if(z.act==Menu::COLOUR)setColor(z.arg&7,z.arg>>3);
  else if(z.act==Menu::GAME){N.typed.clear();N.pickId=(uint32_t)z.arg;play(L.join(N.pickId)?Sounds::OK:Sounds::ERR);}}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
  switch(m){
  case WM_MOUSEMOVE:{static LPARAM last=-1;if(l==last)return 0;last=l;int x=(short)LOWORD(l),y=(short)HIWORD(l);Interface&u=V.ui;if(V.drag()||V.busy())return 0;if(u.drag){slideTo(u.drag,x);return 0;}
    int b=u.at(x,y);if(b!=u.hot){u.hot=b;if((b==Interface::YES||b==Interface::NO||b==Interface::NEVER)&&u.choice!=b)u.choice=b;}T.hot=!b&&!u.asking()&&onLevel(l);T.lit=!b&&!u.asking()&&!T.hot&&onTime(l);if(inMenu&&!b&&!u.asking())mouse(l,false);else N.hover.act=Menu::NONE;TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,h,0};TrackMouseEvent(&t);return 0;}
  case WM_MOUSELEAVE:N.hover.act=Menu::NONE;V.ui.hot=0;T.hot=T.lit=false;return 0;
  // Double-clic sur la bande du haut : plein ecran, puis retour.
  case WM_NCLBUTTONDBLCLK:case WM_LBUTTONDBLCLK:{POINT q{(short)LOWORD(l),(short)HIWORD(l)};if(m==WM_NCLBUTTONDBLCLK)ScreenToClient(h,&q);if(!V.busy()&&!V.ui.opened()&&!V.ui.asking()&&!V.ui.at(q.x,q.y)&&V.top(q.y)){fullscreen();return 0;}if(m==WM_NCLBUTTONDBLCLK)return 0;}[[fallthrough]];
  case WM_LBUTTONDOWN:{struct Click{Click(){clicked=true;}~Click(){clicked=false;}}now;int x=(short)LOWORD(l),y=(short)HIWORD(l),b=V.ui.at(x,y);if(V.busy())return 0;if(b){panelClick(b,x);return 0;}if(V.ui.opened()){settings(false);return 0;}if(!V.grab(x,y)){if(inMenu)mouse(l,true);else if(T.open)showFruits(false);else if(onLevel(l))showFruits(true);else if(onTime(l)){T.flip();save();play(Sounds::CHANGE);}else passScene();}return 0;}
  case WM_LBUTTONUP:if(V.ui.drag){int d=V.ui.drag;V.ui.drag=0;ReleaseCapture();save();if(d==Interface::VOLUME)play(Sounds::CHANGE);}V.drop();return 0;
  case WM_CAPTURECHANGED:V.ui.drag=0;V.drop();return 0;
  case WM_NCHITTEST:return V.hit((short)LOWORD(l),(short)HIWORD(l));
  case WM_NCMOUSEMOVE:V.ui.hot=0;N.hover.act=Menu::NONE;break;
  case WM_SYSCOMMAND:if((w&0xFFF0)==SC_MINIMIZE){if(V.busy())return 0;if(playing()&&L.state==Online::OFF)paused=true;keys.clear();keys2.clear();if(V.minimize())return 0;}else if((w&0xFFF0)==SC_RESTORE&&V.restore())return 0;break;
  case WM_SETTINGCHANGE:case 0x0320:autoLight=windowsLight();FX.accent=windowsAccent();return m==0x0320?DefWindowProcW(h,m,w,l):0;
  case WM_ACTIVATE:V.button();V.again();break;
  case WM_SIZE:if(w!=SIZE_MINIMIZED)V.sized();return 0;
  case WM_SETCURSOR:if(LOWORD(l)==HTCLIENT){int b=V.ui.hot;SetCursor(LoadCursor(0,V.cursor((b&&b!=Interface::INSIDE)||(inMenu?N.hover.act!=Menu::NONE:T.hot||T.lit))));return TRUE;}break;
  case WM_CHAR:if(inMenu&&N.naming&&!V.ui.opened()&&!V.ui.asking()){wchar_t c=(wchar_t)w;CharUpperBuffW(&c,1);wchar_t fo[8]={};FoldStringW(MAP_COMPOSITE,&c,1,fo,7);c=Menu::letter(fo[0]);if(c&&w>=32&&N.draft.size()<Menu::LONGEST){N.draft+=c;play(Sounds::MOVE);}return 0;}
   if(inMenu&&!V.ui.opened()&&!V.ui.asking()&&N.screen==Menu::LINK&&L.me&&L.state<Online::LINKING&&((w>='0'&&w<='9')||w=='.'||w==','||w==';')&&N.typed.size()<15){N.typed+=w==','||w==';'?'.':(char)w;L.note.clear();play(Sounds::MOVE);}return 0;
  case WM_KEYDOWN:{bool first=!(l&(1<<30));if(V.busy())return 0;if(V.ui.asking()){if(first)askKey(w);return 0;}if(V.ui.opened()){if(first)panelKey(w);return 0;}
    uint32_t k=key(w);if(!inMenu){uint32_t a=way(0,w),b=way(1,w);if(T.open&&(w==VK_ESCAPE||w==VK_RETURN||w==VK_SPACE||((a|b)&&browsing()))){if(first)showFruits(false);if(!(a|b))return 0;}if(a|b){if(a)keys.down(a);if(b)keys2.down(b);return 0;}}
    if(inMenu){bool again=l&(1<<30);if(again&&!(w==VK_BACK||(N.screen==Menu::PROFILE&&w!=VK_RETURN&&w!=VK_ESCAPE&&w!=VK_TAB&&w!='D')||((N.screen==Menu::COLOR||N.screen==Menu::END)&&(k|way(0,w)|way(1,w)))))return 0;if(N.screen==Menu::LINK&&w=='V'&&GetKeyState(VK_CONTROL)>=0)return 0;menuKey(w);return 0;}
    if(l&(1<<30))return 0;
    if((w==VK_SPACE||w=='P')&&L.state==Online::OFF){paused=!paused;}else if(SHOW.on&&w==VK_RETURN)askQuit();else if(w==VK_RETURN)passScene();else if(w=='M')muteKey();else if(w==VK_F11)fullscreen();else if(w==VK_ESCAPE)askQuit();return 0;}
  // F10, a deux. Windows garde sinon cette touche pour les menus.
  case WM_SYSKEYDOWN:if(w==VK_F10){if(!(l&(1<<30))&&!inMenu&&L.state==Online::PLAY&&L.s&&!L.me){L.s->pord();play(Sounds::CHANGE);}else if(!(l&(1<<30))&&!inMenu&&L.state==Online::OFF&&together&&!halted()){called=6;play(Sounds::CHANGE);}return 0;}break;
  case WM_SYSKEYUP:if(w==VK_F10)return 0;break;
  case WM_MOUSEWHEEL:if(inMenu&&N.screen==Menu::PROFILE&&!N.stats&&!V.ui.opened()&&!V.ui.asking())if(const int go=N.ring.turn(GET_WHEEL_DELTA_WPARAM(w),3))pickLevel(N.ring.step(N.level,go,clock_),true);return 0;
  case WM_KEYUP:keys.up(way(0,w));keys2.up(way(1,w));return 0;
  case WM_KILLFOCUS:keys.clear();keys2.clear();return 0;
  case WM_ENTERSIZEMOVE:SetTimer(h,1,15,0);return 0;
  case WM_EXITSIZEMOVE:KillTimer(h,1);screenRate();return 0;case WM_DISPLAYCHANGE:V.lost();screenRate();break;
  case WM_TIMER:step();return 0;
  case WM_ERASEBKGND:return 1;
  case WM_PAINT:{PAINTSTRUCT p;BeginPaint(h,&p);EndPaint(h,&p);if(V.ready())V.lost(),draw();return 0;}
  case WM_DESTROY:keepHigh();if((counting||solo)&&!inMenu)save();V.close();L.close();quit=true;PostQuitMessage(0);return 0;}
  return DefWindowProcW(h,m,w,l);}
static bool readFile(const std::wstring&n,Bytes&b){HANDLE f=CreateFileW(n.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return false;DWORD s=GetFileSize(f,0),g=0;bool ok=s!=INVALID_FILE_SIZE&&s<(16u<<20);if(ok){b.resize(s);ok=!s||(ReadFile(f,b.data(),s,&g,0)&&g==s);}CloseHandle(f);return ok;}
// Le detail d'un mauvais zip : une phrase, puis une ligne par fichier « nom : probleme ».
static std::wstring zipError(const std::string&u){int n=MultiByteToWideChar(CP_UTF8,0,u.c_str(),(int)u.size(),0,0);std::wstring w(n,0),o;MultiByteToWideChar(CP_UTF8,0,u.c_str(),(int)u.size(),&w[0],n);
  for(size_t a=0;a<=w.size();){size_t e=min(w.find(L'\n',a),w.size());std::wstring l=w.substr(a,e-a);size_t c=l.find(L" : ");if(a&&c!=l.npos)l=l.substr(0,c)+tr(l.substr(c));else l=tr(l);o+=(a?L"\n":L"")+l;a=e+1;}return o;}
static int stop(const std::wstring&w){MessageBoxW(0,w.c_str(),L"ReBorneArcade",MB_ICONINFORMATION);return 1;}
// ---- mesure : le jeu joue tout seul, avec un fond fixe, un fond qui bouge derriere, puis en plein ecran
static HWND stirring=0;static std::wstring report;static std::string found;static HBRUSH ink[2];
static LRESULT CALLBACK stirProc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_TIMER){static int n=0;n+=9;RECT r;GetClientRect(h,&r);HDC d=GetDC(h);int x=n%(r.right+200)-200;RECT a={x-9,0,x,r.bottom},b={x+191,0,x+200,r.bottom};FillRect(d,&a,ink[0]);FillRect(d,&b,ink[1]);ReleaseDC(h,d);return 0;}if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;return DefWindowProcW(h,m,w,l);}
static void stir(bool on){if(!on){if(stirring)DestroyWindow(stirring);stirring=0;return;}ink[0]=CreateSolidBrush(0x503020);ink[1]=CreateSolidBrush(0x40A0F0);WNDCLASSW c{};c.lpfnWndProc=stirProc;c.hInstance=GetModuleHandleW(0);c.lpszClassName=L"ReBorneFond";c.hbrBackground=ink[0];RegisterClassW(&c);RECT r;GetWindowRect(W,&r);
  stirring=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"ReBorneFond",L"",WS_POPUP,r.left-20,r.top-20,r.right-r.left+40,r.bottom-r.top+40,0,0,c.hInstance,0);SetWindowPos(stirring,W,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);SetTimer(stirring,1,15,0);}
static void measure(){static int stage=-1;static double until=0,settle=0;static bool rec=false;static const char*const names[]={"menu","jeu, fond fixe","jeu, fond qui bouge","jeu, reglages ouverts","plein ecran"};double t=Perf::now();P_.frame();
  if(stage<0){found=Perf::machine(W,V.s);P_.open();N.born=1e3;V.ui.ask.to=0;stage=0;settle=t+3500;until=0;return;}
  if(!inMenu){static unsigned z=1;static double turn=0;G.ram(0x4E14)=3;if(t>turn){turn=t+180;z=z*1103515245+12345;keys.clear();keys.down(1u<<(z>>16&3));}}
  if(!rec){if(t<settle)return;P_.begin();rec=true;until=t+7000;return;}if(t<until)return;
  found+=P_.end(names[stage]);rec=false;stage++;settle=t+2500;
  if(stage==1)play(1);if(stage==2)stir(true);if(stage==3){stir(false);V.ui.show(true);}if(stage==4){V.ui.show(false);V.fullscreen();}
  if(stage==5){if(V.check)found+="verification : "+std::to_string(V.checked)+" images, "+std::to_string(V.wrong)+" differentes\r\n";HANDLE f=CreateFileW(report.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);DWORD n;if(f!=INVALID_HANDLE_VALUE){WriteFile(f,found.data(),(DWORD)found.size(),&n,0);CloseHandle(f);}DestroyWindow(W);}}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,PWSTR args,int){
  wchar_t p[32768];GetModuleFileNameW(0,p,32768);std::wstring dir=p;dir.resize(dir.find_last_of(L'\\')+1);
  V.ui.set.lang=min(max((int)GetPrivateProfileIntW(L"Pac-Man",L"langue",0,(dir+L"ReBorneArcade.ini").c_str()),0),(int)Lang::COUNT);speak(); // avant les messages d'erreur
  Bytes z,r[10];if(!readFile(dir+L"pacman.zip",z))return stop(tr(L"Pose ton fichier pacman.zip dans le même dossier que ce programme, puis relance-le.\n\nLe jeu ne contient pas la ROM : il la lit dans ton fichier."));
  std::string e=load_zip(z,r,CHECK);if(!e.empty())return stop(zipError(e));
  M=(namco_t*)_aligned_malloc(sizeof(namco_t),64);namco_desc_t d{};d.audio.callback.func=audio;d.audio.num_samples=NS;d.audio.sample_rate=44100;d.audio.volume=1;
  auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&c=d.roms.common;c.cpu_0000_0FFF=R(0);c.cpu_1000_1FFF=R(1);c.cpu_2000_2FFF=R(2);c.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);c.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);c.sound_0000_00FF=R(8);c.sound_0100_01FF=R(9);
  namco_init(M,&d);
  SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
  WSADATA wsa;WSAStartup(MAKEWORD(2,2),&wsa);
  if(!G.boot(M))return stop(tr(L"La borne n'a pas démarré avec ce fichier pacman.zip."));
  ini=dir+L"ReBorneArcade.ini";demos=dir+L"demos\\";CopyFileW((dir+L"PacMan.ini").c_str(),ini.c_str(),TRUE);if(wcsstr(args,L"--mesure")){measuring=true;demos.clear();report=dir+L"mesure.txt";wchar_t t[MAX_PATH];GetTempPathW(MAX_PATH,t);std::wstring q=std::wstring(t)+L"ReBorneMesure.ini";CopyFileW(ini.c_str(),q.c_str(),FALSE);ini=q;if(wcsstr(args,L"rapide"))put(L"performance",1);if(wcsstr(args,L"verif"))V.check=true;if(wcsstr(args,L"clair"))put(L"theme",1);if(const wchar_t*l=wcsstr(args,L"limite="))put(L"images",_wtoi(l+7));if(wcsstr(args,L"fort"))put(L"neon",2);}/* reglages d avant le changement de nom */loadSettings();N.name=tr(L"JOUEUR");autoLight=windowsLight();FX.accent=windowsAccent();
  wchar_t un[257];DWORD ul=257;if(GetUserNameW(un,&ul)){wchar_t fo[1024];int n=FoldStringW(MAP_COMPOSITE,un,-1,fo,1024);if(n>0){CharUpperW(fo);windowsName=fo;}}
  {wchar_t ps[64]={};GetPrivateProfileStringW(L"Pac-Man",L"pseudo",L"",ps,64,ini.c_str());playName(ps[0]?ps:windowsName);}
  auto plain=[](const std::wstring&v){std::string o;for(wchar_t c:v)if(c<128)o+=(char)c;return Online::clean(o,26);};wchar_t cn[256];DWORD cl=256;if(GetComputerNameW(cn,&cl))L.machine=plain(cn).substr(0,15);
  {wchar_t v[32]={};GetPrivateProfileStringW(L"Pac-Man",L"maj_ignoree",L"",v,32,ini.c_str());ignored=v;U.exe=p;}
#ifdef TEST
  {wchar_t v[128]={};GetPrivateProfileStringW(L"Pac-Man",L"maj_test",L"",v,128,ini.c_str());std::string t;for(wchar_t*q=v;*q;q++)t+=(char)*q;U.api=t+"/latest";U.home=t+"/";if(!t.empty())U.check();}
#else
  if(!measuring)U.check();
#endif
  SetProcessDPIAware();WNDCLASSEXW wc{};wc.cbSize=sizeof wc;wc.lpfnWndProc=proc;wc.style=CS_DBLCLKS;wc.hInstance=hi;wc.lpszClassName=L"PacManBorne";wc.hCursor=LoadCursor(0,IDC_ARROW);wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1));wc.hIconSm=(HICON)LoadImageW(hi,MAKEINTRESOURCEW(1),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0);RegisterClassExW(&wc);
  W=V.create(hi,L"PacManBorne",L"ReBorneArcade");screenRate();
  audioInit();S.make(r[8].data());Bruits(G).fill(S,r[8].data());for(int i=0;i<Sounds::COUNT;i++){Bytes b;std::vector<int16_t>v;if(readFile(dir+L"sons\\"+Sounds::file(i)+L".wav",b)&&Sounds::wav(b,v)){S.pcm[i]=v;if(i==Sounds::MOVE)S.other.clear();}}
  {WAVEFORMATEX f{WAVE_FORMAT_PCM,2,44100,176400,4,16,0};if(waveOutOpen(&so,WAVE_MAPPER,&f,0,0,0))so=0;}draw();ShowWindow(W,SW_SHOW);V.lost(); /* ce qui est dessine avant que la fenetre soit visible est perdu */
  MSG m;while(!quit){while(PeekMessageW(&m,0,0,0,PM_REMOVE)){if(m.message==WM_QUIT)quit=true;TranslateMessage(&m);DispatchMessageW(&m);}if(quit)break;{Perf::Span q(P_,Perf::GAME);step();}if(quit)break;if(measuring){measure();if(quit)break;}Perf::Span q(P_,Perf::WAIT);if(IsIconic(W)||FAILED(DwmFlush()))Sleep(8);}
  if(so){waveOutReset(so);waveOutClose(so);}if(wo){waveOutReset(wo);waveOutClose(wo);}return 0;}

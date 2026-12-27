// Verifie le mode Facile, le lancement et le retour au menu avec le pacman.zip pose sur le PC (lu sur place, rien n'est copie).
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, s) _aligned_malloc(s, a)
#endif
extern "C"{
#include "../chips/chips_common.h"
#include "../chips/z80.h"
#include "../chips/clk.h"
#include "../chips/mem.h"
#define NAMCO_PACMAN
#include "../chips/namco.h"
}
#include "../roms.h"
#include "../game.h"
static Game G;static long loud=0,samples=0;static void cb(const float*s,int n,void*){if(G.silent)return;samples+=n;for(int i=0;i<n;i++)if(s[i]>.01f||s[i]<-.01f)loud++;}
static namco_t*M;
static void drive(){static int t=0;if(t++%100==0){static const uint32_t k[]={NAMCO_INPUT_P1_UP,NAMCO_INPUT_P1_LEFT,NAMCO_INPUT_P1_DOWN,NAMCO_INPUT_P1_RIGHT};namco_input_clear(M,~0u);namco_input_set(M,k[rand()&3]);}}
static bool frames(int n){for(int i=0;i<n;i++){drive();namco_exec(M,16500);}return true;}
static bool waitPlay(){for(int i=0;i<1200;i++){if(G.ram(0x4E00)==3&&G.ram(0x4E04)==3)return true;frames(1);}return false;}
static void score(int v){uint8_t*p=&G.ram(0x4E80);p[0]=(v%10)|(v/10%10)<<4;p[1]=(v/100%10)|(v/1000%10)<<4;p[2]=(v/10000%10)|(v/100000%10)<<4;}
static int scoreNow(){uint8_t*p=&G.ram(0x4E80);int v=0;for(int i=2;i>=0;i--)v=v*100+(p[i]>>4)*10+(p[i]&15);return v;}
static void lifeAt(int from){waitPlay();score(from);G.ram(0x4E14)=5;G.ram(0x4E15)=4;int i=0;for(;i<30000&&scoreNow()==from;i++){drive();namco_exec(M,2000);}int now=scoreNow();namco_exec(M,300);printf("  %d -> %d : vies 5 -> %d (affichees %d)\n",from,now,G.ram(0x4E14),G.ram(0x4E15));}
static void round(bool easy){printf("== %s\n",easy?"Facile":"Normale");samples=loud=0;
 int st=G.start(1,easy);printf(" lancement %d, echantillons entendus pendant l'avance rapide %ld\n",st,samples);
 int wp=waitPlay();printf(" en jeu %d, musique %ld/%ld, vies %d, record 4E71=%02x\n",wp,loud,samples,G.ram(0x4E14),G.ram(0x4E71));
 printf(" motif fantomes 4D56:");for(int i=0;i<4;i++)printf(" %02x",G.ram(0x4D56+i));printf("  super-pastille %d\n",G.ram(0x4DBD)|G.ram(0x4DBE)<<8);
 int d=0,x=G.ram(0x4D01),y=G.ram(0x4D00);for(int i=0;i<1000;i++){namco_exec(M,2000);int a=G.ram(0x4D01),b=G.ram(0x4D00);d+=abs((int8_t)(a-x))+abs((int8_t)(b-y));x=a;y=b;}printf(" pas de Blinky en 2 s : %d (etat %d)\n",d,G.ram(0x4E04));}
int main(int c,char**v){FILE*f=fopen(v[1],"rb");if(!f)return puts("zip absent"),1;Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);Bytes r[10];std::string e=load_zip(z,r,true);if(!e.empty())return puts(e.c_str()),1;
 M=(namco_t*)aligned_alloc(64,(sizeof(namco_t)+63)&~63);namco_desc_t d{};d.audio.callback.func=cb;d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);printf("demarrage %d\n",G.boot(M));
 int bad=0;for(int i=0x0F40;i<0x0FA0;i++)bad+=G.rom[i]!=0;static const uint8_t a1[]={0x3a,0x71,0x4e,0x3d,0xbc,0xdc,0x33,0x2b},a2[]={0x78,0xa7,0x28,0x0e,0xfe,0x06,0x30,0x0a};printf("zone libre occupee %d, code vie %d, code affichage %d, fruit %02x\n",bad,!memcmp(G.rom+0x2A7E,a1,8),!memcmp(G.rom+0x2B4F,a2,8),G.rom[0x0EF9]);
 round(false);lifeAt(4990);lifeAt(9990);lifeAt(14990);int ab=G.abort();printf("abandon %d, record garde %02x%02x%02x\n",ab,G.ram(0x4E8A),G.ram(0x4E89),G.ram(0x4E88));
 for(int g=0;g<2;g++){round(g==1);
  // fruit : on fait croire que 69 pastilles sont mangees
  G.ram(0x4E0E)=69;int on=0;for(int i=0;i<4000;i++){frames(1);if(G.ram(0x4DD4))on++;if(on&&!G.ram(0x4DD4))break;}printf(" fruit visible %.1f s\n",on*.0165);
  G.abort();}
 round(true);for(int s:{4990,9990,12340,14990,19990,94990,99990,104990})lifeAt(s);
 waitPlay();G.ram(0x4E15)=8;G.ram(0x4E14)=9;lifeAt(4990);G.ram(0x4E15)=8;score(9990);{int q=scoreNow();for(int i=0;i<30000&&scoreNow()==q;i++){drive();namco_exec(M,2000);}namco_exec(M,20000);}int ic=0;for(int a=0x4000;a<0x4040;a++)ic+=G.vram(a)==0x20;printf(" icones de vie a l'ecran %d (reserve %d)\n",ic,G.ram(0x4E15));
 // fin de partie : plus de vies, on laisse les fantomes gagner
 for(int n=0;n<2;n++){G.ram(0x4E14)=1;G.ram(0x4E15)=0;int i=0;for(;i<9000&&!G.over();i++)frames(1);printf("fin de partie : retour au menu %d apres %.0f s\n",G.over(),i*.0165);if(!n)round(false);}
 int tw=G.start(2,true);printf("record %02x%02x%02x, deux joueurs %d",G.ram(0x4E8A),G.ram(0x4E89),G.ram(0x4E88),tw);printf(" (4E70=%d)\n",G.ram(0x4E70));
 for(double s:{.75,1.25}){G.setSpeed(s);s=G.rate();samples=0;for(int i=0;i<100;i++)namco_exec(M,(uint32_t)(10000*s));printf("vitesse %.2f : %ld echantillons par seconde reelle\n",s,samples);}
 uint8_t*q=M->rom_gfx;for(int t:{0x41,0x5A,0x5B,0x30}){int n=0;for(int i=0;i<16;i++)n+=__builtin_popcount(q[t*16+i]);printf("tuile %02x : %d points\n",t,n);}
}

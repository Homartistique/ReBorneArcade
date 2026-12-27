// Verifie le son 3D et l'acoustique par des mesures. Cartes d'essai ecrites a la main : couloir, grande salle, plein air, matieres.
#include <chrono>
#include <cstdio>
#include "../espace.h"
struct M{double l,r,hi,peak;};
static Espace E;
static M run(int mode,int voice,float x,float y){E=Espace();E.mode=mode;E.place(voice,x,y);M m{};float p=0;int c=0;for(int i=0;i<44100;i++){float in[3]={},o[2];in[voice]=(i/45)%2?.3f:-.3f;E.mix(in,o);m.peak=std::max(m.peak,(double)std::max(std::fabs(o[0]),std::fabs(o[1])));if(i<8000)continue;m.l+=o[0]*o[0];m.r+=o[1]*o[1];m.hi+=(o[0]-p)*(o[0]-p);p=o[0];c++;}m.l=std::sqrt(m.l/c);m.r=std::sqrt(m.r/c);m.hi=std::sqrt(m.hi/c)/m.l;return m;}
static void fill(Terrain&t,int m){for(auto&r:t.cell)for(auto&c:r)c=m;}
static void hole(Terrain&t,int x,int y,int w,int h){for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)t.cell[j][i]=0;}
static void room(const char*n,const Terrain&t,float sx,float sy,float ox,float oy){Acoustics a;auto T=std::chrono::steady_clock::now();for(int i=0;i<50;i++)a.trace(t,sx,sy,ox,oy);double us=std::chrono::duration<double>(std::chrono::steady_clock::now()-T).count()/50*1e6;
 E=Espace();E.mode=2;E.room(0,a);float in[3]={},o[2];for(int i=0;i<44100;i++)E.mix(in,o); // reglages poses
 double e[8]={},L=0,R=0,pk=0;for(int i=0;i<88200;i++){in[2]=i<2205?((i/45)%2?.3f:-.3f):0;E.mix(in,o);pk=std::max(pk,(double)std::fabs(o[0]));if(i>2300){int b=i/6615;if(b<8)e[b]+=o[0]*o[0]+o[1]*o[1];L+=o[0]*o[0];R+=o[1]*o[1];}}
 int d=1<<20;for(auto&q:a.tap)if(q.delay)d=std::min(d,q.delay);printf("%-22s 1er rebond %3d ms, duree %.2f s, fuite %.2f, etouffe %.2f, G/D %.2f, crete %.2f, niveau tous les 150 ms :",n,d*10/441,a.last,a.open,a.muffle,std::sqrt(L/std::max(1e-12,R)),pk);for(double x:e)printf(" %.0f",10*std::log10(x/6615+1e-12));printf(" dB (%.0f us)\n",us);}
int main(){struct{const char*n;int m,v;float x,y;}T[]={{"normal",0,2,0,0},{"centre",1,2,0,0},{"gauche",1,2,-1,0},{"droite",1,2,1,0},{"devant",1,2,0,1},{"derriere",1,2,0,-1}};
 for(auto&t:T){M m=run(t.m,t.v,t.x,t.y);printf("%-16s G %.3f D %.3f, aigus %.2f, crete %.2f\n",t.n,m.l,m.r,m.hi,m.peak);}
 for(int m=1;m<Terrain::KINDS;m++){Terrain t;fill(t,m);hole(t,1,10,26,1);static const char*const N[]={"","couloir pierre","couloir metal","couloir bois","couloir mousse"};room(N[m],t,14,10.5f,14,10.5f);}
 Terrain t;fill(t,1);hole(t,1,10,26,1);room("couloir, au bout G",t,2.5f,10.5f,2.5f,10.5f);fill(t,1);hole(t,2,4,24,28);room("grande salle",t,14,18,14,18);fill(t,1);hole(t,13,17,2,2);room("cachette",t,14,18,14,18);fill(t,0);room("plein air",t,14,18,14,18);
 fill(t,1);hole(t,1,10,26,1);hole(t,26,10,1,10);hole(t,1,19,26,1);room("source derriere un mur",t,3.5f,19.5f,3.5f,10.5f);
 // stabilite : terrain qui change sans arret, bruit fort
 E=Espace();E.mode=2;double pk=0,jump=0;float was=0;for(int i=0;i<44100*8;i++){if(i%256==0){fill(t,1+(i/256)%4);hole(t,1+(i/256)%9,5,18,1+(i/2560)%25);Acoustics a;a.trace(t,12,5.5f,12,5.5f);E.room(0,a);E.room(1,a);}float s=.25f*std::sin(i*.03f),in[3]={s,s,s},o[2];E.mix(in,o);pk=std::max(pk,(double)std::fabs(o[0]));jump=std::max(jump,(double)std::fabs(o[0]-was));was=o[0];}printf("terrain changeant : crete %.2f, plus grand saut %.3f, fini %d\n",pk,jump,std::isfinite(was));}

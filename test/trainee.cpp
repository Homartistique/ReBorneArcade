// La trainee reste derriere le personnage : lignes droites, virages et demi-tours, a trois vitesses.
#include <cstdio>
#include <cstring>
#include "../trail.h"
int main(){static uint8_t a[300*300];int bad=0,seen=0;static const int D[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
 for(int hz:{60,144,180})for(int first=0;first<4;first++)for(int then=0;then<4;then++){Trail t;double x=150,y=150;int dir=first;for(int f=0;f<hz*2;f++){if(f==hz)dir=then;double v=60./hz;x+=D[dir][0]*v;y+=D[dir][1]*v;int X=(int)x,Y=(int)y;t.follow(true,X,Y,0xFFFF00,.5f,1.f/hz);
   memset(a,0,sizeof a);t.paint(a,0,0,300,300);const Trail::Spot&h=t.spot[t.n-1];
   for(int j=0;j<300;j++)for(int i=0;i<300;i++)if(a[j*300+i]){seen++;int ahead=(i-h.x)*D[dir][0]+(j-h.y)*D[dir][1],side=std::abs((i-h.x)*D[dir][1]+(j-h.y)*D[dir][0]);if(ahead>0&&side<Trail::HALF&&f!=hz&&!(f>hz&&f<hz+3)){bad++;if(bad<4)printf("%d Hz, %d puis %d, image %d : point %d devant\n",hz,first,then,f-hz,ahead);}}}
  int back=0;for(int k=1;k<60;k++){int i=(int)x-D[dir][0]*k,j=(int)y-D[dir][1]*k;if(a[j*300+i])back=k;}if(back<25){bad++;printf("bande trop courte : %d\n",back);}}
 printf("%d points, %d devant ou manquants\n",seen,bad);return bad!=0||!seen;}

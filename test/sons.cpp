// Fabrique les sons du menu et relit des fichiers WAV de plusieurs formats.
#include <cstdio>
#include <cmath>
#include "../roms.h"
#include "../sons.h"
int main(int c,char**v){FILE*f=fopen(v[1],"rb");Bytes z(200000),r[10];z.resize(fread(z.data(),1,z.size(),f));fclose(f);load_zip(z,r,false);Sounds S;S.make(r[8].data());
 for(int i=0;i<Sounds::COUNT;i++){double e=0;int p=0;for(int x:S.pcm[i]){e+=x*x;if(abs(x)>p)p=abs(x);}printf("%-9ls %4zu ms, crete %d, moyenne %d\n",Sounds::file(i),S.pcm[i].size()*10/882,p,(int)sqrt(e/S.pcm[i].size()));}
 for(int i=2;i<c;i++){f=fopen(v[i],"rb");Bytes b(9000000);b.resize(fread(b.data(),1,b.size(),f));fclose(f);std::vector<int16_t>o;bool ok=Sounds::wav(b,o);int p=0;for(int x:o)if(abs(x)>p)p=abs(x);printf("%s : %d, %zu ms, crete %d\n",v[i],ok,o.size()*10/882,p);
  uint32_t s=1;for(int k=0;k<3000&&b.size()>60;k++){Bytes d(b.begin(),b.begin()+60+k%200);for(int j=0;j<4;j++){s=s*1103515245+12345;d[(s>>8)%60]=s>>16;}Sounds::wav(d,o);}}}

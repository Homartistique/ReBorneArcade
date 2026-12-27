// Lecture de pacman.zip (ou des fichiers seuls). Aucune ROM n'est incluse dans le programme.
#pragma once
#include <vector>
#include <string>
#include <cstring>
#include <cstdint>
typedef std::vector<uint8_t> Bytes;
struct RomDef{const char*name;uint32_t size,crc;};
static const RomDef ROMS[10]={{"pacman.6e",4096,0xc1e6ab10},{"pacman.6f",4096,0x1a6fb2d4},{"pacman.6h",4096,0xbcdd1beb},{"pacman.6j",4096,0x817d94e3},
 {"pacman.5e",4096,0x0c944964},{"pacman.5f",4096,0x958fedf9},{"82s123.7f",32,0x2fc650bd},{"82s126.4a",256,0x3eb3a8e4},{"82s126.1m",256,0xa9cc86bf},{"82s126.3m",256,0x77245b66}};
static uint32_t crc32(const Bytes&b){uint32_t c=~0u;for(uint8_t x:b){c^=x;for(int i=0;i<8;i++)c=c>>1^(0xEDB88320u&-(c&1));}return ~c;}
struct Inflate{ // RFC 1951
  const uint8_t*p,*e;uint32_t bits=0;int n=0;bool bad=false;Bytes out;size_t lim;
  int bit(){if(!n){if(p>=e){bad=true;return 0;}bits=*p++;n=8;}int r=bits&1;bits>>=1;n--;return r;}
  int get(int k){int v=0;for(int i=0;i<k;i++)v|=bit()<<i;return v;}
  struct H{short c[16]={},s[288]={};void make(const uint8_t*l,int m){memset(c,0,sizeof c);for(int i=0;i<m;i++)c[l[i]]++;c[0]=0;short o[16];o[1]=0;for(int i=1;i<15;i++)o[i+1]=o[i]+c[i];for(int i=0;i<m;i++)if(l[i])s[o[l[i]]++]=i;}};
  int sym(H&h){int code=0,first=0,ix=0;for(int i=1;i<16;i++){code|=bit();int k=h.c[i];if(code-k<first)return h.s[ix+code-first];ix+=k;first=(first+k)<<1;code<<=1;if(bad)return -1;}bad=true;return -1;}
  bool run(const uint8_t*s,size_t len,size_t size){p=s;e=s+len;lim=size;int fin;
    static const short LB[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258},LX[]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0},DB[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577},DX[]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    do{fin=bit();int t=get(2);if(t==0){n=0;if(e-p<4)return false;int l=p[0]|p[1]<<8;p+=4;if(e-p<l||out.size()+l>lim)return false;out.insert(out.end(),p,p+l);p+=l;continue;}
      if(t==3)return false;H L,D;uint8_t b[320]={};
      if(t==1){int i=0;for(;i<144;i++)b[i]=8;for(;i<256;i++)b[i]=9;for(;i<280;i++)b[i]=7;for(;i<288;i++)b[i]=8;L.make(b,288);memset(b,5,30);D.make(b,30);}
      else{int nl=get(5)+257,nd=get(5)+1,nc=get(4)+4;if(nl>286||nd>30)return false;static const uint8_t O[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};uint8_t c[19]={};for(int i=0;i<nc;i++)c[O[i]]=get(3);H K;K.make(c,19);
        for(int i=0;i<nl+nd;){int s=sym(K);if(bad)return false;if(s<16){b[i++]=s;continue;}int v=0,r;if(s==16){if(!i)return false;v=b[i-1];r=3+get(2);}else r=s==17?3+get(3):11+get(7);if(i+r>nl+nd)return false;while(r--)b[i++]=v;}
        L.make(b,nl);D.make(b+nl,nd);}
      for(;;){int s=sym(L);if(bad)return false;if(s<256){if(out.size()>=lim)return false;out.push_back(s);continue;}if(s==256)break;s-=257;if(s>28)return false;int l=LB[s]+get(LX[s]),d=sym(D);if(bad||d>29)return false;int o=DB[d]+get(DX[d]);if(bad||(size_t)o>out.size()||out.size()+l>lim)return false;while(l--)out.push_back(out[out.size()-o]);}
    }while(!fin);return !bad&&out.size()==lim;}
};
static uint32_t rd(const Bytes&z,size_t o,int n){uint32_t v=0;for(int i=0;i<n;i++)v|=(uint32_t)z[o+i]<<(8*i);return v;}
static bool lower_eq(std::string a,const char*b){size_t s=a.find_last_of("/\\");if(s!=a.npos)a=a.substr(s+1);for(char&c:a)if(c>='A'&&c<='Z')c+=32;return a==b;}
// renvoie "" si tout est bon, sinon le detail du probleme
static std::string load_zip(const Bytes&z,Bytes rom[10],bool check=true){
  if(z.size()<22)return "Le fichier zip est vide ou abîmé.";size_t e=z.size()-22;while(rd(z,e,4)!=0x06054b50){if(!e||z.size()-e>65557)return "Ce fichier n'est pas un zip valide.";e--;}
  int cnt=rd(z,e+10,2);size_t o=rd(z,e+16,4);std::string err;
  for(int i=0;i<cnt;i++){if(o+46>z.size()||rd(z,o,4)!=0x02014b50)return "Le zip est abîmé.";
    int m=rd(z,o+10,2);uint32_t cs=rd(z,o+20,4),us=rd(z,o+24,4);int nl=rd(z,o+28,2),xl=rd(z,o+30,2),cl=rd(z,o+32,2);size_t h=rd(z,o+42,4);if(o+46+nl>z.size())return "Le zip est abîmé.";std::string nm((const char*)&z[o+46],nl);o+=46+nl+xl+cl;
    for(int k=0;k<10;k++)if(lower_eq(nm,ROMS[k].name)&&us==ROMS[k].size){if(h+30>z.size())return "Le zip est abîmé.";size_t d=h+30+rd(z,h+26,2)+rd(z,h+28,2);if(d>z.size()||cs>z.size()-d)return "Le zip est abîmé.";
      if(m==0&&cs==us)rom[k].assign(z.begin()+d,z.begin()+d+us);else if(m==8){Inflate f;if(f.run(z.data()+d,cs,us))rom[k]=f.out;}}}
  for(int k=0;k<10;k++){if(rom[k].size()!=ROMS[k].size)err+=std::string("\n- ")+ROMS[k].name+" : absent ou illisible";else if(check&&crc32(rom[k])!=ROMS[k].crc)err+=std::string("\n- ")+ROMS[k].name+" : autre version";}
  return err.empty()?"":"Ces fichiers ne correspondent pas au Pac-Man Midway d'origine :"+err;}

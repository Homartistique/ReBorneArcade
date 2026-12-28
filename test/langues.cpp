// Controle des traductions : chaque ecran du menu dans chaque langue, lettres absentes, lignes trop longues, reglages qui debordent.
// Compile pour Windows (MinGW) : langues.exe pacman.zip sortie  ->  sortie-fr.ppm, sortie-en.ppm...
#define _CRT_RAND_S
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
#define CHECK_TEXT
#include "../roms.h"
#include "../menu.h"
#include "../status.h"
#include "../panel.h"
#undef min
#undef max
static Bytes r[10];static Game G;static Online L(&G);static int bad=0;
static std::string u8(const std::wstring&w){std::string o;for(wchar_t c:w){if(c<128)o+=(char)c;else if(c<0x800){o+=(char)(0xC0|c>>6);o+=(char)(0x80|(c&63));}else{o+=(char)(0xE0|c>>12);o+=(char)(0x80|(c>>6&63));o+=(char)(0x80|(c&63));}}return o;}
static void fault(const char*what,const std::wstring&w){printf("  %s [%s] %s\n",what,u8(Lang::name(Lang::now())).c_str(),u8(w).c_str());bad++;}
int main(int c,char**v){FILE*f=fopen(v[1],"rb");Bytes z(200000);z.resize(fread(z.data(),1,z.size(),f));fclose(f);std::string e=load_zip(z,r,false);if(!e.empty())return puts(e.c_str()),1;
 namco_t*M=(namco_t*)_aligned_malloc(sizeof(namco_t),64);namco_desc_t d{};d.audio.callback.func=[](const float*,int,void*){};d.audio.num_samples=256;
 auto R=[&](int i){chips_range_t q;q.ptr=r[i].data();q.size=r[i].size();return q;};auto&k=d.roms.common;k.cpu_0000_0FFF=R(0);k.cpu_1000_1FFF=R(1);k.cpu_2000_2FFF=R(2);k.cpu_3000_3FFF=R(3);d.roms.pacman.gfx_0000_0FFF=R(4);d.roms.pacman.gfx_1000_1FFF=R(5);k.prom_0000_001F=R(6);d.roms.pacman.prom_0020_011F=R(7);k.sound_0000_00FF=R(8);k.sound_0100_01FF=R(9);
 namco_init(M,&d);static uint32_t img[224*288];int n;auto W=Lang::words(n);printf("%d textes\n",n);
 int settings=n;for(int i=0;i<n;i++){for(int l=0;l<Lang::COUNT;l++)if(!W[i][l]||!*W[i][l]){printf("  vide : ligne %d langue %d\n",i,l);bad++;}for(int j=0;j<i;j++)if(!wcscmp(W[i][0],W[j][0])){printf("  en double : %s\n",u8(W[i][0]).c_str());bad++;}if(!wcscmp(W[i][0],L"Réglages"))settings=i;}
 for(int l=0;l<Lang::COUNT;l++){Lang::now()=l;Menu N;N.img=img;N.m=M;N.name=L"ALEXANDRA-MAX";N.t=N.born=100;
  // une lettre inconnue ne dessine rien
  for(int i=0;i<settings;i++)for(const wchar_t*p=W[i][l];*p;p++)if(*p!=L' '){std::fill(img,img+224*288,0u);N.glyph(*p,100,100,0xFFFFFF);bool any=false;for(uint32_t q:img)any|=q!=0;if(!any)fault("lettre absente",W[i][l]);}
  for(int i=settings;i<n;i++)for(const wchar_t*p=W[i][l];*p;p++)if(*p>32&&!stbtt_FindGlyphIndex(&medium().f,*p))fault("lettre absente des reglages",W[i][l]);
  for(auto q:{L"ESPACE",L"ÉCHAP"})if(wcslen(tr(q))>8)fault("touche trop longue",tr(q));
  const int S=53;std::vector<uint32_t>o((size_t)224*10*288*6);
  for(int i=0;i<S;i++){N.t=100;N.naming=false;N.screen=Menu::MAIN;N.easy=i&1;N.mode=i%4;N.speed=i%3;N.mute=i==1;N.typed.clear();N.spilled.clear();L.state=Online::OFF;L.note.clear();L.ready=L.friendReady=L.local=false;L.me=0;L.code.clear();L.found.clear();L.friendUser="MAXIMILIEN-JEAN";L.friendMachine="PC-DU-SALON-123";L.strictNat=false;
   const std::string code="ABCDE-FGHJK-MNPQR-STVWX-YZ012-34567-89AB";
   const char*notes[]={"RÉPONSE D'UNE AUTRE PARTIE","ADRESSE IP INCORRECTE","PARTIES DÉSYNCHRONISÉES"};
   if(i==3)N.rename(),N.draft=L"ABCDEFGHIJKLMNOP";if(i==4)N.name=L"MAXIMILIEN-JEAN-DU-SALON";if(i==5)N.name=L"ALEXANDRA-MAX";
   if(i==6)N.screen=Menu::CHOICE;if(i>=7&&i<=13){N.screen=Menu::LINK;L.state=Online::WAIT_CODE;}if(i==7){L.code=code.substr(0,39);L.strictNat=true;}if(i==8){L.code=code.substr(0,39);L.me=1;L.state=Online::LINKING;}if(i==9)L.me=1;
   if(i==10){L.me=1;Online::Found g{};g.id=1;g.user="MAXIMILIEN-JEAN-DU-SALON";g.machine="PC-DU-SALON-123";g.easy=true;L.found.push_back(g);g.id=2;g.easy=false;g.user="LEO";L.found.push_back(g);L.note=notes[1];}
   if(i==11){L.me=1;L.local=true;L.state=Online::LINKING;}if(i==12){L.state=Online::LOST;L.lost=notes[2];}if(i==13){L.code=code.substr(0,39);L.note=notes[0];}
   if(i>=14&&i<=17){N.screen=Menu::COLOR;if(i>14)L.state=Online::PICK;L.ready=i==16;L.friendReady=i==15;}
   if(i>=18&&i<=20){N.screen=Menu::END;L.state=i==18?Online::OFF:Online::DONE;L.friendReady=i==19;L.ready=i==20;N.ends[0]=123450;N.ends[1]=i==18?123450:999990;}
   if(i>=30&&i<34){N.screen=Menu::MODES;L.state=Online::MODE;L.me=i==33;L.rules=Rules{};L.rules.mode=i%3;L.easy=i==33;N.line=i%4;}if(i==34){N.screen=Menu::END;L.state=Online::DONE;L.rules.mode=2;N.ends[0]=3;N.ends[1]=2;}
   if(i==40||i==41){N.screen=Menu::SOLO;N.line=i&1;}if(i>=42&&i<46){N.screen=Menu::MODES;N.duo=Rules{};N.duo.mode=i-42;N.line=i==42?0:i-42;}if(i==46){N.screen=Menu::END;N.duo.mode=2;N.ends[0]=3;N.ends[1]=2;}
   if(i==18||i==21||i==49||i==52)N.total=359999;if(i==52){N.screen=Menu::RECORD;N.reached=48210;}if(i==21){N.fresh=true;N.screen=Menu::RECORD;N.reached=48210;N.shown=90;}
   if(i==50||i==51){N.screen=Menu::PROFILE;N.stats=i==51;N.easy=1;N.level=7;N.did.best[1][1]=62400;N.did.best[1][6]=3599900;N.did.best[1][3]=1;N.did.demo[1][7]=true;N.high[0]=N.high[1]=999990;for(int&q:N.did.count)q=1234567;}
   N.draw(img,M,L);
   if(i>=22&&i<28){const wchar_t*q[6][2]={{L"QUITTER LE JEU ?",L""},{L"QUITTER LA PARTIE ?",L"ELLE SERA PERDUE"},{L"QUITTER LA PARTIE ?",L"TON AMI SERA PRÉVENU"},{L"NOUVELLE MISE À JOUR",L", METTRE À JOUR ?"},{L"MISE À JOUR RATÉE",L"RÉESSAIE PLUS TARD"},{L"MISE À JOUR FAITE",L"RELANCE LE JEU"}};auto a=std::wstring(tr(q[i-22][0])),b=std::wstring(*q[i-22][1]?tr(q[i-22][1]):L"");if(i==25)b=L"V1.12.3"+b;for(auto&t:{a,b})if(t.size()>(i==25?24:23))fault("question trop longue",t);N.question(img,M,a,b,i==25?Menu::OFFER:i>25?Menu::NOTE_:Menu::ASK_,i==25?2:0,1);}
   if(i==49)N.question(img,M,tr(L"BIEN JOUÉ !"),tr(L"FAIRE LE NIVEAU 256"),Menu::DONE_,0,1);if(i==49)for(auto t:{L"FAIRE LE NIVEAU 256",L"POUR FINIR ?"})if(wcslen(tr(t))>23)fault("question trop longue",tr(t));
   if((i>=35&&i<40)||i==47||i==48){std::fill(img,img+224*288,0u);Match k;k.mode=i<37||i>40?1:2;k.stage=i==35||i==37||i==47?Match::ROUND:Match::RESULT;k.rounds=9;k.round=8;k.wins[0]=4;k.wins[1]=3;k.winner=i==39?2:0;k.clock=6900;const std::wstring w[2]={L"MAXIMILIEN-JEAN",L"LEO"};const uint32_t c[2]={Menu::YELLOW,Menu::GREEN};N.match(img,M,k,i>40?-1:i==35,w,c,[](uint32_t v){return v;});}else if(i==28||i==29){std::fill(img,img+224*288,0u);int y=4;for(int q=0;q<n&&y<280;q++){std::wstring w=W[q][l];for(auto m:{"RÉSEAU INDISPONIBLE","ATTENDS UN INSTANT","CODE D'ANCIENNE VERSION","CE N'EST PAS UN CODE","CE CODE EST UNE RÉPONSE","C'EST TON PROPRE CODE","C'EST UNE INVITATION","INTERNET INTROUVABLE","PAS DE RÉPONSE DE CE PC","CONNEXION PERDUE","PERSONNE À CETTE IP","TON AMI A QUITTÉ","ATTENTE DE TON AMI","RÉPONSE D'UNE AUTRE PARTIE","PARTIES DÉSYNCHRONISÉES"})if(i==28&&Menu::wide(m)==W[q][0])N.centre(w,y+=14,Menu::ORANGE);}
     if(i==29)for(int q=0;q<Menu::COLORS;q++)N.centre(std::wstring(tr(L"TU ES LE "))+Menu::colorName(q),y+=14,Menu::rgb(q));}
   for(auto&t:N.spilled)fault("ligne trop longue",t);
   for(int y=0;y<288;y++)for(int x=0;x<224;x++){uint32_t p=img[y*224+x];int a=p&0xFFFFFF?255-(p>>24):0;auto q=[&](int s,int b){return ((p>>s&255)*a+b*(255-a))/255;};o[(size_t)(y+i/10*288)*2240+i%10*224+x]=q(16,20)<<16|q(8,20)<<8|q(0,28);}}
  static const char*const code[]={"fr","en","de","pt","es","it"};std::string out=std::string(v[2])+"-"+code[l]+".ppm";f=fopen(out.c_str(),"wb");fprintf(f,"P6 2240 1728 255\n");for(uint32_t p:o){fputc(p>>16&255,f);fputc(p>>8&255,f);fputc(p&255,f);}fclose(f);
  // Largeurs de l'onglet de reglages, en pixels logiques : place libre a gauche de chaque bouton
  auto w=[&](const wchar_t*t,float size=13.5f){return medium().width(tr(t),size);};auto fit=[&](const wchar_t*t,float room,float size=13.5f){if(w(t,size)>room){printf("  %.0f > %.0f ",w(t,size),room);fault("reglage trop large",tr(t));}};
  for(auto t:{L"Mode performance",L"Animations de la fenêtre",L"Visible sur les captures d'écran"})fit(t,242);fit(L"Langue",136);fit(L"Images par seconde",138);fit(L"Automatique",100,12.5f);for(auto t:{L"Fond automatique",L"Fond clair",L"Fond sombre"})if(w(t)+w(L"Opacité ")+40>288)fault("fond",tr(t));
  for(auto t:{L"Coupé",L"Doux",L"Fort"})fit(t,62,12.5f);for(auto t:{L"Vérifier",L"Réessayer",L"Installer"})fit(t,78,12.5f);for(auto t:{L"Vérification…",L"Vérification impossible",L"Téléchargement…"})fit(t,206);
  for(auto t:{L", à jour",L" disponible",L" : reviens au menu"}){std::wstring s=std::wstring(tr(L"Version "))+L"1.20.3"+tr(t);if(medium().width(s,13.5f)>(wcscmp(t,L" : reviens au menu")?206:296))fault("version trop large",s);}
 }
 // Rangee du bas : le chrono ne touche ni les vies (x < 64) ni le niveau, dans toutes les langues ; la liste tient dans l'ecran.
 {M->main_ram[0x4E13-0x4C00]=0;for(int l=0;l<Lang::COUNT;l++)for(int level:{1,12,99,256})for(double t:{-2.,-1.,0.,59.9994,3599.999,359999.,1e6}){Lang::now()=l;Menu N;Status T;if(t<0){T.total=t>-2;T.notice=1;}else T.laps[0].time=t;std::fill(img,img+224*288,0u);T.bar(N,img,M,level,0,[](uint32_t c){return c;});
   bool used[224]={};for(int y=264;y<288;y++)for(int x=0;x<224;x++)used[x]|=(img[y*224+x]&0xFFFFFF)!=0;int a=0;while(a<224&&!used[a])a++;int gap=0;for(int x=T.from-3;x<T.from;x++)gap+=used[x];if(a<65||gap||T.from<Status::MIDDLE+20||used[221])fault("rangee du bas serree",std::to_wstring(level)+L" "+Progress::text((uint64_t)(t*1000),false));
   if(l==0&&(level==12||level==256)&&t>3000){T.open=true;for(int i=0;i<30;i++)T.list(N,img,M,level,1/30.f,false);f=fopen((std::string(v[2])+"-niveau"+std::to_string(level)+(t>9999?"b":"a")+".ppm").c_str(),"wb");fprintf(f,"P6 224 288 255\n");for(int i=0;i<224*288;i++){fputc(img[i]>>16&255,f);fputc(img[i]>>8&255,f);fputc(img[i]&255,f);}fclose(f);}}}
 // Liste des niveaux : les bords, l'elan, les paves tactiles, le glissement par le chemin le plus court.
 {Ring g(256);auto want=[&](bool ok,const wchar_t*what){if(!ok)fault("liste des niveaux",what);};want(g.step(2,-3,1)==1,L"BORD");want(g.step(1,-3,1.1)==1,L"ELAN");want(g.step(1,-3,2)==256,L"HAUT VERS 256");want(g.step(256,1,3)==1,L"BAS VERS 1");want(g.step(100,9,4)==109,L"PAGE");
  want(g.turn(120,3)==-3&&g.turn(-120,3)==3,L"CRAN");int sum=0;for(int i=0;i<12;i++)sum+=g.turn(10,3);want(sum==-3||sum==-2,L"PAVE TACTILE");
  g.glide(1,10);want(g.place==1,L"DEPART");double was=1;for(int i=1;i<60;i++){double p=g.glide(256,10+i/60.);want(p>=256||p==1||(p>=1&&p<=was),L"SENS");was=p;}want(g.place==256,L"ARRIVEE");}
 // Chrono du niveau : il continue apres une mort, s'arrete au niveau fini, repart de zero au suivant ; le temps total continue.
 {Status T;T.begin();auto run=[&](int who,int level,int stage,double want,const wchar_t*what){T.tick(who,level,stage,10,-1);if(T.laps[who].time!=want)fault("chrono du niveau",what);};
  run(0,1,2,0,L"READY");run(0,1,3,10,L"JEU");run(0,1,4,20,L"MORT");run(0,1,3,30,L"REPRISE");run(1,1,3,10,L"JOUEUR 2");run(0,1,0x0C,30,L"FINI");run(0,2,2,0,L"SUIVANT");run(0,2,3,10,L"NIVEAU 2");if(T.time!=80||T.laps[1].time!=10)fault("chrono du niveau",L"TOTAL");T.tick(0,2,3,10,12.5);if(T.laps[0].time!=12.5)fault("chrono du niveau",L"RECORD");}
 {const struct{uint64_t ms;bool exact;const wchar_t*want;}q[]={{0,false,L"0:000"},{50529,false,L"50:529"},{59999,false,L"59:999"},{60000,false,L"1:00:000"},{162140,false,L"2:42:140"},{125007,false,L"2:05:007"},{3599999,false,L"59:59:999"},{3600000,false,L"1:00:00"},{3762140,false,L"1:02:42"},{3762140,true,L"1:02:42:140"},{90162000,false,L"25:02:42"},{400000000,false,L"99:59:59"}};for(auto&w:q)if(Progress::text(w.ms,w.exact)!=w.want)fault("temps",Progress::text(w.ms,w.exact));}
 // l'onglet, dans chaque langue, puis dans une fenetre trop basse
 {const int w=484,h=654;std::vector<uint32_t>o((size_t)w*7*h,0xFF3A4048);for(int l=0;l<7;l++){Lang::now()=l%6;int H=l==6?539:h;std::vector<uint32_t>b((size_t)w*H,0xFF3A4048);Canvas a;a.p=b.data();a.w=w;a.h=H;Interface u;u.set.lang=l%6?l+1:0;u.set.audio=2;u.set.quick=l==6;u.hz=180;u.blur=.5f;u.news=std::wstring(tr(L"Version "))+L"1.2.0"+tr(L", à jour");u.action=tr(L"Vérifier");const wchar_t*q[]={L"Z",L"Q",L"S",L"D"};for(int i=0;i<4;i++)u.caps[0][i]=u.caps[1][i]=q[i];u.caps[1][3]=tr(L"Espace");u.show(true);for(int i=0;i<90;i++)u.step(1/60.f);u.draw(a,0,0,w,H,22);for(int y=0;y<H;y++)memcpy(&o[(size_t)y*w*7+l*w],&b[(size_t)y*w],w*4);}
  f=fopen((std::string(v[2])+"-reglages.ppm").c_str(),"wb");fprintf(f,"P6 %d %d 255\n",w*7,h);for(uint32_t p:o){fputc(p>>16&255,f);fputc(p>>8&255,f);fputc(p&255,f);}fclose(f);}
 printf(bad?"%d defaut(s)\n":"tout est bon\n",bad);return bad!=0;}

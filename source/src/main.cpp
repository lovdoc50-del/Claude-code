// openOS for 320 x 240 touchscreens: M5Stack CoreS3 and Core2, and (built with -DCYD) ESP32 yellow displays.
#include "sys.h"
#include "art.h"
#include "shell.h"

/* ---------- drawing ---------- */
static const int W=320,H=240,BAR=32;
#ifdef LOWMEM
// Not enough memory for a whole screen, so the same drawing runs once per strip and each strip is sent on its own.
static const int BAND=60;
struct Strip { M5Canvas s; int oy=0; Strip():s(&M5.Display){} void*getBuffer(){ return s.getBuffer(); } typedef uint32_t U;
  void setClipRect(int x,int y,int w,int h){ int a=std::max(0,y-oy),b=std::min(BAND,y-oy+h); if(b>a)s.setClipRect(x,a,w,b-a); else s.setClipRect(0,0,0,0); off=b<=a; } bool off=false;
  bool out(int y,int h){ return off||y+h<=oy||y>=oy+BAND; }
  void fillScreen(U c){ s.fillScreen(c); } void fillRect(int x,int y,int w,int h,U c){ if(!out(y,h))s.fillRect(x,y-oy,w,h,c); } void drawFastHLine(int x,int y,int w,U c){ if(!out(y,1))s.drawFastHLine(x,y-oy,w,c); }
  void fillSmoothRoundRect(int x,int y,int w,int h,int r,U c){ if(!out(y,h))s.fillSmoothRoundRect(x,y-oy,w,h,r,c); } void drawRoundRect(int x,int y,int w,int h,int r,U c){ if(!out(y,h))s.drawRoundRect(x,y-oy,w,h,r,c); }
  void drawWideLine(int x,int y,int X,int Y,float r,U c){ if(!out(std::min(y,Y)-3,abs(Y-y)+7))s.drawWideLine(x,y-oy,X,Y-oy,r,c); } void fillSmoothCircle(int x,int y,int r,U c){ if(!out(y-r-1,2*r+3))s.fillSmoothCircle(x,y-oy,r,c); } void drawCircle(int x,int y,int r,U c){ if(!out(y-r-1,2*r+3))s.drawCircle(x,y-oy,r,c); }
}; static Strip cv;
#define ROW0 cv.oy
#define ROWS BAND
#else
static M5Canvas cv(&M5.Display);
#define ROW0 0
#define ROWS H
#endif
typedef uint32_t Col;
static Col BG,INK,SOFT,MID,LINE,ACC;
static void theme(){ if(S.dark){ BG=0x000000;INK=0xF2F2F2;SOFT=0x202020;MID=0x9B9B9B;LINE=0x303030;ACC=0xFF5A42; } else { BG=0xFFFFFF;INK=0x111111;SOFT=0xEFEFEF;MID=0x6A6A6A;LINE=0xDCDCDC;ACC=0xE5341D; } }
static int cx0=0,cy0=0,cx1=W,cy1=H; // clip
static void clip(int x,int y,int w,int h){ cx0=x;cy0=y;cx1=x+w;cy1=y+h;cv.setClipRect(x,y,w,h); }
static void noclip(){ clip(0,0,W,H); }
static inline void dot(int x,int y,int a,Col c){ if(!a||x<cx0||y<cy0||x>=cx1||y>=cy1||y<ROW0||y>=ROW0+ROWS)return; uint16_t*p=(uint16_t*)cv.getBuffer()+(y-ROW0)*W+x; uint16_t v=__builtin_bswap16(*p); int r=(v>>11)<<3,g=((v>>5)&63)<<2,b=(v&31)<<3; r|=r>>5;g|=g>>6;b|=b>>5; int R=c>>16,G=(c>>8)&255,B=c&255; r+=(R-r)*a/15;g+=(G-g)*a/15;b+=(B-b)*a/15; *p=__builtin_bswap16((r>>3)<<11|(g>>2)<<5|b>>3); }
static void shade(const uint8_t*b,int x,int y,int w,int h,Col c){ if(y+h<=ROW0||y>=ROW0+ROWS)return; for(int i=0;i<w*h;i++)dot(x+i%w,y+i/w,i&1?b[i>>1]&15:b[i>>1]>>4,c); }
static int tw(const Font&f,const string&s){ int w=0; for(unsigned char c:s){ if(c>=128&&c<192)continue; if(c>=128)c='?'; if(c>=f.first&&c<=f.last)w+=f.g[c-f.first].adv; } return w; }
enum{L,C,R};
static int text(const Font&f,int x,int y,const string&s,Col c,int al=L){ if(al)x-=al==C?tw(f,s)/2:tw(f,s); for(unsigned char ch:s){ if(ch>=128&&ch<192)continue; if(ch>=128)ch='?'; if(ch<f.first||ch>f.last)continue; auto&g=f.g[ch-f.first]; if(g.w)shade(f.bits+g.off,x+g.x,y+g.y,g.w,g.h,c); x+=g.adv; } return x; }
static string fitTo(const Font&f,string s,int w){ if(tw(f,s)<=w)return s; while(!s.empty()&&tw(f,s+"...")>w)s.pop_back(); return s+"..."; }
static void box(int x,int y,int w,int h,int r,Col c){ cv.fillSmoothRoundRect(x,y,w,h,r,(uint32_t)c); }

/* ---------- touch targets: every screen lists its own while drawing ---------- */
struct Hit{ int x,y,w,h,id; }; static vector<Hit> hits; static int held=-1;
static bool dirty=true;
static void hit(int x,int y,int w,int h,int id){ hits.push_back({x,y,w,h,id}); }
static void button(int x,int y,int w,int h,const string&s,int id,bool on=false,Col ink=0){ bool d=held==id; box(x,y,w,h,8,on?INK:d?LINE:SOFT); text(F_M,x+w/2,y+(h-F_M.line)/2,s,on?BG:ink?ink:INK,C); hit(x,y,w,h,id); }

enum App{HOME,CALC,CLOCK,FILES,TERM,NOTES,PAINT,SET,EDIT};
static int app=HOME,backTo=HOME; static const char*NAMES[]={"openOS","Calculator","Clock","Files","Terminal","Notes","Paint","Settings","Edit"};
static const uint8_t*ICONS[]={0,I_calc,I_clock,I_files,I_terminal,I_notes,I_paint,I_settings};
static string toastText; static uint32_t toastEnd=0; static void toast(const string&s,int ms=2200){ toastText=s; toastEnd=millis()+ms; dirty=true; }
static string ask; static std::function<void()> askYes; // yes or no question
static const int ID_BACK=9000,ID_YES=9001,ID_NO=9002,KEY=8000;
static void go(int a);
static int scroll=0,scrollMax=0; static int LISTH=H-BAR;

/* ---------- on-screen keyboard ---------- */
static int kbMode=0; // 0 abc 1 ABC 2 123
static const char*KB[3][3]={{"qwertyuiop","asdfghjkl","zxcvbnm."},{"QWERTYUIOP","ASDFGHJKL","ZXCVBNM,"},{"1234567890","-/~|>*$'\"&","()[]=+;:?!"}};
static const int KBH=116; enum{K_DEL=KEY+1,K_SHIFT,K_NUM,K_SPACE,K_OK,K_HIDE};
static void keyCap(int x,int y,int w,const string&s,int id,Col c=0){ bool d=held==id; box(x+1,y+1,w-2,27,5,d?INK:SOFT); text(F_M,x+w/2,y+4,s,d?BG:c?c:INK,C); hit(x,y,w,29,id); }
static void drawKeys(const char*ok){ int y=H-KBH; cv.fillRect(0,y,W,KBH,(uint32_t)BG); cv.drawFastHLine(0,y,W,(uint32_t)LINE); for(int r=0;r<3;r++){ string s=KB[kbMode][r]; int n=s.size(),w=32,x=kbMode==2?0:r==1?16:r==2?0:0; if(kbMode<2&&r==2){ keyCap(0,y+58,32,"^",K_SHIFT,kbMode==1?ACC:0); x=32; } for(int i=0;i<n;i++)keyCap(x+i*w,y+r*29,w,string(1,s[i]),KEY+100+(uint8_t)s[i]); if(kbMode<2&&r==2)keyCap(x+n*w,y+58,W-x-n*w,"<",K_DEL); }
  y+=87; keyCap(0,y,44,kbMode==2?"abc":"123",K_NUM); keyCap(44,y,36,"v",K_HIDE); if(kbMode==2){ keyCap(80,y,132,"space",K_SPACE); keyCap(212,y,44,"<",K_DEL); } else keyCap(80,y,176,"space",K_SPACE); keyCap(256,y,64,ok,K_OK); }
// returns the letter, 8 for delete, 10 for the OK key, 0 when the keyboard handled it itself, -1 if it was not a key
static int keyOf(int id){ if(id>=KEY+100&&id<KEY+300){ int c=id-KEY-100; if(kbMode==1)kbMode=0; return c; } switch(id){ case K_DEL:return 8; case K_SPACE:return ' '; case K_OK:return 10; case K_SHIFT:kbMode=kbMode==1?0:1; return 0; case K_NUM:kbMode=kbMode==2?0:2; return 0; } return -1; }

static void bar(const string&t){ text(F_B,12,6,fitTo(F_B,t,190),INK); hit(W-52,0,52,BAR+4,ID_BACK); Col c=held==ID_BACK?ACC:INK; for(int i=0;i<2;i++){ cv.drawWideLine(W-31,11,W-20,22,1,(uint32_t)c); cv.drawWideLine(W-20,11,W-31,22,1,(uint32_t)c); } cv.drawFastHLine(0,BAR-1,W,(uint32_t)LINE); }

/* ---------- home ---------- */
static void drawHome(){
  int b=M5.Power.getBatteryLevel(); string r=wifiUp()?"Wi-Fi":""; if(b>=0)r+=(r.empty()?"":"  ")+std::to_string(b)+"%"; text(F_S,W-12,8,r,MID,R);
  text(F_XL,8,-6,timeOk()?shortDate("%H:%M"):"--:--",INK); text(F_M,13,80,timeOk()?shortDate("%A, %d %B"):"Join Wi-Fi in Settings to set the time",INK);
  for(int i=0;i<7;i++){ int x=i%4*80,y=112+i/4*64; box(x+19,y,42,42,12,held==i+1?LINE:SOFT); shade(ICONS[i+1],x+26,y+7,ICON,ICON,INK); text(F_S,x+40,y+44,NAMES[i+1],INK,C); hit(x,y-4,80,64,i+1); }
}

/* ---------- calculator ---------- */
static string sum_,note_; static bool done_=false; static const char*CK[]={"C","(",")","/","7","8","9","x","4","5","6","-","1","2","3","+","%","0",".","="};
static void drawCalc(){ text(F_S,12,BAR+5,note_,MID); string s=sum_.empty()?"0":sum_; const Font&f=tw(F_L,s)<W-90?F_L:F_B; string t=s; while(tw(f,t)>W-90)t.erase(0,1); text(f,W-12,BAR+(&f==&F_L?-4:14),t,INK,R); button(8,BAR+22,62,26,"Delete",20);
  for(int i=0;i<20;i++){ int x=6+i%4*78,y=88+i/4*30; bool op=i%4==3&&i<19; button(x,y,74,28,CK[i],i,i==19); if(op)cv.drawRoundRect(x,y,74,28,8,(uint32_t)LINE); } }
static void actCalc(int id){ if(id==20){ if(done_)sum_=""; else if(!sum_.empty())sum_.pop_back(); done_=false; } else if(id==0){ sum_="";note_="";done_=false; } else if(id==19){ if(sum_.empty())return; string e; for(char c:sum_)e+=c=='x'?'*':c; try{ note_=sum_+" ="; sum_=num(calcStr(e)); done_=true; }catch(Oops&x){ note_=x.what(); } return; }
  else { char c=CK[id][0]; bool op=strchr("/x-+",c); if(done_&&!op&&c!='%')sum_=""; done_=false; if(op&&c!='-'&&sum_.empty())return; if(op&&!sum_.empty()&&strchr("/x-+",sum_.back()))sum_.pop_back(); if(sum_.size()<40)sum_+=c; } note_=""; }

/* ---------- clock: the timer keeps running in other apps ---------- */
static int ctab=0; static int64_t tEnd=0,tLeft=0,swRun=0,swAcc=0; static int ringing=0; static uint32_t ringAt=0;
static void startTimer(int s){ tEnd=millis()+(int64_t)s*1000; tLeft=0; }
static string mmss(int64_t ms,bool tenth){ char b[24]; int64_t s=tenth?ms/1000:(ms+999)/1000; if(tenth)snprintf(b,sizeof b,"%02d:%02d.%d",(int)(s/60),(int)(s%60),(int)(ms/100%10)); else if(s>=3600)snprintf(b,sizeof b,"%d:%02d:%02d",(int)(s/3600),(int)(s/60%60),(int)(s%60)); else snprintf(b,sizeof b,"%02d:%02d",(int)(s/60),(int)(s%60)); return b; }
static void drawClock(){ const char*T[]={"Clock","Timer","Stopwatch"}; for(int i=0;i<3;i++)button(8+i*102,BAR+6,98,28,T[i],i,ctab==i);
  if(ctab==0){ text(F_XL,W/2,64,timeOk()?shortDate("%H:%M"):"--:--",INK,C); if(timeOk())text(F_B,W/2,150,shortDate("%S")+" s",ACC,C); text(F_M,W/2,178,timeOk()?shortDate("%A, %d %B %Y"):"Join Wi-Fi to set the time",MID,C); if(!timeOk())button(90,202,140,30,"Open Settings",9); }
  else if(ctab==1){ int64_t l=tEnd?std::max<int64_t>(0,tEnd-millis()):tLeft; text(F_XL,W/2,58,mmss(l,false),INK,C); button(60,150,96,32,tEnd||!tLeft?"Pause":"Resume",10,true); button(164,150,96,32,"Cancel",11); const char*M[]={"1","3","5","10","25","60"}; for(int i=0;i<6;i++)button(8+i*51,194,48,36,string(M[i])+" m",20+i); }
  else { text(F_XL,W/2,64,mmss(swAcc+(swRun?millis()-swRun:0),true),INK,C); button(50,176,106,40,swRun?"Stop":"Start",12,true); button(164,176,106,40,"Reset",13); } }
static void actClock(int id){ static const int M[]={1,3,5,10,25,60}; if(id<3)ctab=id; else if(id==9)go(SET); else if(id==10){ if(tEnd){ tLeft=std::max<int64_t>(0,tEnd-millis()); tEnd=0; } else if(tLeft){ tEnd=millis()+tLeft; tLeft=0; } } else if(id==11)tEnd=tLeft=0; else if(id==12){ if(swRun){ swAcc+=millis()-swRun; swRun=0; } else swRun=millis(); } else if(id==13)swRun=swAcc=0; else if(id>=20)startTimer(M[id-20]*60); }

#ifdef LOWMEM
#define EDITCAP 6000
#else
#define EDITCAP 16000
#endif
/* ---------- lists: files, notes ---------- */
static string dir="/home"; static vector<Entry> list_; static string editPath,buf; static bool kb=true; static bool editNew=false;
static void loadList(){ list_=listDir(app==NOTES?"/notes":dir); list_.erase(std::remove_if(list_.begin(),list_.end(),[](const Entry&e){ return e.name[0]=='.'; }),list_.end()); }
static void openPic(const string&p);
static void openEdit(const string&p){ backTo=app==EDIT?HOME:app; editPath=p; buf=p.empty()?"":readFile(p,EDITCAP); kb=p.empty(); kbMode=0; editNew=p.empty(); app=EDIT; scroll=1<<20; dirty=true; }
static void openFile(const string&p){ if(p.size()>4&&p.substr(p.size()-4)==".pic")openPic(p); else openEdit(p); }
static string noteTitle(const string&p){ try{ string s=Shell::trim(readFile(p,120)); s=s.substr(0,s.find('\n')); return s.empty()?"Empty note":s; }catch(Oops&){ return baseOf(p); } }
static vector<string> titles;
static void drawList(){ bool n=app==NOTES; int top=BAR+38; LISTH=H-top; if(n)button(8,BAR+5,104,28,"New note",5000,true); else { button(8,BAR+5,58,28,"Up",5000); text(F_M,76,BAR+9,fitTo(F_M,dir,W-90),MID); }
  cv.drawFastHLine(0,top-1,W,(uint32_t)LINE); clip(0,top,W,LISTH); int y=top-scroll; for(size_t i=0;i<list_.size();i++,y+=40){ if(y<top-40||y>=H)continue; auto&e=list_[i]; string s=n?titles[i]:e.name+(e.dir?"/":""); if(held==(int)i)cv.fillRect(0,y,W,39,(uint32_t)SOFT); text(F_M,14,y+10,fitTo(F_M,s,W-120),INK); if(!n&&!e.dir)text(F_S,W-62,y+12,e.size<1024?std::to_string(e.size)+" B":std::to_string(e.size/1024)+" KB",MID,R); int h1=std::min(H,y+40),h0=std::max(top,y); hit(0,h0,W-54,h1-h0,i); if(dir!="/"||n){ text(F_S,W-14,y+12,"Delete",ACC,R); hit(W-54,h0,54,h1-h0,1000+i); } cv.drawFastHLine(12,y+39,W-24,(uint32_t)LINE); }
  noclip(); scrollMax=std::max(0,(int)list_.size()*40-LISTH); if(list_.empty())text(F_M,W/2,140,n?"No notes yet":"This folder is empty",MID,C); }
static void actList(int id){ bool n=app==NOTES; string base=n?"/notes":dir; if(id==5000){ if(n)openEdit(""); else { dir=dirOf(dir); scroll=0; loadList(); } return; } if(id>=1000){ string p=join(base,list_[id-1000].name); ask="Delete "+(n?titles[id-1000]:list_[id-1000].name)+"?"; askYes=[p]{ removeAll(p); go(app); }; return; } auto e=list_[id]; if(e.dir){ dir=join(dir,e.name); scroll=0; loadList(); } else openFile(join(base,e.name)); }

/* ---------- text editor ---------- */
static vector<string> wrap(const Font&f,const string&s,int w){ vector<string> v; string l; size_t sp=string::npos; int lw=0; for(char c:s){ if(c=='\n'){ v.push_back(l); l="";lw=0;sp=string::npos; continue; } l+=c; if(c==' ')sp=l.size(); lw+=tw(f,string(1,c)); if(lw>w){ size_t k=sp!=string::npos&&sp<l.size()?sp:l.size()-1; v.push_back(l.substr(0,k)); l=l.substr(k); lw=tw(f,l); sp=string::npos; } } v.push_back(l); return v; }
static void saveEdit(){ if(editPath.empty()){ if(Shell::trim(buf).empty())return; string s; for(char c:Shell::trim(buf).substr(0,20)){ if(c=='\n')break; s+=isalnum((unsigned char)c)?tolower((unsigned char)c):'-'; } while(!s.empty()&&s.back()=='-')s.pop_back(); if(s.empty())s="note"; string p="/notes/"+s+".txt"; int n=2; while(exists(p))p="/notes/"+s+"-"+std::to_string(n++)+".txt"; editPath=p; } writeFile(editPath,buf); }
static void drawEdit(){ int h=H-BAR-(kb?KBH:0); LISTH=h; auto v=wrap(F_M,buf,W-26); int lh=20; scrollMax=std::max(0,(int)v.size()*lh+10-h); scroll=std::max(0,std::min(scroll,scrollMax)); clip(0,BAR,W,h); int y=BAR+5-scroll; for(size_t i=0;i<v.size();i++,y+=lh)if(y>-lh&&y<H){ int x=text(F_M,12,y,v[i],INK); if(i+1==v.size()&&kb)cv.fillRect(x+1,y+1,2,17,(uint32_t)ACC); } if(buf.empty()&&!kb)text(F_M,12,BAR+5,"Tap to write",MID); noclip(); hit(0,BAR,W,h,1); if(kb)drawKeys("enter"); }
static void actEdit(int id){ if(id==1||id==K_HIDE){ kb=id==1; return; } int k=keyOf(id); if(k<=0)return; if(k==8){ if(!buf.empty())buf.pop_back(); } else if(buf.size()<EDITCAP)buf+=(char)k; scroll=1<<20; }

/* ---------- terminal ---------- */
#ifdef LOWMEM
static const size_t LINES=120;
#else
static const size_t LINES=300;
#endif
static Shell sh; static vector<string> tl; static string line_; static vector<string> hist; static int hi_=0; static bool running=false;
static void termPrint(const string&s){ for(auto&l:wrap(F_T,s.empty()||s.back()!='\n'?s:s.substr(0,s.size()-1),W-16))tl.push_back(l); if(tl.size()>LINES)tl.erase(tl.begin(),tl.end()-LINES); scroll=1<<20; }
static string ps1(){ string c=sh.cwd; if(c.compare(0,5,"/home")==0)c="~"+c.substr(5); return c+" $ "; }
static void draw();
static void drawTerm(){ int h=H-BAR-(kb?KBH:0); LISTH=h; auto in=wrap(F_T,running?"":ps1()+line_,W-18); int lh=15,n=tl.size()+(running?0:in.size()); scrollMax=std::max(0,n*lh+8-h); scroll=std::max(0,std::min(scroll,scrollMax)); clip(0,BAR,W,h); int y=BAR+3-scroll; for(int i=0;i<n;i++,y+=lh){ if(y<=-lh||y>=H)continue; bool t=i>=(int)tl.size(); const string&s=t?in[i-tl.size()]:tl[i]; int x=text(F_T,8,y,s,!t&&s.find(" $ ")!=string::npos&&(s[0]=='~'||s[0]=='/')?MID:INK); if(t&&i==n-1)cv.fillRect(x+1,y+2,7,12,(uint32_t)ACC); } noclip(); hit(0,BAR,W,h,1); if(kb)drawKeys("run");
  if(running)text(F_M,W-44,7,"stop",MID,R); else { button(W-150,3,30,25,"^",2); button(W-117,3,30,25,"v",3); } }
static size_t outAt=0; static void runLine(const string&l){ termPrint(ps1()+l); outAt=tl.size(); if(Shell::trim(l).empty())return; if(hist.empty()||hist.back()!=l)hist.push_back(l); if(hist.size()>40)hist.erase(hist.begin()); hi_=hist.size(); string out; running=true; draw(); sh.depth=0; try{ sh.run(l,out); }catch(Oops&e){ out+=string(e.what())+"\n"; }catch(std::exception&){ out+="Not enough memory for that\n"; } running=false; if(sh.cleared){ tl.clear(); sh.cleared=false; } if(!out.empty())termPrint(out); theme();
  if(!sh.openReq.empty()){ string r=sh.openReq; sh.openReq=""; if(r.compare(0,4,"app:")==0){ string n=r.substr(4); for(auto&c:n)c=tolower((unsigned char)c); for(int i=1;i<8;i++){ string m=NAMES[i]; for(auto&c:m)c=tolower((unsigned char)c); if(m.compare(0,n.size(),n)==0){ go(i); return; } } termPrint("no such app or file"); } else try{ openFile(r); }catch(Oops&e){ termPrint(e.what()); } } }
static void actTerm(int id){ if(id==1||id==K_HIDE){ kb=id==1; scroll=1<<20; return; } if(id==2||id==3){ hi_=std::max(0,std::min((int)hist.size(),hi_+(id==2?-1:1))); line_=hi_<(int)hist.size()?hist[hi_]:""; scroll=1<<20; return; } int k=keyOf(id); if(k<=0)return; scroll=1<<20; if(k==8){ if(!line_.empty())line_.pop_back(); } else if(k==10){ string l=line_; line_=""; runLine(l); } else if(line_.size()<300)line_+=(char)k; }

/* ---------- paint ---------- */
#ifndef LOWMEM
static M5Canvas pic;
#endif
static string picPath; static bool picUsed=false; static int pc=0,ps_=1,px_=-1,py_=-1; static const Col PC[]={0x111111,0xE5341D,0xF5A623,0x2F9E5B,0x2F6FE0,0x8A4FD0,0xFFFFFF}; static const int PW=W,PH=H-BAR-34;
#ifdef LOWMEM // seven colours fit in half a byte per dot
static uint8_t*bits=nullptr; static uint8_t C8(Col c){ return (c>>16&0xE0)|(c>>11&0x1C)|(c>>6&3); }
static bool needPic(){ if(bits)return true; bits=(uint8_t*)malloc(PW*PH/2); if(!bits)return false; memset(bits,0x66,PW*PH/2); return true; }
static void wipePic(){ if(bits)memset(bits,0x66,PW*PH/2); }
static int at(int i){ return i&1?bits[i>>1]&15:bits[i>>1]>>4; } static void put(int i,int v){ uint8_t&b=bits[i>>1]; b=i&1?(b&0xF0)|v:(b&15)|v<<4; }
static void savePic(){ if(!picUsed||!bits)return; if(picPath.empty()){ int n=1; do picPath="/pictures/picture-"+std::to_string(n++)+".pic"; while(exists(picPath)); } FILE*f=fopen(real(picPath).c_str(),"wb"); if(!f)throw Oops("can't save the picture"); bool ok=fwrite("OP1",1,3,f)==3; int n=PW*PH; for(int i=0;i<n;){ int k=1,v=at(i); while(i+k<n&&k<255&&at(i+k)==v)k++; uint8_t b[2]={(uint8_t)k,C8(PC[v])}; ok&=fwrite(b,1,2,f)==2; i+=k; } if(fclose(f)||!ok)throw Oops("the disk is full"); picUsed=false; }
static void openPic(const string&p){ if(!needPic())throw Oops("Not enough memory for Paint"); FILE*f=fopen(real(p).c_str(),"rb"); char h[3]; if(!f||fread(h,1,3,f)!=3||memcmp(h,"OP1",3)){ if(f)fclose(f); throw Oops("that is not a picture"); } wipePic(); uint8_t b[2]; int o=0,n=PW*PH; while(o<n&&fread(b,1,2,f)==2){ int v=6; for(int i=0;i<7;i++)if(C8(PC[i])==b[1])v=i; for(int k=b[0];k--&&o<n;)put(o++,v); } fclose(f); picPath=p; picUsed=false; app=PAINT; dirty=true; }
static void showPic(){ uint16_t pal[7]; for(int i=0;i<7;i++){ Col c=PC[i]; pal[i]=__builtin_bswap16((c>>19&31)<<11|(c>>10&63)<<5|(c>>3&31)); } uint16_t*d=(uint16_t*)cv.getBuffer(); for(int y=std::max(BAR,cv.oy);y<std::min(BAR+PH,cv.oy+BAND);y++)for(int x=0;x<W;x++)d[(y-cv.oy)*W+x]=pal[std::min(6,at((y-BAR)*PW+x))]; }
static void blob(int X,int Y,int r){ for(int y=std::max(0,Y-r);y<=std::min(PH-1,Y+r);y++)for(int x=std::max(0,X-r);x<=std::min(PW-1,X+r);x++)if((x-X)*(x-X)+(y-Y)*(y-Y)<=r*r+r/2)put(y*PW+x,pc); }
#else
static bool needPic(){ if(pic.getBuffer())return true; pic.setPsram(true); pic.setColorDepth(8); if(!pic.createSprite(PW,PH))return false; pic.fillScreen((uint32_t)0xFFFFFFu); return true; }
static void savePic(){ if(!picUsed)return; if(picPath.empty()){ int n=1; do picPath="/pictures/picture-"+std::to_string(n++)+".pic"; while(exists(picPath)); } string s="OP1"; uint8_t*b=(uint8_t*)pic.getBuffer(); int n=PW*PH; for(int i=0;i<n;){ int k=1; while(i+k<n&&k<255&&b[i+k]==b[i])k++; s+=(char)k; s+=(char)b[i]; i+=k; } writeFile(picPath,s); picUsed=false; }
static void openPic(const string&p){ if(!needPic())throw Oops("Not enough memory for Paint"); string s=readFile(p,200000); if(s.compare(0,3,"OP1"))throw Oops("that is not a picture"); uint8_t*b=(uint8_t*)pic.getBuffer(); int o=0,n=PW*PH; for(size_t i=3;i+1<s.size();i+=2)for(int k=(uint8_t)s[i];k--&&o<n;)b[o++]=s[i+1]; picPath=p; picUsed=false; app=PAINT; dirty=true; }
static void showPic(){ pic.pushSprite(&cv,0,BAR); } static void wipePic(){ pic.fillScreen((uint32_t)0xFFFFFFu); } static void blob(int x,int y,int r){ pic.fillCircle(x,y,r,(uint32_t)PC[pc]); }
#endif
static void drawPaint(){ int y=H-34; if(!needPic()){ text(F_M,W/2,110,"Not enough memory for Paint",MID,C); return; } showPic(); cv.drawFastHLine(0,y-1,W,(uint32_t)LINE); for(int i=0;i<7;i++){ int x=16+i*27; cv.fillSmoothCircle(x,y+17,10,(uint32_t)PC[i]); cv.drawCircle(x,y+17,10,(uint32_t)LINE); if(pc==i){ cv.drawCircle(x,y+17,12,(uint32_t)ACC); cv.drawCircle(x,y+17,13,(uint32_t)ACC); } hit(x-13,y,27,34,i); } for(int i=0;i<3;i++){ int x=206+i*22; cv.fillSmoothCircle(x,y+17,2+i*3,(uint32_t)(ps_==i?ACC:MID)); hit(x-11,y,22,34,10+i); } button(266,y+4,50,27,"New",20); }
static void actPaint(int id){ if(id<7)pc=id; else if(id<13)ps_=id-10; else { try{ savePic(); }catch(Oops&e){ toast(e.what()); return; } picPath=""; wipePic(); } }
static void stroke(int x,int y){ if(!needPic())return; y-=BAR; int r=1+ps_*3; if(px_<0){ px_=x;py_=y; } int n=std::max(1,std::max(abs(x-px_),abs(y-py_))); for(int i=0;i<=n;i++)blob(px_+(x-px_)*i/n,py_+(y-py_)*i/n,r); px_=x;py_=y; picUsed=true; dirty=true; }

#ifdef LOWMEM
static void lookPage(){ noclip(); cv.fillScreen((uint32_t)0xFFFFFF); text(F_B,W/2,10,"Does this look right?",0x111111,C); text(F_M,W/2,36,"White background, red then blue square",0x111111,C); cv.fillRect(100,66,50,50,(uint32_t)0xE5341D); cv.fillRect(170,66,50,50,(uint32_t)0x2F6FE0);
      const char*T[]={"Wrong colours","Text is backwards","Looks right"}; for(int i=0;i<3;i++){ box(40,126+i*37,240,33,8,i==2?0x111111:0xE4E4E4); text(F_M,W/2,132+i*37,T[i],i==2?0xFFFFFF:0x111111,C); } }
#endif
#ifdef CYD
/* ---------- first start on a yellow display: touch points, then colours ---------- */
static const char*say1,*say2; static void strips(void(*f)());
static void note(const char*a,const char*b){ say1=a; say2=b; strips([]{ noclip(); cv.fillScreen((uint32_t)0xFFFFFF); text(F_B,W/2,90,say1,0x111111,C); text(F_M,W/2,120,say2,0x6A6A6A,C); }); }
static void waitUp(){ for(int i=0;i<12;){ uint16_t x,y; i=M5.Display.getTouch(&x,&y)?0:i+1; delay(10); } }
static void touchSetup(){ if(M5.Display.cap)return; note("Tap each corner arrow","Use the stylus, and tap the very tip"); delay(2600); M5.Display.fillScreen((uint32_t)0xFFFFFFu); M5.Display.calibrateTouch(M5.Display.cal,(uint32_t)0x111111u,(uint32_t)0xFFFFFFu,18); M5.Display.setRotation(1); waitUp(); }
static void screenSetup(){ auto&D=M5.Display; D.setBrightness(200); touchSetup(); bool turned=false; while(true){
    strips(lookPage);
    uint16_t x=0,y=0; while(!D.getTouch(&x,&y))delay(10); delay(30); D.getTouch(&x,&y); waitUp(); if(y<124)continue; int b=(y-126)/37;
    if(b<=0)D.nextLook(); else if(b==1){ D.look^=4; turned=true; } else break; D.applyLook(); if(b==1)touchSetup(); }
  (void)turned; D.save(); D.setBrightness(S.bright); dirty=true; }
#endif
/* ---------- settings ---------- */
static int page=0; static vector<string> nets; static string ssid_,pass_; // pages: 0 main, 1 networks, 2 password
static void row(int y,const string&a,const string&b,int id){ if(held==id)cv.fillRect(0,y,W,40,(uint32_t)SOFT); text(F_M,14,y+10,a,INK); text(F_M,W-14,y+10,fitTo(F_M,b,170),MID,R); cv.drawFastHLine(12,y+40,W-24,(uint32_t)LINE); int a0=std::max(y,BAR),a1=std::min(y+41,H); if(a1>a0)hit(0,a0,W,a1-a0,id); }
static string tzName(){ char b[16]; int m=abs(S.tz); snprintf(b,sizeof b,"UTC%c%d:%02d",S.tz<0?'-':'+',m/60,m%60); return b; }
static void step(int y,const string&a,const string&b,int id){ text(F_M,14,y+10,a,INK); text(F_M,218,y+10,b,MID,C); button(140,y+5,34,30,"-",id); button(262,y+5,44,30,"+",id+1); cv.drawFastHLine(12,y+40,W-24,(uint32_t)LINE); }
static void drawSet(){ LISTH=H-BAR; if(page==2){ text(F_M,12,BAR+6,fitTo(F_M,"Password for "+ssid_,W-24),INK); cv.drawRoundRect(10,BAR+32,W-20,32,8,(uint32_t)LINE); string p=pass_; while(tw(F_M,p)>W-46)p.erase(0,1); int x=text(F_M,18,BAR+38,p,INK); cv.fillRect(x+1,BAR+39,2,17,(uint32_t)ACC); drawKeys("join"); return; }
  clip(0,BAR,W,LISTH); int y=BAR-scroll; if(page==1){ for(size_t i=0;i<nets.size();i++,y+=41)row(y,nets[i],nets[i]==S.ssid&&wifiUp()?"On":"",100+i); if(nets.empty())text(F_M,W/2,110,"No networks found",MID,C); scrollMax=std::max(0,(int)nets.size()*41-LISTH); noclip(); return; }
  row(y,"Theme",S.dark?"Dark":"Light",0); y+=41; step(y,"Brightness",std::to_string(S.bright*100/255)+"%",1); y+=41; row(y,"Sound",S.sound?"On":"Off",3); y+=41; row(y,"Wi-Fi",wifiUp()?S.ssid:"Not connected",4); y+=41; step(y,"Time zone",tzName(),5); y+=41; step(y,"Hour",timeOk()?shortDate("%H"):"--",7); y+=41; step(y,"Minute",timeOk()?shortDate("%M"):"--",9); y+=41; row(y,"Disk",std::to_string(diskUsed()/1024)+" of "+std::to_string(diskAll()/1024)+" KB",11); y+=41; row(y,"About","openOS 1.4",11); int rows=9;
#ifdef CYD
  y+=41; row(y,"Screen setup","Touch and colours",12); rows++;
#endif
  noclip(); scrollMax=rows*41-LISTH; }
static void actSet(int id){ if(page==2){ int k=keyOf(id); if(k==8){ if(!pass_.empty())pass_.pop_back(); } else if(k==10){ toast("Joining "+ssid_+"...",15000); draw(); bool ok=wifiJoin(ssid_,pass_); toast(ok?"Connected":"Could not join. Check the password."); if(ok){ page=0;scroll=0;pass_=""; } } else if(k>0&&pass_.size()<63)pass_+=(char)k; return; }
  if(page==1){ ssid_=nets[id-100]; pass_=""; kbMode=0; page=2; return; }
#ifdef CYD
  if(id==12){ screenSetup(); return; }
#endif
  switch(id){ case 0:S.dark=!S.dark; theme(); break; case 1:S.bright=std::max(25,S.bright-26); break; case 2:S.bright=std::min(255,S.bright+26); break; case 3:S.sound=!S.sound; beep(); break; case 4:toast("Looking for networks...",15000); draw(); nets=wifiScan(); toastEnd=0; page=1; scroll=0; return; case 5:case 6:S.tz=std::max(-720,std::min(840,S.tz+(id==5?-30:30))); applyTz(); break; case 7:case 8:case 9:case 10:{ time_t t=timeOk()?time(nullptr):1798761600; setClock(t+(id<9?3600:60)*(id&1?-1:1)); break; } } M5.Display.setBrightness(S.bright); saveSettings(); }

/* ---------- moving between screens ---------- */
static void leave(){ try{ if(app==EDIT)saveEdit(); if(app==PAINT)savePic(); }catch(Oops&e){ toast(e.what()); } }
static void go(int a){ if(a!=app)leave(); app=a; scroll=0; dirty=true; if(a==FILES||a==NOTES){ loadList(); titles.clear(); if(a==NOTES)for(auto&e:list_)titles.push_back(noteTitle("/notes/"+e.name)); } if(a==TERM){ kb=true;kbMode=0;scroll=1<<20; } if(a==SET)page=0; }
static void act(int id){ dirty=true; if(id==ID_YES){ auto f=askYes; ask=""; if(f)f(); return; } if(id==ID_NO){ ask=""; return; }
  if(id==ID_BACK){ if(app==SET&&page){ page--; scroll=0; } else if(app==EDIT)go(backTo==NOTES||backTo==FILES||backTo==TERM?backTo:HOME); else if(app==FILES&&dir!="/home"&&dir!="/"){ dir=dirOf(dir); scroll=0; loadList(); } else go(HOME); return; }
  try{ switch(app){ case HOME:go(id); break; case CALC:actCalc(id); break; case CLOCK:actClock(id); break; case FILES:case NOTES:actList(id); break; case TERM:actTerm(id); break; case PAINT:actPaint(id); break; case SET:actSet(id); break; case EDIT:actEdit(id); break; } }catch(Oops&e){ toast(e.what()); }catch(std::exception&){ toast("Not enough memory for that"); } }
static void paintAll(){ hits.clear(); noclip(); cv.fillScreen((uint32_t)BG); if(app==HOME)drawHome(); else { switch(app){ case CALC:drawCalc(); break; case CLOCK:drawClock(); break; case FILES:case NOTES:drawList(); break; case TERM:drawTerm(); break; case PAINT:drawPaint(); break; case SET:drawSet(); break; case EDIT:drawEdit(); break; } bar(app==EDIT?(editPath.empty()?"New note":baseOf(editPath)):app==SET&&page?"Wi-Fi":NAMES[app]); }
  if(!ask.empty()){ hits.clear(); box(20,70,W-40,100,12,INK); text(F_B,W/2,86,fitTo(F_B,ask,W-70),BG,C); box(34,122,120,36,8,S.dark?0xD0D0D0:0x3A3A3A); text(F_M,94,130,"Cancel",BG,C); hit(34,118,120,44,ID_NO); box(166,122,120,36,8,ACC); text(F_M,226,130,"Delete",0xFFFFFF,C); hit(166,118,120,44,ID_YES); }
  if(toastEnd&&millis()<toastEnd){ string s=fitTo(F_M,toastText,W-40); int w=tw(F_M,s)+28; box((W-w)/2,H-46,w,34,10,INK); text(F_M,W/2,H-39,s,BG,C); }
}
#ifdef LOWMEM
#ifdef SIM
static uint16_t whole[W*H];
#endif
static void strips(void(*f)()){ for(cv.oy=0;cv.oy<H;cv.oy+=BAND){ f();
#ifdef SIM
  memcpy(whole+cv.oy*W,cv.getBuffer(),W*BAND*2);
#else
  cv.s.pushSprite(0,cv.oy);
#endif
  } cv.oy=0; }
static void draw(){ dirty=false; strips(paintAll); }
#else
static void draw(){ dirty=false; paintAll();
#ifndef SIM
  cv.pushSprite((M5.Display.width()-W)/2,(M5.Display.height()-H)/2);
#endif
}
#endif

/* ---------- fingers ---------- */
static int sx_,sy_,lastY; static bool moved=false; static uint32_t downAt=0,repAt=0;
static bool isKey(int id){ return id>=KEY&&id<ID_BACK; }
static void press(int x,int y){ if(ringing){ ringing=0; toastEnd=0; dirty=true; held=-1; moved=true; return; } sx_=x;sy_=lastY=y;moved=false;downAt=repAt=millis();px_=-1;held=-1; for(auto&h:hits)if(x>=h.x&&x<h.x+h.w&&y>=h.y&&y<h.y+h.h){ held=h.id; if(h.id==ID_BACK)break; } // later ones sit on top
  if(app==PAINT&&ask.empty()&&y>=BAR&&y<H-34&&held<0)stroke(x,y); if(isKey(held)){ beep(1500,8); act(held); } dirty=true; }
static void drag(int x,int y){ if(app==PAINT&&px_>=0){ stroke(x,std::max(BAR,std::min(H-35,y))); return; } if(isKey(held))return; if(!moved&&(abs(y-sy_)>8||abs(x-sx_)>12)){ moved=true; held=-1; dirty=true; } if(moved&&(app==FILES||app==NOTES||app==TERM||app==EDIT||app==SET)&&sy_>=BAR){ scroll=std::max(0,std::min(scrollMax,scroll+lastY-y)); lastY=y; dirty=true; } }
static void hold(){ if(held==K_DEL&&millis()-downAt>450&&millis()-repAt>70){ repAt=millis(); act(K_DEL); } }
static void release(){ int id=held; held=-1; px_=-1; dirty=true; if(id>=0&&!moved&&!isKey(id))act(id); }

static void boot(){
  M5.Speaker.setVolume(90); loadSettings(); theme(); applyTz(); clockFromChip(); mountDisk(); for(auto d:{"/home","/notes","/pictures"})if(!isDir(d))mkdir(real(d).c_str(),0755);
  try{ if(!exists("/notes/welcome.txt")&&listDir("/notes").empty()&&!exists("/home/.seen")){ writeFile("/notes/welcome.txt","Welcome to openOS\n\nTap the x to go back. Drag to scroll.\nOpen Terminal and type help.\nJoin Wi-Fi in Settings to set the clock.\n"); writeFile("/home/hello.sh","echo Hello from openOS\nfor n in 3 2 1; do\n  echo $n\n  sleep 1\ndone\nbeep\n"); writeFile("/home/.seen",""); } }catch(Oops&){ toast("Storage is not working, so nothing will save",8000); }
  if(M5.Display.width()<M5.Display.height())M5.Display.setRotation(1); M5.Display.setBrightness(S.bright);
#ifdef LOWMEM
  cv.s.setColorDepth(16); cv.s.setPsram(false); cv.s.createSprite(W,BAND);
#else
  cv.setColorDepth(16); cv.setPsram(true); if(!cv.createSprite(W,H)){ cv.setPsram(false); cv.createSprite(W,H); }
#endif
  if(!cv.getBuffer()){ M5.Display.fillScreen((uint32_t)0xFFFFFFu); M5.Display.setTextColor((uint32_t)0x111111u); M5.Display.drawString("openOS needs a Core2 or CoreS3",20,110,&fonts::Font2); while(true)delay(1000); }
#if defined(CYD)&&!defined(QEMU)
  if(!M5.Display.ready)screenSetup();
#endif
#ifdef LOWMEM
  strips([]{ noclip(); cv.fillScreen((uint32_t)BG); text(F_B,W/2,108,"openOS",INK,C); });
#else
  cv.fillScreen((uint32_t)BG); text(F_B,W/2,108,"openOS",INK,C); cv.pushSprite(0,0);
#endif
  termPrint("openOS 1.4. Type help."); wifiStart();
  sh.live=[](const string&s){ termPrint(s); draw(); };
  sh.stop=[]{ static uint32_t t=0; if(millis()-t<30)return false; t=millis(); M5.update(); delay(1); auto d=M5.Touch.getDetail(); if(!(d.isPressed()&&d.y<BAR&&d.x>W-60))return false; while(M5.Touch.getCount()){ M5.update(); delay(10); } return true; };
}
static void ticks(){ static uint32_t t=0; static int sec=-1; uint32_t n=millis(); if(tEnd&&n>=tEnd){ tEnd=0; ringing=12; ringAt=0; toast("Time's up! Tap to stop.",8000); } if(ringing&&n-ringAt>300){ ringAt=n; ringing--; beep(ringing%2?880:660,220); }
  if(toastEnd&&n>=toastEnd){ toastEnd=0; dirty=true; } int s=time(nullptr); if(s!=sec){ sec=s; if(app==HOME||app==CLOCK)dirty=true; } if(app==CLOCK&&ctab==2&&swRun&&n-t>90){ t=n; dirty=true; } }
#ifndef SIM
#include <esp_sntp.h>
#ifdef CYD
#define STACK 20
#else
#define STACK 48
#endif
SET_LOOP_TASK_STACK_SIZE(STACK*1024); // scripts call themselves, and secure web pages need room
static volatile bool ntpDone=false;
#ifdef QEMU // only for test runs on an emulated chip, which has no analog hardware
extern "C" uint32_t __wrap_adc_hal_self_calibration(void*,int,int,bool){ return 0; }
extern "C" void __wrap_esp_cache_err_int_init(){} // the emulator reports false cache errors while both cores run
#define Serial Serial0
#define STEP(x) Serial0.println(x)
#else
#define STEP(x)
#endif
void setup(){ char here; sh.roof=&here; sh.room=(STACK-(STACK>40?16:9))*1024;
#ifdef QEMU
  Serial0.begin(115200); STEP("setup");
#endif
#ifdef CYD
  M5.begin();
#else
  auto c=M5.config(); c.serial_baudrate=115200; M5.begin(c);
#endif
  STEP("M5 ready"); Serial.begin(115200); boot(); STEP("booted"); delay(600); sntp_set_time_sync_notification_cb([](timeval*){ ntpDone=true; }); if(!S.ssid.empty())syncTime(); randomSeed(esp_random()); }
void loop(){
  M5.update(); auto d=M5.Touch.getDetail(); static bool down=false; int ox=(M5.Display.width()-W)/2,oy=(M5.Display.height()-H)/2;
  if(d.isPressed()){ int x=d.x-ox,y=d.y-oy; if(!down){ down=true; press(x,y); } else { drag(x,y); hold(); } } else if(down){ down=false; release(); }
  // the round buttons under a Core2 screen: left goes back, middle goes home
  if(M5.BtnA.wasClicked()&&app!=HOME){ ask=""; act(ID_BACK); } if(M5.BtnB.wasClicked()){ ask=""; go(HOME); }
  // a computer on the USB cable can type into the terminal too
  static string ser; while(Serial.available()){ char c=Serial.read(); if(c=='\r'||c=='\n'){ if(!ser.empty()){ if(app!=TERM)go(TERM); runLine(ser); for(size_t i=std::min(outAt,tl.size());i<tl.size();i++)Serial.println(tl[i].c_str()); Serial.print(ps1().c_str()); ser=""; } } else if(ser.size()<300)ser+=c; }
  if(ntpDone){ ntpDone=false; setClock(time(nullptr)); dirty=true; } // keep the clock chip right too
  ticks(); if(dirty)draw(); else delay(8);
}
#endif

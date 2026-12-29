// The terminal's commands. Same ideas as the web version: pipes, > >> <, && || ;, $variables, * matching, for loops and scripts.
#pragma once
#include "sys.h"
#include <map>
static double calcStr(const string&in){
  string s; for(char c:in)if(!isspace((unsigned char)c))s+=c; size_t i=0; int deep=0;
  std::function<double()> sum;
  auto atom=[&]()->double{ double v; if(i<s.size()&&s[i]=='('){ if(++deep>20)throw Oops("Too many brackets"); i++; v=sum(); if(i<s.size()&&s[i]==')')i++; else if(i<s.size())throw Oops("Check the sum"); deep--; } else { size_t b=i; while(i<s.size()&&(isdigit((unsigned char)s[i])||s[i]=='.'))i++; if(b==i)throw Oops("Check the sum"); v=atof(s.substr(b,i-b).c_str()); } while(i<s.size()&&s[i]=='%'&&(i+1>=s.size()||strchr("+-*/)^",s[i+1]))){ i++; v/=100; } return v; };
  std::function<double()> un=[&]()->double{ if(i<s.size()&&s[i]=='-'){ i++; return -un(); } if(i<s.size()&&s[i]=='+'){ i++; return un(); } double b=atom(); if(i<s.size()&&s[i]=='^'){ i++; return pow(b,un()); } return b; };
  auto mul=[&]()->double{ double v=un(); while(i<s.size()&&strchr("*/%(",s[i])){ char o=s[i]; if(o!='(')i++; double w=un(); if((o=='/'||o=='%')&&w==0)throw Oops("Can't divide by zero"); v=o=='/'?v/w:o=='%'?fmod(v,w):v*w; } return v; };
  sum=[&]()->double{ double v=mul(); while(i<s.size()&&(s[i]=='+'||s[i]=='-')){ char o=s[i++]; double w=mul(); v=o=='+'?v+w:v-w; } return v; };
  double v=sum(); if(i<s.size())throw Oops("Check the sum"); if(!std::isfinite(v))throw Oops("Too big"); return v;
}
static string num(double v){ char b[32]; snprintf(b,sizeof b,"%.10g",v); return b; }
static vector<string> linesOf(const string&s){ vector<string> v; size_t i=0; while(i<s.size()){ auto j=s.find('\n',i); if(j==string::npos)j=s.size(); v.push_back(s.substr(i,j-i)); i=j+1; } return v; }
static bool glob(const char*p,const char*s){ if(!*p)return !*s; if(*p=='*')return glob(p+1,s)||(*s&&glob(p,s+1)); return *s&&(*p=='?'||*p==*s)&&glob(p+1,s+1); }

struct Shell {
  string cwd="/home"; std::map<string,string> env; vector<string> args; int last=0,depth=0; const char*roof=nullptr; long room=0; bool cleared=false; string openReq; // openReq: app or file the screen should show next
  std::function<bool()> stop=[]{return false;}; std::function<void(const string&)> live;
  struct Tok{ string s; bool op; bool q; };
  string var(const string&s,size_t&i){ i++; if(i<s.size()&&s[i]=='('){ int d=0; size_t j=i; for(;j<s.size();j++){ if(s[j]=='(')d++; else if(s[j]==')'&&!--d)break; } if(j>=s.size())throw Oops("missing )"); string in=s.substr(i+1,j-i-1); i=j+1; if(in.size()>1&&in[0]=='('&&in.back()==')'){ string e; for(size_t k=1;k+1<in.size();){ if(isalpha((unsigned char)in[k])){ string n; while(k+1<in.size()&&(isalnum((unsigned char)in[k])||in[k]=='_'))n+=in[k++]; e+=env.count(n)?env[n]:"0"; } else if(in[k]=='$')e+=var(in,k); else e+=in[k++]; } return num(trunc(calcStr(e))); } string o; run(in,o); while(!o.empty()&&o.back()=='\n')o.pop_back(); return o; }
    if(i<s.size()&&s[i]=='?'){ i++; return std::to_string(last); } if(i<s.size()&&s[i]=='#'){ i++; return std::to_string(args.size()); } if(i<s.size()&&isdigit((unsigned char)s[i])){ size_t n=s[i++]-'0'; return n&&n<=args.size()?args[n-1]:""; }
    string n; while(i<s.size()&&(isalnum((unsigned char)s[i])||s[i]=='_'))n+=s[i++]; return n.empty()?"$":n=="PWD"?cwd:env.count(n)?env[n]:""; }
  // split into words, filling in $values and * matches on the way
  vector<Tok> lex(const string&s){ vector<Tok> v; size_t i=0; while(i<s.size()){ char c=s[i]; if(c==' '||c=='\t'){ i++; continue; } if(c=='#')break;
      if(strchr("|<>&;",c)){ string o(1,c); if(i+1<s.size()&&s[i+1]==c&&strchr("|>&",c))o+=c; i+=o.size(); v.push_back({o,true,false}); continue; }
      string w; bool star=false,q=false,split=false; while(i<s.size()&&!strchr(" \t|<>&;",s[i])){ c=s[i]; if(c=='\''){ auto j=s.find('\'',i+1); if(j==string::npos)throw Oops("missing closing '"); w+=s.substr(i+1,j-i-1); i=j+1; q=true; }
        else if(c=='"'){ q=true; for(i++;;){ if(i>=s.size())throw Oops("missing closing \""); if(s[i]=='"'){ i++; break; } if(s[i]=='\\'&&i+1<s.size()&&strchr("\"\\$",s[i+1])){ w+=s[i+1]; i+=2; } else if(s[i]=='$')w+=var(s,i); else w+=s[i++]; } }
        else if(c=='\\'&&i+1<s.size()){ w+=s[i+1]; i+=2; } else if(c=='$'){ w+=var(s,i); split=true; } else { if(c=='*'||c=='?')star=true; w+=c; i++; } }
      if(split&&!q){ size_t a=0; bool any=false; while(a<w.size()){ auto b=w.find_first_of(" \n\t",a); if(b==string::npos)b=w.size(); if(b>a){ v.push_back({w.substr(a,b-a),false,false}); any=true; } a=b+1; } (void)any; continue; }
      if(star&&!q){ auto k=w.rfind('/'); string d=k==string::npos?"":w.substr(0,k+1),pat=k==string::npos?w:w.substr(k+1); int hit=0; for(auto&e:listDir(d.empty()?cwd:normPath(d,cwd)))if((e.name[0]!='.'||pat[0]=='.')&&glob(pat.c_str(),e.name.c_str())){ v.push_back({d+e.name,false,false}); hit++; } if(hit)continue; }
      if(!q&&w[0]=='~')w="/home"+w.substr(1); v.push_back({w,false,q}); } return v; }
  static size_t cutAt(const string&s,size_t i,string&op){ char q=0; int d=0; for(;i<s.size();i++){ char c=s[i]; if(q){ if(c=='\\'&&q=='"')i++; else if(c==q)q=0; continue; } if(c=='\''||c=='"'){ q=c; continue; } if(c=='\\'){ i++; continue; } if(c=='(')d++; if(c==')')d--; if(d>0)continue; if(c=='#'&&(i==0||s[i-1]==' '||s[i-1]=='\n')){ while(i<s.size()&&s[i]!='\n')i++; if(i>=s.size())break; c=s[i]; } if(c==';'||c=='\n'){ op=";"; return i; } if((c=='&'||c=='|')&&i+1<s.size()&&s[i+1]==c){ op=string(2,c); return i; } } op=""; return s.size(); }
  static string trim(string s){ while(!s.empty()&&isspace((unsigned char)s[0]))s.erase(0,1); while(!s.empty()&&isspace((unsigned char)s.back()))s.pop_back(); return s; }
  void run(const string&src,string&out,string in=""){ char here; if(++depth>12||(roof&&labs(roof-&here)>room)){ throw Oops("scripts are calling each other too deeply"); } struct D{int&d;~D(){if(d)d--;}} dd{depth};
    size_t i=0; string prev=";"; while(i<=src.size()){ if(stop())throw Oops("Stopped"); string op; size_t j=cutAt(src,i,op); string part=trim(src.substr(i,j-i)); if(!part.empty()&&part[0]=='#')part="";
      size_t next=j+(op.size()==2?2:1);
      if(part.compare(0,4,"for ")==0||part.compare(0,6,"while ")==0){ int d=1; string body,o2,rest; size_t k=next,st=k; bool got=false; while(k<=src.size()){ size_t e=cutAt(src,k,o2); string p=trim(src.substr(k,e-k)); string h=p; while(h.compare(0,3,"do ")==0)h=trim(h.substr(3)); if(h.compare(0,4,"for ")==0||h.compare(0,6,"while ")==0)d++; if(p=="done"||p.compare(0,5,"done ")==0){ if(!--d){ body=src.substr(st,k-st); rest=trim(p.substr(4)); next=e+(o2.size()==2?2:1); op=o2; got=true; break; } } if(o2.empty())break; k=e+(o2.size()==2?2:1); }
        if(!got)throw Oops("missing \"done\""); body=trim(body); if(body.compare(0,2,"do")==0)body=body.substr(2); else throw Oops("missing \"do\"");
        string held; string&dst=rest.empty()?out:held; if(part[0]=='f'){ auto w=lex(part); if(w.size()<3||w[2].s!="in")throw Oops("usage: for x in a b; do ...; done"); for(size_t n=3;n<w.size();n++){ env[w[1].s]=w[n].s; run(body,dst); if(rest.empty())flush(out); if(dst.size()>40000)throw Oops("that made too much text"); } } else { string c=part.substr(6); while(true){ if(stop())throw Oops("Stopped"); run(c,dst); if(last)break; run(body,dst); if(rest.empty())flush(out); if(dst.size()>40000)throw Oops("that made too much text"); } last=0; } if(!rest.empty()){ if(rest[0]=='|')pipe(rest.substr(1),out,held); else pipe("cat "+rest,out,held); } }
      else if(!part.empty()&&(prev==";"||(prev=="&&"&&!last)||(prev=="||"&&last))) pipe(part,out,in);
      if(op.empty())break; prev=op; i=next; } }
  void flush(string&out){ if(live&&depth==1&&!out.empty()){ live(out); out.clear(); } if(out.size()>40000)throw Oops("that made too much text"); }
  void pipe(const string&s,string&out,string in){ auto t=lex(s); size_t i=0; while(true){ vector<string> a; string to; bool add=false,end; while(i<t.size()&&!(t[i].op&&t[i].s=="|")){ if(t[i].op){ string o=t[i].s; if(i+1>=t.size()||t[i+1].op||(o!=">"&&o!=">>"&&o!="<"))throw Oops("did not expect \""+o+"\" here"); string p=normPath(t[++i].s,cwd); if(o=="<")in=readFile(p); else { to=p; add=o==">>"; } } else a.push_back(t[i].s); i++; }
      end=i>=t.size(); string o; try{ last=a.empty()?0:cmd(a,in,o); }catch(Oops&e){ if(string(e.what())=="Stopped")throw; last=1; out+=string(e.what())+"\n"; }
      if(!to.empty()){ writeFile(to,o,add); o=""; } if(end){ out+=o; return; } in=o; i++; } }
  int cmd(vector<string> a,const string&in,string&out);
};
struct Help{ const char*n,*h; };
static const Help HELP[]={ {"ls","list files, -l for sizes"},{"cd","go to a folder"},{"pwd","where am I"},{"cat","show a file"},{"echo","print text"},{"mkdir","make a folder"},{"touch","make an empty file"},{"cp","copy a file"},{"mv","move or rename"},{"rm","delete, -r for folders"},{"tree","draw the folders"},{"edit","write a file"},{"open","open an app or file"},{"grep","find lines: grep word file"},{"sort","sort lines, -r -n"},{"head","first lines, -n 5"},{"tail","last lines, -n 5"},{"wc","count lines and words"},{"seq","count: seq 1 10"},{"calc","work out a sum"},{"test","[ $x -lt 5 ]"},{"sh","run a file of commands"},{"sleep","wait some seconds"},{"wifi","wifi, wifi scan, wifi NAME PASSWORD"},{"curl","get a web page"},{"date","date and time"},{"timer","ring in some minutes"},{"theme","light or dark"},{"bright","screen, 10 to 255"},{"beep","make a sound"},{"battery","charge left"},{"i2c","find things on Port A"},{"free","memory and disk"},{"uptime","time since start"},{"env","show variables"},{"about","about this system"},{"clear","clear the screen"},{"reboot","start again"} };
static void startTimer(int sec);
static string shortDate(const char*f){ if(!timeOk())return "Time not set"; time_t t=time(nullptr); char b[64]; strftime(b,sizeof b,f,localtime(&t)); return b; }
int Shell::cmd(vector<string> a,const string&in,string&out){
  auto eq=a[0].find('='); if(eq!=string::npos&&eq>0&&isalpha((unsigned char)a[0][0])){ env[a[0].substr(0,eq)]=a[0].substr(eq+1); return 0; }
  string c=a[0]; a.erase(a.begin()); auto P=[&](const string&s){ return normPath(s,cwd); };
  auto flag=[&](const char*f){ bool r=false; for(size_t i=0;i<a.size();)if(a[i].size()==2&&a[i][0]=='-'&&strchr(f,a[i][1])){ r=true; a.erase(a.begin()+i); } else i++; return r; };
  auto count=[&]{ int n=10; for(size_t i=0;i<a.size();i++){ if(a[i]=="-n"&&i+1<a.size()){ n=atoi(a[i+1].c_str()); a.erase(a.begin()+i,a.begin()+i+2); break; } if(a[i].size()>1&&a[i][0]=='-'&&isdigit((unsigned char)a[i][1])){ n=atoi(a[i].c_str()+1); a.erase(a.begin()+i); break; } } return std::max(0,n); };
  auto text=[&]{ if(a.empty())return in; string s; for(auto&p:a)s+=readFile(P(p)); return s; };
  auto need=[&](size_t n,const char*u){ if(a.size()<n)throw Oops(string("usage: ")+u); };
  auto say=[&](const vector<string>&v){ for(auto&l:v)out+=l+"\n"; };
  if(c=="help"){ if(!a.empty()){ for(auto&h:HELP)if(a[0]==h.n){ out+=a[0]+": "+h.h+"\n"; return 0; } throw Oops("no help for "+a[0]); } string l; for(auto&h:HELP){ if(l.size()+strlen(h.n)+2>43){ out+=l+"\n"; l=""; } l+=string(h.n)+"  "; } out+=l+"\nhelp NAME explains one\n"; }
  else if(c=="ls"){ bool l=flag("l"),al=flag("a"); string p=a.empty()?cwd:P(a[0]); if(isFile(p)){ out+=a[0]+"\n"; return 0; } if(!isDir(p))throw Oops(a[0]+": no such folder"); for(auto&e:listDir(p)){ if(e.name[0]=='.'&&!al)continue; if(l){ char b[16]; snprintf(b,sizeof b,"%7ld  ",e.size); out+=e.dir?"      -  ":b; } out+=e.name+(e.dir?"/":"")+"\n"; } }
  else if(c=="cd"){ string p=a.empty()?"/home":P(a[0]); if(!isDir(p))throw Oops(a[0]+": no such folder"); cwd=p; }
  else if(c=="pwd")out+=cwd+"\n";
  else if(c=="cat"){ out+=text(); if(!out.empty()&&out.back()!='\n')out+="\n"; }
  else if(c=="echo"){ bool n=!a.empty()&&a[0]=="-n"; if(n)a.erase(a.begin()); for(size_t i=0;i<a.size();i++)out+=(i?" ":"")+a[i]; if(!n)out+="\n"; }
  else if(c=="mkdir"){ bool p=flag("p"); need(1,"mkdir NAME"); for(auto&x:a){ string q=P(x); if(p){ size_t i=1; while(i!=string::npos){ i=q.find('/',i+1); string s=q.substr(0,i); if(!isDir(s))makeDir(s); } } else makeDir(q); } }
  else if(c=="touch"){ need(1,"touch NAME"); for(auto&x:a)writeFile(P(x),"",true); }
  else if(c=="cp"){ need(2,"cp FROM TO"); string t=P(a[1]); if(isDir(t))t=join(t,baseOf(P(a[0]))); if(t==P(a[0]))throw Oops("those are the same file"); writeFile(t,readFile(P(a[0]),200000)); }
  else if(c=="mv"){ need(2,"mv FROM TO"); string f=P(a[0]),t=P(a[1]); if(!exists(f))throw Oops(a[0]+": no such file"); if(isDir(t))t=join(t,baseOf(f)); if(f==t)return 0; if(t.compare(0,f.size()+1,f+"/")==0)throw Oops("can't move a folder into itself"); if(dirOf(f)=="/")throw Oops(a[0]+": is a system folder"); if(isFile(t))unlink(real(t).c_str()); if(rename(real(f).c_str(),real(t).c_str()))throw Oops("can't move it there"); }
  else if(c=="rm"){ bool r=flag("rf"); need(1,"rm NAME"); for(auto&x:a){ string p=P(x); if(!exists(p))throw Oops(x+": no such file"); if(isDir(p)&&!r)throw Oops(x+": is a folder, use rm -r"); if(p=="/"||(isDir(p)&&dirOf(p)=="/"))throw Oops(x+": is a system folder"); if(cwd==p||cwd.compare(0,p.size()+1,p+"/")==0)throw Oops("cd out of "+x+" first"); removeAll(p); } }
  else if(c=="tree"){ std::function<void(string,string,int)> go=[&](string p,string pre,int d){ if(d>8)return; auto v=listDir(p); for(size_t i=0;i<v.size();i++){ bool l=i+1==v.size(); out+=pre+(l?"`- ":"|- ")+v[i].name+(v[i].dir?"/":"")+"\n"; if(v[i].dir)go(join(p,v[i].name),pre+(l?"   ":"|  "),d+1); } }; string p=a.empty()?cwd:P(a[0]); if(!isDir(p))throw Oops("no such folder"); out+=p+"\n"; go(p,"",0); }
  else if(c=="edit"){ need(1,"edit NAME"); string p=P(a[0]); if(!isFile(p))writeFile(p,""); openReq=p; }
  else if(c=="open"){ need(1,"open NAME"); openReq=isFile(P(a[0]))?P(a[0]):"app:"+a[0]; }
  else if(c=="grep"){ bool i=flag("i"),v=flag("v"),n=flag("n"); need(1,"grep WORD FILE"); string w=a[0]; a.erase(a.begin()); auto low=[&](string s){ if(i)for(auto&ch:s)ch=tolower((unsigned char)ch); return s; }; int k=0,hit=0; for(auto&l:linesOf(text())){ k++; if((low(l).find(low(w))!=string::npos)!=v){ hit++; out+=(n?std::to_string(k)+":":"")+l+"\n"; } } return hit?0:1; }
  else if(c=="sort"){ bool r=flag("r"),n=flag("n"); auto v=linesOf(text()); std::stable_sort(v.begin(),v.end(),[&](const string&x,const string&y){ return n?atof(x.c_str())<atof(y.c_str()):x<y; }); if(r)std::reverse(v.begin(),v.end()); say(v); }
  else if(c=="head"){ size_t n=count(); auto v=linesOf(text()); if(v.size()>n)v.resize(n); say(v); }
  else if(c=="tail"){ size_t n=count(); auto v=linesOf(text()); if(v.size()>n)v.erase(v.begin(),v.end()-n); say(v); }
  else if(c=="wc"){ bool l=flag("l"); string s=text(); int L=0,W=0; bool w=false; for(char ch:s){ if(ch=='\n')L++; if(isspace((unsigned char)ch))w=false; else if(!w){ w=true; W++; } } out+=std::to_string(L)+(l?"":" "+std::to_string(W)+" "+std::to_string(s.size()))+"\n"; }
  else if(c=="seq"){ need(1,"seq 1 10"); int s=a.size()>1?atoi(a[0].c_str()):1,e=atoi(a.back().c_str()); if(abs(e-s)>5000)throw Oops("that is too many"); for(int i=s;s<=e?i<=e:i>=e;i+=s<=e?1:-1)out+=std::to_string(i)+"\n"; }
  else if(c=="calc"){ string s; for(auto&x:a)s+=x; out+=num(calcStr(s.empty()?in:s))+"\n"; }
  else if(c=="test"||c=="["){ if(c=="["){ if(a.empty()||a.back()!="]")throw Oops("missing ]"); a.pop_back(); } bool r=false; if(a.size()==2)r=a[0]=="-f"?isFile(P(a[1])):a[0]=="-d"?isDir(P(a[1])):a[0]=="-z"?a[1].empty():a[0]=="-n"?!a[1].empty():throw Oops("test does not understand that"); else if(a.size()==3){ double x=atof(a[0].c_str()),y=atof(a[2].c_str()); string o=a[1]; r=o=="="?a[0]==a[2]:o=="!="?a[0]!=a[2]:o=="-eq"?x==y:o=="-ne"?x!=y:o=="-lt"?x<y:o=="-le"?x<=y:o=="-gt"?x>y:o=="-ge"?x>=y:throw Oops("test does not understand that"); } else r=a.size()==1&&!a[0].empty(); return r?0:1; }
  else if(c=="true")return 0; else if(c=="false")return 1;
  else if(c=="sh"||c.find('/')!=string::npos){ if(c!="sh")a.insert(a.begin(),c); need(1,"sh FILE"); string s=readFile(P(a[0])); auto old=args; string od=cwd; args.assign(a.begin()+1,a.end()); try{ run(s,out,in); }catch(...){ args=old; cwd=od; throw; } args=old; cwd=od; return last; }
  else if(c=="sleep"){ need(1,"sleep SECONDS"); if(live&&!out.empty()){ live(out); out.clear(); } uint32_t t=millis(),n=atof(a[0].c_str())*1000; while(millis()-t<n){ if(stop())throw Oops("Stopped"); delay(20); } }
  else if(c=="wifi"){ if(a.empty())out+=wifiUp()?"On "+S.ssid+", address "+wifiIp()+"\n":"Not connected. Try: wifi scan\n"; else if(a[0]=="scan")say(wifiScan()); else if(a[0]=="forget"){ wifiForget(); out+="Forgotten\n"; } else { if(!wifiJoin(a[0],a.size()>1?a[1]:""))throw Oops("could not join "+a[0]+". Check the password."); out+="Joined "+a[0]+"\n"; } }
  else if(c=="curl"){ need(1,"curl https://example.com"); string u=a[0]; if(u.find("://")==string::npos)u="https://"+u; out+=httpGet(u)+"\n"; }
  else if(c=="date")out+=shortDate("%a %d %b %Y %H:%M:%S")+"\n";
  else if(c=="timer"){ need(1,"timer 5"); double m=atof(a[0].c_str()); if(!(m>0&&m<=1440))throw Oops("usage: timer 5"); startTimer(lround(m*60)); out+="Rings in "+num(m)+" min\n"; }
  else if(c=="theme"){ if(a.empty()||(a[0]!="light"&&a[0]!="dark"))throw Oops("pick light or dark"); S.dark=a[0]=="dark"; saveSettings(); }
  else if(c=="bright"){ need(1,"bright 160"); int b=atoi(a[0].c_str()); if(b<10||b>255)throw Oops("pick 10 to 255"); S.bright=b; saveSettings(); M5.Display.setBrightness(b); }
  else if(c=="beep")beep(a.empty()?880:std::max(50,atoi(a[0].c_str())),200);
  else if(c=="battery"){ int b=M5.Power.getBatteryLevel(); out+=b<0?"No battery found\n":std::to_string(b)+"%\n"; }
  else if(c=="i2c"){
#if defined(CYD)
    out+="This board has no Port A\n";
#elif !defined(SIM)
    bool f[120]={}; M5.Ex_I2C.scanID(f); int n=0; for(int i=8;i<120;i++)if(f[i]){ char b[12]; snprintf(b,sizeof b,"0x%02X\n",i); out+=b; n++; } if(!n)out+="Nothing found on Port A\n";
#else
    out+="Nothing found on Port A\n";
#endif
  }
  else if(c=="free")out+="Memory free  "+std::to_string(freeRam()/1024)+" KB\nBiggest gap  "+std::to_string(bigRam()/1024)+" KB\nDisk used    "+std::to_string(diskUsed()/1024)+" of "+std::to_string(diskAll()/1024)+" KB\n";
  else if(c=="uptime"){ uint32_t s=millis()/1000; char b[40]; snprintf(b,sizeof b,"%u h %u min %u s\n",(unsigned)(s/3600),(unsigned)(s/60%60),(unsigned)(s%60)); out+=b; }
  else if(c=="env"){ for(auto&e:env)out+=e.first+"="+e.second+"\n"; }
  else if(c=="about")out+="openOS 1.4 for " BOARD "\n7 apps, 320 x 240 screen\n";
  else if(c=="clear")cleared=true;
  else if(c=="reboot"){
#ifndef SIM
    ESP.restart();
#endif
  }
  else { last=127; out+=c+": command not found. Type help.\n"; return 127; }
  return 0;
}

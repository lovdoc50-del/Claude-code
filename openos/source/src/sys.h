// What the hardware gives us: storage, time, settings, Wi-Fi. The simulator build swaps in a folder on the PC.
#pragma once
#ifdef CYD
#define LOWMEM
#define BOARD "yellow display"
#include "cyd.h"
#else
#define BOARD "M5Stack"
#include <M5Unified.h>
#endif
#include <string>
#include <vector>
#include <algorithm>
#include <functional>
#include <stdexcept>
#include <math.h>
#include <time.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
using std::string; using std::vector;
#ifndef SIM
#include <LittleFS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#define ROOT "/fs"
#else
#ifdef LOWMEM
#define ROOT "/tmp/openos-sim-low"
#else
#define ROOT "/tmp/openos-sim"
#endif
using lgfx::millis; using lgfx::delay; static long random(long n){ return rand()%n; }
#endif

struct Settings { int dark=0, bright=160, sound=1, tz=420, wall=0; string ssid, pass; bool clock=false; } S;

#ifndef SIM
static Preferences prefs;
static void loadSettings(){ prefs.begin("openos"); S.dark=prefs.getInt("dark",0); S.bright=prefs.getInt("bright",160); S.sound=prefs.getInt("sound",1); S.tz=prefs.getInt("tz",420); S.ssid=prefs.getString("ssid","").c_str(); S.pass=prefs.getString("pass","").c_str(); S.clock=prefs.getBool("clock",false); }
static void saveSettings(){ prefs.putInt("dark",S.dark); prefs.putInt("bright",S.bright); prefs.putInt("sound",S.sound); prefs.putInt("tz",S.tz); prefs.putString("ssid",S.ssid.c_str()); prefs.putString("pass",S.pass.c_str()); prefs.putBool("clock",S.clock); }
static bool mountDisk(){ return LittleFS.begin(true, ROOT); }
static size_t diskUsed(){ return LittleFS.usedBytes(); } static size_t diskAll(){ return LittleFS.totalBytes(); }
static size_t freeRam(){ return ESP.getFreeHeap(); } static size_t bigRam(){ return ESP.getMaxAllocHeap(); }
#else
static void loadSettings(){} static void saveSettings(){}
static bool mountDisk(){ mkdir(ROOT,0755); return true; }
static size_t diskUsed(){ return 40960; } static size_t diskAll(){ return 3538944; } static size_t freeRam(){ return 200000; } static size_t bigRam(){ return 100000; }
#endif

static void applyTz(){ char b[24]; int m=abs(S.tz); snprintf(b,sizeof b,"UTC%c%d:%02d",S.tz>=0?'-':'+',m/60,m%60); setenv("TZ",b,1); tzset(); }
static bool timeOk(){ return time(nullptr)>1700000000; }
static void setClock(time_t t){ timeval v={t,0}; settimeofday(&v,nullptr); 
#ifndef CYD
  if(M5.Rtc.isEnabled()){ struct tm g; gmtime_r(&t,&g); M5.Rtc.setDateTime(&g); }
#endif
  S.clock=true; saveSettings(); }

#ifdef CYD
static void clockFromChip(){} // no clock chip: the time comes from Wi-Fi
#else
static void clockFromChip(){ if(!S.clock||!M5.Rtc.isEnabled())return; auto d=M5.Rtc.getDateTime(); struct tm t={}; t.tm_year=d.date.year-1900; t.tm_mon=d.date.month-1; t.tm_mday=d.date.date; t.tm_hour=d.time.hours; t.tm_min=d.time.minutes; t.tm_sec=d.time.seconds; setenv("TZ","UTC0",1); tzset(); time_t v=mktime(&t); applyTz(); if(v>1700000000){ timeval tv={v,0}; settimeofday(&tv,nullptr); } }
#endif
static void beep(int f=880,int ms=60){ if(S.sound) M5.Speaker.tone(f,ms); }

/* ---- files: paths look like /home/a.txt and live under ROOT ---- */
struct Oops : std::runtime_error { using std::runtime_error::runtime_error; };
struct Entry { string name; bool dir; long size; };
static string real(const string&p){ return ROOT+(p=="/"?string(""):p); }
static bool isDir(const string&p){ struct stat s; return p=="/"||(stat(real(p).c_str(),&s)==0&&S_ISDIR(s.st_mode)); }
static bool isFile(const string&p){ struct stat s; return stat(real(p).c_str(),&s)==0&&!S_ISDIR(s.st_mode); }
static bool exists(const string&p){ return isDir(p)||isFile(p); }
static string dirOf(const string&p){ auto i=p.rfind('/'); return i==0||i==string::npos?"/":p.substr(0,i); }
static string baseOf(const string&p){ return p.substr(p.rfind('/')+1); }
static string join(const string&a,const string&b){ return a=="/"?"/"+b:a+"/"+b; }
static vector<Entry> listDir(const string&p){ vector<Entry> v; if(DIR*d=opendir(p=="/"?ROOT:real(p).c_str())){ while(auto e=readdir(d)){ string n=e->d_name; if(n=="."||n=="..")continue; struct stat s={}; stat(real(join(p,n)).c_str(),&s); v.push_back({n,S_ISDIR(s.st_mode),(long)s.st_size}); } closedir(d);} std::sort(v.begin(),v.end(),[](const Entry&a,const Entry&b){ return a.dir!=b.dir?a.dir:a.name<b.name; }); return v; }
static string readFile(const string&p,size_t max=65536){ if(isDir(p))throw Oops(baseOf(p)+": is a folder"); FILE*f=fopen(real(p).c_str(),"rb"); if(!f)throw Oops(p+": no such file"); string s; char b[512]; size_t n; while(s.size()<max&&(n=fread(b,1,sizeof b,f))>0)s.append(b,n); fclose(f); return s; }
static void writeFile(const string&p,const string&s,bool add=false){ if(isDir(p))throw Oops(p+": is a folder"); if(!isDir(dirOf(p)))throw Oops(dirOf(p)+": no such folder"); FILE*f=fopen(real(p).c_str(),add?"ab":"wb"); if(!f)throw Oops("can't write "+p); size_t n=fwrite(s.data(),1,s.size(),f); if(fclose(f)||n!=s.size())throw Oops("the disk is full"); }
static void makeDir(const string&p){ if(exists(p))throw Oops(p+": already exists"); if(!isDir(dirOf(p)))throw Oops(dirOf(p)+": no such folder"); if(mkdir(real(p).c_str(),0755))throw Oops("can't make "+p); }
static void removeAll(const string&p,int deep=0){ if(deep>12)return; if(isDir(p)){ for(auto&e:listDir(p))removeAll(join(p,e.name),deep+1); rmdir(real(p).c_str()); } else unlink(real(p).c_str()); }
static string normPath(string p,const string&cwd){ if(p.empty())return cwd; if(p[0]=='~')p="/home"+p.substr(1); if(p[0]!='/')p=join(cwd,p); vector<string> o; size_t i=0; while(i<p.size()){ auto j=p.find('/',i); if(j==string::npos)j=p.size(); string s=p.substr(i,j-i); if(s==".."){ if(!o.empty())o.pop_back(); } else if(!s.empty()&&s!=".")o.push_back(s); i=j+1; } string r; for(auto&s:o)r+="/"+s; return r.empty()?"/":r; }

/* ---- Wi-Fi ---- */
#ifndef SIM
static bool wifiUp(){ return WiFi.status()==WL_CONNECTED; }
static string wifiIp(){ return WiFi.localIP().toString().c_str(); }
static void syncTime(){ configTime(0,0,"pool.ntp.org","time.cloudflare.com","ntp.aliyun.com"); applyTz(); }
static void wifiStart(){ if(S.ssid.empty())return; WiFi.mode(WIFI_STA); WiFi.begin(S.ssid.c_str(),S.pass.c_str()); }
static bool wifiJoin(const string&s,const string&p){ WiFi.disconnect(); WiFi.mode(WIFI_STA); WiFi.begin(s.c_str(),p.c_str()); for(int i=0;i<60&&!wifiUp();i++)delay(250); if(!wifiUp())return false; S.ssid=s; S.pass=p; saveSettings(); syncTime(); return true; }
static vector<string> wifiScan(){ vector<string> v; WiFi.mode(WIFI_STA); int n=WiFi.scanNetworks(); for(int i=0;i<n;i++){ string s=WiFi.SSID(i).c_str(); if(!s.empty()&&std::find(v.begin(),v.end(),s)==v.end())v.push_back(s); } WiFi.scanDelete(); return v; }
static void wifiForget(){ WiFi.disconnect(true); S.ssid=S.pass=""; saveSettings(); }
static string httpGet(const string&u,size_t max=6000){ if(!wifiUp())throw Oops("not on Wi-Fi. Join one in Settings, or: wifi NAME PASSWORD"); esp_http_client_config_t c={}; c.url=u.c_str(); c.timeout_ms=10000; c.crt_bundle_attach=esp_crt_bundle_attach; c.user_agent="openOS"; auto h=esp_http_client_init(&c); if(!h)throw Oops("that address is not valid"); string s; esp_err_t e=esp_http_client_open(h,0); if(e==ESP_OK){ esp_http_client_fetch_headers(h); for(int i=0;i<4;i++){ int st=esp_http_client_get_status_code(h); if(st<300||st>399||esp_http_client_set_redirection(h)!=ESP_OK)break; esp_http_client_close(h); if((e=esp_http_client_open(h,0))!=ESP_OK)break; esp_http_client_fetch_headers(h);} char b[512]; int n; while(e==ESP_OK&&s.size()<max&&(n=esp_http_client_read(h,b,sizeof b))>0)s.append(b,n); } esp_http_client_cleanup(h); if(e!=ESP_OK)throw Oops("could not reach "+u); return s; }
#else
static bool simUp=false; static bool wifiUp(){ return simUp; } static string wifiIp(){ return "192.168.1.20"; } static void syncTime(){} static void wifiStart(){}
static bool wifiJoin(const string&s,const string&p){ if(p!="secret")return false; S.ssid=s; S.pass=p; return simUp=true; } static vector<string> wifiScan(){ return {"Home Wi-Fi","Cafe","Studio 5G"}; } static void wifiForget(){ simUp=false; S.ssid=""; }
static string httpGet(const string&u,size_t=6000){ if(!simUp)throw Oops("not on Wi-Fi. Join one in Settings, or: wifi NAME PASSWORD"); return "(simulated page)\n"; }
#endif

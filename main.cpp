#include <regex>
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <tlhelp32.h>
#include <bcrypt.h>
#include <mmsystem.h>
#include <windowsx.h>
#include <winhttp.h>
#include <shlobj.h>
#include <shellapi.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <algorithm>
using std::min; using std::max;
#include <objidl.h>
#include <gdiplus.h>
#include <mfplay.h>
#include <mfapi.h>
#include <mfidl.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <deque>
#include <functional>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <atomic>
using std::string; using std::wstring;

struct PPT_{ULONG Version;ULONG ControlMask;ULONG StateMask;};
static void noThrottle(HANDLE p){PPT_ t={1,1,0},t2={1,5,0};typedef BOOL(WINAPI*F)(HANDLE,int,LPVOID,DWORD);static F f=(F)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"SetProcessInformation");if(f){f(p,4,&t,sizeof t);f(p,4,&t2,sizeof t2);}}
static wstring W(const string& s){int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),0,0);wstring r(n,0);MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),&r[0],n);return r;}
static string U(const wstring& s){int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),0,0,0,0);string r(n,0);WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),&r[0],n,0,0);return r;}

struct J{
  string s; std::map<string,J> o; std::vector<J> a;
  const J& operator[](const char*k)const{static J e;auto i=o.find(k);return i==o.end()?e:i->second;}
};
static void ws(const char*&p){while(*p&&strchr(" \r\n\t,:",*p))p++;}
static string str(const char*&p){
  string r;p++;
  while(*p&&*p!='"'){
    if(*p=='\\'&&p[1]){p++;
      if(*p=='u'){auto hx=[&](){unsigned v=0;for(int i=0;i<4&&p[1];i++){char c=*++p;v=v*16+(c<='9'?c-'0':(c|32)-'a'+10);}return v;};
        wchar_t w[2]={(wchar_t)hx(),0};int n=1;
        if(w[0]>=0xD800&&w[0]<0xDC00&&p[1]=='\\'&&p[2]=='u'){p+=2;w[1]=(wchar_t)hx();n=2;}
        r+=U(wstring(w,n));}
      else r+=*p=='n'?'\n':*p=='t'?'\t':*p;
      p++;
    } else r+=*p++;
  }
  if(*p)p++;return r;
}
static J parse(const char*&p){
  J v;ws(p);
  if(*p=='{'){p++;ws(p);while(*p=='"'){string k=str(p);ws(p);v.o[k]=parse(p);ws(p);}if(*p)p++;}
  else if(*p=='['){p++;ws(p);while(*p&&*p!=']'){v.a.push_back(parse(p));ws(p);}if(*p)p++;}
  else if(*p=='"')v.s=str(p);
  else while(*p&&!strchr(",]}",*p))v.s+=*p++;
  return v;
}
static string Q(const string&s){string r="\"";for(unsigned char c:s){if(c=='"'||c=='\\'){r+='\\';r+=c;}else if(c>=32)r+=c;}return r+"\"";}

static int gPort; static string gSecret; static wstring gData,gDir; static HANDLE gProc;
static bool rpc(const string&method,const string&params,J&out){
  string body="{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"aria2."+method+"\",\"params\":[\"token:"+gSecret+"\""+(params.empty()?"":","+params)+"]}";
  bool ok=false;
  HINTERNET s=WinHttpOpen(L"Loader",WINHTTP_ACCESS_TYPE_NO_PROXY,0,0,0);
  HINTERNET c=s?WinHttpConnect(s,L"127.0.0.1",(INTERNET_PORT)gPort,0):0;
  HINTERNET r=c?WinHttpOpenRequest(c,L"POST",L"/jsonrpc",0,0,0,0):0;
  if(r){WinHttpSetTimeouts(r,2000,2000,4000,4000);
    if(WinHttpSendRequest(r,0,0,(void*)body.data(),(DWORD)body.size(),(DWORD)body.size(),0)&&WinHttpReceiveResponse(r,0)){
      string res;char buf[8192];DWORD n;while(WinHttpReadData(r,buf,sizeof buf,&n)&&n)res.append(buf,n);
      const char*p=res.c_str();J j=parse(p);if(j.o.count("result")){out=j["result"];ok=true;}else out=j["error"];}}
  if(r)WinHttpCloseHandle(r); if(c)WinHttpCloseHandle(c); if(s)WinHttpCloseHandle(s);
  return ok;
}

static int gLimit=0,gZoom=100;
static void loadSettings();
static HANDLE gTorIn=0,gTorOut=0,gTorProc=0;static std::mutex gTorMx;static bool gTorOn=false;
static string oneLine(const string&s){string o;for(unsigned char c:s)if(c>=32)o+=(char)c;return o;}
static wstring qa(const wstring&a){wstring o=L"\"";size_t bs=0;for(wchar_t c:a){if(c==L'\\'){bs++;continue;}if(c==L'"'){o.append(bs*2+1,L'\\');o+=c;}else{o.append(bs,L'\\');o+=c;}bs=0;}o.append(bs*2,L'\\');o+=L'"';return o;}
static string torCmd(const string&line){
  std::lock_guard<std::mutex>l(gTorMx);if(!gTorOn)return "ERR off";
  string d=line;for(auto&c:d)if(c=='\n'||c=='\r')c=' ';d+="\n";DWORD w=0;if(!WriteFile(gTorIn,d.data(),(DWORD)d.size(),&w,0)){gTorOn=false;return "ERR dead";}
  static string buf;
  for(;;){size_t e=buf.find('\n');if(e!=string::npos){string r=buf.substr(0,e);buf.erase(0,e+1);if(!r.empty()&&r.back()=='\r')r.pop_back();return r;}
    char t[8192];DWORD n=0;if(!ReadFile(gTorOut,t,sizeof t,&n,0)||!n){gTorOn=false;return "ERR dead";}buf.append(t,n);}
}
static bool torStart(HANDLE job){
  wchar_t me[MAX_PATH];GetModuleFileNameW(0,me,MAX_PATH);wstring exe=me;exe=exe.substr(0,exe.find_last_of(L'\\')+1)+L"vtd.exe";
  if(GetFileAttributesW(exe.c_str())==INVALID_FILE_ATTRIBUTES)return false;
  SECURITY_ATTRIBUTES sa={sizeof sa,0,TRUE};HANDLE inR=0,inW=0,outR=0,outW=0;
  if(!CreatePipe(&inR,&inW,&sa,0)||!CreatePipe(&outR,&outW,&sa,0))return false;
  SetHandleInformation(inW,HANDLE_FLAG_INHERIT,0);SetHandleInformation(outR,HANDLE_FLAG_INHERIT,0);
  STARTUPINFOW si={sizeof si};si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=inR;si.hStdOutput=outW;si.hStdError=outW;
  wstring cmd=L"\""+exe+L"\" \""+gData+L"\\lt\"";PROCESS_INFORMATION pi;
  BOOL ok=CreateProcessW(exe.c_str(),&cmd[0],0,0,TRUE,CREATE_NO_WINDOW|ABOVE_NORMAL_PRIORITY_CLASS,0,0,&si,&pi);if(ok)noThrottle(pi.hProcess);
  CloseHandle(inR);CloseHandle(outW);
  if(!ok){CloseHandle(inW);CloseHandle(outR);return false;}
  CloseHandle(pi.hThread);gTorProc=pi.hProcess;if(job)AssignProcessToJobObject(job,pi.hProcess);
  gTorIn=inW;gTorOut=outR;gTorOn=true;
  {long long lm=(long long)gLimit*1048576;std::thread([lm]{torCmd("limit\t"+std::to_string(lm)+"\t0");}).detach();}
  return true;
}
static std::atomic<bool> gExiting{false};
static void torQuit(){
  if(!gTorOn||!gTorProc)return;DWORD w=0;WriteFile(gTorIn,"quit\n",5,&w,0);WaitForSingleObject(gTorProc,6000);gTorOn=false;
}
static bool startEngine(){
  wchar_t*la=0;SHGetKnownFolderPath(FOLDERID_LocalAppData,0,0,&la);gData=wstring(la)+L"\\Loader";CoTaskMemFree(la);
  wchar_t*dl=0;SHGetKnownFolderPath(FOLDERID_Downloads,0,0,&dl);gDir=wstring(dl)+L"\\VTorrent";CoTaskMemFree(dl);CreateDirectoryW(gDir.c_str(),0);
  CreateDirectoryW(gData.c_str(),0);loadSettings();
  wstring exe=gData+L"\\aria2c.exe",ses=gData+L"\\session.txt";
  wchar_t me[MAX_PATH];GetModuleFileNameW(0,me,MAX_PATH);wstring near_=me;near_=near_.substr(0,near_.find_last_of(L'\\')+1)+L"aria2c.exe";
  HANDLE f;
  if(GetFileAttributesW(near_.c_str())!=INVALID_FILE_ATTRIBUTES)exe=near_;
  else{
  HRSRC rs=FindResourceW(0,MAKEINTRESOURCEW(101),RT_RCDATA);if(!rs)return false;
  void*d=LockResource(LoadResource(0,rs));DWORD sz=SizeofResource(0,rs),wr=0;
  f=CreateFileW(exe.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);
  if(f==INVALID_HANDLE_VALUE)return false;
  WriteFile(f,d,sz,&wr,0);CloseHandle(f);if(wr!=sz)return false;
  }
  if(GetFileAttributesW((gData+L"\\lt.flag").c_str())==INVALID_FILE_ATTRIBUTES){DeleteFileW(ses.c_str());f=CreateFileW((gData+L"\\lt.flag").c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(f!=INVALID_HANDLE_VALUE)CloseHandle(f);}
  f=CreateFileW(ses.c_str(),GENERIC_WRITE,0,0,OPEN_ALWAYS,0,0);CloseHandle(f);
  unsigned char rnd[18];HMODULE adv=LoadLibraryW(L"advapi32.dll");
  auto gen=(BOOLEAN(WINAPI*)(PVOID,ULONG))GetProcAddress(adv,"SystemFunction036");if(!gen||!gen(rnd,18))return false;
  for(int i=0;i<16;i++){char h[3];wsprintfA(h,"%02x",rnd[i]);gSecret+=h;}
  gPort=20000+(rnd[16]*256+rnd[17])%30000;
  wstring cmd=L"\""+exe+L"\" --no-conf --enable-rpc --rpc-listen-port="+std::to_wstring(gPort)+L" --rpc-secret="+W(gSecret)+
    L" --stop-with-process="+std::to_wstring(GetCurrentProcessId())+L" \"--input-file="+ses+L"\" \"--save-session="+ses+
    L"\" --save-session-interval=10 --continue=true --max-connection-per-server=64 --split=64 --min-split-size=1M --uri-selector=adaptive --max-concurrent-downloads=3 --disk-cache=128M --bt-max-peers=100 --bt-request-peer-speed-limit=20M --optimize-concurrent-downloads=true --piece-length=1M --lowest-speed-limit=0 --bt-save-metadata=false --socket-recv-buffer-size=4M --max-tries=20 --retry-wait=3 --connect-timeout=15 --timeout=30 --max-file-not-found=5 --http-accept-gzip=false \"--user-agent=Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/140.0 Safari/537.36\""
    L" --bt-tracker=udp://tracker.opentrackr.org:1337/announce,udp://open.stealth.si:80/announce,udp://tracker.torrent.eu.org:451/announce,udp://exodus.desync.com:6969/announce,udp://open.demonii.com:1337/announce,udp://tracker.tiny-vps.com:6969/announce,udp://explodie.org:6969/announce,udp://tracker.moeking.me:6969/announce,udp://opentracker.io:6969/announce --bt-tracker-connect-timeout=10 --bt-tracker-timeout=15 --enable-dht6=true --dht-entry-point6=dht.transmissionbt.com:6881 --enable-dht=true --enable-peer-exchange=true --bt-enable-lpd=true --dht-entry-point=router.bittorrent.com:6881"
    L" \"--dht-file-path="+gData+L"\\dht.dat\" --rpc-max-request-size=32M --follow-torrent=mem"
    L" --max-overall-download-limit="+std::to_wstring(gLimit)+L"M"
    L" --check-integrity=false"
    L" --seed-time=0 --bt-save-metadata=false --rpc-save-upload-metadata=false --file-allocation=none --check-certificate=true \"--dir="+gDir+L"\"";
  STARTUPINFOW si={sizeof si};PROCESS_INFORMATION pi;
  if(!CreateProcessW(exe.c_str(),&cmd[0],0,0,FALSE,CREATE_NO_WINDOW|ABOVE_NORMAL_PRIORITY_CLASS,0,0,&si,&pi))return false;noThrottle(pi.hProcess);
  CloseHandle(pi.hThread);gProc=pi.hProcess;
  HANDLE job=CreateJobObjectW(0,0);
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION li={};li.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  if(job&&SetInformationJobObject(job,JobObjectExtendedLimitInformation,&li,sizeof li))AssignProcessToJobObject(job,gProc);
  wstring old=wstring(me);old=old.substr(0,old.find_last_of(L'\\')+1)+L"aria2c_old.exe";
  if(GetFileAttributesW(old.c_str())!=INVALID_FILE_ATTRIBUTES){
    wstring c2=cmd;const wstring a=L"--max-connection-per-server=64 --split=64";size_t q=c2.find(a);if(q!=wstring::npos)c2.replace(q,a.size(),L"--max-connection-per-server=16 --split=16");
    q=c2.find(exe);if(q!=wstring::npos)c2.replace(q,exe.size(),old);
    HANDLE first=gProc;
    std::thread([first,old,c2,job]()mutable{
      if(WaitForSingleObject(first,1500)!=WAIT_OBJECT_0)return;
      STARTUPINFOW s2={sizeof s2};PROCESS_INFORMATION p2;
      if(!CreateProcessW(old.c_str(),&c2[0],0,0,FALSE,CREATE_NO_WINDOW|ABOVE_NORMAL_PRIORITY_CLASS,0,0,&s2,&p2))return;
      noThrottle(p2.hProcess);CloseHandle(p2.hThread);if(job)AssignProcessToJobObject(job,p2.hProcess);gProc=p2.hProcess;
    }).detach();
  }
  torStart(job);return true;
}

struct Item{string gid,status,name,err,note,path,dir;std::vector<string>files;std::vector<long long>flen;bool bt=false;long long total=0,done=0,speed=0;int peers=0;};
static std::vector<Item> gItems;static std::mutex gMx;static std::atomic<bool>gRun{true};
static HWND gWnd,gEdit;static float S=1,gDpi=1;static int gScroll=0;static HFONT fTitle,fText,fSmall,fSec,fNav;
static int P(int v){return (int)(v*S);}
static std::set<string>gHidden;
static wstring torDir(){return gData+L"\\torrents\\";}
static void writeFile(const wstring&p,const string&d){HANDLE f=CreateFileW(p.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(f==INVALID_HANDLE_VALUE)return;DWORD n;WriteFile(f,d.data(),(DWORD)d.size(),&n,0);CloseHandle(f);}
static string readFile(const wstring&p){HANDLE f=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return "";DWORD n=GetFileSize(f,0),rd=0;string d(n,0);if(n)ReadFile(f,&d[0],n,&rd,0);CloseHandle(f);d.resize(rd);return d;}
static void forget(const string&gid){wstring b=torDir()+W(gid);DeleteFileW((b+L".torrent").c_str());DeleteFileW((b+L".dir").c_str());DeleteFileW((b+L".paused").c_str());}
static std::mutex gTombMx;
static std::set<string> tombLoad(){std::set<string>t;string b=readFile(gData+L"\\tomb.txt");for(size_t a=0,e;(e=b.find('\n',a))!=string::npos;a=e+1){string l=b.substr(a,e-a);if(!l.empty())t.insert(l);}return t;}
static void tombSave(const std::set<string>&t){string o;int n=0;for(auto&x:t){if(n++>400)break;o+=x+"\n";}writeFile(gData+L"\\tomb.txt",o);}
static void tombAdd(const string&k){if(k.empty())return;std::lock_guard<std::mutex>l(gTombMx);auto t=tombLoad();t.insert(k);tombSave(t);}
static void tombDel(const string&k){std::lock_guard<std::mutex>l(gTombMx);auto t=tombLoad();if(t.erase(k))tombSave(t);}
static void tombSweep(){
  std::set<string>t;{std::lock_guard<std::mutex>l(gTombMx);t=tombLoad();}if(t.empty())return;bool ch=false;
  for(int pass=0;pass<3;pass++){J r;bool ok=pass==0?rpc("tellActive","[\"gid\",\"files\"]",r):rpc(pass==1?"tellWaiting":"tellStopped","0,300,[\"gid\",\"files\"]",r);if(!ok)continue;
    for(auto&x:r.a){const J&f=x["files"];if(f.a.empty())continue;const J&u=f.a[0]["uris"];if(u.a.empty())continue;if(t.count(u.a[0]["uri"].s)){string g=x["gid"].s;J z;rpc("forceRemove",Q(g),z);rpc("removeDownloadResult",Q(g),z);ch=true;}}}
  if(gTorOn){string r=torCmd("list");if(!r.empty()&&r[0]=='['){const char*p=r.c_str();J j=parse(p);for(auto&x:j.a){string id=x["id"].s;if(t.count(id)){torCmd("remove\t"+id+"\t0");ch=true;}}}}
  if(ch){J z;rpc("saveSession","",z);}
}
static void restoreTorrents();
static std::set<wstring>gCtl;
static wstring controlFile(const J&x){
  string p=x["bittorrent"]["info"]["name"].s;
  if(!p.empty())p=x["dir"].s+"/"+p;else if(!x["files"].a.empty())p=x["files"].a[0]["path"].s;
  if(p.empty())return L"";
  wstring w=W(p+".aria2");for(auto&c:w)if(c==L'/')c=L'\\';return w;
}
static void hideFile(const wstring&p){DWORD a=GetFileAttributesW(p.c_str());if(a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_HIDDEN))SetFileAttributesW(p.c_str(),a|FILE_ATTRIBUTE_HIDDEN);}
static std::map<string,std::pair<string,ULONGLONG>>gPend;
static bool gRu=false,gNotify=true,gAuto=false,gSubs=false;
static const int kLimits[]={0,1,2,5,10,25};
static const wchar_t*tr(const wchar_t*en,const wchar_t*ru){return gRu?ru:en;}
static std::vector<string>gHeld;static std::recursive_mutex gHeldMx;
static bool isHeld(const string&id){std::lock_guard<std::recursive_mutex>g(gHeldMx);for(auto&x:gHeld)if(x==id)return true;return false;}
static void saveHeld(){string t;for(auto&x:gHeld)t+=x+"\n";writeFile(gData+L"\\held.txt",t);}
static void unhold(const string&id){std::lock_guard<std::recursive_mutex>g(gHeldMx);for(size_t k=0;k<gHeld.size();k++)if(gHeld[k]==id){gHeld.erase(gHeld.begin()+k);saveHeld();break;}}
static std::map<string,string>gNames;
static void loadNames(){string t=readFile(gData+L"\\names.txt");for(size_t a=0,b;(b=t.find('\n',a))!=string::npos;a=b+1){string l=t.substr(a,b-a);size_t k=l.find('\t');if(k!=string::npos)gNames[l.substr(0,k)]=l.substr(k+1);}}
static bool keepName(const string&gid,const string&name){
  if(gid.empty()||name.empty()||gNames[gid]==name)return false;gNames[gid]=name;return true;}
static void saveNames(){string t;for(auto&q:gNames)if(!q.second.empty())t+=q.first+"\t"+q.second+"\n";writeFile(gData+L"\\names.txt",t);}
static std::mutex gFoundMx;static std::map<string,string>gFound;static std::set<string>gTried;
static string anyToUtf8(const string&b){
  if(b.empty())return b;
  if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,b.data(),(int)b.size(),0,0))return b;
  int n=MultiByteToWideChar(1251,0,b.data(),(int)b.size(),0,0);wstring w(n,0);MultiByteToWideChar(1251,0,b.data(),(int)b.size(),&w[0],n);return U(w);
}
static string unescape(const string&s){string o;for(size_t k=0;k<s.size();k++){if(s[k]=='%'&&k+2<s.size()&&isxdigit((unsigned char)s[k+1])&&isxdigit((unsigned char)s[k+2])){o+=(char)strtol(s.substr(k+1,2).c_str(),0,16);k+=2;}else o+=s[k];}return o;}
static string torrentName(const string&d){
  for(const char*key:{"10:name.utf-8","4:name"}){size_t a=d.find(key);if(a==string::npos)continue;a+=strlen(key);
    size_t c=d.find(':',a);if(c==string::npos||c-a>6)continue;int n=atoi(d.substr(a,c-a).c_str());
    if(n>0&&n<1000&&c+1+n<=d.size())return anyToUtf8(d.substr(c+1,n));}
  return "";
}
static string headerName(const wstring&h){
  string raw;for(wchar_t c:h)raw+=(char)(c&255);
  string low=raw;for(auto&c:low)c=(char)tolower((unsigned char)c);
  size_t a=low.find("filename*=");
  if(a!=string::npos){size_t q=raw.find("''",a);if(q!=string::npos){size_t e=raw.find(';',q+2);return anyToUtf8(unescape(raw.substr(q+2,e==string::npos?string::npos:e-q-2)));}}
  a=low.find("filename=");if(a==string::npos)return "";a+=9;
  size_t e;if(a<raw.size()&&raw[a]=='"'){a++;e=raw.find('"',a);}else e=raw.find(';',a);
  return anyToUtf8(unescape(raw.substr(a,e==string::npos?string::npos:e-a)));
}
static string askName(const string&url){
  wstring u=W(url);wchar_t host[256],path[4096],extra[4096];
  URL_COMPONENTS p={sizeof p};p.lpszHostName=host;p.dwHostNameLength=256;p.lpszUrlPath=path;p.dwUrlPathLength=4096;p.lpszExtraInfo=extra;p.dwExtraInfoLength=4096;
  if(!WinHttpCrackUrl(u.c_str(),0,0,&p))return "";
  string name;
  HINTERNET ses=WinHttpOpen(L"Mozilla/5.0",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,0,0,0);
  HINTERNET con=ses?WinHttpConnect(ses,host,p.nPort,0):0;
  HINTERNET req=con?WinHttpOpenRequest(con,L"GET",(wstring(path)+extra).c_str(),0,0,0,p.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0):0;
  if(req){WinHttpSetTimeouts(req,5000,5000,8000,8000);
    DWORD code=0,cs=sizeof code;
    if(WinHttpSendRequest(req,0,0,0,0,0,0)&&WinHttpReceiveResponse(req,0)&&WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&code,&cs,0)&&code==200){
      wchar_t cd[2048];DWORD len=sizeof cd;string fromHeader;
      if(WinHttpQueryHeaders(req,WINHTTP_QUERY_CONTENT_DISPOSITION,0,cd,&len,0))fromHeader=headerName(cd);
      string body;char buf[8192];DWORD n;
      while(body.size()<4u*1024*1024&&WinHttpReadData(req,buf,sizeof buf,&n)&&n){body.append(buf,n);if(body[0]!='d')break;}
      if(!body.empty()&&body[0]=='d')name=torrentName(body);
      if(name.empty())name=fromHeader;
    }}
  if(req)WinHttpCloseHandle(req);if(con)WinHttpCloseHandle(con);if(ses)WinHttpCloseHandle(ses);
  for(auto&c:name)if((unsigned char)c<32)c=' ';
  return name;
}
static void findName(const string&gid,const string&url){
  if(url.compare(0,4,"http")||!gTried.insert(gid).second)return;
  std::thread([gid,url]{string n=askName(url);if(!n.empty()){std::lock_guard<std::mutex>l(gFoundMx);gFound[gid]=n;}}).detach();
}
static bool isTor(const string&id){return id.size()==40;}
static std::mutex gInfoMx;static string gInfoId;static J gInfo;static wstring gInfoName;static int gInfoScroll=0,gInfoMax=0;static double gInfoTarget=0,gInfoPosD=0;static std::set<string>gOpen;
static std::vector<double>gGraph;static string gGraphId;
static void pushGraph(const string&id,double v){if(gGraphId!=id){gGraph.clear();gGraphId=id;}gGraph.push_back(v);if(gGraph.size()>90)gGraph.erase(gGraph.begin());}
static void fetchInfo(){
  string id;{std::lock_guard<std::mutex>l(gInfoMx);id=gInfoId;}
  if(id.empty())return;J r;
  if(isTor(id)){string t=torCmd("info\t"+id);if(!t.empty()&&t[0]=='{'){const char*p=t.c_str();J j=parse(p);std::lock_guard<std::mutex>l(gInfoMx);if(gInfoId==id){gInfo=j;pushGraph(id,(double)_atoi64(j["downloadSpeed"].s.c_str()));}}return;}
  if(rpc("tellStatus",Q(id)+",[\"status\",\"totalLength\",\"completedLength\",\"downloadSpeed\",\"uploadSpeed\",\"numSeeders\",\"connections\",\"dir\",\"files\",\"bittorrent\"]",r)){
    std::lock_guard<std::mutex>l(gInfoMx);if(gInfoId==id){gInfo=r;pushGraph(id,(double)_atoi64(r["downloadSpeed"].s.c_str()));}}
}
struct YtJob{string id,url,title,fmt,base,status="paused",err,note;bool audio=false,stopping=false,list=false;int idx=0,n=0;long long total=0,done=0,speed=0,expected=0;wstring dir;HANDLE proc=0,job=0;int gen=0;};
static std::vector<YtJob>gYt;static std::mutex gYtMx,gYtUpd;static std::atomic<int>gYtSeq{0};
struct YtOpt{wstring label,tag;long long size=0;int height=0;bool audio=false;};
static std::function<void()>gYtPend;static std::mutex gYtUiMx;static string gYtUrl,gYtBase;static wstring gYtTitle,gYtSub,gYtErr;static bool gYtLoading=false;static std::vector<YtOpt>gYtOpts;static int gYtToken=0;
static std::vector<string>gYtLangs;static int gYtLang=-1;static bool gYtPl=false;static int gYtN=0;
static bool isPlaylistUrl(const string&u){return u.find("list=")!=string::npos&&(u.find("/playlist")!=string::npos||u.find("v=")==string::npos)&&u.find("youtu.be/")==string::npos;}
static bool isYt(const string&id){return id.compare(0,2,"yt")==0;}
static void ytAppend(std::vector<Item>&out);static void ytLoad();
static void ytPause(const string&id);static void ytResume(const string&id);static void ytRemove(const string&id,bool withFiles);
static void openYt(const string&url);static void closeYt();static void startYt(int idx);
static bool isYoutubeUrl(wstring s){
  for(auto&c:s)c=(wchar_t)towlower(c);
  size_t a=s.compare(0,8,L"https://")==0?8:s.compare(0,7,L"http://")==0?7:0;
  size_t e=s.find_first_of(L"/?#",a);wstring host=s.substr(a,e==wstring::npos?wstring::npos:e-a);
  if(host==L"youtu.be"||host==L"www.youtu.be")return true;
  return host==L"youtube.com"||(host.size()>12&&host.compare(host.size()-12,12,L".youtube.com")==0);
}
static void fail(const wstring&t);
static void scanAsync(const string&path,const string&name);
static bool sparsify(const string&p,long long len){
  wstring w=W(p);for(auto&c:w)if(c==L'/')c=L'\\';
  HANDLE h=CreateFileW(w.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,0,OPEN_EXISTING,0,0);
  if(h==INVALID_HANDLE_VALUE)return false;
  DWORD n=0;bool ok=DeviceIoControl(h,FSCTL_SET_SPARSE,0,0,0,0,&n,0)!=0;
  LARGE_INTEGER sz={};GetFileSizeEx(h,&sz);
  if(ok&&sz.QuadPart<len){LARGE_INTEGER to;to.QuadPart=len;SetFilePointerEx(h,to,0,FILE_BEGIN);SetEndOfFile(h);}
  CloseHandle(h);return ok;
}
static std::atomic<long long>gMonthBytes{0};static std::atomic<int>gMonthKey{0};
static int curMonth(){SYSTEMTIME t;GetLocalTime(&t);return t.wYear*100+t.wMonth;}
static void statsAdd(const std::vector<Item>&v){
  static std::map<string,long long>last;static std::map<string,ULONGLONG>seenAt;static bool dirty=false;static ULONGLONG saved=0;
  int mk=curMonth();if(gMonthKey!=mk){gMonthKey=mk;gMonthBytes=0;dirty=true;}
  for(auto&i:v){auto q=last.find(i.gid);bool chk=!i.note.compare(0,4,"chk:");
    ULONGLONG now=GetTickCount64();if(q!=last.end()&&!chk&&i.speed>0&&i.done>q->second){long long cap=(long long)(i.speed*((now-seenAt[i.gid])/1000.0+1.0));gMonthBytes+=std::min(i.done-q->second,cap);dirty=true;}
    last[i.gid]=i.done;seenAt[i.gid]=now;}
  if(dirty&&GetTickCount64()-saved>10000){saved=GetTickCount64();dirty=false;writeFile(gData+L"\\stats2.txt",std::to_string(gMonthKey.load())+" "+std::to_string(gMonthBytes.load()));}
}
static std::vector<string>gOrder;
static std::set<string>gPinned;
static void applyOrder(std::vector<Item>&v){
  if(gOrder.empty()&&gPinned.empty())return;std::map<string,int>pos;for(size_t k=0;k<gOrder.size();k++)pos[gOrder[k]]=(int)k;
  std::stable_sort(v.begin(),v.end(),[&](const Item&a,const Item&b){auto x=pos.find(a.gid),y=pos.find(b.gid);int p=x==pos.end()?1<<30:x->second,q=y==pos.end()?1<<30:y->second;bool pa=gPinned.count(a.gid)>0,pb=gPinned.count(b.gid)>0;if(pa!=pb)return pa;return p<q;});
}
static wstring etaText(long long t){
  auto n=[](long long v){return std::to_wstring(v);};
  if(t>=365LL*86400)return tr(L"more than a year left",L"ост. больше года");
  if(t>=86400)return tr(L"",L"ост. ")+n(t/86400)+tr(L" d ",L" дн ")+n(t%86400/3600)+tr(L" h left",L" ч");
  if(t>=3600)return tr(L"",L"ост. ")+n(t/3600)+tr(L" h ",L" ч ")+n(t%3600/60)+tr(L" min left",L" мин");
  if(t>=60)return tr(L"",L"ост. ")+n(t/60)+tr(L" min ",L" мин ")+n(t%60)+tr(L" s left",L" с");
  return tr(L"",L"ост. ")+n(t)+tr(L" s left",L" с");
}
static bool netProbe(const wchar_t*host,const wchar_t*path,bool tls){
  HINTERNET ses=WinHttpOpen(L"Mozilla/5.0",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,0,0,0);if(!ses)return false;WinHttpSetTimeouts(ses,3000,3000,3000,3000);
  HINTERNET c=WinHttpConnect(ses,host,tls?INTERNET_DEFAULT_HTTPS_PORT:INTERNET_DEFAULT_HTTP_PORT,0);bool ok=false;
  HINTERNET r=c?WinHttpOpenRequest(c,L"GET",path,0,0,0,tls?WINHTTP_FLAG_SECURE:0):0;
  if(r&&WinHttpSendRequest(r,0,0,0,0,0,0)&&WinHttpReceiveResponse(r,0)){DWORD st=0,sl=sizeof st;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&st,&sl,0);ok=st>=200&&st<400;}
  if(r)WinHttpCloseHandle(r);if(c)WinHttpCloseHandle(c);WinHttpCloseHandle(ses);return ok;}
static bool netOk(){return netProbe(L"www.msftconnecttest.com",L"/connecttest.txt",false)||netProbe(L"www.gstatic.com",L"/generate_204",true)||netProbe(L"one.one.one.one",L"/",true);}
static std::map<string,string>gTorSeen;static bool gTorFirst=true;static std::map<string,std::pair<string,ULONGLONG>>gTorPend;static std::mutex gTorPendMx;
static wstring human(long long b);
static wstring noSpaceText(unsigned long long need,unsigned long long room){return wstring(tr(L"Not enough disk space: need ",L"Нет места на диске: нужно "))+human((long long)need)+tr(L", free ",L", свободно ")+human((long long)room);}
static void torAppend(std::vector<Item>&out){
  static std::map<string,ULONGLONG>noSpace;
  if(!gTorOn)return;string r=torCmd("list");if(r.empty()||r[0]!='[')return;const char*p=r.c_str();J j=parse(p);
  ULARGE_INTEGER av={};bool haveSpace=GetDiskFreeSpaceExW(gDir.c_str(),&av,0,0)!=0;unsigned long long keep=100ull<<20,room=av.QuadPart>keep?av.QuadPart-keep:0;
  for(auto&x:j.a){
    Item i;i.gid=x["id"].s;i.status=x["st"].s;i.name=x["name"].s;i.err=x["err"].s;i.total=_atoi64(x["total"].s.c_str());i.done=_atoi64(x["done"].s.c_str());
    i.speed=_atoi64(x["dl"].s.c_str());i.peers=atoi(x["peers"].s.c_str());{int ck=x["chk"].s.empty()?-1:atoi(x["chk"].s.c_str());if(ck>=0)i.note="chk:"+std::to_string(ck);}i.dir=x["dir"].s;for(auto&c:i.dir)if(c=='\\')c='/';i.bt=true;
    if(x["meta"].s!="true"&&(i.name.empty()||i.name==i.gid))i.name=U(tr(L"Getting torrent info…",L"Получение данных торрента…"));
    i.path=i.dir+"/"+i.name;
    {std::lock_guard<std::mutex>l(gMx);if(gHidden.count(i.gid))continue;}
    {std::lock_guard<std::mutex>lp(gTorPendMx);auto pq=gTorPend.find(i.gid);
      if(pq!=gTorPend.end()){if(GetTickCount64()>pq->second.second||i.status==pq->second.first)gTorPend.erase(pq);else{i.status=pq->second.first;i.speed=0;}}}
    auto q=gTorSeen.find(i.gid);
    if(i.status=="complete"&&!gTorFirst&&(q==gTorSeen.end()||q->second!="complete")){PostMessageW(gWnd,WM_APP+5,0,(LPARAM)new wstring(W(i.name)));scanAsync(i.path,i.name);}
    gTorSeen[i.gid]=i.status;
    {ULARGE_INTEGER iv={};wstring dd=::W(i.dir);unsigned long long rm=room;bool hs=haveSpace;if(!dd.empty()&&GetDiskFreeSpaceExW(dd.c_str(),&iv,0,0)){hs=true;rm=iv.QuadPart>keep?iv.QuadPart-keep:0;}
      unsigned long long need=i.total>i.done?(unsigned long long)(i.total-i.done):0;bool full=hs&&need>rm;
      if(full&&i.status=="active"){torCmd("pause\t"+i.gid);i.status="paused";i.speed=0;ULONGLONG&at=noSpace[i.gid];if(!at||GetTickCount64()-at>5000){at=GetTickCount64();fail(noSpaceText(need,rm));}}
      if(full&&i.status=="paused"&&noSpace.count(i.gid))i.note="nospace:"+std::to_string(need)+":"+std::to_string(rm);else if(!full)noSpace.erase(i.gid);}
    out.push_back(i);}
  gTorFirst=false;
}
static void poll(){
  {string t=readFile(gData+L"\\stats2.txt");int k=0;long long b=0;if(sscanf(t.c_str(),"%d %lld",&k,&b)==2&&k==curMonth()){gMonthKey=k;gMonthBytes=b;}else gMonthKey=curMonth();}
  {string t=readFile(gData+L"\\pinned.txt");std::lock_guard<std::mutex>l(gMx);for(size_t a=0,b;(b=t.find('\n',a))!=string::npos;a=b+1)gPinned.insert(t.substr(a,b-a));}
  {string t=readFile(gData+L"\\order.txt");std::lock_guard<std::mutex>l(gMx);for(size_t a=0,b;(b=t.find('\n',a))!=string::npos;a=b+1)gOrder.push_back(t.substr(a,b-a));}
  const string keys="[\"gid\",\"status\",\"totalLength\",\"completedLength\",\"downloadSpeed\",\"errorMessage\",\"files\",\"bittorrent\",\"followedBy\",\"following\",\"dir\",\"infoHash\"]";
  loadNames();ytLoad();
  restoreTorrents();tombSweep();
  {string t=readFile(gData+L"\\held.txt");std::lock_guard<std::mutex>l(gMx);for(size_t a=0,b;(b=t.find('\n',a))!=string::npos;a=b+1)gHeld.push_back(t.substr(a,b-a));}
  std::map<string,string>seen;bool first=true,legacy=true;
  while(gRun){
    {std::lock_guard<std::mutex>l(gFoundMx);bool changed=false;for(auto&q:gFound)if(keepName(q.first,q.second))changed=true;gFound.clear();if(changed)saveNames();}
    fetchInfo();
    std::vector<Item>v;J r;bool ok=true;
    const char*m[3]={"tellActive","tellWaiting","tellStopped"};
    for(int k=0;k<3;k++){
      if(!rpc(m[k],(k?"0,100,":"")+keys,r)){ok=false;break;}
      for(auto&x:r.a){
        if(!x["followedBy"].a.empty())continue;
        {string id=x["gid"].s,st=x["status"].s;bool hid;{std::lock_guard<std::mutex>l(gMx);hid=gHidden.count(id)>0;}
         wstring cf=controlFile(x);if(!cf.empty()){if(st=="removed"){DeleteFileW(cf.c_str());gCtl.erase(cf);}else{gCtl.insert(cf);hideFile(cf);}}
         if(hid||st=="removed"){if(st=="removed"||st=="complete"||st=="error"){J z;rpc("removeDownloadResult",Q(id),z);}continue;}}
        Item i;i.gid=x["gid"].s;i.status=x["status"].s;i.err=x["errorMessage"].s;
        i.total=_atoi64(x["totalLength"].s.c_str());i.done=_atoi64(x["completedLength"].s.c_str());i.speed=_atoi64(x["downloadSpeed"].s.c_str());i.peers=atoi(x["connections"].s.c_str());
        i.name=x["bittorrent"]["info"]["name"].s;
        i.dir=x["dir"].s;i.bt=!x["bittorrent"]["info"]["name"].s.empty();
        if(gTorOn&&i.bt&&(i.status=="active"||i.status=="waiting"||i.status=="paused")){
          string ih=x["infoHash"].s;J z;if(ih.size()==40){string rr=torCmd("add_magnet\tmagnet:?xt=urn:btih:"+ih+"\t"+(i.dir.empty()?U(gDir):i.dir));if(!rr.compare(0,2,"OK")||!rr.compare(0,3,"DUP")){rpc("forceRemove",Q(i.gid),z);rpc("removeDownloadResult",Q(i.gid),z);}}
          continue;}
        for(auto&fl:x["files"].a)if(!fl["path"].s.empty()){i.files.push_back(fl["path"].s);i.flen.push_back(_atoi64(fl["length"].s.c_str()));}
        if(!i.name.empty())i.path=i.dir+"/"+i.name;else if(!x["files"].a.empty())i.path=x["files"].a[0]["path"].s;
        if(i.name.empty()&&!x["files"].a.empty()){const J&f=x["files"].a[0];i.name=f["path"].s;
          if(i.name.empty()&&!f["uris"].a.empty())i.name=f["uris"].a[0]["uri"].s;
          if(i.name.compare(0,7,"magnet:")){size_t p=i.name.find_last_of("/\\");if(p!=string::npos&&p+1<i.name.size())i.name=i.name.substr(p+1);}}
        if(i.status=="complete")forget(i.gid);
        if(i.status=="error"&&i.err.find("already registered")!=string::npos){
          static std::set<string>told;if(told.insert(i.gid).second)PostMessageW(gWnd,WM_APP+3,0,(LPARAM)new wstring(tr(L"This file is already downloading.",L"Этот файл уже скачивается.")));
          J z;forget(i.gid);rpc("removeDownloadResult",Q(i.gid),z);continue;}
        {bool real=!i.path.empty()&&i.name.compare(0,10,"[METADATA]")&&i.name.compare(0,7,"magnet:");
          if(!x["bittorrent"]["info"]["name"].s.empty()||(real&&i.name.find("index.php")==string::npos)){
            bool changed=keepName(i.gid,i.name);if(keepName(x["following"].s,i.name))changed=true;if(changed)saveNames();}
          else{auto q=gNames.find(i.gid);
            if((q==gNames.end()||q->second.empty())&&!x["files"].a.empty()&&!x["files"].a[0]["uris"].a.empty())findName(i.gid,x["files"].a[0]["uris"].a[0]["uri"].s);
            if(q!=gNames.end()&&!q->second.empty())i.name=q->second;
            else if(!i.name.compare(0,7,"magnet:")){size_t a=i.name.find("dn=");if(a!=string::npos){string n=i.name.substr(a+3,i.name.find('&',a)==string::npos?string::npos:i.name.find('&',a)-a-3),o;
                for(size_t k=0;k<n.size();k++){if(n[k]=='%'&&k+2<n.size()){o+=(char)strtol(n.substr(k+1,2).c_str(),0,16);k+=2;}else o+=n[k]=='+'?' ':n[k];}
                if(!o.empty())i.name=o;}}}}
        v.push_back(i);
      }
    }
    if(ok){
      int finished=0,others=0;
      {std::lock_guard<std::mutex>l(gMx);
        for(auto&i:v){auto q=seen.find(i.gid);
          if(i.status=="complete"&&(q==seen.end()?!first:q->second!="complete"))finished++;
          if(!isHeld(i.gid)&&(i.status=="active"||i.status=="waiting"||(i.status=="paused"&&!gPend.count(i.gid))))others++;}}
      if(!first){
        std::vector<string>start;
        {std::lock_guard<std::mutex>l(gMx);
          std::lock_guard<std::recursive_mutex>g(gHeldMx);int want=finished?finished:(others==0?1:0);
          for(size_t k=0;k<gHeld.size()&&want>0;){
            bool here=false,ready=false;for(auto&i:v)if(i.gid==gHeld[k]){here=true;ready=i.status=="paused";}
            if(!here){gHeld.erase(gHeld.begin()+k);saveHeld();continue;}
            if(!ready){k++;continue;}
            start.push_back(gHeld[k]);gPend[gHeld[k]]={"waiting",GetTickCount64()+8000};gHeld.erase(gHeld.begin()+k);saveHeld();want--;}}
        for(auto&id:start){J z;DeleteFileW((torDir()+W(id)+L".paused").c_str());rpc("unpause",Q(id),z);rpc("saveSession","",z);}
      }
      for(auto&i:v){auto q=seen.find(i.gid);
        if(i.status=="complete"&&(q==seen.end()?!first:q->second!="complete")){PostMessageW(gWnd,WM_APP+5,0,(LPARAM)new wstring(W(i.name)));scanAsync(i.path,i.name);}
        seen[i.gid]=i.status;}first=false;}
    if(ok)legacy=false;
    static std::vector<Item>kept;if(ok)kept=v;else for(auto&i:kept)i.speed=0;
    std::vector<Item>tv;torAppend(tv);
    {{std::lock_guard<std::mutex>l(gMx);gItems.clear();for(auto&i:kept){if(gHidden.count(i.gid))continue;auto q=gPend.find(i.gid);
        if(q!=gPend.end()){if(GetTickCount64()>q->second.second||i.status==q->second.first||i.status=="complete"||i.status=="error")gPend.erase(q);else{i.status=q->second.first;i.speed=0;}}
        gItems.push_back(i);}for(auto&i:tv)gItems.push_back(i);ytAppend(gItems);gItems.erase(std::remove_if(gItems.begin(),gItems.end(),[](const Item&q){return gHidden.count(q.gid)>0;}),gItems.end());applyOrder(gItems);bool anyAct=false;for(auto&i:gItems)if(i.status=="active")anyAct=true;SetThreadExecutionState(ES_CONTINUOUS|(anyAct?ES_SYSTEM_REQUIRED:0));}InvalidateRect(gWnd,0,FALSE);
      {std::vector<Item>cp;{std::lock_guard<std::mutex>l(gMx);cp=gItems;}statsAdd(cp);}
      {static std::set<string>sp;for(auto&i:v)if(i.bt&&i.status=="active")for(size_t k=0;k<i.files.size()&&k<i.flen.size();k++)
        if(i.flen[k]>0&&!sp.count(i.files[k])&&sparsify(i.files[k],i.flen[k]))sp.insert(i.files[k]);}
      {ULARGE_INTEGER av={};if(GetDiskFreeSpaceExW(gDir.c_str(),&av,0,0)){unsigned long long keep=100ull<<20,room=av.QuadPart>keep?av.QuadPart-keep:0;std::vector<string>low;
        for(auto&i:v)if(i.status=="active"&&i.total>0&&i.total>i.done&&(unsigned long long)(i.total-i.done)>room)low.push_back(i.gid);
        for(auto&id:low){J z;rpc("forcePause",Q(id),z);rpc("saveSession","",z);for(auto&i:v)if(i.gid==id)fail(noSpaceText((unsigned long long)(i.total-i.done),room));}}}}
    Sleep(700);
  }
}

static bool gDark=true,gPanel=false;static double gAnim=0,gFrom=0;static ULONGLONG gStart=0;static HBRUSH gEditBr;
static COLORREF FG,DIM,CARD;
static std::deque<std::function<void()>>gJobs;static std::mutex gJobMx;static std::condition_variable gJobCv;static bool gQuit=false;
static void run(std::function<void()>f){{std::lock_guard<std::mutex>l(gJobMx);gJobs.push_back(std::move(f));}gJobCv.notify_one();}
static void worker(){{J r;for(int i=0;i<50&&!rpc("getVersion","",r);i++)Sleep(100);}for(;;){std::function<void()>f;{std::unique_lock<std::mutex>l(gJobMx);gJobCv.wait(l,[]{return gQuit||!gJobs.empty();});if(gJobs.empty())return;f=std::move(gJobs.front());gJobs.pop_front();}f();}}
static void commitDelete();
struct PendDel{bool on=false,files=false,wasActive=false;string id,dir;std::vector<string>fl;ULONGLONG until=0;};static PendDel gUndo;
static void fail(const wstring&t){PostMessageW(gWnd,WM_APP+3,0,(LPARAM)new wstring(t));}
static wstring gToast;static wstring gClip,gClipDone;static double gClipK=0;static bool gClipOn=false;static DWORD gClipSeq=0;
static double gToastK=0;static bool gToastOn=false;static bool gToastOk=false;
static void toastHide(){gToastOn=false;SetTimer(gWnd,6,15,0);}
static void msg(const wchar_t*t){gToastOk=false;gToast=t;gToastOn=true;SetTimer(gWnd,2,7000,0);SetTimer(gWnd,6,15,0);InvalidateRect(gWnd,0,FALSE);}
static string b64(const string&in){const char*t="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";string o;int v=0,b=-6;for(unsigned char c:in){v=((v<<8)|c)&0xFFFFFF;b+=8;while(b>=0){o+=t[(v>>b)&63];b-=6;}}if(b>-6)o+=t[((v<<8)>>(b+8))&63];while(o.size()%4)o+='=';return o;}
static string dirOpt(){return "{\"dir\":"+Q(U(gDir))+"}";}
static void restoreTorrents(){
  J r;for(int i=0;i<50&&gRun&&!rpc("getVersion","",r);i++)Sleep(100);
  WIN32_FIND_DATAW fd;HANDLE h=FindFirstFileW((torDir()+L"*.torrent").c_str(),&fd);if(h==INVALID_HANDLE_VALUE)return;
  do{wstring n=fd.cFileName;n=n.substr(0,n.size()-8);wstring b=torDir()+n;
    string data=readFile(b+L".torrent"),dir=readFile(b+L".dir");if(data.empty()||dir.empty())continue;
    bool paused=GetFileAttributesW((b+L".paused").c_str())!=INVALID_FILE_ATTRIBUTES;
    if(gTorOn){string r=torCmd("add_file\t"+U(b+L".torrent")+"\t"+dir);
      if(!r.compare(0,2,"OK")||!r.compare(0,3,"DUP")){if(paused&&r.size()>41)torCmd("pause\t"+r.substr(r.find(' ')+1));MoveFileExW((b+L".torrent").c_str(),(b+L".migrated").c_str(),MOVEFILE_REPLACE_EXISTING);}
      continue;}
    J out;rpc("addTorrent","\""+b64(data)+"\",[],{\"dir\":"+Q(dir)+",\"gid\":"+Q(U(n))+(paused?",\"pause\":\"true\"":"")+"}",out);
  }while(FindNextFileW(h,&fd));
  FindClose(h);
}
static void torAdd(const string&cmd);
static bool copyText(const wstring&t){
  if(!OpenClipboard(gWnd))return false;bool ok=false;EmptyClipboard();size_t n=(t.size()+1)*2;
  if(HGLOBAL g=GlobalAlloc(GMEM_MOVEABLE,n)){if(void*p=GlobalLock(g)){memcpy(p,t.c_str(),n);GlobalUnlock(g);ok=SetClipboardData(CF_UNICODETEXT,g)!=0;}if(!ok)GlobalFree(g);}
  CloseClipboard();return ok;
}
static void addTorrent(const wchar_t*path){
  PostMessageW(gWnd,WM_APP+18,0,0);
  if(gTorOn){torAdd("add_file\t"+U(path)+"\t"+U(gDir));return;}
  HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE){msg(tr(L"Could not open the file",L"Не удалось открыть файл"));return;}
  DWORD n=GetFileSize(f,0),rd=0;if(n>20*1024*1024){CloseHandle(f);msg(tr(L"The .torrent file is too large",L"Слишком большой .torrent"));return;}
  string d(n,0);if(n)ReadFile(f,&d[0],n,&rd,0);CloseHandle(f);
  string opt=dirOpt(),dir=U(gDir);
  run([d,opt,dir]{J r;
    if(rpc("addTorrent","\""+b64(d)+"\",[],"+opt,r)){
      CreateDirectoryW((gData+L"\\torrents").c_str(),0);wstring b=torDir()+W(r.s);writeFile(b+L".dir",dir);writeFile(b+L".torrent",d);J z;rpc("saveSession","",z);
    } else if(r["message"].s.find("already registered")!=string::npos)fail(tr(L"This file is already downloading.",L"Этот файл уже скачивается."));
    else fail(tr(L"Could not add the torrent. The file may be damaged.",L"Не удалось добавить торрент. Возможно, файл повреждён."));
  });
}
static void torAdd(const string&cmd){
  run([cmd]{string r=torCmd(cmd);
    if(!r.compare(0,3,"DUP"))fail(tr(L"This file is already downloading.",L"Этот файл уже скачивается."));
    else if(r.compare(0,2,"OK"))fail(tr(L"Failed. Check the link or the file.",L"Не получилось. Проверьте ссылку или файл."));
    if(!r.compare(0,2,"OK")||!r.compare(0,3,"DUP")){size_t sp=r.find(' ');if(sp!=string::npos)tombDel(r.substr(sp+1));}});
}
static bool gStayPage=false;
static void addLink(const wstring&in){
  wstring s;for(wchar_t c:in)if(c>=32)s+=c;
  {string u=U(s);tombDel(u);size_t p=u.find("btih:");if(p!=string::npos&&u.size()>=p+45){string h=u.substr(p+5,40);for(auto&ch:h)ch=(char)tolower(ch);tombDel(h);}}
  if(!gStayPage)PostMessageW(gWnd,WM_APP+18,0,0);
  if(gTorOn&&!_wcsnicmp(s.c_str(),L"magnet:",7)){torAdd("add_magnet\t"+U(s)+"\t"+U(gDir));return;}
  string url=U(s),opt=dirOpt();
  run([url,opt]{J r;if(rpc("addUri","["+Q(url)+"],"+opt,r)){J z;rpc("saveSession","",z);}
    else fail(tr(L"Failed. Use an http, https, ftp or magnet link.",L"Не получилось. Нужна ссылка http, https, ftp или magnet."));});
}
static void openYt(const string&url);
static bool isDownloadLink(const wstring&t){
  if(!_wcsnicmp(t.c_str(),L"magnet:",7)||!_wcsnicmp(t.c_str(),L"ftp://",6)||isYoutubeUrl(t))return true;
  size_t h=t.find(L"://");if(h==wstring::npos)return false;wstring u=t.substr(0,t.find_first_of(L"?#"));
  size_t p=u.find(L'/',h+3);if(p==wstring::npos)return false;size_t sl=u.find_last_of(L'/'),dot=u.find_last_of(L'.');if(dot==wstring::npos||dot<sl)return false;
  wstring e=u.substr(dot+1);for(auto&c:e)c=(wchar_t)towlower(c);
  static const wchar_t*ext[]={L"torrent",L"zip",L"rar",L"7z",L"tar",L"gz",L"xz",L"bz2",L"zst",L"iso",L"img",L"exe",L"msi",L"msix",L"apk",L"dmg",L"pkg",L"deb",L"rpm",L"appimage",L"jar",L"bin",L"mp4",L"mkv",L"avi",L"mov",L"webm",L"wmv",L"flv",L"m4v",L"ts",L"mp3",L"flac",L"wav",L"aac",L"ogg",L"m4a",L"opus",L"pdf",L"epub",L"fb2",L"djvu",L"doc",L"docx",L"xls",L"xlsx",L"ppt",L"pptx",L"csv",L"psd"};
  for(auto x:ext)if(e==x)return true;
  return false;
}
static void addUrl(){commitDelete();
  wchar_t b[8192];GetWindowTextW(gEdit,b,8192);wstring s=b;
  size_t a=s.find_first_not_of(L" \t\""),z=s.find_last_not_of(L" \t\"");if(a==wstring::npos)return;s=s.substr(a,z-a+1);
  if(isYoutubeUrl(s)){if(s.compare(0,4,L"http"))s=L"https://"+s;openYt(U(s));return;}
  SetWindowTextW(gEdit,L"");addLink(s);
}
static void openArg(const wstring&a){
  if(!_wcsnicmp(a.c_str(),L"magnet:",7))addLink(a);
  else if(!_wcsnicmp(a.c_str(),L"vt-video:",9)){wstring u=a.substr(9);if(u.compare(0,4,L"http"))u=L"https://"+u;openYt(U(u));}
  else if(!_wcsnicmp(a.c_str(),L"http://",7)||!_wcsnicmp(a.c_str(),L"https://",8)){if(isYoutubeUrl(a))openYt(U(a));else addLink(a);}
  else if(a.size()>8&&!_wcsicmp(a.c_str()+a.size()-8,L".torrent"))addTorrent(a.c_str());
}
static void pickTorrent(){
  wchar_t f[MAX_PATH]=L"";OPENFILENAMEW o={sizeof o};o.hwndOwner=gWnd;o.lpstrFilter=L"Torrent files\0*.torrent\0";o.lpstrFile=f;o.nMaxFile=MAX_PATH;o.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
  if(GetOpenFileNameW(&o))addTorrent(f);
}
static void pickDir(){
  IFileOpenDialog*dlg=0;
  if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,0,CLSCTX_INPROC_SERVER,IID_IFileOpenDialog,(void**)&dlg)))return;
  DWORD o=0;dlg->GetOptions(&o);dlg->SetOptions(o|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM);
  dlg->SetTitle(tr(L"Choose download folder",L"Куда сохранять"));dlg->SetOkButtonLabel(tr(L"Select folder",L"Выбрать папку"));
  IShellItem*cur=0;if(SUCCEEDED(SHCreateItemFromParsingName(gDir.c_str(),0,IID_IShellItem,(void**)&cur))){dlg->SetFolder(cur);cur->Release();}
  if(SUCCEEDED(dlg->Show(gWnd))){IShellItem*it=0;if(SUCCEEDED(dlg->GetResult(&it))){PWSTR p=0;if(SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH,&p))){gDir=p;CoTaskMemFree(p);}it->Release();}}
  dlg->Release();InvalidateRect(gWnd,0,FALSE);
}
static void saveDir(){HANDLE f=CreateFileW((gData+L"\\folder.txt").c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(f==INVALID_HANDLE_VALUE)return;string u=U(gDir);DWORD n;WriteFile(f,u.data(),(DWORD)u.size(),&n,0);CloseHandle(f);}
static void loadDir(){HANDLE f=CreateFileW((gData+L"\\folder.txt").c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return;char b[4096];DWORD n=0;ReadFile(f,b,sizeof b,&n,0);CloseHandle(f);wstring d=W(string(b,n));DWORD a=GetFileAttributesW(d.c_str());if(a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY))gDir=d;}
static void applyTheme(){
  FG=gDark?RGB(242,242,243):RGB(22,22,24);DIM=gDark?RGB(133,133,141):RGB(118,118,126);CARD=gDark?RGB(26,26,29):RGB(245,245,246);
  if(gEditBr)DeleteObject(gEditBr);gEditBr=CreateSolidBrush(CARD);
  if(gWnd){BOOL d=gDark;DwmSetWindowAttribute(gWnd,20,&d,sizeof d);InvalidateRect(gWnd,0,FALSE);}
}
static void saveTheme(){HANDLE f=CreateFileW((gData+L"\\theme.txt").c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(f==INVALID_HANDLE_VALUE)return;DWORD n;WriteFile(f,gDark?"1":"0",1,&n,0);CloseHandle(f);}
static bool gAutoTheme=false;
static bool sysDark(){DWORD v=1,n=sizeof v;if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,0,&v,&n)!=0)return false;return v==0;}
static bool gActors=true,gBestOn=true;
static void savePrefs(){writeFile(gData+L"\\best.txt",gBestOn?"1":"0");writeFile(gData+L"\\actors.txt",gActors?"1":"0");writeFile(gData+L"\\autotheme.txt",gAutoTheme?"1":"0");writeFile(gData+L"\\zoom.txt",std::to_string(gZoom));writeFile(gData+L"\\limit.txt",std::to_string(gLimit));writeFile(gData+L"\\notify.txt",gNotify?"1":"0");writeFile(gData+L"\\subs.txt",gSubs?"1":"0");}
static void saveLang(){writeFile(gData+L"\\lang.txt",gRu?"ru":"en");}
static void loadSettings(){loadDir();gZoom=atoi(readFile(gData+L"\\zoom.txt").c_str());if(gZoom>110)gZoom=110;if(gZoom<80)gZoom=100;gLimit=atoi(readFile(gData+L"\\limit.txt").c_str());if(gLimit<0||gLimit>1000)gLimit=0;gNotify=readFile(gData+L"\\notify.txt")!="0";gSubs=readFile(gData+L"\\subs.txt")=="1";gActors=readFile(gData+L"\\actors.txt")!="0";gBestOn=readFile(gData+L"\\best.txt")!="0";gAutoTheme=readFile(gData+L"\\autotheme.txt")=="1";{HKEY k;gAuto=false;if(RegOpenKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",0,KEY_READ,&k)==0){gAuto=RegQueryValueExW(k,L"VTorrent",0,0,0,0)==0;RegCloseKey(k);}}gRu=readFile(gData+L"\\lang.txt")=="ru";HANDLE f=CreateFileW((gData+L"\\theme.txt").c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return;char c=0;DWORD n=0;ReadFile(f,&c,1,&n,0);CloseHandle(f);if(n)gDark=c=='1';if(gAutoTheme)gDark=sysDark();}
namespace G=Gdiplus;
struct Btn{RECT r;int cmd;string gid;};static std::vector<Btn>gBtns;static POINT gMouse={-1,-1};
static G::Color T(int l,int d){int v=gDark?d:l;return G::Color(255,(v>>16)&255,(v>>8)&255,v&255);}
static G::Color C(int r,int g,int b,int a=255){return G::Color(a,r,g,b);}
static void path(G::GraphicsPath&p,RECT r,int rad){int d=P(rad)*2,w=r.right-r.left,h=r.bottom-r.top;if(d>h)d=h;if(d>w)d=w;if(d<1)d=1;
  p.AddArc((int)r.left,(int)r.top,d,d,180,90);p.AddArc((int)r.right-d,(int)r.top,d,d,270,90);p.AddArc((int)r.right-d,(int)r.bottom-d,d,d,0,90);p.AddArc((int)r.left,(int)r.bottom-d,d,d,90,90);p.CloseFigure();}
static void fill(HDC d,RECT r,int rad,G::Color a,G::Color b,G::Color edge=G::Color(0,0,0,0)){
  if(r.right<=r.left||r.bottom<=r.top)return;G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);G::GraphicsPath p;path(p,r,rad);
  if(a.GetValue()==b.GetValue()){G::SolidBrush br(a);g.FillPath(&br,&p);}else{G::LinearGradientBrush br(G::Point(r.left-1,0),G::Point(r.right+1,0),a,b);g.FillPath(&br,&p);}
  if(edge.GetA()){G::Pen pen(edge,1);g.DrawPath(&pen,&p);}}
static void text(HDC d,const wstring&s,RECT r,HFONT f,COLORREF c,UINT fl=DT_LEFT){SelectObject(d,f);SetTextColor(d,c);DrawTextW(d,s.c_str(),-1,&r,fl|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);}
static void button(HDC d,RECT r,const wchar_t*t,int cmd,int style,const string&gid=""){
  bool h=PtInRect(&r,gMouse);
  if(style!=2){G::Color bg=style==1?(h?T(0x38383C,0xD4D4D8):T(0x161618,0xF2F2F3)):(h?T(0xE8E8EA,0x29292E):T(0xF5F5F6,0x1A1A1D));fill(d,r,10,bg,bg);}
  COLORREF c=style==1?(gDark?RGB(17,17,19):RGB(255,255,255)):style==2&&!h?DIM:FG;
  text(d,t,r,style==2?fSmall:fText,c,DT_CENTER);gBtns.push_back({r,cmd,gid});}
static wstring human(long long b){const wchar_t*u[]={tr(L"B",L"Б"),tr(L"KB",L"КБ"),tr(L"MB",L"МБ"),tr(L"GB",L"ГБ"),tr(L"TB",L"ТБ")};double v=(double)b;int i=0;while(v>=1024&&i<4){v/=1024;i++;}wchar_t s[64];swprintf(s,64,i?L"%.1f %ls":L"%.0f %ls",v,u[i]);return s;}
static void flat(HDC d,RECT r,int l,int dk,int rad=0){G::Color c=T(l,dk);fill(d,r,rad,c,c);}
static G::Color mix(int a,int b,double k){auto m=[&](int sh){int x=(a>>sh)&255,y=(b>>sh)&255;return (int)(x+(y-x)*k+0.5);};return G::Color(255,m(16),m(8),m(0));}
static void drawSwitch(HDC d,RECT sw,double k){
  G::Color track=mix(0xCFCFD4,0xF2F2F3,k),knob=mix(0xFFFFFF,0x111113,k);fill(d,sw,11,track,track);
  int kx=sw.left+P(3)+(int)((sw.right-sw.left-P(22))*k+0.5);fill(d,{kx,sw.top+P(3),kx+P(16),sw.top+P(19)},8,knob,knob);
}
static void notifySwitch(HDC d,RECT sw,double k){
  G::Color track=mix(gDark?0x3A3A40:0xCFCFD4,gDark?0xF2F2F3:0x161618,k),knob=mix(gDark?0xF2F2F3:0xFFFFFF,gDark?0x111113:0xFFFFFF,k);
  fill(d,sw,11,track,track);
  int kx=sw.left+P(3)+(int)((sw.right-sw.left-P(22))*k+0.5);fill(d,{kx,sw.top+P(3),kx+P(16),sw.top+P(19)},8,knob,knob);
}
static bool gTyping=false,gCaret=true,gFresh=false;static wstring gBuf;
static int setPitch(){RECT c;GetClientRect(gWnd,&c);int v=(int)((c.bottom/S-254)/8);return v<30?30:v>44?44:v;}
static int setY(int row,int off){return P(108+row*setPitch()+off);}
static int setMid(int row,int h){return setY(row,(setPitch()-h)/2);}
static RECT limitBox(int r){return {r-P(112),setMid(1,28),r,setMid(1,28)+P(28)};}
static double gNotifyK=-1,gAutoK=-1,gSubsK=-1,gActorsK=-1,gBestK=-1;static std::map<string,ULONGLONG>gBorn;static string gAsk;static int gAskTop=0;static double gAskA=1;
static void fieldText(HDC d,int x,int y,int right,const wchar_t*t,bool hint){
  SelectObject(d,fText);SetBkMode(d,TRANSPARENT);SetTextColor(d,hint?DIM:FG);
  const wchar_t*s=hint?tr(L"Paste link or magnet",L"Вставьте ссылку или magnet"):t;
  RECT r={x,y,right,y+P(23)};ExtTextOutW(d,x,y,ETO_CLIPPED,&r,s,lstrlenW(s),0);
}
static WNDPROC gEditProc;static HWND gSearch=0;
static LRESULT CALLBACK editProc(HWND h,UINT m,WPARAM w,LPARAM l){
  if(m==WM_CHAR&&w==127){DWORD a=0,b=0;SendMessageW(h,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);int n=GetWindowTextLengthW(h);wstring t(n+1,0);GetWindowTextW(h,&t[0],n+1);t.resize(n);
    int i=(int)a;if(a==b){while(i>0&&iswspace(t[i-1]))i--;while(i>0&&!iswspace(t[i-1]))i--;SendMessageW(h,EM_SETSEL,i,a);}
    SendMessageW(h,EM_REPLACESEL,TRUE,(LPARAM)L"");return 0;}
  LRESULT res=CallWindowProcW(gEditProc,h,m,w,l);
  if(m==WM_PAINT&&!GetWindowTextLengthW(h)){RECT c;GetClientRect(h,&c);HideCaret(h);HDC d=GetDC(h);if(h==gSearch){SelectObject(d,fSmall);SetBkMode(d,TRANSPARENT);SetTextColor(d,DIM);RECT r={0,0,c.right,c.bottom};const wchar_t*sx=tr(L"Search movies, games, series",L"Поиск фильмов, игр, сериалов");ExtTextOutW(d,0,0,ETO_CLIPPED,&r,sx,lstrlenW(sx),0);}else fieldText(d,0,0,c.right,L"",true);ReleaseDC(h,d);ShowCaret(h);}
  if(m==WM_SETFONT)SendMessageW(h,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
  return res;
}
static void drawFooter(HDC d,RECT c,const std::vector<Item>&v){
  static ULONGLONG when=0;static wstring dir;static ULARGE_INTEGER avail,total;
  if(dir!=gDir||GetTickCount64()-when>2000){dir=gDir;when=GetTickCount64();avail.QuadPart=total.QuadPart=0;
    if(!GetDiskFreeSpaceExW(dir.c_str(),&avail,&total,0))GetDiskFreeSpaceExW(dir.substr(0,3).c_str(),&avail,&total,0);}
  int top=c.bottom-P(58),m=P(28),w=c.right;
  G::Color bg=T(0xFFFFFF,0x111113),line=T(0xE8E8EA,0x29292E);
  fill(d,{-2,top,w+2,c.bottom+2},0,bg,bg);fill(d,{m,top,w-m,top+1},0,line,line);
  if(!total.QuadPart)return;
  long long need=0;for(auto&i:v)if(i.status!="complete"&&i.status!="error"&&i.total>i.done)need+=i.total-i.done;
  bool low=need>(long long)avail.QuadPart,tight=avail.QuadPart<total.QuadPart/10;
  double used=1.0-(double)avail.QuadPart/total.QuadPart,plan=(double)need/total.QuadPart;if(used+plan>1)plan=1-used;
  wstring left=tr(L"Free ",L"Свободно ")+human(avail.QuadPart)+tr(L" of ",L" из ")+human(total.QuadPart);
  text(d,left,{m,top+P(8),w/2+P(60),top+P(34)},fSmall,low||tight?RGB(220,80,80):DIM);
  if(need)text(d,low?tr(L"Not enough space, need ",L"Не хватает места, нужно ")+human(need):tr(L"Left to download ",L"Осталось скачать ")+human(need),
    {w/2,top+P(8),w-m,top+P(34)},fSmall,low?RGB(220,80,80):DIM,DT_RIGHT);
  RECT bar={m,top+P(39),w-m,top+P(45)};G::Color track=T(0xEAEAED,0x29292E);fill(d,bar,3,track,track);
  int bw=bar.right-bar.left,u=(int)(bw*used),p=(int)(bw*plan);
  G::Color uc=low||tight?C(220,70,70):T(0x161618,0xF2F2F3),pc=low?C(220,70,70,110):T(0xB4B4BA,0x66666E);
  if(p>0)fill(d,{bar.left,bar.top,bar.left+u+p,bar.bottom},3,pc,pc);
  if(u>0)fill(d,{bar.left,bar.top,bar.left+u,bar.bottom},3,uc,uc);
}
static std::map<int,ULONGLONG>gChkT;
static void themeIcon(HDC d,int kind,int cx,int cy,COLORREF col,G::Color bg){
  G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);float u=P(10)/10.f;G::Color c(255,GetRValue(col),GetGValue(col),GetBValue(col));
  G::SolidBrush br(c);G::Pen pn(c,1.6f*u);pn.SetStartCap(G::LineCapRound);pn.SetEndCap(G::LineCapRound);
  if(kind==0){g.FillEllipse(&br,cx-4.2f*u,cy-4.2f*u,8.4f*u,8.4f*u);
    for(int k=0;k<8;k++){double a=k*3.14159265/4;g.DrawLine(&pn,(float)(cx+cos(a)*6.6f*u),(float)(cy+sin(a)*6.6f*u),(float)(cx+cos(a)*8.6f*u),(float)(cy+sin(a)*8.6f*u));}}
  else if(kind==2){g.FillEllipse(&br,cx-6.f*u,cy-6.f*u,12.f*u,12.f*u);G::SolidBrush bb(bg);g.FillEllipse(&bb,cx-1.2f*u,cy-8.4f*u,11.f*u,11.f*u);}
  else{std::vector<G::PointF>pt;const double PI=3.14159265358979;double Ro=8.4*u,Ri=6.3*u;
    for(int k=0;k<8;k++){double a0=k*PI/4-PI/2;
      double hi=0.30,ho=0.19;
      pt.push_back(G::PointF((float)(cx+cos(a0-hi)*Ri),(float)(cy+sin(a0-hi)*Ri)));pt.push_back(G::PointF((float)(cx+cos(a0-ho)*Ro),(float)(cy+sin(a0-ho)*Ro)));
      pt.push_back(G::PointF((float)(cx+cos(a0+ho)*Ro),(float)(cy+sin(a0+ho)*Ro)));pt.push_back(G::PointF((float)(cx+cos(a0+hi)*Ri),(float)(cy+sin(a0+hi)*Ri)));
      double a1=a0+PI/4;for(int m=1;m<=2;m++){double aa=a0+hi+(a1-hi-(a0+hi))*m/3.0;pt.push_back(G::PointF((float)(cx+cos(aa)*Ri),(float)(cy+sin(aa)*Ri)));}}
    g.FillPolygon(&br,pt.data(),(int)pt.size());G::SolidBrush bb(bg);g.FillEllipse(&bb,cx-2.7f*u,cy-2.7f*u,5.4f*u,5.4f*u);}
}
static int mixi(int a,int b,double k){auto m=[&](int sh){int x=(a>>sh)&255,y=(b>>sh)&255;return (int)(x+(y-x)*k+0.5);};return (m(16)<<16)|(m(8)<<8)|m(0);}
static void themeSeg(HDC d,RECT seg,double pos,double e,bool d0,bool d1){
  int cw2=(seg.right-seg.left-P(4))/3;
  int track=mixi(d0?0x2A2A2E:0xEAEAED,d1?0x2A2A2E:0xEAEAED,e),pill=mixi(d0?0xF2F2F3:0x161618,d1?0xF2F2F3:0x161618,e);
  int dim=mixi(d0?0x8C8C94:0x7C7C84,d1?0x8C8C94:0x7C7C84,e),sel=mixi(d0?0x111113:0xFFFFFF,d1?0x111113:0xFFFFFF,e);
  auto col=[&](int v){return G::Color(255,(v>>16)&255,(v>>8)&255,v&255);};
  fill(d,seg,10,col(track),col(track));
  int px0=seg.left+P(2)+(int)(pos*cw2+0.5);RECT pr={px0,seg.top+P(2),px0+cw2,seg.bottom-P(2)};fill(d,pr,8,col(pill),col(pill));
  for(int k=0;k<3;k++){double w=1-fabs(pos-k);if(w<0)w=0;int ic=mixi(dim,sel,w);int cx=seg.left+P(2)+k*cw2+cw2/2,cy=(seg.top+seg.bottom)/2;
    int bgc=w>0.5?pill:track;themeIcon(d,k==0?0:k==1?1:2,cx,cy,RGB((ic>>16)&255,(ic>>8)&255,ic&255),col(bgc));}
}
static RECT segRect(const RECT&c){int r=P(312);int cw2=P(38);return {r-3*cw2-P(4),P(70),r,P(98)};}
static bool isArchive(const string&p){size_t d=p.find_last_of('.');if(d==string::npos)return false;string e=p.substr(d);for(auto&c:e)c=(char)tolower(c);return e==".zip"||e==".7z"||e==".rar"||e==".tar"||e==".gz"||e==".tgz"||e==".bz2"||e==".xz";}

static bool isVideoPath(const string&p){size_t d=p.find_last_of('.');if(d==string::npos)return false;string e=p.substr(d+1);for(auto&c:e)c=(char)tolower(c);
  for(const char*x:{"mp4","mkv","avi","mov","wmv","flv","webm","m4v","mpg","mpeg","ts","m2ts","3gp","ogv","vob","divx"})if(e==x)return true;return false;}
static std::atomic<bool>gOnline{true};static double gOffK=0;static bool gOffOn=false;
static ULONGLONG gOffStart=0;
static void drawOffline(HDC d,RECT c,double e,double t){
  G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);
  int bgv=0x0A0A0B,fgv=0xF2F2F3;
  {G::SolidBrush sc(G::Color((BYTE)(255*e),(bgv>>16)&255,(bgv>>8)&255,bgv&255));g.FillRectangle(&sc,-2,-2,c.right+4,c.bottom+4);}
  float u=P(10)/10.f;float cx=c.right/2.f-18*u,cy=c.bottom/2.f-48*u;
  BYTE al=(BYTE)(255*std::min(1.0,e*2));G::Color fg(al,(fgv>>16)&255,(fgv>>8)&255,fgv&255),bg(al,(bgv>>16)&255,(bgv>>8)&255,bgv&255);
  G::Pen pn(fg,2.6f*u);pn.SetStartCap(G::LineCapRound);pn.SetEndCap(G::LineCapRound);pn.SetLineJoin(G::LineJoinRound);
  G::SolidBrush fb(fg),bb(bg);
  double tt=(double)(GetTickCount64()-gOffStart)/1000.0-0.25;if(tt<0)tt=0;
  auto sm=[](double x){x=x<0?0:x>1?1:x;return x*x*(3-2*x);};
  double pf=std::min(1.0,tt/0.75);
  double land=tt>0.75?std::max(0.0,1-(tt-0.75)/0.35):0;
  double rise=sm((tt-1.7)/0.8);
  double ang=tt<0.75?90*pf*pf:90*(1-rise);
  double grab1=sm((tt-2.7)/0.6),grab2=sm((tt-3.3)/0.9),wave=sm((tt-4.0)/0.6);
  float fy=(float)(-(cy+170*u)*(1-pf*pf)),fx=(float)(-90*u*(1-pf)),pvx=cx,pvy=cy+96*u;
  float stand=(float)(1-sm((tt-0.75)/0.01)*0+0);(void)stand;
  float bob=(float)(sin(t*3.2)*2.6*u*rise);
  {G::SolidBrush sh(G::Color((BYTE)(26*e*(0.25+0.75*pf)),(fgv>>16)&255,(fgv>>8)&255,fgv&255));float sw=(float)(68*u*(0.5+0.5*pf));g.FillEllipse(&sh,cx-sw/2,cy+96*u,sw,9*u);}
  float plx0=cx+88*u,ply0=cy+94*u;
  float rx0=cx+20*u,ry0=cy+16*u+bob;
  float reach=(float)((sin(t*2.1)+1)/2*wave);
  float hpx=cx+44*u+reach*10*u,hpy=cy+30*u+bob-reach*4*u;
  float plx=plx0+(float)grab2*(hpx-plx0),ply=ply0+(float)grab2*(hpy-ply0);
  float hangx=cx+24*u,hangy=cy+52*u;
  float ex=hangx+(float)grab1*(plx0-hangx),ey=hangy+(float)grab1*(ply0-hangy);
  if(grab2>0){ex=plx;ey=ply;}
  g.TranslateTransform(fx,fy);g.TranslateTransform(pvx,pvy);g.RotateTransform((float)-ang);g.ScaleTransform((float)(1+0.1*sin(land*3.14159)),(float)(1-0.14*sin(land*3.14159)));g.TranslateTransform(-pvx,-pvy);
  float st=(float)(sin(t*3.2)*4*u*rise);
  g.DrawLine(&pn,cx-9*u,cy+54*u+bob,cx-11*u+st,cy+92*u);g.DrawLine(&pn,cx+9*u,cy+54*u+bob,cx+11*u-st,cy+92*u);
  g.DrawLine(&pn,cx-11*u+st,cy+92*u,cx-19*u+st,cy+92*u);g.DrawLine(&pn,cx+11*u-st,cy+92*u,cx+19*u-st,cy+92*u);
  g.FillRectangle(&bb,cx-20*u,cy+4*u+bob,40*u,50*u);g.DrawRectangle(&pn,cx-20*u,cy+4*u+bob,40*u,50*u);
  {float a0=-1.25f,a1=0.9f;float base=a0+(a1-a0)*(float)wave;float wv=(float)(sin(t*6)*0.55*wave);float ax=cx-20*u,ay=cy+14*u+bob;float hx=ax-cosf(base+wv)*30*u,hy=ay-sinf(base+wv)*30*u;
   g.DrawLine(&pn,ax,ay,hx,hy);g.FillEllipse(&bb,hx-4*u,hy-4*u,8*u,8*u);g.DrawEllipse(&pn,hx-4*u,hy-4*u,8*u,8*u);}
  if(grab1<=0)g.DrawLine(&pn,rx0,ry0,hangx,hangy);
  float hcx=cx,hcy=cy-22*u+bob;
  g.DrawLine(&pn,hcx-4*u,hcy-26*u,hcx-9*u,hcy-37*u);g.DrawLine(&pn,hcx+3*u,hcy-26*u,hcx+4*u,hcy-39*u);
  g.FillEllipse(&bb,hcx-27*u,hcy-27*u,54*u,54*u);g.DrawEllipse(&pn,hcx-27*u,hcy-27*u,54*u,54*u);
  float ox=(float)(cos(t*1.7)*2.6*u),oy=(float)(sin(t*2.3)*1.8*u);
  bool dizzy=tt<1.7;
  for(int k=-1;k<=1;k+=2){float exx=hcx+k*10*u,eyy=hcy-4*u;
    if(dizzy){G::Pen xp(fg,2.f*u);g.DrawLine(&xp,exx-5*u,eyy-5*u,exx+5*u,eyy+5*u);g.DrawLine(&xp,exx+5*u,eyy-5*u,exx-5*u,eyy+5*u);}
    else{g.FillEllipse(&bb,exx-6.5f*u,eyy-7*u,13*u,14*u);G::Pen eyep(fg,2.f*u);g.DrawEllipse(&eyep,exx-6.5f*u,eyy-7*u,13*u,14*u);g.FillEllipse(&fb,exx+ox-2.6f*u,eyy+oy-2.6f*u,5.2f*u,5.2f*u);}}
  if(!dizzy){g.DrawLine(&pn,hcx-16*u,hcy-15*u,hcx-6*u,hcy-17*u);g.DrawLine(&pn,hcx+6*u,hcy-17*u,hcx+16*u,hcy-13*u);}
  {float mo=(float)(dizzy?2.0:3.4+sin(t*4)*1.2);g.FillEllipse(&fb,hcx-4*u,hcy+11*u,8*u,mo*2.2f*u);}
  g.ResetTransform();
  if(grab1>0){g.DrawLine(&pn,rx0,ry0,ex,ey);}
  {G::GraphicsPath cp;cp.AddBezier(plx,ply,plx+8*u,ply+26*u,cx+104*u,cy+112*u,cx+121*u,cy+98*u);G::Pen cab(fg,2.2f*u);g.DrawPath(&cab,&cp);}
  g.FillRectangle(&bb,plx,ply-7*u,14*u,14*u);g.DrawRectangle(&pn,plx,ply-7*u,14*u,14*u);
  {G::Pen thin(fg,2.2f*u);thin.SetStartCap(G::LineCapRound);thin.SetEndCap(G::LineCapRound);g.DrawLine(&thin,plx+14*u,ply-3*u,plx+21*u,ply-3*u);g.DrawLine(&thin,plx+14*u,ply+3*u,plx+21*u,ply+3*u);}
  {float sx=cx+112*u,sy=cy+14*u;g.FillRectangle(&bb,sx,sy,26*u,34*u);g.DrawRectangle(&pn,sx,sy,26*u,34*u);
   g.FillEllipse(&fb,sx+7*u,sy+9*u,3.6f*u,7*u);g.FillEllipse(&fb,sx+15.5f*u,sy+9*u,3.6f*u,7*u);g.DrawArc(&pn,sx+6*u,sy+19*u,14*u,10*u,0,180);
   if(reach>0.72){G::Pen sp(fg,2.f*u);sp.SetStartCap(G::LineCapRound);sp.SetEndCap(G::LineCapRound);float mx=plx+24*u,my=ply-3*u;float jj=(float)(sin(t*40)*1.5);
     g.DrawLine(&sp,mx+3*u,my-8*u+jj,mx+9*u,my-14*u);g.DrawLine(&sp,mx+5*u,my,mx+13*u,my+jj);g.DrawLine(&sp,mx+3*u,my+8*u,mx+9*u,my+14*u+jj);}}
  auto mixc=[&](int a,int b2,double k){return mixi(a,b2,k);};
  int tcv=mixc(bgv,fgv,e),dv=mixc(bgv,gDark?0x8C8C94:0x76767E,e);
  RECT tr1={0,(int)(cy+112*u),c.right,(int)(cy+148*u)},tr2={0,(int)(cy+150*u),c.right,(int)(cy+178*u)};
  text(d,tr(L"Oops… looks like you're offline",L"Ууупс… кажется у вас нет интернета"),tr1,fTitle,RGB((tcv>>16)&255,(tcv>>8)&255,tcv&255),DT_CENTER);
  text(d,tr(L"Downloads will continue as soon as the connection is back",L"Как только интернет появится, загрузки продолжатся сами"),tr2,fSmall,RGB((dv>>16)&255,(dv>>8)&255,dv&255),DT_CENTER);
}
static bool on0(const J&f){return f["priority"].s=="0";}

static POINT gRealMouse={-1,-1};
struct MenuItem{wstring label;int cmd;bool danger;};
static bool gMenuOn=false;static double gMenuK=0;static std::vector<MenuItem>gMenuItems;static string gMenuGid;static POINT gMenuPt={0,0};static int gMenuRowY=0;
static std::mutex gHintMx;static wstring gHint,gHintFor,gClipInfo;static std::map<wstring,wstring>gProbeCache;
static wstring urlDecode(const string&in){string o;for(size_t i=0;i<in.size();i++){if(in[i]=='%'&&i+2<in.size()&&isxdigit((unsigned char)in[i+1])&&isxdigit((unsigned char)in[i+2])){o+=(char)strtol(in.substr(i+1,2).c_str(),0,16);i+=2;}else if(in[i]=='+')o+=' ';else o+=in[i];}
  int n=MultiByteToWideChar(CP_UTF8,0,o.c_str(),(int)o.size(),0,0);wstring w(n,0);MultiByteToWideChar(CP_UTF8,0,o.c_str(),(int)o.size(),&w[0],n);return w;}
static wstring probeLink(const wstring&url){
  if(url.compare(0,8,L"magnet:?")==0){size_t p=url.find(L"&dn=");if(p==wstring::npos)p=url.find(L"?dn=");if(p==wstring::npos)return L"";p+=4;size_t e=url.find(L'&',p);string u;for(wchar_t ch:url.substr(p,e==wstring::npos?wstring::npos:e-p))u+=(char)ch;return urlDecode(u);}
  if(url.find(L"youtu")!=wstring::npos)return tr(L"YouTube video",L"Видео YouTube");
  if(url.compare(0,7,L"http://")&&url.compare(0,8,L"https://"))return L"";
  wchar_t host[256]={0},path[2048]={0},extra[2048]={0};URL_COMPONENTSW uc={sizeof uc};uc.lpszHostName=host;uc.dwHostNameLength=256;uc.lpszUrlPath=path;uc.dwUrlPathLength=2048;uc.lpszExtraInfo=extra;uc.dwExtraInfoLength=2048;
  if(!WinHttpCrackUrl(url.c_str(),0,0,&uc))return L"";
  wstring nm;{wstring pp=path;size_t q=pp.find_last_of(L'/');wstring last=q==wstring::npos?pp:pp.substr(q+1);string u;for(wchar_t ch:last)u+=(char)ch;nm=urlDecode(u);}
  long long len=0;
  HINTERNET ss=WinHttpOpen(L"VTorrent",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,0,0,0);
  if(ss){WinHttpSetTimeouts(ss,5000,5000,6000,6000);HINTERNET cn=WinHttpConnect(ss,host,uc.nPort,0);
    if(cn){HINTERNET rq=WinHttpOpenRequest(cn,L"HEAD",(wstring(path)+extra).c_str(),0,0,0,uc.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0);
      if(rq){if(WinHttpSendRequest(rq,0,0,0,0,0,0)&&WinHttpReceiveResponse(rq,0)){DWORD v=0,sz=sizeof v;
          if(WinHttpQueryHeaders(rq,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,0,&v,&sz,0))len=v;
          wchar_t cd[1024]={0};DWORD cs=sizeof cd;if(WinHttpQueryHeaders(rq,WINHTTP_QUERY_CONTENT_DISPOSITION,0,cd,&cs,0)){wstring c=cd;size_t f=c.find(L"filename*=UTF-8''");
            if(f!=wstring::npos){string u;for(wchar_t ch:c.substr(f+17))u+=(char)ch;size_t e=u.find(';');if(e!=string::npos)u.resize(e);nm=urlDecode(u);}
            else if((f=c.find(L"filename="))!=wstring::npos){wstring r=c.substr(f+9);if(!r.empty()&&r[0]==L'"'){r=r.substr(1);size_t e=r.find(L'"');if(e!=wstring::npos)r.resize(e);}else{size_t e=r.find(L';');if(e!=wstring::npos)r.resize(e);}if(!r.empty())nm=r;}}}
        WinHttpCloseHandle(rq);}
      WinHttpCloseHandle(cn);}
    WinHttpCloseHandle(ss);}
  if(nm.empty())return len>0?human(len):L"";
  return nm+(len>0?L" · "+human(len):L"");
}
static void probeAsync(const wstring&url,std::function<void(const wstring&)>cb){
  {wstring hit;bool have=false;{std::lock_guard<std::mutex>l(gHintMx);auto q=gProbeCache.find(url);if(q!=gProbeCache.end()){hit=q->second;have=true;}}if(have){cb(hit);return;}}
  std::thread([url,cb]{wstring r=probeLink(url);{std::lock_guard<std::mutex>l(gHintMx);gProbeCache[url]=r;}cb(r);PostMessageW(gWnd,WM_APP+15,0,0);}).detach();
}
static void menuRect(const RECT&c,RECT&box,int&n,int&ih){ih=P(36);int W=P(220),H=(int)gMenuItems.size()*ih+P(12);int x=gMenuPt.x,y=gMenuPt.y;if(x+W>c.right-P(8))x=c.right-W-P(8);if(y+H>c.bottom-P(8))y=gMenuPt.y-H;if(y<P(8))y=P(8);box={x,y,x+W,y+H};n=(int)gMenuItems.size();}
static G::Color alphaOf(G::Color c,double k){return G::Color((BYTE)(c.GetAlpha()*k),c.GetR(),c.GetG(),c.GetB());}
static void drawMenu(HDC d,RECT c){
  if(gMenuK<=0.002&&!gMenuOn)return;
  double e=gMenuK*gMenuK*(3-2*gMenuK);RECT box;int n,ih;menuRect(c,box,n,ih);
  if(gMenuOn)gBtns.clear();
  int off=(int)((1-e)*P(8));RECT bx=box;OffsetRect(&bx,0,-off);
  {RECT sh=bx;OffsetRect(&sh,0,P(5));InflateRect(&sh,P(3),P(3));fill(d,sh,16,C(0,0,0,(int)(40*e)),C(0,0,0,(int)(40*e)));}
  fill(d,bx,12,alphaOf(T(0xFFFFFF,0x232327),e),alphaOf(T(0xFFFFFF,0x232327),e),alphaOf(T(0xE4E4E7,0x34343A),e));
  G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);g.SetTextRenderingHint(G::TextRenderingHintClearTypeGridFit);
  SelectObject(d,fSmall);G::Font font(d);G::StringFormat sf;sf.SetAlignment(G::StringAlignmentNear);sf.SetLineAlignment(G::StringAlignmentCenter);sf.SetTrimming(G::StringTrimmingEllipsisCharacter);sf.SetFormatFlags(G::StringFormatFlagsNoWrap);
  for(int k=0;k<n;k++){RECT it={bx.left+P(6),bx.top+P(6)+k*ih,bx.right-P(6),bx.top+P(6)+(k+1)*ih};
    auto&m=gMenuItems[k];bool hv=gMenuOn&&PtInRect(&it,gRealMouse);
    if(m.danger&&k>0){RECT ln={it.left+P(4),it.top-P(1),it.right-P(4),it.top};fill(d,ln,0,alphaOf(T(0xE8E8EA,0x34343A),e),alphaOf(T(0xE8E8EA,0x34343A),e));}
    if(hv){G::Color hc=alphaOf(m.danger?T(0xFCEBEB,0x3A2326):T(0xF2F2F4,0x2E2E34),e);fill(d,it,8,hc,hc);}
    COLORREF tc=m.danger?RGB(226,84,84):FG;G::SolidBrush br(G::Color((BYTE)(255*e),GetRValue(tc),GetGValue(tc),GetBValue(tc)));
    G::RectF tr_((G::REAL)(it.left+P(12)),(G::REAL)it.top,(G::REAL)(it.right-it.left-P(20)),(G::REAL)(it.bottom-it.top));g.DrawString(m.label.c_str(),-1,&font,tr_,&sf,&br);
    if(gMenuOn)gBtns.push_back({it,m.cmd,gMenuGid});}
}

static bool gPlayerOn=false,gPaused=false,gSeekDrag=false,gVolDrag=false;static long long gDurMs=0,gPosMs=0;static float gVol=0.8f;static wstring gPlayTitle,gPlayPath;static HWND gVid=0;static IMFPMediaPlayer*gMP=0;
static RECT playSeekRect(const RECT&c){return {P(96),c.bottom-P(122),c.right-P(96),c.bottom-P(104)};}
static RECT playVolRect(const RECT&c){return {c.right-P(32)-P(110),c.bottom-P(66),c.right-P(32),c.bottom-P(46)};}
static RECT playBtnRect(const RECT&c){int cx=c.right/2;return {cx-P(26),c.bottom-P(86),cx+P(26),c.bottom-P(34)};}
static RECT playCCRect(const RECT&c){return {P(32),c.bottom-P(72),P(32)+P(60),c.bottom-P(44)};}
struct Cue{long long a,b;wstring t;};static std::vector<Cue>gCues;static bool gSubOn=true;static long long gResumeMs=0;
static RECT playVideoRect(const RECT&c){return {0,P(64),c.right,c.bottom-P(150)-(gCues.empty()?0:P(56))};}
static wstring clockStr(long long ms){long long s=ms/1000;wchar_t b[32];if(s>=3600)swprintf(b,32,L"%lld:%02lld:%02lld",s/3600,(s/60)%60,s%60);else swprintf(b,32,L"%lld:%02lld",s/60,s%60);return b;}
static wstring decodeText(const string&b){string t=b;if(t.size()>=3&&(unsigned char)t[0]==0xEF&&(unsigned char)t[1]==0xBB&&(unsigned char)t[2]==0xBF)t=t.substr(3);
  int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,t.c_str(),(int)t.size(),0,0);UINT cp=CP_UTF8;if(n<=0){cp=1251;}
  n=MultiByteToWideChar(cp,0,t.c_str(),(int)t.size(),0,0);wstring w(n,0);MultiByteToWideChar(cp,0,t.c_str(),(int)t.size(),&w[0],n);return w;}
static long long tcMs(const wstring&s){int h=0,m=0,sec=0,ms=0;if(swscanf(s.c_str(),L"%d:%d:%d%*[,.]%d",&h,&m,&sec,&ms)>=3)return ((h*60LL+m)*60+sec)*1000+ms;if(swscanf(s.c_str(),L"%d:%d%*[,.]%d",&m,&sec,&ms)>=2)return (m*60LL+sec)*1000+ms;return 0;}
static void loadSubs(const wstring&path){
  gCues.clear();size_t dot=path.find_last_of(L'.'),sl=path.find_last_of(L"\\/");if(dot==wstring::npos||(sl!=wstring::npos&&dot<sl))return;
  wstring base=path.substr(0,dot),dir=sl==wstring::npos?L"":path.substr(0,sl+1),stem=path.substr(sl==wstring::npos?0:sl+1,dot-(sl==wstring::npos?0:sl+1));
  wstring found;WIN32_FIND_DATAW fd;HANDLE fh=FindFirstFileW((dir+stem+L"*.srt").c_str(),&fd);if(fh!=INVALID_HANDLE_VALUE){found=dir+fd.cFileName;FindClose(fh);}
  if(found.empty())return;
  HANDLE f=CreateFileW(found.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return;string b;char buf[65536];DWORD n;while(ReadFile(f,buf,sizeof buf,&n,0)&&n)b.append(buf,n);CloseHandle(f);
  wstring w=decodeText(b);size_t p=0;Cue cur{0,0,L""};bool in=false;
  while(p<=w.size()){size_t e=w.find(L'\n',p);if(e==wstring::npos)e=w.size();wstring ln=w.substr(p,e-p);p=e+1;while(!ln.empty()&&(ln.back()==L'\r'||ln.back()==L' '))ln.pop_back();
    size_t ar=ln.find(L"-->");
    if(ar!=wstring::npos){if(in&&!cur.t.empty())gCues.push_back(cur);cur={tcMs(ln.substr(0,ar)),tcMs(ln.substr(ar+3)),L""};in=true;continue;}
    if(ln.empty()){if(in&&!cur.t.empty())gCues.push_back(cur);in=false;cur.t.clear();continue;}
    if(!in)continue;
    wstring o;bool tag=false;for(wchar_t ch:ln){if(ch==L'<'||ch==L'{')tag=true;else if(ch==L'>'||ch==L'}')tag=false;else if(!tag)o+=ch;}
    if(!o.empty()){if(!cur.t.empty())cur.t+=L"\n";cur.t+=o;}}
  if(in&&!cur.t.empty())gCues.push_back(cur);
}
struct WatchE{wstring path,title;long long pos=0,dur=0;};static std::vector<WatchE>gWatch;
static wstring watchFile(){return gData+L"\\watch.txt";}
static void watchLoad(){gWatch.clear();HANDLE f=CreateFileW(watchFile().c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return;string b;char buf[8192];DWORD n;while(ReadFile(f,buf,sizeof buf,&n,0)&&n)b.append(buf,n);CloseHandle(f);
  wstring w=W(b);size_t p=0;while(p<w.size()){size_t e=w.find(L'\n',p);if(e==wstring::npos)e=w.size();wstring ln=w.substr(p,e-p);p=e+1;while(!ln.empty()&&ln.back()==L'\r')ln.pop_back();
    size_t a=ln.find(L'\t'),b2=a==wstring::npos?a:ln.find(L'\t',a+1),c2=b2==wstring::npos?b2:ln.find(L'\t',b2+1);if(c2==wstring::npos)continue;
    WatchE x;x.path=ln.substr(0,a);x.title=ln.substr(a+1,b2-a-1);x.pos=_wtoi64(ln.substr(b2+1,c2-b2-1).c_str());x.dur=_wtoi64(ln.substr(c2+1).c_str());if(GetFileAttributesW(x.path.c_str())!=INVALID_FILE_ATTRIBUTES||x.path.compare(0,4,L"http")==0)gWatch.push_back(x);}}
static void watchEnsure(){static bool wl=false;if(!wl&&!gData.empty()){wl=true;watchLoad();}}
static float gRate=1.f;static bool gPip=false;static RECT gPipSaved={0};static int gPrefW=0,gPrefH=0;
static int gPrefX=0,gPrefY=0,gPrefMax=-1;
static void prefsSave(){if(gData.empty())return;if(!gPip&&gWnd){WINDOWPLACEMENT wp={sizeof wp};if(GetWindowPlacement(gWnd,&wp)){gPrefX=wp.rcNormalPosition.left;gPrefY=wp.rcNormalPosition.top;gPrefMax=(IsZoomed(gWnd)||(IsIconic(gWnd)&&(wp.flags&WPF_RESTORETOMAXIMIZED)))?1:0;}}RECT r;if(!gPip&&gWnd&&!IsIconic(gWnd)&&!IsZoomed(gWnd)){GetWindowRect(gWnd,&r);gPrefW=r.right-r.left;gPrefH=r.bottom-r.top;}
  char b[128];snprintf(b,128,"%.3f %d %d %d %d %d",gVol,gPrefW,gPrefH,gPrefX,gPrefY,gPrefMax);HANDLE f=CreateFileW((gData+L"\\prefs.txt").c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(f==INVALID_HANDLE_VALUE)return;DWORD n;WriteFile(f,b,(DWORD)strlen(b),&n,0);CloseHandle(f);}
static void prefsLoad(){if(gData.empty())return;HANDLE f=CreateFileW((gData+L"\\prefs.txt").c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return;char b[128]={0};DWORD n;ReadFile(f,b,127,&n,0);CloseHandle(f);float v;int w,h,x=0,y=0,mx=-1;if(sscanf(b,"%f %d %d %d %d %d",&v,&w,&h,&x,&y,&mx)>=3){gPrefX=x;gPrefY=y;gPrefMax=mx;if(v>=0&&v<=1)gVol=v;gPrefW=w;gPrefH=h;}}
static void placeRestore(bool bg,int&show){if(gPrefMax<0)return;WINDOWPLACEMENT wp={sizeof wp};if(!GetWindowPlacement(gWnd,&wp))return;int w=wp.rcNormalPosition.right-wp.rcNormalPosition.left,h=wp.rcNormalPosition.bottom-wp.rcNormalPosition.top;
  RECT r={gPrefX,gPrefY,gPrefX+w,gPrefY+h};if(!MonitorFromRect(&r,MONITOR_DEFAULTTONULL))return;wp.rcNormalPosition=r;wp.showCmd=SW_HIDE;SetWindowPlacement(gWnd,&wp);
  if(gPrefMax==1&&!bg&&(show==SW_SHOWNORMAL||show==SW_SHOWDEFAULT||show==SW_SHOW))show=SW_SHOWMAXIMIZED;}
static bool epOf(const wstring&n,int&sn,int&ep){for(size_t i=0;i+3<n.size();i++){if(n[i]!=L'S'&&n[i]!=L's')continue;size_t j=i+1;int a=0,da=0;while(j<n.size()&&iswdigit(n[j])&&da<3){a=a*10+(n[j]-L'0');j++;da++;}if(!da||j>=n.size()||(n[j]!=L'E'&&n[j]!=L'e'))continue;j++;int b=0,db=0;while(j<n.size()&&iswdigit(n[j])&&db<3){b=b*10+(n[j]-L'0');j++;db++;}if(!db)continue;sn=a;ep=b;return true;}return false;}
static wstring nextEpisode(const wstring&path){size_t sl=path.find_last_of(L"\\/");if(sl==wstring::npos)return L"";int s0,e0;if(!epOf(path.substr(sl+1),s0,e0))return L"";
  WIN32_FIND_DATAW fd;HANDLE fh=FindFirstFileW((path.substr(0,sl+1)+L"*").c_str(),&fd);if(fh==INVALID_HANDLE_VALUE)return L"";wstring res;
  do{wstring nm=fd.cFileName;if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;size_t d=nm.find_last_of(L'.');if(d==wstring::npos)continue;wstring ex=nm.substr(d+1);for(auto&ch:ex)ch=towlower(ch);
    if(ex!=L"mkv"&&ex!=L"mp4"&&ex!=L"avi"&&ex!=L"mov"&&ex!=L"webm"&&ex!=L"m4v"&&ex!=L"ts")continue;int s1,e1;if(epOf(nm,s1,e1)&&s1==s0&&e1==e0+1){res=path.substr(0,sl+1)+nm;break;}}while(FindNextFileW(fh,&fd));FindClose(fh);return res;}
static void watchSave(){string o;for(auto&x:gWatch)o+=U(x.path+L"\t"+x.title+L"\t"+std::to_wstring(x.pos)+L"\t"+std::to_wstring(x.dur)+L"\n");HANDLE f=CreateFileW(watchFile().c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(f==INVALID_HANDLE_VALUE)return;DWORD n;WriteFile(f,o.data(),(DWORD)o.size(),&n,0);CloseHandle(f);}
static void watchUpdate(const wstring&path,const wstring&title,long long pos,long long dur){
  if(path.compare(0,4,L"http")==0||dur<=0)return;for(size_t i=0;i<gWatch.size();i++)if(gWatch[i].path==path){gWatch.erase(gWatch.begin()+i);break;}
  if(pos>5000&&pos<dur*95/100){WatchE x;x.path=path;x.title=title;x.pos=pos;x.dur=dur;gWatch.insert(gWatch.begin(),x);if(gWatch.size()>8)gWatch.resize(8);}
  watchSave();}
static void drawPlayer(HDC d,RECT c){
  POINT sm=gMouse;gMouse=gRealMouse;
  fill(d,{-2,-2,c.right+2,c.bottom+2},0,C(5,5,6),C(5,5,6));
  gBtns.clear();SetBkMode(d,TRANSPARENT);
  RECT tb={P(32),P(14),c.right-P(80),P(54)};text(d,gPlayTitle,tb,fText,RGB(242,242,243),DT_LEFT|DT_END_ELLIPSIS|DT_VCENTER|DT_SINGLELINE);
  button(d,{c.right-P(60),P(18),c.right-P(24),P(50)},L"✕",52,2);
  G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);g.SetTextRenderingHint(G::TextRenderingHintClearTypeGridFit);float q=P(10)/10.f;
  if(!gCues.empty()&&gSubOn){RECT v=playVideoRect(c);RECT sb={P(40),v.bottom+P(4),c.right-P(40),v.bottom+P(54)};wstring t;for(auto&cu:gCues)if(gPosMs>=cu.a&&gPosMs<=cu.b){t=cu.t;break;}
    if(!t.empty())text(d,t,sb,fText,RGB(242,242,243),DT_CENTER|DT_VCENTER|DT_WORDBREAK|DT_NOPREFIX);}
  RECT sr=playSeekRect(c);int ty=(sr.top+sr.bottom)/2;double fr=gDurMs>0?(double)gPosMs/gDurMs:0;if(fr<0)fr=0;if(fr>1)fr=1;
  bool hs=gSeekDrag||PtInRect(&sr,gRealMouse);float th=hs?5.f*q:3.5f*q;
  {G::SolidBrush tr1(G::Color(50,255,255,255));g.FillRectangle(&tr1,(G::REAL)sr.left,ty-th/2,(G::REAL)(sr.right-sr.left),th);
   G::SolidBrush tr2(G::Color(255,242,242,243));g.FillRectangle(&tr2,(G::REAL)sr.left,ty-th/2,(G::REAL)((sr.right-sr.left)*fr),th);
   float kr=hs?7.f*q:0;if(kr>0)g.FillEllipse(&tr2,sr.left+(sr.right-sr.left)*(float)fr-kr,ty-kr,kr*2,kr*2);}
  gBtns.push_back({{sr.left,sr.top-P(8),sr.right,sr.bottom+P(8)},53,""});
  text(d,clockStr(gPosMs),{P(32),sr.top-P(6),sr.left-P(10),sr.bottom+P(6)},fSmall,RGB(160,160,166),DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
  text(d,clockStr(gDurMs),{sr.right+P(10),sr.top-P(6),c.right-P(32),sr.bottom+P(6)},fSmall,RGB(160,160,166),DT_LEFT|DT_VCENTER|DT_SINGLELINE);
  RECT pb=playBtnRect(c);bool hp=PtInRect(&pb,gRealMouse);
  {G::SolidBrush wb(G::Color(255,242,242,243));float grow=hp?2.f*q:0;g.FillEllipse(&wb,(G::REAL)pb.left-grow,(G::REAL)pb.top-grow,(G::REAL)(pb.right-pb.left)+2*grow,(G::REAL)(pb.bottom-pb.top)+2*grow);
   G::SolidBrush kb(G::Color(255,10,10,11));float cx=(pb.left+pb.right)/2.f,cy=(pb.top+pb.bottom)/2.f;
   if(gPaused){G::PointF tri[3]={{cx-6*q,cy-10*q},{cx-6*q,cy+10*q},{cx+10*q,cy}};g.FillPolygon(&kb,tri,3);}
   else{g.FillRectangle(&kb,cx-7*q,cy-9*q,5.5f*q,18*q);g.FillRectangle(&kb,cx+1.5f*q,cy-9*q,5.5f*q,18*q);}}
  gBtns.push_back({pb,54,""});
  for(int k=0;k<2;k++){RECT r=k==0?RECT{pb.left-P(68),pb.top+P(6),pb.left-P(24),pb.bottom-P(6)}:RECT{pb.right+P(24),pb.top+P(6),pb.right+P(68),pb.bottom-P(6)};bool hv=PtInRect(&r,gRealMouse);
    G::Pen p(G::Color(hv?255:150,242,242,243),1.6f*q);g.DrawEllipse(&p,(G::REAL)r.left,(G::REAL)r.top,(G::REAL)(r.right-r.left),(G::REAL)(r.bottom-r.top));
    text(d,k==0?L"−5":L"+5",r,fSmall,hv?RGB(242,242,243):RGB(170,170,176),DT_CENTER|DT_VCENTER|DT_SINGLELINE);gBtns.push_back({r,56+k,""});}
  {RECT cc=playCCRect(c);bool has=!gCues.empty(),on=has&&gSubOn,hv=PtInRect(&cc,gRealMouse)&&has;
   if(on){G::SolidBrush b(G::Color(255,242,242,243));g.FillRectangle(&b,0,0,0,0);fill(d,cc,9,C(242,242,243),C(242,242,243));}else{G::Color bc=C(hv?200:70,242,242,243);fill(d,cc,9,C(0,0,0,0),C(0,0,0,0),bc);}
   text(d,has?L"CC":L"CC ✕",cc,fSmall,on?RGB(10,10,11):has?RGB(200,200,206):RGB(100,100,106),DT_CENTER|DT_VCENTER|DT_SINGLELINE);if(has)gBtns.push_back({cc,58,""});}
  {RECT cc=playCCRect(c);int x0=cc.right+P(8);int bw=P(60);
   auto pill=[&](RECT r,const wstring&lb,int cmd,bool on){bool hv=PtInRect(&r,gRealMouse);if(on)fill(d,r,9,C(242,242,243),C(242,242,243));else fill(d,r,9,C(0,0,0,0),C(0,0,0,0),C(hv?200:70,242,242,243));text(d,lb,r,fSmall,on?RGB(10,10,11):RGB(200,200,206),DT_CENTER|DT_VCENTER|DT_SINGLELINE);gBtns.push_back({r,cmd,""});};
   if(!gPip){wchar_t sb[16];swprintf(sb,16,gRate==(int)gRate?L"%d×":L"%.2g×",gRate==(int)gRate?(int)gRate:0);if(gRate!=(int)gRate)swprintf(sb,16,L"%g×",gRate);pill({x0,cc.top,x0+bw,cc.bottom},sb,59,gRate!=1.f);x0+=bw+P(8);}
   pill({x0,cc.top,x0+bw,cc.bottom},L"PiP",60,gPip);}
  RECT vr=playVolRect(c);int vy=(vr.top+vr.bottom)/2;
  {G::SolidBrush ic(G::Color(255,170,170,176));G::PointF sp[6]={{vr.left-30*q,vy-4*q},{vr.left-25*q,vy-4*q},{vr.left-19*q,vy-9*q},{vr.left-19*q,vy+9*q},{vr.left-25*q,vy+4*q},{vr.left-30*q,vy+4*q}};g.FillPolygon(&ic,sp,6);}
  {bool hv=gVolDrag||PtInRect(&vr,gRealMouse);float vh=hv?5.f*q:3.5f*q;G::SolidBrush t1(G::Color(50,255,255,255)),t2(G::Color(255,242,242,243));
   g.FillRectangle(&t1,(G::REAL)vr.left,vy-vh/2,(G::REAL)(vr.right-vr.left),vh);g.FillRectangle(&t2,(G::REAL)vr.left,vy-vh/2,(G::REAL)((vr.right-vr.left)*gVol),vh);
   if(hv)g.FillEllipse(&t2,vr.left+(vr.right-vr.left)*gVol-6*q,vy-6*q,12*q,12*q);}
  gBtns.push_back({vr,55,""});
  gMouse=sm;
}

static void iconBtn(HDC d,RECT r,int ic,int cmd,const string&gid,bool on=false){
  bool hv=PtInRect(&r,gMouse);
  if(hv){G::Color bg=T(0xEFEFF1,0x2C2C31);fill(d,r,9,bg,bg);}
  G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);float q=P(10)/10.f,cx=(r.left+r.right)/2.f,cy=(r.top+r.bottom)/2.f;
  G::Color c=hv||on?T(0x161618,0xF2F2F3):T(0x76767E,0x8C8C94);G::Pen p(c,1.6f*q);p.SetStartCap(G::LineCapRound);p.SetEndCap(G::LineCapRound);p.SetLineJoin(G::LineJoinRound);G::SolidBrush b(c);
  auto L=[&](float x1,float y1,float x2,float y2){g.DrawLine(&p,cx+x1*q,cy+y1*q,cx+x2*q,cy+y2*q);};
  switch(ic){
    case 0:L(-3,-5,-3,5);L(3,-5,3,5);break;
    case 1:{G::PointF t[3]={{cx-3*q,cy-6*q},{cx-3*q,cy+6*q},{cx+6*q,cy}};g.DrawPolygon(&p,t,3);break;}
    case 2:{G::PointF t[6]={{cx-8*q,cy-5*q},{cx-3*q,cy-5*q},{cx-1*q,cy-3*q},{cx+8*q,cy-3*q},{cx+8*q,cy+6*q},{cx-8*q,cy+6*q}};g.DrawPolygon(&p,t,6);break;}
    case 3:{g.DrawEllipse(&p,cx-8*q,cy-8*q,16*q,16*q);G::PointF t[3]={{cx-2*q,cy-4*q},{cx-2*q,cy+4*q},{cx+4*q,cy}};g.DrawPolygon(&p,t,3);break;}
    case 4:{g.DrawRectangle(&p,cx-7*q,cy+1*q,14*q,6*q);L(0,-7,0,2);L(-3,-1,0,2);L(3,-1,0,2);break;}
    case 5:L(-7,-5,7,-5);L(-7,0,7,0);L(-7,5,3,5);break;
    case 6:{g.DrawArc(&p,cx-6*q,cy-7*q,12*q,14*q,180,180);L(-6,0,-6,5);L(6,0,6,5);break;}
    case 7:{g.DrawEllipse(&p,cx-4*q,cy-8*q,8*q,8*q);L(0,0,0,8);if(on)g.FillEllipse(&b,cx-4*q,cy-8*q,8*q,8*q);break;}
    case 8:L(0,-6,0,5);L(-4,1,0,5);L(4,1,0,5);L(-6,8,6,8);break;
    case 9:L(0,6,0,-5);L(-4,-1,0,-5);L(4,-1,0,-5);L(-6,-8,6,-8);break;
    case 11:for(int k=-1;k<=1;k++)g.FillEllipse(&b,cx+k*5.5f*q-1.6f*q,cy-1.6f*q,3.2f*q,3.2f*q);break;
    case 12:L(-5,-5,5,5);L(5,-5,-5,5);break;
    case 10:L(-7,-5,7,-5);L(-2,-8,2,-8);{G::PointF t[4]={{cx-5*q,cy-5*q},{cx-4*q,cy+8*q},{cx+4*q,cy+8*q},{cx+5*q,cy-5*q}};g.DrawPolygon(&p,t,4);}L(-1.5f,-1,-1.5f,5);L(1.5f,-1,1.5f,5);break;
  }
  gBtns.push_back({r,cmd,gid});
}
struct Card{wstring title,sub,img,img2;int kind=0;string id;double rating=0;wstring rt;};
struct TorRes{wstring name;long long size=0;int seeds=0;string hash;};
static int gPage=0,gHomeCat=-1;static bool gDetOn=false;
static std::mutex gDiscMx;static std::vector<Card>gHome[3];static int gHomeState[3]={0,0,0};
static std::vector<Card>gRes;static int gResBusy=0;static wstring gQuery;static bool gResAsked=false;
static Card gDet;static std::vector<TorRes>gTors;static int gTorState=0;
static int gDiscScroll=0;static double gDiscTarget=0,gDiscPosD=0;static int gDiscMax=0;static RECT gScRect={0,0,0,0};
static std::map<wstring,std::shared_ptr<G::Bitmap>>gImgs;static std::set<wstring>gImgBusy;static std::atomic<int>gImgJobs{0};
static void hideEdit(){ShowWindow(gEdit,SW_HIDE);if(gSearch)ShowWindow(gSearch,SW_HIDE);}
static bool gPickOn=false;static int gModal=0;
static void showEdit(){if(gPlayerOn||gPickOn||gModal){ShowWindow(gEdit,SW_HIDE);if(gSearch)ShowWindow(gSearch,SW_HIDE);SetFocus(gWnd);return;}if(gPage==1)ShowWindow(gEdit,SW_SHOW);else ShowWindow(gEdit,SW_HIDE);if(gSearch)ShowWindow(gSearch,SW_SHOW);}
static wstring urlEncW(const wstring&w){string u=U(w),o;for(unsigned char ch:u){if(isalnum(ch)||ch=='-'||ch=='_'||ch=='.'||ch=='~')o+=(char)ch;else{char t[8];snprintf(t,8,"%%%02X",ch);o+=t;}}return W(o);}
static bool httpGet(const wstring&url,string&out){
  out.clear();wchar_t host[256]={0},path[4096]={0};URL_COMPONENTSW uc={sizeof uc};uc.lpszHostName=host;uc.dwHostNameLength=256;uc.lpszUrlPath=path;uc.dwUrlPathLength=4096;
  wchar_t extra[4096]={0};uc.lpszExtraInfo=extra;uc.dwExtraInfoLength=4096;
  if(!WinHttpCrackUrl(url.c_str(),0,0,&uc))return false;bool ok=false;
  HINTERNET s=WinHttpOpen(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) VTorrent/1.0",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,0,0,0);
  if(s){DWORD dc=WINHTTP_DECOMPRESSION_FLAG_ALL;WinHttpSetOption(s,WINHTTP_OPTION_DECOMPRESSION,&dc,sizeof dc);WinHttpSetTimeouts(s,6000,6000,9000,12000);
    HINTERNET c=WinHttpConnect(s,host,uc.nPort,0);
    if(c){HINTERNET r=WinHttpOpenRequest(c,L"GET",(wstring(path)+extra).c_str(),0,0,0,uc.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0);
      if(r){if(url.find(L"graphql")!=wstring::npos)WinHttpAddRequestHeaders(r,L"Content-Type: application/json",(DWORD)-1,WINHTTP_ADDREQ_FLAG_ADD);if(WinHttpSendRequest(r,0,0,0,0,0,0)&&WinHttpReceiveResponse(r,0)){DWORD st=0,sz=sizeof st;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&st,&sz,0);
          if(st==200){char buf[16384];DWORD n;while(WinHttpReadData(r,buf,sizeof buf,&n)&&n){out.append(buf,n);if(out.size()>8000000)break;}ok=true;}}
        WinHttpCloseHandle(r);}
      WinHttpCloseHandle(c);}
    WinHttpCloseHandle(s);}
  return ok;
}
static std::map<wstring,unsigned>gImgUse;static unsigned gImgTick=0;
static void trimImgs(){while(gImgs.size()>60){auto old=gImgs.end();unsigned best=~0u;for(auto q=gImgs.begin();q!=gImgs.end();++q)if(q->second&&gImgUse[q->first]<best){best=gImgUse[q->first];old=q;}if(old==gImgs.end())break;gImgUse.erase(old->first);gImgs.erase(old);}}
static std::shared_ptr<G::Bitmap> getImg(const wstring&url){
  if(url.empty())return nullptr;
  {std::lock_guard<std::mutex>l(gDiscMx);gImgUse[url]=++gImgTick;auto q=gImgs.find(url);if(q!=gImgs.end())return q->second;if(gImgBusy.count(url)||gImgJobs>=6)return nullptr;gImgBusy.insert(url);}
  gImgJobs++;
  std::thread([url]{string b;std::shared_ptr<G::Bitmap>res;
    if(httpGet(url,b)&&!b.empty()){IStream*st=0;{HGLOBAL hg=GlobalAlloc(GMEM_MOVEABLE,b.size());if(hg){memcpy(GlobalLock(hg),b.data(),b.size());GlobalUnlock(hg);if(FAILED(CreateStreamOnHGlobal(hg,TRUE,&st))){GlobalFree(hg);st=0;}}}
      if(st){G::Bitmap src(st);if(src.GetLastStatus()==G::Ok&&src.GetWidth()>0){UINT sw=src.GetWidth(),sh=src.GetHeight();float k=sw>360?360.f/sw:1.f;int nw=(int)(sw*k),nh=(int)(sh*k);
          auto bm=std::make_shared<G::Bitmap>(nw,nh,PixelFormat32bppPARGB);G::Graphics g(bm.get());g.SetInterpolationMode(G::InterpolationModeHighQualityBicubic);g.DrawImage(&src,0,0,nw,nh);res=bm;}
        st->Release();}}
    {std::lock_guard<std::mutex>l(gDiscMx);gImgBusy.erase(url);gImgs[url]=res;trimImgs();}
    gImgJobs--;PostMessageW(gWnd,WM_APP+16,0,0);}).detach();
  return nullptr;
}
static wstring yearOf(const string&d){return d.size()>=4?W(d.substr(0,4)):L"";}
static wstring kindSub(int kind,const wstring&y){const wchar_t*k=kind==0?tr(L"Movie",L"Фильм"):kind==1?tr(L"Game",L"Игра"):tr(L"Series",L"Сериал");return y.empty()?wstring(k):wstring(k)+L" · "+y;}
static void parseSteam(const J&arr,std::vector<Card>&out,std::set<wstring>&seen){
  for(auto&it:arr.a){string id=it["id"].s,nm=it["name"].s;if(id.empty()||nm.empty())continue;wstring t=W(nm);{wstring lw=t;for(auto&ch:lw)ch=towlower(ch);bool bad=false;for(auto k:{L"upgrade",L"deluxe",L"soundtrack",L"dlc",L"season pass",L"pre-purchase",L"pre-order",L"preorder",L"bonus",L"demo",L"artbook",L"expansion",L"bundle",L"supporter",L"ultimate edition",L"collector",L"playtest"})if(lw.find(k)!=wstring::npos)bad=true;if(bad)continue;}if(!seen.insert(t).second)continue;
    Card c;c.title=t;c.kind=1;c.sub=kindSub(1,L"");c.img=L"https://cdn.cloudflare.steamstatic.com/steam/apps/"+W(id)+L"/library_600x900.jpg";c.img2=L"https://cdn.cloudflare.steamstatic.com/steam/apps/"+W(id)+L"/header.jpg";out.push_back(c);}
}
static void popularGames(std::vector<Card>&out,std::set<wstring>&seen){
  static const std::pair<int,const wchar_t*>G0[]={{271590,L"Grand Theft Auto V"},{730,L"Counter-Strike 2"},{284160,L"BeamNG.drive"},{1174180,L"Red Dead Redemption 2"},{1091500,L"Cyberpunk 2077"},{1245620,L"ELDEN RING"},{292030,L"The Witcher 3: Wild Hunt"},{1551360,L"Forza Horizon 5"},{252490,L"Rust"},{1086940,L"Baldur's Gate 3"},{570,L"Dota 2"},{578080,L"PUBG: BATTLEGROUNDS"},{413150,L"Stardew Valley"},{105600,L"Terraria"},{4000,L"Garry's Mod"},{550,L"Left 4 Dead 2"},{620,L"Portal 2"},{227300,L"Euro Truck Simulator 2"},{1593500,L"God of War"},{1817070,L"Marvel's Spider-Man Remastered"},{489830,L"The Elder Scrolls V: Skyrim Special Edition"},{377160,L"Fallout 4"},{892970,L"Valheim"},{1326470,L"Sons Of The Forest"},{264710,L"Subnautica"},{381210,L"Dead by Daylight"},{359550,L"Tom Clancy's Rainbow Six Siege"},{814380,L"Sekiro: Shadows Die Twice"},{367520,L"Hollow Knight"},{1145360,L"Hades"}};
  const int n=(int)(sizeof G0/sizeof G0[0]);SYSTEMTIME st;GetLocalTime(&st);int off=(st.wMonth*31+st.wDay)%n;
  for(int i=0;i<n;i++){auto&e=G0[(i+off)%n];wstring t=e.second;if(!seen.insert(t).second)continue;Card c;c.title=t;c.kind=1;c.sub=kindSub(1,L"");c.img=L"https://cdn.cloudflare.steamstatic.com/steam/apps/"+std::to_wstring(e.first)+L"/library_600x900.jpg";out.push_back(c);}
}
static void parseTv(const J&show,std::vector<Card>&out,std::set<wstring>&seen){
  string nm=show["name"].s;if(nm.empty())return;{string lg=show["language"].s;if(lg=="Japanese"||lg=="Korean"||lg=="Chinese")return;for(auto&gn:show["genres"].a)if(gn.s=="Anime")return;}wstring t=W(nm);if(!seen.insert(t).second)return;
  Card c;c.title=t;c.kind=2;c.sub=kindSub(2,yearOf(show["premiered"].s));c.img=W(show["image"]["medium"].s);c.id=show["externals"]["imdb"].s;out.push_back(c);
}
static void parseMovies(const J&arr,std::vector<Card>&out,std::set<wstring>&seen){
  for(auto&it:arr.a){string nm=it["trackName"].s;if(nm.empty())continue;wstring t=W(nm);if(!seen.insert(t).second)continue;
    Card c;c.title=t;c.kind=0;c.sub=kindSub(0,yearOf(it["releaseDate"].s));wstring u=W(it["artworkUrl100"].s);size_t p=u.find(L"100x100");if(p!=wstring::npos)u.replace(p,7,L"300x450");c.img=u;out.push_back(c);}
}
static J jsonOf(const string&b){const char*p=b.c_str();return parse(p);}
static string gOmdbKey;
static void loadOmdbKey(){static bool done=false;if(done)return;done=true;wchar_t me[MAX_PATH];GetModuleFileNameW(0,me,MAX_PATH);wstring p=me;size_t k=p.find_last_of(L"\\/");p=p.substr(0,k+1)+L"omdb.key";HANDLE f=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return;char b[64]={0};DWORD n=0;ReadFile(f,b,63,&n,0);CloseHandle(f);for(char*q=b;*q;q++)if(*q=='\r'||*q=='\n'||*q==' ')*q=0;gOmdbKey=b;}
static string findImdb(const wstring&title,int kind){
  wstring lq=title;for(auto&ch:lq)ch=towlower(ch);if(lq.empty())return "";wstring first=lq.substr(0,1);if(!iswalnum(first[0]))first=L"x";string bb;
  if(httpGet(L"https://v3.sg.media-imdb.com/suggestion/"+first+L"/"+urlEncW(lq)+L".json",bb)){J j=jsonOf(bb);for(auto&it:j["d"].a){string q=it["qid"].s,x=it["id"].s;if(x.compare(0,2,"tt")==0&&(kind==2?q.find("Series")!=string::npos:q=="movie"||q=="tvMovie"))return x;}}
  return "";
}
static void fetchRatings(const string&id,double&rating,wstring&rt){
  string bb;rating=0;rt.clear();loadOmdbKey();
  if(!gOmdbKey.empty()&&httpGet(L"https://www.omdbapi.com/?i="+W(id)+L"&apikey="+W(gOmdbKey),bb)){J j=jsonOf(bb);rating=atof(j["imdbRating"].s.c_str());for(auto&r:j["Ratings"].a)if(r["Source"].s=="Rotten Tomatoes")rt=W(r["Value"].s);}
  if(rating<=0)for(auto t:{L"movie",L"series"}){if(httpGet(wstring(L"https://v3-cinemeta.strem.io/meta/")+t+L"/"+W(id)+L".json",bb)){J j=jsonOf(bb);rating=atof(j["meta"]["imdbRating"].s.c_str());if(rating>0)break;}}
  if(rating<=0&&httpGet(L"https://caching.graphql.imdb.com/?operationName=R&query=query%20R%7Btitle(id%3A%22"+W(id)+L"%22)%7BratingsSummary%7BaggregateRating%7D%7D%7D",bb)){J j=jsonOf(bb);rating=atof(j["data"]["title"]["ratingsSummary"]["aggregateRating"].s.c_str());}
  if(rating<=0&&httpGet(L"https://api.imdbapi.dev/titles/"+W(id),bb)){J j=jsonOf(bb);rating=atof(j["rating"]["aggregateRating"].s.c_str());}
  if(rating<=0&&httpGet(L"https://imdb.iamidiotareyoutoo.com/search?tt="+W(id),bb)){size_t p=bb.find("\"ratingValue\":");if(p!=string::npos)rating=atof(bb.c_str()+p+14);}
  if(rating<=0&&httpGet(L"https://www.imdb.com/title/"+W(id)+L"/",bb)){size_t p=bb.find("\"ratingValue\":");if(p!=string::npos)rating=atof(bb.c_str()+p+14);}
}
static bool gCyrTitle(const wstring&n){for(wchar_t ch:n)if(ch>=0x400&&ch<=0x52F)return true;return false;}
static void loadHome(int cat){
  {std::lock_guard<std::mutex>l(gDiscMx);if(gHomeState[cat]==1||gHomeState[cat]==2)return;gHomeState[cat]=1;}
  std::thread([cat]{std::vector<Card>out;std::set<wstring>seen;bool ok=false;string b;
    if(cat!=1&&httpGet(wstring(L"https://api.imdbapi.dev/titles?types=")+(cat==0?L"MOVIE":L"TV_SERIES")+L"&sortBy=SORT_BY_POPULARITY&sortOrder=ASC&minVoteCount=20000",b)){J j=jsonOf(b);
      for(auto&it:j["titles"].a){string nm=it["primaryTitle"].s;if(nm.empty()||it["primaryImage"]["url"].s.empty())continue;wstring t=W(nm);{bool cjk=false;for(wchar_t ch:t)if(ch>=0x3000)cjk=true;if(cjk)continue;}if(!seen.insert(t).second)continue;
        Card c;c.title=t;c.kind=cat==0?0:2;c.id=it["id"].s;c.sub=kindSub(c.kind,W(it["startYear"].s));c.rating=atof(it["rating"]["aggregateRating"].s.c_str());wstring u=W(it["primaryImage"]["url"].s);size_t p=u.find(L"._V1_");if(p!=wstring::npos)u=u.substr(0,p)+L"._V1_UX340_.jpg";c.img=u;out.push_back(c);if(out.size()>=24)break;}ok=out.size()>=6;if(!ok)out.clear();}
    if(ok){}
    else if(cat==0){if(httpGet(L"https://itunes.apple.com/us/rss/topmovies/limit=24/json",b)){J j=jsonOf(b);for(auto&e:j["feed"]["entry"].a){string nm=e["im:name"]["label"].s;if(nm.empty())continue;wstring t=W(nm);if(!seen.insert(t).second)continue;
          Card c;c.title=t;c.kind=0;c.sub=kindSub(0,yearOf(e["im:releaseDate"]["label"].s));if(!e["im:image"].a.empty()){wstring u=W(e["im:image"].a.back()["label"].s);size_t p=u.find(L"170x170");if(p!=wstring::npos)u.replace(p,7,L"340x500");c.img=u;}out.push_back(c);}ok=!out.empty();}}
    else if(cat==1){if(httpGet(L"https://store.steampowered.com/api/featuredcategories?cc=us&l=english",b)){J j=jsonOf(b);popularGames(out,seen);parseSteam(j["top_sellers"]["items"],out,seen);parseSteam(j["new_releases"]["items"],out,seen);ok=true;}
      if(!ok){popularGames(out,seen);ok=true;}}
    else{FILETIME ft;GetSystemTimeAsFileTime(&ft);ULARGE_INTEGER now;now.LowPart=ft.dwLowDateTime;now.HighPart=ft.dwHighDateTime;
      std::vector<std::pair<int,Card>>found;
      auto take=[&](const J&sh){
        if(sh["language"].s!="English")return;string ty=sh["type"].s;if(ty!="Scripted"&&ty!="Animation"&&ty!="Documentary")return;
        std::vector<Card>one;parseTv(sh,one,seen);if(!one.empty()&&!one[0].img.empty())found.push_back({atoi(sh["weight"].s.c_str()),one[0]});};
      for(int back=0;back<6;back++){ULARGE_INTEGER t=now;t.QuadPart-=(ULONGLONG)back*864000000000ULL;FILETIME f2={t.LowPart,t.HighPart};SYSTEMTIME st;FileTimeToSystemTime(&f2,&st);wchar_t d[16];swprintf(d,16,L"%04d-%02d-%02d",st.wYear,st.wMonth,st.wDay);
        if(httpGet(wstring(L"https://api.tvmaze.com/schedule/web?date=")+d,b)){J j=jsonOf(b);for(auto&e:j.a)take(e["_embedded"]["show"]);}
        if(httpGet(wstring(L"https://api.tvmaze.com/schedule?country=US&date=")+d,b)){J j=jsonOf(b);for(auto&e:j.a)take(e["show"]);}
        if(back>=2&&found.size()>=24)break;}
      std::stable_sort(found.begin(),found.end(),[](const std::pair<int,Card>&x,const std::pair<int,Card>&y){return x.first>y.first;});
      for(auto&p:found){out.push_back(p.second);if(out.size()>=24)break;}ok=!out.empty();}
    out.erase(std::remove_if(out.begin(),out.end(),[](const Card&c){return gCyrTitle(c.title);}),out.end());
    if(cat==1)for(auto&c:out)c.img2.clear();
    {std::lock_guard<std::mutex>l(gDiscMx);gHome[cat]=out;gHomeState[cat]=ok?2:3;}PostMessageW(gWnd,WM_APP+16,0,0);
    if(cat!=1&&ok)for(size_t i=0;i<out.size();i++){if(out[i].rating>0)continue;string id=out[i].id;wstring ttl=out[i].title;
      if(id.empty())id=findImdb(ttl,cat==0?0:2);
      if(id.empty())continue;double r;wstring rs;fetchRatings(id,r,rs);
      {std::lock_guard<std::mutex>l(gDiscMx);for(auto&x:gHome[cat])if(x.title==ttl){x.id=id;x.rating=r;x.rt=rs;}}PostMessageW(gWnd,WM_APP+16,0,0);}}).detach();
}
static void doSearch(){
  wchar_t buf[512]={0};GetWindowTextW(gSearch,buf,512);wstring q=buf;size_t a=q.find_first_not_of(L" \t"),z=q.find_last_not_of(L" \t");if(a==wstring::npos)return;q=q.substr(a,z-a+1);
  {std::lock_guard<std::mutex>l(gDiscMx);gQuery=q;gRes.clear();gResBusy=2;gResAsked=true;gDiscScroll=0;gDiscTarget=0;}
  wstring e=urlEncW(q);
  auto fin=[]{{std::lock_guard<std::mutex>l(gDiscMx);gResBusy--;}PostMessageW(gWnd,WM_APP+16,0,0);};
  std::thread([e,q,fin]{string b;std::vector<Card>o;std::set<wstring>s;
    wstring lq=q;for(auto&ch:lq)ch=towlower(ch);wstring first=lq.substr(0,1);if(!iswalnum(first[0]))first=L"x";
    if(httpGet(L"https://v3.sg.media-imdb.com/suggestion/"+first+L"/"+urlEncW(lq)+L".json",b)){J j=jsonOf(b);
      for(auto&it:j["d"].a){string nm=it["l"].s,qid=it["qid"].s;if(nm.empty()||qid.find("podcast")!=string::npos||qid.find("music")!=string::npos)continue;
        wstring t=W(nm);if(!s.insert(t+W(it["y"].s)).second)continue;bool person=it["id"].s.compare(0,2,"nm")==0;int kind=person?3:qid.find("videoGame")!=string::npos?1:(qid.find("tvSeries")!=string::npos||qid.find("tvMiniSeries")!=string::npos)?2:0;
        Card c;c.title=t;c.kind=kind;c.id=it["id"].s;c.sub=person?wstring(tr(L"Actor / actress",L"Актёр / актриса")):kindSub(kind,W(it["y"].s));wstring u=W(it["i"]["imageUrl"].s);size_t p=u.find(L"._V1_");if(p!=wstring::npos)u=u.substr(0,p)+L"._V1_UX340_.jpg";c.img=u;o.push_back(c);}}
    if(o.empty()){if(httpGet(L"https://itunes.apple.com/search?media=movie&entity=movie&limit=10&country=us&term="+e,b)){J j=jsonOf(b);parseMovies(j["results"],o,s);}
      if(httpGet(L"https://api.tvmaze.com/search/shows?q="+e,b)){J j=jsonOf(b);int n=0;for(auto&it:j.a){if(n++>=10)break;parseTv(it["show"],o,s);}}}
    {std::lock_guard<std::mutex>l(gDiscMx);if(gQuery==q)gRes.insert(gRes.end(),o.begin(),o.end());}fin();
    for(auto&cd:o){if(cd.kind>=3||cd.id.compare(0,2,"tt")!=0)continue;double rt=0;wstring rs;fetchRatings(cd.id,rt,rs);if(rt>0||!rs.empty()){std::lock_guard<std::mutex>l(gDiscMx);if(gQuery!=q)return;for(auto&x:gRes)if(x.id==cd.id){x.rating=rt;x.rt=rs;}PostMessageW(gWnd,WM_APP+16,0,0);}}}).detach();
  std::thread([e,q,fin]{string b;std::vector<Card>o;std::set<wstring>s;if(httpGet(L"https://store.steampowered.com/api/storesearch/?l=english&cc=us&term="+e,b)){J j=jsonOf(b);parseSteam(j["items"],o,s);}
    if(o.size()>10)o.resize(10);{std::lock_guard<std::mutex>l(gDiscMx);if(gQuery==q)gRes.insert(gRes.end(),o.begin(),o.end());}fin();}).detach();
}
static std::vector<Card>gFran;static std::vector<Card>gSimilar;static std::vector<int>gSeasonCnt;static int gSeason=0,gEp=0,gEpPage=-1;static bool gAllTors=false;static bool gCyr(const wstring&n){for(wchar_t ch:n)if(ch>=0x400&&ch<=0x4FF)return true;return false;}
static bool ruLike(const wstring&n){wstring l=n;for(auto&ch:l)ch=towlower(ch);for(wchar_t ch:l)if(ch==0x456||ch==0x457||ch==0x454||ch==0x491)return false;for(auto k:{L"ukr",L"укр",L"ua dub",L"ua.",L"украин"})if(l.find(k)!=wstring::npos)return false;if(gCyr(n))return true;for(auto k:{L"rus",L"dub",L"lostfilm",L"hdrezka",L"kinozal",L"rutor",L"newstudio",L"baibako"})if(l.find(k)!=wstring::npos)return true;return false;}
static void rutorSearch(const wstring&q,std::vector<TorRes>&out,std::set<string>&seen){
  string b;bool ok=httpGet(L"https://rutor.info/search/0/0/000/0/"+urlEncW(q),b);if(!ok)ok=httpGet(L"https://rutor.is/search/0/0/000/0/"+urlEncW(q),b);if(!ok)return;
  size_t pos=0;int n=0;const string mk="href=\"magnet:?xt=urn:btih:";
  while(n<30){size_t a=b.find(mk,pos);if(a==string::npos)break;size_t nx=b.find(mk,a+10);string seg=b.substr(a,(nx==string::npos?b.size():nx)-a);pos=a+10;
    string h=seg.substr(mk.size(),40);for(auto&ch:h)ch=(char)tolower(ch);if(h.size()!=40||!seen.insert(h).second)continue;
    size_t t=seg.find("href=\"/torrent/");if(t==string::npos)continue;size_t g=seg.find('>',t),e=seg.find("</a>",g);if(g==string::npos||e==string::npos)continue;
    string nm=seg.substr(g+1,e-g-1);for(auto&pr:std::vector<std::pair<string,string>>{{"&amp;","&"},{"&quot;","\""},{"&#039;","'"},{"&lt;","<"},{"&gt;",">"}}){size_t z;while((z=nm.find(pr.first))!=string::npos)nm.replace(z,pr.first.size(),pr.second);}
    TorRes r;r.name=W(nm);r.hash=h;r.size=0;
    string sg=seg;{size_t z;while((z=sg.find("&nbsp;"))!=string::npos)sg.replace(z,6," ");}size_t e2=sg.find("</a>",sg.find("href=\"/torrent/"));if(e2==string::npos)e2=0;
    for(auto u:{" TB"," GB"," MB"," KB"}){string us=u;size_t z=sg.find(us,e2);if(z!=string::npos){size_t s0=z;while(s0>0&&(isdigit((unsigned char)sg[s0-1])||sg[s0-1]=='.'||sg[s0-1]==','))s0--;string num=sg.substr(s0,z-s0);for(auto&ch:num)if(ch==',')ch='.';double v=atof(num.c_str());double m=u[1]=='T'?1099511627776.0:u[1]=='G'?1073741824.0:u[1]=='M'?1048576.0:1024.0;r.size=(long long)(v*m);break;}}
    size_t gr=seg.find("class=\"green\">",e);if(gr!=string::npos){size_t nb=seg.find("&nbsp;",gr);if(nb!=string::npos)r.seeds=atoi(seg.c_str()+nb+6);}
    out.push_back(r);n++;}
}
struct Follow{wstring title;int s=0,e=0;};static std::vector<Follow>gFollow;static std::mutex gFolMx;static std::atomic<bool>gFolKick{false};
static wstring followFile(){return gData+L"\\follow.txt";}
static void followSave(){string o;for(auto&f:gFollow)o+=U(f.title+L"\t"+std::to_wstring(f.s)+L"\t"+std::to_wstring(f.e)+L"\n");writeFile(followFile(),o);}
static void followLoad(){gFollow.clear();string b=readFile(followFile());wstring w=W(b);size_t p=0;while(p<w.size()){size_t e=w.find(L'\n',p);if(e==wstring::npos)e=w.size();wstring ln=w.substr(p,e-p);p=e+1;size_t a=ln.find(L'\t'),b2=a==wstring::npos?a:ln.find(L'\t',a+1);if(b2==wstring::npos)continue;Follow f;f.title=ln.substr(0,a);f.s=_wtoi(ln.substr(a+1,b2-a-1).c_str());f.e=_wtoi(ln.substr(b2+1).c_str());gFollow.push_back(f);}}
static bool isFollowed(const wstring&t){std::lock_guard<std::mutex>l(gFolMx);for(auto&f:gFollow)if(f.title==t)return true;return false;}
static void followToggle(const wstring&t){{std::lock_guard<std::mutex>l(gFolMx);bool had=false;for(size_t i=0;i<gFollow.size();i++)if(gFollow[i].title==t){gFollow.erase(gFollow.begin()+i);had=true;break;}if(!had){Follow f;f.title=t;gFollow.push_back(f);}followSave();}gFolKick=true;}
static bool latestAired(const wstring&name,int&S,int&E){string b;if(!httpGet(L"https://api.tvmaze.com/singlesearch/shows?embed=episodes&q="+urlEncW(name),b))return false;J j=jsonOf(b);SYSTEMTIME st;GetLocalTime(&st);char today[16];snprintf(today,16,"%04d-%02d-%02d",st.wYear,st.wMonth,st.wDay);S=0;E=0;
  for(auto&e:j["_embedded"]["episodes"].a){string ad=e["airdate"].s;if(ad.empty()||ad>today)continue;int sn=atoi(e["season"].s.c_str()),en=atoi(e["number"].s.c_str());if(sn>S||(sn==S&&en>E)){S=sn;E=en;}}return S>0;}
static wstring torNorm(const wstring&x){wstring o=L" ";for(wchar_t c:x){if(c==L'\''||c==0x2019)continue;if(c>=0x410&&c<=0x42F)c+=32;else if(c==0x401)c=0x451;else c=towlower(c);if(iswalnum(c)||(c>=0x430&&c<=0x451)||c==L'-')o+=c;else if(o.back()!=L' ')o+=L' ';}if(o.back()!=L' ')o+=L' ';return o;}
static std::vector<wstring>torWords(const wstring&x){std::vector<wstring>v;wstring w;for(wchar_t c:torNorm(x)){if(c==L' '){if(!w.empty()&&w!=L"-")v.push_back(w);w.clear();}else w+=c;}return v;}
static bool sameShow(const wstring&raw,const wstring&title,int&absEp,int kind=2,int year=0){
  auto plain=[](const wstring&x){std::vector<wstring>v;for(auto&w:torWords(x)){size_t a=0;while(a<w.size()){size_t b=w.find(L'-',a);if(b==wstring::npos)b=w.size();if(b>a)v.push_back(w.substr(a,b-a));a=b+1;}}return v;};
  std::vector<wstring>t=plain(title);if(t.size()>1&&(t[0]==L"the"||t[0]==L"a"))t.erase(t.begin());
  if(title.find(L'(')!=wstring::npos&&t.size()>1&&t.back().size()==4&&(t.back().compare(0,2,L"19")==0||t.back().compare(0,2,L"20")==0))t.pop_back();
  if(t.empty())return false;
  static const std::wregex Site(L"^\\s*(\\[[^\\]]*\\]\\s*|www\\.\\S+\\s*-\\s*)+"),Next(L"(19|20)\\d\\d|s\\d{1,2}(e\\d{1,3})?(-.*)?|\\d{1,2}x\\d{2,3}(-.*)?|seasons?|сезон.*|сери.*|complete|\\d{1,4}(-\\d{1,4})?|us|uk|480p|720p|1080p|2160p|web|web-dl|webrip|bluray|bdrip|hdtv");
  static const std::wregex Film(L"(19|20)\\d\\d|480p|720p|1080p|2160p|4k|uhd|web|web-dl|webrip|bluray|blu-ray|bdrip|brrip|bdremux|remux|hdrip|dvdrip|hdtv|hdcam|camrip|cam|ts|telesync|hdts|hc|rus|ru|eng|multi|dual|extended|unrated|imax|remastered|directors|theatrical|final|repack|proper|x264|x265|hevc|h264|amzn|nf"),
    Game(L"(19|20)\\d\\d|v\\d.*|[bu]\\d+|build|update|repack|fitgirl|dodi|elamigos|xatab|portable|gog|steamrip|steam|rip|pc|multi\\d*|x64|x86|win|windows|eng|rus|ru|en|deluxe|gold|ultimate|complete|definitive|goty|game|premium|enhanced|remastered|legacy|special|collectors|anniversary|digital|edition|directors|incl|dlcs?|all|codex|skidrow|flt|rune|tenoke|plaza|empress|razor1911|p");
  const std::wregex&after=kind==0?Film:kind==1?Game:Next;
  wstring name=std::regex_replace(raw,Site,L"");
  if(kind==1){for(auto&ch:name)if(ch==L'['||ch==L'('||ch==L'+'||ch==L'|')ch=L'/';else if(ch==L'-')ch=L' ';}
  for(size_t a=0;a<=name.size();){size_t b=name.find(L'/',a);if(b==wstring::npos)b=name.size();
    std::vector<wstring>w=plain(name.substr(a,b-a)),orig=torWords(name.substr(a,b-a));a=b+1;
    for(size_t i=0;i+t.size()<=w.size();i++){if(!std::equal(t.begin(),t.end(),w.begin()+i))continue;
      bool head=true;for(size_t k=0;k<i;k++){auto&p=w[k];bool cyr=false;for(wchar_t c:p)if(c>=0x400&&c<=0x52F)cyr=true;if(!cyr&&p!=L"the"&&p!=L"a"&&p!=L"marvel"&&p!=L"marvels"&&p!=L"dc"&&p!=L"dcs"&&p!=L"clancys"&&p!=L"tom"&&p!=L"sid"&&p!=L"meiers")head=false;}
      if(!head)continue;size_t j=i+t.size();if(j>=w.size())return true;
      for(auto&o:orig)if(o.compare(0,w[j].size(),w[j])==0&&std::regex_match(o,after)){if(kind==0&&year&&o.size()==4&&(!o.compare(0,2,L"19")||!o.compare(0,2,L"20"))&&abs(std::stoi(o)-year)>1)break;if(o.size()<=4&&o.find_first_not_of(L"0123456789")==wstring::npos&&!(o.size()==4&&(!o.compare(0,2,L"19")||!o.compare(0,2,L"20"))))absEp=std::stoi(o);return true;}
      if(w[j]==L"the"&&j+1<w.size()&&w[j+1]==L"complete")return true;
    }}
  return false;
}
static bool seriesMatch(const wstring&name,const wstring&title,int sn,int ep){
  int absEp=-1;if(!sameShow(name,title,absEp))return false;
  wstring n=torNorm(name);
  typedef std::wsregex_iterator It;bool anyEp=false,epHit=false,anySeason=false,seasonHit=false;
  auto num=[](const std::wssub_match&m,int def){return m.matched?std::stoi(m.str()):def;};
  static const std::wregex E1(L" s(\\d{1,2}) ?e(\\d{1,3})(?:-e?(\\d{1,3}))?"),E2(L" (\\d{1,2})x(\\d{2,3})(?:-(\\d{2,3}))?(?= |-)");
  for(const std::wregex*r:{&E1,&E2})for(It i(n.begin(),n.end(),*r),e;i!=e;++i){auto&m=*i;int s=num(m[1],0),a=num(m[2],0),b=num(m[3],a);anyEp=true;if(s==sn){seasonHit=true;if(ep>=a&&ep<=b)epHit=true;}}
  static const std::wregex S1(L" s(\\d{1,2})(?:-s?(\\d{1,2}))?(?= )"),S2(L" (?:seasons?|сезоны?) (\\d{1,2})(?:-(\\d{1,2}))?(?= )"),S3(L" (\\d{1,2})(?:-(\\d{1,2}))? сезоны?(?= )");
  for(const std::wregex*r:{&S1,&S2,&S3})for(It i(n.begin(),n.end(),*r),e;i!=e;++i){auto&m=*i;int a=num(m[1],0),b=num(m[2],a);anySeason=true;if(sn>=a&&sn<=b)seasonHit=true;}
  if(!anyEp&&!anySeason&&absEp>=0)return !sn||(sn==1&&(!ep||ep==absEp));
  if(!sn){return anyEp||anySeason||n.find(L"complete")!=wstring::npos||n.find(L"сезон")!=wstring::npos||n.find(L"season")!=wstring::npos||n.find(L"сери")!=wstring::npos;}
  if(!ep)return seasonHit;
  return anyEp?epHit:seasonHit;
}
static void followCheck(){
  std::vector<Follow>copy;{std::lock_guard<std::mutex>l(gFolMx);copy=gFollow;}bool ru=gRu;
  for(auto&f:copy){int S,E;if(!latestAired(f.title,S,E))continue;
    if(f.s==0&&f.e==0){std::lock_guard<std::mutex>l(gFolMx);for(auto&g:gFollow)if(g.title==f.title){g.s=S;g.e=E;}followSave();continue;}
    if(S<f.s||(S==f.s&&E<=f.e))continue;
    wchar_t sf[24];swprintf(sf,24,L" S%02dE%02d",S,E);wstring q;for(wchar_t ch:f.title)q+=iswalnum(ch)?ch:L' ';q+=sf;
    std::vector<TorRes>out;std::set<string>seen;
    auto run=[&](const wstring&qq){string bb;if(!httpGet(L"https://apibay.org/q.php?cat=0&q="+urlEncW(qq),bb))return;J j=jsonOf(bb);for(auto&it:j.a){string h=it["info_hash"].s;if(h.size()!=40||h.find_first_not_of('0')==string::npos||!seen.insert(h).second)continue;TorRes t;t.name=W(it["name"].s);t.hash=h;t.size=_atoi64(it["size"].s.c_str());t.seeds=atoi(it["seeders"].s.c_str());out.push_back(t);}};
    run(q);if(ru){run(q+L" rus");rutorSearch(q,out,seen);}
    out.erase(std::remove_if(out.begin(),out.end(),[](const TorRes&t){return t.seeds<2||t.size<100LL*1024*1024;}),out.end());
    out.erase(std::remove_if(out.begin(),out.end(),[&](const TorRes&t){return !seriesMatch(t.name,f.title,S,E);}),out.end());
    std::stable_sort(out.begin(),out.end(),[ru](const TorRes&a,const TorRes&b){bool pa=ruLike(a.name)==ru,pb=ruLike(b.name)==ru;if(pa!=pb)return pa;return a.seeds>b.seeds;});
    if(out.empty())continue;
    string enc;for(unsigned char ch:U(out[0].name)){if(isalnum(ch)||ch=='-'||ch=='_'||ch=='.')enc+=(char)ch;else{char x[8];snprintf(x,8,"%%%02X",ch);enc+=x;}}
    PostMessageW(gWnd,WM_APP+21,0,(LPARAM)new wstring(f.title+sf+L"\n"+W("magnet:?xt=urn:btih:"+out[0].hash+"&dn="+enc)));
    {std::lock_guard<std::mutex>l(gFolMx);for(auto&g:gFollow)if(g.title==f.title){g.s=S;g.e=E;}followSave();}}
}
static void followLoop(){followLoad();for(int i=0;i<20&&gRun;i++)Sleep(1000);while(gRun){followCheck();for(int i=0;i<1800&&gRun&&!gFolKick;i++)Sleep(1000);gFolKick=false;}}
static bool wrongKind(const wstring&name,int kind){
  if(kind==3)return false;wstring l=name;for(auto&ch:l)ch=towlower(ch);
  bool episode=l.find(L"season")!=wstring::npos||l.find(L"сезон")!=wstring::npos||l.find(L"серии")!=wstring::npos;
  for(size_t i=0;i+3<l.size()&&!episode;i++)if(l[i]==L's'&&iswdigit(l[i+1])&&iswdigit(l[i+2])&&(i==0||!iswalnum(l[i-1]))&&(l[i+3]==L'e'||!iswalnum(l[i+3])))episode=true;
  if(kind==1){if(episode)return true;for(auto k:{L"1080p",L"720p",L"2160p",L"480p",L"bdrip",L"bdremux",L"web-dl",L"webrip",L"hdrip",L"dvdrip",L"hdtv",L"bluray",L"x264",L"x265",L"h264",L"h.264",L"hevc",L"xvid",L".mkv",L".mp4",L".avi"})if(l.find(k)!=wstring::npos)return true;return false;}
  for(auto k:{L"repack",L"fitgirl",L"portable",L"[p]",L"[dodi",L"-codex",L"[gog]"})if(l.find(k)!=wstring::npos)return true;
  return kind==0&&episode;
}
static std::atomic<int>gTorGen{0};
static void loadTors(wstring name,int kind,wstring suffix){
  int gen=++gTorGen;int year=0;bool typed=false;
  {std::lock_guard<std::mutex>l(gDiscMx);const wstring&sb=gDet.sub;typed=sb==L"Search"||sb==L"Поиск";if(sb.size()>=4){int y=_wtoi(sb.c_str()+sb.size()-4);if(y>1900&&y<2100)year=y;}}
  {std::lock_guard<std::mutex>l(gDiscMx);gTors.clear();gTorState=1;gDiscScroll=0;gDiscTarget=0;}
  bool ru=gRu;
  std::thread([name,kind,suffix,ru,gen,year,typed]{wstring q;for(wchar_t ch:name)q+=iswalnum(ch)?ch:L' ';q+=suffix;
    string b;std::vector<TorRes>out;std::set<string>seen;bool ok=false;
    auto run=[&](const wstring&qq){string bb;if(!httpGet(L"https://apibay.org/q.php?cat="+wstring(kind==1?L"400":kind==2?L"0":L"200")+L"&q="+urlEncW(qq),bb))return;ok=true;J j=jsonOf(bb);
      for(auto&it:j.a){string h=it["info_hash"].s;if(h.size()!=40||h.find_first_not_of('0')==string::npos)continue;if(!seen.insert(h).second)continue;TorRes t;t.name=W(it["name"].s);t.hash=h;t.size=_atoi64(it["size"].s.c_str());t.seeds=atoi(it["seeders"].s.c_str());out.push_back(t);}};
    {wstring base=q.substr(0,q.size()-suffix.size());run(q);if(ru){run(q+L" rus");run(q+L" dub");rutorSearch(q,out,seen);if(!out.empty())ok=true;}
      int sn=0,ep=0;if(!suffix.empty()){swscanf(suffix.c_str(),L" S%dE%d",&sn,&ep);if(!ep)swscanf(suffix.c_str(),L" S%d",&sn);}
      auto strict=[&]{if(kind==2)out.erase(std::remove_if(out.begin(),out.end(),[&](const TorRes&t){return !seriesMatch(t.name,name,sn,ep);}),out.end());
        else if((kind==0||kind==1)&&!typed)out.erase(std::remove_if(out.begin(),out.end(),[&](const TorRes&t){int a=-1;return !sameShow(t.name,name,a,kind,year);}),out.end());};strict();
      if(out.empty()&&!suffix.empty()){
        run(base+L" season "+std::to_wstring(sn));if(ep)run(base+L" "+std::to_wstring(sn)+L"x"+(ep<10?L"0":L"")+std::to_wstring(ep));if(ru)run(base+L" сезон "+std::to_wstring(sn));strict();}}
    out.erase(std::remove_if(out.begin(),out.end(),[kind](const TorRes&t){return wrongKind(t.name,kind);}),out.end());
    std::stable_sort(out.begin(),out.end(),[ru](const TorRes&a,const TorRes&b){bool pa=ruLike(a.name)==ru,pb=ruLike(b.name)==ru;if(pa!=pb)return pa;return a.seeds>b.seeds;});if(out.size()>40)out.resize(40);
    {std::lock_guard<std::mutex>l(gDiscMx);if(gen==gTorGen&&gDet.title==name&&gDet.kind==kind){gTors=out;gTorState=ok?2:3;}}PostMessageW(gWnd,WM_APP+16,0,0);}).detach();
}
static wstring epSuffix(){if(!gSeason)return L"";wchar_t b[24];if(gEp)swprintf(b,24,L" S%02dE%02d",gSeason,gEp);else swprintf(b,24,L" S%02d",gSeason);return b;}
static wstring gSpec;static int gSpecLv=0;
static string lowered(string x){for(auto&c:x)c=(char)tolower((unsigned char)c);for(auto k:{"(tm)","(r)","\xE2\x84\xA2","\xC2\xAE"}){size_t z;while((z=x.find(k))!=string::npos)x.erase(z,strlen(k));}size_t z;while((z=x.find("  "))!=string::npos)x.erase(z,1);return x;}
static int gpuScore(const string&text,bool own){
  static const std::pair<const char*,int>T[]={
    {"rtx 5090",38000},{"rtx 5080",36000},{"rtx 5070 ti",32000},{"rtx 5070",28000},{"rtx 5060 ti",22000},{"rtx 5060",20500},{"rtx 5050",17000},
    {"rtx 4090",38000},{"rtx 4080",34500},{"rtx 4070 ti",31500},{"rtx 4070",27000},{"rtx 4060 ti",22500},{"rtx 4060",19500},{"rtx 4050",17000},
    {"rtx 3090",26000},{"rtx 3080",25000},{"rtx 3070",22000},{"rtx 3060 ti",20000},{"rtx 3060",17000},{"rtx 3050",12500},
    {"rtx 2080",19000},{"rtx 2070",16500},{"rtx 2060",14000},{"rtx 2050",9000},
    {"gtx 1660",12000},{"gtx 1650",7800},{"gtx 1630",6000},{"gtx 1080",15500},{"gtx 1070",13500},{"gtx 1060",10000},{"gtx 1050 ti",6300},{"gtx 1050",5000},
    {"gtx 980",11000},{"gtx 970",9600},{"gtx 960",6000},{"gtx 950",5300},{"gtx 780",8000},{"gtx 770",6000},{"gtx 760",4700},{"gtx 750 ti",3900},{"gtx 750",3300},
    {"gtx 680",5400},{"gtx 670",5200},{"gtx 660",4000},{"gtx 650",1800},{"gtx 580",4900},{"gtx 570",4200},{"gtx 560",3000},{"gtx 550",1700},{"gtx 480",4400},{"gtx 470",3500},{"gtx 460",2500},{"gtx 260",1300},
    {"gt 1030",2600},{"gt 730",850},{"gt 640",1100},{"gt 440",700},{"gt 430",600},{"gt 240",600},{"geforce 9800",750},{"geforce 8800",700},{"geforce 8600",250},
    {"mx150",2200},{"mx250",2400},{"mx330",2300},{"mx350",3500},{"mx450",3800},{"mx550",5000},{"mx570",6500},
    {"rx 9070",26000},{"rx 9060",20000},{"rx 7900",27000},{"rx 7800",23000},{"rx 7700",20000},{"rx 7600",16500},{"rx 6900",23000},{"rx 6800",21000},{"rx 6700",18000},{"rx 6600",14500},{"rx 6500",9000},{"rx 6400",7000},
    {"rx 5700",15500},{"rx 5600",13000},{"rx 5500",9000},{"rx 590",9500},{"rx 580",8900},{"rx 570",7000},{"rx 560",3700},{"rx 550",2800},{"rx 480",8600},{"rx 470",7500},{"rx 460",3900},{"rx vega",12000},
    {"r9 390",9500},{"r9 290",9000},{"r9 280",6500},{"r9 270",5000},{"r9 380",6200},{"r7 370",4600},{"r7 260",3000},{"r7 250",1600},
    {"hd 7970",6300},{"hd 7950",5500},{"hd 7870",4500},{"hd 7850",3800},{"hd 7770",2400},{"hd 7750",1900},{"hd 6970",3600},{"hd 6950",3200},{"hd 6870",2900},{"hd 6850",2500},{"hd 6770",1700},{"hd 6670",1000},{"hd 5870",2900},{"hd 5850",2400},{"hd 5770",1700},{"hd 4870",1400},{"hd 4850",1100},
    {"arc b580",16000},{"arc a770",13500},{"arc a750",12500},{"arc a580",11000},{"arc a380",5500},{"arc a3",4500},{"arc graphics",6000},
    {"890m",8000},{"780m",6500},{"760m",5500},{"680m",5800},{"660m",4500},{"iris xe",2600},{"iris plus",1500},{"iris",1200},{"uhd graphics 6",900},{"uhd graphics",1300},
    {"vega 11",2100},{"vega 8",1800},{"vega 7",2000},{"vega 6",1700},{"vega 3",1100},{"radeon graphics",2200},
    {"hd graphics 5",800},{"hd graphics 6",950},{"hd graphics 4",500},{"hd graphics 3",300},{"hd graphics",450},{"hd 4000",450},{"hd 3000",300}};
  string t=lowered(text);int best=0;std::vector<bool>used(t.size(),false);
  for(auto&e:T){size_t n=strlen(e.first),p=0;while((p=t.find(e.first,p))!=string::npos){if(!used[p]){for(size_t k=p;k<p+n;k++)used[k]=true;int v=e.second;string tail=t.substr(p+n,7);
        if(!tail.compare(0,3," ti")&&!strstr(e.first," ti"))v=v*115/100;else if(!tail.compare(0,6," super"))v=v*112/100;else if(!tail.compare(0,3," xt"))v=v*110/100;
        if(own&&(t.find("laptop")!=string::npos||t.find("max-q")!=string::npos))v=v*80/100;
        if(!best||(own?v>best:v<best))best=v;}p+=n;}}
  return best;
}
static int ownGpu(wstring&name){
  SYSTEM_POWER_STATUS ps={};bool laptop=GetSystemPowerStatus(&ps)&&ps.BatteryFlag!=128&&ps.BatteryFlag!=255;
  int best=0;for(int i=0;i<12;i++){wchar_t k[160];swprintf(k,160,L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\%04d",i);wchar_t v[256]={0};DWORD sz=sizeof v-2;
    if(RegGetValueW(HKEY_LOCAL_MACHINE,k,L"DriverDesc",RRF_RT_REG_SZ,0,v,&sz)!=ERROR_SUCCESS)continue;int sc=gpuScore(U(v),true);string l=lowered(U(v));
    bool card=false;for(auto m:{"rtx ","gtx ","rx 5","rx 6","rx 7","rx 9"})if(l.find(m)!=string::npos)card=true;
    if(laptop&&card&&l.find("laptop")==string::npos&&l.find("max-q")==string::npos)sc=sc*75/100;
    if(sc>best){best=sc;name=v;}}
  return best;
}
static string reqLine(const string&html,const char*key){
  size_t p=html.find(key);if(p==string::npos)return "";p+=strlen(key);size_t e=html.find("<li",p);string x=html.substr(p,e==string::npos?200:e-p),o;bool tag=false;for(char c:x){if(c=='<')tag=true;else if(c=='>')tag=false;else if(!tag)o+=c;}return o;
}
static int reqRam(const string&html){string x=lowered(reqLine(html,"Memory:"));size_t p=x.find("gb");if(p==string::npos)return 0;size_t e=p;while(e>0&&x[e-1]==' ')e--;size_t a=e;while(a>0&&isdigit((unsigned char)x[a-1]))a--;return atoi(x.substr(a,e-a).c_str());}
static int reqGpu(const string&html){
  string x=reqLine(html,"Graphics:");if(x.empty())x=reqLine(html,"Video Card:");int s=gpuScore(x,false);if(s)return s;x=lowered(x);
  static const std::pair<const char*,int>V[]={{"12 gb",17000},{"8 gb",9000},{"6 gb",7000},{"4 gb",3000},{"3 gb",2500},{"2 gb",1200},{"1 gb",600},{"512 mb",350},{"256 mb",200}};
  for(auto&e:V){string a=e.first;string b=a;b.erase(b.find(' '),1);if(x.find(a)!=string::npos||x.find(b)!=string::npos)return e.second;}
  return 0;
}
static int cpuScore(const string&text,bool own,string*found){
  string t=lowered(text);int best=0;auto digit=[&](size_t p){return p<t.size()&&isdigit((unsigned char)t[p]);};
  auto add=[&](int v,size_t a,size_t e){if(v>0&&(!best||(own?v>best:v<best))){best=v;if(found)*found=t.substr(a,e-a);}};
  for(size_t p=0;p+3<t.size();p++){
    if(t[p]=='i'&&(t[p+1]=='3'||t[p+1]=='5'||t[p+1]=='7'||t[p+1]=='9')&&(t[p+2]=='-'||t[p+2]==' ')&&digit(p+3)){
      size_t a=p+3,e=a;while(digit(e))e++;int len=(int)(e-a);if(len<3||len>5)continue;int two=len>=2?(t[a]-'0')*10+t[a+1]-'0':0;
      int gen=len==3?1:len==5?two:(two>=10&&two<=14)?two:t[a]-'0';size_t z=e;while(z<t.size()&&isalnum((unsigned char)t[z]))z++;string sf=t.substr(e,z-e);
      static const int G[]={65,75,100,108,118,128,135,145,190,205,220,250,330,380,390};int v=G[std::min(gen,14)];
      v=v*(t[p+1]=='3'?70:t[p+1]=='5'?100:t[p+1]=='7'?120:135)/100;
      if(sf.find('h')!=string::npos)v=v*85/100;else if(sf.find('u')!=string::npos||sf.find('y')!=string::npos)v=v*(gen<8?50:60)/100;else if(sf.find('g')!=string::npos)v=v*65/100;else if(sf.find('p')!=string::npos)v=v*75/100;
      add(v,p,z);}
    if(!t.compare(p,6,"ryzen ")&&digit(p+6)){
      int tier=t[p+6]-'0';size_t a=p+7;while(a<t.size()&&!digit(a))a++;size_t e=a;while(digit(e))e++;if(e-a<3||a>p+14)continue;
      int ser=e-a>=4?t[a]-'0':7;static const int R[]={170,170,185,250,260,320,330,390,390,420};int v=R[ser]*(tier==3?75:tier==5?100:tier==7?115:130)/100;
      size_t z=e;while(z<t.size()&&isalnum((unsigned char)t[z]))z++;string sf=t.substr(e,z-e);if(sf.find('h')!=string::npos)v=v*85/100;else if(sf.find('u')!=string::npos)v=v*65/100;add(v,p,z);}
  }
  static const std::pair<const char*,int>O[]={{"core ultra 9",420},{"core ultra 7",380},{"core ultra 5",340},{"fx-8",115},{"fx 8",115},{"fx-6",95},{"fx 6",95},{"fx-4",75},{"fx 4",75},{"phenom",70},{"core 2 quad",65},{"core 2 duo",40},{"core2 duo",40},{"a10-",60},{"a8-",55},{"pentium g",80},{"pentium",60},{"celeron",45},{"athlon",70},{"n100",130}};
  if(!best)for(auto&e:O){size_t p=t.find(e.first);if(p!=string::npos){int v=e.second;if(own&&v>=340&&t.find('u',p+12)!=string::npos)v=v*70/100;add(v,p,p+strlen(e.first));}}
  return best;
}
static int ownCpu(wstring&name){
  wchar_t v[256]={0};DWORD sz=sizeof v-2;if(RegGetValueW(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",L"ProcessorNameString",RRF_RT_REG_SZ,0,v,&sz)!=ERROR_SUCCESS)return 0;
  string f;int s=cpuScore(U(v),true,&f);name=W(f);return s;
}
static string plainName(const string&x){string o;for(unsigned char c:lowered(x))if(c<128&&isalnum(c))o+=(char)c;return o;}
static bool sameGame(const string&a,const string&b){
  string x=plainName(a),y=plainName(b);if(x.empty()||y.empty())return false;if(x==y)return true;
  for(auto k:{"goty","gameoftheyearedition","definitiveedition","specialedition","enhancedition","enhancededition","remastered","completeedition","legacy"})if(x+k==y||y+k==x)return true;
  return false;
}
static string builtinReq(const string&title){
  static const std::pair<const char*,const char*>B[]={{"fortnite","Processor: i3-3225<li>Memory: 8 GB<li>Graphics: Intel HD 4000<li>"},{"valorant","Processor: Core 2 Duo<li>Memory: 4 GB<li>Graphics: Intel HD 4000<li>"},{"minecraft","Processor: i3-3210<li>Memory: 4 GB<li>Graphics: Intel HD 4000<li>"},{"leagueoflegends","Processor: i3-530<li>Memory: 4 GB<li>Graphics: HD 4000<li>"},{"genshinimpact","Processor: i5-3470<li>Memory: 8 GB<li>Graphics: GT 1030<li>"}};
  string x=plainName(title);for(auto&e:B)if(x==e.first)return e.second;return "";
}
static void checkSpecs(const Card&c){
  wstring title=c.title,img=c.img;
  std::thread([title,img]{
    auto put=[&](const wstring&t,int lv){{std::lock_guard<std::mutex>l(gDiscMx);if(gDet.title!=title||gDet.kind!=1)return;gSpec=t;gSpecLv=lv;}PostMessageW(gWnd,WM_APP+16,0,0);};
    put(tr(L"Checking…",L"Проверяем…"),0);
    wstring unknown=tr(L"Unknown",L"Не проверить");
    string id,u=U(img),b;size_t p=u.find("/apps/");if(p!=string::npos)id=std::to_string(atoi(u.c_str()+p+6));
    string mn=builtinReq(U(title)),rc;
    if(mn.empty()){
      if(id.empty()&&httpGet(L"https://store.steampowered.com/api/storesearch/?l=english&cc=us&term="+urlEncW(title),b)){J j=jsonOf(b);for(auto&it:j["items"].a)if(sameGame(it["name"].s,U(title))){id=it["id"].s;break;}}
      if(id.empty()||id=="0"||!httpGet(L"https://store.steampowered.com/api/appdetails?l=english&appids="+W(id),b)){put(unknown,0);return;}
      J j=jsonOf(b);J req=j[id.c_str()]["data"]["pc_requirements"];mn=req["minimum"].s;rc=req["recommended"].s;
    }
    MEMORYSTATUSEX ms={sizeof ms};GlobalMemoryStatusEx(&ms);int ram=(int)((ms.ullTotalPhys+(1ULL<<30)-1)>>30);wstring gn;int gpu=ownGpu(gn);
    int mr=reqRam(mn),mg=reqGpu(mn);if(mn.empty()||(!mr&&!mg)){put(unknown,0);return;}
    wstring cn;int cpu=ownCpu(cn);int mc=cpuScore(reqLine(mn,"Processor:"),false,0);bool ck=cpu&&mc;
    bool gk=mg&&gpu;
    if(mr&&ram<mr){put(tr(L"✗ Won't run · RAM",L"✗ Не потянет · ОЗУ"),2);return;}
    if(ck&&cpu*10<mc*9){put(tr(L"✗ Won't run · processor",L"✗ Не потянет · процессор"),2);return;}
    if(!gk){put(unknown,0);return;}
    if(gpu<mg){put(tr(L"✗ Won't run · graphics",L"✗ Не потянет · видеокарта"),2);return;}
    int rg=reqGpu(rc);bool high=gpu*10>=mg*16||(rg&&gpu>=rg&&gpu*10>=mg*13);
    if(!high){put(tr(L"~ Low, 720p",L"~ Только минималки"),1);return;}
    if(ck&&cpu*10<mc*13){put(tr(L"~ Will lag",L"~ Будет лагать"),1);return;}
    put(tr(L"✓ Will run",L"✓ Потянет"),3);}).detach();
}
static string seriesBase(const string&title){
  string t=lowered(title);size_t z;while((z=t.find("\xE2\x80\x99"))!=string::npos)t.replace(z,3,"'");
  for(auto k:{"assassin's creed","call of duty","need for speed","grand theft auto","red dead","far cry","resident evil","the witcher","the elder scrolls","fallout","battlefield","dark souls","mafia","metro","hitman","tomb raider","doom","god of war","spider-man","portal","left 4 dead","half-life","dying light","borderlands","just cause","watch dogs","watch_dogs","mass effect","dragon age","total war","civilization","sniper elite","farming simulator","euro truck simulator","the sims","rainbow six","ghost recon","splinter cell","forza","far cry","prince of persia","silent hill","metal gear","final fantasy","mortal kombat","tekken","fifa","nba 2k","wwe 2k","the last of us","horizon","uncharted","the forest","subnautica","bioshock","crysis","stalker","s.t.a.l.k.e.r","serious sam","the evil within","dead space","dead island","saints row","sleeping dogs","hollow knight","hades"})if(t.find(k)!=string::npos)return k;
  size_t p=t.find(':');if(p!=string::npos&&p>2)t=t.substr(0,p);p=t.find(" - ");if(p!=string::npos&&p>2)t=t.substr(0,p);
  for(;;){while(!t.empty()&&t.back()==' ')t.pop_back();size_t sp=t.find_last_of(' ');if(sp==string::npos)break;string w=t.substr(sp+1);bool num=!w.empty(),rom=!w.empty();for(char ch:w){if(!isdigit((unsigned char)ch))num=false;if(!strchr("ivx",ch))rom=false;}
    if(num||rom||w=="remastered"||w=="redux")t=t.substr(0,sp);else break;}
  return t;
}
static void loadGameSeries(const Card&c){
  wstring name=c.title,img=c.img;
  std::thread([name,img]{
    string base=seriesBase(U(name)),want=plainName(base);if(want.size()<3)return;
    string u=U(img);size_t q=u.find("/apps/");int self=q==string::npos?0:atoi(u.c_str()+q+6);
    std::vector<std::pair<int,string>>found;std::set<int>ids;std::set<string>names={plainName(U(name))};
    auto add=[&](int id,const string&nm){
      if(id<=0||id==self||nm.empty())return;string pl=plainName(nm);if(pl.find(want)==string::npos)return;
      string lw=lowered(nm);for(auto k:{"upgrade","deluxe","soundtrack","dlc","season pass","pre-purchase","pre-order","preorder","bonus","demo","artbook","art book","expansion","bundle","supporter","ultimate edition","collector","playtest"," pack","server","benchmark"," kit","trailer"})if(lw.find(k)!=string::npos)return;
      if(!ids.insert(id).second||!names.insert(pl).second)return;found.push_back({id,nm});};
    string b;
    if(httpGet(L"https://store.steampowered.com/search/results/?json=1&category1=998&count=50&l=english&cc=us&term="+urlEncW(W(base)),b)){J j=jsonOf(b);for(auto&it:j["items"].a){string lg=it["logo"].s;size_t p=lg.find("apps");if(p==string::npos)continue;p+=4;while(p<lg.size()&&!isdigit((unsigned char)lg[p]))p++;add(atoi(lg.c_str()+p),it["name"].s);}}
    if(found.empty()&&httpGet(L"https://store.steampowered.com/api/storesearch/?l=english&cc=us&term="+urlEncW(W(base)),b)){J j=jsonOf(b);for(auto&it:j["items"].a)add(atoi(it["id"].s.c_str()),it["name"].s);}
    if(found.empty())return;std::sort(found.begin(),found.end());if(found.size()>24)found.resize(24);
    std::vector<Card>v;for(auto&f:found){Card x;x.title=W(f.second);x.kind=1;x.sub=kindSub(1,L"");string a="https://cdn.cloudflare.steamstatic.com/steam/apps/"+std::to_string(f.first);x.img=W(a+"/library_600x900.jpg");x.img2=W(a+"/header.jpg");v.push_back(x);}
    {std::lock_guard<std::mutex>l(gDiscMx);if(gDet.title!=name||gDet.kind!=1)return;gFran=v;}PostMessageW(gWnd,WM_APP+16,0,0);}).detach();
}
static void openCard(const Card&c){
  {std::lock_guard<std::mutex>l(gDiscMx);gDet=c;gDetOn=true;gDiscScroll=0;gDiscTarget=0;gSimilar.clear();gFran.clear();gSeasonCnt.clear();gSeason=0;gEp=0;gSpec.clear();}gEpPage=-1;gAllTors=false;
  loadTors(c.title,c.kind,L"");if(c.kind==1){checkSpecs(c);loadGameSeries(c);}
  if(c.kind!=1){wstring name=c.title;string selfId=c.id;int kd=c.kind;std::thread([name,selfId,kd]{
      wstring base=name;size_t p=base.find(L':');if(p!=wstring::npos&&p>2)base=base.substr(0,p);p=base.find(L" - ");if(p!=wstring::npos&&p>2)base=base.substr(0,p);
      for(;;){while(!base.empty()&&base.back()==L' ')base.pop_back();size_t sp=base.find_last_of(L' ');if(sp==wstring::npos)break;wstring last=base.substr(sp+1),lw=last;for(auto&ch:lw)ch=towlower(ch);bool num=!last.empty();for(wchar_t ch:last)if(!iswdigit(ch))num=false;bool rom=true;for(wchar_t ch:last)if(!wcschr(L"IVXivx",ch))rom=false;
        if(num||rom||lw==L"part"||lw==L"chapter")base=base.substr(0,sp);else break;}
      if(base.size()<3)return;wstring lq=base;for(auto&ch:lq)ch=towlower(ch);wstring first=lq.substr(0,1);if(!iswalnum(first[0]))first=L"x";
      string b;if(!httpGet(L"https://v3.sg.media-imdb.com/suggestion/"+first+L"/"+urlEncW(lq)+L".json",b))return;J j=jsonOf(b);std::vector<std::pair<int,Card>>o;
      for(auto&it:j["d"].a){string nm=it["l"].s,qid=it["qid"].s,id=it["id"].s;if(nm.empty()||id.compare(0,2,"tt")!=0||id==selfId||qid.empty()||qid.find("videoGame")!=string::npos||qid.find("podcast")!=string::npos||qid.find("music")!=string::npos)continue;
        wstring t=W(nm),lt=t;for(auto&ch:lt)ch=towlower(ch);if(lt.compare(0,lq.size(),lq)!=0)continue;if(t==name)continue;
        Card c;c.title=t;c.kind=(qid.find("tvSeries")!=string::npos||qid.find("tvMiniSeries")!=string::npos)?2:0;c.id=id;c.sub=kindSub(c.kind,W(it["y"].s));wstring u=W(it["i"]["imageUrl"].s);if(u.empty())continue;size_t q=u.find(L"._V1_");if(q!=wstring::npos)u=u.substr(0,q)+L"._V1_UX340_.jpg";c.img=u;o.push_back({atoi(it["y"].s.c_str()),c});if(o.size()>=8)break;}
      if(o.empty())return;std::stable_sort(o.begin(),o.end(),[](auto&a,auto&b){return a.first<b.first;});std::vector<Card>v;for(auto&x:o)v.push_back(x.second);
      {std::lock_guard<std::mutex>l(gDiscMx);if(gDet.title==name&&gDet.kind==kd)gFran=v;}PostMessageW(gWnd,WM_APP+16,0,0);
      for(size_t i=0;i<v.size();i++){double r;wstring rs;fetchRatings(v[i].id,r,rs);if(r>0){std::lock_guard<std::mutex>l(gDiscMx);if(gDet.title!=name||gDet.kind!=kd)return;if(i<gFran.size()&&gFran[i].id==v[i].id){gFran[i].rating=r;}PostMessageW(gWnd,WM_APP+16,0,0);}}}).detach();}
  if(c.kind!=1&&c.id.compare(0,2,"tt")==0){string id=c.id;wstring name=c.title;int kd=c.kind;std::thread([id,name,kd]{string b;if(!httpGet(L"https://api.imdbapi.dev/titles/"+W(id),b))return;J j=jsonOf(b);string g=j["genres"].a.empty()?"":j["genres"].a[0].s;if(g.empty())return;
      if(!httpGet(wstring(L"https://api.imdbapi.dev/titles?types=")+(kd==0?L"MOVIE":L"TV_SERIES")+L"&genres="+W(g)+L"&sortBy=SORT_BY_POPULARITY&sortOrder=ASC&minVoteCount=20000",b))return;J k=jsonOf(b);std::vector<Card>o;
      for(auto&it:k["titles"].a){if(it["id"].s==id)continue;string nm=it["primaryTitle"].s;if(nm.empty()||it["primaryImage"]["url"].s.empty())continue;Card c;c.title=W(nm);c.kind=kd;c.id=it["id"].s;c.sub=kindSub(kd,W(it["startYear"].s));c.rating=atof(it["rating"]["aggregateRating"].s.c_str());wstring u=W(it["primaryImage"]["url"].s);size_t p=u.find(L"._V1_");if(p!=wstring::npos)u=u.substr(0,p)+L"._V1_UX340_.jpg";c.img=u;o.push_back(c);if(o.size()>=8)break;}
      {std::lock_guard<std::mutex>l(gDiscMx);if(gDet.title==name&&gDet.kind==kd)gSimilar=o;}PostMessageW(gWnd,WM_APP+16,0,0);}).detach();}
  if((c.kind==0||c.kind==2)&&(c.id.empty()||c.id.compare(0,2,"tt")==0)&&c.rt.empty()){string cid=c.id;wstring name=c.title;int kk=c.kind;std::thread([cid,name,kk]{string id=cid.empty()?findImdb(name,kk):cid;if(id.empty())return;double r;wstring rs;fetchRatings(id,r,rs);if(r>0||!rs.empty()){{std::lock_guard<std::mutex>l(gDiscMx);if(gDet.title==name&&gDet.kind==kk){if(r>0)gDet.rating=r;gDet.rt=rs;}}PostMessageW(gWnd,WM_APP+16,0,0);}}).detach();}
  if(c.kind==2){wstring name=c.title;std::thread([name]{string b;if(httpGet(L"https://api.tvmaze.com/singlesearch/shows?embed=episodes&q="+urlEncW(name),b)){J j=jsonOf(b);std::vector<int>cnt;
      for(auto&e:j["_embedded"]["episodes"].a){int sn=atoi(e["season"].s.c_str());if(sn<=0||sn>60)continue;if((int)cnt.size()<=sn)cnt.resize(sn+1,0);cnt[sn]++;}
      std::lock_guard<std::mutex>l(gDiscMx);if(gDet.title==name&&gDet.kind==2)gSeasonCnt=cnt;}PostMessageW(gWnd,WM_APP+16,0,0);}).detach();}
}
static void addTorrentMagnet(const TorRes&t){
  string enc;for(unsigned char ch:U(t.name)){if(isalnum(ch)||ch=='-'||ch=='_'||ch=='.')enc+=(char)ch;else{char x[8];snprintf(x,8,"%%%02X",ch);enc+=x;}}
  gStayPage=true;addLink(W("magnet:?xt=urn:btih:"+t.hash+"&dn="+enc));gStayPage=false;
}
static RECT navSearchRect(const RECT&c){int m=P(28);return {c.right-m-P(260),P(14),c.right-m,P(54)};}
static void drawGear(HDC d,RECT r,bool hv){
  G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);float q=P(100)/100.f,cx=(r.left+r.right)/2.f,cy=(r.top+r.bottom)/2.f;
  G::Color c=hv?T(0x161618,0xF2F2F3):T(0x76767E,0x8C8C94);G::Pen p(c,1.6f*q);p.SetLineJoin(G::LineJoinRound);
  G::PointF v[32];const float off[4]={-15.f,-9.f,9.f,15.f},rad[4]={6.8f,9.2f,9.2f,6.8f};
  for(int k=0;k<8;k++)for(int j=0;j<4;j++){float a=(45.f*k+off[j])*3.14159265f/180;v[k*4+j]=G::PointF(cx+rad[j]*q*cosf(a),cy+rad[j]*q*sinf(a));}
  g.DrawPolygon(&p,v,32);g.DrawEllipse(&p,cx-3*q,cy-3*q,6*q,6*q);
}
static double gNavX=-1;static int gNavW=0;static bool gNavMoving=false;
static void drawNav(HDC d,RECT c){
  int m=P(28);RECT gr={m,P(20),m+P(36),P(56)};bool hv=PtInRect(&gr,gMouse);
  if(hv){G::Color bg=T(0xEFEFF1,0x24242A);fill(d,gr,10,bg,bg);}
  drawGear(d,gr,hv);gBtns.push_back({gr,6,""});
  int x=m+P(52);SelectObject(d,fNav);
  const wchar_t*tabs[2]={tr(L"Home",L"Главная"),tr(L"Downloads",L"Загрузки")};int cmds[2]={70,71};double tx=-1;int tw=0;
  for(int k=0;k<2;k++){SIZE sz;GetTextExtentPoint32W(d,tabs[k],lstrlenW(tabs[k]),&sz);RECT r={x-P(10),P(14),x+sz.cx+P(10),P(58)};bool act=(k==0&&(gPage==0||gPage==2))||(k==1&&gPage==1);if(k==0&&gPage==2)act=false;
    bool h2=PtInRect(&r,gMouse);text(d,tabs[k],{x,P(20),x+sz.cx+P(4),P(52)},fNav,act||h2?FG:DIM,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    if(act){tx=x;tw=sz.cx;}
    gBtns.push_back({r,cmds[k],""});x+=sz.cx+P(30);}
  if(!gNavMoving&&tx>=0){gNavX=tx;gNavW=tw;}
  if((!gNavMoving&&tx>=0)||(gNavMoving&&gNavX>=0))flat(d,{(int)(gNavX+0.5),P(54),(int)(gNavX+0.5)+gNavW,P(56)},0x161618,0xF2F2F3,1);
  RECT sr=navSearchRect(c);bool focus=gSearch&&GetFocus()==gSearch;
  fill(d,sr,12,T(0xF5F5F6,0x1A1A1D),T(0xF5F5F6,0x1A1A1D),focus||gPage==2?T(0xC4C4CA,0x4A4A52):T(0xF5F5F6,0x1A1A1D));
  {G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);float q=P(10)/10.f,cx=sr.left+P(20),cy=(sr.top+sr.bottom)/2.f;G::Pen p(T(0x6B6B73,0x9A9AA2),1.7f*q);p.SetEndCap(G::LineCapRound);
    g.DrawEllipse(&p,cx-5.5f*q,cy-6*q,10*q,10*q);g.DrawLine(&p,cx+2*q,cy+2.5f*q,cx+6*q,cy+6.5f*q);}
  if(gSearch&&!IsWindowVisible(gSearch)){wchar_t t[512];GetWindowTextW(gSearch,t,512);SelectObject(d,fSmall);SetBkMode(d,TRANSPARENT);SetTextColor(d,*t?FG:DIM);
    const wchar_t*s=*t?t:tr(L"Search movies, games, series",L"Поиск фильмов, игр, сериалов");RECT r={sr.left+P(38),sr.top+P(11),sr.right-P(12),sr.top+P(29)};ExtTextOutW(d,r.left,r.top,ETO_CLIPPED,&r,s,lstrlenW(s),0);}
  gBtns.push_back({sr,72,""});
}
static void paint(HDC d,RECT c);
static void slidePage(int to,const std::function<void()>&change){
  RECT c;GetClientRect(gWnd,&c);int W=c.right,y0=P(64);hideEdit();
  HDC d=GetDC(gWnd);HDC a=CreateCompatibleDC(d),b=CreateCompatibleDC(d),f=CreateCompatibleDC(d);
  HBITMAP b1=CreateCompatibleBitmap(d,W,c.bottom),b2=CreateCompatibleBitmap(d,W,c.bottom),b3=CreateCompatibleBitmap(d,W,c.bottom);
  auto o1=SelectObject(a,b1),o2=SelectObject(b,b2),o3=SelectObject(f,b3);
  POINT sm=gMouse;gMouse={-1,-1};gNavMoving=false;paint(a,c);double ax=gNavX;int aw=gNavW;change();gNavMoving=false;paint(b,c);double bx=gNavX;int bw=gNavW;gMouse=sm;
  if(ax<0){ax=bx;aw=bw;}
  int dir=to==1?1:-1;COLORREF bgc=GetPixel(b,W-3,P(55)),fgc=gDark?RGB(242,242,243):RGB(22,22,24);HBRUSH bgb=CreateSolidBrush(bgc),fgb=CreateSolidBrush(fgc);
  LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  for(double t=0;t<1;){
    QueryPerformanceCounter(&t1);t=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart/0.26;if(t>1)t=1;
    double e=t<0.5?4*t*t*t:1-pow(-2*t+2,3)/2;
    BitBlt(f,0,0,W,y0,b,0,0,SRCCOPY);
    RECT strip={0,P(54),W,P(56)};FillRect(f,&strip,bgb);
    double ux=ax+(bx-ax)*e;int uw=(int)(aw+(bw-aw)*e);RECT ul={(int)(ux+0.5),P(54),(int)(ux+0.5)+uw,P(56)};FillRect(f,&ul,fgb);
    int xa=(int)(-dir*e*W),xb=(int)(dir*(1-e)*W);
    BitBlt(f,xa,y0,W,c.bottom-y0,a,0,y0,SRCCOPY);
    BitBlt(f,xb,y0,W,c.bottom-y0,b,0,y0,SRCCOPY);
    BitBlt(d,0,0,W,c.bottom,f,0,0,SRCCOPY);
    if(DwmFlush()!=S_OK)Sleep(8);
  }
  SelectObject(a,o1);SelectObject(b,o2);SelectObject(f,o3);DeleteObject(b1);DeleteObject(b2);DeleteObject(b3);DeleteDC(a);DeleteDC(b);DeleteDC(f);DeleteObject(bgb);DeleteObject(fgb);ReleaseDC(gWnd,d);
  showEdit();RedrawWindow(gWnd,0,0,RDW_INVALIDATE|RDW_UPDATENOW);
}
static void drawBack(HDC d,int x,int y,int cmd,const wchar_t*label){
  SelectObject(d,fText);SIZE sz;GetTextExtentPoint32W(d,label,lstrlenW(label),&sz);RECT r={x-P(4),y,x+sz.cx+P(20),y+P(38)};bool hv=PtInRect(&r,gMouse);
  text(d,label,{x,y,x+sz.cx+P(8),y+P(38)},fText,hv?FG:DIM,DT_LEFT|DT_VCENTER|DT_SINGLELINE);gBtns.push_back({r,cmd,""});
}
static std::map<std::pair<wstring,int>,std::shared_ptr<G::Bitmap>>gRound;
static std::shared_ptr<G::Bitmap> roundPoster(const wstring&url,int w,int h,int rad){
  auto key=std::make_pair(url,w);auto q=gRound.find(key);if(q!=gRound.end())return q->second;
  auto src=getImg(url);if(!src)return nullptr;
  auto bm=std::make_shared<G::Bitmap>(w,h,PixelFormat32bppPARGB);G::Graphics g(bm.get());g.SetSmoothingMode(G::SmoothingModeAntiAlias);g.SetInterpolationMode(G::InterpolationModeHighQualityBilinear);
  G::GraphicsPath path;float rd=(float)rad,L0=0,T0=0,W0=(float)w,H0=(float)h;
  path.AddArc(L0,T0,rd*2,rd*2,180,90);path.AddArc(L0+W0-rd*2,T0,rd*2,rd*2,270,90);path.AddArc(L0+W0-rd*2,T0+H0-rd*2,rd*2,rd*2,0,90);path.AddArc(L0,T0+H0-rd*2,rd*2,rd*2,90,90);path.CloseFigure();
  g.SetClip(&path);float iw=(float)src->GetWidth(),ih=(float)src->GetHeight(),ar=W0/H0,sw=iw,sh=ih,sx=0,sy=0;if(iw/ih>ar){sw=ih*ar;sx=(iw-sw)/2;}else{sh=iw/ar;sy=(ih-sh)/2;}
  g.DrawImage(src.get(),G::RectF(0,0,W0,H0),sx,sy,sw,sh,G::UnitPixel);
  if(gRound.size()>=90)gRound.clear();gRound[key]=bm;return bm;
}
struct Dib{std::shared_ptr<G::Bitmap>keep;HDC dc;HBITMAP bm;HGDIOBJ old;};static std::map<G::Bitmap*,Dib>gDib;
static void blitRound(HDC d,const std::shared_ptr<G::Bitmap>&bm,int x,int y,int w,int h){
  auto q=gDib.find(bm.get());
  if(q==gDib.end()){
    if(gDib.size()>90){for(auto&kv:gDib){SelectObject(kv.second.dc,kv.second.old);DeleteObject(kv.second.bm);DeleteDC(kv.second.dc);}gDib.clear();}
    int bw=(int)bm->GetWidth(),bh=(int)bm->GetHeight();BITMAPINFO bi={};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=bw;bi.bmiHeader.biHeight=-bh;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
    void*bits=0;HBITMAP hb=CreateDIBSection(0,&bi,DIB_RGB_COLORS,&bits,0,0);if(!hb)return;
    G::BitmapData bd;G::Rect rc(0,0,bw,bh);if(bm->LockBits(&rc,G::ImageLockModeRead,PixelFormat32bppPARGB,&bd)!=G::Ok){DeleteObject(hb);return;}
    for(int i=0;i<bh;i++)memcpy((char*)bits+(size_t)i*bw*4,(const char*)bd.Scan0+(ptrdiff_t)i*bd.Stride,(size_t)bw*4);bm->UnlockBits(&bd);
    HDC mdc=CreateCompatibleDC(d);Dib e={bm,mdc,hb,SelectObject(mdc,hb)};q=gDib.insert({bm.get(),e}).first;}
  BLENDFUNCTION f={AC_SRC_OVER,0,255,AC_SRC_ALPHA};AlphaBlend(d,x,y,w,h,q->second.dc,0,0,w,h,f);}
static wstring subOf(const Card&c){wstring r=c.sub;if(c.kind==3)r=tr(L"Actor / actress",L"Актёр / актриса");else if(r==L"Search"||r==L"Поиск")r=tr(L"Search",L"Поиск");else{size_t p=r.find(L" · ");r=kindSub(c.kind,p==wstring::npos?L"":r.substr(p+3));}if(c.rating>0){wchar_t b[16];swprintf(b,16,L"%.1f",c.rating);r+=wstring(L"  ·  IMDb ")+b;}if(!c.rt.empty())r+=L"  ·  RT "+c.rt;return r;}
static bool suspiciousTor(const TorRes&t,int kind){wstring l=t.name;for(auto&ch:l)ch=towlower(ch);for(auto k:{L".exe",L".scr",L".msi",L".bat",L".apk",L"keygen",L"activator",L"codec",L"installer"})if(l.find(k)!=wstring::npos&&!(kind==1&&wstring(k)==L".exe"))return true;if(kind!=1&&t.size>0&&t.size<30LL*1024*1024)return true;return false;}
template<class A>static std::vector<string>relPaths(const A&files,string dir){
  auto norm=[](string&x){for(auto&c:x)if(c=='\\')c='/';};norm(dir);while(!dir.empty()&&dir.back()=='/')dir.pop_back();dir+="/";
  std::vector<string>v;for(size_t k=0;k<files.size();k++){string p=files[k]["path"].s;norm(p);if(!p.compare(0,dir.size(),dir))p=p.substr(dir.size());if(p.empty())p="—";v.push_back(p);}
  if(v.size()>1){size_t s0=v[0].find('/');if(s0!=string::npos){string top=v[0].substr(0,s0+1);bool all=true;for(auto&p:v)if(p.compare(0,top.size(),top))all=false;if(all)for(auto&p:v)p=p.substr(top.size());}}
  return v;
}
static std::vector<Card>shownRes(){std::vector<Card>v;for(auto&x:gRes)if(gActors||x.kind!=3)v.push_back(x);return v;}
static void drawCard(HDC d,RECT r,const Card&cd,int cmd,const string&gid){
  int ph=(r.right-r.left)*3/2;RECT pr={r.left,r.top,r.right,r.top+ph};bool hv=PtInRect(&pr,gMouse)||PtInRect(&r,gMouse);
  auto bm=roundPoster(cd.img,pr.right-pr.left,ph,P(12));
  if(!bm&&!cd.img2.empty()){bool failed;{std::lock_guard<std::mutex>l(gDiscMx);auto q=gImgs.find(cd.img);failed=q!=gImgs.end()&&!q->second;}if(failed)bm=roundPoster(cd.img2,pr.right-pr.left,ph,P(12));}
  G::Color ph0=T(0xEFEFF1,0x1E1E22);
  if(bm)blitRound(d,bm,pr.left,pr.top,pr.right-pr.left,ph);
  else fill(d,pr,12,ph0,ph0);
  if(!bm){wstring ch=cd.title.substr(0,1);text(d,ch,pr,fTitle,DIM,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
  if(hv){G::Color e=T(0x161618,0xF2F2F3);G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);G::Pen p(e,2.f*P(10)/10.f);G::GraphicsPath path;float rd=P(12),L0=(float)pr.left,T0=(float)pr.top,W0=(float)(pr.right-pr.left),H0=(float)(pr.bottom-pr.top);
    path.AddArc(L0,T0,rd*2,rd*2,180,90);path.AddArc(L0+W0-rd*2,T0,rd*2,rd*2,270,90);path.AddArc(L0+W0-rd*2,T0+H0-rd*2,rd*2,rd*2,0,90);path.AddArc(L0,T0+H0-rd*2,rd*2,rd*2,90,90);path.CloseFigure();g.DrawPath(&p,&path);}
  text(d,cd.title,{r.left,r.top+ph+P(8),r.right,r.top+ph+P(30)},fSmall,FG,DT_LEFT|DT_END_ELLIPSIS|DT_SINGLELINE);
  wstring cs=subOf(cd);if(cd.rating>0&&cd.kind<3){size_t p=cs.find(L" · ");if(p!=wstring::npos&&p<cs.find(L"IMDb"))cs=cs.substr(p+3);}
  text(d,cs,{r.left,r.top+ph+P(30),r.right,r.top+ph+P(50)},fSmall,DIM,DT_LEFT|DT_END_ELLIPSIS|DT_SINGLELINE);
  if(cd.kind<3)gBtns.push_back({r,cmd,gid});
}
static void cardMetrics(const RECT&c,int&cw,int&cols,int&gap){int m=P(28);gap=P(18);int avail=c.right-2*m;cols=std::max(1,(int)((avail+gap)/(P(130)+gap)));cw=(avail-gap*(cols-1))/cols;}
static void drawGrid(HDC d,RECT c,int y0,const std::vector<Card>&cards,char tag){
  int m=P(28),cw,cols,gap;cardMetrics(c,cw,cols,gap);int rowH=cw*3/2+P(64)+gap;
  int rows=((int)cards.size()+cols-1)/cols;int total=rows*rowH;int view=c.bottom-y0-P(16);gDiscMax=std::max(0,total-view);if(gDiscScroll>gDiscMax)gDiscScroll=gDiscMax;if(gDiscTarget>gDiscMax)gDiscTarget=gDiscMax;
  gScRect={0,y0,c.right,c.bottom};int saved=SaveDC(d);IntersectClipRect(d,0,y0,c.right,c.bottom);
  for(size_t k=0;k<cards.size();k++){int rw=(int)k/cols,cl=(int)k%cols;int x=m+cl*(cw+gap),y=y0+rw*rowH-gDiscScroll;if(y>c.bottom||y+rowH<y0)continue;
    drawCard(d,{x,y,x+cw,y+cw*3/2+P(52)},cards[k],90,std::string(1,tag)+std::to_string(k));}
  RestoreDC(d,saved);
}
static void drawCenterMsg(HDC d,RECT c,int y0,const wstring&t,bool retry){text(d,t,{P(28),y0+P(60),c.right-P(28),y0+P(100)},fText,DIM,DT_CENTER);
  if(retry){RECT b={c.right/2-P(60),y0+P(110),c.right/2+P(60),y0+P(146)};button(d,b,tr(L"Retry",L"Повторить"),77,0);}}
static void pruneHome(int cat){
  std::lock_guard<std::mutex>l(gDiscMx);auto dead=[](const wstring&u){if(u.empty())return true;auto q=gImgs.find(u);return q!=gImgs.end()&&!q->second;};
  auto&v=gHome[cat];v.erase(std::remove_if(v.begin(),v.end(),[&](const Card&c){return dead(c.img)&&dead(c.img2);}),v.end());
}
struct Pick{int idx=-1,res=0,dub=0,tier=0;bool ru=false;};
static Pick pickBest(const std::vector<TorRes>&v,int kind,bool episode,bool ru,unsigned long long freeB){
  const double G=1073741824.0;double cap=(episode?5:15)*G;Pick best;double bs=-1e18;int small=-1;Pick sp;bool seeded=false;
  for(auto&t:v)if(t.seeds>=5)seeded=true;
  for(int i=0;i<(int)v.size();i++){auto&t=v[i];wstring l=L" ";for(wchar_t c:t.name){if(c>=0x410&&c<=0x42F)c+=32;else c=towlower(c);l+=(c==L'.'||c==L'_'||c==L'['||c==L']'||c==L'('||c==L')'||c==L'/'||c==L','||c==L'+')?L' ':c;}l+=L" ";
    auto has=[&](std::initializer_list<const wchar_t*>k){for(auto x:k)if(l.find(x)!=wstring::npos)return true;return false;};
    if(freeB&&(unsigned long long)t.size>freeB)continue;if(t.seeds<1)continue;
    bool cyr=false;for(wchar_t c:l)if(c>=0x430&&c<=0x451)cyr=true;
    bool isRu=!has({L"ukr",L"укр"})&&(cyr||has({L" rus ",L" ru ",L"lostfilm",L"hdrezka",L"newstudio",L"baibako"}));
    if(isRu&&has({L"original",L"оригинал",L"субтитр"})&&!has({L"дубл",L"| d",L" dub ",L"mvo",L"многоголос",L"lostfilm",L"hdrezka",L"newstudio",L"baibako",L" rus ",L"| p",L"| l",L"| a",L"лицензия"}))isRu=false;
    bool other=has({L"ukr",L"укр",L"french",L" ita ",L"italian",L"spanish",L"latino",L"german",L"hindi",L"tamil",L"telugu",L"korsub",L"vostfr",L"truefrench"});
    bool isEn=!isRu&&!other&&(!cyr||has({L" eng ",L"original",L"оригинал"}));
    int tier=ru?(isRu?2:isEn?1:0):(isEn?2:(isRu&&has({L" eng "}))?1:0);
    if(seeded&&t.seeds<3&&tier<2)continue;
    Pick p;p.idx=i;p.ru=isRu;p.tier=tier;double s=0;
    if(kind==1){
      s+=tier*2000;if(has({L"fitgirl",L"dodi",L"xatab",L"repack",L"механики"}))s+=1000;if(has({L"crack only",L"update only",L"trainer",L"soundtrack",L"mobile",L"android"}))continue;s+=std::min(t.seeds,999);
    }else{
      if(has({L"camrip",L"hdcam",L" cam ",L"telesync",L" ts ",L"hdts",L"telecine",L" 3d ",L"trailer",L"soundtrack",L" sample "}))continue;
      p.res=has({L"2160p",L" 4k "})?4:has({L"1080p",L"1080i"})?3:has({L"720p"})?2:1;
      if(ru){if(isRu)p.dub=has({L"дубл",L"| d",L" dub ",L"лицензия",L"itunes"})?3:has({L"mvo",L"многоголос",L"lostfilm",L"hdrezka",L"newstudio",L"| p"})?2:1;s+=p.dub*15;}
      s+=tier*5000+p.res*10;if(p.res==4&&!episode&&t.size<7*G)s-=8;
      if(has({L"bluray",L"blu-ray",L"bdrip",L"brrip"}))s+=3;else if(has({L"web-dl",L"webdl",L" web ",L"webrip"}))s+=2;else if(has({L"hdrip",L"hdtv"}))s-=4;else if(has({L"dvdrip",L"dvd"}))s-=8;
      if(has({L"remux"}))s-=5;s+=std::min(3.0,log10(t.seeds+1.0))+2*std::min((double)t.size,cap)/cap;
      if((double)t.size>cap){double key=(2-tier)*1e15+(double)t.size;double old=sp.idx<0?1e30:(v[sp.idx].size+(2-sp.tier)*1e15);if(key<old)sp=p;continue;}
    }
    if(s>bs){bs=s;best=p;}
  }
  if(best.idx<0||(kind!=1&&sp.idx>=0&&sp.tier>best.tier))return sp.idx>=0?sp:best;
  return best;
}
static int gBest=-1;
static void drawDiscover(HDC d,RECT c){
  int m=P(28),y0=P(76);
  gBtns.erase(std::remove_if(gBtns.begin(),gBtns.end(),[&](const Btn&b){return b.r.top>=y0;}),gBtns.end());
  if(gDetOn){
    Card cd;std::vector<TorRes>tors;int st;{std::lock_guard<std::mutex>l(gDiscMx);cd=gDet;tors=gTors;st=gTorState;}
    drawBack(d,m,y0,79,tr(L"Back",L"Назад"));
    int py=y0+P(56),pw=P(96),ph=pw*3/2;RECT pr={m,py,m+pw,py+ph};{G::Color pc=T(0xEFEFF1,0x1E1E22);fill(d,pr,10,pc,pc);}
    if(auto bm=roundPoster(cd.img,pw,ph,P(10)))blitRound(d,bm,pr.left,pr.top,pw,ph);
    text(d,cd.title,{m+pw+P(22),py,c.right-m,py+P(40)},fTitle,FG,DT_LEFT|DT_END_ELLIPSIS|DT_SINGLELINE);
    text(d,subOf(cd),{m+pw+P(22),py+P(40),c.right-m,py+P(64)},fSmall,DIM,DT_LEFT|DT_SINGLELINE);
    if(cd.kind==1){wstring sp;int lv;{std::lock_guard<std::mutex>l(gDiscMx);sp=gSpec;lv=gSpecLv;}if(!sp.empty()){wstring sb=subOf(cd)+L"  ·  ";SelectObject(d,fSmall);SIZE sz;GetTextExtentPoint32W(d,sb.c_str(),(int)sb.size(),&sz);int x=m+pw+P(22);text(d,sb,{x,py+P(40),c.right-m,py+P(64)},fSmall,DIM,DT_LEFT|DT_SINGLELINE);text(d,sp,{x+sz.cx,py+P(40),c.right-m,py+P(64)},fSmall,lv==2?RGB(226,84,84):lv==1?RGB(214,150,40):lv==3?RGB(52,168,96):DIM,DT_LEFT|DT_END_ELLIPSIS|DT_SINGLELINE);}}
    int ly=py+ph+P(24);int rowH=P(58);
    std::vector<int>sc;int cs,ce;std::vector<Card>sim,fr;{std::lock_guard<std::mutex>l(gDiscMx);auto dead=[](const wstring&u){auto q=gImgs.find(u);return q!=gImgs.end()&&!q->second;};if(cd.kind==1)gFran.erase(std::remove_if(gFran.begin(),gFran.end(),[&](const Card&x){return dead(x.img)&&dead(x.img2);}),gFran.end());sc=gSeasonCnt;cs=gSeason;ce=gEp;sim=gSimilar;fr=gFran;}
    button(d,{m+pw+P(22),py+P(108),m+pw+P(22)+P(120),py+P(142)},tr(L"Trailer",L"Трейлер"),88,0);
    gBest=-1;bool needSeason=cd.kind==2&&sc.size()>1&&!cs;wstring info=tr(L"Torrents",L"Торренты");int bx0=m+pw+P(22)+P(130);
    if(gBestOn&&st!=1&&st!=3&&!tors.empty()){ULARGE_INTEGER fa={};GetDiskFreeSpaceExW(gDir.c_str(),&fa,0,0);Pick pk=pickBest(tors,cd.kind,cd.kind==2&&ce>0,gRu,fa.QuadPart);
      if(needSeason)info=tr(L"Choose a season and press Download",L"Нажми «Скачать» и выбери сезон");
      else if(pk.idx>=0){gBest=pk.idx;auto&t=tors[pk.idx];info=L"";if(cd.kind!=1){if(pk.res==4)info+=L"4K  ·  ";else if(pk.res==3)info+=L"1080p  ·  ";else if(pk.res==2)info+=L"720p  ·  ";
            info+=wstring(!pk.ru?tr(L"English",L"английский"):pk.dub==3?tr(L"Russian dub",L"русский дубляж"):tr(L"Russian",L"русский"))+L"  ·  ";}
          info+=human(t.size)+L"  ·  "+tr(L"seeds ",L"сиды ")+std::to_wstring(t.seeds);}
      else info=tr(L"Nothing fits on the disk",L"Ни один вариант не влезает на диск");
      if(gBest>=0||needSeason){button(d,{bx0,py+P(108),bx0+P(130),py+P(142)},tr(L"Download",L"Скачать"),101,1);bx0+=P(140);}}
    text(d,info,{m+pw+P(22),py+P(80),c.right-m,py+P(104)},fSmall,DIM,DT_LEFT|DT_END_ELLIPSIS|DT_SINGLELINE);
    if(cd.kind==2){bool fo=isFollowed(cd.title);button(d,{bx0,py+P(108),bx0+P(170),py+P(142)},fo?tr(L"Following ✓",L"Слежу ✓"):tr(L"Follow new episodes",L"Следить за сериями"),89,fo?1:0);}
    int simW=P(112),simH=simW*3/2,blk=P(48)+simH+P(56)+P(16),gp2=P(16),perRow=std::max(1,(int)((c.right-2*m+gp2)/(simW+gp2))),frRows=cd.kind==1?((int)fr.size()+perRow-1)/perRow:1,frBlk=blk+(frRows-1)*(simH+P(62)),simBlock=(sim.empty()?0:blk)+(fr.empty()?0:frBlk);
    auto rowDraw=[&](int y,const wchar_t*ttl,const std::vector<Card>&vv,char tg){text(d,ttl,{m,y,c.right-m,y+P(32)},fText,FG,DT_LEFT|DT_VCENTER|DT_SINGLELINE);int n2=(tg=='f'&&cd.kind==1)?(int)vv.size():std::min((int)vv.size(),perRow);for(int i=0;i<n2;i++){int x=m+(i%perRow)*(simW+gp2),yy=y+P(40)+(i/perRow)*(simH+P(62));if(yy>c.bottom)break;drawCard(d,{x,yy,x+simW,yy+simH+P(52)},vv[i],90,std::string(1,tg)+std::to_string(i));}};
    auto drawSim=[&](int y){if(!fr.empty()){rowDraw(y,cd.kind==1?tr(L"Game series",L"Серия игр"):tr(L"Franchise",L"Франшиза"),fr,'f');y+=frBlk;}if(!sim.empty())rowDraw(y,tr(L"Similar",L"Похожее"),sim,'s');};
    if(cd.kind==2&&sc.size()>1){wstring lb=cs?(wstring(tr(L"Season ",L"Сезон "))+std::to_wstring(cs)+(ce?wstring(tr(L" · Ep ",L" · Серия "))+std::to_wstring(ce):L"")):wstring(tr(L"Seasons & episodes",L"Сезоны и серии"));
      button(d,{c.right-m-P(210),py+P(108),c.right-m,py+P(142)},lb.c_str(),86,0);}
    if(st==1)drawCenterMsg(d,c,ly-P(40),tr(L"Searching torrents…",L"Ищем торренты…"),false);
    else if(st==3)drawCenterMsg(d,c,ly-P(40),tr(L"Could not reach the torrent index. Check your internet or VPN.",L"Не удалось получить торренты. Проверьте интернет или VPN."),true);
    else if(tors.empty()){drawCenterMsg(d,c,ly-P(40),tr(L"No torrents found for this title.",L"Торрентов для этого названия не найдено."),false);if(simBlock>0){gDiscMax=std::max(0,(int)(ly+P(110)+simBlock-c.bottom));if(gDiscScroll>gDiscMax)gDiscScroll=gDiscMax;if(gDiscTarget>gDiscMax)gDiscTarget=gDiscMax;gScRect={0,ly+P(100),c.right,c.bottom};int saved=SaveDC(d);IntersectClipRect(d,0,ly+P(100),c.right,c.bottom);drawSim(ly+P(110)-gDiscScroll);RestoreDC(d,saved);}}
    else{int shown=gAllTors||!gBestOn?(int)tors.size():0,head=gBestOn?P(48):0,total=head+shown*rowH+simBlock,view=c.bottom-ly-P(10);gDiscMax=std::max(0,total-view);if(gDiscScroll>gDiscMax)gDiscScroll=gDiscMax;if(gDiscTarget>gDiscMax)gDiscTarget=gDiscMax;
      gScRect={0,ly,c.right,c.bottom};int saved=SaveDC(d);IntersectClipRect(d,0,ly,c.right,c.bottom);
      if(gBestOn){int y=ly-gDiscScroll;wstring lb=gAllTors?wstring(tr(L"Hide options",L"Скрыть варианты")):wstring(tr(L"Other options",L"Другие варианты"))+L" · "+std::to_wstring(tors.size());if(y+P(36)>ly)button(d,{m,y,m+P(230),y+P(36)},lb.c_str(),102,0);}
      for(size_t k=0;k<(size_t)shown;k++){int y=ly+head+(int)k*rowH-gDiscScroll;if(y>c.bottom||y+rowH<ly)continue;auto&t=tors[k];
        RECT bt={c.right-m-P(110),y+P(10),c.right-m,y+P(44)};
        flat(d,{m,y+rowH-P(1),c.right-m,y+rowH},0xE8E8EA,0x29292E);
        text(d,t.name,{m,y+P(6),bt.left-P(16),y+P(30)},fSmall,FG,DT_LEFT|DT_END_ELLIPSIS|DT_SINGLELINE);
        bool sus=suspiciousTor(t,cd.kind);text(d,human(t.size)+L"  ·  "+tr(L"seeds ",L"сиды ")+std::to_wstring(t.seeds)+(sus?wstring(tr(L"  ·  ⚠ suspicious",L"  ·  ⚠ подозрительно")):L""),{m,y+P(30),bt.left-P(16),y+P(52)},fSmall,sus?RGB(226,84,84):DIM,DT_LEFT|DT_SINGLELINE);
        if(y+P(10)>=ly-P(20)){RECT hb=bt;if(hb.top<ly)hb.top=ly;button(d,bt,tr(L"Download",L"Скачать"),80,1,std::to_string(k));}}
      if(simBlock>0)drawSim(ly+head+shown*rowH+P(16)-gDiscScroll);
      RestoreDC(d,saved);}
    if(gPickOn&&cd.kind==2&&sc.size()>1){
      gBtns.clear();RECT full={0,0,c.right,c.bottom};
      {G::Graphics g(d);G::SolidBrush dim(G::Color(170,0,0,0));g.FillRectangle(&dim,0,0,c.right,c.bottom);}
      int cw2=P(44),ch2=P(34),gp=P(8),pad=P(22);int bw=std::min((int)P(480),(int)(c.right-2*m));int inner=bw-2*pad;
      int per=std::max(1,(inner+gp)/(cw2+gp));int nS=(int)sc.size()-1;int rS=(nS+1+per-1)/per;int rE=0,nE=cs>0?sc[cs]:0,sizeE=nE,nR=1,rR=0,perR=std::max(1,(inner+gp)/(P(86)+gp));if(cs>0){int fitR=((int)c.bottom-P(100)-pad*2-ch2-gp-rS*(ch2+gp)-P(14)-ch2-gp-2*(ch2+gp))/(ch2+gp);fitR=std::max(2,std::min(7,fitR));int fit=std::max(10,(fitR*per-1)/10*10);if(nE>fit){sizeE=std::max(fit,(nE+perR*3-1)/(perR*3));nR=(nE+sizeE-1)/sizeE;rR=(nR+perR-1)/perR;}rE=(sizeE+1+per-1)/per;}
      int pg=gEpPage>=0?gEpPage:(ce>0&&sizeE>0?(ce-1)/sizeE:0);if(pg>=nR)pg=nR-1;if(pg<0)pg=0;
      int bh=pad*2+ch2+gp+rS*(ch2+gp)+(cs>0?(P(14)+ch2+gp+rE*(ch2+gp)+(rR?rR*(ch2+gp)+P(6):0)):0);int bx=(c.right-bw)/2,by=std::max((int)P(80),(int)((c.bottom-bh)/2));
      RECT box={bx,by,bx+bw,by+bh};fill(d,box,16,T(0xFFFFFF,0x1A1A1D),T(0xFFFFFF,0x1A1A1D),T(0xE4E4E7,0x34343A));
      text(d,tr(L"Seasons & episodes",L"Сезоны и серии"),{bx+pad,by+pad,bx+bw-pad-P(40),by+pad+ch2},fText,FG,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
      RECT xr={bx+bw-pad-P(32),by+pad,bx+bw-pad,by+pad+ch2};iconBtn(d,xr,12,87,"",false);
      int x=bx+pad,y=by+pad+ch2+gp;
      auto chip=[&](const wstring&lb,int cmd,int val,bool on,int w2){if(x+w2>bx+bw-pad){x=bx+pad;y+=ch2+gp;}RECT r={x,y,x+w2,y+ch2};bool hv=PtInRect(&r,gMouse);G::Color f=on?T(0x161618,0xF2F2F3):hv?T(0xE8E8EA,0x2E2E34):T(0xF2F2F4,0x24242A);fill(d,r,10,f,f);text(d,lb,r,fSmall,on?(gDark?RGB(17,17,19):RGB(255,255,255)):FG,DT_CENTER|DT_VCENTER|DT_SINGLELINE);gBtns.push_back({r,cmd,std::to_string(val)});x+=w2+gp;};
      chip(tr(L"All",L"Все"),82,0,cs==0,cw2+P(10));for(int k=1;k<=nS;k++)chip(std::to_wstring(k),82,k,k==cs,cw2);
      if(cs>0){x=bx+pad;y+=ch2+gp+P(14);text(d,tr(L"Episodes",L"Серии"),{bx+pad,y-P(18),bx+bw-pad,y},fSmall,DIM,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        if(rR){for(int q=0;q<nR;q++)chip(std::to_wstring(q*sizeE+1)+L"–"+std::to_wstring(std::min(nE,(q+1)*sizeE)),100,q,q==pg,P(86));x=bx+pad;y+=ch2+gp+P(6);}
        chip(tr(L"All",L"Все"),83,0,ce==0,cw2+P(10));for(int k=pg*sizeE+1;k<=std::min(nE,(pg+1)*sizeE);k++)chip(std::to_wstring(k),83,k,k==ce,cw2);}
      gBtns.push_back({box,85,""});gBtns.push_back({full,87,""});
    }
    return;
  }
  if(gPage==2){
    std::vector<Card>res;int busy;wstring q;bool asked;{std::lock_guard<std::mutex>l(gDiscMx);res=shownRes();busy=gResBusy;q=gQuery;asked=gResAsked;}
    if(!asked){drawCenterMsg(d,c,y0,tr(L"Type a title and press Enter",L"Введите название и нажмите Enter"),false);return;}
    text(d,wstring(tr(L"Results for ",L"Результаты: "))+L"“"+q+L"”",{m,y0,c.right-m,y0+P(34)},fText,FG,DT_LEFT|DT_END_ELLIPSIS|DT_SINGLELINE);
    if(res.empty()){if(busy>0)drawCenterMsg(d,c,y0+P(20),tr(L"Searching…",L"Ищем…"),false);else{
        drawCenterMsg(d,c,y0+P(20),tr(L"Nothing found by title. You can still look for torrents with this name.",L"По названию ничего не нашлось. Можно искать торренты по этому запросу."),false);
        RECT b={c.right/2-P(110),y0+P(130),c.right/2+P(110),y0+P(166)};button(d,b,tr(L"Search torrents",L"Искать торренты"),78,1);}return;}
    drawGrid(d,c,y0+P(44),res,'r');return;
  }
  const wchar_t*cats[3]={tr(L"Movies",L"Фильмы"),tr(L"Games",L"Игры"),tr(L"Series",L"Сериалы")};
  if(gHomeCat>=0){
    int cat=gHomeCat;drawBack(d,m,y0,81,tr(L"Back",L"Назад"));
    text(d,cats[cat],{m+P(110),y0,c.right-m,y0+P(38)},fSec,FG,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
    loadHome(cat);pruneHome(cat);std::vector<Card>cards;int st;{std::lock_guard<std::mutex>l(gDiscMx);cards=gHome[cat];st=gHomeState[cat];}
    if(st==3)drawCenterMsg(d,c,y0+P(40),tr(L"Could not load the list. Check your internet or VPN.",L"Не удалось загрузить список. Проверьте интернет или VPN."),true);
    else if(cards.empty())drawCenterMsg(d,c,y0+P(40),tr(L"Loading…",L"Загрузка…"),false);
    else drawGrid(d,c,y0+P(56),cards,(char)('a'+cat));
    return;
  }
  int cw,cols,gap;cardMetrics(c,cw,cols,gap);int cardH=cw*3/2+P(52),secH=P(48)+cardH+P(26);
  watchEnsure();int off=gWatch.empty()?0:P(42)+P(70)+P(28);
  gDiscMax=std::max(0,(int)(3*secH+off-(c.bottom-y0-P(10))));if(gDiscScroll>gDiscMax)gDiscScroll=gDiscMax;if(gDiscTarget>gDiscMax)gDiscTarget=gDiscMax;
  gScRect={0,y0,c.right,c.bottom};int saved=SaveDC(d);IntersectClipRect(d,0,y0,c.right,c.bottom);
  if(off){int y=y0-gDiscScroll;text(d,tr(L"Continue watching",L"Продолжить просмотр"),{m,y,c.right-m,y+P(42)},fTitle,FG,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    int n=std::min(3,(int)gWatch.size()),g2=P(14),w2=std::min((int)P(340),(int)((c.right-2*m-g2*(n-1))/n));
    for(int i=0;i<n;i++){auto&x=gWatch[i];RECT r={m+i*(w2+g2),y+P(48),m+i*(w2+g2)+w2,y+P(48)+P(70)};bool hv=PtInRect(&r,gMouse);G::Color bg=hv?T(0xECECEE,0x232327):T(0xF5F5F6,0x1A1A1D);fill(d,r,12,bg,bg);
      text(d,x.title,{r.left+P(16),r.top+P(10),r.right-P(16),r.top+P(32)},fSmall,FG,DT_LEFT|DT_END_ELLIPSIS|DT_SINGLELINE);
      long long left=(x.dur-x.pos)/60000;text(d,std::to_wstring(left+1)+tr(L" min left",L" мин ост."),{r.left+P(16),r.top+P(32),r.right-P(16),r.top+P(52)},fSmall,DIM,DT_LEFT|DT_SINGLELINE);
      RECT tr0={r.left+P(16),r.bottom-P(10),r.right-P(16),r.bottom-P(7)};G::Color t0=T(0xE2E2E5,0x34343A),t1=T(0x161618,0xF2F2F3);fill(d,tr0,1,t0,t0);RECT t2=tr0;t2.right=tr0.left+(int)((tr0.right-tr0.left)*(double)x.pos/std::max(1LL,x.dur));fill(d,t2,1,t1,t1);
      gBtns.push_back({r,91,std::to_string(i)});}}
  for(int k=0;k<3;k++){loadHome(k);pruneHome(k);int y=y0+off+k*secH-gDiscScroll;if(y>c.bottom||y+secH<y0)continue;
    SelectObject(d,fSec);SIZE sz;GetTextExtentPoint32W(d,cats[k],lstrlenW(cats[k]),&sz);SelectObject(d,fSmall);const wchar_t*mt=tr(L"More",L"Больше");SIZE ms;GetTextExtentPoint32W(d,mt,lstrlenW(mt),&ms);int x0=m+sz.cx+P(18),bot=y+P(21)+sz.cy/2-P(4),ph=P(22);RECT hr={x0,bot-ph,x0+ms.cx+P(20),bot};bool hv=PtInRect(&hr,gMouse);
    text(d,cats[k],{m,y,m+sz.cx+P(8),y+P(42)},fSec,FG,DT_LEFT|DT_VCENTER|DT_SINGLELINE);{RECT pl=hr;G::Color bd=hv?T(0x161618,0xF2F2F3):T(0xC8C8CE,0x44444C);G::Color bgp=hv?T(0xF2F2F4,0x24242A):T(0xFFFFFF,0x111113);fill(d,pl,6,bgp,bgp,bd);text(d,mt,pl,fSmall,hv?FG:DIM,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
    {RECT cl=hr;if(cl.top<y0)cl.top=y0;gBtns.push_back({cl,73+k,""});}
    std::vector<Card>cards;int st;{std::lock_guard<std::mutex>l(gDiscMx);cards=gHome[k];st=gHomeState[k];}
    if(st==3)text(d,tr(L"Could not load. Check your internet or VPN.",L"Не удалось загрузить. Проверьте интернет или VPN."),{m,y+P(52),c.right-m,y+P(52)+cardH},fSmall,DIM,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    else if(cards.empty())text(d,tr(L"Loading…",L"Загрузка…"),{m,y+P(52),c.right-m,y+P(52)+cardH},fSmall,DIM,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    else for(int i=0;i<cols&&i<(int)cards.size();i++){int x=m+i*(cw+gap);drawCard(d,{x,y+P(52),x+cw,y+P(52)+cardH},cards[i],90,std::string(1,(char)('a'+k))+std::to_string(i));}}
  RestoreDC(d,saved);
}
#include "build_info.h"
static std::atomic<int>gUpdVer{0};static std::atomic<bool>gUpdBusy{false};static wstring gUpdUrl;static string gUpdSha;static std::mutex gUpdMx;static wstring gUpdName;
static wstring exeDir(){wchar_t me[MAX_PATH];GetModuleFileNameW(0,me,MAX_PATH);wstring p=me;return p.substr(0,p.find_last_of(L'\\'));}
static wstring updRepo(){string r=readFile(exeDir()+L"\\repo.txt");while(!r.empty()&&(r.back()=='\n'||r.back()=='\r'||r.back()==' '))r.pop_back();
  if(r.find('/')==string::npos||r.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_./")!=string::npos)return L"";return W(r);}
static string sha256(const string&d){BCRYPT_ALG_HANDLE a=0;unsigned char h[32]={0};string o;if(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,0,0))return o;
  BCRYPT_HASH_HANDLE x=0;if(!BCryptCreateHash(a,&x,0,0,0,0,0)){if(!BCryptHashData(x,(PUCHAR)d.data(),(ULONG)d.size(),0)&&!BCryptFinishHash(x,h,32,0)){for(int i=0;i<32;i++){char b[3];snprintf(b,3,"%02x",h[i]);o+=b;}}BCryptDestroyHash(x);}BCryptCloseAlgorithmProvider(a,0);return o;}
static int updCheck(bool popup){
  wstring repo=updRepo();if(repo.empty())return -1;string b;if(!httpGet(L"https://api.github.com/repos/"+repo+L"/releases/latest",b))return -1;J j=jsonOf(b);
  string tag=j["tag_name"].s;if(tag.size()<2||tag[0]!='v')return -1;int v=atoi(tag.c_str()+1);if(v<=APP_VERSION)return 0;
  for(auto&a:j["assets"].a){if(a["name"].s!="VTorrentSetup.exe")continue;wstring u=W(a["browser_download_url"].s);string dg=a["digest"].s;
    if(u.rfind(L"https://github.com/"+repo+L"/",0)!=0||dg.rfind("sha256:",0)!=0)continue;
    {string bd=j["body"].s,nm;size_t p=bd.find("<!--v");if(p!=string::npos){p+=5;while(p<bd.size()&&(isdigit((unsigned char)bd[p])||bd[p]=='.')&&nm.size()<12)nm+=bd[p++];}std::lock_guard<std::mutex>l(gUpdMx);gUpdUrl=u;gUpdSha=dg.substr(7);gUpdName=W(nm);}gUpdVer=v;if(popup)PostMessageW(gWnd,WM_APP+30,0,0);return 1;}
  return -1;
}
static void updLoop(){for(int i=0;i<8&&gRun;i++)Sleep(1000);while(gRun){updCheck(true);for(int i=0;i<6*3600&&gRun;i++)Sleep(1000);}}
static void updInstall(){
  if(gUpdBusy.exchange(true))return;
  std::thread([]{wstring u;string sh;{std::lock_guard<std::mutex>l(gUpdMx);u=gUpdUrl;sh=gUpdSha;}string b;bool ok=false;
    if(httpGet(u,b)&&sha256(b)==sh){wchar_t t[MAX_PATH];GetTempPathW(MAX_PATH,t);wstring dir=wstring(t)+L"vtorrent-update-"+std::to_wstring(GetTickCount64());
      if(CreateDirectoryW(dir.c_str(),0)){wstring f=dir+L"\\VTorrentSetup.exe";writeFile(f,b);wstring arg=L"/update \""+exeDir()+L"\"";
        ok=(INT_PTR)ShellExecuteW(0,L"open",f.c_str(),arg.c_str(),0,SW_SHOWNORMAL)>32;}}
    gUpdBusy=false;PostMessageW(gWnd,ok?WM_APP+9:WM_APP+31,0,0);}).detach();
}
static wstring verName(int v){if(v==APP_VERSION&&*APP_VNAME)return APP_VNAME;{std::lock_guard<std::mutex>l(gUpdMx);if(v==gUpdVer&&!gUpdName.empty())return gUpdName;}return v<2?wstring(L"1.0"):v>=17?L"2.2."+std::to_wstring(v-16):L"2."+std::to_wstring(v>=16?v-14:v-2);}
static std::atomic<int>gChk{0};static std::atomic<ULONGLONG>gChkAt{0};static double gChkHv=0;
static void updManual(){
  gChkAt=GetTickCount64();gChk=1;SetTimer(gWnd,18,15,0);
  std::thread([]{ULONGLONG t=GetTickCount64();int r=updCheck(false);while(gRun&&GetTickCount64()-t<1100)Sleep(30);gChkAt=GetTickCount64();gChk=r==1?3:r==0?2:4;}).detach();
}
static void drawUpdPill(HDC d,RECT r){
  int st=gChk;double el=(GetTickCount64()-gChkAt)/1000.0;bool hv=PtInRect(&r,gMouse);
  if(st==4&&el<0.45){int dx=(int)(sin(el*42)*P(5)*(1-el/0.45));OffsetRect(&r,dx,0);}
  auto mix=[](G::Color a,G::Color b,double k){return G::Color((BYTE)(a.GetR()+(b.GetR()-a.GetR())*k),(BYTE)(a.GetG()+(b.GetG()-a.GetG())*k),(BYTE)(a.GetB()+(b.GetB()-a.GetB())*k));};
  double inv=st==3?std::min(1.0,el/0.25):0;
  G::Color bg=mix(mix(T(0xFFFFFF,0x2C2C31),T(0xE4E4E7,0x39393F),gChkHv),T(0x161618,0xF2F2F3),inv),ink=mix(T(0x161618,0xF2F2F3),T(0xFFFFFF,0x111113),inv);
  fill(d,r,10,bg,bg);
  {G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);G::Pen pen(ink,(G::REAL)(P(1)>1?P(1)*1.7:1.7));pen.SetStartCap(G::LineCapRound);pen.SetEndCap(G::LineCapRound);pen.SetLineJoin(G::LineJoinRound);
    G::REAL cx=(r.left+r.right)/2.0f,cy=(G::REAL)((r.top+r.bottom)/2),q=(G::REAL)P(100)/100.0f;
    if(st==2){double k=std::min(1.0,el/0.4);G::PointF a(cx-6*q,cy),b(cx-2*q,cy+4*q),e(cx+6*q,cy-4*q);double k1=std::min(1.0,k/0.4),k2=std::max(0.0,(k-0.4)/0.6);
      g.DrawLine(&pen,a,G::PointF((G::REAL)(a.X+(b.X-a.X)*k1),(G::REAL)(a.Y+(b.Y-a.Y)*k1)));if(k2>0)g.DrawLine(&pen,b,G::PointF((G::REAL)(b.X+(e.X-b.X)*k2),(G::REAL)(b.Y+(e.Y-b.Y)*k2)));}
    else if(st==3){G::REAL o=(G::REAL)(sin(el*5)*2*q);g.DrawLine(&pen,cx,cy-6*q+o,cx,cy+4*q+o);g.DrawLine(&pen,cx-4*q,cy+o,cx,cy+4*q+o);g.DrawLine(&pen,cx+4*q,cy+o,cx,cy+4*q+o);g.DrawLine(&pen,cx-5*q,cy+8*q,cx+5*q,cy+8*q);}
    else if(st==4){g.DrawLine(&pen,cx-4*q,cy-4*q,cx+4*q,cy+4*q);g.DrawLine(&pen,cx+4*q,cy-4*q,cx-4*q,cy+4*q);}
    else{G::REAL rot=(G::REAL)(st==1?fmod(el*420,360.0):gChkHv*90),rad=6*q;
      for(int k=0;k<2;k++){G::REAL a0=rot+k*180+20;g.DrawArc(&pen,cx-rad,cy-rad,rad*2,rad*2,a0,125);
        double an=(a0+125)*3.14159265/180;G::REAL ex=cx+rad*(G::REAL)cos(an),ey=cy+rad*(G::REAL)sin(an),tx=-(G::REAL)sin(an),ty=(G::REAL)cos(an),nx=(G::REAL)cos(an),ny=(G::REAL)sin(an),s=3*q;
        g.DrawLine(&pen,ex,ey,ex-tx*s+nx*s*0.8f,ey-ty*s+ny*s*0.8f);g.DrawLine(&pen,ex,ey,ex-tx*s-nx*s*0.8f,ey-ty*s-ny*s*0.8f);}}}
  gBtns.push_back({r,97,""});
}
static void drawModal(HDC d,const RECT&c){
  gBtns.clear();{G::Graphics g(d);G::SolidBrush dim(G::Color(175,0,0,0));g.FillRectangle(&dim,0,0,(int)c.right,(int)c.bottom);}
  std::vector<wstring>ln;if(gModal==1){wstring all=tr(APP_NOTES_EN,APP_NOTES);size_t p=0;while(p<all.size()){size_t e=all.find(L'\n',p);if(e==wstring::npos)e=all.size();if(e>p)ln.push_back(all.substr(p,e-p));p=e+1;}}
  int pad=P(26),bw=std::min((int)P(500),(int)c.right-P(40)),rowH=P(44);int bh=gModal==1?pad*2+P(40)+(int)ln.size()*rowH+P(52):pad*2+P(130);
  int bx=(c.right-bw)/2,by=std::max(P(20),(int)(c.bottom-bh)/2);RECT box={bx,by,bx+bw,by+bh};fill(d,box,16,T(0xFFFFFF,0x1A1A1D),T(0xFFFFFF,0x1A1A1D),T(0xE4E4E7,0x34343A));
  wstring title=gModal==1?wstring(tr(L"What's new in ",L"Что нового в "))+verName(APP_VERSION):wstring(tr(L"Version ",L"Доступна версия "))+verName((int)gUpdVer)+tr(L" is available",L"");
  text(d,title,{bx+pad,by+pad,bx+bw-pad,by+pad+P(32)},fSec,FG,DT_LEFT);
  int y=by+pad+P(44);
  if(gModal==1){for(auto&s:ln){text(d,L"•",{bx+pad,y,bx+pad+P(14),y+P(20)},fSmall,DIM,DT_LEFT);RECT r={bx+pad+P(16),y,bx+bw-pad,y+rowH-P(4)};SelectObject(d,fSmall);SetTextColor(d,FG);DrawTextW(d,s.c_str(),-1,&r,DT_WORDBREAK|DT_NOPREFIX);y+=rowH;}
    button(d,{bx+bw-pad-P(130),by+bh-pad-P(36),bx+bw-pad,by+bh-pad},tr(L"Got it",L"Понятно"),95,1);}
  else{text(d,gUpdBusy?tr(L"Downloading…",L"Скачиваем…"):tr(L"Your downloads and settings stay.",L"Загрузки и настройки останутся."),{bx+pad,y,bx+bw-pad,y+P(24)},fSmall,DIM,DT_LEFT);
    if(!gUpdBusy){button(d,{bx+bw-pad-P(140),by+bh-pad-P(36),bx+bw-pad,by+bh-pad},tr(L"Update",L"Обновить"),96,1);button(d,{bx+bw-pad-P(270),by+bh-pad-P(36),bx+bw-pad-P(150),by+bh-pad},tr(L"Later",L"Позже"),95,0);}}
}
static bool gSkipToast=false,gToastFrame=false;static void drawToastLayer(HDC d,const RECT&c0);
static void paint(HDC d,RECT c){
  gBtns.clear();gScRect={0,0,0,0};
  if(gOffK>=0.999){SetBkMode(d,TRANSPARENT);drawOffline(d,c,1.0,GetTickCount64()/1000.0);return;}
  POINT mouse=gMouse;if(!gAsk.empty()||!gInfoId.empty()||!gYtUrl.empty()||gPanel||gModal)gMouse={-1,-1};SetBkMode(d,TRANSPARENT);
  int w=c.right,m=P(28),top=P(144),h=P(100);
  flat(d,{-2,-2,w+2,c.bottom+2},0xFFFFFF,0x111113);
  std::vector<Item>v;{std::lock_guard<std::mutex>l(gMx);v=gItems;}
  bool dl=gPage==1;if(!dl)v.clear();
  int foot=P(58),maxS=(int)v.size()*h-(c.bottom-top-foot);if(maxS<0)maxS=0;if(gScroll>maxS)gScroll=maxS;if(gScroll<0)gScroll=0;
  if(v.empty()&&dl)text(d,tr(L"Paste a link or drop a .torrent file here",L"Вставьте ссылку или перетащите сюда .torrent"),{0,top,w,c.bottom},fSmall,DIM,DT_CENTER);
  int y=top-gScroll;
  for(auto&i:v){
    double born=1;{auto q=gBorn.find(i.gid);if(q==gBorn.end()){q=gBorn.insert({i.gid,GetTickCount64()}).first;SetTimer(gWnd,5,10,0);}
      double t=(GetTickCount64()-q->second)/300.0;if(t<1)born=1-(1-t)*(1-t)*(1-t);}
    if(y+h>top&&y<c.bottom){
      int dx=-(int)((1-born)*c.right),mx=m+dx,wx=w+2*dx;
      {int m=mx,w=wx;
      bool done=i.status=="complete",err=i.status=="error";int rx=w-m;
      {bool held=isHeld(i.gid),otherActive=false,waitingBefore=false,seenSelf=false;for(auto&o:v){if(o.gid==i.gid)seenSelf=true;else{if(o.status=="active")otherActive=true;if(o.status=="waiting"&&!seenSelf)waitingBefore=true;}}
        auto ib=[&](int ic,int cmd,bool on=false){iconBtn(d,{rx-P(28),y+P(10),rx,y+P(38)},ic,cmd,i.gid,on);rx-=P(32);};
        ib(10,5);ib(11,63);if(i.status=="active"||i.status=="waiting")ib(0,3);else if(i.status=="paused")ib(1,4);if(!isYt(i.gid))ib(5,24);}
      int nx=m;if(gPinned.count(i.gid)){G::Graphics gp(d);gp.SetSmoothingMode(G::SmoothingModeAntiAlias);float q=P(10)/10.f,px=m+6*q,py=y+P(24);G::Color pc=T(0x161618,0xF2F2F3);G::SolidBrush pbr(pc);G::Pen ppn(pc,1.7f*q);ppn.SetEndCap(G::LineCapRound);
        gp.FillEllipse(&pbr,px-4*q,py-9*q,8*q,8*q);gp.DrawLine(&ppn,px,py-2*q,px,py+8*q);nx=m+P(20);}
      text(d,::W(i.name),{nx,y+P(10),rx-P(10),y+P(38)},fText,FG);
      int pct=i.total>0?(int)std::max(0ll,std::min(100ll,(long long)(i.done*100/i.total))):0;
      RECT bar={m,y+P(48),w-m,y+P(52)};flat(d,bar,0xE8E8EA,0x29292E,2);
      if(pct){RECT p=bar;p.right=p.left+(LONG)((long long)(bar.right-bar.left)*pct/100);if(err)fill(d,p,2,C(220,70,70),C(220,70,70));else flat(d,p,0x161618,0xF2F2F3,2);}
      wstring st;
      if(done)st=tr(L"Done · ",L"Готово · ")+human(i.total);
      else if(err)st=tr(L"Error: ",L"Ошибка: ")+::W(i.err);
      else{static std::map<string,std::pair<long long,ULONGLONG>>seen;long long sp=i.speed;ULONGLONG now=GetTickCount64();if(sp)seen[i.gid]={sp,now};else{auto q=seen.find(i.gid);if(i.status=="active"&&q!=seen.end()&&now-q->second.second<6000)sp=q->second.first;}
        st=human(i.done)+tr(L" of ",L" из ")+(i.total?human(i.total):L"?");
        if(i.total>0)st+=L" · "+std::to_wstring(std::max(0,std::min(100,(int)(i.done*100.0/i.total))))+L"%";
        if(!i.note.compare(0,8,"nospace:")){unsigned long long need=0,rm=0;sscanf(i.note.c_str()+8,"%llu:%llu",&need,&rm);st=noSpaceText(need,rm);}
        else if(!i.note.compare(0,4,"chk:"))st=tr(L"Checking files ",L"Проверка файлов ")+::W(i.note.substr(4))+L"%";
        else if(i.status=="paused"&&isHeld(i.gid))st+=tr(L" · starts after the current one",L" · в очереди, начнётся после текущей");
        else if(i.status=="paused")st+=tr(L" · paused",L" · пауза");
        else if(i.status=="waiting"){int pos=0;for(auto&o:v){if(o.status=="waiting")pos++;if(o.gid==i.gid)break;}
          st+=tr(L" · queued",L" · в очереди");if(pos)st+=L" · №"+std::to_wstring(pos);}
        else if(!i.note.compare(0,3,"pl:")){wstring pp=::W(i.note.substr(3));size_t sl=pp.find(L'/');if(sl!=wstring::npos)pp.replace(sl,1,tr(L" of ",L" из "));st=tr(L"Video ",L"Видео ")+pp+(i.speed?L" · "+human(i.speed)+tr(L"/s",L"/с"):L"");}
        else if(i.note=="merge")st+=tr(L" · merging…",L" · объединение…");
        else if(i.note=="start")st+=tr(L" · starting…",L" · запуск…");
        else if(!sp&&isYt(i.gid))st+=L"";
        else if(!sp&&i.peers>0)st+=tr(L" · downloading…",L" · загрузка…");
        else if(!sp)st+=tr(L" · looking for peers…",L" · поиск источников…");
        else{st+=L" · "+human(sp)+tr(L"/s",L"/с");if(i.total){long long t=(i.total-i.done)/sp;st+=L" · "+etaText(t);}}}
      text(d,st,{m,y+P(60),w-m,y+P(82)},fSmall,err?RGB(220,70,70):DIM);
      flat(d,{m,y+h-P(5),w-m,y+h-P(4)},0xE8E8EA,0x29292E);
      }
    }
    y+=h;
  }
  flat(d,{-2,-2,w+2,top},0xFFFFFF,0x111113);
  for(size_t k=0;k<gBtns.size();){if(gBtns[k].r.top<top)gBtns.erase(gBtns.begin()+k);else k++;}
  drawNav(d,c);
  if(dl){
  flat(d,{m,P(74),w-m-P(266),P(120)},0xF5F5F6,0x1A1A1D,10);
  if(!IsWindowVisible(gEdit)){wchar_t t[512];GetWindowTextW(gEdit,t,512);fieldText(d,P(44),P(86),w-P(310),t,!*t);}
  button(d,{w-m-P(256),P(74),w-m-P(132),P(120)},tr(L"Download",L"Скачать"),1,1);
  button(d,{w-m-P(122),P(74),w-m,P(120)},tr(L"Choose file",L"Выбрать файл"),2,0);
  }
  for(size_t k=0;k<gBtns.size();){if(gBtns[k].r.top>=top&&gBtns[k].r.bottom>c.bottom-foot)gBtns.erase(gBtns.begin()+k);else k++;}
  if(dl)drawFooter(d,c,v);else drawDiscover(d,c);
  if(gPanel&&gAsk.empty())gMouse=mouse;
  if(gPanel||gAnim>0){
    gBtns.clear();int x=-(int)(P(340)*(1-gAnim)+0.5),px=x+P(28),r=x+P(312);
    flat(d,{x-2,-2,x+P(340),c.bottom+2},0xF5F5F6,0x1A1A1D);flat(d,{x+P(340)-1,0,x+P(340),c.bottom},0xE8E8EA,0x29292E);
    text(d,tr(L"Settings",L"Настройки"),{px,P(18),r,P(54)},fTitle,FG);
    iconBtn(d,{r-P(32),P(20),r,P(52)},12,8,"");
    text(d,tr(L"Theme",L"Тема"),{px,P(62),r,P(106)},fText,FG);
    {int sel=gAutoTheme?1:gDark?2:0;RECT seg=segRect(c);themeSeg(d,seg,sel,1,gDark,gDark);int cw2=(seg.right-seg.left-P(4))/3;int cmds[3]={36,35,37};
      for(int k=0;k<3;k++){RECT cell={seg.left+P(2)+k*cw2,seg.top+P(2),seg.left+P(2)+(k+1)*cw2,seg.bottom-P(2)};gBtns.push_back({cell,cmds[k],""});}}
    auto sep=[&](int y){flat(d,{px,y,r,y+P(1)},0xE8E8EA,0x29292E);};
    auto row=[&](int i,const wchar_t*label){sep(setY(i,0));text(d,label,{px,setY(i,0),r-P(120),setY(i+1,0)},fText,FG);};
    auto sw=[&](int i,double k,int cmd){notifySwitch(d,{r-P(40),setMid(i,22),r,setMid(i,22)+P(22)},k);gBtns.push_back({{r-P(48),setMid(i,30),r+P(4),setMid(i,30)+P(30)},cmd,""});};
    row(0,tr(L"Language",L"Язык"));
    button(d,{r-P(100),setMid(0,28),r,setMid(0,28)+P(28)},tr(L"English",L"Русский"),11,0);
    row(1,tr(L"Speed limit",L"Лимит скорости"));
    {RECT bx=limitBox(r);bool hot=PtInRect(&bx,gMouse);
      fill(d,bx,10,T(0xFFFFFF,0x111113),T(0xFFFFFF,0x111113),gTyping?T(0x161618,0xF2F2F3):hot?T(0xC4C4CA,0x4A4A52):T(0xE4E4E7,0x2E2E33));
      const wchar_t*unit=tr(L"MB/s",L"МБ/с");SelectObject(d,fSmall);SIZE us;GetTextExtentPoint32W(d,unit,lstrlenW(unit),&us);
      int ux=bx.right-P(12)-us.cx;text(d,unit,{ux,bx.top,bx.right-P(8),bx.bottom},fSmall,DIM);
      wstring val=gTyping?gBuf:gLimit?std::to_wstring(gLimit):wstring(L"∞");
      SelectObject(d,fText);SIZE vs={0,0};GetTextExtentPoint32W(d,val.c_str(),(int)val.size(),&vs);
      int vr=ux-P(8),vl=vr-vs.cx;
      if(gTyping&&gFresh&&!val.empty()){RECT sel={vl-P(3),bx.top+P(7),vr+P(3),bx.bottom-P(7)};fill(d,sel,4,T(0xDADADE,0x3A3A40),T(0xDADADE,0x3A3A40));}
      text(d,val,{vl,bx.top,vr+P(2),bx.bottom},fText,gTyping||gLimit?FG:DIM);
      if(gTyping&&gCaret&&!gFresh)flat(d,{vr+P(1),bx.top+P(8),vr+P(1)+(P(1)>1?P(1):1),bx.bottom-P(8)},0x161618,0xF2F2F3);
      gBtns.push_back({bx,15,""});}
    row(3,tr(L"Notifications",L"Уведомления"));sw(3,gNotifyK<0?(gNotify?1.0:0.0):gNotifyK,16);
    row(2,tr(L"Scale",L"Масштаб"));
    {int y0=setMid(2,28),y1=y0+P(28);RECT minus={r-P(120),y0,r-P(92),y1},plus={r-P(28),y0,r,y1};
      for(RECT bx:{minus,plus}){G::Color k=PtInRect(&bx,gMouse)?T(0xE4E4E7,0x39393F):T(0xFFFFFF,0x2C2C31);fill(d,bx,9,k,k);}
      text(d,L"−",minus,fText,gZoom>80?FG:DIM,DT_CENTER);text(d,L"+",plus,fText,gZoom<110?FG:DIM,DT_CENTER);
      text(d,std::to_wstring(gZoom)+L"%",{r-P(92),y0,r-P(28),y1},fText,FG,DT_CENTER);
      gBtns.push_back({minus,22,""});gBtns.push_back({plus,23,""});}
    row(4,tr(L"Start with Windows",L"Запуск с Windows"));sw(4,gAutoK<0?(gAuto?1.0:0.0):gAutoK,29);
    row(5,tr(L"YouTube subtitles",L"Субтитры YouTube"));sw(5,gSubsK<0?(gSubs?1.0:0.0):gSubsK,30);
    row(6,tr(L"Actors in search",L"Актёры в поиске"));sw(6,gActorsK<0?(gActors?1.0:0.0):gActorsK,98);
    row(7,tr(L"Suggest best torrent",L"Предлагать лучший торрент"));sw(7,gBestK<0?(gBestOn?1.0:0.0):gBestK,103);
    {int fy=setY(8,0);sep(fy);
    text(d,tr(L"Download folder",L"Папка загрузок"),{px,fy+P(6),r,fy+P(30)},fText,FG);
    text(d,gDir,{px,fy+P(30),r,fy+P(50)},fSmall,DIM);
    button(d,{px,fy+P(54),px+P(76),fy+P(80)},tr(L"Change",L"Изменить"),10,2);
    button(d,{px+P(92),fy+P(54),px+P(162),fy+P(80)},tr(L"Open",L"Открыть"),7,2);}
    {int st=gChk;wstring ft=st==1?wstring(tr(L"Checking for updates…",L"Проверяем обновления…")):st==2?wstring(tr(L"You have the latest version",L"У вас последняя версия")):st==3?tr(L"Available: version ",L"Доступна версия ")+verName((int)gUpdVer):st==4?wstring(tr(L"Could not check",L"Не удалось проверить")):tr(L"Downloaded this month: ",L"Скачано за месяц: ")+human(gMonthBytes);
      text(d,ft,{px,c.bottom-P(51),r-P(42),c.bottom-P(19)},fSmall,DIM,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);drawUpdPill(d,{r-P(34),c.bottom-P(52),r,c.bottom-P(18)});}
  }
  gMouse=mouse;
  if(!gInfoId.empty()){
    J info;{std::lock_guard<std::mutex>l(gInfoMx);info=gInfo;}
    gBtns.clear();fill(d,{-2,-2,c.right+2,c.bottom+2},0,C(0,0,0,150),C(0,0,0,150));
    int cw=c.right-P(56);if(cw>P(660))cw=P(660);
    int x=(c.right-cw)/2,y=P(24),bottom=c.bottom-P(24),l=x+P(24),rr=x+cw-P(24);
    fill(d,{x,y,x+cw,bottom},16,T(0xFFFFFF,0x1E1E21),T(0xFFFFFF,0x1E1E21),T(0xE4E4E7,0x34343A));
    bool torDlg=isTor(gInfoId);
    text(d,gInfoName,{l,y+P(14),rr-P(36)-(torDlg?P(190):0),y+P(46)},fText,FG);
    button(d,{x+cw-P(48),y+P(16),x+cw-P(20),y+P(44)},L"✕",25,2);
    if(torDlg){button(d,{x+cw-P(150),y+P(16),x+cw-P(56),y+P(44)},tr(L"Verify",L"Проверить"),38,2);button(d,{x+cw-P(236),y+P(16),x+cw-P(158),y+P(44)},L"Magnet",40,2);}
    auto num=[&](const char*k){return _atoi64(info[k].s.c_str());};
    long long total=num("totalLength"),done=num("completedLength");
    auto cell=[&](int col,int row,const wchar_t*label,const wstring&value){
      int cx=l+col*(rr-l)/3,cy=y+P(56)+row*P(46);
      text(d,label,{cx,cy,cx+(rr-l)/3-P(8),cy+P(20)},fSmall,DIM);text(d,value,{cx,cy+P(20),cx+(rr-l)/3-P(8),cy+P(44)},fText,FG);};
    bool torrent=!info["bittorrent"].o.empty();
    cell(0,0,tr(L"Size",L"Размер"),total?human(total):wstring(L"—"));
    cell(1,0,tr(L"Downloaded",L"Скачано"),human(done)+(total?L" · "+std::to_wstring(std::min(100ll,(long long)(done*100/total)))+L"%":L""));
    cell(2,0,tr(L"Speed",L"Скорость"),human(num("downloadSpeed"))+tr(L"/s",L"/с"));
    cell(0,1,tr(L"Seeds",L"Сиды"),torrent?std::to_wstring(num("numSeeders")):wstring(L"—"));
    cell(1,1,torrent?tr(L"Peers",L"Пиры"):tr(L"Connections",L"Соединения"),std::to_wstring(num("connections")));
    cell(2,1,tr(L"Upload",L"Отдача"),human(num("uploadSpeed"))+tr(L"/s",L"/с"));
    wstring dir=::W(info["dir"].s);for(auto&ch:dir)if(ch==L'/')ch=L'\\';
    text(d,dir,{l,y+P(150),rr-P(150),y+P(172)},fSmall,DIM);
    {std::vector<double>gr;{std::lock_guard<std::mutex>lg(gInfoMx);if(gGraphId==gInfoId)gr=gGraph;}
      double gmx=0;for(double q:gr)gmx=std::max(gmx,q);if(gr.size()>=2&&gmx>1){RECT gb={rr-P(140),y+P(144),rr,y+P(176)};double mx=1;for(double q:gr)mx=std::max(mx,q);
        G::Graphics g(d);g.SetSmoothingMode(G::SmoothingModeAntiAlias);std::vector<G::PointF>pt;float W0=(float)(gb.right-gb.left),H0=(float)(gb.bottom-gb.top-P(4));
        for(size_t k=0;k<gr.size();k++)pt.push_back(G::PointF(gb.left+W0*k/(gr.size()-1),(float)(gb.bottom-P(2)-H0*gr[k]/mx)));
        std::vector<G::PointF>ar=pt;ar.push_back(G::PointF((float)gb.right,(float)gb.bottom-P(2)));ar.push_back(G::PointF((float)gb.left,(float)gb.bottom-P(2)));
        G::Color lc=T(0x161618,0xF2F2F3);G::SolidBrush fb(G::Color(36,lc.GetR(),lc.GetG(),lc.GetB()));g.FillPolygon(&fb,ar.data(),(int)ar.size());
        G::Pen pn(lc,1.5f);pn.SetLineJoin(G::LineJoinRound);g.DrawLines(&pn,pt.data(),(int)pt.size());}}
    fill(d,{l,y+P(180),rr,y+P(181)},0,T(0xE8E8EA,0x34343A),T(0xE8E8EA,0x34343A));
    const auto&files=info["files"].a;
    text(d,tr(L"Files: ",L"Файлы: ")+std::to_wstring(files.size()),{l,y+P(188),rr,y+P(214)},fText,FG);
    int listTop=y+P(220),listBottom=bottom-P(14),rowH=P(40);
    std::vector<string>rel=relPaths(files,info["dir"].s);
    struct Row{bool dir;string key,name;int depth,fi;long long len,got;int on,off;};
    struct Agg{long long len=0,got=0;int on=0,off=0,first=-1;};
    std::vector<Row>rows;
    {std::map<string,Agg>ag;std::vector<std::vector<string>>parts(files.size());
     for(size_t k=0;k<files.size();k++){const string&p=rel[k];
       size_t a=0;for(;;){size_t b=p.find('/',a);if(b==string::npos){parts[k].push_back(p.substr(a));break;}parts[k].push_back(p.substr(a,b-a));a=b+1;}
       long long len=_atoi64(files[k]["length"].s.c_str()),got=_atoi64(files[k]["completedLength"].s.c_str());bool off=files[k]["priority"].s=="0";
       string key;for(size_t q=0;q+1<parts[k].size();q++){key+=(q?"/":"")+parts[k][q];auto&g=ag[key];g.len+=len;g.got+=got;(off?g.off:g.on)++;if(g.first<0)g.first=(int)k;}}
     std::set<string>seen;
     for(size_t k=0;k<files.size();k++){string key;bool vis=true;
       for(size_t q=0;q+1<parts[k].size();q++){key+=(q?"/":"")+parts[k][q];
         if(!vis)break;
         if(!seen.count(key)){seen.insert(key);auto&g=ag[key];rows.push_back({true,key,parts[k][q],(int)q,g.first,g.len,g.got,g.on,g.off});}
         if(!gOpen.count(key))vis=false;}
       if(vis){long long len=_atoi64(files[k]["length"].s.c_str()),got=_atoi64(files[k]["completedLength"].s.c_str());bool off=files[k]["priority"].s=="0";
         rows.push_back({false,"",parts[k].back(),(int)parts[k].size()-1,(int)k,len,got,off?0:1,off?1:0});}}}
    int maxS=(int)rows.size()*rowH-(listBottom-listTop);if(maxS<0)maxS=0;gInfoMax=maxS;if(gInfoScroll>maxS)gInfoScroll=maxS;if(gInfoScroll<0)gInfoScroll=0;if(gInfoTarget>maxS)gInfoTarget=maxS;if(gInfoTarget<0)gInfoTarget=0;
    gScRect={l,listTop,rr,listBottom};int saved=SaveDC(d);IntersectClipRect(d,l,listTop,rr,listBottom);
    for(int r=gInfoScroll/rowH;r<(int)rows.size();r++){
      auto&R=rows[r];int fy=listTop+r*rowH-gInfoScroll;if(fy>=listBottom)break;
      int k=R.fi,ind=R.depth*P(22);
      wstring right=human(R.len)+(R.len?L" · "+std::to_wstring(std::min(100ll,(long long)(R.got*100/R.len)))+L"%":L"");
      int cx=l+ind+P(28),tx=cx;bool vis=fy>=listTop-rowH+P(8)&&fy<listBottom;
      auto clipR=[&](RECT q){if(q.top<listTop)q.top=listTop;if(q.bottom>listBottom)q.bottom=listBottom;return q;};
      bool allOn=R.off==0,mixed=R.on>0&&R.off>0,anyOn=R.on>0;
      if(isTor(gInfoId)){RECT cb={cx,fy+P(8),cx+P(18),fy+P(26)};tx=cx+P(28);
        int ck=R.dir?1000000+k:k;double kk=(R.dir?anyOn:allOn)?1:0;{auto q=gChkT.find(ck);if(q!=gChkT.end()){double t=(GetTickCount64()-q->second)/180.0;if(t<1){double e=t*t*(3-2*t);kk=((R.dir?anyOn:allOn)?e:1-e);}}}
        G::Color bg=mix(gDark?0x34343A:0xE4E4E7,gDark?0xF2F2F3:0x161618,kk);fill(d,cb,5,bg,bg);
        if(kk>0.45)text(d,mixed&&R.dir?L"–":L"✓",cb,fSmall,gDark?RGB(17,17,19):RGB(255,255,255),DT_CENTER);
        if(vis){if(R.dir){gBtns.push_back({clipR({cb.left-P(3),cb.top-P(3),cb.right+P(3),cb.bottom+P(3)}),44,R.key});gBtns.push_back({clipR({l,fy,rr,fy+rowH}),43,R.key});}
          else gBtns.push_back({clipR({cx-P(3),fy,rr,fy+rowH}),32,std::to_string(k)});}}
      else if(R.dir&&vis)gBtns.push_back({clipR({l,fy,rr,fy+rowH}),43,R.key});
      if(R.dir){bool o=gOpen.count(R.key)>0;RECT ab={l+ind,fy+P(6),l+ind+P(22),fy+P(28)};G::Color abg=PtInRect(&ab,gMouse)?T(0xE4E4E7,0x39393F):T(0xF0F0F2,0x29292E);fill(d,ab,6,abg,abg);text(d,o?L"▾":L"▸",ab,fSmall,FG,DT_CENTER);
        text(d,::W(R.name),{tx,fy+P(4),rr-P(150),fy+P(30)},fSmall,FG);}
      else{string p=R.name;bool vid=isTor(gInfoId)&&isVideoPath(p);
        if(vid){RECT pb={rr-P(186),fy+P(6),rr-P(154),fy+P(30)};bool hv=PtInRect(&pb,gMouse);text(d,L"▶",pb,fSmall,hv?FG:DIM,DT_CENTER);
          if(vis)gBtns.insert(gBtns.end()-1,{clipR(pb),41,std::to_string(k)});}
        text(d,::W(p),{tx,fy+P(4),rr-(vid?P(190):P(150)),fy+P(30)},fSmall,R.off?DIM:FG);}
      text(d,right,{rr-P(144),fy+P(4),rr,fy+P(30)},fSmall,DIM,DT_RIGHT);
      G::Color track=T(0xEAEAED,0x2E2E33),on=T(0x161618,0xF2F2F3);fill(d,{l+ind,fy+P(33),rr,fy+P(35)},1,track,track);
      if(R.len&&R.got)fill(d,{l+ind,fy+P(33),l+ind+(int)(std::min(1.0,(double)R.got/R.len)*(rr-l-ind)),fy+P(35)},1,on,on);
    }
    RestoreDC(d,saved);
  }
  if(!gYtUrl.empty()){
    std::vector<YtOpt>opts;wstring ttl,sub,er,lgn;bool ld;
    {std::lock_guard<std::mutex>l(gYtUiMx);if(gYtLangs.size()>1){wchar_t nm[128]=L"";wstring cur=gYtLang<0?wstring(tr(L"Original",L"Оригинал")):W(gYtLangs[gYtLang]);
      if(gYtLang>=0&&GetLocaleInfoEx(W(gYtLangs[gYtLang]).c_str(),LOCALE_SLOCALIZEDLANGUAGENAME,nm,128)>0){cur=nm;if(!cur.empty())cur[0]=(wchar_t)towupper(cur[0]);}
      lgn=wstring(L"♪ ")+cur;}opts=gYtOpts;ttl=gYtTitle;sub=gYtSub;er=gYtErr;ld=gYtLoading;}
    gBtns.clear();fill(d,{-2,-2,c.right+2,c.bottom+2},0,C(0,0,0,150),C(0,0,0,150));
    int cw=min((int)P(500),(int)c.right-P(48));
    int rows=(int)opts.size(),avail=c.bottom-P(48)-P(112);
    int step=rows?min((int)P(52),avail/rows):0,rh=step>P(10)?step-P(6):step;
    int body=(ld||!er.empty())?P(110):rows*step;
    int ch=P(92)+body+P(14),x=(c.right-cw)/2,y=(c.bottom-ch)/2,l=x+P(24),rr=x+cw-P(24);
    fill(d,{x,y,x+cw,y+ch},16,T(0xFFFFFF,0x1E1E21),T(0xFFFFFF,0x1E1E21),T(0xE4E4E7,0x34343A));
    text(d,ld?wstring(tr(L"Getting video info…",L"Получаю данные видео…")):ttl,{l,y+P(16),rr-P(36),y+P(46)},fText,FG);
    button(d,{x+cw-P(48),y+P(18),x+cw-P(20),y+P(46)},L"✕",27,2);
    wstring line;if(!ld&&er.empty())line=(sub.empty()?wstring():sub+L"  ·  ")+tr(L"Choose quality",L"Выберите качество");
    text(d,line,{l,y+P(46),lgn.empty()?rr:rr-P(150),y+P(70)},fSmall,DIM);
    if(!ld&&er.empty()&&!lgn.empty())button(d,{rr-P(140),y+P(44),rr,y+P(72)},lgn.c_str(),31,2);
    int top=y+P(80);
    if(ld)text(d,tr(L"First time may take a minute",L"Первый раз может занять минуту"),{l,top+P(10),rr,top+P(40)},fSmall,DIM);
    else if(!er.empty()){SelectObject(d,fSmall);SetTextColor(d,RGB(220,80,80));RECT e2={l,top+P(6),rr,top+body};DrawTextW(d,er.c_str(),-1,&e2,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS);}
    else for(int k=0;k<rows;k++){
      RECT rb={l,top+k*step,rr,top+k*step+rh};bool hot=PtInRect(&rb,gMouse);
      G::Color bg=k==0?(hot?T(0x38383C,0xD4D4D8):T(0x161618,0xF2F2F3)):(hot?T(0xE4E4E7,0x34343A):T(0xF1F1F3,0x2A2A2E));
      COLORREF fg=k==0?(gDark?RGB(17,17,19):RGB(255,255,255)):FG,dm=k==0?(gDark?RGB(95,95,103):RGB(190,190,198)):DIM;
      fill(d,rb,10,bg,bg);
      text(d,opts[k].label,{rb.left+P(16),rb.top,rb.left+P(140),rb.bottom},fText,fg);
      text(d,(k==0&&!opts[k].audio?wstring(tr(L"Best · ",L"Лучшее · ")):wstring())+opts[k].tag,{rb.left+P(140),rb.top,rb.right-P(130),rb.bottom},fSmall,dm);
      if(opts[k].size)text(d,L"≈ "+human(opts[k].size),{rb.right-P(130),rb.top,rb.right-P(14),rb.bottom},fSmall,dm,DT_RIGHT);
      gBtns.push_back({rb,28,std::to_string(k)});
    }
  }
  if(!gAsk.empty()){
    gBtns.clear();fill(d,{-2,-2,c.right+2,c.bottom+2},0,C(0,0,0,150),C(0,0,0,150));
    wstring name;for(auto&i:v)if(i.gid==gAsk)name=::W(i.name);
    int cw=P(400),x=(c.right-cw)/2,y=(c.bottom-P(236))/2+(int)((1-gAskA)*P(18)),l=x+P(24),rr=x+cw-P(24);
    fill(d,{x,y,x+cw,y+P(236)},16,T(0xFFFFFF,0x1E1E21),T(0xFFFFFF,0x1E1E21),T(0xE4E4E7,0x34343A));
    text(d,tr(L"Delete download?",L"Удалить загрузку?"),{l,y+P(16),rr-P(36),y+P(48)},fText,FG);
    text(d,name,{l,y+P(48),rr,y+P(72)},fSmall,DIM);
    RECT b1={l,y+P(86),rr,y+P(128)},b2={l,y+P(136),rr,y+P(178)};
    bool h1=PtInRect(&b1,gMouse),h2=PtInRect(&b2,gMouse);
    G::Color g1=h1?T(0xE4E4E7,0x39393F):T(0xF1F1F3,0x2C2C31),g2=h2?C(190,52,52):C(214,66,66);
    fill(d,b1,10,g1,g1);text(d,tr(L"Remove from list",L"Удалить из списка"),b1,fText,FG,DT_CENTER);
    fill(d,b2,10,g2,g2);text(d,tr(L"Delete with files",L"Удалить полностью"),b2,fText,RGB(255,255,255),DT_CENTER);
    gBtns.push_back({b1,17,gAsk});gBtns.push_back({b2,18,gAsk});
    button(d,{x+cw-P(48),y+P(18),x+cw-P(20),y+P(46)},L"✕",19,2);
    button(d,{l,y+P(188),rr,y+P(220)},tr(L"Cancel",L"Отмена"),19,2);
  }
  if(!gSkipToast)drawToastLayer(d,c);
  {wstring h;{std::lock_guard<std::mutex>l(gHintMx);h=gHint;}if(!h.empty()&&IsWindowVisible(gEdit)&&gInfoId.empty()&&gYtUrl.empty()&&gAsk.empty())text(d,h,{P(44),P(112),c.right-P(340),P(136)},fSmall,DIM,DT_LEFT|DT_END_ELLIPSIS|DT_SINGLELINE);}
  if(gPlayerOn)drawPlayer(d,c);
  if(gOffK>0.002){double e=gOffK*gOffK*(3-2*gOffK);drawOffline(d,c,e,GetTickCount64()/1000.0);if(gOffK>0.5)gBtns.clear();}
}
static void drawToastLayer(HDC d,const RECT&c0){RECT c=c0;SetBkMode(d,TRANSPARENT);if(gModal&&!gPlayerOn){drawModal(d,c);return;}if(!gPlayerOn)drawMenu(d,c);
  if(gUndo.on&&!gPlayerOn){
    int tw=c.right-P(56);if(tw>P(560))tw=P(560);int x=(c.right-tw)/2,y=c.bottom-P(88);long long left=(long long)gUndo.until-(long long)GetTickCount64();if(left<0)left=0;
    RECT box={x,y,x+tw,y+P(64)};fill(d,box,12,T(0xFFFFFF,0x232327),T(0xFFFFFF,0x232327),T(0xE4E4E7,0x34343A));
    text(d,wstring(tr(L"Download deleted · ",L"Загрузка удалена · "))+std::to_wstring((left+999)/1000)+tr(L" s",L" с"),{x+P(18),y,x+tw-P(140),y+P(60)},fSmall,FG,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    RECT ub={x+tw-P(128),y+P(15),x+tw-P(16),y+P(49)};button(d,ub,tr(L"Undo",L"Отменить"),99,0);
    if(!gBtns.empty()&&gBtns.back().cmd==99){Btn bt=gBtns.back();gBtns.erase(std::remove_if(gBtns.begin(),gBtns.end(),[](const Btn&q){return q.cmd==99;}),gBtns.end());gBtns.insert(gBtns.begin(),bt);}
    int bw=(int)((tw-P(32))*left/15000);flat(d,{x+P(16),y+P(58),x+P(16)+bw,y+P(60)},0x161618,0xF2F2F3);}
  if(!gToast.empty()){
    int tw=c.right-P(56);if(tw>P(560))tw=P(560);double te=1-gToastK;te=te*te*te;int x=(c.right-tw)/2,y=c.bottom-P(88)-(gUndo.on?P(72):0)+(int)(te*P(110));
    RECT box={x,y,x+tw,y+P(64)};fill(d,box,12,T(0xFFFFFF,0x232327),T(0xFFFFFF,0x232327),T(0xE4E4E7,0x34343A));
    fill(d,{x+P(16),y+P(20),x+P(40),y+P(44)},12,gToastOk?C(60,165,95):C(220,70,70),gToastOk?C(60,165,95):C(220,70,70));
    text(d,gToastOk?L"✓":L"!",{x+P(16),y+P(19),x+P(40),y+P(43)},fText,RGB(255,255,255),DT_CENTER);
    SelectObject(d,fSmall);SetTextColor(d,FG);RECT tr_={x+P(54),y+P(8),x+tw-P(48),y+P(56)},m=tr_;
    DrawTextW(d,gToast.c_str(),-1,&m,DT_WORDBREAK|DT_CALCRECT|DT_NOPREFIX);
    int off=((tr_.bottom-tr_.top)-(m.bottom-m.top))/2;if(off>0)tr_.top+=off;
    DrawTextW(d,gToast.c_str(),-1,&tr_,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS);
    for(size_t k=0;k<gBtns.size();){RECT o;if(IntersectRect(&o,&gBtns[k].r,&box))gBtns.erase(gBtns.begin()+k);else k++;}
    button(d,{x+tw-P(40),y+P(18),x+tw-P(12),y+P(46)},L"✕",12,2);
  }
  if(!gClip.empty()&&gInfoId.empty()&&gYtUrl.empty()&&gAsk.empty()){
    int tw=c.right-P(56);if(tw>P(560))tw=P(560);double te=1-gClipK;te=te*te*te;int x=(c.right-tw)/2,y=c.bottom-P(164)+(int)(te*P(190));
    RECT box={x,y,x+tw,y+P(64)};fill(d,box,12,T(0xFFFFFF,0x232327),T(0xFFFFFF,0x232327),T(0xE4E4E7,0x34343A));
    text(d,tr(L"Link in clipboard",L"Ссылка в буфере"),{x+P(18),y+P(8),x+tw-P(180),y+P(28)},fSmall,DIM);
    {wstring ci;{std::lock_guard<std::mutex>l(gHintMx);ci=gClipInfo;}text(d,ci.empty()?gClip:ci,{x+P(18),y+P(30),x+tw-P(180),y+P(56)},fSmall,FG);}
    for(size_t k=0;k<gBtns.size();){RECT o;if(IntersectRect(&o,&gBtns[k].r,&box))gBtns.erase(gBtns.begin()+k);else k++;}
    button(d,{x+tw-P(160),y+P(18),x+tw-P(48),y+P(46)},tr(L"Download",L"Скачать"),33,2);
    button(d,{x+tw-P(40),y+P(18),x+tw-P(12),y+P(46)},L"✕",34,2);
  }
}
static void setStatus(const string&g,const char*st){std::lock_guard<std::mutex>l(gMx);gPend[g]={st,GetTickCount64()+8000};for(auto&i:gItems)if(i.gid==g){i.status=st;i.speed=0;}}
static void commitLimitFwd();
static void panel(bool on){
  commitLimitFwd();
  if(on==gPanel)return;
  RECT c;GetClientRect(gWnd,&c);hideEdit();
  HDC d=GetDC(gWnd);HDC base=CreateCompatibleDC(d),side=CreateCompatibleDC(d),frame=CreateCompatibleDC(d);
  HBITMAP b1=CreateCompatibleBitmap(d,c.right,c.bottom),b2=CreateCompatibleBitmap(d,c.right,c.bottom),b3=CreateCompatibleBitmap(d,c.right,c.bottom);
  auto o1=SelectObject(base,b1),o2=SelectObject(side,b2),o3=SelectObject(frame,b3);
  gMouse={-1,-1};gPanel=false;gAnim=0;paint(base,c);gPanel=true;gAnim=1;paint(side,c);
  int pw=P(340);LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  for(double t=0;t<1;){
    QueryPerformanceCounter(&t1);t=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart/0.22;if(t>1)t=1;
    double e=1-(1-t)*(1-t)*(1-t);if(!on)e=1-e;
    BitBlt(frame,0,0,c.right,c.bottom,base,0,0,SRCCOPY);
    BitBlt(frame,(int)(pw*e+0.5)-pw,0,pw,c.bottom,side,0,0,SRCCOPY);
    BitBlt(d,0,0,c.right,c.bottom,frame,0,0,SRCCOPY);
    if(DwmFlush()!=S_OK)Sleep(8);
  }
  SelectObject(base,o1);SelectObject(side,o2);SelectObject(frame,o3);DeleteObject(b1);DeleteObject(b2);DeleteObject(b3);DeleteDC(base);DeleteDC(side);DeleteDC(frame);ReleaseDC(gWnd,d);
  gPanel=on;gAnim=on?1:0;
  if(!on){showEdit();SetFocus(gEdit);}else SetFocus(gWnd);
  RedrawWindow(gWnd,0,0,RDW_INVALIDATE|RDW_UPDATENOW);
}
static int gSegA=-1,gSegB=-1;
static void segSlide(int from,int to){
  RECT c;GetClientRect(gWnd,&c);HDC d=GetDC(gWnd),a=CreateCompatibleDC(d),f=CreateCompatibleDC(d);
  HBITMAP m1=CreateCompatibleBitmap(d,c.right,c.bottom),m2=CreateCompatibleBitmap(d,c.right,c.bottom);auto o1=SelectObject(a,m1),o2=SelectObject(f,m2);SetBkMode(f,TRANSPARENT);
  POINT mp=gMouse;gMouse={-1,-1};paint(a,c);gMouse=mp;RECT seg=segRect(c);
  LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  for(double t=0;t<1;){QueryPerformanceCounter(&t1);t=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart/0.2;if(t>1)t=1;double e=t*t*(3-2*t);
    BitBlt(f,0,0,c.right,c.bottom,a,0,0,SRCCOPY);themeSeg(f,seg,from+(to-from)*e,1,gDark,gDark);
    BitBlt(d,seg.left-P(4),seg.top-P(4),seg.right-seg.left+P(8),seg.bottom-seg.top+P(8),f,seg.left-P(4),seg.top-P(4),SRCCOPY);
    if(DwmFlush()!=S_OK)Sleep(8);}
  SelectObject(a,o1);SelectObject(f,o2);DeleteObject(m1);DeleteObject(m2);DeleteDC(a);DeleteDC(f);ReleaseDC(gWnd,d);InvalidateRect(gWnd,0,FALSE);
}
static void toggleTheme(){
  RECT c;GetClientRect(gWnd,&c);HDC d=GetDC(gWnd),a=CreateCompatibleDC(d),b=CreateCompatibleDC(d),f=CreateCompatibleDC(d);
  HBITMAP m1=CreateCompatibleBitmap(d,c.right,c.bottom),m2=CreateCompatibleBitmap(d,c.right,c.bottom),m3=CreateCompatibleBitmap(d,c.right,c.bottom);
  auto o1=SelectObject(a,m1),o2=SelectObject(b,m2),o3=SelectObject(f,m3);SetBkMode(f,TRANSPARENT);
  gMouse={-1,-1};paint(a,c);bool from=gDark;gDark=!gDark;applyTheme();saveTheme();paint(b,c);
  LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  for(double t=0;t<1;){
    QueryPerformanceCounter(&t1);t=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart/0.22;if(t>1)t=1;
    double e=t*t*(3-2*t);
    BitBlt(f,0,0,c.right,c.bottom,a,0,0,SRCCOPY);
    BLENDFUNCTION bf={AC_SRC_OVER,0,(BYTE)(e*255),0};AlphaBlend(f,0,0,c.right,c.bottom,b,0,0,c.right,c.bottom,bf);
    if(gSegA>=0&&gPanel)themeSeg(f,segRect(c),gSegA+(gSegB-gSegA)*e,e,from,gDark);
    BitBlt(d,0,0,c.right,c.bottom,f,0,0,SRCCOPY);
    if(DwmFlush()!=S_OK)Sleep(8);
  }
  gSegA=-1;
  SelectObject(a,o1);SelectObject(b,o2);SelectObject(f,o3);DeleteObject(m1);DeleteObject(m2);DeleteObject(m3);DeleteDC(a);DeleteDC(b);DeleteDC(f);ReleaseDC(gWnd,d);
  RedrawWindow(gWnd,0,0,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
static void removeAnimated(const string&id,int rowTop){
  RECT c;GetClientRect(gWnd,&c);int top=P(144),h=P(100),w=c.right;
  HDC d=GetDC(gWnd),a=CreateCompatibleDC(d),f=CreateCompatibleDC(d);
  HBITMAP m1=CreateCompatibleBitmap(d,w,c.bottom+h),m2=CreateCompatibleBitmap(d,w,c.bottom);
  auto o1=SelectObject(a,m1),o2=SelectObject(f,m2);SetBkMode(f,TRANSPARENT);
  RECT tall=c;tall.bottom+=h;int scroll=gScroll;gMouse={-1,-1};paint(a,tall);gScroll=scroll;paint(a,tall);
  HDC ft=CreateCompatibleDC(d);HBITMAP m4=CreateCompatibleBitmap(d,w,c.bottom);auto o4=SelectObject(ft,m4);SetBkMode(ft,TRANSPARENT);
  {std::vector<Item>now;{std::lock_guard<std::mutex>l(gMx);for(auto&i:gItems)if(i.gid!=id)now.push_back(i);}drawFooter(ft,c,now);}
  HBRUSH bg=CreateSolidBrush(gDark?RGB(17,17,19):RGB(255,255,255));
  LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  for(double t=0;t<1;){
    QueryPerformanceCounter(&t1);t=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart/0.34;if(t>1)t=1;
    double s1=t/0.6>1?1:t/0.6,s2=t<0.35?0:(t-0.35)/0.65;
    double out=s1*s1,up=1-(1-s2)*(1-s2)*(1-s2);
    BitBlt(f,0,0,w,c.bottom,a,0,0,SRCCOPY);
    RECT below={0,rowTop,w,c.bottom-P(58)};FillRect(f,&below,bg);
    int saved=SaveDC(f);IntersectClipRect(f,0,top,w,c.bottom-P(58));
    BLENDFUNCTION bf={AC_SRC_OVER,0,(BYTE)((1-out)*255),0};
    AlphaBlend(f,(int)(w*0.35*out),rowTop,w,h,a,0,rowTop,w,h,bf);
    int dy=rowTop+h-(int)(h*up+0.5);
    if(c.bottom>dy)BitBlt(f,0,dy,w,c.bottom-dy+(int)(h*up),a,0,rowTop+h,SRCCOPY);
    RestoreDC(f,saved);
    BitBlt(f,0,c.bottom-P(58),w,P(58),ft,0,c.bottom-P(58),SRCCOPY);
    BitBlt(d,0,0,w,c.bottom,f,0,0,SRCCOPY);
    if(DwmFlush()!=S_OK)Sleep(8);
  }
  DeleteObject(bg);SelectObject(ft,o4);DeleteObject(m4);DeleteDC(ft);SelectObject(a,o1);SelectObject(f,o2);DeleteObject(m1);DeleteObject(m2);DeleteDC(a);DeleteDC(f);ReleaseDC(gWnd,d);
}
static void showInFolder(const string&id){
  string path,dir;{std::lock_guard<std::mutex>l(gMx);for(auto&i:gItems)if(i.gid==id){path=i.path;dir=i.dir;}}
  auto fix=[](wstring x){for(auto&c:x)if(c==L'/')c=L'\\';return x;};
  wstring p=fix(W(path)),d=fix(W(dir));
  if(!p.empty()&&GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES){
    if(PIDLIST_ABSOLUTE pid=ILCreateFromPathW(p.c_str())){SHOpenFolderAndSelectItems(pid,0,0,0);ILFree(pid);return;}}
  ShellExecuteW(gWnd,L"open",(d.empty()?gDir:d).c_str(),0,0,SW_SHOWNORMAL);
}
static void commitLimit(){
  if(!gTyping)return;gTyping=false;KillTimer(gWnd,4);
  int n=_wtoi(gBuf.c_str());if(n>1000)n=1000;
  if(n!=gLimit){gLimit=n;savePrefs();string v=std::to_string(n)+"M";run([v,n]{torCmd("limit\t"+std::to_string((long long)n*1048576)+"\t0");J r;rpc("changeGlobalOption","{\"max-overall-download-limit\":\""+v+"\"}",r);});}
  InvalidateRect(gWnd,0,FALSE);
}
static void beginLimit(){gTyping=true;gFresh=true;gCaret=true;gBuf=gLimit?std::to_wstring(gLimit):L"";SetFocus(gWnd);SetTimer(gWnd,4,530,0);}
static void typeLimit(wchar_t ch){
  if(!gTyping)return;
  if(ch==13){commitLimit();return;}
  if(ch==27){gTyping=false;KillTimer(gWnd,4);}
  else if(ch==8){if(gFresh)gBuf.clear();else if(!gBuf.empty())gBuf.pop_back();gFresh=false;}
  else if(ch>=L'0'&&ch<=L'9'){if(gFresh)gBuf.clear();gFresh=false;if(gBuf.size()<4)gBuf+=ch;}
  gCaret=true;InvalidateRect(gWnd,0,FALSE);
}
static void commitLimitFwd(){commitLimit();}
static void slide(bool on,int top){
  RECT c;GetClientRect(gWnd,&c);HDC d=GetDC(gWnd),a=CreateCompatibleDC(d),f=CreateCompatibleDC(d);
  HBITMAP m1=CreateCompatibleBitmap(d,c.right,c.bottom),m2=CreateCompatibleBitmap(d,c.right,c.bottom);
  auto o1=SelectObject(a,m1),o2=SelectObject(f,m2);SetBkMode(f,TRANSPARENT);
  POINT mp=gMouse;gMouse={-1,-1};paint(a,c);gMouse=mp;
  int r=P(312);RECT sw={r-P(40),top,r,top+P(22)};
  LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  for(double t=0;t<1;){
    QueryPerformanceCounter(&t1);t=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart/0.18;if(t>1)t=1;
    double e=t*t*(3-2*t);
    BitBlt(f,0,0,c.right,c.bottom,a,0,0,SRCCOPY);
    notifySwitch(f,sw,on?e:1-e);
    BitBlt(d,sw.left-P(4),sw.top-P(4),sw.right-sw.left+P(8),sw.bottom-sw.top+P(8),f,sw.left-P(4),sw.top-P(4),SRCCOPY);
    if(DwmFlush()!=S_OK)Sleep(8);
  }
  SelectObject(a,o1);SelectObject(f,o2);DeleteObject(m1);DeleteObject(m2);DeleteDC(a);DeleteDC(f);ReleaseDC(gWnd,d);
  InvalidateRect(gWnd,0,FALSE);
}
static void toggleNotify(){gNotify=!gNotify;savePrefs();slide(gNotify,setMid(3,22));}
static wstring winPath(const string&u){wstring x=W(u);for(auto&c:x)if(c==L'/')c=L'\\';return x;}
static wstring fullPath(const wstring&p){std::vector<wchar_t>b(32768);DWORD n=GetFullPathNameW(p.c_str(),(DWORD)b.size(),b.data(),0);if(!n||n>=b.size())return L"";wstring r(b.data(),n);while(r.size()>3&&r.back()==L'\\')r.pop_back();return r;}
static bool insideDir(const wstring&root,const wstring&p){
  if(p.size()<=root.size()+1||_wcsnicmp(p.c_str(),root.c_str(),root.size())||p[root.size()]!=L'\\')return false;
  for(size_t k=p.find(L'\\',root.size()+1);k!=wstring::npos;k=p.find(L'\\',k+1)){DWORD a=GetFileAttributesW(p.substr(0,k).c_str());if(a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_REPARSE_POINT))return false;}
  return true;
}
static void wipe(const wstring&path){
  DWORD a=GetFileAttributesW(path.c_str());if(a==INVALID_FILE_ATTRIBUTES)return;
  if(a&FILE_ATTRIBUTE_DIRECTORY){
    if(!(a&FILE_ATTRIBUTE_REPARSE_POINT)){
      WIN32_FIND_DATAW fd;HANDLE h=FindFirstFileW((path+L"\\*").c_str(),&fd);
      if(h!=INVALID_HANDLE_VALUE){do{wstring n=fd.cFileName;if(n==L"."||n==L"..")continue;wipe(path+L"\\"+n);}while(FindNextFileW(h,&fd));FindClose(h);}
    }
    SetFileAttributesW(path.c_str(),FILE_ATTRIBUTE_NORMAL);RemoveDirectoryW(path.c_str());
  }else{SetFileAttributesW(path.c_str(),FILE_ATTRIBUTE_NORMAL);DeleteFileW(path.c_str());}
}
static void eraseDownload(const std::vector<string>&files,const string&dirU,const string&name){
  wstring root=fullPath(winPath(dirU));
  if(root.size()<4)return;
  std::vector<wstring>targets;
  if(!name.empty()&&name!="."&&name!=".."&&name.find('/')==string::npos&&name.find('\\')==string::npos)targets.push_back(root+L"\\"+W(name));
  for(auto&u:files)targets.push_back(winPath(u));
  for(auto&t:targets)t=fullPath(t);
  std::vector<wstring>all;
  for(auto&t:targets)if(insideDir(root,t)){all.push_back(t);all.push_back(t+L".aria2");}
  bool failed=false;
  for(auto&t:all){
    for(int n=0;n<40;n++){
      wipe(t);
      if(GetFileAttributesW(t.c_str())==INVALID_FILE_ATTRIBUTES)break;
      if(n==39)failed=true;else Sleep(250);
    }
  }
  for(auto&t:targets){
    if(!insideDir(root,t))continue;
    for(wstring d=t.substr(0,t.find_last_of(L'\\'));d.size()>root.size();d=d.substr(0,d.find_last_of(L'\\')))if(!RemoveDirectoryW(d.c_str()))break;
  }
  if(failed)fail(tr(L"Some files are in use and were not deleted.",L"Часть файлов занята другой программой и не удалена."));
}
static void fadeAsk(string id,bool open){
  RECT c;GetClientRect(gWnd,&c);HDC d=GetDC(gWnd),a=CreateCompatibleDC(d),b=CreateCompatibleDC(d),f=CreateCompatibleDC(d);
  HBITMAP m1=CreateCompatibleBitmap(d,c.right,c.bottom),m2=CreateCompatibleBitmap(d,c.right,c.bottom),m3=CreateCompatibleBitmap(d,c.right,c.bottom);
  auto o1=SelectObject(a,m1),o2=SelectObject(b,m2),o3=SelectObject(f,m3);
  hideEdit();gMouse={-1,-1};gAsk.clear();paint(a,c);gAsk=id;gAskA=1;paint(b,c);
  LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  for(double t=0;t<1;){
    QueryPerformanceCounter(&t1);t=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart/0.22;if(t>1)t=1;
    double e=1-(1-t)*(1-t)*(1-t),k=open?e:1-e;
    BitBlt(f,0,0,c.right,c.bottom,a,0,0,SRCCOPY);
    BLENDFUNCTION bf={AC_SRC_OVER,0,(BYTE)(k*255),0};AlphaBlend(f,0,0,c.right,c.bottom,b,0,0,c.right,c.bottom,bf);
    BitBlt(d,0,0,c.right,c.bottom,f,0,0,SRCCOPY);
    if(DwmFlush()!=S_OK)Sleep(8);
  }
  SelectObject(a,o1);SelectObject(b,o2);SelectObject(f,o3);DeleteObject(m1);DeleteObject(m2);DeleteObject(m3);DeleteDC(a);DeleteDC(b);DeleteDC(f);ReleaseDC(gWnd,d);
  gAskA=1;if(!open){gAsk.clear();showEdit();}else SetFocus(gWnd);
  RedrawWindow(gWnd,0,0,RDW_INVALIDATE|RDW_UPDATENOW);
}
static void closeAsk(){fadeAsk(gAsk,false);}
static void commitDelete(){
  if(!gUndo.on)return;gUndo.on=false;KillTimer(gWnd,19);
  string id=gUndo.id,dir=gUndo.dir;bool withFiles=gUndo.files;std::vector<string>files=gUndo.fl;
  if(isYt(id)){run([id,withFiles]{ytRemove(id,withFiles);});return;}
  if(isTor(id)){run([id,withFiles]{
      std::vector<string>fl;string dr,name;
      if(withFiles){string t=torCmd("info\t"+id);if(!t.empty()&&t[0]=='{'){const char*p=t.c_str();J st=parse(p);dr=st["dir"].s;name=st["bittorrent"]["info"]["name"].s;
          for(auto&f:st["files"].a)if(!f["path"].s.empty())fl.push_back(f["path"].s);}}
      tombAdd(id);torCmd("remove\t"+id+"\t"+(withFiles?"1":"0"));
      if(withFiles){if(gExiting)torQuit();else Sleep(800);eraseDownload(fl,dr,name);}});return;}
  run([id,files,dir,withFiles]{
    J r;std::vector<string>fl=files;string dr=dir,name;
    J st;if(rpc("tellStatus",Q(id)+",[\"files\",\"dir\",\"bittorrent\"]",st)){
      if(!st["dir"].s.empty())dr=st["dir"].s;name=st["bittorrent"]["info"]["name"].s;if(!st["files"].a.empty()&&!st["files"].a[0]["uris"].a.empty())tombAdd(st["files"].a[0]["uris"].a[0]["uri"].s);
      for(auto&f:st["files"].a)if(!f["path"].s.empty())fl.push_back(f["path"].s);}
    forget(id);
    if(!rpc("forceRemove",Q(id),r))rpc("removeDownloadResult",Q(id),r);
    for(int n=0;n<50;n++){J q;if(!rpc("tellStatus",Q(id)+",[\"status\"]",q))break;string x=q["status"].s;if(x!="active"&&x!="waiting"&&x!="paused")break;Sleep(100);}
    rpc("removeDownloadResult",Q(id),r);
    Sleep(300);
    if(withFiles)eraseDownload(fl,dr,name);
    rpc("saveSession","",r);});
}
static void undoDelete(){
  if(!gUndo.on)return;gUndo.on=false;KillTimer(gWnd,19);string id=gUndo.id;
  {std::lock_guard<std::mutex>l(gMx);gHidden.erase(id);}
  if(gUndo.wasActive){if(isYt(id))ytResume(id);else if(isTor(id))run([id]{torCmd("resume\t"+id);});else run([id]{J r;rpc("unpause",Q(id),r);});}
  InvalidateRect(gWnd,0,FALSE);
}
static void deleteDownload(string id,bool withFiles){
  commitDelete();
  unhold(id);
  std::vector<string>files;string dir;bool act=false;
  {std::lock_guard<std::mutex>l(gMx);for(auto&i:gItems)if(i.gid==id){files=i.files;dir=i.dir;act=i.status=="active"||i.status=="waiting";}}
  closeAsk();removeAnimated(id,gAskTop);
  {std::lock_guard<std::mutex>l(gMx);gHidden.insert(id);for(size_t k=0;k<gItems.size();k++)if(gItems[k].gid==id){gItems.erase(gItems.begin()+k);break;}}
  if(act){if(isYt(id))ytPause(id);else if(isTor(id))run([id]{torCmd("pause\t"+id);});else run([id]{J r;rpc("forcePause",Q(id),r);});}
  gUndo.on=true;gUndo.id=id;gUndo.dir=dir;gUndo.fl=files;gUndo.files=withFiles;gUndo.wasActive=act;gUndo.until=GetTickCount64()+15000;SetTimer(gWnd,19,15,0);
  InvalidateRect(gWnd,0,FALSE);
}
static void changeZoom(int step);
static void fadeLayer(const std::function<void()>&change){
  RECT c;GetClientRect(gWnd,&c);HDC d=GetDC(gWnd),a=CreateCompatibleDC(d),b=CreateCompatibleDC(d),f=CreateCompatibleDC(d);
  HBITMAP m1=CreateCompatibleBitmap(d,c.right,c.bottom),m2=CreateCompatibleBitmap(d,c.right,c.bottom),m3=CreateCompatibleBitmap(d,c.right,c.bottom);
  auto o1=SelectObject(a,m1),o2=SelectObject(b,m2),o3=SelectObject(f,m3);
  hideEdit();gMouse={-1,-1};paint(a,c);change();paint(b,c);
  LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  for(double t=0;t<1;){
    QueryPerformanceCounter(&t1);t=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart/0.22;if(t>1)t=1;
    double e=1-(1-t)*(1-t)*(1-t);
    BitBlt(f,0,0,c.right,c.bottom,a,0,0,SRCCOPY);
    BLENDFUNCTION bf={AC_SRC_OVER,0,(BYTE)(e*255),0};AlphaBlend(f,0,0,c.right,c.bottom,b,0,0,c.right,c.bottom,bf);
    BitBlt(d,0,0,c.right,c.bottom,f,0,0,SRCCOPY);
    if(DwmFlush()!=S_OK)Sleep(8);
  }
  SelectObject(a,o1);SelectObject(b,o2);SelectObject(f,o3);DeleteObject(m1);DeleteObject(m2);DeleteObject(m3);DeleteDC(a);DeleteDC(b);DeleteDC(f);ReleaseDC(gWnd,d);
  if(gInfoId.empty()&&gYtUrl.empty())showEdit();else SetFocus(gWnd);
  RedrawWindow(gWnd,0,0,RDW_INVALIDATE|RDW_UPDATENOW);
}
static void openInfo(const string&id){
  wstring name;{std::lock_guard<std::mutex>l(gMx);for(auto&i:gItems)if(i.gid==id)name=W(i.name);}
  fadeLayer([&]{std::lock_guard<std::mutex>l(gInfoMx);gInfoId=id;gInfo=J();gInfoName=name;gInfoScroll=0;gInfoTarget=0;gOpen.clear();});
  run([]{fetchInfo();InvalidateRect(gWnd,0,FALSE);});
}

static void playerFail();
struct PlayCb:IMFPMediaPlayerCallback{
  ULONG STDMETHODCALLTYPE AddRef()override{return 2;}ULONG STDMETHODCALLTYPE Release()override{return 1;}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r,void**o)override{if(r==IID_IUnknown||r==__uuidof(IMFPMediaPlayerCallback)){*o=this;return S_OK;}*o=0;return E_NOINTERFACE;}
  void STDMETHODCALLTYPE OnMediaPlayerEvent(MFP_EVENT_HEADER*h)override{
    if(!gMP||!gPlayerOn)return;
    if(FAILED(h->hrEvent)){PostMessageW(gWnd,WM_APP+40,(WPARAM)gMP,0);return;}
    switch(h->eEventType){
      case MFP_EVENT_TYPE_MEDIAITEM_SET:{PROPVARIANT v;PropVariantInit(&v);if(SUCCEEDED(gMP->GetDuration(MFP_POSITIONTYPE_100NS,&v))&&v.vt==VT_UI8)gDurMs=(long long)(v.uhVal.QuadPart/10000);PropVariantClear(&v);gMP->SetVolume(gVol);gMP->SetRate(gRate);gMP->UpdateVideo();break;}
      case MFP_EVENT_TYPE_PLAYBACK_ENDED:{PostMessageW(gWnd,WM_APP+20,0,0);PROPVARIANT p;PropVariantInit(&p);p.vt=VT_I8;p.hVal.QuadPart=0;gMP->SetPosition(MFP_POSITIONTYPE_100NS,&p);gMP->Pause();gPaused=true;gPosMs=0;break;}
      case MFP_EVENT_TYPE_PLAY:gPaused=false;break;
      case MFP_EVENT_TYPE_PAUSE:gPaused=true;break;
      default:break;}
    InvalidateRect(gWnd,0,FALSE);}
};
static PlayCb gPlayCb;
static LRESULT CALLBACK vidProc(HWND h,UINT m,WPARAM w,LPARAM l){
  if(m==WM_KEYDOWN){SendMessageW(gWnd,m,w,l);return 0;}if(m==WM_CHAR){SendMessageW(gWnd,m,w,l);return 0;}
  if(m==WM_LBUTTONDOWN){PostMessageW(gWnd,WM_APP+14,0,0);return 0;}
  if(m==WM_ERASEBKGND){RECT r;GetClientRect(h,&r);FillRect((HDC)w,&r,(HBRUSH)GetStockObject(BLACK_BRUSH));return 1;}
  if(m==WM_PAINT&&gMP){gMP->UpdateVideo();}
  return DefWindowProcW(h,m,w,l);
}
static void layoutPlayer(){if(!gVid)return;RECT c;GetClientRect(gWnd,&c);RECT v=playVideoRect(c);MoveWindow(gVid,v.left,v.top,v.right-v.left,v.bottom-v.top,TRUE);if(gMP)gMP->UpdateVideo();}
static void playerSeek(long long ms){if(!gMP||gDurMs<=0)return;if(ms<0)ms=0;if(ms>gDurMs)ms=gDurMs;PROPVARIANT p;PropVariantInit(&p);p.vt=VT_I8;p.hVal.QuadPart=ms*10000;gMP->SetPosition(MFP_POSITIONTYPE_100NS,&p);gPosMs=ms;}
static void playerToggle(){if(!gMP)return;if(gPaused){gMP->Play();gPaused=false;}else{gMP->Pause();gPaused=true;}InvalidateRect(gWnd,0,FALSE);}
static void playerSetVol(float v){if(v<0)v=0;if(v>1)v=1;gVol=v;if(gMP)gMP->SetVolume(v);}
static void playerKill(){KillTimer(gWnd,13);if(gMP){gMP->Shutdown();gMP->Release();gMP=0;}if(gVid){DestroyWindow(gVid);gVid=0;}}
static void playerRate(){static const float rs[]={1.f,1.25f,1.5f,2.f,0.75f};int k=0;for(int i=0;i<5;i++)if(rs[i]==gRate)k=i;gRate=rs[(k+1)%5];if(gMP)gMP->SetRate(gRate);}
static void pipToggle(){if(!gPip){GetWindowRect(gWnd,&gPipSaved);RECT wa;SystemParametersInfoW(SPI_GETWORKAREA,0,&wa,0);int w=(int)(620*gDpi),h=(int)(440*gDpi);gPip=true;SetWindowPos(gWnd,HWND_TOPMOST,wa.right-w-P(16),wa.bottom-h-P(16),w,h,SWP_SHOWWINDOW);}
  else{gPip=false;SetWindowPos(gWnd,HWND_NOTOPMOST,gPipSaved.left,gPipSaved.top,gPipSaved.right-gPipSaved.left,gPipSaved.bottom-gPipSaved.top,SWP_SHOWWINDOW);}layoutPlayer();InvalidateRect(gWnd,0,FALSE);}
static void closePlayer(){if(!gPlayerOn)return;if(gPip)pipToggle();prefsSave();watchUpdate(gPlayPath,gPlayTitle,gPosMs,gDurMs);playerKill();fadeLayer([]{gPlayerOn=false;gSeekDrag=gVolDrag=false;});}
static bool gPlayLive=false;
static void playerFail(){wstring p=gPlayPath;playerKill();gPlayerOn=false;InvalidateRect(gWnd,0,FALSE);
  if(gPlayLive){msg(tr(L"Not enough is downloaded yet. Try again in a minute.",L"Пока скачано мало. Попробуйте через минуту."));return;}
  ShellExecuteW(gWnd,L"open",p.c_str(),0,0,SW_SHOWNORMAL);}
// a file that is still being written can only be opened with shared write access
static bool playShared(const wstring&path){
  static bool mf=false;if(!mf)mf=SUCCEEDED(MFStartup(MF_VERSION,MFSTARTUP_LITE));
  IMFByteStream*bs=0;if(FAILED(MFCreateFile(MF_ACCESSMODE_READ,MF_OPENMODE_FAIL_IF_NOT_EXIST,MF_FILEFLAGS_ALLOW_WRITE_SHARING,path.c_str(),&bs))||!bs)return false;
  IMFAttributes*at=0;if(SUCCEEDED(bs->QueryInterface(IID_IMFAttributes,(void**)&at))){at->SetString(MF_BYTESTREAM_ORIGIN_NAME,path.c_str());at->Release();}
  bool ok=false;IMFPMediaItem*it=0;
  if(SUCCEEDED(MFPCreateMediaPlayer(0,FALSE,0,&gPlayCb,gVid,&gMP))&&gMP){
    if(SUCCEEDED(gMP->CreateMediaItemFromObject(bs,TRUE,0,&it))&&it){ok=SUCCEEDED(gMP->SetMediaItem(it))&&SUCCEEDED(gMP->Play());it->Release();}
    if(!ok){gMP->Shutdown();gMP->Release();gMP=0;}}
  bs->Release();return ok;
}
static void openPlayer(const wstring&path,const wstring&title){
  if(gPlayerOn)return;
  static bool reg=false;if(!reg){reg=true;WNDCLASSW wc={0};wc.lpfnWndProc=vidProc;wc.hInstance=GetModuleHandleW(0);wc.lpszClassName=L"VtVid";wc.hCursor=LoadCursor(0,IDC_ARROW);RegisterClassW(&wc);}
  gPlayPath=path;gPlayTitle=title;gDurMs=0;gPosMs=0;gPaused=false;watchEnsure();loadSubs(path);gResumeMs=0;for(auto&x:gWatch)if(x.path==path&&x.pos>5000)gResumeMs=x.pos;
  fadeLayer([]{gPlayerOn=true;});
  gVid=CreateWindowExW(0,L"VtVid",L"",WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS,0,0,10,10,gWnd,0,GetModuleHandleW(0),0);
  layoutPlayer();
  if(!playShared(path)&&(FAILED(MFPCreateMediaPlayer(path.c_str(),TRUE,0,&gPlayCb,gVid,&gMP))||!gMP)){playerFail();return;}
  SetTimer(gWnd,13,100,0);SetFocus(gWnd);
}
static std::atomic<int>gWatchGen{0};
static void watchLive(const string&id,int k,const string&path){
  int gen=++gWatchGen;msg(tr(L"Buffering…",L"Буферизация…"));gToastOk=true;
  run([id,k,path,gen]{torCmd("stream\t"+id+"\t"+std::to_string(k));wstring w=W(path);for(auto&c:w)if(c==L'/')c=L'\\';
    std::thread([id,k,w,gen]{int last=-1;
      for(int n=0;n<600&&gRun&&gen==gWatchGen;n++){
        string r=torCmd("ready\t"+id+"\t"+std::to_string(k));int have=0,need=0;bool known=sscanf(r.c_str(),"OK %d %d",&have,&need)==2&&need>0;
        bool there=GetFileAttributesW(w.c_str())!=INVALID_FILE_ATTRIBUTES;
        if(there&&((known&&have>=need)||(!known&&n>10))){PostMessageW(gWnd,WM_APP+32,0,(LPARAM)new wstring(w));return;}
        int pct=known?std::min(100,have*100/need):0;if(pct!=last&&n%2==0){last=pct;PostMessageW(gWnd,WM_APP+10,0,(LPARAM)new wstring(wstring(tr(L"Buffering… ",L"Буферизация… "))+std::to_wstring(pct)+L"%"));}
        Sleep(500);}
      if(gRun&&gen==gWatchGen)fail(tr(L"Download is too slow to watch right now.",L"Скорость слишком низкая, смотреть пока нельзя."));}).detach();});
}
static void closeInfo(){if(!gInfoId.empty())fadeLayer([]{std::lock_guard<std::mutex>l(gInfoMx);gInfoId.clear();});}
static wstring appDir(){wchar_t me[MAX_PATH];GetModuleFileNameW(0,me,MAX_PATH);wstring p=me;return p.substr(0,p.find_last_of(L'\\')+1);}
static wstring ytExe(){return gData+L"\\yt-dlp.exe";}
static wstring gPlayTitleOv;
static void trailerStart(const wstring&title,int kind){
  wstring q=title+(kind==1?L" official game trailer":kind==2?L" official series trailer":L" official trailer");
  ShellExecuteW(gWnd,L"open",(L"https://www.youtube.com/results?search_query="+urlEncW(q)).c_str(),0,0,SW_SHOWNORMAL);
}
static bool spawnProc(wstring cmd,HANDLE&proc,HANDLE&job,HANDLE&rd){
  SECURITY_ATTRIBUTES sa={sizeof sa,0,TRUE};HANDLE r=0,w=0;
  if(!CreatePipe(&r,&w,&sa,0))return false;SetHandleInformation(r,HANDLE_FLAG_INHERIT,0);
  HANDLE nul=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,0);
  STARTUPINFOW si={sizeof si};si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=nul;si.hStdOutput=w;si.hStdError=w;
  PROCESS_INFORMATION pi={};
  BOOL ok=CreateProcessW(0,&cmd[0],0,0,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,0,gData.c_str(),&si,&pi);if(ok)noThrottle(pi.hProcess);
  CloseHandle(w);if(nul!=INVALID_HANDLE_VALUE)CloseHandle(nul);
  if(!ok){CloseHandle(r);return false;}
  job=CreateJobObjectW(0,0);
  if(job){JOBOBJECT_EXTENDED_LIMIT_INFORMATION li={};li.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job,JobObjectExtendedLimitInformation,&li,sizeof li);AssignProcessToJobObject(job,pi.hProcess);}
  ResumeThread(pi.hThread);CloseHandle(pi.hThread);proc=pi.hProcess;rd=r;return true;
}
static void readAll(HANDLE proc,HANDLE job,HANDLE rd,DWORD ms,string&out){
  ULONGLONG t0=GetTickCount64();char b[65536];
  for(;;){
    DWORD av=0;if(!PeekNamedPipe(rd,0,0,0,&av,0))break;
    if(av){DWORD n=0;if(!ReadFile(rd,b,av<sizeof b?av:(DWORD)sizeof b,&n,0)||!n)break;out.append(b,n);continue;}
    if(WaitForSingleObject(proc,40)==WAIT_OBJECT_0){if(PeekNamedPipe(rd,0,0,0,&av,0)&&av)continue;break;}
    if(GetTickCount64()-t0>ms){if(job)TerminateJobObject(job,1);break;}
  }
}
static bool fetchFile(const wchar_t*url,const wstring&path){
  URL_COMPONENTSW u={sizeof u};wchar_t host[256],obj[2048];u.lpszHostName=host;u.dwHostNameLength=256;u.lpszUrlPath=obj;u.dwUrlPathLength=2048;
  if(!WinHttpCrackUrl(url,0,0,&u))return false;
  HINTERNET ses=WinHttpOpen(L"Mozilla/5.0",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,0,0,0);if(!ses)return false;
  HINTERNET c=WinHttpConnect(ses,host,u.nPort,0);
  HINTERNET r=c?WinHttpOpenRequest(c,L"GET",obj,0,0,0,u.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0):0;
  bool ok=false;
  if(r&&WinHttpSendRequest(r,0,0,0,0,0,0)&&WinHttpReceiveResponse(r,0)){
    DWORD st=0,sl=sizeof st;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&st,&sl,0);
    if(st==200){wstring tmp=path+L".part";HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
      if(f!=INVALID_HANDLE_VALUE){std::vector<char>b(1<<16);DWORD n;ok=true;
        while(WinHttpReadData(r,b.data(),(DWORD)b.size(),&n)&&n){DWORD w;if(!WriteFile(f,b.data(),n,&w,0)||w!=n){ok=false;break;}}
        CloseHandle(f);if(ok){DeleteFileW(path.c_str());ok=MoveFileW(tmp.c_str(),path.c_str())!=0;}else DeleteFileW(tmp.c_str());}}}
  if(r)WinHttpCloseHandle(r);if(c)WinHttpCloseHandle(c);WinHttpCloseHandle(ses);return ok;
}
static std::mutex gYtPrep;
static bool ytReady(){
  std::lock_guard<std::mutex>l(gYtPrep);
  if(GetFileAttributesW(ytExe().c_str())==INVALID_FILE_ATTRIBUTES)
    fetchFile(L"https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe",ytExe());
  if(GetFileAttributesW(ytExe().c_str())==INVALID_FILE_ATTRIBUTES)return false;
  wstring fd=gData+L"\\ffmpeg";
  if(GetFileAttributesW((fd+L"\\ffmpeg.exe").c_str())==INVALID_FILE_ATTRIBUTES){
    wstring z=gData+L"\\ffmpeg.zip",tmp=fd+L".tmp";
    if(fetchFile(L"https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-lgpl-shared.zip",z)){
      wchar_t sys[MAX_PATH];GetSystemDirectoryW(sys,MAX_PATH);
      wipe(tmp);CreateDirectoryW(tmp.c_str(),0);
      wstring cmd=wstring(L"\"")+sys+L"\\tar.exe\" -xf "+qa(z)+L" -C "+qa(tmp)+L" --strip-components=2 \"*/bin/*\"";
      HANDLE pr=0,jb=0,rd=0;DWORD code=1;if(spawnProc(cmd,pr,jb,rd)){string o;readAll(pr,jb,rd,300000,o);GetExitCodeProcess(pr,&code);CloseHandle(rd);CloseHandle(pr);if(jb)CloseHandle(jb);}
      if(code==0&&GetFileAttributesW((tmp+L"\\ffmpeg.exe").c_str())!=INVALID_FILE_ATTRIBUTES){wipe(fd);MoveFileW(tmp.c_str(),fd.c_str());}
      wipe(tmp);DeleteFileW(z.c_str());}
  }
  return GetFileAttributesW((fd+L"\\ffmpeg.exe").c_str())!=INVALID_FILE_ATTRIBUTES;
}
static wstring ytCommon(){
  return L"\""+ytExe()+L"\" --no-warnings --no-colors --encoding utf-8 --ffmpeg-location \""+gData+L"\\ffmpeg\" --js-runtimes \"quickjs:"+appDir()+L"qjs.exe\"";
}
static std::mutex gScanMx;
static wstring defenderExe(){
  wchar_t pf[MAX_PATH]=L"",pd[MAX_PATH]=L"";GetEnvironmentVariableW(L"ProgramFiles",pf,MAX_PATH);GetEnvironmentVariableW(L"ProgramData",pd,MAX_PATH);
  wstring a=wstring(pd)+L"\\Microsoft\\Windows Defender\\Platform\\",best;
  WIN32_FIND_DATAW fd;HANDLE h=FindFirstFileW((a+L"*").c_str(),&fd);
  if(h!=INVALID_HANDLE_VALUE){do{if((fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&fd.cFileName[0]!=L'.'&&GetFileAttributesW((a+fd.cFileName+L"\\MpCmdRun.exe").c_str())!=INVALID_FILE_ATTRIBUTES&&wstring(fd.cFileName)>best)best=fd.cFileName;}while(FindNextFileW(h,&fd));FindClose(h);}
  if(!best.empty())return a+best+L"\\MpCmdRun.exe";
  wstring b=wstring(pf)+L"\\Windows Defender\\MpCmdRun.exe";return GetFileAttributesW(b.c_str())!=INVALID_FILE_ATTRIBUTES?b:L"";
}
static void scanAsync(const string&path,const string&name){
  if(path.empty())return;
  std::thread([path,name]{
    std::lock_guard<std::mutex>l(gScanMx);Sleep(1500);
    wstring exe=defenderExe();if(exe.empty())return;
    wstring p=W(path);for(auto&c:p)if(c==L'/')c=L'\\';
    if(GetFileAttributesW(p.c_str())==INVALID_FILE_ATTRIBUTES)return;
    HANDLE pr=0,jb=0,rd=0;if(!spawnProc(L"\""+exe+L"\" -Scan -ScanType 3 -File "+qa(p)+L" -DisableRemediation",pr,jb,rd))return;
    string o;readAll(pr,jb,rd,900000,o);DWORD code=0;GetExitCodeProcess(pr,&code);CloseHandle(rd);CloseHandle(pr);if(jb)CloseHandle(jb);
    if(code==2)fail(tr(L"Windows Defender found a threat in \"",L"Защитник Windows нашёл угрозу в «")+W(name)+tr(L"\". Do not open it.",L"». Не открывайте файл."));
  }).detach();
}
static YtJob*ytFind(const string&id){for(auto&j:gYt)if(j.id==id)return &j;return 0;}
static void ytSave(){
  string t;{std::lock_guard<std::mutex>l(gYtMx);for(auto&j:gYt){if(j.status=="complete")continue;
    t+=j.id+"\t"+oneLine(j.base)+"\t"+oneLine(U(j.dir))+"\t"+oneLine(j.title)+"\t"+oneLine(j.fmt)+"\t"+(j.audio?"1":"0")+"\t"+std::to_string(j.expected)+"\t"+oneLine(j.url)+"\t"+(j.list?"1":"0")+"\t"+std::to_string(j.n)+"\n";}}
  writeFile(gData+L"\\yt.txt",t);
}
static void ytLoad(){
  string t=readFile(gData+L"\\yt.txt");std::lock_guard<std::mutex>l(gYtMx);
  for(size_t a=0,b;(b=t.find('\n',a))!=string::npos;a=b+1){
    string ln=t.substr(a,b-a);std::vector<string>f;
    for(size_t s=0,e;;s=e+1){e=ln.find('\t',s);if(e==string::npos){f.push_back(ln.substr(s));break;}f.push_back(ln.substr(s,e-s));}
    if(f.size()<8)continue;
    YtJob j;j.id=f[0];j.base=f[1];j.dir=W(f[2]);j.title=f[3];j.fmt=f[4];j.audio=f[5]=="1";j.expected=_atoi64(f[6].c_str());j.total=j.expected;j.url=f[7];if(f.size()>=10){j.list=f[8]=="1";j.n=atoi(f[9].c_str());}
    gYt.push_back(j);int n=atoi(j.id.c_str()+2);if(n>gYtSeq)gYtSeq=n;
  }
}
static void ytAppend(std::vector<Item>&out){
  std::lock_guard<std::mutex>l(gYtMx);
  for(auto&j:gYt){Item i;i.gid=j.id;i.status=j.status;i.name=j.title;i.err=j.err;i.note=j.note;if(j.list&&j.note.empty()&&j.idx>0)i.note="pl:"+std::to_string(j.idx)+"/"+std::to_string(j.n);i.total=j.total;i.done=j.done;
    i.speed=j.status=="active"?j.speed:0;i.dir=U(j.dir);string d=i.dir;for(auto&c:d)if(c=='\\')c='/';
    i.path=d+"/"+j.base+(j.audio?".m4a":".mp4");out.push_back(i);}
}
static bool wipeMatching(const wstring&dir,const wstring&base){
  bool left=false;WIN32_FIND_DATAW fd;HANDLE h=FindFirstFileW((dir+L"\\"+base+L".*").c_str(),&fd);
  if(h==INVALID_HANDLE_VALUE)return false;
  do{if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;wstring p=dir+L"\\"+fd.cFileName;
    SetFileAttributesW(p.c_str(),FILE_ATTRIBUTE_NORMAL);if(!DeleteFileW(p.c_str()))left=true;}while(FindNextFileW(h,&fd));
  FindClose(h);return left;
}
static void ytRun(string id,int gen){
  if(gen>0)Sleep(500);
  YtJob j;{std::lock_guard<std::mutex>l(gYtMx);YtJob*p=ytFind(id);if(!p||p->gen!=gen||p->stopping)return;j=*p;}
  {std::lock_guard<std::mutex>u(gYtUpd);}
  auto setErr=[&](const wstring&m){std::lock_guard<std::mutex>l(gYtMx);YtJob*p=ytFind(id);if(p&&p->gen==gen){p->status="error";p->err=U(m);p->note="";}};
  if(!ytReady()){setErr(tr(L"Video module not found. Reinstall the app.",L"Не найден модуль видео. Переустановите программу."));return;}
  wstring cmd=ytCommon()+(j.list?L" --yes-playlist -i":L" --no-playlist")+L" --newline --no-mtime --continue --windows-filenames --concurrent-fragments 8 --retries 10 --fragment-retries 10"
    L" --progress-template \"download:PRG|%(progress.downloaded_bytes)s|%(progress.total_bytes)s|%(progress.total_bytes_estimate)s|%(progress.speed)s|%(progress.eta)s\"";
  if(gLimit>0)cmd+=L" --limit-rate "+std::to_wstring(gLimit)+L"M";
  if(j.audio)cmd+=L" -f "+qa(W(j.fmt))+L" -x --audio-format m4a";
  else{cmd+=L" -f "+qa(W(j.fmt))+L" --merge-output-format mp4";if(gSubs)cmd+=L" --write-subs --sub-langs \"ru.*,en.*\" --embed-subs";}
  if(j.list)cmd+=L" -P "+qa(j.dir)+L" -o "+qa(W(j.base)+L"/%(playlist_index)s - %(title).120s [%(id)s].%(ext)s")+L" -- "+qa(W(j.url));
  else cmd+=L" -P "+qa(j.dir)+L" -o "+qa(W(j.base)+L".%(ext)s")+L" -- "+qa(W(j.url));
  HANDLE proc=0,job=0,rd=0;
  if(!spawnProc(cmd,proc,job,rd)){setErr(tr(L"Could not start the video module.",L"Не удалось запустить модуль видео."));return;}
  {std::lock_guard<std::mutex>l(gYtMx);YtJob*p=ytFind(id);
    if(!p||p->gen!=gen||p->stopping){if(job)TerminateJobObject(job,1);CloseHandle(rd);CloseHandle(proc);if(job)CloseHandle(job);return;}
    p->proc=proc;p->job=job;}
  string buf,errline;char tmp[4096];DWORD n;long long base=0,last=0;
  while(ReadFile(rd,tmp,sizeof tmp,&n,0)&&n){
    buf.append(tmp,n);size_t e;
    while((e=buf.find('\n'))!=string::npos){
      string ln=buf.substr(0,e);buf.erase(0,e+1);if(!ln.empty()&&ln.back()=='\r')ln.pop_back();
      int pi=0,pn=0;
      if(j.list&&sscanf(ln.c_str(),"[download] Downloading item %d of %d",&pi,&pn)==2){
        std::lock_guard<std::mutex>l(gYtMx);YtJob*p=ytFind(id);if(p&&p->gen==gen){p->idx=pi;p->n=pn;p->total=(long long)pn*1000;if((pi-1)*1000>p->done)p->done=(long long)(pi-1)*1000;}base=0;last=0;
      }else if(j.list&&!ln.compare(0,4,"PRG|")){
        std::vector<string>f;for(size_t s2=0,q;;s2=q+1){q=ln.find('|',s2);if(q==string::npos){f.push_back(ln.substr(s2));break;}f.push_back(ln.substr(s2,q-s2));}
        if(f.size()>=6){long long dl=atoll(f[1].c_str()),tot=atoll(f[2].c_str());if(!tot)tot=atoll(f[3].c_str());double fr=tot>0?(double)dl/tot:0;if(fr>1)fr=1;
          std::lock_guard<std::mutex>l(gYtMx);YtJob*p=ytFind(id);
          if(p&&p->gen==gen){long long nd=(long long)((p->idx>0?p->idx-1:0)*1000+fr*990);if(nd>p->done)p->done=nd;p->speed=(long long)atof(f[4].c_str());p->note="";}}
      }else if(!ln.compare(0,4,"PRG|")){
        std::vector<string>f;for(size_t s=0,q;;s=q+1){q=ln.find('|',s);if(q==string::npos){f.push_back(ln.substr(s));break;}f.push_back(ln.substr(s,q-s));}
        if(f.size()>=6){
          long long dl=atoll(f[1].c_str()),tot=atoll(f[2].c_str());if(!tot)tot=atoll(f[3].c_str());
          double sp=atof(f[4].c_str());if(dl<last)base+=last;last=dl;
          std::lock_guard<std::mutex>l(gYtMx);YtJob*p=ytFind(id);
          if(p&&p->gen==gen){if(base+dl>p->done)p->done=base+dl;p->speed=(long long)sp;p->note="";
            if(p->expected>0)p->total=std::max(p->expected,p->done);else p->total=std::max(base+tot,p->done);}
        }
      }else if(!ln.compare(0,8,"[Merger]")||!ln.compare(0,14,"[ExtractAudio]")||!ln.compare(0,14,"[VideoRemuxer]")||!ln.compare(0,8,"[ffmpeg]")){
        std::lock_guard<std::mutex>l(gYtMx);YtJob*p=ytFind(id);if(p&&p->gen==gen){p->note="merge";p->speed=0;}
      }else if(!ln.compare(0,6,"ERROR:")){errline=ln.substr(6);while(!errline.empty()&&errline[0]==' ')errline.erase(0,1);}
    }
  }
  WaitForSingleObject(proc,10000);DWORD code=1;GetExitCodeProcess(proc,&code);CloseHandle(rd);
  bool done=false;wstring title;
  {std::lock_guard<std::mutex>l(gYtMx);YtJob*p=ytFind(id);
    if(p&&p->gen==gen){p->proc=0;p->job=0;p->speed=0;p->note="";
      if(!p->stopping){
        if(code==0){p->status="complete";if(p->total<p->done)p->total=p->done;p->done=p->total;done=true;title=W(p->title);}
        else{p->status="error";p->err=errline.empty()?"Exit code "+std::to_string(code):errline;if(p->list&&p->idx>0)p->err=U(tr(L"Not all videos downloaded",L"Скачались не все видео"))+": "+p->err;}}}}
  CloseHandle(proc);if(job)CloseHandle(job);
  if(done){PostMessageW(gWnd,WM_APP+5,0,(LPARAM)new wstring(title));scanAsync(U(j.dir)+"/"+j.base+(j.list?"":j.audio?".m4a":".mp4"),U(title));}
  ytSave();
}
static void ytPause(const string&id){
  {std::lock_guard<std::mutex>l(gYtMx);YtJob*p=ytFind(id);if(!p||p->status!="active")return;
    p->stopping=true;p->status="paused";p->speed=0;p->note="";if(p->job)TerminateJobObject(p->job,1);}
  ytSave();
}
static void ytResume(const string&id){
  int g;{std::lock_guard<std::mutex>l(gYtMx);YtJob*p=ytFind(id);if(!p||(p->status!="paused"&&p->status!="error"))return;
    p->gen++;g=p->gen;p->stopping=false;p->status="active";p->err.clear();p->note="start";p->speed=0;}
  std::thread(ytRun,id,g).detach();
}
static void ytRemove(const string&id,bool withFiles){
  wstring dir;string base;
  {std::lock_guard<std::mutex>l(gYtMx);for(size_t k=0;k<gYt.size();k++)if(gYt[k].id==id){
      gYt[k].stopping=true;if(gYt[k].job)TerminateJobObject(gYt[k].job,1);dir=gYt[k].dir;base=gYt[k].base;gYt.erase(gYt.begin()+k);break;}}
  ytSave();
  if(withFiles&&!base.empty()&&!dir.empty()){Sleep(500);
    wstring folder=dir+L"\\"+W(base);DWORD at=GetFileAttributesW(folder.c_str());
    if(at!=INVALID_FILE_ATTRIBUTES&&(at&FILE_ATTRIBUTE_DIRECTORY)){for(int n=0;n<40;n++){wipeMatching(folder,L"*");if(RemoveDirectoryW(folder.c_str()))break;Sleep(250);}}
    for(int n=0;n<40;n++){if(!wipeMatching(dir,W(base)))break;Sleep(250);}}
}
static wstring cleanName(const string&utf8){
  wstring w=W(utf8),o;for(wchar_t c:w){if(c<32||wcschr(L"\\/:*?\"<>|%",c))c=L' ';o+=c;}
  wstring r;bool sp=false;for(wchar_t c:o){if(c==L' '){if(!sp&&!r.empty())r+=c;sp=true;}else{r+=c;sp=false;}}
  if(r.size()>100)r.resize(100);
  if(!r.empty()&&r.back()>=0xD800&&r.back()<0xDC00)r.pop_back();
  while(!r.empty()&&(r.back()==L' '||r.back()==L'.'))r.pop_back();
  if(r.empty())r=L"video";return r;
}
static void ytProbe(string url,int token){
  auto done=[&](std::function<void()>f){{std::lock_guard<std::mutex>l(gYtUiMx);gYtPend=[f,token]{std::lock_guard<std::mutex>l2(gYtUiMx);if(token!=gYtToken)return;f();gYtLoading=false;};}PostMessageW(gWnd,WM_APP+7,0,0);};
  {std::lock_guard<std::mutex>u(gYtUpd);}
  if(!ytReady()){done([]{gYtErr=tr(L"Video module not found. Reinstall the app.",L"Не найден модуль видео. Переустановите программу.");});return;}
  HANDLE proc=0,job=0,rd=0;
  bool pl=isPlaylistUrl(url);
  if(!spawnProc(ytCommon()+(pl?L" --yes-playlist --flat-playlist -J -- ":L" --no-playlist -J -- ")+qa(W(url)),proc,job,rd)){done([]{gYtErr=tr(L"Could not start the video module.",L"Не удалось запустить модуль видео.");});return;}
  string out;readAll(proc,job,rd,70000,out);
  CloseHandle(rd);CloseHandle(proc);if(job)CloseHandle(job);
  string json,errtxt;
  for(size_t a=0;a<out.size();){size_t e=out.find('\n',a);if(e==string::npos)e=out.size();string ln=out.substr(a,e-a);if(!ln.empty()&&ln.back()=='\r')ln.pop_back();
    if(!ln.empty()&&ln[0]=='{')json=ln;else if(!ln.compare(0,6,"ERROR:")){errtxt=ln.substr(6);while(!errtxt.empty()&&errtxt[0]==' ')errtxt.erase(0,1);}a=e+1;}
  if(json.empty()){wstring m=errtxt.empty()?wstring(tr(L"Could not read this video. Check the link and your connection.",L"Не удалось прочитать видео. Проверьте ссылку и интернет.")):W(anyToUtf8(errtxt));
    done([m]{gYtErr=m;});return;}
  const char*p=json.c_str();J j=parse(p);
  if(pl){
    int cnt=(int)j["entries"].a.size();if(cnt<=1){done([]{gYtErr=tr(L"Could not read this playlist.",L"Не удалось прочитать плейлист.");});return;}
    wstring ttl=W(anyToUtf8(j["title"].s)),sub=std::to_wstring(cnt)+tr(L" videos",L" видео");std::vector<YtOpt>os;
    for(int h:{2160,1440,1080,720,480,360}){YtOpt o;o.height=h;o.label=std::to_wstring(h)+L"p"+(h>=2160?L" 4K":h>=1440?L" 2K":L"");o.tag=L"MP4";os.push_back(o);}
    {YtOpt o;o.audio=true;o.label=tr(L"Audio only",L"Только звук");o.tag=L"M4A";os.push_back(o);}
    wstring b=cleanName(anyToUtf8(j["title"].s));
    done([=]{gYtTitle=ttl;gYtSub=sub;gYtOpts=os;gYtBase=U(b);gYtLangs.clear();gYtLang=-1;gYtPl=true;gYtN=cnt;gYtErr.clear();});return;}
  std::vector<YtOpt>opts;std::map<int,long long>vsize;long long asize=0;std::vector<string>langs;
  for(auto&f:j["formats"].a){
    string vc=f["vcodec"].s,ac=f["acodec"].s;
    auto num=[&](const char*k){string s=f[k].s;return s=="null"?0LL:(long long)_atoi64(s.c_str());};
    long long sz=num("filesize");if(!sz)sz=num("filesize_approx");
    bool hasV=!vc.empty()&&vc!="none"&&vc!="null",hasA=!ac.empty()&&ac!="none"&&ac!="null";
    if(hasV){int h=atoi(f["height"].s.c_str());if(h>0&&h<=2160){long long&r=vsize[h];if(sz>r)r=sz;}}
    else if(hasA&&sz>asize)asize=sz;
    if(hasA&&!hasV){string lg=f["language"].s;if(lg!="null"&&!lg.empty()){size_t q=lg.find('-');if(q!=string::npos)lg.resize(q);if(std::find(langs.begin(),langs.end(),lg)==langs.end())langs.push_back(lg);}}
  }
  wstring title=W(anyToUtf8(j["title"].s)),sub;string vid=j["id"].s;
  string ch=anyToUtf8(j["uploader"].s);if(ch=="null")ch="";
  int dur=atoi(j["duration"].s.c_str());
  if(!ch.empty())sub=W(ch);
  if(dur>0){wchar_t t[32];if(dur>=3600)swprintf(t,32,L"%d:%02d:%02d",dur/3600,dur%3600/60,dur%60);else swprintf(t,32,L"%d:%02d",dur/60,dur%60);sub+=(sub.empty()?L"":L" · ");sub+=t;}
  for(auto it=vsize.rbegin();it!=vsize.rend();++it){YtOpt o;o.height=it->first;o.label=std::to_wstring(it->first)+L"p"+(it->first>=2160?L" 4K":it->first>=1440?L" 2K":L"");o.tag=L"MP4";o.size=it->second?it->second+asize:0;opts.push_back(o);}
  if(!opts.empty()||asize>0||!j["formats"].a.empty()){YtOpt o;o.audio=true;o.label=tr(L"Audio only",L"Только звук");o.tag=L"M4A";o.size=asize;opts.push_back(o);}
  if(j["is_live"].s=="true"){done([]{gYtErr=tr(L"Live streams are not supported.",L"Прямые трансляции не поддерживаются.");});return;}
  if(opts.empty()){wstring m=errtxt.empty()?wstring(tr(L"No downloadable formats found.",L"Подходящих форматов не найдено.")):W(anyToUtf8(errtxt));done([m]{gYtErr=m;});return;}
  wstring base=cleanName(anyToUtf8(j["title"].s));if(!vid.empty())base+=L" ["+W(vid)+L"]";
  done([=]{gYtTitle=title;gYtSub=sub;gYtOpts=opts;gYtBase=U(base);gYtLangs=langs;gYtLang=-1;gYtPl=false;gYtN=0;gYtErr.clear();});
}
static void openYt(const string&url){
  if(!gYtUrl.empty())return;
  if(url.find('"')!=string::npos){msg(tr(L"This link contains invalid characters.",L"В ссылке есть недопустимые символы."));return;}
  int tok;{std::lock_guard<std::mutex>l(gYtUiMx);tok=++gYtToken;}
  fadeLayer([&]{std::lock_guard<std::mutex>l(gYtUiMx);gYtUrl=url;gYtLoading=true;gYtOpts.clear();gYtErr.clear();gYtTitle.clear();gYtSub.clear();gYtBase.clear();});
  std::thread(ytProbe,url,tok).detach();
}
static void closeYt(){if(!gYtUrl.empty())fadeLayer([]{std::lock_guard<std::mutex>l(gYtUiMx);gYtUrl.clear();gYtToken++;});}
static void startYt(int idx){
  YtOpt o;string url,base,title,lang;
  {std::lock_guard<std::mutex>l(gYtUiMx);if(gYtLoading||idx<0||idx>=(int)gYtOpts.size())return;o=gYtOpts[idx];url=gYtUrl;base=gYtBase;title=U(gYtTitle);if(gYtLang>=0&&gYtLang<(int)gYtLangs.size())lang=gYtLangs[gYtLang];}
  for(auto&c:title)if(c=='\t'||c=='\n'||c=='\r')c=' ';
  {std::lock_guard<std::mutex>l(gYtMx);for(auto&q:gYt)if(q.base==base&&q.status!="complete"){closeYt();msg(tr(L"This video is already in the list.",L"Это видео уже есть в списке."));return;}}
  {ULARGE_INTEGER av={};if(o.size>0&&GetDiskFreeSpaceExW(gDir.c_str(),&av,0,0)&&(unsigned long long)o.size+(100ull<<20)>av.QuadPart){closeYt();msg(tr(L"Not enough disk space for this video.",L"Не хватает места на диске для этого видео."));return;}}
  YtJob j;j.list=gYtPl;j.n=gYtN;j.id="yt"+std::to_string(++gYtSeq);j.url=url;j.title=title;j.base=base;j.audio=o.audio;j.dir=gDir;j.expected=o.size;j.total=o.size;j.status="active";j.note="start";
  string A=lang.empty()?"":"ba[language^="+lang+"]";
  if(o.audio)j.fmt=(lang.empty()?"":A+"/")+"ba[ext=m4a]/ba/b";
  else{string H=std::to_string(o.height);string V="bv*[height<="+H+"]";
    j.fmt=(lang.empty()?"":V+"+"+A+"/")+V+"[ext=mp4]+ba[ext=m4a]/"+V+"+ba/b[height<="+H+"]";}
  string id=j.id;{std::lock_guard<std::mutex>l(gYtMx);gYt.push_back(j);}
  ytSave();SetWindowTextW(gEdit,L"");closeYt();
  std::thread(ytRun,id,0).detach();
}
static int gDragIdx=-1;static POINT gDragP={0,0};static bool gSwallow=false;
static void dragRows(int idx0,int startY){
  RECT c;GetClientRect(gWnd,&c);int top=P(144),h=P(100),foot=P(58),w=c.right,listBot=c.bottom-foot;
  std::vector<Item>v;{std::lock_guard<std::mutex>l(gMx);v=gItems;}
  int n=(int)v.size();if(n<2||n>60||idx0<0||idx0>=n)return;
  HDC d=GetDC(gWnd),base=CreateCompatibleDC(d),tall=CreateCompatibleDC(d),f=CreateCompatibleDC(d);
  HBITMAP b1=CreateCompatibleBitmap(d,w,c.bottom),b2=CreateCompatibleBitmap(d,w,top+n*h+foot),b3=CreateCompatibleBitmap(d,w,c.bottom);
  auto o1=SelectObject(base,b1),o2=SelectObject(tall,b2),o3=SelectObject(f,b3);SetBkMode(f,TRANSPARENT);
  int scroll=gScroll;gMouse={-1,-1};paint(base,c);gScroll=scroll;
  RECT tc=c;tc.bottom=top+n*h+foot;gScroll=0;paint(tall,tc);paint(tall,tc);gScroll=scroll;
  HBRUSH bg=CreateSolidBrush(gDark?RGB(17,17,19):RGB(255,255,255));
  int offY=startY-(top-scroll+idx0*h);if(offY<0)offY=0;if(offY>h)offY=h;
  std::vector<double>cur(n);for(int i=0;i<n;i++)cur[i]=i;
  LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);double last=0;int tgt=idx0;double dragY=startY-offY;
  auto frame=[&](double dy){
    BitBlt(f,0,0,w,c.bottom,base,0,0,SRCCOPY);
    RECT lr={0,top,w,listBot};FillRect(f,&lr,bg);
    int sv=SaveDC(f);IntersectClipRect(f,0,top,w,listBot);
    for(int i=0;i<n;i++)if(i!=idx0)BitBlt(f,0,(int)(top-scroll+cur[i]*h+0.5),w,h,tall,0,top+i*h,SRCCOPY);
    fill(f,{P(10),(int)dy+P(6),w-P(10),(int)dy+h-P(2)},14,C(0,0,0,(gDark?90:34)),C(0,0,0,(gDark?90:34)));
    BitBlt(f,0,(int)dy,w,h,tall,0,top+idx0*h,SRCCOPY);
    RestoreDC(f,sv);
    BitBlt(f,0,listBot,w,foot,base,0,listBot,SRCCOPY);
    BitBlt(d,0,top,w,listBot-top,f,0,top,SRCCOPY);
  };
  for(;;){
    QueryPerformanceCounter(&t1);double now=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart,dt=now-last;last=now;if(dt>0.05)dt=0.05;
    if(!(GetAsyncKeyState(VK_LBUTTON)&0x8000))break;
    POINT pt;GetCursorPos(&pt);ScreenToClient(gWnd,&pt);
    dragY=pt.y-offY;if(dragY<top-scroll-h/2.0)dragY=top-scroll-h/2.0;if(dragY>listBot-h/2.0)dragY=listBot-h/2.0;
    tgt=(int)floor((dragY+scroll-top+h/2.0)/h);if(tgt<0)tgt=0;if(tgt>=n)tgt=n-1;
    double k=1-exp(-dt*24);int p=0;
    for(int i=0;i<n;i++){if(i==idx0)continue;if(p==tgt)p++;cur[i]+=(p-cur[i])*k;p++;}
    frame(dragY);if(DwmFlush()!=S_OK)Sleep(8);
  }
  {double from=dragY,to=top-scroll+tgt*h;QueryPerformanceCounter(&t0);
   for(double t=0;t<1;){QueryPerformanceCounter(&t1);t=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart/0.12;if(t>1)t=1;double e=1-(1-t)*(1-t)*(1-t);
     int p=0;for(int i=0;i<n;i++){if(i==idx0)continue;if(p==tgt)p++;cur[i]+=(p-cur[i])*0.5;p++;}
     frame(from+(to-from)*e);if(DwmFlush()!=S_OK)Sleep(8);}}
  std::vector<string>ids;for(int i=0;i<n;i++)if(i!=idx0)ids.push_back(v[i].gid);
  ids.insert(ids.begin()+std::min(tgt,(int)ids.size()),v[idx0].gid);
  {std::lock_guard<std::mutex>l(gMx);gOrder=ids;applyOrder(gItems);}
  {string t;for(auto&i:ids)t+=i+"\n";writeFile(gData+L"\\order.txt",t);}
  DeleteObject(bg);SelectObject(base,o1);SelectObject(tall,o2);SelectObject(f,o3);DeleteObject(b1);DeleteObject(b2);DeleteObject(b3);DeleteDC(base);DeleteDC(tall);DeleteDC(f);ReleaseDC(gWnd,d);
  gMouse={-1,-1};InvalidateRect(gWnd,0,FALSE);
}
static void convertMedia(const string&path,bool audio){
  std::thread([path,audio]{
    if(!ytReady()){fail(tr(L"Converter is not ready yet. Check your internet connection.",L"Конвертер ещё не готов. Проверьте интернет."));return;}
    wstring in=W(path);for(auto&c:in)if(c==L'/')c=L'\\';size_t dot=in.find_last_of(L'.');wstring base=dot==wstring::npos?in:in.substr(0,dot);
    wstring out=base+(audio?L" (mp3).mp3":L" (small).mp4");
    PostMessageW(gWnd,WM_APP+10,0,(LPARAM)new wstring(audio?tr(L"Converting to MP3…",L"Конвертирую в MP3…"):tr(L"Compressing video…",L"Сжимаю видео…")));
    wstring cmd=L"\""+gData+L"\\ffmpeg\\ffmpeg.exe\" -y -hide_banner -loglevel error -i "+qa(in)+L" "+(audio?L"-vn -c:a libmp3lame -q:a 2":L"-c:v h264_mf -b:v 2500k -c:a aac -b:a 128k")+L" "+qa(out);
    HANDLE pr=0,jb=0,rd=0;if(!spawnProc(cmd,pr,jb,rd)){fail(tr(L"Could not start the converter.",L"Не удалось запустить конвертер."));return;}
    string o;readAll(pr,jb,rd,3600000,o);DWORD code=1;GetExitCodeProcess(pr,&code);CloseHandle(rd);CloseHandle(pr);if(jb)CloseHandle(jb);
    if(code==0&&GetFileAttributesW(out.c_str())!=INVALID_FILE_ATTRIBUTES)PostMessageW(gWnd,WM_APP+10,0,(LPARAM)new wstring(tr(L"Done: ",L"Готово: ")+out.substr(out.find_last_of(L'\\')+1)));
    else{DeleteFileW(out.c_str());fail(tr(L"Could not convert this file.",L"Не удалось конвертировать файл."));}
  }).detach();
}
static bool gMenuLoop=false;
static void runMenuOpen(){
  if(gMenuLoop)return;gMenuLoop=true;LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  while(gMenuOn&&gMenuK<1){
    InvalidateRect(gWnd,0,FALSE);UpdateWindow(gWnd);if(DwmFlush()!=S_OK)Sleep(6);
    QueryPerformanceCounter(&t1);double dt=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart;t0=t1;if(dt>0.05)dt=0.05;gMenuK+=dt/0.15;if(gMenuK>1)gMenuK=1;
    MSG m;while(PeekMessageW(&m,0,0,0,PM_REMOVE)){if(m.message==WM_QUIT){PostQuitMessage((int)m.wParam);gMenuLoop=false;return;}TranslateMessage(&m);DispatchMessageW(&m);}
  }
  InvalidateRect(gWnd,0,FALSE);UpdateWindow(gWnd);gMenuLoop=false;
}
static void openMenu(const string&gid,POINT pt,int rowY){
  Item it;bool found=false,otherActive=false,waitingBefore=false;
  {std::lock_guard<std::mutex>lm(gMx);bool seen=false;for(auto&o:gItems){if(o.gid==gid){it=o;found=true;seen=true;}else{if(o.status=="active")otherActive=true;if(o.status=="waiting"&&!seen)waitingBefore=true;}}}
  if(!found)return;bool done=it.status=="complete",err=it.status=="error",held=isHeld(it.gid);gMenuItems.clear();
  gMenuItems.push_back({tr(L"Show in folder",L"Открыть папку"),14,false});
  if(isVideoPath(it.path)&&!err&&(done||it.status=="active"||it.status=="paused"))gMenuItems.push_back({tr(L"Watch",L"Смотреть"),42,false});
  if(done&&isArchive(it.path))gMenuItems.push_back({tr(L"Extract",L"Распаковать"),39,false});
  if(done&&isVideoPath(it.path)){gMenuItems.push_back({tr(L"Convert to MP3",L"Конвертировать в MP3"),64,false});gMenuItems.push_back({tr(L"Compress video",L"Сжать видео"),65,false});}
  if(it.status=="active"&&otherActive&&!held&&!isYt(it.gid)&&!isTor(it.gid))gMenuItems.push_back({tr(L"Move to queue",L"В очередь"),20,false});
  else if(it.status=="waiting"&&waitingBefore&&!isTor(it.gid))gMenuItems.push_back({tr(L"Start earlier",L"Начать раньше"),21,false});
  if(isTor(it.gid))gMenuItems.push_back({tr(L"Copy magnet link",L"Копировать magnet"),61,false});
  gMenuItems.push_back({gPinned.count(it.gid)?tr(L"Unpin",L"Открепить"):tr(L"Pin to top",L"Закрепить сверху"),62,false});
  gMenuGid=gid;gMenuPt=pt;gMenuRowY=rowY;gMenuOn=true;gMenuK=gMenuK<0?0:gMenuK;runMenuOpen();
}
static void click(POINT p){
  if(gOffK>0.5)return;
  if(gMenuOn){gMenuOn=false;SetTimer(gWnd,14,15,0);}
  for(auto b:std::vector<Btn>(gBtns))if((!gModal||gPlayerOn||b.cmd==95||b.cmd==96)&&PtInRect(&b.r,p)){
        switch(b.cmd){
      case 1:addUrl();break;case 2:pickTorrent();break;
      case 3:{if(isYt(b.gid)){ytPause(b.gid);break;}if(isTor(b.gid)){string id=b.gid;{std::lock_guard<std::mutex>lp(gTorPendMx);gTorPend[id]={"paused",GetTickCount64()+4000};}{std::lock_guard<std::mutex>lm(gMx);for(auto&it:gItems)if(it.gid==id){it.status="paused";it.speed=0;}}InvalidateRect(gWnd,0,FALSE);run([id]{string r=torCmd("pause\t"+id);if(r.compare(0,2,"OK")){std::lock_guard<std::mutex>lp(gTorPendMx);gTorPend.erase(id);fail(tr(L"Could not pause: ",L"Не удалось поставить на паузу: ")+W(r));}});break;}setStatus(b.gid,"paused");string id=b.gid;
        run([id]{J r;if(rpc("forcePause",Q(id),r)){if(GetFileAttributesW((torDir()+W(id)+L".torrent").c_str())!=INVALID_FILE_ATTRIBUTES)writeFile(torDir()+W(id)+L".paused","1");rpc("saveSession","",r);}});break;}
      case 4:{if(isYt(b.gid)){ytResume(b.gid);break;}if(isTor(b.gid)){string id=b.gid;{std::lock_guard<std::mutex>lp(gTorPendMx);gTorPend[id]={"active",GetTickCount64()+4000};}{std::lock_guard<std::mutex>lm(gMx);for(auto&it:gItems)if(it.gid==id)it.status="active";}InvalidateRect(gWnd,0,FALSE);run([id]{string r=torCmd("resume\t"+id);if(r.compare(0,2,"OK")){std::lock_guard<std::mutex>lp(gTorPendMx);gTorPend.erase(id);fail(tr(L"Could not resume: ",L"Не удалось продолжить: ")+W(r));}});break;}unhold(b.gid);setStatus(b.gid,"waiting");string id=b.gid;
        run([id]{J r;DeleteFileW((torDir()+W(id)+L".paused").c_str());if(rpc("unpause",Q(id),r))rpc("saveSession","",r);});break;}
      case 5:gAskTop=b.r.top-P(10);fadeAsk(b.gid,true);break;
      case 17:case 18:deleteDownload(b.gid,b.cmd==18);break;
      case 19:closeAsk();break;
      case 24:if(!isYt(b.gid))openInfo(b.gid);break;
      case 27:closeYt();break;
      case 28:startYt(atoi(b.gid.c_str()));break;
      case 25:closeInfo();break;
      case 20:{string id=b.gid;setStatus(id,"paused");
        {std::lock_guard<std::recursive_mutex>g(gHeldMx);if(!isHeld(id)){gHeld.push_back(id);saveHeld();}}
        run([id]{J r;if(rpc("forcePause",Q(id),r)){if(GetFileAttributesW((torDir()+W(id)+L".torrent").c_str())!=INVALID_FILE_ATTRIBUTES)writeFile(torDir()+W(id)+L".paused","1");rpc("saveSession","",r);}});break;}
      case 21:{string id=b.gid;
        run([id]{J list,r;if(!rpc("tellWaiting","0,1000,[\"gid\",\"status\"]",list))return;
          int prev=-1;for(int k=0;k<(int)list.a.size();k++){if(list.a[k]["gid"].s==id){if(prev>=0)rpc("changePosition",Q(id)+","+std::to_string(prev)+",\"POS_SET\"",r);break;}
            if(list.a[k]["status"].s=="waiting")prev=k;}
          rpc("saveSession","",r);});break;}
      case 22:changeZoom(-5);break;case 23:changeZoom(5);break;
      case 11:gRu=!gRu;saveLang();InvalidateRect(gEdit,0,TRUE);break;
      case 95:fadeLayer([]{gModal=0;});break;case 96:updInstall();InvalidateRect(gWnd,0,FALSE);break;
      case 97:if(gChk==3){panel(false);fadeLayer([]{gModal=2;});}else if(gChk!=1)updManual();break;
      case 6:panel(true);SetTimer(gWnd,18,15,0);break;case 8:panel(false);break;
      case 7:ShellExecuteW(gWnd,L"open",gDir.c_str(),0,0,SW_SHOWNORMAL);break;
      case 9:gAutoTheme=false;savePrefs();toggleTheme();break;
      case 36:case 37:case 35:{int cur=gAutoTheme?1:gDark?2:0,to=b.cmd==36?0:b.cmd==35?1:2;if(cur==to)break;
        bool wantDark=b.cmd==37||(b.cmd==35&&sysDark());gAutoTheme=b.cmd==35;savePrefs();
        if(wantDark!=gDark){gSegA=cur;gSegB=to;toggleTheme();}else segSlide(cur,to);break;}
      case 33:{wstring t=gClip;gClipDone=t;gClipOn=false;SetTimer(gWnd,8,15,0);
        if(isYoutubeUrl(t)){if(t.compare(0,4,L"http"))t=L"https://"+t;openYt(U(t));}else addLink(t);break;}
      case 34:gClipDone=gClip;gClipOn=false;SetTimer(gWnd,8,15,0);break;
      case 12:toastHide();break;
      case 14:showInFolder(b.gid);break;
      case 15:beginLimit();break;
      case 16:toggleNotify();break;
      case 29:{gAuto=!gAuto;bool on=gAuto;HKEY k;if(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",0,0,0,KEY_WRITE,0,&k,0)==0){
        if(gAuto){wchar_t me[MAX_PATH];GetModuleFileNameW(0,me,MAX_PATH);wstring v=wstring(L"\"")+me+L"\" --tray";RegSetValueExW(k,L"VTorrent",0,REG_SZ,(BYTE*)v.c_str(),(DWORD)((v.size()+1)*2));}
        else RegDeleteValueW(k,L"VTorrent");RegCloseKey(k);}slide(on,setMid(4,22));break;}
      case 32:{int k=atoi(b.gid.c_str());string id=gInfoId;bool on=false;
        {std::lock_guard<std::mutex>l(gInfoMx);auto&fa=gInfo.o["files"].a;if(k>=0&&k<(int)fa.size()){string&pr=fa[k].o["priority"].s;on=pr=="0";pr=on?"4":"0";}else break;}
        gChkT[k]=GetTickCount64();SetTimer(gWnd,7,15,0);InvalidateRect(gWnd,0,FALSE);run([id,k,on]{torCmd("prios\t"+id+"\t"+(on?"4":"0")+"\t"+std::to_string(k));});break;}
      case 52:closePlayer();break;case 54:playerToggle();break;case 53:case 55:break;case 56:playerSeek(gPosMs-5000);break;case 57:playerSeek(gPosMs+5000);break;case 58:gSubOn=!gSubOn;break;case 59:playerRate();break;case 60:pipToggle();break;
      case 64:case 65:{string path;{std::lock_guard<std::mutex>l(gMx);for(auto&i:gItems)if(i.gid==b.gid)path=i.path;}if(path.empty())break;if(GetFileAttributesW(W(path).c_str())==INVALID_FILE_ATTRIBUTES&&GetFileAttributesW(([&]{wstring w=W(path);for(auto&c:w)if(c==L'/')c=L'\\';return w;})().c_str())==INVALID_FILE_ATTRIBUTES){msg(tr(L"The file is not on disk yet.",L"Файла ещё нет на диске."));break;}convertMedia(path,b.cmd==64);break;}
      case 63:{POINT q={b.r.right-P(220),b.r.bottom+P(4)};openMenu(b.gid,q,0);break;}
      case 70:if(gPage!=0)slidePage(0,[]{gPage=0;gDetOn=false;gHomeCat=-1;gDiscScroll=0;gDiscTarget=0;});else if(gDetOn||gHomeCat>=0)fadeLayer([]{gDetOn=false;gHomeCat=-1;gDiscScroll=0;gDiscTarget=0;});break;
      case 81:fadeLayer([]{gHomeCat=-1;gDiscScroll=0;gDiscTarget=0;});break;
      case 71:if(gPage!=1)slidePage(1,[]{gPage=1;gDetOn=false;});break;
      case 72:SetFocus(gSearch);break;
      case 73:case 74:case 75:{int k=b.cmd-73;fadeLayer([k]{gHomeCat=k;gDiscScroll=0;gDiscTarget=0;});break;}
      case 77:{if(gDetOn)openCard(gDet);else if(gPage==0){std::lock_guard<std::mutex>l(gDiscMx);for(int q=0;q<3;q++)if(gHomeState[q]==3)gHomeState[q]=0;}InvalidateRect(gWnd,0,FALSE);break;}
      case 78:{Card c;{std::lock_guard<std::mutex>l(gDiscMx);c.title=gQuery;c.kind=0;c.sub=tr(L"Search",L"Поиск");}fadeLayer([c]{openCard(c);});break;}
      case 82:{gEpPage=-1;int v=atoi(b.gid.c_str());gSeason=v;gEp=0;Card c;{std::lock_guard<std::mutex>l(gDiscMx);c=gDet;}loadTors(c.title,c.kind,epSuffix());break;}
      case 83:{int v=atoi(b.gid.c_str());gEp=v;Card c;{std::lock_guard<std::mutex>l(gDiscMx);c=gDet;}loadTors(c.title,c.kind,epSuffix());fadeLayer([]{gPickOn=false;});break;}
      case 86:fadeLayer([]{gPickOn=true;});break;
      case 87:if(gPickOn)fadeLayer([]{gPickOn=false;});break;
      case 79:fadeLayer([]{gPickOn=false;gDetOn=false;gDiscScroll=0;gDiscTarget=0;});break;
      case 80:{TorRes t;bool ok=false;{std::lock_guard<std::mutex>l(gDiscMx);size_t k=(size_t)atoi(b.gid.c_str());if(k<gTors.size()){t=gTors[k];ok=true;}}if(ok){addTorrentMagnet(t);msg(tr(L"Added to Downloads",L"Добавлено в загрузки"));gToastOk=true;}break;}
      case 91:{size_t k=(size_t)atoi(b.gid.c_str());if(k<gWatch.size()){wstring p=gWatch[k].path;PostMessageW(gWnd,WM_APP+13,0,(LPARAM)new wstring(p));}break;}
      case 89:{Card c;{std::lock_guard<std::mutex>l(gDiscMx);c=gDet;}bool had=isFollowed(c.title);fadeLayer([c]{followToggle(c.title);});msg(had?tr(L"Stopped following",L"Слежение выключено"):tr(L"New episodes will download automatically",L"Новые серии будут скачиваться сами"));gToastOk=!had;break;}
      case 88:{Card c;{std::lock_guard<std::mutex>l(gDiscMx);c=gDet;}trailerStart(c.title,c.kind);break;}
      case 102:gAllTors=!gAllTors;gDiscScroll=0;gDiscTarget=0;InvalidateRect(gWnd,0,FALSE);break;
      case 101:{if(gBest<0){fadeLayer([]{gPickOn=true;});break;}TorRes t;bool ok=false;{std::lock_guard<std::mutex>l(gDiscMx);if(gBest<(int)gTors.size()){t=gTors[gBest];ok=true;}}if(ok){addTorrentMagnet(t);msg(tr(L"Added to Downloads",L"Добавлено в загрузки"));gToastOk=true;}break;}
      case 100:gEpPage=atoi(b.gid.c_str());InvalidateRect(gWnd,0,FALSE);break;
      case 90:{Card c;bool ok=false;{std::lock_guard<std::mutex>l(gDiscMx);size_t k=(size_t)atoi(b.gid.c_str()+1);std::vector<Card>shown=shownRes();const auto&vec=b.gid[0]=='r'?shown:b.gid[0]=='s'?gSimilar:b.gid[0]=='f'?gFran:gHome[std::min(2,std::max(0,b.gid[0]-'a'))];if(k<vec.size()){c=vec[k];ok=true;}}if(ok)fadeLayer([c]{openCard(c);});break;}
      case 61:{string id=b.gid,nm;{std::lock_guard<std::mutex>l(gMx);for(auto&i:gItems)if(i.gid==id)nm=i.name;}
        string enc;for(unsigned char ch:nm){if(isalnum(ch)||ch=='-'||ch=='_'||ch=='.')enc+=(char)ch;else{char t[8];snprintf(t,8,"%%%02X",ch);enc+=t;}}
        wstring mg=L"magnet:?xt=urn:btih:"+W(id)+L"&dn="+W(enc);
        if(copyText(mg)){gClipDone=mg;msg(tr(L"Magnet link copied",L"Magnet-ссылка скопирована"));gToastOk=true;}break;}
      case 62:{string id=b.gid;fadeLayer([id]{std::string t;{std::lock_guard<std::mutex>l(gMx);if(gPinned.count(id))gPinned.erase(id);else gPinned.insert(id);applyOrder(gItems);for(auto&x:gPinned)t+=x+"\n";}writeFile(gData+L"\\pinned.txt",t);});break;}
      case 43:{if(gOpen.count(b.gid))gOpen.erase(b.gid);else gOpen.insert(b.gid);break;}
      case 44:{string id=gInfoId,key=b.gid+"/";bool on=false;std::vector<int>ks;
        {std::lock_guard<std::mutex>l(gInfoMx);auto&fa=gInfo.o["files"].a;std::vector<string>rel=relPaths(fa,gInfo["dir"].s);
         for(size_t k=0;k<fa.size();k++){if(!rel[k].compare(0,key.size(),key)){ks.push_back((int)k);if(fa[k]["priority"].s=="0")on=true;}}
         for(int k:ks)fa[k].o["priority"].s=on?"4":"0";}
        ULONGLONG n=GetTickCount64();for(int k:ks)gChkT[k]=n;for(auto&q:gOpen)(void)q;gChkT[1000000+(ks.empty()?0:ks[0])]=n;SetTimer(gWnd,7,15,0);
        run([id,ks,on]{string l;for(int k:ks)l+=(l.empty()?"":",")+std::to_string(k);if(!l.empty())torCmd("prios\t"+id+"\t"+(on?"4":"0")+"\t"+l);});break;}
      case 38:{string id=gInfoId;msg(tr(L"Checking files…",L"Проверка файлов…"));run([id]{torCmd("recheck\t"+id);});break;}
      case 39:{string path;{std::lock_guard<std::mutex>l(gMx);for(auto&i:gItems)if(i.gid==b.gid)path=i.path;}
        if(path.empty())break;msg(tr(L"Extracting…",L"Распаковка…"));gToastOk=true;
        run([path]{wstring a=W(path);for(auto&c:a)if(c==L'/')c=L'\\';size_t dot=a.find_last_of(L'.');wstring dest=a.substr(0,dot);
          CreateDirectoryW(dest.c_str(),0);wchar_t sys[MAX_PATH];GetSystemDirectoryW(sys,MAX_PATH);
          HANDLE pr=0,jb=0,rd=0;wstring cmd=wstring(L"\"")+sys+L"\\tar.exe\" -xf "+qa(a)+L" -C "+qa(dest);
          if(!spawnProc(cmd,pr,jb,rd)){fail(tr(L"Could not start extraction.",L"Не удалось начать распаковку."));return;}
          string o;readAll(pr,jb,rd,1800000,o);DWORD code=1;GetExitCodeProcess(pr,&code);CloseHandle(rd);CloseHandle(pr);if(jb)CloseHandle(jb);
          if(code==0)PostMessageW(gWnd,WM_APP+10,0,(LPARAM)new wstring(tr(L"Extracted to: ",L"Распаковано в: ")+dest));
          else fail(tr(L"Could not extract this archive. Try 7-Zip.",L"Не удалось распаковать архив. Попробуйте 7-Zip."));});break;}
      case 40:{string id=gInfoId;string nm=U(gInfoName);string enc;for(unsigned char ch:nm){if(isalnum(ch)||ch=='-'||ch=='_'||ch=='.')enc+=(char)ch;else{char t[8];snprintf(t,8,"%%%02X",ch);enc+=t;}}
        wstring m=L"magnet:?xt=urn:btih:"+W(id)+L"&dn="+W(enc);
        if(copyText(m)){gClipDone=m;msg(tr(L"Magnet link copied",L"Magnet-ссылка скопирована"));gToastOk=true;}break;}
      case 41:{int k=atoi(b.gid.c_str());string id=gInfoId,path;
        {std::lock_guard<std::mutex>l(gInfoMx);auto&fa=gInfo.o["files"].a;if(k>=0&&k<(int)fa.size())path=fa[k]["path"].s;}
        if(path.empty())break;watchLive(id,k,path);break;}
      case 42:{string path;int fk=0;bool part=false;{std::lock_guard<std::mutex>l(gMx);for(auto&i:gItems)if(i.gid==b.gid){path=i.path;part=i.status!="complete";for(size_t q=0;q<i.files.size();q++)if(i.files[q]==i.path)fk=(int)q;}}
        if(path.empty())break;gWatchGen++;if(part&&isTor(b.gid)){watchLive(b.gid,fk,path);break;}gPlayLive=part;wstring w=W(path);for(auto&c:w)if(c==L'/')c=L'\\';
        if(GetFileAttributesW(w.c_str())==INVALID_FILE_ATTRIBUTES){msg(tr(L"The file is not on disk yet.",L"Файла ещё нет на диске."));break;}
        {wstring nm=w;size_t q=nm.find_last_of(L'\\');if(q!=wstring::npos)nm=nm.substr(q+1);openPlayer(w,nm);}break;}
      case 31:{std::lock_guard<std::mutex>l(gYtUiMx);gYtLang++;if(gYtLang>=(int)gYtLangs.size())gYtLang=-1;}InvalidateRect(gWnd,0,FALSE);break;
      case 30:gSubs=!gSubs;savePrefs();slide(gSubs,setMid(5,22));break;
      case 99:undoDelete();break;
      case 103:gBestOn=!gBestOn;savePrefs();slide(gBestOn,setMid(7,22));break;
      case 98:gActors=!gActors;savePrefs();slide(gActors,setMid(6,22));break;
      case 10:pickDir();saveDir();break;
    }
    return;
  }
}
struct LinkDrop:IDropTarget{
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void**p)override{if(id==IID_IUnknown||id==IID_IDropTarget){*p=this;return S_OK;}*p=0;return E_NOINTERFACE;}
  ULONG STDMETHODCALLTYPE AddRef()override{return 1;} ULONG STDMETHODCALLTYPE Release()override{return 1;}
  static void effect(DWORD*e){*e=(*e&DROPEFFECT_COPY)?DROPEFFECT_COPY:(*e&DROPEFFECT_LINK);}
  HRESULT STDMETHODCALLTYPE DragEnter(IDataObject*,DWORD,POINTL,DWORD*e)override{effect(e);return S_OK;}
  HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL,DWORD*e)override{effect(e);return S_OK;}
  HRESULT STDMETHODCALLTYPE DragLeave()override{return S_OK;}
  HRESULT STDMETHODCALLTYPE Drop(IDataObject*o,DWORD,POINTL,DWORD*e)override{
    effect(e);STGMEDIUM m;FORMATETC f={CF_HDROP,0,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
    if(o->GetData(&f,&m)==S_OK){HDROP h=(HDROP)m.hGlobal;UINT n=DragQueryFileW(h,0xFFFFFFFF,0,0);
      for(UINT i=0;i<n;i++){wchar_t p[MAX_PATH];if(DragQueryFileW(h,i,p,MAX_PATH)){wstring s=p;if(s.size()>8&&!_wcsicmp(s.c_str()+s.size()-8,L".torrent"))addTorrent(p);}}
      ReleaseStgMedium(&m);return S_OK;}
    f.cfFormat=CF_UNICODETEXT;
    if(o->GetData(&f,&m)==S_OK){if(const wchar_t*t=(const wchar_t*)GlobalLock(m.hGlobal)){wstring s=t;GlobalUnlock(m.hGlobal);
        if(gPanel)panel(false);SetWindowTextW(gEdit,s.substr(0,s.find_first_of(L"\r\n")).c_str());SetFocus(gEdit);}
      ReleaseStgMedium(&m);}
    return S_OK;}
};
static LinkDrop gDrop;
static bool onField(LPARAM l){RECT c;GetClientRect(gWnd,&c);RECT f={P(28),P(74),c.right-P(294),P(120)};POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};return gPage==1&&!gPanel&&gAnim==0&&PtInRect(&f,p);}
static void makeFonts(){
  auto font=[](int sz,int wt){return CreateFontW(-P(sz),0,0,0,wt,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");};
  HFONT a=fTitle,b=fText,c=fSmall,e0=fSec;fSec=font(22,700);fTitle=font(26,700);fText=font(15,500);fSmall=font(13,400);if(fNav)DeleteObject(fNav);fNav=font(18,600);
  if(gEdit)SendMessageW(gEdit,WM_SETFONT,(WPARAM)fText,TRUE);if(gSearch)SendMessageW(gSearch,WM_SETFONT,(WPARAM)fSmall,TRUE);
  if(a){DeleteObject(a);DeleteObject(b);DeleteObject(c);}if(e0)DeleteObject(e0);
}
static float targetScale(){
  RECT c;GetClientRect(gWnd,&c);float z=gDpi*(IsZoomed(gWnd)?1.375f:1.13f)*gZoom/100.f;
  float fitH=c.bottom/475.f,fitW=c.right/840.f;if(z>fitH)z=fitH;if(z>fitW)z=fitW;return z;
}
static void placeEdit(){RECT c;GetClientRect(gWnd,&c);MoveWindow(gEdit,P(44),P(86),c.right-P(354),P(23),TRUE);if(gSearch){RECT sr=navSearchRect(c);MoveWindow(gSearch,sr.left+P(38),sr.top+P(11),sr.right-sr.left-P(52),P(18),TRUE);}}
static const UINT WM_TRAY=WM_APP+1,WM_SHOWME=WM_APP+2;
static UINT gTaskbar;
static HICON appIcon(int size){return (HICON)LoadImageW(GetModuleHandleW(0),MAKEINTRESOURCEW(1),IMAGE_ICON,size,size,LR_SHARED);}
static void tray(DWORD op){NOTIFYICONDATAW n={sizeof n};n.hWnd=gWnd;n.uID=1;n.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;n.uCallbackMessage=WM_TRAY;n.hIcon=appIcon(GetSystemMetrics(SM_CXSMICON));lstrcpyW(n.szTip,L"VTorrent");Shell_NotifyIconW(op,&n);}

static void trayTipUpdate(){
  wstring name,line2;long long speed=0,done=0,total=0;int act=0;
  {std::lock_guard<std::mutex>l(gMx);for(auto&i:gItems)if(i.status=="active"){act++;speed+=i.speed;if(act==1){name=::W(i.name);done=i.done;total=i.total;}}}
  wstring tip;
  if(act){if(name.size()>40)name=name.substr(0,39)+L"…";
    tip=name+L"\n"+human(done)+(total?L" / "+human(total):L"");
    if(speed>0&&total>done)tip+=L"\n"+etaText((total-done)/speed);}
  else tip=L"VTorrent";
  if(tip.size()>120)tip.resize(120);
  NOTIFYICONDATAW n={sizeof n};n.hWnd=gWnd;n.uID=1;n.uFlags=NIF_TIP;lstrcpyW(n.szTip,tip.c_str());Shell_NotifyIconW(NIM_MODIFY,&n);
}
static void notify(const wstring&name){
  if(!gNotify)return;
  if(IsWindowVisible(gWnd))tray(NIM_ADD);
  NOTIFYICONDATAW n={sizeof n};n.hWnd=gWnd;n.uID=1;n.uFlags=NIF_INFO;n.dwInfoFlags=NIIF_INFO;
  lstrcpynW(n.szInfoTitle,tr(L"Download complete",L"Загрузка завершена"),64);lstrcpynW(n.szInfo,name.empty()?L"VTorrent":name.c_str(),256);
  Shell_NotifyIconW(NIM_MODIFY,&n);
  if(IsWindowVisible(gWnd))SetTimer(gWnd,3,8000,0);
}
static void restore(){tray(NIM_DELETE);ShowWindow(gWnd,SW_SHOW);if(IsIconic(gWnd))ShowWindow(gWnd,SW_RESTORE);SetForegroundWindow(gWnd);}
static void changeZoom(int step){
  int next=gZoom+step;if(next<80||next>110)return;
  float from=S;gZoom=next;savePrefs();
  if(!IsZoomed(gWnd)){RECT c;GetClientRect(gWnd,&c);float z0=gDpi*1.13f*gZoom/100.f;int nw=(int)(840*z0+0.5f),nh=(int)(475*z0+0.5f);
    int dw=nw>c.right?nw-c.right:0,dh=nh>c.bottom?nh-c.bottom:0;
    if(dw||dh){RECT w;GetWindowRect(gWnd,&w);SetWindowPos(gWnd,0,w.left,w.top,w.right-w.left+dw,w.bottom-w.top+dh,SWP_NOZORDER|SWP_NOMOVE);S=from;}}
  float to=targetScale();
  if(to==from){InvalidateRect(gWnd,0,FALSE);return;}
  LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  for(double t=0;t<1;){
    QueryPerformanceCounter(&t1);t=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart/0.2;if(t>1)t=1;
    double e=t*t*(3-2*t);S=(float)(from+(to-from)*e);makeFonts();placeEdit();
    gMouse={-1,-1};RedrawWindow(gWnd,0,0,RDW_INVALIDATE|RDW_UPDATENOW);
    if(DwmFlush()!=S_OK)Sleep(8);
  }
}
static bool gScrolling=false;
struct ScrollCache{HDC base=0,tall=0,frame=0;HBITMAP b1=0,b2=0,b3=0;HGDIOBJ o1=0,o2=0,o3=0;RECT c={},area={};int s0=0,extra=0;bool info=false,det=false;int page=0,cat=0;string id;
  void drop(){if(!base)return;SelectObject(base,o1);SelectObject(tall,o2);SelectObject(frame,o3);DeleteObject(b1);DeleteObject(b2);DeleteObject(b3);DeleteDC(base);DeleteDC(tall);DeleteDC(frame);base=tall=frame=0;}
  bool same(){RECT n;GetClientRect(gWnd,&n);return base&&n.right==c.right&&n.bottom==c.bottom&&info==!gInfoId.empty()&&id==gInfoId&&det==gDetOn&&page==gPage&&cat==gHomeCat;}
  bool build(){
    drop();GetClientRect(gWnd,&c);HDC d=GetDC(gWnd);base=CreateCompatibleDC(d);tall=CreateCompatibleDC(d);frame=CreateCompatibleDC(d);
    b1=CreateCompatibleBitmap(d,c.right,c.bottom);b3=CreateCompatibleBitmap(d,c.right,c.bottom);o1=SelectObject(base,b1);o3=SelectObject(frame,b3);
    POINT mp=gMouse;gMouse={-1,-1};bool skip=gSkipToast;gSkipToast=true;paint(base,c);
    info=!gInfoId.empty();id=gInfoId;det=gDetOn;page=gPage;cat=gHomeCat;area=gScRect;
    int &sc=info?gInfoScroll:gDiscScroll;int max=info?gInfoMax:gDiscMax;extra=std::min(max,(int)c.bottom*2);s0=std::max(0,std::min(sc-extra/2,max-extra));
    b2=CreateCompatibleBitmap(d,c.right,c.bottom+extra);o2=SelectObject(tall,b2);ReleaseDC(gWnd,d);
    bool ok=b2&&extra>0&&area.bottom>area.top;
    if(ok){int ds=gDiscScroll,dm=gDiscMax,is=gInfoScroll,im=gInfoMax;double dt=gDiscTarget,it=gInfoTarget;auto btns=gBtns;RECT keep=area;
      sc=s0;RECT big={0,0,c.right,c.bottom+extra};paint(tall,big);
      gDiscScroll=ds;gDiscMax=dm;gInfoScroll=is;gInfoMax=im;gDiscTarget=dt;gInfoTarget=it;gBtns=btns;gScRect=keep;}
    gSkipToast=skip;gMouse=mp;return ok;
  }
  void show(){
    int cur=info?gInfoScroll:gDiscScroll;
    BitBlt(frame,0,0,c.right,c.bottom,base,0,0,SRCCOPY);
    BitBlt(frame,area.left,area.top,area.right-area.left,area.bottom-area.top,tall,area.left,area.top+cur-s0,SRCCOPY);
    if(gOffK<=0.002){auto btns=gBtns;drawToastLayer(frame,c);gBtns=btns;}
    HDC d=GetDC(gWnd);BitBlt(d,0,0,c.right,c.bottom,frame,0,0,SRCCOPY);ReleaseDC(gWnd,d);ValidateRect(gWnd,0);
  }
};
static void runScroll(){
  if(gScrolling)return;gScrolling=true;LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);ScrollCache sc;bool noCache=false;
  for(;;){
    MSG m;bool stop=false;while(PeekMessageW(&m,0,0,0,PM_REMOVE)){
      if(m.message==WM_QUIT){PostQuitMessage((int)m.wParam);sc.drop();gScrolling=false;return;}
      if((m.message>=WM_LBUTTONDOWN&&m.message<=WM_MBUTTONDBLCLK)||m.message==WM_KEYDOWN){stop=true;gDiscTarget=gDiscPosD=gDiscScroll;gInfoTarget=gInfoPosD=gInfoScroll;sc.drop();noCache=true;InvalidateRect(gWnd,0,FALSE);UpdateWindow(gWnd);}
      if(m.message==WM_PAINT&&sc.base&&sc.same()){ValidateRect(gWnd,0);continue;}
      TranslateMessage(&m);DispatchMessageW(&m);}
    if(stop)break;
    QueryPerformanceCounter(&t1);double dt=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart;t0=t1;if(dt>0.05)dt=0.05;if(dt<0.001)dt=0.001;double k=1-exp(-dt*13);bool busy=false;
    if(fabs(gDiscTarget-gDiscPosD)>=0.5){gDiscPosD+=(gDiscTarget-gDiscPosD)*k;busy=true;}else gDiscPosD=gDiscTarget;gDiscScroll=(int)floor(gDiscPosD+0.5);
    if(fabs(gInfoTarget-gInfoPosD)>=0.5){gInfoPosD+=(gInfoTarget-gInfoPosD)*k;busy=true;}else gInfoPosD=gInfoTarget;gInfoScroll=(int)floor(gInfoPosD+0.5);
    bool can=!noCache&&busy&&!gPlayerOn&&!gPanel&&!gModal&&gAsk.empty()&&gYtUrl.empty()&&!gMenuOn&&gOffK<=0.002&&(!gInfoId.empty()||gPage!=1);
    if(can){int cur=!gInfoId.empty()?gInfoScroll:gDiscScroll;
      if(!sc.same()||cur<sc.s0||cur>sc.s0+sc.extra){if(!sc.build()){sc.drop();noCache=true;can=false;}}}
    if(can)sc.show();else{sc.drop();InvalidateRect(gWnd,0,FALSE);UpdateWindow(gWnd);}
    if(!busy)break;
    if(DwmFlush()!=S_OK)Sleep(6);
  }
  sc.drop();gScrolling=false;InvalidateRect(gWnd,0,FALSE);UpdateWindow(gWnd);
}
static HDC gBaseDC=0;static HBITMAP gBaseBm=0;static int gBaseW=0,gBaseH=0;
static void paintStrip(){
  RECT c;GetClientRect(gWnd,&c);
  if(!gBaseDC||gBaseW!=c.right||gBaseH!=c.bottom||gOffK>0.002||gModal||gPlayerOn||IsIconic(gWnd)){InvalidateRect(gWnd,0,FALSE);return;}
  static HDC md=0;static HBITMAP bm=0;static int w=0,h=0;HDC d=GetDC(gWnd);
  if(!md||w!=c.right||h!=c.bottom){if(md){DeleteDC(md);DeleteObject(bm);}md=CreateCompatibleDC(d);bm=CreateCompatibleBitmap(d,c.right,c.bottom);SelectObject(md,bm);w=c.right;h=c.bottom;}
  int top=c.bottom-P(230);if(top<0)top=0;BitBlt(md,0,top,c.right,c.bottom-top,gBaseDC,0,top,SRCCOPY);drawToastLayer(md,c);
  BitBlt(d,0,top,c.right,c.bottom-top,md,0,top,SRCCOPY);ReleaseDC(gWnd,d);
}
static void runToast(){
  static bool on=false;if(on)return;on=true;KillTimer(gWnd,6);
  InvalidateRect(gWnd,0,FALSE);UpdateWindow(gWnd);
  LARGE_INTEGER hz,t0,t1;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
  for(;;){
    MSG m;while(PeekMessageW(&m,0,0,0,PM_REMOVE)){if(m.message==WM_QUIT){PostQuitMessage((int)m.wParam);on=false;return;}
      if(m.message==WM_PAINT&&m.hwnd==gWnd&&gBaseDC&&!gModal&&!gPlayerOn){ValidateRect(gWnd,0);continue;}
      TranslateMessage(&m);DispatchMessageW(&m);}
    KillTimer(gWnd,6);QueryPerformanceCounter(&t1);double dt=(t1.QuadPart-t0.QuadPart)/(double)hz.QuadPart;t0=t1;if(dt>0.025)dt=0.025;
    gToastK+=(gToastOn?1:-1)*dt/0.28;bool done=false;
    if(gToastK>=1){gToastK=1;if(gToastOn)done=true;}if(gToastK<=0){gToastK=0;if(!gToastOn){done=true;gToast.clear();}}
    paintStrip();
    if(done)break;
    if(DwmFlush()!=S_OK)Sleep(6);
  }
  on=false;InvalidateRect(gWnd,0,FALSE);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
  if(gTaskbar&&m==gTaskbar){if(!IsWindowVisible(h))tray(NIM_ADD);return 0;}
  switch(m){
    case WM_APP+30:{if(!gModal&&!gPlayerOn&&IsWindowVisible(h))fadeLayer([]{gModal=2;});return 0;}
    case WM_APP+31:msg(tr(L"Update failed. Try again later.",L"Не удалось обновить. Попробуйте позже."));InvalidateRect(h,0,FALSE);return 0;
    case WM_APP+20:{if(!gPlayerOn)return 0;wstring nx=nextEpisode(gPlayPath);if(nx.empty())return 0;watchUpdate(gPlayPath,gPlayTitle,gDurMs,gDurMs);bool pip=gPip;playerKill();gPlayerOn=false;gSeekDrag=gVolDrag=false;size_t q=nx.find_last_of(L'\\');wstring nm=q==wstring::npos?nx:nx.substr(q+1);openPlayer(nx,nm);(void)pip;return 0;}
    case WM_APP+21:{wstring*t=(wstring*)l;size_t n=t->find(L'\n');wstring nm=t->substr(0,n),mg=t->substr(n+1);delete t;gStayPage=true;addLink(mg);gStayPage=false;msg((wstring(tr(L"New episode added: ",L"Новая серия добавлена: "))+nm).c_str());gToastOk=true;return 0;}
    case WM_APP+32:{gPlayLive=true;gToast.clear();gToastOn=false;gToastK=0;PostMessageW(h,WM_APP+13,1,l);return 0;}
    case WM_APP+13:{if(!w)gPlayLive=false;wstring*t=(wstring*)l;wstring nm=*t;size_t q=nm.find_last_of(L'\\');if(q!=wstring::npos)nm=nm.substr(q+1);if(!gPlayTitleOv.empty()){nm=gPlayTitleOv;gPlayTitleOv.clear();}openPlayer(*t,nm);delete t;return 0;}
    case WM_APP+18:if(gPage!=1)slidePage(1,[]{gPage=1;gDetOn=false;});return 0;
    case WM_APP+16:InvalidateRect(h,0,FALSE);return 0;
    case WM_APP+17:{if(gPage!=2||gDetOn){gPage=2;gDetOn=false;showEdit();}doSearch();InvalidateRect(h,0,FALSE);return 0;}
    case WM_APP+14:playerToggle();return 0;
    case WM_APP+15:InvalidateRect(h,0,FALSE);return 0;
    case WM_KEYDOWN:if(gPlayerOn){if(w==VK_SPACE)playerToggle();else if(w==VK_LEFT)playerSeek(gPosMs-5000);else if(w==VK_RIGHT)playerSeek(gPosMs+5000);else if(w==VK_UP)playerSetVol(gVol+0.05f);else if(w==VK_DOWN)playerSetVol(gVol-0.05f);InvalidateRect(h,0,FALSE);return 0;}break;
    case WM_APP+12:{wstring*t=(wstring*)l;ShellExecuteW(gWnd,L"open",t->c_str(),0,0,SW_SHOWNORMAL);delete t;return 0;}
    case WM_APP+11:{gOffOn=!gOnline;if(gOffOn)gOffStart=GetTickCount64();SetTimer(h,11,16,0);return 0;}
    case WM_APP+10:{wstring*t=(wstring*)l;msg(t->c_str());gToastOk=true;delete t;return 0;}
    case WM_APP+3:{wstring*t=(wstring*)l;msg(t->c_str());delete t;return 0;}
    case WM_TIMER:if(w==19){if(!gUndo.on){KillTimer(h,19);return 0;}static ULONGLONG fullAt=0;ULONGLONG nw=GetTickCount64();if(nw>=gUndo.until){commitDelete();InvalidateRect(h,0,FALSE);return 0;}if(nw-fullAt>=1000){fullAt=nw;InvalidateRect(h,0,FALSE);}else if(!GetUpdateRect(h,0,FALSE))paintStrip();return 0;}if(w==18){RECT c;GetClientRect(h,&c);int st=gChk;ULONGLONG el=GetTickCount64()-gChkAt;if((st==2||st==4)&&el>3000){gChk=0;st=0;}RECT cr;GetClientRect(h,&cr);RECT pr={P(278),cr.bottom-P(52),P(312),cr.bottom-P(18)};POINT mp;GetCursorPos(&mp);ScreenToClient(h,&mp);bool hv=gPanel&&PtInRect(&pr,mp);RECT ir={0,cr.bottom-P(55),P(339),cr.bottom};double was=gChkHv;gChkHv+=((hv?1.0:0.0)-gChkHv)*0.2;if(fabs(gChkHv-(hv?1.0:0.0))<0.02)gChkHv=hv?1.0:0.0;if(!gPanel){KillTimer(h,18);gChkHv=0;return 0;}if(st!=0||was!=gChkHv||el<3200)InvalidateRect(h,&ir,FALSE);return 0;}if(w==17){KillTimer(h,17);wchar_t b[64];if(GetWindowTextW(gSearch,b,64)>=2)PostMessageW(h,WM_APP+17,0,0);return 0;}if(w==16){static ULONGLONG lt=0;ULONGLONG nw=GetTickCount64();double dt=lt&&nw-lt<100?(nw-lt)/1000.0:0.016;lt=nw;gDiscPosD+=(gDiscTarget-gDiscPosD)*(1-exp(-dt*15));if(fabs(gDiscTarget-gDiscPosD)<0.5){gDiscPosD=gDiscTarget;KillTimer(h,16);lt=0;}gDiscScroll=(int)floor(gDiscPosD+0.5);InvalidateRect(h,0,FALSE);UpdateWindow(h);return 0;}if(w==14){static ULONGLONG lt=0;ULONGLONG nw=GetTickCount64();double dt=lt&&nw-lt<200?(nw-lt)/1000.0:0.016;lt=nw;gMenuK+=(gMenuOn?1:-1)*dt/0.15;if(gMenuK>=1){gMenuK=1;if(gMenuOn){KillTimer(h,14);lt=0;}}if(gMenuK<=0){gMenuK=0;if(!gMenuOn){KillTimer(h,14);lt=0;}}gToastFrame=true;InvalidateRect(h,0,FALSE);UpdateWindow(h);return 0;}
      if(w==15){wchar_t buf[2048]={0};GetWindowTextW(gEdit,buf,2048);wstring t=buf;while(!t.empty()&&iswspace(t.back()))t.pop_back();size_t a=0;while(a<t.size()&&iswspace(t[a]))a++;t=t.substr(a);
        bool same;{std::lock_guard<std::mutex>l(gHintMx);same=t==gHintFor;if(!same){gHintFor=t;gHint.clear();}}
        if(!same&&(t.compare(0,7,L"http://")==0||t.compare(0,8,L"https://")==0||t.compare(0,8,L"magnet:?")==0)){wstring u=t;probeAsync(u,[u](const wstring&r){std::lock_guard<std::mutex>l(gHintMx);if(gHintFor==u)gHint=r;});}
        if(!same)InvalidateRect(h,0,FALSE);return 0;}
      if(w==13){static int tk=0;if(gResumeMs>0&&gDurMs>0){playerSeek(gResumeMs);gResumeMs=0;}if(++tk%50==0)watchUpdate(gPlayPath,gPlayTitle,gPosMs,gDurMs);if(gMP&&!gSeekDrag){PROPVARIANT v;PropVariantInit(&v);if(SUCCEEDED(gMP->GetPosition(MFP_POSITIONTYPE_100NS,&v))&&v.vt==VT_UI8)gPosMs=(long long)(v.uhVal.QuadPart/10000);PropVariantClear(&v);}InvalidateRect(h,0,FALSE);return 0;}if(w==12){static ULONGLONG lt=0;ULONGLONG nw=GetTickCount64();double dt=lt&&nw-lt<100?(nw-lt)/1000.0:0.016;lt=nw;gInfoPosD+=(gInfoTarget-gInfoPosD)*(1-exp(-dt*15));if(fabs(gInfoTarget-gInfoPosD)<0.5){gInfoPosD=gInfoTarget;KillTimer(h,12);lt=0;}gInfoScroll=(int)floor(gInfoPosD+0.5);InvalidateRect(h,0,FALSE);UpdateWindow(h);return 0;}if(w==5){bool busy=false;for(auto&q:gBorn)if(GetTickCount64()-q.second<340)busy=true;if(!busy)KillTimer(h,5);InvalidateRect(h,0,FALSE);return 0;}if(w==4){gCaret=!gCaret;InvalidateRect(h,0,FALSE);return 0;}if(w==3){KillTimer(h,3);if(IsWindowVisible(h))tray(NIM_DELETE);}if(w==2){KillTimer(h,2);toastHide();}if(w==8){static ULONGLONG lt=0;ULONGLONG nw=GetTickCount64();double dt=lt&&nw-lt<200?(nw-lt)/1000.0:0.016;lt=nw;gClipK+=(gClipOn?1:-1)*dt/0.28;
        if(gClipK>=1){gClipK=1;if(gClipOn){KillTimer(h,8);lt=0;}}if(gClipK<=0){gClipK=0;if(!gClipOn){KillTimer(h,8);gClip.clear();lt=0;}}gToastFrame=true;InvalidateRect(h,0,FALSE);UpdateWindow(h);return 0;}
      if(w==9){if(IsWindowVisible(h)&&!IsIconic(h)&&GetForegroundWindow()==h){DWORD sq=GetClipboardSequenceNumber();if(sq!=gClipSeq){gClipSeq=sq;
          wstring t;if(IsClipboardFormatAvailable(CF_UNICODETEXT)&&OpenClipboard(h)){if(HANDLE hd=GetClipboardData(CF_UNICODETEXT)){if(auto*pw=(const wchar_t*)GlobalLock(hd)){t=pw;GlobalUnlock(hd);}}CloseClipboard();}
          size_t a=t.find_first_not_of(L" \t\r\n\""),z=t.find_last_not_of(L" \t\r\n\"");t=a==wstring::npos?L"":t.substr(a,z-a+1);
          bool link=t.size()>8&&t.size()<3000&&t.find_first_of(L"\r\n")==wstring::npos&&(!_wcsnicmp(t.c_str(),L"magnet:",7)||!_wcsnicmp(t.c_str(),L"http://",7)||!_wcsnicmp(t.c_str(),L"https://",8)||!_wcsnicmp(t.c_str(),L"ftp://",6));
          if(link&&t!=gClipDone&&isDownloadLink(t)){gClip=t;{std::lock_guard<std::mutex>lh(gHintMx);gClipInfo.clear();}probeAsync(t,[t](const wstring&r){std::lock_guard<std::mutex>lh(gHintMx);gClipInfo=r;});gClipOn=true;SetTimer(h,8,15,0);}}}return 0;}
      if(w==10){if(!IsWindowVisible(h))trayTipUpdate();return 0;}
      if(w==11){static ULONGLONG lt=0;ULONGLONG nw=GetTickCount64();double dt=lt&&nw-lt<200?(nw-lt)/1000.0:0.016;lt=nw;gOffK+=(gOffOn?1:-1)*dt/0.5;
        if(gOffK>1)gOffK=1;if(gOffK<=0){gOffK=0;if(!gOffOn){KillTimer(h,11);lt=0;}}
        if(gVid)ShowWindow(gVid,gOffK>0.05?SW_HIDE:SW_SHOW);if(gOffOn&&gOffK>0.6)hideEdit();if(!gOffOn&&gOffK<0.6&&gInfoId.empty()&&gYtUrl.empty())showEdit();
        InvalidateRect(h,0,FALSE);return 0;}
      if(w==7){bool busy=false;ULONGLONG nw=GetTickCount64();for(auto&q:gChkT)if(nw-q.second<200)busy=true;if(!busy){KillTimer(h,7);gChkT.clear();}InvalidateRect(h,0,FALSE);return 0;}if(w==6){runToast();}return 0;
    case WM_COPYDATA:{COPYDATASTRUCT*c=(COPYDATASTRUCT*)l;if(c->dwData==1&&c->cbData>=2&&c->cbData<65536){
        wstring*a=new wstring((const wchar_t*)c->lpData,c->cbData/2-1);PostMessageW(h,WM_APP+4,0,(LPARAM)a);}return TRUE;}
    case WM_APP+4:{wstring*a=(wstring*)l;restore();openArg(*a);delete a;return 0;}
    case WM_ACTIVATE:if(LOWORD(w)!=WA_INACTIVE)gClipSeq=0;break;
    case WM_SETTINGCHANGE:if(gAutoTheme&&l&&!lstrcmpW((LPCWSTR)l,L"ImmersiveColorSet")&&sysDark()!=gDark)toggleTheme();break;
    case WM_APP+9:DestroyWindow(h);return 0;
    case WM_APP+7:{std::function<void()>g;{std::lock_guard<std::mutex>l(gYtUiMx);g.swap(gYtPend);}if(g&&!gYtUrl.empty())fadeLayer(g);else InvalidateRect(h,0,FALSE);return 0;}
    case WM_APP+5:{wstring*n=(wstring*)l;notify(*n);delete n;return 0;}
    case WM_SHOWME:restore();return 0;
    case WM_TRAY:
      if(l==WM_LBUTTONUP||l==WM_LBUTTONDBLCLK)restore();
      else if(l==WM_RBUTTONUP){HMENU mn=CreatePopupMenu();AppendMenuW(mn,MF_STRING,1,tr(L"Open",L"Открыть"));AppendMenuW(mn,MF_STRING,2,tr(L"Exit",L"Выход"));POINT p;GetCursorPos(&p);SetForegroundWindow(h);
        int c=TrackPopupMenu(mn,TPM_RETURNCMD,p.x,p.y,0,h,0);DestroyMenu(mn);if(c==1)restore();else if(c==2)DestroyWindow(h);}
      return 0;
    case WM_PAINT:{PAINTSTRUCT ps;HDC d=BeginPaint(h,&ps);RECT c;GetClientRect(h,&c);HDC md=CreateCompatibleDC(d);HBITMAP bm=CreateCompatibleBitmap(d,c.right,c.bottom);auto o=SelectObject(md,bm);HDC&cd=gBaseDC;HBITMAP&cb=gBaseBm;int&cw=gBaseW;int&ch=gBaseH;bool fast=gToastFrame&&cd&&cw==c.right&&ch==c.bottom&&gOffK<=0.002;gToastFrame=false;
      if(!fast){gSkipToast=true;paint(md,c);gSkipToast=false;if(!cd||cw!=c.right||ch!=c.bottom){if(cd){DeleteObject(cb);DeleteDC(cd);}cd=CreateCompatibleDC(d);cb=CreateCompatibleBitmap(d,c.right,c.bottom);SelectObject(cd,cb);cw=c.right;ch=c.bottom;}BitBlt(cd,0,0,c.right,c.bottom,md,0,0,SRCCOPY);}
      else BitBlt(md,0,0,c.right,c.bottom,cd,0,0,SRCCOPY);
      if(gOffK<=0.002)drawToastLayer(md,c);BitBlt(d,0,0,c.right,c.bottom,md,0,0,SRCCOPY);SelectObject(md,o);DeleteObject(bm);DeleteDC(md);EndPaint(h,&ps);return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_SIZE:{if(w==SIZE_MINIMIZED){tray(NIM_ADD);ShowWindow(h,SW_HIDE);return 0;}float z=targetScale();if(z!=S){S=z;makeFonts();}placeEdit();layoutPlayer();InvalidateRect(h,0,FALSE);return 0;}
    case WM_EXITSIZEMOVE:prefsSave();break;
    case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize=gPip?POINT{(LONG)(360*gDpi),(LONG)(300*gDpi)}:POINT{(LONG)(840*gDpi),(LONG)(540*gDpi)};return 0;
    case WM_CTLCOLOREDIT:SetTextColor((HDC)w,FG);SetBkColor((HDC)w,CARD);return (LRESULT)gEditBr;
    case WM_MOUSEMOVE:{
      if(gDragIdx>=0){if(!(w&MK_LBUTTON))gDragIdx=-1;else if(abs(GET_Y_LPARAM(l)-gDragP.y)>P(8)){int ix=gDragIdx;gDragIdx=-1;gSwallow=true;dragRows(ix,gDragP.y);ReleaseCapture();return 0;}}
      gMouse={GET_X_LPARAM(l),GET_Y_LPARAM(l)};gRealMouse=gMouse;if(gMenuOn)gToastFrame=true;if(gPlayerOn&&(w&MK_LBUTTON)){RECT cr;GetClientRect(h,&cr);if(gSeekDrag){RECT sr=playSeekRect(cr);playerSeek((long long)((double)(gMouse.x-sr.left)/(sr.right-sr.left)*gDurMs));gPosMs=std::max(0LL,std::min(gDurMs,(long long)((double)(gMouse.x-sr.left)/(sr.right-sr.left)*gDurMs)));}if(gVolDrag){RECT vr=playVolRect(cr);playerSetVol((float)(gMouse.x-vr.left)/(vr.right-vr.left));}}TRACKMOUSEEVENT t={sizeof t,TME_LEAVE,h,0};TrackMouseEvent(&t);InvalidateRect(h,0,FALSE);return 0;}
    case WM_MOUSELEAVE:gMouse={-1,-1};InvalidateRect(h,0,FALSE);return 0;
    case WM_COMMAND:if((HWND)l==gEdit)InvalidateRect(h,0,FALSE);if((HWND)l==gSearch&&HIWORD(w)==EN_CHANGE)InvalidateRect(h,0,FALSE);return 0;
    case WM_LBUTTONDOWN:{if(gPlayerOn){POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};RECT cr;GetClientRect(h,&cr);RECT sr=playSeekRect(cr),vr=playVolRect(cr);sr.top-=P(6);sr.bottom+=P(6);
      if(PtInRect(&sr,p)){gSeekDrag=true;SetCapture(h);playerSeek((long long)((double)(p.x-sr.left)/(sr.right-sr.left)*gDurMs));}else if(PtInRect(&vr,p)){gVolDrag=true;SetCapture(h);playerSetVol((float)(p.x-vr.left)/(vr.right-vr.left));}return 0;}
      if(gModal)return 0;
      if(onField(l)){SetFocus(gEdit);return 0;}
      {RECT cr0;GetClientRect(h,&cr0);RECT sr0=navSearchRect(cr0);POINT q0={GET_X_LPARAM(l),GET_Y_LPARAM(l)};if(PtInRect(&sr0,q0)&&gInfoId.empty()&&gYtUrl.empty()&&gAsk.empty()&&!gPanel){SetFocus(gSearch);return 0;}}
      POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};RECT cr;GetClientRect(h,&cr);int top=P(144),rh=P(100),bot=cr.bottom-P(58);
      if(gPage==1&&gInfoId.empty()&&gYtUrl.empty()&&gAsk.empty()&&!gPanel&&p.y>=top&&p.y<bot){
        bool onBtn=false;for(auto&b:gBtns)if(PtInRect(&b.r,p))onBtn=true;
        int idx=(p.y-top+gScroll)/rh;size_t cnt;{std::lock_guard<std::mutex>lm(gMx);cnt=gItems.size();}
        if(!onBtn&&!gMenuOn&&idx>=0&&idx<(int)cnt){gDragIdx=idx;gDragP=p;SetCapture(h);}}
      return 0;}
    case WM_RBUTTONUP:{if(gModal&&!gPlayerOn)return 0;if(onField(l)){SetFocus(gEdit);SendMessageW(gEdit,WM_PASTE,0,0);return 0;}
      POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};RECT cr;GetClientRect(h,&cr);int top=P(144),rh=P(100),bot=cr.bottom-P(58);
      if(gMenuOn){gMenuOn=false;SetTimer(h,14,15,0);}
      if(gPage==1&&gInfoId.empty()&&gYtUrl.empty()&&gAsk.empty()&&!gPanel&&!gPlayerOn&&gOffK<0.1&&p.y>=top&&p.y<bot){
        int idx=(p.y-top+gScroll)/rh;string gid;{std::lock_guard<std::mutex>lm(gMx);if(idx>=0&&idx<(int)gItems.size())gid=gItems[idx].gid;}
        if(!gid.empty())openMenu(gid,p,top+idx*rh-gScroll);}
      InvalidateRect(h,0,FALSE);return 0;}
    case WM_CHAR:if(gPlayerOn){if(w==27){if(gPip)pipToggle();else closePlayer();}else if(w=='[')playerRate();else if(w=='p'||w=='P')pipToggle();InvalidateRect(h,0,FALSE);return 0;}if(w==27&&!gYtUrl.empty()){closeYt();return 0;}if(w==27&&!gInfoId.empty()){closeInfo();return 0;}typeLimit((wchar_t)w);return 0;
    case WM_KILLFOCUS:commitLimit();return 0;
    case WM_LBUTTONUP:ReleaseCapture();if(gSeekDrag||gVolDrag){gSeekDrag=gVolDrag=false;InvalidateRect(h,0,FALSE);return 0;}gDragIdx=-1;if(gSwallow){gSwallow=false;return 0;}
      if(gTyping){int rr=0;RECT cr;GetClientRect(h,&cr);rr=P(312);RECT bx=limitBox(rr);POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};
        if(PtInRect(&bx,pt))return 0;commitLimit();}
      click({GET_X_LPARAM(l),GET_Y_LPARAM(l)});InvalidateRect(h,0,FALSE);return 0;
    case WM_MOUSEWHEEL:if(gModal&&!gPlayerOn)return 0;if(gMenuOn){gMenuOn=false;SetTimer(h,14,15,0);}
      if(gPage!=1&&gInfoId.empty()&&gYtUrl.empty()&&gAsk.empty()&&!gPanel&&!gPlayerOn){if(fabs(gDiscPosD-gDiscScroll)>2)gDiscPosD=gDiscScroll;gDiscTarget-=GET_WHEEL_DELTA_WPARAM(w)/1.5;if(gDiscTarget<0)gDiscTarget=0;if(gDiscTarget>gDiscMax)gDiscTarget=gDiscMax;runScroll();return 0;}
      if(!gInfoId.empty()){if(fabs(gInfoPosD-gInfoScroll)>2)gInfoPosD=gInfoScroll;gInfoTarget-=GET_WHEEL_DELTA_WPARAM(w)/1.5;if(gInfoTarget<0)gInfoTarget=0;if(gInfoTarget>gInfoMax)gInfoTarget=gInfoMax;runScroll();return 0;}gScroll-=GET_WHEEL_DELTA_WPARAM(w)/2;InvalidateRect(h,0,FALSE);return 0;
    case WM_DROPFILES:{HDROP dr=(HDROP)w;UINT n=DragQueryFileW(dr,0xFFFFFFFF,0,0);for(UINT i=0;i<n;i++){wchar_t f[MAX_PATH];if(DragQueryFileW(dr,i,f,MAX_PATH)){wstring s=f;if(s.size()>8&&!_wcsicmp(s.c_str()+s.size()-8,L".torrent"))addTorrent(f);}}DragFinish(dr);return 0;}
    case WM_APP+40:if(gPlayerOn&&gMP&&(WPARAM)gMP==w)playerFail();return 0;
    case WM_DESTROY:prefsSave();tray(NIM_DELETE);PostQuitMessage(0);return 0;
  }
  return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,PWSTR,int show){
  noThrottle(GetCurrentProcess());timeBeginPeriod(1);
  wstring arg;bool bg=false;{int n=0;wchar_t**v=CommandLineToArgvW(GetCommandLineW(),&n);if(v){if(n>1)arg=v[1];LocalFree(v);}}if(arg==L"--tray"){bg=true;arg.clear();}
  if(arg.compare(0,19,L"chrome-extension://")==0){
    HANDLE in=GetStdHandle(STD_INPUT_HANDLE),out=GetStdHandle(STD_OUTPUT_HANDLE);
    for(;;){DWORD n=0,len=0;if(!ReadFile(in,&len,4,&n,0)||n!=4||len==0||len>1000000)break;string buf(len,0);DWORD got=0;while(got<len){if(!ReadFile(in,&buf[got],len-got,&n,0)||!n)break;got+=n;}if(got<len)break;
      string url;size_t p=buf.find("\"url\"");if(p!=string::npos){p=buf.find('"',buf.find(':',p)+1);if(p!=string::npos){for(p++;p<buf.size()&&buf[p]!='"';p++){if(buf[p]=='\\'&&p+1<buf.size()){p++;if(buf[p]=='u'&&p+4<buf.size()){int cp=(int)strtol(buf.substr(p+1,4).c_str(),0,16);if(cp<128)url+=(char)cp;p+=4;}else if(buf[p]=='n'||buf[p]=='r'||buf[p]=='t'){}else url+=buf[p];}else url+=buf[p];}}}
      bool ok=false;url=oneLine(url);if(!url.empty()){if(buf.find("\"video\":true")!=string::npos)url="vt-video:"+url;wstring w=W(url);if(HWND o=FindWindowW(L"LoaderWnd",0)){COPYDATASTRUCT c={1,(DWORD)((w.size()+1)*2),(void*)w.c_str()};SendMessageTimeoutW(o,WM_COPYDATA,0,(LPARAM)&c,SMTO_ABORTIFHUNG,5000,0);ok=true;}
        else{wchar_t me[MAX_PATH];GetModuleFileNameW(0,me,MAX_PATH);wstring cl=qa(me)+L" "+qa(w);STARTUPINFOW si={sizeof si};PROCESS_INFORMATION pi;if(CreateProcessW(me,&cl[0],0,0,FALSE,0,0,0,&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);ok=true;}}}
      const char*r=ok?"{\"ok\":true}":"{\"ok\":false}";DWORD rl=(DWORD)strlen(r),w2=0;WriteFile(out,&rl,4,&w2,0);WriteFile(out,r,rl,&w2,0);}
    return 0;}
  if(arg==L"--prefetch"){wchar_t*la=0;SHGetKnownFolderPath(FOLDERID_LocalAppData,0,0,&la);gData=wstring(la)+L"\\Loader";CoTaskMemFree(la);CreateDirectoryW(gData.c_str(),0);ytReady();return 0;}
  HANDLE mx_=CreateMutexW(0,TRUE,L"LoaderSingleInstance");
  for(int tries=0;GetLastError()==ERROR_ALREADY_EXISTS&&!FindWindowW(L"LoaderWnd",0)&&tries<80;tries++){CloseHandle(mx_);Sleep(250);mx_=CreateMutexW(0,TRUE,L"LoaderSingleInstance");}
  if(GetLastError()==ERROR_ALREADY_EXISTS){if(HWND o=FindWindowW(L"LoaderWnd",0)){AllowSetForegroundWindow(ASFW_ANY);if(arg.empty())PostMessageW(o,WM_APP+2,0,0);
      else{COPYDATASTRUCT c={1,(DWORD)((arg.size()+1)*2),(void*)arg.c_str()};SendMessageTimeoutW(o,WM_COPYDATA,0,(LPARAM)&c,SMTO_ABORTIFHUNG,5000,0);}}return 0;}
  {wchar_t me[MAX_PATH];GetModuleFileNameW(0,me,MAX_PATH);wstring app=me;app=app.substr(0,app.find_last_of(L'\\')+1);
  wchar_t*la=0;SHGetKnownFolderPath(FOLDERID_LocalAppData,0,0,&la);wstring data=wstring(la)+L"\\Loader\\";CoTaskMemFree(la);
  const wstring ours[]={app+L"vtd.exe",app+L"aria2c.exe",app+L"aria2c_old.exe",data+L"aria2c.exe"};
  HANDLE sn=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(sn!=INVALID_HANDLE_VALUE){PROCESSENTRY32W pe={sizeof pe};if(Process32FirstW(sn,&pe))do{if(!_wcsicmp(pe.szExeFile,L"vtd.exe")||!_wcsicmp(pe.szExeFile,L"aria2c_old.exe")||!_wcsicmp(pe.szExeFile,L"aria2c.exe")){
    HANDLE ph=OpenProcess(PROCESS_TERMINATE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pe.th32ProcessID);if(ph){wchar_t path[1024];DWORD len=1024;
      if(QueryFullProcessImageNameW(ph,0,path,&len))for(auto&o:ours)if(!_wcsicmp(path,o.c_str())){TerminateProcess(ph,0);break;}CloseHandle(ph);}}}while(Process32NextW(sn,&pe));CloseHandle(sn);}Sleep(150);}
  OleInitialize(0);
  SetEnvironmentVariableW(L"PYTHONUTF8",L"1");SetEnvironmentVariableW(L"PYTHONIOENCODING",L"utf-8");
  HDC sd=GetDC(0);gDpi=GetDeviceCaps(sd,LOGPIXELSX)/96.f;S=gDpi*1.13f;ReleaseDC(0,sd);
  G::GdiplusStartupInput gi;ULONG_PTR tok;G::GdiplusStartup(&tok,&gi,0);
  if(!startEngine()){MessageBoxW(0,L"Could not start the download engine. Your antivirus may have blocked it.",L"VTorrent",MB_ICONERROR);return 1;}
  makeFonts();
  gTaskbar=RegisterWindowMessageW(L"TaskbarCreated");WNDCLASSW wc={0};wc.lpfnWndProc=proc;wc.hInstance=hi;wc.lpszClassName=L"LoaderWnd";wc.hCursor=LoadCursor(0,IDC_ARROW);wc.hIcon=appIcon(GetSystemMetrics(SM_CXICON));RegisterClassW(&wc);
  noThrottle(GetCurrentProcess());
  prefsLoad();int ww=(int)(960*gDpi),wh=(int)(720*gDpi);if(gPrefW>=(int)(840*gDpi)&&gPrefH>=(int)(540*gDpi)&&gPrefW<=GetSystemMetrics(SM_CXSCREEN)&&gPrefH<=GetSystemMetrics(SM_CYSCREEN)){ww=gPrefW;wh=gPrefH;}
  gWnd=CreateWindowExW(0,wc.lpszClassName,L"VTorrent",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,(GetSystemMetrics(SM_CXSCREEN)-ww)/2,(GetSystemMetrics(SM_CYSCREEN)-wh)/2,ww,wh,0,0,hi,0);
  
  gEdit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL,0,0,10,10,gWnd,0,hi,0);
  gEditProc=(WNDPROC)SetWindowLongPtrW(gEdit,GWLP_WNDPROC,(LONG_PTR)editProc);
  gSearch=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL,0,0,10,10,gWnd,0,hi,0);
  SetWindowLongPtrW(gSearch,GWLP_WNDPROC,(LONG_PTR)editProc);SendMessageW(gSearch,WM_SETFONT,(WPARAM)fSmall,TRUE);SendMessageW(gSearch,EM_SETLIMITTEXT,200,0);
  SendMessageW(gEdit,WM_SETFONT,(WPARAM)fText,TRUE);SendMessageW(gEdit,EM_SETLIMITTEXT,8000,0);
  InvalidateRect(gEdit,0,TRUE);
  RECT c;GetClientRect(gWnd,&c);SendMessageW(gWnd,WM_SIZE,0,MAKELPARAM(c.right,c.bottom));
  SendMessageW(gWnd,WM_SETICON,ICON_BIG,(LPARAM)appIcon(GetSystemMetrics(SM_CXICON)));SendMessageW(gWnd,WM_SETICON,ICON_SMALL,(LPARAM)appIcon(GetSystemMetrics(SM_CXSMICON)));
  std::thread(followLoop).detach();std::thread(updLoop).detach();{wstring vf=gData+L"\\lastver.txt";if(atoi(readFile(vf).c_str())<APP_VERSION){gModal=1;writeFile(vf,std::to_string(APP_VERSION));}}applyTheme();RegisterDragDrop(gWnd,&gDrop);placeRestore(bg,show);ShowWindow(gWnd,bg?SW_HIDE:show);UpdateWindow(gWnd);showEdit();if(bg)tray(NIM_ADD);
  std::thread([]{int bad=0;bool state=true;while(gRun){
      bool ok=netOk();if(ok)bad=0;else bad++;bool now=ok||bad<2;
      if(now!=state){state=now;gOnline=now;PostMessageW(gWnd,WM_APP+11,0,0);}
      for(int i=0;i<(ok?60:20)&&gRun;i++)Sleep(100);}}).detach();SetTimer(gWnd,9,1000,0);SetTimer(gWnd,15,400,0);SetTimer(gWnd,10,2000,0);SetFocus(gEdit);
  std::thread([]{string b;if(httpGet(L"https://raw.githubusercontent.com/ngosang/trackerslist/master/trackers_best.txt",b)&&b.size()>20&&b.size()<8192&&b.find("://")!=string::npos){CreateDirectoryW((gData+L"\\lt").c_str(),0);writeFile(gData+L"\\lt\\trackers.txt",b);}}).detach();
  std::thread t(poll);std::thread jobs(worker);
  std::thread([]{Sleep(6000);std::lock_guard<std::mutex>u(gYtUpd);if(!gRun||GetFileAttributesW(ytExe().c_str())==INVALID_FILE_ATTRIBUTES)return;HANDLE pr=0,jb=0,rd=0;
    if(!spawnProc(L"\""+ytExe()+L"\" -U --no-colors",pr,jb,rd))return;string o;readAll(pr,jb,rd,90000,o);CloseHandle(rd);CloseHandle(pr);if(jb)CloseHandle(jb);}).detach();openArg(arg);
  MSG event;while(GetMessageW(&event,0,0,0)){if(event.message==WM_KEYDOWN&&event.wParam==VK_RETURN&&event.hwnd==gSearch){PostMessageW(gWnd,WM_APP+17,0,0);continue;}if(event.message==WM_KEYDOWN&&event.wParam==VK_RETURN&&event.hwnd==gEdit){addUrl();continue;}if(event.message==WM_KEYDOWN&&(GetKeyState(VK_CONTROL)&0x8000)){
      if(event.wParam=='V'&&event.hwnd==gSearch){SendMessageW(gSearch,WM_PASTE,0,0);continue;}
      if(event.wParam=='A'&&event.hwnd==gSearch){SendMessageW(gSearch,EM_SETSEL,0,-1);continue;}
      if(event.wParam=='V'&&event.hwnd!=gEdit){SetFocus(gEdit);SendMessageW(gEdit,WM_PASTE,0,0);continue;}
      if(event.wParam=='A'&&event.hwnd==gEdit){SendMessageW(gEdit,EM_SETSEL,0,-1);continue;}}
    TranslateMessage(&event);DispatchMessageW(&event);}
  gExiting=true;commitDelete();gRun=false;t.join();{std::lock_guard<std::mutex>l(gJobMx);gQuit=true;}gJobCv.notify_one();jobs.join();
  torQuit();J r;rpc("saveSession","",r);rpc("forceShutdown","",r);
  if(WaitForSingleObject(gProc,5000)!=WAIT_OBJECT_0)TerminateProcess(gProc,0);
  for(auto&f:gCtl)hideFile(f);
  return 0;
}

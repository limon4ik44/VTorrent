#include <windows.h>
#include <shlobj.h>
#include <gdiplus.h>
#include <dwmapi.h>
#include <string>
#include <math.h>
using std::wstring; namespace G=Gdiplus;
static HWND gW; static float gD=1; static int gPage=0; static bool gDesk=true,gMenu=true,gExt=true,gLaunch=true,gSite=true,ru=true;
static double gK[5]={1,1,1,1,1};static LARGE_INTEGER gLast;
static wstring gDir,gTmp,gExe; static HANDLE gProc; static int gHot=-1; static double gProg=0; static int gStage=0; static DWORD gErr=0;
static int P(int v){return (int)(v*gD+0.5f);}
static const wchar_t*tr(const wchar_t*e,const wchar_t*r){return ru?r:e;}
static bool gUpdate=false;
static G::Color C(int v,int a=255){return G::Color((BYTE)a,(BYTE)(v>>16),(BYTE)(v>>8),(BYTE)v);}
static void rr(G::Graphics&g,RECT r,int rad,int fill,int border=-1){G::GraphicsPath p;float x=r.left+.5f,y=r.top+.5f,w=r.right-r.left-1.f,h=r.bottom-r.top-1.f,d=rad*2.f;
  p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();
  if(fill>=0){G::SolidBrush b(C(fill));g.FillPath(&b,&p);} if(border>=0){G::Pen pn(C(border),1);g.DrawPath(&pn,&p);}}
static void tx(G::Graphics&g,const wstring&s,RECT r,int size,bool bold,int col,int align=0){
  G::FontFamily ff(L"Segoe UI");G::Font f(&ff,(G::REAL)P(size),bold?G::FontStyleBold:G::FontStyleRegular,G::UnitPixel);G::SolidBrush b(C(col));
  G::StringFormat sf;sf.SetAlignment(align==1?G::StringAlignmentCenter:align==2?G::StringAlignmentFar:G::StringAlignmentNear);sf.SetLineAlignment(G::StringAlignmentCenter);
  sf.SetFormatFlags(G::StringFormatFlagsNoWrap);sf.SetTrimming(G::StringTrimmingEllipsisPath);
  g.DrawString(s.c_str(),-1,&f,G::RectF((float)r.left,(float)r.top,(float)(r.right-r.left),(float)(r.bottom-r.top)),&sf,&b);}
static RECT R(int x,int y,int w,int h){return {P(x),P(y),P(x+w),P(y+h)};}
static RECT rBrowse(){return R(424,120,92,36);} static RECT rBox(int i){return R(24,176+i*32,420,26);}
static RECT rPrim(){return R(404,333,112,34);} static RECT rSec(){return R(298,333,96,34);}
static RECT rLaunch(){return R(170,234,220,26);} static RECT rSite(){return R(170,266,220,26);}
static bool* flag(int i){bool*f[5]={&gDesk,&gMenu,&gExt,&gLaunch,&gSite};return f[i];}
static void box(G::Graphics&g,int x,int y,double k){
  double e=k*k*(3-2*k),sc=1-0.16*sin(k*3.14159265);RECT r=R(x,y,18,18);
  auto st=g.Save();float cx=(r.left+r.right)/2.f,cy=(r.top+r.bottom)/2.f;g.TranslateTransform(cx,cy);g.ScaleTransform((float)sc,(float)sc);g.TranslateTransform(-cx,-cy);
  auto mix=[e](int a,int b){int o=0;for(int sh=0;sh<24;sh+=8){int u=(a>>sh)&255,v=(b>>sh)&255;o|=(int)(u+(v-u)*e+0.5)<<sh;}return o;};
  rr(g,r,P(4),mix(0xffffff,0x1b1b1f),mix(0xbfc0c6,0x1b1b1f));
  double t=(k-0.25)/0.75;if(t>0){t=1-(1-t)*(1-t);G::Pen p(C(0xffffff),1.8f*gD);p.SetStartCap(G::LineCapRound);p.SetEndCap(G::LineCapRound);p.SetLineJoin(G::LineJoinRound);
    G::PointF a(r.left+4.f*gD,r.top+9.f*gD),b(r.left+7.5f*gD,r.top+12.5f*gD),c(r.left+14.f*gD,r.top+5.5f*gD);float t1=(float)(t<0.35?t/0.35:1),t2=(float)(t>0.35?(t-0.35)/0.65:0);
    G::PointF q[3]={a,{a.X+(b.X-a.X)*t1,a.Y+(b.Y-a.Y)*t1},{b.X+(c.X-b.X)*t2,b.Y+(c.Y-b.Y)*t2}};g.DrawLines(&p,q,t2>0?3:2);}
  g.Restore(st);}
static void btn(G::Graphics&g,RECT r,const wchar_t*t,bool prim,int id){bool h=gHot==id;
  rr(g,r,P(6),prim?(h?0x34343a:0x1b1b1f):(h?0xf0f0f3:0xffffff),prim?-1:0xcfd0d6);tx(g,t,r,13,prim,prim?0xffffff:0x1b1b1f,1);}
static void paint(HDC dc){
  RECT c;GetClientRect(gW,&c);HDC m=CreateCompatibleDC(dc);HBITMAP bm=CreateCompatibleBitmap(dc,c.right,c.bottom);auto old=SelectObject(m,bm);
  {G::Graphics g(m);g.SetSmoothingMode(G::SmoothingModeAntiAlias);g.SetTextRenderingHint(G::TextRenderingHintClearTypeGridFit);g.Clear(C(0xffffff));
  G::SolidBrush foot(C(0xf7f7f9)),line(C(0xeaeaee));g.FillRectangle(&foot,0,P(320),c.right,c.bottom-P(320));g.FillRectangle(&line,0,P(320),c.right,1);
  if(gPage<2){
    g.FillRectangle(&line,0,P(76),c.right,1);
    tx(g,gPage==0?tr(L"Installation options",L"Параметры установки"):tr(L"Installing",L"Установка"),R(22,14,400,28),17,true,0x1b1b1f);
    tx(g,gPage==0?tr(L"Choose a folder and shortcuts",L"Выберите папку и ярлыки"):tr(L"Please wait",L"Подождите, это займёт несколько минут"),R(22,40,400,20),12,false,0x77777f);
    HICON ic=(HICON)LoadImageW(GetModuleHandleW(0),MAKEINTRESOURCEW(1),IMAGE_ICON,P(48),P(48),LR_SHARED);HDC h=g.GetHDC();DrawIconEx(h,P(468),P(14),ic,P(48),P(48),0,0,DI_NORMAL);g.ReleaseHDC(h);
  }
  if(gPage==0){
    tx(g,tr(L"Install folder",L"Папка установки"),R(22,96,300,20),12,false,0x66666e);
    rr(g,R(24,120,392,36),P(6),0xffffff,0xcfd0d6);tx(g,gDir,R(32,120,376,36),13,false,0x1b1b1f);
    btn(g,rBrowse(),tr(L"Browse",L"Обзор"),false,3);
    const wchar_t*t[3]={tr(L"Desktop shortcut",L"Ярлык на рабочем столе"),tr(L"Start menu shortcut",L"Ярлык в меню «Пуск»"),tr(L"Chrome and Edge extension support",L"Связь с расширением Chrome и Edge")};
    for(int i=0;i<3;i++){box(g,24,180+i*32,gK[i]);tx(g,t[i],R(50,176+i*32,400,26),13,false,0x1b1b1f);}
    btn(g,rSec(),tr(L"Cancel",L"Отмена"),false,1);btn(g,rPrim(),tr(L"Install",L"Установить"),true,0);
  }else if(gPage==1){
    rr(g,R(24,130,492,8),P(4),0xe8e9ed);rr(g,R(24,130,(int)(8+484*gProg),8),P(4),0x1b1b1f);
    const wchar_t*s=gStage==0?tr(L"Copying files…",L"Копирование файлов…"):gStage==1?tr(L"Downloading video module (yt-dlp)…",L"Скачиваем видеомодуль (yt-dlp)…"):tr(L"Downloading ffmpeg…",L"Скачиваем ffmpeg…");
    tx(g,s,R(22,148,490,22),12,false,0x66666e);
  }else{
    G::SolidBrush k(C(0x1b1b1f));g.FillEllipse(&k,P(238),P(72),P(64),P(64));
    G::Pen p(C(0xffffff),3.5f*gD);p.SetStartCap(G::LineCapRound);p.SetEndCap(G::LineCapRound);
    if(!gErr){G::PointF q[3]={{256*gD,105*gD},{266*gD,115*gD},{286*gD,94*gD}};g.DrawLines(&p,q,3);}
    else{g.DrawLine(&p,258*gD,92*gD,282*gD,116*gD);g.DrawLine(&p,282*gD,92*gD,258*gD,116*gD);}
    tx(g,gErr?tr(L"Installation failed",L"Не удалось установить"):tr(L"VTorrent is installed",L"VTorrent установлен"),R(0,160,540,32),19,true,0x1b1b1f,1);
    tx(g,gErr?tr(L"Close VTorrent and run setup again",L"Закройте VTorrent и запустите установку снова"):tr(L"You can start downloading",L"Можно начинать загрузки"),R(0,194,540,22),13,false,0x77777f,1);
    if(!gErr){box(g,186,238,gK[3]);tx(g,tr(L"Launch VTorrent",L"Запустить VTorrent"),R(212,234,200,26),13,false,0x1b1b1f);
      box(g,186,270,gK[4]);tx(g,tr(L"Open the VTorrent website",L"Открыть сайт VTorrent"),R(212,266,200,26),13,false,0x1b1b1f);}
    btn(g,rPrim(),gErr?tr(L"Close",L"Закрыть"):tr(L"Finish",L"Готово"),true,0);
  }}
  BitBlt(dc,0,0,c.right,c.bottom,m,0,0,SRCCOPY);SelectObject(m,old);DeleteObject(bm);DeleteDC(m);}
static bool exists(const wstring&p){return GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES;}
static void browse(){IFileOpenDialog*d=0;if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,0,CLSCTX_ALL,IID_PPV_ARGS(&d))))return;d->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM);
  if(SUCCEEDED(d->Show(gW))){IShellItem*it=0;if(SUCCEEDED(d->GetResult(&it))){PWSTR p=0;if(SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH,&p))){gDir=p;CoTaskMemFree(p);while(!gDir.empty()&&gDir.back()==L'\\')gDir.pop_back();
    if(gDir.size()<8||_wcsicmp(gDir.c_str()+gDir.size()-8,L"VTorrent"))gDir+=L"\\VTorrent";}it->Release();}}d->Release();}
static void start(){
  wchar_t t[MAX_PATH];GetTempPathW(MAX_PATH,t);gTmp=wstring(t)+L"vt-setup-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount());
  if(!CreateDirectoryW(gTmp.c_str(),0)){gErr=1;gPage=2;return;} gExe=gTmp+L"\\inner.exe";
  HRSRC rs=FindResourceW(0,MAKEINTRESOURCEW(102),(LPCWSTR)RT_RCDATA);HGLOBAL hg=LoadResource(0,rs);DWORD n=SizeofResource(0,rs),wr=0;
  HANDLE f=CreateFileW(gExe.c_str(),GENERIC_WRITE,0,0,CREATE_NEW,0,0);if(f==INVALID_HANDLE_VALUE){gErr=1;gPage=2;return;}WriteFile(f,LockResource(hg),n,&wr,0);CloseHandle(f);
  wstring cmd=L"\""+gExe+L"\" /S";if(!gDesk)cmd+=L" /NODESKTOP";if(!gMenu)cmd+=L" /NOMENU";if(!gExt)cmd+=L" /NOEXT";cmd+=L" /D="+gDir;
  STARTUPINFOW si={sizeof si};PROCESS_INFORMATION pi;if(wr!=n||!CreateProcessW(gExe.c_str(),&cmd[0],0,0,FALSE,0,0,0,&si,&pi)){gErr=1;gPage=2;return;}
  CloseHandle(pi.hThread);gProc=pi.hProcess;gPage=1;SetTimer(gW,1,16,0);}
static void tick(){
  wchar_t*la=0;SHGetKnownFolderPath(FOLDERID_LocalAppData,0,0,&la);wstring data=wstring(la)+L"\\Loader";CoTaskMemFree(la);
  static int k=0;if(++k%15==0){if(exists(data+L"\\ffmpeg.zip.part")||exists(data+L"\\ffmpeg.zip"))gStage=2;else if(exists(data+L"\\yt-dlp.exe.part"))gStage=1;}
  double cap=gStage==0?0.3:gStage==1?0.5:0.95;gProg+=(cap-gProg)*(gStage==0?0.01:gStage==1?0.006:0.0009);
  if(gProc&&WaitForSingleObject(gProc,0)==WAIT_OBJECT_0){DWORD code=1;GetExitCodeProcess(gProc,&code);CloseHandle(gProc);gProc=0;gErr=code;if(!code&&!exists(gDir+L"\\VTorrent.exe"))gErr=1;
    DeleteFileW(gExe.c_str());RemoveDirectoryW(gTmp.c_str());KillTimer(gW,1);gPage=2;
    if(gUpdate&&!gErr){wstring a=L"\""+gDir+L"\\VTorrent.exe\"";ShellExecuteW(0,L"open",L"explorer.exe",a.c_str(),0,SW_SHOWNORMAL);DestroyWindow(gW);return;}}
  InvalidateRect(gW,0,FALSE);}
static int hit(POINT p){auto in=[&](RECT r){return PtInRect(&r,p)!=0;};
  if(gPage==0){if(in(rPrim()))return 0;if(in(rSec()))return 1;if(in(rBrowse()))return 3;for(int i=0;i<3;i++)if(in(rBox(i)))return 10+i;}
  else if(gPage==2){if(in(rPrim()))return 0;if(!gErr&&in(rLaunch()))return 20;if(!gErr&&in(rSite()))return 21;}return -1;}
static void toggle(int i){*flag(i)=!*flag(i);QueryPerformanceCounter(&gLast);SetTimer(gW,2,10,0);}
static void anim(){
  LARGE_INTEGER n,hz;QueryPerformanceCounter(&n);QueryPerformanceFrequency(&hz);double dt=(n.QuadPart-gLast.QuadPart)/(double)hz.QuadPart;gLast=n;if(dt>0.05)dt=0.05;bool busy=false;
  for(int i=0;i<5;i++){double to=*flag(i)?1:0;if(gK[i]==to)continue;gK[i]+=(to>gK[i]?1:-1)*dt/0.24;if((to>0&&gK[i]>=1)||(to==0&&gK[i]<=0))gK[i]=to;else busy=true;}
  if(!busy)KillTimer(gW,2);InvalidateRect(gW,0,FALSE);UpdateWindow(gW);}
static void finish(){
  if(gPage==2&&!gErr){
    if(gLaunch){wstring a=L"\""+gDir+L"\\VTorrent.exe\"";ShellExecuteW(0,L"open",L"explorer.exe",a.c_str(),0,SW_SHOWNORMAL);}
    if(gSite)ShellExecuteW(0,L"open",L"explorer.exe",L"\"https://vtorrent.vercel.app/\"",0,SW_SHOWNORMAL);}
  DestroyWindow(gW);}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
  switch(m){
  case WM_PAINT:{PAINTSTRUCT ps;HDC d=BeginPaint(h,&ps);paint(d);EndPaint(h,&ps);return 0;}
  case WM_ERASEBKGND:return 1;
  case WM_MOUSEMOVE:{int x=hit({(short)LOWORD(l),(short)HIWORD(l)});if(x!=gHot){gHot=x;InvalidateRect(h,0,FALSE);}TRACKMOUSEEVENT t={sizeof t,TME_LEAVE,h,0};TrackMouseEvent(&t);return 0;}
  case WM_MOUSELEAVE:gHot=-1;InvalidateRect(h,0,FALSE);return 0;
  case WM_SETCURSOR:if(LOWORD(l)==HTCLIENT){SetCursor(LoadCursor(0,gHot>=0?IDC_HAND:IDC_ARROW));return TRUE;}break;
  case WM_LBUTTONUP:{int x=hit({(short)LOWORD(l),(short)HIWORD(l)});
    if(gPage==0){if(x==0)start();else if(x==1)DestroyWindow(h);else if(x==3)browse();else if(x>=10&&x<=12)toggle(x-10);}
    else if(gPage==2){if(x==20)toggle(3);else if(x==21)toggle(4);else if(x==0){finish();return 0;}}
    gHot=-1;InvalidateRect(h,0,FALSE);return 0;}
  case WM_KEYDOWN:if((w==VK_ESCAPE&&gPage!=1)||(w==VK_RETURN&&gPage==2)){finish();return 0;}if(w==VK_RETURN&&gPage==0){start();InvalidateRect(h,0,FALSE);}return 0;
  case WM_TIMER:if(w==2)anim();else tick();return 0;
  case WM_CLOSE:if(gPage==1)return 0;finish();return 0;
  case WM_DESTROY:PostQuitMessage(0);return 0;}
  return DefWindowProcW(h,m,w,l);}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,PWSTR,int){
  CoInitialize(0);G::GdiplusStartupInput in;ULONG_PTR tk;G::GdiplusStartup(&tk,&in,0);
  ru=PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_RUSSIAN;
  wchar_t*pf=0;SHGetKnownFolderPath(FOLDERID_ProgramFilesX86,0,0,&pf);gDir=wstring(pf)+L"\\VTorrent";CoTaskMemFree(pf);
  HDC s=GetDC(0);gD=GetDeviceCaps(s,LOGPIXELSX)/96.f;ReleaseDC(0,s);
  WNDCLASSW wc={0};wc.lpfnWndProc=proc;wc.hInstance=hi;wc.lpszClassName=L"VTorrentSetup";wc.hCursor=LoadCursor(0,IDC_ARROW);wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1));RegisterClassW(&wc);
  DWORD st=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;RECT r={0,0,P(540),P(380)};AdjustWindowRect(&r,st,FALSE);int ww=r.right-r.left,hh=r.bottom-r.top;
  gW=CreateWindowExW(0,wc.lpszClassName,tr(L"VTorrent Setup",L"Установка VTorrent"),st,(GetSystemMetrics(SM_CXSCREEN)-ww)/2,(GetSystemMetrics(SM_CYSCREEN)-hh)/2,ww,hh,0,0,hi,0);
  {int n=0;LPWSTR*a=CommandLineToArgvW(GetCommandLineW(),&n);
    if(n==3&&!wcscmp(a[1],L"/update")&&GetFileAttributesW((wstring(a[2])+L"\\VTorrent.exe").c_str())!=INVALID_FILE_ATTRIBUTES){gUpdate=true;gDir=a[2];
      auto has=[](REFKNOWNFOLDERID id){wchar_t*p=0;SHGetKnownFolderPath(id,0,0,&p);bool r=GetFileAttributesW((wstring(p)+L"\\VTorrent.lnk").c_str())!=INVALID_FILE_ATTRIBUTES;CoTaskMemFree(p);return r;};
      gDesk=has(FOLDERID_PublicDesktop);gMenu=has(FOLDERID_CommonPrograms);}
    LocalFree(a);}
  ShowWindow(gW,SW_SHOW);if(gUpdate)start();MSG m;while(GetMessageW(&m,0,0,0)){TranslateMessage(&m);DispatchMessageW(&m);}G::GdiplusShutdown(tk);return 0;}

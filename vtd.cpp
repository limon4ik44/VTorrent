#include <libtorrent/session.hpp>
#include <libtorrent/settings_pack.hpp>
#include <libtorrent/add_torrent_params.hpp>
#include <libtorrent/torrent_info.hpp>
#include <libtorrent/torrent_handle.hpp>
#include <libtorrent/torrent_status.hpp>
#include <libtorrent/alert_types.hpp>
#include <libtorrent/magnet_uri.hpp>
#include <libtorrent/read_resume_data.hpp>
#include <libtorrent/write_resume_data.hpp>
#include <libtorrent/bencode.hpp>
#include <libtorrent/error_code.hpp>
#include <libtorrent/session_params.hpp>
#include <windows.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <map>
#include <set>
#include <mutex>
#include <thread>
#include <atomic>
#include <string>
#include <vector>
namespace lt=libtorrent;
using std::string;
static std::set<string>gRecheck;static std::map<string,lt::torrent_status>gStat;static lt::session*gS;static std::map<string,lt::torrent_handle>gH;static std::mutex gM;static string gDir;static std::atomic<bool>gRun{true};
static string hex(const lt::sha1_hash&h){static const char*d="0123456789abcdef";string o;for(char c:h){unsigned char u=(unsigned char)c;o+=d[u>>4];o+=d[u&15];}return o;}
static string esc(const string&s){string o;for(unsigned char c:s){if(c=='"'||c=='\\'){o+='\\';o+=(char)c;}else if(c<32){char b[8];snprintf(b,8,"\\u%04x",c);o+=b;}else o+=(char)c;}return o;}
static std::wstring W(const string&u){if(u.empty())return L"";int n=MultiByteToWideChar(CP_UTF8,0,u.data(),(int)u.size(),0,0);std::wstring w(n,0);MultiByteToWideChar(CP_UTF8,0,u.data(),(int)u.size(),&w[0],n);return w;}
static string U(const std::wstring&w){if(w.empty())return "";int n=WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),0,0,0,0);string s(n,0);WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),&s[0],n,0,0);return s;}
static bool readF(const std::wstring&p,std::vector<char>&b){HANDLE f=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return false;DWORD n=GetFileSize(f,0),r=0;b.resize(n);if(n)ReadFile(f,b.data(),n,&r,0);CloseHandle(f);b.resize(r);return true;}
static void writeF(const std::wstring&p,const char*d,size_t n){std::wstring t=p+L".tmp";HANDLE f=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(f==INVALID_HANDLE_VALUE)return;DWORD w;WriteFile(f,d,(DWORD)n,&w,0);CloseHandle(f);MoveFileExW(t.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING);}
static const char*TR[]={"udp://tracker.opentrackr.org:1337/announce","udp://open.stealth.si:80/announce","udp://tracker.torrent.eu.org:451/announce","udp://exodus.desync.com:6969/announce","udp://open.demonii.com:1337/announce","udp://tracker.tiny-vps.com:6969/announce","udp://explodie.org:6969/announce","udp://opentracker.io:6969/announce","udp://tracker.openbittorrent.com:6969/announce","udp://opentor.net:6969/announce","udp://tracker.dler.org:6969/announce","http://tracker.opentrackr.org:1337/announce"};
static std::wstring gTrFile;
static std::vector<string>freshTrackers(){std::vector<string>out;HANDLE f=CreateFileW(gTrFile.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(f==INVALID_HANDLE_VALUE)return out;
  char buf[8192];DWORD n=0;ReadFile(f,buf,sizeof buf,&n,0);CloseHandle(f);std::istringstream in(string(buf,n));string l;
  while(out.size()<30&&std::getline(in,l)){while(!l.empty()&&(l.back()=='\r'||l.back()==' '))l.pop_back();if(l.size()<200&&(!l.compare(0,6,"udp://")||!l.compare(0,7,"http://")||!l.compare(0,8,"https://")))out.push_back(l);}
  return out;}
static void addTrackers(lt::add_torrent_params&p){
  if(p.ti&&p.ti->priv())return;
  std::vector<string>all(std::begin(TR),std::end(TR));for(auto&t:freshTrackers())all.push_back(t);
  for(auto&t:all)if(std::find(p.trackers.begin(),p.trackers.end(),t)==p.trackers.end()){p.trackers.push_back(t);p.tracker_tiers.push_back(1);}}
static string state(const lt::torrent_status&st){
  if(st.errc)return "error";
  if(st.is_finished)return "complete";
  bool paused=bool(st.flags&lt::torrent_flags::paused),au=bool(st.flags&lt::torrent_flags::auto_managed);
  if(paused&&!au)return "paused";
  if(paused&&au)return "waiting";
  return "active";
}
static string brief(const lt::torrent_status&st){
  string id=hex(st.info_hashes.get_best());
  std::ostringstream o;
  o<<"{\"id\":\""<<id<<"\",\"name\":\""<<esc(st.name)<<"\",\"st\":\""<<state(st)<<"\",\"total\":"<<st.total_wanted<<",\"done\":"<<st.total_wanted_done
   <<",\"dl\":"<<st.download_payload_rate<<",\"ul\":"<<st.upload_payload_rate<<",\"seeds\":"<<st.num_seeds<<",\"peers\":"<<st.num_peers
   <<",\"chk\":"<<((st.state==lt::torrent_status::checking_files||st.state==lt::torrent_status::checking_resume_data)?(int)(st.progress*100):-1)<<",\"meta\":"<<(st.has_metadata?"true":"false")<<",\"dir\":\""<<esc(st.save_path)<<"\",\"err\":\""<<esc(st.errc?st.errc.message():string())<<"\"}";
  return o.str();
}
static void remember(const lt::torrent_handle&h){lt::torrent_status st=h.status();std::lock_guard<std::mutex>l(gM);gH[hex(st.info_hashes.get_best())]=h;}
static std::set<std::string> gGone;static std::mutex gGM;
static bool gone(const std::string&i){std::lock_guard<std::mutex>l(gGM);return gGone.count(i)>0;}
static std::set<string>gDead;
static std::vector<string>keysOf(const lt::info_hash_t&h){std::vector<string>k;if(h.has_v1())k.push_back(hex(h.v1));if(h.has_v2())k.push_back(hex(lt::sha1_hash(h.v2.data())));return k;}
static void deadLoad(){std::vector<char>b;if(!readF(W(gDir)+L"\\removed.lst",b))return;string l;for(char c:b){if(c=='\n'){if(!l.empty())gDead.insert(l);l.clear();}else if(c!='\r')l+=c;}}
static void deadSave(){string o;for(auto&x:gDead)o+=x+"\n";writeF(W(gDir)+L"\\removed.lst",o.data(),o.size());}
static bool isDead(const lt::info_hash_t&h){for(auto&k:keysOf(h))if(gDead.count(k))return true;return false;}
static void purgeResume(const std::vector<string>&keys){
  WIN32_FIND_DATAW fd;HANDLE fh=FindFirstFileW((W(gDir)+L"\\*.resume").c_str(),&fd);if(fh==INVALID_HANDLE_VALUE)return;
  do{std::wstring p=W(gDir)+L"\\"+fd.cFileName;std::vector<char>b;if(!readF(p,b))continue;lt::error_code ec;auto a=lt::read_resume_data(lt::span<const char>(b.data(),b.size()),ec);if(ec)continue;
    lt::info_hash_t ih=a.info_hashes;if(a.ti)ih=a.ti->info_hashes();bool hit=false;for(auto&k:keysOf(ih))for(auto&w:keys)if(k==w)hit=true;if(hit)DeleteFileW(p.c_str());}while(FindNextFileW(fh,&fd));FindClose(fh);}
static void saveAll(){for(auto&kv:[]{std::lock_guard<std::mutex>l(gM);return gH;}()){auto&h=kv.second;if(h.is_valid()&&h.status().has_metadata)h.save_resume_data(lt::torrent_handle::save_info_dict|lt::torrent_handle::only_if_modified);}}
static void alerts(){
  int tick=0;
  while(gRun){
    std::vector<lt::alert*>v;gS->pop_alerts(&v);
    for(auto a:v){
      if(auto r=lt::alert_cast<lt::save_resume_data_alert>(a)){
        auto buf=lt::write_resume_data_buf(r->params);string id=hex(r->handle.info_hashes().get_best());
        if(!gone(id))writeF(W(gDir)+L"\\"+W(id)+L".resume",buf.data(),buf.size());
      }else if(auto ck=lt::alert_cast<lt::torrent_checked_alert>(a)){
        string id=hex(ck->handle.info_hashes().get_best());bool mine=false;{std::lock_guard<std::mutex>l(gM);mine=gRecheck.erase(id)>0;}
        if(mine&&ck->handle.status().is_finished){ck->handle.unset_flags(lt::torrent_flags::auto_managed);ck->handle.pause();ck->handle.save_resume_data(lt::torrent_handle::save_info_dict);}
      }else if(auto su=lt::alert_cast<lt::state_update_alert>(a)){
        std::lock_guard<std::mutex>l(gM);for(auto&st:su->status)gStat[hex(st.info_hashes.get_best())]=st;
      }else if(auto m=lt::alert_cast<lt::metadata_received_alert>(a)){
        m->handle.save_resume_data(lt::torrent_handle::save_info_dict);
      }else if(auto f=lt::alert_cast<lt::torrent_finished_alert>(a)){
        f->handle.unset_flags(lt::torrent_flags::auto_managed);f->handle.pause();f->handle.save_resume_data(lt::torrent_handle::save_info_dict);
      }else if(auto d=lt::alert_cast<lt::torrent_removed_alert>(a)){
        string id=hex(d->info_hashes.get_best());DeleteFileW((W(gDir)+L"\\"+W(id)+L".resume").c_str());
        std::lock_guard<std::mutex>l(gM);gH.erase(id);gStat.erase(id);
      }
    }
    if(tick%20==0){bool busy=false;{std::lock_guard<std::mutex>l(gM);for(auto&kv:gStat)if(state(kv.second)=="active")busy=true;}SetThreadExecutionState(busy?(ES_CONTINUOUS|ES_SYSTEM_REQUIRED):ES_CONTINUOUS);}
    Sleep(250);
    if(tick%2==0)gS->post_torrent_updates();
    if(++tick%20==0)saveAll();
  }
}
static std::map<string,std::vector<lt::download_priority_t>>gPrio;
static std::vector<lt::download_priority_t>prioOf(const lt::torrent_handle&h){
  auto ti=h.torrent_file();string id=hex(h.info_hashes().get_best());auto q=gPrio.find(id);if(q!=gPrio.end())return q->second;
  auto v=h.get_file_priorities();if(ti)v.resize(ti->files().num_files(),lt::default_priority);return v;}
static string info(const lt::torrent_handle&h){
  lt::torrent_status st;{std::lock_guard<std::mutex>l(gM);auto q=gStat.find(hex(h.info_hashes().get_best()));if(q!=gStat.end())st=q->second;else st=h.status();}std::ostringstream o;string base=st.save_path;
  o<<"{\"status\":\""<<state(st)<<"\",\"totalLength\":\""<<st.total_wanted<<"\",\"completedLength\":\""<<st.total_wanted_done
   <<"\",\"downloadSpeed\":\""<<st.download_payload_rate<<"\",\"uploadSpeed\":\""<<st.upload_payload_rate<<"\",\"numSeeders\":\""<<st.num_seeds<<"\",\"connections\":\""<<st.num_peers
   <<"\",\"dir\":\""<<esc(base)<<"\",\"bittorrent\":{\"info\":{\"name\":\""<<esc(st.name)<<"\"}},\"files\":[";
  auto ti=h.torrent_file();
  if(ti){std::vector<int64_t>prog;h.file_progress(prog);auto pr=prioOf(h);auto&fs=ti->files();
    for(int i=0;i<fs.num_files();i++){lt::file_index_t fi(i);if(i)o<<",";o<<"{\"path\":\""<<esc(base+"/"+fs.file_path(fi))<<"\",\"length\":\""<<fs.file_size(fi)<<"\",\"completedLength\":\""<<(i<(int)prog.size()?prog[i]:0)<<"\",\"priority\":\""<<(i<(int)pr.size()?(int)static_cast<std::uint8_t>(pr[i]):4)<<"\"}";}}
  o<<"]}";
  return o.str();
}
static lt::torrent_handle find(const string&id){std::lock_guard<std::mutex>l(gM);auto i=gH.find(id);return i==gH.end()?lt::torrent_handle():i->second;}
static std::vector<string>split(const string&s){std::vector<string>f;size_t a=0;for(;;){size_t b=s.find('\t',a);if(b==string::npos){f.push_back(s.substr(a));break;}f.push_back(s.substr(a,b-a));a=b+1;}return f;}
static string cmd(const string&line){
  auto f=split(line);if(f.empty())return "ERR empty";const string&c=f[0];
  try{
  if(c=="list"){string o="[";bool first=true;std::vector<lt::torrent_status>ss;{std::lock_guard<std::mutex>l(gM);for(auto&kv:gStat)if(gH.count(kv.first))ss.push_back(kv.second);}
    for(auto&st:ss){if(!first)o+=",";first=false;o+=brief(st);}return o+"]";}
  if((c=="add_file"||c=="add_magnet")&&f.size()>=3){
    lt::add_torrent_params p;lt::error_code ec;
    if(c=="add_file"){std::vector<char>b;if(!readF(W(f[1]),b))return "ERR read";p.ti=std::make_shared<lt::torrent_info>(b.data(),(int)b.size(),ec);if(ec)return "ERR "+ec.message();}
    else{lt::parse_magnet_uri(f[1],p,ec);if(ec)return "ERR "+ec.message();}
    p.save_path=f[2];addTrackers(p);p.flags|=lt::torrent_flags::auto_managed;p.flags&=~lt::torrent_flags::paused;
    lt::sha1_hash ih=p.ti?p.ti->info_hashes().get_best():p.info_hashes.get_best();
    if(find(hex(ih)).is_valid())return "DUP "+hex(ih);
    {auto keys=keysOf(p.ti?p.ti->info_hashes():p.info_hashes);keys.push_back(hex(ih));{std::lock_guard<std::mutex>l(gGM);for(auto&k:keys){gDead.erase(k);gGone.erase(k);}}deadSave();}
    auto h=gS->add_torrent(p,ec);if(ec)return "ERR "+ec.message();remember(h);{std::lock_guard<std::mutex>lg_(gGM);gGone.erase(hex(h.info_hashes().get_best()));}h.save_resume_data(lt::torrent_handle::save_info_dict);return "OK "+hex(ih);}
  if(f.size()>=2&&(c=="pause"||c=="resume"||c=="remove"||c=="info")){
    auto h=find(f[1]);if(!h.is_valid())return "ERR none";
    if(c=="pause"){h.unset_flags(lt::torrent_flags::auto_managed);h.pause();h.save_resume_data(lt::torrent_handle::save_info_dict);gS->post_torrent_updates();return "OK";}
    if(c=="resume"){h.clear_error();h.set_flags(lt::torrent_flags::auto_managed);h.resume();gS->post_torrent_updates();return "OK";}
    if(c=="info")return info(h);
    {std::string id=hex(h.info_hashes().get_best());auto keys=keysOf(h.info_hashes());if(auto ti=h.torrent_file())for(auto&k:keysOf(ti->info_hashes()))keys.push_back(k);keys.push_back(id);keys.push_back(f[1]);gPrio.erase(id);for(auto&k:keys)gDead.insert(k);deadSave();{std::lock_guard<std::mutex>l(gGM);for(auto&k:keys)gGone.insert(k);}purgeResume(keys);{std::lock_guard<std::mutex>l(gM);gH.erase(f[1]);}DeleteFileW((W(gDir)+L"\\"+W(id)+L".resume").c_str());}
    gS->remove_torrent(h,(f.size()>=3&&f[2]=="1")?lt::session::delete_files:lt::remove_flags_t{});return "OK";}
  if(c=="prios"&&f.size()>=4){auto h=find(f[1]);if(!h.is_valid())return "ERR none";auto v=prioOf(h);int pr=atoi(f[2].c_str());bool was=h.status().is_finished;
    std::istringstream in(f[3]);string n;while(std::getline(in,n,',')){int i=atoi(n.c_str());if(i>=0&&i<(int)v.size())v[i]=lt::download_priority_t((uint8_t)pr);}
    gPrio[hex(h.info_hashes().get_best())]=v;h.prioritize_files(v);
    if(pr>0&&was){h.clear_error();h.set_flags(lt::torrent_flags::auto_managed);h.resume();}
    h.save_resume_data(lt::torrent_handle::save_info_dict);gS->post_torrent_updates();return "OK";}
  if(c=="stream"&&f.size()>=3){auto h=find(f[1]);if(!h.is_valid())return "ERR none";
    h.set_flags(lt::torrent_flags::sequential_download);{auto v=prioOf(h);int i=atoi(f[2].c_str());if(i>=0&&i<(int)v.size()){v[i]=lt::download_priority_t(7);gPrio[hex(h.info_hashes().get_best())]=v;h.prioritize_files(v);}}
    if(!h.status().is_finished){h.set_flags(lt::torrent_flags::auto_managed);h.resume();}gS->post_torrent_updates();return "OK";}
  if(c=="ready"&&f.size()>=3){auto h=find(f[1]);if(!h.is_valid())return "ERR none";auto ti=h.torrent_file();if(!ti)return "OK 0 1";
    int i=atoi(f[2].c_str());auto const&fs=ti->files();if(i<0||i>=fs.num_files())return "ERR file";
    std::int64_t off=fs.file_offset(lt::file_index_t(i)),size=fs.file_size(lt::file_index_t(i));int pl=ti->piece_length();if(size<=0||pl<=0)return "ERR file";
    std::int64_t head=std::min<std::int64_t>(size,std::max<std::int64_t>(16<<20,std::min<std::int64_t>(size/50,48<<20))),tail=std::min<std::int64_t>(size,4<<20);
    int a=(int)(off/pl),b=(int)((off+head-1)/pl),c2=(int)((off+size-tail)/pl),d=(int)((off+size-1)/pl),need=0,have=0;
    bool seed=h.status().is_seeding;
    auto look=[&](int p,int ms){need++;if(seed||h.have_piece(lt::piece_index_t(p)))have++;else h.set_piece_deadline(lt::piece_index_t(p),ms);};
    for(int p=a;p<=b;p++)look(p,500+(p-a)*40);for(int p=std::max(c2,b+1);p<=d;p++)look(p,800);
    return "OK "+std::to_string(have)+" "+std::to_string(need);}
  if(c=="recheck"&&f.size()>=2){auto h=find(f[1]);if(!h.is_valid())return "ERR none";{std::lock_guard<std::mutex>l(gM);gRecheck.insert(f[1]);}
    h.clear_error();h.set_flags(lt::torrent_flags::auto_managed);h.resume();h.force_recheck();gS->post_torrent_updates();return "OK";}
  if(c=="limit"&&f.size()>=3){lt::settings_pack sp;sp.set_int(lt::settings_pack::download_rate_limit,atoi(f[1].c_str()));sp.set_int(lt::settings_pack::upload_rate_limit,atoi(f[2].c_str()));gS->apply_settings(sp);return "OK";}
  if(c=="ping")return "OK";
  }catch(std::exception&e){return string("ERR ")+e.what();}
  return "ERR unknown";
}
int wmain(int argc,wchar_t**argv){
  if(argc<2)return 2;gDir=U(argv[1]);CreateDirectoryW(argv[1],0);gTrFile=std::wstring(argv[1])+L"\\trackers.txt";
  lt::settings_pack sp;
  sp.set_str(lt::settings_pack::user_agent,"VTorrent/1.0");sp.set_str(lt::settings_pack::peer_fingerprint,"-VT0100-");
  sp.set_str(lt::settings_pack::listen_interfaces,"0.0.0.0:6881,[::]:6881");
  sp.set_str(lt::settings_pack::dht_bootstrap_nodes,"router.bittorrent.com:6881,router.utorrent.com:6881,dht.transmissionbt.com:6881,dht.libtorrent.org:25401");
  sp.set_int(lt::settings_pack::active_downloads,3);sp.set_int(lt::settings_pack::active_seeds,0);sp.set_int(lt::settings_pack::active_limit,50);
  sp.set_int(lt::settings_pack::connections_limit,600);sp.set_int(lt::settings_pack::connection_speed,120);sp.set_int(lt::settings_pack::torrent_connect_boost,200);
  sp.set_int(lt::settings_pack::max_out_request_queue,4000);sp.set_int(lt::settings_pack::max_allowed_in_request_queue,2000);
  sp.set_int(lt::settings_pack::request_timeout,30);sp.set_int(lt::settings_pack::peer_connect_timeout,10);sp.set_int(lt::settings_pack::request_queue_time,3);sp.set_int(lt::settings_pack::peer_turnover,6);sp.set_int(lt::settings_pack::peer_turnover_interval,120);sp.set_int(lt::settings_pack::file_pool_size,200);sp.set_int(lt::settings_pack::min_reconnect_time,5);
  sp.set_int(lt::settings_pack::max_peerlist_size,12000);sp.set_int(lt::settings_pack::max_failcount,6);
  sp.set_int(lt::settings_pack::mixed_mode_algorithm,lt::settings_pack::prefer_tcp);
  sp.set_int(lt::settings_pack::send_socket_buffer_size,1<<20);sp.set_int(lt::settings_pack::recv_socket_buffer_size,4<<20);
  sp.set_int(lt::settings_pack::max_queued_disk_bytes,128<<20);sp.set_int(lt::settings_pack::aio_threads,16);sp.set_int(lt::settings_pack::hashing_threads,4);sp.set_bool(lt::settings_pack::piece_extent_affinity,true);
  sp.set_int(lt::settings_pack::unchoke_slots_limit,8);sp.set_int(lt::settings_pack::max_suggest_pieces,16);sp.set_int(lt::settings_pack::inactivity_timeout,120);sp.set_int(lt::settings_pack::tick_interval,100);sp.set_bool(lt::settings_pack::strict_end_game_mode,false);
  sp.set_bool(lt::settings_pack::announce_to_all_trackers,true);sp.set_bool(lt::settings_pack::announce_to_all_tiers,true);
  sp.set_int(lt::settings_pack::alert_mask,lt::alert_category::status|lt::alert_category::storage|lt::alert_category::error);
  std::wstring dhtFile=std::wstring(argv[1])+L"\\dht.state";
  lt::session_params par;{std::vector<char>b;if(readF(dhtFile,b)&&!b.empty()){try{par.dht_state=lt::read_session_params(lt::span<const char>(b.data(),b.size()),lt::session_handle::save_dht_state).dht_state;}catch(std::exception&){}}}
  par.settings=sp;lt::session ses(std::move(par));gS=&ses;
  {struct{ULONG v,c,s;}pt={1,0x1,0};typedef BOOL(WINAPI*F)(HANDLE,int,void*,DWORD);F f=(F)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"SetProcessInformation");if(f)f(GetCurrentProcess(),4,&pt,sizeof pt);}
  deadLoad();
  WIN32_FIND_DATAW fd;HANDLE fh=FindFirstFileW((std::wstring(argv[1])+L"\\*.resume").c_str(),&fd);
  if(fh!=INVALID_HANDLE_VALUE){do{std::vector<char>b;if(!readF(std::wstring(argv[1])+L"\\"+fd.cFileName,b))continue;lt::error_code ec;
      lt::add_torrent_params p=lt::read_resume_data(lt::span<const char>(b.data(),b.size()),ec);if(ec)continue;{lt::info_hash_t ih=p.info_hashes;if(p.ti)ih=p.ti->info_hashes();if(isDead(ih)){DeleteFileW((std::wstring(argv[1])+L"\\"+fd.cFileName).c_str());continue;}}addTrackers(p);
      lt::error_code e2;try{auto h=ses.add_torrent(p,e2);if(!e2&&h.is_valid()){remember(h);std::lock_guard<std::mutex>lg_(gGM);gGone.erase(hex(h.info_hashes().get_best()));}}catch(std::exception&){}}while(FindNextFileW(fh,&fd));FindClose(fh);}
  std::thread al(alerts);
  std::cout.setf(std::ios::unitbuf);string line;
  while(std::getline(std::cin,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line=="quit")break;std::cout<<cmd(line)<<"\n";}
  gRun=false;al.join();
  {auto buf=lt::write_session_params_buf(ses.session_state(lt::session_handle::save_dht_state),lt::session_handle::save_dht_state);writeF(dhtFile,buf.data(),buf.size());}
  {std::vector<lt::torrent_handle>hs;{std::lock_guard<std::mutex>l(gM);for(auto&kv:gH)hs.push_back(kv.second);}
   int want=0;for(auto&h:hs)if(h.is_valid()&&h.status().has_metadata){h.save_resume_data(lt::torrent_handle::save_info_dict);want++;}
   auto until=lt::clock_type::now()+lt::seconds(5);
   for(int i=0;i<want&&lt::clock_type::now()<until;){std::vector<lt::alert*>v;ses.wait_for_alert(lt::milliseconds(300));ses.pop_alerts(&v);
     for(auto a:v)if(auto r=lt::alert_cast<lt::save_resume_data_alert>(a)){auto buf=lt::write_resume_data_buf(r->params);if(!gone(hex(r->handle.info_hashes().get_best())))writeF(W(gDir)+L"\\"+W(hex(r->handle.info_hashes().get_best()))+L".resume",buf.data(),buf.size());i++;}
     else if(lt::alert_cast<lt::save_resume_data_failed_alert>(a))i++;}}
  return 0;
}

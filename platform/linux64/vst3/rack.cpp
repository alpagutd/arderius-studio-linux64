#include "rack.h"
#include "catalog.h"
extern "C" {
#include "../../../studio-preview/media-workspace-next/media/core/media.h"
}
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iomanip>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sstream>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
namespace ard_vst3 {
static std::string worker(){
    if(const char *p=std::getenv("ARDERIUS_VST3_WORKER"))if(*p)return p;
    char p[4096];ssize_t n=readlink("/proc/self/exe",p,sizeof p-1);if(n<=0)return {};
    p[n]=0;std::string s(p);return s.substr(0,s.find_last_of('/')+1)+"arderius-vst3-worker";
}
static bool validCid(const std::string &s){return s.size()==32&&s.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos;}
static bool printable(const std::string &s,size_t max){return !s.empty()&&s.size()<=max&&s.find_first_of("\r\n\0",0,3)==std::string::npos;}
static bool editable(const Param &p){return !(p.flags&((1u<<1)|(1u<<4)));}
bool Client::transfer(void *buf,size_t n,bool sending,int timeout){
    auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(timeout);
    auto *b=static_cast<unsigned char*>(buf);
    while(n){
        auto left=std::chrono::duration_cast<std::chrono::milliseconds>(until-std::chrono::steady_clock::now()).count();
        if(left<=0){error="VST3 worker timed out";return false;}
        pollfd p{fd,static_cast<short>(sending?POLLOUT:POLLIN),0};int r=poll(&p,1,static_cast<int>(left));
        if(r<0&&errno==EINTR)continue;if(r<=0){error=r==0?"VST3 worker timed out":"VST3 worker poll failed";return false;}
        ssize_t k=sending?send(fd,b,n,MSG_DONTWAIT|MSG_NOSIGNAL):recv(fd,b,n,MSG_DONTWAIT);
        if(k<0&&(errno==EAGAIN||errno==EINTR))continue;
        if(k<=0){error="VST3 worker exited or disconnected";return false;}b+=k;n-=static_cast<size_t>(k);
    }return true;
}
void Client::close(){
    if(fd>=0){shutdown(fd,SHUT_RDWR);::close(fd);fd=-1;}
    if(pid>=0){
        for(unsigned i=0;i<20;i++){int status;pid_t r=waitpid(pid,&status,WNOHANG);if(r==pid||(r<0&&errno==ECHILD)){pid=-1;return;}if(r<0&&errno!=EINTR)break;const timespec dt{0,5000000};nanosleep(&dt,nullptr);}
        kill(pid,SIGKILL);while(waitpid(pid,nullptr,0)<0&&errno==EINTR){}pid=-1;
    }
}
bool Client::open(const std::string &module,const std::string &cid){
    close();meta={};params.clear();error.clear();
    if(!nativeModule(module)||(!cid.empty()&&!validCid(cid))){error="Invalid native VST3 module or class ID";return false;}
    std::string exe=worker();if(exe.empty()||access(exe.c_str(),X_OK)){error="Optional arderius-vst3-worker is not installed";return false;}
    int sock[2];if(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,sock)){error="Cannot create VST3 worker socket";return false;}
    constexpr int channel=7;
    posix_spawn_file_actions_t a;int rc=posix_spawn_file_actions_init(&a);
    if(rc){::close(sock[0]);::close(sock[1]);error="Cannot prepare worker";return false;}
    rc=posix_spawn_file_actions_addclose(&a,sock[0]);
    if(!rc)rc=posix_spawn_file_actions_adddup2(&a,sock[1],channel);
    if(!rc&&sock[1]!=channel)rc=posix_spawn_file_actions_addclose(&a,sock[1]);
    if(!rc)rc=posix_spawn_file_actions_addopen(&a,STDOUT_FILENO,"/dev/null",O_WRONLY,0);
    if(!rc)rc=posix_spawn_file_actions_addopen(&a,STDERR_FILENO,"/dev/null",O_WRONLY,0);
    char ch[]="7";char *args[]={const_cast<char*>(exe.c_str()),ch,const_cast<char*>(module.c_str()),const_cast<char*>(cid.c_str()),nullptr};
    pid_t child=-1;if(!rc)rc=posix_spawn(&child,exe.c_str(),&a,nullptr,args,environ);
    posix_spawn_file_actions_destroy(&a);::close(sock[1]);
    if(rc){::close(sock[0]);error="Cannot launch VST3 worker";return false;}
    fd=sock[0];pid=child;
    if(!transfer(&meta,sizeof meta,false,2500)){close();return false;}
    if(meta.tag!=magic||!std::memchr(meta.error,0,sizeof meta.error)||!std::memchr(meta.cid,0,sizeof meta.cid)||!std::memchr(meta.name,0,sizeof meta.name)||meta.count>param_max){error="Invalid worker metadata";close();return false;}
    if(!meta.ok){error=meta.error;close();return false;}
    if(!validCid(meta.cid)){error="Invalid worker class ID";close();return false;}
    params.resize(meta.count);
    if(!params.empty()&&!transfer(params.data(),params.size()*sizeof(Param),false,1500)){close();return false;}
    for(const auto &p:params)if(!std::memchr(p.name,0,sizeof p.name)||!std::isfinite(p.value)||p.value<0||p.value>1){error="Invalid worker parameter metadata";close();return false;}
    return true;
}
bool Client::parameter(uint32_t id,double value){
    Request q{};q.op=Parameter;q.id=id;q.value=value;uint32_t ok=0;
    if(!transfer(&q,sizeof q,true,250)||!transfer(&ok,sizeof ok,false,250)||ok!=1){if(error.empty())error="Parameter rejected by VST3";close();return false;}return true;
}
bool Client::process(uint64_t at,unsigned n,double *s){
    if(!n||n>block_max||!s)return false;
    float pcm[block_max*2];for(unsigned i=0;i<n*2;i++)pcm[i]=static_cast<float>(s[i]/32768.0);
    Request q{};q.op=Process;q.frames=n;q.at=at;size_t len=n*2*sizeof(float);uint32_t ok=0;
    if(!transfer(&q,sizeof q,true,35)||!transfer(pcm,len,true,35)||!transfer(&ok,sizeof ok,false,35)||ok!=1||!transfer(pcm,len,false,35)){if(error.empty())error="VST3 processing rejected";close();return false;}
    for(unsigned i=0;i<n*2;i++)if(!std::isfinite(pcm[i])){error="Non-finite plug-in output";close();return false;}
    for(unsigned i=0;i<n*2;i++)s[i]=static_cast<double>(pcm[i])*32768.0;return true;
}
bool Rack::add(unsigned bus,const std::string &module,const std::string &cid,std::string &error){
    if(!bus||bus>AR_MIX_STRIPS){error="Invalid mixer channel";return false;}
    char *real=realpath(module.c_str(),nullptr);if(!real){error="VST3 module not found";return false;}
    std::string file(real);free(real);Client c;if(!c.open(file,cid)){error=c.error;return false;}
    Slot s;s.bus=bus;s.module=file;s.cid=c.meta.cid;s.name=c.meta.name;s.latency=c.meta.latency;
    for(const auto &p:c.params)s.params.push_back({p,false});
    slots.push_back(std::move(s));dirty=true;return true;
}
bool Rack::set(size_t i,uint32_t id,double val){
    if(i>=slots.size()||!std::isfinite(val)||val<0||val>1)return false;
    for(auto &p:slots[i].params)if(p.info.id==id&&editable(p.info)){
        if(p.info.steps>0)val=std::round(val*p.info.steps)/p.info.steps;p.info.value=val;p.changed=true;dirty=true;return true;
    }return false;
}
bool Rack::remove(size_t i){if(i>=slots.size())return false;slots.erase(slots.begin()+i);dirty=true;return true;}
bool Rack::bypass(size_t i){if(i>=slots.size())return false;slots[i].bypass=!slots[i].bypass;dirty=true;return true;}
bool Rack::move(size_t i,int delta){
    if(i>=slots.size()||(delta!=1&&delta!=-1))return false;int j=static_cast<int>(i)+delta;
    while(j>=0&&static_cast<size_t>(j)<slots.size()&&slots[j].bus!=slots[i].bus)j+=delta;
    if(j<0||static_cast<size_t>(j)>=slots.size())return false;std::swap(slots[i],slots[j]);dirty=true;return true;
}
bool Rack::save(const std::string &name,bool replace){
    std::ostringstream f;f.imbue(std::locale::classic());f<<"ARDVST1 "<<slots.size()<<"\n"<<std::setprecision(17);
    for(const auto &s:slots){
        f<<s.bus<<" "<<s.bypass<<" "<<s.latency<<" "<<std::quoted(s.module)<<" "<<std::quoted(s.cid)<<" "<<std::quoted(s.name)<<" "<<s.params.size()<<"\n";
        for(const auto &p:s.params)f<<p.info.id<<" "<<p.info.flags<<" "<<p.info.steps<<" "<<p.info.value<<" "<<p.changed<<" "<<std::quoted(p.info.name)<<"\n";
    }
    const auto bytes=f.str();ArFile *out=ar_stage_open(name.c_str(),replace);
    if(!out)return false;bool ok=ar_fwrite(bytes.data(),1,bytes.size(),out)==bytes.size();
    if(!ar_stage_finish(out,name.c_str(),ok,replace))return false;path=name;dirty=false;return true;
}
bool Rack::load(const std::string &name){
    uint64_t size=0;if(ar_fs_info(name.c_str(),&size,nullptr)||size>32u*1024u*1024u)return false;
    ArFile *file=ar_fopen(name.c_str(),"rb");if(!file)return false;
    std::string data(static_cast<size_t>(size),'\0');bool ok=ar_fread(size?&data[0]:nullptr,1,data.size(),file)==data.size()&&ar_fgetc(file)==EOF&&!ar_ferror(file);ar_fclose(file);if(!ok)return false;
    std::istringstream f(data);f.imbue(std::locale::classic());std::string header;size_t count;std::vector<Slot> next;
    if(!(f>>header>>count)||header!="ARDVST1"||count>65536)return false;
    for(size_t i=0;i<count;i++){
        Slot s;size_t n;int b;
        if(!(f>>s.bus>>b>>s.latency>>std::quoted(s.module)>>std::quoted(s.cid)>>std::quoted(s.name)>>n)||!s.bus||s.bus>AR_MIX_STRIPS||(b!=0&&b!=1)||!printable(s.module,4096)||s.module.front()!='/'||!validCid(s.cid)||!printable(s.name,127)||n>param_max)return false;
        s.bypass=b;std::vector<uint32_t> ids;
        for(size_t j=0;j<n;j++){
            Setting p;std::string label;int changed;
            if(!(f>>p.info.id>>p.info.flags>>p.info.steps>>p.info.value>>changed>>std::quoted(label))||!std::isfinite(p.info.value)||p.info.value<0||p.info.value>1||(changed!=0&&changed!=1)||label.size()>=sizeof p.info.name||label.find_first_of("\r\n\0",0,3)!=std::string::npos)return false;
            if(changed&&!editable(p.info))return false;
            ids.push_back(p.info.id);p.changed=changed;std::memcpy(p.info.name,label.c_str(),label.size()+1);s.params.push_back(p);
        }
        std::sort(ids.begin(),ids.end());if(std::adjacent_find(ids.begin(),ids.end())!=ids.end())return false;
        next.push_back(std::move(s));
    }
    f>>std::ws;if(!f.eof())return false;slots=std::move(next);path=name;dirty=false;return true;
}
Runtime::Runtime(const Rack &r,bool fail_closed):strict(fail_closed){for(const auto &s:r.slots)if(!s.bypass)entries.push_back({s,nullptr});}
void Runtime::prepare(){
    for(auto &e:entries){try{
        auto c=std::unique_ptr<Client>(new Client);
        bool ok=c->open(e.slot.module,e.slot.cid);
        if(ok)for(const auto &p:e.slot.params)if(p.changed&&!c->parameter(p.info.id,p.info.value)){ok=false;break;}
        if(ok)e.client=std::move(c);else failures++;
    }catch(...){failures++;}}
}
int Runtime::process(unsigned id,uint64_t at,unsigned n,double *s){
    if(strict&&failures.load())return 0;
    for(auto &e:entries)if(e.slot.bus==id&&e.client){bool ok=false;try{ok=e.client->process(at,n,s);}catch(...){}if(!ok){e.client.reset();failures++;}}
    return !strict||!failures.load(); // Live failure bypass; export fails closed.
}
}

#ifndef ARD_VST_RACK_H
#define ARD_VST_RACK_H
#include "wire.h"
#include <string>
#include <vector>
#include <memory>
#include <atomic>
namespace ard_vst3 {
struct Setting {Param info{};bool changed=false;};
struct Slot {unsigned bus=0;bool bypass=false;unsigned latency=0;std::string module,cid,name;std::vector<Setting> params;};
class Client {
    int fd=-1,pid=-1;
    bool transfer(void *,size_t,bool,int timeout_ms);
public:
    Reply meta{};std::vector<Param> params;
    std::string error;
    Client()=default;Client(const Client&)=delete;Client& operator=(const Client&)=delete;
    ~Client(){close();}
    bool open(const std::string &,const std::string &cid);
    bool parameter(uint32_t,double);
    bool process(uint64_t,unsigned,double *);
    void close();
};
class Rack {
public:
    std::vector<Slot> slots;
    bool dirty=false;
    std::string path;
    bool add(unsigned,const std::string &,const std::string &,std::string &error);
    bool set(size_t,uint32_t,double);
    bool remove(size_t);
    bool bypass(size_t);
    bool move(size_t,int);
    bool save(const std::string &,bool replace);
    bool load(const std::string &);
    void clear(){slots.clear();path.clear();dirty=false;}
};
class Runtime {
    struct Entry{Slot slot;std::unique_ptr<Client> client;};
    std::vector<Entry> entries;
    std::atomic<unsigned> failures{0};
    bool strict=false;
public:
    explicit Runtime(const Rack &,bool fail_closed=false);
    void prepare();
    int process(unsigned,uint64_t,unsigned,double *);
    unsigned faults()const{return failures.load();}
    static void prep(void *ctx){static_cast<Runtime*>(ctx)->prepare();}
    static int insert(void *ctx,unsigned id,uint64_t at,unsigned n,double *s){return static_cast<Runtime*>(ctx)->process(id,at,n,s);}
};
}
#endif

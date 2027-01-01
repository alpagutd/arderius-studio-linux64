// Discovery never loads third-party code. Native module inspection is separate.
#include "catalog.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
namespace ard_vst3 {
bool nativeModule(const std::string &path){
    struct stat st{};
    if(stat(path.c_str(),&st)||!S_ISREG(st.st_mode))return false;
    FILE *f=std::fopen(path.c_str(),"rb");if(!f)return false;
    unsigned char e[20]={};bool ok=std::fread(e,1,sizeof e,f)==sizeof e;std::fclose(f);
    // ELF64 little-endian, ET_DYN, EM_X86_64.
    return ok&&!std::memcmp(e,"\177ELF",4)&&e[4]==2&&e[5]==1&&e[6]==1&&e[16]==3&&e[17]==0&&e[18]==62&&e[19]==0;
}
static bool suffix(const std::string &s,const char *ext){
    size_t n=std::strlen(ext);return s.size()>=n&&s.compare(s.size()-n,n,ext)==0;
}
static std::string canonical(const std::string &p){
    char *q=realpath(p.c_str(),nullptr);if(!q)return {};
    std::string s(q);free(q);return s;
}
static std::vector<std::string> names(const std::string &p){
    std::vector<std::string> list;DIR *d=opendir(p.c_str());if(!d)return list;
    while(dirent *e=readdir(d)){if(std::strcmp(e->d_name,".")&&std::strcmp(e->d_name,".."))list.emplace_back(e->d_name);}
    closedir(d);std::sort(list.begin(),list.end());return list;
}
static void visit(const std::string &p,std::set<std::string> &dirs,std::set<std::string> &modules,std::vector<Candidate> &out,bool root=false){
    struct stat st{};
    if(stat(p.c_str(),&st))return;
    std::string key=canonical(p);if(key.empty())return;
    if(suffix(p,".vst3")){
        if(S_ISREG(st.st_mode)&&nativeModule(p)&&modules.insert(key).second)out.push_back({p,key});
        if(S_ISDIR(st.st_mode)){
            const std::string folder=p+"/Contents/x86_64-linux";
            for(const auto &name:names(folder)){
                std::string m=folder+"/"+name;
                if(suffix(name,".so")&&nativeModule(m)){
                    auto resolved=canonical(m);
                    if(!resolved.empty()&&modules.insert(resolved).second)out.push_back({p,resolved});
                }
            }
        }
        return; // Never recurse inside a bundle as if it were another collection.
    }
    if(!S_ISDIR(st.st_mode))return;
    struct stat linkStat{};
    if(!root&&!lstat(p.c_str(),&linkStat)&&S_ISLNK(linkStat.st_mode))return;
    if(!dirs.insert(key).second)return;
    // Allow explicit root and bundle links, not arbitrary nested directory links.
    for(const auto &name:names(p))visit(p+"/"+name,dirs,modules,out);
}
std::vector<Candidate> scan(const std::vector<std::string> &roots){
    std::set<std::string> dirs,modules;std::vector<Candidate> out;
    for(const auto &root:roots)if(!root.empty())visit(root,dirs,modules,out,true);
    return out;
}
std::vector<std::string> defaultRoots(){
    std::vector<std::string> roots;
    const char *home=std::getenv("HOME");if(home&&*home)roots.emplace_back(std::string(home)+"/.vst3");
    roots.insert(roots.end(),{"/usr/lib64/vst3","/usr/lib/vst3","/usr/local/lib64/vst3","/usr/local/lib/vst3"});
    char path[4096];ssize_t n=readlink("/proc/self/exe",path,sizeof path-1);
    if(n>0){path[n]=0;std::string p(path);auto slash=p.find_last_of('/');if(slash!=std::string::npos)roots.emplace_back(p.substr(0,slash)+"/vst3");}
    return roots;
}
}

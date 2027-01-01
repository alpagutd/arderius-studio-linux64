#include "catalog.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
int main(){
    char root[]="/tmp/ard-vst3-XXXXXX";assert(mkdtemp(root));
    std::string r(root),b=r+"/Effect.vst3",bin=b+"/Contents/x86_64-linux",m=bin+"/Effect.so";
    assert(!mkdir(b.c_str(),0700)&&!mkdir((b+"/Contents").c_str(),0700)&&!mkdir(bin.c_str(),0700));
    // An actual Linux ELF file exercises architecture filtering only, not hosting.
    {std::ifstream f("/proc/self/exe",std::ios::binary);std::ofstream o(m,std::ios::binary);o<<f.rdbuf();}
    assert(!symlink(b.c_str(),(r+"/alias.vst3").c_str()));
    assert(!symlink(r.c_str(),(r+"/loop").c_str()));
    {std::ofstream f(r+"/Invalid.vst3");f<<"not an ELF";}
    auto list=ard_vst3::scan({r,r});assert(list.size()==1&&list[0].module==m);
    assert(!ard_vst3::nativeModule(r+"/Invalid.vst3"));
    unlink((r+"/Invalid.vst3").c_str());unlink((r+"/alias.vst3").c_str());unlink((r+"/loop").c_str());
    unlink(m.c_str());rmdir(bin.c_str());rmdir((b+"/Contents").c_str());rmdir(b.c_str());rmdir(r.c_str());
    puts("PASS: native VST3 bundle discovery, non-ELF exclusion, symlink and duplicate isolation");
}

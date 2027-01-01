// Optional SDK-linked factory probe. Runs in its own process, never in the GUI.
#include "pluginterfaces/base/ipluginbase.h"
#include "catalog.h"
#include <dlfcn.h>
#include <cstdio>
#include <cstring>
#include <string>
using namespace Steinberg;
static std::string printable(const char *p,size_t n){
    size_t size=0;while(size<n&&p[size])size++;
    std::string s(p,size);for(char &c:s)if(static_cast<unsigned char>(c)<32||c==127)c=' ';
    return s;
}
int main(int argc,char **argv){
    if(argc!=2||!ard_vst3::nativeModule(argv[1])){std::fprintf(stderr,"Usage: arderius-vst3-probe <native VST3 module.so>\n");return 2;}
    void *module=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!module){std::fprintf(stderr,"%s\n",dlerror());return 1;}
    using Entry=bool(*)(void*);using Exit=bool(*)();using Factory=IPluginFactory*(*)();
    auto entry=reinterpret_cast<Entry>(dlsym(module,"ModuleEntry"));
    auto exitModule=reinterpret_cast<Exit>(dlsym(module,"ModuleExit"));
    auto factoryMethod=reinterpret_cast<Factory>(dlsym(module,"GetPluginFactory"));
    if(!entry||!exitModule||!factoryMethod||!entry(module)){std::fprintf(stderr,"VST3 module entry rejected\n");dlclose(module);return 1;}
    IPluginFactory *factory=factoryMethod();bool ok=factory!=nullptr;
    if(factory){
        PFactoryInfo info{};
        if(factory->getFactoryInfo(&info)==kResultOk)std::printf("Vendor: %s\n",printable(info.vendor,sizeof info.vendor).c_str());
        int32 count=factory->countClasses();if(count<0)ok=false;
        for(int32 i=0;ok&&i<count;i++){
            PClassInfo c{};
            if(factory->getClassInfo(i,&c)!=kResultOk){ok=false;break;}
            std::printf("Class: %s | %s | ",printable(c.name,sizeof c.name).c_str(),printable(c.category,sizeof c.category).c_str());
            for(unsigned char x:c.cid)std::printf("%02X",x);
            std::putchar('\n');
        }
        factory->release();
    }
    if(!exitModule())ok=false;
    dlclose(module);
    return ok?0:1;
}

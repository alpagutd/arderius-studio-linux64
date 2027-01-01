// Minimal headless VST3 effect host. Official MIT interface headers only.
#include "wire.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivsthostapplication.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/ivstmessage.h"
#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <memory>
#include <string>
#include <vector>
#include <unistd.h>
using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace ard_vst3;
static bool same(const TUID a,const TUID b){return !std::memcmp(a,b,16);}
static bool io(int fd,void *p,size_t n,bool wr){
    auto *b=static_cast<unsigned char*>(p);while(n){ssize_t r=wr?write(fd,b,n):read(fd,b,n);if(r<0&&errno==EINTR)continue;if(r<=0)return false;b+=r;n-=static_cast<size_t>(r);}return true;
}
static void ascii(char *dest,size_t n,const TChar *src,size_t cap){
    size_t i=0;for(;i+1<n&&i<cap&&src[i];++i)dest[i]=src[i]>=32&&src[i]<=126?static_cast<char>(src[i]):'?';dest[i]=0;
}
#define STACK_UNKNOWN(T) \
    tresult PLUGIN_API queryInterface(const TUID id,void **out) override {if(!out)return kInvalidArgument;*out=nullptr;if(same(id,INLINE_UID_OF(FUnknown))||same(id,INLINE_UID_OF(T))){*out=static_cast<T*>(this);addRef();return kResultOk;}return kNoInterface;} \
    uint32 PLUGIN_API addRef() override{return 1;} uint32 PLUGIN_API release() override{return 1;}
struct Host final:IHostApplication{
    STACK_UNKNOWN(IHostApplication)
    tresult PLUGIN_API getName(String128 n)override{const char *name="Arderius Studio";for(size_t i=0;i<=std::strlen(name);i++)n[i]=name[i];return kResultOk;}
    tresult PLUGIN_API createInstance(TUID,TUID,void **o)override{if(o)*o=nullptr;return kNoInterface;}
};
struct Handler final:IComponentHandler{
    STACK_UNKNOWN(IComponentHandler)
    tresult PLUGIN_API beginEdit(ParamID)override{return kResultOk;}
    tresult PLUGIN_API performEdit(ParamID,ParamValue)override{return kResultOk;}
    tresult PLUGIN_API endEdit(ParamID)override{return kResultOk;}
    tresult PLUGIN_API restartComponent(int32)override{return kNotImplemented;}
};
struct State final:IBStream {
    STACK_UNKNOWN(IBStream)
    std::vector<char> data;size_t pos=0;
    tresult PLUGIN_API read(void *b,int32 n,int32 *done)override{if(n<0||(!b&&n))return kInvalidArgument;size_t k=std::min(static_cast<size_t>(n),pos<data.size()?data.size()-pos:0);if(k)std::memcpy(b,data.data()+pos,k);pos+=k;if(done)*done=k;return k==static_cast<size_t>(n)?kResultOk:kResultFalse;}
    tresult PLUGIN_API write(void *b,int32 n,int32 *done)override{if(n<0||(!b&&n)||pos>64u*1024u*1024u-static_cast<size_t>(std::min(n,64*1024*1024))||n>64*1024*1024)return kInvalidArgument;size_t end=pos+static_cast<size_t>(n);try{if(end>data.size())data.resize(end);}catch(...){return kOutOfMemory;}if(n)std::memcpy(data.data()+pos,b,n);pos=end;if(done)*done=n;return kResultOk;}
    tresult PLUGIN_API seek(int64 offset,int32 mode,int64 *result)override{int64 base=mode==kIBSeekSet?0:mode==kIBSeekCur?static_cast<int64>(pos):mode==kIBSeekEnd?static_cast<int64>(data.size()):-1;if(base<0||offset< -base||offset>64*1024*1024-base)return kInvalidArgument;pos=base+offset;if(result)*result=pos;return kResultOk;}
    tresult PLUGIN_API tell(int64 *p)override{if(!p)return kInvalidArgument;*p=pos;return kResultOk;}
};
struct Queue final:IParamValueQueue{
    STACK_UNKNOWN(IParamValueQueue)
    ParamID id;std::vector<std::pair<int32,ParamValue>> points;
    explicit Queue(ParamID p):id(p){}
    ParamID PLUGIN_API getParameterId()override{return id;}
    int32 PLUGIN_API getPointCount()override{return static_cast<int32>(points.size());}
    tresult PLUGIN_API getPoint(int32 i,int32 &offset,ParamValue &value)override{if(i<0||static_cast<size_t>(i)>=points.size())return kInvalidArgument;offset=points[i].first;value=points[i].second;return kResultOk;}
    tresult PLUGIN_API addPoint(int32 offset,ParamValue value,int32 &i)override{if(offset<0||offset>=static_cast<int32>(block_max)||!std::isfinite(value)||points.size()>=block_max)return kInvalidArgument;i=static_cast<int32>(points.size());points.emplace_back(offset,value);return kResultOk;}
};
struct Changes final:IParameterChanges{
    STACK_UNKNOWN(IParameterChanges)
    std::vector<std::unique_ptr<Queue>> queues;
    int32 PLUGIN_API getParameterCount()override{return static_cast<int32>(queues.size());}
    IParamValueQueue *PLUGIN_API getParameterData(int32 i)override{return i>=0&&static_cast<size_t>(i)<queues.size()?queues[i].get():nullptr;}
    IParamValueQueue *PLUGIN_API addParameterData(const ParamID &id,int32 &i)override{
        for(size_t k=0;k<queues.size();k++)if(queues[k]->id==id){i=static_cast<int32>(k);return queues[k].get();}
        if(queues.size()>=param_max)return nullptr;
        i=static_cast<int32>(queues.size());queues.emplace_back(new Queue(id));return queues.back().get();
    }
};
struct Effect {
    Host host;Handler handler;void *module=nullptr;bool entered=false,initialized=false,controllerInit=false,active=false,processing=false,connectedA=false,connectedB=false;
    bool(*exitModule)()=nullptr;IPluginFactory *factory=nullptr;IComponent *component=nullptr;IAudioProcessor *processor=nullptr;IEditController *controller=nullptr;
    IConnectionPoint *cp=nullptr,*ep=nullptr;
    Reply meta{};std::vector<Param> params;Changes pending;
    Effect(){meta.tag=magic;}
    ~Effect(){
        if(processing)processor->setProcessing(false);
        if(active)component->setActive(false);
        if(connectedA)cp->disconnect(ep);if(connectedB)ep->disconnect(cp);
        if(cp)cp->release();if(ep)ep->release();
        if(controller){controller->setComponentHandler(nullptr);if(controllerInit)controller->terminate();controller->release();}
        if(processor)processor->release();
        if(component){if(initialized)component->terminate();component->release();}
        if(factory)factory->release();if(entered&&exitModule)exitModule();if(module)dlclose(module);
    }
    bool fail(const char *s){std::snprintf(meta.error,sizeof meta.error,"%s",s);return false;}
    bool load(const char *path,const char *cid){
        module=dlopen(path,RTLD_NOW|RTLD_LOCAL);if(!module)return fail(dlerror());
        auto entry=reinterpret_cast<bool(*)(void*)>(dlsym(module,"ModuleEntry"));exitModule=reinterpret_cast<bool(*)()>(dlsym(module,"ModuleExit"));
        auto get=reinterpret_cast<IPluginFactory*(*)()>(dlsym(module,"GetPluginFactory"));
        if(!entry||!exitModule||!get||!entry(module))return fail("VST3 module entry rejected");
        entered=true;factory=get();if(!factory)return fail("VST3 factory unavailable");
        IPluginFactory3 *f3=nullptr;if(factory->queryInterface(INLINE_UID_OF(IPluginFactory3),reinterpret_cast<void**>(&f3))==kResultOk&&f3){f3->setHostContext(&host);f3->release();}
        PClassInfo found{};bool picked=false;int32 count=factory->countClasses();
        for(int32 i=0;i<count&&i<65536;i++){
            PClassInfo info{};if(factory->getClassInfo(i,&info)!=kResultOk||std::strncmp(info.category,kVstAudioEffectClass,sizeof info.category))continue;
            char hex[33];for(unsigned j=0;j<16;j++)std::snprintf(hex+j*2,3,"%02X",static_cast<unsigned char>(info.cid[j]));
            if(*cid&&strcasecmp(cid,hex))continue;
            found=info;std::memcpy(meta.cid,hex,33);std::snprintf(meta.name,sizeof meta.name,"%.*s",static_cast<int>(sizeof found.name),found.name);picked=true;break;
        }
        if(!picked)return fail("Audio effect class not found; inspect the factory class ID");
        if(factory->createInstance(found.cid,INLINE_UID_OF(IComponent),reinterpret_cast<void**>(&component))!=kResultOk||!component)return fail("Cannot create VST3 component");
        if(component->initialize(&host)!=kResultOk)return fail("VST3 component initialization failed");initialized=true;
        if(component->queryInterface(INLINE_UID_OF(IAudioProcessor),reinterpret_cast<void**>(&processor))!=kResultOk||!processor)return fail("No audio processor interface");
        if(component->getBusCount(kAudio,kInput)!=1||component->getBusCount(kAudio,kOutput)!=1)return fail("This host currently requires one audio input and one output bus");
        SpeakerArrangement stereo=SpeakerArr::kStereo,in=stereo,out=stereo;
        auto arranged=processor->setBusArrangements(&in,1,&out,1);
        if(arranged!=kResultOk){if(processor->getBusArrangement(kInput,0,in)!=kResultOk||processor->getBusArrangement(kOutput,0,out)!=kResultOk||in!=stereo||out!=stereo)return fail("Stereo bus arrangement unavailable");}
        BusInfo bi{},bo{};if(component->getBusInfo(kAudio,kInput,0,bi)!=kResultOk||component->getBusInfo(kAudio,kOutput,0,bo)!=kResultOk||bi.channelCount!=2||bo.channelCount!=2)return fail("Stereo 2-in / 2-out effect required");
        if(processor->canProcessSampleSize(kSample32)!=kResultTrue)return fail("32-bit float audio unsupported");
        if(component->queryInterface(INLINE_UID_OF(IEditController),reinterpret_cast<void**>(&controller))!=kResultOk){
            controller=nullptr;TUID c{};
            if(component->getControllerClassId(c)==kResultOk&&factory->createInstance(c,INLINE_UID_OF(IEditController),reinterpret_cast<void**>(&controller))==kResultOk&&controller){
                if(controller->initialize(&host)!=kResultOk){controller->release();controller=nullptr;}else controllerInit=true;
            }
        }
        if(controller){
            controller->setComponentHandler(&handler);
            if(controllerInit){
                component->queryInterface(INLINE_UID_OF(IConnectionPoint),reinterpret_cast<void**>(&cp));
                controller->queryInterface(INLINE_UID_OF(IConnectionPoint),reinterpret_cast<void**>(&ep));
                if(cp&&ep){connectedA=cp->connect(ep)==kResultOk;connectedB=ep->connect(cp)==kResultOk;}
                State state;if(component->getState(&state)==kResultOk){state.pos=0;controller->setComponentState(&state);}
            }
            int32 n=controller->getParameterCount();if(n<0||static_cast<uint32_t>(n)>param_max)return fail("Invalid parameter count");
            for(int32 i=0;i<n;i++){
                ParameterInfo info{};if(controller->getParameterInfo(i,info)!=kResultOk)continue;
                Param p{};p.id=info.id;p.flags=info.flags;p.steps=info.stepCount;p.value=controller->getParamNormalized(info.id);
                if(!std::isfinite(p.value)||p.value<0||p.value>1)p.value=std::min(1.0,std::max(0.0,info.defaultNormalizedValue));
                ascii(p.name,sizeof p.name,info.title,128);params.push_back(p);
            }
        }
        ProcessSetup setup{};setup.processMode=kRealtime;setup.symbolicSampleSize=kSample32;setup.sampleRate=48000;setup.maxSamplesPerBlock=block_max;
        if(component->activateBus(kAudio,kInput,0,true)!=kResultOk||component->activateBus(kAudio,kOutput,0,true)!=kResultOk)return fail("Cannot activate stereo buses");
        if(processor->setupProcessing(setup)!=kResultOk)return fail("VST3 processing setup rejected");
        if(component->setActive(true)!=kResultOk)return fail("Cannot activate VST3 component");active=true;
        auto pr=processor->setProcessing(true);if(pr!=kResultOk&&pr!=kNotImplemented)return fail("Cannot start VST3 processor");processing=true;
        meta.latency=processor->getLatencySamples();meta.count=static_cast<uint32_t>(params.size());meta.ok=1;return true;
    }
    bool parameter(uint32_t id,double value){
        if(!controller||!std::isfinite(value)||value<0||value>1)return false;
        auto p=std::find_if(params.begin(),params.end(),[&](const Param &x){return x.id==id;});
        if(p==params.end()||(p->flags&(ParameterInfo::kIsReadOnly|ParameterInfo::kIsHidden)))return false;
        if(p->steps>0)value=std::round(value*p->steps)/p->steps;
        if(controller->setParamNormalized(id,value)!=kResultOk)return false;
        int32 index=0;auto *q=pending.addParameterData(id,index);if(!q)return false;
        auto *queue=static_cast<Queue*>(q);queue->points.clear();if(queue->addPoint(0,value,index)!=kResultOk)return false;p->value=value;return true;
    }
    bool process(float *samples,uint32_t n,uint64_t at){
        if(!n||n>block_max||at>INT64_MAX)return false;
        std::array<float,block_max> li{},ri{},lo{},ro{};uint64 silent=3;
        for(unsigned i=0;i<n;i++){li[i]=samples[i*2];ri[i]=samples[i*2+1];if(li[i]!=0)silent&=~uint64(1);if(ri[i]!=0)silent&=~uint64(2);}
        Sample32 *inputs[]={li.data(),ri.data()},*outputs[]={lo.data(),ro.data()};
        AudioBusBuffers ib{},ob{};ib.numChannels=ob.numChannels=2;ib.silenceFlags=silent;ib.channelBuffers32=inputs;ob.channelBuffers32=outputs;
        ProcessContext ctx{};ctx.state=ProcessContext::kPlaying|ProcessContext::kContTimeValid;ctx.sampleRate=48000;ctx.projectTimeSamples=ctx.continousTimeSamples=static_cast<int64>(at);
        Changes outChanges;ProcessData data;data.processMode=kRealtime;data.symbolicSampleSize=kSample32;data.numSamples=n;data.numInputs=data.numOutputs=1;data.inputs=&ib;data.outputs=&ob;data.inputParameterChanges=&pending;data.outputParameterChanges=&outChanges;data.processContext=&ctx;
        bool ok=processor->process(data)==kResultOk;pending.queues.clear();if(!ok)return false;
        for(unsigned i=0;i<n;i++){if(!std::isfinite(lo[i])||!std::isfinite(ro[i]))return false;samples[i*2]=lo[i];samples[i*2+1]=ro[i];}return true;
    }
};
int main(int argc,char **argv){
    if(argc!=4)return 2;
    char *tail=nullptr;long fd=std::strtol(argv[1],&tail,10);if(*tail||fd<0||fd>1024)return 2;
    try{
        Effect fx;fx.load(argv[2],argv[3]);
        if(!io(fd,&fx.meta,sizeof fx.meta,true)||!fx.meta.ok)return 1;
        if(!fx.params.empty()&&!io(fd,fx.params.data(),fx.params.size()*sizeof(Param),true))return 1;
        Request q{};float samples[block_max*2];
        while(io(fd,&q,sizeof q,false)){
            if(q.op==Quit)break;
            uint32_t ok=0;
            if(q.op==Parameter)ok=fx.parameter(q.id,q.value);
            else if(q.op==Process&&q.frames&&q.frames<=block_max){
                size_t bytes=q.frames*2*sizeof(float);if(!io(fd,samples,bytes,false))return 1;
                ok=fx.process(samples,q.frames,q.at);if(!io(fd,&ok,sizeof ok,true)||(ok&&!io(fd,samples,bytes,true)))return 1;continue;
            }else return 2;
            if(!io(fd,&ok,sizeof ok,true))return 1;
        }
    }catch(...){return 1;}
    return 0;
}

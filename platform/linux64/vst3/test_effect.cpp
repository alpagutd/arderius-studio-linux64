// Original test-only VST3 module: precise normalized gain and controlled crash.
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <unistd.h>
using namespace Steinberg;
using namespace Steinberg::Vst;
DECLARE_UID(testClass,0xACAB1001,0x19283746,0xA012B345,0xABCDEF01)
static bool same(const TUID a,const TUID b){return !std::memcmp(a,b,16);}
static void copy16(TChar *d,const char *s){while(*s)*d++=static_cast<TChar>(*s++);*d=0;}
struct Effect final:IComponent,IAudioProcessor,IEditController{
    std::atomic<uint32> refs{1};double gain=1,normalized=.5,crash=0;bool active=false,running=false;
    tresult PLUGIN_API queryInterface(const TUID id,void **o)override{
        if(!o)return kInvalidArgument;*o=nullptr;
        if(same(id,INLINE_UID_OF(FUnknown))||same(id,INLINE_UID_OF(IComponent))||same(id,INLINE_UID_OF(IPluginBase)))*o=static_cast<IComponent*>(this);
        else if(same(id,INLINE_UID_OF(IAudioProcessor)))*o=static_cast<IAudioProcessor*>(this);
        else if(same(id,INLINE_UID_OF(IEditController)))*o=static_cast<IEditController*>(this);
        else return kNoInterface;addRef();return kResultOk;
    }
    uint32 PLUGIN_API addRef()override{return ++refs;}
    uint32 PLUGIN_API release()override{uint32 n=--refs;if(!n)delete this;return n;}
    tresult PLUGIN_API initialize(FUnknown*)override{return kResultOk;}
    tresult PLUGIN_API terminate()override{return kResultOk;}
    tresult PLUGIN_API getControllerClassId(TUID)override{return kNotImplemented;}
    tresult PLUGIN_API setIoMode(IoMode)override{return kResultOk;}
    int32 PLUGIN_API getBusCount(MediaType t,BusDirection)override{return t==kAudio?1:0;}
    tresult PLUGIN_API getBusInfo(MediaType t,BusDirection d,int32 i,BusInfo &b)override{if(t!=kAudio||i!=0)return kInvalidArgument;b={};b.mediaType=t;b.direction=d;b.channelCount=2;b.busType=kMain;b.flags=BusInfo::kDefaultActive;copy16(b.name,"Stereo");return kResultOk;}
    tresult PLUGIN_API getRoutingInfo(RoutingInfo&,RoutingInfo&)override{return kNotImplemented;}
    tresult PLUGIN_API activateBus(MediaType,BusDirection,int32,TBool)override{return kResultOk;}
    tresult PLUGIN_API setActive(TBool v)override{active=v;return kResultOk;}
    tresult PLUGIN_API setState(IBStream*)override{return kNotImplemented;}
    tresult PLUGIN_API getState(IBStream*)override{return kNotImplemented;}
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement *a,int32 n,SpeakerArrangement *b,int32 m)override{return n==1&&m==1&&a[0]==SpeakerArr::kStereo&&b[0]==SpeakerArr::kStereo?kResultOk:kResultFalse;}
    tresult PLUGIN_API getBusArrangement(BusDirection,int32 i,SpeakerArrangement &a)override{if(i)return kInvalidArgument;a=SpeakerArr::kStereo;return kResultOk;}
    tresult PLUGIN_API canProcessSampleSize(int32 s)override{return s==kSample32?kResultTrue:kResultFalse;}
    uint32 PLUGIN_API getLatencySamples()override{return 0;}
    tresult PLUGIN_API setupProcessing(ProcessSetup &s)override{return s.sampleRate==48000&&s.symbolicSampleSize==kSample32?kResultOk:kResultFalse;}
    tresult PLUGIN_API setProcessing(TBool v)override{running=v;return kResultOk;}
    tresult PLUGIN_API process(ProcessData &p)override{
        if(!active||!running||p.numInputs!=1||p.numOutputs!=1)return kResultFalse;
        if(p.inputParameterChanges)for(int32 i=0;i<p.inputParameterChanges->getParameterCount();i++){
            auto *q=p.inputParameterChanges->getParameterData(i);int32 off;ParamValue v;
            if(q&&q->getPointCount()&&q->getPoint(q->getPointCount()-1,off,v)==kResultOk){
                if(q->getParameterId()==1)gain=2*v;if(q->getParameterId()==2&&v>.5)_exit(77);if(q->getParameterId()==3&&v>.5)sleep(30);
            }
        }
        for(int ch=0;ch<2;ch++)for(int i=0;i<p.numSamples;i++)p.outputs[0].channelBuffers32[ch][i]=static_cast<float>(p.inputs[0].channelBuffers32[ch][i]*gain);
        return kResultOk;
    }
    uint32 PLUGIN_API getTailSamples()override{return 0;}
    tresult PLUGIN_API setComponentState(IBStream*)override{return kResultOk;}
    int32 PLUGIN_API getParameterCount()override{return 3;}
    tresult PLUGIN_API getParameterInfo(int32 i,ParameterInfo &p)override{if(i<0||i>=3)return kInvalidArgument;p={};p.id=i+1;p.flags=ParameterInfo::kCanAutomate;p.defaultNormalizedValue=i?0:.5;p.stepCount=i?1:0;copy16(p.title,i==2?"Hang test":i?"Crash test":"Gain");return kResultOk;}
    tresult PLUGIN_API getParamStringByValue(ParamID,ParamValue,String128)override{return kNotImplemented;}
    tresult PLUGIN_API getParamValueByString(ParamID,TChar*,ParamValue&)override{return kNotImplemented;}
    ParamValue PLUGIN_API normalizedParamToPlain(ParamID,ParamValue p)override{return p;}
    ParamValue PLUGIN_API plainParamToNormalized(ParamID,ParamValue p)override{return p;}
    ParamValue PLUGIN_API getParamNormalized(ParamID i)override{return i==1?normalized:crash;}
    tresult PLUGIN_API setParamNormalized(ParamID i,ParamValue v)override{if(i==1)normalized=v;else if(i==2||i==3)crash=v;else return kInvalidArgument;return kResultOk;}
    tresult PLUGIN_API setComponentHandler(IComponentHandler*)override{return kResultOk;}
    IPlugView *PLUGIN_API createView(FIDString)override{return nullptr;}
};
struct Factory final:IPluginFactory{
    uint32 PLUGIN_API addRef()override{return 1;}uint32 PLUGIN_API release()override{return 1;}
    tresult PLUGIN_API queryInterface(const TUID id,void **o)override{*o=nullptr;if(same(id,INLINE_UID_OF(IPluginFactory))||same(id,INLINE_UID_OF(FUnknown))){*o=this;return kResultOk;}return kNoInterface;}
    tresult PLUGIN_API getFactoryInfo(PFactoryInfo *i)override{if(!i)return kInvalidArgument;*i={};std::strcpy(i->vendor,"Arderius Tests");return kResultOk;}
    int32 PLUGIN_API countClasses()override{return 1;}
    tresult PLUGIN_API getClassInfo(int32 i,PClassInfo *c)override{if(i||!c)return kInvalidArgument;*c=PClassInfo(testClass,PClassInfo::kManyInstances,kVstAudioEffectClass,"Arderius Test Gain");return kResultOk;}
    tresult PLUGIN_API createInstance(FIDString cid,FIDString iid,void **o)override{if(!same(cid,testClass))return kNoInterface;auto *p=new Effect;auto r=p->queryInterface(iid,o);p->release();return r;}
};
extern "C" __attribute__((visibility("default"))) bool ModuleEntry(void*){return true;}
extern "C" __attribute__((visibility("default"))) bool ModuleExit(){return true;}
extern "C" __attribute__((visibility("default"))) IPluginFactory *GetPluginFactory(){static Factory f;return &f;}

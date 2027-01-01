// Text-mode insert manager; real SDK work is delegated to isolated workers.
static std::string fxName(const std::string &p){
    auto pos=p.find_last_of('/');return safe(p.substr(pos==std::string::npos?0:pos+1).c_str());
}
static int chooseFx(const char *title,const std::vector<std::string> &labels,bool manual=false){
    if(labels.empty())return -1;
    size_t first=0;
    for(;;){
        std::string msg=std::string(title)+"\n";
        size_t end=std::min(first+5,labels.size());
        for(size_t i=first;i<end;i++)msg+="\n"+std::to_string(i+1)+". "+labels[i].substr(0,52);
        msg+="\n\nPage "+std::to_string(first/5+1)+"/"+std::to_string((labels.size()+4)/5);
        if(messageBox(msg.c_str(),mfInformation|(mfOKButton|mfCancelButton))!=cmOK)return -2;
        char answer[24]={};
        if(!ask(title,manual?"Number | N/P page | 0 manual path":"Number | N/P page | 0 cancel",answer,sizeof answer))return -2;
        if(answer[0]=='n'||answer[0]=='N'){if(end<labels.size())first=end;continue;}
        if(answer[0]=='p'||answer[0]=='P'){if(first>=5)first-=5;continue;}
        unsigned n;char other;if(std::sscanf(answer,"%u %c",&n,&other)==1){if(n==0)return -1;if(n<=labels.size())return static_cast<int>(n-1);}
    }
}
static std::vector<size_t> fxIndices(const ard_vst3::Rack &rack,unsigned bus){
    std::vector<size_t> a;for(size_t i=0;i<rack.slots.size();i++)if(rack.slots[i].bus==bus)a.push_back(i);return a;
}
static std::string fxLabel(const ard_vst3::Slot &s){
    return std::string(s.bypass?"[BYPASS] ":"[ON] ")+safe(s.name.c_str())+" | "+std::to_string(s.latency)+" samples";
}
static int fxSlot(const ard_vst3::Rack &rack,unsigned bus){
    auto indices=fxIndices(rack,bus);
    if(indices.empty()){messageBox("No VST3 insert on this channel.",mfInformation|mfOKButton);return -1;}
    std::vector<std::string> labels;for(size_t i:indices)labels.push_back(fxLabel(rack.slots[i]));
    int n=chooseFx("Channel inserts (signal order)",labels);
    return n<0?-1:static_cast<int>(indices[n]);
}
static bool fxAdd(ard_vst3::Rack &rack,unsigned bus,std::string &notice){
    auto candidates=ard_vst3::scan(ard_vst3::defaultRoots());
    std::vector<std::string> labels;for(const auto &c:candidates)labels.push_back(fxName(c.bundle));
    int n=chooseFx("Choose installed VST3 effect",labels,true);if(n==-2)return false;
    char module[4096]={},cid[40]={};
    if(n>=0)std::snprintf(module,sizeof module,"%s",candidates[n].module.c_str());
    else if(!ask("Add VST3 effect","Native VST3 module path (.so)",module,sizeof module)||!module[0])return false;
    if(messageBox("VST3 effects execute native code in a separate process, not a security sandbox. Load only trusted plug-ins.",mfWarning|(mfOKButton|mfCancelButton))!=cmOK)return false;
    if(!ask("VST3 class","Optional 32-digit class ID (empty = first audio class)",cid,sizeof cid))return false;
    std::string error;if(!rack.add(bus,module,cid,error)){notice=error;return false;}
    const auto &s=rack.slots.back();
    notice="Inserted "+safe(s.name.c_str())+(s.latency?" | latency uncompensated":" | zero reported latency");
    return true;
}
static bool fxEdit(ard_vst3::Rack &rack,size_t i,std::string &notice){
    auto &s=rack.slots[i];std::vector<size_t> edits;std::vector<std::string> labels;
    for(size_t k=0;k<s.params.size();k++){
        const auto &p=s.params[k].info;if(p.flags&((1u<<1)|(1u<<4)))continue;
        char value[32];std::snprintf(value,sizeof value,"%.4f",p.value);
        edits.push_back(k);labels.push_back(safe(p.name)+" = "+value+" (ID "+std::to_string(p.id)+")");
    }
    if(edits.empty()){notice="Effect reports no editable parameters";return false;}
    int sel=chooseFx("VST3 normalized parameters",labels);if(sel<0)return false;
    const auto &p=s.params[edits[sel]].info;char val[32];std::snprintf(val,sizeof val,"%.9g",p.value);
    std::string label=safe(p.name)+" (normalized 0..1)";
    if(!ask("Set VST3 parameter",label.c_str(),val,sizeof val))return false;
    double value;char other;if(std::sscanf(val,"%lf %c",&value,&other)!=1||!rack.set(i,p.id,value)){notice="Invalid or read-only VST3 parameter";return false;}
    notice=safe(p.name)+" updated for next playback / export";return true;
}

// Optional VST3 discovery. Listing does not execute plug-in modules.
static void showVst3(){
    auto list=ard_vst3::scan(ard_vst3::defaultRoots());
    if(list.empty()){
        char directory[4096]={};
        if(!ask("Find VST3 Plug-ins","No system candidates. Enter an additional directory.",directory,sizeof directory)||!directory[0])return;
        list=ard_vst3::scan({directory});
    }
    if(list.empty()){messageBox("No native x86-64 VST3 candidate found. Editing remains available.",mfInformation|mfOKButton);return;}
    for(size_t i=0;i<list.size();i+=4){
        std::string text="Native VST3 candidates "+std::to_string(i+1)+"-"+std::to_string(std::min(i+4,list.size()))+" / "+std::to_string(list.size())+"\n";
        for(size_t j=i;j<std::min(i+4,list.size());j++){
            auto slash=list[j].bundle.find_last_of('/');
            text+="\n"+safe(list[j].bundle.substr(slash==std::string::npos?0:slash+1).c_str());
        }
        text+="\n\nDiscovery only. Use Inserts > Add VST3 Effect for processing.";
        if(messageBox(text.c_str(),mfInformation|mfOKButton|mfCancelButton)!=cmOK)break;
    }
}

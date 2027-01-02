#ifndef ARD_TVISION_UI_H
#define ARD_TVISION_UI_H
// Included after the Magiblot Tvision widget declarations.
#include <algorithm>
#include <cstring>
#include <string>
#include "../../../studio-preview/media-workspace-next/core/workspace.h"
namespace ard_tv {
inline std::string clean(const char *p,size_t n)
{
    std::string s(p,n);
    for(char &c:s)if(static_cast<unsigned char>(c)<32 || c==127)c=' ';
    return s;
}
inline std::string safe(const char *p){return p?clean(p,strlen(p)):std::string();}
inline TStringView tv(const std::string &s){return TStringView(s.data(),s.size());}
inline int ask(const char *title,const char *label,char *buf,size_t cap)
{
    // Unlike inputBox's uchar limit, TInputLine accepts long POSIX paths.
    TRect r=TProgram::deskTop->getExtent();
    int w=std::min(76,r.b.x-r.a.x),h=7;
    if(w<24||r.b.y-r.a.y<h)return 0;
    TDialog *d=new TDialog(TRect(0,0,w,h),title);
    d->options|=ofCentered;
    d->insert(new TStaticText(TRect(2,1,w-2,2),label));
    TInputLine *in=new TInputLine(TRect(2,2,w-2,3),static_cast<int>(cap-1));
    d->insert(in);in->setData(buf);
    d->insert(new TButton(TRect(w-22,4,w-12,6),"~O~K",cmOK,bfDefault));
    d->insert(new TButton(TRect(w-11,4,w-1,6),"Cancel",cmCancel,bfNormal));
    in->select();
    ushort result=TProgram::deskTop->execView(d);
    if(result==cmOK)in->getData(buf);
    TObject::destroy(d);
    return result==cmOK;
}

}
#endif

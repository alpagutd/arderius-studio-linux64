#include "input.h"
#include <limits.h>

unsigned long ar_linux_pack_xy(int x,int y) {
    if(x<INT16_MIN)x=INT16_MIN;
    if(x>INT16_MAX)x=INT16_MAX;
    if(y<INT16_MIN)y=INT16_MIN;
    if(y>INT16_MAX)y=INT16_MAX;
    return ((unsigned long)(uint16_t)x<<16)|(uint16_t)y;
}
void ar_linux_pointer(ArLinuxPointer *p,int kind,unsigned button,int x,int y,uint32_t timestamp) {
    unsigned mask=button==1?1u:button==2?4u:button==3?2u:0u;
    p->x=x;p->y=y;p->event=0;
    if(kind==AR_LINUX_CANCEL){
        p->event=p->buttons<<16;p->buttons=0;p->armed=0;
    }else if(kind==AR_LINUX_DOWN&&mask&&!(p->buttons&mask)){
        p->buttons|=mask;p->event=mask<<8;
        if(button==1){
            int64_t dx=(int64_t)x-p->last_x,dy=(int64_t)y-p->last_y;
            if(p->armed&&(uint32_t)(timestamp-p->last_time)<=400u&&dx>=-4&&dx<=4&&dy>=-4&&dy<=4){
                p->event|=1u<<24;p->armed=0;
            }else{p->armed=1;p->last_time=timestamp;p->last_x=x;p->last_y=y;}
        }
    }else if(kind==AR_LINUX_UP&&mask&&(p->buttons&mask)){
        p->buttons&=~mask;p->event=mask<<16;
    }
    p->event|=p->buttons;
}
/* X11 keysym values, stable X protocol constants. Scan codes follow the
 * existing US/PC set-1 editor contract, not physical X server keycodes. */
unsigned ar_linux_scan(unsigned long k) {
    static const unsigned char letters[26]={
        30,48,46,32,18,33,34,35,23,36,37,38,50,49,24,25,16,19,31,20,22,47,17,45,21,44};
    if(k>='A'&&k<='Z')k+=32;
    if(k>='a'&&k<='z')return letters[k-'a'];
    if(k>='1'&&k<='9')return (unsigned)(k-'1'+2);
    if(k=='0')return 11;
    if(k>=0xffbe&&k<=0xffc7)return (unsigned)(59+k-0xffbe);
    switch(k){
    case 0xff1b:return 1; case 0xff08:return 14;
    case 0xff09:case 0xfe20:return 15;
    case 0xff0d:case 0xff8d:return 28; case 0x20:return 57;
    case 0xff50:case 0xff95:return 71;
    case 0xff52:case 0xff97:return 72;
    case 0xff55:case 0xff9a:return 73;
    case 0xff51:case 0xff96:return 75;
    case 0xff53:case 0xff98:return 77;
    case 0xff57:case 0xff9c:return 79;
    case 0xff54:case 0xff99:return 80;
    case 0xff56:case 0xff9b:return 81;
    case 0xff63:case 0xff9e:return 82;
    case 0xffff:case 0xff9f:return 83;
    case 0xffc8:return 87;case 0xffc9:return 88;
    case '-':case '_':return 12; case '=':case '+':return 13;
    case '[':case '{':return 26;case ']':case '}':return 27;
    case ';':case ':':return 39;case 39:case 34:return 40;
    case '`':case '~':return 41;case 92:case '|':return 43;
    case ',':case '<':return 51;case '.':case '>':return 52;
    case '/':case '?':return 53;
    default:return 0;
    }
}
unsigned long ar_linux_key(unsigned long k,unsigned ascii){
    unsigned scan=ar_linux_scan(k);
    if(k==0xff0d||k==0xff8d)ascii=13;
    if(k==0xff08)ascii=8;
    if(k==0xff09||k==0xfe20)ascii=9;
    if(k==0xff1b)ascii=27;
    if(ascii>255)ascii=0;
    return ((unsigned long)scan<<16)|((unsigned long)ascii<<8);
}

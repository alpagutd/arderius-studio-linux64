#include "../input.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    ArLinuxPointer p={0};
    ar_linux_pointer(&p,AR_LINUX_MOVE,0,20,40,100);
    assert(p.event==0);
    ar_linux_pointer(&p,AR_LINUX_DOWN,1,20,40,110);
    assert(p.event==0x101);
    ar_linux_pointer(&p,AR_LINUX_MOVE,0,25,42,120);
    assert(p.event==1);
    ar_linux_pointer(&p,AR_LINUX_UP,1,20,40,140);
    assert(p.event==0x10000);
    ar_linux_pointer(&p,AR_LINUX_DOWN,1,22,41,180);
    assert(p.event==0x1000101);
    ar_linux_pointer(&p,AR_LINUX_UP,1,22,41,190);
    ar_linux_pointer(&p,AR_LINUX_DOWN,1,22,41,220);
    assert(p.event==0x101);
    ar_linux_pointer(&p,AR_LINUX_DOWN,3,22,41,230);
    assert(p.event==0x203);
    ar_linux_pointer(&p,AR_LINUX_CANCEL,0,-1,-2,240);
    assert(p.event==0x30000&&p.buttons==0);
    assert(ar_linux_pack_xy(-1,-2)==0xfffffffeUL);
    assert(ar_linux_key('A','A')==0x1e4100);
    assert(ar_linux_key('s',19)==0x1f1300);
    assert(ar_linux_key(0xff51,0)==0x4b0000);
    assert(ar_linux_key(0xff08,0)==0x0e0800);
    assert(ar_linux_key(0xffc8,0)==0x570000);
    puts("PASS: Linux pointer edges, drag, double-click, focus release, signed coordinates and keyboard mapping");
}

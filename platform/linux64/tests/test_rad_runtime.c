#include "rad_runtime.h"
#include <kolibrios/syscall.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* Actual widget event loop, replacing only the platform event source. */
typedef struct {int event;unsigned long value,pos;} Input;
#define K(ch,scan) (((unsigned long)(ch)<<8)|((unsigned long)(scan)<<16))
#define POS(x,y) (((unsigned long)(x)<<16)|(y))
static const Input inputs[]={
 {2,K(0,15),0},{2,K('A',30),0},{2,K('B',48),0},{2,K(8,14),0},
 {2,K(0,15),0},{2,K(' ',57),0},{6,256,POS(12,24+100+20)},
 {6,256,POS(12,24+150)},{3,256,0}
};
static size_t next;static Input current;static int calls[9];
unsigned long _ksys0(unsigned long a){if(a==SF_WAIT_EVENT){assert(next<sizeof inputs/sizeof inputs[0]);current=inputs[next++];return current.event;}if(a==SF_GET_KEY||a==SF_GET_BUTTON)return current.value;return 0;}
unsigned long _ksys1(unsigned long a,unsigned long b){return a==37?(b==1?current.pos:current.value):0;}
unsigned long _ksys2(unsigned long a,unsigned long b,unsigned long c){(void)a;(void)b;(void)c;return 0;}
unsigned long _ksys3(unsigned long a,unsigned long b,unsigned long c,unsigned long d){(void)a;(void)b;(void)c;(void)d;return 0;}
unsigned long _ksys4(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
unsigned long _ksys5(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
static void cb(uint32_t id,int event,int value){
 assert(event>=0&&event<9);calls[event]++;
 if(event==ARD_RAD_CLICK&&id==4){assert(!strcmp(ard_rad_text(1),"A"));assert(ard_rad_checked(2));assert(ard_rad_choice(3)==1);}
 if(event==ARD_RAD_CHANGE&&id==3)assert(value==1);
}
int main(void){
 assert(ard_rad_open("Native runtime",240,220,0xffffff,0xaaaaaa,0xffffff,0));
 assert(ard_rad_add(2,1,8,8,100,24,""));assert(!ard_rad_add(2,1,8,8,100,24,"duplicate"));
 assert(ard_rad_add(3,2,8,50,100,24,"Check"));
 assert(ard_rad_add(5,3,8,100,100,48,"First\nSecond"));
 assert(ard_rad_add(0,4,8,150,100,24,"Close"));
 assert(ard_rad_loop(cb));assert(calls[ARD_RAD_CREATE]==1&&calls[ARD_RAD_CLOSE]==1&&calls[ARD_RAD_CHANGE]==5&&calls[ARD_RAD_CLICK]==3);
 assert(calls[ARD_RAD_FOCUS]>=4&&calls[ARD_RAD_BLUR]>=4);
 assert(ard_rad_open("new",100,100,0xffffff,0,0,0));assert(ard_rad_choice(3)==-1);ard_rad_close();assert(ard_rad_loop(NULL));
 puts("PASS: native C/Pascal runtime widget focus, keyboard, checkbox, choice, click, change and cleanup.");
}

#include "soundfonts.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
    ArSoundFonts s={0};assert(ar_soundfonts_scan(&s));
    if(argc==2){
        assert(s.count==3);
        assert(strstr(s.paths[0],"/custom/"));
        assert(strstr(s.paths[1],"/data/sounds/sf2/"));
        assert(strstr(s.paths[2],"/system/soundfonts/"));
        assert(ar_soundfonts_scan(&s)&&s.count==3);
    }
    for(size_t i=0;i<s.count;i++)puts(s.paths[i]);
    ar_soundfonts_free(&s);assert(!s.count&&!s.paths);
    (void)argv;return 0;
}

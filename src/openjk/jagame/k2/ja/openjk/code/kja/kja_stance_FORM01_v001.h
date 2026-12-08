//  GPL-2.0-only. FORM01 extends ST02's native stance integration sites.
#pragma once
#include "../game/anims.h"
inline bool KJA_ST02Anim(int a){return a>=BOTH_FORM01_258_SINGLE_IN&&a<=BOTH_FORM01_264_DUAL_OUT;}
inline int FORM01Loop(unsigned form,int style){
    if(form<258||form>264)return -1;
    return BOTH_FORM01_258_SINGLE_LOOP+9*(form-258)+(style==7?3:style==6?6:0);
}

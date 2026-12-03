// Included after FP1 native transactions. Existing draw-pass hooks only.
struct Fp19bGL {
    HGLRC context=nullptr;GLenum slot=0;GLdouble saved[4]{},written[4]{};
    void plane(const GLdouble* p){GLint mode=0;GLdouble matrix[16];glGetIntegerv(GL_MATRIX_MODE,&mode);glMatrixMode(GL_MODELVIEW);glGetDoublev(GL_MODELVIEW_MATRIX,matrix);glLoadIdentity();glClipPlane(slot,p);glLoadMatrixd(matrix);glMatrixMode(mode);}
    bool acquire(float cut){
        context=wglGetCurrentContext();if(!context)return false;
        GLint count=0;glGetIntegerv(GL_MAX_CLIP_PLANES,&count);slot=0;
        for(int i=std::min(count,6)-1;i>=0;--i)if(!glIsEnabled(GL_CLIP_PLANE0+i)){slot=GL_CLIP_PLANE0+i;break;}
        if(!slot)return false;
        glGetClipPlane(slot,saved);written[0]=written[1]=0;written[2]=-1;written[3]=-double(cut);
        plane(written);glEnable(slot);return true;
    }
    bool restore(){
        if(!slot||wglGetCurrentContext()!=context){slot=0;context=nullptr;return false;}
        GLdouble now[4]{};glGetClipPlane(slot,now);
        const bool ours=!memcmp(now,written,sizeof(now));
        if(ours){glDisable(slot);plane(saved);}slot=0;context=nullptr;return ours;
    }
} fp19b_gl;
#ifndef FP19B_GL_TEST_ONLY
kja_fp19b::Mask fp19b_mask;
void fp19b_mask_begin(uintptr_t gob,uintptr_t bp){
    const auto w=fp19b_wield(true);const bool own=fpv01_render&&gob==fpv01_body&&fpv02_deferred&&
        ((fp1_draw.active()&&!fp1_draw_partial&&fp1_draw.pending_count())||(fpv02_draw.active()&&fpv02_draw.torso&&fpv02_draw.masked)||
         (fpv06_draw.active()&&!fpv06_draw_partial&&fpv06_draw.pending_count()));
    if(fp19b_mask.begin(bp,own&&!fp1_draw.full_body()&&kja_fp19b::config.mask&&w!=kja_fp19b::Wield::off,false,kja_fp19b::profile(kja_fp19b::config,w).body_cut_cm/100.f,fp19b_gl)){
        static int last=-1;static uintptr_t model=0;
        if(last!=int(w)||model!=pose_stream.cache.model){last=int(w);model=pose_stream.cache.model;
            log("FP19B mask wield=%s body=%.32s proximal_cut_cm=%.1f torso=masked hands=body_arms GL_plane=%u begins=%u restores=%u native_review=pending",kja_fp19b::name(w),pose_stream.cache.name,double(kja_fp19b::profile(kja_fp19b::config,w).body_cut_cm),unsigned(fp19b_gl.slot-GL_CLIP_PLANE0),fp19b_mask.begins,fp19b_mask.restores);}
    }
}
void fp19b_mask_end(uintptr_t bp){fp19b_mask.end(bp,fp19b_gl);}
void fp19b_mask_release(){fp19b_mask.release(fp19b_gl);}
void fp19b_status(){log("FP19B status profiles=%d mask=%d begins=%u restores=%u refusals=%u active=%d eye_forward_cm=%d eye_up_cm=%d native_review=pending",int(kja_fp19b::config.enabled),int(kja_fp19b::config.mask),fp19b_mask.begins,fp19b_mask.restores,fp19b_mask.refusals,int(fp19b_mask.active()),fp19b_eye.forward,fp19b_eye.up);}
#endif

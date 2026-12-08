#pragma once
// Marker translations sampled with Ghost Studio from retail and installed Override.
namespace kja_tank02 {
struct MuzzleSample { unsigned ms; kja_cr02::V3 local; };
inline constexpr MuzzleSample burstFirst[]={
    {450, {0.06509f, 1.47364f, 1.71025f}},
    {480, {0.07462f, 1.42464f, 1.71885f}},
    {500, {0.07900f, 1.43801f, 1.71651f}},
    {550, {0.07766f, 1.47255f, 1.71044f}},
};
inline constexpr MuzzleSample burstSecond[]={
    {550, {-0.52843f, 1.40003f, 1.72318f}},
    {600, {-0.52982f, 1.43574f, 1.71690f}},
    {640, {-0.53093f, 1.46431f, 1.71189f}},
};
inline constexpr MuzzleSample burstThird[]={
    {850, {0.08141f, 1.52959f, 1.70042f}},
    {900, {0.10267f, 1.41276f, 1.72094f}},
    {950, {0.11901f, 1.44550f, 1.71519f}},
};
inline constexpr MuzzleSample lob[]={
    {500, {-0.13239f, 2.06268f, 2.73560f}},
    {550, {-0.11569f, 2.09208f, 2.67564f}},
    {600, {-0.11569f, 2.10485f, 2.67152f}},
    {640, {-0.11569f, 2.11506f, 2.66823f}},
};
inline constexpr MuzzleSample salvoFirst[]={
    {400, {0.16342f, 0.96662f, 1.50549f}},
    {450, {0.16346f, 0.96744f, 1.51114f}},
    {480, {0.16360f, 0.97745f, 1.51323f}},
    {500, {0.16379f, 0.99209f, 1.51363f}},
    {550, {0.16426f, 1.03168f, 1.51434f}},
};
inline constexpr MuzzleSample salvoSecond[]={
    {960, {0.16453f, 1.10277f, 1.45347f}},
    {990, {0.16407f, 1.01608f, 1.47263f}},
    {1000, {0.16387f, 0.97903f, 1.48132f}},
    {1050, {0.16501f, 0.96993f, 1.48440f}},
    {1100, {0.16613f, 0.96046f, 1.48582f}},
};

template<unsigned N>
inline kja_cr02::V3 sample_muzzle(const MuzzleSample (&poses)[N],unsigned time){
    if(time<=poses[0].ms)return poses[0].local;
    for(unsigned i=1;i<N;++i)if(time<=poses[i].ms){
        const auto& a=poses[i-1];const auto& b=poses[i];
        const float fraction=float(time-a.ms)/float(b.ms-a.ms);
        return a.local+(b.local-a.local)*fraction;
    }
    return poses[N-1].local;
}
inline kja_cr02::V3 muzzle(Fire fire,unsigned beat,unsigned time){
    switch(fire){
        case Fire::Burst:
            if(beat==0)return sample_muzzle(burstFirst,time);
            if(beat==1)return sample_muzzle(burstSecond,time);
            return sample_muzzle(burstThird,time);
        case Fire::Lob:return sample_muzzle(lob,time);
        case Fire::Salvo:return beat==0?sample_muzzle(salvoFirst,time):sample_muzzle(salvoSecond,time);
        default:return {};
    }
}
} // namespace kja_tank02

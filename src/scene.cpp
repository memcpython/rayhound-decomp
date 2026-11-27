#include "rh/scene.hpp"
#include <algorithm>
#include <cmath>
namespace rh {
namespace {
constexpr double rand_scale=0.000030518509;
constexpr double pi=3.1415927;
double unit(MsvcRandom& r){return r.next()*rand_scale;}
float wrapped(double n){while(n<0)n+=1;while(n>1)n-=1;return static_cast<float>(n);}
}
void BackgroundMotion::reset(MsvcRandom& rng){
    *this={};
    for(unsigned i=0;i<2;++i){
        direction[i]=static_cast<float>((2*unit(rng)-1)*pi);
        uv[i].y=static_cast<float>(unit(rng));
        uv[i].x=static_cast<float>(unit(rng));
    }
}
void BackgroundMotion::update(float dt,MsvcRandom& rng){
    if(!std::isfinite(dt)||dt<0)return;
    dt=std::min(dt,1.f);
    const double d=0.06666667*dt;
    for(unsigned i=0;i<2;++i){
        uv[i].x=wrapped(uv[i].x+std::sin(double(direction[i]))*d);
        uv[i].y=wrapped(uv[i].y-std::cos(double(direction[i]))*d);
    }
    if(strength<=0)return;
    strength=std::max(0.f,static_cast<float>(strength-0.66666669*dt));
    flash_u=unit(rng)*3+0.5>=strength?-1.f:static_cast<float>(unit(rng));
    if(strength<=0.80000001f)shake={};
    else{
        const float k=static_cast<float>((strength-0.80000001)*5);
        const float amplitude=k*k*32;
        shake.x=static_cast<float>((2*unit(rng)-1)*amplitude);
        shake.y=static_cast<float>((2*unit(rng)-1)*amplitude);
    }
}
std::uint32_t BackgroundMotion::tint(bool full)const{
    // ARGB 0xff24234d to 0xff4d2328, 0040A630; minimum mode doubles RGB.
    const float k=std::clamp(strength,0.f,1.f);
    const auto mix=[&](int a,int b){return static_cast<unsigned>(std::clamp(int(a+(b-a)*k)*(full?1:2),0,255));};
    return 0xff000000u|(mix(36,77)<<16)|(mix(35,35)<<8)|mix(77,40);
}
void HudMotion::update(unsigned remaining,std::uint16_t ticks){
    ++frames;
    if(remaining<=markers)markers=remaining;
    else{marker_countdown-=ticks;if(marker_countdown<=0){++markers;marker_countdown=4;}}
    penalty_age=std::min(128u,penalty_age+unsigned(ticks));
}
}

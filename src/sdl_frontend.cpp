// SDL3 presentation adapter. Game rules stay in rh_core.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "rh/atlas.hpp"
#include "rh/presentation.hpp"
#include "rh/session.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <charconv>
#include <memory>
#include <cstring>
#include <cstdio>
#include <utility>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs=std::filesystem;
using namespace rh;
namespace {
constexpr float pi=3.14159265358979323846f;
constexpr double step_seconds=1.0/60.0;
constexpr float fixed_dt=static_cast<float>(step_seconds);
struct SDLError:std::runtime_error { explicit SDLError(const std::string& msg):std::runtime_error(msg+": "+SDL_GetError()){} };
void check(bool ok,const char* what){if(!ok)throw SDLError(what);}
std::string utf8(const fs::path& p){return p.u8string();}
SDL_FColor rgba(std::uint32_t c){return {float((c>>16)&255)/255,float((c>>8)&255)/255,float(c&255)/255,float(c>>24)/255};}
void color(SDL_Renderer* r,std::uint32_t c){auto v=rgba(c);SDL_SetRenderDrawColorFloat(r,v.r,v.g,v.b,v.a);}
SDL_FPoint point(Vec2 p){return {p.x,p.y};}
struct Sdl {Sdl(){SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE,"1");check(SDL_Init(SDL_INIT_VIDEO),"SDL_Init");}~Sdl(){SDL_Quit();} Sdl(const Sdl&)=delete;};
struct Audio {
    SDL_AudioDeviceID device=0;
    static constexpr unsigned voices_n=24;
    SDL_AudioSpec format{SDL_AUDIO_S16LE,1,44100};
    std::array<std::vector<Uint8>,10> samples;
    std::array<SDL_AudioStream*,voices_n> voices{};
    unsigned cursor=0,loaded=0,played=0;
    float ui_gain=.9f,game_gain=.9f;
    Audio()=default;Audio(const Audio&)=delete;
    ~Audio(){for(auto* s:voices)if(s)SDL_DestroyAudioStream(s);if(device)SDL_CloseAudioDevice(device);}
    void open(const fs::path& dir,bool mute){
        if(mute)return;
        if(!SDL_InitSubSystem(SDL_INIT_AUDIO)){std::cerr<<"Audio initialization unavailable: "<<SDL_GetError()<<'\n';return;}
        device=SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&format);
        if(!device){std::cerr<<"Audio unavailable: "<<SDL_GetError()<<'\n';return;}
        for(unsigned i=0;i<samples.size();++i){
            auto path=dir/(std::string(sound_files[i].substr(0,sound_files[i].size()-4))+".wav");
            SDL_AudioSpec spec{};Uint8* buf=nullptr;Uint32 size=0;
            if(!SDL_LoadWAV(utf8(path).c_str(),&spec,&buf,&size)){std::cerr<<"Missing WAV: "<<path<<'\n';continue;}
            if(size<=0x7fffffffu){Uint8* converted=nullptr;int length=0;
                if(SDL_ConvertAudioSamples(&spec,buf,static_cast<int>(size),&format,&converted,&length)&&length>0){samples[i].assign(converted,converted+length);++loaded;}
                SDL_free(converted);
            }SDL_free(buf);
        }
        for(auto& s:voices){s=SDL_CreateAudioStream(&format,nullptr);if(!s||!SDL_BindAudioStream(device,s))throw SDLError("bind audio stream");}
        check(SDL_ResumeAudioDevice(device),"resume audio device");
    }
    void play(unsigned i){if(i>=samples.size()||samples[i].empty()||!device)return;
        unsigned n=cursor;for(unsigned j=0;j<voices_n;++j){unsigned k=(cursor+j)%voices_n;if(SDL_GetAudioStreamQueued(voices[k])==0){n=k;break;}}
        auto* s=voices[n];cursor=(n+1)%voices_n;SDL_ClearAudioStream(s);SDL_SetAudioStreamGain(s,i<2?ui_gain:game_gain);
        if(SDL_PutAudioStreamData(s,samples[i].data(),static_cast<int>(samples[i].size()))){SDL_FlushAudioStream(s);++played;}
    }
};
struct Frontend final:SessionOutput {
    SDL_Window* window=nullptr;SDL_Renderer* renderer=nullptr;
    std::array<SDL_Texture*,10> textures{};std::array<SDL_FPoint,10> texsize{};
    Audio audio;Vec2 camera{320,240};
    bool smoke=false;unsigned draw_calls=0,texture_count=0;float background_scroll=0;
    Frontend()=default;Frontend(const Frontend&)=delete;
    ~Frontend(){for(auto* t:textures)if(t)SDL_DestroyTexture(t);if(renderer)SDL_DestroyRenderer(renderer);if(window)SDL_DestroyWindow(window);}
    void open(const fs::path& root,bool software,bool mute,bool hidden){
        smoke=hidden;
        window=SDL_CreateWindow("RAY-HOUND 0.93 - reconstructed SDL3 port",640,480,SDL_WINDOW_RESIZABLE|(hidden?SDL_WINDOW_HIDDEN:0));
        if(!window)throw SDLError("create window");
        renderer=SDL_CreateRenderer(window,software?"software":nullptr);if(!renderer)throw SDLError("create renderer");
        check(SDL_SetRenderLogicalPresentation(renderer,640,480,SDL_LOGICAL_PRESENTATION_LETTERBOX),"logical resolution");
        if(!hidden)SDL_SetRenderVSync(renderer,1);
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
        for(unsigned i=0;i<textures.size();++i){auto path=root/"data"/std::string(initial_textures[i]);
            auto* surface=SDL_LoadPNG(utf8(path).c_str());if(!surface)throw SDLError("load "+utf8(path));
            textures[i]=SDL_CreateTextureFromSurface(renderer,surface);SDL_DestroySurface(surface);if(!textures[i])throw SDLError("create texture");
            check(SDL_GetTextureSize(textures[i],&texsize[i].x,&texsize[i].y),"texture size");
            SDL_SetTextureScaleMode(textures[i],i<2?SDL_SCALEMODE_NEAREST:SDL_SCALEMODE_LINEAR);SDL_SetTextureBlendMode(textures[i],SDL_BLENDMODE_BLEND);++texture_count;
        }
        for(const auto& a:atlas)if(a.x+a.w>texsize[a.texture].x||a.y+a.h>texsize[a.texture].y)throw std::runtime_error("atlas rectangle outside original texture");
        audio.open(root/"wav",mute);
        std::cout<<"SDL "<<SDL_GetVersion()<<" renderer="<<SDL_GetRendererName(renderer)<<" textures="<<texture_count<<" audio="<<audio.loaded<<'\n';
    }
    void fill(SDL_FRect d,std::uint32_t c){color(renderer,c);check(SDL_RenderFillRect(renderer,&d),"fill rectangle");++draw_calls;}
    void line(Vec2 a,Vec2 b,std::uint32_t c){color(renderer,c);check(SDL_RenderLine(renderer,a.x,a.y,b.x,b.y),"line");++draw_calls;}
    void texture(unsigned i,const SDL_FRect* src,const SDL_FRect& dst,std::uint32_t c=0xffffffffu,SDL_BlendMode blend=SDL_BLENDMODE_BLEND){
        auto col=rgba(c);auto* t=textures.at(i);SDL_SetTextureColorModFloat(t,col.r,col.g,col.b);SDL_SetTextureAlphaModFloat(t,col.a);SDL_SetTextureBlendMode(t,blend);
        check(SDL_RenderTexture(renderer,t,src,&dst),"render texture");++draw_calls;
    }
    void geometry(int tex,const SDL_Vertex* v,int n,const int* indices,int ni,SDL_BlendMode blend=SDL_BLENDMODE_BLEND){
        SDL_Texture* t=tex<0?nullptr:textures.at(unsigned(tex));if(t)SDL_SetTextureBlendMode(t,blend);else SDL_SetRenderDrawBlendMode(renderer,blend);
        check(SDL_RenderGeometry(renderer,t,v,n,indices,ni),"render geometry");++draw_calls;SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    }
    void sprite(unsigned id,const Affine2& m,Vec2 cam,std::uint32_t c,SDL_BlendMode blend=SDL_BLENDMODE_BLEND){
        if(id>=atlas.size())return;
        const auto& a=atlas[id];const auto sz=texsize[a.texture];const auto col=rgba(c?c:0xffffffffu);
        std::array<SDL_Vertex,4> v{};
        for(unsigned j=0;j<4;++j){const float px=(j&1?a.w:0)-a.anchor_x,py=(j&2?a.h:0)-a.anchor_y;
            v[j]={{m.a*px+m.c*py+m.x+cam.x,m.b*px+m.d*py+m.y+cam.y},col,{(a.x+(j&1?a.w:0))/sz.x,(a.y+(j&2?a.h:0))/sz.y}};}
        const int idx[]={0,1,2,2,1,3};geometry(static_cast<int>(a.texture),v.data(),4,idx,6,blend);
    }
    void pattern(unsigned id,float x,float y,std::uint32_t c=0xffffffffu,float scale=1){sprite(id,{scale,0,0,scale,x,y},{},c);}
    void text(std::string_view s,float x,float y,unsigned font=2,std::uint32_t c=0xffddddff,float scale=1){
        const auto& f=startup_fonts.at(font);const float start=x;
        for(unsigned char ch:s){
            if(ch=='\n'){x=start;y+=f.height*scale;continue;}
            if(glyph_drawn(f,ch)){auto g=glyph_rect(font,ch);SDL_FRect src{float(g.x),float(g.y),float(g.w),float(g.h)};
                if(src.x+src.w<=texsize[f.texture_index].x&&src.y+src.h<=texsize[f.texture_index].y){SDL_FRect dst{x,y,src.w*scale,src.h*scale};texture(f.texture_index,&src,dst,c);}}
            if(ch==' '||glyph_supported(f,ch))x+=f.width*scale;
        }
    }
    void centered(std::string_view s,float y,unsigned font=2,std::uint32_t c=0xffddddff,float scale=1){
        for(;;){auto n=s.find('\n');auto ln=s.substr(0,n);text(ln,(640-text_width(ln,font,scale))*.5f,y,font,c,scale);if(n==std::string_view::npos)break;s.remove_prefix(n+1);y+=startup_fonts.at(font).height*scale;}
    }
    void atlas_button(unsigned id,std::string_view label,float x,float y,std::uint16_t flags){
        auto tint=modulate_argb(button_color(flags),0xffffffffu);pattern(id,x,y,tint);
        if(!label.empty())text(label,x-text_width(label,2)*.5f,y+11,2,tint);
    }
    void begin(Vec2 offset,float t,bool background=true,const BackgroundMotion* scene=nullptr){
        camera=offset;draw_calls=0;SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);color(renderer,0xff000000);check(SDL_RenderClear(renderer),"clear renderer");
        { // Source 0040A630: scrolling textures & 600-unit circular arena; port approximation.
            const Vec2 arena_center{camera.x+(scene?scene->shake.x:0),camera.y+(scene?scene->shake.y:0)};
            const auto tint=scene?scene->tint(background):(background?0xff24234du:0xff48469au);
            auto tiles=[&](unsigned tex,Vec2 origin,std::uint32_t c){
                const float w=texsize[tex].x,h=texsize[tex].y;
                const float sx=origin.x+std::floor(-origin.x/w)*w,sy=origin.y+std::floor(-origin.y/h)*h;
                for(float y=sy;y<480;y+=h)for(float x=sx;x<640;x+=w)texture(tex,nullptr,{x,y,w,h},c,SDL_BLENDMODE_ADD);
            };
            if(background){
                if(scene){for(auto uv:scene->uv)tiles(4,{arena_center.x-uv.x*texsize[4].x,arena_center.y-uv.y*texsize[4].y},tint);
                    if(scene->flash_u>=0)tiles(6,{-scene->flash_u*texsize[6].x,0},tint);}
                else tiles(4,{camera.x+t*12,camera.y+t*9},tint);
            }
            // Tile the honeycomb only in the arena, using a fan with repeated coordinates.
            constexpr int N=static_cast<int>(arena_segments(600));std::array<SDL_Vertex,N+2> v{};
            auto col=rgba(tint);v[0]={point(arena_center),col,{0,0}};
            for(int i=0;i<=N;++i){const float a=2*pi*i/N;Vec2 d{std::sin(a)*600,-std::cos(a)*600};v[i+1]={{arena_center.x+d.x,arena_center.y+d.y},col,{d.x/256,d.y/256}};}
            // Clip each honeycomb tile against the convex arena polygon. This
            // avoids relying on backend-specific UV wrapping and gives the same
            // edge on the hardware and software renderers.
            const float tile=256.f;
            const float startx=arena_center.x+std::floor(-arena_center.x/tile)*tile;
            const float starty=arena_center.y+std::floor(-arena_center.y/tile)*tile;
            for(float y=starty;y<480;y+=tile)for(float x=startx;x<640;x+=tile){
                std::vector<Vec2> poly{{x,y},{x+tile,y},{x+tile,y+tile},{x,y+tile}};
                for(int i=0;i<N&&!poly.empty();++i){
                    const auto a=v[i+1].position,b=v[i+2].position;
                    auto side=[&](Vec2 q){return (b.x-a.x)*(q.y-a.y)-(b.y-a.y)*(q.x-a.x);};
                    std::vector<Vec2> clipped;clipped.reserve(poly.size()+1);
                    Vec2 p=poly.back();float dp=side(p);
                    for(Vec2 q:poly){float dq=side(q);if((dp>=0)!=(dq>=0)){float k=dp/(dp-dq);clipped.push_back({p.x+(q.x-p.x)*k,p.y+(q.y-p.y)*k});}if(dq>=0)clipped.push_back(q);p=q;dp=dq;}
                    poly=std::move(clipped);
                }
                if(poly.size()<3)continue;
                std::vector<SDL_Vertex> verts;std::vector<int> indices;verts.reserve(poly.size());
                for(auto p:poly)verts.push_back({point(p),col,{std::clamp((p.x-x)/tile,0.f,1.f),std::clamp((p.y-y)/tile,0.f,1.f)}});
                for(int i=1;i+1<int(verts.size());++i){indices.push_back(0);indices.push_back(i);indices.push_back(i+1);}
                geometry(5,verts.data(),int(verts.size()),indices.data(),int(indices.size()),SDL_BLENDMODE_ADD);
            }
            for(int i=0;i<N;++i)line({v[i+1].position.x,v[i+1].position.y},{v[i+2].position.x,v[i+2].position.y},0xffffffffu);
        }
    }
    void player_sprite(const PlayerSprite& s)override{sprite(s.index,s.transform,camera,s.color,s.index==13?SDL_BLENDMODE_ADD:SDL_BLENDMODE_BLEND);}
    void enemy_sprite(const EnemySprite& s)override{sprite(s.index,s.transform,camera,s.color,s.index==17?SDL_BLENDMODE_ADD:SDL_BLENDMODE_BLEND);}
    void trail(const TrailStrip& t)override{if(t.count<4)return;std::array<SDL_Vertex,60> v{};std::array<int,174> ix{};unsigned n=std::min(t.count,60u);for(unsigned i=0;i<n;++i)v[i]={point(t.vertices[i].position),rgba(t.vertices[i].color),{t.vertices[i].u,t.vertices[i].v}};
        for(unsigned i=0;i<n-2;++i){ix[3*i]=int(i);ix[3*i+1]=int(i+1);ix[3*i+2]=int(i+2);}geometry(8,v.data(),int(n),ix.data(),int(3*(n-2)),SDL_BLENDMODE_ADD);}
    void core_indicator(const CoreIndicator& c)override{
        // Binary 004416F8: exact three indicator vertices, transformed in 00404980.
        constexpr std::array<Vec2,3> shape{{{0,-9},{6,9},{-6,9}}};
        std::array<SDL_Vertex,3> v{};const float sn=std::sin(c.angle),cs=std::cos(c.angle);
        for(unsigned i=0;i<3;++i){auto p=shape[i];v[i]={{c.position.x+(p.x*cs-p.y*sn)*c.scale,c.position.y+(p.x*sn+p.y*cs)*c.scale},rgba(c.color),{}};}
        geometry(-1,v.data(),3,nullptr,0);
    }
    void effect(const EffectDraw& d)override{
        if(d.id==0x4001){text(d.text,d.text_position.x,d.text_position.y,1,d.color);return;}
        if(d.id==0x4000&&d.count>=2){auto p=d.vertices[0].position;float a=d.vertices[1].z;for(int i=0;i<8;++i){auto q=heading(a+i*pi/4,24);line(p,{p.x+q.x,p.y+q.y},d.color);}return;}
        if(d.id==0x4002&&d.count>=8){for(unsigned i=0;i<3;++i){line(d.vertices[i].position,d.vertices[i+1].position,d.color);line(d.vertices[i+4].position,d.vertices[i+5].position,d.color);}return;}
        if(d.id==0x4003&&d.count>=4){std::array<SDL_Vertex,13> v{};std::array<int,33> ix{};const unsigned n=std::min(d.count,13u);for(unsigned i=0;i<n;++i){const auto& a=d.vertices[i];v[i]={point(a.position),rgba(d.color),{a.u,std::clamp(a.v,0.f,1.f)}};}for(unsigned i=1;i+1<n;++i){ix[(i-1)*3]=0;ix[(i-1)*3+1]=int(i);ix[(i-1)*3+2]=int(i+1);}geometry(7,v.data(),int(n),ix.data(),int((n-2)*3),SDL_BLENDMODE_ADD);}
    }
    void sound(PlayerSound s)override{switch(s){case PlayerSound::hit:audio.play(4);break;case PlayerSound::reflect:audio.play(5);break;case PlayerSound::capture:audio.play(6);break;}}
    void sound(CombatSound s)override{unsigned i=2+static_cast<unsigned>(s)/44;audio.play(i);}
    void hud(const SessionStatus& s)override{
        // 00409F40: 10-digit score, large seconds and separate 60 Hz fractional field.
        char tmp[80];std::snprintf(tmp,sizeof tmp,"%010u",s.points);text(tmp,8,8,3,hud_gold);
        const auto tint=s.remaining_ticks<=0||(s.remaining_ticks<600&&(s.hud_motion.frames&2))?hud_alert:hud_gold;
        std::snprintf(tmp,sizeof tmp,"%03d",s.remaining_ticks/60);text(tmp,444,4,4,tint);
        std::snprintf(tmp,sizeof tmp,"%02d",s.remaining_ticks%60);text(tmp,568,50,3,tint);
        float x=8;unsigned remaining=s.hud_motion.markers;
        for(unsigned n=remaining/10;n&&x+16<=632;--n,x+=16)pattern(15,x,472,0xffff1a5bu);
        for(unsigned n=remaining%10;n&&x+9<=632;--n,x+=9)pattern(16,x,472,0xffff1a5bu);
        if(s.hud_motion.penalty_visible()&&s.phase==SessionPhase::active)centered("-10SEC",264,3,0xffff1a5bu);
        if(s.replay)text("REPLAY",8,37,2,0xa0ffe066u); // port indicator
        if(!s.message.empty()&&s.phase!=SessionPhase::name_entry&&s.message_height>=1){
            const float h=s.message_height;SDL_Rect clip{0,int(240-h*.5f),640,int(h)};
            check(SDL_SetRenderClipRect(renderer,&clip),"message clip");fill({0,240-h*.5f,640,h},0xc024234d);
            if(s.phase==SessionPhase::ready)centered("STAGE "+std::to_string(s.stage)+"\n\nREADY\n\nGO!",228-s.message_scroll,3,0xffff1a5bu);
            else centered(s.message,228,3,0xffff1a5bu);
            check(SDL_SetRenderClipRect(renderer,nullptr),"reset message clip");
        }
    }
    void button(std::string_view label,float x,float y,float w,bool active){fill({x,y,w,30},active?0xb0454673:0xa01e2641);color(renderer,button_color(active?0x20:0));SDL_FRect r{x,y,w,30};check(SDL_RenderRect(renderer,&r),"menu outline");text(label,x+(w-text_width(label,2))*.5f,y+10,2,button_color(active?0x20:0));}
    void capture(const fs::path& f){auto* s=SDL_RenderReadPixels(renderer,nullptr);if(!s)throw SDLError("read framebuffer");bool ok=SDL_SavePNG(s,utf8(f).c_str());SDL_DestroySurface(s);check(ok,"save framebuffer PNG");}
    void present(){check(SDL_RenderPresent(renderer),"present renderer");}
};
struct Args {
    fs::path assets=".",state="rh_state",replay,capture;
    unsigned start=0,frames=0;bool software=false,mute=false,fullscreen=false,ui_smoke=false,require_audio=false,verify_replay=false;
};
unsigned parse_uint(const std::string& value,const std::string& option){
    unsigned result=0;
    auto parsed=std::from_chars(value.data(),value.data()+value.size(),result);
    if(parsed.ec!=std::errc{}||parsed.ptr!=value.data()+value.size()||result==0)throw std::runtime_error("invalid positive integer for "+option+": "+value);
    return result;
}
Args arguments(int argc,char** argv){Args a;for(int i=1;i<argc;++i){std::string v=argv[i];auto next=[&](){if(i+1==argc)throw std::runtime_error("missing argument for "+v);return std::string(argv[++i]);};
    if(v=="--assets")a.assets=fs::u8path(next());else if(v=="--state-dir")a.state=fs::u8path(next());else if(v=="--replay")a.replay=fs::u8path(next());else if(v=="--capture")a.capture=fs::u8path(next());else if(v=="--start")a.start=parse_uint(next(),v);else if(v=="--smoke")a.frames=parse_uint(next(),v);else if(v=="--smoke-ui"){a.ui_smoke=true;a.frames=1;}else if(v=="--software")a.software=true;else if(v=="--mute")a.mute=true;else if(v=="--verify-replay")a.verify_replay=true;else if(v=="--require-audio")a.require_audio=true;else if(v=="--fullscreen")a.fullscreen=true;else if(v=="--help"){std::cout<<"rayhound --assets ORIGINAL [--state-dir DIR] [--start STAGE|--replay FILE] [--software] [--mute] [--fullscreen] [--smoke FRAMES --capture PNG] [--smoke-ui] [--verify-replay]\n";std::exit(0);}else throw std::runtime_error("unknown argument: "+v);
    }if((a.verify_replay&&(!a.frames||a.replay.empty()))||a.frames>100000||a.start>10921||(!a.replay.empty()&&a.start)||(a.ui_smoke&&(a.start||!a.replay.empty())))throw std::runtime_error("invalid command-line arguments");return a;}
enum class Screen {title,game,replays,options,scores};
struct Input {
    MouseFrame mouse;bool quit=false,back=false,activate=false,up=false,down=false,left=false,right=false,fullscreen=false,backspace=false;
    bool focus_lost=false,mouse_moved=false,scores=false;std::string typed;
};
std::uint32_t button_mask(Uint8 b){return b==SDL_BUTTON_LEFT?1u:b==SDL_BUTTON_RIGHT?2u:b==SDL_BUTTON_MIDDLE?4u:0u;}
struct InputQueue {
    std::uint32_t held=0;Vec2 absolute{};Input pending;
    void reset(){held=0;pending={};SDL_GetRelativeMouseState(nullptr,nullptr);}
    void mode_changed(SDL_Renderer* r){
        pending.mouse.relative={};pending.mouse.pressed=pending.mouse.released=0;
        SDL_GetRelativeMouseState(nullptr,nullptr);float x=0,y=0;auto state=SDL_GetMouseState(&x,&y);
        held=(state&SDL_BUTTON_LMASK?1u:0u)|(state&SDL_BUTTON_RMASK?2u:0u)|(state&SDL_BUTTON_MMASK?4u:0u);
        SDL_RenderCoordinatesFromWindow(r,x,y,&absolute.x,&absolute.y);
    }
    void pump(SDL_Renderer* r){SDL_Event ev;while(SDL_PollEvent(&ev)){
        switch(ev.type){
        case SDL_EVENT_QUIT:pending.quit=true;break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:pending.focus_lost=true;pending.mouse.released|=held;held=0;pending.mouse.relative={};pending.mouse.pressed=0;break;
        case SDL_EVENT_MOUSE_MOTION:{pending.mouse_moved=true;auto& m=ev.motion;pending.mouse.relative.x+=m.xrel;pending.mouse.relative.y+=m.yrel;SDL_RenderCoordinatesFromWindow(r,m.x,m.y,&absolute.x,&absolute.y);break;}
        case SDL_EVENT_MOUSE_BUTTON_DOWN:{auto mask=button_mask(ev.button.button);pending.mouse.pressed|=mask&~held;held|=mask;SDL_RenderCoordinatesFromWindow(r,ev.button.x,ev.button.y,&absolute.x,&absolute.y);break;}
        case SDL_EVENT_MOUSE_BUTTON_UP:{auto mask=button_mask(ev.button.button);pending.mouse.released|=mask&held;held&=~mask;break;}
        case SDL_EVENT_KEY_DOWN:if(!ev.key.repeat){switch(ev.key.key){case SDLK_ESCAPE:pending.back=true;break;case SDLK_F11:pending.fullscreen=true;break;case SDLK_F2:pending.scores=true;break;case SDLK_RETURN:if(ev.key.mod&SDL_KMOD_ALT)pending.fullscreen=true;else pending.activate=true;break;case SDLK_UP:pending.up=true;break;case SDLK_DOWN:pending.down=true;break;case SDLK_LEFT:pending.left=true;break;case SDLK_RIGHT:pending.right=true;break;case SDLK_BACKSPACE:pending.backspace=true;break;default:break;}}break;
        case SDL_EVENT_TEXT_INPUT:pending.typed+=ev.text.text;break;
        default:break;}
    }}
    Input take(){auto out=std::move(pending);pending={};out.mouse.held=held;out.mouse.absolute=absolute;return out;}
};
struct App {
    Args args;Frontend& out;GameSession game;TitleMenu title;MsvcRandom demo_rng{1983};Screen screen=Screen::title;
    InputQueue input;bool save_blocked=false;bool quit=false,relative=false,fullscreen=false,is_demo=false,text_input=false,keyboard_title=true,keyboard_options=true,reset_armed=false,title_reveal_all=false;unsigned title_frames=0,selected=0,pause_selected=0,session_frames=0,replay_frames=0;std::size_t written_replays=0;float t=0;std::string name,error;std::vector<ReplayEntry> catalog;
    explicit App(Args a,Frontend& f):args(std::move(a)),out(f),game(&out){
        {const auto path=args.state/"rh.sav";std::error_code ec;
        if(fs::exists(path,ec)||ec){auto bytes=read_bytes(path,1024*1024);auto decoded=bytes?decode_save(*bytes):std::nullopt;
            if(decoded)game.save_data()=*decoded;
            else{save_blocked=true;std::cerr<<"Save unreadable or invalid; preserving it. Use --state-dir for a new profile: "<<path<<'\n';}}}
        normalize_options(game.save_data().options);title.configure(game.save_data().statistics.furthest_stage);gain();fullscreen=args.fullscreen;if(fullscreen)check(SDL_SetWindowFullscreen(out.window,true),"fullscreen");
        if(args.start)start_live(args.start);else if(!args.replay.empty()&&!start_replay(args.replay,false))throw std::runtime_error(error);
    }
    void gain(){out.audio.ui_gain=out.audio.game_gain=std::clamp(game.save_data().options.volume1/100.f,0.f,1.f);}
    void save(){if(args.frames||save_blocked)return;std::error_code ec;fs::create_directories(args.state,ec);if(ec||!write_bytes(args.state/"rh.sav",encode_save(game.save_data(),0x93)))std::cerr<<"Could not write save\n";}
    void persist_replays(){const auto& all=game.completed_replays();while(written_replays<all.size()){const auto& r=all[written_replays];if(args.frames){++written_replays;continue;}std::error_code ec;fs::create_directories(args.state/"rec",ec);if(ec||!write_bytes(args.state/"rec"/stage_replay_name(r.header.stage),encode_replay(r))){std::cerr<<"Could not write replay\n";break;}++written_replays;}}
    void start_live(unsigned stage){if(!game.start_live(stage,game.save_data().options,static_cast<std::uint32_t>(args.frames?42:SDL_GetTicks()))){error="COULD NOT START GAME";return;}screen=Screen::game;is_demo=false;written_replays=0;session_frames=replay_frames=0;name.clear();pause_selected=0;out.audio.play(0);}
    bool start_replay(const fs::path& p,bool demo){auto r=open_replay({p,p.stem().u8string()});if(!r||r->samples.empty()||!game.start_replay(*r)){error="INVALID REPLAY FILE";return false;}screen=Screen::game;is_demo=demo;written_replays=0;session_frames=0;replay_frames=static_cast<unsigned>(r->samples.size());name.clear();return true;}
    void back_title(){if(screen==Screen::game){game.finish();persist_replays();save();}screen=Screen::title;selected=0;keyboard_title=true;title_frames=0;title_reveal_all=false;is_demo=false;title.configure(game.save_data().statistics.furthest_stage,title.selected());error.clear();}
    void open_replays(){catalog=list_replays(args.state/"rec");for(auto& r:list_replays(args.assets/"rec")){if(std::none_of(catalog.begin(),catalog.end(),[&](const auto& e){return e.path==r.path;})&&catalog.size()<100)catalog.push_back(r);}screen=Screen::replays;selected=0;}
    void menu_choice(unsigned index){out.audio.play(0);switch(index){case 0:start_live(title.start_stage());break;case 1:open_replays();break;case 2:screen=Screen::options;selected=0;keyboard_options=true;reset_armed=false;break;case 3:quit=true;break;default:break;}}
    bool hover(const Input& i,float x,float y,float w){return i.mouse.absolute.x>=x&&i.mouse.absolute.x<x+w&&i.mouse.absolute.y>=y&&i.mouse.absolute.y<y+30;}
    void nav(const Input& i,unsigned n){auto before=selected;if(i.up)selected=(selected+n-1)%n;if(i.down)selected=(selected+1)%n;if(selected!=before)out.audio.play(1);}
    bool clicked(const Input& i,unsigned idx,float x,float y,float w){if(hover(i,x,y,w)&&i.mouse.pressed&1){selected=idx;return true;}return false;}
    void leave_options(bool commit){if(commit&&reset_armed)game.save_data().reset(4);reset_armed=false;save();back_title();}
    bool option_enabled(unsigned group)const{const auto& o=game.save_data().options;switch(group){case 0:return fullscreen;case 4:return o.flag0!=0;case 5:return o.flag1!=0;case 6:return o.byte10>=50;case 7:return o.byte11>=50;case 8:return reset_armed;default:return false;}}
    void option_change(int direction,bool toggle=false){auto& o=game.save_data().options;bool on=toggle?!option_enabled(selected):direction>0;switch(selected){
        case 0:if(on!=fullscreen){if(SDL_SetWindowFullscreen(out.window,on))fullscreen=on;else std::cerr<<"Fullscreen: "<<SDL_GetError()<<'\n';}break;
        case 1:o.volume0=static_cast<std::int16_t>(std::clamp(int(o.volume0)+10*direction,0,100));break;
        case 2:o.volume1=static_cast<std::int16_t>(std::clamp(int(o.volume1)+10*direction,0,100));break;
        case 3:o.radius_setting=static_cast<std::int16_t>(std::clamp(int(o.radius_setting)+10*direction,10,320));break;
        case 4:o.flag0=on;break;case 5:o.flag1=on;break;case 6:o.byte10=on?255:0;break;case 7:o.byte11=on?255:0;break;
        case 8:reset_armed=!reset_armed;break;case 9:leave_options(true);break;}gain();out.audio.play(1);}
    void commit_pause(){
        if(reset_armed)game.save_data().reset(4);
        reset_armed=false;game.apply_live_options(game.save_data().options);save();
    }
    void draw_options(bool in_pause){
        const auto& o=game.save_data().options;const float shift=in_pause?pause_option_shift:0;
        const int hit=in_pause?pause_option_hit(input.absolute.x,input.absolute.y):option_hit(input.absolute.x,input.absolute.y);
        for(unsigned g=0;g<option_labels.size();++g){auto label=option_labels[g];out.text(label,option_x(g)+shift-text_width(label,2)*.5f,option_y(g),2,0xff959eff);}
        for(unsigned g=1;g<=3;++g){auto val=std::to_string(g==1?o.volume0:g==2?o.volume1:o.radius_setting);out.text(val,option_x(g)+shift-text_width(val,2)*.5f,option_y(g)+26,2,0xffffe066);}
        for(unsigned j=0;j<option_controls.size()-(in_pause?1u:0u);++j){const auto& b=option_controls[j];const bool toggle=b.group==0||(b.group>=4&&b.group<=7);const bool checked=(toggle&&option_enabled(b.group)==(b.direction>0))||(b.group==8&&reset_armed);const bool hot=(!in_pause&&keyboard_options)?selected==b.group:hit==int(j);out.atlas_button(b.pattern,b.label,b.x+shift,b.y,(checked?0x10:0)|(hot?0x20:0));}
        if(!in_pause)out.text("OPTION",400,418,3,0xffff1a5b);
    }
    void draw_name(){
        out.fill({0,94,640,292},0x9024234du);
        out.centered("YOU GOT A HIGH SCORE!",110,2,0xffff1a5bu);
        out.centered("PLEASE ENTER YOUR NAME",126,2,0xffff1a5bu);
        auto visible=name;visible.resize(3,'-');out.centered(visible,144,3,0xffff1a5bu);
        const int hot=name_key_hit(input.absolute.x,input.absolute.y);
        for(unsigned j=0;j<48;++j){auto b=name_key_bounds(j);std::string_view label=j==0?"BACK":j==1?"END":name_characters.substr(j-2,1);out.atlas_button(j<2?5:4,label,b.x+b.w*.5f,b.y,hot==int(j)?0x20:0);}
    }
    void draw_title_scores(){// 004073B0: fixed-width table and rank suffixes; progressive reveal.
        unsigned reveal=title_reveal_all?10000u:title_frames/2;
        auto row=[&](std::string_view text,unsigned n){auto count=std::min<std::size_t>(reveal,text.size());if(count)out.text(text.substr(0,count),320,40+24.f*n,1,0xffff1a5b);reveal-=static_cast<unsigned>(count);if(reveal)--reveal;};
        row("     NAME   SCORE   STAGE",0);unsigned n=0;for(const auto& record:game.save_data().scores){++n;char buf[64];const char* suffix=n==1?"ST":n==2?"ND":n==3?"RD":"TH";std::snprintf(buf,sizeof buf,"%s%2u%s %.3s %010u %02u-%02u",(n%2==0)?" ":"",n,suffix,record.name.data(),record.points,unsigned(record.start_stage),unsigned(record.end_stage));row(buf,n);}
    }
    void step(Input i){t+=fixed_dt;if(i.quit)quit=true;if(i.fullscreen){const bool want=!fullscreen;if(SDL_SetWindowFullscreen(out.window,want))fullscreen=want;else std::cerr<<"Fullscreen: "<<SDL_GetError()<<'\n';}
        switch(screen){
        case Screen::title:{
            const bool unlocked=title.maximum()!=0;
            ++title_frames;if(i.scores){screen=Screen::scores;selected=0;break;}
            if(i.up||i.down||i.activate)keyboard_title=true;
            if(i.mouse_moved||(i.mouse.pressed&1))keyboard_title=false;
            nav(i,4);if(i.left&&unlocked)title.choose(4);if(i.right&&unlocked)title.choose(5);
            const int hit=title_hit(i.mouse.absolute.x,i.mouse.absolute.y,unlocked);
            if(i.back){quit=true;break;}
            if(i.mouse.pressed&1){if(hit>=0&&hit<4){menu_choice(unsigned(hit));break;}
                if(hit>=4){title.choose(unsigned(hit));out.audio.play(1);}else title_reveal_all=true;}
            else if(i.activate){menu_choice(selected);break;}
            bool interacted=i.up||i.down||i.left||i.right||i.activate||i.mouse.pressed||i.mouse_moved;
            if(!args.frames&&title.idle(fixed_dt,interacted)){auto list=list_replays(args.assets/"rec",10);if(!list.empty())start_replay(list[demo_rng.next()%list.size()].path,true);}break;}
        case Screen::replays:{if(i.back){back_title();break;}unsigned n=static_cast<unsigned>(catalog.size())+1;nav(i,n);unsigned top=selected>7?selected-7:0;bool go=i.activate;for(unsigned k=top;k<std::min(top+8,n);++k)if(clicked(i,k,120,104+(k-top)*40,400))go=true;if(go){if(selected==catalog.size())back_title();else start_replay(catalog[selected].path,false);}break;}
        case Screen::options:{if(i.back){leave_options(false);break;}if(i.up||i.down||i.left||i.right||i.activate)keyboard_options=true;if(i.mouse_moved||(i.mouse.pressed&1))keyboard_options=false;nav(i,10);if(i.mouse.pressed&1){const int hit=option_hit(i.mouse.absolute.x,i.mouse.absolute.y);if(hit>=0){const auto& b=option_controls[unsigned(hit)];selected=b.group;option_change(b.direction);}}else if(i.left)option_change(-1);else if(i.right)option_change(1);else if(i.activate)option_change(1,true);break;}
        case Screen::scores:if(i.back||i.activate||i.mouse.pressed&1)back_title();break;
        case Screen::game:{const bool was_paused=game.status().paused;if(is_demo&&(i.back||i.mouse.pressed||i.activate||i.mouse.relative.x||i.mouse.relative.y)){back_title();break;}
            const auto before=game.status().phase;
            if(before==SessionPhase::name_entry){
                if(i.backspace&&!name.empty())name.pop_back();
                for(unsigned char c:i.typed){if(c>='a'&&c<='z')c=static_cast<unsigned char>(c-32);if(name.size()<3&&name_characters.find(char(c))!=std::string_view::npos)name.push_back(char(c));}
                int key=(i.mouse.pressed&1)?name_key_hit(i.mouse.absolute.x,i.mouse.absolute.y):-1;
                if(key>=0)out.audio.play(0);
                if(key==0&&!name.empty())name.pop_back();else if(key>=2&&name.size()<3)name.push_back(name_characters[unsigned(key-2)]);
                if(key==1||i.activate||i.back){if(game.submit_name(name))back_title();}break;
            }
            if(i.focus_lost&&!game.status().replay){game.pause(true);i.mouse.pressed=0;i.mouse.relative={};}
            if(i.back&&game.status().replay){back_title();break;}
            if(i.back&&!game.status().paused){game.pause(true);i.mouse={};}
            else if(game.status().paused&&was_paused&&!i.focus_lost){
                if(i.up||i.down)pause_selected=1-pause_selected;
                const int b=(i.mouse.pressed&1)?pause_hit(i.mouse.absolute.x,i.mouse.absolute.y):-1;
                if(b>=0)pause_selected=unsigned(b);
                const bool resume=i.back||((i.mouse.pressed&2)&&game.save_data().options.flag1);
                if(b>=0||i.activate||resume){
                    commit_pause();
                    if(!resume&&pause_selected){back_title();break;}
                    game.pause(false);i.mouse={};out.audio.play(0);
                }else if(i.mouse.pressed&1){
                    const int hit=pause_option_hit(i.mouse.absolute.x,i.mouse.absolute.y);
                    if(hit>=0){const auto& control=option_controls[unsigned(hit)];selected=control.group;option_change(control.direction);}
                    i.mouse.pressed=0;
                }else i.mouse.pressed&=~2u;
            }
            game.step(i.mouse);
            if(!was_paused&&game.status().paused){pause_selected=0;reset_armed=false;}
            if(!game.status().paused)++session_frames;
            persist_replays();
            if(game.status().phase==SessionPhase::finished||(!args.frames&&replay_frames&&game.replay_samples_consumed()>=replay_frames)){back_title();}break;}
        }
        const bool want=screen==Screen::game&&!game.status().paused&&!game.status().replay&&game.status().phase!=SessionPhase::name_entry;
        if(want!=relative&&!args.frames){if(SDL_SetWindowRelativeMouseMode(out.window,want)){relative=want;input.mode_changed(out.renderer);}else std::cerr<<"Relative mouse mode: "<<SDL_GetError()<<'\n';}
        const bool want_text=screen==Screen::game&&game.status().phase==SessionPhase::name_entry;
        if(want_text!=text_input&&!args.frames){if(want_text)SDL_StartTextInput(out.window);else SDL_StopTextInput(out.window);text_input=want_text;}
    }
    void draw(){auto cam=screen==Screen::game?game.player_controller().camera.offset:Vec2{320,240};out.begin(cam,t,game.save_data().options.byte10>=50,screen==Screen::game?&game.background():nullptr);
        switch(screen){
        case Screen::title:{
            const bool unlocked=title.maximum()!=0;const float y=title_origin_y(unlocked);
            // Steady-state screen from 00407EF0; animated intro still pending.
            for(unsigned j=0;j<3;++j)out.pattern(j,0,title_logo_y,0xffffffffu);
            const int hot=keyboard_title?int(selected):title_hit(input.absolute.x,input.absolute.y,unlocked);
            for(unsigned j=0;j<original_title_buttons.size();++j){const auto& b=original_title_buttons[j];
                if(b.unlock_required&&!unlocked)continue;
                out.atlas_button(b.pattern,b.label,title_origin_x+b.x,y+b.y,hot==int(j)?0x20:0);}
            if(unlocked){char stage[16];std::snprintf(stage,sizeof stage,"%02u",title.start_stage());out.text("STAGE SELECT",title_origin_x-text_width("STAGE SELECT",1)*.5f,y+202,1,0xff7077cb);out.text(stage,title_origin_x-text_width(stage,2)*.5f,y+226,2,0xff7077cb);}
            draw_title_scores();break;}
        case Screen::replays:{out.fill({0,0,640,480},0xb0000018);out.centered("REPLAY",35,3);unsigned n=static_cast<unsigned>(catalog.size())+1,top=selected>7?selected-7:0;for(unsigned k=top;k<std::min(n,top+8);++k){auto label=k<catalog.size()?catalog[k].label:"BACK";if(label.size()>24)label.resize(24);out.button(label,120,104+(k-top)*40,400,k==selected);}break;}
        case Screen::options:draw_options(false);break;
        case Screen::scores:{out.fill({0,0,640,480},0xb0000018);out.centered("HIGH SCORES",35,3);unsigned n=0;for(const auto& score:game.save_data().scores){char tmp[96];std::snprintf(tmp,sizeof tmp,"%2u  %.3s  %08u  %02u-%02u",n+1,score.name.data(),score.points,unsigned(score.start_stage),unsigned(score.end_stage));out.text(tmp,80,100+30*n++,2);}out.centered("ENTER / ESC TO RETURN",426,2);break;}
        case Screen::game:game.draw();
            if(game.status().paused){out.fill({0,0,640,480},0xbe121224u);out.text("PAUSE",432,418,3,0xffff1a5bu);const int hot=pause_hit(input.absolute.x,input.absolute.y);for(unsigned j=0;j<2;++j)out.atlas_button(6,pause_labels[j],120,pause_bounds[j].y,(hot==int(j)||(hot<0&&j==pause_selected))?0x20:0);draw_options(true);}
            if(game.status().phase==SessionPhase::name_entry)draw_name();
            break;
        }if(!error.empty())out.centered(error,458,0,0xffff8080);
    }
};
// Compare selected gameplay fields, not object padding, pointer values or draw calls.
// This diagnostic checks frontend independence, not original-executable equivalence.
std::uint64_t state_digest(const GameSession& g){
    std::uint64_t h=14695981039346656037ull;
    auto u=[&](std::uint32_t x){for(unsigned i=0;i<4;++i){h^=(x>>(8*i))&255u;h*=1099511628211ull;}};
    auto f=[&](float x){std::uint32_t bits;std::memcpy(&bits,&x,sizeof bits);u(bits);};
    auto v=[&](Vec2 p){f(p.x);f(p.y);};
    const auto& s=g.status();u(unsigned(s.phase));u(s.stage);u(s.start_stage);u(s.total_enemies);u(s.remaining_enemies);u(s.defeated);u(s.hits);u(s.remaining_ticks);u(s.pending_ticks);u(s.stage_start_ticks);u(s.bonus);u(s.elapsed_ticks);u(s.points);u(s.paused);u(s.replay);f(s.message_height);f(s.message_scroll);u(s.hud_motion.markers);u(s.hud_motion.marker_countdown);u(s.hud_motion.frames);u(s.hud_motion.penalty_age);const auto& bg=g.background();for(float a:bg.direction)f(a);for(auto uv:bg.uv)v(uv);f(bg.flash_u);f(bg.strength);v(bg.shake);u(g.random_state());u(static_cast<unsigned>(g.replay_samples_consumed()));
    const auto& m=g.entities();u(m.flags);u(m.tick);u(g.wave().remaining());
    for(unsigned i=0;i<5;++i){const auto& pool=m.pool(i);u(pool.count());for(const Entity* e=pool.first();e;e=pool.next(*e)){
        u(e->id);u(e->replacement_id);u(e->flags);u(e->category);u(e->chara_flags);u(e->generation());v(e->local_position);v(e->world_position);v(e->local_scale);v(e->world_endpoint);f(e->local_angle);f(e->world_angle);u(e->interaction_token);u(e->behavior_state);f(e->motion_speed);v(e->motion_velocity);
        u(e->projectile.alpha);u(e->projectile.count);u(e->projectile.head);
        const auto& c=e->enemy_core;u(c.children);u(c.previous_children);u(c.mode);f(c.mode_timer);f(c.fire_timer);f(c.spawn_delay);f(c.flash);f(c.rotation_speed);f(c.rotation_sign);f(c.radius);v(c.indicator_position);f(c.indicator_angle);u(c.indicator_color);u(c.callback_arg);
        const auto& o=e->enemy_object;f(o.animation);u(o.color);f(o.target_angle);v(o.target_position);f(o.fire_timer);u(o.counted_in_core);
        const auto& fx=e->effect;f(fx.age);f(fx.expansion);f(fx.rotation);f(fx.lifetime);u(fx.color);for(float x:fx.rgba)f(x);v(fx.text_offset);v(fx.text_position);
    }}
    v(g.player_controller().camera.offset);if(m.player())v(g.player_controller().snapshot(*m.player()).velocity);return h;
}
// Integration test: drive the real SDL event queue and menu state machine, with
// no state-file writes. These are adapter tests, not original-exe comparisons.
void ui_smoke(App& a){
    auto expect=[](bool pass,const char* msg){if(!pass)throw std::runtime_error(std::string("UI smoke: ")+msg);};
    auto tick=[&](){a.input.pump(a.out.renderer);a.step(a.input.take());a.draw();a.out.present();};
    auto key=[&](SDL_Keycode k){SDL_Event ev{};ev.type=SDL_EVENT_KEY_DOWN;ev.key.key=k;check(SDL_PushEvent(&ev),"push key event");tick();};
    auto left_mouse=[&](float x,float y){SDL_Event ev{};ev.type=SDL_EVENT_MOUSE_BUTTON_DOWN;ev.button.button=SDL_BUTTON_LEFT;ev.button.x=x;ev.button.y=y;check(SDL_PushEvent(&ev),"push left down");tick();ev.type=SDL_EVENT_MOUSE_BUTTON_UP;check(SDL_PushEvent(&ev),"push left up");tick();};
    auto right_mouse=[&](){SDL_Event ev{};ev.type=SDL_EVENT_MOUSE_BUTTON_DOWN;ev.button.button=SDL_BUTTON_RIGHT;check(SDL_PushEvent(&ev),"push mouse down");tick();ev.type=SDL_EVENT_MOUSE_BUTTON_UP;check(SDL_PushEvent(&ev),"push mouse up");tick();};
    expect(a.screen==Screen::title,"start on title");
    left_mouse(120,176);expect(a.screen==Screen::options,"enter options by original atlas bounds");
    int old=a.game.save_data().options.volume0;key(SDLK_DOWN);key(SDLK_LEFT);expect(a.game.save_data().options.volume0==std::max(0,old-10),"adjust volume");if(!a.args.capture.empty())a.out.capture(a.args.capture);left_mouse(398,54);expect(a.game.save_data().options.flag0==0,"replay OFF mouse control");left_mouse(502,54);expect(a.game.save_data().options.flag0==1,"replay ON mouse control");auto score=a.game.save_data().scores[0].points;left_mouse(450,350);expect(a.reset_armed,"reset armed");key(SDLK_ESCAPE);expect(a.game.save_data().scores[0].points==score,"escape cancels score reset");expect(a.screen==Screen::title,"options return");
    key(SDLK_DOWN);key(SDLK_RETURN);expect(a.screen==Screen::replays&&!a.catalog.empty(),"replay catalog");key(SDLK_RETURN);expect(a.screen==Screen::game&&a.game.status().replay,"launch original replay");key(SDLK_ESCAPE);expect(a.screen==Screen::title,"replay exit");
    key(SDLK_RETURN);expect(a.screen==Screen::game&&!a.game.status().replay,"start live game");
    right_mouse();expect(a.game.status().paused,"right mouse pauses");
    auto threshold=a.game.save_data().options.radius_setting;expect(a.game.recording_active(),"recording active before pause option change");left_mouse(306,278);expect(a.game.save_data().options.radius_setting>threshold,"pause option mouse bounds");left_mouse(120,366);expect(!a.game.status().paused&&!a.game.recording_active(),"continue commits options and invalidates recording");
    key(SDLK_ESCAPE);expect(a.game.status().paused,"escape pauses");key(SDLK_DOWN);key(SDLK_RETURN);expect(a.screen==Screen::title,"exit paused game");
    key(SDLK_F2);expect(a.screen==Screen::scores,"high score display");key(SDLK_ESCAPE);expect(a.screen==Screen::title,"score return");
    key(SDLK_RETURN);for(unsigned n=0;n<240&&a.game.status().phase==SessionPhase::ready;++n)a.game.step();expect(a.game.status().phase==SessionPhase::active,"high score test active");
    auto& m=a.game.entities();for(unsigned n=0;n<5;++n){auto* enemy=m.spawn(0x2001,{100,0},0);auto* shot=m.spawn(0x3000,{100,0},0);expect(enemy&&shot,"high score fixture spawn");enemy->chara_flags&=~0x100u;shot->chara_flags|=0x100;shot->interaction_token=0x30000001;m.finish_frame();a.game.step({},0,0);}
    expect(a.game.status().points>1000,"high score fixture points");auto points=a.game.status().points;a.game.step({},0,14400);for(unsigned n=0;n<240&&a.game.status().phase!=SessionPhase::name_entry;++n)a.game.step();expect(a.game.status().phase==SessionPhase::name_entry,"name entry state");
    left_mouse(100,190);left_mouse(140,190);expect(a.name=="AB","name grid letters");left_mouse(264,350);expect(a.name=="A","name BACK");left_mouse(180,190);expect(a.name=="AC","name grid after back");if(!a.args.capture.empty())a.out.capture(a.args.capture);left_mouse(376,350);expect(a.screen==Screen::title,"name END returns to title");expect(std::any_of(a.game.save_data().scores.begin(),a.game.save_data().scores.end(),[&](const HighScore& h){return h.points==points&&h.name[0]=='A'&&h.name[1]=='C';}),"mouse name inserted");
    std::cout<<"UI smoke passed: title mouse bounds, options, volume, toggles, reset cancellation, replay catalog, replay start/exit, live start, right mouse pause, continue, pause exit, scores, pause options, recording invalidation, name grid/BACK/END.\n";
}
}
int main(int argc,char** argv){try{
    auto args=arguments(argc,argv);Sdl sdl;Frontend frontend;frontend.open(args.assets,args.software,args.mute,args.frames!=0);App app(args,frontend);
    if(args.ui_smoke){ui_smoke(app);return 0;}
    if(args.frames){std::unique_ptr<GameSession> mirror;if(args.verify_replay){auto r=open_replay({args.replay,args.replay.stem().u8string()});if(!r||args.frames!=r->samples.size())throw std::runtime_error("verify-replay requires the complete sample count");mirror=std::make_unique<GameSession>();mirror->save_data()=app.game.save_data();if(!mirror->start_replay(*r))throw std::runtime_error("mirror replay initialization failed");}
        for(unsigned n=0;n<args.frames;++n){Input i; // deterministic smoke input, no on-disk state changes
            if(args.start){i.mouse.relative={std::sin(n*.06f)*4,std::cos(n*.06f)*4};if(n%180<45)i.mouse.held=1;if(n%180==0)i.mouse.pressed=1;}
            app.step(i);app.draw();if(mirror){mirror->step(i.mouse);if(state_digest(app.game)!=state_digest(*mirror))throw std::runtime_error("SDL/headless state divergence at frame "+std::to_string(n+1));}if(n+1==args.frames&&!args.capture.empty())frontend.capture(args.capture);frontend.present();}
        if(mirror){if(app.game.replay_samples_consumed()!=args.frames)throw std::runtime_error("not all original replay samples consumed");std::cout<<"Verified SDL/headless state on every frame: "<<args.frames<<" frames, digest="<<state_digest(app.game)<<'\n';}
        const auto& st=app.game.status();std::cout<<"smoke frames="<<args.frames<<" draw_calls="<<frontend.draw_calls<<" phase="<<int(st.phase)<<" stage="<<st.stage<<" elapsed="<<st.elapsed_ticks<<" score="<<st.points<<" audio_loaded="<<frontend.audio.loaded<<" cues="<<frontend.audio.played<<'\n';if(!frontend.draw_calls)throw std::runtime_error("no drawing occurred");if(args.require_audio&&(frontend.audio.loaded!=10||frontend.audio.played==0))throw std::runtime_error("audio fixture did not load or queue all required cues");if(args.start&&args.frames>=240&&st.elapsed_ticks==0)throw std::runtime_error("live session did not enter active gameplay");if(!args.replay.empty()&&args.frames>=240&&st.elapsed_ticks==0)throw std::runtime_error("replay did not enter active gameplay");return 0;}
    Uint64 previous=SDL_GetTicksNS();double accumulator=0;while(!app.quit){app.input.pump(frontend.renderer);const auto now=SDL_GetTicksNS();accumulator+=std::min(.25,double(now-previous)*1e-9);previous=now;unsigned steps=0;while(accumulator>=step_seconds&&steps++<15&&!app.quit){app.step(app.input.take());accumulator-=step_seconds;}app.draw();frontend.present();if(accumulator<step_seconds)SDL_Delay(1);}
    if(app.screen==Screen::game)app.game.finish();
    app.persist_replays();app.save();return 0;
}catch(const std::exception& e){std::cerr<<"RAY-HOUND: "<<e.what()<<'\n';return 1;}}

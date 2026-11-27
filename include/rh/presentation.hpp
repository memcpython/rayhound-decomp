#pragma once
#include "rh/atlas.hpp"
#include "rh/app_states.hpp"
#include <array>
#include <cstdint>
#include <string_view>
namespace rh {
struct UiRect {float x,y,w,h;constexpr bool contains(float px,float py)const{return px>=x&&px<x+w&&py>=y&&py<y+h;}};
struct TitleButtonSpec {unsigned pattern;float x,y;std::string_view label;bool unlock_required;};
// 0044C2C0: six 24-byte descriptors. 004076E0 origin (120,64) or (120,40).
inline constexpr std::array<TitleButtonSpec,6> original_title_buttons{{
 {6,0,0,"START",false},{6,0,48,"REPLAY",false},{6,0,96,"OPTION",false},{6,0,144,"EXIT",false},
 {8,-56,216,"",true},{9,56,216,"",true}}};
inline constexpr float title_origin_y(bool unlocked){return unlocked?40.f:64.f;}
inline constexpr float title_origin_x=120.f,title_logo_y=300.f; // 00407930, 00407EF0
inline constexpr UiRect title_button_bounds(unsigned i,bool unlocked){const auto& b=original_title_buttons[i];const auto& a=atlas[b.pattern];return {title_origin_x+b.x-a.anchor_x,title_origin_y(unlocked)+b.y-a.anchor_y,a.w,a.h};}
inline constexpr int title_hit(float x,float y,bool unlocked){int r=-1;for(unsigned i=0;i<original_title_buttons.size();++i)if((unlocked||!original_title_buttons[i].unlock_required)&&title_button_bounds(i,unlocked).contains(x,y))r=int(i);return r;}
// 0040B3B0/0040B530: original packed ARGB button-state color.
inline constexpr std::uint32_t button_color(std::uint16_t f){if(f&0xc)return 0xff505050u;if(f&0x50)return f&0x20?0xffffe066u:0xffffb432u;return f&0x20?0xff959effu:0xff7077cbu;}
// 0040B310: exact per-channel multiplication (divide by 256).
inline constexpr std::uint32_t modulate_argb(std::uint32_t a,std::uint32_t b){std::uint32_t c=0;for(unsigned i=0;i<32;i+=8)c|=((((a>>i)&255u)*((b>>i)&255u))>>8)<<i;return c;}
inline constexpr bool glyph_supported(const FontSpec& f,unsigned char c){return c>=f.first&&c<=f.last;}
inline constexpr bool glyph_drawn(const FontSpec& f,unsigned char c){return c!=' '&&glyph_supported(f,c);}
// 00410750 fixed-width measurement: unsupported characters ignored; space advances.
inline constexpr float text_width(std::string_view s,unsigned font,float scale=1){const auto& f=startup_fonts[font];float w=0;for(unsigned char c:s){if(c=='\n')break;if(c==' '||glyph_supported(f,c))w+=f.width*scale;}return w;}
struct GlyphRect {unsigned x,y,w,h;};
inline constexpr GlyphRect glyph_rect(unsigned font,unsigned char c){const auto& f=startup_fonts[font];unsigned i=c-f.first;return {f.x+i%f.columns*f.width,f.y+i/f.columns*f.height,f.width,f.height};}
// 0044C6F0 / 0044C780 / 0040BF20: original option group and control positions.
inline constexpr std::array<std::string_view,9> option_labels{{"SCREEN MODE","BGM VOLUME","SE VOLUME","BOOST ADJUST","REPLAY SAVE","R-BUTTON PAUSE","BG EFFECT","GAME EFFECT","SCORE RESET"}};
struct OptionControl {unsigned group,pattern;float x,y;std::string_view label;int direction;};
inline constexpr float option_x(unsigned group){return group<4?190.f:450.f;}
inline constexpr float option_y(unsigned group){return 40.f+72.f*(group<4?group:group-4);}
inline constexpr std::array<OptionControl,18> option_controls{{
 {0,5,138,54,"WIN",-1},{0,5,242,54,"FULL",1},
 {1,8,118,126,"",-1},{1,9,262,126,"",1},
 {2,8,118,198,"",-1},{2,9,262,198,"",1},
 {3,8,118,270,"",-1},{3,9,262,270,"",1},
 {4,5,398,54,"OFF",-1},{4,5,502,54,"ON",1},
 {5,5,398,126,"OFF",-1},{5,5,502,126,"ON",1},
 {6,5,398,198,"MIN",-1},{6,5,502,198,"ALL",1},
 {7,5,398,270,"MIN",-1},{7,5,502,270,"ALL",1},
 {8,6,450,342,"RESET",0},{9,6,120,412,"EXIT",0}}};
inline constexpr UiRect option_button_bounds(unsigned i){const auto& b=option_controls[i];const auto& a=atlas[b.pattern];return {b.x-a.anchor_x,b.y-a.anchor_y,a.w,a.h};}
inline constexpr int option_hit(float x,float y){for(unsigned i=0;i<option_controls.size();++i)if(option_button_bounds(i).contains(x,y))return int(i);return -1;}
inline constexpr std::uint32_t hud_gold=0xa0ffe066u,hud_alert=0xa0ff1a5bu;
inline constexpr unsigned arena_segments(float radius){return unsigned(radius*0.098174773f);}
// PE 0044C3A8, pause anchor (120,412), 0040AE70.
inline constexpr std::array<UiRect,2> pause_bounds{{{40,356,160,32},{40,412,160,32}}};
inline constexpr int pause_hit(float x,float y){for(unsigned i=0;i<2;++i)if(pause_bounds[i].contains(x,y))return int(i);return -1;}
inline constexpr float pause_option_shift=44.f;
inline constexpr int pause_option_hit(float x,float y){const int i=option_hit(x-pause_option_shift,y);return i==17?-1:i;}
// PE 0044C358: alternating row lengths 12,11,12,11, 40-pixel pitch.
// 00409270/00409430: origin (320,182), two wide buttons at y+160.
inline constexpr std::array<unsigned,4> name_row_lengths{{12,11,12,11}};
inline constexpr UiRect name_key_bounds(unsigned key){
    if(key==0)return {216,342,96,32}; // BACK, center 264
    if(key==1)return {328,342,96,32}; // END, center 376
    unsigned n=key-2;
    for(unsigned row=0;row<4;++row){const auto count=name_row_lengths[row];
        if(n<count)return {320.f-20.f*(count-1)+40.f*n-16.f,182.f+40.f*row,32,32};
        n-=count;
    }
    return {0,0,0,0};
}
inline constexpr int name_key_hit(float x,float y){for(unsigned i=0;i<48;++i)if(name_key_bounds(i).contains(x,y))return int(i);return -1;}
}

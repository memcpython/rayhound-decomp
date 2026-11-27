#include "rh/presentation.hpp"
#include <iostream>
#include <stdexcept>
using namespace rh;
#define CHECK(x) do {if(!(x))throw std::runtime_error(#x);}while(0)
int main(){try{
 CHECK(title_logo_y==300 && title_origin_y(false)==64 && title_origin_y(true)==40);
 auto b=title_button_bounds(0,false);CHECK(b.x==40&&b.y==64&&b.w==160&&b.h==32);
 CHECK(title_hit(40,64,false)==0&&title_hit(199.99f,95.99f,false)==0&&title_hit(200,64,false)==-1);
 CHECK(title_hit(120,112,false)==1&&title_hit(120,160,false)==2&&title_hit(120,208,false)==3);
 CHECK(title_hit(40,256,true)==4&&title_hit(160,256,true)==5&&title_hit(40,280,false)==-1);
 CHECK(button_color(0)==0xff7077cb&&button_color(0x20)==0xff959eff&&button_color(0x40)==0xffffb432&&button_color(0x60)==0xffffe066&&button_color(4)==0xff505050);
 CHECK(modulate_argb(0xffffffff,0xffffffff)==0xfefefefe);
 CHECK(!glyph_drawn(startup_fonts[2],' ')&&text_width("A B",2)==48&&text_width("A\nB",2)==16);
 CHECK(text_width("12.3",4)==192&&glyph_rect(2,'A').x==16&&glyph_rect(2,'A').y==20);
 CHECK(arena_segments(600)==58&&hud_gold==0xa0ffe066u);
 CHECK(option_x(0)==190&&option_x(4)==450&&option_y(8)==328);
 CHECK(option_hit(138,54)==0&&option_hit(242,54)==1&&option_hit(190,54)==-1);
 CHECK(option_hit(118,126)==2&&option_hit(262,126)==3&&option_hit(450,342)==16&&option_hit(120,412)==17);
 std::cout<<"Presentation: 13 presentation test groups passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

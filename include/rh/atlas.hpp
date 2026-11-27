#pragma once
#include <array>
namespace rh {
// PE VA 0044C440, 18 entries, 36 bytes each. First seven fields of each record
// before sub_412DB0 rewrites pixel rectangles into anchored corners and UVs.
struct AtlasRect {unsigned texture;float x,y,w,h,anchor_x,anchor_y;};
inline constexpr std::array<AtlasRect,18> atlas{{
 {3,0,0,160,160,0,0},{3,160,0,352,96,-160,0},{3,0,160,128,96,-512,0},
 {3,192,96,320,112,160,56},{2,96,0,32,32,16,0},{2,0,0,96,32,48,0},
 {2,0,32,160,32,80,0},{2,0,96,256,32,128,0},{2,128,0,40,32,24,0},
 {2,168,0,40,32,16,0},{2,224,0,32,40,16,0},{2,224,40,32,40,16,0},
 {7,0,0,23,40,12,20},{7,64,0,39,64,20,24},{7,32,0,23,40,12,26},
 {7,0,48,16,22,0,22},{7,16,48,9,12,0,12},{9,0,0,128,128,64,64}
}};
}

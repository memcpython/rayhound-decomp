#include "rh/session.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
int main(int argc,char** argv){using namespace rh;
    if(argc<2||argc>3){std::cerr<<"Usage: rh_replay_inspect REPLAY [TRACE.csv]\n";return 2;}
    auto bytes=read_bytes(std::filesystem::u8path(argv[1]),replay_buffer_bytes);std::string error;auto r=bytes?decode_replay(*bytes,&error):std::nullopt;
    if(!r||r->samples.empty()){std::cerr<<"Invalid or empty replay: "<<error<<'\n';return 1;}
    GameSession g;if(!g.start_replay(*r)){std::cerr<<"Unsupported initial state\n";return 1;}
    std::ofstream out;if(argc==3){out.open(std::filesystem::u8path(argv[2]));if(!out){std::cerr<<"Cannot open trace\n";return 1;}out.imbue(std::locale::classic());out<<std::setprecision(9)<<"frame,consumed,stage,phase,points,time_ticks,pending_ticks,hits,defeated,rng,player_x,player_y,cores,enemies,shots,effects,markers,flash_strength\n";}
    for(std::size_t n=0;n<r->samples.size();++n){g.step();if(out.is_open()){const auto& s=g.status();auto* p=g.entities().player();out<<n+1<<','<<g.replay_samples_consumed()<<','<<s.stage<<','<<unsigned(s.phase)<<','<<s.points<<','<<s.remaining_ticks<<','<<s.pending_ticks<<','<<s.hits<<','<<s.defeated<<','<<g.random_state()<<',';if(p)out<<p->world_position.x<<','<<p->world_position.y;else out<<',';for(unsigned i=1;i<5;++i)out<<','<<g.entities().pool_count(i);out<<','<<s.hud_motion.markers<<','<<g.background().strength<<'\n';}}
    if(out.is_open()){out.close();if(!out){std::cerr<<"Trace write failed\n";return 1;}}
    const auto& s=g.status();std::cout<<"version="<<r->header.version<<" stage="<<r->header.stage<<" frames="<<r->samples.size()<<" consumed="<<g.replay_samples_consumed()<<" score="<<s.points<<" time_ticks="<<s.remaining_ticks<<" hits="<<s.hits<<" rng="<<g.random_state()<<"\nReconstruction result only; not an original-executable measurement.\n";
    return g.replay_samples_consumed()==r->samples.size()?0:1;
}

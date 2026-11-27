#include "rh/persistence.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <atomic>
#include <chrono>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace rh {
namespace {
std::uint16_t get16(const Bytes& b,std::size_t p){return std::uint16_t(b[p]|(std::uint16_t(b[p+1])<<8));}
std::uint32_t get32(const Bytes& b,std::size_t p){return std::uint32_t(get16(b,p))|(std::uint32_t(get16(b,p+2))<<16);}
void put16(Bytes& b,std::size_t p,std::uint16_t x){b[p]=static_cast<std::uint8_t>(x);b[p+1]=static_cast<std::uint8_t>(x>>8);}
void put32(Bytes& b,std::size_t p,std::uint32_t x){put16(b,p,static_cast<std::uint16_t>(x));put16(b,p+2,static_cast<std::uint16_t>(x>>16));}
std::int32_t signed32(std::uint32_t x){return x<=0x7fffffffu?static_cast<std::int32_t>(x):static_cast<std::int32_t>(std::int64_t(x)-0x100000000ll);}
std::int16_t signed16(std::uint16_t x){return static_cast<std::int16_t>(x<=32767?x:int(x)-65536);}
float getfloat(const Bytes& b,std::size_t p){static_assert(sizeof(float)==4,"32-bit float required");std::uint32_t x=get32(b,p);float f;std::memcpy(&f,&x,4);return f;}
void putfloat(Bytes& b,std::size_t p,float f){std::uint32_t x;std::memcpy(&x,&f,4);put32(b,p,x);}
bool magic(const Bytes& b,const char* s){return b.size()>=4&&std::equal(s,s+4,b.begin());}
std::uint32_t checksum(const Bytes& b,std::size_t p){std::uint32_t sum=0;for(;p<b.size();++p)sum+=b[p];return sum;}
void write_options(Bytes& b,std::size_t p,const Options& o){put16(b,p,o.volume0);put16(b,p+2,o.volume1);put16(b,p+4,o.radius_setting);put16(b,p+6,o.unknown6);b[p+8]=o.flag0;b[p+9]=o.flag1;b[p+10]=o.byte10;b[p+11]=o.byte11;}
Options read_options(const Bytes& b,std::size_t p){return {signed16(get16(b,p)),signed16(get16(b,p+2)),signed16(get16(b,p+4)),get16(b,p+6),b[p+8],b[p+9],b[p+10],b[p+11]};}
void write_stats(Bytes& b,std::size_t p,const RunStatistics& s){put16(b,p,s.furthest_stage);put16(b,p+2,s.reserved);put32(b,p+4,s.timeouts);put32(b,p+8,s.elapsed_ticks);put32(b,p+12,s.defeated);}
RunStatistics read_stats(const Bytes& b,std::size_t p){return {get16(b,p),get16(b,p+2),get32(b,p+4),get32(b,p+8),get32(b,p+12)};}
void write_score(Bytes& b,std::size_t p,const HighScore& s){for(unsigned i=0;i<4;++i)b[p+i]=static_cast<std::uint8_t>(s.name[i]);put32(b,p+4,s.points);put16(b,p+8,s.start_stage);put16(b,p+10,s.end_stage);put32(b,p+12,s.elapsed_ticks);put32(b,p+16,s.defeated);put16(b,p+20,s.hits);put16(b,p+22,s.reserved);}
HighScore read_score(const Bytes& b,std::size_t p){HighScore s;for(unsigned i=0;i<4;++i)s.name[i]=static_cast<char>(b[p+i]);s.points=get32(b,p+4);s.start_stage=get16(b,p+8);s.end_stage=get16(b,p+10);s.elapsed_ticks=get32(b,p+12);s.defeated=get32(b,p+16);s.hits=get16(b,p+20);s.reserved=get16(b,p+22);return s;}
bool region(const Bytes& b,std::uint32_t offset,std::size_t size){return offset>=36&&offset<=b.size()&&size<=b.size()-offset;}
void copy_prefix(Bytes& target,std::size_t to,const Bytes& from,std::size_t start,std::size_t length){std::copy_n(from.begin()+start,length,target.begin()+to);}
bool finite_player(const PlayerSpawn& p){return std::isfinite(p.position.x)&&std::isfinite(p.position.y)&&std::isfinite(p.velocity.x)&&std::isfinite(p.velocity.y);}
}
SaveData::SaveData(){reset(0xffff);}
void SaveData::reset(std::uint16_t mask){if(mask&2){options={};statistics={};}if(mask&4){for(unsigned i=0;i<scores.size();++i){scores[i]={};scores[i].points=10000-1000*i;}}}
bool SaveData::qualifies(std::uint32_t score)const{return score>scores.back().points;}
std::optional<unsigned> SaveData::insert(HighScore s){for(unsigned i=0;i<scores.size();++i)if(s.points>scores[i].points){for(unsigned j=9;j>i;--j)scores[j]=scores[j-1];s.name[3]=0;bool end=false;for(auto& c:s.name){if(end)c=0;if(!c)end=true;}s.reserved=0;scores[i]=s;return i;}return std::nullopt;}
void SaveData::add_run(const HighScore& s,bool timed_out){if(timed_out)++statistics.timeouts;statistics.elapsed_ticks+=s.elapsed_ticks;statistics.defeated+=s.defeated;statistics.furthest_stage=std::max(statistics.furthest_stage,s.end_stage);}
void save_transform(std::uint8_t seed,std::uint8_t* bytes,std::size_t count){constexpr std::array<unsigned,8> delta{{201,62,215,79,146,161,3,38}};for(std::size_t i=0;i<count;++i){seed=static_cast<std::uint8_t>(seed+delta[seed&7]);bytes[i]^=seed;}}
Bytes encode_save(const SaveData& s,std::uint8_t seed){Bytes b(304);std::memcpy(b.data(),"RHSV",4);put16(b,4,93);b[7]=seed;put32(b,8,304);put16(b,16,12);put16(b,18,16);put16(b,20,24);put16(b,22,10);put32(b,24,36);put32(b,28,48);put32(b,32,64);write_options(b,36,s.options);write_stats(b,48,s.statistics);for(unsigned i=0;i<10;++i)write_score(b,64+i*24,s.scores[i]);put32(b,12,checksum(b,16));save_transform(seed,b.data()+16,b.size()-16);return b;}
std::optional<SaveData> decode_save(const Bytes& data,std::string* err){
    const auto fail=[&](const char* s)->std::optional<SaveData>{if(err)*err=s;return std::nullopt;};
    if(data.size()<36||data.size()>1024*1024||!magic(data,"RHSV"))return fail("invalid save header");
    if(get16(data,4)<90||get16(data,4)>93||get32(data,8)!=data.size())return fail("unsupported save version or length");
    Bytes b=data;save_transform(b[7],b.data()+16,b.size()-16);if(checksum(b,16)!=get32(b,12))return fail("save checksum mismatch");
    const auto a=get16(b,16),s=get16(b,18),r=get16(b,20),n=get16(b,22);const auto oa=get32(b,24),os=get32(b,28),orr=get32(b,32);
    if(a>12||s>16||r>24||n>10||(n&&r==0)||!region(b,oa,a)||!region(b,os,s)||!region(b,orr,std::size_t(r)*n))return fail("invalid save block bounds");
    // Older versions copy prefixes into initialized defaults, just as 00401C00 does.
    SaveData out;Bytes plain(268);write_options(plain,0,out.options);write_stats(plain,12,out.statistics);for(unsigned i=0;i<10;++i)write_score(plain,28+24*i,out.scores[i]);
    copy_prefix(plain,0,b,oa,a);copy_prefix(plain,12,b,os,s);for(unsigned i=0;i<n;++i)copy_prefix(plain,28+i*24,b,orr+i*r,r);
    out.options=read_options(plain,0);out.statistics=read_stats(plain,12);for(unsigned i=0;i<10;++i)out.scores[i]=read_score(plain,28+24*i);if(err)err->clear();return out;
}
Bytes encode_replay(const ReplayFile& r){const auto& h=r.header;if(h.version<91||h.version>93||r.samples.size()>replay_max_samples||!finite_player(h.player)||!h.stage)return {};Bytes b(replay_header_size+r.samples.size()*6);std::memcpy(b.data(),"RHRC",4);put16(b,4,h.version);put16(b,6,h.reserved);put32(b,8,static_cast<std::uint32_t>(b.size()));put32(b,12,static_cast<std::uint32_t>(r.samples.size()));put32(b,16,h.seed);put32(b,20,52);put16(b,24,h.gesture_threshold);put16(b,26,h.stage);put32(b,28,static_cast<std::uint32_t>(h.remaining_ticks));put32(b,32,h.points);putfloat(b,36,h.player.position.x);putfloat(b,40,h.player.position.y);putfloat(b,44,h.player.velocity.x);putfloat(b,48,h.player.velocity.y);for(std::size_t i=0;i<r.samples.size();++i)std::copy(r.samples[i].begin(),r.samples[i].end(),b.begin()+52+6*i);return b;}
std::optional<ReplayFile> decode_replay(const Bytes& b,std::string* err){const auto fail=[&](const char* s)->std::optional<ReplayFile>{if(err)*err=s;return std::nullopt;};if(b.size()<52||b.size()>replay_buffer_bytes||!magic(b,"RHRC"))return fail("invalid replay header");const auto version=get16(b,4);const auto size=get32(b,8),n=get32(b,12),offset=get32(b,20);if(version<91||version>93||size!=b.size()||offset!=52||n>(b.size()-offset)/6||offset+std::size_t(n)*6!=b.size())return fail("unsupported replay version or inconsistent size");ReplayFile r;r.header={version,get16(b,6),get32(b,16),get16(b,24),get16(b,26),signed32(get32(b,28)),get32(b,32),{{getfloat(b,36),getfloat(b,40)},{getfloat(b,44),getfloat(b,48)}}};if(!r.header.stage||!finite_player(r.header.player))return fail("invalid replay initial state");r.samples.resize(n);for(std::size_t i=0;i<n;++i)std::copy_n(b.begin()+offset+6*i,6,r.samples[i].begin());if(err)err->clear();return r;}
std::optional<Bytes> read_bytes(const std::filesystem::path& path,std::size_t max_bytes){std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f)return std::nullopt;auto size=f.tellg();if(size<0||static_cast<std::uintmax_t>(size)>max_bytes||static_cast<std::uintmax_t>(size)>static_cast<std::uintmax_t>(std::numeric_limits<std::streamsize>::max()))return std::nullopt;Bytes b(static_cast<std::size_t>(size));f.seekg(0);if(!b.empty()&&!f.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))return std::nullopt;return b;}
bool write_bytes(const std::filesystem::path& path,const Bytes& b){
    // Native safety improvement, not an original file-writing behavior: write in
    // a unique sibling directory, then replace the target with a same-volume rename.
    namespace fs=std::filesystem;
    if(b.empty()||b.size()>static_cast<std::uintmax_t>(std::numeric_limits<std::streamsize>::max())||path.filename().empty())return false;
    static std::atomic<unsigned long long> serial{0};
    const auto now=std::chrono::steady_clock::now().time_since_epoch().count();
    fs::path temp;std::error_code ec;
    for(int tries=0;tries<16;++tries){temp=path;temp+=".tmp-"+std::to_string(now)+"-"+std::to_string(serial++);ec.clear();if(fs::create_directory(temp,ec))break;if(ec)return false;temp.clear();}
    if(temp.empty())return false;
    const auto payload=temp/"payload";
    bool ok=false;
    {std::ofstream f(payload,std::ios::binary|std::ios::trunc);if(f){f.write(reinterpret_cast<const char*>(b.data()),static_cast<std::streamsize>(b.size()));f.close();ok=static_cast<bool>(f);}}
    if(ok){
#ifdef _WIN32
        ok=MoveFileExW(payload.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
        fs::rename(payload,path,ec);ok=!ec;
#endif
    }
    fs::remove(payload,ec);fs::remove(temp,ec);return ok;
}
std::string stage_replay_name(unsigned stage){char b[40];std::snprintf(b,sizeof b,"stage%02u.rec",stage);return b;}
std::vector<ReplayEntry> list_replays(const std::filesystem::path& directory,unsigned limit){
    std::vector<ReplayEntry> out;std::error_code ec;
    if(!limit)return out;
    for(std::filesystem::directory_iterator i(directory,ec),end;!ec&&i!=end;i.increment(ec)){
        std::error_code stat_error;if(!i->is_regular_file(stat_error))continue;
        auto ext=i->path().extension().u8string();for(auto& c:ext)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');if(ext!=".rec")continue;
        auto label=i->path().filename().u8string();if(label.size()>15)label.resize(15);for(auto& c:label)if(static_cast<unsigned char>(c)<32||static_cast<unsigned char>(c)>=127)c='?';out.push_back({i->path(),label});
    }
    std::sort(out.begin(),out.end(),[](const ReplayEntry& a,const ReplayEntry& b){return a.path.filename().u8string()<b.path.filename().u8string();});
    if(out.size()>limit)out.resize(limit);
    return out;
}
std::optional<ReplayFile> open_replay(const ReplayEntry& e){const auto bytes=read_bytes(e.path,replay_buffer_bytes);return bytes?decode_replay(*bytes):std::nullopt;}
std::optional<ReplayFile> choose_demo(const std::vector<ReplayEntry>& entries,MsvcRandom& rng){const auto n=std::min<std::size_t>(entries.size(),16);if(!n)return std::nullopt;const auto first=rng.next()%n;for(std::size_t i=0;i<n;++i){auto r=open_replay(entries[(first+i)%n]);if(r)return r;}return std::nullopt;}

}

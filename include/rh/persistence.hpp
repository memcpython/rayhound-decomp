#pragma once
#include "rh/player.hpp"
#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
namespace rh {
using Bytes=std::vector<std::uint8_t>;
struct RunStatistics {
    std::uint16_t furthest_stage=0, reserved=0;
    std::uint32_t timeouts=0,elapsed_ticks=0,defeated=0;
};
struct HighScore {
    std::array<char,4> name{{'-','-','-',0}};
    std::uint32_t points=0;
    std::uint16_t start_stage=1,end_stage=1;
    std::uint32_t elapsed_ticks=0,defeated=0;
    std::uint16_t hits=0,reserved=0;
};
struct SaveData {
    Options options{};
    RunStatistics statistics{};
    std::array<HighScore,10> scores{};
    SaveData(); // 00401A50 / 00402020
    void reset(std::uint16_t mask); // 2 = options/statistics, 4 = scores
    bool qualifies(std::uint32_t score) const; // 00401870
    std::optional<unsigned> insert(HighScore); // 00401B20
    void add_run(const HighScore&,bool timed_out); // 00401AE0
};
// 00401890: reversible byte stream used by the original save format.
void save_transform(std::uint8_t seed, std::uint8_t* bytes, std::size_t count);
Bytes encode_save(const SaveData&,std::uint8_t seed); // 00401DD0
std::optional<SaveData> decode_save(const Bytes&,std::string* error=nullptr); // 00401900 / 00401C00
struct ReplayHeader {
    std::uint16_t version=93,reserved=0;
    std::uint32_t seed=0;
    std::uint16_t gesture_threshold=70,stage=1;
    std::int32_t remaining_ticks=7200;
    std::uint32_t points=0;
    PlayerSpawn player{};
};
struct ReplayFile {ReplayHeader header;std::vector<ReplaySample> samples;};
inline constexpr std::size_t replay_header_size=52, replay_buffer_bytes=87484;
// Original writer claims 87480 payload bytes, but allocation/read limit is 87484 total.
// This port uses the smaller safe capacity (14572 samples).
inline constexpr std::size_t replay_max_samples=(replay_buffer_bytes-replay_header_size)/6;
Bytes encode_replay(const ReplayFile&); // 00408750
std::optional<ReplayFile> decode_replay(const Bytes&,std::string* error=nullptr); // 00408860 / 00408650
std::optional<Bytes> read_bytes(const std::filesystem::path&,std::size_t max_bytes);
bool write_bytes(const std::filesystem::path&,const Bytes&);
std::string stage_replay_name(unsigned stage); // 0040D4D0
struct ReplayEntry {std::filesystem::path path;std::string label;};
// 0040D340: enumerate .rec files, bounded to original menu/demo capacities.
std::vector<ReplayEntry> list_replays(const std::filesystem::path& directory,unsigned limit=100);
std::optional<ReplayFile> open_replay(const ReplayEntry&);

// Original uses the MSVC CRT rand() implementation; keep one stream for all gameplay consumers.
class MsvcRandom {
public:
    explicit MsvcRandom(std::uint32_t seed=1):state_(seed){}
    void seed(std::uint32_t s){state_=s;}
    std::uint32_t state() const{return state_;}
    unsigned next(){state_=state_*214013u+2531011u;return (state_>>16)&0x7fffu;}
    float unit(){return static_cast<float>(double(next())/32767.0);}
private:std::uint32_t state_;
};
std::optional<ReplayFile> choose_demo(const std::vector<ReplayEntry>&,MsvcRandom&); // 0040C620
}

#pragma once
#include <array>
#include <cstdint>
#include <string_view>
namespace rh {
inline constexpr std::array<std::string_view, 10> initial_textures = {
    "font00.png", "font01.png", "but00.png", "title.png", "bg00.png", "bg01.png", "bg02.png", "char00.png", "char01.png", "char02.png"
};
struct AssetServices {
    virtual ~AssetServices() = default;
    virtual std::uintptr_t queue_texture(std::string_view filename) = 0;
    virtual bool loader_busy() const = 0;
    virtual int loader_status() const = 0;
    virtual int initialize_patterns() = 0;
    virtual int initialize_save_data() = 0;
    virtual void load_save_data() = 0;
    virtual void release_texture(std::uintptr_t texture) = 0;
    virtual void release_patterns() = 0;
    virtual void release_save_data() = 0;
};
class AppInfo {
public:
    int poll(AssetServices& services); // 004011F0, 1 pending / 0 complete / negative error
    void release(AssetServices& services); // 00401000
    std::uint8_t state() const { return state_; }
    const auto& textures() const { return textures_; }
private:
    std::array<std::uintptr_t, 10> textures_{};
    std::uint8_t state_ = 0;
};
}

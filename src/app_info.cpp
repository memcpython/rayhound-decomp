#include "rh/app_info.hpp"
namespace rh {
int AppInfo::poll(AssetServices& services) {
    if (state_ == 0) {
        for (std::size_t i = 0; i < textures_.size(); ++i) {
            textures_[i] = services.queue_texture(initial_textures[i]);
            if (!textures_[i]) return -2147483646;
        }
        ++state_;
        return 1;
    }
    if (state_ != 1) return state_ != 255;
    if (services.loader_busy()) return 1;
    int result = services.loader_status();
    if (result < 0) return result;
    result = services.initialize_patterns();
    if (result < 0) return result;
    result = services.initialize_save_data();
    if (result < 0) return result;
    services.load_save_data(); // original ignores return value
    state_ = 255;
    return 0;
}
void AppInfo::release(AssetServices& services) {
    for (auto& texture : textures_) {
        if (texture) { services.release_texture(texture); texture = 0; }
    }
    services.release_patterns();
    services.release_save_data();
    state_ = 0;
}
}

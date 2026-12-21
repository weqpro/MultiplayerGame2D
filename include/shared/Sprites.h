#ifndef SHARED_SPRITES_H
#define SHARED_SPRITES_H

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include <boost/json.hpp>

namespace shared {

enum class AnimationState {
    IDLE,
    MOVING_LEFT,
    MOVING_RIGHT,
    ATTACKING,
    COUNT
};

inline constexpr size_t ANIMATION_STATE_COUNT = static_cast<std::size_t>(AnimationState::COUNT);

inline constexpr std::array<std::string_view, ANIMATION_STATE_COUNT> ANIMATION_STATE_NAMES = {
    "idle", "walkLeft", "walkRight", "attack"
};


struct AnimationDef {
    int   row           = 0;
    int   frameCount    = 1;
    float frameDuration = 0.12f;
    bool  loop          = true;
};

struct SpriteDef {
    std::string sheet;
    int frameW = 32;
    int frameH = 32;
    std::array<std::optional<AnimationDef>, ANIMATION_STATE_COUNT> animations;
    float scale = 1.0f;

    const AnimationDef* find(AnimationState s) const {
        const auto& a = animations[static_cast<std::size_t>(s)];
        return a ? &*a : nullptr;
    }
};
inline std::optional<AnimationState> parseAnimationState(std::string_view name) {
    for (std::size_t i = 0; i <  ANIMATION_STATE_COUNT; ++i)
        if (ANIMATION_STATE_NAMES[i] == name) return static_cast<AnimationState>(i);
    return std::nullopt;
}

inline AnimationDef tag_invoke(boost::json::value_to_tag<AnimationDef>,
                               const boost::json::value& jv) {
    namespace bj = boost::json;
    const bj::object& o = jv.as_object();

    AnimationDef a;
    a.row           = bj::value_to<int>(o.at("row"));
    a.frameCount    = bj::value_to<int>(o.at("frameCount"));
    a.frameDuration = bj::value_to<float>(o.at("frameDuration"));
    if (const auto* p = o.if_contains("loop")) a.loop = p->as_bool();

    if (a.row < 0 || a.frameCount < 1 || a.frameDuration <= 0.0f)
        throw std::runtime_error("Invalid animation definition");
    return a;
}

inline SpriteDef tag_invoke(boost::json::value_to_tag<SpriteDef>,
                            const boost::json::value& jv) {
    namespace bj = boost::json;
    const bj::object& o = jv.as_object();

    SpriteDef d;
    d.sheet = bj::value_to<std::string>(o.at("sheet"));

    const bj::array& size = o.at("frameSize").as_array();
    d.frameW = bj::value_to<int>(size.at(0));
    d.frameH = bj::value_to<int>(size.at(1));
    if (const auto* p = o.if_contains("scale")) d.scale = bj::value_to<float>(*p);
    if (d.scale <= 0.0f)
        throw std::runtime_error("Invalid scale for " + d.sheet);
    if (d.frameW < 1 || d.frameH < 1)
        throw std::runtime_error("Invalid frameSize for " + d.sheet);

    for (const auto& [name, val] : o.at("animations").as_object()) {
        const auto state = parseAnimationState(std::string_view(name));
        if (!state)
            throw std::runtime_error("Unknown animation state '" + std::string(name) +
                                     "' in " + d.sheet);
        d.animations[static_cast<std::size_t>(*state)] = bj::value_to<AnimationDef>(val);
    }
    return d;
}

inline std::unordered_map<std::string, SpriteDef>
loadSpriteDefs(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open " + path);
    std::stringstream buf;
    buf << file.rdbuf();

    const boost::json::value root = boost::json::parse(buf.str());

    std::unordered_map<std::string, SpriteDef> defs;
    for (const auto& [id, val] : root.as_object())
        defs.emplace(std::string(id), boost::json::value_to<SpriteDef>(val));
    return defs;
}


inline int currentFrame(const AnimationDef& a, float time) {
    const int frame = static_cast<int>(time / a.frameDuration);
    return a.loop ? frame % a.frameCount
                  : std::min(frame, a.frameCount - 1);
}

} // namespace shared

#endif

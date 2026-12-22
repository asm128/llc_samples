#include "fixtures.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <string_view>

namespace maya_tile_map {
namespace {
    using Bytes = std::vector<std::uint8_t>;

    void byte(Bytes & out, std::uint8_t value) { out.push_back(value); }
    void u16(Bytes & out, std::uint16_t value) {
        byte(out, static_cast<std::uint8_t>(value));
        byte(out, static_cast<std::uint8_t>(value >> 8));
    }
    void u32(Bytes & out, std::uint32_t value) {
        u16(out, static_cast<std::uint16_t>(value));
        u16(out, static_cast<std::uint16_t>(value >> 16));
    }
    void f32(Bytes & out, float value) { u32(out, std::bit_cast<std::uint32_t>(value)); }
    void name(Bytes & out, std::string_view text, std::size_t width) {
        for(std::size_t i = 0; i < width; ++i)
            byte(out, i < text.size() ? static_cast<std::uint8_t>(text[i]) : 0);
    }
    void vec3(Bytes & out, float x, float y, float z) { f32(out, x); f32(out, y); f32(out, z); }
}

std::vector<std::uint8_t> makeGndFixture() {
    Bytes out;
    constexpr std::uint32_t width = 10, depth = 10;
    name(out, "GRGN", 4);
    byte(out, 1); byte(out, 7);
    u32(out, width); u32(out, depth); f32(out, 10.0f);
    u32(out, 1); u32(out, 16); name(out, "generated.bmp", 16);
    u32(out, 0); u32(out, 8); u32(out, 8); u32(out, 1);
    u32(out, 1);
    for(float value : {0.0f, 1.0f, 0.0f, 1.0f}) f32(out, value);
    for(float value : {0.0f, 0.0f, 1.0f, 1.0f}) f32(out, value);
    u16(out, 0); u16(out, 0); u32(out, 0xFFFFFFFFu);
    const auto heightAt = [](std::uint32_t x, std::uint32_t z) {
        const float dx = static_cast<float>(x) - 5.0f;
        const float dz = static_cast<float>(z) - 5.0f;
        const float hill = 1.65f * std::exp(-(dx * dx + dz * dz) / 21.0f);
        const float wave = 0.18f * std::sin(static_cast<float>(x) * 0.75f)
                         + 0.12f * std::cos(static_cast<float>(z) * 0.85f);
        return (hill + wave) * 10.0f;
    };
    for(std::uint32_t z = 0; z < depth; ++z) {
        for(std::uint32_t x = 0; x < width; ++x) {
            f32(out, heightAt(x, z));
            f32(out, heightAt(x + 1, z));
            f32(out, heightAt(x, z + 1));
            f32(out, heightAt(x + 1, z + 1));
            u32(out, 0); u32(out, 0xFFFFFFFFu); u32(out, 0xFFFFFFFFu);
        }
    }
    return out;
}

std::vector<std::uint8_t> makeRsmFixture() {
    Bytes out;
    name(out, "GRSM", 4);
    byte(out, 1); byte(out, 5);
    u32(out, 0); u32(out, 0); byte(out, 255); name(out, "", 16);
    u32(out, 1); name(out, "generated.bmp", 40);
    name(out, "root", 40); u32(out, 1);
    name(out, "root", 40); name(out, "", 40);
    u32(out, 1); u32(out, 0);
    vec3(out, 1, 0, 0); vec3(out, 0, 1, 0); vec3(out, 0, 0, 1);
    vec3(out, 0, 0, 0); vec3(out, 0, 0, 0); f32(out, 0);
    vec3(out, 0, 1, 0); vec3(out, 1, 1, 1);
    constexpr std::array<std::array<float, 3>, 5> vertices = {{
        {{-0.8f, 0.0f, -0.8f}}, {{0.8f, 0.0f, -0.8f}},
        {{0.8f, 0.0f, 0.8f}}, {{-0.8f, 0.0f, 0.8f}},
        {{0.0f, 1.6f, 0.0f}}
    }};
    u32(out, static_cast<std::uint32_t>(vertices.size()));
    for(const auto & v : vertices) vec3(out, v[0], v[1], v[2]);
    u32(out, static_cast<std::uint32_t>(vertices.size()));
    for(const auto & v : vertices) {
        u32(out, 0); f32(out, (v[0] + 0.8f) / 1.6f); f32(out, (v[2] + 0.8f) / 1.6f);
    }
    constexpr std::array<std::array<std::uint16_t, 3>, 6> faces = {{
        {{0, 1, 4}}, {{1, 2, 4}}, {{2, 3, 4}}, {{3, 0, 4}},
        {{0, 2, 1}}, {{0, 3, 2}}
    }};
    u32(out, static_cast<std::uint32_t>(faces.size()));
    for(const auto & face : faces) {
        for(auto index : face) u16(out, index);
        for(auto index : face) u16(out, index);
        u16(out, 0); u16(out, 0); u32(out, 0); u32(out, 0);
    }
    u32(out, 0); u32(out, 0);
    return out;
}
}

#include "xlinx/blurhash.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace xlinx {

namespace {

constexpr float PI = 3.14159265f;
constexpr int MOST_WAVES = 9;

// A number of base 83, or less than 0
int number(const std::string &text, size_t at, size_t length)
{
    static const char DIGITS[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz#$%*+,-.:;=?@[]^_{|}~";
    int value = 0;
    for (size_t i = at; i < at + length; ++i) {
        const char *digit = text[i] ? std::strchr(DIGITS, text[i]) : nullptr;
        if (!digit) {
            return -1;
        }
        value = value * 83 + static_cast<int>(digit - DIGITS);
    }
    return value;
}

float linear(int value)
{
    const float v = static_cast<float>(value) / 255.0f;
    return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}

uint32_t display(float value)
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    const float shown = v <= 0.0031308f ? v * 12.92f : 1.055f * powf(v, 1 / 2.4f) - 0.055f;
    return static_cast<uint32_t>(std::clamp(shown * 255.0f + 0.5f, 0.0f, 255.0f));
}

float wave(int value, float most)
{
    const float v = static_cast<float>(value - 9) / 9.0f;
    return (v < 0 ? -v * v : v * v) * most;
}

std::vector<float> cosines(int waves, int size)
{
    std::vector<float> all(static_cast<size_t>(waves * size));
    for (int at = 0; at < size; ++at) {
        for (int n = 0; n < waves; ++n) {
            all[static_cast<size_t>(at * waves + n)] = cosf(PI * static_cast<float>(n * at) / static_cast<float>(size));
        }
    }
    return all;
}

} // namespace

bool draw_blurhash(const std::string &hash, uint32_t *to, int width, int height, int stride)
{
    const int size = hash.size() >= 6 ? number(hash, 0, 1) : -1;
    const int across = size % 9 + 1, down = size / 9 + 1, count = across * down;
    if (size < 0 || down > MOST_WAVES || hash.size() != static_cast<size_t>(4 + 2 * count)) {
        return false;
    }
    const int step = number(hash, 1, 1), average = number(hash, 2, 4);
    if (step < 0 || average < 0) {
        return false;
    }
    std::vector<float> colors = {linear(average >> 16 & 255), linear(average >> 8 & 255), linear(average & 255)};
    for (int i = 1; i < count; ++i) {
        const int value = number(hash, static_cast<size_t>(4 + 2 * i), 2);
        if (value < 0) {
            return false;
        }
        const float most = static_cast<float>(step + 1) / 166.0f;
        for (const int part : {value / 361, value / 19 % 19, value % 19}) {
            colors.push_back(wave(part, most));
        }
    }
    const std::vector<float> xs = cosines(across, width), ys = cosines(down, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            float sum[3] = {};
            for (int i = 0; i < count; ++i) {
                const float basis = xs[static_cast<size_t>(x * across + i % across)] * ys[static_cast<size_t>(y * down + i / across)];
                for (int c = 0; c < 3; ++c) {
                    sum[c] += colors[static_cast<size_t>(i * 3 + c)] * basis;
                }
            }
            to[y * stride + x] = 0xFF000000u | display(sum[0]) << 16 | display(sum[1]) << 8 | display(sum[2]);
        }
    }
    return true;
}

} // namespace xlinx

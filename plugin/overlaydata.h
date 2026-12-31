// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <ctime>

/**
 * Memory shared between Klappe and the plugin it loads into gpu-screen-recorder.
 *
 * Klappe decides what to show and how it moves. The plugin works out the state for each
 * frame, so that movements are as smooth as the video. Lengths are in video pixels,
 * times are CLOCK_MONOTONIC in nanoseconds.
 */
namespace Overlay
{
constexpr uint32_t Version = 1;
constexpr int SpriteCount = 16;
constexpr int ClickCount = 8;
constexpr uint32_t MaxWidth = 2048;
constexpr uint32_t MaxHeight = 256;
constexpr int64_t ClickDuration = 500'000'000;

struct State {
    float x = 0; ///< Center
    float y = 0;
    float scale = 1;
    float opacity = 0;
};

struct Motion {
    State from;
    State to;
    int64_t start = 0;
    int64_t duration = 0;

    State at(int64_t now) const
    {
        const double t = duration > 0 ? std::clamp(double(now - start) / double(duration), 0.0, 1.0) : 1.0;
        const float eased = float(1 - (1 - t) * (1 - t) * (1 - t));
        const auto mix = [eased](float a, float b) {
            return a + (b - a) * eased;
        };
        return {mix(from.x, to.x), mix(from.y, to.y), mix(from.scale, to.scale), mix(from.opacity, to.opacity)};
    }
};

/** An image that moves. Written by Klappe only. */
struct Sprite {
    std::atomic<uint32_t> image; ///< Changes with the pixels
    std::atomic<uint32_t> sequence; ///< Odd while the motion is being written
    uint32_t width;
    uint32_t height;
    Motion motion;
};

struct Click {
    std::atomic<int64_t> time;
    float x; ///< Relative to the video, 0 to 1
    float y;
    uint32_t button; ///< 0 left, 1 right, 2 others
};

struct Data {
    uint32_t version; ///< Set by Klappe
    std::atomic<uint32_t> videoWidth; ///< Set by the plugin
    std::atomic<uint32_t> videoHeight;
    std::atomic<uint32_t> revision; ///< Changes with anything Klappe writes
    std::atomic<uint32_t> clickIndex;
    Click clicks[ClickCount];
    Sprite sprites[SpriteCount];
    uint8_t pixels[SpriteCount][MaxWidth * MaxHeight * 4]; ///< Premultiplied RGBA, tightly packed
};

static_assert(std::atomic<uint32_t>::is_always_lock_free && std::atomic<int64_t>::is_always_lock_free);

constexpr const char *EnvironmentVariable = "KLAPPE_OVERLAY";

inline int64_t now()
{
    timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return int64_t(time.tv_sec) * 1'000'000'000 + time.tv_nsec;
}
}

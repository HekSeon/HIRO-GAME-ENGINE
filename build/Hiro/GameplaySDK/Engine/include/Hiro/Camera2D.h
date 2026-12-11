#pragma once

#include <array>
#include <cstddef>

namespace Hiro
{
struct Camera2D
{
    static constexpr int CenterLimit = 100;
    static constexpr int MinZoom = 50;
    static constexpr int MaxZoom = 200;

    std::array<int, 2> position{};
    int zoomPercent = 100;
    float Zoom() const { return zoomPercent / 100.0f; }
    float Center(std::size_t axis) const { return position[axis] / 100.0f; }
    bool operator==(const Camera2D&) const = default;
};
}

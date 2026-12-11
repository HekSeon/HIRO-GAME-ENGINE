#include "ProjectSettings.h"
#include "SceneCollision.h"

#include <cmath>
#include <numbers>
#include <string_view>

namespace Hiro
{
size_t DrawAmberGrove(SceneFrame& frame, const Camera2D& camera, size_t objectCount,
    size_t player, std::uint32_t obstacles, int goal, int checkpoint)
{
    using Color = std::array<float, 3>;
    std::vector<MeshDraw> art;
    art.reserve(frame.meshes.size() + 640);
    const auto rectangle = [&](float x, float y, float width, float height, Color color, float angle = 0.0f)
    {
        art.push_back({{x, y}, width * 0.5f, angle, MeshShape::ArtRectangle, color, height / width});
    };
    frame.background = {0.063f, 0.19f, 0.19f, 1.0f};

    // Pixel-aligned background silhouettes move more slowly than the collision geometry.
    const float zoom = camera.Zoom();
    const auto backdrop = [&](float x, float y, float w, float h, Color color)
    {
        rectangle((x - camera.Center(0) * 0.25f) * zoom, (y - camera.Center(1) * 0.25f) * zoom,
            w * zoom, h * zoom, color);
    };
    // Store small hand-drawn textures as palette indices and merge adjacent
    // pixels into strips so every backend can draw them with the same geometry.
    const auto stamp = [&](float x, float y, float pixel, const auto& rows, const auto& palette)
    {
        for (size_t row = 0; row < rows.size(); ++row)
        {
            const std::string_view pixels(rows[row]);
            for (size_t first = 0; first < pixels.size();)
            {
                size_t end = first + 1;
                while (end < pixels.size() && pixels[end] == pixels[first])
                    ++end;
                if (pixels[first] != '.')
                    backdrop(x + (first + end) * pixel * 0.5f, y - (row + 0.5f) * pixel,
                        (end - first) * pixel, pixel, palette[pixels[first] - '0']);
                first = end;
            }
        }
    };
    for (int band = 0; band < 14; ++band)
    {
        const float light = band / 13.0f;
        backdrop(0.0f, -0.98f + band * 0.17f, 4.0f, 0.171f,
            {0.048f + light * 0.12f, 0.15f + light * 0.25f, 0.17f + light * 0.22f});
    }
    for (int col = 0; col < 29; ++col)
    {
        const float x = (col - 14) * 0.12f;
        const float height = 1.15f + ((col * 7 + col / 3) % 9) * 0.09f;
        const float tone = (col * 13 % 7) * 0.008f;
        backdrop(x, -1.02f + height / 2, 0.121f, height, {0.11f + tone, 0.30f + tone, 0.29f + tone});
        backdrop(x - 0.041f, -1.02f + height / 2, 0.022f, height, {0.16f + tone, 0.36f + tone, 0.34f + tone});
        const float ridge = 0.45f + ((col * 11 + col / 4) % 8) * 0.08f;
        backdrop(x, -1.05f + ridge / 2, 0.121f, ridge, {0.07f, 0.23f, 0.24f});
    }
    backdrop(0.71f, -0.52f, 0.19f, 0.73f, {0.13f, 0.40f, 0.41f});
    for (int stripe = 0; stripe < 7; ++stripe)
    {
        backdrop(0.63f + stripe * 0.024f, -0.52f, 0.012f, 0.65f - stripe % 3 * 0.11f,
            {0.26f, 0.62f, 0.59f});
        backdrop(0.628f + stripe * 0.024f, -0.62f + (stripe * 7 % 5) * 0.075f,
            0.007f, 0.13f, {0.43f, 0.77f, 0.70f});
    }
    for (int stripe = 0; stripe < 12; ++stripe)
        backdrop(0.37f + stripe * 0.056f, -0.90f + (stripe * 7 % 5) * 0.021f,
            0.08f, 0.012f, {0.21f, 0.48f, 0.47f});
    for (int branch = 0; branch < 18; ++branch)
    {
        const float x = -1.07f + branch * 0.029f;
        const float y = 0.03f + branch * 0.043f;
        const float height = 1.44f - branch * 0.073f;
        backdrop(x, y, 0.107f, height, {0.19f, 0.12f, 0.12f});
        backdrop(x + 0.022f, y + height * 0.06f, 0.011f, height * 0.79f, {0.31f, 0.18f, 0.11f});
    }
    constexpr Color leaves[]{{0.48f, 0.24f, 0.11f}, {0.74f, 0.39f, 0.12f},
        {0.94f, 0.62f, 0.15f}, {1.0f, 0.80f, 0.30f}};
    constexpr std::array canopy{
        "...11222....", ".112233222..", "012233332211", "122332222210",
        ".0122221110.", "..00111000..", "....00..0..."
    };
    for (int cluster = 0; cluster < 21; ++cluster)
    {
        const float x = -1.30f + cluster * 0.074f;
        const float y = 1.08f - (cluster * 7 % 6) * 0.047f;
        stamp(x, y, 0.021f + (cluster % 4) * 0.003f, canopy, leaves);
    }
    for (int speck = 0; speck < 27; ++speck)
    {
        const float x = -0.95f + (speck * 29 % 117) * 0.014f;
        const float y = 0.63f - (speck * 17 % 78) * 0.012f;
        backdrop(x, y, speck % 3 == 0 ? 0.016f : 0.008f, 0.012f, leaves[2 + speck % 2]);
    }
    const size_t backgroundCount = art.size();
    for (size_t index = 0; index < objectCount; ++index)
    {
        const auto& mesh = frame.meshes[index];
        const auto [x, y] = mesh.meshPosition;
        if (index != player && (obstacles & (std::uint32_t{1} << index)) != 0 &&
            mesh.shape == MeshShape::Quad && mesh.meshRotation == 0.0f)
        {
            // The grass surface coincides with the existing collision bounds.
            const auto bounds = GetMeshBounds(mesh);
            const float width = bounds.high[0] - bounds.low[0];
            const float height = bounds.high[1] - bounds.low[1];
            rectangle(x, y, width, height, {0.18f, 0.17f, 0.23f});
            for (int tile = 0; tile < 24; ++tile)
            {
                const int row = tile / 6;
                const float tileX = bounds.low[0] + ((tile % 6) + 0.5f) * width / 6.0f;
                const float tileY = bounds.low[1] + (row + 0.5f) * height / 4.0f;
                const float tone = (tile * 7 % 5) * 0.024f + row * 0.014f;
                rectangle(tileX, tileY, width / 6.25f, height / 4.3f,
                    {0.24f + tone, 0.23f + tone, 0.27f + tone});
                if ((tile + row) % 3 == 0)
                    rectangle(tileX - width * 0.026f, tileY + height * 0.052f,
                        width * 0.07f, height * 0.031f, {0.45f, 0.41f, 0.39f});
            }
            rectangle(x, bounds.high[1] - height * 0.065f, width, height * 0.13f, {0.78f, 0.56f, 0.16f});
            for (int tuft = 0; tuft < 9; ++tuft)
                rectangle(bounds.low[0] + (tuft + 0.5f) * width / 9.0f, bounds.high[1],
                    width / 17, height * (0.07f + (tuft % 3) * 0.05f), leaves[2 + tuft % 2]);
            if (static_cast<int>(index) == checkpoint)
            {
                rectangle(x, bounds.high[1] + zoom * 0.075f, zoom * 0.010f, zoom * 0.15f, {0.98f, 0.82f, 0.54f});
                rectangle(x + zoom * 0.036f, bounds.high[1] + zoom * 0.121f,
                    zoom * 0.07f, zoom * 0.053f, leaves[2]);
            }
        }
        else if (static_cast<int>(index) == goal)
        {
            const float size = mesh.meshScale * 0.62f;
            for (const float side : {-1.0f, 1.0f})
            {
                for (int stone = 0; stone < 5; ++stone)
                    rectangle(x + side * size * 0.82f, y - size * 0.54f + stone * size * 0.31f,
                        size * 0.32f, size * 0.29f, {0.30f + (stone % 3) * 0.055f, 0.29f, 0.30f});
                rectangle(x + side * size * 0.56f, y + size * 0.94f, size * 0.38f, size * 0.26f, {0.43f, 0.38f, 0.32f});
                rectangle(x + side * size * 0.25f, y + size * 1.08f, size * 0.30f, size * 0.26f, {0.53f, 0.46f, 0.36f});
            }
            rectangle(x, y, size, size, {0.76f, 0.37f, 0.09f}, std::numbers::pi_v<float> / 4);
            rectangle(x, y, size * 0.76f, size * 0.76f, {1.0f, 0.79f, 0.27f}, std::numbers::pi_v<float> / 4);
            rectangle(x, y, size * 0.29f, size * 0.29f, {1.0f, 0.98f, 0.72f});
        }
        else
        {
            art.push_back(mesh);
            if (index == player && mesh.shape == MeshShape::Triangle && mesh.meshRotation == 0.0f)
            {
                const float size = mesh.meshScale;
                for (const float eye : {-0.10f, 0.10f})
                    rectangle(x + eye * size, y, size * 0.055f, size * 0.17f, {0.18f, 0.095f, 0.08f});
            }
        }
    }
    art.insert(art.end(), frame.meshes.begin() + objectCount, frame.meshes.end());
    frame.meshes = std::move(art);
    return backgroundCount;
}
}

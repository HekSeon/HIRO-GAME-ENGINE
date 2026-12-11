#include "ProjectSettings.h"
#include "SceneCollision.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string_view>

namespace Hiro
{
namespace
{
using Color = std::array<float, 3>;
struct TextureRun
{
    int row, first, end;
    Color color;
};
struct GroveTexture
{
    int width = 0, height = 0;
    std::vector<TextureRun> runs;

    template<class Draw>
    bool DrawAt(const Draw& draw, float left, float top, float widthInWorld, float heightInWorld,
        Color tint = {1, 1, 1}) const
    {
        if (!width || !height)
            return false;
        const float dx = widthInWorld / width;
        const float dy = heightInWorld / height;
        for (const auto& run : runs)
            draw(left + (run.first + run.end) * 0.5f * dx, top - (run.row + 0.5f) * dy,
                (run.end - run.first) * dx, dy,
                {run.color[0] * tint[0], run.color[1] * tint[1], run.color[2] * tint[2]});
        return true;
    }
};

GroveTexture LoadGroveTexture(const std::filesystem::path& path)
{
    const auto bitmap = static_cast<HBITMAP>(LoadImageW(nullptr, path.c_str(), IMAGE_BITMAP,
        0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION));
    if (!bitmap)
        return {};
    BITMAP data{};
    GroveTexture texture;
    if (GetObjectW(bitmap, sizeof(data), &data) && data.bmWidth > 0 && data.bmWidth <= 256 &&
        data.bmHeight > 0 && data.bmHeight <= 256)
    {
        BITMAPINFO info{};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER), data.bmWidth, -data.bmHeight, 1, 32, BI_RGB};
        std::vector<DWORD> pixels(data.bmWidth * data.bmHeight);
        const HDC screen = GetDC(nullptr);
        if (screen && GetDIBits(screen, bitmap, 0, data.bmHeight, pixels.data(), &info, DIB_RGB_COLORS) == data.bmHeight)
        {
            texture.width = data.bmWidth;
            texture.height = data.bmHeight;
            for (int row = 0; row < texture.height; ++row)
                for (int first = 0; first < texture.width;)
                {
                    const auto* line = pixels.data() + row * texture.width;
                    const DWORD color = line[first] & 0xffffff;
                    int end = first + 1;
                    while (end < texture.width && (line[end] & 0xffffff) == color)
                        ++end;
                    if (color != 0xff00ff)
                        texture.runs.push_back({row, first, end, {
                            ((color >> 16) & 255) / 255.0f, ((color >> 8) & 255) / 255.0f, (color & 255) / 255.0f}});
                    first = end;
                }
        }
        if (screen)
            ReleaseDC(nullptr, screen);
    }
    DeleteObject(bitmap);
    return texture;
}

const auto& GroveTextures(const std::filesystem::path& assets)
{
    using Clock = std::chrono::steady_clock;
    constexpr std::array filenames{L"Background.bmp", L"Tree.bmp", L"Leaves.bmp", L"Stone.bmp"};
    static std::filesystem::path activeAssets;
    static Clock::time_point checked;
    static std::array<GroveTexture, filenames.size()> textures;
    static std::array<std::filesystem::file_time_type, filenames.size()> times;
    const auto now = Clock::now();
    const bool switched = assets != activeAssets;
    if (switched || now - checked >= std::chrono::milliseconds(500))
    {
        activeAssets = assets;
        checked = now;
        for (size_t index = 0; index < filenames.size(); ++index)
        {
            const auto path = assets / L"Textures" / filenames[index];
            std::error_code error;
            const auto time = assets.empty() ? (std::filesystem::file_time_type::min)() :
                std::filesystem::last_write_time(path, error);
            if (switched || time != times[index])
            {
                times[index] = time;
                textures[index] = error || assets.empty() ? GroveTexture{} : LoadGroveTexture(path);
            }
        }
    }
    return textures;
}
}

size_t DrawAmberGrove(SceneFrame& frame, const Camera2D& camera, size_t objectCount,
    size_t player, std::uint32_t obstacles, int goal, int checkpoint, const std::filesystem::path& assets)
{
    const auto& [background, tree, foliage, wall] = GroveTextures(assets);
    std::vector<MeshDraw> art;
    art.reserve(frame.meshes.size() + 1800);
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
    const auto stamp = [](const auto& draw, float x, float y, float pixel, const auto& rows, const auto& palette)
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
                    draw(x + (first + end) * pixel * 0.5f, y - (row + 0.5f) * pixel,
                        (end - first) * pixel, pixel, palette[pixels[first] - '0']);
                first = end;
            }
        }
    };
    if (!background.DrawAt(backdrop, -2.0f, 1.35f, 4.0f, 2.45f))
    {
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
    }
    // Distant ruined arches are built from horizontal stone courses.
    for (int arch = 0; arch < 4; ++arch)
    {
        const float center = -0.12f + arch * 0.30f;
        for (int course = 0; course < 31; ++course)
        {
            const float y = -0.61f + course * 0.035f;
            const float rise = (std::max)(0.0f, (course - 23) / 8.0f);
            const float gap = 0.098f * std::sqrt(1.0f - rise * rise);
            const float tone = ((course * 11 + arch * 3) % 7) * 0.009f;
            for (const float side : {-1.0f, 1.0f})
                backdrop(center + side * (gap + 0.038f), y, 0.086f, 0.034f,
                    {0.15f + tone, 0.38f + tone, 0.37f + tone});
        }
    }
    backdrop(0.0f, -0.96f, 4.0f, 0.23f, {0.08f, 0.29f, 0.31f});
    for (int stripe = 0; stripe < 22; ++stripe)
    {
        const float x = 0.58f + stripe * 0.012f;
        const float tone = (stripe * 13 % 11) * 0.025f;
        backdrop(x, -0.57f, 0.013f, 0.62f, {0.12f + tone, 0.43f + tone, 0.45f + tone});
        for (int splash = 0; splash < 4; ++splash)
        {
            const float offset = (stripe * 19 + splash * 13) % 29 * 0.017f;
            backdrop(x + offset - 0.24f, -0.88f - splash * 0.035f, 0.037f + tone, 0.008f,
                {0.21f + tone, 0.49f + tone, 0.51f + tone});
        }
        backdrop(x, -0.32f - (stripe * 7 % 17) * 0.026f, 0.006f, 0.08f,
            {0.48f, 0.77f, 0.74f});
    }
    // Paint the dappled streaks as tapered scan lines. Brightness falls off
    // toward the floor so the playfield retains its silhouette.
    for (int ray = 0; ray < 3; ++ray)
    {
        for (int row = 0; row < 37; ++row)
        {
            const float depth = row / 36.0f;
            const float y = 0.82f - depth * 1.09f;
            const float x = -0.79f + ray * 0.18f + depth * (0.58f + ray * 0.09f);
            const float light = (1.0f - depth) * (0.14f - ray * 0.022f);
            // Dither the edges into the existing background instead of drawing a solid stripe.
            for (int edge = 0; edge < 3; ++edge)
            {
                const float jitter = ((row * 17 + ray * 13 + edge * 11) % 8 - 4) * 0.002f;
                backdrop(x + edge * 0.023f + jitter, y,
                    (0.030f + depth * 0.018f) * (edge == 1 ? 1.0f : 0.63f), 0.012f,
                    {0.25f + light, 0.42f + light, 0.35f + light * 0.5f});
            }
        }
    }
    if (!tree.DrawAt(backdrop, -1.20f, 0.95f, 0.75f, 1.78f))
    {
        for (int branch = 0; branch < 18; ++branch)
        {
            const float x = -1.07f + branch * 0.029f;
            const float y = 0.03f + branch * 0.043f;
            const float height = 1.44f - branch * 0.073f;
            backdrop(x, y, 0.107f, height, {0.19f, 0.12f, 0.12f});
            backdrop(x + 0.022f, y + height * 0.06f, 0.011f, height * 0.79f, {0.31f, 0.18f, 0.11f});
        }
        for (int grain = 0; grain < 44; ++grain)
        {
            const float depth = grain / 43.0f;
            const float y = -0.65f + depth * 1.39f;
            const float x = -1.01f + depth * depth * 0.42f + ((grain * 23 % 15) - 7) * 0.015f;
            const float shade = (grain * 11 % 7) * 0.022f;
            backdrop(x, y, 0.018f + shade * 0.12f, 0.039f + shade * 0.36f,
                {0.24f + shade, 0.14f + shade * 0.62f, 0.11f + shade * 0.28f});
        }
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
        const float pixel = 0.021f + (cluster % 4) * 0.003f;
        if (!foliage.DrawAt(backdrop, x, y, pixel * 12, pixel * canopy.size()))
            stamp(backdrop, x, y, pixel, canopy, leaves);
    }
    for (int speck = 0; speck < 27; ++speck)
    {
        const float x = -0.95f + (speck * 29 % 117) * 0.014f;
        const float y = 0.63f - (speck * 17 % 78) * 0.012f;
        backdrop(x, y, speck % 3 == 0 ? 0.016f : 0.008f, 0.012f, leaves[2 + speck % 2]);
    }
    for (int cluster = 0; cluster < 18; ++cluster)
    {
        const float x = -1.18f + (cluster * 37 % 173) * 0.014f;
        const float y = cluster % 3 == 0 ? 0.91f : -0.80f - (cluster % 5) * 0.035f;
        const float pixel = 0.011f + (cluster % 4) * 0.002f;
        if (!foliage.DrawAt(backdrop, x, y, pixel * 12, pixel * canopy.size()))
            stamp(backdrop, x, y, pixel, canopy, leaves);
    }
    constexpr std::array fern{
        ".....2......", "....22..2...", "..2..222....", "...212......",
        "22..12..22..", ".22212222...", "...1122.....", ".221122222..",
        "21111110000.", "..001100....", "....00......"
    };
    constexpr Color undergrowth[]{{0.045f, 0.16f, 0.16f}, {0.08f, 0.26f, 0.24f}, {0.17f, 0.37f, 0.31f}};
    for (int plant = 0; plant < 13; ++plant)
    {
        const float x = -1.29f + plant * 0.194f;
        const float y = -0.73f - (plant * 7 % 5) * 0.037f;
        stamp(backdrop, x, y, 0.013f + (plant * 7 % 3) * 0.003f, fern, undergrowth);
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
            constexpr std::array stone{
                ".333333.", "33222221", "32212211", "32221110",
                "32111110", "32111000", "2111000.", ".00000.."
            };
            constexpr Color stoneShades[]{{0.16f, 0.15f, 0.20f}, {0.25f, 0.24f, 0.29f},
                {0.35f, 0.33f, 0.36f}, {0.46f, 0.43f, 0.42f}};
            const int columns = std::clamp(static_cast<int>(width / (zoom * 0.069f)), 2, 32);
            const float cellWidth = width / columns;
            const float cellHeight = height / 3.0f;
            for (int row = 0; row < 3; ++row)
            {
                const float top = bounds.high[1] - row * cellHeight;
                for (int column = -1; column < columns; ++column)
                {
                    const float left = bounds.low[0] + (column + (row % 2) * 0.5f) * cellWidth;
                    const float shade = ((column + 1) * 11 % 7) * 0.009f - row * 0.025f;
                    const auto drawStone = [&](float centerX, float centerY, float runWidth, float runHeight, Color color)
                    {
                        const float low = (std::max)(bounds.low[0], centerX - runWidth * 0.5f);
                        const float high = (std::min)(bounds.high[0], centerX + runWidth * 0.5f);
                        if (high <= low)
                            return;
                        const float rowPosition = (top - centerY) / cellWidth;
                        for (auto& channel : color)
                            channel += shade;
                        rectangle((low + high) * 0.5f, top - rowPosition * cellHeight,
                            high - low, cellHeight * runHeight / cellWidth, color);
                    };
                    if (!wall.DrawAt(drawStone, left, top, cellWidth, cellWidth))
                        stamp(drawStone, left, top, cellWidth / stone.size(), stone, stoneShades);
                }
            }
            rectangle(x, bounds.high[1] - height * 0.065f, width, height * 0.13f, {0.78f, 0.56f, 0.16f});
            const int bladeCount = std::clamp(static_cast<int>(width / (zoom * 0.013f)), 1, 100);
            for (int blade = 0; blade < bladeCount; ++blade)
            {
                const float bladeX = bounds.low[0] + (blade + 0.5f) * width / bladeCount;
                const float bladeHeight = zoom * (0.009f + (blade * 11 % 7) * 0.004f);
                rectangle(bladeX, bounds.high[1] + bladeHeight * 0.20f,
                    width / bladeCount, bladeHeight, leaves[1 + blade % 3]);
                if (blade % 5 == 1)
                    rectangle(bladeX, bounds.high[1] - height * 0.25f,
                        width / bladeCount * 0.55f, height * (0.36f + blade % 3 * 0.09f), leaves[0]);
            }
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
            constexpr std::array star{
                ".....0.....", "....010....", "....020....", "00001210000",
                ".012222210.", "..0122210..", "...02220...", "..0121210..",
                "..0100010..", "..00...00.."
            };
            constexpr Color glow[]{{0.77f, 0.35f, 0.07f}, {1.0f, 0.79f, 0.24f}, {1.0f, 0.97f, 0.70f}};
            const float pixel = size * 0.105f;
            stamp(rectangle, x - 5.5f * pixel, y + 5.0f * pixel, pixel, star, glow);
        }
        else if (index == player && mesh.shape == MeshShape::Triangle && mesh.meshRotation == 0.0f)
        {
            constexpr std::array sprite{
                "......0......", ".....010.....", ".....020.....", "....0120.....",
                "....02210....", "...0122210...", "...0222220...", "..012222210..",
                "..022222220..", ".01222323210.", ".02222323220.", "0122222222210",
                "0111111111110", "0000000000000"
            };
            std::array<Color, 4> palette{{{0.21f, 0.11f, 0.075f}, {0.95f, 0.51f, 0.12f},
                {1.0f, 0.78f, 0.29f}, {0.26f, 0.13f, 0.08f}}};
            for (auto& color : palette)
                for (size_t channel = 0; channel < color.size(); ++channel)
                    color[channel] *= mesh.tint[channel];
            const auto bounds = GetMeshBounds(mesh);
            const float pixel = (bounds.high[0] - bounds.low[0]) / 13.0f;
            const float rowHeight = (bounds.high[1] - bounds.low[1]) / sprite.size();
            const auto drawBody = [&](float centerX, float centerY, float width, float, Color color)
            {
                const float row = (bounds.high[1] - centerY) / pixel;
                rectangle(centerX, bounds.high[1] - row * rowHeight, width, rowHeight, color);
            };
            stamp(drawBody, bounds.low[0], bounds.high[1], pixel, sprite, palette);
        }
        else
            art.push_back(mesh);
    }
    art.insert(art.end(), frame.meshes.begin() + objectCount, frame.meshes.end());
    frame.meshes = std::move(art);
    return backgroundCount;
}
}

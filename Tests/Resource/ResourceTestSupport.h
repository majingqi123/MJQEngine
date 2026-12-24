#pragma once

#include <MJQ/Core/Error.h>
#include <MJQ/Resource/Resource.h>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace MjqResourceTest
{
inline constexpr std::uint32_t Crc32(const std::uint8_t* data, std::size_t size) noexcept
{
    std::uint32_t crc = 0xFFFFFFFFU;
    for (std::size_t i = 0U; i < size; ++i)
    {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
        {
            const std::uint32_t mask = static_cast<std::uint32_t>(-(static_cast<std::int32_t>(crc & 1U)));
            crc = (crc >> 1U) ^ (0xEDB88320U & mask);
        }
    }
    return crc ^ 0xFFFFFFFFU;
}

inline void AppendU32Be(std::vector<std::uint8_t>& out, std::uint32_t value)
{
    out.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
}

inline void AppendU32Le(std::vector<std::uint8_t>& out, std::uint32_t value)
{
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
}

inline void AppendU16Le(std::vector<std::uint8_t>& out, std::uint16_t value)
{
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((static_cast<std::uint32_t>(value) >> 8U) & 0xFFU));
}

inline void AppendPngChunk(std::vector<std::uint8_t>& out, const char* type, const std::vector<std::uint8_t>& data)
{
    AppendU32Be(out, static_cast<std::uint32_t>(data.size()));
    const std::size_t typeOffset = out.size();
    out.push_back(static_cast<std::uint8_t>(type[0]));
    out.push_back(static_cast<std::uint8_t>(type[1]));
    out.push_back(static_cast<std::uint8_t>(type[2]));
    out.push_back(static_cast<std::uint8_t>(type[3]));
    out.insert(out.end(), data.begin(), data.end());
    const std::uint32_t crc = Crc32(out.data() + typeOffset, 4U + data.size());
    AppendU32Be(out, crc);
}

inline std::vector<std::uint8_t> MakeRgbPng(std::uint32_t width, std::uint32_t height,
                                            const std::vector<std::uint8_t>& rgb)
{
    std::vector<std::uint8_t> raw;
    for (std::uint32_t y = 0U; y < height; ++y)
    {
        raw.push_back(0U);
        const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) * 3U;
        const std::size_t rowBytes = static_cast<std::size_t>(width) * 3U;
        raw.insert(raw.end(), rgb.begin() + static_cast<std::ptrdiff_t>(row),
                   rgb.begin() + static_cast<std::ptrdiff_t>(row + rowBytes));
    }

    std::vector<std::uint8_t> zlib;
    zlib.push_back(0x78U);
    zlib.push_back(0x01U);
    std::size_t offset = 0U;
    while (offset < raw.size())
    {
        const std::size_t remaining = raw.size() - offset;
        const std::uint16_t block = static_cast<std::uint16_t>(remaining > 65535U ? 65535U : remaining);
        const bool last = offset + block == raw.size();
        zlib.push_back(last ? 0x01U : 0x00U);
        zlib.push_back(static_cast<std::uint8_t>(block & 0xFFU));
        zlib.push_back(static_cast<std::uint8_t>((static_cast<std::uint32_t>(block) >> 8U) & 0xFFU));
        const std::uint16_t nlen = static_cast<std::uint16_t>(~block);
        zlib.push_back(static_cast<std::uint8_t>(nlen & 0xFFU));
        zlib.push_back(static_cast<std::uint8_t>((static_cast<std::uint32_t>(nlen) >> 8U) & 0xFFU));
        zlib.insert(zlib.end(), raw.begin() + static_cast<std::ptrdiff_t>(offset),
                    raw.begin() + static_cast<std::ptrdiff_t>(offset + block));
        offset += block;
    }
    std::uint32_t s1 = 1U;
    std::uint32_t s2 = 0U;
    for (std::uint8_t byte : raw)
    {
        s1 = (s1 + byte) % 65521U;
        s2 = (s2 + s1) % 65521U;
    }
    AppendU32Be(zlib, (s2 << 16U) | s1);

    std::vector<std::uint8_t> png{0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU};
    std::vector<std::uint8_t> ihdr;
    AppendU32Be(ihdr, width);
    AppendU32Be(ihdr, height);
    ihdr.push_back(8U);
    ihdr.push_back(2U);
    ihdr.push_back(0U);
    ihdr.push_back(0U);
    ihdr.push_back(0U);
    AppendPngChunk(png, "IHDR", ihdr);
    AppendPngChunk(png, "IDAT", zlib);
    AppendPngChunk(png, "IEND", {});
    return png;
}

inline std::vector<std::uint8_t> MakeBmp24(std::uint32_t width, std::uint32_t height,
                                           const std::vector<std::uint8_t>& rgbTopDown)
{
    const std::uint32_t rowStride = (width * 3U + 3U) & ~3U;
    const std::uint32_t pixelBytes = rowStride * height;
    std::vector<std::uint8_t> bmp;
    bmp.push_back('B');
    bmp.push_back('M');
    AppendU32Le(bmp, 54U + pixelBytes);
    AppendU16Le(bmp, 0U);
    AppendU16Le(bmp, 0U);
    AppendU32Le(bmp, 54U);
    AppendU32Le(bmp, 40U);
    AppendU32Le(bmp, width);
    AppendU32Le(bmp, height);
    AppendU16Le(bmp, 1U);
    AppendU16Le(bmp, 24U);
    AppendU32Le(bmp, 0U);
    AppendU32Le(bmp, pixelBytes);
    AppendU32Le(bmp, 2835U);
    AppendU32Le(bmp, 2835U);
    AppendU32Le(bmp, 0U);
    AppendU32Le(bmp, 0U);
    for (std::uint32_t y = 0U; y < height; ++y)
    {
        const std::uint32_t srcY = height - 1U - y;
        for (std::uint32_t x = 0U; x < width; ++x)
        {
            const std::size_t index = (static_cast<std::size_t>(srcY) * width + x) * 3U;
            bmp.push_back(rgbTopDown[index + 2U]);
            bmp.push_back(rgbTopDown[index + 1U]);
            bmp.push_back(rgbTopDown[index + 0U]);
        }
        for (std::uint32_t pad = width * 3U; pad < rowStride; ++pad)
        {
            bmp.push_back(0U);
        }
    }
    return bmp;
}

inline std::vector<std::uint8_t> MakeTga24(std::uint32_t width, std::uint32_t height,
                                           const std::vector<std::uint8_t>& rgbTopDown)
{
    std::vector<std::uint8_t> tga(18U, 0U);
    tga[2] = 2U;
    tga[12] = static_cast<std::uint8_t>(width & 0xFFU);
    tga[13] = static_cast<std::uint8_t>((width >> 8U) & 0xFFU);
    tga[14] = static_cast<std::uint8_t>(height & 0xFFU);
    tga[15] = static_cast<std::uint8_t>((height >> 8U) & 0xFFU);
    tga[16] = 24U;
    tga[17] = 0x20U;
    for (std::uint32_t y = 0U; y < height; ++y)
    {
        for (std::uint32_t x = 0U; x < width; ++x)
        {
            const std::size_t index = (static_cast<std::size_t>(y) * width + x) * 3U;
            tga.push_back(rgbTopDown[index + 2U]);
            tga.push_back(rgbTopDown[index + 1U]);
            tga.push_back(rgbTopDown[index + 0U]);
        }
    }
    return tga;
}

inline std::string Base64Encode(const std::vector<std::uint8_t>& data)
{
    static constexpr char kTable[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    std::size_t i = 0U;
    while (i + 2U < data.size())
    {
        const std::uint32_t n = (static_cast<std::uint32_t>(data[i]) << 16U) |
                                (static_cast<std::uint32_t>(data[i + 1U]) << 8U) | data[i + 2U];
        out.push_back(kTable[(n >> 18U) & 63U]);
        out.push_back(kTable[(n >> 12U) & 63U]);
        out.push_back(kTable[(n >> 6U) & 63U]);
        out.push_back(kTable[n & 63U]);
        i += 3U;
    }
    if (i < data.size())
    {
        std::uint32_t n = static_cast<std::uint32_t>(data[i]) << 16U;
        out.push_back(kTable[(n >> 18U) & 63U]);
        if (i + 1U < data.size())
        {
            n |= static_cast<std::uint32_t>(data[i + 1U]) << 8U;
            out.push_back(kTable[(n >> 12U) & 63U]);
            out.push_back(kTable[(n >> 6U) & 63U]);
            out.push_back('=');
        }
        else
        {
            out.push_back(kTable[(n >> 12U) & 63U]);
            out.push_back('=');
            out.push_back('=');
        }
    }
    return out;
}

class TempAssetRoot
{
public:
    TempAssetRoot()
    {
        static std::uint32_t serial = 0U;
        ++serial;
        m_path = std::filesystem::temp_directory_path() / "mjq_resource_tests" /
                 ("case_" + std::to_string(serial) + "_" + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::create_directories(m_path);
        const std::u8string utf8Path = m_path.u8string();
        m_utf8.assign(reinterpret_cast<const char*>(utf8Path.data()), utf8Path.size());
        for (char& ch : m_utf8)
        {
            if (ch == '\\')
            {
                ch = '/';
            }
        }
    }

    // NOLINTNEXTLINE(bugprone-exception-escape) -- Uses the error_code overload; MSVC STL internals still look throwing to the analyzer.
    ~TempAssetRoot() noexcept
    {
        std::error_code error;
        std::filesystem::remove_all(m_path, error);
    }

    TempAssetRoot(const TempAssetRoot&) = delete;
    TempAssetRoot& operator=(const TempAssetRoot&) = delete;
    TempAssetRoot(TempAssetRoot&&) = delete;
    TempAssetRoot& operator=(TempAssetRoot&&) = delete;

    [[nodiscard]] const char* CStr() const noexcept
    {
        return m_utf8.c_str();
    }

    [[nodiscard]] const std::filesystem::path& Path() const noexcept
    {
        return m_path;
    }

    void WriteBytes(std::string_view relative, const std::vector<std::uint8_t>& bytes) const
    {
        const std::filesystem::path file = m_path / std::filesystem::path(std::string(relative));
        std::filesystem::create_directories(file.parent_path());
        std::ofstream out(file, std::ios::binary);
        REQUIRE(out.good());
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        REQUIRE(out.good());
    }

    void WriteText(std::string_view relative, std::string_view text) const
    {
        WriteBytes(relative, std::vector<std::uint8_t>(text.begin(), text.end()));
    }

    void CopyFixture(std::string_view relative, std::string_view fixtureName) const
    {
        const std::filesystem::path source =
            std::filesystem::path(MJQ_RESOURCE_TEST_FIXTURE_DIR) / std::filesystem::path(std::string(fixtureName));
        const std::filesystem::path dest = m_path / std::filesystem::path(std::string(relative));
        std::filesystem::create_directories(dest.parent_path());
        std::filesystem::copy_file(source, dest, std::filesystem::copy_options::overwrite_existing);
    }

private:
    std::filesystem::path m_path;
    std::string m_utf8;
};

[[nodiscard]] inline MJQ::Resource::ResourceManager MakeManager(const TempAssetRoot& root,
                                                                MJQ::Resource::ResourceConfig config = {})
{
    config.assetRoot = root.CStr();
    auto created = MJQ::Resource::ResourceManager::Create(config);
    REQUIRE(created.HasValue());
    return std::move(created.Value());
}

inline void RequireError(const MJQ::Core::Error& error, MJQ::Resource::ResourceError expected)
{
    REQUIRE(error.code == MJQ::Resource::ToErrorCode(expected));
}

[[nodiscard]] inline std::vector<std::uint8_t> MakeTriangleBin()
{
    const float positions[] = {0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F};
    std::vector<std::uint8_t> bytes(sizeof(positions));
    std::memcpy(bytes.data(), positions, sizeof(positions));
    return bytes;
}

[[nodiscard]] inline std::string MakeTriangleGltf(std::string_view bufferUri, std::string_view extraJson = {})
{
    std::string json =
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":")";
    json += bufferUri;
    json += "\"}]";
    json += extraJson;
    json += '}';
    return json;
}

[[nodiscard]] inline std::vector<std::uint8_t> MakeGlb(std::string_view json, const std::vector<std::uint8_t>& bin)
{
    std::string jsonPadded(json);
    while ((jsonPadded.size() % 4U) != 0U)
    {
        jsonPadded.push_back(' ');
    }
    std::vector<std::uint8_t> binPadded = bin;
    while ((binPadded.size() % 4U) != 0U)
    {
        binPadded.push_back(0U);
    }
    const std::uint32_t jsonLength = static_cast<std::uint32_t>(jsonPadded.size());
    const std::uint32_t binLength = static_cast<std::uint32_t>(binPadded.size());
    const std::uint32_t total = 12U + 8U + jsonLength + (binPadded.empty() ? 0U : 8U + binLength);
    std::vector<std::uint8_t> glb;
    AppendU32Le(glb, 0x46546C67U);
    AppendU32Le(glb, 2U);
    AppendU32Le(glb, total);
    AppendU32Le(glb, jsonLength);
    AppendU32Le(glb, 0x4E4F534AU);
    glb.insert(glb.end(), jsonPadded.begin(), jsonPadded.end());
    if (!binPadded.empty())
    {
        AppendU32Le(glb, binLength);
        AppendU32Le(glb, 0x004E4942U);
        glb.insert(glb.end(), binPadded.begin(), binPadded.end());
    }
    return glb;
}
} // namespace MjqResourceTest

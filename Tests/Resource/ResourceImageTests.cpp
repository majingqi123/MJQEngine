#include <MJQ/Resource/Resource.h>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "ResourceTestSupport.h"

namespace
{
constexpr std::uint8_t kTopRedBottomBlue[] = {
    255U, 0U, 0U, 0U, 255U, 0U, 0U, 0U, 255U, 255U, 255U, 0U,
};

[[nodiscard]] std::vector<std::uint8_t> TopRedBottomBluePixels()
{
    return std::vector<std::uint8_t>(kTopRedBottomBlue, kTopRedBottomBlue + sizeof(kTopRedBottomBlue));
}
} // namespace

TEST_CASE("TC-07 image decode format and top-down layout", "[resource][image]")
{
    MjqResourceTest::TempAssetRoot root;
    const std::vector<std::uint8_t> pixels = TopRedBottomBluePixels();
    root.WriteBytes("color.png", MjqResourceTest::MakeRgbPng(2U, 2U, pixels));
    root.WriteBytes("color.bmp", MjqResourceTest::MakeBmp24(2U, 2U, pixels));
    root.WriteBytes("color.tga", MjqResourceTest::MakeTga24(2U, 2U, pixels));
    root.CopyFixture("color.jpg", "Color2x2.jpg");
    root.CopyFixture("color16.png", "Color16.png");
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root);

    auto checkTopDownRgba = [&](MJQ::Resource::ImageHandle handle)
    {
        auto view = manager.GetImage(handle);
        REQUIRE(view.HasValue());
        REQUIRE(view.Value().rowPitchBytes == view.Value().width * view.Value().channels);
        REQUIRE(view.Value().channels == 4U);
        REQUIRE(view.Value().pixels != nullptr);
        REQUIRE(static_cast<std::uint8_t>(view.Value().pixels[0]) > 200U);
        REQUIRE(static_cast<std::uint8_t>(view.Value().pixels[2]) < 40U);
        const std::size_t bottom = static_cast<std::size_t>(view.Value().rowPitchBytes);
        REQUIRE(static_cast<std::uint8_t>(view.Value().pixels[bottom + 2U]) > 200U);
    };

    auto png = manager.LoadImage("color.png");
    REQUIRE(png.HasValue());
    checkTopDownRgba(png.Value());

    auto bmp = manager.LoadImage("color.bmp");
    REQUIRE(bmp.HasValue());
    checkTopDownRgba(bmp.Value());

    auto tga = manager.LoadImage("color.tga");
    REQUIRE(tga.HasValue());
    checkTopDownRgba(tga.Value());

    auto jpg = manager.LoadImage("color.jpg");
    REQUIRE(jpg.HasValue());
    auto jpgView = manager.GetImage(jpg.Value());
    REQUIRE(jpgView.HasValue());
    REQUIRE(jpgView.Value().width == 16U);
    REQUIRE(jpgView.Value().height == 16U);
    REQUIRE(jpgView.Value().pixels != nullptr);
    REQUIRE(jpgView.Value().channels == 4U);
    REQUIRE(jpgView.Value().rowPitchBytes == jpgView.Value().width * jpgView.Value().channels);
    REQUIRE(static_cast<std::uint8_t>(jpgView.Value().pixels[0]) > 200U);
    REQUIRE(static_cast<std::uint8_t>(jpgView.Value().pixels[2]) < 40U);
    const std::size_t jpgBottom =
        static_cast<std::size_t>(jpgView.Value().height - 1U) * static_cast<std::size_t>(jpgView.Value().rowPitchBytes);
    REQUIRE(static_cast<std::uint8_t>(jpgView.Value().pixels[jpgBottom + 2U]) > 200U);
    REQUIRE(static_cast<std::uint8_t>(jpgView.Value().pixels[jpgBottom]) < 40U);

    auto png16 = manager.LoadImage("color16.png");
    REQUIRE(png16.HasValue());
    REQUIRE(manager.GetImage(png16.Value()).Value().format == MJQ::Resource::ImagePixelFormat::RGBA8Unorm);

    auto native = manager.LoadImage("color.png", {.forceRgba = false, .srgb = false});
    REQUIRE(native.HasValue());
    auto nativeView = manager.GetImage(native.Value());
    REQUIRE(nativeView.HasValue());
    REQUIRE(nativeView.Value().channels == 4U);
    REQUIRE(nativeView.Value().format == MJQ::Resource::ImagePixelFormat::RGBA8Unorm);
    REQUIRE(static_cast<std::uint8_t>(nativeView.Value().pixels[3]) == 255U);
}

TEST_CASE("TC-08 image cache keys and embedded reload rejection", "[resource][image]")
{
    MjqResourceTest::TempAssetRoot root;
    const std::vector<std::uint8_t> pixels = TopRedBottomBluePixels();
    root.WriteBytes("color.png", MjqResourceTest::MakeRgbPng(2U, 2U, pixels));
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root);

    auto linear = manager.LoadImage("color.png", {.forceRgba = true, .srgb = false});
    auto srgb = manager.LoadImage("color.png", {.forceRgba = true, .srgb = true});
    auto native = manager.LoadImage("color.png", {.forceRgba = false, .srgb = false});
    REQUIRE(linear.HasValue());
    REQUIRE(srgb.HasValue());
    REQUIRE(native.HasValue());
    REQUIRE(linear.Value().raw != srgb.Value().raw);
    REQUIRE(manager.GetImage(srgb.Value()).Value().isSrgb);
    REQUIRE(manager.GetImage(srgb.Value()).Value().format == MJQ::Resource::ImagePixelFormat::RGBA8Srgb);
    REQUIRE_FALSE(manager.GetImage(linear.Value()).Value().isSrgb);

    const auto png = MjqResourceTest::MakeRgbPng(2U, 2U, pixels);
    const std::string dataUri = "data:image/png;base64," + MjqResourceTest::Base64Encode(png);
    const auto bin = MjqResourceTest::MakeTriangleBin();
    root.WriteBytes("tri.bin", bin);
    std::string gltf = R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
                       R"("meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0}]}],)"
                       R"("materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}],)"
                       R"("textures":[{"source":0}],)"
                       R"("images":[{"uri":")";
    gltf += dataUri;
    gltf += R"("}],)";
    gltf +=
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})";
    root.WriteText("embedded.gltf", gltf);
    auto model = manager.LoadModel("embedded.gltf");
    REQUIRE(model.HasValue());
    auto modelView = manager.GetModel(model.Value());
    REQUIRE(modelView.HasValue());
    REQUIRE(modelView.Value().materialCount == 1U);
    const auto embedded = modelView.Value().materials[0].baseColorTexture;
    REQUIRE(embedded.IsValid());
    REQUIRE(manager.GetImage(embedded).Value().isEmbedded);
    MjqResourceTest::RequireError(manager.ReloadImage(embedded).GetError(),
                                  MJQ::Resource::ResourceError::InvalidArgument);
}

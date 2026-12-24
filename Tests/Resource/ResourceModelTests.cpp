#include <MJQ/Resource/Resource.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "ResourceTestSupport.h"

TEST_CASE("TC-09 glTF parse left-handed conversion and defaults", "[resource][model]")
{
    MjqResourceTest::TempAssetRoot root;
    const auto bin = MjqResourceTest::MakeTriangleBin();
    root.WriteBytes("tri.bin", bin);
    root.WriteText("tri.gltf", MjqResourceTest::MakeTriangleGltf("tri.bin"));
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root);

    auto model = manager.LoadModel("tri.gltf");
    REQUIRE(model.HasValue());
    auto view = manager.GetModel(model.Value());
    REQUIRE(view.HasValue());
    REQUIRE(view.Value().vertexCount == 3U);
    REQUIRE(view.Value().indexCount == 3U);
    REQUIRE(view.Value().indices[0] == 0U);
    REQUIRE(view.Value().indices[1] == 2U);
    REQUIRE(view.Value().indices[2] == 1U);
    REQUIRE(view.Value().vertices[2].position.z == -1.0F);
    REQUIRE(view.Value().vertices[0].uv0.x == 0.0F);
    REQUIRE(view.Value().vertices[0].tangent.x == 1.0F);
    const auto& n0 = view.Value().vertices[0].normal;
    const float normalLen = std::sqrt(n0.x * n0.x + n0.y * n0.y + n0.z * n0.z);
    REQUIRE(normalLen > 0.9F);
    // Triangle (0,0,0), (1,0,0), (0,1,1) has RH normal (0, -1/sqrt(2), +1/sqrt(2)); LH flips Z to negative.
    REQUIRE(std::fabs(n0.x) < 1e-4F);
    REQUIRE(n0.y < -0.7F);
    REQUIRE(n0.z < -0.7F);

    const std::string dataUri = "data:application/octet-stream;base64," + MjqResourceTest::Base64Encode(bin);
    root.WriteText("tri_data.gltf", MjqResourceTest::MakeTriangleGltf(dataUri));
    REQUIRE(manager.LoadModel("tri_data.gltf").HasValue());

    const std::string glbJson =
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36}]})";
    root.WriteBytes("tri.glb", MjqResourceTest::MakeGlb(glbJson, bin));
    REQUIRE(manager.LoadModel("tri.glb").HasValue());

    const std::string hierarchy =
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],)"
        R"("nodes":[{"children":[1],"translation":[1,0,0]},{"mesh":0,"scale":[1,1,-1]}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})";
    root.WriteText("hierarchy.gltf", hierarchy);
    auto hier = manager.LoadModel("hierarchy.gltf");
    REQUIRE(hier.HasValue());
    auto hierView = manager.GetModel(hier.Value());
    REQUIRE(hierView.HasValue());
    REQUIRE(hierView.Value().nodeCount == 2U);
    REQUIRE(hierView.Value().nodes[0].parentIndex == -1);
    REQUIRE(hierView.Value().nodes[1].parentIndex == 0);
    REQUIRE(hierView.Value().nodes[1].hasNegativeScale);

    const std::string zTranslate =
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],)"
        R"("nodes":[{"mesh":0,"translation":[0,0,2]}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})";
    root.WriteText("ztranslate.gltf", zTranslate);
    auto zModel = manager.LoadModel("ztranslate.gltf");
    REQUIRE(zModel.HasValue());
    auto zView = manager.GetModel(zModel.Value());
    REQUIRE(zView.HasValue());
    REQUIRE(zView.Value().nodeCount == 1U);
    REQUIRE(zView.Value().nodes[0].localTransform.At(2, 3) == -2.0F);

    std::vector<std::uint8_t> ntbBin = bin;
    const float normals[] = {0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F};
    const float tangents[] = {1.0F, 0.0F, 0.0F, 1.0F, 1.0F, 0.0F, 0.0F, 1.0F, 1.0F, 0.0F, 0.0F, 1.0F};
    const auto* normalBytes = reinterpret_cast<const std::uint8_t*>(normals);
    const auto* tangentBytes = reinterpret_cast<const std::uint8_t*>(tangents);
    ntbBin.insert(ntbBin.end(), normalBytes, normalBytes + sizeof(normals));
    ntbBin.insert(ntbBin.end(), tangentBytes, tangentBytes + sizeof(tangents));
    root.WriteBytes("ntb.bin", ntbBin);
    root.WriteText("ntb.gltf",
                   R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
                   R"("meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1,"TANGENT":2}}]}],)"
                   R"("accessors":[)"
                   R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]},)"
                   R"({"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},)"
                   R"({"bufferView":2,"componentType":5126,"count":3,"type":"VEC4"}],)"
                   R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},)"
                   R"({"buffer":0,"byteOffset":36,"byteLength":36},{"buffer":0,"byteOffset":72,"byteLength":48}],)"
                   R"("buffers":[{"byteLength":120,"uri":"ntb.bin"}]})");
    auto ntbModel = manager.LoadModel("ntb.gltf");
    REQUIRE(ntbModel.HasValue());
    auto ntbView = manager.GetModel(ntbModel.Value());
    REQUIRE(ntbView.HasValue());
    REQUIRE(ntbView.Value().vertices[0].normal.z == -1.0F);
    REQUIRE(ntbView.Value().vertices[0].tangent.x == 1.0F);
    REQUIRE(ntbView.Value().vertices[0].tangent.w == -1.0F);

    const auto sharedPng =
        MjqResourceTest::MakeRgbPng(2U, 2U, {255U, 0U, 0U, 0U, 255U, 0U, 0U, 0U, 255U, 255U, 255U, 0U});
    root.WriteBytes("shared.png", sharedPng);
    root.WriteText(
        "shared.gltf",
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0}]}],)"
        R"("materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}},)"
        R"("normalTexture":{"index":0}}],)"
        R"("textures":[{"source":0}],)"
        R"("images":[{"uri":"shared.png"}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})");
    auto sharedModel = manager.LoadModel("shared.gltf");
    REQUIRE(sharedModel.HasValue());
    auto sharedView = manager.GetModel(sharedModel.Value());
    REQUIRE(sharedView.HasValue());
    const auto sharedBase = sharedView.Value().materials[0].baseColorTexture;
    const auto sharedNormal = sharedView.Value().materials[0].normalTexture;
    REQUIRE(sharedBase.IsValid());
    REQUIRE(sharedNormal.IsValid());
    REQUIRE(sharedBase.raw != sharedNormal.raw);
    REQUIRE(manager.GetImage(sharedBase).Value().isSrgb);
    REQUIRE_FALSE(manager.GetImage(sharedNormal).Value().isSrgb);
    REQUIRE(manager.UnloadModel(sharedModel.Value()).HasValue());
    REQUIRE_FALSE(manager.IsValid(sharedBase));
    REQUIRE_FALSE(manager.IsValid(sharedNormal));

    root.WriteText(
        "dup.gltf",
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0},)"
        R"({"attributes":{"POSITION":0},"material":1}]}],)"
        R"("materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}},)"
        R"({"pbrMetallicRoughness":{"baseColorTexture":{"index":1}}}],)"
        R"("textures":[{"source":0},{"source":1}],)"
        R"("images":[{"uri":"shared.png"},{"uri":"shared.png"}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})");
    auto dupModel = manager.LoadModel("dup.gltf");
    REQUIRE(dupModel.HasValue());
    auto dupView = manager.GetModel(dupModel.Value());
    REQUIRE(dupView.HasValue());
    REQUIRE(dupView.Value().materialCount == 2U);
    const auto dupTex0 = dupView.Value().materials[0].baseColorTexture;
    const auto dupTex1 = dupView.Value().materials[1].baseColorTexture;
    REQUIRE(dupTex0.IsValid());
    REQUIRE(dupTex1.IsValid());
    REQUIRE(dupTex0.raw == dupTex1.raw);
    REQUIRE(manager.GetImage(dupTex0).Value().isSrgb);

    // ReloadModel with duplicated cache slots swapped to a new image releases both old references cleanly.
    const auto otherPng =
        MjqResourceTest::MakeRgbPng(2U, 2U, {0U, 255U, 0U, 0U, 0U, 255U, 255U, 0U, 0U, 255U, 255U, 255U});
    root.WriteBytes("other.png", otherPng);
    root.WriteText(
        "dup.gltf",
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0},)"
        R"({"attributes":{"POSITION":0},"material":1}]}],)"
        R"("materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}},)"
        R"({"pbrMetallicRoughness":{"baseColorTexture":{"index":1}}}],)"
        R"("textures":[{"source":0},{"source":1}],)"
        R"("images":[{"uri":"other.png"},{"uri":"other.png"}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})");
    REQUIRE(manager.ReloadModel(dupModel.Value()).HasValue());
    auto dupView2 = manager.GetModel(dupModel.Value());
    REQUIRE(dupView2.HasValue());
    REQUIRE(dupView2.Value().contentVersion == 2U);
    REQUIRE_FALSE(manager.IsValid(dupTex0));
    const auto otherTex0 = dupView2.Value().materials[0].baseColorTexture;
    const auto otherTex1 = dupView2.Value().materials[1].baseColorTexture;
    REQUIRE(otherTex0.IsValid());
    REQUIRE(otherTex0.raw == otherTex1.raw);
    REQUIRE(manager.UnloadModel(dupModel.Value()).HasValue());
    REQUIRE_FALSE(manager.IsValid(dupModel.Value()));
    REQUIRE_FALSE(manager.IsValid(otherTex0));

    const auto png = MjqResourceTest::MakeRgbPng(2U, 2U, {255U, 0U, 0U, 0U, 255U, 0U, 0U, 0U, 255U, 255U, 255U, 0U});
    std::vector<std::uint8_t> glbBin = bin;
    const std::uint32_t pngOffset = static_cast<std::uint32_t>(glbBin.size());
    glbBin.insert(glbBin.end(), png.begin(), png.end());
    const std::string glbImageJson =
        std::string(R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)") +
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0}]}],)" +
        R"("materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}],)" +
        R"("textures":[{"source":0}],)" + R"("images":[{"bufferView":1,"mimeType":"image/png"}],)" +
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)" +
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":)" +
        std::to_string(pngOffset) + R"(,"byteLength":)" + std::to_string(png.size()) + R"(}],)" +
        R"("buffers":[{"byteLength":)" + std::to_string(glbBin.size()) + "}]}";
    root.WriteBytes("embedded.glb", MjqResourceTest::MakeGlb(glbImageJson, glbBin));
    auto embedded = manager.LoadModel("embedded.glb");
    REQUIRE(embedded.HasValue());
    auto embeddedView = manager.GetModel(embedded.Value());
    REQUIRE(embeddedView.HasValue());
    REQUIRE(embeddedView.Value().materials[0].baseColorTexture.IsValid());
    REQUIRE(manager.GetImage(embeddedView.Value().materials[0].baseColorTexture).Value().width == 2U);

    root.WriteBytes("pct%25.png", png);
    root.WriteText(
        "pct.gltf",
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0}]}],)"
        R"("materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}],)"
        R"("textures":[{"source":0}],)"
        R"("images":[{"uri":"pct%2525.png"}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})");
    REQUIRE(manager.LoadModel("pct.gltf").HasValue());

    std::vector<std::uint8_t> sparseBin = bin;
    sparseBin.resize(36U + 4U + 6U, 0U);
    sparseBin[36] = 0U;
    sparseBin[37] = 1U;
    sparseBin[38] = 2U;
    const std::uint16_t indices[] = {0U, 1U, 2U};
    std::memcpy(sparseBin.data() + 40U, indices, sizeof(indices));
    root.WriteBytes("sparse.bin", sparseBin);
    const std::string sparse =
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],)"
        R"("accessors":[)"
        R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]},)"
        R"({"componentType":5123,"count":3,"type":"SCALAR","sparse":{"count":3,)"
        R"("indices":{"bufferView":1,"componentType":5121},"values":{"bufferView":2}}}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},)"
        R"({"buffer":0,"byteOffset":36,"byteLength":3},{"buffer":0,"byteOffset":40,"byteLength":6}],)"
        R"("buffers":[{"byteLength":46,"uri":"sparse.bin"}]})";
    root.WriteText("sparse.gltf", sparse);
    auto sparseModel = manager.LoadModel("sparse.gltf");
    REQUIRE(sparseModel.HasValue());
    REQUIRE(manager.GetModel(sparseModel.Value()).Value().indexCount == 3U);
}

TEST_CASE("TC-10 glTF rejection matrix and corrupt files", "[resource][model]")
{
    MjqResourceTest::TempAssetRoot root;
    const auto bin = MjqResourceTest::MakeTriangleBin();
    root.WriteBytes("tri.bin", bin);
    root.WriteText("tri.gltf", MjqResourceTest::MakeTriangleGltf("tri.bin"));
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root);

    std::string required = MjqResourceTest::MakeTriangleGltf("tri.bin");
    required.insert(1, R"("extensionsRequired":["KHR_draco_mesh_compression"],)");
    root.WriteText("required.gltf", required);
    MjqResourceTest::RequireError(manager.LoadModel("required.gltf").GetError(),
                                  MJQ::Resource::ResourceError::UnsupportedFormat);

    const std::string lines =
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0},"mode":1}]}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})";
    root.WriteText("lines.gltf", lines);
    MjqResourceTest::RequireError(manager.LoadModel("lines.gltf").GetError(),
                                  MJQ::Resource::ResourceError::UnsupportedFormat);

    root.WriteBytes("trunc.glb", std::vector<std::uint8_t>{'g', 'l', 'T', 'F', 2, 0, 0, 0});
    REQUIRE(manager.LoadModel("trunc.glb").HasError());

    root.WriteBytes("bad.png", std::vector<std::uint8_t>{1U, 2U, 3U, 4U});
    REQUIRE(manager.LoadImage("bad.png").HasError());

    MJQ::Resource::ResourceConfig tiny{};
    tiny.maxFileSizeBytes = 8U;
    MJQ::Resource::ResourceManager limited = MjqResourceTest::MakeManager(root, tiny);
    auto tooLarge = limited.LoadModel("tri.gltf");
    REQUIRE(tooLarge.HasError());
    MjqResourceTest::RequireError(tooLarge.GetError(), MJQ::Resource::ResourceError::AssetTooLarge);
}

TEST_CASE("TC-11 ReloadModel swap commit keeps old data on failure", "[resource][model]")
{
    MjqResourceTest::TempAssetRoot root;
    const auto bin = MjqResourceTest::MakeTriangleBin();
    root.WriteBytes("tri.bin", bin);
    root.WriteBytes("a.png",
                    MjqResourceTest::MakeRgbPng(2U, 2U, {255U, 0U, 0U, 0U, 255U, 0U, 0U, 0U, 255U, 255U, 255U, 0U}));
    root.WriteBytes("b.png",
                    MjqResourceTest::MakeRgbPng(2U, 2U, {0U, 255U, 0U, 0U, 255U, 0U, 0U, 0U, 255U, 255U, 255U, 0U}));

    auto writeModel = [&](std::string_view texture)
    {
        std::string gltf = R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
                           R"("meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0}]}],)"
                           R"("materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}],)"
                           R"("textures":[{"source":0}],)"
                           R"("images":[{"uri":")";
        gltf += texture;
        gltf += R"("}],)";
        gltf += R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3",)"
                R"("max":[1,1,1],"min":[0,0,0]}],)"
                R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
                R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})";
        root.WriteText("swap.gltf", gltf);
    };

    writeModel("a.png");
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root);
    auto model = manager.LoadModel("swap.gltf");
    REQUIRE(model.HasValue());
    const auto firstTex = manager.GetModel(model.Value()).Value().materials[0].baseColorTexture;
    REQUIRE(firstTex.IsValid());
    const std::uint32_t version = manager.GetModel(model.Value()).Value().contentVersion;

    writeModel("a.png");
    REQUIRE(manager.ReloadModel(model.Value()).HasValue());
    auto sameTexReload = manager.GetModel(model.Value());
    REQUIRE(sameTexReload.HasValue());
    REQUIRE(sameTexReload.Value().contentVersion == version + 1U);
    REQUIRE(sameTexReload.Value().materials[0].baseColorTexture.raw == firstTex.raw);
    REQUIRE(manager.IsValid(firstTex));

    writeModel("b.png");
    REQUIRE(manager.ReloadModel(model.Value()).HasValue());
    auto reloaded = manager.GetModel(model.Value());
    REQUIRE(reloaded.HasValue());
    REQUIRE(reloaded.Value().contentVersion == version + 2U);
    REQUIRE(reloaded.Value().materials[0].baseColorTexture.raw != firstTex.raw);
    REQUIRE(manager.IsValid(model.Value()));
    REQUIRE_FALSE(manager.IsValid(firstTex));

    root.WriteText("swap.gltf", "{ this is not gltf");
    REQUIRE(manager.ReloadModel(model.Value()).HasError());
    auto kept = manager.GetModel(model.Value());
    REQUIRE(kept.HasValue());
    REQUIRE(kept.Value().contentVersion == version + 2U);
    REQUIRE(kept.Value().materials[0].baseColorTexture.IsValid());
}

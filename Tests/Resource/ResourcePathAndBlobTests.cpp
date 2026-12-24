#include <MJQ/Resource/Resource.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "ResourceTestSupport.h"

TEST_CASE("TC-02 path normalization and rejection list", "[resource][path]")
{
    MjqResourceTest::TempAssetRoot root;
    root.WriteText("ok.bin", "ok");
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root);

    MjqResourceTest::RequireError(manager.LoadBlob("C:/Windows/notepad.exe").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);
    MjqResourceTest::RequireError(manager.LoadBlob("C:foo").GetError(), MJQ::Resource::ResourceError::PathEscapeDenied);
    MjqResourceTest::RequireError(manager.LoadBlob("//server/share/a.bin").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);
    MjqResourceTest::RequireError(manager.LoadBlob("../escape.bin").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);
    MjqResourceTest::RequireError(manager.LoadBlob("NUL").GetError(), MJQ::Resource::ResourceError::PathEscapeDenied);
    MjqResourceTest::RequireError(manager.LoadBlob("CON.txt").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);
    MjqResourceTest::RequireError(manager.LoadBlob("trail.").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);
    MjqResourceTest::RequireError(manager.LoadBlob("trail ").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);
    MjqResourceTest::RequireError(manager.LoadBlob("http://example.com/a.bin").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);
    MjqResourceTest::RequireError(manager.LoadBlob("file://tmp/a.bin").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);

    root.WriteText("spaced name.bin", "x");
    auto decoded = manager.LoadBlob("spaced%20name.bin");
    REQUIRE(decoded.HasValue());

    const auto bin = MjqResourceTest::MakeTriangleBin();
    root.WriteBytes("tri.bin", bin);
    root.WriteText("abs.gltf", MjqResourceTest::MakeTriangleGltf("C:/Windows/tri.bin"));
    MjqResourceTest::RequireError(manager.LoadModel("abs.gltf").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);
    root.WriteText("nul.gltf", MjqResourceTest::MakeTriangleGltf("NUL"));
    MjqResourceTest::RequireError(manager.LoadModel("nul.gltf").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);
    root.WriteText("drive.gltf", MjqResourceTest::MakeTriangleGltf("C:foo"));
    MjqResourceTest::RequireError(manager.LoadModel("drive.gltf").GetError(),
                                  MJQ::Resource::ResourceError::PathEscapeDenied);
}

TEST_CASE("TC-03 blob and shader loading", "[resource][blob]")
{
    MjqResourceTest::TempAssetRoot root;
    root.WriteText("raw.bin", "payload");
    root.WriteText("shader.glsl", "void main(){}");
    root.WriteText("vs.vert", "v");
    root.WriteText("fs.frag", "f");
    root.WriteText("cs.comp", "c");
    root.WriteBytes("mod.spv", std::vector<std::uint8_t>{0x03U, 0x02U, 0x23U, 0x07U});
    root.WriteBytes("mod.dxil", std::vector<std::uint8_t>{'D', 'X', 'I', 'L'});
    root.WriteText("bad.xyz", "nope");
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root);

    auto blob = manager.LoadBlob("raw.bin");
    REQUIRE(blob.HasValue());
    auto blobView = manager.GetBlob(blob.Value());
    REQUIRE(blobView.HasValue());
    REQUIRE(blobView.Value().sizeBytes == 7U);

    auto glsl = manager.LoadShader("shader.glsl");
    REQUIRE(glsl.HasValue());
    REQUIRE(manager.GetShader(glsl.Value()).Value().stage == MJQ::Resource::ShaderStageHint::Unknown);

    auto vert = manager.LoadShader("vs.vert");
    REQUIRE(vert.HasValue());
    REQUIRE(manager.GetShader(vert.Value()).Value().stage == MJQ::Resource::ShaderStageHint::Vertex);

    auto frag = manager.LoadShader("fs.frag");
    REQUIRE(frag.HasValue());
    REQUIRE(manager.GetShader(frag.Value()).Value().stage == MJQ::Resource::ShaderStageHint::Fragment);

    auto comp = manager.LoadShader("cs.comp");
    REQUIRE(comp.HasValue());
    REQUIRE(manager.GetShader(comp.Value()).Value().format == MJQ::Resource::ShaderSourceFormat::GlslSource);

    auto spv = manager.LoadShader("mod.spv");
    REQUIRE(spv.HasValue());
    REQUIRE(manager.GetShader(spv.Value()).Value().format == MJQ::Resource::ShaderSourceFormat::Spirv);

    auto dxil = manager.LoadShader("mod.dxil");
    REQUIRE(dxil.HasValue());
    REQUIRE(manager.GetShader(dxil.Value()).Value().format == MJQ::Resource::ShaderSourceFormat::Dxil);

    root.WriteText("hint.glsl", "void main(){}");
    auto hinted = manager.LoadShader("hint.glsl", MJQ::Resource::ShaderStageHint::Compute);
    REQUIRE(hinted.HasValue());
    REQUIRE(manager.GetShader(hinted.Value()).Value().stage == MJQ::Resource::ShaderStageHint::Compute);

    MjqResourceTest::RequireError(manager.LoadShader("bad.xyz").GetError(),
                                  MJQ::Resource::ResourceError::UnsupportedFormat);

    MJQ::Resource::ResourceConfig tiny{};
    tiny.maxFileSizeBytes = 4U;
    MJQ::Resource::ResourceManager limited = MjqResourceTest::MakeManager(root, tiny);
    MjqResourceTest::RequireError(limited.LoadBlob("raw.bin").GetError(), MJQ::Resource::ResourceError::AssetTooLarge);
}

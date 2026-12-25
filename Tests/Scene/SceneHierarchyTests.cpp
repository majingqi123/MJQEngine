#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/Math.h>
#include <MJQ/Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>

#include "SceneTestSupport.h"

namespace
{
class CapturingSink final : public MJQ::Core::LogSink
{
public:
    void Write(const MJQ::Core::LogRecord& record) noexcept override
    {
        ++m_count;
        m_lastLevel = record.level;
    }

    void Flush() noexcept override {}

    [[nodiscard]] std::uint32_t Count() const noexcept
    {
        return m_count;
    }

private:
    std::uint32_t m_count = 0U;
    MJQ::Core::LogLevel m_lastLevel = MJQ::Core::LogLevel::Info;
};
} // namespace

TEST_CASE("HierarchyAndDirtyBuckets rejects cycles and depth overflow", "[scene][hierarchy]")
{
    MJQ::Scene::SceneConfig config{};
    config.maxEntityCount = 16U;
    config.maxHierarchyDepth = 2U;
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld(config);

    const auto root = world.CreateEntity("root");
    const auto child = world.CreateEntity("child", root.Value());
    const auto grand = world.CreateEntity("grand", child.Value());
    REQUIRE(root.HasValue());
    REQUIRE(child.HasValue());
    REQUIRE(grand.HasValue());
    MjqSceneTest::RequireError(world.CreateEntity("tooDeep", grand.Value()).GetError(),
                               MJQ::Scene::SceneError::HierarchyTooDeep);
    MjqSceneTest::RequireError(world.SetParent(root.Value(), grand.Value()).GetError(),
                               MJQ::Scene::SceneError::HierarchyCycle);
    MjqSceneTest::RequireError(world.SetParent(child.Value(), child.Value()).GetError(),
                               MJQ::Scene::SceneError::HierarchyCycle);

    const auto mover = world.CreateEntity("mover");
    const auto moverChild = world.CreateEntity("moverChild", mover.Value());
    REQUIRE(mover.HasValue());
    REQUIRE(moverChild.HasValue());
    MjqSceneTest::RequireError(world.SetParent(mover.Value(), grand.Value()).GetError(),
                               MJQ::Scene::SceneError::HierarchyTooDeep);
    REQUIRE(world.GetParent(mover.Value()) == MJQ::Scene::Entity::Invalid());
    REQUIRE(world.GetParent(moverChild.Value()) == mover.Value());
}

TEST_CASE("HierarchyAndDirtyBuckets SetActive propagates to existing descendants", "[scene][hierarchy]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.maxEntityCount = 8U});
    const auto parent = world.CreateEntity("parent");
    REQUIRE(parent.HasValue());
    const auto child = world.CreateEntity("child", parent.Value());
    REQUIRE(child.HasValue());
    const auto grand = world.CreateEntity("grand", child.Value());
    REQUIRE(grand.HasValue());
    REQUIRE(world.IsActiveInHierarchy(child.Value()));
    REQUIRE(world.IsActiveInHierarchy(grand.Value()));

    REQUIRE(world.SetActive(parent.Value(), false).HasValue());
    REQUIRE(world.IsActiveSelf(parent.Value()) == false);
    REQUIRE(world.IsActiveInHierarchy(parent.Value()) == false);
    REQUIRE(world.IsActiveSelf(child.Value()));
    REQUIRE(world.IsActiveInHierarchy(child.Value()) == false);
    REQUIRE(world.IsActiveSelf(grand.Value()));
    REQUIRE(world.IsActiveInHierarchy(grand.Value()) == false);

    REQUIRE(world.SetActive(parent.Value(), true).HasValue());
    REQUIRE(world.IsActiveInHierarchy(child.Value()));
    REQUIRE(world.IsActiveInHierarchy(grand.Value()));
}

TEST_CASE("HierarchyAndDirtyBuckets parented create uses parent world and active state", "[scene][hierarchy]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.maxEntityCount = 8U});
    const auto parent = world.CreateEntity("parent");
    REQUIRE(parent.HasValue());
    REQUIRE(world.SetLocalPosition(parent.Value(), MJQ::Core::Math::Vec3{2.0F, 0.0F, 0.0F}).HasValue());
    world.UpdateTransforms();

    const auto child = world.CreateEntity("child", parent.Value());
    REQUIRE(child.HasValue());
    REQUIRE(world.IsTransformDirty(child.Value()));
    const auto worldTransform = world.GetWorldTransform(child.Value());
    REQUIRE(worldTransform.HasValue());
    REQUIRE(std::fabs(worldTransform.Value().worldPosition.x - 2.0F) < 1.0e-5F);

    REQUIRE(world.SetActive(parent.Value(), false).HasValue());
    const auto inactiveChild = world.CreateEntity("inactiveChild", parent.Value());
    REQUIRE(inactiveChild.HasValue());
    REQUIRE_FALSE(world.IsActiveInHierarchy(inactiveChild.Value()));
    REQUIRE(world.IsActiveSelf(inactiveChild.Value()));
}

TEST_CASE("HierarchyAndDirtyBuckets keepWorldTransform singular and shear", "[scene][hierarchy]")
{
    MJQ::Core::Logger logger;
    CapturingSink sink;
    REQUIRE(logger.AddSink(&sink));

    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.logger = &logger, .maxEntityCount = 8U});
    const auto parent = world.CreateEntity("parent");
    const auto child = world.CreateEntity("child");
    REQUIRE(parent.HasValue());
    REQUIRE(child.HasValue());
    REQUIRE(world.SetLocalPosition(child.Value(), MJQ::Core::Math::Vec3{3.0F, 0.0F, 0.0F}).HasValue());
    world.UpdateTransforms();

    REQUIRE(world.SetLocalScale(parent.Value(), MJQ::Core::Math::Vec3{0.0F, 1.0F, 1.0F}).HasValue());
    world.UpdateTransforms();
    const auto before = world.GetCachedWorldTransform(child.Value());
    REQUIRE(before.HasValue());
    MjqSceneTest::RequireError(world.SetParent(child.Value(), parent.Value(), true).GetError(),
                               MJQ::Scene::SceneError::SingularTransform);
    REQUIRE(world.GetParent(child.Value()) == MJQ::Scene::Entity::Invalid());
    const auto after = world.GetCachedWorldTransform(child.Value());
    REQUIRE(after.HasValue());
    REQUIRE(after.Value().worldPosition.x == before.Value().worldPosition.x);

    REQUIRE(world.SetLocalScale(parent.Value(), MJQ::Core::Math::Vec3{1.0F, 1.0F, 1.0F}).HasValue());
    REQUIRE(world
                .SetLocalRotation(parent.Value(), MJQ::Core::Math::Quat::FromAxisAngle(MJQ::Core::Math::Vec3::UnitY(),
                                                                                       MJQ::Core::Math::Radians(90.0F)))
                .HasValue());
    world.UpdateTransforms();
    REQUIRE(world.SetParent(child.Value(), parent.Value(), true).HasValue());
    world.UpdateTransforms();
    const auto kept = world.GetWorldTransform(child.Value());
    REQUIRE(kept.HasValue());
    REQUIRE(std::fabs(kept.Value().worldPosition.x - 3.0F) < 1.0e-4F);

    REQUIRE(world.SetParent(child.Value(), MJQ::Scene::Entity::Invalid(), true).HasValue());
    REQUIRE(world.SetLocalScale(parent.Value(), MJQ::Core::Math::Vec3{2.0F, 1.0F, 1.0F}).HasValue());
    REQUIRE(world.SetLocalRotation(parent.Value(), MJQ::Core::Math::Quat::Identity()).HasValue());
    REQUIRE(world
                .SetLocalRotation(child.Value(), MJQ::Core::Math::Quat::FromAxisAngle(MJQ::Core::Math::Vec3::UnitZ(),
                                                                                      MJQ::Core::Math::Radians(45.0F)))
                .HasValue());
    world.UpdateTransforms();
    const std::uint32_t warningsBefore = sink.Count();
    REQUIRE(world.SetParent(child.Value(), parent.Value(), true).HasValue());
    REQUIRE(sink.Count() > warningsBefore);
}

TEST_CASE("HierarchyAndDirtyBuckets reparent dirty subtree and destroy dirty node", "[scene][hierarchy]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.maxEntityCount = 16U});
    const auto a = world.CreateEntity("a");
    const auto b = world.CreateEntity("b");
    const auto c = world.CreateEntity("c", a.Value());
    REQUIRE(a.HasValue());
    REQUIRE(b.HasValue());
    REQUIRE(c.HasValue());
    REQUIRE(world.SetLocalPosition(c.Value(), MJQ::Core::Math::Vec3{1.0F, 0.0F, 0.0F}).HasValue());
    REQUIRE(world.SetLocalPosition(c.Value(), MJQ::Core::Math::Vec3{2.0F, 0.0F, 0.0F}).HasValue());
    REQUIRE(world.GetStats().dirtyTransformCount >= 1U);

    REQUIRE(world.SetParent(c.Value(), b.Value()).HasValue());
    world.UpdateTransforms();
    REQUIRE(world.GetStats().dirtyTransformCount == 0U);
    const auto moved = world.GetCachedWorldTransform(c.Value());
    REQUIRE(moved.HasValue());
    REQUIRE(std::fabs(moved.Value().worldPosition.x - 2.0F) < 1.0e-5F);

    REQUIRE(world.SetLocalPosition(c.Value(), MJQ::Core::Math::Vec3{4.0F, 0.0F, 0.0F}).HasValue());
    REQUIRE(world.DestroyEntity(c.Value()).HasValue());
    world.UpdateTransforms();
    REQUIRE(world.GetStats().dirtyTransformCount == 0U);
}

TEST_CASE("TransformSyncConsistency lazy sync matches batch update caches", "[scene][transform]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.maxEntityCount = 8U, .maxModelCount = 4U});
    const auto parent = world.CreateEntity("parent");
    const auto child = world.CreateEntity("child", parent.Value());
    REQUIRE(parent.HasValue());
    REQUIRE(child.HasValue());
    REQUIRE(world.SetLocalPosition(parent.Value(), MJQ::Core::Math::Vec3{1.0F, 2.0F, 3.0F}).HasValue());
    REQUIRE(world.AddModel(child.Value(), MJQ::Scene::ModelComponent{}).HasValue());

    const auto lazy = world.GetWorldTransform(child.Value());
    REQUIRE(lazy.HasValue());
    REQUIRE(world.IsTransformDirty(parent.Value()) == false);
    REQUIRE(world.IsTransformDirty(child.Value()) == false);

    world.UpdateTransforms();
    const auto models = world.GetModels();
    REQUIRE(models.count == 1U);
    REQUIRE(std::fabs(models.data[0].worldPosition.x - lazy.Value().worldPosition.x) < 1.0e-5F);
    REQUIRE(std::fabs(models.data[0].worldPosition.y - lazy.Value().worldPosition.y) < 1.0e-5F);
    REQUIRE(std::fabs(models.data[0].worldPosition.z - lazy.Value().worldPosition.z) < 1.0e-5F);

    const auto cached = world.GetCachedWorldTransform(child.Value());
    REQUIRE(cached.HasValue());
    REQUIRE(cached.Value().worldPosition.x == lazy.Value().worldPosition.x);

    REQUIRE(world.SetLocalPosition(parent.Value(), MJQ::Core::Math::Vec3{5.0F, 0.0F, 0.0F}).HasValue());
    REQUIRE(world.IsTransformDirty(parent.Value()));
    REQUIRE(world.IsTransformDirty(child.Value()));
    const auto parentLazy = world.GetWorldTransform(parent.Value());
    REQUIRE(parentLazy.HasValue());
    REQUIRE(world.IsTransformDirty(parent.Value()) == false);
    REQUIRE(world.IsTransformDirty(child.Value()));
    const auto childStale = world.GetCachedWorldTransform(child.Value());
    REQUIRE(childStale.HasValue());
    REQUIRE(std::fabs(childStale.Value().worldPosition.x - 1.0F) < 1.0e-5F);
    REQUIRE(world.IsTransformDirty(child.Value()));
    const auto stale = world.GetCachedWorldTransform(child.Value());
    REQUIRE(stale.HasValue());
    REQUIRE(std::fabs(stale.Value().worldPosition.x - 1.0F) < 1.0e-5F);
    REQUIRE(world.RemoveModel(child.Value()).HasValue());
    REQUIRE(world.AddModel(child.Value(), MJQ::Scene::ModelComponent{}).HasValue());
    world.UpdateTransforms();
    REQUIRE(world.GetStats().lastUpdatedTransformCount >= 1U);
    const auto refreshed = world.GetModels();
    REQUIRE(std::fabs(refreshed.data[0].worldPosition.x - 5.0F) < 1.0e-5F);
}

TEST_CASE("TransformSyncConsistency lastUpdatedTransformCount skips clean subtrees", "[scene][transform]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.maxEntityCount = 8U});
    const auto a = world.CreateEntity("a");
    const auto b = world.CreateEntity("b");
    REQUIRE(a.HasValue());
    REQUIRE(b.HasValue());
    REQUIRE(world.SetLocalPosition(a.Value(), MJQ::Core::Math::Vec3{1.0F, 0.0F, 0.0F}).HasValue());
    world.UpdateTransforms();
    REQUIRE(world.GetStats().lastUpdatedTransformCount == 1U);
    world.UpdateTransforms();
    REQUIRE(world.GetStats().lastUpdatedTransformCount == 0U);
}

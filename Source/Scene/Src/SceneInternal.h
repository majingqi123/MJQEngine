#pragma once

#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Memory.h>
#include <MJQ/Scene/SceneComponents.h>
#include <MJQ/Scene/SceneTypes.h>
#include <MJQ/Scene/SceneViews.h>
#include <MJQ/Scene/SceneWorld.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace MJQ::Scene
{
inline constexpr std::uint32_t kInvalidIndex = 0xFFFFFFFFU;
inline constexpr std::uint32_t kMaxAllocations = 32U;
inline constexpr std::uint32_t kMaxHierarchyDepthLimit = 256U;
inline constexpr float kShearDotTolerance = 1.0e-3F;

struct AllocationRecord
{
    void* ptr = nullptr;
    std::size_t size = 0U;
    std::size_t alignment = 0U;
};

struct EntitySlot
{
    std::uint32_t generation = 1U;
    bool alive = false;
    bool retired = false;
    bool activeSelf = true;
    bool activeInHierarchy = true;
    std::uint32_t parent = kInvalidIndex;
    std::uint32_t firstChild = kInvalidIndex;
    std::uint32_t prevSibling = kInvalidIndex;
    std::uint32_t nextSibling = kInvalidIndex;
    std::uint32_t depth = 0U;
    bool dirty = false;
    bool inDirtyBucket = false;
    std::uint32_t dirtyBucketDepth = 0U;
    std::uint32_t dirtyPrevEntityIndex = kInvalidIndex;
    std::uint32_t dirtyNextEntityIndex = kInvalidIndex;
    char name[kMaxEntityNameLength + 1U]{};
    std::uint32_t tag = 0U;
    TransformData local{};
    WorldTransformData world{};
};

struct SceneWorld::Impl
{
    SceneConfig config{};
    Core::Allocator* allocator = nullptr;
    Core::Logger* logger = nullptr;
    Debug::DebugContext* debugContext = nullptr;

    EntitySlot* slots = nullptr;
    std::uint32_t* freeList = nullptr;
    std::uint32_t freeCount = 0U;
    std::uint32_t* dirtyBucketHead = nullptr;
    std::uint32_t dirtyBucketCount = 0U;
    std::uint32_t maxObservedDirtyDepth = 0U;
    std::uint32_t* scratchIndices = nullptr;
    std::uint32_t* scratchCollect = nullptr;

    std::uint32_t* cameraSparse = nullptr;
    CameraEntry* cameraDense = nullptr;
    std::uint32_t cameraCount = 0U;

    std::uint32_t* modelSparse = nullptr;
    ModelEntry* modelDense = nullptr;
    std::uint32_t modelCount = 0U;

    std::uint32_t* lightSparse = nullptr;
    LightEntry* lightDense = nullptr;
    std::uint32_t lightCount = 0U;

    Entity mainCamera = Entity::Invalid();
    SceneEnvironment environment{};

    std::uint32_t aliveEntityCount = 0U;
    std::uint32_t retiredSlotCount = 0U;
    std::uint32_t activeEntityCount = 0U;
    std::uint32_t dirtyTransformCount = 0U;
    std::uint32_t lastUpdatedTransformCount = 0U;
    std::uint64_t totalMemoryBytes = 0U;

    AllocationRecord allocations[kMaxAllocations]{};
    std::uint32_t allocationCount = 0U;

    [[nodiscard]] void* AllocateTracked(std::size_t size, std::size_t alignment) noexcept;
    void ReleaseAllocations() noexcept;

    [[nodiscard]] EntitySlot* TryGetSlot(Entity entity) noexcept;
    [[nodiscard]] const EntitySlot* TryGetSlot(Entity entity) const noexcept;
    [[nodiscard]] Entity MakeEntity(std::uint32_t index) const noexcept;

    void SanitizeName(char* dest, std::string_view src) noexcept;
    void ResetSlot(EntitySlot& slot) noexcept;
    void UnlinkFromParent(std::uint32_t index) noexcept;
    void LinkToParent(std::uint32_t index, std::uint32_t parentIndex) noexcept;

    void InsertDirtyBucket(std::uint32_t index) noexcept;
    void RemoveDirtyBucket(std::uint32_t index) noexcept;
    void MarkSubtreeDirty(std::uint32_t index) noexcept;
    void RecomputeWorldAndSyncEntries(std::uint32_t index) noexcept;
    void SyncEntryCaches(std::uint32_t index) noexcept;
    void LazySyncAncestors(std::uint32_t index) noexcept;
    void PropagateActiveInHierarchy(std::uint32_t index) noexcept;
    void UpdateSubtreeDepthAndBuckets(std::uint32_t index, std::uint32_t newDepth) noexcept;
    [[nodiscard]] std::uint32_t ComputeSubtreeHeight(std::uint32_t index) noexcept;
    [[nodiscard]] bool IsDescendantOf(std::uint32_t nodeIndex, std::uint32_t ancestorIndex) const noexcept;
    void DestroySubtree(std::uint32_t index) noexcept;
    void RetireOrFreeSlot(std::uint32_t index) noexcept;
    void RemoveAllComponents(std::uint32_t index) noexcept;

    void RemoveCameraDense(std::uint32_t denseIndex) noexcept;
    void RemoveModelDense(std::uint32_t denseIndex) noexcept;
    void RemoveLightDense(std::uint32_t denseIndex) noexcept;
};

[[nodiscard]] bool CheckedMulSize(std::size_t a, std::size_t b, std::size_t& out) noexcept;
[[nodiscard]] bool CheckedAddSize(std::size_t a, std::size_t b, std::size_t& out) noexcept;
[[nodiscard]] Core::Allocator* ResolveAllocator(Core::Allocator* allocator) noexcept;
[[nodiscard]] bool IsFiniteFloat(float value) noexcept;
[[nodiscard]] bool IsFiniteVec3(const Core::Math::Vec3& value) noexcept;
[[nodiscard]] bool IsFiniteVec4(const Core::Math::Vec4& value) noexcept;
[[nodiscard]] bool IsFiniteQuat(const Core::Math::Quat& value) noexcept;
[[nodiscard]] bool IsFiniteMat4(const Core::Math::Mat4& value) noexcept;
[[nodiscard]] float LinearDeterminant(const Core::Math::Mat4& matrix) noexcept;
[[nodiscard]] Core::Math::Quat QuatFromRotationMatrix(const Core::Math::Mat3& rotation) noexcept;
void DecomposeTrs(const Core::Math::Mat4& matrix, TransformData& outTransform, bool* outHadShear) noexcept;
[[nodiscard]] bool ValidateCamera(const CameraComponent& camera) noexcept;
[[nodiscard]] bool ValidateLight(const LightComponent& light) noexcept;
[[nodiscard]] bool ValidateEnvironment(const SceneEnvironment& environment) noexcept;
[[nodiscard]] bool NormalizeRotation(Core::Math::Quat& rotation) noexcept;
} // namespace MJQ::Scene

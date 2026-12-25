#include <MJQ/Scene/SceneWorld.h>

#include <MJQ/Core/Log.h>
#include <MJQ/Scene/SceneError.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <string_view>

#include "SceneInternal.h"

namespace MJQ::Scene
{
namespace
{
struct DefaultAllocatorHolder
{
    static Core::SystemAllocator s_instance;
};

Core::SystemAllocator DefaultAllocatorHolder::s_instance;

const char kEmptyName[] = "";
} // namespace

bool CheckedMulSize(std::size_t a, std::size_t b, std::size_t& out) noexcept
{
    if (a != 0U && b > (std::numeric_limits<std::size_t>::max() / a))
    {
        return false;
    }
    out = a * b;
    return true;
}

bool CheckedAddSize(std::size_t a, std::size_t b, std::size_t& out) noexcept
{
    if (b > (std::numeric_limits<std::size_t>::max() - a))
    {
        return false;
    }
    out = a + b;
    return true;
}

Core::Allocator* ResolveAllocator(Core::Allocator* allocator) noexcept
{
    return allocator != nullptr ? allocator : &DefaultAllocatorHolder::s_instance;
}

void* SceneWorld::Impl::AllocateTracked(std::size_t size, std::size_t alignment) noexcept
{
    if (allocator == nullptr || size == 0U || allocationCount >= kMaxAllocations)
    {
        return nullptr;
    }
    void* ptr = allocator->Allocate(size, alignment);
    if (ptr == nullptr)
    {
        return nullptr;
    }
    allocations[allocationCount] = AllocationRecord{.ptr = ptr, .size = size, .alignment = alignment};
    ++allocationCount;
    std::memset(ptr, 0, size);
    std::size_t added = 0U;
    if (CheckedAddSize(static_cast<std::size_t>(totalMemoryBytes), size, added))
    {
        totalMemoryBytes = added;
    }
    return ptr;
}

void SceneWorld::Impl::ReleaseAllocations() noexcept
{
    if (allocator == nullptr)
    {
        allocationCount = 0U;
        return;
    }
    while (allocationCount > 0U)
    {
        --allocationCount;
        const AllocationRecord& record = allocations[allocationCount];
        allocator->Deallocate(record.ptr, record.size, record.alignment);
        allocations[allocationCount] = AllocationRecord{};
    }
    slots = nullptr;
    freeList = nullptr;
    dirtyBucketHead = nullptr;
    scratchIndices = nullptr;
    scratchCollect = nullptr;
    cameraSparse = nullptr;
    cameraDense = nullptr;
    modelSparse = nullptr;
    modelDense = nullptr;
    lightSparse = nullptr;
    lightDense = nullptr;
}

EntitySlot* SceneWorld::Impl::TryGetSlot(Entity entity) noexcept
{
    if (!entity.IsValid() || slots == nullptr)
    {
        return nullptr;
    }
    const std::uint32_t index = entity.Index();
    if (index >= config.maxEntityCount)
    {
        return nullptr;
    }
    EntitySlot& slot = slots[index];
    if (!slot.alive || slot.generation != entity.Generation())
    {
        return nullptr;
    }
    return &slot;
}

const EntitySlot* SceneWorld::Impl::TryGetSlot(Entity entity) const noexcept
{
    if (!entity.IsValid() || slots == nullptr)
    {
        return nullptr;
    }
    const std::uint32_t index = entity.Index();
    if (index >= config.maxEntityCount)
    {
        return nullptr;
    }
    const EntitySlot& slot = slots[index];
    if (!slot.alive || slot.generation != entity.Generation())
    {
        return nullptr;
    }
    return &slot;
}

Entity SceneWorld::Impl::MakeEntity(std::uint32_t index) const noexcept
{
    if (slots == nullptr || index >= config.maxEntityCount || !slots[index].alive)
    {
        return Entity::Invalid();
    }
    return Entity::Pack(index, slots[index].generation);
}

void SceneWorld::Impl::SanitizeName(char* dest, std::string_view src) noexcept
{
    std::uint32_t written = 0U;
    for (const char ch : src)
    {
        if (written >= kMaxEntityNameLength)
        {
            break;
        }
        const unsigned char byte = static_cast<unsigned char>(ch);
        dest[written] = (byte >= 0x20U && byte <= 0x7EU) ? ch : '?';
        ++written;
    }
    dest[written] = '\0';
}

void SceneWorld::Impl::ResetSlot(EntitySlot& slot) noexcept
{
    const std::uint32_t generation = slot.generation;
    const bool retired = slot.retired;
    slot = EntitySlot{};
    slot.generation = generation;
    slot.retired = retired;
}

void SceneWorld::Impl::UnlinkFromParent(std::uint32_t index) noexcept
{
    EntitySlot& slot = slots[index];
    if (slot.parent != kInvalidIndex)
    {
        EntitySlot& parent = slots[slot.parent];
        if (parent.firstChild == index)
        {
            parent.firstChild = slot.nextSibling;
        }
    }
    if (slot.prevSibling != kInvalidIndex)
    {
        slots[slot.prevSibling].nextSibling = slot.nextSibling;
    }
    if (slot.nextSibling != kInvalidIndex)
    {
        slots[slot.nextSibling].prevSibling = slot.prevSibling;
    }
    slot.parent = kInvalidIndex;
    slot.prevSibling = kInvalidIndex;
    slot.nextSibling = kInvalidIndex;
}

void SceneWorld::Impl::LinkToParent(std::uint32_t index, std::uint32_t parentIndex) noexcept
{
    EntitySlot& slot = slots[index];
    slot.parent = parentIndex;
    slot.prevSibling = kInvalidIndex;
    slot.nextSibling = kInvalidIndex;
    if (parentIndex == kInvalidIndex)
    {
        return;
    }
    EntitySlot& parent = slots[parentIndex];
    slot.nextSibling = parent.firstChild;
    if (parent.firstChild != kInvalidIndex)
    {
        slots[parent.firstChild].prevSibling = index;
    }
    parent.firstChild = index;
}

Core::Result<SceneWorld> SceneWorld::Create(const SceneConfig& config) noexcept
{
    if (config.maxEntityCount < 1U || config.maxEntityCount > Entity::kMaxIndex || config.maxHierarchyDepth < 1U ||
        config.maxHierarchyDepth > kMaxHierarchyDepthLimit || config.maxCameraCount > config.maxEntityCount ||
        config.maxModelCount > config.maxEntityCount || config.maxLightCount > config.maxEntityCount)
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }

    std::size_t slotBytes = 0U;
    std::size_t indexBytes = 0U;
    std::size_t bucketCount = 0U;
    std::size_t bucketBytes = 0U;
    std::size_t cameraSparseBytes = 0U;
    std::size_t cameraDenseBytes = 0U;
    std::size_t modelSparseBytes = 0U;
    std::size_t modelDenseBytes = 0U;
    std::size_t lightSparseBytes = 0U;
    std::size_t lightDenseBytes = 0U;
    if (!CheckedMulSize(static_cast<std::size_t>(config.maxEntityCount), sizeof(EntitySlot), slotBytes) ||
        !CheckedMulSize(static_cast<std::size_t>(config.maxEntityCount), sizeof(std::uint32_t), indexBytes) ||
        !CheckedAddSize(static_cast<std::size_t>(config.maxHierarchyDepth), 1U, bucketCount) ||
        !CheckedMulSize(bucketCount, sizeof(std::uint32_t), bucketBytes) ||
        !CheckedMulSize(static_cast<std::size_t>(config.maxEntityCount), sizeof(std::uint32_t), cameraSparseBytes) ||
        !CheckedMulSize(static_cast<std::size_t>(config.maxCameraCount), sizeof(CameraEntry), cameraDenseBytes) ||
        !CheckedMulSize(static_cast<std::size_t>(config.maxEntityCount), sizeof(std::uint32_t), modelSparseBytes) ||
        !CheckedMulSize(static_cast<std::size_t>(config.maxModelCount), sizeof(ModelEntry), modelDenseBytes) ||
        !CheckedMulSize(static_cast<std::size_t>(config.maxEntityCount), sizeof(std::uint32_t), lightSparseBytes) ||
        !CheckedMulSize(static_cast<std::size_t>(config.maxLightCount), sizeof(LightEntry), lightDenseBytes))
    {
        return MakeSceneError(SceneError::OutOfMemory);
    }

    Core::Allocator* allocator = ResolveAllocator(config.allocator);
    void* memory = allocator->Allocate(sizeof(Impl), alignof(Impl));
    if (memory == nullptr)
    {
        return MakeSceneError(SceneError::OutOfMemory);
    }

    auto* impl = new (memory) Impl();
    impl->config = config;
    impl->allocator = allocator;
    impl->logger = config.logger;
    impl->debugContext = config.debugContext;
    impl->totalMemoryBytes = sizeof(Impl);
    impl->dirtyBucketCount = static_cast<std::uint32_t>(bucketCount);

    impl->slots = static_cast<EntitySlot*>(impl->AllocateTracked(slotBytes, alignof(EntitySlot)));
    impl->freeList = static_cast<std::uint32_t*>(impl->AllocateTracked(indexBytes, alignof(std::uint32_t)));
    impl->dirtyBucketHead = static_cast<std::uint32_t*>(impl->AllocateTracked(bucketBytes, alignof(std::uint32_t)));
    impl->scratchIndices = static_cast<std::uint32_t*>(impl->AllocateTracked(indexBytes, alignof(std::uint32_t)));
    impl->scratchCollect = static_cast<std::uint32_t*>(impl->AllocateTracked(indexBytes, alignof(std::uint32_t)));
    impl->cameraSparse = static_cast<std::uint32_t*>(impl->AllocateTracked(cameraSparseBytes, alignof(std::uint32_t)));
    impl->modelSparse = static_cast<std::uint32_t*>(impl->AllocateTracked(modelSparseBytes, alignof(std::uint32_t)));
    impl->lightSparse = static_cast<std::uint32_t*>(impl->AllocateTracked(lightSparseBytes, alignof(std::uint32_t)));
    if (config.maxCameraCount > 0U)
    {
        impl->cameraDense = static_cast<CameraEntry*>(impl->AllocateTracked(cameraDenseBytes, alignof(CameraEntry)));
    }
    if (config.maxModelCount > 0U)
    {
        impl->modelDense = static_cast<ModelEntry*>(impl->AllocateTracked(modelDenseBytes, alignof(ModelEntry)));
    }
    if (config.maxLightCount > 0U)
    {
        impl->lightDense = static_cast<LightEntry*>(impl->AllocateTracked(lightDenseBytes, alignof(LightEntry)));
    }

    const bool allocated = impl->slots != nullptr && impl->freeList != nullptr && impl->dirtyBucketHead != nullptr &&
                           impl->scratchIndices != nullptr && impl->scratchCollect != nullptr &&
                           impl->cameraSparse != nullptr && impl->modelSparse != nullptr &&
                           impl->lightSparse != nullptr &&
                           (config.maxCameraCount == 0U || impl->cameraDense != nullptr) &&
                           (config.maxModelCount == 0U || impl->modelDense != nullptr) &&
                           (config.maxLightCount == 0U || impl->lightDense != nullptr);
    if (!allocated)
    {
        impl->ReleaseAllocations();
        impl->~Impl();
        allocator->Deallocate(memory, sizeof(Impl), alignof(Impl));
        return MakeSceneError(SceneError::OutOfMemory);
    }

    for (std::uint32_t i = 0U; i < config.maxEntityCount; ++i)
    {
        impl->slots[i] = EntitySlot{};
        impl->freeList[i] = config.maxEntityCount - 1U - i;
        impl->cameraSparse[i] = kInvalidIndex;
        impl->modelSparse[i] = kInvalidIndex;
        impl->lightSparse[i] = kInvalidIndex;
    }
    impl->freeCount = config.maxEntityCount;
    for (std::uint32_t i = 0U; i < impl->dirtyBucketCount; ++i)
    {
        impl->dirtyBucketHead[i] = kInvalidIndex;
    }

    SceneWorld world;
    world.m_impl = impl;
    return world;
}

SceneWorld::~SceneWorld() noexcept
{
    Shutdown();
}

SceneWorld::SceneWorld(SceneWorld&& other) noexcept : m_impl(other.m_impl)
{
    other.m_impl = nullptr;
}

SceneWorld& SceneWorld::operator=(SceneWorld&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }
    SceneWorld dying(std::move(*this));
    m_impl = other.m_impl;
    other.m_impl = nullptr;
    return *this;
}

void SceneWorld::Shutdown() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    Core::Allocator* allocator = m_impl->allocator;
    m_impl->ReleaseAllocations();
    m_impl->~Impl();
    if (allocator != nullptr)
    {
        allocator->Deallocate(m_impl, sizeof(Impl), alignof(Impl));
    }
    m_impl = nullptr;
}

bool SceneWorld::IsValid() const noexcept
{
    return m_impl != nullptr;
}

void SceneWorld::Clear() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    for (std::uint32_t i = 0U; i < m_impl->config.maxEntityCount; ++i)
    {
        if (m_impl->slots[i].alive && m_impl->slots[i].parent == kInvalidIndex)
        {
            m_impl->DestroySubtree(i);
        }
    }
    m_impl->mainCamera = Entity::Invalid();
    m_impl->environment = SceneEnvironment{};
    m_impl->lastUpdatedTransformCount = 0U;
    m_impl->maxObservedDirtyDepth = 0U;
}

Core::Result<Entity> SceneWorld::CreateEntity(std::string_view name, Entity parent) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    std::uint32_t parentIndex = kInvalidIndex;
    std::uint32_t depth = 0U;
    bool parentActive = true;
    if (parent.IsValid())
    {
        const EntitySlot* parentSlot = m_impl->TryGetSlot(parent);
        if (parentSlot == nullptr)
        {
            return MakeSceneError(SceneError::InvalidEntity);
        }
        parentIndex = parent.Index();
        depth = parentSlot->depth + 1U;
        parentActive = parentSlot->activeInHierarchy;
        if (depth > m_impl->config.maxHierarchyDepth)
        {
            return MakeSceneError(SceneError::HierarchyTooDeep);
        }
    }
    if (m_impl->freeCount == 0U)
    {
        return MakeSceneError(SceneError::CapacityExceeded);
    }

    --m_impl->freeCount;
    const std::uint32_t index = m_impl->freeList[m_impl->freeCount];
    EntitySlot& slot = m_impl->slots[index];
    const std::uint32_t generation = slot.generation == 0U ? 1U : slot.generation;
    slot = EntitySlot{};
    slot.generation = generation;
    slot.alive = true;
    slot.activeSelf = true;
    slot.activeInHierarchy = parent.IsValid() ? parentActive : true;
    slot.depth = depth;
    slot.local = TransformData{};
    slot.world = WorldTransformData{};
    m_impl->SanitizeName(slot.name, name);
    m_impl->LinkToParent(index, parentIndex);
    ++m_impl->aliveEntityCount;
    if (slot.activeInHierarchy)
    {
        ++m_impl->activeEntityCount;
    }
    if (parent.IsValid())
    {
        m_impl->MarkSubtreeDirty(index);
    }
    return m_impl->MakeEntity(index);
}

Core::Result<void> SceneWorld::DestroyEntity(Entity entity) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    m_impl->DestroySubtree(entity.Index());
    return Core::Result<void>::Ok();
}

bool SceneWorld::IsAlive(Entity entity) const noexcept
{
    return m_impl != nullptr && m_impl->TryGetSlot(entity) != nullptr;
}

Core::Result<void> SceneWorld::SetName(Entity entity, std::string_view name) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    EntitySlot* slot = m_impl->TryGetSlot(entity);
    if (slot == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    m_impl->SanitizeName(slot->name, name);
    return Core::Result<void>::Ok();
}

const char* SceneWorld::GetName(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return kEmptyName;
    }
    const EntitySlot* slot = m_impl->TryGetSlot(entity);
    return slot != nullptr ? slot->name : kEmptyName;
}

Core::Result<void> SceneWorld::SetTag(Entity entity, std::uint32_t tag) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    EntitySlot* slot = m_impl->TryGetSlot(entity);
    if (slot == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    slot->tag = tag;
    return Core::Result<void>::Ok();
}

Core::Result<std::uint32_t> SceneWorld::GetTag(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    const EntitySlot* slot = m_impl->TryGetSlot(entity);
    if (slot == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    return slot->tag;
}

Core::Result<void> SceneWorld::SetActive(Entity entity, bool active) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    EntitySlot* slot = m_impl->TryGetSlot(entity);
    if (slot == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    slot->activeSelf = active;
    m_impl->PropagateActiveInHierarchy(entity.Index());
    return Core::Result<void>::Ok();
}

bool SceneWorld::IsActiveSelf(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return false;
    }
    const EntitySlot* slot = m_impl->TryGetSlot(entity);
    return slot != nullptr && slot->activeSelf;
}

bool SceneWorld::IsActiveInHierarchy(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return false;
    }
    const EntitySlot* slot = m_impl->TryGetSlot(entity);
    return slot != nullptr && slot->activeInHierarchy;
}

SceneStats SceneWorld::GetStats() const noexcept
{
    SceneStats stats{};
    if (m_impl == nullptr)
    {
        return stats;
    }
    stats.aliveEntityCount = m_impl->aliveEntityCount;
    stats.retiredSlotCount = m_impl->retiredSlotCount;
    stats.activeEntityCount = m_impl->activeEntityCount;
    stats.cameraCount = m_impl->cameraCount;
    stats.modelCount = m_impl->modelCount;
    stats.lightCount = m_impl->lightCount;
    stats.dirtyTransformCount = m_impl->dirtyTransformCount;
    stats.lastUpdatedTransformCount = m_impl->lastUpdatedTransformCount;
    stats.totalMemoryBytes = m_impl->totalMemoryBytes;
    return stats;
}
} // namespace MJQ::Scene

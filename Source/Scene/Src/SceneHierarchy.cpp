#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/Math.h>
#include <MJQ/Resource/ResourceData.h>
#include <MJQ/Resource/ResourceManager.h>
#include <MJQ/Scene/SceneError.h>
#include <MJQ/Scene/SceneWorld.h>

#include <cstddef>
#include <cstdint>

#include "SceneInternal.h"

namespace MJQ::Scene
{
void SceneWorld::Impl::InsertDirtyBucket(std::uint32_t index) noexcept
{
    EntitySlot& slot = slots[index];
    if (slot.inDirtyBucket)
    {
        return;
    }
    const std::uint32_t depth = slot.depth;
    slot.dirtyPrevEntityIndex = kInvalidIndex;
    slot.dirtyNextEntityIndex = dirtyBucketHead[depth];
    if (dirtyBucketHead[depth] != kInvalidIndex)
    {
        slots[dirtyBucketHead[depth]].dirtyPrevEntityIndex = index;
    }
    dirtyBucketHead[depth] = index;
    slot.inDirtyBucket = true;
    slot.dirtyBucketDepth = depth;
    if (depth > maxObservedDirtyDepth)
    {
        maxObservedDirtyDepth = depth;
    }
}

void SceneWorld::Impl::RemoveDirtyBucket(std::uint32_t index) noexcept
{
    EntitySlot& slot = slots[index];
    if (!slot.inDirtyBucket)
    {
        return;
    }
    if (slot.dirtyPrevEntityIndex != kInvalidIndex)
    {
        slots[slot.dirtyPrevEntityIndex].dirtyNextEntityIndex = slot.dirtyNextEntityIndex;
    }
    else
    {
        dirtyBucketHead[slot.dirtyBucketDepth] = slot.dirtyNextEntityIndex;
    }
    if (slot.dirtyNextEntityIndex != kInvalidIndex)
    {
        slots[slot.dirtyNextEntityIndex].dirtyPrevEntityIndex = slot.dirtyPrevEntityIndex;
    }
    slot.dirtyPrevEntityIndex = kInvalidIndex;
    slot.dirtyNextEntityIndex = kInvalidIndex;
    slot.inDirtyBucket = false;
}

void SceneWorld::Impl::MarkSubtreeDirty(std::uint32_t index) noexcept
{
    std::uint32_t stackCount = 0U;
    scratchIndices[stackCount] = index;
    ++stackCount;
    while (stackCount > 0U)
    {
        --stackCount;
        const std::uint32_t current = scratchIndices[stackCount];
        EntitySlot& slot = slots[current];
        if (!slot.alive)
        {
            continue;
        }
        if (slot.dirty)
        {
            continue;
        }
        slot.dirty = true;
        ++dirtyTransformCount;
        InsertDirtyBucket(current);
        std::uint32_t child = slot.firstChild;
        while (child != kInvalidIndex)
        {
            scratchIndices[stackCount] = child;
            ++stackCount;
            child = slots[child].nextSibling;
        }
    }
}

void SceneWorld::Impl::SyncEntryCaches(std::uint32_t index) noexcept
{
    const EntitySlot& slot = slots[index];
    if (cameraSparse[index] != kInvalidIndex)
    {
        CameraEntry& entry = cameraDense[cameraSparse[index]];
        entry.worldMatrix = slot.world.worldMatrix;
        entry.worldPosition = slot.world.worldPosition;
        entry.activeInHierarchy = slot.activeInHierarchy;
        entry.worldNegativeScale = slot.world.hasNegativeScale;
    }
    if (modelSparse[index] != kInvalidIndex)
    {
        ModelEntry& entry = modelDense[modelSparse[index]];
        entry.worldMatrix = slot.world.worldMatrix;
        entry.worldPosition = slot.world.worldPosition;
        entry.activeInHierarchy = slot.activeInHierarchy;
        entry.worldNegativeScale = slot.world.hasNegativeScale;
    }
    if (lightSparse[index] != kInvalidIndex)
    {
        LightEntry& entry = lightDense[lightSparse[index]];
        entry.worldMatrix = slot.world.worldMatrix;
        entry.worldPosition = slot.world.worldPosition;
        entry.activeInHierarchy = slot.activeInHierarchy;
        entry.worldNegativeScale = slot.world.hasNegativeScale;
    }
}

void SceneWorld::Impl::RecomputeWorldAndSyncEntries(std::uint32_t index) noexcept
{
    EntitySlot& slot = slots[index];
    const Core::Math::Mat4 localMatrix =
        Core::Math::Mat4::ComposeTrs(slot.local.position, slot.local.rotation, slot.local.scale);
    if (slot.parent != kInvalidIndex)
    {
        slot.world.worldMatrix = slots[slot.parent].world.worldMatrix * localMatrix;
    }
    else
    {
        slot.world.worldMatrix = localMatrix;
    }
    slot.world.worldPosition = Core::Math::Vec3{
        slot.world.worldMatrix.columns[3].x, slot.world.worldMatrix.columns[3].y, slot.world.worldMatrix.columns[3].z};
    slot.world.hasNegativeScale = LinearDeterminant(slot.world.worldMatrix) < 0.0F;
    if (slot.dirty)
    {
        slot.dirty = false;
        if (dirtyTransformCount > 0U)
        {
            --dirtyTransformCount;
        }
    }
    SyncEntryCaches(index);
}

void SceneWorld::Impl::LazySyncAncestors(std::uint32_t index) noexcept
{
    std::uint32_t stackCount = 0U;
    std::uint32_t current = index;
    while (current != kInvalidIndex)
    {
        scratchIndices[stackCount] = current;
        ++stackCount;
        current = slots[current].parent;
    }
    while (stackCount > 0U)
    {
        --stackCount;
        const std::uint32_t ancestor = scratchIndices[stackCount];
        if (slots[ancestor].dirty)
        {
            RecomputeWorldAndSyncEntries(ancestor);
        }
    }
}

void SceneWorld::Impl::PropagateActiveInHierarchy(std::uint32_t index) noexcept
{
    std::uint32_t stackCount = 0U;
    scratchIndices[stackCount] = index;
    ++stackCount;
    while (stackCount > 0U)
    {
        --stackCount;
        const std::uint32_t current = scratchIndices[stackCount];
        EntitySlot& slot = slots[current];
        const bool parentActive = slot.parent == kInvalidIndex ? true : slots[slot.parent].activeInHierarchy;
        const bool nextActive = slot.activeSelf && parentActive;
        if (slot.activeInHierarchy != nextActive)
        {
            if (slot.activeInHierarchy)
            {
                if (activeEntityCount > 0U)
                {
                    --activeEntityCount;
                }
            }
            else
            {
                ++activeEntityCount;
            }
            slot.activeInHierarchy = nextActive;
            SyncEntryCaches(current);
        }
        std::uint32_t child = slot.firstChild;
        while (child != kInvalidIndex)
        {
            scratchIndices[stackCount] = child;
            ++stackCount;
            child = slots[child].nextSibling;
        }
    }
}

void SceneWorld::Impl::UpdateSubtreeDepthAndBuckets(std::uint32_t index, std::uint32_t newDepth) noexcept
{
    std::uint32_t stackCount = 0U;
    scratchIndices[stackCount] = index;
    ++stackCount;
    slots[index].depth = newDepth;
    while (stackCount > 0U)
    {
        --stackCount;
        const std::uint32_t current = scratchIndices[stackCount];
        EntitySlot& slot = slots[current];
        if (slot.inDirtyBucket && slot.dirtyBucketDepth != slot.depth)
        {
            RemoveDirtyBucket(current);
            InsertDirtyBucket(current);
        }
        std::uint32_t child = slot.firstChild;
        while (child != kInvalidIndex)
        {
            slots[child].depth = slot.depth + 1U;
            scratchIndices[stackCount] = child;
            ++stackCount;
            child = slots[child].nextSibling;
        }
    }
}

std::uint32_t SceneWorld::Impl::ComputeSubtreeHeight(std::uint32_t index) noexcept
{
    std::uint32_t height = 0U;
    std::uint32_t stackCount = 0U;
    scratchIndices[stackCount] = index;
    ++stackCount;
    const std::uint32_t rootDepth = slots[index].depth;
    while (stackCount > 0U)
    {
        --stackCount;
        const std::uint32_t current = scratchIndices[stackCount];
        const std::uint32_t relative = slots[current].depth - rootDepth;
        if (relative > height)
        {
            height = relative;
        }
        std::uint32_t child = slots[current].firstChild;
        while (child != kInvalidIndex)
        {
            scratchIndices[stackCount] = child;
            ++stackCount;
            child = slots[child].nextSibling;
        }
    }
    return height;
}

bool SceneWorld::Impl::IsDescendantOf(std::uint32_t nodeIndex, std::uint32_t ancestorIndex) const noexcept
{
    std::uint32_t current = slots[nodeIndex].parent;
    while (current != kInvalidIndex)
    {
        if (current == ancestorIndex)
        {
            return true;
        }
        current = slots[current].parent;
    }
    return false;
}

void SceneWorld::Impl::RemoveAllComponents(std::uint32_t index) noexcept
{
    if (cameraSparse[index] != kInvalidIndex)
    {
        RemoveCameraDense(cameraSparse[index]);
    }
    if (modelSparse[index] != kInvalidIndex)
    {
        RemoveModelDense(modelSparse[index]);
    }
    if (lightSparse[index] != kInvalidIndex)
    {
        RemoveLightDense(lightSparse[index]);
    }
}

void SceneWorld::Impl::RetireOrFreeSlot(std::uint32_t index) noexcept
{
    EntitySlot& slot = slots[index];
    if (slot.generation == Entity::kMaxGeneration)
    {
        slot.alive = false;
        slot.retired = true;
        ++retiredSlotCount;
        ResetSlot(slot);
        slot.generation = Entity::kMaxGeneration;
        slot.retired = true;
        return;
    }
    slot.generation = Entity::NextGeneration(slot.generation);
    slot.alive = false;
    ResetSlot(slot);
    freeList[freeCount] = index;
    ++freeCount;
}

void SceneWorld::Impl::DestroySubtree(std::uint32_t index) noexcept
{
    std::uint32_t stackCount = 0U;
    scratchIndices[stackCount] = index;
    ++stackCount;
    std::uint32_t collected = 0U;
    while (stackCount > 0U)
    {
        --stackCount;
        const std::uint32_t current = scratchIndices[stackCount];
        scratchCollect[collected] = current;
        ++collected;
        std::uint32_t child = slots[current].firstChild;
        while (child != kInvalidIndex)
        {
            const std::uint32_t next = slots[child].nextSibling;
            scratchIndices[stackCount] = child;
            ++stackCount;
            child = next;
        }
    }

    UnlinkFromParent(index);
    for (std::uint32_t i = 0U; i < collected; ++i)
    {
        const std::uint32_t current = scratchCollect[i];
        EntitySlot& slot = slots[current];
        if (mainCamera.IsValid() && mainCamera.Index() == current && mainCamera.Generation() == slot.generation)
        {
            mainCamera = Entity::Invalid();
        }
        RemoveDirtyBucket(current);
        if (slot.dirty)
        {
            slot.dirty = false;
            if (dirtyTransformCount > 0U)
            {
                --dirtyTransformCount;
            }
        }
        if (slot.activeInHierarchy && activeEntityCount > 0U)
        {
            --activeEntityCount;
        }
        RemoveAllComponents(current);
        slot.alive = false;
        if (aliveEntityCount > 0U)
        {
            --aliveEntityCount;
        }
        RetireOrFreeSlot(current);
    }
}

Core::Result<void> SceneWorld::SetParent(Entity entity, Entity newParent, bool keepWorldTransform) noexcept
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

    std::uint32_t newParentIndex = kInvalidIndex;
    std::uint32_t newDepth = 0U;
    if (newParent.IsValid())
    {
        if (m_impl->TryGetSlot(newParent) == nullptr)
        {
            return MakeSceneError(SceneError::InvalidEntity);
        }
        if (newParent.Index() == entity.Index() || m_impl->IsDescendantOf(newParent.Index(), entity.Index()))
        {
            return MakeSceneError(SceneError::HierarchyCycle);
        }
        newParentIndex = newParent.Index();
        newDepth = m_impl->slots[newParentIndex].depth + 1U;
    }

    const std::uint32_t subtreeHeight = m_impl->ComputeSubtreeHeight(entity.Index());
    if (newDepth + subtreeHeight > m_impl->config.maxHierarchyDepth)
    {
        return MakeSceneError(SceneError::HierarchyTooDeep);
    }

    TransformData keptLocal = slot->local;
    bool hadShear = false;
    if (keepWorldTransform)
    {
        m_impl->LazySyncAncestors(entity.Index());
        Core::Math::Mat4 parentWorld = Core::Math::Mat4::Identity();
        if (newParentIndex != kInvalidIndex)
        {
            m_impl->LazySyncAncestors(newParentIndex);
            parentWorld = m_impl->slots[newParentIndex].world.worldMatrix;
        }
        Core::Math::Mat4 inverseParent = Core::Math::Mat4::Identity();
        if (!parentWorld.TryInverse(inverseParent))
        {
            return MakeSceneError(SceneError::SingularTransform);
        }
        const Core::Math::Mat4 newLocalMatrix = inverseParent * slot->world.worldMatrix;
        DecomposeTrs(newLocalMatrix, keptLocal, &hadShear);
        if (hadShear)
        {
            MJQ_LOG_WARNING(m_impl->logger, "Scene",
                            "SetParent keepWorldTransform approximated a sheared local transform");
        }
    }

    if (slot->parent == newParentIndex)
    {
        if (keepWorldTransform)
        {
            slot->local = keptLocal;
            m_impl->MarkSubtreeDirty(entity.Index());
        }
        return Core::Result<void>::Ok();
    }

    m_impl->UnlinkFromParent(entity.Index());
    m_impl->LinkToParent(entity.Index(), newParentIndex);
    m_impl->UpdateSubtreeDepthAndBuckets(entity.Index(), newDepth);
    if (keepWorldTransform)
    {
        slot->local = keptLocal;
    }
    m_impl->PropagateActiveInHierarchy(entity.Index());
    m_impl->MarkSubtreeDirty(entity.Index());
    return Core::Result<void>::Ok();
}

Entity SceneWorld::GetParent(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return Entity::Invalid();
    }
    const EntitySlot* slot = m_impl->TryGetSlot(entity);
    if (slot == nullptr || slot->parent == kInvalidIndex)
    {
        return Entity::Invalid();
    }
    return m_impl->MakeEntity(slot->parent);
}

std::uint32_t SceneWorld::GetChildCount(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return 0U;
    }
    const EntitySlot* slot = m_impl->TryGetSlot(entity);
    if (slot == nullptr)
    {
        return 0U;
    }
    std::uint32_t count = 0U;
    std::uint32_t child = slot->firstChild;
    while (child != kInvalidIndex)
    {
        ++count;
        child = m_impl->slots[child].nextSibling;
    }
    return count;
}

Entity SceneWorld::GetFirstChild(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return Entity::Invalid();
    }
    const EntitySlot* slot = m_impl->TryGetSlot(entity);
    if (slot == nullptr || slot->firstChild == kInvalidIndex)
    {
        return Entity::Invalid();
    }
    return m_impl->MakeEntity(slot->firstChild);
}

Entity SceneWorld::GetNextSibling(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return Entity::Invalid();
    }
    const EntitySlot* slot = m_impl->TryGetSlot(entity);
    if (slot == nullptr || slot->nextSibling == kInvalidIndex)
    {
        return Entity::Invalid();
    }
    return m_impl->MakeEntity(slot->nextSibling);
}

Core::Result<void> SceneWorld::SetLocalTransform(Entity entity, const TransformData& transform) noexcept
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
    TransformData sanitized = transform;
    if (!IsFiniteVec3(sanitized.position) || !IsFiniteVec3(sanitized.scale) || !NormalizeRotation(sanitized.rotation))
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }
    slot->local = sanitized;
    m_impl->MarkSubtreeDirty(entity.Index());
    return Core::Result<void>::Ok();
}

Core::Result<void> SceneWorld::SetLocalPosition(Entity entity, const Core::Math::Vec3& position) noexcept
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
    if (!IsFiniteVec3(position))
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }
    slot->local.position = position;
    m_impl->MarkSubtreeDirty(entity.Index());
    return Core::Result<void>::Ok();
}

Core::Result<void> SceneWorld::SetLocalRotation(Entity entity, const Core::Math::Quat& rotation) noexcept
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
    Core::Math::Quat sanitized = rotation;
    if (!NormalizeRotation(sanitized))
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }
    slot->local.rotation = sanitized;
    m_impl->MarkSubtreeDirty(entity.Index());
    return Core::Result<void>::Ok();
}

Core::Result<void> SceneWorld::SetLocalScale(Entity entity, const Core::Math::Vec3& scale) noexcept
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
    if (!IsFiniteVec3(scale))
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }
    slot->local.scale = scale;
    m_impl->MarkSubtreeDirty(entity.Index());
    return Core::Result<void>::Ok();
}

Core::Result<TransformData> SceneWorld::GetLocalTransform(Entity entity) const noexcept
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
    return slot->local;
}

Core::Result<WorldTransformData> SceneWorld::GetWorldTransform(Entity entity) noexcept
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
    m_impl->LazySyncAncestors(entity.Index());
    return slot->world;
}

Core::Result<WorldTransformData> SceneWorld::GetCachedWorldTransform(Entity entity) const noexcept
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
    return slot->world;
}

bool SceneWorld::IsTransformDirty(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return false;
    }
    const EntitySlot* slot = m_impl->TryGetSlot(entity);
    return slot != nullptr && slot->dirty;
}

void SceneWorld::UpdateTransforms() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    m_impl->lastUpdatedTransformCount = 0U;
    for (std::uint32_t depth = 0U; depth <= m_impl->maxObservedDirtyDepth; ++depth)
    {
        std::uint32_t current = m_impl->dirtyBucketHead[depth];
        m_impl->dirtyBucketHead[depth] = kInvalidIndex;
        while (current != kInvalidIndex)
        {
            EntitySlot& slot = m_impl->slots[current];
            const std::uint32_t next = slot.dirtyNextEntityIndex;
            slot.dirtyPrevEntityIndex = kInvalidIndex;
            slot.dirtyNextEntityIndex = kInvalidIndex;
            slot.inDirtyBucket = false;
            if (slot.alive && slot.dirty)
            {
                m_impl->RecomputeWorldAndSyncEntries(current);
                ++m_impl->lastUpdatedTransformCount;
            }
            current = next;
        }
    }
    m_impl->maxObservedDirtyDepth = 0U;
}

Core::Result<Entity> SceneWorld::InstantiateModel(const Resource::ResourceManager& resourceManager,
                                                  Resource::ModelHandle modelHandle, Entity parent,
                                                  Entity* outNodeEntities, std::size_t outNodeCapacity) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }

    const Core::Result<Resource::ModelView> viewResult = resourceManager.GetModel(modelHandle);
    if (viewResult.HasError() || viewResult.Value().nodeCount == 0U || viewResult.Value().nodes == nullptr)
    {
        return MakeSceneError(SceneError::InvalidResource);
    }
    const Resource::ModelView& view = viewResult.Value();

    std::uint32_t parentDepth = 0U;
    if (parent.IsValid())
    {
        const EntitySlot* parentSlot = m_impl->TryGetSlot(parent);
        if (parentSlot == nullptr)
        {
            return MakeSceneError(SceneError::InvalidEntity);
        }
        parentDepth = parentSlot->depth;
    }
    if (outNodeEntities != nullptr && outNodeCapacity < static_cast<std::size_t>(view.nodeCount))
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }

    std::uint32_t rootCount = 0U;
    std::uint32_t modelComponentCount = 0U;
    std::uint32_t maxRelativeDepth = 0U;
    for (std::uint32_t i = 0U; i < view.nodeCount; ++i)
    {
        const Resource::ModelNodeView& node = view.nodes[i];
        if (node.parentIndex < 0)
        {
            ++rootCount;
        }
        if (node.primitiveCount > 0U)
        {
            ++modelComponentCount;
        }
        std::uint32_t relativeDepth = 0U;
        std::int32_t walk = node.parentIndex;
        std::uint32_t guard = 0U;
        while (walk >= 0 && guard <= view.nodeCount)
        {
            ++relativeDepth;
            walk = view.nodes[static_cast<std::uint32_t>(walk)].parentIndex;
            ++guard;
        }
        if (relativeDepth > maxRelativeDepth)
        {
            maxRelativeDepth = relativeDepth;
        }
    }
    if (rootCount == 0U)
    {
        return MakeSceneError(SceneError::InvalidResource);
    }

    const bool needsWrapper = rootCount > 1U;
    const std::uint32_t neededEntities = view.nodeCount + (needsWrapper ? 1U : 0U);
    if (neededEntities > m_impl->freeCount)
    {
        return MakeSceneError(SceneError::CapacityExceeded);
    }
    if (modelComponentCount > (m_impl->config.maxModelCount - m_impl->modelCount))
    {
        return MakeSceneError(SceneError::CapacityExceeded);
    }

    const std::uint32_t attachDepth = parent.IsValid() ? (parentDepth + 1U) : 0U;
    const std::uint32_t deepest = attachDepth + (needsWrapper ? 1U : 0U) + maxRelativeDepth;
    if (deepest > m_impl->config.maxHierarchyDepth)
    {
        return MakeSceneError(SceneError::HierarchyTooDeep);
    }

    Entity wrapper = Entity::Invalid();
    Entity rootResult = Entity::Invalid();
    auto rollback = [&]() noexcept
    {
        if (wrapper.IsValid() && m_impl->TryGetSlot(wrapper) != nullptr)
        {
            m_impl->DestroySubtree(wrapper.Index());
            return;
        }
        if (rootResult.IsValid() && m_impl->TryGetSlot(rootResult) != nullptr)
        {
            m_impl->DestroySubtree(rootResult.Index());
        }
    };

    if (needsWrapper)
    {
        const Core::Result<Entity> wrapperResult = CreateEntity({}, parent);
        if (wrapperResult.HasError())
        {
            return wrapperResult.GetError();
        }
        wrapper = wrapperResult.Value();
        rootResult = wrapper;
    }

    const Entity modelParent = needsWrapper ? wrapper : parent;
    for (std::uint32_t i = 0U; i < view.nodeCount; ++i)
    {
        const Resource::ModelNodeView& node = view.nodes[i];
        Entity nodeParent = modelParent;
        if (node.parentIndex >= 0)
        {
            const std::uint32_t parentNode = static_cast<std::uint32_t>(node.parentIndex);
            nodeParent = m_impl->MakeEntity(m_impl->scratchCollect[parentNode]);
        }
        else if (!needsWrapper)
        {
            nodeParent = parent;
        }

        const char* nodeName = node.name != nullptr ? node.name : "";
        const Core::Result<Entity> created = CreateEntity(nodeName, nodeParent);
        if (created.HasError())
        {
            rollback();
            return created.GetError();
        }
        const Entity entity = created.Value();
        m_impl->scratchCollect[i] = entity.Index();
        if (!needsWrapper && node.parentIndex < 0 && !rootResult.IsValid())
        {
            rootResult = entity;
        }

        TransformData local{};
        bool hadShear = false;
        DecomposeTrs(node.localTransform, local, &hadShear);
        if (hadShear)
        {
            MJQ_LOG_WARNING(m_impl->logger, "Scene", "InstantiateModel approximated a sheared node transform");
        }
        const Core::Result<void> setLocal = SetLocalTransform(entity, local);
        if (setLocal.HasError())
        {
            rollback();
            return setLocal.GetError();
        }
        if (node.primitiveCount > 0U)
        {
            ModelComponent component{};
            component.model = modelHandle;
            component.nodeIndex = i;
            const Core::Result<void> addModel = AddModel(entity, component);
            if (addModel.HasError())
            {
                rollback();
                return addModel.GetError();
            }
        }
    }

    if (outNodeEntities != nullptr)
    {
        for (std::uint32_t i = 0U; i < view.nodeCount; ++i)
        {
            outNodeEntities[i] = m_impl->MakeEntity(m_impl->scratchCollect[i]);
        }
    }

    return rootResult;
}
} // namespace MJQ::Scene

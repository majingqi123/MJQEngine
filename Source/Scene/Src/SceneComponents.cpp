#include <MJQ/Scene/SceneError.h>
#include <MJQ/Scene/SceneWorld.h>

#include <cstdint>

#include "SceneInternal.h"

namespace MJQ::Scene
{
namespace
{
void FillCameraCache(CameraEntry& entry, const EntitySlot& slot) noexcept
{
    entry.worldMatrix = slot.world.worldMatrix;
    entry.worldPosition = slot.world.worldPosition;
    entry.activeInHierarchy = slot.activeInHierarchy;
    entry.worldNegativeScale = slot.world.hasNegativeScale;
}

void FillModelCache(ModelEntry& entry, const EntitySlot& slot) noexcept
{
    entry.worldMatrix = slot.world.worldMatrix;
    entry.worldPosition = slot.world.worldPosition;
    entry.activeInHierarchy = slot.activeInHierarchy;
    entry.worldNegativeScale = slot.world.hasNegativeScale;
}

void FillLightCache(LightEntry& entry, const EntitySlot& slot) noexcept
{
    entry.worldMatrix = slot.world.worldMatrix;
    entry.worldPosition = slot.world.worldPosition;
    entry.activeInHierarchy = slot.activeInHierarchy;
    entry.worldNegativeScale = slot.world.hasNegativeScale;
}
} // namespace

void SceneWorld::Impl::RemoveCameraDense(std::uint32_t denseIndex) noexcept
{
    if (denseIndex >= cameraCount)
    {
        return;
    }
    const std::uint32_t last = cameraCount - 1U;
    const Entity moved = cameraDense[denseIndex].entity;
    if (denseIndex != last)
    {
        cameraDense[denseIndex] = cameraDense[last];
        cameraSparse[cameraDense[denseIndex].entity.Index()] = denseIndex;
    }
    cameraSparse[moved.Index()] = kInvalidIndex;
    cameraDense[last] = CameraEntry{};
    --cameraCount;
    if (mainCamera == moved)
    {
        mainCamera = Entity::Invalid();
    }
}

void SceneWorld::Impl::RemoveModelDense(std::uint32_t denseIndex) noexcept
{
    if (denseIndex >= modelCount)
    {
        return;
    }
    const std::uint32_t last = modelCount - 1U;
    const Entity moved = modelDense[denseIndex].entity;
    if (denseIndex != last)
    {
        modelDense[denseIndex] = modelDense[last];
        modelSparse[modelDense[denseIndex].entity.Index()] = denseIndex;
    }
    modelSparse[moved.Index()] = kInvalidIndex;
    modelDense[last] = ModelEntry{};
    --modelCount;
}

void SceneWorld::Impl::RemoveLightDense(std::uint32_t denseIndex) noexcept
{
    if (denseIndex >= lightCount)
    {
        return;
    }
    const std::uint32_t last = lightCount - 1U;
    const Entity moved = lightDense[denseIndex].entity;
    if (denseIndex != last)
    {
        lightDense[denseIndex] = lightDense[last];
        lightSparse[lightDense[denseIndex].entity.Index()] = denseIndex;
    }
    lightSparse[moved.Index()] = kInvalidIndex;
    lightDense[last] = LightEntry{};
    --lightCount;
}

Core::Result<void> SceneWorld::AddCamera(Entity entity, const CameraComponent& camera) noexcept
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
    if (m_impl->cameraSparse[entity.Index()] != kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentAlreadyExists);
    }
    if (m_impl->cameraCount >= m_impl->config.maxCameraCount)
    {
        return MakeSceneError(SceneError::CapacityExceeded);
    }
    if (!ValidateCamera(camera))
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }
    const std::uint32_t denseIndex = m_impl->cameraCount;
    CameraEntry& entry = m_impl->cameraDense[denseIndex];
    entry = CameraEntry{};
    entry.entity = entity;
    entry.camera = camera;
    FillCameraCache(entry, *slot);
    m_impl->cameraSparse[entity.Index()] = denseIndex;
    ++m_impl->cameraCount;
    return Core::Result<void>::Ok();
}

Core::Result<void> SceneWorld::SetCamera(Entity entity, const CameraComponent& camera) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    const std::uint32_t denseIndex = m_impl->cameraSparse[entity.Index()];
    if (denseIndex == kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentNotFound);
    }
    if (!ValidateCamera(camera))
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }
    m_impl->cameraDense[denseIndex].camera = camera;
    return Core::Result<void>::Ok();
}

Core::Result<void> SceneWorld::RemoveCamera(Entity entity) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    const std::uint32_t denseIndex = m_impl->cameraSparse[entity.Index()];
    if (denseIndex == kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentNotFound);
    }
    m_impl->RemoveCameraDense(denseIndex);
    return Core::Result<void>::Ok();
}

bool SceneWorld::HasCamera(Entity entity) const noexcept
{
    return m_impl != nullptr && m_impl->TryGetSlot(entity) != nullptr &&
           m_impl->cameraSparse[entity.Index()] != kInvalidIndex;
}

Core::Result<CameraComponent> SceneWorld::GetCamera(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    const std::uint32_t denseIndex = m_impl->cameraSparse[entity.Index()];
    if (denseIndex == kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentNotFound);
    }
    return m_impl->cameraDense[denseIndex].camera;
}

Core::Result<void> SceneWorld::SetMainCamera(Entity entity) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (!entity.IsValid())
    {
        m_impl->mainCamera = Entity::Invalid();
        return Core::Result<void>::Ok();
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    if (m_impl->cameraSparse[entity.Index()] == kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentNotFound);
    }
    m_impl->mainCamera = entity;
    return Core::Result<void>::Ok();
}

Entity SceneWorld::GetMainCamera() const noexcept
{
    if (m_impl == nullptr)
    {
        return Entity::Invalid();
    }
    if (m_impl->mainCamera.IsValid())
    {
        const EntitySlot* slot = m_impl->TryGetSlot(m_impl->mainCamera);
        const std::uint32_t denseIndex =
            slot != nullptr ? m_impl->cameraSparse[m_impl->mainCamera.Index()] : kInvalidIndex;
        if (slot != nullptr && denseIndex != kInvalidIndex && slot->activeInHierarchy &&
            m_impl->cameraDense[denseIndex].camera.enabled)
        {
            return m_impl->mainCamera;
        }
    }

    Entity best = Entity::Invalid();
    std::int32_t bestPriority = 0;
    bool found = false;
    for (std::uint32_t i = 0U; i < m_impl->cameraCount; ++i)
    {
        const CameraEntry& entry = m_impl->cameraDense[i];
        if (!entry.activeInHierarchy || !entry.camera.enabled)
        {
            continue;
        }
        if (!found || entry.camera.priority > bestPriority ||
            (entry.camera.priority == bestPriority && entry.entity.Index() < best.Index()))
        {
            best = entry.entity;
            bestPriority = entry.camera.priority;
            found = true;
        }
    }
    return best;
}

Core::Result<void> SceneWorld::AddModel(Entity entity, const ModelComponent& model) noexcept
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
    if (m_impl->modelSparse[entity.Index()] != kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentAlreadyExists);
    }
    if (m_impl->modelCount >= m_impl->config.maxModelCount)
    {
        return MakeSceneError(SceneError::CapacityExceeded);
    }
    const std::uint32_t denseIndex = m_impl->modelCount;
    ModelEntry& entry = m_impl->modelDense[denseIndex];
    entry = ModelEntry{};
    entry.entity = entity;
    entry.model = model;
    FillModelCache(entry, *slot);
    m_impl->modelSparse[entity.Index()] = denseIndex;
    ++m_impl->modelCount;
    return Core::Result<void>::Ok();
}

Core::Result<void> SceneWorld::SetModel(Entity entity, const ModelComponent& model) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    const std::uint32_t denseIndex = m_impl->modelSparse[entity.Index()];
    if (denseIndex == kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentNotFound);
    }
    m_impl->modelDense[denseIndex].model = model;
    return Core::Result<void>::Ok();
}

Core::Result<void> SceneWorld::RemoveModel(Entity entity) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    const std::uint32_t denseIndex = m_impl->modelSparse[entity.Index()];
    if (denseIndex == kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentNotFound);
    }
    m_impl->RemoveModelDense(denseIndex);
    return Core::Result<void>::Ok();
}

bool SceneWorld::HasModel(Entity entity) const noexcept
{
    return m_impl != nullptr && m_impl->TryGetSlot(entity) != nullptr &&
           m_impl->modelSparse[entity.Index()] != kInvalidIndex;
}

Core::Result<ModelComponent> SceneWorld::GetModel(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    const std::uint32_t denseIndex = m_impl->modelSparse[entity.Index()];
    if (denseIndex == kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentNotFound);
    }
    return m_impl->modelDense[denseIndex].model;
}

Core::Result<void> SceneWorld::AddLight(Entity entity, const LightComponent& light) noexcept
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
    if (m_impl->lightSparse[entity.Index()] != kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentAlreadyExists);
    }
    if (m_impl->lightCount >= m_impl->config.maxLightCount)
    {
        return MakeSceneError(SceneError::CapacityExceeded);
    }
    if (!ValidateLight(light))
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }
    const std::uint32_t denseIndex = m_impl->lightCount;
    LightEntry& entry = m_impl->lightDense[denseIndex];
    entry = LightEntry{};
    entry.entity = entity;
    entry.light = light;
    FillLightCache(entry, *slot);
    m_impl->lightSparse[entity.Index()] = denseIndex;
    ++m_impl->lightCount;
    return Core::Result<void>::Ok();
}

Core::Result<void> SceneWorld::SetLight(Entity entity, const LightComponent& light) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    const std::uint32_t denseIndex = m_impl->lightSparse[entity.Index()];
    if (denseIndex == kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentNotFound);
    }
    if (!ValidateLight(light))
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }
    m_impl->lightDense[denseIndex].light = light;
    return Core::Result<void>::Ok();
}

Core::Result<void> SceneWorld::RemoveLight(Entity entity) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    const std::uint32_t denseIndex = m_impl->lightSparse[entity.Index()];
    if (denseIndex == kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentNotFound);
    }
    m_impl->RemoveLightDense(denseIndex);
    return Core::Result<void>::Ok();
}

bool SceneWorld::HasLight(Entity entity) const noexcept
{
    return m_impl != nullptr && m_impl->TryGetSlot(entity) != nullptr &&
           m_impl->lightSparse[entity.Index()] != kInvalidIndex;
}

Core::Result<LightComponent> SceneWorld::GetLight(Entity entity) const noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (m_impl->TryGetSlot(entity) == nullptr)
    {
        return MakeSceneError(SceneError::InvalidEntity);
    }
    const std::uint32_t denseIndex = m_impl->lightSparse[entity.Index()];
    if (denseIndex == kInvalidIndex)
    {
        return MakeSceneError(SceneError::ComponentNotFound);
    }
    return m_impl->lightDense[denseIndex].light;
}

Core::Result<void> SceneWorld::SetEnvironment(const SceneEnvironment& environment) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeSceneError(SceneError::NotInitialized);
    }
    if (!ValidateEnvironment(environment))
    {
        return MakeSceneError(SceneError::InvalidArgument);
    }
    m_impl->environment = environment;
    return Core::Result<void>::Ok();
}

SceneEnvironment SceneWorld::GetEnvironment() const noexcept
{
    if (m_impl == nullptr)
    {
        return SceneEnvironment{};
    }
    return m_impl->environment;
}

CameraEntryView SceneWorld::GetCameras() const noexcept
{
    CameraEntryView view{};
    if (m_impl == nullptr)
    {
        return view;
    }
    view.data = m_impl->cameraDense;
    view.count = m_impl->cameraCount;
    return view;
}

ModelEntryView SceneWorld::GetModels() const noexcept
{
    ModelEntryView view{};
    if (m_impl == nullptr)
    {
        return view;
    }
    view.data = m_impl->modelDense;
    view.count = m_impl->modelCount;
    return view;
}

LightEntryView SceneWorld::GetLights() const noexcept
{
    LightEntryView view{};
    if (m_impl == nullptr)
    {
        return view;
    }
    view.data = m_impl->lightDense;
    view.count = m_impl->lightCount;
    return view;
}
} // namespace MJQ::Scene

#pragma once

#include <MJQ/Core/Result.h>
#include <MJQ/EngineExport.h>
#include <MJQ/Resource/ResourceHandles.h>
#include <MJQ/Scene/SceneComponents.h>
#include <MJQ/Scene/SceneError.h>
#include <MJQ/Scene/SceneTypes.h>
#include <MJQ/Scene/SceneViews.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace MJQ::Resource
{
class ResourceManager;
}

namespace MJQ::Scene
{
/**
 * @brief Explicit Layer 3 scene host for entities, hierarchy, data components, and frame extraction.
 *
 * SceneWorld is not thread-safe in 1.0 and must be used only from the logic/main thread.
 * A default-constructed or moved-from instance is uninitialized (IsValid() == false).
 *
 * @note Thread safety: Not thread-safe; logic/main thread only.
 */
class MJQ_ENGINE_API SceneWorld final
{
public:
    /**
     * @brief Creates a SceneWorld with preallocated entity slots, dirty buckets, and component pools.
     * @param config Creation parameters, injected allocator/logger/debugContext, and capacity limits.
     * @return Active SceneWorld, or Core::Error on invalid config or allocation failure.
     * @note Thread safety: Thread-safe with respect to other Create calls.
     * @note Errors: Returns InvalidArgument or OutOfMemory; noexcept. Failed Create rolls back allocations.
     */
    [[nodiscard]] static Core::Result<SceneWorld> Create(const SceneConfig& config = {}) noexcept;

    /**
     * @brief Constructs an empty, uninitialized SceneWorld.
     * @note Errors: Never fails; noexcept.
     */
    SceneWorld() noexcept = default;

    /**
     * @brief Releases all preallocated buffers owned by this world.
     * @note Thread safety: Logic/main thread only.
     * @note Errors: Never fails; noexcept.
     */
    ~SceneWorld() noexcept;

    SceneWorld(const SceneWorld&) = delete;
    SceneWorld& operator=(const SceneWorld&) = delete;

    /**
     * @brief Move-constructs from another world, leaving the source uninitialized.
     * @param other Source world to move from.
     * @note Errors: Never fails; noexcept.
     */
    SceneWorld(SceneWorld&& other) noexcept;

    /**
     * @brief Move-assigns from another world, shutting down any previously owned implementation.
     * @param other Source world to move from.
     * @return Reference to *this.
     * @note Errors: Never fails; noexcept.
     */
    SceneWorld& operator=(SceneWorld&& other) noexcept;

    /**
     * @brief Releases entity storage, component pools, and the implementation object.
     * @note Thread safety: Logic/main thread only.
     * @note Errors: Never fails; noexcept. Subsequent mutating API calls return NotInitialized.
     */
    void Shutdown() noexcept;

    /**
     * @brief Checks whether this world owns a live implementation.
     * @return True if initialized; false if default-constructed, moved-from, or shut down.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsValid() const noexcept;

    /**
     * @brief Destroys every entity and restores the default SceneEnvironment.
     * @note Errors: No-op when uninitialized; noexcept.
     */
    void Clear() noexcept;

    /**
     * @brief Creates an entity, optionally parented under an existing live entity.
     * @param name Optional display name sanitized to visible ASCII and truncated to 63 bytes.
     * @param parent Parent entity, or Invalid() to create a root.
     * @return New entity handle, or Core::Error on invalid parent, depth, or capacity failure.
     * @note Root entities start clean with an identity world matrix. Parented entities are marked dirty.
     * @note Errors: Returns NotInitialized, InvalidEntity, HierarchyTooDeep, or CapacityExceeded;
     *       noexcept.
     */
    [[nodiscard]] Core::Result<Entity> CreateEntity(std::string_view name = {},
                                                    Entity parent = Entity::Invalid()) noexcept;

    /**
     * @brief Destroys an entity and its descendant subtree.
     * @param entity Live entity to destroy.
     * @return Success, or InvalidEntity / NotInitialized.
     * @note Dirty descendants are unlinked from depth buckets in O(1). Slots whose generation equals
     *       Entity::kMaxGeneration are permanently retired.
     * @note Errors: Returns NotInitialized or InvalidEntity; noexcept.
     */
    [[nodiscard]] Core::Result<void> DestroyEntity(Entity entity) noexcept;

    /**
     * @brief Checks whether an entity handle currently refers to a live slot.
     * @param entity Entity handle to test.
     * @return True if the handle is live.
     * @note Errors: Never fails; noexcept. Uninitialized worlds return false.
     */
    [[nodiscard]] bool IsAlive(Entity entity) const noexcept;

    /**
     * @brief Replaces an entity name after visible-ASCII sanitization and 63-byte truncation.
     * @param entity Live entity to rename.
     * @param name Source name bytes.
     * @return Success, or InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized or InvalidEntity; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetName(Entity entity, std::string_view name) noexcept;

    /**
     * @brief Returns the sanitized entity name stored in the slot buffer.
     * @param entity Entity handle to query.
     * @return Pointer valid until the entity is destroyed, Clear(), or Shutdown(); "" if invalid.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const char* GetName(Entity entity) const noexcept;

    /**
     * @brief Sets the lightweight 32-bit entity tag.
     * @param entity Live entity to tag.
     * @param tag Tag value; default for new entities is 0.
     * @return Success, or InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized or InvalidEntity; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetTag(Entity entity, std::uint32_t tag) noexcept;

    /**
     * @brief Returns the entity tag.
     * @param entity Live entity to query.
     * @return Tag value, or InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized or InvalidEntity; noexcept.
     */
    [[nodiscard]] Core::Result<std::uint32_t> GetTag(Entity entity) const noexcept;

    /**
     * @brief Sets the entity local active flag and propagates activeInHierarchy through the subtree.
     * @param entity Live entity to update.
     * @param active New activeSelf value.
     * @return Success, or InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized or InvalidEntity; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetActive(Entity entity, bool active) noexcept;

    /**
     * @brief Returns the entity local activeSelf flag.
     * @param entity Entity handle to query.
     * @return True if the entity is live and activeSelf is true.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsActiveSelf(Entity entity) const noexcept;

    /**
     * @brief Returns the entity activeInHierarchy flag.
     * @param entity Entity handle to query.
     * @return True if the entity is live and active in the hierarchy.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsActiveInHierarchy(Entity entity) const noexcept;

    /**
     * @brief Reparents an entity after cycle, depth, and optional keep-world checks.
     * @param entity Live entity to reparent.
     * @param newParent New parent, or Invalid() to unparent to a root.
     * @param keepWorldTransform When true, rewrites local TRS so the world matrix is preserved.
     * @return Success, or an error. Failure leaves the hierarchy unchanged.
     * @note keepWorldTransform is exact only when the resulting local matrix is representable as TRS.
     *       Shear is approximated and logged as a warning. A singular new parent world matrix returns
     *       SingularTransform without changing any links.
     * @note Errors: Returns NotInitialized, InvalidEntity, HierarchyCycle, HierarchyTooDeep, or
     *       SingularTransform; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetParent(Entity entity, Entity newParent,
                                               bool keepWorldTransform = false) noexcept;

    /**
     * @brief Returns the parent entity, or Invalid() for roots and invalid handles.
     * @param entity Entity handle to query.
     * @return Parent handle, or Invalid().
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Entity GetParent(Entity entity) const noexcept;

    /**
     * @brief Returns the number of direct children.
     * @param entity Entity handle to query.
     * @return Child count, or 0 if the handle is invalid.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::uint32_t GetChildCount(Entity entity) const noexcept;

    /**
     * @brief Returns the first child in the intrusive sibling list.
     * @param entity Entity handle to query.
     * @return First child handle, or Invalid().
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Entity GetFirstChild(Entity entity) const noexcept;

    /**
     * @brief Returns the next sibling in the intrusive sibling list.
     * @param entity Entity handle to query.
     * @return Next sibling handle, or Invalid().
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Entity GetNextSibling(Entity entity) const noexcept;

    /**
     * @brief Replaces the local TRS of an entity and marks its subtree dirty.
     * @param entity Live entity to update.
     * @param transform Local transform. Non-unit rotations are normalized; near-zero quaternions fail.
     * @return Success, or InvalidArgument / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetLocalTransform(Entity entity, const TransformData& transform) noexcept;

    /**
     * @brief Replaces the local position of an entity and marks its subtree dirty.
     * @param entity Live entity to update.
     * @param position Local position; must be finite.
     * @return Success, or InvalidArgument / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetLocalPosition(Entity entity, const Core::Math::Vec3& position) noexcept;

    /**
     * @brief Replaces the local rotation of an entity and marks its subtree dirty.
     * @param entity Live entity to update.
     * @param rotation Local rotation. Non-unit values are normalized; near-zero quaternions fail.
     * @return Success, or InvalidArgument / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetLocalRotation(Entity entity, const Core::Math::Quat& rotation) noexcept;

    /**
     * @brief Replaces the local scale of an entity and marks its subtree dirty.
     * @param entity Live entity to update.
     * @param scale Local scale; must be finite.
     * @return Success, or InvalidArgument / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetLocalScale(Entity entity, const Core::Math::Vec3& scale) noexcept;

    /**
     * @brief Returns the local TRS of an entity.
     * @param entity Live entity to query.
     * @return Local transform, or InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized or InvalidEntity; noexcept.
     */
    [[nodiscard]] Core::Result<TransformData> GetLocalTransform(Entity entity) const noexcept;

    /**
     * @brief Returns the world transform, lazily synchronizing dirty ancestors of this entity.
     * @param entity Live entity to query.
     * @return World transform after lazy sync, or InvalidEntity / NotInitialized.
     * @note Lazy sync writes caches only and does not clear descendant dirty flags or dirty buckets.
     * @note Errors: Returns NotInitialized or InvalidEntity; noexcept.
     */
    [[nodiscard]] Core::Result<WorldTransformData> GetWorldTransform(Entity entity) noexcept;

    /**
     * @brief Returns the currently cached world transform without synchronizing dirty state.
     * @param entity Live entity to query.
     * @return Cached world transform, or InvalidEntity / NotInitialized.
     * @note Callers can use IsTransformDirty() to detect a stale cache.
     * @note Errors: Returns NotInitialized or InvalidEntity; noexcept.
     */
    [[nodiscard]] Core::Result<WorldTransformData> GetCachedWorldTransform(Entity entity) const noexcept;

    /**
     * @brief Checks whether an entity world transform is currently dirty.
     * @param entity Entity handle to query.
     * @return True if the entity is live and dirty.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsTransformDirty(Entity entity) const noexcept;

    /**
     * @brief Recomputes dirty transforms in depth order and refreshes component entry caches.
     * @note Runtime should call this before read-only frame extraction.
     * @note Errors: No-op when uninitialized; noexcept.
     */
    void UpdateTransforms() noexcept;

    /**
     * @brief Adds a camera component to an entity.
     * @param entity Live entity that does not already have a camera.
     * @param camera Camera parameters to validate and store.
     * @return Success, or a component/capacity/validation error.
     * @note Errors: Returns NotInitialized, InvalidEntity, ComponentAlreadyExists, CapacityExceeded,
     *       or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<void> AddCamera(Entity entity, const CameraComponent& camera) noexcept;

    /**
     * @brief Overwrites an existing camera component in place.
     * @param entity Live entity that already has a camera.
     * @param camera Camera parameters to validate and store.
     * @return Success, or a missing-component/validation error.
     * @note Errors: Returns NotInitialized, InvalidEntity, ComponentNotFound, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetCamera(Entity entity, const CameraComponent& camera) noexcept;

    /**
     * @brief Removes the camera component from an entity.
     * @param entity Live entity that currently has a camera.
     * @return Success, or ComponentNotFound / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or ComponentNotFound; noexcept.
     */
    [[nodiscard]] Core::Result<void> RemoveCamera(Entity entity) noexcept;

    /**
     * @brief Checks whether an entity currently has a camera component.
     * @param entity Entity handle to query.
     * @return True if the entity is live and has a camera.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool HasCamera(Entity entity) const noexcept;

    /**
     * @brief Returns a copy of the camera component stored on an entity.
     * @param entity Live entity that currently has a camera.
     * @return Camera component, or ComponentNotFound / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or ComponentNotFound; noexcept.
     */
    [[nodiscard]] Core::Result<CameraComponent> GetCamera(Entity entity) const noexcept;

    /**
     * @brief Selects the preferred main camera entity.
     * @param entity Live entity that currently has a camera, or Invalid() to clear the preference.
     * @return Success, or InvalidEntity / ComponentNotFound / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or ComponentNotFound; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetMainCamera(Entity entity) noexcept;

    /**
     * @brief Returns the active main camera, falling back by priority then entity index.
     * @return Main camera entity, or Invalid() if none is eligible.
     * @note Fallback considers cameras with activeInHierarchy && enabled. Equal priority selects the
     *       lowest entity.Index().
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Entity GetMainCamera() const noexcept;

    /**
     * @brief Adds a model component to an entity.
     * @param entity Live entity that does not already have a model.
     * @param model Model attachment to store.
     * @return Success, or a component/capacity error.
     * @note SceneWorld does not AddRef the model handle.
     * @note Errors: Returns NotInitialized, InvalidEntity, ComponentAlreadyExists, or CapacityExceeded;
     *       noexcept.
     */
    [[nodiscard]] Core::Result<void> AddModel(Entity entity, const ModelComponent& model) noexcept;

    /**
     * @brief Overwrites an existing model component in place.
     * @param entity Live entity that already has a model.
     * @param model Model attachment to store.
     * @return Success, or ComponentNotFound / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or ComponentNotFound; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetModel(Entity entity, const ModelComponent& model) noexcept;

    /**
     * @brief Removes the model component from an entity.
     * @param entity Live entity that currently has a model.
     * @return Success, or ComponentNotFound / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or ComponentNotFound; noexcept.
     */
    [[nodiscard]] Core::Result<void> RemoveModel(Entity entity) noexcept;

    /**
     * @brief Checks whether an entity currently has a model component.
     * @param entity Entity handle to query.
     * @return True if the entity is live and has a model.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool HasModel(Entity entity) const noexcept;

    /**
     * @brief Returns a copy of the model component stored on an entity.
     * @param entity Live entity that currently has a model.
     * @return Model component, or ComponentNotFound / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or ComponentNotFound; noexcept.
     */
    [[nodiscard]] Core::Result<ModelComponent> GetModel(Entity entity) const noexcept;

    /**
     * @brief Adds a light component to an entity.
     * @param entity Live entity that does not already have a light.
     * @param light Light parameters to validate and store.
     * @return Success, or a component/capacity/validation error.
     * @note Errors: Returns NotInitialized, InvalidEntity, ComponentAlreadyExists, CapacityExceeded,
     *       or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<void> AddLight(Entity entity, const LightComponent& light) noexcept;

    /**
     * @brief Overwrites an existing light component in place.
     * @param entity Live entity that already has a light.
     * @param light Light parameters to validate and store.
     * @return Success, or a missing-component/validation error.
     * @note Errors: Returns NotInitialized, InvalidEntity, ComponentNotFound, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetLight(Entity entity, const LightComponent& light) noexcept;

    /**
     * @brief Removes the light component from an entity.
     * @param entity Live entity that currently has a light.
     * @return Success, or ComponentNotFound / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or ComponentNotFound; noexcept.
     */
    [[nodiscard]] Core::Result<void> RemoveLight(Entity entity) noexcept;

    /**
     * @brief Checks whether an entity currently has a light component.
     * @param entity Entity handle to query.
     * @return True if the entity is live and has a light.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool HasLight(Entity entity) const noexcept;

    /**
     * @brief Returns a copy of the light component stored on an entity.
     * @param entity Live entity that currently has a light.
     * @return Light component, or ComponentNotFound / InvalidEntity / NotInitialized.
     * @note Errors: Returns NotInitialized, InvalidEntity, or ComponentNotFound; noexcept.
     */
    [[nodiscard]] Core::Result<LightComponent> GetLight(Entity entity) const noexcept;

    /**
     * @brief Replaces the scene-level environment configuration.
     * @param environment Environment values to validate and store.
     * @return Success, or InvalidArgument / NotInitialized.
     * @note SceneWorld does not AddRef skyboxFaces handles.
     * @note Errors: Returns NotInitialized or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<void> SetEnvironment(const SceneEnvironment& environment) noexcept;

    /**
     * @brief Returns the current scene environment.
     * @return Environment snapshot, or a default environment when uninitialized.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] SceneEnvironment GetEnvironment() const noexcept;

    /**
     * @brief Returns a read-only view of camera entries.
     * @return Contiguous camera view valid until the next structural change.
     * @note Errors: Returns an empty view when uninitialized; noexcept.
     */
    [[nodiscard]] CameraEntryView GetCameras() const noexcept;

    /**
     * @brief Returns a read-only view of model entries.
     * @return Contiguous model view valid until the next structural change.
     * @note Errors: Returns an empty view when uninitialized; noexcept.
     */
    [[nodiscard]] ModelEntryView GetModels() const noexcept;

    /**
     * @brief Returns a read-only view of light entries.
     * @return Contiguous light view valid until the next structural change.
     * @note Errors: Returns an empty view when uninitialized; noexcept.
     */
    [[nodiscard]] LightEntryView GetLights() const noexcept;

    /**
     * @brief Returns a snapshot of occupancy, dirty, and memory statistics.
     * @return SceneStats values; zeros when uninitialized.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] SceneStats GetStats() const noexcept;

    /**
     * @brief Instantiates a loaded model's node tree as entities.
     * @param resourceManager Resource manager that owns the model handle.
     * @param modelHandle Live model handle with at least one node.
     * @param parent Optional parent for the returned root.
     * @param outNodeEntities Optional output array receiving one entity per model node.
     * @param outNodeCapacity Capacity of outNodeEntities; ignored when outNodeEntities is nullptr.
     * @return Single model root, or a wrapper root when the model has multiple roots.
     * @note GetModel is queried before parent and outNodeCapacity checks. Failure writes nothing to
     *       outNodeEntities. Success writes only the first nodeCount entries. SceneWorld does not
     *       AddRef the model handle.
     * @note Errors: Returns NotInitialized, InvalidResource, InvalidEntity, InvalidArgument,
     *       CapacityExceeded, or HierarchyTooDeep; noexcept.
     */
    [[nodiscard]] Core::Result<Entity> InstantiateModel(const Resource::ResourceManager& resourceManager,
                                                        Resource::ModelHandle modelHandle,
                                                        Entity parent = Entity::Invalid(),
                                                        Entity* outNodeEntities = nullptr,
                                                        std::size_t outNodeCapacity = 0U) noexcept;

    /**
     * @brief Submits debug axes, camera frustums, light markers, and model bounds.
     * @param options Draw toggles, fallback aspect ratio, depth mode, and depth-test flag.
     * @param resourceManager Optional manager used to resolve model bounds; nullptr skips model bounds.
     * @note Const method. Call UpdateTransforms() first. Inactive entities are skipped. A null
     *       debugContext is a no-op. Camera aspectRatio <= 0 uses options.fallbackAspectRatio.
     * @note Errors: Never fails; noexcept.
     */
    void SubmitDebugDraw(const SceneDebugDrawOptions& options = {},
                         const Resource::ResourceManager* resourceManager = nullptr) const noexcept;

private:
    struct Impl;
    Impl* m_impl = nullptr;
};
} // namespace MJQ::Scene

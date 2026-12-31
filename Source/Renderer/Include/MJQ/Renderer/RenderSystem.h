#pragma once

#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Result.h>
#include <MJQ/EngineExport.h>
#include <MJQ/Renderer/Material.h>
#include <MJQ/Renderer/RenderSceneView.h>
#include <MJQ/Renderer/RendererHandles.h>
#include <MJQ/Renderer/RendererTypes.h>

namespace MJQ::Renderer
{
/**
 * @brief Explicit Layer 3 render host for GPU cache mapping, pipelines, and frame submission.
 *
 * RenderSystem is not thread-safe in 1.0 and must be used only from the Device creating/render thread.
 * A default-constructed or moved-from instance is uninitialized (IsInitialized() == false).
 *
 * @note Thread safety: Not thread-safe; render thread only.
 */
class MJQ_ENGINE_API RenderSystem final
{
public:
    /**
     * @brief Creates a RenderSystem, validates config, and loads built-in shaders through ResourceManager.
     * @param config Creation parameters, injected Device/ResourceManager, and capacity limits.
     * @return Active RenderSystem, or Core::Error on invalid config, shader, or GPU resource failure.
     * @note Thread safety: Render thread only.
     * @note Errors: Returns InvalidArgument, UnsupportedPipeline, ShaderLoadFailed, ShaderCompileFailed,
     *       GpuResourceCreationFailed, PipelineCreationFailed, or OutOfMemory; noexcept. Failed Create
     *       rolls back all allocations and GPU objects.
     */
    [[nodiscard]] static Core::Result<RenderSystem> Create(const RendererConfig& config) noexcept;

    /**
     * @brief Constructs an empty, uninitialized RenderSystem.
     * @note Errors: Never fails; noexcept.
     */
    RenderSystem() noexcept = default;

    /**
     * @brief Releases GPU resources, CPU pools, and the implementation object.
     * @note Thread safety: Render thread only.
     * @note Errors: Never fails; noexcept.
     */
    ~RenderSystem() noexcept;

    RenderSystem(const RenderSystem&) = delete;
    RenderSystem& operator=(const RenderSystem&) = delete;

    /**
     * @brief Move-constructs from another RenderSystem, leaving the source uninitialized.
     * @param other Source render system to move from.
     * @note Errors: Never fails; noexcept.
     */
    RenderSystem(RenderSystem&& other) noexcept;

    /**
     * @brief Move-assigns from another RenderSystem, shutting down any previously owned implementation.
     * @param other Source render system to move from.
     * @return Reference to *this.
     * @note Errors: Never fails; noexcept.
     */
    RenderSystem& operator=(RenderSystem&& other) noexcept;

    /**
     * @brief Releases GPU resources and the implementation object.
     * @note Thread safety: Render thread only.
     * @note Errors: Never fails; noexcept. Subsequent mutating API calls return NotInitialized.
     */
    void Shutdown() noexcept;

    /**
     * @brief Checks whether this RenderSystem owns a live implementation.
     * @return True if initialized; false if default-constructed, moved-from, or shut down.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsInitialized() const noexcept;

    /**
     * @brief Returns the pipeline type selected at Create.
     * @return PipelineType::Forward for a live 1.0 RenderSystem; Forward when uninitialized.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] PipelineType GetPipelineType() const noexcept;

    /**
     * @brief Returns the clip-depth mode negotiated at Create.
     * @return Active ClipDepthMode; MinusOneToOne when uninitialized.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Core::Math::ClipDepthMode GetActiveClipDepthMode() const noexcept;

    /**
     * @brief Creates a procedural mesh from borrowed vertices and indices.
     * @param desc Vertex/index arrays and local bounds.
     * @return Mesh handle, or Core::Error on invalid description or capacity failure.
     * @note Thread safety: Render thread only.
     * @note Errors: Returns NotInitialized, InvalidArgument, CapacityExceeded, GpuResourceCreationFailed,
     *       or OutOfMemory; noexcept.
     */
    [[nodiscard]] Core::Result<MeshHandle> CreateMesh(const ProceduralMeshDesc& desc) noexcept;

    /**
     * @brief Destroys a procedural mesh and retires its generation slot.
     * @param mesh Live mesh handle.
     * @return Success, or InvalidHandle / NotInitialized.
     * @note Thread safety: Render thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<void> DestroyMesh(MeshHandle mesh) noexcept;

    /**
     * @brief Checks whether a mesh handle currently refers to a live slot.
     * @param mesh Mesh handle to test.
     * @return True if the handle is live.
     * @note Errors: Never fails; noexcept. Uninitialized systems return false.
     */
    [[nodiscard]] bool IsMeshValid(MeshHandle mesh) const noexcept;

    /**
     * @brief Creates a custom material from a MaterialDesc.
     * @param desc Material parameters and optional texture handles.
     * @return Material handle, or Core::Error on invalid description or capacity failure.
     * @note RenderSystem does not AddRef texture handles.
     * @note Thread safety: Render thread only.
     * @note Errors: Returns NotInitialized, InvalidArgument, CapacityExceeded, or OutOfMemory; noexcept.
     */
    [[nodiscard]] Core::Result<MaterialHandle> CreateMaterial(const MaterialDesc& desc) noexcept;

    /**
     * @brief Overwrites an existing custom material in place.
     * @param material Live material handle.
     * @param desc Replacement material parameters.
     * @return Success, or InvalidHandle / InvalidArgument / NotInitialized.
     * @note Thread safety: Render thread only.
     * @note Errors: Returns NotInitialized, InvalidHandle, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<void> UpdateMaterial(MaterialHandle material, const MaterialDesc& desc) noexcept;

    /**
     * @brief Returns a copy of a live custom material.
     * @param material Live material handle.
     * @return MaterialDesc, or InvalidHandle / NotInitialized.
     * @note Thread safety: Render thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<MaterialDesc> GetMaterial(MaterialHandle material) const noexcept;

    /**
     * @brief Destroys a custom material and retires its generation slot.
     * @param material Live material handle.
     * @return Success, or InvalidHandle / NotInitialized.
     * @note Thread safety: Render thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<void> DestroyMaterial(MaterialHandle material) noexcept;

    /**
     * @brief Checks whether a material handle currently refers to a live slot.
     * @param material Material handle to test.
     * @return True if the handle is live.
     * @note Errors: Never fails; noexcept. Uninitialized systems return false.
     */
    [[nodiscard]] bool IsMaterialValid(MaterialHandle material) const noexcept;

    /**
     * @brief Consumes ResourceManager invalidation events and updates GPU caches.
     * @note Thread safety: Render thread only. RenderFrame also consumes events at frame start.
     * @note Errors: No-op when uninitialized; noexcept.
     */
    void ProcessResourceEvents() noexcept;

    /**
     * @brief Records and submits one frame from a read-only RenderSceneView.
     * @param view Frame snapshot. Pointers are borrowed only for this call.
     * @return Success, or Core::Error on invalid target, camera, or submit failure.
     * @note Consumes DrainEvents at frame start. Records commands and calls Device::Submit. Does not Present.
     * @note Thread safety: Render thread only.
     * @note Errors: Returns NotInitialized, InvalidRenderTarget, InvalidArgument, or SubmitFailed; noexcept.
     */
    [[nodiscard]] Core::Result<void> RenderFrame(const RenderSceneView& view) noexcept;

    /**
     * @brief Returns a snapshot of per-frame and cache statistics.
     * @return RendererStats values; zeros when uninitialized.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] RendererStats GetStats() const noexcept;

private:
    struct Impl;
    Impl* m_impl = nullptr;
};
} // namespace MJQ::Renderer

#pragma once

#include <MJQ/Core/Result.h>
#include <MJQ/EngineExport.h>
#include <MJQ/Resource/ResourceData.h>
#include <MJQ/Resource/ResourceError.h>
#include <MJQ/Resource/ResourceHandles.h>
#include <MJQ/Resource/ResourceTypes.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace MJQ::Resource
{
/**
 * @brief Explicit Layer 2 CPU asset manager for blobs, shaders, images, and glTF models.
 *
 * ResourceManager is not thread-safe for mutation in 1.0 and must be used from the main thread, except
 * DrainEvents and GetPendingEventCount which are single-consumer thread-safe. A default-constructed or
 * moved-from instance is uninitialized.
 *
 * @note Thread safety: Main-thread serial for load/unload/query; DrainEvents is single-consumer thread-safe.
 */
class MJQ_ENGINE_API ResourceManager final
{
public:
    /**
     * @brief Creates a ResourceManager and copies the configured asset root.
     * @param config Creation parameters, injected allocator/logger, and safety limits.
     * @return Active ResourceManager, or Core::Error on invalid config or allocation failure.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns InvalidArgument or OutOfMemory; noexcept. Failed Create rolls back allocations.
     */
    [[nodiscard]] static Core::Result<ResourceManager> Create(const ResourceConfig& config) noexcept;

    /**
     * @brief Constructs an empty, uninitialized ResourceManager.
     * @note Errors: Never fails; noexcept.
     */
    ResourceManager() noexcept = default;

    /**
     * @brief Shuts down the manager and releases live and retired CPU assets.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept.
     */
    ~ResourceManager() noexcept;

    ResourceManager(const ResourceManager&) = delete;
    ResourceManager& operator=(const ResourceManager&) = delete;

    /**
     * @brief Move-constructs from another manager, leaving the source uninitialized.
     * @param other Source manager to move from.
     * @note Errors: Never fails; noexcept.
     */
    ResourceManager(ResourceManager&& other) noexcept;

    /**
     * @brief Move-assigns from another manager, shutting down any previously owned implementation.
     * @param other Source manager to move from.
     * @return Reference to *this.
     * @note Errors: Never fails; noexcept.
     */
    ResourceManager& operator=(ResourceManager&& other) noexcept;

    /**
     * @brief Releases live assets, retired buffers, and the implementation object.
     * @note Thread safety: Main thread only. Reserved join point for future worker threads.
     * @note Errors: Never fails; noexcept. Subsequent API calls return NotInitialized.
     */
    void Shutdown() noexcept;

    /**
     * @brief Checks whether this manager owns a live implementation.
     * @return True if initialized; false if default-constructed, moved-from, or shut down.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsInitialized() const noexcept;

    /**
     * @brief Loads a raw byte-block asset, or returns the cached handle and increments its refCount.
     * @param virtualPath UTF-8 path relative to the configured asset root.
     * @return Blob handle, or Core::Error on path, I/O, size, or capacity failure.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized, InvalidPath, PathEscapeDenied, FileNotFound, IoFailure,
     *       AssetTooLarge, OutOfMemory, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<BlobHandle> LoadBlob(std::string_view virtualPath) noexcept;

    /**
     * @brief Loads a shader byte-block, inferring format and stage from the extension unless overridden.
     * @param virtualPath UTF-8 path relative to the configured asset root.
     * @param stageHint Optional stage override; Unknown keeps the extension-inferred stage.
     * @return Shader handle, or Core::Error on path, format, I/O, size, or capacity failure.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized, InvalidPath, PathEscapeDenied, FileNotFound, IoFailure,
     *       UnsupportedFormat, AssetTooLarge, OutOfMemory, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<ShaderHandle> LoadShader(std::string_view virtualPath,
                                                        ShaderStageHint stageHint = ShaderStageHint::Unknown) noexcept;

    /**
     * @brief Loads and decodes a PNG/JPEG/BMP/TGA image using the supplied cache-key options.
     * @param virtualPath UTF-8 path relative to the configured asset root.
     * @param options forceRgba and srgb flags included in the image cache key.
     * @return Image handle, or Core::Error on path, decode, size, or capacity failure.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized, InvalidPath, PathEscapeDenied, FileNotFound, IoFailure,
     *       UnsupportedFormat, DecodeFailed, AssetTooLarge, OutOfMemory, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<ImageHandle> LoadImage(std::string_view virtualPath,
                                                      const ImageLoadOptions& options = {}) noexcept;

    /**
     * @brief Loads and decodes a glTF 2.0 .gltf or .glb model, including texture dependencies.
     * @param virtualPath UTF-8 path relative to the configured asset root.
     * @return Model handle, or Core::Error on path, decode, format, size, or capacity failure.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized, InvalidPath, PathEscapeDenied, FileNotFound, IoFailure,
     *       UnsupportedFormat, DecodeFailed, AssetTooLarge, OutOfMemory, or InvalidArgument; noexcept.
     */
    [[nodiscard]] Core::Result<ModelHandle> LoadModel(std::string_view virtualPath) noexcept;

    /**
     * @brief Increments the explicit reference count of a live blob handle.
     * @param handle Blob handle previously returned by LoadBlob.
     * @return Success, or InvalidHandle / NotInitialized.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<void> AddRef(BlobHandle handle) noexcept;

    /**
     * @brief Increments the explicit reference count of a live shader handle.
     * @param handle Shader handle previously returned by LoadShader.
     * @return Success, or InvalidHandle / NotInitialized.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<void> AddRef(ShaderHandle handle) noexcept;

    /**
     * @brief Increments the explicit reference count of a live image handle.
     * @param handle Image handle previously returned by LoadImage or retained from a material view.
     * @return Success, or InvalidHandle / NotInitialized.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<void> AddRef(ImageHandle handle) noexcept;

    /**
     * @brief Increments the explicit reference count of a live model handle.
     * @param handle Model handle previously returned by LoadModel.
     * @return Success, or InvalidHandle / NotInitialized.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<void> AddRef(ModelHandle handle) noexcept;

    /**
     * @brief Reloads a blob from disk, keeping the handle and incrementing contentVersion on success.
     * @param handle Live blob handle.
     * @return Success, or an error. Failure leaves the previous CPU data unchanged.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized, InvalidHandle, or the same load errors as LoadBlob; noexcept.
     */
    [[nodiscard]] Core::Result<void> ReloadBlob(BlobHandle handle) noexcept;

    /**
     * @brief Reloads a shader from disk, keeping the handle and incrementing contentVersion on success.
     * @param handle Live shader handle.
     * @return Success, or an error. Failure leaves the previous CPU data unchanged.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized, InvalidHandle, or the same load errors as LoadShader; noexcept.
     */
    [[nodiscard]] Core::Result<void> ReloadShader(ShaderHandle handle) noexcept;

    /**
     * @brief Reloads a standalone image from disk. Embedded model images reject this call.
     * @param handle Live image handle.
     * @return Success, or an error. Failure leaves the previous CPU data unchanged.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns InvalidArgument for embedded images; otherwise NotInitialized, InvalidHandle,
     *       or the same load errors as LoadImage; noexcept.
     */
    [[nodiscard]] Core::Result<void> ReloadImage(ImageHandle handle) noexcept;

    /**
     * @brief Reloads a model using swap-style dependency commit.
     * @param handle Live model handle.
     * @return Success, or an error. Failure leaves the previous CPU data and texture dependencies unchanged.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized, InvalidHandle, or the same load errors as LoadModel; noexcept.
     */
    [[nodiscard]] Core::Result<void> ReloadModel(ModelHandle handle) noexcept;

    /**
     * @brief Decrements a blob refCount. The last release retires the CPU buffer until FlushRetired.
     * @param handle Live blob handle.
     * @return Success, or an error. Never underflows. Failure leaves the blob loaded.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; the last release may also return OutOfMemory
     *       when retire capacity cannot grow; noexcept.
     */
    [[nodiscard]] Core::Result<void> UnloadBlob(BlobHandle handle) noexcept;

    /**
     * @brief Decrements a shader refCount. The last release retires the CPU buffer until FlushRetired.
     * @param handle Live shader handle.
     * @return Success, or an error. Never underflows. Failure leaves the shader loaded.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; the last release may also return OutOfMemory
     *       when retire capacity cannot grow; noexcept.
     */
    [[nodiscard]] Core::Result<void> UnloadShader(ShaderHandle handle) noexcept;

    /**
     * @brief Decrements an image refCount. The last release retires the CPU buffer until FlushRetired.
     * @param handle Live image handle.
     * @return Success, or an error. Never underflows. Failure leaves the image loaded.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; the last release may also return OutOfMemory
     *       when retire capacity cannot grow; noexcept.
     */
    [[nodiscard]] Core::Result<void> UnloadImage(ImageHandle handle) noexcept;

    /**
     * @brief Decrements a model refCount and, on the last release, its texture dependency refCounts.
     * @param handle Live model handle.
     * @return Success, or an error. Never underflows. Failure leaves the model and its textures loaded.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; the last release may also return OutOfMemory
     *       when retire capacity cannot grow; noexcept.
     */
    [[nodiscard]] Core::Result<void> UnloadModel(ModelHandle handle) noexcept;

    /**
     * @brief Returns an immutable view of a live blob.
     * @param handle Live blob handle.
     * @return BlobView valid until the matching retire flush, or InvalidHandle / NotInitialized.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<BlobView> GetBlob(BlobHandle handle) const noexcept;

    /**
     * @brief Returns an immutable view of a live shader.
     * @param handle Live shader handle.
     * @return ShaderView valid until the matching retire flush, or InvalidHandle / NotInitialized.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<ShaderView> GetShader(ShaderHandle handle) const noexcept;

    /**
     * @brief Returns an immutable view of a live image.
     * @param handle Live image handle.
     * @return ImageView valid until the matching retire flush, or InvalidHandle / NotInitialized.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<ImageView> GetImage(ImageHandle handle) const noexcept;

    /**
     * @brief Returns an immutable view of a live model.
     * @param handle Live model handle.
     * @return ModelView valid until the matching retire flush, or InvalidHandle / NotInitialized.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns NotInitialized or InvalidHandle; noexcept.
     */
    [[nodiscard]] Core::Result<ModelView> GetModel(ModelHandle handle) const noexcept;

    /**
     * @brief Checks whether a blob handle currently refers to a Ready slot.
     * @param handle Blob handle to test.
     * @return True if the handle is live.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept. Uninitialized managers return false.
     */
    [[nodiscard]] bool IsValid(BlobHandle handle) const noexcept;

    /**
     * @brief Checks whether a shader handle currently refers to a Ready slot.
     * @param handle Shader handle to test.
     * @return True if the handle is live.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept. Uninitialized managers return false.
     */
    [[nodiscard]] bool IsValid(ShaderHandle handle) const noexcept;

    /**
     * @brief Checks whether an image handle currently refers to a Ready slot.
     * @param handle Image handle to test.
     * @return True if the handle is live.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept. Uninitialized managers return false.
     */
    [[nodiscard]] bool IsValid(ImageHandle handle) const noexcept;

    /**
     * @brief Checks whether a model handle currently refers to a Ready slot.
     * @param handle Model handle to test.
     * @return True if the handle is live.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept. Uninitialized managers return false.
     */
    [[nodiscard]] bool IsValid(ModelHandle handle) const noexcept;

    /**
     * @brief Returns the lifecycle state of a blob handle.
     * @param handle Blob handle to query.
     * @return Ready for live handles, Unloaded for stale generations, otherwise Empty.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept. Uninitialized managers return Empty.
     */
    [[nodiscard]] ResourceState GetState(BlobHandle handle) const noexcept;

    /**
     * @brief Returns the lifecycle state of a shader handle.
     * @param handle Shader handle to query.
     * @return Ready for live handles, Unloaded for stale generations, otherwise Empty.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept. Uninitialized managers return Empty.
     */
    [[nodiscard]] ResourceState GetState(ShaderHandle handle) const noexcept;

    /**
     * @brief Returns the lifecycle state of an image handle.
     * @param handle Image handle to query.
     * @return Ready for live handles, Unloaded for stale generations, otherwise Empty.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept. Uninitialized managers return Empty.
     */
    [[nodiscard]] ResourceState GetState(ImageHandle handle) const noexcept;

    /**
     * @brief Returns the lifecycle state of a model handle.
     * @param handle Model handle to query.
     * @return Ready for live handles, Unloaded for stale generations, otherwise Empty.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept. Uninitialized managers return Empty.
     */
    [[nodiscard]] ResourceState GetState(ModelHandle handle) const noexcept;

    /**
     * @brief Returns a snapshot of cache, memory, and load counters.
     * @return ResourceStats values; zeros when uninitialized.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] ResourceStats GetStats() const noexcept;

    /**
     * @brief Copies pending coalesced events into the caller-owned output array.
     * @param outEvents Destination array, or nullptr when capacity is 0.
     * @param capacity Maximum number of events to write.
     * @return Number of events written.
     * @note Thread safety: Single-consumer thread-safe with respect to the main-thread producer.
     * @note Errors: Never fails; noexcept. Uninitialized managers return 0.
     */
    std::size_t DrainEvents(ResourceEvent* outEvents, std::size_t capacity) noexcept;

    /**
     * @brief Returns the number of pending coalesced events.
     * @return Pending event count, or 0 when uninitialized.
     * @note Thread safety: Single-consumer thread-safe with respect to the main-thread producer.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::size_t GetPendingEventCount() const noexcept;

    /**
     * @brief Frees CPU buffers previously moved to the retire list by Unload or Reload.
     * @note Thread safety: Main thread only. Call after Renderer has finished DrainEvents for the frame.
     * @note Errors: Never fails; noexcept. No-op when uninitialized.
     */
    void FlushRetired() noexcept;

private:
    struct Impl;
    Impl* m_impl = nullptr;
};
} // namespace MJQ::Resource

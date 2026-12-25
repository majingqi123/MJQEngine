#pragma once

#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Scene/SceneComponents.h>
#include <MJQ/Scene/SceneTypes.h>

#include <cstddef>

namespace MJQ::Scene
{
/**
 * @brief Camera extraction entry with cached world transform and hierarchy activity.
 */
struct CameraEntry
{
    Entity entity = Entity::Invalid();
    CameraComponent camera{};
    Core::Math::Mat4 worldMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec3 worldPosition{};
    bool activeInHierarchy = false;
    bool worldNegativeScale = false;
};

/**
 * @brief Model extraction entry with cached world transform and hierarchy activity.
 */
struct ModelEntry
{
    Entity entity = Entity::Invalid();
    ModelComponent model{};
    Core::Math::Mat4 worldMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec3 worldPosition{};
    bool activeInHierarchy = false;
    bool worldNegativeScale = false;
};

/**
 * @brief Light extraction entry with cached world transform and hierarchy activity.
 */
struct LightEntry
{
    Entity entity = Entity::Invalid();
    LightComponent light{};
    Core::Math::Mat4 worldMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec3 worldPosition{};
    bool activeInHierarchy = false;
    bool worldNegativeScale = false;
};

/**
 * @brief Read-only contiguous camera view. Pointers remain valid until the next structural change.
 */
struct CameraEntryView
{
    const CameraEntry* data = nullptr;
    std::size_t count = 0U;
};

/**
 * @brief Read-only contiguous model view. Pointers remain valid until the next structural change.
 */
struct ModelEntryView
{
    const ModelEntry* data = nullptr;
    std::size_t count = 0U;
};

/**
 * @brief Read-only contiguous light view. Pointers remain valid until the next structural change.
 */
struct LightEntryView
{
    const LightEntry* data = nullptr;
    std::size_t count = 0U;
};
} // namespace MJQ::Scene

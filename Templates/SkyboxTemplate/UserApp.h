#pragma once

#include <MJQ/Engine.h>

class UserApp final : public MJQ::Runtime::Application
{
public:
    void Configure(MJQ::Runtime::EngineConfig& config) noexcept;

    [[nodiscard]] MJQ::Core::Result<void> OnInitialize(MJQ::Runtime::EngineContext& context) noexcept override;
    void OnUpdate(MJQ::Runtime::EngineContext& context, float deltaSeconds) noexcept override;
    void OnShutdown(MJQ::Runtime::EngineContext& context) noexcept override;
};

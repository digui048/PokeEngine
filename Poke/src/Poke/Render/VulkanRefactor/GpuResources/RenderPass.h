#ifndef RENDER_PASS_RESOURCE_H
#define RENDER_PASS_RESOURCE_H

#include "../Core/GpuEnums.h"
#include "../Core/GpuHandles.h"
#include "../Core/GpuLimits.h"
#include "../Core/GpuResources.h"

#include <vulkan/vulkan.h>
#include <cstdint>

namespace Poke
{
    struct RenderPass
    {
        VkRenderPass renderPass;
        VkFramebuffer framebuffer;

        TextureHandle outputTextures[kMaxImageOutputs];
        TextureHandle depthTexture{};

        RenderPassType::Enum type;

        uint16_t width = 0;
        uint16_t height = 0;

        uint8_t resize = 0;
        uint32_t renderTargetCount = 0;

        const char *name = nullptr;
    };
}

#endif
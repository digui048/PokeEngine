#ifndef COMMAND_BUFFER_RING_H
#define COMMAND_BUFFER_RING_H

#include "../Core/GpuLimits.h"
#include "CommandBuffer.h"

#include <cstdint>
#include <vulkan/vulkan.h>

namespace Poke
{
    class GpuDevice;

    struct CommandBufferRing
    {
        void Init(GpuDevice* gpu);
        void Shutdown();

        void ResetPool(uint32_t frameIndex);

        CommandBuffer* GetCommandBuffer(uint32_t frameIndex);

        GpuDevice* m_gpu = nullptr;
        VkCommandPool m_vulkanCommandPools[kMaxFramesInFlight];
        CommandBuffer m_commandBuffers[kMaxFramesInFlight];
    };
}

#endif
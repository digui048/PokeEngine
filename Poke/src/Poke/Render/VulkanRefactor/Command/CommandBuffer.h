#ifndef COMMAND_BUFFER_H
#define COMMAND_BUFFER_H

#include <vulkan/vulkan.h>

namespace Poke
{
    class GpuDevice;

    struct CommandBuffer
    {
        VkCommandBuffer m_commandBuffer = VK_NULL_HANDLE;
        GpuDevice *m_device = nullptr;
    };
}

#endif
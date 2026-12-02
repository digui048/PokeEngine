#ifndef BUFFER_RESOURCES_H
#define BUFFER_RESOURCES_H

#include "../Core/GpuEnums.h"
#include "../Core/GpuHandles.h"

#include <vulkan/vulkan.h>
#include <cstdint>

#include "../external/vk_mem_alloc.h"

namespace Poke
{
    struct Buffer
    {
        VkBuffer buffer;
        VmaAllocation allocation;

        VkBufferUsageFlags typeFlags = 0;
        ResourceUsageType::Enum usage = ResourceUsageType::Immutable;
        uint32_t size = 0;

        BufferHandle handle;
        void *mappedData = nullptr;

        const char *name = nullptr;
    };
}

#endif
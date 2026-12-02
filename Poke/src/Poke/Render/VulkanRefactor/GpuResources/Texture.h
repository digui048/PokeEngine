#ifndef TEXTURE_RESOURCE_H
#define TEXTURE_RESOURCE_H

#include "../Core/GpuEnums.h"
#include "../Core/GpuHandles.h"

#include <vulkan/vulkan.h>
#include <cstdint>

#include "../external/vk_mem_alloc.h"

namespace Poke
{
    struct Texture
    {
        VkImage image;
        VkImageView view;
        VkFormat format;
        VkImageLayout layout;
        VmaAllocation allocation;

        uint16_t width = 1;
        uint16_t height = 1;
        uint8_t mipmaps = 1;
        uint8_t flags = 0;

        TextureHandle handle;

        const char *name = nullptr;
    };
}

#endif
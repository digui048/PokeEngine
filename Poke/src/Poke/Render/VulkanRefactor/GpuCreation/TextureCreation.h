#ifndef TEXTURE_CREATION_H
#define TEXTURE_CREATION_H

#include "../Core/GpuEnums.h"

#include <vulkan/vulkan.h>
#include <cstdint>

namespace Poke
{
    struct TextureCreation
    {
        const void *initialData = nullptr;
        uint16_t width = 1;
        uint16_t height = 1;
        uint8_t mipmaps = 1;
        uint8_t flags = 0;

        VkFormat format = VK_FORMAT_UNDEFINED;

        const char *name = nullptr;

        TextureCreation& SetSize(uint16_t width, uint16_t height);
        TextureCreation& SetFlags(uint8_t mipmaps, uint8_t flags);
        TextureCreation& SetFormat(VkFormat format);
        TextureCreation& SetData(const void *data);
        TextureCreation& SetName(const char *name);
    };
}

#endif
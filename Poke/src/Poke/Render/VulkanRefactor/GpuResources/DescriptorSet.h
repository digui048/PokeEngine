#ifndef DESCRIPTOR_SET_RESOURCE_H
#define DESCRIPTOR_SET_RESOURCE_H

#include "../Core/GpuHandles.h"
#include "../Core/GpuLimits.h"

#include <vulkan/vulkan.h>
#include <cstdint>
#include <vector>

namespace Poke
{
    struct DescriptorSetLayout;

    struct DescriptorBinding
    {
        VkDescriptorType type;
        uint16_t start = 0;
        const char *name = nullptr;
    };

    struct DescriptorSetLayout
    {
        VkDescriptorSetLayout layout;
        DescriptorBinding bindings[kMaxDescriptorPerSet];
        uint16_t numBindings = 0;
        uint16_t setIndex = 0;
        DescriptorSetLayoutHandle handle;
    };

    struct DescriptorSet
    {
        VkDescriptorSet set;
        DescriptorSetLayoutHandle layout;
    };
}

#endif
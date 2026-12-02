#ifndef PIPELINE_RESOURCE_H
#define PIPELINE_RESOURCE_H

#include "../Core/GpuHandles.h"
#include "../Core/GpuLimits.h"

#include <vulkan/vulkan.h>
#include <cstdint>

namespace Poke
{
    struct Pipeline
    {
        VkPipeline pipeline;
        VkPipelineLayout pipelineLayout;

        ShaderStateHandle shaderState;
        DescriptorSetLayoutHandle descriptorSetLayouts[kMaxDescriptorSetLayouts];
        uint32_t numActiveLayouts = 0;

        PipelineHandle handle;
    };
}

#endif
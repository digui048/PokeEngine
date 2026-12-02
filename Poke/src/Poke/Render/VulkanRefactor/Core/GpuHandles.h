#ifndef GPU_HANDLES_H
#define GPU_HANDLES_H

#include <cstdint>

namespace Poke
{
    using ResourceHandle = uint32_t;
    inline constexpr ResourceHandle k_invalidIndex = 0xffffffff;

    inline bool IsValid(ResourceHandle index)
    {
        return index != k_invalidIndex;
    }

    struct BufferHandle
    {
        ResourceHandle index = k_invalidIndex;
    };

    struct TextureHandle
    {
        ResourceHandle index = k_invalidIndex;
    };

    struct SamplerHandle
    {
        ResourceHandle index = k_invalidIndex;
    };

    struct ShaderStateHandle
    {
        ResourceHandle index = k_invalidIndex;
    };

    struct DescriptorSetHandle
    {
        ResourceHandle index = k_invalidIndex;
    };

    struct DescriptorSetLayoutHandle
    {
        ResourceHandle index = k_invalidIndex;
    };

    struct PipelineHandle
    {
        ResourceHandle index = k_invalidIndex;
    };

    struct RenderPassHandle
    {
        ResourceHandle index = k_invalidIndex;
    };

    template <typename THandle>
    inline bool IsValid(THandle handle) { return handle.index != k_invalidIndex; }
}

#endif
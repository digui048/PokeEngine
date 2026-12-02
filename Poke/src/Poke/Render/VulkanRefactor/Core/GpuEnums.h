#ifndef GPU_ENUMS_H
#define GPU_ENUMS_H

#include <cstdint>
#include <vulkan/vulkan.h>

namespace Poke
{
    namespace ColorWriteEnabled
    {
        enum Enum {
            Red, Green, Blue, Alpha, All, Count
        };

        enum Mask {
            RedMask = 1 << 0, GreenMask = 1 << 1, BlueMask = 1 << 2, AlphaMask = 1 << 3, AllMask = RedMask | GreenMask | BlueMask | AlphaMask
        };
    }

    namespace FillMode
    {
        enum Enum {
            Wireframe, Solid, Point, Count
        };

        enum Mask {
            WireframeMask = 1 << 0, SolidMask = 1 << 1, PointMask = 1 << 2, CountMask = 1 << 3
        };
    }

    namespace ResourceUsageType
    {
        enum Enum {
            Immutable, Dynamic, Count
        };

        enum Mask {
            ImmutableMask = 1 << 0, DynamicMask = 1 << 1, CountMask = 1 << 2
        };
    }

    namespace VertexComponentFormat
    {
        enum Enum {
            Float, Float2, Float3, Float4, UByte4N, Count
        };
    }

    namespace VertexInputRate
    {
        enum Enum {
            PerVertex, PerInstance, Count
        };

        enum Mask {
            PerVertexMask = 1 << 0, PerInstanceMask = 1 << 1, CountMask = 1 << 2
        };
    }

    namespace TextureFlags {
        enum Enum {
            Default, RenderTarget
        };

        enum Mask {
            DefaultMask = 1 << 0, RenderTargetMask = 1 << 1
        };
    }

    namespace RenderPassType
    {
        enum Enum {
            Offscreen, Swapchain
        };
    }

    namespace ResourceDeletionType
    {
        enum Enum {
            Buffer, Texture, Pipeline, Sampler, DescriptorSetLayout, DescriptorSet, RenderPass, ShaderState, Count
        };
    }

    namespace PresentMode
    {
        enum Enum {
            Immediate, VSync, Count
        };
    }

    namespace RenderPassOperation 
    {
        enum Enum {
            DontCare, Load, Clear, Count
        };
    }

    namespace TextureFormat
    {
        inline bool IsDepthStencil(VkFormat value) {
            return value == VK_FORMAT_D16_UNORM_S8_UINT || value == VK_FORMAT_D24_UNORM_S8_UINT || value == VK_FORMAT_D32_SFLOAT_S8_UINT;
        }
        inline bool IsDepthOnly(VkFormat value) {
            return value >= VK_FORMAT_D16_UNORM && value <= VK_FORMAT_D32_SFLOAT;
        }
        inline bool IsStencilOnly(VkFormat value) {
            return value == VK_FORMAT_S8_UINT;
        }

        inline bool HasDepth(VkFormat value) {
            return (value >= VK_FORMAT_D16_UNORM && value < VK_FORMAT_S8_UINT ) || (value >= VK_FORMAT_D16_UNORM_S8_UINT && value <= VK_FORMAT_D32_SFLOAT_S8_UINT);
        }
        inline bool HasStencil(VkFormat value) {
            return value >= VK_FORMAT_S8_UINT && value <= VK_FORMAT_D32_SFLOAT_S8_UINT;
        }
        inline bool HasDepthOrStencil(VkFormat value) {
            return value >= VK_FORMAT_D16_UNORM && value <= VK_FORMAT_D32_SFLOAT_S8_UINT;
        }
    }
}

#endif
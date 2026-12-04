#ifndef GPU_DEVICE_H
#define GPU_DEVICE_H

#include "GpuResourcePool.h"

#include "../GpuCreation/BufferCreation.h"
#include "../GpuCreation/TextureCreation.h"
#include "../GpuCreation/SamplerCreation.h"
#include "../GpuCreation/ShaderCreation.h"
#include "../GpuCreation/DescriptorSetCreation.h"
#include "../GpuCreation/RenderPassCreation.h"
#include "../GpuCreation/PipelineCreation.h"

#include "../GpuResources/Buffer.h"
#include "../GpuResources/Texture.h"
#include "../GpuResources/Sampler.h"
#include "../GpuResources/Shader.h"
#include "../GpuResources/DescriptorSet.h"
#include "../GpuResources/Pipeline.h"
#include "../GpuResources/RenderPass.h"

#include <vector>

namespace Poke
{
    struct CommandBuffer;

    struct DeviceCreation
    {
        void *window = nullptr;
        uint16_t width = 1;
        uint16_t height = 1;

        bool debug = false;

        DeviceCreation &SetWindow(uint32_t width, uint32_t height, void *handle)
        {
            this->window = handle;
            this->width = width;
            this->height = height;
            return *this;
        }

        DeviceCreation &SetDebug(bool debug)
        {
            this->debug = debug;
            return *this;
        }
    };

    class GpuDevice
    {
    public:
        GpuDevice() = default;
        ~GpuDevice() = default;

        GpuDevice(const GpuDevice &) = delete;
        GpuDevice &operator=(const GpuDevice &) = delete;

        void Init(const DeviceCreation &creation);
        void Shutdown();

        // Create resources
        BufferHandle CreateBuffer(const BufferCreation &creation);
        TextureHandle CreateTexture(const TextureCreation &creation);
        PipelineHandle CreatePipeline(const PipelineCreation &creation);
        SamplerHandle CreateSampler(const SamplerCreation &creation);
        DescriptorSetLayoutHandle CreateDescriptorSetLayout(const DescriptorSetLayoutCreation &creation);
        DescriptorSetHandle CreateDescriptorSet(const DescriptorSetCreation &creation);
        RenderPassHandle CreateRenderPass(const RenderPassCreation &creation);
        ShaderStateHandle CreateShaderState(const ShaderStateCreation &creation);

        // Destroy resources
        void DestroyBuffer(BufferHandle buffer);
        void DestroyTexture(TextureHandle texture);
        void DestroyPipeline(PipelineHandle pipeline);
        void DestroySampler(SamplerHandle sampler);
        void DestroyDescriptorSetLayout(DescriptorSetLayoutHandle setLayout);
        void DestroyDescriptorSet(DescriptorSetHandle set);
        void DestroyRenderPass(RenderPassHandle renderPass);
        void DestroyShaderState(ShaderStateHandle shaderState);

        // Access resources
        ShaderState *AccessShaderState(ShaderStateHandle handle);
        const ShaderState *AccessShaderState(ShaderStateHandle handle) const;
        Texture *AccessTexture(TextureHandle handle);
        const Texture *AccessTexture(TextureHandle handle) const;
        Buffer *AccessBuffer(BufferHandle handle);
        const Buffer *AccessBuffer(BufferHandle handle) const;
        DescriptorSetLayout *AccessDescriptorSetLayout(DescriptorSetLayoutHandle handle);
        const DescriptorSetLayout *AccessDescriptorSetLayout(DescriptorSetLayoutHandle handle) const;
        DescriptorSet *AccessDescriptorSet(DescriptorSetHandle handle);
        const DescriptorSet *AccessDescriptorSet(DescriptorSetHandle handle) const;
        RenderPass *AccessRenderPass(RenderPassHandle handle);
        const RenderPass *AccessRenderPass(RenderPassHandle handle) const;
        Sampler *AccessSampler(SamplerHandle handle);
        const Sampler *AccessSampler(SamplerHandle handle) const;
        Pipeline *AccessPipeline(PipelineHandle handle);
        const Pipeline *AccessPipeline(PipelineHandle handle) const;

        // Advance frame counters
        void AdvanceFrameCounters();

        // Rendering
        void NewFrame();
        void Present();

        void Resize(uint32_t width, uint32_t height);
        void SetPresentMode(PresentMode::Enum mode);

        // Command buffers
        CommandBuffer *GetCommandBuffer();
        void QueueCommandBuffer(CommandBuffer *commandBuffer);

        // Debugging
        void SetResourceName(VkObjectType objectType, uint64_t objectHandle, const char *name);

        // Vulkan access
        VkDevice GetVulkanDevice() const { return m_vulkanDevice; };
        VkPhysicalDevice GetVulkanPhysicalDevice() const { return m_vulkanPhysicalDevice; };
        VkQueue GetVulkanQueue() const { return m_vulkanQueue; };
        uint32_t GetVulkanQueueFamily() const { return m_vulkanQueueFamily; };
        VkAllocationCallbacks *GetVulkanAllocationCallbacks() const { return m_vulkanAllocationCallbacks; }

        // Markers
        void PushMarker(VkCommandBuffer commandBuffer, const char *name);
        void PopMarker(VkCommandBuffer commandBuffer);

    private:
        // Instant destruction
        void DestroyBufferInstant(ResourceHandle buffer);
        void DestroyTextureInstant(ResourceHandle texture);
        void DestroySamplerInstant(ResourceHandle sampler);
        void DestroyShaderStateInstant(ResourceHandle shaderState);
        void DestroyDescriptorSetLayoutInstant(ResourceHandle descriptorSetLayout);
        void DestroyDescriptorSetInstant(ResourceHandle descriptorSet);
        void DestroyPipelineInstant(ResourceHandle pipeline);
        void DestroyRenderPassInstant(ResourceHandle renderPass);

        // Vulkan helpers
        bool FindQueueFamily(VkPhysicalDevice device);
        void CreateInstance(const DeviceCreation &creation);
        void CreateSurface(const DeviceCreation &creation);
        void SelectPhysicalDevice();
        void CreateLogicalDevice();
        void CreateDescriptorPool();
        void CreateSynchronizationObjects();

        // Swapchain helpers
        void CreateSwapchain();
        void DestroySwapchain();
        void ResizeSwapchain();

        // Deferred destruction
        void QueueDeletion(ResourceDeletionType::Enum type, ResourceHandle handle);
        void ProcessDeferredDeletions(uint32_t frameIndex);
        void DestroyResourceInstant(ResourceDeletionType::Enum type, ResourceHandle handle);

    private:
        // Device state
        bool m_initialized = false;

        // Resource pools
        ResourcePool m_buffers;
        ResourcePool m_textures;
        ResourcePool m_pipelines;
        ResourcePool m_samplers;
        ResourcePool m_descriptorSetLayouts;
        ResourcePool m_descriptorSets;
        ResourcePool m_renderPasses;
        ResourcePool m_shaders;

        // Internal resources
        RenderPassHandle m_swapchainPass;
        SamplerHandle m_defaultSampler;
        TextureHandle m_defaultTexture;
        TextureHandle m_depthTexture;
        
        VkFormat m_swapchainColorFormat = VK_FORMAT_UNDEFINED;
        VkFormat m_depthFormat = VK_FORMAT_D32_SFLOAT;

        // Resource updates and destruction
        std::vector<ResourceUpdate> m_resourceDeletionQueue;
        std::vector<CommandBuffer *> m_queuedCommandBuffers;

        // Frame management
        uint32_t m_currentFrame = 0;
        uint32_t m_vulkanImageIndex;
        bool m_resized = false;
        PresentMode::Enum m_presentMode = PresentMode::VSync;

        // Swapchain dimensions
        uint32_t m_swapchainWidth = 1;
        uint32_t m_swapchainHeight = 1;
        uint32_t m_vulkanSwapchainImageCount = 0;

        // Vulkan handles
        VkInstance m_vulkanInstance;
        VkPhysicalDevice m_vulkanPhysicalDevice;
        VkPhysicalDeviceProperties m_vulkanPhysicalDeviceProperties;
        VkDevice m_vulkanDevice;
        VkQueue m_vulkanQueue;
        uint32_t m_vulkanQueueFamily;
        VkDescriptorPool m_vulkanDescriptorPool;

        // Memory allocator
        VmaAllocator m_vmaAllocator;

        // Swapchain
        VkSurfaceKHR m_vulkanWindowSurface;
        VkSurfaceFormatKHR m_vulkanSurfaceFormat;
        VkPresentModeKHR m_vulkanPresentMode;
        VkSwapchainKHR m_vulkanSwapchain;
        VkImage m_vulkanSwapchainImage[kMaxSwapchainImages];
        VkImageView m_vulkanSwapchainImageViews[kMaxSwapchainImages];
        VkFramebuffer m_vulkanSwapchainFramebuffers[kMaxSwapchainImages];

        // Synchronization
        VkSemaphore m_vulkanRenderCompleteSemaphore[kMaxSwapchainImages];
        VkSemaphore m_vulkanImageAcquiredSemaphore[kMaxSwapchainImages];
        VkFence m_vulkanCommandBufferExecutedFence[kMaxSwapchainImages];

        // Validation layers
        VkAllocationCallbacks *m_vulkanAllocationCallbacks;
        VkDebugUtilsMessengerEXT m_vulkanDebugMessenger;
        bool m_debugUtilsExtensionPresent = false;
    };
}

#endif
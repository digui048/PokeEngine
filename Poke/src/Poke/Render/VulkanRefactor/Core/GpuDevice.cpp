#include "GpuDevice.h"
#include "Poke/Core/Log.h"
#include "Poke/Core/Assert.h"

#include "../Command/CommandBufferRing.h"

#include <SDL3/SDL_vulkan.h>
#include <cstring>

using namespace Poke;

static const char *s_requestedLayers[] = {"VK_LAYER_KHRONOS_validation"};
static const char *s_requestedExtensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_EXT_DEBUG_UTILS_EXTENSION_NAME};

static SDL_Window *s_sdlWindow;

PFN_vkSetDebugUtilsObjectNameEXT pfnSetDebugUtilsObjectNameEXT;
PFN_vkCmdBeginDebugUtilsLabelEXT pfnCmdBeginDebugUtilsLabelEXT;
PFN_vkCmdEndDebugUtilsLabelEXT pfnCmdEndDebugUtilsLabelEXT;

static CommandBufferRing s_commandBufferRing;

static bool IsValidationsEnabled()
{
#ifdef NDEBUG
    return false;
#else
    return true;
#endif
}

static VkBool32 debugUtilsCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT types, const VkDebugUtilsMessengerCallbackDataEXT *callbackData, void *userData)
{
    if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
        POKE_CORE_ERROR("[VulkanValidation] {0}", callbackData->pMessage);
    else if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
        POKE_CORE_WARN("[VulkanValidation] {0}", callbackData->pMessage);
    else
        POKE_CORE_INFO("[VulkanValidation] {0}", callbackData->pMessage);

    return VK_FALSE;
}

VkDebugUtilsMessengerCreateInfoEXT createDebugUtilsMessengerInfo()
{
    VkDebugUtilsMessengerCreateInfoEXT creationInfo = {VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    creationInfo.pfnUserCallback = debugUtilsCallback;
    creationInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT;
    creationInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT;

    return creationInfo;
}

bool GpuDevice::FindQueueFamily(VkPhysicalDevice device)
{
    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(m_vulkanPhysicalDevice, &queueFamilyCount, nullptr);
    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(m_vulkanPhysicalDevice, &queueFamilyCount, queueFamilies.data());

    uint32_t familyIndex;
    VkBool32 surfaceSupported;
    for (familyIndex = 0; familyIndex < queueFamilyCount; ++familyIndex)
    {
        VkQueueFamilyProperties queueFamily = queueFamilies[familyIndex];
        if (queueFamily.queueCount > 0 && queueFamily.queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT))
        {
            vkGetPhysicalDeviceSurfaceSupportKHR(m_vulkanPhysicalDevice, familyIndex, m_vulkanWindowSurface, &surfaceSupported);
            if (surfaceSupported)
            {
                m_vulkanQueueFamily = familyIndex;
                break;
            }
        }
    }

    return surfaceSupported;
}

void GpuDevice::CreateInstance(const DeviceCreation &creation)
{
    VkResult result;
    VkApplicationInfo applicationInfo = {VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "Poke Graphics Device", 1, "PokeEngine", 1, VK_MAKE_VERSION(1, 2, 0)};
    VkInstanceCreateInfo createInfo;
    if (IsValidationsEnabled())
        createInfo = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, nullptr, 0, &applicationInfo, sizeof(s_requestedLayers) / sizeof((s_requestedLayers)[0]), s_requestedLayers, sizeof(s_requestedExtensions) / sizeof((s_requestedExtensions)[0]), s_requestedExtensions};
    else
        createInfo = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, nullptr, 0, &applicationInfo, 0, nullptr, 0, nullptr};
    // Create debug validation layers
    const VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo = createDebugUtilsMessengerInfo();
    createInfo.pNext = &debugCreateInfo;
    result = vkCreateInstance(&createInfo, m_vulkanAllocationCallbacks, &m_vulkanInstance);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to Create vulkan instance");

    m_swapchainWidth = creation.width;
    m_swapchainHeight = creation.height;

    uint32_t numInstanceExtensions;
    vkEnumerateInstanceExtensionProperties(nullptr, &numInstanceExtensions, nullptr);
    std::vector<VkExtensionProperties> extensions(numInstanceExtensions);
    vkEnumerateInstanceExtensionProperties(nullptr, &numInstanceExtensions, extensions.data());
    for (size_t i = 0; i < numInstanceExtensions; ++i)
    {
        if (!std::strcmp(extensions[i].extensionName, VK_EXT_DEBUG_UTILS_EXTENSION_NAME))
        {
            m_debugUtilsExtensionPresent = true;
            break;
        }
    }
    if (!m_debugUtilsExtensionPresent)
        POKE_CORE_INFO("[GpuDevice] Extension {0} for debugging not present", VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    else
    {
        PFN_vkCreateDebugUtilsMessengerEXT vkCreateDebugUtilsMessengerEXT = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(m_vulkanInstance, "vkCreateDebugUtilsMessengerEXT");
        VkDebugUtilsMessengerCreateInfoEXT debugMessengerCreateInfo = createDebugUtilsMessengerInfo();

        vkCreateDebugUtilsMessengerEXT(m_vulkanInstance, &debugMessengerCreateInfo, m_vulkanAllocationCallbacks, &m_vulkanDebugMessenger);
    }
}

void GpuDevice::CreateSurface(const DeviceCreation &creation)
{
    SDL_Window *window = (SDL_Window *)creation.window;
    if (!SDL_Vulkan_CreateSurface(window, m_vulkanInstance, nullptr, &m_vulkanWindowSurface))
        POKE_CORE_ERROR("[GpuDevice] Failed to create Vulkan surface");

    s_sdlWindow = window;
}

void GpuDevice::SelectPhysicalDevice()
{
    VkResult result;
    uint32_t numPhysicalDevice;
    result = vkEnumeratePhysicalDevices(m_vulkanInstance, &numPhysicalDevice, NULL);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to enumerate physical devices");
    std::vector<VkPhysicalDevice> gpus(numPhysicalDevice);
    result = vkEnumeratePhysicalDevices(m_vulkanInstance, &numPhysicalDevice, gpus.data());
    POKE_ASSERT(result == VK_SUCCESS, "Failed to enumerate physical devices");

    VkPhysicalDevice discreteGpu = VK_NULL_HANDLE;
    VkPhysicalDevice integratedGpu = VK_NULL_HANDLE;
    for (uint32_t i = 0; i < numPhysicalDevice; ++i)
    {
        VkPhysicalDevice physicalDevice = gpus[i];
        vkGetPhysicalDeviceProperties(physicalDevice, &m_vulkanPhysicalDeviceProperties);

        if (m_vulkanPhysicalDeviceProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
        {
            if (FindQueueFamily(m_vulkanPhysicalDevice))
            {
                discreteGpu = physicalDevice;
                break;
            }
            continue;
        }

        if (m_vulkanPhysicalDeviceProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU)
        {
            if (FindQueueFamily(m_vulkanPhysicalDevice))
                integratedGpu = physicalDevice;

            continue;
        }
    }

    if (discreteGpu != VK_NULL_HANDLE)
        m_vulkanPhysicalDevice = discreteGpu;
    else if (integratedGpu != VK_NULL_HANDLE)
        m_vulkanPhysicalDevice = integratedGpu;
    else
    {
        POKE_ASSERT(true, "[GpuDevice] Suitable Gpu Device not found");
        return;
    }

    vkGetPhysicalDeviceProperties(m_vulkanPhysicalDevice, &m_vulkanPhysicalDeviceProperties);
}

void GpuDevice::CreateLogicalDevice()
{
    uint32_t deviceExtensionCount = 1;
    const char *deviceExtensions[] = {"VK_KHR_swapchain"};
    const float queuePriority[] = {1.0f};
    VkDeviceQueueCreateInfo queueInfo[1] = {};
    queueInfo[0].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo[0].queueFamilyIndex = m_vulkanQueueFamily;
    queueInfo[0].queueCount = 1;
    queueInfo[0].pQueuePriorities = queuePriority;

    VkPhysicalDeviceFeatures2 physicalFeatures2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    vkGetPhysicalDeviceFeatures2(m_vulkanPhysicalDevice, &physicalFeatures2);

    VkDeviceCreateInfo deviceCreateInfo = {};
    deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceCreateInfo.queueCreateInfoCount = sizeof(queueInfo) / sizeof(queueInfo[0]);
    deviceCreateInfo.pQueueCreateInfos = queueInfo;
    deviceCreateInfo.enabledExtensionCount = deviceExtensionCount;
    deviceCreateInfo.ppEnabledExtensionNames = deviceExtensions;
    deviceCreateInfo.pNext = &physicalFeatures2;

    VkResult result = vkCreateDevice(m_vulkanPhysicalDevice, &deviceCreateInfo, m_vulkanAllocationCallbacks, &m_vulkanDevice);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to create logical device");

    if (m_debugUtilsExtensionPresent)
    {
        pfnSetDebugUtilsObjectNameEXT = (PFN_vkSetDebugUtilsObjectNameEXT)vkGetDeviceProcAddr(m_vulkanDevice, "vkSetDebugUtilsObjectNameEXT");
        pfnCmdBeginDebugUtilsLabelEXT = (PFN_vkCmdBeginDebugUtilsLabelEXT)vkGetDeviceProcAddr(m_vulkanDevice, "vkCmdBeginDebugUtilsLabelEXT");
        pfnCmdEndDebugUtilsLabelEXT = (PFN_vkCmdEndDebugUtilsLabelEXT)vkGetDeviceProcAddr(m_vulkanDevice, "vkCmdEndDebugUtilsLabelEXT");
    }

    vkGetDeviceQueue(m_vulkanDevice, m_vulkanQueueFamily, 0, &m_vulkanQueue);

    int windowW, windowH;
    SDL_GetWindowSize(s_sdlWindow, &windowW, &windowH);

    const VkFormat surfaceImageFormats[] = {VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8_UNORM, VK_FORMAT_R8G8B8_UNORM};
    const VkColorSpaceKHR surfaceColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR;

    uint32_t supportedCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(m_vulkanPhysicalDevice, m_vulkanWindowSurface, &supportedCount, NULL);
    std::vector<VkSurfaceFormatKHR> supportedFormats(supportedCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(m_vulkanPhysicalDevice, m_vulkanWindowSurface, &supportedCount, supportedFormats.data());

    m_swapchainColorFormat = m_vulkanSurfaceFormat.format;

    bool formatFound = false;
    const uint32_t surfaceFormatCount = sizeof(surfaceImageFormats) / sizeof((surfaceImageFormats)[0]);
    for (int i = 0; i < surfaceFormatCount; ++i)
    {
        for (uint32_t j = 0; j < supportedCount; ++j)
        {
            if (supportedFormats[j].format == surfaceImageFormats[i] && supportedFormats[j].colorSpace == surfaceColorSpace)
            {
                m_vulkanSurfaceFormat = supportedFormats[j];
                formatFound = true;
                break;
            }
        }

        if (formatFound)
            break;
    }

    if (!formatFound)
    {
        m_vulkanSurfaceFormat = supportedFormats[0];
        POKE_ASSERT(false, "Failed to find supported formats");
    }

    m_swapchainColorFormat = m_vulkanSurfaceFormat.format;
    SetPresentMode(m_presentMode);

    // Create swapchain and VMA allocator
    CreateSwapchain();

    VmaAllocatorCreateInfo allocatorInfo = {};
    allocatorInfo.physicalDevice = m_vulkanPhysicalDevice;
    allocatorInfo.device = m_vulkanDevice;
    allocatorInfo.instance = m_vulkanInstance;

    result = vmaCreateAllocator(&allocatorInfo, &m_vmaAllocator);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to create VMA allocator");
}

void GpuDevice::CreateDescriptorPool()
{
    static const uint32_t k_globalPoolElements = 128;
    VkDescriptorPoolSize poolSizes[] = {
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, k_globalPoolElements},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, k_globalPoolElements},
    };

    VkDescriptorPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    poolInfo.maxSets = k_globalPoolElements * (sizeof(poolSizes) / sizeof((poolSizes)[0]));
    poolInfo.poolSizeCount = static_cast<uint32_t>(sizeof(poolSizes) / sizeof((poolSizes)[0]));
    poolInfo.pPoolSizes = poolSizes;
    VkResult result = vkCreateDescriptorPool(m_vulkanDevice, &poolInfo, m_vulkanAllocationCallbacks, &m_vulkanDescriptorPool);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to create descriptor pool");

    m_buffers.Init(4096, sizeof(Buffer));
    m_textures.Init(512, sizeof(Texture));
    m_renderPasses.Init(256, sizeof(RenderPass));
    m_descriptorSetLayouts.Init(128, sizeof(DescriptorSetLayout));
    m_pipelines.Init(128, sizeof(Pipeline));
    m_shaders.Init(128, sizeof(ShaderState));
    m_descriptorSets.Init(128, sizeof(DescriptorSet));
    m_samplers.Init(32, sizeof(Sampler));
}

void GpuDevice::CreateSynchronizationObjects()
{
    VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (size_t i = 0; i < kMaxSwapchainImages; ++i)
    {
        vkCreateSemaphore(m_vulkanDevice, &semaphoreInfo, m_vulkanAllocationCallbacks, &m_vulkanRenderCompleteSemaphore[i]);
        vkCreateSemaphore(m_vulkanDevice, &semaphoreInfo, m_vulkanAllocationCallbacks, &m_vulkanImageAcquiredSemaphore[i]);

        VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        vkCreateFence(m_vulkanDevice, &fenceInfo, m_vulkanAllocationCallbacks, &m_vulkanCommandBufferExecutedFence[i]);
    }

    m_vulkanImageIndex = 0;
    m_currentFrame = 0;
}

void GpuDevice::Init(const DeviceCreation &creation)
{
    POKE_CORE_INFO("[GpuDevice] Gpu Device initializing");

    CreateInstance(creation);
    CreateSurface(creation);
    SelectPhysicalDevice();
    CreateLogicalDevice();
    CreateDescriptorPool();
    CreateSynchronizationObjects();

    s_commandBufferRing.Init(this);
    m_queuedCommandBuffers.reserve(128);

    m_resourceDeletionQueue.reserve(16);

    // Create default sampler
    SamplerCreation samplerCreation;
    samplerCreation.SetAddressModeUVW(VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT).SetMinMagMip(VK_FILTER_NEAREST, VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST).SetName("DefaultSampler");
    m_defaultSampler = CreateSampler(samplerCreation);

    // Create depth image
    TextureCreation depthTextureCreation;
    depthTextureCreation.SetSize(static_cast<uint16_t>(m_swapchainWidth), static_cast<uint16_t>(m_swapchainHeight)).SetFormat(m_depthFormat).SetName("DepthTexture");
    m_depthTexture = CreateTexture(depthTextureCreation);

    // Create swapchain render pass
    RenderPassCreation swapchainPassCreation;
    swapchainPassCreation.SetType(RenderPassType::Swapchain).SetName("Swapchain");
    swapchainPassCreation.SetOperations(RenderPassOperation::Clear, RenderPassOperation::Clear, RenderPassOperation::Clear);
    m_swapchainPass = CreateRenderPass(swapchainPassCreation);

    // Create default texture
    TextureCreation defaultTextureCreation;
    defaultTextureCreation.SetSize(1, 1).SetFormat(VK_FORMAT_R8G8B8A8_UNORM).SetName("DefaultTexture");
    m_defaultTexture = CreateTexture(defaultTextureCreation);
}

void GpuDevice::Shutdown()
{
    vkDeviceWaitIdle(m_vulkanDevice);

    s_commandBufferRing.Shutdown();

    for (size_t i = 0; i < kMaxSwapchainImages; ++i)
    {
        vkDestroySemaphore(m_vulkanDevice, m_vulkanRenderCompleteSemaphore[i], m_vulkanAllocationCallbacks);
        vkDestroySemaphore(m_vulkanDevice, m_vulkanImageAcquiredSemaphore[i], m_vulkanAllocationCallbacks);
        vkDestroyFence(m_vulkanDevice, m_vulkanCommandBufferExecutedFence[i], m_vulkanAllocationCallbacks);
    }

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_resourceDeletionQueue.size()); ++i)
    {
        ResourceUpdate &resourceDeletion = m_resourceDeletionQueue[i];

        if (resourceDeletion.currentFrame == -1)
            continue;

        switch (resourceDeletion.type)
        {
        case ResourceDeletionType::Buffer:
        {
            DestroyBufferInstant(resourceDeletion.handle);
            break;
        }

        case ResourceDeletionType::Pipeline:
        {
            DestroyPipelineInstant(resourceDeletion.handle);
            break;
        }

        case ResourceDeletionType::RenderPass:
        {
            DestroyRenderPassInstant(resourceDeletion.handle);
            break;
        }

        case ResourceDeletionType::DescriptorSet:
        {
            DestroyDescriptorSetInstant(resourceDeletion.handle);
            break;
        }

        case ResourceDeletionType::DescriptorSetLayout:
        {
            DestroyDescriptorSetLayoutInstant(resourceDeletion.handle);
            break;
        }

        case ResourceDeletionType::Sampler:
        {
            DestroySamplerInstant(resourceDeletion.handle);
            break;
        }

        case ResourceDeletionType::ShaderState:
        {
            DestroyShaderStateInstant(resourceDeletion.handle);
            break;
        }

        case ResourceDeletionType::Texture:
        {
            DestroyTextureInstant(resourceDeletion.handle);
            break;
        }
        }
    }

    RenderPass *vkSwapchainPass = AccessRenderPass(m_swapchainPass);
    vkDestroyRenderPass(m_vulkanDevice, vkSwapchainPass->renderPass, m_vulkanAllocationCallbacks);

    DestroySwapchain();
    vkDestroySurfaceKHR(m_vulkanInstance, m_vulkanWindowSurface, m_vulkanAllocationCallbacks);

    vmaDestroyAllocator(m_vmaAllocator);

    m_resourceDeletionQueue.clear();

    m_pipelines.Shutdown();
    m_buffers.Shutdown();
    m_shaders.Shutdown();
    m_textures.Shutdown();
    m_samplers.Shutdown();
    m_descriptorSetLayouts.Shutdown();
    m_descriptorSets.Shutdown();
    m_renderPasses.Shutdown();

    if (IsValidationsEnabled() && m_debugUtilsExtensionPresent)
    {
        PFN_vkDestroyDebugUtilsMessengerEXT vkDestroyDebugUtilsMessengerEXT = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(m_vulkanInstance, "vkDestroyDebugUtilsMessengerEXT");
        vkDestroyDebugUtilsMessengerEXT(m_vulkanInstance, m_vulkanDebugMessenger, m_vulkanAllocationCallbacks);
    }

    vkDestroyDescriptorPool(m_vulkanDevice, m_vulkanDescriptorPool, m_vulkanAllocationCallbacks);
    vkDestroyDevice(m_vulkanDevice, m_vulkanAllocationCallbacks);
    vkDestroyInstance(m_vulkanInstance, m_vulkanAllocationCallbacks);

    POKE_CORE_INFO("[GpuDevice] Gpu Device shutdown complete");
}

BufferHandle GpuDevice::CreateBuffer(const BufferCreation &creation)
{
    BufferHandle handle = {m_buffers.ObtainResource()};
    if (handle.index == k_invalidIndex)
        return handle;

    Buffer *buffer = AccessBuffer(handle);
    buffer->name = creation.name;
    buffer->size = creation.size;
    buffer->typeFlags = creation.typeFlags;
    buffer->usage = creation.usage;
    buffer->handle = handle;

    VkBufferCreateInfo bufferCreateInfo = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferCreateInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | creation.typeFlags;
    bufferCreateInfo.size = creation.size > 0 ? creation.size : 1;

    VmaAllocationCreateInfo memoryInfo = {};
    memoryInfo.flags = VMA_ALLOCATION_CREATE_STRATEGY_BEST_FIT_BIT;
    memoryInfo.usage = VMA_MEMORY_USAGE_CPU_TO_GPU;

    VmaAllocationInfo allocationInfo{};
    VkResult result = vmaCreateBuffer(m_vmaAllocator, &bufferCreateInfo, &memoryInfo, &buffer->buffer, &buffer->allocation, &allocationInfo);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to create buffer");
    SetResourceName(VK_OBJECT_TYPE_BUFFER, reinterpret_cast<uint64_t>(buffer->buffer), creation.name);

    if (creation.initialData)
    {
        void *data;
        vmaMapMemory(m_vmaAllocator, buffer->allocation, &data);
        memcpy(data, creation.initialData, static_cast<size_t>(creation.size));
        vmaUnmapMemory(m_vmaAllocator, buffer->allocation);
    }

    return handle;
}

TextureHandle GpuDevice::CreateTexture(const TextureCreation &creation)
{
    uint32_t resourceIndex = m_textures.ObtainResource();
    TextureHandle handle = {resourceIndex};
    if (resourceIndex == k_invalidIndex)
        return handle;

    Texture *texture = AccessTexture(handle);
    texture->width = creation.width;
    texture->height = creation.height;
    texture->mipmaps = creation.mipmaps;
    texture->name = creation.name;
    texture->format = creation.format;
    texture->flags = creation.flags;

    texture->handle = handle;

    VkImageCreateInfo imageCreateInfo = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageCreateInfo.format = texture->format;
    imageCreateInfo.flags = 0;
    imageCreateInfo.imageType = /*converter(creation.type)*/ VK_IMAGE_TYPE_2D; // here should be a converter enum to vkImagetype
    imageCreateInfo.extent.width = creation.width;
    imageCreateInfo.extent.height = creation.height;
    imageCreateInfo.extent.depth = 1;
    imageCreateInfo.mipLevels = creation.mipmaps;
    imageCreateInfo.arrayLayers = 1;
    imageCreateInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageCreateInfo.tiling = VK_IMAGE_TILING_OPTIMAL;

    const bool isRenderTarget = (creation.flags & TextureFlags::RenderTargetMask) == TextureFlags::RenderTargetMask;

    imageCreateInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT;

    if (TextureFormat::HasDepthOrStencil(creation.format))
    {
        imageCreateInfo.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    }
    else
    {
        imageCreateInfo.usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        imageCreateInfo.usage |= isRenderTarget ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0;
    }

    imageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VmaAllocationCreateInfo memoryInfo{};
    memoryInfo.usage = VMA_MEMORY_USAGE_GPU_ONLY;
    VkResult result = vmaCreateImage(m_vmaAllocator, &imageCreateInfo, &memoryInfo, &texture->image, &texture->allocation, nullptr);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to create texture image");
    SetResourceName(VK_OBJECT_TYPE_IMAGE, reinterpret_cast<uint64_t>(texture->image), creation.name);

    VkImageViewCreateInfo info = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    info.image = texture->image;
    info.viewType = /*converter(creation.type)*/ VK_IMAGE_VIEW_TYPE_2D; // here should be a converter enum to vkImageViewType
    info.format = imageCreateInfo.format;

    if (TextureFormat::HasDepthOrStencil(creation.format))
    {
        info.subresourceRange.aspectMask = TextureFormat::HasDepth(creation.format) ? VK_IMAGE_ASPECT_DEPTH_BIT : 0;
    }
    else
    {
        info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    }

    info.subresourceRange.levelCount = 1;
    info.subresourceRange.layerCount = 1;
    result = vkCreateImageView(m_vulkanDevice, &info, m_vulkanAllocationCallbacks, &texture->view);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to create texture image view");

    SetResourceName(VK_OBJECT_TYPE_IMAGE_VIEW, reinterpret_cast<uint64_t>(texture->view), creation.name);

    texture->layout = VK_IMAGE_LAYOUT_UNDEFINED;

    if (creation.initialData)
    {
        // TODO
    }

    return handle;
}

PipelineHandle GpuDevice::CreatePipeline(const PipelineCreation &creation)
{
    PipelineHandle handle = {m_pipelines.ObtainResource()};
    if (handle.index == k_invalidIndex)
        return handle;

    ShaderStateHandle shaderState = CreateShaderState(creation.shaders);
    if (shaderState.index == k_invalidIndex)
    {
        m_pipelines.ReleaseResource(handle.index);
        handle.index = k_invalidIndex;

        return handle;
    }

    Pipeline *pipeline = AccessPipeline(handle);
    ShaderState *shaderStateData = AccessShaderState(shaderState);

    pipeline->shaderState = shaderState;

    VkDescriptorSetLayout vkLayouts[kMaxDescriptorSetLayouts];

    for (uint32_t i = 0; i < creation.activeLayoutsCount; ++i)
    {
        pipeline->descriptorSetLayouts[i] = creation.descriptorSetLayouts[i];
        vkLayouts[i] = AccessDescriptorSetLayout(creation.descriptorSetLayouts[i])->layout;
    }

    VkPipelineLayoutCreateInfo pipelineLayoutInfo = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pipelineLayoutInfo.pSetLayouts = vkLayouts;
    pipelineLayoutInfo.setLayoutCount = creation.activeLayoutsCount;

    VkPipelineLayout pipelineLayout;
    VkResult result = vkCreatePipelineLayout(m_vulkanDevice, &pipelineLayoutInfo, m_vulkanAllocationCallbacks, &pipelineLayout);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to create Pipeline layout");
    pipeline->pipelineLayout = pipelineLayout;
    pipeline->numActiveLayouts = creation.activeLayoutsCount;

    VkGraphicsPipelineCreateInfo pipelineInfo = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipelineInfo.pStages = shaderStateData->stageInfos;
    pipelineInfo.stageCount = shaderStateData->activeShaders;
    pipelineInfo.layout = pipelineLayout;

    VkPipelineVertexInputStateCreateInfo vertexInputInfo = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkVertexInputAttributeDescription vertexAttributes[8];
    if (creation.vertexInput.attributeCount)
    {
        for (uint32_t i = 0; i < creation.vertexInput.attributeCount; ++i)
        {
            const VertexAttribute &vertexAttribute = creation.vertexInput.attributes[i];
            vertexAttributes[i] = {vertexAttribute.location, vertexAttribute.binding, /*converter(vertexAttribute.format)*/ VK_FORMAT_R8_SNORM, vertexAttribute.offset}; // here it should be a converter
        }

        vertexInputInfo.vertexAttributeDescriptionCount = creation.vertexInput.attributeCount;
        vertexInputInfo.pVertexAttributeDescriptions = vertexAttributes;
    }
    else
    {
        vertexInputInfo.vertexAttributeDescriptionCount = 0;
        vertexInputInfo.pVertexAttributeDescriptions = nullptr;
    }

    VkVertexInputBindingDescription vertexBindings[8];
    if (creation.vertexInput.streamCount)
    {
        vertexInputInfo.vertexBindingDescriptionCount = creation.vertexInput.streamCount;

        for (uint32_t i = 0; i < creation.vertexInput.streamCount; ++i)
        {
            const VertexStream &vertexStream = creation.vertexInput.streams[i];
            VkVertexInputRate vertexRate = vertexStream.inputRate == VertexInputRate::PerVertex ? VkVertexInputRate::VK_VERTEX_INPUT_RATE_VERTEX : VkVertexInputRate::VK_VERTEX_INPUT_RATE_INSTANCE;
            vertexBindings[i] = {vertexStream.binding, vertexStream.stride, vertexRate};
        }
        vertexInputInfo.pVertexBindingDescriptions = vertexBindings;
    }
    else
    {
        vertexInputInfo.vertexBindingDescriptionCount = 0;
        vertexInputInfo.pVertexBindingDescriptions = nullptr;
    }

    pipelineInfo.pVertexInputState = &vertexInputInfo;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    pipelineInfo.pInputAssemblyState = &inputAssembly;

    VkPipelineColorBlendAttachmentState colorBlendAttachment[8];
    if (creation.blendState.activeStates)
    {
        for (size_t i = 0; i < creation.blendState.activeStates; ++i)
        {
            const BlendState &blendState = creation.blendState.blendStates[i];
            colorBlendAttachment[i].colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            colorBlendAttachment[i].blendEnable = blendState.blendEnable ? VK_TRUE : VK_FALSE;
            colorBlendAttachment[i].srcColorBlendFactor = blendState.sourceColor;
            colorBlendAttachment[i].dstColorBlendFactor = blendState.destinationColor;
            colorBlendAttachment[i].colorBlendOp = blendState.colorOperation;

            if (blendState.separeteBlend)
            {
                colorBlendAttachment[i].srcAlphaBlendFactor = blendState.sourceAlpha;
                colorBlendAttachment[i].dstAlphaBlendFactor = blendState.destinationAlpha;
                colorBlendAttachment[i].alphaBlendOp = blendState.alphaOperation;
            }
            else
            {
                colorBlendAttachment[i].srcAlphaBlendFactor = blendState.sourceColor;
                colorBlendAttachment[i].dstAlphaBlendFactor = blendState.destinationColor;
                colorBlendAttachment[i].alphaBlendOp = blendState.colorOperation;
            }
        }
    }
    else
    {
        colorBlendAttachment[0] = {};
        colorBlendAttachment[0].blendEnable = VK_FALSE;
        colorBlendAttachment[0].colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    }

    VkPipelineColorBlendStateCreateInfo colorBlending{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.logicOp = VK_LOGIC_OP_COPY;
    colorBlending.attachmentCount = creation.blendState.activeStates ? creation.blendState.activeStates : 1;
    colorBlending.pAttachments = colorBlendAttachment;
    colorBlending.blendConstants[0] = 0.0f;
    colorBlending.blendConstants[1] = 0.0f;
    colorBlending.blendConstants[2] = 0.0f;
    colorBlending.blendConstants[3] = 0.0f;

    pipelineInfo.pColorBlendState = &colorBlending;

    VkPipelineDepthStencilStateCreateInfo depthStencil{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depthStencil.depthWriteEnable = creation.depthStencil.depthWriteEnable ? VK_TRUE : VK_FALSE;
    depthStencil.depthTestEnable = creation.depthStencil.depthEnable ? VK_TRUE : VK_FALSE;
    depthStencil.depthCompareOp = creation.depthStencil.depthCompare;

    pipelineInfo.pDepthStencilState = &depthStencil;

    VkPipelineMultisampleStateCreateInfo multisampling = {};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    multisampling.minSampleShading = 1.0f;
    multisampling.pSampleMask = nullptr;
    multisampling.alphaToCoverageEnable = VK_FALSE;
    multisampling.alphaToOneEnable = VK_FALSE;

    pipelineInfo.pMultisampleState = &multisampling;

    VkPipelineRasterizationStateCreateInfo rasterizer{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = creation.rasterization.cullMode;
    rasterizer.frontFace = creation.rasterization.frontFace;
    rasterizer.depthBiasEnable = VK_FALSE;

    pipelineInfo.pRasterizationState = &rasterizer;

    VkViewport viewport = {};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(m_swapchainWidth);
    viewport.height = static_cast<float>(m_swapchainHeight);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;

    VkRect2D scissor = {};
    scissor.offset = {0, 0};
    scissor.extent = {m_swapchainWidth, m_swapchainHeight};

    VkPipelineViewportStateCreateInfo viewportState{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.renderPass = AccessRenderPass(creation.renderPass)->renderPass;

    VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamicState{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamicState.dynamicStateCount = sizeof(dynamicStates) / (sizeof(dynamicStates)[0]);
    dynamicState.pDynamicStates = dynamicStates;

    pipelineInfo.pDynamicState = &dynamicState;

    vkCreateGraphicsPipelines(m_vulkanDevice, VK_NULL_HANDLE, 1, &pipelineInfo, m_vulkanAllocationCallbacks, &pipeline->pipeline);
    return handle;
}

SamplerHandle GpuDevice::CreateSampler(const SamplerCreation &creation)
{
    SamplerHandle handle = {m_samplers.ObtainResource()};
    if (handle.index == k_invalidIndex)
        return handle;

    Sampler *sampler = AccessSampler(handle);
    sampler->addressU = creation.addressU;
    sampler->addressV = creation.addressV;
    sampler->addressW = creation.addressW;
    sampler->minFilter = creation.minFilter;
    sampler->magFilter = creation.magFilter;
    sampler->mipmapMode = creation.mipmapMode;
    sampler->name = creation.name;

    VkSamplerCreateInfo createInfo{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    createInfo.addressModeU = creation.addressU;
    createInfo.addressModeV = creation.addressV;
    createInfo.addressModeW = creation.addressW;
    createInfo.minFilter = creation.minFilter;
    createInfo.magFilter = creation.magFilter;
    createInfo.mipmapMode = creation.mipmapMode;
    createInfo.anisotropyEnable = 0;
    createInfo.compareEnable = 0;
    createInfo.unnormalizedCoordinates = 0;
    createInfo.borderColor = VkBorderColor::VK_BORDER_COLOR_INT_OPAQUE_WHITE;

    vkCreateSampler(m_vulkanDevice, &createInfo, m_vulkanAllocationCallbacks, &sampler->sampler);
    SetResourceName(VK_OBJECT_TYPE_SAMPLER, reinterpret_cast<uint64_t>(sampler->sampler), creation.name);

    return handle;
}

DescriptorSetLayoutHandle GpuDevice::CreateDescriptorSetLayout(const DescriptorSetLayoutCreation &creation)
{
    DescriptorSetLayoutHandle handle = {m_descriptorSetLayouts.ObtainResource()};
    if (handle.index == k_invalidIndex)
        return handle;

    DescriptorSetLayout *descriptorSetLayout = AccessDescriptorSetLayout(handle);
    descriptorSetLayout->bindingCount = creation.bindingCount;
    descriptorSetLayout->handle = handle;
    descriptorSetLayout->setIndex = creation.setIndex;

    VkDescriptorSetLayoutBinding vkBindings[kMaxDescriptorPerSet];

    for (uint32_t i = 0; i < creation.bindingCount; ++i)
    {
        const DescriptorSetLayoutCreation::Binding &inputBinding = creation.bindings[i];

        DescriptorBinding &binding = descriptorSetLayout->bindings[i];
        binding.start = inputBinding.start == UINT16_MAX ? static_cast<uint16_t>(i) : inputBinding.start;
        binding.type = inputBinding.type;
        binding.name = inputBinding.name;

        VkDescriptorSetLayoutBinding &vkBinding = vkBindings[i];
        vkBinding = {};
        vkBinding.binding = binding.start;
        vkBinding.descriptorType = binding.type;
        vkBinding.descriptorCount = 1;
        vkBinding.stageFlags = VK_SHADER_STAGE_ALL_GRAPHICS;
        vkBinding.pImmutableSamplers = nullptr;
    }

    VkDescriptorSetLayoutCreateInfo layoutInfo = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    layoutInfo.bindingCount = creation.bindingCount;
    layoutInfo.pBindings = vkBindings;

    VkResult result = vkCreateDescriptorSetLayout(m_vulkanDevice, &layoutInfo, m_vulkanAllocationCallbacks, &descriptorSetLayout->layout);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to create descriptor set layout");

    return handle;
}

DescriptorSetHandle GpuDevice::CreateDescriptorSet(const DescriptorSetCreation &creation)
{
    DescriptorSetHandle handle = {m_descriptorSets.ObtainResource()};
    if (handle.index == k_invalidIndex)
        return handle;

    DescriptorSet *descriptorSet = AccessDescriptorSet(handle);
    const DescriptorSetLayout *descriptorSetLayout = AccessDescriptorSetLayout(creation.layout);

    VkDescriptorSetAllocateInfo allocInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    allocInfo.descriptorPool = m_vulkanDescriptorPool;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &descriptorSetLayout->layout;

    VkResult result = vkAllocateDescriptorSets(m_vulkanDevice, &allocInfo, &descriptorSet->set);
    POKE_ASSERT(result == VK_SUCCESS, "Failed to allocate a descriptor set");

    descriptorSet->layout = creation.layout;

    VkWriteDescriptorSet descriptorWrites[kMaxDescriptorPerSet];
    VkDescriptorBufferInfo bufferInfos[kMaxDescriptorPerSet];
    VkDescriptorImageInfo imageInfos[kMaxDescriptorPerSet];

    for (uint32_t i = 0; i < creation.resourceCount; ++i)
    {
        const uint16_t bindingNumber = creation.bindings[i];

        const DescriptorBinding *binding = nullptr;
        for (uint32_t b = 0; b < descriptorSetLayout->bindingCount; ++b)
        {
            if (descriptorSetLayout->bindings[b].start == bindingNumber)
            {
                binding = &descriptorSetLayout->bindings[b];
                break;
            }
        }
        POKE_ASSERT(binding != nullptr, "Binding not found in the descriptor set layout");

        VkWriteDescriptorSet &write = descriptorWrites[i];
        write = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet = descriptorSet->set;
        write.dstBinding = bindingNumber;
        write.dstArrayElement = 0;
        write.descriptorCount = 1;
        write.descriptorType = binding->type;

        switch (binding->type)
        {
        case VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:
        {
            Texture *texture = AccessTexture({creation.resources[i]});
            SamplerHandle samplerHandle = IsValid(creation.samplers[i]) ? creation.samplers[i] : m_defaultSampler;

            imageInfos[i].sampler = AccessSampler(samplerHandle)->sampler;
            imageInfos[i].imageView = texture->view;
            imageInfos[i].imageLayout = TextureFormat::HasDepthOrStencil(texture->format) ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            write.pImageInfo = &imageInfos[i];
            break;
        }

        case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
        {
            Buffer *buffer = AccessBuffer({creation.resources[i]});

            bufferInfos[i].buffer = buffer->buffer;
            bufferInfos[i].offset = 0;
            bufferInfos[i].range = buffer->size;

            write.pBufferInfo = &bufferInfos[i];

            break;
        }

        default:
        {
            POKE_ASSERT(false, "Descriptor type not supported");
            break;
        }
        }
    }

    vkUpdateDescriptorSets(m_vulkanDevice, creation.resourceCount, descriptorWrites, 0, nullptr);

    return handle;
}

RenderPassHandle GpuDevice::CreateRenderPass(const RenderPassCreation &creation)
{
    return RenderPassHandle();
}

ShaderStateHandle GpuDevice::CreateShaderState(const ShaderStateCreation &creation)
{
    return ShaderStateHandle();
}

void GpuDevice::DestroyBuffer(BufferHandle buffer)
{
    if (buffer.index < m_buffers.m_poolSize)
        m_resourceDeletionQueue.push_back({ResourceDeletionType::Buffer, buffer.index, m_currentFrame});
    else
        POKE_CORE_ERROR("[GpuDevice] Invalid buffer handle {0} for destruction", buffer.index);
}

void GpuDevice::DestroyTexture(TextureHandle texture)
{
    if (texture.index < m_textures.m_poolSize)
        m_resourceDeletionQueue.push_back({ResourceDeletionType::Texture, texture.index, m_currentFrame});
    else
        POKE_CORE_ERROR("[GpuDevice] Invalid texture handle {0} for destruction", texture.index);
}

void GpuDevice::DestroyPipeline(PipelineHandle pipeline)
{
    if (pipeline.index < m_pipelines.m_poolSize)
    {
        m_resourceDeletionQueue.push_back({ResourceDeletionType::Pipeline, pipeline.index, m_currentFrame});
        Pipeline *vPipeline = AccessPipeline(pipeline);
        DestroyShaderState(vPipeline->shaderState);
    }
    else
        POKE_CORE_ERROR("[GpuDevice] Invalid pipeline handle {0} for destruction", pipeline.index);
}

void GpuDevice::DestroyShaderState(ShaderStateHandle shaderState)
{
    if (shaderState.index < m_shaders.m_poolSize)
        m_resourceDeletionQueue.push_back({ResourceDeletionType::ShaderState, shaderState.index, m_currentFrame});
    else
        POKE_CORE_ERROR("[GpuDevice] Invalid shader state handle {0} for destruction", shaderState.index);
}

void GpuDevice::DestroySampler(SamplerHandle sampler)
{
    if (sampler.index < m_samplers.m_poolSize)
        m_resourceDeletionQueue.push_back({ResourceDeletionType::Sampler, sampler.index, m_currentFrame});
    else
        POKE_CORE_ERROR("[GpuDevice] Invalid sampler handle {0} for destruction", sampler.index);
}

void GpuDevice::DestroyDescriptorSetLayout(DescriptorSetLayoutHandle descriptorSetLayout)
{
    if (descriptorSetLayout.index < m_descriptorSetLayouts.m_poolSize)
        m_resourceDeletionQueue.push_back({ResourceDeletionType::DescriptorSetLayout, descriptorSetLayout.index, m_currentFrame});
    else
        POKE_CORE_ERROR("[GpuDevice] Invalid descriptor set layout handle {0} for destruction", descriptorSetLayout.index);
}

void GpuDevice::DestroyDescriptorSet(DescriptorSetHandle descriptorSet)
{
    if (descriptorSet.index < m_descriptorSets.m_poolSize)
        m_resourceDeletionQueue.push_back({ResourceDeletionType::DescriptorSet, descriptorSet.index, m_currentFrame});
    else
        POKE_CORE_ERROR("[GpuDevice] Invalid descriptor set handle {0} for destruction", descriptorSet.index);
}

void GpuDevice::DestroyRenderPass(RenderPassHandle renderPass)
{
    if (renderPass.index < m_renderPasses.m_poolSize)
        m_resourceDeletionQueue.push_back({ResourceDeletionType::RenderPass, renderPass.index, m_currentFrame});
    else
        POKE_CORE_ERROR("[GpuDevice] Invalid render pass handle {0} for destruction", renderPass.index);
}

Texture *GpuDevice::AccessTexture(TextureHandle handle)
{
    return reinterpret_cast<Texture *>(m_textures.AccessResource(handle.index));
}

const Texture *GpuDevice::AccessTexture(TextureHandle handle) const
{
    return reinterpret_cast<const Texture *>(m_textures.AccessResource(handle.index));
}

Buffer *GpuDevice::AccessBuffer(BufferHandle handle)
{
    return reinterpret_cast<Buffer *>(m_buffers.AccessResource(handle.index));
}

const Buffer *GpuDevice::AccessBuffer(BufferHandle handle) const
{
    return reinterpret_cast<const Buffer *>(m_buffers.AccessResource(handle.index));
}

Pipeline *GpuDevice::AccessPipeline(PipelineHandle handle)
{
    return reinterpret_cast<Pipeline *>(m_pipelines.AccessResource(handle.index));
}

const Pipeline *GpuDevice::AccessPipeline(PipelineHandle handle) const
{
    return reinterpret_cast<const Pipeline *>(m_pipelines.AccessResource(handle.index));
}

ShaderState *GpuDevice::AccessShaderState(ShaderStateHandle handle)
{
    return reinterpret_cast<ShaderState *>(m_shaders.AccessResource(handle.index));
}

const ShaderState *GpuDevice::AccessShaderState(ShaderStateHandle handle) const
{
    return reinterpret_cast<const ShaderState *>(m_shaders.AccessResource(handle.index));
}

Sampler *GpuDevice::AccessSampler(SamplerHandle handle)
{
    return reinterpret_cast<Sampler *>(m_samplers.AccessResource(handle.index));
}

const Sampler *GpuDevice::AccessSampler(SamplerHandle handle) const
{
    return reinterpret_cast<const Sampler *>(m_samplers.AccessResource(handle.index));
}

DescriptorSetLayout *GpuDevice::AccessDescriptorSetLayout(DescriptorSetLayoutHandle handle)
{
    return reinterpret_cast<DescriptorSetLayout *>(m_descriptorSetLayouts.AccessResource(handle.index));
}

const DescriptorSetLayout *GpuDevice::AccessDescriptorSetLayout(DescriptorSetLayoutHandle handle) const
{
    return reinterpret_cast<const DescriptorSetLayout *>(m_descriptorSetLayouts.AccessResource(handle.index));
}

DescriptorSet *GpuDevice::AccessDescriptorSet(DescriptorSetHandle handle)
{
    return reinterpret_cast<DescriptorSet *>(m_descriptorSets.AccessResource(handle.index));
}

const DescriptorSet *GpuDevice::AccessDescriptorSet(DescriptorSetHandle handle) const
{
    return reinterpret_cast<const DescriptorSet *>(m_descriptorSets.AccessResource(handle.index));
}

RenderPass *GpuDevice::AccessRenderPass(RenderPassHandle handle)
{
    return reinterpret_cast<RenderPass *>(m_renderPasses.AccessResource(handle.index));
}

const RenderPass *GpuDevice::AccessRenderPass(RenderPassHandle handle) const
{
    return reinterpret_cast<const RenderPass *>(m_renderPasses.AccessResource(handle.index));
}

void GpuDevice::PushMarker(VkCommandBuffer commandBuffer, const char *name)
{
    VkDebugUtilsLabelEXT label = {VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT};
    label.pLabelName = name;
    label.color[0] = 1.0f;
    label.color[1] = 1.0f;
    label.color[2] = 1.0f;
    label.color[3] = 1.0f;
    pfnCmdBeginDebugUtilsLabelEXT(commandBuffer, &label);
}

void GpuDevice::PopMarker(VkCommandBuffer commandBuffer)
{
    pfnCmdEndDebugUtilsLabelEXT(commandBuffer);
}

void GpuDevice::DestroyBufferInstant(ResourceHandle buffer)
{
    Buffer *vBuffer = reinterpret_cast<Buffer *>(m_buffers.AccessResource(buffer));
    if (vBuffer)
        vmaDestroyBuffer(m_vmaAllocator, vBuffer->buffer, vBuffer->allocation);
    m_buffers.ReleaseResource(buffer);
}

void GpuDevice::DestroyTextureInstant(ResourceHandle texture)
{
    Texture *vTexture = reinterpret_cast<Texture *>(m_textures.AccessResource(texture));
    if (vTexture)
    {
        vkDestroyImageView(m_vulkanDevice, vTexture->view, m_vulkanAllocationCallbacks);
        vmaDestroyImage(m_vmaAllocator, vTexture->image, vTexture->allocation);
    }
    m_textures.ReleaseResource(texture);
}

void GpuDevice::DestroyPipelineInstant(ResourceHandle pipeline)
{
    Pipeline *vPipeline = reinterpret_cast<Pipeline *>(m_pipelines.AccessResource(pipeline));
    if (vPipeline)
    {
        vkDestroyPipeline(m_vulkanDevice, vPipeline->pipeline, m_vulkanAllocationCallbacks);
        vkDestroyPipelineLayout(m_vulkanDevice, vPipeline->pipelineLayout, m_vulkanAllocationCallbacks);
    }
    m_pipelines.ReleaseResource(pipeline);
}

void GpuDevice::DestroyRenderPassInstant(ResourceHandle renderPass)
{
    RenderPass *vRenderPass = reinterpret_cast<RenderPass *>(m_renderPasses.AccessResource(renderPass));
    if (vRenderPass)
    {
        if (vRenderPass->renderTargetCount)
            vkDestroyRenderPass(m_vulkanDevice, vRenderPass->renderPass, m_vulkanAllocationCallbacks);
    }
    m_renderPasses.ReleaseResource(renderPass);
}

void GpuDevice::DestroyShaderStateInstant(ResourceHandle shaderState)
{
    ShaderState *vShaderState = reinterpret_cast<ShaderState *>(m_shaders.AccessResource(shaderState));
    if (vShaderState)
    {
        for (uint32_t i = 0; i < vShaderState->activeShaders; ++i)
            vkDestroyShaderModule(m_vulkanDevice, vShaderState->stageInfos[i].module, m_vulkanAllocationCallbacks);
    }
    m_shaders.ReleaseResource(shaderState);
}

void GpuDevice::DestroyDescriptorSetLayoutInstant(ResourceHandle descriptorSetLayout)
{
    DescriptorSetLayout *vDescriptorSetLayout = reinterpret_cast<DescriptorSetLayout *>(m_descriptorSetLayouts.AccessResource(descriptorSetLayout));
    if (vDescriptorSetLayout)
    {
        vkDestroyDescriptorSetLayout(m_vulkanDevice, vDescriptorSetLayout->layout, m_vulkanAllocationCallbacks);
    }
    m_descriptorSetLayouts.ReleaseResource(descriptorSetLayout);
}

void GpuDevice::DestroyDescriptorSetInstant(ResourceHandle descriptorSet)
{
    DescriptorSet *vDescriptorSet = reinterpret_cast<DescriptorSet *>(m_descriptorSets.AccessResource(descriptorSet));
    if (vDescriptorSet)
    {
        vkFreeDescriptorSets(m_vulkanDevice, m_vulkanDescriptorPool, 1, &vDescriptorSet->set);
    }
    m_descriptorSets.ReleaseResource(descriptorSet);
}

void GpuDevice::DestroySamplerInstant(ResourceHandle sampler)
{
    Sampler *vSampler = reinterpret_cast<Sampler *>(m_samplers.AccessResource(sampler));
    if (vSampler)
        vkDestroySampler(m_vulkanDevice, vSampler->sampler, m_vulkanAllocationCallbacks);
    m_samplers.ReleaseResource(sampler);
}

void GpuDevice::AdvanceFrameCounters()
{
    m_currentFrame = (m_currentFrame + 1) % kMaxFramesInFlight;
}

void GpuDevice::QueueDeletion(ResourceDeletionType::Enum type, ResourceHandle handle)
{
    if (!IsValid(handle))
        return;

    m_resourceDeletionQueue.push_back({type, handle, m_currentFrame});
}

void GpuDevice::ProcessDeferredDeletions(uint32_t frameIndex)
{
    int32_t size = static_cast<int32_t>(m_resourceDeletionQueue.size()) - 1;

    for (int32_t i = size; i >= 0; --i)
    {
        const ResourceUpdate &deletion = m_resourceDeletionQueue[i];
        if (deletion.currentFrame != frameIndex)
            continue;

        DestroyResourceInstant(deletion.type, deletion.handle);

        m_resourceDeletionQueue[i] = m_resourceDeletionQueue.back();
        m_resourceDeletionQueue.pop_back();
    }
}

void GpuDevice::DestroyResourceInstant(ResourceDeletionType::Enum type, ResourceHandle handle)
{
    switch (type)
    {
    case ResourceDeletionType::Buffer:
        DestroyBufferInstant(handle);
        break;
    case ResourceDeletionType::Texture:
        DestroyTextureInstant(handle);
        break;
    case ResourceDeletionType::Pipeline:
        DestroyPipelineInstant(handle);
        break;
    case ResourceDeletionType::Sampler:
        DestroySamplerInstant(handle);
        break;
    case ResourceDeletionType::DescriptorSetLayout:
        DestroyDescriptorSetLayoutInstant(handle);
        break;
    case ResourceDeletionType::DescriptorSet:
        DestroyDescriptorSetInstant(handle);
        break;
    case ResourceDeletionType::RenderPass:
        DestroyRenderPassInstant(handle);
        break;
    case ResourceDeletionType::ShaderState:
        DestroyShaderStateInstant(handle);
        break;
    default: POKE_ASSERT(false, "Unknown resource type in the deletion queue"); break;
    }
}

void GpuDevice::SetResourceName(VkObjectType objectType, uint64_t objectHandle, const char *name)
{
    if (!m_debugUtilsExtensionPresent || name == nullptr)
        return;

    VkDebugUtilsObjectNameInfoEXT nameInfo = {VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT};
    nameInfo.objectType = objectType;
    nameInfo.objectHandle = objectHandle;
    nameInfo.pObjectName = name;
    pfnSetDebugUtilsObjectNameEXT(m_vulkanDevice, &nameInfo);
}

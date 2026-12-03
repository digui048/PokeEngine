#include "CommandBufferRing.h"
#include "Poke/Core/Assert.h"
#include "../Core/GpuDevice.h"

using namespace Poke;

void CommandBufferRing::Init(GpuDevice *gpu)
{
    m_gpu = gpu;

    for (uint32_t i = 0; i < kMaxFramesInFlight; ++i)
    {
        VkCommandPoolCreateInfo cmdPoolInfo = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        cmdPoolInfo.queueFamilyIndex = m_gpu->GetVulkanQueueFamily();
        cmdPoolInfo.flags = 0;

        VkResult result;
        result = vkCreateCommandPool(m_gpu->GetVulkanDevice(), &cmdPoolInfo, m_gpu->GetVulkanAllocationCallbacks(), &m_vulkanCommandPools[i]);
        POKE_ASSERT(result == VK_SUCCESS, "Failed to create command pool");

        VkCommandBufferAllocateInfo cmd = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        cmd.commandPool = m_vulkanCommandPools[i];
        cmd.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        cmd.commandBufferCount = 1;

        result = vkAllocateCommandBuffers(m_gpu->GetVulkanDevice(), &cmd, &m_commandBuffers[i].m_commandBuffer);
        POKE_ASSERT(result == VK_SUCCESS, "Failed to allocate command buffers");

        m_commandBuffers[i].m_device = m_gpu;
    }
}

void CommandBufferRing::Shutdown()
{
    for (uint32_t i = 0; i < kMaxFramesInFlight; ++i)
        vkDestroyCommandPool(m_gpu->GetVulkanDevice(), m_vulkanCommandPools[i], m_gpu->GetVulkanAllocationCallbacks());
}

void CommandBufferRing::ResetPool(uint32_t frameIndex)
{
    vkResetCommandPool(m_gpu->GetVulkanDevice(), m_vulkanCommandPools[frameIndex], 0);
}

CommandBuffer *CommandBufferRing::GetCommandBuffer(uint32_t frameIndex)
{
    return &m_commandBuffers[frameIndex];
}
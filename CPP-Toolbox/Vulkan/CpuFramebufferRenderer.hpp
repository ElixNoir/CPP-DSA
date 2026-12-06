#pragma once

#include <vulkan/vulkan.h>
#include <array>
#include <cstdint>
#include <span>

#include "Primitives/VulkanBuffer.hpp"
#include "VulkanContext.hpp"
#include "VulkanRenderTarget.hpp"

namespace Renderer {
    struct VulkanContext;

    template <size_t kFramesInFlight = 2>
    class CpuFramebufferRenderer {
    public:

#pragma region Definitions

        struct FrameSlot {

            VkCommandPool cmd_pool{ VK_NULL_HANDLE };
            VkCommandBuffer cmd{ VK_NULL_HANDLE };
            VkSemaphore image_available{ VK_NULL_HANDLE };
            VkSemaphore render_finished{ VK_NULL_HANDLE };
            VkFence in_flight{ VK_NULL_HANDLE };
            VulkanBuffer pixel_staging{};

        };

#pragma endregion

    protected:

#pragma region Properties

        VkDevice m_device{ VK_NULL_HANDLE };
        VkQueue m_graphics_queue{ VK_NULL_HANDLE };
        VkQueue m_present_queue{ VK_NULL_HANDLE };

        std::array<FrameSlot, kFramesInFlight> m_frames{};
        std::uint32_t m_frame_index{ 0 };
        std::uint32_t m_acquired_image{ 0 };
        std::uint32_t m_max_pixels{ 0 };

#pragma endregion

    public:

#pragma region Constructors

        CpuFramebufferRenderer() = default;

#pragma endregion

#pragma region Destructors

        ~CpuFramebufferRenderer() noexcept { destroy(); }

        void destroy() noexcept {
            if (m_device != VK_NULL_HANDLE) {
                vkDeviceWaitIdle(m_device);
                for (auto& frame : m_frames) {
                    frame.pixel_staging.destroy();
                    if (frame.in_flight != VK_NULL_HANDLE) vkDestroyFence(m_device, frame.in_flight, nullptr);
                    if (frame.render_finished != VK_NULL_HANDLE) vkDestroySemaphore(m_device, frame.render_finished, nullptr);
                    if (frame.image_available != VK_NULL_HANDLE) vkDestroySemaphore(m_device, frame.image_available, nullptr);
                    if (frame.cmd_pool != VK_NULL_HANDLE) vkDestroyCommandPool(m_device, frame.cmd_pool, nullptr);
                    frame = FrameSlot{};
                }
            }

            m_device = VK_NULL_HANDLE;
            m_graphics_queue = VK_NULL_HANDLE;
            m_present_queue = VK_NULL_HANDLE;
            m_frame_index = 0;
            m_max_pixels = 0;
        }

#pragma endregion

#pragma region Methods

        // Returns a writable CPU pixel span (width * height) for the current frame
        [[nodiscard]] std::span<std::uint32_t> begin_frame(RenderSurfaceTarget& target) noexcept {
            const auto [width, height] = target.extent();
            const std::uint32_t pixel_count = width * height;
            if (pixel_count == 0 || pixel_count > m_max_pixels) return {};

            FrameSlot& frame = m_frames[m_frame_index];
            if (vkWaitForFences(m_device, 1, &frame.in_flight, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
                return {};
            }

            const VkResult acq = vkAcquireNextImageKHR(
                m_device, target.swapchain().handle(), UINT64_MAX, frame.image_available, VK_NULL_HANDLE, &m_acquired_image
            );

            if (acq == VK_ERROR_OUT_OF_DATE_KHR) {
                (void)target.resize(width, height);
                return {};
            }
            if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR) {
                return {};
            }

            vkResetFences(m_device, 1, &frame.in_flight);

            auto* pixels = reinterpret_cast<std::uint32_t*>(frame.pixel_staging.mapped_ptr());
            return std::span<std::uint32_t>{ pixels, pixel_count };
        }

        // Copies the CPU pixel buffer into the swapchain image and presents
        [[nodiscard]] bool end_frame(RenderSurfaceTarget& target) noexcept {
            FrameSlot& frame = m_frames[m_frame_index];
            const auto [width, height] = target.extent();
            VkImage destinationImage = target.swapchain().image(m_acquired_image);

            vkResetCommandBuffer(frame.cmd, 0);
            VkCommandBufferBeginInfo begin_info{
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
            };
            if (vkBeginCommandBuffer(frame.cmd, &begin_info) != VK_SUCCESS) return false;

            // 1. Transition Swapchain Image: UNDEFINED -> TRANSFER_DST_OPTIMAL
            VkImageMemoryBarrier2 toTransfer{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                .srcAccessMask = VK_ACCESS_2_NONE,
                .dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = destinationImage,
                .subresourceRange = {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .baseMipLevel = 0,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1
                }
            };

            VkDependencyInfo dependencyInfoTransfer{
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .imageMemoryBarrierCount = 1,
                .pImageMemoryBarriers = &toTransfer
            };
            vkCmdPipelineBarrier2(frame.cmd, &dependencyInfoTransfer);

            // 2. Copy CPU Pixel Buffer -> Swapchain Image
            VkBufferImageCopy2 copy_region{
                .sType = VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2,
                .bufferOffset = 0,
                .bufferRowLength = 0,
                .bufferImageHeight = 0,
                .imageSubresource = {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = 0,
                    .baseArrayLayer = 0,
                    .layerCount = 1
                },
                .imageOffset = { .x = 0, .y = 0, .z = 0 },
                .imageExtent = { .width = width, .height = height, .depth = 1 }
            };

            VkCopyBufferToImageInfo2 copyInfo{
                .sType = VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2,
                .srcBuffer = frame.pixel_staging.handle(),
                .dstImage = destinationImage,
                .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                .regionCount = 1,
                .pRegions = &copy_region
            };
            vkCmdCopyBufferToImage2(frame.cmd, &copyInfo);

            // 3. Transition Swapchain Image: TRANSFER_DST_OPTIMAL -> PRESENT_SRC_KHR
            VkImageMemoryBarrier2 toPresent{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                .dstStageMask = VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT,
                .dstAccessMask = VK_ACCESS_2_NONE,
                .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                .newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = destinationImage,
                .subresourceRange = {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .baseMipLevel = 0,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1
                }
            };

            VkDependencyInfo dependencyInfoPresent{
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .imageMemoryBarrierCount = 1,
                .pImageMemoryBarriers = &toPresent
            };
            vkCmdPipelineBarrier2(frame.cmd, &dependencyInfoPresent);

            if (vkEndCommandBuffer(frame.cmd) != VK_SUCCESS)
                return false;

            VkSemaphoreSubmitInfo waitSemaphore{
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                .semaphore = frame.image_available,
                .stageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT
            };
            VkCommandBufferSubmitInfo cmdInfo{
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
                .commandBuffer = frame.cmd
            };
            VkSemaphoreSubmitInfo signalSemaphore{
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                .semaphore = frame.render_finished,
                .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT
            };
            VkSubmitInfo2 submitInfo{
                .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
                .waitSemaphoreInfoCount = 1,
                .pWaitSemaphoreInfos = &waitSemaphore,
                .commandBufferInfoCount = 1,
                .pCommandBufferInfos = &cmdInfo,
                .signalSemaphoreInfoCount = 1,
                .pSignalSemaphoreInfos = &signalSemaphore
            };
            if (vkQueueSubmit2(m_graphics_queue, 1, &submitInfo, frame.in_flight) != VK_SUCCESS)
                return false;

            VkSwapchainKHR swapchainHandle = target.swapchain().handle();
            VkPresentInfoKHR present_info{
                .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                .waitSemaphoreCount = 1,
                .pWaitSemaphores = &frame.render_finished,
                .swapchainCount = 1,
                .pSwapchains = &swapchainHandle,
                .pImageIndices = &m_acquired_image
            };

            const VkResult pres = vkQueuePresentKHR(m_present_queue, &present_info);
            m_frame_index = (m_frame_index + 1) % kFramesInFlight;
            if (pres == VK_ERROR_OUT_OF_DATE_KHR || pres == VK_SUBOPTIMAL_KHR)
                (void)target.resize(width, height);

            return pres == VK_SUCCESS || pres == VK_SUBOPTIMAL_KHR;
        }

        [[nodiscard]] bool initialize(
            VulkanContext& ctx,
            RenderSurfaceTarget& target,
            const uint32_t max_width = 3840,
            const uint32_t max_height = 2160
        ) noexcept {
            destroy();

            m_device = ctx.device.handle();
            m_graphics_queue = ctx.device.queues().graphics;
            m_present_queue = ctx.device.queues().present;
            m_max_pixels = max_width * max_height;

            const auto graphicsFamily = ctx.device.gpu_info().queues().graphics;
            if (!graphicsFamily.has_value())
                return false;

            VkCommandPoolCreateInfo poolInfo{
                .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
                .queueFamilyIndex = *graphicsFamily
            };
            constexpr VkSemaphoreCreateInfo semInfo{ .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
            constexpr VkFenceCreateInfo fenceInfo{
                .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                .flags = VK_FENCE_CREATE_SIGNALED_BIT
            };
            const VkDeviceSize bufferBytes = static_cast<VkDeviceSize>(m_max_pixels) * sizeof(uint32_t);
            for (auto& frame : m_frames) {
                if (vkCreateCommandPool(m_device, &poolInfo, nullptr, &frame.cmd_pool) != VK_SUCCESS) {
                    destroy();
                    return false;
                }

                VkCommandBufferAllocateInfo alloc_info{
                    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                    .commandPool = frame.cmd_pool,
                    .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                    .commandBufferCount = 1
                };

                if (vkAllocateCommandBuffers(m_device, &alloc_info, &frame.cmd) != VK_SUCCESS ||
                    vkCreateSemaphore(m_device, &semInfo, nullptr, &frame.image_available) != VK_SUCCESS ||
                    vkCreateSemaphore(m_device, &semInfo, nullptr, &frame.render_finished) != VK_SUCCESS ||
                    vkCreateFence(m_device, &fenceInfo, nullptr, &frame.in_flight) != VK_SUCCESS ||
                    !frame.pixel_staging.init(ctx.device, ctx.host_slab, bufferBytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT)) {
                    destroy();
                    return false;
                }
            }

            return true;
        }

#pragma endregion

    };

}
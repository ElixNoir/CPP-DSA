#pragma once

#include "Primitives/VulkanDevice.hpp"
#include "Primitives/VulkanSwapchain.hpp"

#include <vulkan/vulkan.h>
#include <array>
#include <cstdint>

namespace Renderer {

    template <size_t kFramesInFlight_ = 2>
    class VulkanFrameContext {
    public:

#pragma region Definitions

        enum class FrameStatus : std::uint8_t {

            Ready,
            OutOfDate,
            Error

        };

        struct FrameData {

            VkCommandPool cmd_pool{ VK_NULL_HANDLE };
            VkCommandBuffer cmd_buffer{ VK_NULL_HANDLE };
            VkSemaphore image_available{ VK_NULL_HANDLE };
            VkSemaphore render_finished{ VK_NULL_HANDLE };
            VkFence in_flight{ VK_NULL_HANDLE };

        };

#pragma endregion

        constexpr static size_t kFramesInFlight = kFramesInFlight_;

    protected:

#pragma region Properties

        VkDevice m_device{ VK_NULL_HANDLE };
        VkQueue m_graphics_queue{ VK_NULL_HANDLE };
        VkQueue m_present_queue{ VK_NULL_HANDLE };

        std::array<FrameData, kFramesInFlight> m_frames{};
        std::uint32_t m_frame_index{ 0 };
        std::uint32_t m_acquired_image_index{ 0 };

#pragma endregion]

    public:

#pragma region Constructors

        VulkanFrameContext() noexcept = default;

        VulkanFrameContext(const VulkanFrameContext&) = delete;
        VulkanFrameContext& operator=(const VulkanFrameContext&) = delete;

#pragma endregion

#pragma region Destructors

        ~VulkanFrameContext() noexcept {
            destroy();
        }

        void destroy() noexcept {
            if (m_device != VK_NULL_HANDLE) {
                vkDeviceWaitIdle(m_device);
                for (auto& frame : m_frames) {
                    if (frame.in_flight != VK_NULL_HANDLE) vkDestroyFence(m_device, frame.in_flight, nullptr);
                    if (frame.render_finished != VK_NULL_HANDLE) vkDestroySemaphore(m_device, frame.render_finished, nullptr);
                    if (frame.image_available != VK_NULL_HANDLE) vkDestroySemaphore(m_device, frame.image_available, nullptr);
                    if (frame.cmd_pool != VK_NULL_HANDLE) vkDestroyCommandPool(m_device, frame.cmd_pool, nullptr);
                    frame = FrameData{};
                }
            }

            m_device = VK_NULL_HANDLE;
            m_graphics_queue = VK_NULL_HANDLE;
            m_present_queue = VK_NULL_HANDLE;
            m_frame_index = 0;
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr std::uint32_t current_frame_index() const noexcept { return m_frame_index; }

#pragma endregion

        // Waits for fence, acquires swapchain image, transitions layout, and calls vkCmdBeginRendering
        [[nodiscard]] FrameStatus begin_frame(
            const VulkanSwapchain& swapchain,
            const VkClearColorValue clear_color,
            VkCommandBuffer& out_cmd
        ) noexcept {
            const FrameData& frame = m_frames[m_frame_index];

            if (vkWaitForFences(m_device, 1, &frame.in_flight, VK_TRUE, UINT64_MAX) != VK_SUCCESS)
                return FrameStatus::Error;

            const VkResult acquire_res = vkAcquireNextImageKHR(
                m_device, swapchain.handle(), UINT64_MAX, frame.image_available, VK_NULL_HANDLE, &m_acquired_image_index
            );

            if (acquire_res == VK_ERROR_OUT_OF_DATE_KHR)
                return FrameStatus::OutOfDate;
            if (acquire_res != VK_SUCCESS && acquire_res != VK_SUBOPTIMAL_KHR)
                return FrameStatus::Error;

            vkResetFences(m_device, 1, &frame.in_flight);
            vkResetCommandBuffer(frame.cmd_buffer, 0);

            VkCommandBufferBeginInfo begin_info{
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
            };

            if (vkBeginCommandBuffer(frame.cmd_buffer, &begin_info) != VK_SUCCESS)
                return FrameStatus::Error;

            VkImage targetImage = swapchain.image(m_acquired_image_index);
            VkImageView targetView = swapchain.image_view(m_acquired_image_index);
            const VkExtent2D extent = swapchain.extent();

            // 1. Transition Swapchain Image: UNDEFINED -> COLOR_ATTACHMENT_OPTIMAL
            VkImageMemoryBarrier2 to_color{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                .srcAccessMask = VK_ACCESS_2_NONE,
                .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                .dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = targetImage,
                .subresourceRange = {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .baseMipLevel = 0,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1
                }
            };

            const VkDependencyInfo dependencyInfo{
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .imageMemoryBarrierCount = 1,
                .pImageMemoryBarriers = &to_color
            };
            vkCmdPipelineBarrier2(frame.cmd_buffer, &dependencyInfo);

            // 2. Begin Vulkan 1.3 Dynamic Rendering
            VkRenderingAttachmentInfo color_attachment{
                .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                .imageView = targetView,
                .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .clearValue = { .color = clear_color }
            };

            const VkRenderingInfo renderingInfo{
                .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
                .renderArea = { .offset = { .x = 0, .y = 0 }, .extent = extent },
                .layerCount = 1,
                .colorAttachmentCount = 1,
                .pColorAttachments = &color_attachment
            };

            vkCmdBeginRendering(frame.cmd_buffer, &renderingInfo);

            // 3. Set Dynamic Viewport & Scissor
            const VkViewport viewport{
                .x = 0.0f,
                .y = 0.0f,
                .width = static_cast<float>(extent.width),
                .height = static_cast<float>(extent.height),
                .minDepth = 0.0f,
                .maxDepth = 1.0f
            };
            vkCmdSetViewport(frame.cmd_buffer, 0, 1, &viewport);

            const VkRect2D scissor{
                .offset = { .x = 0, .y = 0 },
                .extent = extent
            };
            vkCmdSetScissor(frame.cmd_buffer, 0, 1, &scissor);

            out_cmd = frame.cmd_buffer;
            return FrameStatus::Ready;
        }

        // Calls vkCmdEndRendering, transitions to PRESENT_SRC_KHR, submits to graphics queue, and presents
        [[nodiscard]] FrameStatus end_frame(const VulkanSwapchain& swapchain) noexcept {
            const FrameData& frame = m_frames[m_frame_index];

            vkCmdEndRendering(frame.cmd_buffer);

            // Transition Swapchain Image: COLOR_ATTACHMENT_OPTIMAL -> PRESENT_SRC_KHR
            VkImageMemoryBarrier2 to_present{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                .srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                .dstStageMask = VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT,
                .dstAccessMask = VK_ACCESS_2_NONE,
                .oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = swapchain.image(m_acquired_image_index),
                .subresourceRange = {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .baseMipLevel = 0,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1
                }
            };

            const VkDependencyInfo dependencyInfo{
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .imageMemoryBarrierCount = 1,
                .pImageMemoryBarriers = &to_present
            };
            vkCmdPipelineBarrier2(frame.cmd_buffer, &dependencyInfo);

            if (vkEndCommandBuffer(frame.cmd_buffer) != VK_SUCCESS)
                return FrameStatus::Error;

            VkSemaphoreSubmitInfo waitSemaphoreInfo{
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                .semaphore = frame.image_available,
                .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT
            };
            VkCommandBufferSubmitInfo commandInfo{
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
                .commandBuffer = frame.cmd_buffer
            };
            VkSemaphoreSubmitInfo signalSemaphoreInfo{
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                .semaphore = frame.render_finished,
                .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT
            };
            const VkSubmitInfo2 submitInfo{
                .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
                .waitSemaphoreInfoCount = 1,
                .pWaitSemaphoreInfos = &waitSemaphoreInfo,
                .commandBufferInfoCount = 1,
                .pCommandBufferInfos = &commandInfo,
                .signalSemaphoreInfoCount = 1,
                .pSignalSemaphoreInfos = &signalSemaphoreInfo
            };

            if (vkQueueSubmit2(m_graphics_queue, 1, &submitInfo, frame.in_flight) != VK_SUCCESS)
                return FrameStatus::Error;

            VkSwapchainKHR swapchainHandle = swapchain.handle();
            const VkPresentInfoKHR presentInfo{
                .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                .waitSemaphoreCount = 1,
                .pWaitSemaphores = &frame.render_finished,
                .swapchainCount = 1,
                .pSwapchains = &swapchainHandle,
                .pImageIndices = &m_acquired_image_index
            };

            const VkResult present_res = vkQueuePresentKHR(m_present_queue, &presentInfo);
            m_frame_index = (m_frame_index + 1) % kFramesInFlight;
            if (present_res == VK_ERROR_OUT_OF_DATE_KHR || present_res == VK_SUBOPTIMAL_KHR)
                return FrameStatus::OutOfDate;

            return (present_res == VK_SUCCESS) ? FrameStatus::Ready : FrameStatus::Error;
        }

        [[nodiscard]] bool initialize(const VulkanDevice& device) noexcept {
            destroy();

            m_device = device.handle();
            m_graphics_queue = device.queues().graphics;
            m_present_queue = device.queues().present;

            const auto graphics_family = device.gpu_info().queues().graphics;
            if (!graphics_family.has_value())
                return false;

            VkCommandPoolCreateInfo poolInfo{
                .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
                .queueFamilyIndex = *graphics_family
            };
            constexpr VkSemaphoreCreateInfo semaphoreCreateInfo{
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
            };
            constexpr VkFenceCreateInfo fenceInfo{
                .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                .flags = VK_FENCE_CREATE_SIGNALED_BIT // Start signaled so frame 0 does not block
            };
            for (auto& frame : m_frames) {
                if (vkCreateCommandPool(m_device, &poolInfo, nullptr, &frame.cmd_pool) != VK_SUCCESS) {
                    destroy();
                    return false;
                }

                VkCommandBufferAllocateInfo allocateInfo{
                    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                    .commandPool = frame.cmd_pool,
                    .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                    .commandBufferCount = 1
                };
                if (vkAllocateCommandBuffers(m_device, &allocateInfo, &frame.cmd_buffer) != VK_SUCCESS ||
                    vkCreateSemaphore(m_device, &semaphoreCreateInfo, nullptr, &frame.image_available) != VK_SUCCESS ||
                    vkCreateSemaphore(m_device, &semaphoreCreateInfo, nullptr, &frame.render_finished) != VK_SUCCESS ||
                    vkCreateFence(m_device, &fenceInfo, nullptr, &frame.in_flight) != VK_SUCCESS
                ) {
                    destroy();
                    return false;
                }
            }

            return true;
        }

#pragma endregion

    };

}
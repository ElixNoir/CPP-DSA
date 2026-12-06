#pragma once

#include "VulkanBuffer.hpp"
#include "VulkanDevice.hpp"
#include "VulkanImage.hpp"
#include "VulkanMemorySlab.hpp"
#include <vulkan/vulkan.h>
#include <cstddef>
#include <span>

namespace Renderer {

    class VulkanTransferContext {
    protected:

#pragma region Properties

        VkDevice m_device{ VK_NULL_HANDLE };
        VkQueue m_queue{ VK_NULL_HANDLE };
        VkCommandPool m_cmd_pool{ VK_NULL_HANDLE };
        VkCommandBuffer m_cmd_buffer{ VK_NULL_HANDLE };
        VkFence m_fence{ VK_NULL_HANDLE };
        VulkanBuffer m_staging_buffer{};

#pragma endregion

#pragma region Methods

        [[nodiscard]] bool begin_commands() const noexcept {
            vkResetCommandBuffer(m_cmd_buffer, 0);

            constexpr VkCommandBufferBeginInfo beginInfo{
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
            };
            return vkBeginCommandBuffer(m_cmd_buffer, &beginInfo) == VK_SUCCESS;
        }

        [[nodiscard]] bool submit_and_wait() const noexcept {
            if (vkEndCommandBuffer(m_cmd_buffer) != VK_SUCCESS) return false;

            VkCommandBufferSubmitInfo cmdInfo{
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
                .commandBuffer = m_cmd_buffer
            };
            const VkSubmitInfo2 submitInfo{
                .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
                .commandBufferInfoCount = 1,
                .pCommandBufferInfos = &cmdInfo
            };
            if (vkQueueSubmit2(m_queue, 1, &submitInfo, m_fence) != VK_SUCCESS) return false;

            const VkResult wait_res = vkWaitForFences(m_device, 1, &m_fence, VK_TRUE, UINT64_MAX);
            vkResetFences(m_device, 1, &m_fence);

            return wait_res == VK_SUCCESS;
        }

        void transition_image_layout(
            VkImage image,
            const VkImageAspectFlags aspectMask,
            const std::uint32_t mipLevels,
            const VkImageLayout oldLayout,
            const VkImageLayout newLayout,
            const VkPipelineStageFlags2 sourceStage,
            const VkAccessFlags2 sourceAccess,
            const VkPipelineStageFlags2 destinationStage,
            const VkAccessFlags2 destinationAccess
        ) const noexcept {
            VkImageMemoryBarrier2 barrier{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = sourceStage,
                .srcAccessMask = sourceAccess,
                .dstStageMask = destinationStage,
                .dstAccessMask = destinationAccess,
                .oldLayout = oldLayout,
                .newLayout = newLayout,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = image,
                .subresourceRange = {
                    .aspectMask = aspectMask,
                    .baseMipLevel = 0,
                    .levelCount = mipLevels,
                    .baseArrayLayer = 0,
                    .layerCount = 1
                }
            };

            const VkDependencyInfo dependencyInfo{
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .imageMemoryBarrierCount = 1,
                .pImageMemoryBarriers = &barrier
            };
            vkCmdPipelineBarrier2(m_cmd_buffer, &dependencyInfo);
        }

#pragma endregion

    public:

#pragma region Constructors & Destructors

        VulkanTransferContext() noexcept = default;

        VulkanTransferContext(const VulkanTransferContext&) = delete;
        VulkanTransferContext& operator=(const VulkanTransferContext&) = delete;

        ~VulkanTransferContext() noexcept {
            destroy();
        }

        void destroy() noexcept {
            m_staging_buffer.destroy();

            if (m_device != VK_NULL_HANDLE) {
                if (m_fence != VK_NULL_HANDLE) {
                    vkDestroyFence(m_device, m_fence, nullptr);
                    m_fence = VK_NULL_HANDLE;
                }
                if (m_cmd_pool != VK_NULL_HANDLE) {
                    vkDestroyCommandPool(m_device, m_cmd_pool, nullptr);
                    m_cmd_pool = VK_NULL_HANDLE;
                    m_cmd_buffer = VK_NULL_HANDLE;
                }
            }

            m_device = VK_NULL_HANDLE;
            m_queue = VK_NULL_HANDLE;
        }

#pragma endregion

#pragma region Methods

#pragma region Initialize, Upload Buffer, & Upload Image

        // Initializes command pool, command buffer, fence, and a reusable staging buffer
        [[nodiscard]] bool initialize(
            const VulkanDevice& device,
            VulkanMemorySlab& stagingSlab,
            const VkDeviceSize stagingBufferSize
        ) noexcept {
            destroy();

            m_device = device.handle();
            m_queue = device.queues().graphics;

            const auto graphicsFamily = device.gpu_info().queues().graphics;
            if (!graphicsFamily.has_value()) return false;

            const VkCommandPoolCreateInfo poolCreateInfo{
                .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
                .queueFamilyIndex = *graphicsFamily
            };
            if (vkCreateCommandPool(m_device, &poolCreateInfo, nullptr, &m_cmd_pool) != VK_SUCCESS) {
                destroy();
                return false;
            }

            const VkCommandBufferAllocateInfo allocateInfo{
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                .commandPool = m_cmd_pool,
                .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                .commandBufferCount = 1
            };
            if (vkAllocateCommandBuffers(m_device, &allocateInfo, &m_cmd_buffer) != VK_SUCCESS) {
                destroy();
                return false;
            }

            constexpr VkFenceCreateInfo fenceInfo{
                .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                .flags = 0
            };
            if (vkCreateFence(m_device, &fenceInfo, nullptr, &m_fence) != VK_SUCCESS) {
                destroy();
                return false;
            }

            if (!m_staging_buffer.initialize(device, stagingSlab, stagingBufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT)) {
                destroy();
                return false;
            }

            return true;
        }

        // Synchronous upload of raw bytes into a device-local buffer
        [[nodiscard]] bool upload_buffer(
            const std::span<const std::byte> sourceData,
            const VulkanBuffer& destinationBuffer,
            const VkDeviceSize destinationOffset = 0
        ) const noexcept {
            if (sourceData.empty()) return true;
            if (sourceData.size_bytes() > m_staging_buffer.size()) return false;

            std::memcpy(m_staging_buffer.mapped_ptr(), sourceData.data(), sourceData.size_bytes());

            if (!begin_commands()) return false;

            VkBufferCopy2 copyRegion{
                .sType = VK_STRUCTURE_TYPE_BUFFER_COPY_2,
                .srcOffset = 0,
                .dstOffset = destinationOffset,
                .size = sourceData.size_bytes()
            };

            const VkCopyBufferInfo2 copyInfo{
                .sType = VK_STRUCTURE_TYPE_COPY_BUFFER_INFO_2,
                .srcBuffer = m_staging_buffer.handle(),
                .dstBuffer = destinationBuffer.handle(),
                .regionCount = 1,
                .pRegions = &copyRegion
            };
            vkCmdCopyBuffer2(m_cmd_buffer, &copyInfo);

            return submit_and_wait();
        }

        template <typename T>
        [[nodiscard]] bool upload_buffer(
            std::span<const T> srcData,
            VulkanBuffer& dstBuffer,
            const VkDeviceSize dstOffset = 0
        ) noexcept {
            return upload_buffer(std::as_bytes(srcData), dstBuffer, dstOffset);
        }

        // Synchronous upload of raw pixel data into a device-local image with automatic layout transitions
        [[nodiscard]] bool upload_image(
            const std::span<const std::byte> pixelData,
            const VulkanImage& dstImage,
            const VkImageLayout finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        ) const noexcept {
            if (pixelData.empty()) return true;
            if (pixelData.size_bytes() > m_staging_buffer.size()) return false;

            std::memcpy(m_staging_buffer.mapped_ptr(), pixelData.data(), pixelData.size_bytes());

            if (!begin_commands()) return false;

            // 1. Transition UNDEFINED -> TRANSFER_DST_OPTIMAL
            VkImageMemoryBarrier2 toTransfer{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_NONE,
                .srcAccessMask = VK_ACCESS_2_NONE,
                .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = dstImage.handle(),
                .subresourceRange = {
                    .aspectMask = dstImage.aspect_mask(),
                    .baseMipLevel = 0,
                    .levelCount = dstImage.mip_levels(),
                    .baseArrayLayer = 0,
                    .layerCount = 1
                }
            };

            const VkDependencyInfo dependencyToTransfer{
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .imageMemoryBarrierCount = 1,
                .pImageMemoryBarriers = &toTransfer
            };
            vkCmdPipelineBarrier2(m_cmd_buffer, &dependencyToTransfer);

            // 2. Copy staging buffer -> image
            VkBufferImageCopy2 copyRegion{
                .sType = VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2,
                .bufferOffset = 0,
                .bufferRowLength = 0,
                .bufferImageHeight = 0,
                .imageSubresource = {
                    .aspectMask = dstImage.aspect_mask(),
                    .mipLevel = 0,
                    .baseArrayLayer = 0,
                    .layerCount = 1
                },
                .imageOffset = { 0, 0, 0 },
                .imageExtent = dstImage.extent()
            };

            const VkCopyBufferToImageInfo2 copyInfo{
                .sType = VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2,
                .srcBuffer = m_staging_buffer.handle(),
                .dstImage = dstImage.handle(),
                .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                .regionCount = 1,
                .pRegions = &copyRegion
            };
            vkCmdCopyBufferToImage2(m_cmd_buffer, &copyInfo);

            // 3. Transition TRANSFER_DST_OPTIMAL -> final_layout
            VkImageMemoryBarrier2 toShader{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                .dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                .dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                .newLayout = finalLayout,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = dstImage.handle(),
                .subresourceRange = {
                    .aspectMask = dstImage.aspect_mask(),
                    .baseMipLevel = 0,
                    .levelCount = dstImage.mip_levels(),
                    .baseArrayLayer = 0,
                    .layerCount = 1
                }
            };

            const VkDependencyInfo dependencyToShader{
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .imageMemoryBarrierCount = 1,
                .pImageMemoryBarriers = &toShader
            };
            vkCmdPipelineBarrier2(m_cmd_buffer, &dependencyToShader);

            return submit_and_wait();
        }

        // Uploads raw 2D pixel data into a device-local image (automatically chunks by scanline rows if needed)
        [[nodiscard]] bool upload_image_2d(
            const std::span<const std::byte> pixelData,
            const std::uint32_t bytesPerPixel,
            const VulkanImage& destinationImage,
            const VkImageLayout finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        ) const noexcept {
            if (pixelData.empty()) return true;

            const VkExtent3D extent = destinationImage.extent();
            const VkDeviceSize row_pitch = static_cast<VkDeviceSize>(extent.width) * bytesPerPixel;

            if (pixelData.size_bytes() < row_pitch * extent.height || row_pitch == 0) return false;

            // Calculate how many full rows fit into the staging buffer at once
            const auto max_rows_per_chunk = static_cast<std::uint32_t>(m_staging_buffer.size() / row_pitch);
            if (max_rows_per_chunk == 0) return false; // Staging buffer is smaller than a single image scanline

            // 1. Transition image layout to TRANSFER_DST_OPTIMAL once before chunked copies begin
            if (!begin_commands()) return false;
            transition_image_layout(
                destinationImage.handle(),
                destinationImage.aspect_mask(),
                destinationImage.mip_levels(),
                VK_IMAGE_LAYOUT_UNDEFINED,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_PIPELINE_STAGE_2_NONE,
                VK_ACCESS_2_NONE,
                VK_PIPELINE_STAGE_2_COPY_BIT,
                VK_ACCESS_2_TRANSFER_WRITE_BIT
            );
            if (!submit_and_wait()) return false;

            // 2. Stream horizontal row slices into the image
            std::uint32_t current_y = 0;
            while (current_y < extent.height) {
                const std::uint32_t rows_this_chunk = std::min(max_rows_per_chunk, extent.height - current_y);
                const VkDeviceSize chunk_bytes = static_cast<VkDeviceSize>(rows_this_chunk) * row_pitch;
                const VkDeviceSize src_byte_offset = static_cast<VkDeviceSize>(current_y) * row_pitch;

                std::memcpy(m_staging_buffer.mapped_ptr(), pixelData.data() + src_byte_offset, chunk_bytes);

                if (!begin_commands()) return false;

                VkBufferImageCopy2 copyRegion{
                    .sType = VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2,
                    .bufferOffset = 0,
                    .bufferRowLength = 0,
                    .bufferImageHeight = 0,
                    .imageSubresource = {
                        .aspectMask = destinationImage.aspect_mask(),
                        .mipLevel = 0,
                        .baseArrayLayer = 0,
                        .layerCount = 1
                    },
                    .imageOffset = { .x = 0, .y = static_cast<std::int32_t>(current_y), .z = 0 },
                    .imageExtent = { .width = extent.width, .height = rows_this_chunk, .depth = 1 }
                };

                VkCopyBufferToImageInfo2 copyInfo{
                    .sType = VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2,
                    .srcBuffer = m_staging_buffer.handle(),
                    .dstImage = destinationImage.handle(),
                    .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                    .regionCount = 1,
                    .pRegions = &copyRegion
                };
                vkCmdCopyBufferToImage2(m_cmd_buffer, &copyInfo);

                if (!submit_and_wait()) return false;

                current_y += rows_this_chunk;
            }

            // 3. Transition image layout to final shader-readable layout once all slices complete
            if (!begin_commands()) return false;
            transition_image_layout(
                destinationImage.handle(),
                destinationImage.aspect_mask(),
                destinationImage.mip_levels(),
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                finalLayout,
                VK_PIPELINE_STAGE_2_COPY_BIT,
                VK_ACCESS_2_TRANSFER_WRITE_BIT,
                VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                VK_ACCESS_2_SHADER_SAMPLED_READ_BIT
            );

            return submit_and_wait();
        }

#pragma endregion

#pragma endregion

        // vkCmdBlitImage2, GPU mipmap generation
        
    };

}
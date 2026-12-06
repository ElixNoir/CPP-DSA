#pragma once

#include "VulkanDevice.hpp"
#include "../VulkanMemorySlab.hpp"
#include <vulkan/vulkan.h>

namespace Renderer {

    struct ImageCreateConfig {

#pragma region Properties

        std::uint32_t width{ 1 };
        std::uint32_t height{ 1 };
        std::uint32_t depth{ 1 };
        std::uint32_t mip_levels{ 1 };
        std::uint32_t array_layers{ 1 };
        VkFormat format{ VK_FORMAT_R8G8B8A8_SRGB };
        VkImageUsageFlags usage{ VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT };
        VkImageAspectFlags aspect_mask{ VK_IMAGE_ASPECT_COLOR_BIT };
        VkSampleCountFlagBits samples{ VK_SAMPLE_COUNT_1_BIT };

#pragma endregion

    };

    class VulkanImage {
    protected:

#pragma region Properties

        VkDevice m_device{ VK_NULL_HANDLE };
        VkImage m_image{ VK_NULL_HANDLE };
        VkImageView m_view{ VK_NULL_HANDLE };
        MemoryBlock m_block{};
        ImageCreateConfig m_config{};

#pragma endregion

    public:

#pragma region Constructors & Destructors

        VulkanImage() noexcept = default;

        VulkanImage(const VulkanImage&) = delete;
        VulkanImage& operator=(const VulkanImage&) = delete;

        VulkanImage(VulkanImage&& other) noexcept
        : m_device(std::exchange(other.m_device, VK_NULL_HANDLE)),
          m_image(std::exchange(other.m_image, VK_NULL_HANDLE)),
          m_view(std::exchange(other.m_view, VK_NULL_HANDLE)),
          m_block(std::exchange(other.m_block, MemoryBlock{})),
          m_config(other.m_config) {}

        VulkanImage& operator=(VulkanImage&& other) noexcept {
            if (this != &other) {
                destroy();

                m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
                m_image = std::exchange(other.m_image, VK_NULL_HANDLE);
                m_view = std::exchange(other.m_view, VK_NULL_HANDLE);
                m_block = std::exchange(other.m_block, MemoryBlock{});
                m_config = other.m_config;
            }

            return *this;
        }

        ~VulkanImage() noexcept {
            destroy();
        }

        void destroy() noexcept {
            if (m_device != VK_NULL_HANDLE) {
                if (m_view != VK_NULL_HANDLE) {
                    vkDestroyImageView(m_device, m_view, nullptr);
                    m_view = VK_NULL_HANDLE;
                }
                if (m_image != VK_NULL_HANDLE) {
                    vkDestroyImage(m_device, m_image, nullptr);
                    m_image = VK_NULL_HANDLE;
                }
            }

            m_device = VK_NULL_HANDLE;
            m_block = MemoryBlock{};
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr VkImageAspectFlags aspect_mask() const noexcept { return m_config.aspect_mask; }
        [[nodiscard]] constexpr VkExtent3D extent() const noexcept {
            return { .width = m_config.width, .height = m_config.height, .depth = m_config.depth };
        }
        [[nodiscard]] constexpr VkFormat format() const noexcept { return m_config.format; }
        [[nodiscard]] constexpr VkImage handle() const noexcept { return m_image; }
        [[nodiscard]] constexpr std::uint32_t mip_levels() const noexcept { return m_config.mip_levels; }
        [[nodiscard]] constexpr VkImageView view() const noexcept { return m_view; }

#pragma endregion

        // Creates VkImage, sub-allocates from the provided slab, binds memory, and creates a default VkImageView
        [[nodiscard]] bool initialize(
            const VulkanDevice& device,
            VulkanMemorySlab& image_slab,
            const ImageCreateConfig& config
        ) noexcept {
            destroy();

            m_device = device.handle();
            m_config = config;

            const VkImageType imageType = (config.depth > 1)
            ? VK_IMAGE_TYPE_3D : (config.height > 1)
            ? VK_IMAGE_TYPE_2D : VK_IMAGE_TYPE_1D;

            const VkImageCreateInfo imageInfo{
                .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                .imageType = imageType,
                .format = config.format,
                .extent = { .width = config.width, .height = config.height, .depth = config.depth },
                .mipLevels = config.mip_levels,
                .arrayLayers = config.array_layers,
                .samples = config.samples,
                .tiling = VK_IMAGE_TILING_OPTIMAL,
                .usage = config.usage,
                .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
                .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED
            };

            if (vkCreateImage(m_device, &imageInfo, nullptr, &m_image) != VK_SUCCESS) {
                m_device = VK_NULL_HANDLE;
                return false;
            }

            VkMemoryRequirements mem_reqs{};
            vkGetImageMemoryRequirements(m_device, m_image, &mem_reqs);

            const auto optionalBlock = image_slab.allocate(mem_reqs.size, mem_reqs.alignment);
            if (!optionalBlock.has_value()) {
                destroy();
                return false;
            }
            m_block = *optionalBlock;

            if (vkBindImageMemory(m_device, m_image, m_block.memory, m_block.offset) != VK_SUCCESS) {
                destroy();
                return false;
            }

            const VkImageViewCreateInfo viewInfo{
                .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = m_image,
                .viewType = (config.depth > 1)
                ? VK_IMAGE_VIEW_TYPE_3D : (config.array_layers > 1)
                ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D,
                .format = config.format,
                .subresourceRange = {
                    .aspectMask = config.aspect_mask,
                    .baseMipLevel = 0,
                    .levelCount = config.mip_levels,
                    .baseArrayLayer = 0,
                    .layerCount = config.array_layers
                }
            };

            if (vkCreateImageView(m_device, &viewInfo, nullptr, &m_view) != VK_SUCCESS) {
                destroy();
                return false;
            }

            return true;
        }

#pragma endregion

    };

}
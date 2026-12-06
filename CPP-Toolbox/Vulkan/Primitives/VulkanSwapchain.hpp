#pragma once

#include <algorithm>

#include "VulkanDevice.hpp"
#include <vulkan/vulkan.h>
#include <array>
#include <cstdint>
#include <span>

namespace Renderer {

    [[nodiscard]] inline VkSurfaceFormatKHR choose_surface_format(const std::span<const VkSurfaceFormatKHR> formats) noexcept {
        for (const auto& fmt : formats)
            if ((fmt.format == VK_FORMAT_B8G8R8A8_SRGB || fmt.format == VK_FORMAT_R8G8B8A8_SRGB) &&
                fmt.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
                return fmt;
        return formats[0];
    }

    [[nodiscard]] inline VkPresentModeKHR choose_present_mode(
        const std::span<const VkPresentModeKHR> modes,
        const bool vsync
    ) noexcept {
        if (!vsync)
            for (const auto mode : modes)
                if (mode == VK_PRESENT_MODE_MAILBOX_KHR)
                    return mode;
        return VK_PRESENT_MODE_FIFO_KHR; // Guaranteed by Vulkan spec
    }

    [[nodiscard]] inline VkExtent2D choose_extent(
        const VkSurfaceCapabilitiesKHR& capabilities,
        const std::uint32_t width,
        const std::uint32_t height
    ) noexcept {
        return capabilities.currentExtent.width != UINT32_MAX ? capabilities.currentExtent : VkExtent2D{
            .width = std::clamp(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
            .height = std::clamp(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height)
        };
    }

    class VulkanSwapchain {
    public:

        constexpr static std::uint32_t kMaxSwapchainImages = 8;

    protected:

#pragma region Properties

        VkDevice m_device{ VK_NULL_HANDLE };
        VkSwapchainKHR m_swapchain{ VK_NULL_HANDLE };
        VkFormat m_format{ VK_FORMAT_UNDEFINED };
        VkExtent2D m_extent{};

        std::uint32_t m_image_count{ 0 };
        std::array<VkImage, kMaxSwapchainImages> m_images{};
        std::array<VkImageView, kMaxSwapchainImages> m_image_views{};

#pragma endregion

#pragma region Methods

        void destroy_views() noexcept {
            if (m_device == VK_NULL_HANDLE) return;

            for (std::uint32_t i = 0; i < m_image_count; ++i) {
                if (m_image_views[i] != VK_NULL_HANDLE) {
                    vkDestroyImageView(m_device, m_image_views[i], nullptr);
                    m_image_views[i] = VK_NULL_HANDLE;
                }
                m_images[i] = VK_NULL_HANDLE;
            }

            m_image_count = 0;
        }

#pragma endregion

    public:

#pragma region Constructors & Destructors

        VulkanSwapchain() noexcept = default;

        VulkanSwapchain(const VulkanSwapchain&) = delete;
        VulkanSwapchain& operator=(const VulkanSwapchain&) = delete;

        ~VulkanSwapchain() noexcept {
            destroy();
        }

        void destroy() noexcept {
            if (m_device != VK_NULL_HANDLE) {
                destroy_views();
                if (m_swapchain != VK_NULL_HANDLE) {
                    vkDestroySwapchainKHR(m_device, m_swapchain, nullptr);
                    m_swapchain = VK_NULL_HANDLE;
                }
            }
            m_device = VK_NULL_HANDLE;
            m_format = VK_FORMAT_UNDEFINED;
            m_extent = {};
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr VkExtent2D extent() const noexcept { return m_extent; }
        [[nodiscard]] constexpr VkFormat format() const noexcept { return m_format; }
        [[nodiscard]] constexpr VkSwapchainKHR handle() const noexcept { return m_swapchain; }
        [[nodiscard]] constexpr std::uint32_t image_count() const noexcept { return m_image_count; }
        [[nodiscard]] constexpr VkImage image(const std::uint32_t index) const noexcept { return m_images[index]; }
        [[nodiscard]] constexpr VkImageView image_view(const std::uint32_t index) const noexcept { return m_image_views[index]; }

#pragma endregion

        // Creates or recreates the swapchain for the given surface and pixel dimensions
        [[nodiscard]] bool initialize(
            const VulkanDevice& device,
            const VkSurfaceKHR surface,
            const std::uint32_t width,
            const std::uint32_t height,
            const bool vsync = false
        ) noexcept {
            m_device = device.handle();
            const VkPhysicalDevice physicalDevice = device.gpu_info().handle();

            VkSurfaceCapabilitiesKHR capabilities{};
            if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities) != VK_SUCCESS)
                return false;

            std::uint32_t formatCount = 0;
            vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr);
            if (formatCount == 0)
                return false;
            VkSurfaceFormatKHR formats[64];
            vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, formats);

            std::uint32_t modeCount = 0;
            vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &modeCount, nullptr);
            if (modeCount == 0)
                return false;
            VkPresentModeKHR modes[8];
            vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &modeCount, modes);

            const auto [format, colorSpace] = choose_surface_format(formats);
            const VkPresentModeKHR present_mode = choose_present_mode(modes, vsync);
            const VkExtent2D extent = choose_extent(capabilities, width, height);

            // Minimized window guard (0x0 extent)
            if (extent.width == 0 || extent.height == 0) return false;

            std::uint32_t desired_images = capabilities.minImageCount + 1;
            if (capabilities.maxImageCount > 0 && desired_images > capabilities.maxImageCount)
                desired_images = capabilities.maxImageCount;
            desired_images = std::min(desired_images, kMaxSwapchainImages);

            const auto& q_idx = device.gpu_info().queues();
            const std::array<std::uint32_t, 2> queue_families = { *q_idx.graphics, *q_idx.present };
            const bool concurrent = (q_idx.graphics != q_idx.present);

            const VkSwapchainKHR oldSwapchain = m_swapchain;

            const VkSwapchainCreateInfoKHR createInfo{
                .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
                .surface = surface,
                .minImageCount = desired_images,
                .imageFormat = format,
                .imageColorSpace = colorSpace,
                .imageExtent = extent,
                .imageArrayLayers = 1,
                .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                .imageSharingMode = concurrent ? VK_SHARING_MODE_CONCURRENT : VK_SHARING_MODE_EXCLUSIVE,
                .queueFamilyIndexCount = concurrent ? 2u : 0u,
                .pQueueFamilyIndices = concurrent ? queue_families.data() : nullptr,
                .preTransform = capabilities.currentTransform,
                .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
                .presentMode = present_mode,
                .clipped = VK_TRUE,
                .oldSwapchain = oldSwapchain
            };
            VkSwapchainKHR newSwapchain = VK_NULL_HANDLE;
            if (vkCreateSwapchainKHR(m_device, &createInfo, nullptr, &newSwapchain) != VK_SUCCESS)
                return false;

            // Clean up old views and old swapchain now that the new one succeeded
            destroy_views();
            if (oldSwapchain != VK_NULL_HANDLE)
                vkDestroySwapchainKHR(m_device, oldSwapchain, nullptr);

            m_swapchain = newSwapchain;
            m_format = format;
            m_extent = extent;

            vkGetSwapchainImagesKHR(m_device, m_swapchain, &m_image_count, nullptr);
            m_image_count = std::min(m_image_count, kMaxSwapchainImages);
            vkGetSwapchainImagesKHR(m_device, m_swapchain, &m_image_count, m_images.data());

            for (std::uint32_t index = 0; index < m_image_count; ++index) {
                VkImageViewCreateInfo view_info{
                    .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                    .image = m_images[index],
                    .viewType = VK_IMAGE_VIEW_TYPE_2D,
                    .format = m_format,
                    .subresourceRange = {
                        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                        .baseMipLevel = 0,
                        .levelCount = 1,
                        .baseArrayLayer = 0,
                        .layerCount = 1
                    }
                };

                if (vkCreateImageView(m_device, &view_info, nullptr, &m_image_views[index]) != VK_SUCCESS) {
                    destroy();
                    return false;
                }
            }

            return true;
        }

#pragma endregion

    };

}

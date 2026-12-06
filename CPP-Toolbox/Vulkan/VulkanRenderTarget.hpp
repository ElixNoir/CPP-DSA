#pragma once

#include "Primitives/VulkanDevice.hpp"
#include "Primitives/VulkanInstance.hpp"
#include "Primitives/VulkanSwapchain.hpp"

namespace Renderer {

    // Abstracts any OS window's VkSurfaceKHR + Swapchain lifecycle
    class RenderSurfaceTarget {
    protected:

        const VulkanDevice* m_device{ nullptr };
        VkSurfaceKHR m_surface{ VK_NULL_HANDLE };
        VulkanSwapchain m_swapchain{};

    public:

#pragma region Constructors

        RenderSurfaceTarget() = default;

        RenderSurfaceTarget(const RenderSurfaceTarget&) = delete;
        RenderSurfaceTarget& operator=(const RenderSurfaceTarget&) = delete;

#pragma endregion

#pragma region Destructors

        ~RenderSurfaceTarget() { destroy(); }

        void destroy() noexcept {
            m_swapchain.destroy();
            m_surface = VK_NULL_HANDLE;
            m_device = nullptr;
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr VkExtent2D extent() const noexcept { return m_swapchain.extent(); }
        [[nodiscard]] constexpr VkFormat format() const noexcept { return m_swapchain.format(); }
        [[nodiscard]] constexpr const VulkanSwapchain& swapchain() const noexcept { return m_swapchain; }

#pragma endregion

        [[nodiscard]] bool initialize(
            const VulkanDevice& device,
            VkSurfaceKHR surface,
            const std::uint32_t width,
            const std::uint32_t height,
            const bool vsync = false
        ) noexcept {
            m_device = &device;
            m_surface = surface;
            return m_swapchain.initialize(device, surface, width, height, vsync);
        }

        [[nodiscard]] bool resize(const std::uint32_t width, const std::uint32_t height, const bool vsync = false) noexcept {
            if (!m_device || m_surface == VK_NULL_HANDLE || width == 0 || height == 0)
                return false;
            vkDeviceWaitIdle(m_device->handle());
            return m_swapchain.initialize(*m_device, m_surface, width, height, vsync);
        }

#pragma endregion

    };

}

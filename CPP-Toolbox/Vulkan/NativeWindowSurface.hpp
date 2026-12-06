#pragma once

#include <span>
#include <vulkan/vulkan.h>

#include "../Native/Window.hpp"

#if defined(_WIN32)
    #include <vulkan/vulkan_win32.h>
#elif defined(__linux__)
    #include <vulkan/vulkan_xcb.h>
#endif

namespace Renderer {

    class NativeWindowSurface {
    protected:

        VkInstance m_instance = VK_NULL_HANDLE;
        VkSurfaceKHR m_surface = VK_NULL_HANDLE;
        const Window<>* m_window = nullptr;

        constexpr static const char* InstanceExtensions[] = {
            VK_KHR_SURFACE_EXTENSION_NAME,
#if defined(_WIN32)
            VK_KHR_WIN32_SURFACE_EXTENSION_NAME
#elif defined(__linux__)
            VK_KHR_XCB_SURFACE_EXTENSION_NAME
#endif
        };

    public:

#pragma region Constructors

        NativeWindowSurface() noexcept = default;

        NativeWindowSurface(const NativeWindowSurface&) = delete;
        NativeWindowSurface& operator=(const NativeWindowSurface&) = delete;

        [[nodiscard]] bool create(VkInstance instance, const Window<>& window) noexcept {
            if (m_surface != VK_NULL_HANDLE || instance == VK_NULL_HANDLE || !window.is_created())
                return false;

            VkSurfaceKHR surface = VK_NULL_HANDLE;
#if defined(_WIN32)
            const VkWin32SurfaceCreateInfoKHR info{
                .sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
                .pNext = nullptr,
                .flags = 0,
                .hinstance = window.native_instance(),
                .hwnd = window.native_window()
            };
            if (vkCreateWin32SurfaceKHR(instance, &info, nullptr, &surface) != VK_SUCCESS)
                return false;
#elif defined(__linux__)
            const VkXcbSurfaceCreateInfoKHR info{
                .sType = VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR,
                .pNext = nullptr,
                .flags = 0,
                .connection = window.native_connection(),
                .window = window.native_window()
            };
            if (vkCreateXcbSurfaceKHR(instance, &info, nullptr, &surface) != VK_SUCCESS)
                return false;
#endif
            m_instance = instance;
            m_surface = surface;
            m_window = &window;
            return true;
        }

#pragma endregion

#pragma region Destructors

        ~NativeWindowSurface() noexcept { destroy(); }

        void destroy() noexcept {
            if (m_instance != VK_NULL_HANDLE && m_surface != VK_NULL_HANDLE)
                vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
            m_instance = VK_NULL_HANDLE;
            m_surface = VK_NULL_HANDLE;
            m_window = nullptr;
        }

#pragma endregion

#pragma region Methods

#pragma region Checks

        [[nodiscard]] bool supports_presentation(VkPhysicalDevice device, const std::uint32_t queue_family,
            VkBool32& supported) const noexcept {
            if (m_surface == VK_NULL_HANDLE || device == VK_NULL_HANDLE)
                return false;
            return vkGetPhysicalDeviceSurfaceSupportKHR(
                device, queue_family, m_surface, &supported) == VK_SUCCESS;
        }

        [[nodiscard]] bool is_valid() const noexcept { return m_surface != VK_NULL_HANDLE; }


#pragma endregion

#pragma region Getters

        [[nodiscard]] VkInstance instance() const noexcept { return m_instance; }
        [[nodiscard]] const Window<>* window() const noexcept { return m_window; }
        [[nodiscard]] VkSurfaceKHR surface() const noexcept { return m_surface; }

        [[nodiscard]] VkResult get_capabilities(
            VkPhysicalDevice device, VkSurfaceCapabilitiesKHR& capabilities) const noexcept {
            if (m_surface == VK_NULL_HANDLE || device == VK_NULL_HANDLE)
                return VK_ERROR_INITIALIZATION_FAILED;

            return vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, m_surface, &capabilities);
        }

        // count is both input capacity and output number written, following Vulkan conventions.
        [[nodiscard]] VkResult get_formats(
            VkPhysicalDevice device,
            std::span<VkSurfaceFormatKHR> formats,
            std::uint32_t& count
        ) const noexcept {
            if (m_surface == VK_NULL_HANDLE || device == VK_NULL_HANDLE)
                return VK_ERROR_INITIALIZATION_FAILED;

            count = static_cast<std::uint32_t>(formats.size());
            return vkGetPhysicalDeviceSurfaceFormatsKHR(device, m_surface, &count,
                formats.empty() ? nullptr : formats.data());
        }

        [[nodiscard]] VkResult get_present_modes(
            VkPhysicalDevice device, std::span<VkPresentModeKHR> modes,
            std::uint32_t& count) const noexcept {
            if (m_surface == VK_NULL_HANDLE || device == VK_NULL_HANDLE)
                return VK_ERROR_INITIALIZATION_FAILED;

            count = static_cast<std::uint32_t>(modes.size());
            return vkGetPhysicalDeviceSurfacePresentModesKHR(device, m_surface, &count,
                modes.empty() ? nullptr : modes.data());
        }

        [[nodiscard]] static std::span<const char* const> required_instance_extensions() noexcept {
            return InstanceExtensions;
        }

#pragma endregion

#pragma endregion

    };

}
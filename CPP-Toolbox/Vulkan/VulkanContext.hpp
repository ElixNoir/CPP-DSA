#pragma once

#include "Primitives/VulkanDevice.hpp"
#include "Primitives/VulkanInstance.hpp"
#include "Primitives/VulkanMemorySlab.hpp"
#include "Primitives/VulkanSwapchain.hpp"

namespace Renderer {

    struct VulkanContext {

#pragma region Properties

        VulkanInstance instance{};
        VulkanDevice device{};
        VulkanMemorySlab vram_slab{};
        VulkanMemorySlab host_slab{};

#pragma endregion

#pragma region Methods

        void destroy() noexcept {
            if (device.handle() != VK_NULL_HANDLE)
                vkDeviceWaitIdle(device.handle());
            host_slab.destroy();
            vram_slab.destroy();
            device.destroy();
            instance.destroy();
        }

        [[nodiscard]] bool initialize(
            const char* applicationName,
            const std::span<const char*> instanceExtensions,
            VkSurfaceKHR initialProbeSurface,
            const VkDeviceSize vramBytes = 64 * 1024 * 1024,
            const VkDeviceSize hostBytes = 32 * 1024 * 1024,
            const bool enable_validation = true
        ) noexcept {
            destroy();

            if (!instance.initialize(applicationName, instanceExtensions, enable_validation))
                return false;

            constexpr std::array<const char*, 1> device_exts = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
            if (!device.initialize(instance.handle(), initialProbeSurface, device_exts)) {
                destroy();
                return false;
            }

            const auto vramType = device.gpu_info().find_memory_type(
                UINT32_MAX, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
            );
            const auto hostType = device.gpu_info().find_memory_type(
                UINT32_MAX, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
            );

            if (!vramType.has_value() || !hostType.has_value()) {
                destroy();
                return false;
            }

            if (vramBytes > 0 && !vram_slab.initialize(device, vramBytes, *vramType, false, true)) {
                destroy();
                return false;
            }

            if (hostBytes > 0 && !host_slab.initialize(device, hostBytes, *hostType, true, true)) {
                destroy();
                return false;
            }

            return true;
        }

#pragma endregion

    };

}
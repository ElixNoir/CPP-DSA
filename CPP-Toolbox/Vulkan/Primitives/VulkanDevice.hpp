#pragma once

#include "../VulkanDeviceInfo.hpp"
#include <vulkan/vulkan.h>
#include <span>

namespace Renderer {

    struct DeviceQueues {

#pragma region Properties

        VkQueue graphics{ VK_NULL_HANDLE };
        VkQueue compute{ VK_NULL_HANDLE };
        VkQueue transfer{ VK_NULL_HANDLE };
        VkQueue present{ VK_NULL_HANDLE };

#pragma endregion

    };

    class VulkanDevice {
    protected:

#pragma region Properties

        VkDevice m_device{ VK_NULL_HANDLE };
        VulkanDeviceInfo m_gpu_info{};
        DeviceQueues m_queues{};

#pragma endregion

    public:

#pragma region Constructors & Destructors

        VulkanDevice() noexcept = default;

        VulkanDevice(const VulkanDevice&) = delete;
        VulkanDevice& operator=(const VulkanDevice&) = delete;

        VulkanDevice(VulkanDevice&& other) noexcept
        : m_device(std::exchange(other.m_device, VK_NULL_HANDLE)),
          m_gpu_info(other.m_gpu_info),
          m_queues(other.m_queues) {}

        VulkanDevice& operator=(VulkanDevice&& other) noexcept {
            if (this != &other) {
                destroy();
                m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
                m_gpu_info = other.m_gpu_info;
                m_queues = other.m_queues;
            }

            return *this;
        }

        ~VulkanDevice() noexcept {
            if (can_destroy())
                destroy();
        }

        [[nodiscard]] constexpr bool can_destroy() const noexcept {
            return m_device != VK_NULL_HANDLE;
        }

        void destroy() noexcept {
            vkDeviceWaitIdle(m_device);
            vkDestroyDevice(m_device, nullptr);
            m_device = VK_NULL_HANDLE;
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr VkDevice handle() const noexcept { return m_device; }
        [[nodiscard]] constexpr const VulkanDeviceInfo& gpu_info() const noexcept { return m_gpu_info; }
        [[nodiscard]] constexpr const DeviceQueues& queues() const noexcept { return m_queues; }

#pragma endregion

        // Picks the best GPU and creates the VkDevice
        [[nodiscard]] bool initialize(VkInstance instance, VkSurfaceKHR surface, std::span<const char* const> required_extensions) noexcept {
            std::uint32_t deviceCount = 0;
            vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
            if (deviceCount == 0) return false;

            std::vector<VkPhysicalDevice> devices(deviceCount);
            vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

            // 1. Score and select the best physical device
            std::uint32_t bestScore = 0;
            for (VkPhysicalDevice device : devices) {
                VulkanDeviceInfo candidate(device, surface);
                if (const std::uint32_t score = candidate.evaluate_suitability(surface, required_extensions); score > bestScore) {
                    bestScore = score;
                    m_gpu_info = candidate;
                }
            }

            if (bestScore == 0) return false;

            // 2. Deduplicate queue family indices on the stack
            const auto&[graphics, compute, transfer, present] = m_gpu_info.queues();
            std::array<std::uint32_t, 4> uniqueFamilies{};
            std::uint32_t uniqueCount = 0;

            auto addUniqueFamily = [&](const std::optional<std::uint32_t> family) {
                if (!family.has_value()) return;
                for (std::uint32_t index = 0; index < uniqueCount; ++index)
                    if (uniqueFamilies[index] == *family) return;
                uniqueFamilies[uniqueCount++] = *family;
            };

            addUniqueFamily(graphics);
            addUniqueFamily(compute);
            addUniqueFamily(transfer);
            addUniqueFamily(present);

            constexpr float queue_priority = 1.0f;
            std::array<VkDeviceQueueCreateInfo, 4> queueCreateInfos{};
            for (std::uint32_t index = 0; index < uniqueCount; ++index) {
                queueCreateInfos[index] = VkDeviceQueueCreateInfo{
                    .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                    .queueFamilyIndex = uniqueFamilies[index],
                    .queueCount = 1,
                    .pQueuePriorities = &queue_priority
                };
            }

            // 3. Enable strictly the modern features we want (avoiding bloated overhead)
            VkPhysicalDeviceVulkan12Features enabled12{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
                .pNext = nullptr,
                .descriptorIndexing = VK_TRUE,
                .shaderSampledImageArrayNonUniformIndexing = m_gpu_info.features_12().shaderSampledImageArrayNonUniformIndexing,
                .descriptorBindingSampledImageUpdateAfterBind = m_gpu_info.features_12().descriptorBindingSampledImageUpdateAfterBind,
                .descriptorBindingPartiallyBound = m_gpu_info.features_12().descriptorBindingPartiallyBound,
                .runtimeDescriptorArray = m_gpu_info.features_12().runtimeDescriptorArray,
                .bufferDeviceAddress = VK_TRUE
            };

            VkPhysicalDeviceVulkan13Features enabled13{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
                .pNext = &enabled12,
                .synchronization2 = VK_TRUE,
                .dynamicRendering = VK_TRUE
            };

            VkPhysicalDeviceFeatures2 enabledFeatures{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
                .pNext = &enabled13,
                .features = {
                    .samplerAnisotropy = m_gpu_info.features().samplerAnisotropy
                }
            };

            VkDeviceCreateInfo createInfo{
                .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                .pNext = &enabledFeatures,
                .queueCreateInfoCount = uniqueCount,
                .pQueueCreateInfos = queueCreateInfos.data(),
                .enabledExtensionCount = static_cast<std::uint32_t>(required_extensions.size()),
                .ppEnabledExtensionNames = required_extensions.data()
            };

            if (vkCreateDevice(m_gpu_info.handle(), &createInfo, nullptr, &m_device) != VK_SUCCESS)
                return false;

            // 4. Retrieve queue handles
            vkGetDeviceQueue(m_device, *graphics, 0, &m_queues.graphics);
            if (compute.has_value())  vkGetDeviceQueue(m_device, *compute, 0, &m_queues.compute);
            if (transfer.has_value()) vkGetDeviceQueue(m_device, *transfer, 0, &m_queues.transfer);
            if (present.has_value())  vkGetDeviceQueue(m_device, *present, 0, &m_queues.present);

            return true;
        }

#pragma endregion

    };

} // namespace Renderer

#pragma once

#include "../../../CPP-DSA/Structures/Lists/Stack.hpp"

#include <vulkan/vulkan.h>
#include <optional>
#include <span>

namespace Renderer {

    struct QueueFamilyIndices {

#pragma region Properties

        std::optional<std::uint32_t> graphics;
        std::optional<std::uint32_t> compute;
        std::optional<std::uint32_t> transfer;
        std::optional<std::uint32_t> present;

#pragma endregion

#pragma region Methods

        [[nodiscard]] constexpr bool has_dedicated_compute() const noexcept {
            return compute.has_value() && compute != graphics;
        }

        [[nodiscard]] constexpr bool has_dedicated_transfer() const noexcept {
            return transfer.has_value() && transfer != graphics;
        }

        [[nodiscard]] constexpr bool is_complete() const noexcept {
            return graphics.has_value() && present.has_value();
        }

#pragma endregion

    };

    class VulkanDeviceInfo {
    protected:

#pragma region Properties

        VkPhysicalDevice m_physical_device{ VK_NULL_HANDLE };
        QueueFamilyIndices m_queue_indices{};

        // Core 1.0 Properties & Features
        VkPhysicalDeviceProperties m_properties{};
        VkPhysicalDeviceFeatures m_features{};
        VkPhysicalDeviceMemoryProperties m_memory_properties{};

        // Vulkan 1.2 & 1.3 Feature Chains (Essential for modern, zero-overhead rendering)
        VkPhysicalDeviceVulkan12Features m_features_12{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
            .pNext = nullptr
        };

        VkPhysicalDeviceVulkan13Features m_features_13{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
            .pNext = &m_features_12
        };

        VkPhysicalDeviceFeatures2 m_features_2{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
            .pNext = &m_features_13
        };

#pragma endregion

#pragma region Methods

#pragma region Checks

        [[nodiscard]] bool has_extensions(const std::span<const char* const> requiredExtensions) const noexcept {
            if (requiredExtensions.empty())
                return true;

            std::uint32_t extensionCount = 0;
            vkEnumerateDeviceExtensionProperties(m_physical_device, nullptr, &extensionCount, nullptr);
            std::vector<VkExtensionProperties> availableExtensions(extensionCount);
            vkEnumerateDeviceExtensionProperties(m_physical_device, nullptr, &extensionCount, availableExtensions.data());
            for (const char* requiredExtension : requiredExtensions) {
                const bool found = std::ranges::any_of(availableExtensions, [requiredExtension](const VkExtensionProperties& prop) {
                    return std::strcmp(requiredExtension, prop.extensionName) == 0;
                });
                if (!found)
                    return false;
            }

            return true;
        }

#pragma endregion

        void query_properties_and_features() noexcept {
            vkGetPhysicalDeviceProperties(m_physical_device, &m_properties);
            vkGetPhysicalDeviceMemoryProperties(m_physical_device, &m_memory_properties);

            // Queries 1.0, 1.2, and 1.3 features in a single driver call via the pNext chain
            vkGetPhysicalDeviceFeatures2(m_physical_device, &m_features_2);
            m_features = m_features_2.features;
        }

        void query_queue_families(VkSurfaceKHR surface) noexcept {
            std::uint32_t queue_family_count = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(m_physical_device, &queue_family_count, nullptr);

            // Stack buffer for up to 32 queue families (avoids heap allocation in typical hardware)
            std::array<VkQueueFamilyProperties, 32> stack_families{};
            DSA::Stack<DSA::ContainerPolicy<DSA::HeapStoragePolicy<>>, VkQueueFamilyProperties> heap_families;
            std::span<VkQueueFamilyProperties> families;

            if (queue_family_count <= stack_families.size()) {
                vkGetPhysicalDeviceQueueFamilyProperties(m_physical_device, &queue_family_count, stack_families.data());
                families = std::span{ stack_families.data(), queue_family_count };
            } else {
                heap_families.no_move_resize(queue_family_count);
                vkGetPhysicalDeviceQueueFamilyProperties(m_physical_device, &queue_family_count, heap_families.get_data());
                families = std::span{ heap_families.get_data(), queue_family_count };
            }

            for (std::uint32_t index = 0; index < queue_family_count; ++index) {
                const auto flags = families[index].queueFlags;

                // 1. Graphics Queue
                if ((flags & VK_QUEUE_GRAPHICS_BIT) && !m_queue_indices.graphics.has_value())
                    m_queue_indices.graphics = index;

                // 2. Dedicated Compute Queue (Compute without Graphics)
                if ((flags & VK_QUEUE_COMPUTE_BIT) && !(flags & VK_QUEUE_GRAPHICS_BIT))
                    m_queue_indices.compute = index;

                // 3. Dedicated Transfer Queue (Transfer without Graphics or Compute)
                if ((flags & VK_QUEUE_TRANSFER_BIT) && !(flags & VK_QUEUE_GRAPHICS_BIT) && !(flags & VK_QUEUE_COMPUTE_BIT))
                    m_queue_indices.transfer = index;

                // 4. Presentation Support (if a surface was provided)
                if (surface != VK_NULL_HANDLE && !m_queue_indices.present.has_value()) {
                    VkBool32 present_support = VK_FALSE;
                    vkGetPhysicalDeviceSurfaceSupportKHR(m_physical_device, index, surface, &present_support);
                    if (present_support == VK_TRUE)
                        m_queue_indices.present = index;
                }
            }

            // Fallbacks if dedicated compute/transfer queues do not exist
            if (!m_queue_indices.compute.has_value()) {
                for (std::uint32_t index = 0; index < queue_family_count; ++index) {
                    if (families[index].queueFlags & VK_QUEUE_COMPUTE_BIT) {
                        m_queue_indices.compute = index;
                        break;
                    }
                }
            }

            if (!m_queue_indices.transfer.has_value()) {
                for (std::uint32_t index = 0; index < queue_family_count; ++index) {
                    if (families[index].queueFlags & VK_QUEUE_TRANSFER_BIT) {
                        m_queue_indices.transfer = index;
                        break;
                    }
                }
            }
        }

#pragma endregion

    public:

#pragma region Constructors & Destructors

        VulkanDeviceInfo() = default;

        explicit VulkanDeviceInfo(VkPhysicalDevice device, VkSurfaceKHR surface = VK_NULL_HANDLE) noexcept : m_physical_device(device) {
            if (m_physical_device != VK_NULL_HANDLE) {
                query_properties_and_features();
                query_queue_families(surface);
            }
        }

#pragma endregion

#pragma region Methods

        // Evaluates hardware suitability and scores the GPU (0 = unsuitable)
        [[nodiscard]] std::uint32_t evaluate_suitability(VkSurfaceKHR surface, const std::span<const char* const> requiredExtensions) const noexcept {
            if (m_physical_device == VK_NULL_HANDLE) return 0;

            // Enforce Vulkan 1.3 minimum
            if (m_properties.apiVersion < VK_API_VERSION_1_3) return 0;

            // Enforce mandatory modern features for a low-overhead renderer
            if (!m_features_13.dynamicRendering || !m_features_13.synchronization2) return 0;
            if (!m_features_12.bufferDeviceAddress || !m_features_12.descriptorIndexing) return 0;

            // Check queues (Present is only mandatory if a surface is supplied)
            if (!m_queue_indices.graphics.has_value()) return 0;
            if (surface != VK_NULL_HANDLE && !m_queue_indices.present.has_value()) return 0;

            if (!has_extensions(requiredExtensions)) return 0;

            // Score hardware capabilities
            std::uint32_t score = 100;
            if (is_discrete()) score += 10000;
            if (m_queue_indices.has_dedicated_transfer()) score += 500;
            if (m_queue_indices.has_dedicated_compute()) score += 500;

            // Factor in max 2D image dimension as a proxy for tier
            score += m_properties.limits.maxImageDimension2D >> 10;

            return score;
        }

#pragma region Checks

        [[nodiscard]] constexpr bool is_discrete() const noexcept {
            return m_properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
        }

#pragma endregion

#pragma region Getters

        [[nodiscard]] constexpr const VkPhysicalDeviceFeatures& features() const noexcept { return m_features; }
        [[nodiscard]] constexpr const VkPhysicalDeviceVulkan12Features& features_12() const noexcept { return m_features_12; }
        [[nodiscard]] constexpr const VkPhysicalDeviceVulkan13Features& features_13() const noexcept { return m_features_13; }
        [[nodiscard]] constexpr VkPhysicalDevice handle() const noexcept { return m_physical_device; }
        [[nodiscard]] constexpr const VkPhysicalDeviceMemoryProperties& memory_properties() const noexcept { return m_memory_properties; }
        [[nodiscard]] constexpr const VkPhysicalDeviceProperties& properties() const noexcept { return m_properties; }
        [[nodiscard]] constexpr const QueueFamilyIndices& queues() const noexcept { return m_queue_indices; }

        [[nodiscard]] std::optional<std::uint32_t> find_memory_type(const std::uint32_t typeFilter, const VkMemoryPropertyFlags requiredFlags) const noexcept {
            for (std::uint32_t index = 0; index < m_memory_properties.memoryTypeCount; ++index)
                if ((typeFilter & (1u << index)) != 0 && (m_memory_properties.memoryTypes[index].propertyFlags & requiredFlags) == requiredFlags)
                    return index;

            return std::nullopt;
        }

#pragma endregion

#pragma endregion

    };

} // namespace Renderer

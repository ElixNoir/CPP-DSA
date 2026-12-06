#pragma once

#include <vulkan/vulkan.h>
#include <cstdint>
#include <span>
#include <utility>

#include "../../../CPP-DSA/Structures/Lists/Stack.hpp"
#include "../../../CPP-DSA/Structures/General/Storage.hpp"

namespace Renderer {

    constexpr const char* kValidationLayerName = "VK_LAYER_KHRONOS_validation";

    VKAPI_ATTR inline VkBool32 VKAPI_CALL debug_callback(
        const VkDebugUtilsMessageSeverityFlagBitsEXT severity,
        VkDebugUtilsMessageTypeFlagsEXT /*type*/,
        const VkDebugUtilsMessengerCallbackDataEXT* callback_data,
        void* /*user_data*/
    ) {
        if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
            std::fprintf(stderr, "[Vulkan Validation] %s\n", callback_data->pMessage);
        return VK_FALSE;
    }

    [[nodiscard]] inline bool is_validation_layer_available() noexcept {
        std::uint32_t layer_count = 0;
        vkEnumerateInstanceLayerProperties(&layer_count, nullptr);
        std::vector<VkLayerProperties> layers(layer_count);
        vkEnumerateInstanceLayerProperties(&layer_count, layers.data());
        return std::ranges::any_of(layers, [](const VkLayerProperties& prop) {
            return std::strcmp(prop.layerName, kValidationLayerName) == 0;
        });
    }

    class VulkanInstance {
    protected:

#pragma region Properties

        VkInstance m_instance{ VK_NULL_HANDLE };
        VkDebugUtilsMessengerEXT m_debug_messenger{ VK_NULL_HANDLE };
        bool m_validation_enabled{ false };

#pragma endregion

    public:

#pragma region Constructors & Destructors

        VulkanInstance() noexcept = default;

        VulkanInstance(const VulkanInstance&) = delete;
        VulkanInstance& operator=(const VulkanInstance&) = delete;

        VulkanInstance(VulkanInstance&& other) noexcept
        : m_instance(std::exchange(other.m_instance, VK_NULL_HANDLE)),
          m_debug_messenger(std::exchange(other.m_debug_messenger, VK_NULL_HANDLE)),
          m_validation_enabled(other.m_validation_enabled) {}

        VulkanInstance& operator=(VulkanInstance&& other) noexcept {
            if (this != &other) {
                destroy();
                m_instance = std::exchange(other.m_instance, VK_NULL_HANDLE);
                m_debug_messenger = std::exchange(other.m_debug_messenger, VK_NULL_HANDLE);
                m_validation_enabled = other.m_validation_enabled;
            }

            return *this;
        }

        ~VulkanInstance() noexcept {
            destroy();
        }

        void destroy() noexcept;

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr VkInstance handle() const noexcept { return m_instance; }
        [[nodiscard]] constexpr bool validation_enabled() const noexcept { return m_validation_enabled; }

#pragma endregion

        // Pass platform surface extensions
        [[nodiscard]] bool initialize(
            const char* applicationName,
            std::span<const char*> requiredExtensions,
            const bool enableValidation
        ) noexcept {
            destroy();

            m_validation_enabled = enableValidation && is_validation_layer_available();

            DSA::Stack<DSA::ContainerPolicy<DSA::HeapStoragePolicy<>>, const char*> extensions(requiredExtensions.begin(), requiredExtensions.end());
            if (m_validation_enabled)
                extensions.push(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

            std::vector<const char*> layers;
            if (m_validation_enabled)
                layers.push_back(kValidationLayerName);

            VkApplicationInfo applicationInfo{
                .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                .pApplicationName = applicationName,
                .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
                .pEngineName = "MinimalVulkanRenderer",
                .engineVersion = VK_MAKE_VERSION(1, 0, 0),
                .apiVersion = VK_API_VERSION_1_3
            };

            VkDebugUtilsMessengerCreateInfoEXT debugInfo{
                .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
                .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                                   VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
                .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                               VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                               VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
                .pfnUserCallback = debug_callback
            };

            const VkInstanceCreateInfo createInfo{
                .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                .pNext = m_validation_enabled ? &debugInfo : nullptr,
                .pApplicationInfo = &applicationInfo,
                .enabledLayerCount = static_cast<std::uint32_t>(layers.size()),
                .ppEnabledLayerNames = layers.data(),
                .enabledExtensionCount = extensions.get_size(),
                .ppEnabledExtensionNames = extensions.get_data()
            };
            if (vkCreateInstance(&createInfo, nullptr, &m_instance) != VK_SUCCESS) {
                m_instance = VK_NULL_HANDLE;
                return false;
            }

            if (m_validation_enabled)
                if (const auto createFunction = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
                    vkGetInstanceProcAddr(m_instance, "vkCreateDebugUtilsMessengerEXT")); createFunction != nullptr)
                    createFunction(m_instance, &debugInfo, nullptr, &m_debug_messenger);

            return true;
        }

#pragma endregion

    };

}

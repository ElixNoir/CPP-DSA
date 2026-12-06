#pragma once

#include "../VulkanDevice.hpp"
#include "../VulkanMemorySlab.hpp"
#include <vulkan/vulkan.h>
#include <cstring>
#include <span>

namespace Renderer {

    class VulkanBuffer {
    protected:

#pragma region Properties

        VkDevice m_device{ VK_NULL_HANDLE };
        VkBuffer m_buffer{ VK_NULL_HANDLE };
        MemoryBlock m_block{};
        VkDeviceAddress m_device_address{ 0 };

#pragma endregion

    public:

#pragma region Constructors & Destructors

        VulkanBuffer() noexcept = default;

        VulkanBuffer(const VulkanBuffer&) = delete;
        VulkanBuffer& operator=(const VulkanBuffer&) = delete;

        VulkanBuffer(VulkanBuffer&& other) noexcept
        : m_device(std::exchange(other.m_device, VK_NULL_HANDLE)),
          m_buffer(std::exchange(other.m_buffer, VK_NULL_HANDLE)),
          m_block(std::exchange(other.m_block, MemoryBlock{})),
          m_device_address(std::exchange(other.m_device_address, 0)) {}

        VulkanBuffer& operator=(VulkanBuffer&& other) noexcept {
            if (this != &other) {
                destroy();

                m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
                m_buffer = std::exchange(other.m_buffer, VK_NULL_HANDLE);
                m_block = std::exchange(other.m_block, MemoryBlock{});
                m_device_address = std::exchange(other.m_device_address, 0);
            }

            return *this;
        }

        ~VulkanBuffer() noexcept {
            destroy();
        }

        void destroy() noexcept {
            if (m_device != VK_NULL_HANDLE && m_buffer != VK_NULL_HANDLE) {
                vkDestroyBuffer(m_device, m_buffer, nullptr);
                m_buffer = VK_NULL_HANDLE;
            }

            m_device = VK_NULL_HANDLE;
            m_block = MemoryBlock{};
            m_device_address = 0;
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr VkBuffer handle() const noexcept { return m_buffer; }
        [[nodiscard]] constexpr VkDeviceAddress device_address() const noexcept { return m_device_address; }
        [[nodiscard]] constexpr VkDeviceSize size() const noexcept { return m_block.size; }
        [[nodiscard]] constexpr std::byte* mapped_ptr() const noexcept { return m_block.mapped_ptr; }

#pragma endregion

#pragma region Initialize & Write

        // Creates a VkBuffer, queries its memory requirements, sub-allocates from the slab, and binds it
        [[nodiscard]] bool initialize(
            const VulkanDevice& device,
            VulkanMemorySlab& slab,
            const VkDeviceSize size,
            const VkBufferUsageFlags usage
        ) noexcept {
            destroy();

            m_device = device.handle();

            // Automatically include SHADER_DEVICE_ADDRESS_BIT if the slab supports it
            const VkBufferUsageFlags finalUsage = usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;

            const VkBufferCreateInfo bufferInfo{
                .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                .size = size,
                .usage = finalUsage,
                .sharingMode = VK_SHARING_MODE_EXCLUSIVE
            };

            if (vkCreateBuffer(m_device, &bufferInfo, nullptr, &m_buffer) != VK_SUCCESS) {
                m_device = VK_NULL_HANDLE;
                return false;
            }

            VkMemoryRequirements memoryRequirements{};
            vkGetBufferMemoryRequirements(m_device, m_buffer, &memoryRequirements);

            auto optionalBlock = slab.allocate(memoryRequirements.size, memoryRequirements.alignment);
            if (!optionalBlock.has_value()) {
                destroy();
                return false;
            }
            m_block = *optionalBlock;

            if (vkBindBufferMemory(m_device, m_buffer, m_block.memory, m_block.offset) != VK_SUCCESS) {
                destroy();
                return false;
            }

            VkBufferDeviceAddressInfo addressInfo{
                .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
                .buffer = m_buffer
            };
            m_device_address = vkGetBufferDeviceAddress(m_device, &addressInfo);

            return true;
        }

        // Writes raw bytes into host-visible mapped memory at a given byte offset
        template <typename T>
        void write(std::span<const T> data, const VkDeviceSize byte_offset = 0) noexcept {
            if (m_block.mapped_ptr == nullptr || data.empty()) return;
            std::memcpy(m_block.mapped_ptr + byte_offset, data.data(), data.size_bytes());
        }

#pragma endregion

#pragma endregion

    };

}
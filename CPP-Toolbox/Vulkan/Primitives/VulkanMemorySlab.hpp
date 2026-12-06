#pragma once

#include "VulkanDevice.hpp"
#include <vulkan/vulkan.h>
#include <cstddef>
#include <optional>
#include <span>

namespace Renderer {

    struct MemoryBlock {

#pragma region Properties

        VkDeviceMemory memory{ VK_NULL_HANDLE };
        VkDeviceSize offset{ 0 };
        VkDeviceSize size{ 0 };
        std::byte* mapped_ptr{ nullptr };

#pragma endregion

        [[nodiscard]] constexpr bool is_valid() const noexcept {
            return memory != VK_NULL_HANDLE && size > 0;
        }

    };

    class VulkanMemorySlab {
    protected:

#pragma region Properties

        VkDevice m_device{ VK_NULL_HANDLE };
        VkDeviceMemory m_memory{ VK_NULL_HANDLE };
        VkDeviceSize m_capacity{ 0 };
        VkDeviceSize m_offset{ 0 };
        std::byte* m_mapped_ptr{ nullptr };

#pragma endregion

    public:

#pragma region Constructors & Destructors

        VulkanMemorySlab() noexcept = default;

        VulkanMemorySlab(const VulkanMemorySlab&) = delete;
        VulkanMemorySlab& operator=(const VulkanMemorySlab&) = delete;

        VulkanMemorySlab(VulkanMemorySlab&& other) noexcept
        : m_device(std::exchange(other.m_device, VK_NULL_HANDLE)),
          m_memory(std::exchange(other.m_memory, VK_NULL_HANDLE)),
          m_capacity(std::exchange(other.m_capacity, 0)),
          m_offset(std::exchange(other.m_offset, 0)),
          m_mapped_ptr(std::exchange(other.m_mapped_ptr, nullptr)) {}

        VulkanMemorySlab& operator=(VulkanMemorySlab&& other) noexcept {
            if (this != &other) {
                destroy();

                m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
                m_memory = std::exchange(other.m_memory, VK_NULL_HANDLE);
                m_capacity = std::exchange(other.m_capacity, 0);
                m_offset = std::exchange(other.m_offset, 0);
                m_mapped_ptr = std::exchange(other.m_mapped_ptr, nullptr);
            }

            return *this;
        }

        ~VulkanMemorySlab() noexcept {
            destroy();
        }

        void destroy() noexcept {
            if (m_device != VK_NULL_HANDLE && m_memory != VK_NULL_HANDLE) {
                if (m_mapped_ptr != nullptr) {
                    vkUnmapMemory(m_device, m_memory);
                    m_mapped_ptr = nullptr;
                }

                vkFreeMemory(m_device, m_memory, nullptr);
                m_memory = VK_NULL_HANDLE;
            }

            m_device = VK_NULL_HANDLE;
            m_capacity = 0;
            m_offset = 0;
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr VkDeviceSize capacity() const noexcept { return m_capacity; }
        [[nodiscard]] constexpr VkDeviceMemory handle() const noexcept { return m_memory; }
        [[nodiscard]] constexpr std::byte* mapped_base() const noexcept { return m_mapped_ptr; }
        [[nodiscard]] constexpr VkDeviceSize remaining() const noexcept { return m_capacity - m_offset; }
        [[nodiscard]] constexpr VkDeviceSize used() const noexcept { return m_offset; }

#pragma endregion

#pragma region Allocate & Initialize

        // O(1) linear sub-allocation respecting hardware alignment requirements
        [[nodiscard]] std::optional<MemoryBlock> allocate(const VkDeviceSize size, const VkDeviceSize powerOf2Alignment) noexcept {
            if (size == 0 || m_memory == VK_NULL_HANDLE) return std::nullopt;

            const VkDeviceSize alignedOffset = Algorithms::Memory::align_up(m_offset, powerOf2Alignment);
            if (alignedOffset + size > m_capacity)
                return std::nullopt; // Out of slab memory

            m_offset = alignedOffset + size;

            return MemoryBlock{
                .memory = m_memory,
                .offset = alignedOffset,
                .size = size,
                .mapped_ptr = m_mapped_ptr ? (m_mapped_ptr + alignedOffset) : nullptr
            };
        }

        // Allocates a raw VkDeviceMemory block.  Set device_address_able = true if buffers bound here will use BDA.
        [[nodiscard]] bool initialize(
            const VulkanDevice& device,
            const VkDeviceSize capacityInBytes,
            const std::uint32_t memoryTypeIndex,
            const bool hostVisible,
            const bool deviceAddressable = true
        ) noexcept {
            destroy();

            m_device = device.handle();
            m_capacity = capacityInBytes;

            VkMemoryAllocateFlagsInfo flags_info{
                .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
                .pNext = nullptr,
                .flags = deviceAddressable ? VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT : 0u
            };

            const VkMemoryAllocateInfo allocateInfo{
                .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                .pNext = deviceAddressable ? &flags_info : nullptr,
                .allocationSize = m_capacity,
                .memoryTypeIndex = memoryTypeIndex
            };
            if (vkAllocateMemory(m_device, &allocateInfo, nullptr, &m_memory) != VK_SUCCESS) {
                m_device = VK_NULL_HANDLE;
                m_capacity = 0;
                return false;
            }

            // Persistently map host-visible slabs once at creation
            if (hostVisible) {
                void* rawData = nullptr;
                if (vkMapMemory(m_device, m_memory, 0, m_capacity, 0, &rawData) != VK_SUCCESS) {
                    destroy();
                    return false;
                }

                m_mapped_ptr = static_cast<std::byte*>(rawData);
            }

            return true;
        }

#pragma endregion

#pragma region Setters

        // Resets the bump offset to 0 (ideal for per-frame ring/staging slabs)
        constexpr void reset() noexcept { m_offset = 0; }

#pragma endregion

#pragma endregion

    };

}
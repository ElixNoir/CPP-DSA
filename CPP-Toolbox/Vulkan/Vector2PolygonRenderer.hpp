#pragma once

#include "Primitives/VulkanBuffer.hpp"
#include "VulkanFrameContext.hpp"
#include "VulkanPipeline.hpp"
#include "VulkanRenderTarget.hpp"

#include <cstdint>
#include <span>

#include "VulkanContext.hpp"
#include "Miscellaneous/Vector2.hpp"

namespace Renderer {

    template <size_t kMaxVerticesPerFrame = 0x10000>
    class Vector2PolygonRenderer {
    public:

#pragma region Definitions

        struct alignas(16) PolygonPushConstants {

            VkDeviceAddress vertex_buffer_addr{ 0 };
            float viewport_width{ 1.0f };
            float viewport_height{ 1.0f };

        };

        struct alignas(16) Vertex {

            DSA::Vector2<float> position{};
            uint32_t rgba_packed{ 0xFFFFFFFF }; // Unpacked in shader via unpackUnorm4x8
            uint32_t _pad{ 0 };

        };

#pragma endregion

        /*
        #version 460
        #extension GL_EXT_buffer_reference : require

        struct Vector2Vertex {
            vec2 position;
            uint rgba_packed;
            uint _pad;
        };

        layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer VertexBuffer {
            Vector2Vertex vertices[];
        };

        layout(push_constant) uniform PushConstants {
            VertexBuffer vertex_ptr;
            float viewport_width;
            float viewport_height;
        } pushConstants;

        layout(location = 0) out vec4 out_color;

        void main() {
            Vector2Vertex vertex = pc.vertex_ptr.vertices[gl_VertexIndex];

            // Map pixel coordinates [0, width] x [0, height] -> Vulkan NDC [-1, 1] x [-1, 1]
            vec2 ndc = (vertex.position / vec2(pushConstants.viewport_width, pushConstants.viewport_height)) * 2.0 - 1.0;
            gl_Position = vec4(ndc, 0.0, 1.0);

            out_color = unpackUnorm4x8(vertex.rgba_packed);
        }
        */

    protected:

#pragma region Properties

        VulkanFrameContext<> m_frame_ctx{};
        VulkanPipeline m_pipeline{};
        std::array<VulkanBuffer, VulkanFrameContext<>::kFramesInFlight> m_vertex_buffers{};

        VkCommandBuffer m_active_cmd{ VK_NULL_HANDLE };
        uint32_t m_vertex_cursor{ 0 };

#pragma endregion

    public:

#pragma region Constructors

        Vector2PolygonRenderer() = default;

#pragma endregion

#pragma region Destructors

        ~Vector2PolygonRenderer() noexcept { destroy(); }

        void destroy() noexcept {
            for (auto& vb : m_vertex_buffers)
                vb.destroy();

            m_pipeline.destroy();
            m_frame_ctx.destroy();
            m_active_cmd = VK_NULL_HANDLE;
            m_vertex_cursor = 0;
        }

#pragma endregion

#pragma region Methods

        [[nodiscard]] bool begin_frame(
            RenderSurfaceTarget& target,
            const VkClearColorValue clearColor = { 0.05f, 0.05f, 0.07f, 1.0f }
        ) noexcept {
            m_vertex_cursor = 0;
            const FrameStatus status = m_frame_ctx.begin_frame(target.swapchain(), clearColor, m_active_cmd);

            if (status == FrameStatus::OutOfDate) {
                const auto [width, height] = target.extent();
                (void)target.resize(width, height);
                return false;
            }
            
            return status == FrameStatus::Ready;
        }

        // Appends a convex or fan-triangulated polygon of any vertex count (>= 3)
        void draw_polygon(const std::span<const DSA::Vector2<float>> points, const uint32_t rgba_packed) noexcept {
            if (points.size() < 3 || m_active_cmd == VK_NULL_HANDLE)
                return;

            const uint32_t necessaryVertices = static_cast<uint32_t>(points.size() - 2) * 3;
            if (m_vertex_cursor + necessaryVertices > kMaxVerticesPerFrame)
                return;

            const uint32_t frameIndex = m_frame_ctx.current_frame_index();
            auto* dst = reinterpret_cast<Vertex*>(m_vertex_buffers[frameIndex].mapped_ptr()) + m_vertex_cursor;

            const DSA::Vector2<float> root = points[0];
            uint32_t out_idx = 0;

            for (std::size_t i = 1; i + 1 < points.size(); ++i) {
                dst[out_idx++] = Vertex{ .position = root,          .rgba_packed = rgba_packed };
                dst[out_idx++] = Vertex{ .position = points[i],     .rgba_packed = rgba_packed };
                dst[out_idx++] = Vertex{ .position = points[i + 1], .rgba_packed = rgba_packed };
            }

            m_vertex_cursor += necessaryVertices;
        }

        // Appends pre-triangulated vertices directly
        void draw_triangles(const std::span<const Vertex> vertices) noexcept {
            if (vertices.empty() || m_active_cmd == VK_NULL_HANDLE) return;

            const auto count = static_cast<uint32_t>(vertices.size());
            if (m_vertex_cursor + count > kMaxVerticesPerFrame)
                return;

            const uint32_t frame_idx = m_frame_ctx.current_frame_index();
            auto* dst = reinterpret_cast<Vertex*>(m_vertex_buffers[frame_idx].mapped_ptr()) + m_vertex_cursor;

            std::memcpy(dst, vertices.data(), vertices.size_bytes());
            m_vertex_cursor += count;
        }

        [[nodiscard]] bool end_frame(RenderSurfaceTarget& target) noexcept {
            if (m_active_cmd == VK_NULL_HANDLE)
                return false;

            if (m_vertex_cursor > 0) {
                const std::uint32_t frameIndex = m_frame_ctx.current_frame_index();
                const auto [width, height] = target.extent();

                PolygonPushConstants pushConstants{
                    .vertex_buffer_addr = m_vertex_buffers[frameIndex].device_address(),
                    .viewport_width = static_cast<float>(width),
                    .viewport_height = static_cast<float>(height)
                };

                vkCmdBindPipeline(m_active_cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline.handle());
                vkCmdPushConstants(
                    m_active_cmd, m_pipeline.layout(), VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(pushConstants), &pushConstants
                );
                vkCmdDraw(m_active_cmd, m_vertex_cursor, 1, 0, 0);
            }

            const FrameStatus status = m_frame_ctx.end_frame(target.swapchain());
            m_active_cmd = VK_NULL_HANDLE;

            if (status == FrameStatus::OutOfDate) {
                const auto [width, height] = target.extent();
                (void)target.resize(width, height);
                return false;
            }

            return status == FrameStatus::Ready;
        }

        [[nodiscard]] bool initialize(
            VulkanContext& ctx,
            const RenderSurfaceTarget& target,
            const std::span<const uint32_t> vertexSpirv,
            const std::span<const uint32_t> fragmentSpirv
        ) noexcept {
            destroy();

            if (!m_frame_ctx.initialize(ctx.device))
                return false;

            const PipelineConfig pipeConfig{
                .vertex_spirv = vertexSpirv,
                .fragment_spirv = fragmentSpirv,
                .color_format = target.format(),
                .push_constant_size = sizeof(PolygonPushConstants),
                .push_constant_stages = VK_SHADER_STAGE_VERTEX_BIT,
                .cull_mode = VK_CULL_MODE_NONE, // Allow arbitrary 2D winding orders
                .alpha_blend = true
            };
            if (!m_pipeline.initialize(ctx.device, pipeConfig)) {
                destroy();
                return false;
            }

            const VkDeviceSize vb_bytes = kMaxVerticesPerFrame * sizeof(Vertex);
            for (auto& vb : m_vertex_buffers) {
                if (!vb.initialize(ctx.device, ctx.host_slab, vb_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) {
                    destroy();
                    return false;
                }
            }

            return true;
        }

#pragma endregion

    };

}

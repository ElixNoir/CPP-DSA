#pragma once

#pragma once

#include "Primitives/VulkanDevice.hpp"

#include <span>
#include <utility>

namespace Renderer {

    class VulkanPipeline {
    public:

#pragma region Definitions

        struct PipelineConfig {

            std::span<const std::uint32_t> vertex_spirv{};
            std::span<const std::uint32_t> fragment_spirv{};
            VkFormat color_format{ VK_FORMAT_B8G8R8A8_SRGB };
            VkFormat depth_format{ VK_FORMAT_UNDEFINED };
            std::uint32_t push_constant_size{ 0 };
            VkShaderStageFlags push_constant_stages{ VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT };
            VkPrimitiveTopology topology{ VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
            VkCullModeFlags cull_mode{ VK_CULL_MODE_BACK_BIT };
            VkFrontFace front_face{ VK_FRONT_FACE_COUNTER_CLOCKWISE };
            bool depth_test{ false };
            bool depth_write{ false };
            bool alpha_blend{ false };

        };

#pragma endregion

        [[nodiscard]] static VkShaderModule create_shader_module(VkDevice device, std::span<const std::uint32_t> spirv) noexcept {
            if (spirv.empty())
                return VK_NULL_HANDLE;

            const VkShaderModuleCreateInfo info{
                .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                .codeSize = spirv.size_bytes(),
                .pCode = spirv.data()
            };

            VkShaderModule module = VK_NULL_HANDLE;
            if (vkCreateShaderModule(device, &info, nullptr, &module) != VK_SUCCESS)
                return VK_NULL_HANDLE;

            return module;
        }

    protected:

#pragma region Properties

        VkDevice m_device{ VK_NULL_HANDLE };
        VkPipelineLayout m_layout{ VK_NULL_HANDLE };
        VkPipeline m_pipeline{ VK_NULL_HANDLE };

#pragma endregion

    public:

#pragma region Constructors

        VulkanPipeline() noexcept = default;

        VulkanPipeline(const VulkanPipeline&) = delete;
        VulkanPipeline& operator=(const VulkanPipeline&) = delete;

        VulkanPipeline(VulkanPipeline&& other) noexcept
        : m_device(std::exchange(other.m_device, VK_NULL_HANDLE)),
          m_layout(std::exchange(other.m_layout, VK_NULL_HANDLE)),
          m_pipeline(std::exchange(other.m_pipeline, VK_NULL_HANDLE)) {}

        VulkanPipeline& operator=(VulkanPipeline&& other) noexcept {
            if (this != &other) {
                destroy();

                m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
                m_layout = std::exchange(other.m_layout, VK_NULL_HANDLE);
                m_pipeline = std::exchange(other.m_pipeline, VK_NULL_HANDLE);
            }

            return *this;
        }

#pragma endregion

#pragma region Destructors

        ~VulkanPipeline() noexcept {
            destroy();
        }

        void destroy() noexcept {
            if (m_device != VK_NULL_HANDLE) {
                if (m_pipeline != VK_NULL_HANDLE) {
                    vkDestroyPipeline(m_device, m_pipeline, nullptr);
                    m_pipeline = VK_NULL_HANDLE;
                }

                if (m_layout != VK_NULL_HANDLE) {
                    vkDestroyPipelineLayout(m_device, m_layout, nullptr);
                    m_layout = VK_NULL_HANDLE;
                }
            }

            m_device = VK_NULL_HANDLE;
        }

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] constexpr VkPipeline handle() const noexcept { return m_pipeline; }
        [[nodiscard]] constexpr VkPipelineLayout layout() const noexcept { return m_layout; }

#pragma endregion

        [[nodiscard]] bool initialize(const VulkanDevice& device, const PipelineConfig& config) noexcept {
            destroy();
            m_device = device.handle();

            VkShaderModule vertexModule = create_shader_module(m_device, config.vertex_spirv);
            VkShaderModule fragmentModule = create_shader_module(m_device, config.fragment_spirv);
            if (vertexModule == VK_NULL_HANDLE || fragmentModule == VK_NULL_HANDLE) { // Handle shader module creation failure
                if (vertexModule != VK_NULL_HANDLE)
                    vkDestroyShaderModule(m_device, vertexModule, nullptr);
                if (fragmentModule != VK_NULL_HANDLE)
                    vkDestroyShaderModule(m_device, fragmentModule, nullptr);

                m_device = VK_NULL_HANDLE;

                return false;
            }

            // Pipeline Layout (Push Constants only for ultra-low overhead BDA rendering)
            VkPushConstantRange pushRange{
                .stageFlags = config.push_constant_stages,
                .offset = 0,
                .size = config.push_constant_size
            };

            VkPipelineLayoutCreateInfo layoutInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                .setLayoutCount = 0,
                .pSetLayouts = nullptr,
                .pushConstantRangeCount = config.push_constant_size > 0 ? 1u : 0u,
                .pPushConstantRanges = config.push_constant_size > 0 ? &pushRange : nullptr
            };

            if (vkCreatePipelineLayout(m_device, &layoutInfo, nullptr, &m_layout) != VK_SUCCESS) {
                vkDestroyShaderModule(m_device, vertexModule, nullptr);
                vkDestroyShaderModule(m_device, fragmentModule, nullptr);
                destroy();
                return false;
            }

            const std::array<VkPipelineShaderStageCreateInfo, 2> stages{{
                {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                    .stage = VK_SHADER_STAGE_VERTEX_BIT,
                    .module = vertexModule,
                    .pName = "main"
                },
                {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                    .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
                    .module = fragmentModule,
                    .pName = "main"
                }
            }};

            // Empty vertex input: vertices are read directly from BDA GPU pointers
            VkPipelineVertexInputStateCreateInfo vertexInput{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO
            };

            VkPipelineInputAssemblyStateCreateInfo inputAssembly{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                .topology = config.topology,
                .primitiveRestartEnable = VK_FALSE
            };

            VkPipelineViewportStateCreateInfo viewportState{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                .viewportCount = 1,
                .scissorCount = 1
            };

            VkPipelineRasterizationStateCreateInfo rasterizer{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                .depthClampEnable = VK_FALSE,
                .rasterizerDiscardEnable = VK_FALSE,
                .polygonMode = VK_POLYGON_MODE_FILL,
                .cullMode = config.cull_mode,
                .frontFace = config.front_face,
                .depthBiasEnable = VK_FALSE,
                .lineWidth = 1.0f
            };

            VkPipelineMultisampleStateCreateInfo multisampling{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT
            };

            VkPipelineDepthStencilStateCreateInfo depthStencil{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
                .depthTestEnable = config.depth_test ? VK_TRUE : VK_FALSE,
                .depthWriteEnable = config.depth_write ? VK_TRUE : VK_FALSE,
                .depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL // Ready for Reverse-Z
            };

            VkPipelineColorBlendAttachmentState blendAttachment{
                .blendEnable = config.alpha_blend ? VK_TRUE : VK_FALSE,
                .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
                .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                .colorBlendOp = VK_BLEND_OP_ADD,
                .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
                .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
                .alphaBlendOp = VK_BLEND_OP_ADD,
                .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                  VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT
            };

            VkPipelineColorBlendStateCreateInfo colorBlending{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                .attachmentCount = 1,
                .pAttachments = &blendAttachment
            };

            constexpr std::array dynamicStates = {
                VK_DYNAMIC_STATE_VIEWPORT,
                VK_DYNAMIC_STATE_SCISSOR
            };

            VkPipelineDynamicStateCreateInfo dynamicInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                .dynamicStateCount = static_cast<std::uint32_t>(dynamicStates.size()),
                .pDynamicStates = dynamicStates.data()
            };

            // Vulkan 1.3 Dynamic Rendering format attachment info
            VkPipelineRenderingCreateInfo renderingInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
                .colorAttachmentCount = 1,
                .pColorAttachmentFormats = &config.color_format,
                .depthAttachmentFormat = config.depth_format
            };

            VkGraphicsPipelineCreateInfo pipelineInfo{
                .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                .pNext = &renderingInfo,
                .stageCount = static_cast<std::uint32_t>(stages.size()),
                .pStages = stages.data(),
                .pVertexInputState = &vertexInput,
                .pInputAssemblyState = &inputAssembly,
                .pViewportState = &viewportState,
                .pRasterizationState = &rasterizer,
                .pMultisampleState = &multisampling,
                .pDepthStencilState = &depthStencil,
                .pColorBlendState = &colorBlending,
                .pDynamicState = &dynamicInfo,
                .layout = m_layout
            };

            const VkResult res = vkCreateGraphicsPipelines(
                m_device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &m_pipeline
            );

            vkDestroyShaderModule(m_device, vertexModule, nullptr);
            vkDestroyShaderModule(m_device, fragmentModule, nullptr);

            if (res != VK_SUCCESS) {
                destroy();
                return false;
            }

            return true;
        }

#pragma endregion

    };

}
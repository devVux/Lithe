#include "PipelineBuilder.hpp"

#include "ErrorType.hpp"
#include "Log.hpp"

#include <fstream>
#include <string>

namespace Lithe {

std::vector<uint32_t> loadBinary(const std::string& path) {
	LT_LOG_DEBUG(path);
	std::ifstream file(path, std::ios::binary | std::ios::ate);
	size_t		  size = (size_t) file.tellg();
	file.seekg(0);

	std::vector<uint32_t> data(size / 4);
	file.read((char*) data.data(), size);
	return data;
}

VkShaderModule createShaderModule(VkDevice device, const std::string& filepath) {
	auto code = loadBinary(filepath);

	VkShaderModuleCreateInfo createInfo = {};
	createInfo.sType					= VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	createInfo.codeSize					= code.size() * sizeof(uint32_t);
	createInfo.pCode					= code.data();

	VkShaderModule shaderModule;
	vkCreateShaderModule(device, &createInfo, NULL, &shaderModule);
	return shaderModule;
}

std::tuple<
	std::vector<VkDescriptorSetLayout>,
	std::expected<VkPipelineLayout, Lithe::E>,
	std::expected<VkPipeline, Lithe::E>>
PipelineBuilder::create(VkDevice device) {
	VkPipelineColorBlendAttachmentState colorBlendAttachment = {};
	colorBlendAttachment.blendEnable						 = VK_FALSE;
	colorBlendAttachment.colorWriteMask =
		VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

	VkPipelineColorBlendStateCreateInfo colorBlending = {};
	colorBlending.sType								  = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	colorBlending.attachmentCount					  = 1;
	colorBlending.pAttachments						  = &colorBlendAttachment;

	VkPipelineRenderingCreateInfo pipelineRenderingInfo = {};
	pipelineRenderingInfo.sType							= VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
	pipelineRenderingInfo.colorAttachmentCount			= 1;
	pipelineRenderingInfo.pColorAttachmentFormats		= &mColorAttachmentFormat;
	pipelineRenderingInfo.depthAttachmentFormat			= mDepthAttachmentFormat;

	auto vertShaderModule = createShaderModule(device, SHADERS_DIR "/util_vertex.spv");
	auto fragShaderModule = createShaderModule(device, SHADERS_DIR "/util_fragment.spv");

	VkPipelineShaderStageCreateInfo shaderStages[2] = {};
	shaderStages[0].sType							= VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	shaderStages[0].stage							= VK_SHADER_STAGE_VERTEX_BIT;
	shaderStages[0].module							= vertShaderModule;
	shaderStages[0].pName							= "main";

	shaderStages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	shaderStages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
	shaderStages[1].module = fragShaderModule;
	shaderStages[1].pName  = "main";

	VkPipelineVertexInputStateCreateInfo vertexInputInfo = {};
	vertexInputInfo.sType								 = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	vertexInputInfo.vertexBindingDescriptionCount		 = 1;
	vertexInputInfo.pVertexBindingDescriptions			 = &mBindingDescription;
	vertexInputInfo.vertexAttributeDescriptionCount		 = static_cast<uint32_t>(mAttributeDescriptions.size());
	vertexInputInfo.pVertexAttributeDescriptions		 = mAttributeDescriptions.data();

	VkPipelineInputAssemblyStateCreateInfo inputAssembly = {};
	inputAssembly.sType									 = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	inputAssembly.topology								 = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	inputAssembly.primitiveRestartEnable				 = VK_FALSE;

	VkPipelineViewportStateCreateInfo viewportState = {};
	viewportState.sType								= VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	viewportState.viewportCount						= 1;
	viewportState.scissorCount						= 1;

	VkPipelineRasterizationStateCreateInfo rasterizer = {};
	rasterizer.sType								  = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	rasterizer.depthClampEnable						  = VK_FALSE;
	rasterizer.rasterizerDiscardEnable				  = VK_FALSE;
	rasterizer.polygonMode							  = VK_POLYGON_MODE_FILL;
	rasterizer.lineWidth							  = 1.0f;
	rasterizer.cullMode								  = VK_CULL_MODE_BACK_BIT;
	rasterizer.frontFace							  = VK_FRONT_FACE_COUNTER_CLOCKWISE;
	rasterizer.depthBiasEnable						  = VK_FALSE;

	VkPipelineMultisampleStateCreateInfo multisampling = {};
	multisampling.sType								   = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	multisampling.sampleShadingEnable				   = VK_FALSE;
	multisampling.rasterizationSamples				   = VK_SAMPLE_COUNT_1_BIT;

	VkPipelineDepthStencilStateCreateInfo depthStencil = {};
	depthStencil.sType								   = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
	depthStencil.depthTestEnable					   = VK_TRUE;
	depthStencil.depthWriteEnable					   = VK_TRUE;
	depthStencil.depthCompareOp						   = VK_COMPARE_OP_LESS;
	depthStencil.depthBoundsTestEnable				   = VK_FALSE;
	depthStencil.stencilTestEnable					   = VK_FALSE;

	VkDynamicState dynamicStates[] = {
		VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_STENCIL_REFERENCE
	};

	VkPipelineDynamicStateCreateInfo dynamicState = {};
	dynamicState.sType							  = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
	dynamicState.dynamicStateCount				  = 2;
	dynamicState.pDynamicStates					  = dynamicStates;

	std::vector<VkDescriptorSetLayout> descriptorSetLayouts(mSetBindings.size());

	for (size_t i = 0; i < mSetBindings.size(); ++i) {
		VkDescriptorSetLayoutCreateInfo layoutInfo {};
		layoutInfo.sType		= VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
		layoutInfo.pNext		= nullptr;
		layoutInfo.bindingCount = static_cast<uint32_t>(mSetBindings[i].size());
		layoutInfo.pBindings	= mSetBindings[i].data();

		VkDescriptorSetLayoutBindingFlagsCreateInfoEXT flagsInfo {};
		std::vector<VkDescriptorBindingFlags>		   bindingFlags;

		if (mUseBindless && i == mBindlessSetIndex) {
			bindingFlags.assign(mSetBindings[i].size(), 0);
			bindingFlags[mBindlessBindingIndex] =
				VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;

			flagsInfo.sType			= VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO_EXT;
			flagsInfo.bindingCount	= static_cast<uint32_t>(bindingFlags.size());
			flagsInfo.pBindingFlags = bindingFlags.data();

			layoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
			layoutInfo.pNext = &flagsInfo;
		}

		vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr, &descriptorSetLayouts[i]);
	}

	VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
	pipelineLayoutInfo.sType					  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	pipelineLayoutInfo.setLayoutCount			  = static_cast<uint32_t>(descriptorSetLayouts.size());
	pipelineLayoutInfo.pSetLayouts				  = descriptorSetLayouts.data();

	VkPipelineLayout pipelineLayout;
	vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, &pipelineLayout);

	VkGraphicsPipelineCreateInfo pipelineInfo = {};
	pipelineInfo.sType						  = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	pipelineInfo.pNext						  = &pipelineRenderingInfo;
	pipelineInfo.stageCount					  = 2;
	pipelineInfo.pStages					  = shaderStages;
	pipelineInfo.pVertexInputState			  = &vertexInputInfo;
	pipelineInfo.pInputAssemblyState		  = &inputAssembly;
	pipelineInfo.pViewportState				  = &viewportState;
	pipelineInfo.pRasterizationState		  = &rasterizer;
	pipelineInfo.pMultisampleState			  = &multisampling;
	pipelineInfo.pDepthStencilState			  = &depthStencil;
	pipelineInfo.pColorBlendState			  = &colorBlending;
	pipelineInfo.pDynamicState				  = &dynamicState;
	pipelineInfo.layout						  = pipelineLayout;

	VkPipeline graphicsPipeline;
	vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &graphicsPipeline);

	vkDestroyShaderModule(device, vertShaderModule, nullptr);
	vkDestroyShaderModule(device, fragShaderModule, nullptr);

	return {descriptorSetLayouts, pipelineLayout, graphicsPipeline};
}

} // namespace Lithe

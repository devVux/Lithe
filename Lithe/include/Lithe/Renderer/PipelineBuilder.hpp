#pragma once

#include "ErrorType.hpp"

#include <expected>
#include <tuple>
#include <vector>
#include <vulkan/vulkan.h>

namespace Lithe {

class PipelineBuilder {
public:

	std::tuple<
		std::vector<VkDescriptorSetLayout>,
		std::expected<VkPipelineLayout, Lithe::E>,
		std::expected<VkPipeline, Lithe::E>>
	create(VkDevice device);

	PipelineBuilder& withExtent(VkExtent2D extent) {
		mExtent = extent;
		return *this;
	}

	PipelineBuilder& withColorAttachmentFormat(VkFormat format) {
		mColorAttachmentFormat = format;
		return *this;
	}

	PipelineBuilder& withDepthAttachmentFormat(VkFormat format) {
		mDepthAttachmentFormat = format;
		return *this;
	}

	PipelineBuilder& withVertexAttributes(std::vector<VkVertexInputAttributeDescription> attributes) {
		mAttributeDescriptions = std::move(attributes);
		return *this;
	}

	PipelineBuilder& withVertexBinding(VkVertexInputBindingDescription binding) {
		mBindingDescription = binding;
		return *this;
	}

	PipelineBuilder& withDescriptorSetBindings(std::vector<std::vector<VkDescriptorSetLayoutBinding>> setBindings) {
		mSetBindings = std::move(setBindings);
		return *this;
	}

	PipelineBuilder& withBindlessBinding(uint32_t setIndex, uint32_t bindingIndex) {
		mBindlessSetIndex	  = setIndex;
		mBindlessBindingIndex = bindingIndex;
		mUseBindless		  = true;
		return *this;
	}

private:

	VkExtent2D mExtent {};
	VkFormat   mColorAttachmentFormat = VK_FORMAT_UNDEFINED;
	VkFormat   mDepthAttachmentFormat = VK_FORMAT_D32_SFLOAT;

	VkVertexInputBindingDescription mBindingDescription {
		.binding = 0, .stride = sizeof(float) * 8, .inputRate = VK_VERTEX_INPUT_RATE_VERTEX
	};
	std::vector<VkVertexInputAttributeDescription> mAttributeDescriptions;

	std::vector<std::vector<VkDescriptorSetLayoutBinding>> mSetBindings;

	bool	 mUseBindless		   = false;
	uint32_t mBindlessSetIndex	   = 0;
	uint32_t mBindlessBindingIndex = 0;
};

} // namespace Lithe

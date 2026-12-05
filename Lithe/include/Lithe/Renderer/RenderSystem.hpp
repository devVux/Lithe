#pragma once

#include "DeviceStreamingStrategy.hpp"
#include "ForwardDecls.hpp"
#include "IResourceRepository.hpp"
#include "ISurface.hpp"
#include "RenderPacket.hpp"

#include <optional>
#include <set>
#include <string>

namespace Lithe {

using Extension = std::string;

struct QueueFamilyIndices {
	std::optional<uint32_t> graphicsFamily;
	std::optional<uint32_t> computeFamily;
	std::optional<uint32_t> transferFamily;
	std::optional<uint32_t> presentFamily;

	bool covers(uint32_t requiredQueues, bool needsPreset) const noexcept;
};

class RenderSystem {

public:

	~RenderSystem() noexcept;
	bool init(ISurface&, std::set<Extension> = {}) noexcept;

	void render(StreamingStrategy&, StaticRenderBundle&, DynamicRenderBundle&, const IResourceRepository&) noexcept;

private:

	void begin(VkCommandBuffer) const noexcept;
	void end(VkCommandBuffer) const noexcept;
	void renderStc(const StaticRenderBundle&, const IResourceRepository&) noexcept;

private:

	RAIIed<VkInstance> mInstance;
	RAIIed<VkDevice>   mDevice;
	VkPhysicalDevice   mPhysicalDevice;

	QueueFamilyIndices mIndices;

	RAIIed<VkSurfaceKHR>   mSurface;
	RAIIed<VkSwapchainKHR> mSwapchain;

	// RAIIed<VkPipeline>						   mPipeline;
	// RAIIed<VkPipelineLayout>				   mPipelineLayout;
	// RAIIed<std::vector<VkDescriptorSetLayout>> mDescriptorSetLayouts;
	// RAIIed<VkDescriptorPool> mDescriptorPool;

	RAIIed<VkCommandPool> mCommandPool;

	struct FrameResources {
		VkCommandBuffer scene;
		VkCommandBuffer overlay;
	};

	std::vector<FrameResources> mCommandBuffers;

	std::vector<VkImage>			 mSwapchainImages;
	RAIIed<std::vector<VkImageView>> mSwapchainImageViews;
	RAIIed<VkImageView>				 mDepthImageView;

	// MappedBuffer			  mVertexBuffer;
	// MappedBuffer			  mIndexBuffer;
	// MappedBuffer			  mMaterialBuffer;
	// MappedBuffer			  mTransformBuffer;
	// MappedBuffer			  mInstanceBuffer;
	// MappedBuffer			  mLightBuffer;
	// std::vector<MappedBuffer> mUniformBuffers;

	// RAIIed<VkSampler> mGlobalSampler;

	VkQueue mGraphicsQueue;
	VkQueue mPresentQueue;
	VkQueue mTransferQueue;

	RAIIed<std::vector<VkSemaphore>> mImageAvailableSemaphore;
	RAIIed<std::vector<VkSemaphore>> mRenderFinishedSemaphore;
	RAIIed<std::vector<VkFence>>	 mInFlightFence;
	RAIIed<std::vector<VkSemaphore>> mSceneRenderedSemaphore;
};

} // namespace Lithe

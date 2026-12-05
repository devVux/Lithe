#include "RenderSystem.hpp"

#include "Allocator.hpp"
#include "Clock.hpp"
#include "DeviceStreamingStrategy.hpp"
#include "DeviceUploadStrategy.hpp"
#include "ForwardDecls.hpp"
#include "Inits.cpp"
#include "Log.hpp"
#include "PipelineBuilder.hpp"
#include "RenderAllocationTracker.hpp"
#include "RenderGraph.hpp"
#include "RenderKey.hpp"
#include "RenderPacket.hpp"
#include "ResourceManager.hpp"
#include "SurfaceFactory.hpp"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <expected>
#include <glm/ext/matrix_transform.hpp>
#include <glm/fwd.hpp>
#include <set>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>
#define VULKAN_HPP_NO_TO_STRING
#include <vulkan/vulkan_to_string.hpp>

constexpr size_t operator""_KB(unsigned long long v) {
	return v * 1'024;
}

constexpr size_t operator""_MB(unsigned long long v) {
	return v * 1'024_KB;
}

constexpr size_t operator""_GB(unsigned long long v) {
	return v * 1'024_MB;
}

namespace Lithe {

static FrameIndex	  currentFrame {0};
static FramesInFlight framesInFlight {2};
static VkExtent2D	  swapchainExtent;

template<typename Handle, typename CreateInfo, typename CreateFn>
std::vector<Handle> createHandles(size_t count, const CreateInfo& info, CreateFn createFn, VkDevice device) {
	std::vector<Handle> vec(count, VK_NULL_HANDLE);
	for (auto& h : vec)
		createFn(device, &info, nullptr, &h);
	return vec;
}

static Pass geometryPass;

RenderSystem::~RenderSystem() noexcept {
	vkDeviceWaitIdle(mDevice);
}

static Graph		   graph;
static ResourceManager resourceManager;

bool RenderSystem::init(ISurface& surface, std::set<Extension> extensions) noexcept {

	extensions.insert("VK_KHR_surface");

#ifdef LT_DEBUG
	std::set<std::string> layers {"VK_LAYER_KHRONOS_validation"};

	extensions.insert("VK_EXT_debug_utils");

#else
	std::set<std::string> layers {};
#endif
	bool hasValidationLayer = !layers.empty() && Validation::satisfies(layers, {"VK_LAYER_KHRONOS_validation"});

	LT_LOG_DEBUG("Vulkan Extensions:");
	for (const auto& ext : extensions)
		LT_LOG_DEBUG("  - {}", ext);

	LT_LOG_DEBUG("Vulkan Layers:");
	for (const auto& layer : layers)
		LT_LOG_DEBUG("  - {}", layer);

	std::expected<InitContext, E> result;

	// TODO: remove `hasValidationLayer`
	result = Validation::createInstance(extensions, layers, hasValidationLayer)
				 .and_then([&](auto result) -> std::expected<InitContext, E> {
					 auto [instance, ctx] = result;
					 LT_LOG_INFO("Vulkan instance created");

					 mInstance = RAIIed<VkInstance>(instance, [hasValidationLayer, ctx](VkInstance instance) noexcept {
						 // TODO: do not check for validation layers, let ::destroyDebugUtilsMessenger check if `debugMessenger` is null
						 if (hasValidationLayer)
							 Validation::destroyDebugUtilsMessenger(instance, ctx.debugMessenger, nullptr);

						 if (instance)
							 vkDestroyInstance(instance, nullptr);
					 });

					 return ctx;
				 })
				 .and_then([&](InitContext ctx) -> std::expected<InitContext, E> {
					 LT_LOG_TRACE("Creating surface");

					 auto surf = SurfaceFactory::createSurface(mInstance, surface);
					 if (!surf)
						 return std::unexpected(surf.error());

					 mSurface = RAIIed<VkSurfaceKHR>(
						 *surf, [instance = static_cast<VkInstance>(mInstance)](VkSurfaceKHR surface) noexcept {
							 if (surface)
								 vkDestroySurfaceKHR(instance, surface, nullptr);
						 }
					 );

					 LT_LOG_INFO("Surface created");
					 return ctx;
				 })
				 .and_then([&](InitContext ctx) -> std::expected<InitContext, E> {
					 LT_LOG_TRACE("Selecting physical device");

					 return Device::enumeratePhysicalDevices(mInstance)
						 .and_then([&](auto devices) {
							 return Device::selectPhysicalDevice(devices, mSurface, VK_QUEUE_GRAPHICS_BIT);
						 })
						 .transform([&](VkPhysicalDevice device) {
							 mPhysicalDevice = device;
							 mIndices		 = Device::findQueueFamilies(device, mSurface);
							 LT_LOG_INFO("Physical device selected");
							 return ctx;
						 });
				 })
				 .and_then([&](InitContext ctx) -> std::expected<InitContext, E> {
					 LT_LOG_TRACE("Creating logical device");

					 // TODO: provide required queues
					 auto device = Device::create(mPhysicalDevice, mIndices);
					 if (!device)
						 return std::unexpected(device.error());

					 mDevice = RAIIed<VkDevice>(*device, [](VkDevice device) noexcept {
						 if (device)
							 vkDestroyDevice(device, nullptr);
					 });

					 vkGetDeviceQueue(mDevice, *mIndices.graphicsFamily, 0, &mGraphicsQueue);
					 vkGetDeviceQueue(mDevice, *mIndices.presentFamily, 0, &mPresentQueue);
					 vkGetDeviceQueue(mDevice, *mIndices.transferFamily, 0, &mTransferQueue);

					 LT_LOG_INFO("Logical device + queues ready");
					 return ctx;
				 })
				 .and_then([&](InitContext ctx) -> std::expected<InitContext, E> {
					 LT_LOG_TRACE("Creating swapchain size {}x{}", surface.size().width, surface.size().height);

					 auto result = Swapchain::create(
						 mPhysicalDevice, mDevice, mSurface,
						 {.width = surface.size().width, .height = surface.size().height}, mIndices
					 );
					 if (!result)
						 return std::unexpected(result.error());

					 mSwapchain = RAIIed<VkSwapchainKHR>(
						 result->swapchain, [device = static_cast<VkDevice>(mDevice)](VkSwapchainKHR sc) noexcept {
							 if (sc)
								 vkDestroySwapchainKHR(device, sc, nullptr);
						 }
					 );

					 ctx.surfaceFormat = result->surfaceFormat;
					 ctx.extent		   = result->extent;

					 LT_LOG_INFO("Swapchain created:");
					 LT_LOG_INFO("	- Size {}x{}", result->extent.width, result->extent.height);
					 // LT_LOG_INFO("	- Present mode {}", vk::to_string(result->presentMode));
					 // LT_LOG_INFO("	- Format {}", vk::to_string(result->surfaceFormat));

					 return ctx;
				 })
				 .and_then([&](InitContext ctx) -> std::expected<InitContext, E> {
					 uint32_t count;
					 vkGetSwapchainImagesKHR(mDevice, mSwapchain, &count, nullptr);
					 mSwapchainImages.resize(count);
					 vkGetSwapchainImagesKHR(mDevice, mSwapchain, &count, mSwapchainImages.data());

					 LT_LOG_TRACE("Creating {} image views", count);

					 mSwapchainImageViews.get().reserve(count);

					 for (auto img : mSwapchainImages) {
						 VkImageView		   view;
						 VkImageViewCreateInfo info {
							 .sType			   = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
							 .image			   = img,
							 .viewType		   = VK_IMAGE_VIEW_TYPE_2D,
							 .format		   = VK_FORMAT_B8G8R8A8_UNORM,
							 .subresourceRange = {
												  .aspectMask	 = VK_IMAGE_ASPECT_COLOR_BIT,
												  .baseMipLevel	 = 0,
												  .levelCount	 = 1,
												  .baseArrayLayer = 0,
												  .layerCount	 = 1
							 }
						 };

						 if (vkCreateImageView(mDevice, &info, nullptr, &view) != VK_SUCCESS)
							 return std::unexpected(E::Unknown);

						 mSwapchainImageViews.get().emplace_back(view);
					 }

					 LT_LOG_INFO("Image views created");
					 return ctx;
				 })
				 .and_then([&](InitContext ctx) -> std::expected<InitContext, E> {
					 LT_LOG_TRACE("Creating command pool");

					 VkCommandPoolCreateInfo poolInfo {};
					 poolInfo.sType			   = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
					 poolInfo.flags			   = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
					 poolInfo.queueFamilyIndex = mIndices.graphicsFamily.value();

					 VkCommandPool commandPool;
					 if (vkCreateCommandPool(mDevice, &poolInfo, nullptr, &commandPool) != VK_SUCCESS)
						 return std::unexpected {E::Unknown};

					 mCommandPool = RAIIed<VkCommandPool>(
						 commandPool, [device = static_cast<VkDevice>(mDevice)](VkCommandPool pool) noexcept {
							 if (pool)
								 vkDestroyCommandPool(device, pool, nullptr);
						 }
					 );

					 LT_LOG_INFO("Command pool created");
					 return ctx;
				 })
				 .and_then([&](InitContext ctx) -> std::expected<InitContext, E> {
					 LT_LOG_TRACE("Creating command buffers");

					 VkCommandBufferAllocateInfo allocInfo {};
					 allocInfo.sType			  = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
					 allocInfo.commandPool		  = mCommandPool;
					 allocInfo.level			  = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
					 // TODO: improve cmd buffers count
					 allocInfo.commandBufferCount = framesInFlight * 3;

					 // std::vector<VkCommandBuffer> flat(framesInFlight * 3);

					 // if (vkAllocateCommandBuffers(mDevice, &allocInfo, flat.data()) != VK_SUCCESS)
					 //    return std::unexpected {E::Unknown};

					 // mCommandBuffers.resize(nFramesInFlight);
					 // for (uint32_t i = 0; i < nFramesInFlight; ++i) {
					 //    mCommandBuffers[i].scene	= flat[i * 3 + 0];
					 //    // mCommandBuffers[i].hud		= flat[i * 3 + 1];
					 //    mCommandBuffers[i].overlay = flat[i * 3 + 2];
					 //}

					 LT_LOG_INFO("Command buffers ready");
					 return ctx;
				 })
				 .or_else([](E e) -> std::expected<InitContext, E> {
					 LT_LOG_CRITICAL("Renderer init failed");
					 return std::unexpected(e);
				 });

	if (!result)
		return false;

	swapchainExtent.width  = result->extent.width;
	swapchainExtent.height = result->extent.height;

	// debugLayer.init(
	//	dispatcher, mInstance, mPhysicalDevice, mDevice, mGraphicsQueue, mIndices.graphicsFamily.value(),
	//	(LtFormat) result->surfaceFormat.format, 2, mSwapchainImages.size(),
	//	{swapchainExtent.width, swapchainExtent.height}
	//);
	// ui.init(dispatcher, input, cache);

	// mAllocator = Allocator(mPhysicalDevice, mDevice, mInstance);

	// mVertexBuffer = createMappedBuffer(1_GB, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT);

	// mIndexBuffer = createMappedBuffer(100_MB, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT);

	// mInstanceBuffer = createMappedBuffer(
	//	Render::MaxInstances * sizeof(Render::InstanceData),
	//	VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT
	//);

	// mTransformBuffer =
	//	createMappedBuffer(100_MB, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT);

	// mMaterialBuffer = createMappedBuffer(
	//	Render::MaxMaterials * sizeof(Render::MaterialData),
	//	VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT
	//);

	// mLightBuffer = createMappedBuffer(
	//	Render::MaxLights * sizeof(Render::LightData),
	//	VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT
	//);

	// mUniformBuffers.resize(nFramesInFlight);
	// for (size_t i = 0; i < nFramesInFlight; i++)
	//	mUniformBuffers[i] = createMappedBuffer(
	//		sizeof(Render::CameraUBO), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT
	//	);

	size_t n = mSwapchainImages.size();

	auto createSemaphores = [device = static_cast<VkDevice>(mDevice)](
								std::size_t			  count,
								VkSemaphoreCreateInfo semInfo = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO}
							) {
		auto vec = createHandles<VkSemaphore>(count, semInfo, vkCreateSemaphore, device);

		return RAIIed<std::vector<VkSemaphore>>(vec, [device = static_cast<VkDevice>(device)](const auto& semaphores) {
			for (auto* sem : semaphores)
				if (sem)
					vkDestroySemaphore(device, sem, nullptr);
		});
	};
	auto createFences = [device = static_cast<VkDevice>(mDevice)](
							std::size_t count, VkFenceCreateInfo info = {
												   .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
												   .flags = VK_FENCE_CREATE_SIGNALED_BIT,
											   }
						) {
		auto vec = createHandles<VkFence>(count, info, vkCreateFence, device);

		return RAIIed<std::vector<VkFence>>(vec, [device = static_cast<VkDevice>(device)](const auto& fences) noexcept {
			for (auto* fence : fences)
				if (fence)
					vkDestroyFence(device, fence, nullptr);
		});
	};

	mRenderFinishedSemaphore = createSemaphores(n);
	mImageAvailableSemaphore = createSemaphores(n);
	mSceneRenderedSemaphore	 = createSemaphores(n);
	mInFlightFence			 = createFences(n);
	auto createBlock		 = [device		   = static_cast<VkDevice>(mDevice),
								physicalDevice = static_cast<VkPhysicalDevice>(mPhysicalDevice)](
								   VkDeviceSize capacity, VkMemoryPropertyFlags properties, uint32_t memoryTypeBits
							   ) -> std::expected<DeviceMemoryBlock, AE> {
		VkPhysicalDeviceMemoryProperties memProps;
		vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProps);

		uint32_t memoryTypeIndex = UINT32_MAX;
		for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
			if ((memoryTypeBits & (1 << i)) && (memProps.memoryTypes[i].propertyFlags & properties) == properties) {
				memoryTypeIndex = i;
				break;
			}
		}
		if (memoryTypeIndex == UINT32_MAX)
			return std::unexpected(AE::NoSuitableMemoryType);

		VkMemoryAllocateInfo allocInfo {
			.sType			 = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
			.allocationSize	 = capacity,
			.memoryTypeIndex = memoryTypeIndex,
		};

		VkDeviceMemory block;
		if (vkAllocateMemory(device, &allocInfo, nullptr, &block) != VK_SUCCESS)
			return std::unexpected(AE::AllocationFailed);

		return DeviceMemoryBlock {device, block, capacity};
	};

	auto builder = PersistentResourceBuilder()
					   .addVertexBuffer<Render::Vertex>("vertex", 10)
					   .addIndexBuffer<Render::Index>("index", 100)
					   //.addStorageBuffer<Render::MaterialData>("materials", Render::MaxInstances)
					   .addDepthImage("sceneDepth", result->extent, result->surfaceFormat.format);

	auto deviceLocalStructs = builder.create(mDevice, framesInFlight);

	using Resource = std::variant<VkBuffer, VkImage>;

	struct AggregatedRequirements {
		std::vector<std::pair<Resource, VkMemoryRequirements>> reqs;
		VkDeviceSize										   totalSize {0};
		uint32_t											   memoryTypeBits {~0u};
	};

	auto queryRequirements = [this](PersistentResources& decls) {
		AggregatedRequirements out;

		for (const auto& [name, handle] : decls.vertexBuffers) {
			VkMemoryRequirements req;
			vkGetBufferMemoryRequirements(mDevice, handle, &req);
			out.totalSize	   += req.size;
			out.memoryTypeBits &= req.memoryTypeBits;

			out.reqs.push_back({handle, req});
		}

		for (const auto& [name, handle] : decls.indexBuffers) {
			VkMemoryRequirements req;
			vkGetBufferMemoryRequirements(mDevice, handle, &req);
			out.totalSize	   += req.size;
			out.memoryTypeBits &= req.memoryTypeBits;

			out.reqs.push_back({handle, req});
		}

		// uniforms have the same descriptor
		for (const auto& [name, handles] : decls.uniformBuffers) {
			VkMemoryRequirements req;
			vkGetBufferMemoryRequirements(mDevice, handles[0], &req);
			out.totalSize	   += req.size;
			out.memoryTypeBits &= req.memoryTypeBits;

			for (int i = 0; i < framesInFlight; i++)
				out.reqs.push_back({handles[i], req});
		}

		return out;
	};

	auto deviceLocalReqs = queryRequirements(*deviceLocalStructs);

	auto deviceLocalBlock =
		*createBlock(deviceLocalReqs.totalSize, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, deviceLocalReqs.memoryTypeBits);

	auto allocBuffers = [device = static_cast<VkDevice>(mDevice)](
							const decltype(AggregatedRequirements::reqs)& reqs, VkDeviceMemory memory,
							FreeListAllocator& allocator
						) -> std::expected<void, AE> {
		for (const auto& [res, req] : reqs) {
			auto allocation = allocator.allocate(req.size, req.alignment);
			if (!allocation)
				return std::unexpected(AE::AllocationFailed);

			return std::visit(
				overloads {
					[&](VkBuffer buffer) -> std::expected<void, AE> {
						if (vkBindBufferMemory(device, buffer, memory, allocation->offset) != VK_SUCCESS) {
							allocator.free(*allocation);
							vkDestroyBuffer(device, buffer, nullptr);
							return std::unexpected(AE::BindFailed);
						}
						return {};
					},
					[&](VkImage image) -> std::expected<void, AE> {
						if (vkBindImageMemory(device, image, memory, allocation->offset) != VK_SUCCESS) {
							allocator.free(*allocation);
							vkDestroyImage(device, image, nullptr);
							return std::unexpected(AE::BindFailed);
						}
						return {};
					},
				},
				res
			);
		}
		return {};
	};

	FreeListAllocator dlAlloc(deviceLocalBlock.capacity());
	assert(allocBuffers(deviceLocalReqs.reqs, deviceLocalBlock.memory(), dlAlloc).has_value());

	/*
		builder.clearAll().addUniformBuffer<Render::CameraUBO>("ubo_camera");
		auto hostVisibleStructs = builder.create(mDevice, framesInFlight);
		auto hostVisibleBlock	= *createBlock(
			hostVisibleStructs->totalSize, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, hostVisibleStructs->memoryTypeBits
		);


	FreeListAllocator hvAlloc(hostVisibleBlock.capacity());

	assert(
		allocBuffers(hostVisibleStructs->bufferReqs, hostVisibleBlock.memory(), hvAlloc, resourceManager).has_value()
	);
	*/

	// TODO: also manage swapchain images
	// resourceManager.register();

	std::vector<VkImageView> depthViews;
	depthViews.reserve(framesInFlight);

	for (std::size_t i = 0; i < framesInFlight; i++) {

		if (auto depthImage = resourceManager.getImage("sceneDepth", FrameIndex {i}); depthImage) {
			VkImageViewCreateInfo depthViewInfo {
				.sType			  = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
				.image			  = *depthImage,
				.viewType		  = VK_IMAGE_VIEW_TYPE_2D,
				.format			  = VK_FORMAT_D32_SFLOAT,
				.subresourceRange = {
									 .aspectMask		= VK_IMAGE_ASPECT_DEPTH_BIT,
									 .baseMipLevel	= 0,
									 .levelCount		= 1,
									 .baseArrayLayer = 0,
									 .layerCount		= 1,
									 }
			};
			VkImageView depthImageView;
			assert(vkCreateImageView(mDevice, &depthViewInfo, nullptr, &depthImageView) == VK_SUCCESS);

			depthViews.emplace_back(depthImageView);
		}
	}

	auto self0 = std::make_shared<PassOpts>();
	Pass cameraPass;
	cameraPass.name	  = "cameraPass";
	cameraPass.writes = {
		{UniformBuffer {"cameraUBO", VkShaderStageFlagBits::VK_SHADER_STAGE_VERTEX_BIT}},
	};
	self0->executeFn = [](const PassOpts& self, AA aa) {
		const static auto writeMapped = []<typename T>(MappedBuffer& buffer, const T& value) {
			auto src = std::as_bytes(std::span {&value, 1});
			assert(buffer.size >= src.size());
			auto dst = std::span {static_cast<std::byte*>(buffer.mapped), buffer.size};
			std::ranges::copy(src, dst.begin());
		};

		// TODO: move `writeMapped` into MappedBuffer
		auto res = aa.writes.uniformBuffers.at("cameraUBO").and_then([&](auto buffer) -> std::expected<void, E2> {
			auto viewProjection = aa.bundle.camera->viewProjection();
			writeMapped(buffer, viewProjection);
			return {};
		});
	};

	Pass geometryPass;
	geometryPass.name = "GeometryPass";

	geometryPass.reads = {
		{UniformBuffer {"cameraUBO", VkShaderStageFlagBits::VK_SHADER_STAGE_VERTEX_BIT}},
	};

	geometryPass.writes = {
		//{"sceneColor", AttachmentType::COLOR_ATTACHMENT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
		//{"sceneDepth", AttachmentType::DEPTH_ATTACHMENT, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL}

		//{"swapchain_image", AttachmentType::STORAGE_IMAGE_WRITE, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL},
	};

	auto self = std::make_shared<PassOpts>();

	self->initFn = [&](PassOpts& self, const std::vector<ReadResources>& reads,
					   const std::vector<WriteResources>& writes) -> std::expected<void, E2> {
		LT_LOG_TRACE("Creating geomerty pipeline");

		std::vector<VkDescriptorSetLayoutBinding> set0Bindings {
			{
				// camera
				.binding			= 0,
				.descriptorType		= VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
				.descriptorCount	= 1,
				.stageFlags			= VK_SHADER_STAGE_VERTEX_BIT,
				.pImmutableSamplers = nullptr,
			 },
			//{
			//	// global sampler
			//	.binding			= 0,
			//	.descriptorType		= VK_DESCRIPTOR_TYPE_SAMPLER,
			//	.descriptorCount	= 1,
			//	.stageFlags			= VK_SHADER_STAGE_FRAGMENT_BIT,
			//	.pImmutableSamplers = nullptr,
			// },
			//{
			//	// textures
			//	.binding			= 1,
			//	.descriptorType		= VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
			//	.descriptorCount	= 10,
			//	.stageFlags			= VK_SHADER_STAGE_FRAGMENT_BIT,
			//	.pImmutableSamplers = nullptr,
			// },
		};
		std::vector<VkDescriptorSetLayoutBinding> set1Bindings {
			{
				// material buffer
				.binding			= 0,
				.descriptorType		= VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
				.descriptorCount	= 1,
				.stageFlags			= VK_SHADER_STAGE_FRAGMENT_BIT,
				.pImmutableSamplers = nullptr,
			 },
			{
				// light buffer
				.binding			= 1,
				.descriptorType		= VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
				.descriptorCount	= 1,
				.stageFlags			= VK_SHADER_STAGE_FRAGMENT_BIT,
				.pImmutableSamplers = nullptr,
			 }
		};
		std::vector<VkDescriptorSetLayoutBinding> set2Bindings {
			{
				// instance buffer
				.binding			= 0,
				.descriptorType		= VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
				.descriptorCount	= 1,
				.stageFlags			= VK_SHADER_STAGE_VERTEX_BIT,
				.pImmutableSamplers = nullptr,
			 },
			{
				// transform buffer
				.binding			= 1,
				.descriptorType		= VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
				.descriptorCount	= 1,
				.stageFlags			= VK_SHADER_STAGE_VERTEX_BIT,
				.pImmutableSamplers = nullptr,
			 },
		};

		auto [descriptorLayouts, pipelineLayout, pipeline] =
			PipelineBuilder()
				.withExtent(result->extent)
				.withColorAttachmentFormat(result->surfaceFormat.format)
				.withVertexAttributes({
					{
						.location = 0,
						.binding  = 0,
						.format	  = VK_FORMAT_R32G32B32_SFLOAT,
						.offset	  = 0,
					 },
					{
						.location = 1,
						.binding  = 0,
						.format	  = VK_FORMAT_R32G32B32_SFLOAT,
						.offset	  = sizeof(float) * 3,
					 },
					//{
					//	.location = 2,
					//	.binding  = 0,
					//	.format	  = VK_FORMAT_R32G32_SFLOAT,
					//	.offset	  = sizeof(float) * 6,
					// },
		})
				.withDescriptorSetBindings({set0Bindings})
				//.withBindlessBinding(0, 1) // set index, binding index
				.create(mDevice);

		// if (!pipelineLayout || !pipeline)
		//	return std::unexpected(E2::UsageMismatch);

		self.descriptorSetLayouts = RAIIed<std::vector<VkDescriptorSetLayout>>(
			descriptorLayouts,
			[device = static_cast<VkDevice>(mDevice)](std::vector<VkDescriptorSetLayout> setLayouts) noexcept {
				for (auto& layout : setLayouts)
					vkDestroyDescriptorSetLayout(device, layout, nullptr);
			}
		);

		self.pipelineLayout = RAIIed<VkPipelineLayout>(
			*pipelineLayout, [device = static_cast<VkDevice>(mDevice)](VkPipelineLayout layout) noexcept {
				if (layout)
					vkDestroyPipelineLayout(device, layout, nullptr);
			}
		);

		self.pipeline =
			RAIIed<VkPipeline>(*pipeline, [device = static_cast<VkDevice>(mDevice)](VkPipeline pipeline) noexcept {
				if (pipeline)
					vkDestroyPipeline(device, pipeline, nullptr);
			});

		std::vector<VkDescriptorPoolSize> poolSizes {
			// set 0
			{.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = static_cast<uint32_t>(framesInFlight)},

			{		 .type = VK_DESCRIPTOR_TYPE_SAMPLER,									 .descriptorCount = 1},
			{ .type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,								   .descriptorCount = 1 * 10},

			// set 1
			{.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,										.descriptorCount = 2},

			// set 2
			{.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,										.descriptorCount = 2},
		};

		VkDescriptorPoolCreateInfo poolInfo {};
		poolInfo.sType		   = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
		poolInfo.flags		   = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
		poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
		poolInfo.pPoolSizes	   = poolSizes.data();
		poolInfo.maxSets	   = static_cast<uint32_t>(framesInFlight * 3);

		VkDescriptorPool descriptorPool;
		assert(vkCreateDescriptorPool(mDevice, &poolInfo, nullptr, &descriptorPool) == VK_SUCCESS);

		self.descriptorPool = RAIIed<VkDescriptorPool>(
			descriptorPool, [device = static_cast<VkDevice>(mDevice)](VkDescriptorPool pool) noexcept {
				if (pool)
					vkDestroyDescriptorPool(device, pool, nullptr);
			}
		);

		// 3 sets total
		self.dynamicDescriptorSets.resize(framesInFlight, std::vector<VkDescriptorSet>(1));

		{ // set 0
			for (auto i = 0; i < framesInFlight; i++) {

				VkDescriptorSetAllocateInfo allocInfo {};
				allocInfo.sType				 = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
				allocInfo.descriptorPool	 = descriptorPool;
				allocInfo.descriptorSetCount = 1;
				allocInfo.pSetLayouts		 = &descriptorLayouts[0];

				vkAllocateDescriptorSets(mDevice, &allocInfo, &self.dynamicDescriptorSets[i][0]);

				// Camera UBO
				VkDescriptorBufferInfo bufferInfo {};
				bufferInfo.buffer = *reads.at(i).uniformBuffers.at("cameraUBO");
				bufferInfo.offset = 0;
				bufferInfo.range  = VK_WHOLE_SIZE;

				VkWriteDescriptorSet descriptorWrite {};
				descriptorWrite.sType			= VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				descriptorWrite.dstSet			= self.dynamicDescriptorSets[i][0];
				descriptorWrite.dstBinding		= 0;
				descriptorWrite.dstArrayElement = 0;
				descriptorWrite.descriptorType	= VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
				descriptorWrite.descriptorCount = 1;
				descriptorWrite.pBufferInfo		= &bufferInfo;

				vkUpdateDescriptorSets(mDevice, 1, &descriptorWrite, 0, nullptr);
			}
		}

		auto& persistentDescriptorSets = self.persistentDescriptorSets;
		persistentDescriptorSets.resize(framesInFlight, VK_NULL_HANDLE);
		// We leave mPersistentDescriptorSets[set = 0] null for clarity.
		// Otherwise, referencing it as 0 could be mistaken for the per-frame (dynamic) descriptor set.

		{	// Set 1
			//	VkDescriptorSetAllocateInfo allocInfo {};
			//	allocInfo.sType				 = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
			//	allocInfo.descriptorPool	 = descriptorPool;
			//	allocInfo.descriptorSetCount = 1;
			//	allocInfo.pSetLayouts		 = &descriptorLayouts[1];

			//	vkAllocateDescriptorSets(mDevice, &allocInfo, &persistentDescriptorSets[1]);

			//	// MaterialBuffer
			//	VkDescriptorBufferInfo materialBufferInfo {
			//		.buffer = std::get<VkBuffer>(mMaterialBuffer),
			//		.offset = 0,
			//		.range	= VK_WHOLE_SIZE,
			//	};

			//	VkWriteDescriptorSet materialWrite {
			//		.sType			 = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
			//		.dstSet			 = persistentDescriptorSets[1],
			//		.dstBinding		 = 2,
			//		.dstArrayElement = 0,
			//		.descriptorCount = 1,
			//		.descriptorType	 = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			//		.pBufferInfo	 = &materialBufferInfo,
			//	};

			//	// LightBuffer
			//	VkDescriptorBufferInfo lightBufferInfo {
			//		.buffer = mLightBuffer.handle,
			//		.offset = 0,
			//		.range	= VK_WHOLE_SIZE,
			//	};

			//	VkWriteDescriptorSet lightWrite {
			//		.sType			 = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
			//		.dstSet			 = persistentDescriptorSets[1],
			//		.dstBinding		 = 3,
			//		.dstArrayElement = 0,
			//		.descriptorCount = 1,
			//		.descriptorType	 = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			//		.pBufferInfo	 = &lightBufferInfo,
			//	};

			//	VkWriteDescriptorSet writes[] = {materialWrite, lightWrite};
			//	vkUpdateDescriptorSets(mDevice, 2, writes, 0, nullptr);
		}

		{	// Set 2
			//	VkDescriptorSetAllocateInfo allocInfo {};
			//	allocInfo.sType				 = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
			//	allocInfo.descriptorPool	 = descriptorPool;
			//	allocInfo.descriptorSetCount = 1;
			//	allocInfo.pSetLayouts		 = &descriptorLayouts[2];

			//	vkAllocateDescriptorSets(mDevice, &allocInfo, &persistentDescriptorSets[2]);

			//	// InstanceBuffer
			//	VkDescriptorBufferInfo instanceBufferInfo {
			//		.buffer = mInstanceBuffer.handle,
			//		.offset = 0,
			//		.range	= VK_WHOLE_SIZE,
			//	};

			//	VkWriteDescriptorSet instanceWrite {
			//		.sType			 = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
			//		.dstSet			 = persistentDescriptorSets[2],
			//		.dstBinding		 = 0,
			//		.dstArrayElement = 0,
			//		.descriptorCount = 1,
			//		.descriptorType	 = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			//		.pBufferInfo	 = &instanceBufferInfo,
			//	};

			//	// TransformBuffer
			//	VkDescriptorBufferInfo transformBufferInfo {};
			//	transformBufferInfo.buffer = mTransformBuffer.handle;
			//	transformBufferInfo.offset = 0;
			//	transformBufferInfo.range  = VK_WHOLE_SIZE;

			//	VkWriteDescriptorSet descriptorWrite {};
			//	descriptorWrite.sType			= VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			//	descriptorWrite.dstSet			= persistentDescriptorSets[2];
			//	descriptorWrite.dstBinding		= 1;
			//	descriptorWrite.dstArrayElement = 0;
			//	descriptorWrite.descriptorType	= VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			//	descriptorWrite.descriptorCount = 1;
			//	descriptorWrite.pBufferInfo		= &transformBufferInfo;

			//	// Write both at once
			//	VkWriteDescriptorSet writes[] = {instanceWrite, descriptorWrite};
			//	vkUpdateDescriptorSets(mDevice, 2, writes, 0, nullptr);
		}

		LT_LOG_INFO("Graphics pipeline ready");
		return {};
	};

	self->executeFn = [&](const PassOpts& self, AA aa) {
		VkDeviceSize offsets = 0;
		// vkCmdBindVertexBuffers(cmd, 0, 1, &ctx.vertexBuffer, &offsets);
		// vkCmdBindIndexBuffer(cmd, ctx.indexBuffer, 0, VK_INDEX_TYPE_UINT32);

		// r.uniformBuffers["cameraUBO"];

		/*
		vkCmdBindDescriptorSets(
			cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, self.pipelineLayout, 1,
			self.persistentDescriptorSets.size() - 1, // except set 0
			self.persistentDescriptorSets.data() + 1, 0, nullptr
		);

		vkCmdBindDescriptorSets(
			cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, self.pipelineLayout, 0,
			self.dynamicDescriptorSets[context.index].size(), opts.dynamicDescriptorSets[currentFrame].data(), 0,
			nullptr
		);
		*/

		// for (const auto& draw : draws)
		// vkCmdDrawIndexed(
		//		cmd, draw.indexCount, draw.instanceCount, draw.firstIndex, draw.vertexOffset, draw.firstInstance
		//	);
	};

	/*
	self->updateFn = [](const DynamicRenderBundle& bundle, const IResourceRepository&, const WriteResources& writes) {

	};
	*/

	geometryPass.setup = self;

	Graph graph;
	graph.addPass(std::move(geometryPass));

	static ResourceResolver resolver;
	static Scheduler		scheduler;

	static std::vector<std::unique_ptr<IBarrierStrategy>> strategies;
	strategies.push_back(std::make_unique<BufferBarrierStrategy>());
	strategies.push_back(std::make_unique<ImageBarrierStrategy>());
	static DependencyBuilder dependencyBuilder(std::move(strategies));

	if (auto r = graph.init(resourceManager, resolver, dependencyBuilder, scheduler); !r) {
		// handle r.error()
	}

	return true;
}

uint32_t imageIndex = 0;

// static RenderStats debug;
static Clock clock;

RenderAllocationTracker tracker;
WholeUploadStrategy		uploader;

void RenderSystem::render(
	StreamingStrategy&		   streamer,
	StaticRenderBundle&		   staticBundle,
	DynamicRenderBundle&	   dynamicBundle,
	const IResourceRepository& repo
) noexcept {

	for (auto id : streamer.meshesToLoad()) {
		if (/*cache.isResident(id) && */ uploader.isUploaded(id))
			continue;

		if (auto mesh = repo.getMesh(id)) {
			const auto& meshData = mesh->get();

			std::vector<Render::Vertex> vertices;
			vertices.reserve(meshData.positions.size());
			for (std::size_t i = 0; i < meshData.positions.size(); ++i)
				vertices.push_back(Render::Vertex {meshData.positions[i], meshData.normals[i], meshData.uvs[i]});

			uploader.upload(
				resourceManager, UploadRequest {
									 .id	   = id,
									 .vertices = std::span(vertices),
									 .indices  = std::span(meshData.indices),
									 //.meshDataaterials = std::span(meshData.materials),
								 }
			);
			auto alloc = tracker.addMesh(id, meshData.positions.size(), meshData.indices.size());
			if (!alloc)
				LT_LOG_ERROR("Alloc failed");
		}
	}

	for (auto id : streamer.meshesToEvict()) {
		// uploader.free(id);
		// cache.evict(id);
	}

	// TODO: call renderStc and build the draw calls array
	// graph.execute({/*cmd*/}, {});

	//	vkWaitForFences(mDevice, 1, &mInFlightFence.get()[currentFrame], VK_TRUE, UINT64_MAX);
	//	vkResetFences(mDevice, 1, &mInFlightFence.get()[currentFrame]);
	//
	vkAcquireNextImageKHR(
		mDevice, mSwapchain, UINT64_MAX, mImageAvailableSemaphore.get()[currentFrame], VK_NULL_HANDLE, &imageIndex
	);
	/*
	//
	//	std::ranges::sort(staticBundle.pkts, [](const auto& lhs, const auto& rhs) noexcept -> bool {
	//		return lhs.key < rhs.key;
	//	});
	//
	//	// TODO: culling
	//
	//	// TODO: inject gpu upload strategy
	//	static bool uploaded = false;
	//	if (not uploaded) {
	//
	//		std::vector<glm::mat4> transforms;
	//		transforms.reserve(cache.meshes().size());
	//		for (const auto& mesh : cache.meshes())
	//			transforms.emplace_back(mesh.second.transform);
	//
	//		std::memcpy(mTransformBuffer.mapped, transforms.data(), transforms.size() * sizeof(glm::mat4));
	//
	//		Render::LightData light {
	//			.source = {0, 20, 5},
	//			.color	= {1, 1, 0, 1},
	//		};
	//
	//		std::memcpy(mLightBuffer.mapped, &light, sizeof(Render::LightData));
	//
	//		uploaded = true;
	//	}
	//
	//
	//	begin(mCommandBuffers[currentFrame].scene);
	//	renderStc(staticBundle, cache);
	//	end(mCommandBuffers[currentFrame].scene);
	//
	//	renderOverlay();
	//
	//	VkPresentInfoKHR presentInfo {};
	//	presentInfo.sType			   = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	//	presentInfo.waitSemaphoreCount = 1;
	//	presentInfo.pWaitSemaphores	   = &mRenderFinishedSemaphore.get()[imageIndex];
	//	VkSwapchainKHR swapchains	   = mSwapchain;
	//	presentInfo.swapchainCount	   = 1;
	//	presentInfo.pSwapchains		   = &swapchains;
	//	presentInfo.pImageIndices	   = &imageIndex;
	//
	//	vkQueuePresentKHR(mPresentQueue, &presentInfo);
	*/
	// currentFrame = (currentFrame + 1) % nFramesInFlight;renders
}

void RenderSystem::renderStc(const StaticRenderBundle& staticBundle, const IResourceRepository&) noexcept {
	auto* cmd = mCommandBuffers.at(currentFrame).scene;

	constexpr auto SameInstance = [](const RenderKey& lhs, const RenderKey& rhs) noexcept {
		return lhs.materialID() == rhs.materialID() && lhs.meshID() == rhs.meshID();
	};

	const auto& statics = staticBundle.pkts;

	uint32_t	firstInstance = 0;
	uint32_t	lastInstance  = 0;
	uint32_t	instanceCount = 0;
	std::size_t totalCount	  = staticBundle.pkts.size();

	std::vector<Render::InstanceData> instanceData;
	std::vector<DrawCmd>			  drawCmds;
	instanceData.reserve(8);
	drawCmds.reserve(8);
	while (firstInstance < totalCount) {

		auto key = statics[firstInstance].key;

		MaterialID materialID = key.materialID();
		MeshID	   meshID	  = key.meshID();

		const auto& meshAlloc = *tracker[meshID];

		instanceCount = 0;
		while (lastInstance < totalCount && instanceCount < Render::MaxInstances &&
			   SameInstance(key, statics[lastInstance].key)) {
			instanceData.emplace_back(lastInstance, materialID);

			++lastInstance;
			++instanceCount;
		}

		// std::memcpy(mInstanceBuffer.mapped, instanceData.data(), instanceData.size() * sizeof(Render::InstanceData));

		drawCmds.emplace_back(
			meshAlloc.indexCount, instanceCount, meshAlloc.firstIndex, static_cast<int32_t>(meshAlloc.vertexOffset),
			firstInstance
		);
		firstInstance = lastInstance;
	}
}

void RenderSystem::begin(VkCommandBuffer cmd) const noexcept {
	VkCommandBufferBeginInfo cmdBeginInfo {
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .pInheritanceInfo = nullptr
	};
	vkBeginCommandBuffer(cmd, &cmdBeginInfo);

	VkImageMemoryBarrier depthBarrier {
		.sType							 = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
		.srcAccessMask					 = 0,
		.dstAccessMask					 = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
		.oldLayout						 = VK_IMAGE_LAYOUT_UNDEFINED,
		.newLayout						 = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
		.srcQueueFamilyIndex			 = VK_QUEUE_FAMILY_IGNORED,
		.dstQueueFamilyIndex			 = VK_QUEUE_FAMILY_IGNORED,
		.image							 = *resourceManager.getImage("scenDepth", currentFrame),
		.subresourceRange.aspectMask	 = VK_IMAGE_ASPECT_DEPTH_BIT,
		.subresourceRange.baseMipLevel	 = 0,
		.subresourceRange.levelCount	 = 1,
		.subresourceRange.baseArrayLayer = 0,
		.subresourceRange.layerCount	 = 1,
	};
	vkCmdPipelineBarrier(
		cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT, 0, 0, nullptr, 0, nullptr,
		1, &depthBarrier
	);

	VkImageMemoryBarrier barrier {
		.sType				 = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
		.srcAccessMask		 = 0,
		.dstAccessMask		 = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
		.oldLayout			 = VK_IMAGE_LAYOUT_UNDEFINED,
		.newLayout			 = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
		.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		.image				 = mSwapchainImages[imageIndex],
		.subresourceRange	 = {
								.aspectMask		= VK_IMAGE_ASPECT_COLOR_BIT,
								.baseMipLevel	= 0,
								.levelCount		= 1,
								.baseArrayLayer = 0,
								.layerCount		= 1,
								}
	};

	vkCmdPipelineBarrier(
		cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0, nullptr, 0,
		nullptr, 1, &barrier
	);

	VkRenderingAttachmentInfo colorAttachment = {
		.sType		 = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
		.imageView	 = mSwapchainImageViews.get()[imageIndex],
		.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
		.loadOp		 = VK_ATTACHMENT_LOAD_OP_CLEAR,
		.storeOp	 = VK_ATTACHMENT_STORE_OP_STORE,
		.clearValue	 = {
						.color = {0.9f, 0.9f, 0.98f, 1.0f},
						}
	};

	VkRenderingAttachmentInfo depthAttachment = {
		.sType		 = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
		.imageView	 = mDepthImageView,
		.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
		.loadOp		 = VK_ATTACHMENT_LOAD_OP_CLEAR,
		.storeOp	 = VK_ATTACHMENT_STORE_OP_STORE,
		.clearValue	 = {.depthStencil = {1.0f, 0}},
	};

	VkRenderingInfo renderingInfo = {
		.sType				  = VK_STRUCTURE_TYPE_RENDERING_INFO,
		.renderArea			  = {.offset = {0, 0}, .extent = swapchainExtent},
		.layerCount			  = 1,
		.colorAttachmentCount = 1,
		.pColorAttachments	  = &colorAttachment,
		.pDepthAttachment	  = &depthAttachment,
	};

	vkCmdBeginRendering(cmd, &renderingInfo);

	// vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mPipeline);

	VkViewport viewport = {
		.x		  = 0.0f,
		.y		  = (float) swapchainExtent.height,
		.width	  = (float) swapchainExtent.width,
		.height	  = -1 * (float) swapchainExtent.height,
		.minDepth = 0.0f,
		.maxDepth = 1.0f,
	};

	VkRect2D scissor = {
		{0, 0},
		swapchainExtent
	};
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	vkCmdSetScissor(cmd, 0, 1, &scissor);
}

void RenderSystem::end(VkCommandBuffer cmd) const noexcept {
	vkCmdEndRendering(cmd);
	vkEndCommandBuffer(cmd);

	VkSubmitInfo submitInfo {};
	submitInfo.sType				  = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
	submitInfo.waitSemaphoreCount	  = 1;
	submitInfo.pWaitSemaphores		  = &mImageAvailableSemaphore.get()[currentFrame];
	submitInfo.pWaitDstStageMask	  = waitStages;
	submitInfo.commandBufferCount	  = 1;
	submitInfo.pCommandBuffers		  = &cmd;
	submitInfo.signalSemaphoreCount	  = 1;
	submitInfo.pSignalSemaphores	  = &mSceneRenderedSemaphore.get()[currentFrame];

	vkQueueSubmit(mGraphicsQueue, 1, &submitInfo, nullptr);
}

/*
// void RenderSystem::renderHUD(const DynamicRenderBundle& dynamics) noexcept {
//	auto cmd = mCommandBuffers.at(currentFrame).scene;
//	auto pos = dynamics.camera->position();
//	auto vp	 = dynamics.camera->viewProjection();
//
//	ui.update(cmd, pos, vp);
//}

void renderOverlay() noexcept {
	auto cmd = mCommandBuffers.at(currentFrame).overlay;

	VkCommandBufferBeginInfo cmdBeginInfo {
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = 0, .pInheritanceInfo = nullptr
	};
	vkBeginCommandBuffer(cmd, &cmdBeginInfo);

	VkRenderingAttachmentInfo colorAttachment = {};
	colorAttachment.sType					  = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
	colorAttachment.imageView				  = mSwapchainImageViews.get()[imageIndex];
	colorAttachment.imageLayout				  = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	colorAttachment.loadOp					  = VK_ATTACHMENT_LOAD_OP_LOAD;
	colorAttachment.storeOp					  = VK_ATTACHMENT_STORE_OP_STORE;
	colorAttachment.clearValue.color		  = {
		{0.0f, 0.0f, 0.0f, 1.0f}
	};

	VkRenderingInfo renderingInfo	   = {};
	renderingInfo.sType				   = VK_STRUCTURE_TYPE_RENDERING_INFO;
	renderingInfo.renderArea.offset	   = {0, 0};
	renderingInfo.renderArea.extent	   = swapchainExtent;
	renderingInfo.layerCount		   = 1;
	renderingInfo.colorAttachmentCount = 1;
	renderingInfo.pColorAttachments	   = &colorAttachment;

	vkCmdBeginRendering(cmd, &renderingInfo);

	// debugLayer.update(cmd, debug);

	vkCmdEndRendering(cmd);

	VkImageMemoryBarrier barrier {};
	barrier.sType							= VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	barrier.srcAccessMask					= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	barrier.dstAccessMask					= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	barrier.oldLayout						= VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	barrier.newLayout						= VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
	barrier.srcQueueFamilyIndex				= VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex				= VK_QUEUE_FAMILY_IGNORED;
	barrier.image							= mSwapchainImages[imageIndex];
	barrier.subresourceRange.aspectMask		= VK_IMAGE_ASPECT_COLOR_BIT;
	barrier.subresourceRange.baseMipLevel	= 0;
	barrier.subresourceRange.levelCount		= 1;
	barrier.subresourceRange.baseArrayLayer = 0;
	barrier.subresourceRange.layerCount		= 1;

	vkCmdPipelineBarrier(
		cmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0,
		nullptr, 0, nullptr, 1, &barrier
	);

	vkEndCommandBuffer(cmd);

	VkSubmitInfo submitInfo {};
	submitInfo.sType				  = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
	submitInfo.waitSemaphoreCount	  = 1;
	submitInfo.pWaitSemaphores		  = &mSceneRenderedSemaphore.get()[currentFrame];
	submitInfo.pWaitDstStageMask	  = waitStages;
	submitInfo.commandBufferCount	  = 1;
	submitInfo.pCommandBuffers		  = &cmd;
	submitInfo.signalSemaphoreCount	  = 1;
	submitInfo.pSignalSemaphores	  = &mRenderFinishedSemaphore.get()[imageIndex];

	vkQueueSubmit(mGraphicsQueue, 1, &submitInfo, mInFlightFence.get()[currentFrame]);
}
*/
} // namespace Lithe

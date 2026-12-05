#pragma once

#include "DeviceStreamingStrategy.hpp"
#include "ErrorType.hpp"
#include "IDs.hpp"
#include "IResourceRepository.hpp"
#include "RenderAllocationTracker.hpp"
#include "ResourceManager.hpp"

#include <cstring>
#include <expected>
#include <string>

namespace Lithe {

namespace Render {
	constexpr uint32_t MaxInstances = 1'000;
	constexpr uint32_t MaxMaterials = 200;
	constexpr uint32_t MaxLights	= 50;

	struct Vertex {
		glm::vec3 position;
		glm::vec3 normal;
		glm::vec2 uv;
	};

	using Index = uint32_t;

	struct CameraUBO {
		glm::mat4 viewProjection;
	};

	struct alignas(16) MaterialData {
		glm::vec4 color;
		uint32_t  diffuseTextureID;
		uint32_t  specularTextureID;
		uint32_t  normalTextureID;
		uint32_t  roughnessTextureID;
	};

	struct alignas(16) InstanceData {
		uint32_t transformIndex;
		uint32_t materialIndex;
		uint32_t pad[2];
	};

	struct alignas(16) LightData {
		glm::vec3 source;
		glm::vec4 color;
		uint32_t  pad;
	};

} // namespace Render

struct UploadRequest {
	MeshID								  id;
	std::span<const Render::Vertex>		  vertices;
	std::span<const Render::Index>		  indices;
	std::span<const Render::MaterialData> materials;
};

class DeviceUploadStrategy {
public:

	virtual ~DeviceUploadStrategy() noexcept = default;

	[[nodiscard]] virtual std::expected<void, E> upload(const ResourceManager&, const UploadRequest&) noexcept = 0;

	[[nodiscard]] virtual bool isUploaded(MeshID) const = 0;
};

struct WholeUploadStrategy: public DeviceUploadStrategy {
	std::size_t vertexOffset {0};
	std::size_t indexOffset {0};
	std::size_t materialOffset {0};
	FrameIndex	index;

	std::expected<void, E> upload(const ResourceManager& manager, const UploadRequest& req) noexcept override {

		auto vertexRes =
			manager.getMappedBuffer("vertexBuffer", index).and_then([&](auto buffer) -> std::expected<void, E> {
				std::memcpy(
					static_cast<std::byte*>(buffer.mapped) + vertexOffset, req.vertices.data(),
					req.vertices.size_bytes()
				);

				vertexOffset += req.vertices.size_bytes();

				return {};
			});
		if (!vertexRes)
			return vertexRes;

		auto indexRes =
			manager.getMappedBuffer("indexBuffer", index).and_then([&](auto buffer) -> std::expected<void, E> {
				std::memcpy(
					static_cast<std::byte*>(buffer.mapped) + indexOffset, req.indices.data(), req.indices.size_bytes()
				);

				indexOffset += req.indices.size_bytes();
				return {};
			});
		if (!indexRes)
			return indexRes;

		return manager.getMappedBuffer("materialBuffer", index).and_then([&](auto buffer) -> std::expected<void, E> {
			// auto offset = materialOffset(req.id);
			// std::memcpy(
			//	static_cast<std::byte*>(buffer.mapped) + offset, req.materials.data(), req.materials.size_bytes()
			//);
			return {};
		});

		/*
		uint32_t maxWidth  = 0;
		uint32_t maxHeight = 0;
		for (const auto& texture : cache.textures()) {
			maxWidth  = std::max(texture.second.width, maxWidth);
			maxHeight = std::max(texture.second.height, maxHeight);
		}

		// Temporary allocator for staging textures
		VmaAllocatorCreateInfo allocatorInfo {};
		allocatorInfo.physicalDevice   = mPhysicalDevice;
		allocatorInfo.device		   = mDevice;
		allocatorInfo.instance		   = mInstance;
		allocatorInfo.vulkanApiVersion = VK_API_VERSION_1_3;

		VmaAllocator tempAllocator;
		vmaCreateAllocator(&allocatorInfo, &tempAllocator);

		VkBufferCreateInfo bufferInfo {};
		bufferInfo.sType	   = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
		bufferInfo.size		   = maxWidth * maxHeight * sizeof(float);
		bufferInfo.usage	   = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
		bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

		VmaAllocationCreateInfo allocInfo {};
		allocInfo.usage = VMA_MEMORY_USAGE_AUTO;
		allocInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;

		Buffer			  stagingBuffer;
		VmaAllocationInfo allocationInfo;
		vmaCreateBuffer(
			tempAllocator, &bufferInfo, &allocInfo, &stagingBuffer.handle, &stagingBuffer.allocation, &allocationInfo
		);

		stagingBuffer.mapped = allocationInfo.pMappedData;

		VkCommandPoolCreateInfo poolInfo {};
		poolInfo.sType			  = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
		poolInfo.flags			  = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
		poolInfo.queueFamilyIndex = mIndices.transferFamily.value();

		VkCommandPool transferCmdPool;
		assert(vkCreateCommandPool(mDevice, &poolInfo, nullptr, &transferCmdPool) == VK_SUCCESS);

		VkCommandBufferAllocateInfo transferInfo {
			.sType				= VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
			.pNext				= nullptr,
			.commandPool		= transferCmdPool,
			.commandBufferCount = 1,
		};

		VkCommandBuffer transferCmd;
		assert(vkAllocateCommandBuffers(mDevice, &transferInfo, &transferCmd) == VK_SUCCESS);

		for (const auto& [id, texture] : cache.textures()) {

			auto image = mAllocator.createImage(
				texture.width, texture.height, LT_FORMAT_R8G8B8A8_SRGB,
				VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
			);

			assert(texture.pixels.size() == texture.width * texture.height * 4);
			std::memcpy(stagingBuffer.mapped, texture.pixels.data(), texture.pixels.size());

			vkResetCommandBuffer(transferCmd, 0);

			VkCommandBufferBeginInfo beginInfo {};
			beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
			beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
			vkBeginCommandBuffer(transferCmd, &beginInfo);

			VkImageMemoryBarrier barrierToDst {};
			barrierToDst.sType							 = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			barrierToDst.oldLayout						 = VK_IMAGE_LAYOUT_UNDEFINED;
			barrierToDst.newLayout						 = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			barrierToDst.srcAccessMask					 = 0;
			barrierToDst.dstAccessMask					 = VK_ACCESS_TRANSFER_WRITE_BIT;
			barrierToDst.image							 = image.handle;
			barrierToDst.subresourceRange.aspectMask	 = VK_IMAGE_ASPECT_COLOR_BIT;
			barrierToDst.subresourceRange.baseMipLevel	 = 0;
			barrierToDst.subresourceRange.levelCount	 = 1;
			barrierToDst.subresourceRange.baseArrayLayer = 0;
			barrierToDst.subresourceRange.layerCount	 = 1;
			barrierToDst.srcQueueFamilyIndex			 = VK_QUEUE_FAMILY_IGNORED;
			barrierToDst.dstQueueFamilyIndex			 = VK_QUEUE_FAMILY_IGNORED;

			vkCmdPipelineBarrier(
				transferCmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0,
				nullptr, 1, &barrierToDst
			);

			VkBufferImageCopy region {};
			region.bufferOffset					   = 0;
			region.bufferRowLength				   = 0;
			region.bufferImageHeight			   = 0;
			region.imageSubresource.aspectMask	   = VK_IMAGE_ASPECT_COLOR_BIT;
			region.imageSubresource.mipLevel	   = 0;
			region.imageSubresource.baseArrayLayer = 0;
			region.imageSubresource.layerCount	   = 1;
			region.imageOffset					   = {0, 0, 0};
			region.imageExtent					   = {texture.width, texture.height, 1};

			vkCmdCopyBufferToImage(
				transferCmd, stagingBuffer.handle, image.handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region
			);

			VkImageMemoryBarrier barrierToShader {};
			barrierToShader.sType				= VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			barrierToShader.oldLayout			= VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			barrierToShader.newLayout			= VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			barrierToShader.srcAccessMask		= VK_ACCESS_TRANSFER_WRITE_BIT;
			barrierToShader.dstAccessMask		= VK_ACCESS_SHADER_READ_BIT;
			barrierToShader.image				= image.handle;
			barrierToShader.subresourceRange	= barrierToDst.subresourceRange;
			barrierToShader.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrierToShader.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

			vkCmdPipelineBarrier(
				transferCmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0,
				nullptr, 1, &barrierToShader
			);

			vkEndCommandBuffer(transferCmd);

			VkSubmitInfo submit {};
			submit.sType			  = VK_STRUCTURE_TYPE_SUBMIT_INFO;
			submit.commandBufferCount = 1;
			submit.pCommandBuffers	  = &transferCmd;
			vkQueueSubmit(mTransferQueue, 1, &submit, VK_NULL_HANDLE);
			vkQueueWaitIdle(mTransferQueue);

			renderCache.addTexture(id);
			mImages.emplace_back(image.handle);
		}

		vkDestroyCommandPool(mDevice, transferCmdPool, nullptr);
		vmaDestroyBuffer(tempAllocator, stagingBuffer.handle, stagingBuffer.allocation);
		vmaDestroyAllocator(tempAllocator);

		for (auto& image : mImages) {

			VkImageViewCreateInfo viewInfo {};
			viewInfo.sType							 = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
			viewInfo.image							 = image;
			viewInfo.viewType						 = VK_IMAGE_VIEW_TYPE_2D;
			viewInfo.format							 = VK_FORMAT_R8G8B8A8_SRGB;
			viewInfo.subresourceRange.aspectMask	 = VK_IMAGE_ASPECT_COLOR_BIT;
			viewInfo.subresourceRange.baseMipLevel	 = 0;
			viewInfo.subresourceRange.levelCount	 = 1;
			viewInfo.subresourceRange.baseArrayLayer = 0;
			viewInfo.subresourceRange.layerCount	 = 1;

			VkImageView imageView;
			assert(vkCreateImageView(mDevice, &viewInfo, nullptr, &imageView) == VK_SUCCESS);

			mImageViews.emplace_back(
				RAIIed<VkImageView>(imageView, [device = static_cast<VkDevice>(mDevice)](VkImageView view) noexcept {
					if (view)
						vkDestroyImageView(device, view, nullptr);
				})
			);
		}

		VkSamplerCreateInfo samplerInfo {
			.sType					 = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
			.magFilter				 = VK_FILTER_LINEAR,
			.minFilter				 = VK_FILTER_LINEA,
			.addressModeU			 = VK_SAMPLER_ADDRESS_MODE_REPEAT,
			.addressModeV			 = VK_SAMPLER_ADDRESS_MODE_REPEAT,
			.addressModeW			 = VK_SAMPLER_ADDRESS_MODE_REPEAT,
			.anisotropyEnable		 = VK_FALSE,
			.maxAnisotropy			 = 1.0f,
			.borderColor			 = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
			.unnormalizedCoordinates = VK_FALSE,
			.compareEnable			 = VK_FALSE,
			.compareOp				 = VK_COMPARE_OP_ALWAYS,
			.mipmapMode				 = VK_SAMPLER_MIPMAP_MODE_LINEAR,
			.mipLodBias				 = 0.0f,
			.minLod					 = 0.0f,
			.maxLod					 = 0.0f,
		};
		VkSampler sampler;
		vkCreateSampler(mDevice, &samplerInfo, nullptr, &sampler);

		VkDescriptorImageInfo samplerDescriptor {};
		samplerDescriptor.sampler = sampler;

		VkWriteDescriptorSet samplerWrite {
			.sType			 = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
			.dstSet			 = mPersistentDescriptorSets[1],
			.dstBinding		 = 0,
			.dstArrayElement = 0,
			.descriptorCount = 1,
			.descriptorType	 = VK_DESCRIPTOR_TYPE_SAMPLER,
			.pImageInfo		 = &samplerDescriptor,
		};
		vkUpdateDescriptorSets(mDevice, 1, &samplerWrite, 0, nullptr);

		// TODO: do not use texture count but descriptor max count
		for (int i = 0; i < cache.textureCount(); i++) {
			VkDescriptorImageInfo imageInfo {};
			imageInfo.imageView	  = mImageViews[i];
			imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

			VkWriteDescriptorSet write {};
			write.sType			  = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			write.dstSet		  = mPersistentDescriptorSets[1];
			write.dstBinding	  = 1;
			write.dstArrayElement = i;
			write.descriptorCount = 1;
			write.descriptorType  = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
			write.pImageInfo	  = &imageInfo;

			vkUpdateDescriptorSets(mDevice, 1, &write, 0, nullptr);
		}

		mGlobalSampler =
			RAIIed<VkSampler>(sampler, [device = static_cast<VkDevice>(mDevice)](VkSampler sampler) noexcept {
				if (sampler)
					vkDestroySampler(device, sampler, nullptr);
			});

		std::memcpy(mVertexBuffer.mapped, vertices.data(), vertices.size() * sizeof(Render::Vertex));
		std::memcpy(mIndexBuffer.mapped, indices.data(), indices.size() * sizeof(Render::Index));
		std::memcpy(mMaterialBuffer.mapped, materials.data(), materials.size() * sizeof(Render::MaterialData));

		*/
		return {};
	}

	[[nodiscard]] bool isUploaded(MeshID) const override { return true; }
};

} // namespace Lithe

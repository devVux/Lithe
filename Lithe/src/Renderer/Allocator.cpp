#include "Allocator.hpp"

#include <algorithm>

#define VMA_IMPLEMENTATION
#include "vk_mem_alloc.h"

namespace Lithe {
using std::expected;

// ---------------- LinearAllocator ----------------
expected<VkBuffer, AE> LinearAllocator::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage) {
	if (mOffset + size > mBlock.capacity())
		return std::unexpected(AE::OutOfMemory);

	VkBufferCreateInfo info {
		.sType		 = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size		 = size,
		.usage		 = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};
	VkBuffer buffer;
	if (vkCreateBuffer(mBlock.device(), &info, nullptr, &buffer) != VK_SUCCESS)
		return std::unexpected(AE::CreationFailed);

	if (vkBindBufferMemory(mBlock.device(), buffer, mBlock.memory(), mOffset) != VK_SUCCESS) {
		vkDestroyBuffer(mBlock.device(), buffer, nullptr);
		return std::unexpected(AE::BindFailed);
	}

	mOffset += size;
	return buffer;
}

std::expected<MappedBuffer, AE> LinearAllocator::createMappedBuffer(VkDeviceSize size, VkBufferUsageFlags usage) {
	auto bufferResult = createBuffer(size, usage);
	if (!bufferResult)
		return std::unexpected(bufferResult.error());

	void* data;
	if (vkMapMemory(mBlock.device(), mBlock.memory(), mOffset - size, size, 0, &data) != VK_SUCCESS)
		return std::unexpected(AE::MapFailed);

	return MappedBuffer {.handle = *bufferResult, .size = size, .mapped = data};
}

std::expected<VkImage, AE> LinearAllocator::createImage(VkFormat format, VkExtent2D extent, VkImageUsageFlags usage) {
	VkImageCreateInfo info {
		.sType		 = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType	 = VK_IMAGE_TYPE_2D,
		.format		 = format,
		.extent		 = {.width = extent.width, .height = extent.height, .depth = 1},
		.mipLevels	 = 1,
		.arrayLayers = 1,
		.samples	 = VK_SAMPLE_COUNT_1_BIT,
		.tiling		 = VK_IMAGE_TILING_OPTIMAL,
		.usage		 = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	VkImage image;
	if (vkCreateImage(mBlock.device(), &info, nullptr, &image) != VK_SUCCESS)
		return std::unexpected(AE::CreationFailed);

	VkMemoryRequirements req;
	vkGetImageMemoryRequirements(mBlock.device(), image, &req);

	VkDeviceSize alignedOffset = (mOffset + req.alignment - 1) & ~(req.alignment - 1);
	if (alignedOffset + req.size > mBlock.capacity()) {
		vkDestroyImage(mBlock.device(), image, nullptr);
		return std::unexpected(AE::OutOfMemory);
	}

	if (vkBindImageMemory(mBlock.device(), image, mBlock.memory(), alignedOffset) != VK_SUCCESS) {
		vkDestroyImage(mBlock.device(), image, nullptr);
		return std::unexpected(AE::BindFailed);
	}

	mOffset = alignedOffset + req.size;

	return image;
}

// ---------------- PoolAllocator ----------------
template<std::size_t BlockSize>
std::expected<VkBuffer, AE> FixedPoolAllocator<BlockSize>::createBuffer(VkBufferUsageFlags usage) {
	for (std::size_t i = 0; i < mFreeBuffers.size(); ++i) {
		if (mFreeBuffers[i]) {
			mFreeBuffers[i] = false;
			return mBufferPool[i];
		}
	}

	VkBufferCreateInfo info {
		.sType		 = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size		 = BlockSize,
		.usage		 = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	VkBuffer buffer;
	//	if (vkCreateBuffer(mBlock.device(), &info, nullptr, &buffer) != VK_SUCCESS)
	//		return std::unexpected(AE::CreationFailed);
	//
	//	VkMemoryRequirements req;
	//	vkGetBufferMemoryRequirements(mBlock.device(), buffer, &req);
	//
	//	VkDeviceSize alignedOffset = (mOffset + req.alignment - 1) & ~(req.alignment - 1);
	//	if (alignedOffset + req.size > mCapacity) {
	//		vkDestroyBuffer(mBlock.device(), buffer, nullptr);
	//		return std::unexpected(AE::OutOfMemory);
	//	}
	//
	//	if (vkBindBufferMemory(mBlock.device(), buffer, mBlock.memory(), alignedOffset) != VK_SUCCESS) {
	//		vkDestroyBuffer(mBlock.device(), buffer, nullptr);
	//		return std::unexpected(AE::CreationFailed);
	//	}

	//	mOffset = alignedOffset + req.size;
	mBufferPool.push_back(buffer);
	mFreeBuffers.push_back(false);

	return buffer;
}

template<std::size_t BlockSize>
std::expected<MappedBuffer, AE> FixedPoolAllocator<BlockSize>::createMappedBuffer(VkBufferUsageFlags usage) {
	auto bufferResult = createBuffer(usage);
	if (!bufferResult)
		return std::unexpected(bufferResult.error());

	void* mapped = nullptr;
	// if (vkMapMemory(mBlock.device(), mBlock.memory(), 0, VK_WHOLE_SIZE, 0, &mapped) != VK_SUCCESS)
	//	return std::unexpected(AE::CreationFailed);

	return MappedBuffer {*bufferResult, mapped};
}

template<std::size_t BlockSize>
std::expected<VkImage, AE>
FixedPoolAllocator<BlockSize>::createImage(VkFormat format, VkExtent2D extent, VkImageUsageFlags usage) {
	for (std::size_t i = 0; i < mFreeImages.size(); ++i) {
		if (mFreeImages[i]) {
			mFreeImages[i] = false;
			return mImagePool[i];
		}
	}

	VkImageCreateInfo info {
		.sType		   = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType	   = VK_IMAGE_TYPE_2D,
		.format		   = format,
		.extent		   = {extent.width, extent.height, 1},
		.mipLevels	   = 1,
		.arrayLayers   = 1,
		.samples	   = VK_SAMPLE_COUNT_1_BIT,
		.tiling		   = VK_IMAGE_TILING_OPTIMAL,
		.usage		   = usage,
		.sharingMode   = VK_SHARING_MODE_EXCLUSIVE,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
	};

	VkImage image;
	// if (vkCreateImage(mBlock.device(), &info, nullptr, &image) != VK_SUCCESS)
	//	return std::unexpected(AE::CreationFailed);

	// VkMemoryRequirements req;
	// vkGetImageMemoryRequirements(mBlock.device(), image, &req);

	// VkDeviceSize alignedOffset = (mOffset + req.alignment - 1) & ~(req.alignment - 1);
	// if (alignedOffset + req.size > mCapacity) {
	//	vkDestroyImage(mBlock.device(), image, nullptr);
	//	return std::unexpected(AE::OutOfMemory);
	//}

	// if (vkBindImageMemory(mBlock.device(), image, mBlock.memory(), alignedOffset) != VK_SUCCESS) {
	//	vkDestroyImage(mBlock.device(), image, nullptr);
	//	return std::unexpected(AE::CreationFailed);
	//}

	// mOffset = alignedOffset + req.size;
	mImagePool.push_back(image);
	mFreeImages.push_back(false);
	return image;
}

template<std::size_t BlockSize>
void FixedPoolAllocator<BlockSize>::free(VkBuffer buffer) {
	for (std::size_t i = 0; i < mBufferPool.size(); ++i) {
		if (mBufferPool[i] == buffer) {
			mFreeBuffers[i] = true;
			return;
		}
	}
}

template<std::size_t BlockSize>
void FixedPoolAllocator<BlockSize>::free(VkImage image) {
	for (std::size_t i = 0; i < mImagePool.size(); ++i) {
		if (mImagePool[i] == image) {
			mFreeImages[i] = true;
			return;
		}
	}
}

// ---------------- VMAAllocator ----------------

std::expected<VkBuffer, AE> VMAAllocator::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage) {
	VkBufferCreateInfo info {
		.sType		 = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size		 = size,
		.usage		 = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};
	VmaAllocationCreateInfo allocInfo {.usage = VMA_MEMORY_USAGE_AUTO};

	VkBuffer	  buffer;
	VmaAllocation allocation;
	if (vmaCreateBuffer(vma, &info, &allocInfo, &buffer, &allocation, nullptr) != VK_SUCCESS)
		return std::unexpected(AE::CreationFailed);

	mBuffers.emplace_back(buffer, allocation);
	return buffer;
}

std::expected<MappedBuffer, AE> VMAAllocator::createMappedBuffer(VkDeviceSize size, VkBufferUsageFlags usage) {
	VkBufferCreateInfo info {
		.sType		 = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size		 = size,
		.usage		 = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};
	VmaAllocationCreateInfo allocInfo {
		.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
		.usage = VMA_MEMORY_USAGE_AUTO,
	};

	VkBuffer		  buffer;
	VmaAllocation	  allocation;
	VmaAllocationInfo info_out;
	if (vmaCreateBuffer(vma, &info, &allocInfo, &buffer, &allocation, &info_out) != VK_SUCCESS)
		return std::unexpected(AE::CreationFailed);

	mBuffers.emplace_back(buffer, allocation);
	return MappedBuffer {.handle = buffer, .size = size, .mapped = info_out.pMappedData};
}

std::expected<VkImage, AE> VMAAllocator::createImage(VkFormat format, VkExtent2D extent, VkImageUsageFlags usage) {
	VkImageCreateInfo info {
		.sType		 = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType	 = VK_IMAGE_TYPE_2D,
		.format		 = format,
		.extent		 = {extent.width, extent.height, 1},
		.mipLevels	 = 1,
		.arrayLayers = 1,
		.samples	 = VK_SAMPLE_COUNT_1_BIT,
		.tiling		 = VK_IMAGE_TILING_OPTIMAL,
		.usage		 = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};
	VmaAllocationCreateInfo allocInfo {.usage = VMA_MEMORY_USAGE_AUTO};

	VkImage		  image;
	VmaAllocation allocation;
	if (vmaCreateImage(vma, &info, &allocInfo, &image, &allocation, nullptr) != VK_SUCCESS)
		return std::unexpected(AE::CreationFailed);

	mImages.emplace_back(image, allocation);
	return image;
}

void VMAAllocator::free(VkBuffer buffer) {
	const auto comparator = [&buffer](std::pair<VkBuffer, VmaAllocation>& pair) {
		return pair.first == buffer;
	};

	if (auto it = std::ranges::find_if(mBuffers, comparator); it != mBuffers.end()) {
		vmaDestroyBuffer(vma, buffer, it->second);
		mBuffers.erase(it);
	}
}

void VMAAllocator::free(VkImage image) {
	const auto comparator = [&image](std::pair<VkImage, VmaAllocation>& pair) {
		return pair.first == image;
	};

	if (auto it = std::ranges::find_if(mImages, comparator); it != mImages.end()) {
		vmaDestroyImage(vma, image, it->second);
		mImages.erase(it);
	}
}

} // namespace Lithe

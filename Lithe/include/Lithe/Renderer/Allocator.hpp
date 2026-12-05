#pragma once

#include "ForwardDecls.hpp"

#include <algorithm>
#include <expected>
#include <vector>
#include <vk_mem_alloc.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>

namespace Lithe {

struct MappedBuffer {
	VkBuffer	 handle {VK_NULL_HANDLE};
	VkDeviceSize size {0};
	void*		 mapped {nullptr};
};

enum class AllocationError {
	OutOfMemory,
	NoSuitableMemoryType,
	CreationFailed,
	AllocationFailed,
	BindFailed,
	MapFailed,
	InvalidArgs,
	Unsupported,
	Unknown
};

using AE = AllocationError;

// LinearAllocator   →  transient: data computed and consumed within one frame
// PoolAllocator     →  persistent uniform: same size, many instances (per-object UBOs)
// VmaAllocator      →  persistent general: images, vertex/index buffers

class DeviceMemoryBlock {
public:

	explicit DeviceMemoryBlock(VkDevice device, VkDeviceMemory memory, VkDeviceSize capacity)
		: mDevice(device), mMemory(memory), mCapacity(capacity) { }

	DeviceMemoryBlock(const DeviceMemoryBlock&) = delete;

	DeviceMemoryBlock(DeviceMemoryBlock&& other) noexcept
		: mDevice(std::exchange(other.mDevice, VK_NULL_HANDLE)), mMemory(std::exchange(other.mMemory, VK_NULL_HANDLE)),
		  mCapacity(std::exchange(other.mCapacity, 0)) { }

	DeviceMemoryBlock& operator=(const DeviceMemoryBlock&) = delete;

	DeviceMemoryBlock& operator=(DeviceMemoryBlock&& other) noexcept {
		if (this != &other) {
			cleanup();

			mDevice	  = std::exchange(other.mDevice, VK_NULL_HANDLE);
			mMemory	  = std::exchange(other.mMemory, VK_NULL_HANDLE);
			mCapacity = std::exchange(other.mCapacity, 0);
		}
		return *this;
	}

	~DeviceMemoryBlock() noexcept { cleanup(); }

	//[[nodiscard]] DeviceMemoryBlock clone() const { return {}; }

	[[nodiscard]] VkDevice device() const { return mDevice; }

	[[nodiscard]] VkDeviceMemory memory() const { return mMemory; }

	[[nodiscard]] VkDeviceSize capacity() const { return mCapacity; }

private:

	void cleanup() noexcept {
		if (mDevice == VK_NULL_HANDLE)
			return;
		if (mMemory == VK_NULL_HANDLE)
			return;

		vkFreeMemory(mDevice, mMemory, nullptr);
	}

private:

	VkDevice	   mDevice;
	VkDeviceMemory mMemory;
	VkDeviceSize   mCapacity {0};
};

class LinearAllocator {
public:

	explicit LinearAllocator(DeviceMemoryBlock&& block) : mBlock(std::move(block)) { }

	LinearAllocator(const LinearAllocator&)			   = delete;
	LinearAllocator(LinearAllocator&&)				   = default;
	LinearAllocator& operator=(const LinearAllocator&) = delete;
	LinearAllocator& operator=(LinearAllocator&&)	   = default;
	~LinearAllocator() noexcept						   = default;

	std::expected<VkBuffer, AE>		createBuffer(VkDeviceSize size, VkBufferUsageFlags usage);
	std::expected<MappedBuffer, AE> createMappedBuffer(VkDeviceSize size, VkBufferUsageFlags usage);
	std::expected<VkImage, AE>		createImage(VkFormat, VkExtent2D, VkImageUsageFlags);

	void reset() { mOffset = 0; }

private:

	DeviceMemoryBlock mBlock;
	VkDeviceSize	  mOffset {0};
};

class FreeListAllocator {
public:

	explicit FreeListAllocator(VkDeviceSize capacity) { mFreeList.push_back({0, capacity}); }

	void eraseBuffer(VkBuffer buffer) {
		auto it = mBufferAllocs.find(buffer);
		if (it == mBufferAllocs.end())
			return;
		free(it->second);
		mBufferAllocs.erase(it);
	}

	void eraseImage(VkImage image) {
		auto it = mImageAllocs.find(image);
		if (it == mImageAllocs.end())
			return;
		free(it->second);
		mImageAllocs.erase(it);
	}

	struct Allocation {
		VkDeviceSize offset;
		VkDeviceSize size;
	};

	std::expected<Allocation, AE> allocate(VkDeviceSize size, VkDeviceSize alignment) {
		for (auto it = mFreeList.begin(); it != mFreeList.end(); ++it) {
			VkDeviceSize alignedOffset = alignUp(it->offset, alignment);
			VkDeviceSize padding	   = alignedOffset - it->offset;
			if (it->size < size + padding)
				continue;

			VkDeviceSize remainingSize = it->size - size - padding;
			mFreeList.erase(it);
			if (remainingSize > 0)
				mFreeList.push_back({alignedOffset + size, remainingSize});

			return Allocation {alignedOffset, size};
		}

		return std::unexpected(AE::OutOfMemory);
	}

	void free(Allocation alloc) {
		mFreeList.push_back({alloc.offset, alloc.size});
		mergeAdjacent();
	}

	static VkDeviceSize alignUp(VkDeviceSize v, VkDeviceSize a) { return (v + a - 1) & ~(a - 1); }

	void mergeAdjacent() {
		std::ranges::sort(mFreeList, [](const auto& a, const auto& b) {
			return a.offset < b.offset;
		});
		for (size_t i = 0; i + 1 < mFreeList.size();)
			if (mFreeList[i].offset + mFreeList[i].size == mFreeList[i + 1].offset) {
				mFreeList[i].size += mFreeList[i + 1].size;
				mFreeList.erase(mFreeList.begin() + i + 1);
			} else
				++i;
	}

	std::vector<Allocation>					 mFreeList;
	std::unordered_map<VkBuffer, Allocation> mBufferAllocs;
	std::unordered_map<VkImage, Allocation>	 mImageAllocs;
};

template<std::size_t BlockSize = 0>
class FixedPoolAllocator {
	static_assert(BlockSize > 0, "BlockSize must be greater than 0");

public:

	FixedPoolAllocator(VkDevice device, VkDeviceMemory memory, VkDeviceSize capacity)
		: mDevice(device), mMemory(memory), mCapacity(capacity) { }

	FixedPoolAllocator(const FixedPoolAllocator&) = delete;

	FixedPoolAllocator(FixedPoolAllocator&& other) noexcept
		: mDevice(std::exchange(other.mDevice, VK_NULL_HANDLE)), mMemory(std::exchange(other.mMemory, VK_NULL_HANDLE)),
		  mOffset(std::exchange(other.mOffset, 0)), mCapacity(std::exchange(other.mCapacity, 0)),
		  mBufferPool(std::move(other.mBufferPool)), mImagePool(std::move(other.mImagePool)),
		  mFreeBuffers(std::move(other.mFreeBuffers)), mFreeImages(std::move(other.mFreeImages)) { }

	FixedPoolAllocator& operator=(const FixedPoolAllocator&) = delete;

	FixedPoolAllocator& operator=(FixedPoolAllocator&& other) noexcept {
		if (this != &other) {
			cleanup();

			mDevice = std::exchange(other.mDevice, VK_NULL_HANDLE);
			mMemory = std::exchange(other.mMemory, VK_NULL_HANDLE);

			mOffset	  = std::exchange(other.mOffset, 0);
			mCapacity = std::exchange(other.mCapacity, 0);

			mBufferPool = std::move(other.mBufferPool);
			mImagePool	= std::move(other.mImagePool);

			mFreeBuffers = std::move(other.mFreeBuffers);
			mFreeImages	 = std::move(other.mFreeImages);
		}

		return *this;
	}

	~FixedPoolAllocator() noexcept { cleanup(); }

	std::expected<VkBuffer, AE>		createBuffer(VkBufferUsageFlags usage);
	std::expected<MappedBuffer, AE> createMappedBuffer(VkBufferUsageFlags usage);
	std::expected<VkImage, AE>		createImage(VkFormat, VkExtent2D, VkImageUsageFlags);

	void free(VkBuffer);
	void free(VkImage);

private:

	void cleanup() noexcept {
		for (auto* buffer : mBufferPool)
			vkDestroyBuffer(mDevice, buffer, nullptr);

		for (auto* image : mImagePool)
			vkDestroyImage(mDevice, image, nullptr);

		mFreeBuffers.clear();
		mFreeImages.clear();
	}

private:

	VkDevice	   mDevice;
	VkDeviceMemory mMemory;

	VkDeviceSize mOffset {0};
	VkDeviceSize mCapacity;

	std::vector<VkBuffer> mBufferPool;
	std::vector<VkImage>  mImagePool;

	std::vector<bool> mFreeBuffers;
	std::vector<bool> mFreeImages;
};

class VMAAllocator {

public:

	explicit VMAAllocator(VmaAllocator allocator) : vma(allocator) { }

	VMAAllocator(const VMAAllocator&) = delete;

	VMAAllocator(VMAAllocator&& other) noexcept : vma(std::exchange(other.vma, VK_NULL_HANDLE)) { }

	VMAAllocator& operator=(const VMAAllocator&) = delete;

	VMAAllocator& operator=(VMAAllocator&& other) noexcept {
		if (this != &other) {
			cleanup();

			vma = std::exchange(other.vma, VK_NULL_HANDLE);
		}

		return *this;
	};

	~VMAAllocator() noexcept { cleanup(); }

	std::expected<VkBuffer, AE>		createBuffer(VkDeviceSize size, VkBufferUsageFlags usage);
	std::expected<MappedBuffer, AE> createMappedBuffer(VkDeviceSize size, VkBufferUsageFlags usage);
	std::expected<VkImage, AE>		createImage(VkFormat, VkExtent2D, VkImageUsageFlags);

	void free(VkBuffer);
	void free(VkImage);

private:

	void cleanup() noexcept {
		for (auto& [buffer, allocation] : mBuffers)
			vmaDestroyBuffer(vma, buffer, allocation);

		for (auto& [image, allocation] : mImages)
			vmaDestroyImage(vma, image, allocation);

		mBuffers.clear();
		mImages.clear();

		if (vma != VK_NULL_HANDLE) {
			vmaDestroyAllocator(vma);
			vma = VK_NULL_HANDLE;
		}
	}

private:

	VmaAllocator									vma;
	std::vector<std::pair<VkBuffer, VmaAllocation>> mBuffers;
	std::vector<std::pair<VkImage, VmaAllocation>>	mImages;
};

} // namespace Lithe

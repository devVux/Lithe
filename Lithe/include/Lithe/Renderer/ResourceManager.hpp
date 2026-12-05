#pragma once

#include "Allocator.hpp"
#include "ErrorType.hpp"
#include "ForwardDecls.hpp"

#include <expected>
#include <string>
#include <vector>

namespace Lithe {

struct TransientResources {
	std::vector<std::pair<std::string, MappedBuffer>> uniformBuffers;
	std::vector<std::pair<std::string, VkBuffer>>	  storageBuffers;
	std::vector<std::pair<std::string, MappedBuffer>> stagingBuffers;
};

template<typename T>
using InFlight = std::vector<T>;

struct PersistentResources {
	std::vector<std::pair<std::string, VkBuffer>>			vertexBuffers;
	std::vector<std::pair<std::string, VkBuffer>>			indexBuffers;
	std::vector<std::pair<std::string, InFlight<VkBuffer>>> uniformBuffers;
	std::vector<std::pair<std::string, VkBuffer>>			storageBuffers;
	std::vector<std::pair<std::string, VkBuffer>>			stagingBuffers;

	std::vector<std::pair<std::string, VkImage>> colorImages;
	std::vector<std::pair<std::string, VkImage>> depthImages;
};

template<typename T>
struct TypeSafe {
	T value;

	operator T() const { return value; }
};

using FramesInFlight = TypeSafe<std::size_t>;

std::expected<VkBuffer, AE> createBuffer(VkDevice device, VkDeviceSize size, VkBufferUsageFlags usage) {
	VkBufferCreateInfo info {
		.sType		 = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size		 = size,
		.usage		 = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	VkBuffer buffer;
	if (vkCreateBuffer(device, &info, nullptr, &buffer) != VK_SUCCESS)
		return std::unexpected(AE::CreationFailed);

	return buffer;
}

class PersistentResourceBuilder {
public:

	std::expected<PersistentResources, AE> create(VkDevice device, FramesInFlight fif) const {
		PersistentResources out;

		for (const auto& req : mVertexRequests) {
			auto result =
				createBuffer(device, req.size, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT);

			if (!result)
				return std::unexpected(result.error());

			out.vertexBuffers.emplace_back(req.name, *result);
		}

		for (const auto& req : mIndexRequests) {
			auto result =
				createBuffer(device, req.size, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT);

			if (!result)
				return std::unexpected(result.error());

			out.indexBuffers.emplace_back(req.name, *result);
		}

		for (const auto& req : mUniformRequests) {
			InFlight<VkBuffer> bufs;
			bufs.reserve(fif);

			for (std::size_t i = 0; i < fif; i++) {
				auto result = createBuffer(
					device, req.size, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT
				);

				if (!result)
					return std::unexpected(result.error());

				bufs.emplace_back(*result);
			}

			out.uniformBuffers.emplace_back(req.name, bufs);
		}

		/*
		for (const auto& req : mStorageRequests) {
			auto result =
				allocator.createBuffer(req.size, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT);

			if (!result)
				return std::unexpected(result.error());

			out.storageBuffers.emplace_back(req.name, *result);
		}

		for (const auto& req : mStagingRequests) {
			auto result = allocator.createMappedBuffer(
				req.size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT
			);

			if (!result)
				return std::unexpected(result.error());

			out.stagingBuffers.emplace_back(req.name, *result);
		}

		for (const auto& req : mColorImageRequests) {
			InFlight<VkImage> imgs;
			imgs.reserve(fif);

			for (std::size_t i = 0; i < fif; i++) {
				auto result = allocator.createImage(req.format, req.extent, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);

				if (!result)
					return std::unexpected(result.error());

				imgs.emplace_back(*result);
			}

			out.colorImages.emplace_back(req.name, imgs);
		}

		for (const auto& req : mDepthImageRequests) {
			InFlight<VkImage> imgs;
			imgs.reserve(fif);

			for (std::size_t i = 0; i < fif; i++) {
				auto result =
					allocator.createImage(req.format, req.extent, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);

				if (!result)
					return std::unexpected(result.error());

				imgs.emplace_back(*result);
			}

			out.colorImages.emplace_back(req.name, imgs);
		}
*/

		return out;
	}

	PersistentResourceBuilder& addVertexBuffer(std::string name, std::size_t size) {
		mVertexRequests.emplace_back(std::move(name), size);
		return *this;
	}

	PersistentResourceBuilder& addIndexBuffer(std::string name, std::size_t size) {
		mIndexRequests.emplace_back(std::move(name), size);
		return *this;
	}

	PersistentResourceBuilder& addStorageBuffer(std::string name, std::size_t size) {
		mStorageRequests.emplace_back(std::move(name), size);
		return *this;
	}

	PersistentResourceBuilder& addStagingBuffer(std::string name, std::size_t size) {
		mStagingRequests.emplace_back(std::move(name), size);
		return *this;
	}

	PersistentResourceBuilder& addUniformBuffer(std::string name, std::size_t size) {
		mUniformRequests.emplace_back(std::move(name), size);
		return *this;
	}

	template<typename T>
	PersistentResourceBuilder& addVertexBuffer(std::string name, std::size_t count = 1) {
		return addVertexBuffer(std::move(name), sizeof(T) * count);
	}

	template<typename T>
	PersistentResourceBuilder& addIndexBuffer(std::string name, std::size_t count = 1) {
		return addIndexBuffer(std::move(name), sizeof(T) * count);
	}

	template<typename T>
	PersistentResourceBuilder& addStorageBuffer(std::string name, std::size_t count = 1) {
		return addStorageBuffer(std::move(name), sizeof(T) * count);
	}

	template<typename T>
	PersistentResourceBuilder& addUniformBuffer(std::string name, std::size_t count = 1) {
		return addUniformBuffer(std::move(name), sizeof(T) * count);
	}

	PersistentResourceBuilder& addColorImage(std::string name, VkExtent2D extent, VkFormat format) {
		mColorImageRequests.emplace_back(std::move(name), extent, format);
		return *this;
	}

	PersistentResourceBuilder& addDepthImage(std::string name, VkExtent2D extent, VkFormat format) {
		mDepthImageRequests.emplace_back(std::move(name), extent, format);
		return *this;
	}

	PersistentResourceBuilder& clearAll() {
		mVertexRequests.clear();
		mIndexRequests.clear();
		mStorageRequests.clear();
		mStagingRequests.clear();
		mUniformRequests.clear();

		mColorImageRequests.clear();
		mDepthImageRequests.clear();
		return *this;
	};

private:

	struct BufferRequest {
		std::string	 name;
		VkDeviceSize size;
	};

	struct ImageRequest {
		std::string name;
		VkExtent2D	extent;
		VkFormat	format;
	};

	std::vector<BufferRequest> mVertexRequests;
	std::vector<BufferRequest> mIndexRequests;
	std::vector<BufferRequest> mStorageRequests;
	std::vector<BufferRequest> mStagingRequests;
	std::vector<BufferRequest> mUniformRequests;

	std::vector<ImageRequest> mColorImageRequests;
	std::vector<ImageRequest> mDepthImageRequests;
};

// struct TransientAllocation {
//	const TransientResourceBuilder& builder;
//	std::span<LinearAllocator>		allocators;
//};

using FrameIndex = TypeSafe<std::size_t>;

class ResourceManager {
public:

	std::expected<void, AE>
	allocate(const PersistentResourceBuilder& builder, FreeListAllocator& allocator, FramesInFlight fif) {
		// auto builtPersistent = builder.create(allocator, fif);
		// if (!builtPersistent)
		//	return std::unexpected(builtPersistent.error());

		// for (auto& [name, buf] : builtPersistent->storageBuffers)
		//	mBuffers[name].push_back(buf);
		// for (auto& [name, buf] : builtPersistent->vertexBuffers)
		//	mMappedBuffers[name].push_back(buf);
		// for (auto& [name, buf] : builtPersistent->indexBuffers)
		//	mMappedBuffers[name].push_back(buf);
		// for (auto& [name, buf] : builtPersistent->stagingBuffers)
		//	mMappedBuffers[name].push_back(buf);
		// for (auto& [name, buf] : builtPersistent->uniformBuffers)
		//	mMappedBuffers[name].insert(mMappedBuffers[name].end(), buf.begin(), buf.end());
		// for (auto& [name, img] : builtPersistent->colorImages)
		//	mImages[name].insert(mImages[name].end(), img.begin(), img.end());
		// for (auto& [name, img] : builtPersistent->depthImages)
		// mImages[name].insert(mImages[name].end(), img.begin(), img.end());

		return {};
	}

	std::expected<void, E> registerBuffer(const std::string& name, VkBuffer buffer) {
		mBuffers[name].push_back(buffer);
		return {};
	}

	std::expected<void, E> registerBuffer(const std::string& name, MappedBuffer buffer) {
		mMappedBuffers[name].push_back(buffer);
		return {};
	}

	std::expected<MappedBuffer, E> getMappedBuffer(const std::string& name, FrameIndex index) const {
		auto it = mMappedBuffers.find(name);

		if (it == mMappedBuffers.end())
			return std::unexpected(E::Unknown);

		if (index >= it->second.size())
			return std::unexpected(E::Unknown);

		return it->second.at(index);
	}

	std::expected<VkBuffer, E> getBuffer(const std::string& name, FrameIndex index) const {
		auto it = mBuffers.find(name);

		if (it == mBuffers.end())
			return std::unexpected(E::Unknown);

		if (index >= it->second.size())
			return std::unexpected(E::Unknown);

		return it->second.at(index);
	}

	std::expected<VkImage, E> getImage(const std::string& name, FrameIndex index) const {
		auto it = mImages.find(name);

		if (it == mImages.end())
			return std::unexpected(E::Unknown);

		if (index >= it->second.size())
			return std::unexpected(E::Unknown);

		return it->second.at(index);
	}

private:

	std::unordered_map<std::string, std::vector<VkBuffer>>	   mBuffers;
	std::unordered_map<std::string, std::vector<MappedBuffer>> mMappedBuffers;
	std::unordered_map<std::string, std::vector<VkImage>>	   mImages;
};

} // namespace Lithe

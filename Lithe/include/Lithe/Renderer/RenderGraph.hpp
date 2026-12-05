#pragma once

#include "Allocator.hpp"
#include "ErrorType.hpp"
#include "ForwardDecls.hpp"
#include "IResourceRepository.hpp"
#include "RenderPacket.hpp"
#include "ResourceManager.hpp"

#include <expected>
#include <memory>
#include <ranges>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>
#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_core.h>

namespace Lithe {

struct FrameContext {
	uint32_t index;

	VkBuffer vertexBuffer;
	VkBuffer indexBuffer;
};

struct DrawCmd {
	uint32_t indexCount;
	uint32_t instanceCount;
	uint32_t firstIndex;
	int32_t	 vertexOffset;
	uint32_t firstInstance;
};

// clang-format off
struct UniformBuffer { 
	std::string			  name;
	VkShaderStageFlagBits stage;
};
struct StorageBuffer { 
	std::string			  name;
	VkShaderStageFlagBits stage;
};
struct CombinedImageSampler { 
	std::string			  name;
	VkShaderStageFlagBits stage;
};
struct SampledImage { 
	std::string			  name;
	VkShaderStageFlagBits stage;
};
struct StorageImage { 
	std::string			  name;
	VkShaderStageFlagBits stage;
	VkAccessFlags		  access;
};

struct InputAttachment { 
	std::string			  name;
	VkImageLayout  layout;
};
struct ColorAttachment { 
	std::string			  name;
	VkImageLayout  layout;
};
struct DepthAttachment { 
	std::string			  name;
	VkImageLayout  layout;
};
struct StorageBufferWrite { 
	std::string			  name;
	VkShaderStageFlagBits stage;
	VkAccessFlags		  access;
};
struct StorageImageWrite { 
	std::string			  name;
	VkImageLayout  layout;
	VkShaderStageFlagBits stage;
	VkAccessFlags access;
};

// clang-format on

using PassRead =
	std::variant<UniformBuffer, StorageBuffer, CombinedImageSampler, SampledImage, StorageImage, InputAttachment>;
using PassWrite = std::variant<ColorAttachment, DepthAttachment, StorageBufferWrite, StorageImageWrite>;

template<class... Ts>
struct overloads: Ts... {
	using Ts::operator()...;
};

struct Barrier {
	std::string			 resourceName;
	VkPipelineStageFlags srcStage, dstStage;
	VkAccessFlags		 srcAccess, dstAccess;
	VkImageLayout		 oldLayout, newLayout; // ignored for buffers
};

// ============================================================
// ISP: per-pass setup kept separate from graph-wide concerns
// ============================================================

enum class E2 {
	InvalidHandle,
	TypeMismatch,
	UsageMismatch,
	CycleDetected,
	NotFound
};

using Resource = std::variant<VkBuffer, VkImage>;

template<typename K, typename V>
struct ExpectedMap {
	std::unordered_map<K, V> map;

	std::expected<V, E2> at(const K& key) const {
		auto it = map.find(key);
		if (it == map.end())
			return std::unexpected(E2::NotFound);

		return it->second;
	}

	V& operator[](const K& key) { return map[key]; }
};

struct ReadResources {
	ExpectedMap<std::string, VkBuffer> uniformBuffers;
	ExpectedMap<std::string, VkBuffer> storageBuffers;
	ExpectedMap<std::string, VkImage>  combinedImageSamplers;
	ExpectedMap<std::string, VkImage>  sampledImages;
	ExpectedMap<std::string, VkImage>  inputAttachments;
	ExpectedMap<std::string, VkImage>  storageImages;
};

struct WriteResources {
	ExpectedMap<std::string, MappedBuffer> uniformBuffers;
	ExpectedMap<std::string, VkBuffer>	   storageBuffers;
	ExpectedMap<std::string, VkImage>	   colorAttachments;
	ExpectedMap<std::string, VkImage>	   depthAttachments;
	ExpectedMap<std::string, VkBuffer>	   storageBufferWrites;
	ExpectedMap<std::string, VkImage>	   storageImageWrites;
};

struct AA {
	VkCommandBuffer				cmd;
	FrameContext				ctx;
	ReadResources				reads;
	WriteResources				writes;
	const std::vector<DrawCmd>& draws;
	const DynamicRenderBundle&	bundle;
	const IResourceRepository&	repo;
};

struct IPassSetup {

	virtual ~IPassSetup() = default;

	virtual std::expected<void, E2> init(const std::vector<ReadResources>&, const std::vector<WriteResources>&) = 0;
	virtual void					execute(AA) const															= 0;
};

struct PassOpts final: IPassSetup {
	RAIIed<VkPipeline>						   pipeline;
	RAIIed<VkPipelineLayout>				   pipelineLayout;
	RAIIed<std::vector<VkDescriptorSetLayout>> descriptorSetLayouts;
	RAIIed<VkDescriptorPool>				   descriptorPool;
	std::vector<std::vector<VkDescriptorSet>>  dynamicDescriptorSets;
	std::vector<VkDescriptorSet>			   persistentDescriptorSets;

	std::function<std::expected<void, E2>(PassOpts&, const InFlight<ReadResources>&, const InFlight<WriteResources>&)>
											 initFn;
	std::function<void(const PassOpts&, AA)> executeFn;

	std::expected<void, E2>
	init(const InFlight<ReadResources>& reads, const InFlight<WriteResources>& writes) override {
		return initFn(*this, reads, writes);
	}

	void execute(AA aa) const override { executeFn(*this, aa); }
};

struct Pass {
	std::string					name;
	std::vector<PassRead>		reads;
	std::vector<PassWrite>		writes;
	std::shared_ptr<IPassSetup> setup;

	std::vector<ReadResources>	resolvedReads;
	std::vector<WriteResources> resolvedWrites;
};

// ============================================================
// OCP: barrier rules live behind a strategy interface.
// New resource/access kind = new strategy, no edits elsewhere.
// ============================================================

struct IBarrierStrategy {
	virtual ~IBarrierStrategy() = default;

	virtual bool	appliesTo(const Resource&) const = 0;
	virtual Barrier computeBarrier(
		const std::string& resourceName,
		const PassWrite*   producerWrite, // null if first use
		const PassRead*	   consumerRead,  // null if this is a write-after-write
		const PassWrite*   consumerWrite  // null if this is a read
	) const = 0;
};

struct BufferBarrierStrategy final: IBarrierStrategy {
	bool appliesTo(const Resource& h) const override {
		return std::visit(
			overloads {
				[](VkBuffer) {
					return true;
				},
				[](VkImage) {
					return false;
				},
			},
			h
		);
	}

	Barrier computeBarrier(
		const std::string& name, const PassWrite* prodW, const PassRead* consR, const PassWrite* consW
	) const override {
		Barrier b {};
		b.resourceName = name;
		b.oldLayout = b.newLayout = VK_IMAGE_LAYOUT_UNDEFINED; // n/a for buffers
		b.srcStage				  = prodW ? stageForWrite(*prodW) : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
		b.srcAccess				  = prodW ? accessForWrite(*prodW) : 0;

		if (consR) {
			b.dstStage	= stageForRead(*consR);
			b.dstAccess = accessForRead(*consR);
		} else if (consW) {
			b.dstStage	= stageForWrite(*consW);
			b.dstAccess = accessForWrite(*consW);
		}
		return b;
	}

private:

	static VkPipelineStageFlags stageForShader(VkShaderStageFlagBits stage) {
		switch (stage) {
			case VK_SHADER_STAGE_VERTEX_BIT:   return VK_PIPELINE_STAGE_VERTEX_SHADER_BIT;
			case VK_SHADER_STAGE_FRAGMENT_BIT: return VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
			case VK_SHADER_STAGE_COMPUTE_BIT:  return VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
			default:						   return VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
		}
	}

	static VkPipelineStageFlags stageForRead(const PassRead& r) {
		return std::visit(
			overloads {
				[](const UniformBuffer& u) {
					return stageForShader(u.stage);
				},
				[](const StorageBuffer& s) {
					return stageForShader(s.stage);
				},
				[](const CombinedImageSampler& c) {
					return stageForShader(c.stage);
				},
				[](const SampledImage& s) {
					return stageForShader(s.stage);
				},
				[](const StorageImage& s) {
					return stageForShader(s.stage);
				},
				[](const InputAttachment&) {
					return VkPipelineStageFlags {VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT};
				},
			},
			r
		);
	}

	static VkPipelineStageFlags stageForWrite(const PassWrite& w) {
		return std::visit(
			overloads {
				[](const ColorAttachment&) {
					return VkPipelineStageFlags {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
				},
				[](const DepthAttachment&) {
					return VkPipelineStageFlags {VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT};
				},
				[](const StorageBufferWrite&) {
					return VkPipelineStageFlags {VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT};
				},
				[](const StorageImageWrite&) {
					return VkPipelineStageFlags {VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT};
				},
			},
			w
		);
	}

	static VkAccessFlags accessForWrite(const PassWrite& w) {
		return std::visit(
			overloads {
				[](const ColorAttachment&) {
					return VkAccessFlags {VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
				},
				[](const DepthAttachment&) {
					return VkAccessFlags {VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};
				},
				[](const StorageBufferWrite&) {
					return VkAccessFlags {VK_ACCESS_SHADER_WRITE_BIT};
				},
				[](const StorageImageWrite&) {
					return VkAccessFlags {VK_ACCESS_SHADER_WRITE_BIT};
				},
			},
			w
		);
	}

	static VkAccessFlags accessForRead(const PassRead& r) {
		return std::visit(
			overloads {
				[](const UniformBuffer&) {
					return VkAccessFlags {VK_ACCESS_UNIFORM_READ_BIT};
				},
				[](const StorageBuffer&) {
					return VkAccessFlags {VK_ACCESS_SHADER_READ_BIT};
				},
				[](const CombinedImageSampler&) {
					return VkAccessFlags {VK_ACCESS_SHADER_READ_BIT};
				},
				[](const SampledImage&) {
					return VkAccessFlags {VK_ACCESS_SHADER_READ_BIT};
				},
				[](const StorageImage&) {
					return VkAccessFlags {VK_ACCESS_SHADER_READ_BIT};
				},
				[](const InputAttachment&) {
					return VkAccessFlags {VK_ACCESS_INPUT_ATTACHMENT_READ_BIT};
				},
			},
			r
		);
	}
};

struct ImageBarrierStrategy final: IBarrierStrategy {
	bool appliesTo(const Resource& h) const override { return std::holds_alternative<VkImage>(h); }

	Barrier computeBarrier(
		const std::string& name, const PassWrite* prodW, const PassRead* consR, const PassWrite* consW
	) const override {
		Barrier b {};
		b.resourceName = name;
		b.oldLayout	   = prodW ? layoutForWrite(*prodW) : VK_IMAGE_LAYOUT_UNDEFINED;
		b.srcStage	   = prodW ? stageForWrite(*prodW) : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
		b.srcAccess	   = prodW ? accessForWrite(*prodW) : 0;

		if (consR) {
			b.dstStage	= stageForRead(*consR);
			b.dstAccess = accessForRead(*consR);
			b.newLayout = std::holds_alternative<CombinedImageSampler>(*consR)
							  ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
							  : VK_IMAGE_LAYOUT_GENERAL;
		} else if (consW) {
			b.dstStage	= stageForWrite(*consW);
			b.dstAccess = accessForWrite(*consW);
			b.newLayout = layoutForWrite(*consW);
		}
		return b;
	}

private:

	static VkPipelineStageFlags stageForRead(const PassRead& r) {
		return std::visit(
			overloads {
				[](const UniformBuffer& u) {
					return stageForShader(u.stage);
				},
				[](const StorageBuffer& s) {
					return stageForShader(s.stage);
				},
				[](const CombinedImageSampler& c) {
					return stageForShader(c.stage);
				},
				[](const SampledImage& s) {
					return stageForShader(s.stage);
				},
				[](const StorageImage& s) {
					return stageForShader(s.stage);
				},
				[](const InputAttachment&) {
					return VkPipelineStageFlags {VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT};
				},
			},
			r
		);
	}

	static VkAccessFlags accessForRead(const PassRead& r) {
		return std::visit(
			overloads {
				[](const UniformBuffer&) {
					return VkAccessFlags {VK_ACCESS_UNIFORM_READ_BIT};
				},
				[](const StorageBuffer&) {
					return VkAccessFlags {VK_ACCESS_SHADER_READ_BIT};
				},
				[](const CombinedImageSampler&) {
					return VkAccessFlags {VK_ACCESS_SHADER_READ_BIT};
				},
				[](const SampledImage&) {
					return VkAccessFlags {VK_ACCESS_SHADER_READ_BIT};
				},
				[](const StorageImage&) {
					return VkAccessFlags {VK_ACCESS_SHADER_READ_BIT};
				},
				[](const InputAttachment&) {
					return VkAccessFlags {VK_ACCESS_INPUT_ATTACHMENT_READ_BIT};
				},
			},
			r
		);
	}

	static VkPipelineStageFlags stageForShader(VkShaderStageFlagBits stage) {
		switch (stage) {
			case VK_SHADER_STAGE_VERTEX_BIT:   return VK_PIPELINE_STAGE_VERTEX_SHADER_BIT;
			case VK_SHADER_STAGE_FRAGMENT_BIT: return VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
			case VK_SHADER_STAGE_COMPUTE_BIT:  return VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
			default:						   return VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
		}
	}

	static VkPipelineStageFlags stageForWrite(const PassWrite& w) {
		return std::visit(
			overloads {
				[](const ColorAttachment&) {
					return VkPipelineStageFlags {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
				},
				[](const DepthAttachment&) {
					return VkPipelineStageFlags {VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT};
				},
				[](const StorageBufferWrite&) {
					return VkPipelineStageFlags {VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT};
				},
				[](const StorageImageWrite&) {
					return VkPipelineStageFlags {VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT};
				},
			},
			w
		);
	}

	static VkAccessFlags accessForWrite(const PassWrite& w) {
		return std::visit(
			overloads {
				[](const ColorAttachment&) {
					return VkAccessFlags {VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
				},
				[](const DepthAttachment&) {
					return VkAccessFlags {VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};
				},
				[](const StorageBufferWrite&) {
					return VkAccessFlags {VK_ACCESS_SHADER_WRITE_BIT};
				},
				[](const StorageImageWrite&) {
					return VkAccessFlags {VK_ACCESS_SHADER_WRITE_BIT};
				},
			},
			w
		);
	}

	static VkImageLayout layoutForWrite(const PassWrite& w) {
		return VkImageLayout {VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL};
	}
};

// ============================================================
// SRP: resolves names -> handles, nothing else
// ============================================================

struct ResolveReadsVisitor {
	const ResourceManager& manager;
	ReadResources&		   reads;
	FrameIndex			   index;

	std::expected<void, E> operator()(UniformBuffer u) const {
		return manager.getMappedBuffer(u.name, index).transform([&](auto b) {
			reads.uniformBuffers[u.name] = b.handle;
		});
	}

	std::expected<void, E> operator()(StorageBuffer s) const {
		return manager.getBuffer(s.name, index).transform([&](auto b) {
			reads.storageBuffers[s.name] = b;
		});
	}

	std::expected<void, E> operator()(CombinedImageSampler c) const {
		return manager.getImage(c.name, index).transform([&](auto i) {
			reads.combinedImageSamplers[c.name] = i;
		});
	}

	std::expected<void, E> operator()(SampledImage s) const {
		return manager.getImage(s.name, index).transform([&](auto i) {
			reads.sampledImages[s.name] = i;
		});
	}

	std::expected<void, E> operator()(InputAttachment a) const {
		return manager.getImage(a.name, index).transform([&](auto i) {
			reads.inputAttachments[a.name] = i;
		});
	}

	std::expected<void, E> operator()(StorageImage s) const {
		return manager.getImage(s.name, index).transform([&](auto i) {
			reads.storageImages[s.name] = i;
		});
	}
};

struct ResolveWritesVisitor {
	const ResourceManager& manager;
	WriteResources&		   writes;
	FrameIndex			   index;

	std::expected<void, E> operator()(UniformBuffer u) const {
		auto res = manager.getMappedBuffer(u.name, index);
		if (!res)
			return std::unexpected(res.error());

		writes.uniformBuffers[u.name] = *res;
		return {};
	}

	std::expected<void, E> operator()(StorageBuffer s) const {
		return manager.getBuffer(s.name, index).transform([&](auto b) {
			writes.storageBuffers[s.name] = b;
		});
	}

	std::expected<void, E> operator()(StorageImageWrite s) const {
		return manager.getImage(s.name, index).transform([&](auto i) {
			writes.storageImageWrites[s.name] = i;
		});
	}

	std::expected<void, E> operator()(ColorAttachment c) const {
		return manager.getImage(c.name, index).transform([&](auto i) {
			writes.colorAttachments[c.name] = i;
		});
	}

	std::expected<void, E> operator()(DepthAttachment d) const {
		return manager.getImage(d.name, index).transform([&](auto i) {
			writes.depthAttachments[d.name] = i;
		});
	}

	std::expected<void, E> operator()(StorageBufferWrite s) const {
		return manager.getBuffer(s.name, index).transform([&](auto b) {
			writes.storageBufferWrites[s.name] = b;
		});
	}
};

struct ResourceResolver {

	std::expected<void, E>
	resolve(std::vector<Pass>& passes, const ResourceManager& manager, FramesInFlight fif) const {
		for (auto& pass : passes) {
			for (auto& read : pass.reads) {
				for (std::size_t n = 0; n < fif; n++)
					auto result =
						std::visit(ResolveReadsVisitor {manager, pass.resolvedReads[n], FrameIndex {n}}, read);
				// if (!result)
				//	return std::unexpected(E::Unknown);
			}
			// for (auto& write : pass.writes) {
			//	auto result = std::visit(ResolveWritesVisitor {manager, pass.resolvedWrites, index}, write);

			//	if (!result)
			//		return std::unexpected(E::Unknown);
			//}
		}

		return {};
	}
};

// ============================================================
// SRP: dependency + barrier computation, nothing else.
// Tracks per-resource *versions* so multiple writers to the
// same resource don't collapse onto a single "producer".
// ============================================================

class DependencyBuilder {
public:

	explicit DependencyBuilder(std::vector<std::unique_ptr<IBarrierStrategy>> strategies)
		: strategies(std::move(strategies)) { }

	struct Result {
		std::vector<Barrier>							barriers;
		// adjacency for topo sort: pass index -> passes that must run before it
		std::unordered_map<size_t, std::vector<size_t>> dependencies;
	};

	std::expected<Result, E2> build(std::vector<Pass>& passes, const ResourceManager& provider) const {
		Result result;

		// last writer index per resource name (WAW/RAW source of truth)
		// std::unordered_map<std::string, size_t>				 lastWriter;
		//// last readers since the last write (for WAR)
		// std::unordered_map<std::string, std::vector<size_t>> readersSinceWrite;

		// for (size_t i = 0; i < passes.size(); ++i) {
		//	auto& pass = passes[i];

		//	// RAW: this pass reads something a previous pass wrote
		//	for (auto& read : pass.reads) {
		//		auto handleR = provider.resolve(read.name);
		//		if (!handleR)
		//			return std::unexpected(handleR.error());

		//		if (auto it = lastWriter.find(read.name); it != lastWriter.end()) {
		//			size_t producerIdx = it->second;

		//			result.dependencies[i].push_back(producerIdx);
		//			auto* producerWrite = findWrite(passes[producerIdx], read.name);
		//			if (auto b = makeBarrier(*handleR, read.name, producerWrite, &read, nullptr))
		//				result.barriers.push_back(*b);
		//		}

		//		readersSinceWrite[read.name].push_back(i);
		//	}

		//	// WAW / WAR: this pass writes something previously written or read
		//	for (auto& write : pass.writes) {
		//		auto handleR = provider.resolve(write.name);
		//		if (!handleR)
		//			return std::unexpected(handleR.error());

		//		if (auto it = lastWriter.find(write.name); it != lastWriter.end()) {
		//			size_t producerIdx = it->second; // WAW
		//			result.dependencies[i].push_back(producerIdx);

		//			auto* producerWrite = findWrite(passes[producerIdx], write.name);

		//			if (auto b = makeBarrier(*handleR, write.name, producerWrite, nullptr, &write))
		//				result.barriers.push_back(*b);
		//		}

		//		for (size_t readerIdx : readersSinceWrite[write.name]) // WAR
		//			if (readerIdx != i)
		//				result.dependencies[i].push_back(readerIdx);

		//		readersSinceWrite[write.name].clear();
		//		lastWriter[write.name] = i;
		//	}
		//}

		return result;
	}

private:

	std::vector<std::unique_ptr<IBarrierStrategy>> strategies;

	static PassWrite* findWrite(Pass& pass, const std::string& name) {
		//		for (auto& w : pass.writes)
		//			std::visit(
		//				[&](const auto& resource) {
		//					if (resource.name == name)
		//						return &w;
		//				},
		//				w
		//			);

		return nullptr;
	}

	std::optional<Barrier> makeBarrier(
		const Resource&	   resource,
		const std::string& name,
		const PassWrite*   producerWrite,
		const PassRead*	   consumerRead,
		const PassWrite*   consumerWrite
	) const {
		for (auto& strategy : strategies)
			if (strategy->appliesTo(resource))
				return strategy->computeBarrier(name, producerWrite, consumerRead, consumerWrite);

		return std::nullopt;
	}
};

// ============================================================
// SRP: topological sort + per-pass init, nothing else
// ============================================================

class Scheduler {
public:

	std::expected<std::vector<size_t>, E2>
	topoSort(size_t passCount, const std::unordered_map<size_t, std::vector<size_t>>& dependencies) const {
		std::vector<size_t> order;
		std::vector<int>	state(passCount, 0); // 0=unvisited 1=visiting 2=done

		std::function<std::expected<void, E2>(size_t)> visit = [&](size_t i) -> std::expected<void, E2> {
			if (state[i] == 2)
				return {};
			if (state[i] == 1)
				return std::unexpected(E2::CycleDetected);
			state[i] = 1;
			if (auto it = dependencies.find(i); it != dependencies.end())
				for (size_t dep : it->second)
					if (auto r = visit(dep); !r)
						return r;
			state[i] = 2;
			order.push_back(i);
			return {};
		};

		for (size_t i = 0; i < passCount; ++i)
			if (auto r = visit(i); !r)
				return std::unexpected(r.error());

		return order;
	}

	std::expected<void, E2> initPasses(std::vector<Pass>& passes, const std::vector<size_t>& order) const {
		for (size_t idx : order) {
			auto& pass = passes[idx];
			if (auto r = pass.setup->init(pass.resolvedReads, pass.resolvedWrites); !r)
				return std::unexpected(r.error());
		}

		return {};
	}
};

// ============================================================
// Graph: orchestrates the collaborators above. No logic of
// its own beyond wiring — everything else is delegated.
// ============================================================

class Graph {
public:

	std::expected<void, E2> init(
		const ResourceManager&	 manager,
		const ResourceResolver&	 resolver,
		const DependencyBuilder& dependencyBuilder,
		const Scheduler&		 scheduler
	) {
		if (auto r = resolver.resolve(passes, manager, FrameIndex {0}); !r)
			return std::unexpected(E2::TypeMismatch);

		auto res = dependencyBuilder.build(passes, manager);
		if (!res)
			return std::unexpected(res.error());

		barriers = std::move(res->barriers);

		auto order = scheduler.topoSort(passes.size(), res->dependencies);
		if (!order)
			return std::unexpected(order.error());

		executionOrder = std::move(*order);

		return scheduler.initPasses(passes, executionOrder);
	}

	void execute(AA aa) const {
		for (size_t idx : executionOrder) {
			// TODO: issue barriers[] scoped to this pass before pass.setup->execute
			passes[idx].setup->execute(aa);
		}
	}

	void addPass(Pass pass) { passes.push_back(std::move(pass)); }

private:

	std::vector<Pass>		 passes;
	std::vector<Barrier>	 barriers;
	std::vector<std::size_t> executionOrder;
};

} // namespace Lithe

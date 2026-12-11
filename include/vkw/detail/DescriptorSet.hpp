/*
 * Copyright (c) 2026 Adrien ARNAUD
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#pragma once

#include "vkw/detail/Buffer.hpp"
#include "vkw/detail/BufferView.hpp"
#include "vkw/detail/Common.hpp"
#include "vkw/detail/DescriptorPool.hpp"
#include "vkw/detail/DescriptorSetLayout.hpp"
#include "vkw/detail/Device.hpp"
#include "vkw/detail/ImageView.hpp"
#include "vkw/detail/Sampler.hpp"
#include "vkw/detail/TopLevelAS.hpp"
#include "vkw/detail/utils.hpp"

#include <array>
#include <functional>
#include <ranges>
#include <span>

namespace vkw
{
class DescriptorSet
{
    template <typename Range>
    static consteval bool isHandleRange()
    {
        if constexpr(std::ranges::contiguous_range<Range>)
        {
            return requires(const std::ranges::range_value_t<Range>& object) { object.getHandle(); };
        }
        return false;
    }

  public:
    constexpr DescriptorSet() {}
    DescriptorSet(
        const Device& device, const DescriptorSetLayout& layout, const DescriptorPool& descriptorPool,
        const void* pCreateNext = nullptr);

    DescriptorSet(const DescriptorSet&) = delete;
    DescriptorSet(DescriptorSet&& rhs) { *this = std::move(rhs); };

    DescriptorSet& operator=(const DescriptorSet&) = delete;
    DescriptorSet& operator=(DescriptorSet&& rhs);

    ~DescriptorSet();

    bool init(
        const Device& device, const DescriptorSetLayout& layout, const DescriptorPool& descriptorPool,
        const void* pCreateNext = nullptr);

    void clear();

    bool initialized() const { return initialized_; }

    VkDescriptorSet getHandle() const { return descriptorSet_; }

    // -------------------------------------------------------------------------------------------------------
    // ---------------------------------------- Sampler ------------------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindSampler(const uint32_t binding, const uint32_t index, const Sampler& sampler)
    {
        return bindSampler(binding, index, sampler.getHandle());
    }
    DescriptorSet& bindSampler(const uint32_t binding, const uint32_t index, const VkSampler sampler);

    template <typename T, size_t N>
    DescriptorSet& bindSamplers(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& samplers)
    {
        auto samplerHandles = makeHandleArray<VkSampler>(samplers);
        return bindSamplers(binding, index, samplerHandles);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindSamplers(const uint32_t binding, const uint32_t index, const Range& samplers)
    {
        auto samplerHandles = makeHandleArray<VkSampler>(samplers);
        return bindSamplers(binding, index, samplerHandles);
    }
    DescriptorSet& bindSamplers(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<Sampler>> samplers);
    DescriptorSet& bindSamplers(
        const uint32_t binding, const uint32_t index, const std::span<const VkSampler> samplers);

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------- Combined image sampler -----------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindCombinedImageSampler(
        const uint32_t binding, const uint32_t index, const Sampler& sampler, const ImageView& imageView,
        const VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL)
    {
        return bindCombinedImageSampler(binding, index, sampler.getHandle(), imageView.getHandle(), layout);
    }
    DescriptorSet& bindCombinedImageSampler(
        const uint32_t binding, const uint32_t index, const VkSampler sampler, const VkImageView imageView,
        const VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL);

    template <typename SamplerType, size_t SamplerCount, typename ImageViewType, size_t ImageViewCount>
    DescriptorSet& bindCombinedImageSamplers(
        const uint32_t binding, const uint32_t index,
        const utils::RefList<SamplerType, SamplerCount>& samplers,
        const utils::RefList<ImageViewType, ImageViewCount>& imageViews,
        const std::span<const VkImageLayout> layouts = {})
    {
        auto samplerHandles = makeHandleArray<VkSampler>(samplers);
        auto imageViewHandles = makeHandleArray<VkImageView>(imageViews);
        return bindCombinedImageSamplers(binding, index, samplerHandles, imageViewHandles, layouts);
    }
    template <typename ImageViewRange>
        requires(isHandleRange<ImageViewRange>())
    DescriptorSet& bindCombinedImageSamplers(
        const uint32_t binding, const uint32_t index, const Sampler& sampler,
        const ImageViewRange& imageViews, const std::span<const VkImageLayout> layouts = {})
    {
        auto samplerHandles = utils::ScopedAllocator::allocateArray<VkSampler>(imageViews.size());
        for(size_t samplerIndex = 0; samplerIndex < imageViews.size(); ++samplerIndex)
        {
            samplerHandles[samplerIndex] = sampler.getHandle();
        }
        auto imageViewHandles = makeHandleArray<VkImageView>(imageViews);
        return bindCombinedImageSamplers(binding, index, samplerHandles, imageViewHandles, layouts);
    }
    template <typename SamplerRange, typename ImageViewRange>
        requires(isHandleRange<SamplerRange>() && isHandleRange<ImageViewRange>())
    DescriptorSet& bindCombinedImageSamplers(
        const uint32_t binding, const uint32_t index, const SamplerRange& samplers,
        const ImageViewRange& imageViews, const std::span<const VkImageLayout> layouts = {})
    {
        auto samplerHandles = makeHandleArray<VkSampler>(samplers);
        auto imageViewHandles = makeHandleArray<VkImageView>(imageViews);
        return bindCombinedImageSamplers(binding, index, samplerHandles, imageViewHandles, layouts);
    }
    DescriptorSet& bindCombinedImageSamplers(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<Sampler>> samplers,
        const std::span<const std::reference_wrapper<ImageView>> imageViews,
        const std::span<const VkImageLayout> layouts = {});
    DescriptorSet& bindCombinedImageSamplers(
        const uint32_t binding, const uint32_t index, const std::span<const VkSampler> samplers,
        const std::span<const VkImageView> imageViews, const std::span<const VkImageLayout> layouts = {});

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------- Sampled image --------------------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindSampledImage(
        const uint32_t binding, const uint32_t index, const ImageView& imageView,
        const VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL)
    {
        return bindSampledImage(binding, index, imageView.getHandle(), layout);
    }
    DescriptorSet& bindSampledImage(
        const uint32_t binding, const uint32_t index, const VkImageView imageView,
        const VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL);

    template <typename T, size_t N>
    DescriptorSet& bindSampledImages(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& imageViews,
        const std::span<const VkImageLayout> layouts = {})
    {
        auto imageViewHandles = makeHandleArray<VkImageView>(imageViews);
        return bindSampledImages(binding, index, imageViewHandles, layouts);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindSampledImages(
        const uint32_t binding, const uint32_t index, const Range& imageViews,
        const std::span<const VkImageLayout> layouts = {})
    {
        auto imageViewHandles = makeHandleArray<VkImageView>(imageViews);
        return bindSampledImages(binding, index, imageViewHandles, layouts);
    }
    DescriptorSet& bindSampledImages(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<ImageView>> imageViews,
        const std::span<const VkImageLayout> layouts = {});
    DescriptorSet& bindSampledImages(
        const uint32_t binding, const uint32_t index, const std::span<const VkImageView> imageViews,
        const std::span<const VkImageLayout> layouts = {});

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------- Storage image --------------------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindStorageImage(
        const uint32_t binding, const uint32_t index, const ImageView& imageView,
        const VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL)
    {
        return bindStorageImage(binding, index, imageView.getHandle(), layout);
    }
    DescriptorSet& bindStorageImage(
        const uint32_t binding, const uint32_t index, const VkImageView imageView,
        const VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL);

    template <typename T, size_t N>
    DescriptorSet& bindStorageImages(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& imageViews,
        const std::span<const VkImageLayout> layouts = {})
    {
        auto imageViewHandles = makeHandleArray<VkImageView>(imageViews);
        return bindStorageImages(binding, index, imageViewHandles, layouts);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindStorageImages(
        const uint32_t binding, const uint32_t index, const Range& imageViews,
        const std::span<const VkImageLayout> layouts = {})
    {
        auto imageViewHandles = makeHandleArray<VkImageView>(imageViews);
        return bindStorageImages(binding, index, imageViewHandles, layouts);
    }
    DescriptorSet& bindStorageImages(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<ImageView>> imageViews,
        const std::span<const VkImageLayout> layouts = {});
    DescriptorSet& bindStorageImages(
        const uint32_t binding, const uint32_t index, const std::span<const VkImageView> imageViews,
        const std::span<const VkImageLayout> layouts = {});

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------- Uniform texel buffer -------------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindUniformTexelBuffer(
        const uint32_t binding, const uint32_t index, const BufferView& bufferView)
    {
        return bindUniformTexelBuffer(binding, index, bufferView.getHandle());
    }
    DescriptorSet& bindUniformTexelBuffer(
        const uint32_t binding, const uint32_t index, const VkBufferView& bufferView);

    template <typename T, size_t N>
    DescriptorSet& bindUniformTexelBuffers(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& bufferViews)
    {
        auto bufferViewHandles = makeHandleArray<VkBufferView>(bufferViews);
        return bindUniformTexelBuffers(binding, index, bufferViewHandles);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindUniformTexelBuffers(
        const uint32_t binding, const uint32_t index, const Range& bufferViews)
    {
        auto bufferViewHandles = makeHandleArray<VkBufferView>(bufferViews);
        return bindUniformTexelBuffers(binding, index, bufferViewHandles);
    }
    DescriptorSet& bindUniformTexelBuffers(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<BufferView>> bufferViews);
    DescriptorSet& bindUniformTexelBuffers(
        const uint32_t binding, const uint32_t index, const std::span<const VkBufferView> bufferViews);

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------- Storage texel buffer -------------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindStorageTexelBuffer(
        const uint32_t binding, const uint32_t index, const BufferView& bufferView)
    {
        return bindStorageTexelBuffer(binding, index, bufferView.getHandle());
    }
    DescriptorSet& bindStorageTexelBuffer(
        const uint32_t binding, const uint32_t index, const VkBufferView& bufferView);

    template <typename T, size_t N>
    DescriptorSet& bindStorageTexelBuffers(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& bufferViews)
    {
        auto bufferViewHandles = makeHandleArray<VkBufferView>(bufferViews);
        return bindStorageTexelBuffers(binding, index, bufferViewHandles);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindStorageTexelBuffers(
        const uint32_t binding, const uint32_t index, const Range& bufferViews)
    {
        auto bufferViewHandles = makeHandleArray<VkBufferView>(bufferViews);
        return bindStorageTexelBuffers(binding, index, bufferViewHandles);
    }
    DescriptorSet& bindStorageTexelBuffers(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<BufferView>> bufferViews);
    DescriptorSet& bindStorageTexelBuffers(
        const uint32_t binding, const uint32_t index, const std::span<const VkBufferView> bufferViews);

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------- Uniform buffer -------------------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindUniformBuffer(
        const uint32_t binding, const uint32_t index, const BaseBuffer& buffer, const VkDeviceSize offset = 0,
        const VkDeviceSize range = VK_WHOLE_SIZE)
    {
        const auto bufferRange = (range == VK_WHOLE_SIZE) ? VK_WHOLE_SIZE : range * buffer.stride();
        return bindUniformBuffer(binding, index, buffer.getHandle(), offset * buffer.stride(), bufferRange);
    }
    DescriptorSet& bindUniformBuffer(
        const uint32_t binding, const uint32_t index, const VkBuffer buffer, const VkDeviceSize offset = 0,
        const VkDeviceSize range = VK_WHOLE_SIZE);

    template <typename T, size_t N>
    DescriptorSet& bindUniformBuffers(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {})
    {
        auto bufferHandles = makeHandleArray<VkBuffer>(buffers);
        return bindUniformBuffers(binding, index, bufferHandles, offsets, ranges);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindUniformBuffers(
        const uint32_t binding, const uint32_t index, const Range& buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {})
    {
        auto bufferHandles = makeHandleArray<VkBuffer>(buffers);
        return bindUniformBuffers(binding, index, bufferHandles, offsets, ranges);
    }
    DescriptorSet& bindUniformBuffers(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<BaseBuffer>> buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {});
    DescriptorSet& bindUniformBuffers(
        const uint32_t binding, const uint32_t index, const std::span<const VkBuffer> buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {});

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------- Storage buffer -------------------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindStorageBuffer(
        const uint32_t binding, const uint32_t index, const BaseBuffer& buffer, const VkDeviceSize offset = 0,
        const VkDeviceSize range = VK_WHOLE_SIZE)
    {
        const auto bufferRange = (range == VK_WHOLE_SIZE) ? VK_WHOLE_SIZE : range * buffer.stride();
        return bindStorageBuffer(binding, index, buffer.getHandle(), offset * buffer.stride(), bufferRange);
    }
    DescriptorSet& bindStorageBuffer(
        const uint32_t binding, const uint32_t index, const VkBuffer buffer, const VkDeviceSize offset = 0,
        const VkDeviceSize range = VK_WHOLE_SIZE);

    template <typename T, size_t N>
    DescriptorSet& bindStorageBuffers(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {})
    {
        auto bufferHandles = makeHandleArray<VkBuffer>(buffers);
        return bindStorageBuffers(binding, index, bufferHandles, offsets, ranges);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindStorageBuffers(
        const uint32_t binding, const uint32_t index, const Range& buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {})
    {
        auto bufferHandles = makeHandleArray<VkBuffer>(buffers);
        return bindStorageBuffers(binding, index, bufferHandles, offsets, ranges);
    }
    DescriptorSet& bindStorageBuffers(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<BaseBuffer>> buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {});
    DescriptorSet& bindStorageBuffers(
        const uint32_t binding, const uint32_t index, const std::span<const VkBuffer> buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {});

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------- Unifrom buffer dynamic -----------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindUniformBufferDynamic(
        const uint32_t binding, const uint32_t index, const BaseBuffer& buffer, const VkDeviceSize offset = 0,
        const VkDeviceSize range = VK_WHOLE_SIZE)
    {
        const auto bufferRange = (range == VK_WHOLE_SIZE) ? VK_WHOLE_SIZE : range * buffer.stride();
        return bindUniformBufferDynamic(
            binding, index, buffer.getHandle(), offset * buffer.stride(), bufferRange);
    }
    DescriptorSet& bindUniformBufferDynamic(
        const uint32_t binding, const uint32_t index, const VkBuffer buffer, const VkDeviceSize offset = 0,
        const VkDeviceSize range = VK_WHOLE_SIZE);

    template <typename T, size_t N>
    DescriptorSet& bindUniformBuffersDynamic(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {})
    {
        auto bufferHandles = makeHandleArray<VkBuffer>(buffers);
        return bindUniformBuffersDynamic(binding, index, bufferHandles, offsets, ranges);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindUniformBuffersDynamic(
        const uint32_t binding, const uint32_t index, const Range& buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {})
    {
        auto bufferHandles = makeHandleArray<VkBuffer>(buffers);
        return bindUniformBuffersDynamic(binding, index, bufferHandles, offsets, ranges);
    }
    DescriptorSet& bindUniformBuffersDynamic(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<BaseBuffer>> buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {});
    DescriptorSet& bindUniformBuffersDynamic(
        const uint32_t binding, const uint32_t index, const std::span<const VkBuffer> buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {});

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------- Storage buffer dynamic -----------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindStorageBufferDynamic(
        const uint32_t binding, const uint32_t index, const BaseBuffer& buffer, const VkDeviceSize offset = 0,
        const VkDeviceSize range = VK_WHOLE_SIZE)
    {
        const auto bufferRange = (range == VK_WHOLE_SIZE) ? VK_WHOLE_SIZE : range * buffer.stride();
        return bindStorageBufferDynamic(
            binding, index, buffer.getHandle(), offset * buffer.stride(), bufferRange);
    }
    DescriptorSet& bindStorageBufferDynamic(
        const uint32_t binding, const uint32_t index, const VkBuffer buffer, const VkDeviceSize offset = 0,
        const VkDeviceSize range = VK_WHOLE_SIZE);

    template <typename T, size_t N>
    DescriptorSet& bindStorageBuffersDynamic(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {})
    {
        auto bufferHandles = makeHandleArray<VkBuffer>(buffers);
        return bindStorageBuffersDynamic(binding, index, bufferHandles, offsets, ranges);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindStorageBuffersDynamic(
        const uint32_t binding, const uint32_t index, const Range& buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {})
    {
        auto bufferHandles = makeHandleArray<VkBuffer>(buffers);
        return bindStorageBuffersDynamic(binding, index, bufferHandles, offsets, ranges);
    }
    DescriptorSet& bindStorageBuffersDynamic(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<BaseBuffer>> buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {});
    DescriptorSet& bindStorageBuffersDynamic(
        const uint32_t binding, const uint32_t index, const std::span<const VkBuffer> buffers,
        const std::span<const VkDeviceSize> offsets = {}, const std::span<const VkDeviceSize> ranges = {});

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------------- Input attachment -----------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindInputAttachment(
        const uint32_t binding, const uint32_t index, const ImageView& imageView,
        const VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL)
    {
        return bindInputAttachment(binding, index, imageView.getHandle(), layout);
    }
    DescriptorSet& bindInputAttachment(
        const uint32_t binding, const uint32_t index, const VkImageView imageView,
        const VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL);

    template <typename T, size_t N>
    DescriptorSet& bindInputAttachments(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& imageViews,
        const std::span<const VkImageLayout> layouts = {})
    {
        auto imageViewHandles = makeHandleArray<VkImageView>(imageViews);
        return bindInputAttachments(binding, index, imageViewHandles, layouts);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindInputAttachments(
        const uint32_t binding, const uint32_t index, const Range& imageViews,
        const std::span<const VkImageLayout> layouts = {})
    {
        auto imageViewHandles = makeHandleArray<VkImageView>(imageViews);
        return bindInputAttachments(binding, index, imageViewHandles, layouts);
    }
    DescriptorSet& bindInputAttachments(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<ImageView>> imageViews,
        const std::span<const VkImageLayout> layouts = {});
    DescriptorSet& bindInputAttachments(
        const uint32_t binding, const uint32_t index, const std::span<const VkImageView> imageViews,
        const std::span<const VkImageLayout> layouts = {});

    // -------------------------------------------------------------------------------------------------------
    // -------------------------------- Acceleration structure -----------------------------------------------
    // -------------------------------------------------------------------------------------------------------

    DescriptorSet& bindAccelerationStructure(
        const uint32_t binding, const uint32_t index,
        const TopLevelAccelerationStructure& accelerationStructure)
    {
        return bindAccelerationStructure(binding, index, accelerationStructure.getHandle());
    }
    DescriptorSet& bindAccelerationStructure(
        const uint32_t binding, const uint32_t index, const VkAccelerationStructureKHR accelerationStructure);

    template <typename T, size_t N>
    DescriptorSet& bindAccelerationStructures(
        const uint32_t binding, const uint32_t index, const utils::RefList<T, N>& accelerationStructures)
    {
        auto accelerationStructureHandles
            = makeHandleArray<VkAccelerationStructureKHR>(accelerationStructures);
        return bindAccelerationStructures(binding, index, accelerationStructureHandles);
    }
    template <typename Range>
        requires(isHandleRange<Range>())
    DescriptorSet& bindAccelerationStructures(
        const uint32_t binding, const uint32_t index, const Range& accelerationStructures)
    {
        auto accelerationStructureHandles
            = makeHandleArray<VkAccelerationStructureKHR>(accelerationStructures);
        return bindAccelerationStructures(binding, index, accelerationStructureHandles);
    }
    DescriptorSet& bindAccelerationStructures(
        const uint32_t binding, const uint32_t index,
        const std::span<const std::reference_wrapper<TopLevelAccelerationStructure>> accelerationStructures);
    DescriptorSet& bindAccelerationStructures(
        const uint32_t binding, const uint32_t index,
        const std::span<const VkAccelerationStructureKHR> accelerationStructures);

  private:
    template <typename VkHandle, typename T, size_t N>
    static std::array<VkHandle, N> makeHandleArray(const utils::RefList<T, N>& objects)
    {
        std::array<VkHandle, N> handles{};
        size_t index = 0;
        for(const auto& object : objects.span())
        {
            handles[index++] = object.get().getHandle();
        }
        return handles;
    }

    template <typename VkHandle, typename Range>
    static utils::ScopedArray<VkHandle> makeHandleArray(const Range& objects)
    {
        auto handles = utils::ScopedAllocator::allocateArray<VkHandle>(objects.size());
        size_t index = 0;
        for(const auto& object : objects)
        {
            handles[index++] = object.getHandle();
        }
        return handles;
    }

    const Device* device_{nullptr};
    const DescriptorPool* descriptorPool_{nullptr};

    VkDescriptorSet descriptorSet_{VK_NULL_HANDLE};

    bool initialized_{false};
};
} // namespace vkw

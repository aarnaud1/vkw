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

#include <vkw/vkw.hpp>

class TestUtils
{
  public:
    template <typename SrcBufferType>
    static bool uploadBuffer(
        const vkw::Device& device, const void* src, SrcBufferType& dst, const size_t count)
    {
        using T = typename SrcBufferType::value_type;

        if(dst.hostVisible())
        {
            return dst.copyFromHost(src, count);
        }
        else
        {
            vkw::HostStagingBuffer<T> stagingBuffer{device, count, VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
            VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.initialized());
            VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.copyFromHost(src, count));

            auto transferQueue = device.getQueues(vkw::QueueUsageBits::Transfer)[0];

            vkw::CommandPool cmdPool{device, transferQueue};
            VKW_CHECK_BOOL_RETURN_FALSE(cmdPool.initialized());

            auto cmdBuffer = cmdPool.createCommandBuffer();
            VKW_CHECK_BOOL_RETURN_FALSE(cmdBuffer.initialized());

            cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
            cmdBuffer.copyBuffer(stagingBuffer, dst);
            cmdBuffer.end();

            vkw::Fence transferFence{device};
            VKW_CHECK_BOOL_RETURN_FALSE(transferFence.initialized());

            VKW_CHECK_VK_RETURN_FALSE(transferQueue.submit(cmdBuffer, transferFence));
            VKW_CHECK_BOOL_RETURN_FALSE(transferFence.wait());
        }

        return true;
    }

    template <typename SrcBufferType>
    static bool downloadBuffer(
        const vkw::Device& device, const SrcBufferType& src, void* dst, const size_t count)
    {
        using T = typename SrcBufferType::value_type;

        if(src.hostVisible())
        {
            return src.copyToHost(dst, count);
        }
        else
        {
            vkw::HostStagingBuffer<T> stagingBuffer{device, count, VK_BUFFER_USAGE_TRANSFER_DST_BIT};
            VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.initialized());

            auto transferQueue = device.getQueues(vkw::QueueUsageBits::Transfer)[0];

            vkw::CommandPool cmdPool{device, transferQueue};
            VKW_CHECK_BOOL_RETURN_FALSE(cmdPool.initialized());

            auto cmdBuffer = cmdPool.createCommandBuffer();
            VKW_CHECK_BOOL_RETURN_FALSE(cmdBuffer.initialized());

            cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
            cmdBuffer.copyBuffer(src, stagingBuffer);
            cmdBuffer.end();

            vkw::Fence transferFence{device};
            VKW_CHECK_BOOL_RETURN_FALSE(transferFence.initialized());

            VKW_CHECK_VK_RETURN_FALSE(transferQueue.submit(cmdBuffer, transferFence));
            VKW_CHECK_BOOL_RETURN_FALSE(transferFence.wait());

            VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.copyToHost(dst, count));
        }

        return true;
    }

    template <typename DstBufferType>
    static bool uploadToDeviceBuffer(
        const vkw::Device& device, const void* src, DstBufferType& dst, const size_t count)
    {
        using T = typename DstBufferType::value_type;

        vkw::HostStagingBuffer<T> stagingBuffer{device, count, VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
        VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.initialized());
        VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.copyFromHost(src, count));

        auto transferQueue = device.getQueues(vkw::QueueUsageBits::Transfer)[0];

        vkw::CommandPool cmdPool{device, transferQueue};
        VKW_CHECK_BOOL_RETURN_FALSE(cmdPool.initialized());

        auto cmdBuffer = cmdPool.createCommandBuffer();
        VKW_CHECK_BOOL_RETURN_FALSE(cmdBuffer.initialized());

        cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
        cmdBuffer.copyBuffer(stagingBuffer, dst);
        cmdBuffer.end();

        vkw::Fence transferFence{device};
        VKW_CHECK_BOOL_RETURN_FALSE(transferFence.initialized());

        VKW_CHECK_VK_RETURN_FALSE(transferQueue.submit(cmdBuffer, transferFence));
        VKW_CHECK_BOOL_RETURN_FALSE(transferFence.wait());

        return true;
    }

    template <typename SrcBufferType>
    static bool downloadFromDeviceBuffer(
        const vkw::Device& device, const SrcBufferType& src, void* dst, const size_t count)
    {
        using T = typename SrcBufferType::value_type;

        vkw::HostStagingBuffer<T> stagingBuffer{device, count, VK_BUFFER_USAGE_TRANSFER_DST_BIT};
        VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.initialized());

        auto transferQueue = device.getQueues(vkw::QueueUsageBits::Transfer)[0];

        vkw::CommandPool cmdPool{device, transferQueue};
        VKW_CHECK_BOOL_RETURN_FALSE(cmdPool.initialized());

        auto cmdBuffer = cmdPool.createCommandBuffer();
        VKW_CHECK_BOOL_RETURN_FALSE(cmdBuffer.initialized());

        cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
        cmdBuffer.copyBuffer(src, stagingBuffer);
        cmdBuffer.end();

        vkw::Fence transferFence{device};
        VKW_CHECK_BOOL_RETURN_FALSE(transferFence.initialized());

        VKW_CHECK_VK_RETURN_FALSE(transferQueue.submit(cmdBuffer, transferFence));
        VKW_CHECK_BOOL_RETURN_FALSE(transferFence.wait());

        VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.copyToHost(dst, count));

        return true;
    }

    template <typename T, typename DstImageType>
    static bool uploadImage(
        const vkw::Device& device, const void* src, DstImageType& dst, const uint32_t w, const uint32_t h)
    {
        const uint32_t res = w * h;

        vkw::HostStagingBuffer<T> stagingBuffer{device, res, VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
        VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.initialized());
        VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.copyFromHost(src, res));

        auto transferQueue = device.getQueues(vkw::QueueUsageBits::Transfer)[0];

        vkw::CommandPool cmdPool{device, transferQueue};
        VKW_CHECK_BOOL_RETURN_FALSE(cmdPool.initialized());

        auto cmdBuffer = cmdPool.createCommandBuffer();
        VKW_CHECK_BOOL_RETURN_FALSE(cmdBuffer.initialized());

        cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

        VkBufferImageCopy copyRegion = {};
        copyRegion.bufferOffset = 0;
        copyRegion.bufferRowLength = w;
        copyRegion.bufferImageHeight = h;
        copyRegion.imageOffset = VkOffset3D{0, 0, 0};
        copyRegion.imageExtent = {w, h, 1};
        copyRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        copyRegion.imageSubresource.baseArrayLayer = 0;
        copyRegion.imageSubresource.layerCount = 1;
        copyRegion.imageSubresource.mipLevel = 0;
        cmdBuffer.copyBufferToImage(stagingBuffer, dst, VK_IMAGE_LAYOUT_GENERAL, {copyRegion});
        cmdBuffer.end();

        vkw::Fence transferFence{device};
        VKW_CHECK_BOOL_RETURN_FALSE(transferFence.initialized());

        VKW_CHECK_VK_RETURN_FALSE(transferQueue.submit(cmdBuffer, transferFence));
        VKW_CHECK_BOOL_RETURN_FALSE(transferFence.wait());

        return true;
    }

    template <typename T, typename SrcImageType>
    static bool downloadImage(
        const vkw::Device& device, const SrcImageType& src, void* dst, const uint32_t w, const uint32_t h)
    {
        const uint32_t res = w * h;

        vkw::HostStagingBuffer<T> stagingBuffer{device, res, VK_BUFFER_USAGE_TRANSFER_DST_BIT};
        VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.initialized());

        auto transferQueue = device.getQueues(vkw::QueueUsageBits::Transfer)[0];

        vkw::CommandPool cmdPool{device, transferQueue};
        VKW_CHECK_BOOL_RETURN_FALSE(cmdPool.initialized());

        auto cmdBuffer = cmdPool.createCommandBuffer();
        VKW_CHECK_BOOL_RETURN_FALSE(cmdBuffer.initialized());

        cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

        VkBufferImageCopy copyRegion = {};
        copyRegion.bufferOffset = 0;
        copyRegion.bufferRowLength = w;
        copyRegion.bufferImageHeight = h;
        copyRegion.imageOffset = VkOffset3D{0, 0, 0};
        copyRegion.imageExtent = {w, h, 1};
        copyRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        copyRegion.imageSubresource.baseArrayLayer = 0;
        copyRegion.imageSubresource.layerCount = 1;
        copyRegion.imageSubresource.mipLevel = 0;
        cmdBuffer.copyImageToBuffer(src, VK_IMAGE_LAYOUT_GENERAL, stagingBuffer, copyRegion);
        cmdBuffer.end();

        vkw::Fence transferFence{device};
        VKW_CHECK_BOOL_RETURN_FALSE(transferFence.initialized());

        VKW_CHECK_VK_RETURN_FALSE(transferQueue.submit(cmdBuffer, transferFence));
        VKW_CHECK_BOOL_RETURN_FALSE(transferFence.wait());

        VKW_CHECK_BOOL_RETURN_FALSE(stagingBuffer.copyToHost(dst, res));

        return true;
    }

    template <typename T>
    static bool checkBufferContents(const T* data, const T val, const size_t w, const size_t h)
    {
        for(size_t i = 0; i < w * h; ++i)
        {
            if(data[i] != val)
            {
                return false;
            }
        }
        return true;
    }

    template <typename T>
    static void fillPattern(T* data, const size_t count, const T seed = T{1})
    {
        for(size_t i = 0; i < count; ++i)
        {
            data[i] = static_cast<T>(seed + static_cast<T>(i));
        }
    }

    template <typename T>
    static bool checkPattern(const T* data, const size_t count, const T seed = T{1})
    {
        for(size_t i = 0; i < count; ++i)
        {
            if(data[i] != static_cast<T>(seed + static_cast<T>(i)))
            {
                return false;
            }
        }
        return true;
    }

    template <typename T>
    static bool compareData(const T* a, const T* b, const size_t count)
    {
        for(size_t i = 0; i < count; ++i)
        {
            if(a[i] != b[i])
            {
                return false;
            }
        }
        return true;
    }

    static bool downloadRGBA8Image(
        const vkw::Device& device, const vkw::BaseImage& image, std::vector<uint8_t>& outPixels,
        const uint32_t width, const uint32_t height);

    static bool checkSolidColor(
        const std::vector<uint8_t>& pixels, const uint32_t width, const uint32_t height, const uint8_t r,
        const uint8_t g, const uint8_t b, const uint8_t a);

    static bool checkColorRegion(
        const std::vector<uint8_t>& pixels, const uint32_t width, const uint32_t height,
        const uint32_t xBegin, const uint32_t xEnd, const uint32_t yBegin, const uint32_t yEnd,
        const uint8_t r, const uint8_t g, const uint8_t b, const uint8_t a, const uint8_t tolerance = 0);

    static bool isFormatSupported(
        const VkPhysicalDevice physicalDevice, const VkFormat format,
        const VkFormatFeatureFlags requiredFeatures, const VkImageTiling tiling = VK_IMAGE_TILING_OPTIMAL);

    static bool isImageSupported(
        const VkPhysicalDevice physicalDevice, const VkFormat format, const VkImageUsageFlags usage,
        const VkImageTiling tiling = VK_IMAGE_TILING_OPTIMAL);

    static bool changeImageLayout(
        const vkw::Device& device, const vkw::BaseImage& image, const VkImageLayout srcLayout,
        const VkImageLayout dstLayout);
};

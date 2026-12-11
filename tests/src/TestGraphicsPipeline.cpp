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

#include "TestGraphicsPipeline.hpp"

#include "Utils.hpp"

#include <vector>
#include <vkw/vkw.hpp>

static const char* testName = "GraphicsPipelineTest";

static constexpr uint32_t imgW = 16;
static constexpr uint32_t imgH = 16;
static constexpr VkFormat colorFormat = VK_FORMAT_R8G8B8A8_UNORM;
static constexpr VkFormat depthFormat = VK_FORMAT_D32_SFLOAT;

// -----------------------------------------------------------------------------------------------------------

static bool testBasicGraphicsPipelineRenderPass(const vkw::Device& device);
static bool testBasicGraphicsPipelineDynamicRendering(const vkw::Device& device);
static bool testPushConstantStages(const vkw::Device& device);
static bool testDynamicViewportScissor(const vkw::Device& device);
static bool testDepthTest(const vkw::Device& device);
static bool testBlend(const vkw::Device& device);

// -----------------------------------------------------------------------------------------------------------

static const uint32_t fullscreenRedVertSpv[] = {
#include "spv/FullscreenRed.vert.spv"
};
static const uint32_t fullscreenRedFragSpv[] = {
#include "spv/FullscreenRed.frag.spv"
};
static const uint32_t coloredQuadVertSpv[] = {
#include "spv/ColoredQuad.vert.spv"
};
static const uint32_t coloredQuadFragSpv[] = {
#include "spv/ColoredQuad.frag.spv"
};

// -----------------------------------------------------------------------------------------------------------

struct PushConstants
{
    float offsetX;
    float offsetY;
    float scaleX;
    float scaleY;
    float depth;
    alignas(16) float colorR;
    float colorG;
    float colorB;
    float colorA;
};

static_assert(sizeof(PushConstants) == 48);

// -----------------------------------------------------------------------------------------------------------

bool launchGraphicsPipelineTests(const vkw::Instance& instance, const VkPhysicalDevice physicalDevice)
{
    const std::vector<const char*> requiredExtensions = {};

    if(!TestUtils::isFormatSupported(
           physicalDevice, colorFormat,
           VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_TRANSFER_SRC_BIT))
    {
        vkw::utils::Log::Info(testName, "Color format not fully supported, skipping");
        return true;
    }

    VkPhysicalDeviceDynamicRenderingFeatures dynamicRenderingFeatures = {};
    dynamicRenderingFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES;
    dynamicRenderingFeatures.pNext = nullptr;

    VkPhysicalDeviceFeatures2 deviceFeatures = {};
    deviceFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    deviceFeatures.pNext = &dynamicRenderingFeatures;

    vkGetPhysicalDeviceFeatures2(physicalDevice, &deviceFeatures);

    vkw::Device device{};
    VKW_CHECK_BOOL_RETURN_FALSE(
        device.init(instance, physicalDevice, requiredExtensions, {}, &dynamicRenderingFeatures));

    uint32_t totalTests = 0;
    uint32_t failedTests = 0;

    vkw::utils::Log::Info(testName, "Checking basic graphics pipeline (render pass)...");
    if(!testBasicGraphicsPipelineRenderPass(device))
    {
        vkw::utils::Log::Warning(testName, "  Basic pipeline (render pass) - FAILED");
        failedTests++;
    }
    totalTests++;

    if(dynamicRenderingFeatures.dynamicRendering == VK_TRUE)
    {
        vkw::utils::Log::Info(testName, "Checking basic graphics pipeline (dynamic rendering)...");
        if(!testBasicGraphicsPipelineDynamicRendering(device))
        {
            vkw::utils::Log::Warning(testName, "  Basic pipeline (dynamic rendering) - FAILED");
            failedTests++;
        }
        totalTests++;
    }

    vkw::utils::Log::Info(testName, "Checking push constant shader stages...");
    if(!testPushConstantStages(device))
    {
        vkw::utils::Log::Warning(testName, "  Push constant stages - FAILED");
        failedTests++;
    }
    totalTests++;

    vkw::utils::Log::Info(testName, "Checking dynamic viewport/scissor...");
    if(!testDynamicViewportScissor(device))
    {
        vkw::utils::Log::Warning(testName, "  Dynamic viewport/scissor - FAILED");
        failedTests++;
    }
    totalTests++;

    vkw::utils::Log::Info(testName, "Checking depth test...");
    if(!testDepthTest(device))
    {
        vkw::utils::Log::Warning(testName, "  Depth test - FAILED");
        failedTests++;
    }
    totalTests++;

    vkw::utils::Log::Info(testName, "Checking blending...");
    if(!testBlend(device))
    {
        vkw::utils::Log::Warning(testName, "  Blending - FAILED");
        failedTests++;
    }
    totalTests++;

    vkw::utils::Log::Info(testName, "%u tests failed over %u", failedTests, totalTests);

    return failedTests == 0;
}

// -----------------------------------------------------------------------------------------------------------

// -----------------------------------------------------------------------------------------------------------

bool testBasicGraphicsPipelineRenderPass(const vkw::Device& device)
{
    vkw::DeviceImage<VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT> colorImage{
        device, VK_IMAGE_TYPE_2D, colorFormat, VkExtent3D{imgW, imgH, 1},
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
    if(!colorImage.initialized())
    {
        return false;
    }

    VkImageSubresourceRange subresourceRange = {};
    subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    subresourceRange.layerCount = 1;
    subresourceRange.levelCount = 1;

    vkw::ImageView colorView{device, colorImage, VK_IMAGE_VIEW_TYPE_2D, colorFormat, subresourceRange};
    if(!colorView.initialized())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL))
    {
        return false;
    }

    vkw::RenderPass renderPass{device};
    renderPass.addColorAttachment(
        colorFormat, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE);
    renderPass.addSubPass({0});
    renderPass.create();

    vkw::Framebuffer framebuffer{device, renderPass, imgW, imgH};
    framebuffer.addAttachment(colorView);
    framebuffer.create();

    vkw::PipelineLayout pipelineLayout{device};
    pipelineLayout.create();

    vkw::GraphicsPipeline pipeline{device};
    pipeline.addShaderStage(
        VK_SHADER_STAGE_VERTEX_BIT, reinterpret_cast<const char*>(fullscreenRedVertSpv),
        sizeof(fullscreenRedVertSpv));
    pipeline.addShaderStage(
        VK_SHADER_STAGE_FRAGMENT_BIT, reinterpret_cast<const char*>(fullscreenRedFragSpv),
        sizeof(fullscreenRedFragSpv));
    pipeline.viewports()[0]
        = VkViewport{0.0f, 0.0f, static_cast<float>(imgW), static_cast<float>(imgH), 0.0f, 1.0f};
    pipeline.scissors()[0] = VkRect2D{{0, 0}, {imgW, imgH}};
    if(!pipeline.createPipeline(renderPass, pipelineLayout))
    {
        return false;
    }

    vkw::CommandPool cmdPool{device, device.getQueues(vkw::QueueUsageBits::Graphics)[0]};
    if(!cmdPool.initialized())
    {
        return false;
    }

    auto cmdBuffer = cmdPool.createCommandBuffer();
    if(!cmdBuffer.initialized())
    {
        return false;
    }

    cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    cmdBuffer.beginRenderPass(
        renderPass, framebuffer.getHandle(), VkOffset2D{0, 0}, VkExtent2D{imgW, imgH},
        VkClearColorValue{{0.0f, 0.0f, 0.0f, 1.0f}});
    cmdBuffer.bindGraphicsPipeline(pipeline);
    cmdBuffer.draw(6, 1, 0, 0);
    cmdBuffer.endRenderPass();
    cmdBuffer.end();

    vkw::Fence fence{device};
    if(!fence.initialized())
    {
        return false;
    }
    if(device.getQueues(vkw::QueueUsageBits::Graphics)[0].submit(cmdBuffer, fence) != VK_SUCCESS)
    {
        return false;
    }
    if(!fence.wait())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL))
    {
        return false;
    }

    std::vector<uint8_t> pixels;
    if(!TestUtils::downloadRGBA8Image(device, colorImage, pixels, imgW, imgH))
    {
        return false;
    }

    if(!TestUtils::checkSolidColor(pixels, imgW, imgH, 255, 0, 0, 255))
    {
        vkw::utils::Log::Error(testName, "  Basic pipeline: unexpected color output");
        return false;
    }

    return true;
}

// -----------------------------------------------------------------------------------------------------------

bool testBasicGraphicsPipelineDynamicRendering(const vkw::Device& device)
{
    vkw::DeviceImage<VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT> colorImage{
        device, VK_IMAGE_TYPE_2D, colorFormat, VkExtent3D{imgW, imgH, 1},
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
    if(!colorImage.initialized())
    {
        return false;
    }

    VkImageSubresourceRange subresourceRange = {};
    subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    subresourceRange.layerCount = 1;
    subresourceRange.levelCount = 1;

    vkw::ImageView colorView{device, colorImage, VK_IMAGE_VIEW_TYPE_2D, colorFormat, subresourceRange};
    if(!colorView.initialized())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL))
    {
        return false;
    }

    vkw::PipelineLayout pipelineLayout{device};
    pipelineLayout.create();

    vkw::GraphicsPipeline pipeline{device};
    pipeline.addShaderStage(
        VK_SHADER_STAGE_VERTEX_BIT, reinterpret_cast<const char*>(fullscreenRedVertSpv),
        sizeof(fullscreenRedVertSpv));
    pipeline.addShaderStage(
        VK_SHADER_STAGE_FRAGMENT_BIT, reinterpret_cast<const char*>(fullscreenRedFragSpv),
        sizeof(fullscreenRedFragSpv));
    pipeline.viewports()[0]
        = VkViewport{0.0f, 0.0f, static_cast<float>(imgW), static_cast<float>(imgH), 0.0f, 1.0f};
    pipeline.scissors()[0] = VkRect2D{{0, 0}, {imgW, imgH}};
    if(!pipeline.createPipeline(pipelineLayout, {colorFormat}))
    {
        return false;
    }

    vkw::CommandPool cmdPool{device, device.getQueues(vkw::QueueUsageBits::Graphics)[0]};
    if(!cmdPool.initialized())
    {
        return false;
    }

    auto cmdBuffer = cmdPool.createCommandBuffer();
    if(!cmdBuffer.initialized())
    {
        return false;
    }

    VkClearValue clearValue{};
    clearValue.color = VkClearColorValue{{0.0f, 0.0f, 0.0f, 1.0f}};
    vkw::RenderingAttachment colorAttachment{
        colorView, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, clearValue, VK_ATTACHMENT_LOAD_OP_CLEAR,
        VK_ATTACHMENT_STORE_OP_STORE};

    cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    cmdBuffer.beginRendering(colorAttachment, VkRect2D{{0, 0}, {imgW, imgH}});
    cmdBuffer.bindGraphicsPipeline(pipeline);
    cmdBuffer.draw(6, 1, 0, 0);
    cmdBuffer.endRendering();
    cmdBuffer.end();

    vkw::Fence fence{device};
    if(!fence.initialized())
    {
        return false;
    }
    if(device.getQueues(vkw::QueueUsageBits::Graphics)[0].submit(cmdBuffer, fence) != VK_SUCCESS)
    {
        return false;
    }
    if(!fence.wait())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL))
    {
        return false;
    }

    std::vector<uint8_t> pixels;
    if(!TestUtils::downloadRGBA8Image(device, colorImage, pixels, imgW, imgH))
    {
        return false;
    }

    if(!TestUtils::checkSolidColor(pixels, imgW, imgH, 255, 0, 0, 255))
    {
        vkw::utils::Log::Error(testName, "  Dynamic rendering: unexpected color output");
        return false;
    }

    return true;
}

// -----------------------------------------------------------------------------------------------------------

bool testPushConstantStages(const vkw::Device& device)
{
    vkw::DeviceImage<VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT> colorImage{
        device, VK_IMAGE_TYPE_2D, colorFormat, VkExtent3D{imgW, imgH, 1},
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
    if(!colorImage.initialized())
    {
        return false;
    }

    VkImageSubresourceRange subresourceRange = {};
    subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    subresourceRange.layerCount = 1;
    subresourceRange.levelCount = 1;

    vkw::ImageView colorView{device, colorImage, VK_IMAGE_VIEW_TYPE_2D, colorFormat, subresourceRange};
    if(!colorView.initialized())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL))
    {
        return false;
    }

    vkw::RenderPass renderPass{device};
    renderPass.addColorAttachment(
        colorFormat, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE);
    renderPass.addSubPass({0});
    renderPass.create();

    vkw::Framebuffer framebuffer{device, renderPass, imgW, imgH};
    framebuffer.addAttachment(colorView);
    framebuffer.create();

    struct Params
    {
        struct alignas(4)
        {
            float x, y;
        } offset;
        struct alignas(4)
        {
            float x, y;
        } scale;
        float depth;
        struct alignas(16)
        {
            float x, y, z, w;
        } color;
    };

    vkw::PipelineLayout pipelineLayout{device};
    pipelineLayout.reservePushConstants<Params>(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT);
    pipelineLayout.create();

    vkw::GraphicsPipeline pipeline{device};
    pipeline.addShaderStage(
        VK_SHADER_STAGE_VERTEX_BIT, reinterpret_cast<const char*>(coloredQuadVertSpv),
        sizeof(coloredQuadVertSpv));
    pipeline.addShaderStage(
        VK_SHADER_STAGE_FRAGMENT_BIT, reinterpret_cast<const char*>(coloredQuadFragSpv),
        sizeof(coloredQuadFragSpv));
    pipeline.viewports()[0]
        = VkViewport{0.0f, 0.0f, static_cast<float>(imgW), static_cast<float>(imgH), 0.0f, 1.0f};
    pipeline.scissors()[0] = VkRect2D{{0, 0}, {imgW, imgH}};
    if(!pipeline.createPipeline(renderPass, pipelineLayout))
    {
        return false;
    }

    vkw::CommandPool cmdPool{device, device.getQueues(vkw::QueueUsageBits::Graphics)[0]};
    if(!cmdPool.initialized())
    {
        return false;
    }

    auto cmdBuffer = cmdPool.createCommandBuffer();
    if(!cmdBuffer.initialized())
    {
        return false;
    }

    Params params{};
    params.offset = {0.0f, 0.0f};
    params.scale = {1.0f, 1.0f};
    params.depth = 1.0f;
    params.color = {1.0f, 0.0f, 0.0f, 1.0f};

    cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    cmdBuffer.beginRenderPass(
        renderPass, framebuffer.getHandle(), VkOffset2D{0, 0}, VkExtent2D{imgW, imgH},
        VkClearColorValue{{0.0f, 0.0f, 0.0f, 1.0f}});
    cmdBuffer.bindGraphicsPipeline(pipeline);
    cmdBuffer.pushConstants(
        pipelineLayout, params, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT);
    cmdBuffer.draw(6, 1, 0, 0);
    cmdBuffer.endRenderPass();
    cmdBuffer.end();

    vkw::Fence fence{device};
    if(!fence.initialized())
    {
        return false;
    }
    if(device.getQueues(vkw::QueueUsageBits::Graphics)[0].submit(cmdBuffer, fence) != VK_SUCCESS)
    {
        return false;
    }
    if(!fence.wait())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL))
    {
        return false;
    }

    std::vector<uint8_t> pixels;
    if(!TestUtils::downloadRGBA8Image(device, colorImage, pixels, imgW, imgH))
    {
        return false;
    }

    if(!TestUtils::checkSolidColor(pixels, imgW, imgH, 255, 0, 0, 255))
    {
        vkw::utils::Log::Error(testName, "  Basic pipeline: unexpected color output");
        return false;
    }

    return true;
}

// -----------------------------------------------------------------------------------------------------------

bool testDynamicViewportScissor(const vkw::Device& device)
{
    vkw::DeviceImage<VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT> colorImage{
        device, VK_IMAGE_TYPE_2D, colorFormat, VkExtent3D{imgW, imgH, 1},
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
    if(!colorImage.initialized())
    {
        return false;
    }

    VkImageSubresourceRange subresourceRange = {};
    subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    subresourceRange.layerCount = 1;
    subresourceRange.levelCount = 1;

    vkw::ImageView colorView{device, colorImage, VK_IMAGE_VIEW_TYPE_2D, colorFormat, subresourceRange};
    if(!colorView.initialized())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL))
    {
        return false;
    }

    vkw::RenderPass renderPass{device};
    renderPass.addColorAttachment(
        colorFormat, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE);
    renderPass.addSubPass({0});
    renderPass.create();

    vkw::Framebuffer framebuffer{device, renderPass, imgW, imgH};
    framebuffer.addAttachment(colorView);
    framebuffer.create();

    constexpr VkShaderStageFlags shaderStages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    vkw::PipelineLayout pipelineLayout{device};
    pipelineLayout.reservePushConstants<PushConstants>(shaderStages);
    if(!pipelineLayout.create())
    {
        return false;
    }

    vkw::GraphicsPipeline pipeline{device};
    pipeline.addShaderStage(
        VK_SHADER_STAGE_VERTEX_BIT, reinterpret_cast<const char*>(coloredQuadVertSpv),
        sizeof(coloredQuadVertSpv));
    pipeline.addShaderStage(
        VK_SHADER_STAGE_FRAGMENT_BIT, reinterpret_cast<const char*>(coloredQuadFragSpv),
        sizeof(coloredQuadFragSpv));
    pipeline.addDynamicState(VK_DYNAMIC_STATE_VIEWPORT).addDynamicState(VK_DYNAMIC_STATE_SCISSOR);
    if(!pipeline.createPipeline(renderPass, pipelineLayout))
    {
        return false;
    }

    const auto graphicsQueue = device.getQueues(vkw::QueueUsageBits::Graphics)[0];
    vkw::CommandPool cmdPool{device, graphicsQueue};
    if(!cmdPool.initialized())
    {
        return false;
    }

    auto cmdBuffer = cmdPool.createCommandBuffer();
    if(!cmdBuffer.initialized())
    {
        return false;
    }

    PushConstants params{};
    params.offsetX = 0.0f;
    params.offsetY = 0.0f;
    params.scaleX = 1.0f;
    params.scaleY = 1.0f;
    params.depth = 0.0f;

    cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    cmdBuffer.beginRenderPass(
        renderPass, framebuffer.getHandle(), VkOffset2D{0, 0}, VkExtent2D{imgW, imgH},
        VkClearColorValue{{0.0f, 0.0f, 0.0f, 1.0f}});
    cmdBuffer.bindGraphicsPipeline(pipeline);

    params.colorR = 1.0f;
    params.colorG = 0.0f;
    params.colorB = 0.0f;
    params.colorA = 1.0f;
    cmdBuffer.setViewport(0.0f, 0.0f, static_cast<float>(imgW / 2), static_cast<float>(imgH));
    cmdBuffer.setScissor(VkOffset2D{0, 0}, VkExtent2D{imgW, imgH});
    cmdBuffer.pushConstants(pipelineLayout, params, shaderStages);
    cmdBuffer.draw(6, 1, 0, 0);

    params.colorR = 0.0f;
    params.colorG = 1.0f;
    params.colorB = 0.0f;
    params.colorA = 1.0f;
    cmdBuffer.setViewport(0.0f, 0.0f, static_cast<float>(imgW), static_cast<float>(imgH));
    cmdBuffer.setScissor(VkOffset2D{static_cast<int32_t>(imgW / 2), 0}, VkExtent2D{imgW / 2, imgH});
    cmdBuffer.pushConstants(pipelineLayout, params, shaderStages);
    cmdBuffer.draw(6, 1, 0, 0);

    cmdBuffer.endRenderPass();
    cmdBuffer.end();

    vkw::Fence fence{device};
    if(!fence.initialized())
    {
        return false;
    }
    if(graphicsQueue.submit(cmdBuffer, fence) != VK_SUCCESS || !fence.wait())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL))
    {
        return false;
    }

    std::vector<uint8_t> pixels;
    if(!TestUtils::downloadRGBA8Image(device, colorImage, pixels, imgW, imgH))
    {
        return false;
    }

    if(!TestUtils::checkColorRegion(pixels, imgW, imgH, 0, imgW / 2, 0, imgH, 255, 0, 0, 255)
       || !TestUtils::checkColorRegion(pixels, imgW, imgH, imgW / 2, imgW, 0, imgH, 0, 255, 0, 255))
    {
        vkw::utils::Log::Error(testName, "  Dynamic viewport/scissor: unexpected color output");
        return false;
    }

    return true;
}

// -----------------------------------------------------------------------------------------------------------

bool testDepthTest(const vkw::Device& device)
{
    if(!TestUtils::isFormatSupported(
           device.getPhysicalDevice(), depthFormat, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)
       || !TestUtils::isImageSupported(
           device.getPhysicalDevice(), depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT))
    {
        vkw::utils::Log::Info(testName, "Depth format not supported, skipping depth test");
        return true;
    }

    vkw::DeviceImage<VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT> colorImage{
        device, VK_IMAGE_TYPE_2D, colorFormat, VkExtent3D{imgW, imgH, 1},
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
    if(!colorImage.initialized())
    {
        return false;
    }

    vkw::DeviceImage<VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT> depthImage{
        device, VK_IMAGE_TYPE_2D, depthFormat, VkExtent3D{imgW, imgH, 1},
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT};
    if(!depthImage.initialized())
    {
        return false;
    }

    VkImageSubresourceRange colorSubresourceRange = {};
    colorSubresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    colorSubresourceRange.layerCount = 1;
    colorSubresourceRange.levelCount = 1;

    vkw::ImageView colorView{device, colorImage, VK_IMAGE_VIEW_TYPE_2D, colorFormat, colorSubresourceRange};
    if(!colorView.initialized())
    {
        return false;
    }

    VkImageSubresourceRange depthSubresourceRange = {};
    depthSubresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    depthSubresourceRange.layerCount = 1;
    depthSubresourceRange.levelCount = 1;

    vkw::ImageView depthView{device, depthImage, VK_IMAGE_VIEW_TYPE_2D, depthFormat, depthSubresourceRange};
    if(!depthView.initialized())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL))
    {
        return false;
    }

    vkw::RenderPass renderPass{device};
    renderPass.addColorAttachment(
        colorFormat, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE);
    renderPass.addDepthStencilAttachment(
        depthFormat, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE);
    renderPass.addSubPass({0}, {1});
    renderPass.create();

    vkw::Framebuffer framebuffer{device, renderPass, imgW, imgH};
    framebuffer.addAttachment(colorView).addAttachment(depthView);
    framebuffer.create();

    constexpr VkShaderStageFlags shaderStages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    vkw::PipelineLayout pipelineLayout{device};
    pipelineLayout.reservePushConstants<PushConstants>(shaderStages);
    if(!pipelineLayout.create())
    {
        return false;
    }

    vkw::GraphicsPipeline pipeline{device};
    pipeline.addShaderStage(
        VK_SHADER_STAGE_VERTEX_BIT, reinterpret_cast<const char*>(coloredQuadVertSpv),
        sizeof(coloredQuadVertSpv));
    pipeline.addShaderStage(
        VK_SHADER_STAGE_FRAGMENT_BIT, reinterpret_cast<const char*>(coloredQuadFragSpv),
        sizeof(coloredQuadFragSpv));
    pipeline.viewports()[0]
        = VkViewport{0.0f, 0.0f, static_cast<float>(imgW), static_cast<float>(imgH), 0.0f, 1.0f};
    pipeline.scissors()[0] = VkRect2D{{0, 0}, {imgW, imgH}};
    pipeline.depthStencilStateInfo().depthTestEnable = VK_TRUE;
    pipeline.depthStencilStateInfo().depthWriteEnable = VK_TRUE;
    pipeline.depthStencilStateInfo().depthCompareOp = VK_COMPARE_OP_LESS;
    if(!pipeline.createPipeline(renderPass, pipelineLayout))
    {
        return false;
    }

    const auto graphicsQueue = device.getQueues(vkw::QueueUsageBits::Graphics)[0];
    vkw::CommandPool cmdPool{device, graphicsQueue};
    if(!cmdPool.initialized())
    {
        return false;
    }

    auto cmdBuffer = cmdPool.createCommandBuffer();
    if(!cmdBuffer.initialized())
    {
        return false;
    }

    PushConstants params{};
    params.offsetX = 0.0f;
    params.offsetY = 0.0f;
    params.scaleX = 1.0f;
    params.scaleY = 1.0f;
    params.depth = 0.75f;
    params.colorR = 1.0f;
    params.colorG = 0.0f;
    params.colorB = 0.0f;
    params.colorA = 1.0f;

    cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    cmdBuffer.beginRenderPass(
        renderPass, framebuffer.getHandle(), VkOffset2D{0, 0}, VkExtent2D{imgW, imgH},
        VkClearColorValue{{0.0f, 0.0f, 0.0f, 1.0f}});
    cmdBuffer.bindGraphicsPipeline(pipeline);
    cmdBuffer.pushConstants(pipelineLayout, params, shaderStages);
    cmdBuffer.draw(6, 1, 0, 0);

    params.scaleX = 0.5f;
    params.scaleY = 0.5f;
    params.depth = 0.25f;
    params.colorR = 0.0f;
    params.colorG = 1.0f;
    params.colorB = 0.0f;
    cmdBuffer.pushConstants(pipelineLayout, params, shaderStages);
    cmdBuffer.draw(6, 1, 0, 0);

    params.depth = 0.5f;
    params.colorR = 0.0f;
    params.colorG = 0.0f;
    params.colorB = 1.0f;
    cmdBuffer.pushConstants(pipelineLayout, params, shaderStages);
    cmdBuffer.draw(6, 1, 0, 0);
    cmdBuffer.endRenderPass();
    cmdBuffer.end();

    vkw::Fence fence{device};
    if(!fence.initialized())
    {
        return false;
    }
    if(graphicsQueue.submit(cmdBuffer, fence) != VK_SUCCESS || !fence.wait())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL))
    {
        return false;
    }

    std::vector<uint8_t> pixels;
    if(!TestUtils::downloadRGBA8Image(device, colorImage, pixels, imgW, imgH))
    {
        return false;
    }

    if(!TestUtils::checkColorRegion(pixels, imgW, imgH, 0, imgW, 0, imgH / 4, 255, 0, 0, 255)
       || !TestUtils::checkColorRegion(pixels, imgW, imgH, 0, imgW, 3 * imgH / 4, imgH, 255, 0, 0, 255)
       || !TestUtils::checkColorRegion(
           pixels, imgW, imgH, 0, imgW / 4, imgH / 4, 3 * imgH / 4, 255, 0, 0, 255)
       || !TestUtils::checkColorRegion(
           pixels, imgW, imgH, 3 * imgW / 4, imgW, imgH / 4, 3 * imgH / 4, 255, 0, 0, 255)
       || !TestUtils::checkColorRegion(
           pixels, imgW, imgH, imgW / 4, 3 * imgW / 4, imgH / 4, 3 * imgH / 4, 0, 255, 0, 255))
    {
        vkw::utils::Log::Error(testName, "  Depth test: unexpected color output");
        return false;
    }

    return true;
}

// -----------------------------------------------------------------------------------------------------------

bool testBlend(const vkw::Device& device)
{
    vkw::DeviceImage<VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT> colorImage{
        device, VK_IMAGE_TYPE_2D, colorFormat, VkExtent3D{imgW, imgH, 1},
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
    if(!colorImage.initialized())
    {
        return false;
    }

    VkImageSubresourceRange subresourceRange = {};
    subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    subresourceRange.layerCount = 1;
    subresourceRange.levelCount = 1;

    vkw::ImageView colorView{device, colorImage, VK_IMAGE_VIEW_TYPE_2D, colorFormat, subresourceRange};
    if(!colorView.initialized())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL))
    {
        return false;
    }

    vkw::RenderPass renderPass{device};
    renderPass.addColorAttachment(
        colorFormat, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE);
    renderPass.addSubPass({0});
    renderPass.create();

    vkw::Framebuffer framebuffer{device, renderPass, imgW, imgH};
    framebuffer.addAttachment(colorView);
    framebuffer.create();

    constexpr VkShaderStageFlags shaderStages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    vkw::PipelineLayout pipelineLayout{device};
    pipelineLayout.reservePushConstants<PushConstants>(shaderStages);
    if(!pipelineLayout.create())
    {
        return false;
    }

    vkw::GraphicsPipeline pipeline{device};
    pipeline.addShaderStage(
        VK_SHADER_STAGE_VERTEX_BIT, reinterpret_cast<const char*>(coloredQuadVertSpv),
        sizeof(coloredQuadVertSpv));
    pipeline.addShaderStage(
        VK_SHADER_STAGE_FRAGMENT_BIT, reinterpret_cast<const char*>(coloredQuadFragSpv),
        sizeof(coloredQuadFragSpv));
    pipeline.viewports()[0]
        = VkViewport{0.0f, 0.0f, static_cast<float>(imgW), static_cast<float>(imgH), 0.0f, 1.0f};
    pipeline.scissors()[0] = VkRect2D{{0, 0}, {imgW, imgH}};

    auto& blend = pipeline.colorBlendAttachmentStates()[0];
    blend.blendEnable = VK_TRUE;
    blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend.colorBlendOp = VK_BLEND_OP_ADD;
    blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend.alphaBlendOp = VK_BLEND_OP_ADD;
    if(!pipeline.createPipeline(renderPass, pipelineLayout))
    {
        return false;
    }

    const auto graphicsQueue = device.getQueues(vkw::QueueUsageBits::Graphics)[0];
    vkw::CommandPool cmdPool{device, graphicsQueue};
    if(!cmdPool.initialized())
    {
        return false;
    }

    auto cmdBuffer = cmdPool.createCommandBuffer();
    if(!cmdBuffer.initialized())
    {
        return false;
    }

    PushConstants params{};
    params.offsetX = 0.0f;
    params.offsetY = 0.0f;
    params.scaleX = 1.0f;
    params.scaleY = 1.0f;
    params.depth = 0.0f;
    params.colorR = 1.0f;
    params.colorG = 0.0f;
    params.colorB = 0.0f;
    params.colorA = 0.5f;

    cmdBuffer.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    cmdBuffer.beginRenderPass(
        renderPass, framebuffer.getHandle(), VkOffset2D{0, 0}, VkExtent2D{imgW, imgH},
        VkClearColorValue{{0.0f, 0.0f, 1.0f, 1.0f}});
    cmdBuffer.bindGraphicsPipeline(pipeline);
    cmdBuffer.pushConstants(pipelineLayout, params, shaderStages);
    cmdBuffer.draw(6, 1, 0, 0);
    cmdBuffer.endRenderPass();
    cmdBuffer.end();

    vkw::Fence fence{device};
    if(!fence.initialized())
    {
        return false;
    }
    if(graphicsQueue.submit(cmdBuffer, fence) != VK_SUCCESS || !fence.wait())
    {
        return false;
    }

    if(!TestUtils::changeImageLayout(
           device, colorImage, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL))
    {
        return false;
    }

    std::vector<uint8_t> pixels;
    if(!TestUtils::downloadRGBA8Image(device, colorImage, pixels, imgW, imgH))
    {
        return false;
    }

    if(!TestUtils::checkColorRegion(pixels, imgW, imgH, 0, imgW, 0, imgH, 128, 0, 128, 255, 1))
    {
        vkw::utils::Log::Error(testName, "  Blending: unexpected color output");
        return false;
    }

    return true;
}

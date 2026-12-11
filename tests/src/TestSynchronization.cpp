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

#include "TestSynchronization.hpp"

#include <array>
#include <functional>
#include <span>
#include <vector>

static const char* testName = "SynchronizationTest";

static bool recordEmptyCommands(std::vector<vkw::CommandBuffer>& commandBuffers)
{
    for(auto& commandBuffer : commandBuffers)
    {
        if(!commandBuffer.initialized() || !commandBuffer.begin() || !commandBuffer.end())
        {
            return false;
        }
    }
    return true;
}

static bool submitAndWait(const vkw::Queue& queue, const vkw::CommandBuffer& commandBuffer, vkw::Fence& fence)
{
    if(queue.submit(commandBuffer, fence) != VK_SUCCESS)
    {
        return false;
    }
    return fence.waitAndReset();
}

static bool testFences(const vkw::Device& device, const vkw::Queue& queue)
{
    vkw::CommandPool commandPool{device, queue};
    if(!commandPool.initialized())
    {
        return false;
    }

    auto commandBuffers = commandPool.createCommandBuffers(4);
    if(commandBuffers.size() != 4 || !recordEmptyCommands(commandBuffers))
    {
        return false;
    }

    vkw::Fence signaledFence{device, true};
    if(!signaledFence.initialized() || signaledFence.getStatus() != VK_SUCCESS || !signaledFence.wait(0)
       || !signaledFence.reset() || signaledFence.getStatus() != VK_NOT_READY)
    {
        return false;
    }

    vkw::Fence fence{device};
    if(!fence.initialized() || fence.getStatus() != VK_NOT_READY)
    {
        return false;
    }
    if(queue.submit(commandBuffers[0], fence) != VK_SUCCESS || !fence.wait()
       || fence.getStatus() != VK_SUCCESS || !fence.reset() || fence.getStatus() != VK_NOT_READY)
    {
        return false;
    }
    if(queue.submit(commandBuffers[1], fence) != VK_SUCCESS || !fence.waitAndReset()
       || fence.getStatus() != VK_NOT_READY)
    {
        return false;
    }

    std::vector<vkw::Fence> fences;
    fences.reserve(2);
    fences.emplace_back(device);
    fences.emplace_back(device);
    if(!fences[0].initialized() || !fences[1].initialized())
    {
        return false;
    }

    if(queue.submit(commandBuffers[2], fences[0]) != VK_SUCCESS
       || queue.submit(commandBuffers[3], fences[1]) != VK_SUCCESS || !vkw::Fence::wait(device, fences)
       || fences[0].getStatus() != VK_SUCCESS || fences[1].getStatus() != VK_SUCCESS
       || !vkw::Fence::waitAndReset(device, fences) || fences[0].getStatus() != VK_NOT_READY
       || fences[1].getStatus() != VK_NOT_READY)
    {
        return false;
    }

    std::vector<vkw::Fence*> fencePointers{&fences[0], &fences[1]};
    if(queue.submit(commandBuffers[2], fences[0]) != VK_SUCCESS
       || queue.submit(commandBuffers[3], fences[1]) != VK_SUCCESS || !vkw::Fence::wait(device, fencePointers)
       || !vkw::Fence::waitAndReset(device, fencePointers) || fences[0].getStatus() != VK_NOT_READY
       || fences[1].getStatus() != VK_NOT_READY)
    {
        return false;
    }

    const std::vector<vkw::Fence> emptyFences{};
    const std::vector<vkw::Fence*> emptyFencePointers{};
    return vkw::Fence::wait(device, emptyFences, 0) && vkw::Fence::waitAndReset(device, emptyFences, 0)
           && vkw::Fence::wait(device, emptyFencePointers, 0)
           && vkw::Fence::waitAndReset(device, emptyFencePointers, 0);
}

static bool testBinarySemaphores(const vkw::Device& device, const vkw::Queue& queue)
{
    vkw::Semaphore semaphore{device};
    if(!semaphore.initialized())
    {
        return false;
    }

    vkw::CommandPool commandPool{device, queue};
    if(!commandPool.initialized())
    {
        return false;
    }

    auto commandBuffers = commandPool.createCommandBuffers(2);
    if(commandBuffers.size() != 2 || !recordEmptyCommands(commandBuffers))
    {
        return false;
    }

    std::vector<std::reference_wrapper<vkw::Semaphore>> emptySemaphores;
    std::vector<VkPipelineStageFlags> emptyStages;
    std::array<std::reference_wrapper<vkw::Semaphore>, 1> semaphoreRef{std::ref(semaphore)};
    std::array<VkPipelineStageFlags, 1> waitStages{VK_PIPELINE_STAGE_ALL_COMMANDS_BIT};

    std::span<std::reference_wrapper<vkw::Semaphore>> noWaitSemaphores{emptySemaphores};
    std::span<VkPipelineStageFlags> noWaitStages{emptyStages};
    std::span<std::reference_wrapper<vkw::Semaphore>> signalSemaphores{semaphoreRef};
    std::span<std::reference_wrapper<vkw::Semaphore>> waitSemaphores{semaphoreRef};
    std::span<VkPipelineStageFlags> waitStageSpan{waitStages};
    std::span<std::reference_wrapper<vkw::Semaphore>> noSignalSemaphores{emptySemaphores};

    if(queue.submit(commandBuffers[0], noWaitSemaphores, noWaitStages, signalSemaphores) != VK_SUCCESS)
    {
        return false;
    }

    vkw::Fence completionFence{device};
    if(!completionFence.initialized())
    {
        return false;
    }

    return queue.submit(commandBuffers[1], waitSemaphores, waitStageSpan, noSignalSemaphores, completionFence)
               == VK_SUCCESS
           && completionFence.wait();
}

static bool testLegacyEvents(const vkw::Device& device, const vkw::Queue& queue)
{
    vkw::Event event{device};
    if(!event.initialized()
       || device.vk().vkGetEventStatus(device.getHandle(), event.getHandle()) != VK_EVENT_RESET
       || device.vk().vkSetEvent(device.getHandle(), event.getHandle()) != VK_SUCCESS)
    {
        return false;
    }

    vkw::CommandPool commandPool{device, queue};
    if(!commandPool.initialized())
    {
        return false;
    }

    auto commandBuffers = commandPool.createCommandBuffers(2);
    if(commandBuffers.size() != 2)
    {
        return false;
    }

    VkMemoryBarrier memoryBarrier{};
    memoryBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    std::array<VkMemoryBarrier, 1> memoryBarriers{memoryBarrier};
    std::span<VkMemoryBarrier> memoryBarrierSpan{memoryBarriers};
    std::span<VkBufferMemoryBarrier> noBufferBarriers;
    std::span<VkImageMemoryBarrier> noImageBarriers;

    if(!commandBuffers[0].begin())
    {
        return false;
    }
    commandBuffers[0].waitEvent(
        event, VK_PIPELINE_STAGE_HOST_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, memoryBarrierSpan,
        noBufferBarriers, noImageBarriers);
    if(!commandBuffers[0].end())
    {
        return false;
    }

    if(!commandBuffers[1].begin())
    {
        return false;
    }
    commandBuffers[1].setEvent(event, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
    if(!commandBuffers[1].end())
    {
        return false;
    }

    vkw::Fence fence{device};
    if(!fence.initialized() || !submitAndWait(queue, commandBuffers[0], fence)
       || device.vk().vkGetEventStatus(device.getHandle(), event.getHandle()) != VK_EVENT_SET
       || device.vk().vkResetEvent(device.getHandle(), event.getHandle()) != VK_SUCCESS
       || device.vk().vkGetEventStatus(device.getHandle(), event.getHandle()) != VK_EVENT_RESET
       || !submitAndWait(queue, commandBuffers[1], fence)
       || device.vk().vkGetEventStatus(device.getHandle(), event.getHandle()) != VK_EVENT_SET)
    {
        return false;
    }

    return device.vk().vkResetEvent(device.getHandle(), event.getHandle()) == VK_SUCCESS
           && device.vk().vkGetEventStatus(device.getHandle(), event.getHandle()) == VK_EVENT_RESET;
}

static bool testSynchronization2Events(const vkw::Device& device, const vkw::Queue& queue)
{
    vkw::Event event{device};
    if(!event.initialized()
       || device.vk().vkGetEventStatus(device.getHandle(), event.getHandle()) != VK_EVENT_RESET
       || device.vk().vkSetEvent(device.getHandle(), event.getHandle()) != VK_SUCCESS)
    {
        return false;
    }

    vkw::CommandPool commandPool{device, queue};
    if(!commandPool.initialized())
    {
        return false;
    }

    auto commandBuffers = commandPool.createCommandBuffers(2);
    if(commandBuffers.size() != 2)
    {
        return false;
    }

    VkMemoryBarrier2 waitMemoryBarrier{};
    waitMemoryBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    waitMemoryBarrier.srcStageMask = VK_PIPELINE_STAGE_2_HOST_BIT;
    waitMemoryBarrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    std::array<VkMemoryBarrier2, 1> waitMemoryBarriers{waitMemoryBarrier};
    std::span<VkMemoryBarrier2> waitMemoryBarrierSpan{waitMemoryBarriers};

    VkMemoryBarrier2 setMemoryBarrier{};
    setMemoryBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    setMemoryBarrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    setMemoryBarrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    std::array<VkMemoryBarrier2, 1> setMemoryBarriers{setMemoryBarrier};
    std::span<VkMemoryBarrier2> setMemoryBarrierSpan{setMemoryBarriers};
    std::span<VkBufferMemoryBarrier2> noBufferBarriers;
    std::span<VkImageMemoryBarrier2> noImageBarriers;

    if(!commandBuffers[0].begin())
    {
        return false;
    }
    commandBuffers[0].waitEvent(event, 0, waitMemoryBarrierSpan, noBufferBarriers, noImageBarriers);
    if(!commandBuffers[0].end())
    {
        return false;
    }

    if(!commandBuffers[1].begin())
    {
        return false;
    }
    commandBuffers[1].setEvent(event, 0, setMemoryBarrierSpan, noBufferBarriers, noImageBarriers);
    if(!commandBuffers[1].end())
    {
        return false;
    }

    vkw::Fence fence{device};
    if(!fence.initialized() || !submitAndWait(queue, commandBuffers[0], fence)
       || device.vk().vkGetEventStatus(device.getHandle(), event.getHandle()) != VK_EVENT_SET
       || device.vk().vkResetEvent(device.getHandle(), event.getHandle()) != VK_SUCCESS
       || device.vk().vkGetEventStatus(device.getHandle(), event.getHandle()) != VK_EVENT_RESET
       || !submitAndWait(queue, commandBuffers[1], fence)
       || device.vk().vkGetEventStatus(device.getHandle(), event.getHandle()) != VK_EVENT_SET)
    {
        return false;
    }

    return device.vk().vkResetEvent(device.getHandle(), event.getHandle()) == VK_SUCCESS
           && device.vk().vkGetEventStatus(device.getHandle(), event.getHandle()) == VK_EVENT_RESET;
}

static bool testTimelineSemaphores(const vkw::Device& device, const vkw::Queue& queue)
{
    vkw::TimelineSemaphore timelineSemaphore{device, 4};
    vkw::TimelineSemaphore waitSemaphore{device, 7};
    vkw::TimelineSemaphore signalSemaphore{device, 0};
    if(!timelineSemaphore.initialized() || !waitSemaphore.initialized() || !signalSemaphore.initialized()
       || !timelineSemaphore.wait(4) || !timelineSemaphore.signal(5) || !timelineSemaphore.wait(5))
    {
        return false;
    }

    vkw::CommandPool commandPool{device, queue};
    if(!commandPool.initialized())
    {
        return false;
    }

    auto commandBuffers = commandPool.createCommandBuffers(2);
    if(commandBuffers.size() != 2 || !recordEmptyCommands(commandBuffers))
    {
        return false;
    }

    vkw::Fence fence{device};
    if(!fence.initialized()
       || queue.submit(commandBuffers[0], timelineSemaphore, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 5, 6, fence)
              != VK_SUCCESS
       || !fence.waitAndReset() || !timelineSemaphore.wait(6))
    {
        return false;
    }

    std::array<std::reference_wrapper<vkw::TimelineSemaphore>, 1> waitSemaphoreRefs{std::ref(waitSemaphore)};
    std::array<std::reference_wrapper<vkw::TimelineSemaphore>, 1> signalSemaphoreRefs{
        std::ref(signalSemaphore)};
    std::array<VkPipelineStageFlags, 1> waitStages{VK_PIPELINE_STAGE_ALL_COMMANDS_BIT};
    std::array<uint64_t, 1> waitValues{7};
    std::array<uint64_t, 1> signalValues{1};
    std::span<std::reference_wrapper<vkw::TimelineSemaphore>> waitSemaphores{waitSemaphoreRefs};
    std::span<std::reference_wrapper<vkw::TimelineSemaphore>> signalSemaphores{signalSemaphoreRefs};
    std::span<VkPipelineStageFlags> waitStageSpan{waitStages};
    std::span<uint64_t> waitValueSpan{waitValues};
    std::span<uint64_t> signalValueSpan{signalValues};

    if(queue.submit(
           commandBuffers[1], waitSemaphores, waitStageSpan, waitValueSpan, signalSemaphores, signalValueSpan,
           fence)
           != VK_SUCCESS
       || !fence.waitAndReset() || !signalSemaphore.wait(1))
    {
        return false;
    }

    return true;
}

bool launchSynchronizationTests(const vkw::Instance& instance, const VkPhysicalDevice physicalDevice)
{
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physicalDevice, &properties);
    const bool timelineSemaphoreCoreSupported = properties.apiVersion >= VK_API_VERSION_1_2;
    const bool synchronization2CoreSupported = properties.apiVersion >= VK_API_VERSION_1_3;

    VkPhysicalDeviceSynchronization2Features synchronization2Features{};
    synchronization2Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES;

    VkPhysicalDeviceTimelineSemaphoreFeatures timelineSemaphoreFeatures{};
    timelineSemaphoreFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TIMELINE_SEMAPHORE_FEATURES;
    timelineSemaphoreFeatures.pNext = synchronization2CoreSupported ? &synchronization2Features : nullptr;

    VkPhysicalDeviceFeatures2 availableFeatures{};
    availableFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    availableFeatures.pNext = timelineSemaphoreCoreSupported ? &timelineSemaphoreFeatures : nullptr;
    vkGetPhysicalDeviceFeatures2(physicalDevice, &availableFeatures);

    const bool timelineSemaphoresSupported
        = timelineSemaphoreCoreSupported && timelineSemaphoreFeatures.timelineSemaphore == VK_TRUE;
    const bool synchronization2Supported
        = synchronization2CoreSupported && synchronization2Features.synchronization2 == VK_TRUE;

    vkw::Device device{};
    const void* enabledFeatures
        = timelineSemaphoreCoreSupported ? static_cast<const void*>(&timelineSemaphoreFeatures) : nullptr;
    if(!device.init(instance, physicalDevice, {}, {}, enabledFeatures))
    {
        return false;
    }

    auto queues = device.getQueues(vkw::QueueUsageBits::Graphics);
    if(queues.empty())
    {
        queues = device.getQueues(vkw::QueueUsageBits::Compute);
    }
    if(queues.empty())
    {
        queues = device.getQueues(vkw::QueueUsageBits::Transfer);
    }
    if(queues.empty())
    {
        vkw::utils::Log::Info(testName, "No command queue available, skipping");
        return true;
    }
    const auto queue = queues.front();

    uint32_t totalTests = 0;
    uint32_t failedTests = 0;

    vkw::utils::Log::Info(testName, "Checking fences...");
    if(!testFences(device, queue))
    {
        vkw::utils::Log::Warning(testName, "  Fences - FAILED");
        failedTests++;
    }
    totalTests++;

    vkw::utils::Log::Info(testName, "Checking binary semaphores...");
    if(!testBinarySemaphores(device, queue))
    {
        vkw::utils::Log::Warning(testName, "  Binary semaphores - FAILED");
        failedTests++;
    }
    totalTests++;

    vkw::utils::Log::Info(testName, "Checking events...");
    if(!testLegacyEvents(device, queue))
    {
        vkw::utils::Log::Warning(testName, "  Events - FAILED");
        failedTests++;
    }
    totalTests++;

    if(synchronization2Supported)
    {
        vkw::utils::Log::Info(testName, "Checking synchronization2 event commands...");
        if(!testSynchronization2Events(device, queue))
        {
            vkw::utils::Log::Warning(testName, "  Synchronization2 events - FAILED");
            failedTests++;
        }
        totalTests++;
    }
    else
    {
        vkw::utils::Log::Info(testName, "Synchronization2 not supported, skipping event2 tests");
    }

    if(timelineSemaphoresSupported)
    {
        vkw::utils::Log::Info(testName, "Checking timeline semaphores...");
        if(!testTimelineSemaphores(device, queue))
        {
            vkw::utils::Log::Warning(testName, "  Timeline semaphores - FAILED");
            failedTests++;
        }
        totalTests++;
    }
    else
    {
        vkw::utils::Log::Info(testName, "Timeline semaphores not supported, skipping");
    }

    vkw::utils::Log::Info(testName, "%u tests failed over %u", failedTests, totalTests);
    return failedTests == 0;
}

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

#include "TestBuffer.hpp"
#include "TestComputePipeline.hpp"
#include "TestDescriptorBuffers.hpp"
#include "TestDescriptorIndexing.hpp"
#include "TestGraphicsPipeline.hpp"
#include "TestImage.hpp"
#include "TestSynchronization.hpp"

#include <cctype>
#include <charconv>
#include <cstdlib>
#include <stdio.h>
#include <string>
#include <string_view>
#include <vector>
#include <vkw/vkw.hpp>

// -----------------------------------------------------------------------------------------------------------

using TestFunction = bool (*)(const vkw::Instance&, VkPhysicalDevice);

struct TestSuite
{
    const char* id;
    const char* name;
    TestFunction run;
};

static constexpr TestSuite testSuites[] = {
    {"buffer", "Buffer", launchBufferTests},
    {"image", "Image", launchImageTests},
    {"compute-pipeline", "Compute pipeline", launchComputePipelineTests},
    {"descriptor-buffer", "Descriptor buffers", launchDescriptorBuffersTests},
    {"descriptor-indexing", "Descriptor indexing", launchDescriptorIndexingTests},
    {"graphics-pipeline", "Graphics pipeline", launchGraphicsPipelineTests},
    {"synchronization", "Synchronization", launchSynchronizationTests},
};

struct CommandLineOptions
{
    std::vector<uint32_t> gpuIndices;
    std::vector<std::string> testIds;
    bool gpuSpecified{false};
    bool gpuListSpecified{false};
    bool testSpecified{false};
    bool testListSpecified{false};
    bool validation{false};
};

// -----------------------------------------------------------------------------------------------------------

static void printUsage(const char* executable)
{
    printf(
        "Usage: %s [--gpu INDEX | --gpu-list INDEX,INDEX] [--test ID | --test-list ID,ID] [--validation]\n"
        "\n"
        "Options:\n"
        "  --gpu INDEX        Run tests on one Vulkan physical-device index\n"
        "  --gpu-list LIST    Run tests on comma-separated Vulkan physical-device indices\n"
        "  --test ID          Run one test suite\n"
        "  --test-list LIST   Run comma-separated test suites\n"
        "  --validation       Enable VK_LAYER_KHRONOS_validation\n"
        "  --help             Show this help\n"
        "\n"
        "Test IDs: buffer, image, compute-pipeline, descriptor-buffer, descriptor-indexing, "
        "graphics-pipeline, synchronization\n",
        executable);
}

static std::string_view trim(std::string_view value)
{
    while(!value.empty() && std::isspace(static_cast<unsigned char>(value.front())))
    {
        value.remove_prefix(1);
    }
    while(!value.empty() && std::isspace(static_cast<unsigned char>(value.back())))
    {
        value.remove_suffix(1);
    }
    return value;
}

static bool parseGpuIndex(const std::string_view value, uint32_t& index)
{
    const std::string_view trimmedValue = trim(value);
    if(trimmedValue.empty())
    {
        return false;
    }

    const char* const begin = trimmedValue.data();
    const char* const end = begin + trimmedValue.size();
    const auto result = std::from_chars(begin, end, index);
    return result.ec == std::errc{} && result.ptr == end;
}

static bool appendGpuIndices(const std::string_view value, std::vector<uint32_t>& indices)
{
    size_t start = 0;
    while(start <= value.size())
    {
        const size_t separator = value.find(',', start);
        const size_t end = separator == std::string_view::npos ? value.size() : separator;

        uint32_t index = 0;
        if(!parseGpuIndex(value.substr(start, end - start), index))
        {
            return false;
        }
        indices.push_back(index);

        if(separator == std::string_view::npos)
        {
            break;
        }
        start = separator + 1;
    }
    return true;
}

static bool appendTestIds(const std::string_view value, std::vector<std::string>& testIds)
{
    size_t start = 0;
    while(start <= value.size())
    {
        const size_t separator = value.find(',', start);
        const size_t end = separator == std::string_view::npos ? value.size() : separator;
        const std::string_view id = trim(value.substr(start, end - start));
        if(id.empty())
        {
            return false;
        }
        testIds.emplace_back(id);

        if(separator == std::string_view::npos)
        {
            break;
        }
        start = separator + 1;
    }
    return true;
}

static bool parseArguments(int argc, char** argv, CommandLineOptions& options, bool& showHelp)
{
    for(int i = 1; i < argc; ++i)
    {
        const std::string_view argument = argv[i];
        if(argument == "--help" || argument == "-h")
        {
            showHelp = true;
            return true;
        }
        if(argument == "--validation")
        {
            options.validation = true;
            continue;
        }

        if(argument == "--gpu" || argument == "--gpu-list" || argument == "--test"
           || argument == "--test-list")
        {
            if(i + 1 >= argc)
            {
                printf("Missing value for %.*s\n", static_cast<int>(argument.size()), argument.data());
                return false;
            }

            const std::string_view value = argv[++i];
            if(argument == "--gpu")
            {
                uint32_t index = 0;
                if(options.gpuSpecified || !parseGpuIndex(value, index))
                {
                    printf(
                        "Invalid or repeated --gpu value: %.*s\n", static_cast<int>(value.size()),
                        value.data());
                    return false;
                }
                options.gpuIndices.push_back(index);
                options.gpuSpecified = true;
            }
            else if(argument == "--gpu-list")
            {
                if(options.gpuListSpecified || !appendGpuIndices(value, options.gpuIndices))
                {
                    printf(
                        "Invalid or repeated --gpu-list value: %.*s\n", static_cast<int>(value.size()),
                        value.data());
                    return false;
                }
                options.gpuListSpecified = true;
            }
            else if(argument == "--test")
            {
                if(options.testSpecified || trim(value).empty())
                {
                    printf("Invalid or repeated --test value\n");
                    return false;
                }
                options.testIds.emplace_back(trim(value));
                options.testSpecified = true;
            }
            else
            {
                if(options.testListSpecified || !appendTestIds(value, options.testIds))
                {
                    printf("Invalid or repeated --test-list value\n");
                    return false;
                }
                options.testListSpecified = true;
            }
            continue;
        }

        printf("Unknown argument: %.*s\n", static_cast<int>(argument.size()), argument.data());
        return false;
    }

    if((options.gpuSpecified && options.gpuListSpecified)
       || (options.testSpecified && options.testListSpecified))
    {
        printf("Use only one of --gpu and --gpu-list, and only one of --test and --test-list\n");
        return false;
    }
    return true;
}

static bool enumeratePhysicalDevices(
    const VkInstance instance, std::vector<VkPhysicalDevice>& physicalDevices)
{
    uint32_t physicalDeviceCount = 0;
    VkResult result = vkEnumeratePhysicalDevices(instance, &physicalDeviceCount, nullptr);
    if(result != VK_SUCCESS)
    {
        printf("vkEnumeratePhysicalDevices failed with VkResult %d\n", result);
        return false;
    }
    if(physicalDeviceCount == 0)
    {
        printf("No Vulkan physical devices found\n");
        return false;
    }

    physicalDevices.resize(physicalDeviceCount);
    result = vkEnumeratePhysicalDevices(instance, &physicalDeviceCount, physicalDevices.data());
    if(result != VK_SUCCESS)
    {
        printf("vkEnumeratePhysicalDevices failed with VkResult %d\n", result);
        return false;
    }
    physicalDevices.resize(physicalDeviceCount);
    return true;
}

static const TestSuite* findTestSuite(const std::string& id)
{
    for(const TestSuite& testSuite : testSuites)
    {
        if(id == testSuite.id)
        {
            return &testSuite;
        }
    }
    return nullptr;
}

// -----------------------------------------------------------------------------------------------------------

int main(int argc, char** argv)
{
    CommandLineOptions options{};
    bool showHelp = false;
    if(!parseArguments(argc, argv, options, showHelp))
    {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    if(showHelp)
    {
        printUsage(argv[0]);
        return EXIT_SUCCESS;
    }

    std::vector<const TestSuite*> selectedTestSuites;
    if(options.testSpecified || options.testListSpecified)
    {
        for(const std::string& id : options.testIds)
        {
            const TestSuite* testSuite = findTestSuite(id);
            if(testSuite == nullptr)
            {
                printf("Unknown test ID: %s\n", id.c_str());
                printUsage(argv[0]);
                return EXIT_FAILURE;
            }
            selectedTestSuites.push_back(testSuite);
        }
    }
    else
    {
        for(const TestSuite& testSuite : testSuites)
        {
            selectedTestSuites.push_back(&testSuite);
        }
    }

    std::vector<const char*> instanceLayers;
    if(options.validation)
    {
        instanceLayers.emplace_back("VK_LAYER_KHRONOS_validation");
    }

    vkw::Instance instance{};
    if(!instance.init(instanceLayers, {}))
    {
        printf("Failed to initialize Vulkan instance\n");
        return EXIT_FAILURE;
    }

    std::vector<VkPhysicalDevice> physicalDevices;
    if(!enumeratePhysicalDevices(instance.getHandle(), physicalDevices))
    {
        return EXIT_FAILURE;
    }

    std::vector<uint32_t> gpuIndices;
    if(options.gpuSpecified || options.gpuListSpecified)
    {
        gpuIndices = options.gpuIndices;
        for(const uint32_t index : gpuIndices)
        {
            if(index >= physicalDevices.size())
            {
                printf(
                    "Vulkan physical-device index %u is out of range (device count: %zu)\n", index,
                    physicalDevices.size());
                return EXIT_FAILURE;
            }
        }
    }
    else
    {
        for(uint32_t index = 0; index < physicalDevices.size(); ++index)
        {
            VkPhysicalDeviceProperties properties = {};
            vkGetPhysicalDeviceProperties(physicalDevices[index], &properties);
            if(properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU
               || properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU)
            {
                gpuIndices.push_back(index);
            }
        }
        if(gpuIndices.empty())
        {
            printf("No discrete or integrated GPUs found; specify a device with --gpu or --gpu-list\n");
            return EXIT_FAILURE;
        }
    }

    int ret = EXIT_SUCCESS;
    for(const uint32_t index : gpuIndices)
    {
        const VkPhysicalDevice physicalDevice = physicalDevices[index];
        VkPhysicalDeviceProperties properties = {};
        vkGetPhysicalDeviceProperties(physicalDevice, &properties);

        vkw::utils::Log::Info("TESTS", "Device %u: %s", index, properties.deviceName);
        for(const TestSuite* testSuite : selectedTestSuites)
        {
            if(!testSuite->run(instance, physicalDevice))
            {
                vkw::utils::Log::Warning("TESTS", "%s test FAILED", testSuite->name);
                ret = EXIT_FAILURE;
            }
        }
    }

    return ret;
}

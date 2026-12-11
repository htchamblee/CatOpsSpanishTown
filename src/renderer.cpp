// renderer.cpp - Vulkan setup and per-frame drawing.
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "renderer.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <utility>

// SPIR-V generated from shaders/*.vert|frag by glslangValidator --vn (see CMakeLists.txt).
#include "world_frag.h"
#include "world_vert.h"

#define VK_CHECK(x)                                                                                  \
    do {                                                                                             \
        VkResult r_ = (x);                                                                           \
        if (r_ != VK_SUCCESS)                                                                        \
            throw std::runtime_error(std::string("Vulkan error ") + std::to_string(int(r_)) + " at " #x); \
    } while (0)

namespace catops {

namespace {
VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                             VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* data,
                                             void*) {
    if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) std::fprintf(stderr, "[vulkan] %s\n", data->pMessage);
    return VK_FALSE;
}
} // namespace

// ============================================================================
void Renderer::init(GLFWwindow* window, bool enableValidation) {
    window_ = window;
    createInstance(enableValidation);
    VK_CHECK(glfwCreateWindowSurface(instance_, window_, nullptr, &surface_));
    pickPhysicalDevice();
    createDevice();

    VkCommandPoolCreateInfo pci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pci.queueFamilyIndex = gfxFamily_;
    VK_CHECK(vkCreateCommandPool(device_, &pci, nullptr, &cmdPool_));

    createSwapchain();
    createRenderPass();
    // Framebuffers need the render pass; createSwapchain() ran first for the format.
    destroySwapchain();
    createSwapchain();
    createPipelines();

    for (Frame& f : frames_) {
        VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        ai.commandPool = cmdPool_;
        ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        ai.commandBufferCount = 1;
        VK_CHECK(vkAllocateCommandBuffers(device_, &ai, &f.cmd));
        VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK_CHECK(vkCreateSemaphore(device_, &si, nullptr, &f.imageAvailable));
        VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fi.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        VK_CHECK(vkCreateFence(device_, &fi, nullptr, &f.inFlight));
        // Streaming vertex buffer for dynamic geometry: host-visible, persistently mapped.
        createBuffer(kMaxDynamicVerts * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, f.dynBuf, f.dynMem);
        VK_CHECK(vkMapMemory(device_, f.dynMem, 0, VK_WHOLE_SIZE, 0, &f.dynMapped));
        createBuffer(sizeof(LampBlock), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, f.lampBuf, f.lampMem);
        VK_CHECK(vkMapMemory(device_, f.lampMem, 0, VK_WHOLE_SIZE, 0, &f.lampMapped));
        std::memset(f.lampMapped, 0, sizeof(LampBlock));
    }

    // One uniform-buffer descriptor set per frame in flight.
    VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, uint32_t(kFramesInFlight)};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = uint32_t(kFramesInFlight);
    dpi.poolSizeCount = 1;
    dpi.pPoolSizes = &ps;
    VK_CHECK(vkCreateDescriptorPool(device_, &dpi, nullptr, &descPool_));
    for (Frame& f : frames_) {
        VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        dai.descriptorPool = descPool_;
        dai.descriptorSetCount = 1;
        dai.pSetLayouts = &lampSetLayout_;
        VK_CHECK(vkAllocateDescriptorSets(device_, &dai, &f.lampSet));
        VkDescriptorBufferInfo dbi{f.lampBuf, 0, sizeof(LampBlock)};
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w.dstSet = f.lampSet;
        w.dstBinding = 0;
        w.descriptorCount = 1;
        w.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        w.pBufferInfo = &dbi;
        vkUpdateDescriptorSets(device_, 1, &w, 0, nullptr);
    }
}

void Renderer::createInstance(bool validation) {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "CatOps: Spanish Town";
    app.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    app.pEngineName = "CatOps";
    app.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    app.apiVersion = VK_API_VERSION_1_2;

    uint32_t glfwCount = 0;
    const char** glfwExt = glfwGetRequiredInstanceExtensions(&glfwCount);
    if (!glfwExt) throw std::runtime_error("GLFW: Vulkan surface extensions unavailable (is a Vulkan driver installed?)");
    std::vector<const char*> exts(glfwExt, glfwExt + glfwCount);

    std::vector<const char*> layers;
    if (validation) {
        uint32_t n = 0;
        vkEnumerateInstanceLayerProperties(&n, nullptr);
        std::vector<VkLayerProperties> props(n);
        vkEnumerateInstanceLayerProperties(&n, props.data());
        bool found = false;
        for (auto& p : props) found |= std::strcmp(p.layerName, "VK_LAYER_KHRONOS_validation") == 0;
        if (found) {
            layers.push_back("VK_LAYER_KHRONOS_validation");
            exts.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        } else {
            std::fprintf(stderr, "Validation requested but VK_LAYER_KHRONOS_validation is not installed.\n");
            validation = false;
        }
    }

    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &app;
    ci.enabledExtensionCount = uint32_t(exts.size());
    ci.ppEnabledExtensionNames = exts.data();
    ci.enabledLayerCount = uint32_t(layers.size());
    ci.ppEnabledLayerNames = layers.data();
    VK_CHECK(vkCreateInstance(&ci, nullptr, &instance_));

    if (validation) {
        VkDebugUtilsMessengerCreateInfoEXT di{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
        di.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        di.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                         VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        di.pfnUserCallback = debugCallback;
        auto fn = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance_, "vkCreateDebugUtilsMessengerEXT"));
        if (fn) fn(instance_, &di, nullptr, &debugMessenger_);
    }
}

void Renderer::pickPhysicalDevice() {
    uint32_t n = 0;
    vkEnumeratePhysicalDevices(instance_, &n, nullptr);
    if (n == 0) throw std::runtime_error("No Vulkan physical devices found");
    std::vector<VkPhysicalDevice> devs(n);
    vkEnumeratePhysicalDevices(instance_, &n, devs.data());

    int bestScore = -1;
    for (VkPhysicalDevice d : devs) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(d, &props);
        uint32_t qn = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(d, &qn, nullptr);
        std::vector<VkQueueFamilyProperties> qf(qn);
        vkGetPhysicalDeviceQueueFamilyProperties(d, &qn, qf.data());
        int g = -1, p = -1;
        for (uint32_t i = 0; i < qn; ++i) {
            if ((qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && g < 0) g = int(i);
            VkBool32 present = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(d, i, surface_, &present);
            if (present && p < 0) p = int(i);
            if ((qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) { g = p = int(i); break; }
        }
        if (g < 0 || p < 0) continue;
        uint32_t en = 0;
        vkEnumerateDeviceExtensionProperties(d, nullptr, &en, nullptr);
        std::vector<VkExtensionProperties> ext(en);
        vkEnumerateDeviceExtensionProperties(d, nullptr, &en, ext.data());
        bool swap = false;
        for (auto& e : ext) swap |= std::strcmp(e.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0;
        if (!swap) continue;

        int score = 1;
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) score += 1000;
        else if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) score += 500;
        if (props.apiVersion >= VK_API_VERSION_1_2) score += 100;
        if (score > bestScore) {
            bestScore = score;
            phys_ = d;
            gfxFamily_ = uint32_t(g);
            presentFamily_ = uint32_t(p);
            deviceName_ = props.deviceName;
        }
    }
    if (!phys_) throw std::runtime_error("No Vulkan device with graphics + present + swapchain support");
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(phys_, &props);
    std::printf("[renderer] GPU: %s (Vulkan %u.%u)\n", props.deviceName, VK_VERSION_MAJOR(props.apiVersion),
                VK_VERSION_MINOR(props.apiVersion));
    if (props.apiVersion < VK_API_VERSION_1_2)
        std::printf("[renderer] warning: device reports < Vulkan 1.2; continuing (only 1.0 features are used)\n");
}

void Renderer::createDevice() {
    float prio = 1.0f;
    std::vector<VkDeviceQueueCreateInfo> qcis;
    uint32_t fams[2] = {gfxFamily_, presentFamily_};
    for (int i = 0; i < (gfxFamily_ == presentFamily_ ? 1 : 2); ++i) {
        VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        q.queueFamilyIndex = fams[i];
        q.queueCount = 1;
        q.pQueuePriorities = &prio;
        qcis.push_back(q);
    }
    const char* ext[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkPhysicalDeviceFeatures feats{};
    VkDeviceCreateInfo ci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    ci.queueCreateInfoCount = uint32_t(qcis.size());
    ci.pQueueCreateInfos = qcis.data();
    ci.enabledExtensionCount = 1;
    ci.ppEnabledExtensionNames = ext;
    ci.pEnabledFeatures = &feats;
    VK_CHECK(vkCreateDevice(phys_, &ci, nullptr, &device_));
    vkGetDeviceQueue(device_, gfxFamily_, 0, &gfxQueue_);
    vkGetDeviceQueue(device_, presentFamily_, 0, &presentQueue_);
}

VkFormat Renderer::findDepthFormat() {
    for (VkFormat f : {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D16_UNORM}) {
        VkFormatProperties p;
        vkGetPhysicalDeviceFormatProperties(phys_, f, &p);
        if (p.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) return f;
    }
    throw std::runtime_error("No supported depth format");
}

void Renderer::createSwapchain() {
    VkSurfaceCapabilitiesKHR caps;
    VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(phys_, surface_, &caps));
    uint32_t n = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(phys_, surface_, &n, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(n);
    vkGetPhysicalDeviceSurfaceFormatsKHR(phys_, surface_, &n, formats.data());

    // Prefer a UNORM format: colours are authored in display space.
    VkSurfaceFormatKHR chosen = formats[0];
    bool found = false;
    for (VkFormat want : {VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R8G8B8A8_SRGB}) {
        for (auto& f : formats)
            if (f.format == want && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { chosen = f; found = true; break; }
        if (found) break;
    }
    if (swapFormat_ != VK_FORMAT_UNDEFINED && renderPass_ != VK_NULL_HANDLE && chosen.format != swapFormat_)
        std::fprintf(stderr, "[renderer] warning: swapchain format changed on recreate\n");
    swapFormat_ = chosen.format;
    srgb_ = swapFormat_ == VK_FORMAT_B8G8R8A8_SRGB || swapFormat_ == VK_FORMAT_R8G8B8A8_SRGB;

    VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;   // vsync; always available
    if (std::getenv("CATOPS_NO_VSYNC")) {
        uint32_t pm = 0;
        vkGetPhysicalDeviceSurfacePresentModesKHR(phys_, surface_, &pm, nullptr);
        std::vector<VkPresentModeKHR> modes(pm);
        vkGetPhysicalDeviceSurfacePresentModesKHR(phys_, surface_, &pm, modes.data());
        for (auto m : modes)
            if (m == VK_PRESENT_MODE_MAILBOX_KHR || m == VK_PRESENT_MODE_IMMEDIATE_KHR) mode = m;
    }

    if (caps.currentExtent.width != UINT32_MAX) {
        extent_ = caps.currentExtent;
    } else {
        int w, h;
        glfwGetFramebufferSize(window_, &w, &h);
        extent_.width = std::clamp(uint32_t(w), caps.minImageExtent.width, caps.maxImageExtent.width);
        extent_.height = std::clamp(uint32_t(h), caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    uint32_t count = caps.minImageCount + 1;
    if (caps.maxImageCount > 0) count = std::min(count, caps.maxImageCount);

    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface = surface_;
    ci.minImageCount = count;
    ci.imageFormat = chosen.format;
    ci.imageColorSpace = chosen.colorSpace;
    ci.imageExtent = extent_;
    ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    uint32_t fams[2] = {gfxFamily_, presentFamily_};
    if (gfxFamily_ != presentFamily_) {
        ci.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        ci.queueFamilyIndexCount = 2;
        ci.pQueueFamilyIndices = fams;
    } else {
        ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }
    ci.preTransform = caps.currentTransform;
    ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if (!(caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)) {
        for (VkCompositeAlphaFlagBitsKHR a : {VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
                                              VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR})
            if (caps.supportedCompositeAlpha & a) { ci.compositeAlpha = a; break; }
    }
    ci.presentMode = mode;
    ci.clipped = VK_TRUE;
    VK_CHECK(vkCreateSwapchainKHR(device_, &ci, nullptr, &swapchain_));

    vkGetSwapchainImagesKHR(device_, swapchain_, &count, nullptr);
    swapImages_.resize(count);
    vkGetSwapchainImagesKHR(device_, swapchain_, &count, swapImages_.data());
    swapViews_.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image = swapImages_[i];
        vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
        vi.format = swapFormat_;
        vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VK_CHECK(vkCreateImageView(device_, &vi, nullptr, &swapViews_[i]));
    }

    // Depth buffer
    depthFormat_ = findDepthFormat();
    VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ii.imageType = VK_IMAGE_TYPE_2D;
    ii.format = depthFormat_;
    ii.extent = {extent_.width, extent_.height, 1};
    ii.mipLevels = 1;
    ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.tiling = VK_IMAGE_TILING_OPTIMAL;
    ii.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VK_CHECK(vkCreateImage(device_, &ii, nullptr, &depthImage_));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device_, depthImage_, &req);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = findMemoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VK_CHECK(vkAllocateMemory(device_, &ai, nullptr, &depthMem_));
    VK_CHECK(vkBindImageMemory(device_, depthImage_, depthMem_, 0));
    VkImageViewCreateInfo dv{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    dv.image = depthImage_;
    dv.viewType = VK_IMAGE_VIEW_TYPE_2D;
    dv.format = depthFormat_;
    dv.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
    VK_CHECK(vkCreateImageView(device_, &dv, nullptr, &depthView_));

    if (renderPass_ != VK_NULL_HANDLE) {
        framebuffers_.resize(count);
        for (uint32_t i = 0; i < count; ++i) {
            VkImageView att[2] = {swapViews_[i], depthView_};
            VkFramebufferCreateInfo fi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            fi.renderPass = renderPass_;
            fi.attachmentCount = 2;
            fi.pAttachments = att;
            fi.width = extent_.width;
            fi.height = extent_.height;
            fi.layers = 1;
            VK_CHECK(vkCreateFramebuffer(device_, &fi, nullptr, &framebuffers_[i]));
        }
    }
    renderFinished_.resize(count);
    for (auto& s : renderFinished_) {
        VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK_CHECK(vkCreateSemaphore(device_, &si, nullptr, &s));
    }
}

void Renderer::destroySwapchain() {
    for (auto fb : framebuffers_) vkDestroyFramebuffer(device_, fb, nullptr);
    framebuffers_.clear();
    for (auto s : renderFinished_) vkDestroySemaphore(device_, s, nullptr);
    renderFinished_.clear();
    if (depthView_) vkDestroyImageView(device_, depthView_, nullptr);
    if (depthImage_) vkDestroyImage(device_, depthImage_, nullptr);
    if (depthMem_) vkFreeMemory(device_, depthMem_, nullptr);
    depthView_ = VK_NULL_HANDLE;
    depthImage_ = VK_NULL_HANDLE;
    depthMem_ = VK_NULL_HANDLE;
    for (auto v : swapViews_) vkDestroyImageView(device_, v, nullptr);
    swapViews_.clear();
    if (swapchain_) vkDestroySwapchainKHR(device_, swapchain_, nullptr);
    swapchain_ = VK_NULL_HANDLE;
}

void Renderer::recreateSwapchain() {
    int w = 0, h = 0;
    glfwGetFramebufferSize(window_, &w, &h);
    while ((w == 0 || h == 0) && !glfwWindowShouldClose(window_)) {   // minimised: wait
        glfwWaitEvents();
        glfwGetFramebufferSize(window_, &w, &h);
    }
    vkDeviceWaitIdle(device_);
    destroySwapchain();
    createSwapchain();
    framebufferResized_ = false;
}

void Renderer::createRenderPass() {
    VkAttachmentDescription att[2]{};
    att[0].format = swapFormat_;
    att[0].samples = VK_SAMPLE_COUNT_1_BIT;
    att[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att[0].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    att[1].format = depthFormat_;
    att[1].samples = VK_SAMPLE_COUNT_1_BIT;
    att[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depthRef{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &colorRef;
    sub.pDepthStencilAttachment = &depthRef;

    VkSubpassDependency dep{};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dep.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo ci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    ci.attachmentCount = 2;
    ci.pAttachments = att;
    ci.subpassCount = 1;
    ci.pSubpasses = &sub;
    ci.dependencyCount = 1;
    ci.pDependencies = &dep;
    VK_CHECK(vkCreateRenderPass(device_, &ci, nullptr, &renderPass_));
}

VkShaderModule Renderer::createShader(const uint32_t* code, size_t bytes) {
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    ci.codeSize = bytes;
    ci.pCode = code;
    VkShaderModule m;
    VK_CHECK(vkCreateShaderModule(device_, &ci, nullptr, &m));
    return m;
}

void Renderer::createPipelines() {
    VkPushConstantRange pcr{};
    pcr.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pcr.size = sizeof(PushConstants);
    VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.pushConstantRangeCount = 1;
    li.pPushConstantRanges = &pcr;
    // Set 0, binding 0: the street lamps nearest the camera (fragment shader).
    VkDescriptorSetLayoutBinding lb{};
    lb.binding = 0;
    lb.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    lb.descriptorCount = 1;
    lb.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutCreateInfo dli{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dli.bindingCount = 1;
    dli.pBindings = &lb;
    VK_CHECK(vkCreateDescriptorSetLayout(device_, &dli, nullptr, &lampSetLayout_));
    li.setLayoutCount = 1;
    li.pSetLayouts = &lampSetLayout_;
    // TODO(TEXTURES): add a descriptor set layout with a combined image sampler here
    // and load PNGs with stb_image when real art arrives.
    VK_CHECK(vkCreatePipelineLayout(device_, &li, nullptr, &pipelineLayout_));
    pipeOpaque_ = createPipeline(false, true, true);
    pipeTransparent_ = createPipeline(true, true, false);
    pipeUI_ = createPipeline(true, false, false);
}

VkPipeline Renderer::createPipeline(bool blend, bool depthTest, bool depthWrite) {
    VkShaderModule vs = createShader(shader_world_vert, sizeof(shader_world_vert));
    VkShaderModule fs = createShader(shader_world_frag, sizeof(shader_world_frag));
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vs;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fs;
    stages[1].pName = "main";

    // Binding 0: per-vertex. Binding 1: per-instance model matrix (4 columns) + tint.
    VkVertexInputBindingDescription binds[2] = {{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX},
                                                {1, sizeof(InstanceData), VK_VERTEX_INPUT_RATE_INSTANCE}};
    VkVertexInputAttributeDescription attrs[10] = {
        {5, 1, VK_FORMAT_R32G32B32A32_SFLOAT, uint32_t(offsetof(InstanceData, c0))},
        {6, 1, VK_FORMAT_R32G32B32A32_SFLOAT, uint32_t(offsetof(InstanceData, c1))},
        {7, 1, VK_FORMAT_R32G32B32A32_SFLOAT, uint32_t(offsetof(InstanceData, c2))},
        {8, 1, VK_FORMAT_R32G32B32A32_SFLOAT, uint32_t(offsetof(InstanceData, c3))},
        {9, 1, VK_FORMAT_R32G32B32A32_SFLOAT, uint32_t(offsetof(InstanceData, tint))},
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, uint32_t(offsetof(Vertex, pos))},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, uint32_t(offsetof(Vertex, normal))},
        {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, uint32_t(offsetof(Vertex, color))},
        {3, 0, VK_FORMAT_R32G32_SFLOAT, uint32_t(offsetof(Vertex, uv))},
        {4, 0, VK_FORMAT_R32_SFLOAT, uint32_t(offsetof(Vertex, material))},
    };
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 2;
    vi.pVertexBindingDescriptions = binds;
    vi.vertexAttributeDescriptionCount = 10;
    vi.pVertexAttributeDescriptions = attrs;

    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = 1;
    vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;   // procedural geometry is double-sided (see shader normal flip)
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = depthTest ? VK_TRUE : VK_FALSE;
    ds.depthWriteEnable = depthWrite ? VK_TRUE : VK_FALSE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState cb{};
    cb.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    if (blend) {
        cb.blendEnable = VK_TRUE;
        cb.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        cb.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cb.colorBlendOp = VK_BLEND_OP_ADD;
        cb.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cb.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cb.alphaBlendOp = VK_BLEND_OP_ADD;
    }
    VkPipelineColorBlendStateCreateInfo cbs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cbs.attachmentCount = 1;
    cbs.pAttachments = &cb;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dsi{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dsi.dynamicStateCount = 2;
    dsi.pDynamicStates = dyn;

    VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    ci.stageCount = 2;
    ci.pStages = stages;
    ci.pVertexInputState = &vi;
    ci.pInputAssemblyState = &ia;
    ci.pViewportState = &vp;
    ci.pRasterizationState = &rs;
    ci.pMultisampleState = &ms;
    ci.pDepthStencilState = &ds;
    ci.pColorBlendState = &cbs;
    ci.pDynamicState = &dsi;
    ci.layout = pipelineLayout_;
    ci.renderPass = renderPass_;
    ci.subpass = 0;
    VkPipeline pipe;
    VK_CHECK(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &ci, nullptr, &pipe));
    vkDestroyShaderModule(device_, vs, nullptr);
    vkDestroyShaderModule(device_, fs, nullptr);
    return pipe;
}

uint32_t Renderer::findMemoryType(uint32_t bits, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(phys_, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & props) == props) return i;
    throw std::runtime_error("No suitable Vulkan memory type");
}

void Renderer::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props, VkBuffer& buf,
                            VkDeviceMemory& mem) {
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = size;
    bi.usage = usage;
    bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VK_CHECK(vkCreateBuffer(device_, &bi, nullptr, &buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(device_, buf, &req);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = findMemoryType(req.memoryTypeBits, props);
    VK_CHECK(vkAllocateMemory(device_, &ai, nullptr, &mem));
    VK_CHECK(vkBindBufferMemory(device_, buf, mem, 0));
}

Renderer::GpuBuffer Renderer::uploadBuffer(const void* data, VkDeviceSize size, VkBufferUsageFlags usage) {
    GpuBuffer out;
    if (size == 0) return out;
    // Staging copy into device-local memory.
    VkBuffer staging;
    VkDeviceMemory stagingMem;
    createBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                 staging, stagingMem);
    void* p;
    VK_CHECK(vkMapMemory(device_, stagingMem, 0, size, 0, &p));
    std::memcpy(p, data, size_t(size));
    vkUnmapMemory(device_, stagingMem);
    createBuffer(size, VK_BUFFER_USAGE_TRANSFER_DST_BIT | usage, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, out.buf, out.mem);

    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = cmdPool_;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = 1;
    VkCommandBuffer cmd;
    VK_CHECK(vkAllocateCommandBuffers(device_, &ai, &cmd));
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK_CHECK(vkBeginCommandBuffer(cmd, &bi));
    VkBufferCopy region{0, 0, size};
    vkCmdCopyBuffer(cmd, staging, out.buf, 1, &region);
    VK_CHECK(vkEndCommandBuffer(cmd));
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    VK_CHECK(vkQueueSubmit(gfxQueue_, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(gfxQueue_));
    vkFreeCommandBuffers(device_, cmdPool_, 1, &cmd);
    vkDestroyBuffer(device_, staging, nullptr);
    vkFreeMemory(device_, stagingMem, nullptr);
    return out;
}

void Renderer::destroyBuffer(GpuBuffer& b) {
    if (b.buf) vkDestroyBuffer(device_, b.buf, nullptr);
    if (b.mem) vkFreeMemory(device_, b.mem, nullptr);
    b = GpuBuffer{};
}

void Renderer::uploadScene(const StaticScene& sc) {
    staticVB_ = uploadBuffer(sc.vertices.data(), sc.vertices.size() * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    staticIB_ = uploadBuffer(sc.indices.data(), sc.indices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    instanceVB_ = uploadBuffer(sc.instances.data(), sc.instances.size() * sizeof(InstanceData), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    const double mb = double(sc.vertices.size() * sizeof(Vertex) + sc.indices.size() * 4 + sc.instances.size() * sizeof(InstanceData)) /
                      (1024.0 * 1024.0);
    std::printf("[renderer] static world: %zu vertices, %zu indices, %zu instances, %zu chunks (%.1f MB on GPU; "
                "was %zu plain vertices)\n",
                sc.vertices.size(), sc.indices.size(), sc.instances.size() - 1, sc.chunks.size(), mb,
                sc.sourceVertices + sc.sourceInstancedVertices);
}

// ============================================================================
// Street lamps: the shader lights each fragment from at most kMaxLamps point lights,
// so each frame takes the lamps nearest the camera (within kLampRange).
void Renderer::writeLamps(Frame& f, const FrameParams& fp) {
    LampBlock block{};
    if (fp.lamps && fp.lampIntensity > 0.01f) {
        std::pair<float, glm::vec3> best[kMaxLamps];
        int n = 0;
        const float r2 = kLampRange * kLampRange;
        for (const glm::vec3& p : *fp.lamps) {
            glm::vec3 d = p - fp.camPos;
            float d2 = d.x * d.x + d.z * d.z;
            if (d2 > r2) continue;
            if (n < kMaxLamps) best[n++] = {d2, p};
            else {
                int far = 0;
                for (int i = 1; i < n; ++i) if (best[i].first > best[far].first) far = i;
                if (d2 < best[far].first) best[far] = {d2, p};
            }
        }
        for (int i = 0; i < n; ++i) block.lamp[i] = glm::vec4(best[i].second, 1.0f);
        block.count = glm::ivec4(n, 0, 0, 0);
    }
    std::memcpy(f.lampMapped, &block, sizeof(block));
}

void Renderer::drawFrame(const FrameParams& fp) {
    Frame& f = frames_[frameIndex_];
    VK_CHECK(vkWaitForFences(device_, 1, &f.inFlight, VK_TRUE, UINT64_MAX));

    uint32_t img = 0;
    VkResult r = vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX, f.imageAvailable, VK_NULL_HANDLE, &img);
    if (r == VK_ERROR_OUT_OF_DATE_KHR) { recreateSwapchain(); return; }
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) throw std::runtime_error("vkAcquireNextImageKHR failed");
    VK_CHECK(vkResetFences(device_, 1, &f.inFlight));
    writeLamps(f, fp);

    // Stream dynamic geometry: [opaque | transparent | ui]
    auto* dst = static_cast<Vertex*>(f.dynMapped);
    size_t used = 0;
    auto put = [&](const std::vector<Vertex>* v, uint32_t& first, uint32_t& count) {
        first = uint32_t(used);
        count = 0;
        if (!v || v->empty()) return;
        size_t n = std::min(v->size(), kMaxDynamicVerts - used);
        if (n < v->size() && !warnedOverflow_) {
            std::fprintf(stderr, "[renderer] dynamic vertex buffer full; geometry clipped\n");
            warnedOverflow_ = true;
        }
        std::memcpy(dst + used, v->data(), n * sizeof(Vertex));
        used += n;
        count = uint32_t(n);
    };
    uint32_t oFirst, oCount, tFirst, tCount, uFirst, uCount;
    put(fp.opaque, oFirst, oCount);
    put(fp.transparent, tFirst, tCount);
    put(fp.ui, uFirst, uCount);

    VkCommandBuffer cmd = f.cmd;
    VK_CHECK(vkResetCommandBuffer(cmd, 0));
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    VK_CHECK(vkBeginCommandBuffer(cmd, &bi));

    glm::vec3 sky = fp.skyColor;
    if (srgb_) sky = glm::pow(sky, glm::vec3(2.2f));
    VkClearValue clears[2];
    clears[0].color = {{sky.r, sky.g, sky.b, 1.0f}};
    clears[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rp.renderPass = renderPass_;
    rp.framebuffer = framebuffers_[img];
    rp.renderArea = {{0, 0}, extent_};
    rp.clearValueCount = 2;
    rp.pClearValues = clears;
    vkCmdBeginRenderPass(cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport{0.0f, 0.0f, float(extent_.width), float(extent_.height), 0.0f, 1.0f};
    VkRect2D scissor{{0, 0}, extent_};
    vkCmdSetViewport(cmd, 0, 1, &viewport);
    vkCmdSetScissor(cmd, 0, 1, &scissor);

    PushConstants pc{};
    pc.viewProj = fp.viewProj;
    pc.camPos = glm::vec4(fp.camPos, 1.0f);
    pc.sunDir = glm::vec4(glm::normalize(fp.sunDir), 0.0f);
    pc.params = glm::vec4(fp.time, fp.fogDensity, fp.lampIntensity, srgb_ ? 1.0f : 0.0f);
    pc.sky = glm::vec4(fp.skyColor, 0.0f);   // sky.w = isUI flag (0 = normal)
    const VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeOpaque_);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout_, 0, 1, &f.lampSet, 0, nullptr);
    vkCmdPushConstants(cmd, pipelineLayout_, stages, 0, sizeof(pc), &pc);
    // Static world: indexed + instanced draws from the culled list. Plain chunk geometry
    // uses instance 0 (identity); everything else uses its instance range.
    if (staticVB_.buf && fp.staticDraws) {
        VkBuffer vbs[2] = {staticVB_.buf, instanceVB_.buf};
        VkDeviceSize offs[2] = {0, 0};
        vkCmdBindVertexBuffers(cmd, 0, 2, vbs, offs);
        vkCmdBindIndexBuffer(cmd, staticIB_.buf, 0, VK_INDEX_TYPE_UINT32);
        for (const DrawItem& d : *fp.staticDraws) vkCmdDrawIndexed(cmd, d.indexCount, d.instanceCount, d.firstIndex, 0, d.firstInstance);
    }
    // Dynamic geometry is already in world space: identity instance 0.
    {
        VkBuffer vbs[2] = {f.dynBuf, instanceVB_.buf};
        VkDeviceSize offs[2] = {0, 0};
        vkCmdBindVertexBuffers(cmd, 0, 2, vbs, offs);
    }
    if (oCount) vkCmdDraw(cmd, oCount, 1, oFirst, 0);
    if (tCount) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeTransparent_);
        vkCmdPushConstants(cmd, pipelineLayout_, stages, 0, sizeof(pc), &pc);
        vkCmdDraw(cmd, tCount, 1, tFirst, 0);
    }
    if (uCount) {
        // Pixel-space orthographic: (0,0) top-left -> NDC (-1,-1) (Vulkan y is down).
        glm::mat4 ortho(1.0f);
        ortho[0][0] = 2.0f / float(extent_.width);
        ortho[1][1] = 2.0f / float(extent_.height);
        ortho[3][0] = -1.0f;
        ortho[3][1] = -1.0f;
        PushConstants ui = pc;
        ui.viewProj = ortho;
        ui.sky.w = 1.0f;   // sky.w = isUI flag (1 = UI mode)
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeUI_);
        vkCmdPushConstants(cmd, pipelineLayout_, stages, 0, sizeof(ui), &ui);
        vkCmdDraw(cmd, uCount, 1, uFirst, 0);
    }
    vkCmdEndRenderPass(cmd);
    VK_CHECK(vkEndCommandBuffer(cmd));

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = &f.imageAvailable;
    si.pWaitDstStageMask = &waitStage;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &renderFinished_[img];
    VK_CHECK(vkQueueSubmit(gfxQueue_, 1, &si, f.inFlight));

    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &renderFinished_[img];
    pi.swapchainCount = 1;
    pi.pSwapchains = &swapchain_;
    pi.pImageIndices = &img;
    r = vkQueuePresentKHR(presentQueue_, &pi);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR || framebufferResized_) recreateSwapchain();
    else if (r != VK_SUCCESS) throw std::runtime_error("vkQueuePresentKHR failed");

    frameIndex_ = (frameIndex_ + 1) % kFramesInFlight;
}

void Renderer::shutdown() {
    if (!device_) return;
    vkDeviceWaitIdle(device_);
    for (Frame& f : frames_) {
        if (f.dynMapped) vkUnmapMemory(device_, f.dynMem);
        if (f.dynBuf) vkDestroyBuffer(device_, f.dynBuf, nullptr);
        if (f.dynMem) vkFreeMemory(device_, f.dynMem, nullptr);
        if (f.lampMapped) vkUnmapMemory(device_, f.lampMem);
        if (f.lampBuf) vkDestroyBuffer(device_, f.lampBuf, nullptr);
        if (f.lampMem) vkFreeMemory(device_, f.lampMem, nullptr);
        if (f.imageAvailable) vkDestroySemaphore(device_, f.imageAvailable, nullptr);
        if (f.inFlight) vkDestroyFence(device_, f.inFlight, nullptr);
    }
    destroyBuffer(staticVB_);
    destroyBuffer(staticIB_);
    destroyBuffer(instanceVB_);
    destroySwapchain();
    for (VkPipeline p : {pipeOpaque_, pipeTransparent_, pipeUI_})
        if (p) vkDestroyPipeline(device_, p, nullptr);
    if (pipelineLayout_) vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);
    if (descPool_) vkDestroyDescriptorPool(device_, descPool_, nullptr);
    if (lampSetLayout_) vkDestroyDescriptorSetLayout(device_, lampSetLayout_, nullptr);
    if (renderPass_) vkDestroyRenderPass(device_, renderPass_, nullptr);
    if (cmdPool_) vkDestroyCommandPool(device_, cmdPool_, nullptr);
    vkDestroyDevice(device_, nullptr);
    device_ = VK_NULL_HANDLE;
    if (debugMessenger_) {
        auto fn = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance_, "vkDestroyDebugUtilsMessengerEXT"));
        if (fn) fn(instance_, debugMessenger_, nullptr);
    }
    if (surface_) vkDestroySurfaceKHR(instance_, surface_, nullptr);
    if (instance_) vkDestroyInstance(instance_, nullptr);
}

} // namespace catops

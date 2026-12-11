// renderer.h - minimal Vulkan 1.2 forward renderer.
//
// One render pass (colour + depth), three pipelines sharing one vertex format:
//   * opaque       - depth test + write (static world and dynamic opaque meshes)
//   * transparent  - depth test, no write, alpha blend (smoke, glows, shadows)
//   * ui           - no depth, alpha blend, screen-space (debug overlay)
// Per-draw data goes through 128 bytes of push constants; one descriptor set holds a
// small per-frame uniform buffer with the street lamps nearest the camera.
#pragma once

#include "mesh.h"
#include "scene.h"

#include <vulkan/vulkan.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>

struct GLFWwindow;

namespace catops {

struct FrameParams {
    glm::mat4 viewProj{1.0f};
    glm::vec3 camPos{0.0f};
    glm::vec3 sunDir{0, 1, 0};
    glm::vec3 skyColor{0.6f, 0.75f, 0.9f};
    float fogDensity = 0.002f;
    float time = 0.0f;
    float lampIntensity = 0.0f;   // point light intensity, 0 = lamps off
    const std::vector<glm::vec3>* lamps = nullptr;        // every street-lamp head in the world
    const std::vector<DrawItem>* staticDraws = nullptr;   // culled static-world draws (see cullScene)
    const std::vector<Vertex>* opaque = nullptr;
    const std::vector<Vertex>* transparent = nullptr;
    const std::vector<Vertex>* ui = nullptr;
};

class Renderer {
public:
    void init(GLFWwindow* window, bool enableValidation);
    void shutdown();
    // Upload the chunked, indexed, instanced static world (vertex, index and instance buffers).
    void uploadScene(const StaticScene& scene);
    void drawFrame(const FrameParams& fp);
    void notifyResized() { framebufferResized_ = true; }

    uint32_t width() const { return extent_.width; }
    uint32_t height() const { return extent_.height; }
    const std::string& deviceName() const { return deviceName_; }

private:
    static constexpr int kFramesInFlight = 2;
    static constexpr size_t kMaxDynamicVerts = 400000;   // per frame (~20 MB)
    static constexpr int kMaxLamps = 12;                  // must match MAX_LAMPS in shaders/world.frag
    static constexpr float kLampRange = 70.0f;            // lamps further than this from the camera are skipped

    struct PushConstants {
        glm::mat4 viewProj;
        glm::vec4 camPos;
        glm::vec4 sunDir;
        glm::vec4 params;   // time, fog, isUI, srgbDecode
        glm::vec4 sky;
    };
    struct Frame {
        VkCommandBuffer cmd = VK_NULL_HANDLE;
        VkSemaphore imageAvailable = VK_NULL_HANDLE;
        VkFence inFlight = VK_NULL_HANDLE;
        VkBuffer dynBuf = VK_NULL_HANDLE;
        VkDeviceMemory dynMem = VK_NULL_HANDLE;
        void* dynMapped = nullptr;
        VkBuffer lampBuf = VK_NULL_HANDLE;   // LampBlock uniform buffer, persistently mapped
        VkDeviceMemory lampMem = VK_NULL_HANDLE;
        void* lampMapped = nullptr;
        VkDescriptorSet lampSet = VK_NULL_HANDLE;
    };
    struct LampBlock {          // std140: vec4 lamp[kMaxLamps]; ivec4 count
        glm::vec4 lamp[kMaxLamps];
        glm::ivec4 count;
    };
    void writeLamps(Frame& f, const FrameParams& fp);

    void createInstance(bool validation);
    void pickPhysicalDevice();
    void createDevice();
    void createSwapchain();
    void destroySwapchain();
    void recreateSwapchain();
    void createRenderPass();
    void createPipelines();
    VkPipeline createPipeline(bool blend, bool depthTest, bool depthWrite);
    VkShaderModule createShader(const uint32_t* code, size_t bytes);
    uint32_t findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags props);
    void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props, VkBuffer& buf,
                      VkDeviceMemory& mem);
    VkFormat findDepthFormat();

    GLFWwindow* window_ = nullptr;
    VkInstance instance_ = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger_ = VK_NULL_HANDLE;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkPhysicalDevice phys_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    uint32_t gfxFamily_ = 0, presentFamily_ = 0;
    VkQueue gfxQueue_ = VK_NULL_HANDLE, presentQueue_ = VK_NULL_HANDLE;
    std::string deviceName_;

    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    VkFormat swapFormat_ = VK_FORMAT_UNDEFINED;
    VkExtent2D extent_{0, 0};
    std::vector<VkImage> swapImages_;
    std::vector<VkImageView> swapViews_;
    std::vector<VkFramebuffer> framebuffers_;
    std::vector<VkSemaphore> renderFinished_;   // one per swapchain image
    VkImage depthImage_ = VK_NULL_HANDLE;
    VkDeviceMemory depthMem_ = VK_NULL_HANDLE;
    VkImageView depthView_ = VK_NULL_HANDLE;
    VkFormat depthFormat_ = VK_FORMAT_D32_SFLOAT;
    bool srgb_ = false;

    VkRenderPass renderPass_ = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout lampSetLayout_ = VK_NULL_HANDLE;
    VkDescriptorPool descPool_ = VK_NULL_HANDLE;
    VkPipeline pipeOpaque_ = VK_NULL_HANDLE, pipeTransparent_ = VK_NULL_HANDLE, pipeUI_ = VK_NULL_HANDLE;

    VkCommandPool cmdPool_ = VK_NULL_HANDLE;
    Frame frames_[kFramesInFlight];
    int frameIndex_ = 0;

    struct GpuBuffer { VkBuffer buf = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE; };
    GpuBuffer uploadBuffer(const void* data, VkDeviceSize size, VkBufferUsageFlags usage);
    void destroyBuffer(GpuBuffer& b);
    GpuBuffer staticVB_, staticIB_, instanceVB_;   // instanceVB_[0] is the identity instance

    bool framebufferResized_ = false;
    bool warnedOverflow_ = false;
};

} // namespace catops

#include "abyss/Ocean.hpp"
#include "abyss/VulkanPresenter.hpp"
#include "abyss/FlyCamera.hpp"
#include "abyss/World.hpp"
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <vulkan/vulkan.h>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <cstring>
#include <cstdint>
#include <filesystem>

namespace abyss {
class Engine {
    GLFWwindow* window_ = nullptr;
    VkInstance instance_ = VK_NULL_HANDLE;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkPhysicalDevice gpu_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue graphics_ = VK_NULL_HANDLE;
    uint32_t queueFamily_ = UINT32_MAX;
    std::filesystem::path shaderDirectory_;
public:
    explicit Engine(std::filesystem::path shaderDirectory) : shaderDirectory_(std::move(shaderDirectory)) {}
    ~Engine() { shutdown(); }
    void run() {
        init();
        std::cout << "ABYSS Engine 0.1 | Vulkan initialized | GPU: ";
        VkPhysicalDeviceProperties p{};
        vkGetPhysicalDeviceProperties(gpu_, &p);
        std::cout << p.deviceName << '\n';
        Ocean ocean;
        const auto initial = ocean.sample(0.0, 0.0, glfwGetTime());
        std::cout << "Ocean physics active | origin height: " << initial.position.y << " m\n";
        VulkanPresenter presenter(gpu_, device_, surface_, graphics_, queueFamily_, window_, shaderDirectory_);
        World world;
        Transform vessel{};
        vessel.position={45.0,0.0,120.0};
        world.create("Vessel spawn",vessel);
        Transform island{};
        island.position={-800.0,0.0,1250.0};
        world.create("Island anchor",island);
        std::cout << "World initialized | scene entities: " << world.entities().size() << '\\n';
        FlyCamera camera;
        double previous = glfwGetTime();
        std::cout << "Controls: right mouse = look, WASD = move, Space/Q = up/down, Shift = sprint, Ctrl = slow, R = reset, Esc = release mouse\\n";
        while (!glfwWindowShouldClose(window_)) {
            glfwPollEvents();
            const double now = glfwGetTime();
            camera.update(window_, static_cast<float>(now - previous));
            previous = now;
            presenter.draw(now, camera);
        }
    }
private:
    void init() {
        if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
        if (!glfwVulkanSupported()) throw std::runtime_error("Vulkan runtime unavailable");
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        window_ = glfwCreateWindow(1280, 720, "ABYSS Engine | Ocean Fly Camera", nullptr, nullptr);
        if (!window_) throw std::runtime_error("Window creation failed");
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = "ABYSS Engine";
        app.apiVersion = VK_API_VERSION_1_3;
        uint32_t extCount = 0;
        const char** exts = glfwGetRequiredInstanceExtensions(&extCount);
        if (!exts) throw std::runtime_error("Vulkan surface extensions unavailable");
        VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        ci.pApplicationInfo = &app;
        ci.enabledExtensionCount = extCount;
        ci.ppEnabledExtensionNames = exts;
        if (vkCreateInstance(&ci, nullptr, &instance_) != VK_SUCCESS) throw std::runtime_error("vkCreateInstance failed");
        if (glfwCreateWindowSurface(instance_, window_, nullptr, &surface_) != VK_SUCCESS) throw std::runtime_error("Surface creation failed");
        uint32_t count = 0;
        if (vkEnumeratePhysicalDevices(instance_, &count, nullptr) != VK_SUCCESS || count == 0) throw std::runtime_error("No Vulkan GPU");
        std::vector<VkPhysicalDevice> devices(count);
        vkEnumeratePhysicalDevices(instance_, &count, devices.data());
        for (auto candidate : devices) {
            VkPhysicalDeviceProperties props{};
            vkGetPhysicalDeviceProperties(candidate, &props);
            if (VK_API_VERSION_MAJOR(props.apiVersion) < 1 ||
                (VK_API_VERSION_MAJOR(props.apiVersion) == 1 && VK_API_VERSION_MINOR(props.apiVersion) < 3)) continue;
            uint32_t families = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &families, nullptr);
            std::vector<VkQueueFamilyProperties> q(families);
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &families, q.data());
            for (uint32_t i = 0; i < families; ++i) {
                VkBool32 present = VK_FALSE;
                vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface_, &present);
                if ((q[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) {
                    gpu_ = candidate;
                    queueFamily_ = i;
                    break;
                }
            }
            if (gpu_) break;
        }
        if (!gpu_) throw std::runtime_error("No Vulkan 1.3 graphics/present queue");
        float priority = 1.0f;
        VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        qi.queueFamilyIndex = queueFamily_;
        qi.queueCount = 1;
        qi.pQueuePriorities = &priority;
        const char* extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
        VkPhysicalDeviceDynamicRenderingFeatures dynamicRendering{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES};
        dynamicRendering.dynamicRendering = VK_TRUE;
        VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        di.pNext = &dynamicRendering;
        di.queueCreateInfoCount = 1;
        di.pQueueCreateInfos = &qi;
        di.enabledExtensionCount = 1;
        di.ppEnabledExtensionNames = extensions;
        if (vkCreateDevice(gpu_, &di, nullptr, &device_) != VK_SUCCESS) throw std::runtime_error("vkCreateDevice failed");
        vkGetDeviceQueue(device_, queueFamily_, 0, &graphics_);
    }
    void shutdown() noexcept {
        if (device_) { vkDeviceWaitIdle(device_); vkDestroyDevice(device_, nullptr); device_ = VK_NULL_HANDLE; }
        if (surface_) { vkDestroySurfaceKHR(instance_, surface_, nullptr); surface_ = VK_NULL_HANDLE; }
        if (instance_) { vkDestroyInstance(instance_, nullptr); instance_ = VK_NULL_HANDLE; }
        if (window_) { glfwDestroyWindow(window_); window_ = nullptr; }
        glfwTerminate();
    }
};
}
int main(int argc, char** argv) {
    try {
        const auto executable = std::filesystem::absolute(argc > 0 ? argv[0] : "abyss");
        if(argc > 1 && std::string(argv[1]) == "--check-assets") {
            for(const auto* name : {"ocean.vert.spv", "ocean.frag.spv"}) {
                const auto file = executable.parent_path() / name;
                if(!std::filesystem::is_regular_file(file) || std::filesystem::file_size(file) < 20) {
                    std::cerr << "Missing or invalid shader: " << file << '\\n';
                    return 2;
                }
            }
            std::cout << "ABYSS shader assets OK\\n";
            return 0;
        }
        abyss::Engine engine(executable.parent_path());
        engine.run();
    }
    catch (const std::exception& e) { std::cerr << "ABYSS error: " << e.what() << '\n'; return 1; }
}

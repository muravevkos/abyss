#pragma once
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>
namespace abyss {
// Minimal Vulkan 1.3 swapchain renderer: acquire, transition, clear, present.
// This proves real GPU submission and presentation, but DOES NOT draw the ocean mesh.
class VulkanPresenter {
 VkPhysicalDevice physical_{};
 VkDevice device_{};
 VkSurfaceKHR surface_{};
 VkQueue queue_{};
 uint32_t family_{};
 GLFWwindow* window_{};
 VkSwapchainKHR swapchain_{};
 VkFormat format_{};
 VkExtent2D extent_{};
 std::vector<VkImage> images_;
 std::vector<VkImageLayout> layouts_;
 VkCommandPool pool_{};
 VkCommandBuffer cmd_{};
 VkSemaphore acquired_{},rendered_{};
 VkFence fence_{};
 static void check(VkResult r,const char* name){if(r!=VK_SUCCESS)throw std::runtime_error(name);}
 void createSwapchain(){
  VkSurfaceCapabilitiesKHR caps{};
  check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical_,surface_,&caps),"surface capabilities");
  uint32_t count=0;
  check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical_,surface_,&count,nullptr),"surface formats count");
  if(!count)throw std::runtime_error("surface has no formats");
  std::vector<VkSurfaceFormatKHR> formats(count);
  check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical_,surface_,&count,formats.data()),"surface formats");
  auto chosen=formats.front();
  for(auto f:formats)if(f.format==VK_FORMAT_B8G8R8A8_SRGB&&f.colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR){chosen=f;break;}
  format_=chosen.format;
  int w=0,h=0;glfwGetFramebufferSize(window_,&w,&h);
  extent_=caps.currentExtent.width!=UINT32_MAX?caps.currentExtent:VkExtent2D{
   std::clamp(uint32_t(std::max(1,w)),caps.minImageExtent.width,caps.maxImageExtent.width),
   std::clamp(uint32_t(std::max(1,h)),caps.minImageExtent.height,caps.maxImageExtent.height)};
  if(!(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT))throw std::runtime_error("surface does not support transfer-dst swapchain images");
  uint32_t imageCount=std::max(caps.minImageCount,2u);
  if(caps.maxImageCount)imageCount=std::min(imageCount,caps.maxImageCount);
  VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
  ci.surface=surface_;ci.minImageCount=imageCount;ci.imageFormat=format_;
  ci.imageColorSpace=chosen.colorSpace;ci.imageExtent=extent_;ci.imageArrayLayers=1;
  ci.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  ci.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;
  ci.preTransform=caps.currentTransform;
  ci.compositeAlpha=(caps.supportedCompositeAlpha&VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)?
   VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR:VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
  if(!(caps.supportedCompositeAlpha&ci.compositeAlpha))throw std::runtime_error("unsupported composite alpha");
  ci.presentMode=VK_PRESENT_MODE_FIFO_KHR;ci.clipped=VK_TRUE;ci.oldSwapchain=swapchain_;
  VkSwapchainKHR next{};
  check(vkCreateSwapchainKHR(device_,&ci,nullptr,&next),"create swapchain");
  if(swapchain_)vkDestroySwapchainKHR(device_,swapchain_,nullptr);
  swapchain_=next;
  count=0;check(vkGetSwapchainImagesKHR(device_,swapchain_,&count,nullptr),"image count");
  images_.resize(count);check(vkGetSwapchainImagesKHR(device_,swapchain_,&count,images_.data()),"swapchain images");
  layouts_.assign(count,VK_IMAGE_LAYOUT_UNDEFINED);
 }
 void recreate(){
  int w=0,h=0;glfwGetFramebufferSize(window_,&w,&h);
  if(w==0||h==0)return;
  check(vkDeviceWaitIdle(device_),"wait device idle");
  createSwapchain();
 }
public:
 VulkanPresenter(VkPhysicalDevice physical,VkDevice device,VkSurfaceKHR surface,VkQueue queue,uint32_t family,GLFWwindow* window):
  physical_(physical),device_(device),surface_(surface),queue_(queue),family_(family),window_(window){
  try{
   createSwapchain();
   VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
   pc.queueFamilyIndex=family_;pc.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
   check(vkCreateCommandPool(device_,&pc,nullptr,&pool_),"command pool");
   VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
   ai.commandPool=pool_;ai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ai.commandBufferCount=1;
   check(vkAllocateCommandBuffers(device_,&ai,&cmd_),"command buffer");
   VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
   check(vkCreateSemaphore(device_,&si,nullptr,&acquired_),"acquire semaphore");
   check(vkCreateSemaphore(device_,&si,nullptr,&rendered_),"render semaphore");
   VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};fi.flags=VK_FENCE_CREATE_SIGNALED_BIT;
   check(vkCreateFence(device_,&fi,nullptr,&fence_),"frame fence");
  }catch(...){cleanup();throw;}
 }
 VulkanPresenter(const VulkanPresenter&)=delete;
 VulkanPresenter& operator=(const VulkanPresenter&)=delete;
 ~VulkanPresenter(){if(device_)vkDeviceWaitIdle(device_);cleanup();}
 void draw(double seconds){
  int w=0,h=0;glfwGetFramebufferSize(window_,&w,&h);
  if(w==0||h==0)return;
  check(vkWaitForFences(device_,1,&fence_,VK_TRUE,UINT64_MAX),"wait frame fence");
  uint32_t index=0;
  auto result=vkAcquireNextImageKHR(device_,swapchain_,UINT64_MAX,acquired_,VK_NULL_HANDLE,&index);
  if(result==VK_ERROR_OUT_OF_DATE_KHR){recreate();return;}
  if(result!=VK_SUCCESS&&result!=VK_SUBOPTIMAL_KHR)check(result,"acquire image");
  check(vkResetFences(device_,1,&fence_),"reset frame fence");
  check(vkResetCommandBuffer(cmd_,0),"reset command buffer");
  VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  check(vkBeginCommandBuffer(cmd_,&begin),"begin command buffer");
  VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  barrier.oldLayout=layouts_[index];barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  barrier.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
  barrier.image=images_[index];barrier.subresourceRange.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;
  barrier.subresourceRange.levelCount=1;barrier.subresourceRange.layerCount=1;
  barrier.srcAccessMask=0;barrier.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
  vkCmdPipelineBarrier(cmd_,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
  VkClearColorValue color{};
  color.float32[0]=float(.012+.008*std::sin(seconds*.3));
  color.float32[1]=float(.08+.025*std::sin(seconds*.5));
  color.float32[2]=float(.16+.04*std::sin(seconds*.4));
  color.float32[3]=1;
  VkImageSubresourceRange range{};range.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;range.levelCount=1;range.layerCount=1;
  vkCmdClearColorImage(cmd_,images_[index],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&color,1,&range);
  barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
  barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=0;
  vkCmdPipelineBarrier(cmd_,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,nullptr,0,nullptr,1,&barrier);
  check(vkEndCommandBuffer(cmd_),"end command buffer");
  VkPipelineStageFlags stage=VK_PIPELINE_STAGE_TRANSFER_BIT;
  VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  submit.waitSemaphoreCount=1;submit.pWaitSemaphores=&acquired_;submit.pWaitDstStageMask=&stage;
  submit.commandBufferCount=1;submit.pCommandBuffers=&cmd_;
  submit.signalSemaphoreCount=1;submit.pSignalSemaphores=&rendered_;
  check(vkQueueSubmit(queue_,1,&submit,fence_),"queue submit");
  layouts_[index]=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
  VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
  present.waitSemaphoreCount=1;present.pWaitSemaphores=&rendered_;
  present.swapchainCount=1;present.pSwapchains=&swapchain_;present.pImageIndices=&index;
  result=vkQueuePresentKHR(queue_,&present);
  if(result==VK_ERROR_OUT_OF_DATE_KHR||result==VK_SUBOPTIMAL_KHR){recreate();return;}
  check(result,"queue present");
  // Single-frame synchronization: ensure presentation has consumed rendered_ before reuse.
  check(vkQueueWaitIdle(queue_),"wait present queue");
 }
private:
 void cleanup(){
  if(fence_)vkDestroyFence(device_,fence_,nullptr);
  if(rendered_)vkDestroySemaphore(device_,rendered_,nullptr);
  if(acquired_)vkDestroySemaphore(device_,acquired_,nullptr);
  if(pool_)vkDestroyCommandPool(device_,pool_,nullptr);
  if(swapchain_)vkDestroySwapchainKHR(device_,swapchain_,nullptr);
 }
};
}

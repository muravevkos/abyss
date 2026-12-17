#pragma once
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include "abyss/FftOcean.hpp"
#include "abyss/OceanMesh.hpp"
#include "abyss/FlyCamera.hpp"
#include "abyss/SceneMesh.hpp"
#include <cstring>
#include <fstream>
#include <filesystem>
#include <string>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>
namespace abyss {
// Vulkan 1.3 dynamic-rendering ocean presenter with CPU FFT mesh uploads.
class VulkanPresenter {
 VkPhysicalDevice physical_{};
 VkDevice device_{};
 VkSurfaceKHR surface_{};
 VkQueue queue_{};
 uint32_t family_{};
 GLFWwindow* window_{};
 std::filesystem::path shaderDirectory_;
 VkSwapchainKHR swapchain_{};
 VkFormat format_{};
 VkExtent2D extent_{};
 std::vector<VkImage> images_;
 std::vector<VkImageLayout> layouts_;
 std::vector<VkImageView> views_;
 VkCommandPool pool_{};
 VkCommandBuffer cmd_{};
 VkSemaphore acquired_{},rendered_{};
 VkFence fence_{};
 VkPipelineLayout pipelineLayout_{};
 VkPipeline pipeline_{};
 VkPipeline scenePipeline_{};
 VkBuffer sceneVertexBuffer_{},sceneIndexBuffer_{};
 VkDeviceMemory sceneVertexMemory_{},sceneIndexMemory_{};
 uint32_t sceneIndexCount_{};
 VkImage depthImage_{};
 VkDeviceMemory depthMemory_{};
 VkImageView depthView_{};
 VkFormat depthFormat_=VK_FORMAT_D32_SFLOAT;
 VkBuffer vertexBuffer_{},indexBuffer_{},uniformBuffer_{};
 VkDeviceMemory vertexMemory_{},indexMemory_{},uniformMemory_{};
 VkDescriptorSetLayout descriptorLayout_{};
 VkDescriptorPool descriptorPool_{};
 VkDescriptorSet descriptorSet_{};
 uint32_t indexCount_{};
 FftOcean ocean_=*FftOcean::create({});
 struct Camera {float vp[16];float eye[4];float sun[4];};
 static void check(VkResult r,const char* name){if(r!=VK_SUCCESS)throw std::runtime_error(name);}
 uint32_t memoryType(uint32_t bits,VkMemoryPropertyFlags flags){
  VkPhysicalDeviceMemoryProperties props{};vkGetPhysicalDeviceMemoryProperties(physical_,&props);
  for(uint32_t i=0;i<props.memoryTypeCount;++i)if((bits&(1u<<i))&&(props.memoryTypes[i].propertyFlags&flags)==flags)return i;
  throw std::runtime_error("No suitable host-visible Vulkan memory");
 }
 void makeBuffer(VkDeviceSize bytes,VkBufferUsageFlags usage,VkBuffer& buffer,VkDeviceMemory& memory){
  VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};info.size=bytes;info.usage=usage;info.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
  check(vkCreateBuffer(device_,&info,nullptr,&buffer),"create buffer");
  VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device_,buffer,&req);
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};ai.allocationSize=req.size;
  ai.memoryTypeIndex=memoryType(req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
  check(vkAllocateMemory(device_,&ai,nullptr,&memory),"allocate buffer");
  check(vkBindBufferMemory(device_,buffer,memory,0),"bind buffer");
 }
 void upload(VkDeviceMemory memory,const void* bytes,std::size_t count){
  void* mapped=nullptr;check(vkMapMemory(device_,memory,0,count,0,&mapped),"map buffer");
  std::memcpy(mapped,bytes,count);vkUnmapMemory(device_,memory);
 }
 static std::vector<uint32_t> readSpirv(const std::string& path){
  std::ifstream file(path,std::ios::binary|std::ios::ate);
  if(!file)throw std::runtime_error("Missing SPIR-V shader: "+path);
  auto length=file.tellg();if(length<=0||length%4!=0)throw std::runtime_error("Invalid SPIR-V size");
  std::vector<uint32_t> words(std::size_t(length)/4);file.seekg(0);
  file.read(reinterpret_cast<char*>(words.data()),length);
  if(!file||words.front()!=0x07230203)throw std::runtime_error("Invalid SPIR-V shader");
  return words;
 }
 void destroyDepth(){
  if(depthView_)vkDestroyImageView(device_,depthView_,nullptr);
  if(depthImage_)vkDestroyImage(device_,depthImage_,nullptr);
  if(depthMemory_)vkFreeMemory(device_,depthMemory_,nullptr);
  depthView_=VK_NULL_HANDLE;depthImage_=VK_NULL_HANDLE;depthMemory_=VK_NULL_HANDLE;
 }
 void createDepth(){
  destroyDepth();
  VkFormatProperties properties{};
  vkGetPhysicalDeviceFormatProperties(physical_,depthFormat_,&properties);
  if(!(properties.optimalTilingFeatures&VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))
   throw std::runtime_error("D32 depth attachment unsupported");
  VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  ci.imageType=VK_IMAGE_TYPE_2D;ci.format=depthFormat_;
  ci.extent={extent_.width,extent_.height,1};ci.mipLevels=1;ci.arrayLayers=1;
  ci.samples=VK_SAMPLE_COUNT_1_BIT;ci.tiling=VK_IMAGE_TILING_OPTIMAL;
  ci.usage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
  ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;ci.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
  check(vkCreateImage(device_,&ci,nullptr,&depthImage_),"create depth image");
  VkMemoryRequirements req{};vkGetImageMemoryRequirements(device_,depthImage_,&req);
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
  ai.allocationSize=req.size;ai.memoryTypeIndex=memoryType(req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  check(vkAllocateMemory(device_,&ai,nullptr,&depthMemory_),"allocate depth memory");
  check(vkBindImageMemory(device_,depthImage_,depthMemory_,0),"bind depth memory");
  VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
  view.image=depthImage_;view.viewType=VK_IMAGE_VIEW_TYPE_2D;view.format=depthFormat_;
  view.subresourceRange.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT;
  view.subresourceRange.levelCount=1;view.subresourceRange.layerCount=1;
  check(vkCreateImageView(device_,&view,nullptr,&depthView_),"create depth view");
 }
 void createPipeline(){
  VkDescriptorSetLayoutBinding binding{};binding.binding=0;binding.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
  binding.descriptorCount=1;binding.stageFlags=VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT;
  VkDescriptorSetLayoutCreateInfo dl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};dl.bindingCount=1;dl.pBindings=&binding;
  check(vkCreateDescriptorSetLayout(device_,&dl,nullptr,&descriptorLayout_),"descriptor layout");
  VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};pl.setLayoutCount=1;pl.pSetLayouts=&descriptorLayout_;
  check(vkCreatePipelineLayout(device_,&pl,nullptr,&pipelineLayout_),"pipeline layout");
  auto makeGraphicsPipeline=[&](const char* vertexName,const char* fragmentName,VkPipeline& destination){
  auto vert=readSpirv((shaderDirectory_/vertexName).string()),frag=readSpirv((shaderDirectory_/fragmentName).string());
  VkShaderModuleCreateInfo sm{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
  VkShaderModule vs{},fs{};
  sm.codeSize=vert.size()*4;sm.pCode=vert.data();check(vkCreateShaderModule(device_,&sm,nullptr,&vs),"vertex module");
  sm.codeSize=frag.size()*4;sm.pCode=frag.data();check(vkCreateShaderModule(device_,&sm,nullptr,&fs),"fragment module");
  VkPipelineShaderStageCreateInfo stages[2]{};
  stages[0].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;stages[0].stage=VK_SHADER_STAGE_VERTEX_BIT;stages[0].module=vs;stages[0].pName="main";
  stages[1].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;stages[1].module=fs;stages[1].pName="main";
  VkVertexInputBindingDescription vb{0,sizeof(OceanVertex),VK_VERTEX_INPUT_RATE_VERTEX};
  VkVertexInputAttributeDescription attrs[3]={{0,0,VK_FORMAT_R32G32B32_SFLOAT,0},{1,0,VK_FORMAT_R32G32B32_SFLOAT,12},{2,0,VK_FORMAT_R32G32_SFLOAT,24}};
  VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};vi.vertexBindingDescriptionCount=1;vi.pVertexBindingDescriptions=&vb;vi.vertexAttributeDescriptionCount=3;vi.pVertexAttributeDescriptions=attrs;
  VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};vp.viewportCount=1;vp.scissorCount=1;
  VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};rs.polygonMode=VK_POLYGON_MODE_FILL;rs.cullMode=VK_CULL_MODE_NONE;rs.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;rs.lineWidth=1;
  VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
  VkPipelineColorBlendAttachmentState blend{};blend.colorWriteMask=0xf;
  VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};cb.attachmentCount=1;cb.pAttachments=&blend;
  VkPipelineDepthStencilStateCreateInfo depthState{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
  depthState.depthTestEnable=VK_TRUE;depthState.depthWriteEnable=VK_TRUE;depthState.depthCompareOp=VK_COMPARE_OP_LESS;
  VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};ds.dynamicStateCount=2;ds.pDynamicStates=states;
  VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};rendering.colorAttachmentCount=1;rendering.pColorAttachmentFormats=&format_;rendering.depthAttachmentFormat=depthFormat_;
  VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};gp.pNext=&rendering;gp.stageCount=2;gp.pStages=stages;gp.pVertexInputState=&vi;gp.pInputAssemblyState=&ia;gp.pViewportState=&vp;gp.pRasterizationState=&rs;gp.pMultisampleState=&ms;gp.pColorBlendState=&cb;gp.pDepthStencilState=&depthState;gp.pDynamicState=&ds;gp.layout=pipelineLayout_;
  auto status=vkCreateGraphicsPipelines(device_,VK_NULL_HANDLE,1,&gp,nullptr,&destination);
  vkDestroyShaderModule(device_,fs,nullptr);vkDestroyShaderModule(device_,vs,nullptr);
  check(status,"graphics pipeline");
  };
  makeGraphicsPipeline("ocean.vert.spv","ocean.frag.spv",pipeline_);
  makeGraphicsPipeline("scene.vert.spv","scene.frag.spv",scenePipeline_);
  VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1};
  VkDescriptorPoolCreateInfo pc{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};pc.maxSets=1;pc.poolSizeCount=1;pc.pPoolSizes=&ps;
  check(vkCreateDescriptorPool(device_,&pc,nullptr,&descriptorPool_),"descriptor pool");
  VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};da.descriptorPool=descriptorPool_;da.descriptorSetCount=1;da.pSetLayouts=&descriptorLayout_;
  check(vkAllocateDescriptorSets(device_,&da,&descriptorSet_),"descriptor set");
  makeBuffer(sizeof(Camera),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,uniformBuffer_,uniformMemory_);
  VkDescriptorBufferInfo bi{uniformBuffer_,0,sizeof(Camera)};
  VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};write.dstSet=descriptorSet_;write.descriptorCount=1;write.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;write.pBufferInfo=&bi;
  vkUpdateDescriptorSets(device_,1,&write,0,nullptr);
  const auto mesh=buildOceanMesh(ocean_.evaluate(0));if(!mesh)throw std::runtime_error("Invalid ocean mesh");
  indexCount_=uint32_t(mesh->indices.size());
  makeBuffer(mesh->vertices.size()*sizeof(OceanVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,vertexBuffer_,vertexMemory_);
  makeBuffer(mesh->indices.size()*sizeof(uint32_t),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,indexBuffer_,indexMemory_);
  upload(indexMemory_,mesh->indices.data(),mesh->indices.size()*sizeof(uint32_t));
  // First tangible world objects: a tall landmark and a low vessel proxy.
  // Mesh positions are fixed in world coordinates, independent of the camera.
  SceneMesh scene;
  auto cube=makeBox(1.f,1.f,1.f);
  Transform tower{};
  tower.position={-20.0,12.0,110.0};
  tower.scale={12.0,24.0,12.0};
  appendTransformed(scene,cube,tower);
  Transform vessel{};
  vessel.position={45.0,1.5,120.0};
  vessel.scale={20.0,3.0,45.0};
  appendTransformed(scene,cube,vessel);
  Transform mast{};
  mast.position={45.0,15.0,120.0};
  mast.scale={1.5,27.0,1.5};
  appendTransformed(scene,cube,mast);
  sceneIndexCount_=uint32_t(scene.indices.size());
  makeBuffer(scene.vertices.size()*sizeof(SceneVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,sceneVertexBuffer_,sceneVertexMemory_);
  makeBuffer(scene.indices.size()*sizeof(uint32_t),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,sceneIndexBuffer_,sceneIndexMemory_);
  upload(sceneVertexMemory_,scene.vertices.data(),scene.vertices.size()*sizeof(SceneVertex));
  upload(sceneIndexMemory_,scene.indices.data(),scene.indices.size()*sizeof(uint32_t));
 }
 void updateOcean(double t,const FlyCamera& fly){
  auto mesh=buildOceanMesh(ocean_.evaluate(t));if(!mesh)throw std::runtime_error("Invalid frame mesh");
  upload(vertexMemory_,mesh->vertices.data(),mesh->vertices.size()*sizeof(OceanVertex));
  // FPS camera: right/up/forward basis, Vulkan depth 0..1, column-major P*V.
  Camera camera{};
  const auto& eye=fly.position();
  const float cy=std::cos(fly.yaw()),sy=std::sin(fly.yaw());
  const float cp=std::cos(fly.pitch()),sp=std::sin(fly.pitch());
  const std::array<float,3> right{cy,0.f,-sy};
  const std::array<float,3> up{-sy*sp,cp,-cy*sp};
  const std::array<float,3> forward{sy*cp,sp,cy*cp};
  const float aspect=float(extent_.width)/float(extent_.height);
  const float f=1.0f/std::tan(60.f*3.14159265f/360.f);
  const float nearPlane=.1f,farPlane=5000.f,q=farPlane/(farPlane-nearPlane);
  for(int axis=0;axis<3;++axis) {
   camera.vp[axis*4+0]=f/aspect*right[axis];
   camera.vp[axis*4+1]=-f*up[axis];
   camera.vp[axis*4+2]=q*forward[axis];
   camera.vp[axis*4+3]=forward[axis];
  }
  auto dotEye=[&](const std::array<float,3>& v) {
   return v[0]*eye[0]+v[1]*eye[1]+v[2]*eye[2];
  };
  camera.vp[12]=-f/aspect*dotEye(right);
  camera.vp[13]=f*dotEye(up);
  camera.vp[14]=-q*dotEye(forward)-q*nearPlane;
  camera.vp[15]=-dotEye(forward);
  camera.eye[0]=eye[0];camera.eye[1]=eye[1];camera.eye[2]=eye[2];camera.eye[3]=1;
  camera.sun[0]=.25f;camera.sun[1]=.9f;camera.sun[2]=.34f;
  upload(uniformMemory_,&camera,sizeof(camera));
 }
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
  if((caps.supportedUsageFlags&(VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))!=(VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))throw std::runtime_error("surface does not support transfer-dst and color-attachment swapchain images");
  uint32_t imageCount=std::max(caps.minImageCount,2u);
  if(caps.maxImageCount)imageCount=std::min(imageCount,caps.maxImageCount);
  VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
  ci.surface=surface_;ci.minImageCount=imageCount;ci.imageFormat=format_;
  ci.imageColorSpace=chosen.colorSpace;ci.imageExtent=extent_;ci.imageArrayLayers=1;
  ci.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  ci.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;
  ci.preTransform=caps.currentTransform;
  ci.compositeAlpha=(caps.supportedCompositeAlpha&VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)?
   VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR:VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
  if(!(caps.supportedCompositeAlpha&ci.compositeAlpha))throw std::runtime_error("unsupported composite alpha");
  ci.presentMode=VK_PRESENT_MODE_FIFO_KHR;ci.clipped=VK_TRUE;ci.oldSwapchain=swapchain_;
  VkSwapchainKHR next{};
  check(vkCreateSwapchainKHR(device_,&ci,nullptr,&next),"create swapchain");
  for(auto view:views_)vkDestroyImageView(device_,view,nullptr);
  views_.clear();
  if(swapchain_)vkDestroySwapchainKHR(device_,swapchain_,nullptr);
  swapchain_=next;
  count=0;check(vkGetSwapchainImagesKHR(device_,swapchain_,&count,nullptr),"image count");
  images_.resize(count);check(vkGetSwapchainImagesKHR(device_,swapchain_,&count,images_.data()),"swapchain images");
  layouts_.assign(count,VK_IMAGE_LAYOUT_UNDEFINED);
  for(auto image:images_){
   VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};view.image=image;view.viewType=VK_IMAGE_VIEW_TYPE_2D;view.format=format_;
   view.subresourceRange.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;view.subresourceRange.levelCount=1;view.subresourceRange.layerCount=1;
   VkImageView handle{};check(vkCreateImageView(device_,&view,nullptr,&handle),"swapchain image view");views_.push_back(handle);
  }
 }
 void recreate(){
  int w=0,h=0;glfwGetFramebufferSize(window_,&w,&h);
  if(w==0||h==0)return;
  check(vkDeviceWaitIdle(device_),"wait device idle");
  const auto previousFormat=format_;
  createSwapchain();
  createDepth();
  if(previousFormat!=format_)throw std::runtime_error("swapchain format changed: graphics pipeline recreation required");
 }
public:
 VulkanPresenter(VkPhysicalDevice physical,VkDevice device,VkSurfaceKHR surface,VkQueue queue,uint32_t family,GLFWwindow* window,std::filesystem::path shaderDirectory):
  physical_(physical),device_(device),surface_(surface),queue_(queue),family_(family),window_(window),shaderDirectory_(std::move(shaderDirectory)){
  try{
   createSwapchain();
   createDepth();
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
   createPipeline();
  }catch(...){cleanup();throw;}
 }
 VulkanPresenter(const VulkanPresenter&)=delete;
 VulkanPresenter& operator=(const VulkanPresenter&)=delete;
 ~VulkanPresenter(){if(device_)vkDeviceWaitIdle(device_);cleanup();}
 void draw(double seconds,const FlyCamera& camera){
  int w=0,h=0;glfwGetFramebufferSize(window_,&w,&h);
  if(w==0||h==0)return;
  check(vkWaitForFences(device_,1,&fence_,VK_TRUE,UINT64_MAX),"wait frame fence");
  uint32_t index=0;
  auto result=vkAcquireNextImageKHR(device_,swapchain_,UINT64_MAX,acquired_,VK_NULL_HANDLE,&index);
  if(result==VK_ERROR_OUT_OF_DATE_KHR){recreate();return;}
  if(result!=VK_SUCCESS&&result!=VK_SUBOPTIMAL_KHR)check(result,"acquire image");
  updateOcean(seconds,camera);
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
  color.float32[0]=.34f;
  color.float32[1]=.49f;
  color.float32[2]=.58f;
  color.float32[3]=1;
  VkImageSubresourceRange range{};range.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;range.levelCount=1;range.layerCount=1;
  vkCmdClearColorImage(cmd_,images_[index],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&color,1,&range);
  barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
  vkCmdPipelineBarrier(cmd_,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,0,0,nullptr,0,nullptr,1,&barrier);
  VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};attachment.imageLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  // Image views are managed alongside swapchain images.
  attachment.imageView=views_[index];attachment.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD;attachment.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
  VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};rendering.renderArea.extent=extent_;rendering.layerCount=1;rendering.colorAttachmentCount=1;rendering.pColorAttachments=&attachment;
  VkImageMemoryBarrier depthBarrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  depthBarrier.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;
  depthBarrier.newLayout=VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
  depthBarrier.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
  depthBarrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
  depthBarrier.image=depthImage_;
  depthBarrier.subresourceRange.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT;
  depthBarrier.subresourceRange.levelCount=1;depthBarrier.subresourceRange.layerCount=1;
  depthBarrier.dstAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
  vkCmdPipelineBarrier(cmd_,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
   VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,0,0,nullptr,0,nullptr,1,&depthBarrier);
  VkRenderingAttachmentInfo depthAttachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
  depthAttachment.imageView=depthView_;
  depthAttachment.imageLayout=VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
  depthAttachment.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
  depthAttachment.storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
  depthAttachment.clearValue.depthStencil={1.f,0};
  rendering.pDepthAttachment=&depthAttachment;
  vkCmdBeginRendering(cmd_,&rendering);
  VkViewport viewport{0,0,float(extent_.width),float(extent_.height),0,1};vkCmdSetViewport(cmd_,0,1,&viewport);
  VkRect2D scissor{{0,0},extent_};vkCmdSetScissor(cmd_,0,1,&scissor);
  vkCmdBindPipeline(cmd_,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_);
  VkDeviceSize offset=0;vkCmdBindVertexBuffers(cmd_,0,1,&vertexBuffer_,&offset);
  vkCmdBindIndexBuffer(cmd_,indexBuffer_,0,VK_INDEX_TYPE_UINT32);
  vkCmdBindDescriptorSets(cmd_,VK_PIPELINE_BIND_POINT_GRAPHICS,pipelineLayout_,0,1,&descriptorSet_,0,nullptr);
  vkCmdDrawIndexed(cmd_,indexCount_,225,0,0,0);
  vkCmdBindPipeline(cmd_,VK_PIPELINE_BIND_POINT_GRAPHICS,scenePipeline_);
  vkCmdBindVertexBuffers(cmd_,0,1,&sceneVertexBuffer_,&offset);
  vkCmdBindIndexBuffer(cmd_,sceneIndexBuffer_,0,VK_INDEX_TYPE_UINT32);
  vkCmdDrawIndexed(cmd_,sceneIndexCount_,1,0,0,0);
  vkCmdEndRendering(cmd_);
  barrier.oldLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
  barrier.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;barrier.dstAccessMask=0;
  vkCmdPipelineBarrier(cmd_,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,nullptr,0,nullptr,1,&barrier);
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
  destroyDepth();
  if(pipeline_)vkDestroyPipeline(device_,pipeline_,nullptr);
  if(scenePipeline_)vkDestroyPipeline(device_,scenePipeline_,nullptr);
  if(sceneVertexBuffer_)vkDestroyBuffer(device_,sceneVertexBuffer_,nullptr);
  if(sceneIndexBuffer_)vkDestroyBuffer(device_,sceneIndexBuffer_,nullptr);
  if(sceneVertexMemory_)vkFreeMemory(device_,sceneVertexMemory_,nullptr);
  if(sceneIndexMemory_)vkFreeMemory(device_,sceneIndexMemory_,nullptr);
  if(pipelineLayout_)vkDestroyPipelineLayout(device_,pipelineLayout_,nullptr);
  if(descriptorPool_)vkDestroyDescriptorPool(device_,descriptorPool_,nullptr);
  if(descriptorLayout_)vkDestroyDescriptorSetLayout(device_,descriptorLayout_,nullptr);
  if(vertexBuffer_)vkDestroyBuffer(device_,vertexBuffer_,nullptr);
  if(indexBuffer_)vkDestroyBuffer(device_,indexBuffer_,nullptr);
  if(uniformBuffer_)vkDestroyBuffer(device_,uniformBuffer_,nullptr);
  if(vertexMemory_)vkFreeMemory(device_,vertexMemory_,nullptr);
  if(indexMemory_)vkFreeMemory(device_,indexMemory_,nullptr);
  if(uniformMemory_)vkFreeMemory(device_,uniformMemory_,nullptr);
  for(auto view:views_)vkDestroyImageView(device_,view,nullptr);
  if(fence_)vkDestroyFence(device_,fence_,nullptr);
  if(rendered_)vkDestroySemaphore(device_,rendered_,nullptr);
  if(acquired_)vkDestroySemaphore(device_,acquired_,nullptr);
  if(pool_)vkDestroyCommandPool(device_,pool_,nullptr);
  if(swapchain_)vkDestroySwapchainKHR(device_,swapchain_,nullptr);
 }
};
}

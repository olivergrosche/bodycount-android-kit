// Runs compute shaders of the SDK alone on the GPU, without a window, and compares the output with the expected one.
// It shows whether a driver needs patches/sdk/05. In pattern 3 only NaN bit patterns may differ.
#include <vulkan/vulkan.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <vector>
#include "resolve_full_64bpp_cs.h"
#include "texture_load_64bpb_cs.h"
#define CK(x) do { VkResult vr_ = (x); if (vr_) { printf("Error %d in %s\n", vr_, #x); exit(1); } } while (0)
using std::vector;
VkDevice d; VkQueue q; VkCommandPool cp; VkPhysicalDevice pd; VkDescriptorSetLayout sl;
struct Buf { VkBuffer b; VkDeviceMemory m; u32* p; };
Buf mk(size_t n) {
  Buf r; VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bi.size = n; bi.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
  CK(vkCreateBuffer(d, &bi, 0, &r.b)); VkMemoryRequirements q; vkGetBufferMemoryRequirements(d, r.b, &q);
  VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(pd, &mp); u32 t = 0;
  for (; t < mp.memoryTypeCount; ++t) if ((q.memoryTypeBits >> t & 1) && (mp.memoryTypes[t].propertyFlags & 6) == 6) break;
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; ai.allocationSize = q.size; ai.memoryTypeIndex = t;
  CK(vkAllocateMemory(d, &ai, 0, &r.m)); CK(vkBindBufferMemory(d, r.b, r.m, 0)); CK(vkMapMemory(d, r.m, 0, VK_WHOLE_SIZE, 0, (void**)&r.p));
  memset(r.p, 0, n); return r;
}
void run(const void* code, size_t size, Buf set0, Buf set1, const vector<u32>& pc, u32 gx, u32 gy) {
  vector<u32> c(size / 4); memcpy(c.data(), code, size);
  VkShaderModuleCreateInfo si{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; si.codeSize = size; si.pCode = c.data(); VkShaderModule sm; CK(vkCreateShaderModule(d, &si, 0, &sm));
  VkDescriptorSetLayout s2[2] = {sl, sl}; VkPushConstantRange pr{VK_SHADER_STAGE_COMPUTE_BIT, 0, u32(pc.size() * 4)};
  VkPipelineLayoutCreateInfo pi{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; pi.setLayoutCount = 2; pi.pSetLayouts = s2; pi.pushConstantRangeCount = 1; pi.pPushConstantRanges = &pr;
  VkPipelineLayout pl; CK(vkCreatePipelineLayout(d, &pi, 0, &pl));
  VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO}; ci.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, 0, 0, VK_SHADER_STAGE_COMPUTE_BIT, sm, "main", 0}; ci.layout = pl;
  VkPipeline p; CK(vkCreateComputePipelines(d, 0, 1, &ci, 0, &p));
  VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2}; VkDescriptorPoolCreateInfo di{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO}; di.maxSets = 2; di.poolSizeCount = 1; di.pPoolSizes = &ps;
  VkDescriptorPool dp; CK(vkCreateDescriptorPool(d, &di, 0, &dp)); VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, dp, 2, s2}; VkDescriptorSet ds[2]; CK(vkAllocateDescriptorSets(d, &da, ds));
  Buf bs[2] = {set0, set1};
  for (int i = 0; i < 2; ++i) { VkDescriptorBufferInfo b{bs[i].b, 0, VK_WHOLE_SIZE}; VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, ds[i], 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 0, &b, 0}; vkUpdateDescriptorSets(d, 1, &w, 0, 0); }
  VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, cp, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1}; VkCommandBuffer cb; CK(vkAllocateCommandBuffers(d, &ca, &cb));
  VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; vkBeginCommandBuffer(cb, &b);
  vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, p); vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 2, ds, 0, 0);
  vkCmdPushConstants(cb, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, pr.size, pc.data()); vkCmdDispatch(cb, gx, gy, 1);
  VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER, 0, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT};
  vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, 0, 0, 0); vkEndCommandBuffer(cb);
  VkSubmitInfo su{VK_STRUCTURE_TYPE_SUBMIT_INFO}; su.commandBufferCount = 1; su.pCommandBuffers = &cb; CK(vkQueueSubmit(q, 1, &su, 0)); CK(vkQueueWaitIdle(q));
}
u32 tiled(u32 x, u32 y, u32 p32, u32 l) {
  u32 M = ((x >> 5) + (y >> 5) * p32) << (l + 7), m = ((x & 7) + ((y & 14) << 2)) << l, o = M + ((m & ~15u) << 1) + (m & 15) + ((y & 1) << 4);
  return ((o & ~511u) << 3) + ((y & 16) << 7) + ((o & 448) << 2) + (((((y & 8) >> 2) + (x >> 3)) & 3) << 6) + (o & 63);
}
float unhalf(uint16_t v) { __fp16 h; memcpy(&h, &v, 2); return h; }
uint16_t half(float f) { __fp16 h = f; uint16_t r; memcpy(&r, &h, 2); return r; }
uint16_t sw(uint16_t v) { return v >> 8 | v << 8; }
void report(const char* name, u32 W, u32 H, const std::function<uint16_t(u32, u32, u32)>& want, const std::function<uint16_t(u32, u32, u32)>& got) {
  u32 bad = 0, col[8] = {}, comp[4] = {}, shown = 0;
  for (u32 y = 0; y < H; ++y) for (u32 x = 0; x < W; ++x) { bool f = false; for (u32 c = 0; c < 4; ++c) if (abs(int(want(x, y, c)) - int(got(x, y, c))) > 1) { ++comp[c]; f = true; }
    if (f) { ++bad; ++col[x & 7]; if (shown++ < 4) { printf("   x=%u y=%u expected", x, y); for (u32 c = 0; c < 4; ++c) printf(" %04X", want(x, y, c)); printf(" got"); for (u32 c = 0; c < 4; ++c) printf(" %04X", got(x, y, c)); printf("\n"); } } }
  printf("%-42s wrong %u of %u  column mod 8:", name, bad, W * H); for (u32 v : col) printf(" %u", v); printf("  per channel: %u %u %u %u\n", comp[0], comp[1], comp[2], comp[3]);
}
vector<u32> file(const char* n) { vector<u32> v; if (FILE* f = fopen(n, "rb")) { u32 x; while (fread(&x, 4, 1, f) == 1) v.push_back(x); fclose(f); } return v; }
int main(int argc, char** argv) {
  vector<u32> rs(kResolveFull64BPPCS, kResolveFull64BPPCS + sizeof(kResolveFull64BPPCS) / 4); if (argc > 1) { rs = file(argv[1]); printf("== %s\n", argv[1]); }
  VkApplicationInfo an{VK_STRUCTURE_TYPE_APPLICATION_INFO}; an.apiVersion = VK_API_VERSION_1_3; VkInstanceCreateInfo ii{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ii.pApplicationInfo = &an; VkInstance in; CK(vkCreateInstance(&ii, 0, &in));
  u32 n = 1; vkEnumeratePhysicalDevices(in, &n, &pd); VkPhysicalDeviceProperties pp; vkGetPhysicalDeviceProperties(pd, &pp); printf("%s driver %08X\n", pp.deviceName, pp.driverVersion);
  float pri = 1; VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, 0, 0, 0, 1, &pri}; VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO}; dc.queueCreateInfoCount = 1; dc.pQueueCreateInfos = &qi;
  CK(vkCreateDevice(pd, &dc, 0, &d)); vkGetDeviceQueue(d, 0, 0, &q); VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; CK(vkCreateCommandPool(d, &pc, 0, &cp));
  VkDescriptorSetLayoutBinding lb{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, 0}; VkDescriptorSetLayoutCreateInfo li{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, 1, &lb}; CK(vkCreateDescriptorSetLayout(d, &li, 0, &sl));
  const u32 W = 256, H = 184, tiles = 8;
  for (int pattern = 0; pattern < 4; ++pattern) {
    auto value = [&](u32 x, u32 y, u32 c) -> float { if (pattern == 0) return c == 0 ? x / 255.f : c == 1 ? y / 183.f : c == 2 ? .25f : 1.f;
      if (pattern == 1) return c == 3 ? 1.f : ((x * 7 + y * 13 + c * 5) % 32) / 8.f; if (pattern == 3) return unhalf(uint16_t(((y * 256 + x) * 4 + c) & 0xFFFF)); return c == 3 ? NAN : (x + c) % 3 == 0 ? -.5f : (x + c) % 3 == 1 ? INFINITY : .01f; };
    for (int to_float = 0; to_float < 2; ++to_float) {
      Buf e = mk(10485760), o = mk(4 << 20); auto* e16 = (uint16_t*)e.p; auto* o16 = (uint16_t*)o.p;
      for (u32 y = 0; y < H; ++y) for (u32 x = 0; x < W; ++x) for (u32 c = 0; c < 4; ++c) e16[(((y / 16) * tiles + x / 40) * 1280 + ((y % 16) * 40 + x % 40) * 2) * 2 + c] = half(value(x, y, c));
      u32 dest = to_float ? 0xF001 : 0x0D01;
      run(rs.data(), rs.size() * 4, e, o, {tiles | 7u << 24 | 1u << 28, (W / 8) << 5, dest, (W / 32) | 6u << 10, 0}, W / 32, H / 8);
      char name[80]; snprintf(name, 80, "resolve pattern %d to %s", pattern, to_float ? "float" : "integer");
      report(name, W, H, [&](u32 x, u32 y, u32 c) -> uint16_t { float v = unhalf(half(value(x, y, c))); if (to_float) return half(v); return std::isnan(v) ? 0 : uint16_t(fminf(fmaxf(v, 0), 1) * 65535.f + .5f); },
             [&](u32 x, u32 y, u32 c) { return sw(o16[tiled(x, y, W / 32, 3) / 2 + c]); });
    }
  }
  Buf g = mk(4 << 20), h = mk(4 << 20); auto* g16 = (uint16_t*)g.p; auto* h16 = (uint16_t*)h.p; auto v = [](u32 x, u32 y, u32 c) { return uint16_t(x * 251 + y * 4093 + c * 17001); };
  for (u32 y = 0; y < 180; ++y) for (u32 x = 0; x < W; ++x) for (u32 c = 0; c < 4; ++c) g16[tiled(x, y, 8, 3) / 2 + c] = sw(v(x, y, c));
  run(kTextureLoad64BPBCS, sizeof(kTextureLoad64BPBCS), h, g, {1u | 1u << 2 | 1u << 4 | 1u << 7, 0, 256, 192, 256, 180, 1, 0, 256 * 8, 180, 0}, 32, 6);
  report("texture load 4x16", W, 180, v, [&](u32 x, u32 y, u32 c) { return h16[(y * 256 + x) * 4 + c]; });
}

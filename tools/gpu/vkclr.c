// Full image clears with vkCmdClearColorImage (transfer queue path), without any geometry.
// usage: vkclr [w=1280] [h=720] [imgs=1] [batch=1] [ms=600] [tiling=linear|optimal]
// imgs: how many images are used in turn. Prints the time per clear.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <vulkan/vulkan.h>

#define CHECK(x) do { VkResult r_ = (x); if (r_) { fprintf(stderr, "%s: %d\n", #x, r_); exit(1); } } while (0)
static const char *arg(int c, char **v, const char *k, const char *d)
{
	size_t n = strlen(k);
	for (int i = 1; i < c; i++) if (!strncmp(v[i], k, n) && v[i][n] == '=') return v[i] + n + 1;
	return d;
}
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

int main(int c, char **v)
{
	uint32_t W = atoi(arg(c, v, "w", "1280")), H = atoi(arg(c, v, "h", "720"));
	int ni = atoi(arg(c, v, "imgs", "1")), batch = atoi(arg(c, v, "batch", "1"));
	double ms = atof(arg(c, v, "ms", "600"));
	VkInstance inst; VkPhysicalDevice pd; VkDevice dev; VkQueue q; uint32_t one = 1;
	VkApplicationInfo ai = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_0 };
	CHECK(vkCreateInstance(&(VkInstanceCreateInfo){ .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &ai }, NULL, &inst));
	vkEnumeratePhysicalDevices(inst, &one, &pd);
	float pr = 1;
	VkDeviceQueueCreateInfo qi = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &pr };
	CHECK(vkCreateDevice(pd, &(VkDeviceCreateInfo){ .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi }, NULL, &dev));
	vkGetDeviceQueue(dev, 0, 0, &q);
	VkImage img[16]; VkDeviceMemory mem[16];
	for (int i = 0; i < ni; i++) {
		CHECK(vkCreateImage(dev, &(VkImageCreateInfo){ .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
			.format = VK_FORMAT_R8G8B8A8_UNORM, .extent = { W, H, 1 }, .mipLevels = 1, .arrayLayers = 1, .samples = 1,
			.tiling = strcmp(arg(c, v, "tiling", "linear"), "linear") ? VK_IMAGE_TILING_OPTIMAL : VK_IMAGE_TILING_LINEAR,
			.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT }, NULL, &img[i]));
		VkMemoryRequirements mr; vkGetImageMemoryRequirements(dev, img[i], &mr);
		CHECK(vkAllocateMemory(dev, &(VkMemoryAllocateInfo){ .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size,
			.memoryTypeIndex = __builtin_ctz(mr.memoryTypeBits) }, NULL, &mem[i]));
		CHECK(vkBindImageMemory(dev, img[i], mem[i], 0));
	}
	VkCommandPool cp; VkCommandBuffer cb[3]; VkFence f[3];
	CHECK(vkCreateCommandPool(dev, &(VkCommandPoolCreateInfo){ .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO }, NULL, &cp));
	CHECK(vkAllocateCommandBuffers(dev, &(VkCommandBufferAllocateInfo){ .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cp, .commandBufferCount = 3 }, cb));
	VkImageSubresourceRange rg = { 1, 0, 1, 0, 1 };
	int nc = 0;
	for (int k = 0; k < 3; k++) {
		CHECK(vkCreateFence(dev, &(VkFenceCreateInfo){ .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = 1 }, NULL, &f[k]));
		CHECK(vkBeginCommandBuffer(cb[k], &(VkCommandBufferBeginInfo){ .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = 4 }));
		for (int b = 0; b < batch; b++) {
			VkImage im = img[nc++ % ni];
			VkImageMemoryBarrier mb = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
				.newLayout = VK_IMAGE_LAYOUT_GENERAL, .image = im, .subresourceRange = rg };
			vkCmdPipelineBarrier(cb[k], VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &mb);
			vkCmdClearColorImage(cb[k], im, VK_IMAGE_LAYOUT_GENERAL, &(VkClearColorValue){ .float32 = { b / 16.f, .5, 1, 1 } }, 1, &rg);
		}
		CHECK(vkEndCommandBuffer(cb[k]));
	}
	/* batch=1: wait for each clear, otherwise keep up to 3 submissions queued */
	int depth = batch == 1 ? 1 : 3, n = 0;
	double t = now(), t0 = t;
	for (; now() - t0 < ms; n++) {
		int k = n % depth;
		CHECK(vkWaitForFences(dev, 1, &f[k], 1, ~0ull)); vkResetFences(dev, 1, &f[k]);
		CHECK(vkQueueSubmit(q, 1, &(VkSubmitInfo){ .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb[k] }, f[k]));
	}
	vkDeviceWaitIdle(dev);
	printf("vkclr %ux%u imgs=%d batch=%d: %.3f ms per clear\n", W, H, ni, batch, (now() - t) / (n * batch));
	return 0;
}

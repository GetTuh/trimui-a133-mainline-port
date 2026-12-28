// Fragment -> vertex dependencies between submissions: submission A slowly renders a colour to an
// image, submission B reads it in the vertex shader. Every frame uses another colour, so B gets a
// wrong one if its vertex work starts too early. Usage: vkdep [frames]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>
#include "dep_vert.h"
#include "dep_frag.h"
#include "depslow_vert.h"
#include "depslow_frag.h"

#define CHECK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { \
	fprintf(stderr, "%s:%d %s = %d\n", __FILE__, __LINE__, #x, r_); exit(1); } } while (0)
#define BIG 1024
#define SMALL 16
#define FMT VK_FORMAT_R8G8B8A8_UNORM

enum { BARRIER_IN_B, BARRIER_IN_A, PASS_DEP_B, PASS_DEP_A, SEMAPHORE, NONE, MODES };
static const char *names[MODES] = { "barrier in B", "barrier in A", "render pass dependency in B",
	"render pass dependency in A", "semaphore", "no dependency (may differ)" };

static VkPhysicalDevice pd;
static VkDevice dev;

static VkDeviceMemory alloc(VkMemoryRequirements mr, VkMemoryPropertyFlags want)
{
	VkPhysicalDeviceMemoryProperties mp;
	vkGetPhysicalDeviceMemoryProperties(pd, &mp);
	for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
		if ((mr.memoryTypeBits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want) {
			VkMemoryAllocateInfo ai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
				.allocationSize = mr.size, .memoryTypeIndex = i };
			VkDeviceMemory m;
			CHECK(vkAllocateMemory(dev, &ai, NULL, &m));
			return m;
		}
	fprintf(stderr, "no memory type\n");
	exit(1);
}

static VkImage mkimage(uint32_t s, VkImageUsageFlags usage, VkImageView *view)
{
	VkImageCreateInfo ci = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
		.format = FMT, .extent = { s, s, 1 }, .mipLevels = 1, .arrayLayers = 1,
		.samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = usage };
	VkImage img;
	CHECK(vkCreateImage(dev, &ci, NULL, &img));
	VkMemoryRequirements mr;
	vkGetImageMemoryRequirements(dev, img, &mr);
	CHECK(vkBindImageMemory(dev, img, alloc(mr, 0), 0));
	VkImageViewCreateInfo vi = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = img,
		.viewType = VK_IMAGE_VIEW_TYPE_2D, .format = FMT,
		.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
	CHECK(vkCreateImageView(dev, &vi, NULL, view));
	return img;
}

static VkRenderPass mkpass(VkImageLayout final, int dep)
{
	VkAttachmentDescription at = { .format = FMT, .samples = VK_SAMPLE_COUNT_1_BIT,
		.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
		.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
		.finalLayout = final };
	VkAttachmentReference ref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
	VkSubpassDescription sp = { .colorAttachmentCount = 1, .pColorAttachments = &ref };
	VkSubpassDependency d = { .srcSubpass = dep == 1 ? VK_SUBPASS_EXTERNAL : 0,
		.dstSubpass = dep == 1 ? 0 : VK_SUBPASS_EXTERNAL,
		.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
		.dstStageMask = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT,
		.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT };
	VkRenderPassCreateInfo ci = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = 1,
		.pAttachments = &at, .subpassCount = 1, .pSubpasses = &sp, .dependencyCount = dep ? 1 : 0, .pDependencies = &d };
	VkRenderPass rp;
	CHECK(vkCreateRenderPass(dev, &ci, NULL, &rp));
	return rp;
}

static VkPipeline mkpipe(const uint32_t *vs, size_t vsz, const uint32_t *fs, size_t fsz, uint32_t s,
			 VkPipelineLayout pl, VkRenderPass rp)
{
	VkShaderModule m[2];
	VkShaderModuleCreateInfo mi = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = vsz, .pCode = vs };
	CHECK(vkCreateShaderModule(dev, &mi, NULL, &m[0]));
	mi.codeSize = fsz; mi.pCode = fs;
	CHECK(vkCreateShaderModule(dev, &mi, NULL, &m[1]));
	VkPipelineShaderStageCreateInfo st[2] = {
		{ .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = m[0], .pName = "main" },
		{ .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = m[1], .pName = "main" } };
	VkPipelineVertexInputStateCreateInfo vi = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
	VkPipelineInputAssemblyStateCreateInfo ia = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
		.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
	VkViewport vp = { 0, 0, s, s, 0, 1 };
	VkRect2D sc = { { 0, 0 }, { s, s } };
	VkPipelineViewportStateCreateInfo vps = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
		.viewportCount = 1, .pViewports = &vp, .scissorCount = 1, .pScissors = &sc };
	VkPipelineRasterizationStateCreateInfo rs = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .lineWidth = 1.0f };
	VkPipelineMultisampleStateCreateInfo ms = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
		.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT };
	VkPipelineColorBlendAttachmentState cba = { .colorWriteMask = 0xf };
	VkPipelineColorBlendStateCreateInfo cb = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
		.attachmentCount = 1, .pAttachments = &cba };
	VkGraphicsPipelineCreateInfo gi = { .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2,
		.pStages = st, .pVertexInputState = &vi, .pInputAssemblyState = &ia, .pViewportState = &vps,
		.pRasterizationState = &rs, .pMultisampleState = &ms, .pColorBlendState = &cb, .layout = pl, .renderPass = rp };
	VkPipeline p;
	CHECK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gi, NULL, &p));
	return p;
}

int main(int argc, char **argv)
{
	int frames = argc > 1 ? atoi(argv[1]) : 40, failed = 0;
	VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_1 };
	VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
	VkInstance inst;
	CHECK(vkCreateInstance(&ici, NULL, &inst));
	uint32_t n = 1;
	vkEnumeratePhysicalDevices(inst, &n, &pd);
	float prio = 1;
	VkDeviceQueueCreateInfo qi = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &prio };
	VkDeviceCreateInfo di = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi };
	CHECK(vkCreateDevice(pd, &di, NULL, &dev));
	VkQueue q;
	vkGetDeviceQueue(dev, 0, 0, &q);

	VkImageView big_v, small_v;
	VkImage big = mkimage(BIG, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, &big_v);
	VkImage small = mkimage(SMALL, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, &small_v);

	VkSamplerCreateInfo sci = { .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
	VkSampler smp;
	CHECK(vkCreateSampler(dev, &sci, NULL, &smp));
	VkDescriptorSetLayoutBinding lb = { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_VERTEX_BIT, NULL };
	VkDescriptorSetLayoutCreateInfo lci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &lb };
	VkDescriptorSetLayout dsl;
	CHECK(vkCreateDescriptorSetLayout(dev, &lci, NULL, &dsl));
	VkPushConstantRange pcr = { VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16 };
	VkPipelineLayoutCreateInfo pli = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1,
		.pSetLayouts = &dsl, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr };
	VkPipelineLayout pl;
	CHECK(vkCreatePipelineLayout(dev, &pli, NULL, &pl));
	VkDescriptorPoolSize ps = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1 };
	VkDescriptorPoolCreateInfo dpi = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &ps };
	VkDescriptorPool dp;
	CHECK(vkCreateDescriptorPool(dev, &dpi, NULL, &dp));
	VkDescriptorSetAllocateInfo dai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = dp, .descriptorSetCount = 1, .pSetLayouts = &dsl };
	VkDescriptorSet ds;
	CHECK(vkAllocateDescriptorSets(dev, &dai, &ds));
	VkDescriptorImageInfo dii = { smp, big_v, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
	VkWriteDescriptorSet w = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds, .descriptorCount = 1,
		.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &dii };
	vkUpdateDescriptorSets(dev, 1, &w, 0, NULL);

	VkBufferCreateInfo bi = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = SMALL * SMALL * 4, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT };
	VkBuffer buf;
	CHECK(vkCreateBuffer(dev, &bi, NULL, &buf));
	VkMemoryRequirements mr;
	vkGetBufferMemoryRequirements(dev, buf, &mr);
	VkDeviceMemory bm = alloc(mr, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	CHECK(vkBindBufferMemory(dev, buf, bm, 0));
	uint32_t *map;
	CHECK(vkMapMemory(dev, bm, 0, VK_WHOLE_SIZE, 0, (void **)&map));

	VkCommandPoolCreateInfo cpi = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT };
	VkCommandPool cp;
	CHECK(vkCreateCommandPool(dev, &cpi, NULL, &cp));
	VkCommandBufferAllocateInfo cai = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cp, .commandBufferCount = 2 };
	VkCommandBuffer c[2];
	CHECK(vkAllocateCommandBuffers(dev, &cai, c));
	VkFenceCreateInfo fi = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
	VkFence fence;
	CHECK(vkCreateFence(dev, &fi, NULL, &fence));
	VkSemaphoreCreateInfo si = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
	VkSemaphore sem;
	CHECK(vkCreateSemaphore(dev, &si, NULL, &sem));

	for (int mode = 0; mode < MODES; mode++) {
		VkRenderPass ra = mkpass(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, mode == PASS_DEP_A ? 2 : 0);
		VkRenderPass rb = mkpass(VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, mode == PASS_DEP_B ? 1 : 0);
		VkPipeline pa = mkpipe(depslow_vert, sizeof(depslow_vert), depslow_frag, sizeof(depslow_frag), BIG, pl, ra);
		VkPipeline pb = mkpipe(dep_vert, sizeof(dep_vert), dep_frag, sizeof(dep_frag), SMALL, pl, rb);
		VkFramebufferCreateInfo fbi = { .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = ra,
			.attachmentCount = 1, .pAttachments = &big_v, .width = BIG, .height = BIG, .layers = 1 };
		VkFramebuffer fa, fb;
		CHECK(vkCreateFramebuffer(dev, &fbi, NULL, &fa));
		fbi.renderPass = rb; fbi.pAttachments = &small_v; fbi.width = fbi.height = SMALL;
		CHECK(vkCreateFramebuffer(dev, &fbi, NULL, &fb));
		int bad = 0;

		for (int f = 0; f < frames; f++) {
			uint32_t v[4] = { (f * 37 + mode * 11) & 255, (f * 91) & 255, (f * 53 + 7) & 255, 255 };
			float col[4] = { v[0] / 255.f, v[1] / 255.f, v[2] / 255.f, 1 };
			VkCommandBufferBeginInfo bgi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
			VkMemoryBarrier mb = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
				.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT };
			VkRenderPassBeginInfo ri = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = ra,
				.framebuffer = fa, .renderArea = { { 0, 0 }, { BIG, BIG } } };
			CHECK(vkBeginCommandBuffer(c[0], &bgi));
			vkCmdBeginRenderPass(c[0], &ri, VK_SUBPASS_CONTENTS_INLINE);
			vkCmdBindPipeline(c[0], VK_PIPELINE_BIND_POINT_GRAPHICS, pa);
			vkCmdPushConstants(c[0], pl, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16, col);
			vkCmdDraw(c[0], 3, 1, 0, 0);
			vkCmdEndRenderPass(c[0]);
			if (mode == BARRIER_IN_A)
				vkCmdPipelineBarrier(c[0], VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
			CHECK(vkEndCommandBuffer(c[0]));

			CHECK(vkBeginCommandBuffer(c[1], &bgi));
			if (mode == BARRIER_IN_B)
				vkCmdPipelineBarrier(c[1], VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
			ri.renderPass = rb; ri.framebuffer = fb; ri.renderArea.extent = (VkExtent2D){ SMALL, SMALL };
			vkCmdBeginRenderPass(c[1], &ri, VK_SUBPASS_CONTENTS_INLINE);
			vkCmdBindPipeline(c[1], VK_PIPELINE_BIND_POINT_GRAPHICS, pb);
			vkCmdBindDescriptorSets(c[1], VK_PIPELINE_BIND_POINT_GRAPHICS, pl, 0, 1, &ds, 0, NULL);
			vkCmdDraw(c[1], 3, 1, 0, 0);
			vkCmdEndRenderPass(c[1]);
			VkMemoryBarrier tb = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
				.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT };
			vkCmdPipelineBarrier(c[1], VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &tb, 0, NULL, 0, NULL);
			VkBufferImageCopy bic = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .imageExtent = { SMALL, SMALL, 1 } };
			vkCmdCopyImageToBuffer(c[1], small, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buf, 1, &bic);
			CHECK(vkEndCommandBuffer(c[1]));

			VkPipelineStageFlags stage = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT;
			VkSubmitInfo s = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &c[0],
				.signalSemaphoreCount = mode == SEMAPHORE, .pSignalSemaphores = &sem };
			CHECK(vkQueueSubmit(q, 1, &s, VK_NULL_HANDLE));
			s = (VkSubmitInfo){ .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &c[1],
				.waitSemaphoreCount = mode == SEMAPHORE, .pWaitSemaphores = &sem, .pWaitDstStageMask = &stage };
			CHECK(vkQueueSubmit(q, 1, &s, fence));
			CHECK(vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX));
			CHECK(vkResetFences(dev, 1, &fence));

			uint32_t want = v[0] | v[1] << 8 | v[2] << 16 | 0xffu << 24, got = map[SMALL * SMALL / 2];
			if (got != want && !bad++ && mode != NONE)
				printf("  frame %d: got %08x want %08x\n", f, got, want);
		}
		printf("%-30s %d of %d frames wrong\n", names[mode], bad, frames);
		if (mode != NONE)
			failed += bad != 0;
	}
	(void)big;
	printf("%d failing case(s)\n", failed);
	return failed != 0;
}

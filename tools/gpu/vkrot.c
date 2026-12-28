// Tile writer rotation (PBE): draws 16x9 cells of 80 pixels, each with its own colour, to a linear 1280x720 image, and finds
// out how they are in memory. Usage: vkrot [pitch in bytes for the check, default the image's] [x y w h of the render area]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <vulkan/vulkan.h>
#include "split_vert.h"
#include "ra_pc_frag.h"

#define CHECK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { \
	fprintf(stderr, "%s:%d %s = %d\n", __FILE__, __LINE__, #x, r_); exit(2); } } while (0)

#define LOOP VK_IMAGE_LAYOUT_GENERAL
#define FLAGS (VK_DEPENDENCY_BY_REGION_BIT | VK_DEPENDENCY_FEEDBACK_LOOP_BIT_EXT)
#define AW 1280
#define AH 720
#define BW 256
#define BH 256
#define RED   0xff0000ffu
#define GREEN 0xff00ff00u
#define BLUE  0xffff0000u
static VkFormat DSFMT = VK_FORMAT_D24_UNORM_S8_UINT;
static int o_dl, o_st, o_sl, o_ss, o_cl = 1, o_w = AW, o_h = AH;
#define OP(x, a, b) ((x) ? VK_ATTACHMENT_##a : VK_ATTACHMENT_##b)

static VkInstance inst;
static VkPhysicalDevice pd;
static VkDevice dev;
static VkQueue q;
static VkCommandPool pool;

struct target {
	int w, h, depth;
	VkImage col, ds;
	VkImageView colv, dsv;
	VkRenderPass rp_clear, rp_load;
	VkFramebuffer fb_clear, fb_load;
};

static uint32_t mem_type(uint32_t bits, VkMemoryPropertyFlags want)
{
	VkPhysicalDeviceMemoryProperties mp;
	vkGetPhysicalDeviceMemoryProperties(pd, &mp);
	for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
		if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want)
			return i;
	exit(2);
}

static VkDeviceMemory col_mem;
static void make_image(VkFormat f, int w, int h, VkImageUsageFlags usage, VkImageAspectFlags asp, VkImage *img, VkImageView *view)
{
	VkImageCreateInfo ii = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
		.format = f, .extent = { w, h, 1 }, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
		.tiling = VK_IMAGE_TILING_LINEAR, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT };
	CHECK(vkCreateImage(dev, &ii, NULL, img));
	VkMemoryRequirements mr;
	vkGetImageMemoryRequirements(dev, *img, &mr);
	VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size,
		.memoryTypeIndex = mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) };
	CHECK(vkAllocateMemory(dev, &mai, NULL, &col_mem));
	CHECK(vkBindImageMemory(dev, *img, col_mem, 0));
	VkImageViewCreateInfo vi = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = *img,
		.viewType = VK_IMAGE_VIEW_TYPE_2D, .format = f, .subresourceRange = { asp, 0, 1, 0, 1 } };
	CHECK(vkCreateImageView(dev, &vi, NULL, view));
}

static VkRenderPass make_rp(int depth, VkAttachmentLoadOp load)
{
	VkImageLayout ci = load == VK_ATTACHMENT_LOAD_OP_LOAD ? LOOP : VK_IMAGE_LAYOUT_UNDEFINED;
	VkImageLayout di = load == VK_ATTACHMENT_LOAD_OP_LOAD ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
	VkAttachmentDescription ad[2] = {
		{ .format = VK_FORMAT_R8G8B8A8_UNORM, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = load,
		  .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
		  .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .initialLayout = ci,
		  .finalLayout = LOOP },
		{ .format = DSFMT, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = load, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
		  .stencilLoadOp = load, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE, .initialLayout = di,
		  .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL } };
	if (load == VK_ATTACHMENT_LOAD_OP_LOAD) {
		ad[0].loadOp = OP(o_cl, LOAD_OP_LOAD, LOAD_OP_DONT_CARE);
		ad[1].loadOp = OP(o_dl, LOAD_OP_LOAD, LOAD_OP_DONT_CARE);
		ad[1].storeOp = OP(o_st, STORE_OP_STORE, STORE_OP_DONT_CARE);
		ad[1].stencilLoadOp = OP(o_sl, LOAD_OP_LOAD, LOAD_OP_DONT_CARE);
		ad[1].stencilStoreOp = OP(o_ss, STORE_OP_STORE, STORE_OP_DONT_CARE);
	}
	VkAttachmentReference cr = { 0, LOOP };
	VkAttachmentReference dr = { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
	VkSubpassDescription sd = { .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
		.colorAttachmentCount = 1, .pColorAttachments = &cr, .pDepthStencilAttachment = depth ? &dr : NULL };
	VkRenderPassCreateInfo rci = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
		.attachmentCount = depth ? 2 : 1, .pAttachments = ad, .subpassCount = 1, .pSubpasses = &sd };
	VkSubpassDependency dep = { 0, 0, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
		VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, FLAGS };
	rci.dependencyCount = 1; rci.pDependencies = &dep;
	VkRenderPass rp;
	CHECK(vkCreateRenderPass(dev, &rci, NULL, &rp));
	return rp;
}

static void make_target(struct target *t, int w, int h, int depth)
{
	t->w = w; t->h = h; t->depth = depth;
	make_image(VK_FORMAT_R8G8B8A8_UNORM, w, h, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
		VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
		VK_IMAGE_USAGE_ATTACHMENT_FEEDBACK_LOOP_BIT_EXT, VK_IMAGE_ASPECT_COLOR_BIT, &t->col, &t->colv);
	if (depth)
		make_image(DSFMT, w, h, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
			VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, &t->ds, &t->dsv);
	t->rp_clear = make_rp(depth, VK_ATTACHMENT_LOAD_OP_CLEAR);
	t->rp_load = make_rp(depth, VK_ATTACHMENT_LOAD_OP_LOAD);
	VkImageView atts[2] = { t->colv, t->dsv };
	VkFramebufferCreateInfo fci = { .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
		.attachmentCount = depth ? 2 : 1, .pAttachments = atts, .width = w, .height = h, .layers = 1 };
	fci.renderPass = t->rp_clear;
	CHECK(vkCreateFramebuffer(dev, &fci, NULL, &t->fb_clear));
	fci.renderPass = t->rp_load;
	CHECK(vkCreateFramebuffer(dev, &fci, NULL, &t->fb_load));
}

static VkPipelineLayout lay_pc, lay_tex;
static VkDescriptorSetLayout dsl;
static VkSampler sampler;

static VkPipeline make_pipe(VkRenderPass rp, VkCompareOp cmp)
{
	VkShaderModule vs, fs;
	VkShaderModuleCreateInfo smi = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
		.codeSize = sizeof(split_vert), .pCode = split_vert };
	CHECK(vkCreateShaderModule(dev, &smi, NULL, &vs));
	smi.codeSize = sizeof(ra_pc_frag);
	smi.pCode = ra_pc_frag;
	CHECK(vkCreateShaderModule(dev, &smi, NULL, &fs));
	VkPipelineShaderStageCreateInfo st[2] = {
		{ .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vs, .pName = "main" },
		{ .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main" } };
	VkPipelineVertexInputStateCreateInfo vis = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
	VkPipelineInputAssemblyStateCreateInfo ia = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
		.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
	VkPipelineViewportStateCreateInfo vps = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
		.viewportCount = 1, .scissorCount = 1 };
	VkPipelineRasterizationStateCreateInfo rs = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
		.polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .lineWidth = 1 };
	VkPipelineMultisampleStateCreateInfo ms = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
		.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT };
	VkPipelineDepthStencilStateCreateInfo ds = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
		.depthTestEnable = VK_TRUE, .depthWriteEnable = VK_TRUE, .depthCompareOp = cmp };
	VkPipelineColorBlendAttachmentState cba = { .colorWriteMask = 0xf };
	VkPipelineColorBlendStateCreateInfo cbs = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
		.attachmentCount = 1, .pAttachments = &cba };
	VkDynamicState dyn[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dsi = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
		.dynamicStateCount = 2, .pDynamicStates = dyn };
	VkGraphicsPipelineCreateInfo gci = { .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
		.stageCount = 2, .pStages = st, .pVertexInputState = &vis, .pInputAssemblyState = &ia,
		.pViewportState = &vps, .pRasterizationState = &rs, .pMultisampleState = &ms, .pDepthStencilState = &ds,
		.pColorBlendState = &cbs, .pDynamicState = &dsi, .layout = lay_pc, .renderPass = rp };
	VkPipeline p;
	CHECK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gci, NULL, &p));
	return p;
}

static void setup_common(void)
{
	VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_1 };
	VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
	CHECK(vkCreateInstance(&ici, NULL, &inst));
	uint32_t n = 1;
	vkEnumeratePhysicalDevices(inst, &n, &pd);
	float prio = 1.0f;
	VkDeviceQueueCreateInfo qci = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
		.queueFamilyIndex = 0, .queueCount = 1, .pQueuePriorities = &prio };
	VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, 
		.queueCreateInfoCount = 1, .pQueueCreateInfos = &qci };
	CHECK(vkCreateDevice(pd, &dci, NULL, &dev));
	vkGetDeviceQueue(dev, 0, 0, &q);
	VkCommandPoolCreateInfo cpci = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
		.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT };
	CHECK(vkCreateCommandPool(dev, &cpci, NULL, &pool));

	VkPushConstantRange pcr[2] = { { VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16 }, { VK_SHADER_STAGE_VERTEX_BIT, 16, 16 } };
	VkPipelineLayoutCreateInfo lci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
		.pushConstantRangeCount = 2, .pPushConstantRanges = pcr };
	CHECK(vkCreatePipelineLayout(dev, &lci, NULL, &lay_pc));
	VkDescriptorSetLayoutBinding b = { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL };
	VkDescriptorSetLayoutCreateInfo dli = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
		.bindingCount = 1, .pBindings = &b };
	CHECK(vkCreateDescriptorSetLayout(dev, &dli, NULL, &dsl));
	VkPipelineLayoutCreateInfo lti = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
		.setLayoutCount = 1, .pSetLayouts = &dsl };
	CHECK(vkCreatePipelineLayout(dev, &lti, NULL, &lay_tex));
	VkSamplerCreateInfo si = { .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .magFilter = VK_FILTER_NEAREST,
		.minFilter = VK_FILTER_NEAREST, .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
		.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE };
	CHECK(vkCreateSampler(dev, &si, NULL, &sampler));
}

static VkCommandBuffer begin_cmd(void)
{
	VkCommandBuffer cb;
	VkCommandBufferAllocateInfo ai = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
		.commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1 };
	CHECK(vkAllocateCommandBuffers(dev, &ai, &cb));
	VkCommandBufferBeginInfo bi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
	CHECK(vkBeginCommandBuffer(cb, &bi));
	return cb;
}

static void submit(VkCommandBuffer cb)
{
	CHECK(vkEndCommandBuffer(cb));
	VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb };
	CHECK(vkQueueSubmit(q, 1, &si, VK_NULL_HANDLE));
	CHECK(vkQueueWaitIdle(q));
	vkFreeCommandBuffers(dev, pool, 1, &cb);
}

static void color_barrier(VkCommandBuffer cb, VkImage img, VkImageLayout from, VkImageLayout to,
			  VkAccessFlags sa, VkAccessFlags da, VkPipelineStageFlags ss, VkPipelineStageFlags dst, int inpass)
{
	VkImageMemoryBarrier ib = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = sa,
		.dstAccessMask = da, .oldLayout = from, .newLayout = to,
		.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		.image = img, .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
	vkCmdPipelineBarrier(cb, ss, dst, inpass ? FLAGS : 0, 0, NULL, 0, NULL, 1, &ib);
}

static void begin_pass(VkCommandBuffer cb, struct target *t, int clear)
{
	VkClearValue cv[2] = { { .color = { .float32 = { 1, 0, 0, 1 } } }, { .depthStencil = { 1.0f, 0 } } };
	VkRenderPassBeginInfo bi = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
		.renderPass = clear ? t->rp_clear : t->rp_load, .framebuffer = clear ? t->fb_clear : t->fb_load,
		.renderArea = { { 0, 0 }, { clear ? t->w : o_w, clear ? t->h : o_h } }, .clearValueCount = clear ? 2 : 0, .pClearValues = cv };
	vkCmdBeginRenderPass(cb, &bi, VK_SUBPASS_CONTENTS_INLINE);
}

/* mode 0: quad over x0..x1 (clip space) at depth z, mode 1: n small triangles in the right half */
static void draw(VkCommandBuffer cb, VkPipeline p, const float c[4], float mode, float z, float x0, float x1, int n)
{
	VkViewport vp = { 0, 0, AW, AH, 0, 1 };
	VkRect2D sc = { { 0, 0 }, { AW, AH } };
	float v[4] = { mode, z, x0, x1 };
	vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
	vkCmdSetViewport(cb, 0, 1, &vp);
	vkCmdSetScissor(cb, 0, 1, &sc);
	vkCmdPushConstants(cb, lay_pc, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16, c);
	vkCmdPushConstants(cb, lay_pc, VK_SHADER_STAGE_VERTEX_BIT, 16, 16, v);
	vkCmdDraw(cb, 3 * n, 1, 0, 0);
}

int main(int argc, char **argv)
{
	struct target A;
	int pitch = argc > 1 ? atoi(argv[1]) : AW * 4;
	int ax = argc > 5 ? atoi(argv[2]) : 0, ay = argc > 5 ? atoi(argv[3]) : 0;
	int aw = argc > 5 ? atoi(argv[4]) : AW, ah = argc > 5 ? atoi(argv[5]) : AH;
	setup_common();
	make_target(&A, AW, AH, 0);
	VkPipeline p = make_pipe(A.rp_clear, VK_COMPARE_OP_ALWAYS);
	uint32_t *px;
	CHECK(vkMapMemory(dev, col_mem, 0, VK_WHOLE_SIZE, 0, (void **)&px));
	memset(px, 0x55, AW * AH * 4);
	VkCommandBuffer cb = begin_cmd();
	VkClearValue cv = { .color = { .float32 = { 1, 0, 0, 1 } } };
	VkRenderPassBeginInfo rbi = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = A.rp_clear,
		.framebuffer = A.fb_clear, .renderArea = { { ax, ay }, { aw, ah } }, .clearValueCount = 1, .pClearValues = &cv };
	vkCmdBeginRenderPass(cb, &rbi, VK_SUBPASS_CONTENTS_INLINE);
	vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
	VkViewport vp = { 0, 0, AW, AH, 0, 1 };
	vkCmdSetViewport(cb, 0, 1, &vp);
	float v[4] = { 0, 0.5f, -1, 1 };
	vkCmdPushConstants(cb, lay_pc, VK_SHADER_STAGE_VERTEX_BIT, 16, 16, v);
	for (int i = 0; i < 144; i++) {
		float c[4] = { (i % 16 + 1) / 255.f, (i / 16 + 1) / 255.f, 0.5f, 1 };
		int x0 = i % 16 * 80, y0 = i / 16 * 80, x1 = x0 + 80, y1 = y0 + 80;
		x0 = x0 > ax ? x0 : ax; y0 = y0 > ay ? y0 : ay;
		x1 = x1 < ax + aw ? x1 : ax + aw; y1 = y1 < ay + ah ? y1 : ay + ah;
		if (x1 <= x0 || y1 <= y0)
			continue;
		VkRect2D sc = { { x0, y0 }, { x1 - x0, y1 - y0 } };
		vkCmdSetScissor(cb, 0, 1, &sc);
		vkCmdPushConstants(cb, lay_pc, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16, c);
		vkCmdDraw(cb, 6, 1, 0, 0);
	}
	vkCmdEndRenderPass(cb);
	submit(cb);
	/* where each orientation has the pixel x, y of the picture */
	static const char *name[] = { "0", "90 (x'=H-1-y, y'=x)", "180", "270 (x'=y, y'=W-1-x)", "transposed", "mirrored" };
	for (int o = 0; o < 6; o++) {
		int bad = 0;
		for (int y = ay; y < ay + ah; y++)
			for (int x = ax; x < ax + aw; x++) {
				int mx[] = { x, AH - 1 - y, AW - 1 - x, y, y, AW - 1 - x }, my[] = { y, x, AH - 1 - y, AW - 1 - x, x, y };
				uint32_t got = px[my[o] * (pitch / 4) + mx[o]];
				bad += (got & 0xffff) != (uint32_t)(((y / 80 + 1) << 8) | (x / 80 + 1));
			}
		printf("%-24s wrong %d of %d\n", name[o], bad, aw * ah);
	}
	int untouched = 0;
	for (int i = 0; i < AW * AH; i++)
		untouched += px[i] == 0x55555555;
	int bx0 = 1 << 30, by0 = 1 << 30, bx1 = -1, by1 = -1;
	for (int i = 0; i < AW * AH; i++)
		if (px[i] != 0x55555555) {
			int x = i % (pitch / 4), y = i / (pitch / 4);
			bx0 = x < bx0 ? x : bx0; bx1 = x > bx1 ? x : bx1;
			by0 = y < by0 ? y : by0; by1 = y > by1 ? y : by1;
		}
	printf("untouched %d, written x %d-%d y %d-%d\n", untouched, bx0, bx1, by0, by1);
	if (argc > 5)
		return 0;
	/* colours (column, row of the picture) at a 40 pixel grid of the memory */
	int w = pitch / 4 > AW ? AW : pitch / 4;
	for (int y = 20; y < AW * AH / (pitch / 4); y += 80) {
		for (int x = 20; x < w; x += 80) {
			uint32_t g = px[y * (pitch / 4) + x];
			printf("%2d,%d ", g & 0xff, (g >> 8) & 0xff);
		}
		printf("\n");
	}
	return 0;
}

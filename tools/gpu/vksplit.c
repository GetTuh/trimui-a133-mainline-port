// Renders that run out of parameter memory and are split (partial renders), in passes that load their attachments.
// The left half has only a quad or nothing, the right half n small triangles. A driver build with
// PVR_GLOBAL_FREE_LIST_MAX_SIZE = 2 MB forces the split. Prints wrong pixels of the left half and a hash of the image.
// Usage: vksplit [n=400000]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <vulkan/vulkan.h>
#include "split_vert.h"
#include "ra_pc_frag.h"

#define CHECK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { \
	fprintf(stderr, "%s:%d %s = %d\n", __FILE__, __LINE__, #x, r_); exit(2); } } while (0)

#define LOOP VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT
#define FLAGS (VK_DEPENDENCY_BY_REGION_BIT | VK_DEPENDENCY_FEEDBACK_LOOP_BIT_EXT)
#define AW 480
#define AH 272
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

static void make_image(VkFormat f, int w, int h, VkImageUsageFlags usage, VkImageAspectFlags asp,
		       VkImage *img, VkImageView *view)
{
	VkImageCreateInfo ii = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
		.format = f, .extent = { w, h, 1 }, .mipLevels = 1, .arrayLayers = 1,
		.samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = usage };
	CHECK(vkCreateImage(dev, &ii, NULL, img));
	VkMemoryRequirements mr;
	vkGetImageMemoryRequirements(dev, *img, &mr);
	VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size,
		.memoryTypeIndex = mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) };
	VkDeviceMemory m;
	CHECK(vkAllocateMemory(dev, &mai, NULL, &m));
	CHECK(vkBindImageMemory(dev, *img, m, 0));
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
	VkPhysicalDeviceAttachmentFeedbackLoopLayoutFeaturesEXT lf = {
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ATTACHMENT_FEEDBACK_LOOP_LAYOUT_FEATURES_EXT, .attachmentFeedbackLoopLayout = VK_TRUE };
	const char *ext = "VK_EXT_attachment_feedback_loop_layout";
	VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &lf,
		.enabledExtensionCount = 1, .ppEnabledExtensionNames = &ext,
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

/* quad: 0 none, 1 before the mesh, 2 after it. test: a last pass at a depth behind the quad */
static int run(int depth, int quad, int test, int n)
{
	struct target A;
	static const float green[4] = { 0, 1, 0, 1 }, white[4] = { 1, 1, 1, 1 }, blue[4] = { 0, 0, 1, 1 };
	make_target(&A, AW, AH, depth);
	VkPipeline p = make_pipe(A.rp_load, VK_COMPARE_OP_LESS_OR_EQUAL);
	VkCommandBuffer cb = begin_cmd();
	begin_pass(cb, &A, 1);
	vkCmdEndRenderPass(cb);
	submit(cb);
	cb = begin_cmd();
	begin_pass(cb, &A, 0);
	if (quad == 1)
		draw(cb, p, green, 0, 0.3f, -1, 0, 2);
	draw(cb, p, white, 1, 0.2f, 0, 0, n);
	if (quad == 2)
		draw(cb, p, green, 0, 0.3f, -1, 0, 2);
	vkCmdEndRenderPass(cb);
	if (test) {
		color_barrier(cb, A.col, LOOP, LOOP, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0);
		begin_pass(cb, &A, 0);
		draw(cb, p, blue, 0, 0.6f, -1, 1, 2);
		vkCmdEndRenderPass(cb);
	}
	/* readback A */
	VkBuffer rb;
	VkDeviceMemory rm;
	VkBufferCreateInfo bci = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = AW * AH * 4,
		.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT };
	CHECK(vkCreateBuffer(dev, &bci, NULL, &rb));
	VkMemoryRequirements mr;
	vkGetBufferMemoryRequirements(dev, rb, &mr);
	VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size,
		.memoryTypeIndex = mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) };
	CHECK(vkAllocateMemory(dev, &mai, NULL, &rm));
	CHECK(vkBindBufferMemory(dev, rb, rm, 0));
	color_barrier(cb, A.col, LOOP, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
		VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
		VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0);
	VkBufferImageCopy c = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .imageExtent = { AW, AH, 1 } };
	vkCmdCopyImageToBuffer(cb, A.col, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb, 1, &c);
	submit(cb);

	uint32_t *px;
	CHECK(vkMapMemory(dev, rm, 0, VK_WHOLE_SIZE, 0, (void **)&px));
	uint32_t want = test && !(depth && quad) ? BLUE : quad ? GREEN : RED, hash = 2166136261u;
	int bad = 0, mesh = 0;
	for (int y = 0; y < AH; y++)
		for (int x = 0; x < AW; x++) {
			uint32_t got = px[y * AW + x];
			hash = (hash ^ got) * 16777619u;
			bad += x < AW / 2 && got != want;
			mesh += got == 0xffffffffu;
		}
	printf("depth=%d quad=%d test=%d: %s left wrong=%d mesh pixels=%d hash=%08x\n", depth, quad, test, bad ? "FAIL" : "ok  ", bad, mesh, hash);
	vkDeviceWaitIdle(dev);
	return bad != 0;
}

int main(int argc, char **argv)
{
	int n = argc > 1 && !strncmp(argv[1], "n=", 2) ? atoi(argv[1] + 2) : 400000, fails = 0;
	DSFMT = VK_FORMAT_D32_SFLOAT_S8_UINT;
	o_dl = o_st = o_sl = o_ss = 1;
	setup_common();
	for (int i = 0; i < 12; i++)
		fails += run(i / 6 * 32, i % 3, i / 3 % 2, n);
	printf("%d failing case(s)\n", fails);
	return fails;
}

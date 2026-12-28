// CPU cost of recording: thread CPU time per draw for typical state changes between draws, and for whole passes.
// Usage: vkrec [draws per command buffer] [repeats] [only this case]   (medians)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <vulkan/vulkan.h>
#include "rec_vert.h"
#include "rec_frag.h"

#define SLOT 256
#define NSET 64

#define CHECK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { \
	fprintf(stderr, "%s:%d %s = %d\n", __FILE__, __LINE__, #x, r_); exit(1); } } while (0)

static VkPhysicalDevice pd;
static VkDevice dev;

static uint32_t mem_type(uint32_t bits, VkMemoryPropertyFlags want)
{
	VkPhysicalDeviceMemoryProperties mp;
	vkGetPhysicalDeviceMemoryProperties(pd, &mp);
	for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
		if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want)
			return i;
	fprintf(stderr, "no memory type\n");
	exit(1);
}

static VkImage mkimage(uint32_t W, uint32_t H, VkFormat f, VkImageTiling t, VkImageUsageFlags u,
		       VkDeviceMemory *mem)
{
	VkImageCreateInfo ci = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType = VK_IMAGE_TYPE_2D, .format = f, .extent = { W, H, 1 }, .mipLevels = 1,
		.arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = t, .usage = u,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED };
	VkImage img;
	CHECK(vkCreateImage(dev, &ci, NULL, &img));
	VkMemoryRequirements mr;
	vkGetImageMemoryRequirements(dev, img, &mr);
	VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
		.allocationSize = mr.size, .memoryTypeIndex = mem_type(mr.memoryTypeBits, (t == VK_IMAGE_TILING_LINEAR) ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT : 0) };
	CHECK(vkAllocateMemory(dev, &mai, NULL, mem));
	CHECK(vkBindImageMemory(dev, img, *mem, 0));
	return img;
}


static double cpu(void)
{
	struct timespec t;
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
	return t.tv_sec * 1e6 + t.tv_nsec / 1e3;
}

static int cmp(const void *a, const void *b)
{
	double d = *(const double *)a - *(const double *)b;
	return d < 0 ? -1 : d > 0;
}

static VkBuffer mkbuf(VkDeviceSize size, VkBufferUsageFlags u, void **p)
{
	VkBufferCreateInfo bci = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = u };
	VkBuffer b;
	VkDeviceMemory m;
	VkMemoryRequirements mr;
	CHECK(vkCreateBuffer(dev, &bci, NULL, &b));
	vkGetBufferMemoryRequirements(dev, b, &mr);
	VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size,
		.memoryTypeIndex = mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) };
	CHECK(vkAllocateMemory(dev, &mai, NULL, &m));
	CHECK(vkBindBufferMemory(dev, b, m, 0));
	CHECK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, p));
	return b;
}

enum { DRAW, INDEXED, VB, SCISSOR, VIEWPORT, PUSH, DYN, TEX, PIPE, GAME, PASS, NCASE };
static const char *names[NCASE] = { "draw only", "indexed draw", "+ vertex buffer", "+ scissor", "+ viewport", "+ push constants 96 B",
	"+ dynamic uniform offset", "+ other texture set", "+ other pipeline", "game: all but viewport", "one pass per draw" };

int main(int argc, char **argv)
{
	int draws = argc > 1 ? atoi(argv[1]) : 1000, reps = argc > 2 ? atoi(argv[2]) : 40, only = argc > 3 ? atoi(argv[3]) : -1;
	const uint32_t W = 256, H = 256;
	const VkFormat fmt = VK_FORMAT_R8G8B8A8_UNORM;
	VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_0 };
	VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
	VkInstance inst;
	CHECK(vkCreateInstance(&ici, NULL, &inst));
	uint32_t n = 1;
	vkEnumeratePhysicalDevices(inst, &n, &pd);
	float prio = 1.0f;
	VkDeviceQueueCreateInfo qci = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &prio };
	VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci };
	CHECK(vkCreateDevice(pd, &dci, NULL, &dev));
	VkQueue q;
	vkGetDeviceQueue(dev, 0, 0, &q);

	VkDeviceMemory rmem, tmem;
	VkImage rt = mkimage(W, H, fmt, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, &rmem);
	VkImage tx = mkimage(64, 64, fmt, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_SAMPLED_BIT, &tmem);
	VkImageViewCreateInfo ivci = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = rt,
		.viewType = VK_IMAGE_VIEW_TYPE_2D, .format = fmt, .subresourceRange = { 1, 0, 1, 0, 1 } };
	VkImageView rtv, txv;
	CHECK(vkCreateImageView(dev, &ivci, NULL, &rtv));
	ivci.image = tx;
	CHECK(vkCreateImageView(dev, &ivci, NULL, &txv));
	VkAttachmentDescription att = { .format = fmt, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
		.storeOp = VK_ATTACHMENT_STORE_OP_STORE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
		.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .finalLayout = VK_IMAGE_LAYOUT_GENERAL };
	VkAttachmentReference aref = { 0, VK_IMAGE_LAYOUT_GENERAL };
	VkSubpassDescription sp = { .colorAttachmentCount = 1, .pColorAttachments = &aref };
	VkRenderPassCreateInfo rpci = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
		.attachmentCount = 1, .pAttachments = &att, .subpassCount = 1, .pSubpasses = &sp };
	VkRenderPass rp;
	CHECK(vkCreateRenderPass(dev, &rpci, NULL, &rp));
	VkFramebufferCreateInfo fbci = { .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = rp,
		.attachmentCount = 1, .pAttachments = &rtv, .width = W, .height = H, .layers = 1 };
	VkFramebuffer fb;
	CHECK(vkCreateFramebuffer(dev, &fbci, NULL, &fb));

	VkDescriptorSetLayoutBinding b0 = { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_ALL_GRAPHICS, NULL };
	VkDescriptorSetLayoutBinding b1 = { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL };
	VkDescriptorSetLayoutCreateInfo dslci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &b0 };
	VkDescriptorSetLayout dsl[2];
	CHECK(vkCreateDescriptorSetLayout(dev, &dslci, NULL, &dsl[0]));
	dslci.pBindings = &b1;
	CHECK(vkCreateDescriptorSetLayout(dev, &dslci, NULL, &dsl[1]));
	VkDescriptorPoolSize ps[2] = { { b0.descriptorType, 1 }, { b1.descriptorType, NSET } };
	VkDescriptorPoolCreateInfo dpci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = NSET + 1, .poolSizeCount = 2, .pPoolSizes = ps };
	VkDescriptorPool dp;
	CHECK(vkCreateDescriptorPool(dev, &dpci, NULL, &dp));
	float *up, *vp_;
	uint16_t *ip;
	VkBuffer ub = mkbuf(256 * SLOT, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, (void **)&up);
	VkBuffer vb = mkbuf(256 * 64, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, (void **)&vp_);
	VkBuffer ib = mkbuf(64, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, (void **)&ip);
	memset(up, 0, 256 * SLOT);
	for (int i = 0; i < 256; i++)
		memcpy(vp_ + i * 16, (float[]){ 0, 0, 1, 0, 0, 1 }, 24);
	memcpy(ip, (uint16_t[]){ 0, 1, 2 }, 6);
	VkSamplerCreateInfo saci = { .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
	VkSampler sam;
	CHECK(vkCreateSampler(dev, &saci, NULL, &sam));
	VkDescriptorSet ds0, ds1[NSET];
	VkDescriptorSetAllocateInfo dsai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = dp, .descriptorSetCount = 1, .pSetLayouts = &dsl[0] };
	CHECK(vkAllocateDescriptorSets(dev, &dsai, &ds0));
	VkDescriptorBufferInfo bi = { ub, 0, SLOT };
	VkWriteDescriptorSet w = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds0, .descriptorCount = 1, .descriptorType = b0.descriptorType, .pBufferInfo = &bi };
	vkUpdateDescriptorSets(dev, 1, &w, 0, NULL);
	dsai.pSetLayouts = &dsl[1];
	VkDescriptorImageInfo ii = { sam, txv, VK_IMAGE_LAYOUT_GENERAL };
	for (int i = 0; i < NSET; i++) {
		CHECK(vkAllocateDescriptorSets(dev, &dsai, &ds1[i]));
		w = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds1[i], .descriptorCount = 1, .descriptorType = b1.descriptorType, .pImageInfo = &ii };
		vkUpdateDescriptorSets(dev, 1, &w, 0, NULL);
	}
	VkPushConstantRange pcr = { VK_SHADER_STAGE_ALL_GRAPHICS, 0, 96 };
	VkPipelineLayoutCreateInfo plci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = dsl,
		.pushConstantRangeCount = 1, .pPushConstantRanges = &pcr };
	VkPipelineLayout pl;
	CHECK(vkCreatePipelineLayout(dev, &plci, NULL, &pl));
	VkShaderModuleCreateInfo smci = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof(rec_vert), .pCode = rec_vert };
	VkShaderModule vs, fs;
	CHECK(vkCreateShaderModule(dev, &smci, NULL, &vs));
	smci.codeSize = sizeof(rec_frag);
	smci.pCode = rec_frag;
	CHECK(vkCreateShaderModule(dev, &smci, NULL, &fs));
	VkPipelineShaderStageCreateInfo st[2] = {
		{ .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vs, .pName = "main" },
		{ .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main" } };
	VkVertexInputBindingDescription vib = { 0, 8, VK_VERTEX_INPUT_RATE_VERTEX };
	VkVertexInputAttributeDescription via = { 0, 0, VK_FORMAT_R32G32_SFLOAT, 0 };
	VkPipelineVertexInputStateCreateInfo vi = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
		.vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &vib, .vertexAttributeDescriptionCount = 1, .pVertexAttributeDescriptions = &via };
	VkPipelineInputAssemblyStateCreateInfo ia = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
	VkPipelineViewportStateCreateInfo vps = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1 };
	VkPipelineRasterizationStateCreateInfo rs = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .lineWidth = 1.0f };
	VkPipelineMultisampleStateCreateInfo ms = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT };
	VkPipelineColorBlendAttachmentState cba = { .colorWriteMask = 0xf };
	VkPipelineColorBlendStateCreateInfo cb = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &cba };
	VkDynamicState dyn[2] = { VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_VIEWPORT };
	VkPipelineDynamicStateCreateInfo dsci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = dyn };
	VkGraphicsPipelineCreateInfo gpci = { .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2, .pStages = st,
		.pVertexInputState = &vi, .pInputAssemblyState = &ia, .pViewportState = &vps, .pRasterizationState = &rs, .pMultisampleState = &ms,
		.pColorBlendState = &cb, .pDynamicState = &dsci, .layout = pl, .renderPass = rp };
	VkPipeline pipe[2];
	CHECK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gpci, NULL, &pipe[0]));
	cba.blendEnable = 1;
	cba.srcColorBlendFactor = cba.srcAlphaBlendFactor = cba.dstColorBlendFactor = cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
	CHECK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gpci, NULL, &pipe[1]));
	VkCommandPoolCreateInfo cpci = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT };
	VkCommandPool pool;
	CHECK(vkCreateCommandPool(dev, &cpci, NULL, &pool));
	VkCommandBufferAllocateInfo cbai = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .commandBufferCount = 1 };
	VkCommandBuffer c;
	CHECK(vkAllocateCommandBuffers(dev, &cbai, &c));
	VkFence fence;
	CHECK(vkCreateFence(dev, &(VkFenceCreateInfo){ .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO }, NULL, &fence));

	VkClearValue cv = { 0 };
	VkRenderPassBeginInfo rbi = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = rp, .framebuffer = fb,
		.renderArea = { { 0, 0 }, { W, H } }, .clearValueCount = 1, .pClearValues = &cv };
	float pc[24] = { [8] = 1, [13] = 1, [18] = 1, [23] = 1 };
	double *t = malloc(sizeof(double) * reps), *e = malloc(sizeof(double) * reps), *s = malloc(sizeof(double) * reps);
	printf("%-26s %10s %10s %10s\n", "CPU time in us", "per draw", "end+reset", "submit");
	for (int k = 0; k < NCASE; k++) {
		if (only >= 0 && k != only)
			continue;
		int nd = k == PASS ? draws / 20 : draws;
		for (int r = 0; r < reps; r++) {
			CHECK(vkResetCommandBuffer(c, 0));
			CHECK(vkBeginCommandBuffer(c, &(VkCommandBufferBeginInfo){ .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO }));
			VkViewport v = { 0, 0, W, H, 0, 1 };
			VkRect2D sc = { { 0, 0 }, { W, H } };
			uint32_t off = 0;
			VkDeviceSize vo = 0;
			if (k != PASS)
				vkCmdBeginRenderPass(c, &rbi, VK_SUBPASS_CONTENTS_INLINE);
			vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe[0]);
			vkCmdSetViewport(c, 0, 1, &v);
			vkCmdSetScissor(c, 0, 1, &sc);
			vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pl, 0, 2, (VkDescriptorSet[]){ ds0, ds1[0] }, 1, &off);
			vkCmdBindVertexBuffers(c, 0, 1, &vb, &vo);
			vkCmdBindIndexBuffer(c, ib, 0, VK_INDEX_TYPE_UINT16);
			vkCmdPushConstants(c, pl, VK_SHADER_STAGE_ALL_GRAPHICS, 0, 96, pc);
			double t0 = cpu();
			for (int i = 0; i < nd; i++) {
				if (k == PASS)
					vkCmdBeginRenderPass(c, &rbi, VK_SUBPASS_CONTENTS_INLINE);
				if (k == PIPE || (k == GAME && i % 4 == 0))
					vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe[(k == GAME ? i / 4 : i) & 1]);
				if (k == VB || k == GAME) {
					vo = (i & 255) * 64;
					vkCmdBindVertexBuffers(c, 0, 1, &vb, &vo);
				}
				if (k == SCISSOR || k == GAME) {
					sc.extent.width = W - (i & 31);
					vkCmdSetScissor(c, 0, 1, &sc);
				}
				if (k == VIEWPORT) {
					v.width = W - (i & 31);
					vkCmdSetViewport(c, 0, 1, &v);
				}
				if (k == PUSH || k == GAME) {
					pc[0] = i * 1e-4f;
					vkCmdPushConstants(c, pl, VK_SHADER_STAGE_ALL_GRAPHICS, 0, 96, pc);
				}
				if (k == DYN || k == GAME) {
					off = (i & 254) * SLOT;
					vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pl, 0, 1, &ds0, 1, &off);
				}
				if (k == TEX || k == GAME)
					vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pl, 1, 1, &ds1[i % NSET], 0, NULL);
				if (k == INDEXED || k == GAME)
					vkCmdDrawIndexed(c, 3, 1, 0, 0, 0);
				else
					vkCmdDraw(c, 3, 1, 0, 0);
				if (k == PASS)
					vkCmdEndRenderPass(c);
			}
			double t1 = cpu();
			if (k != PASS)
				vkCmdEndRenderPass(c);
			CHECK(vkEndCommandBuffer(c));
			double t2 = cpu();
			VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &c };
			CHECK(vkQueueSubmit(q, 1, &si, fence));
			double t3 = cpu();
			CHECK(vkWaitForFences(dev, 1, &fence, VK_TRUE, 5000000000ull));
			CHECK(vkResetFences(dev, 1, &fence));
			double t4 = cpu();
			CHECK(vkResetCommandBuffer(c, 0));
			t[r] = (t1 - t0) / nd;
			e[r] = t2 - t1 + cpu() - t4;
			s[r] = t3 - t2;
		}
		qsort(t, reps, sizeof(double), cmp);
		qsort(e, reps, sizeof(double), cmp);
		qsort(s, reps, sizeof(double), cmp);
		printf("%-26s %10.2f %10.0f %10.0f\n", names[k], t[reps / 2], e[reps / 2], s[reps / 2]);
		fflush(stdout);
	}
	return 0;
}

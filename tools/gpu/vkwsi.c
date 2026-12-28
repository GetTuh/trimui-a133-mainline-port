// Swapchain images of a fullscreen Wayland window: writes, loads, copies, samples and reads them back in every way. For
// checking that rotated ones (PVR_ROTATE_SWAPCHAIN) behave like normal ones: writes each result to <dir>/<case>.raw.
// Usage: vkwsi <dir> [hold seconds: shows the last picture] [triangles for the split renders, default 0 = skip]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <wayland-client.h>
#include "xdg-shell-client.h"
#define VK_USE_PLATFORM_WAYLAND_KHR
#include <vulkan/vulkan.h>
#include "split_vert.h"
#include "ra_pc_frag.h"
#include "wsi_tex_frag.h"

#define CHECK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { \
	fprintf(stderr, "%s:%d %s = %d\n", __FILE__, __LINE__, #x, r_); exit(2); } } while (0)
#define W 1280
#define H 720
#define FMT VK_FORMAT_B8G8R8A8_UNORM
#define GEN VK_IMAGE_LAYOUT_GENERAL
#define ALLC VK_PIPELINE_STAGE_ALL_COMMANDS_BIT
#define IGN VK_QUEUE_FAMILY_IGNORED

static struct wl_compositor *comp;
static struct xdg_wm_base *wm;
static int configured;

static VkPhysicalDevice pd;
static VkDevice dev;
static VkQueue q;
static VkCommandPool pool;
static VkPipelineLayout lay;
static VkDescriptorSetLayout dsl;
static VkPipeline p_draw, p_tex;
static VkRenderPass rp[3]; /* by VkAttachmentLoadOp */
static VkSwapchainKHR sc;
static VkImage img[8];
static VkImageView view[8];
static VkFramebuffer fb[8];
static VkImage off;           /* 1280x720 */
static VkImageView off_view;
static VkFramebuffer off_fb;
static VkBuffer src_buf, dst_buf;
static uint32_t *src_px, *dst_px;
static VkDescriptorSet sets[8];
static const char *dir;
static uint32_t cur;
static VkCommandBuffer cb;

static void reg_global(void *d, struct wl_registry *r, uint32_t name, const char *i, uint32_t v)
{
	if (!strcmp(i, "wl_compositor")) comp = wl_registry_bind(r, name, &wl_compositor_interface, 4);
	if (!strcmp(i, "xdg_wm_base")) wm = wl_registry_bind(r, name, &xdg_wm_base_interface, 1);
}
static void reg_remove(void *d, struct wl_registry *r, uint32_t name) {}
static const struct wl_registry_listener reg_l = { reg_global, reg_remove };
static void wm_ping(void *d, struct xdg_wm_base *w, uint32_t s) { xdg_wm_base_pong(w, s); }
static const struct xdg_wm_base_listener wm_l = { wm_ping };
static void xs_conf(void *d, struct xdg_surface *s, uint32_t serial) { xdg_surface_ack_configure(s, serial); configured = 1; }
static const struct xdg_surface_listener xs_l = { xs_conf };
static void tl_conf(void *d, struct xdg_toplevel *t, int32_t w, int32_t h, struct wl_array *a) {}
static void tl_close(void *d, struct xdg_toplevel *t) {}
static const struct xdg_toplevel_listener tl_l = { tl_conf, tl_close };

static VkDeviceMemory alloc(VkMemoryRequirements mr, VkMemoryPropertyFlags want)
{
	VkPhysicalDeviceMemoryProperties mp;
	vkGetPhysicalDeviceMemoryProperties(pd, &mp);
	uint32_t t = 0;
	while (!(mr.memoryTypeBits & (1u << t)) || (mp.memoryTypes[t].propertyFlags & want) != want) t++;
	VkMemoryAllocateInfo mai = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, NULL, mr.size, t };
	VkDeviceMemory m;
	CHECK(vkAllocateMemory(dev, &mai, NULL, &m));
	return m;
}

static VkBuffer make_buf(uint32_t **map)
{
	VkBufferCreateInfo bi = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = W * H * 4 + 4096,
		.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT };
	VkBuffer b;
	VkMemoryRequirements mr;
	CHECK(vkCreateBuffer(dev, &bi, NULL, &b));
	vkGetBufferMemoryRequirements(dev, b, &mr);
	VkDeviceMemory m = alloc(mr, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	CHECK(vkBindBufferMemory(dev, b, m, 0));
	CHECK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, (void **)map));
	return b;
}

static VkImageView make_view(VkImage i)
{
	VkImageViewCreateInfo vi = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = i,
		.viewType = VK_IMAGE_VIEW_TYPE_2D, .format = FMT, .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
	VkImageView v;
	CHECK(vkCreateImageView(dev, &vi, NULL, &v));
	return v;
}

static VkFramebuffer make_fb(VkImageView v)
{
	VkFramebufferCreateInfo fi = { .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = rp[0],
		.attachmentCount = 1, .pAttachments = &v, .width = W, .height = H, .layers = 1 };
	VkFramebuffer f;
	CHECK(vkCreateFramebuffer(dev, &fi, NULL, &f));
	return f;
}

static VkPipeline make_pipe(const uint32_t *fs_code, size_t fs_size)
{
	VkShaderModule vs, fs;
	VkShaderModuleCreateInfo si = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
		.codeSize = sizeof(split_vert), .pCode = split_vert };
	CHECK(vkCreateShaderModule(dev, &si, NULL, &vs));
	si.codeSize = fs_size; si.pCode = fs_code;
	CHECK(vkCreateShaderModule(dev, &si, NULL, &fs));
	VkPipelineShaderStageCreateInfo st[2] = {
		{ .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vs, .pName = "main" },
		{ .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main" } };
	VkPipelineVertexInputStateCreateInfo vis = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
	VkPipelineInputAssemblyStateCreateInfo ia = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
		.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
	VkViewport vp = { 0, 0, W, H, 0, 1 };
	VkRect2D s = { { 0, 0 }, { W, H } };
	VkPipelineViewportStateCreateInfo vps = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
		.viewportCount = 1, .pViewports = &vp, .scissorCount = 1, .pScissors = &s };
	VkPipelineRasterizationStateCreateInfo rs = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
		.polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .lineWidth = 1 };
	VkPipelineMultisampleStateCreateInfo ms = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
		.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT };
	VkPipelineColorBlendAttachmentState cba = { .colorWriteMask = 0xf };
	VkPipelineColorBlendStateCreateInfo cbs = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
		.attachmentCount = 1, .pAttachments = &cba };
	VkDynamicState dyn = VK_DYNAMIC_STATE_SCISSOR;
	VkPipelineDynamicStateCreateInfo dsi = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
		.dynamicStateCount = 1, .pDynamicStates = &dyn };
	VkGraphicsPipelineCreateInfo gi = { .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2,
		.pStages = st, .pVertexInputState = &vis, .pInputAssemblyState = &ia, .pViewportState = &vps,
		.pRasterizationState = &rs, .pMultisampleState = &ms, .pColorBlendState = &cbs, .pDynamicState = &dsi,
		.layout = lay, .renderPass = rp[0] };
	VkPipeline p;
	CHECK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gi, NULL, &p));
	return p;
}

static void begin(void)
{
	VkCommandBufferAllocateInfo ai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, NULL, pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1 };
	CHECK(vkAllocateCommandBuffers(dev, &ai, &cb));
	VkCommandBufferBeginInfo bi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
	CHECK(vkBeginCommandBuffer(cb, &bi));
}

static void submit(void)
{
	CHECK(vkEndCommandBuffer(cb));
	VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb };
	CHECK(vkQueueSubmit(q, 1, &si, VK_NULL_HANDLE));
	CHECK(vkQueueWaitIdle(q));
	vkFreeCommandBuffers(dev, pool, 1, &cb);
}

static void layout(VkImage i, VkImageLayout from, VkImageLayout to)
{
	VkImageMemoryBarrier b = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, NULL, VK_ACCESS_MEMORY_WRITE_BIT,
		VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, from, to, IGN, IGN, i, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
	vkCmdPipelineBarrier(cb, ALLC, ALLC, 0, 0, NULL, 0, NULL, 1, &b);
}

/* everything stays in the general layout, so this doesn't name an image */
static void barrier(VkAccessFlags dst)
{
	VkMemoryBarrier b = { VK_STRUCTURE_TYPE_MEMORY_BARRIER, NULL, VK_ACCESS_MEMORY_WRITE_BIT, dst };
	vkCmdPipelineBarrier(cb, ALLC, ALLC, 0, 1, &b, 0, NULL, 0, NULL);
}
#define XFER (VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT)
#define COLOR (VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT)

static void pass(VkFramebuffer f, int load, int x, int y, int w, int h)
{
	VkClearValue cv = { .color = { .float32 = { 0.2f, 0.4f, 0.6f, 1 } } };
	VkRenderPassBeginInfo bi = { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, NULL, rp[load], f, { { x, y }, { w, h } }, 1, &cv };
	vkCmdBeginRenderPass(cb, &bi, VK_SUBPASS_CONTENTS_INLINE);
	vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p_draw);
}

static void quad(int x, int y, int w, int h, float r, float g, float b, int tris)
{
	VkRect2D s = { { x, y }, { w, h } };
	float c[4] = { r, g, b, 1 }, v[4] = { tris ? 1 : 0, 0.5f, -1, 1 };
	vkCmdSetScissor(cb, 0, 1, &s);
	vkCmdPushConstants(cb, lay, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16, c);
	vkCmdPushConstants(cb, lay, VK_SHADER_STAGE_VERTEX_BIT, 16, 16, v);
	vkCmdDraw(cb, tris ? 3 * tris : 6, 1, 0, 0);
}

/* cells of 80 pixels, each with its own colour, inside of the area */
static void cells(int ax, int ay, int aw, int ah, float blue)
{
	for (int i = 0; i < 144; i++) {
		int x0 = i % 16 * 80, y0 = i / 16 * 80, x1 = x0 + 80, y1 = y0 + 80;
		x0 = x0 > ax ? x0 : ax; y0 = y0 > ay ? y0 : ay;
		x1 = x1 < ax + aw ? x1 : ax + aw; y1 = y1 < ay + ah ? y1 : ay + ah;
		if (x1 > x0 && y1 > y0)
			quad(x0, y0, x1 - x0, y1 - y0, (i % 16 + 1) / 17.f, (i / 16 + 1) / 10.f, blue, 0);
	}
}

static void acquire(void)
{
	VkFenceCreateInfo fi = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
	VkFence f;
	CHECK(vkCreateFence(dev, &fi, NULL, &f));
	CHECK(vkAcquireNextImageKHR(dev, sc, UINT64_MAX, VK_NULL_HANDLE, f, &cur));
	CHECK(vkWaitForFences(dev, 1, &f, VK_TRUE, UINT64_MAX));
	vkDestroyFence(dev, f, NULL);
	begin();
	layout(img[cur], VK_IMAGE_LAYOUT_UNDEFINED, GEN);
}

static void read_back(VkImage i, const char *name)
{
	VkBufferImageCopy r = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .imageExtent = { W, H, 1 } };
	barrier(XFER);
	vkCmdCopyImageToBuffer(cb, i, GEN, dst_buf, 1, &r);
	barrier(VK_ACCESS_HOST_READ_BIT);
	submit();
	char path[512];
	snprintf(path, sizeof(path), "%s/%s.raw", dir, name);
	FILE *f = fopen(path, "wb");
	uint32_t hash = 2166136261u;
	for (int k = 0; k < W * H; k++)
		hash = (hash ^ dst_px[k]) * 16777619u;
	if (f) { fwrite(dst_px, 4, W * H, f); fclose(f); }
	printf("%-12s %08x\n", name, hash);
	begin();
}

static void present(void)
{
	layout(img[cur], GEN, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
	submit();
	VkPresentInfoKHR pi = { .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .swapchainCount = 1, .pSwapchains = &sc, .pImageIndices = &cur };
	CHECK(vkQueuePresentKHR(q, &pi));
}

static const VkImageSubresourceLayers SUB = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };

static void blit(VkImage s, int sx0, int sy0, int sx1, int sy1, VkImage d, int dx0, int dy0, int dx1, int dy1)
{
	VkImageBlit r = { SUB, { { sx0, sy0, 0 }, { sx1, sy1, 1 } }, SUB, { { dx0, dy0, 0 }, { dx1, dy1, 1 } } };
	vkCmdBlitImage(cb, s, GEN, d, GEN, 1, &r, VK_FILTER_LINEAR);
}

static void full(void)
{
	pass(fb[cur], VK_ATTACHMENT_LOAD_OP_CLEAR, 0, 0, W, H);
	cells(0, 0, W, H, 0.5f);
	vkCmdEndRenderPass(cb);
}

int main(int argc, char **argv)
{
	dir = argc > 1 ? argv[1] : ".";
	int hold = argc > 2 ? atoi(argv[2]) : 0, tris = argc > 3 ? atoi(argv[3]) : 0;

	struct wl_display *dpy = wl_display_connect(NULL);
	if (!dpy) { fprintf(stderr, "no Wayland display\n"); return 2; }
	struct wl_registry *reg = wl_display_get_registry(dpy);
	wl_registry_add_listener(reg, &reg_l, NULL);
	wl_display_roundtrip(dpy);
	xdg_wm_base_add_listener(wm, &wm_l, NULL);
	struct wl_surface *ws = wl_compositor_create_surface(comp);
	struct xdg_surface *xs = xdg_wm_base_get_xdg_surface(wm, ws);
	xdg_surface_add_listener(xs, &xs_l, NULL);
	struct xdg_toplevel *tl = xdg_surface_get_toplevel(xs);
	xdg_toplevel_add_listener(tl, &tl_l, NULL);
	xdg_toplevel_set_app_id(tl, "vkwsi");
	xdg_toplevel_set_fullscreen(tl, NULL);
	wl_surface_commit(ws);
	while (!configured) wl_display_dispatch(dpy);

	const char *ie[] = { "VK_KHR_surface", "VK_KHR_wayland_surface" }, *de[] = { "VK_KHR_swapchain" };
	VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_1 };
	VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app,
		.enabledExtensionCount = 2, .ppEnabledExtensionNames = ie };
	VkInstance inst;
	CHECK(vkCreateInstance(&ici, NULL, &inst));
	uint32_t n = 1;
	vkEnumeratePhysicalDevices(inst, &n, &pd);
	float prio = 1;
	VkDeviceQueueCreateInfo qi = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, NULL, 0, 0, 1, &prio };
	VkDeviceCreateInfo di = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi,
		.enabledExtensionCount = 1, .ppEnabledExtensionNames = de };
	CHECK(vkCreateDevice(pd, &di, NULL, &dev));
	vkGetDeviceQueue(dev, 0, 0, &q);
	VkCommandPoolCreateInfo pi = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
	CHECK(vkCreateCommandPool(dev, &pi, NULL, &pool));
	src_buf = make_buf(&src_px);
	dst_buf = make_buf(&dst_px);
	for (int i = 0; i < W * H + 1024; i++)
		src_px[i] = 0xff000000u | (uint32_t)i * 2654435u >> 4;

	VkWaylandSurfaceCreateInfoKHR sci = { VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR, NULL, 0, dpy, ws };
	VkSurfaceKHR surf;
	CHECK(vkCreateWaylandSurfaceKHR(inst, &sci, NULL, &surf));
	VkBool32 sup;
	vkGetPhysicalDeviceSurfaceSupportKHR(pd, 0, surf, &sup);
	const VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
		VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
	VkSwapchainCreateInfoKHR swi = { .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR, .surface = surf, .minImageCount = 3,
		.imageFormat = FMT, .imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, .imageExtent = { W, H }, .imageArrayLayers = 1,
		.imageUsage = usage, .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
		.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, .presentMode = VK_PRESENT_MODE_FIFO_KHR, .clipped = VK_TRUE };
	CHECK(vkCreateSwapchainKHR(dev, &swi, NULL, &sc));
	n = 8;
	CHECK(vkGetSwapchainImagesKHR(dev, sc, &n, img));

	for (int l = 0; l < 3; l++) {
		VkAttachmentDescription ad = { 0, FMT, VK_SAMPLE_COUNT_1_BIT, l, VK_ATTACHMENT_STORE_OP_STORE,
			VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_STORE, GEN, GEN };
		VkAttachmentReference cr = { 0, GEN };
		VkSubpassDescription sd = { .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &cr };
		VkRenderPassCreateInfo ri = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = 1, .pAttachments = &ad,
			.subpassCount = 1, .pSubpasses = &sd };
		CHECK(vkCreateRenderPass(dev, &ri, NULL, &rp[l]));
	}
	VkDescriptorSetLayoutBinding b = { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL };
	VkDescriptorSetLayoutCreateInfo dli = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, NULL, 0, 1, &b };
	CHECK(vkCreateDescriptorSetLayout(dev, &dli, NULL, &dsl));
	VkPushConstantRange pcr[2] = { { VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16 }, { VK_SHADER_STAGE_VERTEX_BIT, 16, 16 } };
	VkPipelineLayoutCreateInfo li = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, NULL, 0, 1, &dsl, 2, pcr };
	CHECK(vkCreatePipelineLayout(dev, &li, NULL, &lay));
	p_draw = make_pipe(ra_pc_frag, sizeof(ra_pc_frag));
	p_tex = make_pipe(wsi_tex_frag, sizeof(wsi_tex_frag));

	VkSamplerCreateInfo smi = { .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
	VkSampler smp;
	CHECK(vkCreateSampler(dev, &smi, NULL, &smp));
	VkDescriptorPoolSize ps = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 8 };
	VkDescriptorPoolCreateInfo dpi = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, NULL, 0, 8, 1, &ps };
	VkDescriptorPool dp;
	CHECK(vkCreateDescriptorPool(dev, &dpi, NULL, &dp));
	for (uint32_t i = 0; i < n; i++) {
		view[i] = make_view(img[i]);
		fb[i] = make_fb(view[i]);
		VkDescriptorSetAllocateInfo dai = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, NULL, dp, 1, &dsl };
		CHECK(vkAllocateDescriptorSets(dev, &dai, &sets[i]));
		VkDescriptorImageInfo ii = { smp, view[i], GEN };
		VkWriteDescriptorSet w = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sets[i], .descriptorCount = 1,
			.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ii };
		vkUpdateDescriptorSets(dev, 1, &w, 0, NULL);
	}
	VkImageCreateInfo oi = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = FMT,
		.extent = { W, H, 1 }, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .usage = usage };
	CHECK(vkCreateImage(dev, &oi, NULL, &off));
	VkMemoryRequirements mr;
	vkGetImageMemoryRequirements(dev, off, &mr);
	CHECK(vkBindImageMemory(dev, off, alloc(mr, 0), 0));
	off_view = make_view(off);
	off_fb = make_fb(off_view);

	/* a full pass, then a pass that loads and only draws to a part of it */
	acquire(); full(); read_back(img[cur], "full");
	pass(fb[cur], VK_ATTACHMENT_LOAD_OP_LOAD, 165, 101, 333, 207);
	quad(200, 120, 100, 50, 1, 0, 0, 0);
	vkCmdEndRenderPass(cb);
	read_back(img[cur], "load_part");
	pass(fb[cur], VK_ATTACHMENT_LOAD_OP_LOAD, 0, 0, W, H);
	quad(700, 500, 333, 111, 0, 1, 0, 0);
	vkCmdEndRenderPass(cb);
	barrier(COLOR);
	pass(fb[cur], VK_ATTACHMENT_LOAD_OP_LOAD, 0, 0, W, H);
	quad(900, 550, 333, 111, 0, 0, 1, 0);
	vkCmdEndRenderPass(cb);
	read_back(img[cur], "load_twice"); present();

	/* clears of a part, by a pass and inside of one */
	acquire(); full(); barrier(COLOR);
	pass(fb[cur], VK_ATTACHMENT_LOAD_OP_CLEAR, 33, 47, 501, 299);
	VkClearAttachment ca = { VK_IMAGE_ASPECT_COLOR_BIT, 0, { .color = { .float32 = { 1, 1, 0, 1 } } } };
	VkClearRect cr = { { { 100, 100 }, { 77, 55 } }, 0, 1 };
	vkCmdClearAttachments(cb, 1, &ca, 1, &cr);
	vkCmdEndRenderPass(cb);
	read_back(img[cur], "clear_part");
	VkClearColorValue cc = { .float32 = { 0.1f, 0.9f, 0.3f, 1 } };
	VkImageSubresourceRange sr = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
	barrier(XFER);
	vkCmdClearColorImage(cb, img[cur], GEN, &cc, 1, &sr);
	barrier(COLOR);
	pass(fb[cur], VK_ATTACHMENT_LOAD_OP_LOAD, 0, 0, W, H);
	quad(10, 10, 50, 600, 1, 0, 1, 0);
	vkCmdEndRenderPass(cb);
	read_back(img[cur], "clear_image"); present();

	/* copies from buffers, also ones that aren't aligned */
	acquire(); full(); barrier(XFER);
	VkBufferImageCopy bc[3] = { { 0, W, H, SUB, { 0, 0, 0 }, { W, H, 1 } },
		{ 4, 201, 0, SUB, { 311, 57, 0 }, { 200, 99, 1 } }, { 1236, 0, 0, SUB, { 1001, 603, 0 }, { 279, 117, 1 } } };
	vkCmdCopyBufferToImage(cb, src_buf, img[cur], GEN, 1, bc);
	read_back(img[cur], "copy_buf");
	barrier(XFER);
	vkCmdCopyBufferToImage(cb, src_buf, img[cur], GEN, 2, bc + 1);
	read_back(img[cur], "copy_buf_off"); present();

	/* copies and blits between images, scaled and mirrored */
	acquire(); full();
	layout(off, VK_IMAGE_LAYOUT_UNDEFINED, GEN);
	pass(off_fb, VK_ATTACHMENT_LOAD_OP_CLEAR, 0, 0, W, H);
	cells(0, 0, W, H, 0.9f);
	vkCmdEndRenderPass(cb);
	barrier(XFER);
	blit(off, 0, 0, 480, 272, img[cur], 0, 0, W, H);
	read_back(img[cur], "blit_full");
	barrier(XFER);
	blit(off, 100, 50, 581, 321, img[cur], 1003, 611, 402, 104);
	VkImageCopy ic = { SUB, { 37, 41, 0 }, SUB, { 903, 13, 0 }, { 301, 503, 1 } };
	barrier(XFER);
	vkCmdCopyImage(cb, off, GEN, img[cur], GEN, 1, &ic);
	read_back(img[cur], "blit_part");
	/* from the swapchain image to another one and to itself */
	barrier(XFER);
	blit(img[cur], 0, 0, W, H, off, 640, 0, 1280, 360);
	VkImageCopy sc1 = { SUB, { 0, 0, 0 }, SUB, { 640, 360, 0 }, { 333, 222, 1 } };
	vkCmdCopyImage(cb, img[cur], GEN, img[cur], GEN, 1, &sc1);
	read_back(img[cur], "copy_self");
	read_back(off, "blit_from"); present();

	/* sampled in the same and in the next command buffer */
	for (int k = 0; k < 2; k++) {
		acquire(); full();
		barrier(COLOR);
		pass(fb[cur], VK_ATTACHMENT_LOAD_OP_LOAD, 0, 0, W, H);
		quad(300, 300, 200, 100, k, 1, 1, 0);
		vkCmdEndRenderPass(cb);
		if (k) { submit(); begin(); }
		barrier(VK_ACCESS_SHADER_READ_BIT | COLOR);
		pass(off_fb, VK_ATTACHMENT_LOAD_OP_CLEAR, 0, 0, W, H);
		vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p_tex);
		vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, lay, 0, 1, &sets[cur], 0, NULL);
		quad(20, 20, W - 40, H - 40, 0, 0, 0, 0);
		vkCmdEndRenderPass(cb);
		read_back(off, k ? "sampled_next" : "sampled"); present();
	}

	/* so many triangles that the renders are split, with every load operation */
	for (int l = 0; tris && l < 3; l++) {
		static const char *names[] = { "split_load", "split_clear", "split_none" };
		acquire(); full(); barrier(COLOR);
		pass(fb[cur], l, 0, 0, W, H);
		if (l == VK_ATTACHMENT_LOAD_OP_DONT_CARE)
			quad(0, 0, W, H, 0.5f, 0.5f, 0.5f, 0);
		quad(20, 20, 300, 600, 1, 0, 0, 0);
		quad(0, 0, W, H, 0, 0, 1, tris);
		quad(1100, 200, 100, 100, 0, 1, 0, 0);
		vkCmdEndRenderPass(cb);
		read_back(img[cur], names[l]); present();
	}

	/* something without symmetry to look at: a red corner at the top left, a green bar at the bottom */
	for (int k = 0; k < (hold ? 4 : 1); k++) {
		acquire(); full(); barrier(COLOR);
		pass(fb[cur], VK_ATTACHMENT_LOAD_OP_LOAD, 0, 0, W, H);
		quad(0, 0, 300, 200, 1, 0, 0, 0);
		quad(200, 640, 700, 60, 0, 1, 0, 0);
		vkCmdEndRenderPass(cb); present();
	}
	wl_display_roundtrip(dpy);
	sleep(hold);
	CHECK(vkDeviceWaitIdle(dev));
	return 0;
}

// LD_PRELOAD helper for vkmark: how much GPU work is still queued when a scene stops counting frames?
// Prints frames presented, the time they took on the CPU side and how long the GPU then still needs.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <time.h>
#include <vulkan/vulkan.h>
#if defined(__GLIBC__)
__asm__(".symver dlsym,dlsym@GLIBC_2.17");
#endif
static double t0, tl; static unsigned n;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
VKAPI_ATTR VkResult VKAPI_CALL vkQueuePresentKHR(VkQueue q, const VkPresentInfoKHR *p)
{
	static PFN_vkQueuePresentKHR f; if (!f) f = (PFN_vkQueuePresentKHR)dlsym(RTLD_NEXT, "vkQueuePresentKHR");
	if (!n) t0 = now();
	VkResult r = f(q, p); n++; tl = now(); return r;
}
VKAPI_ATTR VkResult VKAPI_CALL vkDeviceWaitIdle(VkDevice d)
{
	static PFN_vkDeviceWaitIdle f; if (!f) f = (PFN_vkDeviceWaitIdle)dlsym(RTLD_NEXT, "vkDeviceWaitIdle");
	VkResult r = f(d);
	if (n > 20) { double e = now(); fprintf(stderr, "FPS-real: frames %u counted %.1f fps, GPU busy %.0f ms longer, really %.1f fps\n", n, n / (tl - t0), (e - tl) * 1e3, n / (e - t0)); }
	n = 0; return r;
}

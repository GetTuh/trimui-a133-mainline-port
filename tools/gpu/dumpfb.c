// Writes what the display engine reads right now to a file: the framebuffer of the first active plane, also if it's a buffer of
// a program (compositors draw themselves while a screenshot is taken, so those don't show it). Usage: dumpfb <card> <file>
#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>

int main(int argc, char **argv)
{
	int fd = open(argc > 1 ? argv[1] : "/dev/dri/card1", O_RDWR);
	struct drm_set_client_cap cc = { DRM_CLIENT_CAP_UNIVERSAL_PLANES, 1 };
	uint32_t ids[32];
	struct drm_mode_get_plane_res pr = { (uintptr_t)ids, 32 };
	ioctl(fd, DRM_IOCTL_SET_CLIENT_CAP, &cc);
	if (fd < 0 || argc < 3 || ioctl(fd, DRM_IOCTL_MODE_GETPLANERESOURCES, &pr)) { perror("planes"); return 1; }
	for (uint32_t i = 0; i < pr.count_planes; i++) {
		struct drm_mode_get_plane p = { .plane_id = ids[i] };
		if (ioctl(fd, DRM_IOCTL_MODE_GETPLANE, &p) || !p.fb_id)
			continue;
		struct drm_mode_fb_cmd2 fb = { .fb_id = p.fb_id };
		if (ioctl(fd, DRM_IOCTL_MODE_GETFB2, &fb)) { perror("GETFB2"); return 1; }
		struct drm_prime_handle ph = { .handle = fb.handles[0], .flags = O_CLOEXEC };
		if (ioctl(fd, DRM_IOCTL_PRIME_HANDLE_TO_FD, &ph)) { perror("export"); return 1; }
		size_t size = fb.offsets[0] + (size_t)fb.pitches[0] * fb.height;
		char *m = mmap(NULL, size, PROT_READ, MAP_SHARED, ph.fd, 0);
		if (m == MAP_FAILED) { perror("mmap"); return 1; }
		FILE *f = fopen(argv[2], "wb");
		fwrite(m + fb.offsets[0], 1, size - fb.offsets[0], f);
		fclose(f);
		printf("%ux%u pitch %u format %.4s\n", fb.width, fb.height, fb.pitches[0], (char *)&fb.pixel_format);
		return 0;
	}
	return 1;
}

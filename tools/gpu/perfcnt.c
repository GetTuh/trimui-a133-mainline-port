// GPU performance counters through /dev/mem. The GPU has to be powered (power/control = on).
//   perfcnt fixed <ms>                    always-on counters, as a share of the GPU clock cycles
//   perfcnt sweep <ms> [block]            every event bit of every group, one at a time
//   perfcnt get <ms> <block> <group> <mask> [...]   selected events
// The meaning of the event bits isn't documented, compare workloads that are known to differ.
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static const struct { const char *name; unsigned ctrl, sel, cnt; } blk[] = {
	{ "ta", 0x7600, 0x7608, 0x7650 }, { "rast", 0x7700, 0x7708, 0x7750 },
	{ "hub", 0x7800, 0x7808, 0x7850 }, { "tpu", 0x7900, 0x7908, 0x7950 },
	{ "usc", 0x8100, 0x8108, 0x8150 }, { "tornado", 0x8228, 0x8230, 0x8268 },
	{ "texas", 0x8290, 0x8298, 0x82d8 }, { "jones", 0x8330, 0x8338, 0x8368 },
	{ "blackpearl", 0x8400, 0x8408, 0x8448 }, { "pbe", 0x8478, 0x8480, 0x84b0 },
};
#define NB (sizeof(blk) / sizeof(blk[0]))
static const struct { const char *name; unsigned off; } fix[] = {
	{ "ta_cycle", 0x6020 }, { "3d_cycle", 0x6028 }, { "ta_or_3d_cycle", 0x6038 },
	{ "slc_read_stall", 0x60b8 }, { "slc_write_stall", 0x60c0 }, { "3d_spinup", 0x6220 },
	{ "3d_phase", 0x6010 }, { "ta_phase", 0x6008 },
};
#define NF (sizeof(fix) / sizeof(fix[0]))
#define HZ 696e6
static volatile uint32_t *r;

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static double measure(unsigned b, unsigned group, unsigned mask, int us)
{
	r[blk[b].sel / 4] = group << 16 | mask;
	r[blk[b].sel / 4 + 1] = 0;
	r[blk[b].ctrl / 4] = 0x1f;	/* enable + clear */
	r[blk[b].ctrl / 4] = 1;
	uint32_t c = r[blk[b].cnt / 4], cyc = r[0x6028 / 4];
	usleep(us);
	uint32_t d = r[blk[b].cnt / 4] - c, dc = r[0x6028 / 4] - cyc;
	return dc ? (double)d / dc : 0;
}

int main(int argc, char **argv)
{
	int fd = open("/dev/mem", O_RDWR | O_SYNC), us = argc > 2 ? (int)(atof(argv[2]) * 1000) : 100000;
	if (argc < 2 || fd < 0 || (r = mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0x01800000)) == MAP_FAILED) {
		perror("usage or /dev/mem"); return 1; }
	if (!strcmp(argv[1], "fixed")) {
		uint32_t a[NF], b[NF];
		double t = now();
		for (unsigned i = 0; i < NF; i++) a[i] = r[fix[i].off / 4];
		usleep(us);
		for (unsigned i = 0; i < NF; i++) b[i] = r[fix[i].off / 4];
		t = now() - t;
		for (unsigned i = 0; i < NF; i++)
			printf(i < NF - 2 ? "%s=%.1f%% " : "%s=%.0f/s ", fix[i].name, i < NF - 2 ? (uint32_t)(b[i] - a[i]) / (t * HZ) * 100 : (uint32_t)(b[i] - a[i]) / t);
		printf("\n");
	} else if (!strcmp(argv[1], "sweep")) {
		for (unsigned b = 0; b < NB; b++) {
			if (argc > 3 && strcmp(argv[3], blk[b].name)) continue;
			for (unsigned g = 0; g < 32; g++) for (unsigned i = 0; i < 16; i++) {
				double v = measure(b, g, 1u << i, us);
				if (v) printf("%s %u %u %.5f\n", blk[b].name, g, i, v);
			}
			r[blk[b].ctrl / 4] = 0;
		}
	} else for (int i = 3; i + 2 < argc; i += 3)
		for (unsigned b = 0; b < NB; b++) if (!strcmp(argv[i], blk[b].name)) {
			printf("%s.%s.%s=%.4f ", argv[i], argv[i + 1], argv[i + 2], measure(b, atoi(argv[i + 1]), strtoul(argv[i + 2], NULL, 0), us));
			r[blk[b].ctrl / 4] = 0;
		}
	return 0;
}

/* tsp-rumble <event device> <seconds> <strength 0-100>: runs a vibration motor (force feedback rumble) once */
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>

int main(int argc, char **argv)
{
	double s = argc == 4 ? atof(argv[2]) : 0;
	int p = argc == 4 ? atoi(argv[3]) : 0;

	if (s <= 0 || p <= 0) {
		fprintf(stderr, "usage: %s <event device> <seconds> <strength 0-100>\n", argv[0]);
		return 1;
	}
	if (s > 10)
		s = 10;
	if (p > 100)
		p = 100;

	int fd = open(argv[1], O_RDWR);
	struct ff_effect e = { .type = FF_RUMBLE, .id = -1, .replay.length = s * 1000,
			       .u.rumble = { 0xffff * p / 100, 0xffff * p / 100 } };

	if (fd < 0 || ioctl(fd, EVIOCSFF, &e) < 0) {
		perror(argv[1]);
		return 1;
	}

	struct input_event ev = { .type = EV_FF, .code = e.id, .value = 1 };

	if (write(fd, &ev, sizeof(ev)) != sizeof(ev)) {
		perror("play");
		return 1;
	}
	usleep(s * 1000000);	/* closing the device ends the effect */
	return 0;
}

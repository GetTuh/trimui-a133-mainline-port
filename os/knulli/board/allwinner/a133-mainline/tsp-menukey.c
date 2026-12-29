/* tsp-menukey <key code>...: presses these keys (together, on a virtual keyboard) when Menu is pressed and released alone.
 *
 * Menu is also the first half of combinations (Menu + Start, Menu + Volume), so nothing happens if any other button or key
 * is pressed meanwhile, on any device, or if it is held for longer than HOLD_MS. Buttons are only read, never taken away from
 * the game. Runs while a game runs, see tsp_menukey_hooks.sh.
 */
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define HOLD_MS 600
#define MAX_DEVICES 32
#define NAME "tsp-menukey"

static struct pollfd fds[MAX_DEVICES + 1]; /* 0: changes in /dev/input */

static void open_devices(void)
{
	struct dirent *e;
	DIR *dir;
	int n = 1;

	for (int i = 1; i <= MAX_DEVICES; i++) {
		if (fds[i].fd >= 0)
			close(fds[i].fd);
		fds[i] = (struct pollfd){ .fd = -1, .events = POLLIN };
	}

	dir = opendir("/dev/input");
	if (!dir)
		return;
	while ((e = readdir(dir)) && n <= MAX_DEVICES) {
		unsigned long types = 0;
		char path[300], name[64] = "";
		int fd;

		if (strncmp(e->d_name, "event", 5))
			continue;
		snprintf(path, sizeof(path), "/dev/input/%s", e->d_name);
		fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0)
			continue;
		ioctl(fd, EVIOCGBIT(0, sizeof(types)), &types);
		ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name);
		if (!(types & (1UL << EV_KEY)) || !strcmp(name, NAME)) {
			close(fd);
			continue;
		}
		/* Don't wake up for sticks and motion sensors: an empty mask means these events aren't delivered. */
		for (int t = EV_REL; t <= EV_MSC; t++) {
			unsigned char none[ABS_CNT / 8 + 1] = { 0 };
			struct input_mask mask = { .type = t, .codes_size = sizeof(none), .codes_ptr = (unsigned long)none };

			ioctl(fd, EVIOCSMASK, &mask);
		}
		fds[n++].fd = fd;
	}
	closedir(dir);
}

static void emit(int fd, int type, int code, int value)
{
	struct input_event ev = { .type = type, .code = code, .value = value };

	if (write(fd, &ev, sizeof(ev)) != sizeof(ev))
		exit(1);
}

int main(int argc, char **argv)
{
	struct uinput_setup setup = { .id = { .bustype = BUS_VIRTUAL }, .name = NAME };
	int ui = open("/dev/uinput", O_WRONLY | O_CLOEXEC);
	long long down = 0; /* when Menu was pressed, 0: not held or not alone */

	if (argc < 2 || ui < 0)
		return 1;
	ioctl(ui, UI_SET_EVBIT, EV_KEY);
	for (int i = 1; i < argc; i++)
		ioctl(ui, UI_SET_KEYBIT, atoi(argv[i]));
	if (ioctl(ui, UI_DEV_SETUP, &setup) || ioctl(ui, UI_DEV_CREATE))
		return 1;

	for (int i = 0; i <= MAX_DEVICES; i++)
		fds[i] = (struct pollfd){ .fd = -1, .events = POLLIN };
	fds[0].fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
	inotify_add_watch(fds[0].fd, "/dev/input", IN_CREATE | IN_DELETE | IN_ATTRIB);
	open_devices();

	while (poll(fds, MAX_DEVICES + 1, -1) >= 0) {
		int changed = 0;

		for (int i = 1; i <= MAX_DEVICES; i++) {
			struct input_event ev;
			ssize_t r;

			if (fds[i].fd < 0 || !fds[i].revents)
				continue;
			while ((r = read(fds[i].fd, &ev, sizeof(ev))) == sizeof(ev)) {
				long long now = ev.input_event_sec * 1000LL + ev.input_event_usec / 1000;

				if (ev.type != EV_KEY || ev.value == 2)
					continue;
				if (ev.code != BTN_MODE) {
					down = 0;
				} else if (ev.value) {
					down = now;
				} else if (down) {
					if (now - down <= HOLD_MS) {
						for (int k = 1; k < argc; k++) {
							emit(ui, EV_KEY, atoi(argv[k]), 1);
							emit(ui, EV_SYN, SYN_REPORT, 0);
							usleep(30000);
						}
						usleep(100000); /* longer than a slow frame */
						for (int k = argc - 1; k > 0; k--)
							emit(ui, EV_KEY, atoi(argv[k]), 0);
						emit(ui, EV_SYN, SYN_REPORT, 0);
					}
					down = 0;
				}
			}
			if (fds[i].revents & (POLLERR | POLLHUP))
				changed = 1;
		}
		if (fds[0].revents) {
			char buf[4096];

			while (read(fds[0].fd, buf, sizeof(buf)) > 0)
				;
			usleep(200000); /* udev sets the permissions */
			changed = 1;
		}
		if (changed) {
			open_devices();
			down = 0;
		}
	}
	return 1;
}

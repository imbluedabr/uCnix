#pragma once

#include <stdint.h>
#define IOCTL_FBDEV_DRAW 0
#define IOCTL_FBDEV_INFO 1
#define IOCTL_FBDEV_SETMODE 2
#define FBDEV_RGB111 0


struct fbdev_info {
	uint16_t width;
	uint16_t height;
	uint8_t stride;
	uint8_t type;
};

struct fbdev_mode {
	uint16_t width;
	uint16_t height;
};



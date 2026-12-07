#include <kernel/device.h>
#include <kernel/majors.h>
#include <kernel/interrupt.h>
#include <drivers/hub75.h>
#include <fs/vfs.h>
#include <lib/kmalloc.h>
#include <stdint.h>
#include <uapi/sys/gpio.h>
#include <uapi/sys/fbdev.h>
#include <uapi/sys/errno.h>

struct device_driver  hub75_driver = {
	.probe = &hub75_probe,
	.name = "hub75-",
	.bus_accept = BUS_GPIO
};

static const struct dev_ops hub75_ops = {
	.ioctl = hub75_ioctl
};

void hub75_init()
{
	register_driver(HUB75_MAJOR, &hub75_driver);
}

__attribute__((optimize("O3"))) struct device* hub75_probe(struct bus_device* parent, const void* descriptor)
{
	struct hub75_device* dev = (struct hub75_device*) kzalloc(sizeof(struct hub75_device));
	dev->base.ops = (struct dev_ops*) &hub75_ops;
	dev->x_size = 128;
	dev->y_size = 64;
	dev->scan_size = 32;

	parent->bus_ops->gpio_range_claim(parent, 0x3FFF, GPIO_PINMODE_OUTPUT);
	
	return &dev->base;
}

#define PIN_OE (1 << 7)
#define PIN_CLK (1 << 6)
#define PIN_LAT (1 << 5)
#define ADDR_MASK 0x1F
#define RGB1(X) ((X & 0x7) << 8)
#define RGB2(X) ((X & 0x7) << 11)

static inline void draw(struct hub75_device* dev, const void* buff)
{
	struct bus_device* bus = dev->base.parent;
	const uint8_t* framebuffer = (const uint8_t*) buff; //uint8_t framebuffer[y*3][x/8] 3 bitplanes for red, green and blue
	
	const uint8_t stride = dev->x_size/8;
	const uint16_t planeSize = stride*dev->y_size;


	int irq = disable_interrupts();
	
	for (int k = 0; k < dev->scan_size; k++) {

		bus->bus_ops->gpio_range_write(bus, PIN_OE | ADDR_MASK, PIN_OE | k);
		
		for (int i_hi = 0; i_hi < stride; i_hi++) {
			uint16_t index1 = k*stride + i_hi; //upper half of the screen
			uint16_t index2 = (k+dev->scan_size)*stride + i_hi; //lower half of the screen
			uint8_t rbits1 = framebuffer[index1];
			uint8_t gbits1 = framebuffer[index1 + planeSize];
			uint8_t bbits1 = framebuffer[index1 + planeSize*2];
			uint8_t rbits2 = framebuffer[index2];
			uint8_t gbits2 = framebuffer[index2 + planeSize];
			uint8_t bbits2 = framebuffer[index2 + planeSize*2];

			for (int i_lo = 0; i_lo < 8; i_lo++) {
				uint8_t bitmask = 1 << i_lo;
				uint8_t rgb1 = (!!(rbits1 & bitmask)) | (!!(gbits1 & bitmask) << 1) | (!!(bbits1 & bitmask) << 2);
				uint8_t rgb2 = (!!(rbits2 & bitmask)) | (!!(gbits2 & bitmask) << 1) | (!!(bbits2 & bitmask) << 2);
				bus->bus_ops->gpio_range_write(bus, PIN_CLK | RGB1(0x7) | RGB2(0x7), PIN_CLK | RGB1(rgb1) | RGB2(rgb2));
				bus->bus_ops->gpio_range_write(bus, PIN_CLK, 0);
			}
		}
		bus->bus_ops->gpio_range_write(bus, PIN_LAT, PIN_LAT);
		bus->bus_ops->gpio_range_write(bus, PIN_LAT, 0);

		bus->bus_ops->gpio_range_write(bus, PIN_OE, 0);

		for (volatile int i = 0; i < 500; i++);
	}
	
	enable_interrupts(irq);
}

int hub75_ioctl(struct file* f, int cmd, void* arg)
{
	struct hub75_device* dev = (struct hub75_device*) f->i->devfs.dev;

	if (cmd == IOCTL_FBDEV_DRAW) {
		draw(dev, arg);
	} else if (cmd == IOCTL_FBDEV_INFO) {
		struct fbdev_info* info = arg;
		info->width = dev->x_size;
		info->height = dev->y_size;
		info->stride = dev->x_size/8;
		info->type = FBDEV_RGB111;
	} else if (cmd == IOCTL_FBDEV_SETMODE) {
		struct fbdev_mode* mode = arg;
		dev->x_size = mode->width;
		dev->y_size = mode->height;
	} else {
		return -ENOSYS;
	}
	return 0;
}


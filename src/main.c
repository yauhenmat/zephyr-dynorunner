/* SPDX-License-Identifier: Apache-2.0 */

#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

LOG_MODULE_REGISTER(dynorunner, LOG_LEVEL_INF);

#define DISPLAY_NODE DT_CHOSEN(zephyr_display)
#define FONT_FIRST_CHAR 32
#define FONT_LAST_CHAR 'k'

static uint8_t display_font[FONT_LAST_CHAR - FONT_FIRST_CHAR + 1][16];

static const uint8_t display_font_rows[FONT_LAST_CHAR - FONT_FIRST_CHAR + 1][7] = {
	['A' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11},
	['D' - FONT_FIRST_CHAR] = {0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e},
	['E' - FONT_FIRST_CHAR] = {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f},
	['I' - FONT_FIRST_CHAR] = {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1f},
	['L' - FONT_FIRST_CHAR] = {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f},
	['N' - FONT_FIRST_CHAR] = {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},
	['O' - FONT_FIRST_CHAR] = {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
	['R' - FONT_FIRST_CHAR] = {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11},
	['S' - FONT_FIRST_CHAR] = {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e},
	['T' - FONT_FIRST_CHAR] = {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
	['U' - FONT_FIRST_CHAR] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
};

FONT_ENTRY_DEFINE(dynorunner_font, 8, 16, CFB_FONT_MONO_VPACKED, display_font,
		  FONT_FIRST_CHAR, FONT_LAST_CHAR);

static void init_display_font(void)
{
	for (size_t character = 0; character < ARRAY_SIZE(display_font_rows); character++) {
		for (size_t row = 0; row < ARRAY_SIZE(display_font_rows[character]); row++) {
			for (size_t column = 0; column < 5; column++) {
				if ((display_font_rows[character][row] & BIT(4 - column)) == 0) {
					continue;
				}

				const size_t x = column + 1;
				const size_t y = row * 2 + 1;

				for (size_t duplicate = 0; duplicate < 2; duplicate++) {
					const size_t pixel_y = y + duplicate;

					display_font[character][x * 2 + pixel_y / 8] |=
						BIT(pixel_y % 8);
				}
			}
		}
	}
}

int main(void)
{
	const struct device *display = DEVICE_DT_GET(DISPLAY_NODE);
	int ret;

	if (!device_is_ready(display)) {
		LOG_ERR("Display device is not ready");
		return -ENODEV;
	}

	ret = display_set_pixel_format(display, PIXEL_FORMAT_MONO10);
	if (ret < 0) {
		ret = display_set_pixel_format(display, PIXEL_FORMAT_MONO01);
		if (ret < 0) {
			LOG_ERR("Failed to set display pixel format: %d", ret);
			return ret;
		}
	}

	ret = cfb_framebuffer_init(display);
	if (ret < 0) {
		LOG_ERR("Failed to initialize character framebuffer: %d", ret);
		return ret;
	}

	ret = display_blanking_off(display);
	if (ret < 0) {
		LOG_ERR("Failed to enable display: %d", ret);
		return ret;
	}

	init_display_font();
	cfb_framebuffer_clear(display, true);
	ret = cfb_print(display, "DINO RUNNER", 0, 0);
	if (ret < 0) {
		LOG_ERR("Failed to draw title: %d", ret);
		return ret;
	}
	ret = cfb_print(display, "OLED TEST", 0, 24);
	if (ret < 0) {
		LOG_ERR("Failed to draw status: %d", ret);
		return ret;
	}
	ret = cfb_framebuffer_finalize(display);
	if (ret < 0) {
		LOG_ERR("Failed to update display: %d", ret);
		return ret;
	}

	LOG_INF("SSD1306 smoke test complete");
	while (true) {
		k_sleep(K_SECONDS(1));
	}

	return 0;
}
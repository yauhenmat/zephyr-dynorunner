#ifndef ZEPHYR_DINORUNNER_GAME_RENDERER_H_
#define ZEPHYR_DINORUNNER_GAME_RENDERER_H_

#include <stdbool.h>
#include <zephyr/device.h>

#include "dinorunner.h"

struct game_renderer {
	const struct device *display;
	unsigned int logical_height;
	bool inverted;
};

unsigned char game_renderer_clear_canvas(void *user_data);
unsigned char game_renderer_draw(enum dinorunner_sprite_e sprite, const struct pos_s *pos,
				 unsigned char opacity, void *user_data);
int game_renderer_present(struct game_renderer *renderer, bool inverted);

#endif
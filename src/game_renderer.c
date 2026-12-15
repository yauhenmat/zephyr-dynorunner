/* SPDX-License-Identifier: GPL-3.0-or-later */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/display/cfb.h>
#include <zephyr/sys/util.h>

#include "game_renderer.h"
#include "sprite_atlas_data.h"

#define DINORUNNER_REFERENCE_HEIGHT 150

struct sprite_region {
	uint16_t x;
	uint16_t y;
	uint16_t width;
	uint16_t height;
};

#define SET_REGION(region, left, top, sprite_width, sprite_height) \
	do { \
		(region)->x = (left); \
		(region)->y = (top); \
		(region)->width = (sprite_width); \
		(region)->height = (sprite_height); \
	} while (0)

static bool get_sprite_region(enum dinorunner_sprite_e sprite, struct sprite_region *region)
{
	static const uint8_t moon_offsets[] = {140, 120, 100, 60, 40, 20, 0};

	if (sprite >= DINORUNNER_SPRITE_0 && sprite <= DINORUNNER_SPRITE_9) {
		SET_REGION(region, 654 + 10 * (sprite - DINORUNNER_SPRITE_0), 2, 10, 13);
		return true;
	}
	if (sprite >= DINORUNNER_SPRITE_MOON1 && sprite <= DINORUNNER_SPRITE_MOON7) {
		unsigned int phase = sprite - DINORUNNER_SPRITE_MOON1;
		SET_REGION(region, 484 + moon_offsets[phase], 2,
			   (sprite == DINORUNNER_SPRITE_MOON4) ? 40 : 20, 40);
		return true;
	}
	if (sprite >= DINORUNNER_SPRITE_STAR1 && sprite <= DINORUNNER_SPRITE_STAR3) {
		SET_REGION(region, 645, 2 + 9 * (sprite - DINORUNNER_SPRITE_STAR1), 8, 9);
		return true;
	}

	switch (sprite) {
	case DINORUNNER_SPRITE_CACTUSLARGE1:
		SET_REGION(region, 332, 2, 25, 50);
		break;
	case DINORUNNER_SPRITE_CACTUSLARGE2:
		SET_REGION(region, 357, 2, 50, 50);
		break;
	case DINORUNNER_SPRITE_CACTUSLARGE3:
		SET_REGION(region, 407, 2, 75, 50);
		break;
	case DINORUNNER_SPRITE_CACTUSSMALL1:
		SET_REGION(region, 228, 2, 17, 35);
		break;
	case DINORUNNER_SPRITE_CACTUSSMALL2:
		SET_REGION(region, 245, 2, 34, 35);
		break;
	case DINORUNNER_SPRITE_CACTUSSMALL3:
		SET_REGION(region, 279, 2, 51, 35);
		break;
	case DINORUNNER_SPRITE_PTERODACTYL1:
	case DINORUNNER_SPRITE_PTERODACTYL3:
		SET_REGION(region, 134, 2, 46, 40);
		break;
	case DINORUNNER_SPRITE_PTERODACTYL2:
		SET_REGION(region, 180, 2, 46, 40);
		break;
	case DINORUNNER_SPRITE_CLOUD:
		SET_REGION(region, 86, 2, 46, 14);
		break;
	case DINORUNNER_SPRITE_HORIZON1:
		SET_REGION(region, 2, 54, 600, 12);
		break;
	case DINORUNNER_SPRITE_HORIZON2:
		SET_REGION(region, 602, 54, 600, 12);
		break;
	case DINORUNNER_SPRITE_RESTART:
		SET_REGION(region, 2, 2, 36, 32);
		break;
	case DINORUNNER_SPRITE_TEXT:
		SET_REGION(region, 655, 2, 191, 11);
		break;
	case DINORUNNER_SPRITE_TREX_STANDING1:
		SET_REGION(region, 848, 2, 44, 47);
		break;
	case DINORUNNER_SPRITE_TREX_STANDING2:
		SET_REGION(region, 892, 2, 44, 47);
		break;
	case DINORUNNER_SPRITE_TREX_RUNNING1:
		SET_REGION(region, 936, 2, 44, 47);
		break;
	case DINORUNNER_SPRITE_TREX_RUNNING2:
		SET_REGION(region, 980, 2, 44, 47);
		break;
	case DINORUNNER_SPRITE_TREX_CRASHED:
		SET_REGION(region, 1068, 2, 44, 47);
		break;
	case DINORUNNER_SPRITE_TREX_DUCKING1:
		SET_REGION(region, 1112, 2, 59, 47);
		break;
	case DINORUNNER_SPRITE_TREX_DUCKING2:
		SET_REGION(region, 1171, 2, 59, 47);
		break;
	case DINORUNNER_SPRITE_TREX_JUMPING:
		SET_REGION(region, 848, 2, 44, 47);
		break;
	case DINORUNNER_SPRITE_HI:
		SET_REGION(region, 754, 2, 20, 13);
		break;
	case DINORUNNER_SPRITE_GAMEOVER:
		SET_REGION(region, 654, 15, 191, 11);
		break;
	default:
		return false;
	}

	return true;
}

static bool atlas_pixel_is_set(unsigned int x, unsigned int y)
{
	if (x >= DINORUNNER_ATLAS_WIDTH || y >= DINORUNNER_ATLAS_HEIGHT) {
		return false;
	}

	unsigned int byte_index = y * DINORUNNER_ATLAS_STRIDE + x / 8;
	return (dinorunner_atlas_bits[byte_index] & BIT(7 - (x % 8))) != 0;
}

static bool is_score_digit(enum dinorunner_sprite_e sprite)
{
	return sprite >= DINORUNNER_SPRITE_0 && sprite <= DINORUNNER_SPRITE_9;
}

static int score_digit_display_x(int logical_x)
{
	if (logical_x >= 194) {
		return 78 + logical_x - 194;
	}

	return 24 + logical_x - 134;
}

unsigned char game_renderer_clear_canvas(void *user_data)
{
	struct game_renderer *renderer = user_data;

	if (renderer == NULL || renderer->display == NULL) {
		return 0;
	}

	return cfb_framebuffer_clear(renderer->display, false) == 0;
}

unsigned char game_renderer_draw(enum dinorunner_sprite_e sprite, const struct pos_s *pos,
				 unsigned char opacity, void *user_data)
{
	struct game_renderer *renderer = user_data;
	struct sprite_region region;

	if (renderer == NULL || renderer->display == NULL || pos == NULL ||
	    !get_sprite_region(sprite, &region)) {
		return 0;
	}

	bool score_digit = is_score_digit(sprite);
	unsigned int sample_step_x = (score_digit || sprite == DINORUNNER_SPRITE_HI) ? 1 : 2;
	unsigned int sample_step_y = sample_step_x;
	if (sprite == DINORUNNER_SPRITE_GAMEOVER) {
		sample_step_y = 1;
	}
	int origin_x = pos->x / 2;
	int logical_y = pos->y;
	if (sprite == DINORUNNER_SPRITE_PTERODACTYL1 ||
	    sprite == DINORUNNER_SPRITE_PTERODACTYL2 ||
	    sprite == DINORUNNER_SPRITE_PTERODACTYL3) {
		logical_y -= DINORUNNER_REFERENCE_HEIGHT - (int)renderer->logical_height;
	}
	int origin_y = logical_y / 2;
	if (score_digit) {
		origin_x = score_digit_display_x(pos->x);
	} else if (sprite == DINORUNNER_SPRITE_HI) {
		origin_x = 0;
	}
	if (sprite == DINORUNNER_SPRITE_HORIZON1 || sprite == DINORUNNER_SPRITE_HORIZON2) {
		origin_y -= (region.height + 1) / 2;
	}

	for (unsigned int y = 0; y < region.height; y += sample_step_y) {
		for (unsigned int x = 0; x < region.width; x += sample_step_x) {
			bool pixel_is_set = false;

			for (unsigned int sub_y = 0;
			     sub_y < sample_step_y && y + sub_y < region.height; sub_y++) {
				for (unsigned int sub_x = 0;
				     sub_x < sample_step_x && x + sub_x < region.width;
				     sub_x++) {
					pixel_is_set |= atlas_pixel_is_set(region.x + x + sub_x,
								   region.y + y + sub_y);
				}
			}

			if (!pixel_is_set) {
				continue;
			}
			if (opacity < UINT8_MAX &&
			    ((origin_x + (int)(x / sample_step_x) + origin_y +
			      (int)(y / sample_step_y)) & 0xff) >= opacity) {
				continue;
			}

			struct cfb_position point = {
				.x = origin_x + (int)(x / sample_step_x),
				.y = origin_y + (int)(y / sample_step_y),
			};
			cfb_draw_point(renderer->display, &point);
		}
	}

	return 1;
}

int game_renderer_present(struct game_renderer *renderer, bool inverted)
{
	if (renderer == NULL || renderer->display == NULL) {
		return -EINVAL;
	}
	if (renderer->inverted != inverted) {
		int ret = cfb_framebuffer_invert(renderer->display);
		if (ret < 0) {
			return ret;
		}
		renderer->inverted = inverted;
	}

	return cfb_framebuffer_finalize(renderer->display);
}
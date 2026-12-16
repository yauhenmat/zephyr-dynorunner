/* SPDX-License-Identifier: GPL-3.0-or-later */

#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/kvss/nvs.h>
#include <zephyr/logging/log.h>
#include <zephyr/storage/flash_map.h>

#include <hal/nrf_gpio.h>
#include <nrfx_pwm.h>

#include "dinorunner.h"
#include "game_renderer.h"
#include "sound_samples.h"

LOG_MODULE_REGISTER(dynorunner, LOG_LEVEL_INF);

#define DISPLAY_NODE DT_CHOSEN(zephyr_display)
#define BUTTON_NODE DT_ALIAS(sw0)
#define BUTTON_DEBOUNCE_MS 30
#define GAME_FRAME_INTERVAL_MS 40
#define HIGHSCORE_NVS_ID 1
#define BUZZER_PWM_TOP_VALUE 726

static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(BUTTON_NODE, gpios);
static nrfx_pwm_t buzzer_pwm = NRFX_PWM_INSTANCE(NRF_PWM0);

struct app_context {
	struct game_renderer renderer;
	struct nvs_fs nvs;
	nrf_pwm_values_common_t sound_buffer[SOUND_MAX_SAMPLE_COUNT];
};

static struct dinorunner_s game;
static struct app_context app;

static int init_sound_player(void)
{
	nrfx_pwm_config_t config = NRFX_PWM_DEFAULT_CONFIG(
		NRF_GPIO_PIN_MAP(1, 5), NRF_PWM_PIN_NOT_CONNECTED,
		NRF_PWM_PIN_NOT_CONNECTED, NRF_PWM_PIN_NOT_CONNECTED);

	config.base_clock = NRF_PWM_CLK_16MHz;
	config.top_value = BUZZER_PWM_TOP_VALUE;
	config.load_mode = NRF_PWM_LOAD_COMMON;
	config.step_mode = NRF_PWM_STEP_AUTO;

	return nrfx_pwm_init(&buzzer_pwm, &config, NULL, NULL);
}

static int init_highscore_storage(struct app_context *context)
{
	struct flash_pages_info page_info;
	int ret;

	context->nvs.flash_device = PARTITION_DEVICE(storage_partition);
	if (!device_is_ready(context->nvs.flash_device)) {
		return -ENODEV;
	}

	context->nvs.offset = PARTITION_OFFSET(storage_partition);
	ret = flash_get_page_info_by_offs(context->nvs.flash_device, context->nvs.offset,
					 &page_info);
	if (ret < 0) {
		return ret;
	}
	if (page_info.size == 0) {
		return -EINVAL;
	}

	context->nvs.sector_size = page_info.size;
	context->nvs.sector_count = PARTITION_SIZE(storage_partition) / page_info.size;
	if (context->nvs.sector_count < 2) {
		return -EINVAL;
	}

	return nvs_mount(&context->nvs);
}

static unsigned long game_get_timestamp(void *user_data)
{
	(void)user_data;
	return k_uptime_get_32();
}

static unsigned char game_clear_canvas(void *user_data)
{
	struct app_context *context = user_data;

	return game_renderer_clear_canvas(&context->renderer);
}

static unsigned char game_draw(enum dinorunner_sprite_e sprite, const struct pos_s *pos,
			       unsigned char opacity, void *user_data)
{
	struct app_context *context = user_data;

	return game_renderer_draw(sprite, pos, opacity, &context->renderer);
}

static unsigned char game_read_highscore(unsigned long *high_score, void *user_data)
{
	struct app_context *context = user_data;
	uint32_t stored_score;
	ssize_t ret;

	if (context == NULL || high_score == NULL) {
		return 0;
	}

	ret = nvs_read(&context->nvs, HIGHSCORE_NVS_ID, &stored_score, sizeof(stored_score));
	if (ret == sizeof(stored_score)) {
		*high_score = stored_score;
		return 1;
	}
	if (ret == -ENOENT) {
		*high_score = 0;
		return 0;
	}

	*high_score = 0;
	LOG_ERR("Failed to read high score from NVS: %d", (int)ret);
	return 0;
}

static unsigned char game_write_highscore(unsigned long high_score, void *user_data)
{
	struct app_context *context = user_data;
	uint32_t stored_score;
	ssize_t ret;

	if (context == NULL || high_score > UINT32_MAX) {
		return 0;
	}

	stored_score = (uint32_t)high_score;
	ret = nvs_write(&context->nvs, HIGHSCORE_NVS_ID, &stored_score, sizeof(stored_score));
	if (ret == sizeof(stored_score) || ret == 0) {
		return 1;
	}

	LOG_ERR("Failed to write high score to NVS: %d", (int)ret);
	return 0;
}

static unsigned char game_play_sound(enum dinorunner_sound_e sound, void *user_data)
{
	struct app_context *context = user_data;
	const uint8_t *samples;
	size_t sample_count;

	if (context == NULL) {
		return 0;
	}

	switch (sound) {
	case DINORUNNER_SOUND_BUTTON_PRESS:
		samples = sound_jump_samples;
		sample_count = SOUND_JUMP_SAMPLE_COUNT;
		break;
	case DINORUNNER_SOUND_SCORE:
		samples = sound_score_samples;
		sample_count = SOUND_SCORE_SAMPLE_COUNT;
		break;
	case DINORUNNER_SOUND_HIT:
		samples = sound_hit_samples;
		sample_count = SOUND_HIT_SAMPLE_COUNT;
		break;
	default:
		return 0;
	}

	if (sample_count > ARRAY_SIZE(context->sound_buffer) || sample_count > UINT16_MAX) {
		return 0;
	}

	(void)nrfx_pwm_stop(&buzzer_pwm, true);
	for (size_t index = 0; index < sample_count; index++) {
		context->sound_buffer[index] =
			(uint16_t)((uint32_t)samples[index] * BUZZER_PWM_TOP_VALUE / UINT8_MAX);
	}

	nrf_pwm_sequence_t sequence = {
		.values.p_common = context->sound_buffer,
		.length = (uint16_t)sample_count,
		.repeats = 0,
		.end_delay = 0,
	};
	nrfx_pwm_simple_playback(&buzzer_pwm, &sequence, 1, NRFX_PWM_FLAG_STOP);

	return 1;
}

static const struct dinorunner_callbacks_s game_callbacks = {
	.gettimestamp = game_get_timestamp,
	.clearcanvas = game_clear_canvas,
	.draw = game_draw,
	.playsound = game_play_sound,
	.readhighscore = game_read_highscore,
	.writehighscore = game_write_highscore,
};

int main(void)
{
	const struct device *display = DEVICE_DT_GET(DISPLAY_NODE);
	const struct dimension_s game_dimension = {.width = 256, .height = 128};
	struct version_s game_version;
	int64_t candidate_since;
	int64_t next_frame;
	bool button_pressed;
	bool candidate_pressed;
	int ret;

	if (!device_is_ready(display)) {
		LOG_ERR("Display device is not ready");
		return -ENODEV;
	}

	if (!gpio_is_ready_dt(&button)) {
		LOG_ERR("Button GPIO device is not ready");
		return -ENODEV;
	}

	ret = gpio_pin_configure_dt(&button, GPIO_INPUT);
	if (ret < 0) {
		LOG_ERR("Failed to configure button GPIO: %d", ret);
		return ret;
	}

	ret = init_sound_player();
	if (ret < 0) {
		LOG_ERR("Failed to initialize nrfx PWM: %d", ret);
		return ret;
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

	app.renderer.display = display;
	app.renderer.logical_height = game_dimension.height;
	cfb_framebuffer_clear(display, false);
	ret = init_highscore_storage(&app);
	if (ret < 0) {
		LOG_ERR("Failed to initialize high-score storage: %d", ret);
		return ret;
	}

	if (!dinorunner_getversion(&game_version)) {
		LOG_ERR("Failed to read Dinorunner engine version");
		return -EINVAL;
	}
	LOG_INF("Dinorunner engine v%u.%u.%u", game_version.major,
		game_version.minor, game_version.patch);
	dinorunner_seed((unsigned short)k_uptime_get_32());
	if (!dinorunner_init(&game, &game_dimension, &game_callbacks, &app)) {
		LOG_ERR("Failed to initialize Dinorunner engine");
		return -EINVAL;
	}

	ret = game_renderer_present(&app.renderer, true);
	if (ret < 0) {
		LOG_ERR("Failed to present initial game frame: %d", ret);
		return ret;
	}

	ret = gpio_pin_get_dt(&button);
	if (ret < 0) {
		LOG_ERR("Failed to read button GPIO: %d", ret);
		return ret;
	}
	button_pressed = ret != 0;
	candidate_pressed = button_pressed;
	candidate_since = k_uptime_get();
	next_frame = candidate_since;

	while (true) {
		ret = gpio_pin_get_dt(&button);
		if (ret < 0) {
			LOG_ERR("Failed to read button GPIO: %d", ret);
			return ret;
		}

		bool raw_pressed = ret != 0;
		int64_t now = k_uptime_get();

		if (raw_pressed != candidate_pressed) {
			candidate_pressed = raw_pressed;
			candidate_since = now;
		} else if (candidate_pressed != button_pressed &&
			   now - candidate_since >= BUTTON_DEBOUNCE_MS) {
			button_pressed = candidate_pressed;
			if (button_pressed) {
				dinorunner_onkeyup(&game);
			} else {
				dinorunner_onkeynone(&game);
			}
		}

		if (now >= next_frame) {
			unsigned char night_mode;

			if (!dinorunner_update(&game)) {
				LOG_ERR("Dinorunner update failed");
				return -EIO;
			}
			if (!dinorunner_isinverted(&game, &night_mode)) {
				LOG_ERR("Failed to read game night-mode state");
				return -EIO;
			}

			ret = game_renderer_present(&app.renderer, night_mode == 0);
			if (ret < 0) {
				LOG_ERR("Failed to present game frame: %d", ret);
				return ret;
			}
			next_frame = now + GAME_FRAME_INTERVAL_MS;
		}

		k_msleep(5);
	}

	return 0;
}
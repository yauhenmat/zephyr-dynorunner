# Zephyr Dino Runner

Chrome Dino Runner on the nRF5340 DK with a 128x64 SSD1306 OLED.
The game engine and sprite assets are based on [AKJ7/dinorunner](https://github.com/AKJ7/dinorunner).

## Hardware

- nRF5340 DK application core
- SSD1306 I2C display at address `0x3c` on the Arduino I2C header
- On-board `SW0` button; press to jump and release to end the jump
- Passive piezo buzzer driven through a BC817-40 transistor from PWM0 on P1.05

The engine uses a 256x128 logical canvas, rendered at half scale on the OLED.
Frames are presented at 25 FPS to accommodate full-frame I2C updates.
High scores are persisted in the DK's existing NVS storage partition.

## Build and Flash

Initialize the pinned game-engine submodule after cloning:

```sh
git submodule update --init --recursive
```

Build and flash from this directory:

```sh
west build -b nrf5340dk/nrf5340/cpuapp -d build .
west flash -d build
```

## Sprite Atlas

The renderer uses the upstream sprite atlas, packed into a 1-bit C header.
Regenerate it after changing the engine version or atlas (requires Pillow):

```sh
python3 -m pip install Pillow
python3 tools/generate_sprite_atlas.py
```

Sound effects are downsampled from the upstream demo WAV files for PWM playback.
Regenerate their sample header with:

```sh
python3 tools/generate_sound_samples.py
```

The engine and sprite assets are GPL-3.0 licensed; see the pinned upstream
repository in `third_party/dinorunner`.
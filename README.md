# ESP32 Pong that teaches itself

An ESP32 learns to play Pong on a small OLED. It uses plain Q-learning with a 2.3 KB table, and all the training happens on the chip. One core trains while the other one shows the game.

![Three simulated screens side by side: untrained, after 5,000 training moves, and fully trained](docs/demo.gif)

*This is a simulation at roughly real speed, using the same game and agent code as the board.*

<!-- Video of the real board goes here. Edit this file on github.com and drag the .mp4 in: GitHub uploads it and adds a link that plays inline. -->

## How good does it get?

After 5,000 training moves it returns about 35 balls per game. After 200,000 it's around 350. For comparison, a paddle that stands still or moves randomly gets about 0.2.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/learning-curve-dark.svg">
  <img alt="Median hits per game: about 35 after 5,000 moves, 67 after 100,000, 347 after 200,000 and 359 from 500,000 moves onwards" src="docs/learning-curve-light.svg">
</picture>

Those are medians over 200 simulated runs. Training doesn't always work out: after 1 million moves, 2 of the 200 were still averaging under 300 hits.

I stop a game at 500 hits and start a new one, because a good agent can keep going for a very long time. A fully trained one reaches 500 in about half of its games, which takes around 20 minutes to watch.

## How it works

Before every move the agent looks at four things:

- how high the ball is relative to the paddle (16 steps of 4 px)
- whether the ball is in the near or far half
- whether it's moving left or right
- whether it's moving up, down or roughly level

That gives 192 possible situations. For each one the table stores a value for staying, moving up and moving down, and the agent picks the highest.

It gets +100 for hitting the ball and -100 for missing it. There is also a small penalty on every move that grows with the distance between the paddle and the ball, so it has something to learn from before its first hit.

Training starts with 90% random moves and drops to 1% after about 4,500. The game on the screen never plays random moves.

This is what it learns to do:

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/policy-dark.svg">
  <img alt="Best action by ball height relative to the paddle and vertical ball direction. The paddle moves towards the ball, but waits when the ball is already coming its way" src="docs/policy-light.svg">
</picture>

If the ball is slightly above the paddle but already on its way down, the paddle waits for it.

## Making it fit and run fast

| | |
|---|---|
| One training move | 368 instructions |
| Static RAM, including the Q-table | 27.3 KB (8%) |
| Lowest free heap | 299 KB |
| Screen data per frame | about 58 bytes (a full screen is 1,024) |
| Frame rate | 40 fps |

The instruction count and heap come from running the firmware in Espressif's ESP32 emulator. I calculated the screen data from the pixels that change. The board prints its own training speed, frame time and free heap over serial every 10 seconds.

Training runs on core 0 and the game on core 1, so the slow I²C screen never holds up learning. Both cores use the same table without a lock. Only the training task writes to it, and if the game reads a value that's one update old, it doesn't matter. The values are relaxed atomics, which the ESP32 compiler turns into ordinary inline loads and stores.

The random number generator makes a surprising difference to RAM. `std::mt19937` takes 2.5 KB, which is more than the whole Q-table. I use `std::minstd_rand`, which takes 4 bytes, and the agent learns just as well.

The display driver sends one box around everything that changed. With the paddle on the left and the ball somewhere else, that box gets wide, so I send the paddle first and the rest after it.

At full speed the agent goes through many millions of moves, and with a fixed learning rate some agents got good and then fell apart again, even after 30 million. Shrinking the learning rate over the first 2 million moves fixed that.

I also looked at storing the table as 16-bit integers. It would only save 1.1 KB, and the small updates late in training would get rounded away, so I kept floats.

## Hardware

- ESP32 DevKit V1
- 128×64 OLED with an SH1106 driver, I²C address `0x3C`

| OLED | ESP32 |
|---|---|
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| VCC | 3V3 |
| GND | GND |

## How to run

You need [PlatformIO](https://platformio.org/).

```sh
pio run -t upload      # firmware: learns from scratch
pio run -t uploadfs    # optional: start with the pretrained table instead
pio device monitor     # serial output
```

The table and high score are saved to flash about once a minute, so the board carries on where it left off after a restart. `uploadfs` overwrites both. To start from zero, run `pio run -t erase` and upload the firmware again.

If you want to watch it learn, set `MOVES_PER_BATCH` in `src/main.cpp` to 1. That limits training to 1,000 moves per second. At full speed it gets good too quickly to see.

Speeds, rewards, learning rate and the 500-hit limit are in [`GameConfig.hpp`](lib/pong-rl/GameConfig.hpp). If you change the game or the state bins, the pretrained table won't fit anymore and you need to train a new one (see below).

## Train and test on a PC

The game and agent are plain C++, so you don't need a board to try them. This runs the tests and trains 10 agents from scratch:

```sh
docker run --rm -v "$PWD":/repo -w /repo gcc:14 sh -c 'g++ -O2 -std=gnu++17 -Wall -Ilib/pong-rl test/test_pong.cpp lib/pong-rl/*.cpp -o /tmp/t && /tmp/t'
```

Add `data/qtable.bin` after the last `/tmp/t` to save the best agent as the new pretrained table.

## Code

`src/main.cpp` has the training task, the main loop, drawing and saving. The game (`Game`, `Ball`, `Paddle`) and the agent (`RLAgent`) are in `lib/pong-rl`. The tests are in `test/test_pong.cpp`.

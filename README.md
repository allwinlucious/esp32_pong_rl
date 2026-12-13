# ESP32 Pong that teaches itself

An ESP32 plays Pong on a small OLED and learns while it plays. There is no neural network and no PC involved: just Q-learning with a 2.3 KB table, updated on the chip after every move. One core trains at full speed while the other shows the game.

![Three simulated screens side by side: untrained, after 5,000 training moves, and fully trained](docs/demo.gif)

*Simulated at about real speed with the same game and agent code that runs on the board.*

<!-- Video of the real board goes here. Edit this file on github.com and drag the .mp4 in: GitHub uploads it and adds a link that plays inline. -->

## How well does it learn?

Starting from nothing, the typical run returns about 35 balls per game after **5,000 training moves** and about 350 after **200,000**. A paddle that never moves, or moves at random, manages about 0.2.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/learning-curve-dark.svg">
  <img alt="Median hits per game: about 35 after 5,000 moves, 67 after 100,000, 347 after 200,000 and 359 from 500,000 moves onwards" src="docs/learning-curve-light.svg">
</picture>

Out of 200 simulated runs, 198 averaged more than 300 hits after 1 million moves. A game ends at 500 hits and a new one starts. A fully trained agent gets there in about half of its games, and one such game takes about 20 minutes to watch.

## Built for a small chip

| | |
|---|---|
| One training move | 368 instructions |
| Q-table | 2.3 KB |
| Static RAM, Q-table included | 27.3 KB, 8% of what is available |
| Free heap at its lowest | 299 KB |
| Sent to the screen per frame | about 58 bytes, a full screen is 1,024 |
| Screen refresh | every 25 ms (40 frames per second) |

Instructions and heap were measured by running the firmware in Espressif's ESP32 emulator, and screen data was calculated from the changed pixels. Real timings depend on the chip: the board prints its training moves per second, time per frame and lowest free heap every 10 seconds.

**CPU: each core has one job.** Core 0 only trains. Core 1 runs the game on the screen, so slow screen transfers never hold up learning.

**No lock between the cores.** Only the training task writes to the table, and the game may read a value that is one update old, which does no harm. The values are relaxed atomics, which compile to inline load and store instructions on the ESP32.

**RAM: a fixed-size table and tiny random generators.** The table is a `std::array`, so its size is known at compile time and it never touches the heap. Random numbers come from `std::minstd_rand`, which needs 4 bytes. The more common `std::mt19937` needs 2.5 KB, more than the whole Q-table, and the agent learns just as well without it.

**Screen: only send what changed.** I²C is slow and the display driver sends one box around all changes. Paddle and ball are usually far apart, so they are sent as two small boxes instead of one wide one.

**Flash: few writes, because it wears out.** The table is saved once a minute. The high score is saved only if it changed, at the end of a game or once a minute.

**Learning rate: it shrinks over the first 2 million moves.** At full speed the agent trains for many millions of moves. With a fixed learning rate, some agents got good and then collapsed again, even after 30 million moves.

**Why not 16-bit integers?** They would halve the table, but that saves only 1.1 KB, and rounding swallows the small updates late in training.

## How it works

Before each move, the agent looks up its situation in the table and picks the action with the highest value:

| What it sees | Steps |
|---|---|
| Ball height relative to the paddle | 16, each 4 px |
| Ball distance (near or far half) | 2 |
| Ball direction, left or right | 2 |
| Ball direction, up, level or down | 3 |

That makes 192 situations with 3 actions each (stay, up, down), so 576 numbers in total.

**Rewards:** +100 for a hit, −100 for a miss, and a small penalty on every move for each pixel between the paddle's centre and the ball.

**Exploration:** training starts with 90% random moves and drops to 1% after about 4,500 moves. The game on the screen never plays random moves, it shows the best the agent can do right now.

Here is what it ends up doing. It doesn't just chase the ball, it leads it: if the ball is slightly above the paddle but already moving down, the paddle waits.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/policy-dark.svg">
  <img alt="Best action by ball height relative to the paddle and vertical ball direction. The paddle moves towards the ball, but waits when the ball is already coming its way" src="docs/policy-light.svg">
</picture>

## Hardware

- ESP32 DevKit V1
- 128×64 OLED with an SH1106 driver, I²C address `0x3C`

| OLED | ESP32 |
|---|---|
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| VCC | 3V3 |
| GND | GND |

## Run it

You need [PlatformIO](https://platformio.org/).

```sh
pio run -t upload      # firmware: learns from scratch
pio run -t uploadfs    # optional: start with the pretrained table instead
pio device monitor     # serial output
```

The board saves its table and high score once a minute, and the high score also at the end of a game. It continues from there after a restart. `uploadfs` overwrites both. To start over from nothing, run `pio run -t erase` and upload the firmware again.

**To watch it learn,** set `MOVES_PER_BATCH` in `src/main.cpp` to 1. At full speed the agent gets good too quickly to see it happen; this slows training to at most 1,000 moves per second.

The settings are in [`GameConfig.hpp`](lib/pong-rl/GameConfig.hpp): speeds, rewards, learning rate and the 500-hit limit (`MAX_SCORE`). If you change the game or the state bins, the pretrained table no longer fits, so make a new one as shown below.

## Test and train without a board

The game and the agent are plain C++, so they also run on a PC. This runs the tests and trains 10 agents from scratch:

```sh
docker run --rm -v "$PWD":/repo -w /repo gcc:14 sh -c 'g++ -O2 -std=gnu++17 -Wall -Ilib/pong-rl test/test_pong.cpp lib/pong-rl/*.cpp -o /tmp/t && /tmp/t'
```

Add `data/qtable.bin` after the last `/tmp/t` to save the best agent as the new pretrained table.

## Code

| Path | What it is |
|---|---|
| `src/main.cpp` | Training task, main loop, drawing, saving and loading |
| `lib/pong-rl/Game`, `Ball`, `Paddle` | The game |
| `lib/pong-rl/RLAgent` | The Q-learning agent |
| `data/qtable.bin` | The pretrained table |
| `test/test_pong.cpp` | Tests and training on a PC |

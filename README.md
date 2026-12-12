# ESP32 Pong that teaches itself

An ESP32 plays Pong on a small OLED and learns while it plays. There is no neural network and no PC involved: just Q-learning with a 2.3 KB table, updated on the chip after every move.

![Three simulated screens side by side: untrained, after 2 minutes of learning, and with the pretrained table](docs/demo.gif)

*Simulated at about real speed with the same game and agent code that runs on the board.*

<!-- Video of the real board goes here. Edit this file on github.com and drag the .mp4 in: GitHub uploads it and adds a link that plays inline. -->

## How well does it learn?

Starting from nothing, the typical run returns about 20 balls per game after **1 minute** and about 350 after **1.5 hours**. A paddle that never moves, or moves at random, manages about 0.2.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/learning-curve-dark.svg">
  <img alt="Median hits per game: about 20 after 1 minute, 41 after 10 minutes, 226 after 1 hour and 360 after 2 hours" src="docs/learning-curve-light.svg">
</picture>

Progress is not smooth. Some runs take off after 20 minutes and others need well over an hour, and a good agent can get worse for a while before it recovers.

A game ends at 500 hits and a new one starts. Getting there takes a typical run 2.8 hours from scratch, or 1.5 hours with the pretrained table. The 500-hit game alone lasts about 20 minutes.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/time-to-500-dark.svg">
  <img alt="Share of runs that have reached 500 hits over time: half by 1.5 hours with the pretrained table, half by 2.8 hours from scratch" src="docs/time-to-500-light.svg">
</picture>

These numbers are simulated, assuming 27 ms per move (a 20 ms delay plus an estimate for drawing the screen). They have not been measured on a board yet.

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

**Exploration:** it starts with 90% random moves and drops to 1% within about 2 minutes.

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

The board saves its table once a minute and every new high score right away, and continues from there after a restart. `uploadfs` overwrites both. To start over from nothing, run `pio run -t erase` and upload the firmware again.

The settings are in [`GameConfig.hpp`](lib/pong-rl/GameConfig.hpp): speeds, rewards, learning rate and the 500-hit limit (`MAX_SCORE`). If you change the game or the state bins, the pretrained table no longer fits, so make a new one as shown below.

## Test and train without a board

The game and the agent are plain C++, so they also run on a PC. This runs the tests and trains 10 agents from scratch in a few seconds:

```sh
docker run --rm -v "$PWD":/repo -w /repo gcc:14 sh -c 'g++ -O2 -std=gnu++17 -Wall -Ilib/pong-rl test/test_pong.cpp lib/pong-rl/*.cpp -o /tmp/t && /tmp/t'
```

Add `data/qtable.bin` after the last `/tmp/t` to save the best agent as the new pretrained table.

## Code

| Path | What it is |
|---|---|
| `src/main.cpp` | Main loop, drawing, saving and loading |
| `lib/pong-rl/Game`, `Ball`, `Paddle` | The game |
| `lib/pong-rl/RLAgent` | The Q-learning agent |
| `data/qtable.bin` | The pretrained table |
| `test/test_pong.cpp` | Tests and training on a PC |

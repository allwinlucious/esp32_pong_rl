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

## Performance

| | Before | After | What changed |
|---|---|---|---|
| Training | tied to the screen, about 40 moves/s | not tied to the screen | own task on core 0, the game runs on core 1 |
| Instructions per training move | 2,217 | **368** | one table lookup per move instead of seven, a small random generator, sizes known at compile time, `-O2` |
| Static RAM | 32.7 KB | **27.3 KB** | now also includes the Q-table, which used to be on the heap |
| Lowest free heap | 293.0 KB | **299.3 KB** | no vectors, deque or extra save task |
| Data sent to the screen per frame | 129 bytes | **58 bytes** | paddle and ball are sent as two small areas instead of one big one |
| Frame time | 20 ms plus the work | steady 25 ms | `xTaskDelayUntil` instead of `delay` |
| High score writes to flash | one per hit | at game end, at most one per minute otherwise | |
| Flash | 368.1 KB | 373.9 KB | the price of `-O2` |

Instructions and heap were measured by running the firmware in Espressif's ESP32 emulator, and screen data was calculated from the changed pixels. Real timings depend on the chip: the board prints its moves per second, time per frame and lowest free heap every 10 seconds.

**The biggest RAM saving was the random numbers.** Three `std::mt19937` generators took 7.5 KB, more than three times the Q-table. `std::minstd_rand` needs 4 bytes and the agent learns just as well.

**The cores share the table without a lock.** Only the training task writes, and the game may read a value that is one update old, which does no harm. The values are relaxed atomics, which compile to inline load and store instructions on the ESP32.

**More training made a new problem visible.** With a fixed learning rate, some agents still collapsed after 30 million moves. The learning rate now shrinks over the first 2 million moves, which stops that.

**Tried and left out:** storing the table as 16-bit integers would save 1.1 KB, but rounding swallows the small updates late in training. Removing `<iostream>` saved nothing, because the linker had already dropped it.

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

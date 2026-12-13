# esp32_pong_rl

Tabular Q-learning on an ESP32. The board learns to play Pong from scratch, on-device, and shows the game on a 128×64 OLED while it trains. The Q-table takes 2.3 KB and a training move takes 368 instructions.

![Untrained agent, agent after 5,000 training moves, and fully trained agent](docs/demo.gif)

*Simulation of the same game and agent code that runs on the board. Left to right: untrained, 5,000 moves, fully trained.*

<!-- Video of the real board goes here. Edit this file on github.com and drag the .mp4 in: GitHub uploads it and adds a link that plays inline. -->

## Features

- Training and inference both run on the ESP32, with no PC or network connection
- Training on core 0, game and display on core 1, lock-free shared Q-table
- 27.3 KB of static RAM, including the Q-table
- Q-table and high score are stored in flash and survive a reset
- Game and agent are plain C++17 and also build on a PC

## Hardware

- ESP32 DevKit V1
- 128×64 I²C OLED with an SH1106 controller (address `0x3C`)

| OLED | ESP32 |
|---|---|
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| VCC | 3V3 |
| GND | GND |

## Getting started

Install [PlatformIO](https://platformio.org/), then build and flash:

```sh
git clone https://github.com/allwinlucious/esp32_pong_rl.git
cd esp32_pong_rl
pio run -t upload
pio device monitor
```

The agent starts with an untrained table and trains immediately. Training speed, frame time and minimum free heap are printed over serial every 10 seconds.

To start from the pretrained table in `data/` instead, also upload the filesystem image. This overwrites any table and high score saved on the board.

```sh
pio run -t uploadfs
```

To erase everything and train from scratch again, run `pio run -t erase` and flash the firmware.

> [!TIP]
> At full speed the agent improves too quickly to follow on the screen. Set `MOVES_PER_BATCH` to 1 in `src/main.cpp` to limit training to 1,000 moves per second.

## Results

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/learning-curve-dark.svg">
  <img alt="Hits per game against training moves" src="docs/learning-curve-light.svg">
</picture>

| Training moves | Hits per game |
|---:|---:|
| 5,000 | 35 |
| 100,000 | 67 |
| 200,000 | 347 |
| 500,000 | 359 |

Median of 200 simulated runs with different seeds. Games are capped at 500 hits (`MAX_SCORE`), and a fully trained agent reaches the cap in about half of them. A paddle that moves at random averages 0.2 hits.

After 1 million moves, 198 of the 200 runs averaged more than 300 hits.

## Design

### Agent

The state is discretized into 192 bins:

| Feature | Bins |
|---|---:|
| Ball y relative to the paddle | 16 |
| Ball x | 2 |
| Ball x velocity | 2 |
| Ball y velocity | 3 |

With three actions (stay, up, down) this gives a table of 576 floats. The reward is +100 for a hit and about -100 for a miss. Each move also costs the vertical distance between paddle and ball in pixels, which gives the agent a signal before its first hit.

Exploration is ε-greedy, with ε decaying from 0.9 to 0.01 over the first 4,500 moves. The learning rate decays from 0.05 to 0.001 over about 2 million moves. With a constant learning rate, some runs lost a good policy again even after 30 million moves.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/policy-dark.svg">
  <img alt="Learned action for each relative ball position and vertical direction" src="docs/policy-light.svg">
</picture>

The learned policy anticipates the ball: the paddle holds its position when the ball is slightly above it but already moving down.

### Concurrency

The training task is pinned to core 0 and plays its own instance of the game. The main loop on core 1 plays a second instance greedily at 40 fps, so I²C transfers never stall training.

Both cores access the Q-table without a lock. The training task is the only writer, and a value that is one update old is harmless to the reader. Entries are relaxed `std::atomic<float>`, which compile to inline loads and stores on the ESP32.

### Memory

The Q-table is a fixed-size array with static storage, and the training loop does not allocate. Random numbers come from `std::minstd_rand`, which has 4 bytes of state. `std::mt19937` has 2.5 KB, more than the Q-table itself, and the agent learns equally well without it.

| | |
|---|---:|
| Static RAM | 27.3 KB |
| Minimum free heap | 299 KB |
| Flash | 374 KB |

### Display

The OLED driver sends the bounding box of all changed pixels. The paddle is drawn and sent separately from the ball, which keeps both boxes small: about 58 bytes per frame, compared to 1,024 for the full framebuffer.

### Measurements

Instruction count and heap were measured with the firmware running in [Espressif's QEMU](https://github.com/espressif/qemu). Display traffic is calculated from the changed pixels.

## Configuration

Game and training parameters are in [`lib/pong-rl/GameConfig.hpp`](lib/pong-rl/GameConfig.hpp). Changing the game physics or the state bins invalidates the pretrained table.

## Testing

The tests run on a PC and include training 10 agents from scratch:

```sh
docker run --rm -v "$PWD":/repo -w /repo gcc:14 sh -c 'g++ -O2 -std=gnu++17 -Wall -Ilib/pong-rl test/test_pong.cpp lib/pong-rl/*.cpp -o /tmp/t && /tmp/t'
```

To export the best agent as the new pretrained table, pass `data/qtable.bin` as an argument to the last `/tmp/t`.

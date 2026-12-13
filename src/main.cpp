#include <Wire.h>
#include "SH1106Wire.h"
#include "GameConfig.hpp"
#include "Game.hpp"
#include "RLAgent.hpp"
#include <LittleFS.h>
#include <atomic>

// Core 0 trains the agent as fast as it can in its own game (trainTask).
// Core 1 shows a second game at a steady frame rate, played with whatever the agent knows right now (loop).

constexpr int FRAME_MS = 25;
constexpr int STATS_FRAMES = 10 * 1000 / FRAME_MS; // print stats every 10 s
constexpr int SAVE_FRAMES = 60 * 1000 / FRAME_MS;  // save every minute
constexpr int MOVES_PER_BATCH = 2000;              // training moves between two 1 ms pauses for the idle task

SH1106Wire display(0x3C, 21, 22); // I2C address, SDA, SCL

PongEnv game(esp_random());
Agent bot(esp_random());
std::atomic<uint32_t> trained_moves{0};

int highScore = 0;
int savedHighScore = 0;

bool saveFile(const char* filename, const void* data, size_t size)
{
    File file = LittleFS.open(filename, "w");
    if (!file) return false;

    size_t bytesWritten = file.write(static_cast<const uint8_t*>(data), size);
    file.close();

    return bytesWritten == size;
}

bool loadFile(const char* filename, void* data, size_t size)
{
    if (!LittleFS.exists(filename)) return false;
    File file = LittleFS.open(filename, "r");
    if (!file) return false;

    // another size means it was saved by a version with a different layout
    bool ok = file.size() == size && file.read(static_cast<uint8_t*>(data), size) == size;
    file.close();

    return ok;
}

void saveHighScore()
{
    if (highScore == savedHighScore) return;
    if (saveFile("/highscore.bin", &highScore, sizeof(highScore))) savedHighScore = highScore;
    else Serial.println("saving high score failed.");
}

void saveQTable()
{
    QTable Q;
    bot.getQTable(Q);
    Serial.println(saveFile("/qtable.bin", Q.data(), sizeof(Q)) ? "saved QTable." : "saving QTable failed.");
}

void trainTask(void*)
{
    PongEnv training(esp_random());
    int state = Agent::getIndex(training.getState());

    for (;;)
    {
        for (int i = 0; i < MOVES_PER_BATCH; i++)
        {
            int a = bot.chooseAction(state);
            auto [obs, reward, done] = training.step(static_cast<Action>(a));
            int next = Agent::getIndex(obs);
            bot.update(state, a, reward, next, done);
            if (done || training.getScore() >= MAX_SCORE)
            {
                training.reset();
                next = Agent::getIndex(training.getState());
            }
            state = next;
        }
        trained_moves += MOVES_PER_BATCH;
        vTaskDelay(1); // let the idle task run, otherwise the watchdog resets the board
    }
}

void setup()
{
    Serial.begin(115200);
    display.init();
    display.flipScreenVertically(); //pin side of OLED is up

    if (!LittleFS.begin(true)) // true: format if there is no filesystem yet
    {
        Serial.println("Failed to mount LittleFS, nothing will be saved");
    }

    if (loadFile("/highscore.bin", &highScore, sizeof(highScore))) Serial.printf("loaded high score: %d\n", highScore);
    savedHighScore = highScore;

    QTable Q;
    if (loadFile("/qtable.bin", Q.data(), sizeof(Q)))
    {
        bot.setQTable(Q);
        Serial.println("loaded QTable.");
    }
    else
    {
        Serial.println("no QTable, learning from scratch.");
    }

    xTaskCreatePinnedToCore(trainTask, "train", 4096, nullptr, 1, nullptr, 0);
}

void drawWalls()
{
    display.drawRect(0, 0, SCREEN_WIDTH, WALL_THICKNESS);                                // top
    display.drawRect(0, SCREEN_HEIGHT - WALL_THICKNESS, SCREEN_WIDTH, WALL_THICKNESS);   // bottom
    display.drawRect(SCREEN_WIDTH - WALL_THICKNESS, 0, WALL_THICKNESS, SCREEN_HEIGHT);   // right
}

void drawPaddle(const Observation& state)
{
    display.drawRect(0, state.padd_Y - PADDLE_HEIGHT/2, PADDLE_THICKNESS, PADDLE_HEIGHT);
}

void render(const Observation& state, const Observation& previous)
{
    // display() sends one box around everything that changed. Sending the paddle
    // on its own first keeps that box from spanning the gap between paddle and ball.
    display.setColor(BLACK);
    display.fillRect(0, WALL_THICKNESS, PADDLE_THICKNESS, SCREEN_HEIGHT - 2 * WALL_THICKNESS);
    display.setColor(WHITE);
    drawPaddle(state);
    display.display();

    display.clear();
    display.fillCircle(previous.ball_X, previous.ball_Y, BALL_RADIUS - 1); // trail
    display.fillCircle(state.ball_X, state.ball_Y, BALL_RADIUS);
    drawWalls();
    drawPaddle(state);
    display.display();
}

void showGameOver(int score, const Observation& state)
{
    String scoreText = "Score : " + String(score);
    String highScoreText = "High Score : " + String(highScore);

    for (int i = 0; i < 6; i++) // 6 toggles = ball and paddle flicker 3 times
    {
        display.clear();
        display.drawString(0, 0, scoreText);
        display.drawString(0, 12, highScoreText);
        drawWalls();
        if (i % 2 == 0)
        {
            display.fillCircle(state.ball_X, state.ball_Y, BALL_RADIUS);
            drawPaddle(state);
        }
        display.display();
        delay(150); // adjust flicker speed (ms per toggle)
    }
}

void printStats(uint32_t busy_us)
{
    static uint32_t last_moves = 0, last_ms = 0;
    uint32_t moves = trained_moves, ms = millis();
    Serial.printf("trained %u moves, %u moves/s | frame %u us | min free heap %u\n",
                  (unsigned)moves, (unsigned)((uint64_t)(moves - last_moves) * 1000 / (ms - last_ms)),
                  (unsigned)busy_us, (unsigned)ESP.getMinFreeHeap());
    last_moves = moves;
    last_ms = ms;
}

void loop()
{
    static TickType_t last_wake = xTaskGetTickCount();
    static uint32_t frame = 0, busy_us = 0;

    uint32_t start = micros();
    const Observation previous = game.getState();
    auto [obs, reward, done] = game.step(static_cast<Action>(bot.bestAction(Agent::getIndex(previous))));
    render(obs, previous);
    busy_us += micros() - start;

    int score = game.getScore();
    highScore = max(highScore, score);

    if (done || score >= MAX_SCORE)
    {
        saveHighScore();
        game.reset();
        showGameOver(score, game.getState());
    }

    if (++frame % STATS_FRAMES == 0)
    {
        printStats(busy_us / STATS_FRAMES);
        busy_us = 0;
    }
    if (frame % SAVE_FRAMES == 0)
    {
        saveQTable();
        saveHighScore();
    }

    // after a game over screen or a save, start counting from now instead of rushing to catch up
    if (xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(FRAME_MS)) == pdFALSE) last_wake = xTaskGetTickCount();
}

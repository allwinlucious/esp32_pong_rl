#pragma once
#include "Game.hpp"
#include <array>
#include <atomic>

constexpr int N_STATES = BALLX_BINS * RELY_BINS * BALLVX_BINS * BALLVY_BINS;
constexpr int N_ACTIONS = 3; // Stay, Up, Down

using QTable = std::array<float, N_STATES * N_ACTIONS>;

// One task may learn (chooseAction, update) while others read (bestAction, getQTable).
class Agent
{
public:

    explicit Agent(uint32_t seed = SEED);
    ~Agent() = default;

    // Position of the state's first action in the Q table, the other actions follow it.
    static int getIndex(const Observation& state);

    int chooseAction(int state); // explores
    int bestAction(int state) const;
    void update(int state, int action, int reward, int next_state, bool done);

    void setQTable(const QTable& Q); // continues as a trained agent: little exploration, small steps
    void getQTable(QTable& Q) const;

private:
    // Shared between cores without a lock: on the ESP32 a relaxed load or store of a float
    // compiles to an inline l32i or s32i instruction.
    std::array<std::atomic<float>, N_STATES * N_ACTIONS> Qtable;
    float epsilon = EPSILON;
    float alpha = ALPHA;
    Rng gen;
};

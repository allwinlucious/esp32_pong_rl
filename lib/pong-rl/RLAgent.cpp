#include "RLAgent.hpp"
#include <algorithm>

Agent::Agent(uint32_t seed) : gen(seed)
{
    for (auto& q : Qtable) q.store(randomFloat(gen, 0.0f, 0.01f), std::memory_order_relaxed);
}

int Agent::getIndex(const Observation& state)
{
    // bin = value * num_bins / range, the float factors are computed at compile time
    constexpr float VX_SCALE = BALLVX_BINS / (2 * MAX_BALL_SPEED);
    constexpr float VY_SCALE = BALLVY_BINS / (2 * MAX_BALL_SPEED);

    int ballX_bin = std::max(0, std::min(state.ball_X * BALLX_BINS / SCREEN_WIDTH, BALLX_BINS - 1));
    // only offsets within half a screen are told apart; further away the paddle has to move anyway
    int rel_Y     = state.ball_Y - state.padd_Y + SCREEN_HEIGHT / 2;
    int relY_bin  = std::max(0, std::min(rel_Y * RELY_BINS / SCREEN_HEIGHT, RELY_BINS - 1));
    int Vx_bin    = std::max(0, std::min(static_cast<int>((state.ball_Vx + MAX_BALL_SPEED) * VX_SCALE), BALLVX_BINS - 1));
    int Vy_bin    = std::max(0, std::min(static_cast<int>((state.ball_Vy + MAX_BALL_SPEED) * VY_SCALE), BALLVY_BINS - 1));

    return (((ballX_bin * RELY_BINS + relY_bin) * BALLVX_BINS + Vx_bin) * BALLVY_BINS + Vy_bin) * N_ACTIONS;
}

int Agent::bestAction(int state) const
{
    int best_action = 0;
    float best_Q = Qtable[state].load(std::memory_order_relaxed);
    for (int a = 1; a < N_ACTIONS; a++)
    {
        float q = Qtable[state + a].load(std::memory_order_relaxed);
        if (q > best_Q)
        {
            best_Q = q;
            best_action = a;
        }
    }
    return best_action;
}

int Agent::chooseAction(int state)
{
    if (randomFloat(gen, 0.0f, 1.0f) < epsilon) return gen() % N_ACTIONS;
    return bestAction(state);
}

void Agent::update(int state, int action, int reward, int next_state, bool done)
{
    float target = reward;
    if (!done) target += GAMMA * Qtable[next_state + bestAction(next_state)].load(std::memory_order_relaxed);

    auto& q = Qtable[state + action];
    float old = q.load(std::memory_order_relaxed);
    q.store(old + alpha * (target - old), std::memory_order_relaxed);

    epsilon = std::max(EPSILON_MIN, epsilon * DECAY_RATE);
    alpha = std::max(ALPHA_MIN, alpha * ALPHA_DECAY);
}

void Agent::setQTable(const QTable& Q)
{
    for (size_t i = 0; i < Q.size(); i++) Qtable[i].store(Q[i], std::memory_order_relaxed);
    epsilon = EPSILON_MIN;
    alpha = ALPHA_MIN;
}

void Agent::getQTable(QTable& Q) const
{
    for (size_t i = 0; i < Q.size(); i++) Q[i] = Qtable[i].load(std::memory_order_relaxed);
}

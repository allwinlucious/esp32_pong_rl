#include "RLAgent.hpp"
#include "GameConfig.hpp"
#include <iostream>


std::mt19937 Agent::gen(SEED);

void Agent::initialize(const std::array<int, 4>& bins, int n_a, float alp, float gam, float eps, float decay)
{
    for (int i = 0; i < 4; ++i) 
    {
        state_bins[i] = bins[i];
    }

    n_actions = n_a;
    alpha = alp;
    gamma = gam;
    epsilon = eps;
    decay_rate = decay;

    Qtable.resize(state_bins[0]*state_bins[1]*state_bins[2]*state_bins[3]*n_actions);
    static std::uniform_real_distribution<float> dist(0.0f, 0.01f);
    for(auto &q : Qtable) q = dist(gen);

}
void Agent::initialize(const std::array<int, 4>& bins, int n_a, float alp, float gam, float eps, float decay,std::vector<float>& Q)
{
    for (int i = 0; i < 4; ++i) 
    {
        state_bins[i] = bins[i];
    }

    n_actions = n_a;
    alpha = alp;
    gamma = gam;
    epsilon = eps;
    decay_rate = decay;

    Qtable = Q;
}

void Agent::update(const Observation& state, int action, int reward, const Observation& next_state, bool done)
{   
    int idx = getIndex(state, action);
    float max_Qnext = -1e6;
    for (size_t a = 0; a < n_actions; a++)
    {
        int idx_next = getIndex(next_state, a); 
        max_Qnext = std::max(max_Qnext, Qtable.at(idx_next));
    }

    Qtable.at(idx) = Qtable.at(idx) + alpha * (reward + (done ? 0.0f : gamma * max_Qnext) - Qtable.at(idx));

    epsilon = std::max(std::min(epsilon, EPSILON_MIN), epsilon * decay_rate);
}

int Agent::getIndex(const Observation& state, const int action)
{   
    // Correct binning: bin = (value * num_bins) / range
    int ballX_bin = std::max(0, std::min(static_cast<int>(state.ball_X * state_bins[0] / SCREEN_WIDTH), state_bins[0] - 1));
    // only offsets within half a screen are told apart; further away the paddle has to move anyway
    int rel_Y     = state.ball_Y - state.padd_Y + SCREEN_HEIGHT / 2;
    int relY_bin  = std::max(0, std::min(rel_Y * state_bins[1] / SCREEN_HEIGHT, state_bins[1] - 1));
    int Vx_bin    = std::max(0, std::min(static_cast<int>((state.ball_Vx + MAX_BALL_SPEED) * state_bins[2] / (2 * MAX_BALL_SPEED)), state_bins[2] - 1));
    int Vy_bin    = std::max(0, std::min(static_cast<int>((state.ball_Vy + MAX_BALL_SPEED) * state_bins[3] / (2 * MAX_BALL_SPEED)), state_bins[3] - 1));

    int Q_index = (((ballX_bin * state_bins[1] + relY_bin) * state_bins[2] + Vx_bin)
                 * state_bins[3] + Vy_bin) * n_actions + action;
    return Q_index;
}

int Agent::chooseAction(const Observation& state)
{   
    static std::uniform_real_distribution<float> dist(0.0f, 1.0f);

    if ( dist(gen) < epsilon)
    {   
        static std::uniform_int_distribution<int> action_dist(0, n_actions - 1);
        return action_dist(gen); 
    } 

    else 
    {
        int best_action = 0;
        float best_Q = -1e6;

        for (size_t a = 0; a < n_actions; a++)
        {
            int idx_next = getIndex(state, a); 
            if (Qtable.at(idx_next) > best_Q)
            {   
                best_Q = Qtable.at(idx_next);
                best_action = a;
            }
            
        }
        return best_action;
    }
}

void Agent::getQTable(std::vector<float>& Q) const
{
    Q = Qtable;
}
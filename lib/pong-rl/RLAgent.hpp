#pragma once
#include "Game.hpp"
#include <array>

class Agent
{
public:

    Agent() = default;
    ~Agent() = default;

    void initialize(const std::array<int, 4>& bins, int n_actions, float alpha, float gamma, float epsilon, float decay_rate);
    void initialize(const std::array<int, 4>& bins, int n_actions, float alpha, float gamma, float epsilon, float decay_rate, std::vector<float>& Q);
    void update(const Observation& state, int action, int reward, const Observation& next_state, bool done);
    int chooseAction(const Observation& state);
    void getQTable(std::vector<float>& Q) const;

private:
    /*Q table has state 
    int ball_X; = 2
    int ball_Y - padd_Y; = 16
    float ball_Vx; = 2
    float ball_Vy; = 3
    and action : 3      
    Stay,
    Up,
    Down
    */ 
    float alpha;
    float gamma;
    float epsilon;
    float decay_rate;

    std::array<int, 4> state_bins;
    int n_actions;

    std::vector<float> Qtable; 
    static std::mt19937 gen;
    int getIndex(const Observation& state,const int action);
};
#pragma once
#include "Game.hpp"
#include <array>

class Agent
{
public:

    Agent() = default;
    ~Agent() = default;

    void initialize(const std::array<int, 5>& bins, int n_actions, float alpha, float gamma, float epsilon, float decay_rate);
    void initialize(const std::array<int, 5>& bins, int n_actions, float alpha, float gamma, float epsilon, float decay_rate, std::vector<float>& Q);
    void update(const Observation& state, int action, int reward, const Observation& next_state);
    int chooseAction(const Observation& state);
    void getQTable(std::vector<float>& Q) const;

private:
    /*Q table has state 
    int ball_X; = 16
    int ball_Y; = 8
    float ball_Vx; = 3
    float ball_Vy; = 3
    int padd_Y; = 8
    and action : 3      
    Stay,
    Up,
    Down
    */ 
    float alpha;
    float gamma;
    float epsilon;
    float decay_rate;

    std::array<int, 5> state_bins;
    int n_actions;

    std::vector<float> Qtable; 
    static std::mt19937 gen;
    int getIndex(const Observation& state,const int action);
};
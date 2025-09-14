#pragma once

#include "GameConfig.hpp"
#include "Paddle.hpp"
#include "Ball.hpp"
#include <random>
#include <tuple>

struct Observation
{
    int ball_X;
    int ball_Y;
    float ball_Vx;
    float ball_Vy;
    int padd_Y;
};

class PongEnv 
{
public:
 
    PongEnv();
    ~PongEnv() = default;

    void initialize();
    void reset();
    std::tuple<Observation, int, bool>  step(Action); 
    const Observation& getState() const; 
    int getScore();

private:

    Ball ball;
    Paddle paddle;

    Observation state;
    
    int score;

    void updateObservation();
    static std::mt19937 gen;
    bool isBallInLimits() const;

};
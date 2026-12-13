#pragma once
#include "GameConfig.hpp"

class Ball
{
public:
    Ball() = default;
    ~Ball() = default;
    
    void initialize(int X0, int Y0, float Vx0, float Vy0);
    void getPosition(int& outX, int& outY) const;
    void setX(int x);
    void setY(int y);
    void getVelocity(float& outVx, float& outVy) const;
    void update(int dt);
    void invertVelocityX();
    void invertVelocityY();
    void applyVelocityJitter(Rng& gen);
    
private:
    float Px, Py; // float: an int would round away speeds below 1 px per step
    float Vx, Vy; 
};
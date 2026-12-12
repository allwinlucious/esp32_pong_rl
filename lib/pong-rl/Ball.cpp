#include "Ball.hpp"
#include <algorithm>
#include <cmath>
#include <random>
#include "GameConfig.hpp"

void Ball::initialize(int X0, int Y0,float Vx0, float Vy0)
{
    Px = X0;
    Py = Y0;
    Vx = Vx0;
    Vy = Vy0;
}

void Ball::getPosition(int& outX, int& outY) const
{
    outX = Px;
    outY = Py;
}

void Ball::setX(int x)
{
    Px = x;
}

void Ball::setY(int y)
{
    Py = y;
}

void Ball::getVelocity(float& outVx, float& outVy) const
{
    outVx = Vx;
    outVy = Vy;
}

void Ball::update(int dt)
{
    Px += Vx*dt;
    Py += Vy*dt;
}

void Ball::invertVelocityX()
{
    Vx *= -1;
}

void Ball::invertVelocityY()
{
    Vy *= -1;
}

void Ball::applyVelocityJitter()
{

    static std::mt19937 gen(SEED); 
    static std::uniform_real_distribution<float> jitter_dist(-VEL_JITTER, VEL_JITTER);
    float jitter = jitter_dist(gen);
    Vy = std::max(-MAX_BALL_VY, std::min(Vy + jitter, MAX_BALL_VY));

    // Keep |v| constant
    Vx = std::copysign(std::sqrt(MAX_BALL_SPEED * MAX_BALL_SPEED - Vy * Vy), Vx);
}
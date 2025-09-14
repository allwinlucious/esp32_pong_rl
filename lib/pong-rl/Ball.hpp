#pragma once

class Ball
{
public:
    Ball() = default;
    ~Ball() = default;
    
    void initialize(int X0, int Y0, float Vx0, float Vy0);
    void getPosition(int& outX, int& outY) const;
    void setPosition(const int& inX, const int& inY);
    void getVelocity(float& outVx, float& outVy) const;
    void update(int dt);
    void invertVelocityX();
    void invertVelocityY();
    void applyVelocityJitter();
    
private:
    int Px, Py;   
    float Vx, Vy; 
};
#pragma once

enum class Action 
{
    Stay,
    Up,
    Down
};

class Paddle
{
public:
    
    Paddle() = default;
    ~Paddle() = default;

    void initialize(int y0);
    void update(Action, int paddle_step, int min_y, int max_y);
    void getPosition(int& outY) const;

private:
    
    int y;
};
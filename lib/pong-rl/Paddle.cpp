#include "Paddle.hpp"

void Paddle::initialize(int y0)
{
    y = y0;
}

void Paddle::update(Action a, int paddle_step, int min_y, int max_y)
{
    switch (a) 
    {
        case(Action::Stay):
            break;
        case(Action::Up):
            y = (y < max_y) ? (y + paddle_step) : y;
            break;
        case(Action::Down):
            y = (y > min_y) ? (y - paddle_step) : y;
            break;
        default:
            break;
    }
}

void Paddle::getPosition(int& outY) const
{
    outY = y;
}
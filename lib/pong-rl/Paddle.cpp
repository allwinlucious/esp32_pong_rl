#include "Paddle.hpp"
#include <algorithm>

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
            y = std::min(y + paddle_step, max_y);
            break;
        case(Action::Down):
            y = std::max(y - paddle_step, min_y);
            break;
        default:
            break;
    }
}

void Paddle::getPosition(int& outY) const
{
    outY = y;
}
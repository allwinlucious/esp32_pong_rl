#include "Game.hpp"

// Define static member
std::mt19937 PongEnv::gen(SEED);

PongEnv::PongEnv()
{
    initialize();
}

void PongEnv::initialize()
{
    score = 0;

    // Initialize ball with a random velocity towards +X
    static std::uniform_real_distribution<float> velDist(MAX_BALL_SPEED * 0.5, MAX_BALL_SPEED*0.8);
    float ballVx = velDist(gen); // always positive
    float ballVy = std::sqrt(MAX_BALL_SPEED * MAX_BALL_SPEED - ballVx * ballVx);
    ballVy *= (rand() % 2 == 0 ? 1.0f : -1.0f); // random up or down

    ball.initialize(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, ballVx, ballVy);


    paddle.initialize(SCREEN_HEIGHT/2);
    updateObservation();
}



void PongEnv::reset()
{   
    initialize();
}


std::tuple<Observation, int, bool>  PongEnv::step(Action action)
{   
    //int reward = (action != Action::Stay) ? PENALTY : 0; //penalize for moving 
    int reward =  0; 

    paddle.update(action, PADDLE_STEP, PADDLE_MIN_Y, PADDLE_MAX_Y);
    ball.update(DT);
    updateObservation();

    if (isBallInLimits())
    { 
        //is upper side of ball touching the upper wall
        if (state.ball_Y + BALL_RADIUS > SCREEN_HEIGHT - WALL_THICKNESS)
        {   
            ball.setPosition(state.ball_X, SCREEN_HEIGHT - WALL_THICKNESS - BALL_RADIUS);
            ball.invertVelocityY();
        }
        //is lower side of ball touching the lower wall
        if (state.ball_Y - BALL_RADIUS < 0 + WALL_THICKNESS)
        {   
            ball.setPosition(state.ball_X, WALL_THICKNESS + BALL_RADIUS);
            ball.invertVelocityY();
        }
        //is right side of ball touching the right wall
        if (state.ball_X + BALL_RADIUS > SCREEN_WIDTH - WALL_THICKNESS)
        {   
            ball.setPosition(SCREEN_WIDTH - WALL_THICKNESS - BALL_RADIUS, state.ball_Y);
            ball.invertVelocityX();
        }
        //hits paddle
        if ((state.ball_X - BALL_RADIUS) < PADDLE_THICKNESS &&
         (state.ball_Y < state.padd_Y + PADDLE_HEIGHT/2) &&
         (state.ball_X - BALL_RADIUS) > 0 &&
          (state.ball_Y > state.padd_Y - PADDLE_HEIGHT/2))
        {   
            reward = REWARD;
            score += REWARD;
            ball.setPosition(PADDLE_THICKNESS + BALL_RADIUS ,state.ball_Y);
            ball.invertVelocityX();
            ball.applyVelocityJitter();
        }
    }
    else
    {
        reward = -REWARD - abs(state.padd_Y - state.ball_Y)*10 / SCREEN_HEIGHT;
        score += reward;
        reset();

        return std::make_tuple(state, reward, true);
    }
    updateObservation();

    reward -= abs(state.padd_Y - state.ball_Y)*10 / SCREEN_HEIGHT;

    return std::make_tuple(state, reward, false);

}

void PongEnv::updateObservation()
{
    ball.getPosition(state.ball_X, state.ball_Y);
    ball.getVelocity(state.ball_Vx, state.ball_Vy);
    paddle.getPosition(state.padd_Y);
}

const Observation& PongEnv::getState() const
{
    return state;
}

bool PongEnv::isBallInLimits() const
{
    //when the ball's center goes beyond the left side of screen.
    return state.ball_X < 0 ? false : true;
}

int PongEnv::getScore()
{
    return score;
}


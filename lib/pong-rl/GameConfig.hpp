#pragma once
#include <cstdint>
#include <random>

using Rng = std::minstd_rand; // 4 bytes of state, std::mt19937 needs 2.5 KB

inline float randomFloat(Rng& gen, float low, float high)
{
    return low + (high - low) * ((gen() - Rng::min()) * (1.0f / (Rng::max() - Rng::min())));
}

constexpr int SEED = 1997;
constexpr int DT = 1;


constexpr int WALL_THICKNESS = 2;

constexpr int SCREEN_WIDTH = 128;
constexpr int SCREEN_HEIGHT = 64;

constexpr float MAX_BALL_SPEED = 3.0;
constexpr int BALL_RADIUS = 2;
constexpr float MAX_BALL_VY = 2.6; // keeps the ball from bouncing almost vertically
constexpr float VEL_JITTER = 0.5; //jitter when hitting paddle

constexpr int PADDLE_HEIGHT = 10; // total height of paddle
constexpr int PADDLE_THICKNESS = 5;
constexpr int PADDLE_STEP = 3;    // paddle movement step, must keep up with the ball (MAX_BALL_VY)
constexpr int PADDLE_INIT_Y = SCREEN_HEIGHT / 2; // initial paddle center Y position
constexpr int PADDLE_MIN_Y = PADDLE_HEIGHT / 2 + WALL_THICKNESS; // minimum paddle center Y position
constexpr int PADDLE_MAX_Y = SCREEN_HEIGHT - WALL_THICKNESS - PADDLE_HEIGHT / 2;

constexpr int MAX_SCORE = 500; // a new game starts when this score is reached

//RL
constexpr int REWARD = 100;
constexpr int PENALTY = -1;

// Miss penalty configuration
constexpr int MISS_PENALTY_BASE = -10;  // Base penalty for missing the ball
constexpr float MISS_DISTANCE_SCALING = 0.5f;  // Scaling factor for distance-based penalty


constexpr float ALPHA = 0.05; //learning rate at the start
constexpr float ALPHA_DECAY = 0.999998; // per move, reaches the minimum after about 2M moves
constexpr float ALPHA_MIN = 0.001; // low enough that a good agent stays good; a loaded Qtable starts here
constexpr float GAMMA = 0.9; //balances present vs future rewards - slightly reduced
constexpr float EPSILON = 0.9; // random exploration - start with more exploration
constexpr float DECAY_RATE = 0.999; // slower decay for more exploration
constexpr float EPSILON_MIN = 0.01; // exploration never drops below this; a loaded Qtable starts here

//state discretization
constexpr int BALLX_BINS = 2;
constexpr int RELY_BINS = 16;  // ball Y relative to the paddle, 4 px per bin
constexpr int BALLVX_BINS = 2; // left or right
constexpr int BALLVY_BINS = 3;


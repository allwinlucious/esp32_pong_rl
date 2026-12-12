// Host-side tests and training run for lib/pong-rl (no ESP32 needed). From the repo root:
//   docker run --rm -v "$PWD":/repo -w /repo gcc:14 sh -c 'g++ -O2 -std=gnu++17 -Wall -Ilib/pong-rl test/test_pong.cpp lib/pong-rl/*.cpp -o /tmp/t && /tmp/t'
// Add a path after /tmp/t (e.g. data/qtable.bin) to also write a pretrained table there.
#include "Game.hpp"
#include "RLAgent.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

static int failures = 0;
static void check(bool ok, const char* name)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", name);
    failures += !ok;
}

static Action toAction(int a) { return a == 1 ? Action::Up : a == 2 ? Action::Down : Action::Stay; }

static void initAgent(Agent& agent, float epsilon, std::vector<float>* Q = nullptr)
{
    const std::array<int, 4> bins{BALLX_BINS, RELY_BINS, BALLVX_BINS, BALLVY_BINS};
    if (Q) agent.initialize(bins, 3, ALPHA, GAMMA, epsilon, DECAY_RATE, *Q);
    else   agent.initialize(bins, 3, ALPHA, GAMMA, epsilon, DECAY_RATE);
}

// Same order of operations as loop() in src/main.cpp. Returns the number of games finished.
static int train(Agent& agent, PongEnv& game, long steps)
{
    int games = 0;
    bool first = true;
    Observation obs = game.getState();
    for (long i = 0; i < steps; i++)
    {
        int a = agent.chooseAction(obs);
        auto [next, reward, done] = game.step(toAction(a));
        if (!first) agent.update(obs, a, reward, next, done);
        obs = next;
        first = false;
        if (done) { game.reset(); obs = game.getState(); first = true; games++; }
    }
    return games;
}

// Mean hits per game without exploration or learning; games are cut off at 500 hits.
static double evaluate(const Agent& trained, int games = 300)
{
    std::vector<float> Q;
    trained.getQTable(Q);
    Agent agent;
    initAgent(agent, 0.0f, &Q);
    PongEnv game;
    long hits = 0;
    for (int g = 0; g < games; g++)
    {
        game.reset();
        bool done = false;
        for (int i = 0; !done && game.getScore() < 500 && i < 200000; i++)
            done = std::get<2>(game.step(toAction(agent.chooseAction(game.getState()))));
        hits += game.getScore();
    }
    return double(hits) / games;
}

static int ballTravelX(float vx)
{
    Ball b;
    int x, y;
    b.initialize(60, 32, vx, 0);
    for (int i = 0; i < 10; i++) b.update(1);
    b.getPosition(x, y);
    return x - 60;
}

int main(int argc, char** argv)
{
    check(ballTravelX(0.5f) == 5, "slow ball still moves right (used to freeze the game)");
    check(ballTravelX(1.5f) == 15 && ballTravelX(-1.5f) == -15, "ball is equally fast in both directions");

    {
        Ball b;
        b.initialize(60, 32, 1.5f, 2.6f);
        float vx, vy, slowest = MAX_BALL_SPEED;
        for (int i = 0; i < 10000; i++)
        {
            b.applyVelocityJitter();
            b.getVelocity(vx, vy);
            slowest = std::min(slowest, std::abs(vx));
        }
        check(slowest > 1.0f, "jitter never makes the ball bounce almost vertically");
    }
    {
        Paddle p;
        int top, bottom;
        p.initialize(PADDLE_INIT_Y);
        for (int i = 0; i < 40; i++) p.update(Action::Up, 3, PADDLE_MIN_Y, PADDLE_MAX_Y);
        p.getPosition(top);
        for (int i = 0; i < 40; i++) p.update(Action::Down, 3, PADDLE_MIN_Y, PADDLE_MAX_Y);
        p.getPosition(bottom);
        check(top == PADDLE_MAX_Y && bottom == PADDLE_MIN_Y, "paddle stops at the walls for any step size");
    }

    {
        PongEnv game;
        auto [obs, reward, done] = game.step(Action::Stay);
        check(obs.ball_Y != obs.padd_Y && reward < 0, "being slightly off-centre already costs reward");
    }

    const Observation s{64, 32, 2.0f, 2.0f, 32};
    {
        std::vector<float> Q(100000, 50.0f), after;
        Agent agent;
        initAgent(agent, 0.0f, &Q);
        agent.update(s, 0, -100, s, true);
        agent.getQTable(after);
        // no future value after the game has ended
        check(std::abs(*std::min_element(after.begin(), after.end()) - (50 + ALPHA * (-100 - 50))) < 0.01f, "a miss has no future value");
    }
    {
        std::vector<float> Q(100000, 0.0f);
        Agent agent;
        initAgent(agent, EPSILON, &Q);
        for (int i = 0; i < 20000; i++) agent.update(s, 0, 100, s, false); // action 0 becomes the best one
        int other = 0;
        for (int i = 0; i < 20000; i++) other += agent.chooseAction(s) != 0;
        check(other > 0 && other < 1000, "exploration settles at a small non-zero rate");
    }

    double worst = 1e9, best = 0;
    std::vector<float> bestQ;
    for (int run = 0; run < 10; run++)
    {
        Agent agent;
        PongEnv game;
        initAgent(agent, EPSILON);
        long steps = 0;
        int games = 0;
        double hits = 0;
        printf("run %d, mean hits after N steps:", run);
        for (long n : {0, 5000, 10000, 20000, 40000, 80000, 160000, 320000})
        {
            games += train(agent, game, n - steps);
            steps = n;
            hits = evaluate(agent);
            if (hits > best) { best = hits; agent.getQTable(bestQ); }
            printf("  %ldk:%.1f(%dg)", n / 1000, hits, games);
        }
        printf("\n");
        worst = std::min(worst, hits);
    }
    check(worst > 20, "every run has learned to play after 320k steps (never moving scores about 1)");

    if (argc > 1 && failures == 0)
    {
        FILE* f = fopen(argv[1], "wb");
        check(f && fwrite(bestQ.data(), sizeof(float), bestQ.size(), f) == bestQ.size() && fclose(f) == 0, "pretrained table written");
        printf("%zu values, %.1f mean hits\n", bestQ.size(), best);
    }
    return failures != 0;
}

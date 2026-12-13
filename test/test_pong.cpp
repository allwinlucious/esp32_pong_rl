// Host-side tests and training run for lib/pong-rl (no ESP32 needed). From the repo root:
//   docker run --rm -v "$PWD":/repo -w /repo gcc:14 sh -c 'g++ -O2 -std=gnu++17 -Wall -Ilib/pong-rl test/test_pong.cpp lib/pong-rl/*.cpp -o /tmp/t && /tmp/t'
// Add a path after /tmp/t (e.g. data/qtable.bin) to also write a pretrained table there.
#include "Game.hpp"
#include "RLAgent.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char* name)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", name);
    failures += !ok;
}

static Action toAction(int a) { return a == 1 ? Action::Up : a == 2 ? Action::Down : Action::Stay; }

// Same order of operations as trainTask() in src/main.cpp.
static void train(Agent& agent, PongEnv& game, long moves)
{
    int state = Agent::getIndex(game.getState());
    for (long i = 0; i < moves; i++)
    {
        int a = agent.chooseAction(state);
        auto [obs, reward, done] = game.step(toAction(a));
        int next = Agent::getIndex(obs);
        agent.update(state, a, reward, next, done);
        if (done || game.getScore() >= MAX_SCORE)
        {
            game.reset();
            next = Agent::getIndex(game.getState());
        }
        state = next;
    }
}

// Mean hits per game without exploration or learning.
static double evaluate(const Agent& agent, int games = 300)
{
    PongEnv game;
    long hits = 0;
    for (int g = 0; g < games; g++)
    {
        game.reset();
        bool done = false;
        while (!done && game.getScore() < MAX_SCORE)
            done = std::get<2>(game.step(toAction(agent.bestAction(Agent::getIndex(game.getState())))));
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
        Rng gen(SEED);
        b.initialize(60, 32, 1.5f, 2.6f);
        float vx, vy, slowest = MAX_BALL_SPEED;
        for (int i = 0; i < 10000; i++)
        {
            b.applyVelocityJitter(gen);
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

    {
        // the trainer and the screen each run a game on their own core
        PongEnv alone, pair, other;
        bool same = true;
        for (int i = 0; i < 20; i++)
        {
            alone.reset();
            pair.reset();
            other.reset();
            same = same && alone.getState().ball_Vx == pair.getState().ball_Vx;
        }
        check(same, "two games do not share random state");
    }

    const int s = Agent::getIndex({64, 32, 2.0f, 2.0f, 32});
    {
        QTable Q;
        Q.fill(50.0f);
        Agent agent;
        agent.setQTable(Q);
        agent.update(s, 0, -100, s, true);
        agent.getQTable(Q);
        // no future value after the game has ended
        check(Q[s] < 50 && std::abs(Q[s] - (50 + ALPHA_MIN * (-100 - 50))) < 0.01f, "a miss has no future value");
    }
    {
        Agent agent;
        for (int i = 0; i < 20000; i++) agent.update(s, 0, 100, s, false); // action 0 becomes the best one
        int other = 0;
        for (int i = 0; i < 20000; i++) other += agent.chooseAction(s) != 0;
        check(other > 0 && other < 1000, "exploration settles at a small non-zero rate");
    }

    double worst = 1e9, best = 0;
    QTable bestQ;
    for (int run = 0; run < 10; run++)
    {
        Agent agent(1000 + run);
        PongEnv game(2000 + run);
        long moves = 0;
        double hits = 0;
        printf("run %d, mean hits after N moves:", run);
        for (long n : {0, 5000, 20000, 80000, 320000, 1000000, 3000000, 10000000})
        {
            train(agent, game, n - moves);
            moves = n;
            hits = evaluate(agent);
            if (n >= 1000000) worst = std::min(worst, hits);
            if (hits >= best) { best = hits; agent.getQTable(bestQ); }
            printf("  %ldk:%.1f", n / 1000, hits);
        }
        printf("\n");
    }
    check(worst > 300, "every run plays well after 1M moves and stays that way");

    {
        // restart from a table that was saved halfway through training
        Agent halfway(1), restarted(2);
        PongEnv game;
        QTable Q;
        train(halfway, game, 300000);
        halfway.getQTable(Q);
        restarted.setQTable(Q);
        train(restarted, game, 10000000);
        check(evaluate(restarted) > 300, "learning continues after a restart");
    }

    if (argc > 1 && failures == 0)
    {
        FILE* f = fopen(argv[1], "wb");
        check(f && fwrite(bestQ.data(), sizeof(float), bestQ.size(), f) == bestQ.size() && fclose(f) == 0, "pretrained table written");
        printf("%zu values, %.1f mean hits\n", bestQ.size(), best);
    }
    return failures != 0;
}

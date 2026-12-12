#include <Wire.h>
#include "SH1106Wire.h"
#include "GameConfig.hpp"
#include "Game.hpp"
#include "RLAgent.hpp"
#include <LittleFS.h>
#include <deque>

SH1106Wire display(0x3C, 21, 22); // I2C address, SDA, SCL

PongEnv game;
Agent bot;
Observation current_obs = game.getState();
Action action = Action::Stay;
bool first_step = true;
int table_size = BALLX_BINS*RELY_BINS*BALLVX_BINS*BALLVY_BINS*3;

int highScore = 0;

constexpr int TRAIL_LENGTH = BALL_RADIUS; // number of previous positions to remember , makes sense to be just the ball radius
std::deque<std::pair<int,int>> ballTrail; // stores previous ball positions

bool saveQTable(const std::vector<float>& Q, const std::string& filename) 
{
    File file = LittleFS.open(filename.c_str(), "w"); 
    if (!file) return false;

    size_t bytesWritten = file.write(reinterpret_cast<const uint8_t*>(Q.data()), Q.size() * sizeof(float));
    file.close();

    return bytesWritten == Q.size() * sizeof(float);
}

bool saveHighScore(int high_score, const std::string& filename) 
{
    File file = LittleFS.open(filename.c_str(), "w"); 
    if (!file) return false;

    // write the integer as binary
    size_t bytesWritten = file.write(reinterpret_cast<const uint8_t*>(&high_score), sizeof(high_score));
    file.close();

    return bytesWritten == sizeof(high_score);
}

bool loadHighScore(int& high_score, const std::string& filename)
{
    File file = LittleFS.open(filename.c_str(), "r"); 
    if (!file) return false;

    size_t bytesRead = file.read(reinterpret_cast<uint8_t*>(&high_score), sizeof(high_score));
    file.close();

    return bytesRead == sizeof(high_score);
}

bool loadQTable(std::vector<float>& Q, const std::string& filename)
{
    File file = LittleFS.open(filename.c_str(), "r"); 
    if (!file) return false;

    if (file.size() != table_size * sizeof(float)) // saved by a version with a different state layout
    {
        file.close();
        return false;
    }

    Q.resize(table_size);
    size_t bytesRead = file.read(reinterpret_cast<uint8_t*>(Q.data()), table_size * sizeof(float));
    file.close();

    return bytesRead == table_size * sizeof(float);
}

void saveTask(void* param) 
{
    Agent* agent = static_cast<Agent*>(param);
    std::vector<float> Qcopy; // temporary buffer

    for (;;) 
    {
        vTaskDelay(pdMS_TO_TICKS(60000)); // wait min

        agent->getQTable(Qcopy);          // get current Qtable
        if (saveQTable(Qcopy, "/qtable.bin")) // save to SPIFFS
        {    
            Serial.println("saved QTable.");
        }
        else
        {
            Serial.println("saving QTable failed.");
        }

    }
}

void setup() 
{
    Serial.begin(115200);
    display.init();
    display.flipScreenVertically(); //pin side of OLED is up

    if (!LittleFS.begin(true)) // true: format if there is no filesystem yet
    {
        Serial.println("Failed to mount LittleFS, nothing will be saved");
    }
    else
    {
        Serial.println("mounted LittleFS");
    }

    xTaskCreate(saveTask, "SaveQ", 4096, &bot, 1, nullptr); //background Task to periodically save Qtable

    if (!loadHighScore(highScore,"/highscore.bin"))
    {
        Serial.println("Failed to load high score, starting from 0");
        highScore = 0;
    } 
    else
    {
        Serial.print("loaded Highscore :");
        Serial.println(highScore);
    }

    std::vector<float> Q_loaded;
    Q_loaded.resize(table_size);
    if (!loadQTable(Q_loaded,"/qtable.bin"))
    {
        Serial.println("Failed to load QTable, initializing empty table");
        bot.initialize({BALLX_BINS,RELY_BINS,BALLVX_BINS,BALLVY_BINS}, 3, ALPHA , GAMMA, EPSILON, DECAY_RATE); 
    } //load pretrained Qtable
    else
    {
        Serial.println("loaded QTable.");
        bot.initialize({BALLX_BINS,RELY_BINS,BALLVX_BINS,BALLVY_BINS}, 3, ALPHA , GAMMA, EPSILON_MIN, DECAY_RATE, Q_loaded);
    }

    game.initialize();    

    current_obs = game.getState();
    Serial.println("Game and Bot initialized.");
}

void render(Observation& State)
{
    display.clear(); 

    
    //update trail
    ballTrail.push_back({State.ball_X, State.ball_Y});
    if (ballTrail.size() > TRAIL_LENGTH)
        ballTrail.pop_front();

    //draw ball trail
    for (size_t i = 0; i < ballTrail.size(); ++i) {
        int x = ballTrail[i].first;
        int y = ballTrail[i].second;
        int radius = BALL_RADIUS - (TRAIL_LENGTH - i - 1); // smaller for older positions
        if (radius > 0)
            display.fillCircle(x, y, radius);
    }

    //draw ball
    display.fillCircle(State.ball_X, State.ball_Y, BALL_RADIUS);

    //draw string
    //std::string text = "Score : " + std::to_string(game.getScore());
    //display.drawString(0, 0, text.c_str());
    //text = "High Score : " + std::to_string(highScore);
    //display.drawString(54, 0, text.c_str());

    //top wall
    display.drawRect(0, 0, SCREEN_WIDTH, WALL_THICKNESS); 

    //bottom wall
    display.drawRect(0, SCREEN_HEIGHT - WALL_THICKNESS, SCREEN_WIDTH, WALL_THICKNESS); 

    //right wall
    display.drawRect(SCREEN_WIDTH - WALL_THICKNESS, 0, WALL_THICKNESS, SCREEN_HEIGHT); 

    //draw paddle
    display.drawRect(0, State.padd_Y - PADDLE_HEIGHT/2, PADDLE_THICKNESS, PADDLE_HEIGHT); 

    display.display();
}


void loop() {

    int a = bot.chooseAction(current_obs);
    switch(a)
    {
        case 0: action = Action::Stay; break;
        case 1: action = Action::Up; break;
        case 2: action = Action::Down; break;
    };
    auto [obs, reward, done] = game.step(action);
    render(obs);
    if(!first_step)
    {
        bot.update(current_obs,a, reward, obs, done);
    }
    current_obs = obs;
    first_step = false;
    delay(20);

    if (game.getScore() > highScore)
    {   
        highScore = game.getScore() ;
        Serial.println("saving new high score.");
        saveHighScore(highScore, "/highscore.bin");
    }

    if (done || game.getScore() >= MAX_SCORE) // the Qtable is kept
    {   
        int tmp_score = game.getScore();
        game.reset();
        first_step = true;
        current_obs = game.getState();
         // Flicker effect for ball and paddle
        for (int i = 0; i < 6; i++)
        {  // 6 toggles = 3 flickers
            display.clear();

            // Draw static parts (walls + score)
            std::string text = "Score : " + std::to_string((tmp_score));
            display.drawString(0, 0, text.c_str());
            text = "High Score : " + std::to_string(highScore);
            display.drawString(0, 12, text.c_str());
            display.drawRect(0, 0, SCREEN_WIDTH, WALL_THICKNESS); 
            display.drawRect(0, SCREEN_HEIGHT - WALL_THICKNESS, SCREEN_WIDTH, WALL_THICKNESS); 
            display.drawRect(SCREEN_WIDTH - WALL_THICKNESS, 0, WALL_THICKNESS, SCREEN_HEIGHT); 

            if (i % 2 == 0) {
                // Draw paddle + ball (visible phase)
                display.fillCircle(current_obs.ball_X, current_obs.ball_Y, BALL_RADIUS);
                display.drawRect(0, current_obs.padd_Y - PADDLE_HEIGHT/2, PADDLE_THICKNESS, PADDLE_HEIGHT); 
            }
            // else: leave them invisible for the blank phase

            display.display();
            delay(150); // adjust flicker speed (ms per toggle)
        }
    }

}

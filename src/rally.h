#ifndef RALLY_H
#define RALLY_H

#include <stdbool.h>
#include <stdint.h>

enum {
    RallyWidth = 128,
    RallyHeight = 64,
    RallyTickMs = 20,
    RallyOkHoldMs = 1000,
    RallyUnit = 16,
    RallyBallRadius = 1,
    RallyPlayerX = 4,
    RallyCpuX = 121,
    RallyPaddleWidth = 3,
    RallyTop = 4,
    RallyBottom = 59,
    RallyWinningScore = 7,
    RallyFramebufferBytes = RallyWidth * RallyHeight / 8,
};

typedef enum { RallyEasy, RallyMedium, RallyHard, RallyDifficultyCount } RallyDifficulty;
typedef enum { RallyCourt, RallySettings, RallyFinished } RallyScreen;
typedef enum { RallyUp, RallyDown, RallyOk, RallyBack } RallyButton;
typedef enum { RallyNoEvent, RallyPlayerHit, RallyCpuHit, RallyBallOut } RallyEvent;
typedef enum { RallyPress, RallyRelease } RallyAction;

// Horizontal ball speeds in fixed-point units per tick.
typedef struct {
    int serve, max;
} RallyBallSpeed;

typedef struct {
    int ball_x, ball_y;
    int ball_dx, ball_dy;
    int player_y, cpu_y, cpu_target, cpu_error;
    int serve_ticks, cpu_ticks;
    unsigned player_score, cpu_score;
    uint32_t rng;
    uint32_t ok_pressed_at;
    RallyDifficulty difficulty, selection;
    RallyScreen screen, return_screen;
    int8_t last_direction;
    bool direction_pending;
    bool up_held, down_held, ok_pending, ok_pressed_after_match, exit_requested;
} RallyGame;

void rally_init(RallyGame* game, uint32_t seed);
RallyEvent rally_tick(RallyGame* game);
void rally_input(RallyGame* game, RallyButton button, RallyAction action, uint32_t now_ms);
bool rally_update_input(RallyGame* game, uint32_t now_ms);
int rally_paddle_height(RallyDifficulty difficulty);
RallyBallSpeed rally_ball_speed(RallyDifficulty difficulty);
void rally_render(const RallyGame* game, uint8_t frame[RallyFramebufferBytes]);

#endif

#include "rally.h"

enum {
    CenterY = RallyHeight / 2 * RallyUnit,
    BallMinY = (RallyTop + RallyBallRadius) * RallyUnit,
    BallMaxY = (RallyBottom - RallyBallRadius) * RallyUnit,
    PlayerFace = (RallyPlayerX + RallyPaddleWidth - 1 + RallyBallRadius) * RallyUnit,
    CpuFace = (RallyCpuX - RallyBallRadius) * RallyUnit,
    PlayerSpeed = 28,
    ServeDelay = 36,
};

typedef struct {
    int height;
    RallyBallSpeed speed;
    int speed_gain;
    int cpu_speed, cpu_wakes_at, cpu_reaction, cpu_spread, cpu_lookahead;
} Difficulty;

static const Difficulty levels[RallyDifficultyCount] = {
    [RallyEasy] = {21, {10, 16}, 1, 9, 83, 10, 18, 0},
    [RallyMedium] = {17, {22, 34}, 2, 17, 63, 7, 7, 28},
    [RallyHard] = {13, {30, 43}, 3, 25, 59, 5, 5, 55},
};

int rally_paddle_height(RallyDifficulty difficulty) {
    return levels[difficulty].height;
}

RallyBallSpeed rally_ball_speed(RallyDifficulty difficulty) {
    return levels[difficulty].speed;
}

static int clamp(int value, int lower, int upper) {
    if(value < lower) return lower;
    if(value > upper) return upper;
    return value;
}

static int abs_int(int value) {
    return value < 0 ? -value : value;
}

static uint32_t next_random(RallyGame* game) {
    uint32_t x = game->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    game->rng = x;
    return x;
}

static int bounded_paddle(int y, int height) {
    int half = height / 2;
    return clamp(y, (RallyTop + half) * RallyUnit, (RallyBottom - half) * RallyUnit);
}

static void reset_cpu_aim(RallyGame* game) {
    const Difficulty* level = &levels[game->difficulty];
    game->cpu_error =
        ((int)(next_random(game) % (uint32_t)(2 * level->cpu_spread + 1)) - level->cpu_spread) *
        RallyUnit;
    game->cpu_ticks = 0;
}

static void serve(RallyGame* game, int direction, int delay, bool center_paddles) {
    int speed = rally_ball_speed(game->difficulty).serve;
    game->ball_x = RallyWidth / 2 * RallyUnit;
    game->ball_y = CenterY;
    game->ball_dx = direction * speed;
    int vertical = speed * (35 + (int)(next_random(game) % 31)) / 100;
    game->ball_dy = next_random(game) & 1 ? vertical : -vertical;
    game->serve_ticks = delay;
    game->cpu_target = CenterY;
    if(center_paddles) {
        game->player_y = CenterY;
        game->cpu_y = CenterY;
    }
    reset_cpu_aim(game);
}

static void start_match(RallyGame* game) {
    game->player_score = 0;
    game->cpu_score = 0;
    game->screen = RallyCourt;
    serve(game, next_random(game) & 1 ? 1 : -1, 60, true);
}

void rally_init(RallyGame* game, uint32_t seed) {
    *game = (RallyGame){.rng = seed ? seed : 1, .difficulty = RallyMedium};
    start_match(game);
}

static void point(RallyGame* game, bool player_scores) {
    if(player_scores) {
        game->player_score++;
    } else {
        game->cpu_score++;
    }
    if(game->player_score == RallyWinningScore || game->cpu_score == RallyWinningScore) {
        game->screen = RallyFinished;
        return;
    }
    // Serve toward the player who just conceded.
    serve(game, player_scores ? 1 : -1, ServeDelay, false);
}

static int reflect_y(int y) {
    if(y < BallMinY) return 2 * BallMinY - y;
    if(y > BallMaxY) return 2 * BallMaxY - y;
    return y;
}

static void move_paddles(RallyGame* game) {
    const Difficulty* level = &levels[game->difficulty];
    // Honor a sub-frame tap once. During a reversal the newest press wins.
    int direction = (int)game->down_held - (int)game->up_held;
    if(game->direction_pending || (game->up_held && game->down_held)) {
        direction = game->last_direction;
    }
    game->direction_pending = false;
    game->player_y = bounded_paddle(game->player_y + direction * PlayerSpeed, level->height);

    if(game->ball_dx < 0 || game->ball_x < level->cpu_wakes_at * RallyUnit ||
       game->serve_ticks > 0) {
        game->cpu_target = CenterY;
        game->cpu_ticks = 0;
    } else if(game->cpu_ticks == 0) {
        int lead = game->ball_dy * (CpuFace - game->ball_x) / game->ball_dx *
                   level->cpu_lookahead / 100;
        game->cpu_target = reflect_y(game->ball_y + lead) + game->cpu_error;
        game->cpu_ticks = level->cpu_reaction;
    } else {
        game->cpu_ticks--;
    }
    int step = clamp(game->cpu_target - game->cpu_y, -level->cpu_speed, level->cpu_speed);
    game->cpu_y = bounded_paddle(game->cpu_y + step, level->height);
}

static void move_ball_y(RallyGame* game, int delta) {
    int y_next = game->ball_y + delta;
    game->ball_y = reflect_y(y_next);
    if((y_next <= BallMinY && game->ball_dy < 0) || (y_next >= BallMaxY && game->ball_dy > 0)) {
        game->ball_dy = -game->ball_dy;
    }
}

static RallyEvent paddle_hit(RallyGame* game) {
    const Difficulty* level = &levels[game->difficulty];
    bool player_side = game->ball_dx < 0;
    int face = player_side ? PlayerFace : CpuFace;
    int distance = player_side ? game->ball_x - face : face - game->ball_x;
    int incoming = abs_int(game->ball_dx);
    if(distance <= 0 || distance > incoming) return RallyNoEvent;

    int impact_y = reflect_y(game->ball_y + game->ball_dy * distance / incoming);
    int paddle_y = player_side ? game->player_y : game->cpu_y;
    int reach = (level->height / 2 + RallyBallRadius) * RallyUnit;
    int offset = impact_y - paddle_y;
    if(abs_int(offset) > reach) return RallyNoEvent;

    int speed = clamp(incoming + level->speed_gain, level->speed.serve, level->speed.max);
    game->ball_dx = player_side ? speed : -speed;
    game->ball_y = impact_y;
    game->ball_dy = offset * (speed + speed / 4) / reach;
    if(abs_int(game->ball_dy) < 4) {
        game->ball_dy = offset < 0 || (offset == 0 && (next_random(game) & 1)) ? -4 : 4;
    }
    // Finish the fraction of the tick after contact using the outgoing velocity.
    int remaining = incoming - distance;
    game->ball_x = face + game->ball_dx * remaining / incoming;
    move_ball_y(game, game->ball_dy * remaining / incoming);
    if(player_side) reset_cpu_aim(game);
    return player_side ? RallyPlayerHit : RallyCpuHit;
}

RallyEvent rally_tick(RallyGame* game) {
    if(game->screen != RallyCourt) return RallyNoEvent;
    move_paddles(game);
    if(game->serve_ticks > 0) {
        game->serve_ticks--;
        return RallyNoEvent;
    }

    RallyEvent hit = paddle_hit(game);
    if(hit != RallyNoEvent) return hit;

    game->ball_x += game->ball_dx;
    if(game->ball_x < -RallyBallRadius * RallyUnit ||
       game->ball_x >= (RallyWidth + RallyBallRadius) * RallyUnit) {
        point(game, game->ball_x > 0);
        return RallyBallOut;
    }

    move_ball_y(game, game->ball_dy);
    return RallyNoEvent;
}

bool rally_update_input(RallyGame* game, uint32_t now_ms) {
    if(!game->ok_pending || now_ms - game->ok_pressed_at < RallyOkHoldMs) return false;

    game->ok_pending = false;
    if(game->screen != RallySettings) {
        game->return_screen = game->screen;
        game->selection = game->difficulty;
        game->screen = RallySettings;
        game->direction_pending = false;
        game->up_held = false;
        game->down_held = false;
    }
    return true;
}

void rally_input(RallyGame* game, RallyButton button, RallyAction action, uint32_t now_ms) {
    if(button == RallyBack) {
        if(action == RallyPress) game->exit_requested = true;
        return;
    }
    // Process a hold before any edge that arrived at or after its deadline.
    rally_update_input(game, now_ms);
    if(button == RallyUp || button == RallyDown) {
        bool* held = button == RallyUp ? &game->up_held : &game->down_held;
        if(action == RallyRelease) *held = false;
        if(action != RallyPress) return;
        if(game->screen == RallySettings) {
            int offset = button == RallyUp ? -1 : 1;
            game->selection = (game->selection + RallyDifficultyCount + offset) % RallyDifficultyCount;
        } else if(game->screen == RallyCourt) {
            game->last_direction = button == RallyUp ? -1 : 1;
            game->direction_pending = true;
            *held = true;
        }
        return;
    }
    if(button != RallyOk) return;
    if(action == RallyPress) {
        game->ok_pressed_at = now_ms;
        game->ok_pending = true;
        game->ok_pressed_after_match = game->screen == RallyFinished;
        return;
    }
    if(!game->ok_pending) return;
    game->ok_pending = false;
    if(game->screen == RallySettings) {
        game->screen = game->return_screen;
        if(game->difficulty != game->selection) {
            game->difficulty = game->selection;
            if(game->screen == RallyCourt) {
                serve(game, game->ball_dx < 0 ? -1 : 1, ServeDelay, true);
            }
        }
    } else if(game->ok_pressed_after_match) {
        start_match(game);
    }
}

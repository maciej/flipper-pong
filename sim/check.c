#include "rally.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { Matches = 240, MatchTickLimit = 50 * 60 * 15 };

typedef struct {
    unsigned wins, points_for, points_against, longest_rally;
    unsigned match_ticks, point_ticks;
} Results;

static void tap_ok(RallyGame* game, uint32_t now_ms) {
    rally_input(game, RallyOk, RallyPress, now_ms);
    rally_input(game, RallyOk, RallyRelease, now_ms + 100);
}

static void select_difficulty(RallyGame* game, RallyDifficulty difficulty) {
    rally_input(game, RallyOk, RallyPress, 0);
    rally_input(game, RallyOk, RallyRelease, RallyOkHoldMs);
    if(difficulty == RallyEasy) rally_input(game, RallyUp, RallyPress, RallyOkHoldMs);
    if(difficulty == RallyHard) rally_input(game, RallyDown, RallyPress, RallyOkHoldMs);
    tap_ok(game, RallyOkHoldMs);
}

static void menu_checks(void) {
    RallyGame game;
    rally_init(&game, 47);
    assert(game.difficulty == RallyMedium && game.screen == RallyCourt);
    tap_ok(&game, 0);
    assert(!rally_update_input(&game, 2000));
    assert(game.screen == RallyCourt);
    for(int i = 0; i < 80; i++) rally_tick(&game);
    rally_input(&game, RallyUp, RallyPress, 2000);
    rally_input(&game, RallyOk, RallyPress, 2100);
    int player_y = game.player_y;
    int ball_x = game.ball_x;
    for(int elapsed = 0; elapsed < 200; elapsed += RallyTickMs) {
        assert(rally_tick(&game) == RallyNoEvent);
    }
    assert(game.player_y == player_y && game.ball_x == ball_x);
    assert(!rally_update_input(&game, 2100 + 199));
    assert(game.screen == RallyCourt);
    assert(rally_update_input(&game, 2100 + 200));
    assert(game.screen == RallySettings && !game.up_held);
    assert(!rally_update_input(&game, 5000));
    rally_input(&game, RallyOk, RallyRelease, 5000);
    assert(game.screen == RallySettings);
    int paused_x = game.ball_x;
    int paused_y = game.ball_y;
    for(int i = 0; i < 50; i++) rally_tick(&game);
    assert(game.ball_x == paused_x && game.ball_y == paused_y);
    game.player_score = 3;
    game.cpu_score = 5;
    rally_input(&game, RallyUp, RallyPress, 6000);
    assert(game.selection == RallyEasy);
    rally_input(&game, RallyDown, RallyPress, 6200);
    rally_input(&game, RallyDown, RallyPress, 6400);
    assert(game.selection == RallyHard);
    tap_ok(&game, 6500);
    assert(game.screen == RallyCourt && game.difficulty == RallyHard && game.serve_ticks > 0);
    assert(game.player_score == 3 && game.cpu_score == 5);
    game.screen = RallyFinished;
    // The release reaches the deadline before the next timer check, across clock rollover.
    uint32_t pressed_at = UINT32_MAX - 100;
    rally_input(&game, RallyOk, RallyPress, pressed_at);
    rally_input(&game, RallyOk, RallyRelease, pressed_at + RallyOkHoldMs);
    assert(game.screen == RallySettings && game.return_screen == RallyFinished);
    tap_ok(&game, 1000);
    assert(game.screen == RallyFinished);
    tap_ok(&game, 1200);
    assert(game.screen == RallyCourt && game.difficulty == RallyHard);
    assert(game.player_score == 0 && game.cpu_score == 0);
}

static void paddle_input_checks(void) {
    for(int i = 0; i < 2; i++) {
        RallyGame game;
        rally_init(&game, 47);
        RallyButton first = i ? RallyUp : RallyDown;
        RallyButton reverse = i ? RallyDown : RallyUp;
        int sign = i ? -1 : 1;
        int center = game.player_y;

        // Roll onto the opposite direction before releasing the first.
        rally_input(&game, first, RallyPress, 0);
        for(int tick = 0; tick < 20; tick++) rally_tick(&game);
        int edge = game.player_y;
        assert((edge - center) * sign > 0);
        rally_input(&game, reverse, RallyPress, 410);
        rally_tick(&game);
        assert((game.player_y - edge) * sign < 0);
        rally_input(&game, first, RallyRelease, 425);
        rally_tick(&game);
        rally_input(&game, reverse, RallyRelease, 445);
        int stopped = game.player_y;
        rally_tick(&game);
        assert(game.player_y == stopped);

        // A complete tap between frames moves once.
        rally_input(&game, first, RallyPress, 461);
        rally_input(&game, first, RallyRelease, 478);
        rally_tick(&game);
        assert((game.player_y - stopped) * sign > 0);
        stopped = game.player_y;
        rally_tick(&game);
        assert(game.player_y == stopped);
    }
}

static void input_timing_checks(void) {
    RallyGame game;
    rally_init(&game, 47);
    // A direction can arrive after the hold deadline but before the timer runs.
    rally_input(&game, RallyOk, RallyPress, 0);
    rally_input(&game, RallyDown, RallyPress, RallyOkHoldMs);
    assert(game.screen == RallySettings && game.selection == RallyHard);
    rally_input(&game, RallyOk, RallyRelease, RallyOkHoldMs + 1);
    assert(game.screen == RallySettings);

    // A short press delays even the winning point until play resumes.
    rally_init(&game, 47);
    game.serve_ticks = 0;
    game.cpu_score = RallyWinningScore - 1;
    game.ball_x = -RallyBallRadius * RallyUnit;
    game.ball_dx = -22;
    rally_input(&game, RallyOk, RallyPress, 0);
    assert(rally_tick(&game) == RallyNoEvent);
    assert(game.screen == RallyCourt && game.cpu_score == RallyWinningScore - 1);
    rally_input(&game, RallyOk, RallyRelease, 199);
    assert(rally_tick(&game) == RallyBallOut);
    assert(game.screen == RallyFinished);
    tap_ok(&game, 200);
    assert(game.screen == RallyCourt);
}

static void back_checks(void) {
    const RallyScreen screens[] = {RallyCourt, RallySettings, RallyFinished};
    for(unsigned i = 0; i < sizeof(screens) / sizeof(screens[0]); i++) {
        RallyGame game;
        rally_init(&game, 47);
        game.screen = screens[i];
        rally_input(&game, RallyBack, RallyPress, 0);
        assert(game.exit_requested && game.screen == screens[i]);
    }
}

static void speed_checks(void) {
    const int gains[] = {1, 2, 3};
    int player_face = (RallyPlayerX + RallyPaddleWidth - 1 + RallyBallRadius) * RallyUnit;
    for(int i = 0; i < RallyDifficultyCount; i++) {
        RallyGame game;
        rally_init(&game, 47);
        select_difficulty(&game, (RallyDifficulty)i);
        assert(game.difficulty == (RallyDifficulty)i);

        RallyBallSpeed speed = rally_ball_speed(game.difficulty);
        assert((game.ball_dx < 0 ? -game.ball_dx : game.ball_dx) == speed.serve);
        game.serve_ticks = 0;
        int incoming = speed.serve;
        for(int hit = 0; hit < 10; hit++) {
            game.ball_x = player_face + 1;
            game.ball_y = game.player_y;
            game.ball_dx = -incoming;
            game.ball_dy = 0;
            rally_tick(&game);
            int expected = incoming + gains[i];
            if(expected > speed.max) expected = speed.max;
            assert(game.ball_dx == expected);
            incoming = game.ball_dx;
        }
        assert(incoming == speed.max);
    }
}

static void collision_checks(void) {
    RallyGame game;
    rally_init(&game, 47);
    game.serve_ticks = 0;
    int face = (RallyPlayerX + RallyPaddleWidth - 1 + RallyBallRadius) * RallyUnit;
    int reach = (rally_paddle_height(game.difficulty) / 2 + RallyBallRadius) * RallyUnit;
    game.ball_x = face + 22;
    game.ball_y = game.player_y + reach + 1;
    game.ball_dx = -22;
    game.ball_dy = 0;
    assert(rally_tick(&game) == RallyNoEvent);
    assert(game.ball_x == face && game.ball_dx < 0);
    game.down_held = true;
    rally_tick(&game);
    assert(game.ball_x < face && game.ball_dx < 0);

    // Half a tick remains after an edge hit, at the new speed on both axes.
    game.down_held = false;
    game.ball_x = face + 11;
    game.ball_y = game.player_y + reach - 5;
    game.ball_dx = -22;
    game.ball_dy = 10;
    assert(rally_tick(&game) == RallyPlayerHit);
    assert(game.ball_dx == 24 && game.ball_dy == 30);
    assert(game.ball_x == face + 12 && game.ball_y == game.player_y + reach + 15);

    game.ball_x = (RallyCpuX - RallyBallRadius) * RallyUnit - 1;
    game.ball_y = game.cpu_y;
    game.ball_dy = 0;
    assert(rally_tick(&game) == RallyCpuHit);
    assert(rally_tick(&game) == RallyNoEvent);

    game.ball_x = RallyWidth * RallyUnit;
    game.ball_dx = 22;
    assert(rally_tick(&game) == RallyBallOut);
    assert(rally_tick(&game) == RallyNoEvent);
}

static bool pixel(const uint8_t* frame, int x, int y) {
    return frame[y * (RallyWidth / 8) + x / 8] & (1u << (x % 8));
}

static void render_checks(void) {
    RallyGame game;
    rally_init(&game, 4);
    uint8_t frame[RallyFramebufferBytes];
    uint8_t other[RallyFramebufferBytes];
    rally_render(&game, frame);
    assert(pixel(frame, RallyPlayerX, 32) && pixel(frame, RallyCpuX, 32));
    assert(pixel(frame, RallyWidth / 2, 31));
    rally_input(&game, RallyOk, RallyPress, 0);
    rally_update_input(&game, RallyOkHoldMs);
    rally_render(&game, other);
    assert(memcmp(frame, other, sizeof(frame)) != 0);
    assert(pixel(other, 2, 27));
    rally_input(&game, RallyDown, RallyPress, RallyOkHoldMs);
    rally_render(&game, frame);
    assert(pixel(frame, 2, 38) && !pixel(frame, 2, 27));
    assert(pixel(frame, 41, 29));
    // Both readings update while Medium is still active.
    assert(pixel(other, 65, 25) != pixel(frame, 65, 25));
    assert(pixel(other, 59, 46) != pixel(frame, 59, 46));

    rally_init(&game, 4);
    game.serve_ticks = 0;
    game.ball_x = -1;
    rally_render(&game, frame);
    assert(pixel(frame, 0, 32) && !pixel(frame, 1, 32));
    game.ball_x = RallyWidth * RallyUnit;
    rally_render(&game, frame);
    assert(pixel(frame, RallyWidth - 1, 32));
}

// A virtual player refreshes its aim periodically and only moves at the D-pad speed.
// Expected impact includes rail bounces, with a deliberate aim error per return.
static int player_aim(const RallyGame* game, int lead, int error) {
    int face = (RallyPlayerX + RallyPaddleWidth - 1 + RallyBallRadius) * RallyUnit;
    int y = game->ball_y + game->ball_dy * (face - game->ball_x) / game->ball_dx * lead / 100;
    int top = (RallyTop + RallyBallRadius) * RallyUnit;
    int bottom = (RallyBottom - RallyBallRadius) * RallyUnit;
    while(y < top || y > bottom) {
        y = y < top ? 2 * top - y : 2 * bottom - y;
    }
    return y + error * RallyUnit;
}

static Results simulate(RallyDifficulty difficulty, int reaction, int lead, int spread) {
    Results result = {0};
    for(unsigned seed = 1; seed <= Matches; seed++) {
        RallyGame game;
        rally_init(&game, seed * 2654435761u);
        select_difficulty(&game, difficulty);
        int target = game.player_y;
        unsigned point_ticks = 0;
        unsigned previous_total = 0;
        unsigned tick;
        for(tick = 0; tick < MatchTickLimit && game.screen == RallyCourt; tick++) {
            if(tick % (unsigned)reaction == 0) {
                int aim_error = (int)((seed * 7 + tick / (unsigned)reaction * 13) %
                                      (unsigned)(2 * spread + 1)) - spread;
                if(game.ball_dx < 0 && game.serve_ticks == 0 && game.ball_x < 91 * RallyUnit) {
                    target = player_aim(&game, lead, aim_error);
                } else {
                    target = (RallyHeight / 2) * RallyUnit;
                }
            }
            game.up_held = target < game.player_y - RallyUnit;
            game.down_held = target > game.player_y + RallyUnit;
            if(game.serve_ticks == 0) point_ticks++;
            rally_tick(&game);
            assert(game.ball_y >= (RallyTop + RallyBallRadius) * RallyUnit);
            assert(game.ball_y <= (RallyBottom - RallyBallRadius) * RallyUnit);
            unsigned total = game.player_score + game.cpu_score;
            if(total != previous_total) {
                if(point_ticks > result.longest_rally) result.longest_rally = point_ticks;
                result.point_ticks += point_ticks;
                point_ticks = 0;
                previous_total = total;
            }
        }
        assert(tick < MatchTickLimit && game.screen == RallyFinished);
        result.wins += game.player_score == RallyWinningScore;
        result.points_for += game.player_score;
        result.points_against += game.cpu_score;
        result.match_ticks += tick;
    }
    return result;
}

int main(void) {
    menu_checks();
    paddle_input_checks();
    input_timing_checks();
    back_checks();
    speed_checks();
    collision_checks();
    render_checks();
    const char* names[] = {"Easy", "Medium", "Hard"};
    double shares[RallyDifficultyCount];
    for(int i = 0; i < RallyDifficultyCount; i++) {
        RallyDifficulty level = i;
        Results result = simulate(level, 12, 72, 10);
        unsigned points = result.points_for + result.points_against;
        shares[i] = (double)result.points_for / points;
        printf("%-6s %3u/%d wins, %5.1f%% points won, %.1fs avg rally / %.1fs longest, %.1fs avg match\n",
               names[i], result.wins, Matches, shares[i] * 100,
               (double)result.point_ticks * RallyTickMs / (points * 1000),
               (double)result.longest_rally * RallyTickMs / 1000,
               (double)result.match_ticks * RallyTickMs / (Matches * 1000));
    }
    Results beginner = simulate(RallyEasy, 16, 50, 13);
    Results expert = simulate(RallyHard, 8, 92, 4);
    printf("Beginner model on Easy: %u/%d wins. Expert model on Hard: %u/%d wins.\n",
           beginner.wins, Matches, expert.wins, Matches);
    assert(shares[RallyEasy] > shares[RallyMedium] + 0.1);
    assert(shares[RallyMedium] > shares[RallyHard] + 0.1);
    assert(beginner.wins > Matches / 2);
    assert(expert.wins > Matches / 2);
    return 0;
}

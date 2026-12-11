#include "rally.h"

#include <stdio.h>
#include <string.h>

static const uint8_t letter_rows[26][7] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30},
    {14, 17, 16, 16, 16, 17, 14}, {30, 17, 17, 17, 17, 17, 30},
    {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
    {14, 17, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17},
    {14, 4, 4, 4, 4, 4, 14},      {7, 2, 2, 2, 18, 18, 12},
    {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17},
    {14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16},
    {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
    {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},
    {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4},
    {17, 17, 17, 21, 21, 21, 10}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},
};

static const uint8_t digit_rows[10][7] = {
    {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},
    {14, 17, 1, 2, 4, 8, 31},    {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},    {31, 16, 16, 30, 1, 1, 30},
    {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
    {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
};

static void rectangle(uint8_t* frame, int x, int y, int width, int height, bool black) {
    for(int row = y; row < y + height; row++) {
        if(row < 0 || row >= RallyHeight) continue;
        for(int col = x; col < x + width; col++) {
            if(col < 0 || col >= RallyWidth) continue;
            uint8_t* byte = &frame[row * (RallyWidth / 8) + col / 8];
            unsigned mask = 1u << (col % 8);
            if(black) {
                *byte |= mask;
            } else {
                *byte &= ~mask;
            }
        }
    }
}

static void text(uint8_t* frame, int x, int y, const char* string, int size, bool black) {
    static const uint8_t dash[7] = {0, 0, 0, 31, 0, 0, 0};
    static const uint8_t slash[7] = {1, 1, 2, 4, 8, 16, 16};
    for(; *string; string++, x += 6 * size) {
        const uint8_t* rows = NULL;
        if(*string >= 'A' && *string <= 'Z') rows = letter_rows[*string - 'A'];
        if(*string >= '0' && *string <= '9') rows = digit_rows[*string - '0'];
        if(*string == '-') rows = dash;
        if(*string == '/') rows = slash;
        if(!rows) continue;
        for(int row = 0; row < 7; row++) {
            for(int col = 0; col < 5; col++) {
                if(rows[row] & (16u >> col)) {
                    rectangle(frame, x + col * size, y + row * size, size, size, black);
                }
            }
        }
    }
}

static void centered(uint8_t* frame, int y, const char* string, int size, bool black) {
    int width = ((int)strlen(string) * 6 - 1) * size;
    text(frame, (RallyWidth - width) / 2, y, string, size, black);
}

static void draw_score(uint8_t* frame, const RallyGame* game, int y) {
    char score[] = {(char)('0' + game->player_score), ' ', '-', ' ',
                    (char)('0' + game->cpu_score), '\0'};
    centered(frame, y, score, 2, true);
}

static void court(const RallyGame* game, uint8_t* frame) {
    rectangle(frame, 0, RallyTop - 1, RallyWidth, 1, true);
    rectangle(frame, 0, RallyBottom + 1, RallyWidth, 1, true);
    bool show_hint = game->serve_ticks > 0 && game->player_score == 0 && game->cpu_score == 0;
    for(int y = RallyTop + 1; y < RallyBottom; y += 4) {
        if(y < 19 || (y > 45 && (!show_hint || y > 55))) {
            rectangle(frame, 63, y, 1, 2, true);
        }
    }
    int height = rally_paddle_height(game->difficulty);
    rectangle(frame, RallyPlayerX, game->player_y / RallyUnit - height / 2, RallyPaddleWidth, height, true);
    rectangle(frame, RallyCpuX, game->cpu_y / RallyUnit - height / 2, RallyPaddleWidth, height, true);

    draw_score(frame, game, 25);
    if(game->serve_ticks > 0) {
        if(show_hint) {
            centered(frame, 49, "HOLD OK FOR SETTINGS", 1, true);
        }
        int width = (game->serve_ticks + 2) / 3;
        rectangle(frame, 64 - width / 2, 43, width, 1, true);
        return;
    }

    // Floor negative positions while the last column of the ball is visible.
    int x = (game->ball_x + RallyBallRadius * RallyUnit) / RallyUnit - RallyBallRadius;
    int y = game->ball_y / RallyUnit;
    if(x >= 32 && x <= 95 && y >= 23 && y <= 40) {
        rectangle(frame, x - 2, y - 2, 5, 5, false);
    }
    rectangle(frame, x - RallyBallRadius, y - RallyBallRadius, 3, 3, true);
}

static int pixels_per_second(int speed) {
    int divisor = RallyUnit * RallyTickMs;
    return (speed * 1000 + divisor / 2) / divisor;
}

static void settings(const RallyGame* game, uint8_t* frame) {
    static const char* const names[] = {"EASY", "MEDIUM", "HARD"};
    centered(frame, 3, "DIFFICULTY", 1, true);
    rectangle(frame, 9, 12, 110, 1, true);
    for(int i = 0; i < RallyDifficultyCount; i++) {
        int y = 16 + i * 11;
        bool selected = i == (int)game->selection;
        if(selected) rectangle(frame, 2, y - 1, 44, 9, true);
        text(frame, 4, y, names[i], 1, !selected);
        if(i == (int)game->difficulty) rectangle(frame, 41, y + 2, 3, 3, !selected);
    }

    rectangle(frame, 49, 16, 1, 36, true);
    char value[24];
    text(frame, 55, 16, "PADDLE SIZE", 1, true);
    snprintf(value, sizeof(value), "%d PX", rally_paddle_height(game->selection));
    text(frame, 55, 25, value, 1, true);

    RallyBallSpeed speed = rally_ball_speed(game->selection);
    text(frame, 55, 36, "BALL SPEED", 1, true);
    snprintf(value, sizeof(value), "%d-%d PX/S", pixels_per_second(speed.serve), pixels_per_second(speed.max));
    text(frame, 55, 45, value, 1, true);

    centered(frame, 56, "OK APPLY   BACK EXIT", 1, true);
}

void rally_render(const RallyGame* game, uint8_t frame[RallyFramebufferBytes]) {
    memset(frame, 0, RallyFramebufferBytes);
    if(game->screen == RallySettings) {
        settings(game, frame);
    } else if(game->screen == RallyFinished) {
        centered(frame, 8, game->player_score > game->cpu_score ? "YOU WIN" : "CPU WINS", 1, true);
        draw_score(frame, game, 24);
        centered(frame, 50, "OK REMATCH", 1, true);
    } else {
        court(game, frame);
    }
}

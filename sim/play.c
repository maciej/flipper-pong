#include "rally.h"

#include <SDL.h>
#include <stdio.h>
#include <time.h>

enum { LongPressMs = 500 };

static bool map_key(SDL_Keycode key, RallyButton* button) {
    switch(key) {
    case SDLK_UP: *button = RallyUp; return true;
    case SDLK_DOWN: *button = RallyDown; return true;
    case SDLK_RETURN: *button = RallyOk; return true;
    case SDLK_ESCAPE: *button = RallyBack; return true;
    default: return false;
    }
}

static void show(SDL_Renderer* renderer, SDL_Texture* texture, const RallyGame* game) {
    uint8_t frame[RallyFramebufferBytes];
    uint32_t pixels[RallyWidth * RallyHeight];
    rally_render(game, frame);
    for(int i = 0; i < RallyWidth * RallyHeight; i++) {
        pixels[i] = frame[i / 8] & (1u << (i % 8)) ? 0xFF21180E : 0xFFFFAA51;
    }
    SDL_UpdateTexture(texture, NULL, pixels, RallyWidth * (int)sizeof(uint32_t));
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
}

int main(void) {
    if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    SDL_Window* window = SDL_CreateWindow("Paddle Rally", SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED, RallyWidth * 5, RallyHeight * 5, SDL_WINDOW_RESIZABLE);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1, 0) : NULL;
    SDL_Texture* texture = renderer ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING, RallyWidth, RallyHeight) : NULL;
    int status = texture ? 0 : 1;
    if(!texture) {
        fprintf(stderr, "%s\n", SDL_GetError());
    } else {
        SDL_RenderSetLogicalSize(renderer, RallyWidth, RallyHeight);
        puts("Up/Down move. Hold Return for settings, tap to apply or rematch. Esc backs out.");
        RallyGame game;
        rally_init(&game, (uint32_t)time(NULL));
        uint64_t deadline = SDL_GetTicks64();
        uint64_t ok_at = 0;
        bool ok_down = false;
        bool ok_long = false;
        while(!game.exit_requested) {
            uint64_t now = SDL_GetTicks64();
            if(ok_down && !ok_long && now - ok_at >= LongPressMs) {
                rally_input(&game, RallyOk, RallyLong);
                ok_long = true;
            }
            SDL_Event event;
            while(SDL_PollEvent(&event)) {
                if(event.type == SDL_QUIT) game.exit_requested = true;
                if(event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    rally_input(&game, RallyUp, RallyRelease);
                    rally_input(&game, RallyDown, RallyRelease);
                    ok_down = false;
                }
                if(event.type != SDL_KEYDOWN && event.type != SDL_KEYUP) continue;
                RallyButton button;
                if(event.key.repeat || !map_key(event.key.keysym.sym, &button)) continue;
                bool pressed = event.type == SDL_KEYDOWN;
                if(button == RallyOk) {
                    if(pressed) {
                        ok_down = true;
                        ok_long = false;
                        ok_at = now;
                    } else {
                        if(ok_down && !ok_long) rally_input(&game, RallyOk, RallyShort);
                        ok_down = false;
                    }
                } else {
                    rally_input(&game, button, pressed ? RallyPress : RallyRelease);
                    if(!pressed && button == RallyBack) rally_input(&game, button, RallyShort);
                }
            }
            if(now >= deadline) {
                rally_tick(&game);
                deadline += RallyTickMs;
                if(now > deadline + RallyTickMs) deadline = now + RallyTickMs;
                show(renderer, texture, &game);
            }
            SDL_Delay(2);
        }
    }

    if(texture) SDL_DestroyTexture(texture);
    if(renderer) SDL_DestroyRenderer(renderer);
    if(window) SDL_DestroyWindow(window);
    SDL_Quit();
    return status;
}

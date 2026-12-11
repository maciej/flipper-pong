#include "rally.h"

#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <input/input.h>

typedef struct {
    FuriMutex* lock;
    FuriMessageQueue* input;
    uint8_t pixels[RallyFramebufferBytes];
} Display;

typedef struct {
    RallyButton button;
    RallyAction action;
    uint32_t at;
} ButtonEvent;

static void draw(Canvas* canvas, void* context) {
    Display* display = context;
    canvas_clear(canvas);
    canvas_set_color(canvas, ColorBlack);
    furi_mutex_acquire(display->lock, FuriWaitForever);
    canvas_draw_xbm(canvas, 0, 0, RallyWidth, RallyHeight, display->pixels);
    furi_mutex_release(display->lock);
}

static void input(InputEvent* event, void* context) {
    Display* display = context;
    if(event->type != InputTypePress && event->type != InputTypeRelease) return;
    if(event->key == InputKeyBack) {
        if(event->type != InputTypePress) return;
    } else {
        if(event->key != InputKeyUp && event->key != InputKeyDown && event->key != InputKeyOk) return;
        // Keep the last slot available for Back when the controls fill the queue.
        if(furi_message_queue_get_space(display->input) <= 1) return;
    }
    static const RallyButton buttons[] = {
        [InputKeyUp] = RallyUp,
        [InputKeyDown] = RallyDown,
        [InputKeyOk] = RallyOk,
        [InputKeyBack] = RallyBack,
    };
    ButtonEvent button = {
        .button = buttons[event->key],
        .action = event->type == InputTypePress ? RallyPress : RallyRelease,
        .at = furi_get_tick(),
    };
    furi_message_queue_put(display->input, &button, 0);
}

int32_t paddle_rally_app(void* context) {
    UNUSED(context);
    Display display = {
        .lock = furi_mutex_alloc(FuriMutexTypeNormal),
        .input = furi_message_queue_alloc(33, sizeof(ButtonEvent)),
    };
    RallyGame game;
    rally_init(&game, furi_hal_random_get());
    rally_render(&game, display.pixels);

    ViewPort* viewport = view_port_alloc();
    view_port_draw_callback_set(viewport, draw, &display);
    view_port_input_callback_set(viewport, input, &display);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, viewport, GuiLayerFullscreen);

    uint32_t period = furi_ms_to_ticks(RallyTickMs);
    uint32_t deadline = furi_get_tick() + period;
    while(true) {
        ButtonEvent event;
        int32_t remaining = (int32_t)(deadline - furi_get_tick());
        uint32_t wait = remaining > 0 ? (uint32_t)remaining : 0;
        bool changed = false;
        while(furi_message_queue_get(display.input, &event, wait) == FuriStatusOk) {
            rally_input(&game, event.button, event.action, event.at);
            changed = true;
            wait = 0;
            if(game.exit_requested) break;
        }
        if(game.exit_requested) break;
        uint32_t now = furi_get_tick();
        if(rally_update_input(&game, now)) changed = true;
        if((int32_t)(now - deadline) >= 0) {
            if(game.screen == RallyCourt) {
                rally_tick(&game);
                changed = true;
            }
            deadline += period;
            // Do not fast-forward a rally if firmware stalls for more than two frames.
            if((int32_t)(now - deadline) >= (int32_t)period) deadline = now + period;
        }
        if(changed) {
            furi_mutex_acquire(display.lock, FuriWaitForever);
            rally_render(&game, display.pixels);
            furi_mutex_release(display.lock);
            view_port_update(viewport);
        }
    }

    gui_remove_view_port(gui, viewport);
    view_port_free(viewport);
    furi_record_close(RECORD_GUI);
    furi_message_queue_free(display.input);
    furi_mutex_free(display.lock);
    return 0;
}

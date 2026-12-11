#include "rally.h"

#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <input/input.h>

enum { InputChanged = 1u << 0 };

typedef struct {
    FuriMutex* lock;
    FuriThreadId app_thread;
    RallyGame game;
    uint8_t pixels[RallyFramebufferBytes];
} RallyApp;

static void draw(Canvas* canvas, void* context) {
    RallyApp* app = context;
    canvas_clear(canvas);
    canvas_set_color(canvas, ColorBlack);
    furi_mutex_acquire(app->lock, FuriWaitForever);
    canvas_draw_xbm(canvas, 0, 0, RallyWidth, RallyHeight, app->pixels);
    furi_mutex_release(app->lock);
}

static void input(InputEvent* event, void* context) {
    RallyApp* app = context;
    if(event->type != InputTypePress && event->type != InputTypeRelease) return;
    if(event->key == InputKeyBack) {
        if(event->type != InputTypePress) return;
    } else {
        if(event->key != InputKeyUp && event->key != InputKeyDown && event->key != InputKeyOk) return;
    }
    static const RallyButton buttons[] = {
        [InputKeyUp] = RallyUp,
        [InputKeyDown] = RallyDown,
        [InputKeyOk] = RallyOk,
        [InputKeyBack] = RallyBack,
    };
    RallyAction action = event->type == InputTypePress ? RallyPress : RallyRelease;
    // Apply each edge before notifying the app thread. Only redraw requests can coalesce.
    furi_mutex_acquire(app->lock, FuriWaitForever);
    rally_input(&app->game, buttons[event->key], action, furi_get_tick());
    furi_mutex_release(app->lock);
    furi_thread_flags_set(app->app_thread, InputChanged);
}

int32_t paddle_rally_app(void* context) {
    UNUSED(context);
    RallyApp app = {
        .lock = furi_mutex_alloc(FuriMutexTypeNormal),
        .app_thread = furi_thread_get_current_id(),
    };
    rally_init(&app.game, furi_hal_random_get());
    rally_render(&app.game, app.pixels);

    ViewPort* viewport = view_port_alloc();
    view_port_draw_callback_set(viewport, draw, &app);
    view_port_input_callback_set(viewport, input, &app);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, viewport, GuiLayerFullscreen);

    uint32_t period = furi_ms_to_ticks(RallyTickMs);
    uint32_t deadline = furi_get_tick() + period;
    while(true) {
        int32_t remaining = (int32_t)(deadline - furi_get_tick());
        uint32_t wait = remaining > 0 ? (uint32_t)remaining : 0;
        uint32_t flags = furi_thread_flags_wait(InputChanged, FuriFlagWaitAny, wait);
        bool changed = !(flags & FuriFlagError);

        furi_mutex_acquire(app.lock, FuriWaitForever);
        if(app.game.exit_requested) {
            furi_mutex_release(app.lock);
            break;
        }
        uint32_t now = furi_get_tick();
        if(rally_update_input(&app.game, now)) changed = true;
        if((int32_t)(now - deadline) >= 0) {
            if(app.game.screen == RallyCourt) {
                rally_tick(&app.game);
                changed = true;
            }
            deadline += period;
            // Do not fast-forward a rally if firmware stalls for more than two frames.
            if((int32_t)(now - deadline) >= (int32_t)period) deadline = now + period;
        }
        if(changed) rally_render(&app.game, app.pixels);
        furi_mutex_release(app.lock);
        if(changed) view_port_update(viewport);
    }

    gui_remove_view_port(gui, viewport);
    view_port_free(viewport);
    furi_record_close(RECORD_GUI);
    furi_mutex_free(app.lock);
    return 0;
}

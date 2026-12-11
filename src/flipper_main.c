#include "rally.h"

#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <input/input.h>
#include <notification/notification_messages.h>

static const NotificationMessage hit_tone = {
    .type = NotificationMessageTypeSoundOn,
    .data.sound = {.frequency = 880.0f, .volume = 0.15f},
};
static const NotificationMessage out_tone = {
    .type = NotificationMessageTypeSoundOn,
    .data.sound = {.frequency = 330.0f, .volume = 0.15f},
};
// Override all three channels, including the green charging indicator.
static const NotificationSequence player_color = {
    &message_red_0, &message_green_0, &message_blue_255, &message_do_not_reset, NULL};
static const NotificationSequence cpu_color = {
    &message_red_255, &message_green_0, &message_blue_0, &message_do_not_reset, NULL};
static const NotificationSequence paddle_hit = {&hit_tone, &message_delay_25, NULL};
static const NotificationSequence ball_out = {&out_tone, &message_delay_100, NULL};

static void feedback(NotificationApp* notifications, RallyEvent event) {
    switch(event) {
    case RallyPlayerHit:
    case RallyCpuHit:
        notification_message(notifications, event == RallyPlayerHit ? &player_color : &cpu_color);
        notification_message(notifications, &paddle_hit);
        break;
    case RallyBallOut: notification_message(notifications, &ball_out); break;
    case RallyNoEvent: break;
    }
}

enum { InputChanged = 1u << 0 };

typedef struct {
    FuriMutex* lock;
    FuriThreadId app_thread;
    RallyGame game;
    bool remote_up, remote_down;
    uint8_t pixels[RallyFramebufferBytes];
} RallyApp;

// Sample active-low switches each frame so a late or lost edge cannot latch
// movement. Remote controls have no physical switch and use GUI events.
static void sample_directions(RallyApp* app) {
    bool flipped = furi_hal_rtc_is_flag_set(FuriHalRtcFlagHandOrient);
    bool up = !furi_hal_gpio_read(&gpio_button_up);
    bool down = !furi_hal_gpio_read(&gpio_button_down);
    if(!app->remote_up) app->game.up_held = flipped ? down : up;
    if(!app->remote_down) app->game.down_held = flipped ? up : down;
}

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
    RallyButton button;
    switch(event->key) {
    case InputKeyUp: button = RallyUp; break;
    case InputKeyDown: button = RallyDown; break;
    case InputKeyOk: button = RallyOk; break;
    case InputKeyBack: button = RallyBack; break;
    default: return;
    }
    RallyAction action = event->type == InputTypePress ? RallyPress : RallyRelease;
    // Apply each edge before notifying the app thread. Only redraw requests can coalesce.
    furi_mutex_acquire(app->lock, FuriWaitForever);
    rally_input(&app->game, button, action, furi_get_tick());
    bool remote = event->sequence_source == INPUT_SEQUENCE_SOURCE_SOFTWARE && action == RallyPress;
    if(button == RallyUp) app->remote_up = remote;
    if(button == RallyDown) app->remote_down = remote;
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
    NotificationApp* notifications = furi_record_open(RECORD_NOTIFICATION);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, viewport, GuiLayerFullscreen);

    uint32_t period = furi_ms_to_ticks(RallyTickMs);
    uint32_t deadline = furi_get_tick() + period;
    while(true) {
        int32_t remaining = (int32_t)(deadline - furi_get_tick());
        uint32_t wait = remaining > 0 ? (uint32_t)remaining : 0;
        uint32_t flags = furi_thread_flags_wait(InputChanged, FuriFlagWaitAny, wait);
        RallyEvent event = RallyNoEvent;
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
                sample_directions(&app);
                event = rally_tick(&app.game);
                changed = true;
            }
            deadline += period;
            // Do not fast-forward a rally if firmware stalls for more than two frames.
            if((int32_t)(now - deadline) >= (int32_t)period) deadline = now + period;
        }
        if(changed) rally_render(&app.game, app.pixels);
        furi_mutex_release(app.lock);
        if(changed) view_port_update(viewport);
        feedback(notifications, event);
    }

    gui_remove_view_port(gui, viewport);
    view_port_free(viewport);
    furi_record_close(RECORD_GUI);
    // Restore the system LED and finish queued notifications before unloading the FAP.
    notification_message_block(notifications, &sequence_reset_rgb);
    furi_record_close(RECORD_NOTIFICATION);
    furi_mutex_free(app.lock);
    return 0;
}

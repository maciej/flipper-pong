# Paddle Rally

A single-player paddle game for Flipper Zero. Your paddle is on the left and
the CPU is on the right. First to seven wins.

- **Up / Down** move your paddle. Aim near a paddle edge to send the ball back at a steeper angle.
- **Press OK** to pause immediately. Release before 200 ms to resume, or keep
  holding to open difficulty settings. Choose Easy, Medium, or Hard with Up / Down.
  Tap OK to apply and return to the game.
- **Tap OK** after a match for a rematch.
- **Press Back** on any screen to quit and return to the previous Flipper screen.

Medium is the default. Settings preview the paddle height and the ball's
horizontal speed range for the selected difficulty. The ball speeds up on each
paddle hit, with larger increases at higher difficulties. Difficulty also affects
the CPU's reaction. Applying a different difficulty starts a fresh serve and
keeps the current score.

## Flipper

Each paddle hit makes a short, quiet tick. The LED stays blue after your
return and red after the CPU’s until the next hit or you quit. A lower, longer tone marks
the ball going out on either side.

Install [uFBT](https://github.com/flipperdevices/flipperzero-ufbt) and select the
SDK that matches your Flipper's firmware. Run `ufbt` from the repository root.
Copy `dist/paddle_rally.fap` to the SD card's `apps/Games` folder, or run
`ufbt launch` with the Flipper connected over USB.

## Mac simulator

Install SDL2 and pkg-config (`brew install sdl2 pkgconf`), then run `make sim`.
Use the arrow keys, Return for OK, and Escape for Back. The simulator uses the
same game logic and 128 × 64 framebuffer as the Flipper.

Run `make check` for headless tests and deterministic match simulations. The
match results compare virtual players and serve as a tuning check.

[MIT license](LICENSE).

/*
 * frame60.c - 60 pictures a second in a mission, the game's speed unchanged
 * (game.frame_rate, OPTIONS > PC SETTING > FRAME RATE).
 *
 * The game's logic steps 60 times a second already. Its frame function in a
 * mission (0x00023800: the drive, its pause and result screens, replays)
 * draws the scene once, runs up to two steps, sets the camera up and swaps on
 * every second vblank [verified: the decompile and the generated code; the
 * loop is at 0x00023920 to 0x00023AAD, ebx counts its steps]. So 60 pictures
 * need no change to the logic at all: one step for each, and a swap on every
 * vblank. What that takes:
 *
 * - Direct3D's own swap interval ([0x0013C20C], 2 here: 0x00130780 and
 *   0x00130970 put it into the push buffer) is 1 while the frame runs.
 * - The loop ends after its first step. Not when the logic is behind the
 *   clock, so a PC that cannot draw 60 loses pictures and not speed; and not
 *   when the step changed the game's state ([frame + 0x4C]), because the
 *   next state's first step makes what the next picture draws: without it,
 *   leaving a mission drew a scene already freed. At 30 a button's press is
 *   seen by a picture's first step only, so a second one always follows.
 * - The step's index (0 or 1, the argument of 0x00019180) goes on
 *   alternating over the pictures.
 * - The sound manager is told 1/30 s for each picture by the main loop
 *   (0x000123A0); it gets the time of the steps that ran.
 *
 * The front end (title, main menu, garage, demo: 0x00013600) is another frame
 * function with a clock of 1/30 s for each picture. It stays at 30.
 *
 * One step for each picture, the way to end the loop and the state's change
 * are from Maslin0's DoubleSteal-XBERecomp (github.com/Maslin0, commits
 * c9a93d1 and ab50865), which had 60 first; the code here is this port's own.
 */
#include "frame60.h"

#include <SDL.h>
#include <stdio.h>

#include "recomp_types.h"
#include "platform/recomp_env.h"

#define SWAP_INTERVAL 0x0013C20Cu       /* Direct3D's, 1 = every vblank */
#define FRAME_STATE   0x4Cu             /* in the frame function's object */
#define STEP_SECONDS  (1.0 / 60.0)

int ds2_frame_rate = 30;

static int      s_on;                   /* this picture is one of 60 */
static int      s_ours;                 /* the main loop's last frame was a mission's */
static uint32_t s_frame, s_state;       /* its object, the state it began in */
static uint32_t s_interval;             /* the game's own */
static int      s_steps;                /* the steps it has run */
static int      s_want;                 /* the steps it should run */
static uint32_t s_index;                /* the next step's index */
static double   s_behind;               /* steps the logic is behind the clock */
static Uint64   s_last;                 /* when the last picture began, 0: none */

/* RECOMP_TRACE=steps: each second, the logic's steps and the pictures, and
 * each change of the frame's state with the steps and seconds so far. */
static int s_log = -1;
static unsigned long long s_total;

static void step_log(Uint64 now, Uint64 hz)
{
    static Uint64 from, first;
    static unsigned steps, pictures, twos;
    static uint32_t state = ~0u;

    if (s_log < 0) {
        const char *e = recomp_env(RENV_STEP_LOG);
        s_log = e && *e && *e != '0';
    }
    if (!s_log)
        return;
    if (!first)
        first = now;
    s_total += (unsigned)s_steps;
    if (MEM32(s_frame + FRAME_STATE) != state) {
        state = MEM32(s_frame + FRAME_STATE);
        fprintf(stderr, "[STEPS] state %u at step %llu, %.2f s\n", state, s_total,
                (double)(now - first) / (double)hz);
    }
    if (from && now - from >= hz) {
        double s = (double)(now - from) / (double)hz;
        fprintf(stderr, "[STEPS] %.1f steps/s, %.1f pictures/s, %u with two steps, state %u"
                " (frame rate %d)\n", steps / s, pictures / s, twos, state, ds2_frame_rate);
        steps = pictures = twos = 0;
        from = now;
    }
    if (!from)
        from = now;
    steps += (unsigned)s_steps;
    twos += s_steps > 1;
    pictures++;
}

void ds2_frame_begin(uint32_t frame)
{
    const Uint64 now = SDL_GetPerformanceCounter(), hz = SDL_GetPerformanceFrequency();

    s_frame = frame;
    s_state = MEM32(frame + FRAME_STATE);
    s_on = ds2_frame_rate >= 60;
    s_want = 2;
    if (s_on) {
        /* How far the last picture put the logic behind. A pause or a load is
         * let go. The hundredth taken off keeps a display of 59.94 Hz at one
         * step for each picture: its thousandth never adds up to a step. */
        double took = s_last ? (double)(now - s_last) / (double)hz / STEP_SECONDS : 1.0;
        if (!s_last || took > 6.0)
            s_behind = 0.0;
        else
            s_behind = (s_behind + took - s_steps) * 0.99;
        if (s_behind > 2.0)
            s_behind = 2.0;
        if (s_behind < -1.0)
            s_behind = -1.0;
        s_want = s_behind >= 0.75 ? 2 : 1;
        s_interval = MEM32(SWAP_INTERVAL);
        MEM32(SWAP_INTERVAL) = 1;
    }
    s_last = s_on ? now : 0;
    s_steps = 0;
}

void ds2_frame_end(void)
{
    if (s_on)
        MEM32(SWAP_INTERVAL) = s_interval;
    s_ours = 1;
    step_log(SDL_GetPerformanceCounter(), SDL_GetPerformanceFrequency());
}

uint32_t ds2_step_index(uint32_t index)
{
    if (s_on)
        index = s_index;
    s_index = (index + 1) & 1;
    return index;
}

uint32_t ds2_step_done(uint32_t count)
{
    s_steps++;
    if (s_on && count == 0 && s_want == 1 && MEM32(s_frame + FRAME_STATE) == s_state)
        return 1;
    return count;
}

float ds2_picture_seconds(float seconds)
{
    if (s_ours && s_on)
        seconds = (float)(s_steps * STEP_SECONDS);
    s_ours = 0;
    return seconds;
}

/* solr1_raw.h -- Thrustmaster SOL-R1 (original / Viper grip) as a raw SDL joystick.
 *
 * SDL's game-controller mapping database has no SOL-R1 entry, so the stick
 * only ever appears as a plain joystick. This header is the one place that
 * knows its layout, shared by the flight cabinets (Air Combat 22 through
 * ss22_input.c, Prop Cycle through src/input.c, Starblade through
 * twin_stick.c + sb_input.c). Only the 7 flight semantics are mapped --
 * Pitch, Roll, Throttle, Trigger1, Trigger2, Hat1, Hat2 -- plus the
 * cabinet's Coin/Start on the base's square buttons, without which a
 * stick-only player cannot start a game. The rest of base 1-23 is not
 * mapped. Original and Viper grips share the base and the first grip
 * buttons, so one profile serves both; the grip is only named.
 *
 * Numbering is joy.cpl's, used directly: SDL button index = joy.cpl - 1.
 * Axes X/Y/Z are SDL axes 0/1/2. Trigger1/2 are joy.cpl 24/25 on both
 * grips: original trigger stages 1/2; Viper TG1 (24) guns and the
 * grip-top button 25 missiles. Viper TG2 is joy.cpl 29, not mapped.
 */
#ifndef ENG_SOLR1_RAW_H
#define ENG_SOLR1_RAW_H
#include <SDL2/SDL.h>
#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>

enum {
    SOLR1_AXIS_ROLL = 0,        /* X */
    SOLR1_AXIS_PITCH = 1,       /* Y (forward = negative) */
    SOLR1_AXIS_THROTTLE = 2,    /* Z */
    SOLR1_BTN_TRIGGER1 = 24 - 1,/* joy.cpl 24 */
    SOLR1_BTN_TRIGGER2 = 25 - 1,/* joy.cpl 25 */
    /* Base square buttons (5 6 7 8 all suit Coin/Start): left column
     * coins, right column starts, both rows work. */
    SOLR1_BTN_COIN_A = 5 - 1,   /* joy.cpl 5 */
    SOLR1_BTN_START_A = 6 - 1,  /* joy.cpl 6 */
    SOLR1_BTN_COIN_B = 7 - 1,   /* joy.cpl 7 */
    SOLR1_BTN_START_B = 8 - 1,  /* joy.cpl 8 */
    SOLR1_HAT1 = 0,
    SOLR1_HAT2 = 1
};
#define SOLR1_DEADZONE 0.04             /* radial, pitch/roll */
#define SOLR1_THROTTLE_ENDPOINT 0.01    /* trimmed at both ends */

typedef struct {
    bool active;
    bool viper;
    int roll, pitch;            /* deadzoned, -32767..32767 */
    int throttle;               /* 0..32767, full = 32767 */
    bool trigger1, trigger2;
    bool coin, start;           /* base 5/7, 6/8 */
    Uint8 hat1, hat2;
} solr1_snapshot;

static inline bool solr1_name_contains(const char *name, const char *needle)
{
    if (!name) return false;
    const size_t nn = strlen(needle);
    for (const char *p = name; *p; p++) {
        size_t i = 0;
        while (i < nn && p[i] && tolower((unsigned char)p[i]) == needle[i]) i++;
        if (i == nn) return true;
    }
    return false;
}
static inline bool solr1_name_is(const char *name)
{
    if (solr1_name_contains(name, "sol-r") || solr1_name_contains(name, "sol r") ||
        solr1_name_contains(name, "solr"))
        return true;
    /* A Thrustmaster flight stick with a Viper grip may drop the Sol-R part. */
    return solr1_name_contains(name, "thrustmaster") &&
           (solr1_name_contains(name, "flightstick") || solr1_name_contains(name, "viper"));
}
static inline bool solr1_name_is_viper(const char *name)
{
    return solr1_name_contains(name, "viper");
}

/* Radial deadzone with rescale, no smoothing (flight input must not lag). */
static inline void solr1_apply_deadzone(int *x, int *y)
{
    const double dx = *x / 32767.0, dy = *y / 32767.0;
    const double mag = sqrt(dx * dx + dy * dy);
    if (mag <= SOLR1_DEADZONE) { *x = *y = 0; return; }
    double scale = (mag - SOLR1_DEADZONE) / (1.0 - SOLR1_DEADZONE);
    if (scale > 1.0) scale = 1.0;
    scale /= mag;
    double ox = dx * scale, oy = dy * scale;
    if (ox < -1.0) ox = -1.0; if (ox > 1.0) ox = 1.0;
    if (oy < -1.0) oy = -1.0; if (oy > 1.0) oy = 1.0;
    *x = (int)(ox * 32767);
    *y = (int)(oy * 32767);
}

/* Throttle Z -> 0..32767 (32767 = full), 1% endpoints trimmed. */
static inline int solr1_throttle_norm(int z)
{
    if (z < -32768) z = -32768;
    if (z > 32767) z = 32767;
    double t = (z + 32768) / 65535.0;
    t = (t - SOLR1_THROTTLE_ENDPOINT) / (1.0 - 2 * SOLR1_THROTTLE_ENDPOINT);
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    return (int)(t * 32767);
}

static inline bool solr1_button(SDL_Joystick *js, int b)
{
    return b < SDL_JoystickNumButtons(js) && SDL_JoystickGetButton(js, b) != 0;
}

/* Poll an already-open joystick; false (snapshot cleared) if it is not a SOL-R1. */
static inline bool solr1_poll(SDL_Joystick *js, solr1_snapshot *s)
{
    memset(s, 0, sizeof *s);
    s->hat1 = s->hat2 = SDL_HAT_CENTERED;
    if (!js || !solr1_name_is(SDL_JoystickName(js))) return false;
    s->active = true;
    s->viper = solr1_name_is_viper(SDL_JoystickName(js));
    if (SDL_JoystickNumAxes(js) > SOLR1_AXIS_ROLL) s->roll = SDL_JoystickGetAxis(js, SOLR1_AXIS_ROLL);
    if (SDL_JoystickNumAxes(js) > SOLR1_AXIS_PITCH) s->pitch = SDL_JoystickGetAxis(js, SOLR1_AXIS_PITCH);
    solr1_apply_deadzone(&s->roll, &s->pitch);
    if (SDL_JoystickNumAxes(js) > SOLR1_AXIS_THROTTLE)
        s->throttle = solr1_throttle_norm(SDL_JoystickGetAxis(js, SOLR1_AXIS_THROTTLE));
    s->trigger1 = solr1_button(js, SOLR1_BTN_TRIGGER1);
    s->trigger2 = solr1_button(js, SOLR1_BTN_TRIGGER2);
    s->coin = solr1_button(js, SOLR1_BTN_COIN_A) || solr1_button(js, SOLR1_BTN_COIN_B);
    s->start = solr1_button(js, SOLR1_BTN_START_A) || solr1_button(js, SOLR1_BTN_START_B);
    if (SDL_JoystickNumHats(js) > SOLR1_HAT1) s->hat1 = SDL_JoystickGetHat(js, SOLR1_HAT1);
    if (SDL_JoystickNumHats(js) > SOLR1_HAT2) s->hat2 = SDL_JoystickGetHat(js, SOLR1_HAT2);
    return true;
}
#endif

/*
 * tuning.c - lets the test site (web/shell.html) change how strong the bomb is
 * while the game is running, and bring the bosses forward.
 */
#include <emscripten.h>

extern int bomb_chance, bomb_shots, max_bombs;   /* in src/SpaceWars.c */
extern int boss_time, worm_time, skip_first_boss;

EMSCRIPTEN_KEEPALIVE void tune_bomb(int chance, int shots, int carry)
{
    bomb_chance = chance;
    bomb_shots = shots;
    max_bombs = carry;
}

EMSCRIPTEN_KEEPALIVE void set_boss_time(int seconds)
{
    boss_time = seconds;
}

/* Starts the game with a power-up to choose, as if the first boss had just been
   beaten, and the second boss soon after. */
EMSCRIPTEN_KEEPALIVE void skip_to_worm(void)
{
    skip_first_boss = 1;
    worm_time = 4;
}

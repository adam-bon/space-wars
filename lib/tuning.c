/*
 * tuning.c - lets the test site (web/shell.html) change how strong the bomb is
 * while the game is running, and bring the bosses forward.
 */
#include <emscripten.h>

extern int bomb_chance, bomb_shots;   /* in src/SpaceWars.c */
extern int boss_time, worm_time, skip_first_boss;

EMSCRIPTEN_KEEPALIVE void tune_bomb(int chance, int shots)
{
    bomb_chance = chance;
    bomb_shots = shots;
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

/* Starts the game part of the way through, with some gear. powers is 1 for rapid
   fire, 2 for auto-shield and 4 for the bomb factory, added together. */
extern int start_seconds, start_fight, start_powers, start_shields, start_bombs, start_ammo;

EMSCRIPTEN_KEEPALIVE void start_from(int seconds, int fight, int powers, int shields, int bombs, int ammo)
{
    start_seconds = seconds;
    start_fight = fight;
    start_powers = powers;
    start_shields = shields;
    start_bombs = bombs;
    start_ammo = ammo;
}

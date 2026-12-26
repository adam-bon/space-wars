/*
 * tuning.c - lets the test site's sliders (web/shell.html) change how strong
 * the bomb is while the game is running.
 */
#include <emscripten.h>

extern int bomb_chance, bomb_shots, bomb_angle, max_bombs;   /* in src/SpaceWars.c */

EMSCRIPTEN_KEEPALIVE void tune_bomb(int chance, int shots, int angle, int carry)
{
    bomb_chance = chance;
    bomb_shots = shots;
    bomb_angle = angle;
    max_bombs = carry;
}

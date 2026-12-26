/*
 * coop.h - what the game needs for two players on two computers.
 *
 * One computer, the host, runs the whole game. For every frame, it draws the
 * game a second time from the other player's point of view, and web/coop.js
 * sends those drawing commands across instead of drawing them. The other
 * computer sends back what its player is doing with the mouse and keys.
 */
#ifndef COOP_H
#define COOP_H

#include <stdbool.h>
#include <stdint.h>

typedef struct controls {
/* what a player is doing this frame */
    int32_t mouse_x, mouse_y;
    int32_t fire_held;      /* is fire down? */
    int32_t fire_pressed;   /* has it just been pressed? */
    int32_t bomb_pressed;
    int32_t frame;          /* the last frame that player had seen (only for the second player) */
} controls;

void coop_open_lobby(void);                             /* show the link to send, or the start button */
bool coop_start_pressed(void);                          /* has the host pressed start? Only true once each time */
void coop_playing(bool playing);                        /* a game has started or finished */
bool coop_read_controls(controls *c);                   /* the second player's. False if they aren't connected */
void coop_start_frame(int frame);                       /* everything drawn from here on is for the second player's screen... */
void coop_own_ship(bool own, int x, int y);             /* (their own ship gets drawn wherever their mouse is by then) */
void coop_send_frame(void);                             /* ...until here */
void coop_mirror(bool on);                              /* while it's on, both players see the same thing */
void coop_share_score(const char *name, int score, bool crowned);   /* put it in the second player's high scores too */

#endif

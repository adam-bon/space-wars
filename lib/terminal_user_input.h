/*
 * terminal_user_input.h - the my_string type from Swinburne's
 * terminal_user_input library, which the game uses for player names.
 * (The library's terminal-reading functions aren't used by the game, so
 * only the type is here.)
 */
#ifndef TERMINAL_USER_INPUT_H
#define TERMINAL_USER_INPUT_H

typedef struct my_string
{
    char str[256];
} my_string;

#endif

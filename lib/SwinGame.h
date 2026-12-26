/*
 * SwinGame.h - a small stand-in for the SwinGame SDK, for the web build.
 *
 * Space Wars was written against SwinGame (Swinburne's C/Pascal game
 * library, built on SDL 1.2). SwinGame has no WebAssembly version, so this
 * header declares just the SwinGame functions the game calls, with the same
 * names, types and signatures as the copy the game was built against. They
 * are implemented in swingame_web.c
 * on top of the browser's canvas, keyboard, mouse and Web Audio APIs.
 */
#ifndef SWINGAME_WEB_H
#define SWINGAME_WEB_H

#include <stdbool.h>
#include <stdint.h>
#include "terminal_user_input.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _bitmap_data *bitmap;
typedef struct _font_data *font;
typedef struct _sound_effect_data *sound_effect;
typedef struct _timer_data *timer;
typedef uint32_t color;

typedef enum
{
    NO_BUTTON,
    LEFT_BUTTON,
    MIDDLE_BUTTON,
    RIGHT_BUTTON,
    WHEEL_UP_BUTTON,
    WHEEL_DOWN_BUTTON,
    MOUSE_X1BUTTON,
    MOUSE_X2BUTTON
} mouse_button;

/* SwinGame's key codes are SDL 1.2 key symbols. Only the ones the game
   uses, plus letters and digits, are listed here. */
typedef enum
{
    VK_UNKNOWN = 0,
    VK_BACKSPACE = 8,
    VK_TAB = 9,
    VK_RETURN = 13,
    VK_ESCAPE = 27,
    VK_SPACE = 32,
    VK_0 = 48, VK_1, VK_2, VK_3, VK_4, VK_5, VK_6, VK_7, VK_8, VK_9,
    VK_A = 97, VK_B, VK_C, VK_D, VK_E, VK_F, VK_G, VK_H, VK_I, VK_J, VK_K,
    VK_L, VK_M, VK_N, VK_O, VK_P, VK_Q, VK_R, VK_S, VK_T, VK_U, VK_V, VK_W,
    VK_X, VK_Y, VK_Z,
    VK_DELETE = 127,
    VK_UP = 273,
    VK_DOWN = 274,
    VK_RIGHT = 275,
    VK_LEFT = 276,
    VK_RSHIFT = 303,
    VK_LSHIFT = 304,
    VK_RCTRL = 305,
    VK_LCTRL = 306,
    VK_RALT = 307,
    VK_LALT = 308,
    VK_RMETA = 309,     /* Command, on a Mac */
    VK_LMETA = 310
} key_code;

/* Graphics */
void open_graphics_window(const char *caption, int32_t width, int32_t height);
void refresh_screen(void);
void refresh_screen_restrict_fps(uint32_t TargetFPS);
void toggle_full_screen(void);
void leave_full_screen(void);    /* not in SwinGame; does nothing in a window */
int32_t screen_width(void);
int32_t screen_height(void);
void clear_screen_to(color toColor);

/* Colours */
void load_default_colors(void);
color color_black(void);
color color_white(void);
color color_grey(void);
color color_yellow(void);
color color_red(void);
color color_green(void);
color color_blue(void);
#define ColorBlack  color_black()
#define ColorWhite  color_white()
#define ColorGrey   color_grey()
#define ColorYellow color_yellow()
#define ColorRed    color_red()
#define ColorGreen  color_green()
#define ColorBlue   color_blue()

/* Images */
bitmap load_bitmap_named(const char *name, const char *filename);
bitmap bitmap_named(const char *name);
int32_t bitmap_width(bitmap bmp);
int32_t bitmap_height(bitmap bmp);
void draw_bitmap(bitmap src, float x, float y);
void draw_bitmap_named(const char *name, float x, float y);
bitmap rotate_scale_bitmap(bitmap src, float degRot, float scale);

/* Shapes */
void fill_rectangle(color clr, float xPos, float yPos, int32_t width, int32_t height);

/* Physics */
bool bitmap_collision(bitmap bmp1, int32_t x1, int32_t y1, bitmap bmp2, int32_t x2, int32_t y2);

/* Text */
font load_font(const char *fontName, int32_t size);
void draw_text(const char *theText, color textColor, font theFont, float x, float y);

/* Input */
void process_events(void);
bool window_close_requested(void);
bool key_down(key_code key);
bool mouse_clicked(mouse_button button);
bool mouse_down(mouse_button button);
float mouse_x(void);
float mouse_y(void);
void show_mouse(void);
void hide_mouse(void);
void start_reading_text(color textColor, int32_t maxLength, font theFont, int32_t x, int32_t y);
bool reading_text(void);
void text_read_as_ascii(char *result);

/* Audio */
sound_effect load_sound_effect_named(const char *name, const char *filename);
sound_effect sound_effect_named(const char *name);
void play_sound_effect_named(const char *name);
bool sound_effect_playing(sound_effect effect);

/* Timers */
timer create_timer(void);
void start_timer(timer toStart);
void reset_timer(timer tmr);
void pause_timer(timer toPause);
void resume_timer(timer toUnpause);
uint32_t timer_ticks(timer toGet);

/* Utilities */
float rnd(void);
int32_t rnd_upto(int32_t ubound);
void delay(uint32_t time);

#ifdef __cplusplus
}
#endif

#endif

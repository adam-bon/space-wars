/*
 * swingame_web.c - the SwinGame functions Space Wars uses, for the browser.
 *
 * Built with Emscripten. Drawing, input and sound go through the browser
 * (see web/sg_runtime.js); timers, resources and pixel collisions are here.
 * Asyncify lets the game keep its original blocking loops: the browser gets
 * control back whenever the game waits for the next frame or calls delay().
 *
 * Behaviour follows the SwinGame build the game shipped with (SGSDK.dll),
 * in particular the frame timing in refresh_screen_restrict_fps, which
 * decides how fast the game runs.
 */
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <emscripten.h>
#include "SwinGame.h"

/* ------------------------------------------------------------------ JS */

EM_JS(void, js_open_window, (int w, int h, const char *caption), {
    SG.openWindow(w, h, UTF8ToString(caption));
});
EM_JS(int, js_image_id, (const char *file), {
    var id = SG.imageByFile[UTF8ToString(file).toLowerCase()];
    return id === undefined ? -1 : id;
});
EM_JS(int, js_image_width, (int id), { return SG.imageWidth(id); });
EM_JS(int, js_image_height, (int id), { return SG.imageHeight(id); });
EM_JS(void, js_image_mask, (int id, unsigned char *dst), { SG.imageMask(id, dst); });
EM_JS(void, js_draw_image, (int id, float x, float y), { SG.drawImage(id, x, y); });
EM_JS(int, js_rotate_image, (int id, float degrees, float scale), { return SG.rotateImage(id, degrees, scale); });
EM_JS(void, js_clear, (uint32_t c), { SG.clear(c); });
EM_JS(void, js_fill_rect, (uint32_t c, float x, float y, int w, int h), { SG.fillRect(c, x, y, w, h); });
EM_JS(int, js_load_font, (const char *file, int size), {
    return SG.loadFont(UTF8ToString(file), size);
});
EM_JS(void, js_draw_text, (int font, const char *text, uint32_t c, float x, float y), {
    SG.drawText(font, UTF8ToString(text), c, x, y);
});
EM_JS(void, js_draw_collected_text, (void), { SG.drawCollectedText(); });
EM_JS(void, js_set_cursor, (int visible), { SG.setCursor(visible); });
EM_JS(void, js_toggle_full_screen, (void), { SG.toggleFullScreen(); });
EM_JS(void, js_leave_full_screen, (void), { SG.leaveFullScreen(); });
EM_JS(double, js_now, (void), { return SG.now(); });
EM_JS(int, js_process_events, (void), { SG.processEvents(); return SG.w; });
EM_JS(int, js_key_down, (int code), { return SG.keys.has(code) ? 1 : 0; });
EM_JS(int, js_mouse_clicked, (int button), { return SG.clicked.has(button) ? 1 : 0; });
EM_JS(int, js_mouse_down, (int button), { return SG.pressed.has(button) ? 1 : 0; });
EM_JS(float, js_mouse_x, (void), { return SG.mouse.x; });
EM_JS(float, js_mouse_y, (void), { return SG.mouse.y; });
EM_JS(void, js_start_reading, (uint32_t c, int max, int font, int x, int y), {
    SG.startReading(c, max, font, x, y);
});
EM_JS(int, js_reading, (void), { return SG.reading ? 1 : 0; });
EM_JS(void, js_read_text, (char *dst, int size), { stringToUTF8(SG.readText, dst, size); });
EM_JS(int, js_sound_id, (const char *file), {
    var id = SG.soundByFile[UTF8ToString(file).toLowerCase()];
    return id === undefined ? -1 : id;
});
EM_JS(void, js_play_sound, (int id), { SG.playSound(id); });
EM_JS(int, js_sound_playing, (int id), { return SG.playing[id] > 0 ? 1 : 0; });
EM_JS(double, js_random, (void), { return Math.random(); });
EM_ASYNC_JS(void, js_sleep, (int ms), { await SG.sleep(ms); });
EM_ASYNC_JS(void, js_next_frame, (void), { await SG.nextFrame(); });
EM_JS(void, js_game_finished, (int status), { if (Module.onGameFinished) Module.onGameFinished(status); });

/* ------------------------------------------------------------------ resources */

struct _bitmap_data
{
    char name[64];
    int id;
    int width, height;
    unsigned char *solid;      /* width * height, 1 where the pixel isn't transparent */
};

struct _font_data
{
    int id;
};

struct _sound_effect_data
{
    char name[64];
    int id;
};

struct _timer_data
{
    uint32_t start_ticks;
    uint32_t paused_ticks;
    bool paused;
    bool started;
};

#define MAX_RESOURCES 1024

static struct _bitmap_data bitmaps[MAX_RESOURCES];
static int bitmap_count = 0;
static struct _sound_effect_data sounds[MAX_RESOURCES];
static int sound_count = 0;
static struct _font_data fonts[MAX_RESOURCES];

static int screen_w = 800, screen_h = 600;

static uint32_t get_ticks(void)
{
    return (uint32_t)js_now();
}

static const char *base_name(const char *path)
{
    const char *slash = strrchr(path, '/');
    const char *back = strrchr(path, '\\');
    if (back > slash) slash = back;
    return slash ? slash + 1 : path;
}

/* ------------------------------------------------------------------ graphics */

static uint32_t last_refresh = 0;     /* SwinGame's _lastUpdateTime */
static uint32_t last_restricted = 0;  /* when refresh_screen_restrict_fps last ran */

void open_graphics_window(const char *caption, int32_t width, int32_t height)
{
    screen_w = width;
    screen_h = height;
    js_open_window(width, height, caption);
    last_refresh = get_ticks();
}

/* SwinGame's RefreshScreen(): show the frame and note the time. It never
   waits, so loops that only call this would spin flat out and lock up the
   browser tab. Outside the game loop (menus, high scores, game over) it
   waits for the browser's next frame instead, which looks the same. */
void refresh_screen(void)
{
    js_draw_collected_text();
    last_refresh = get_ticks();
    if (last_refresh - last_restricted > 100)
    {
        js_next_frame();
    }
}

/* SwinGame's RefreshScreen(TargetFPS), as in SGSDK.dll: show the frame, then
   wait until at least 1000/TargetFPS ms have passed since the last refresh
   of either kind. */
void refresh_screen_restrict_fps(uint32_t TargetFPS)
{
    uint32_t now, delta;

    js_draw_collected_text();
    now = get_ticks();
    delta = now - last_refresh;
    while ((delta + 1) * TargetFPS < 1000)
    {
        delay(1000 / TargetFPS - delta);
        now = get_ticks();
        delta = now - last_refresh;
    }
    last_refresh = now;
    last_restricted = now;
}

void toggle_full_screen(void)
{
    js_toggle_full_screen();
}

void leave_full_screen(void)
{
    js_leave_full_screen();
}

int32_t screen_width(void)
{
    return screen_w;
}

int32_t screen_height(void)
{
    return screen_h;
}

void clear_screen_to(color toColor)
{
    js_clear(toColor);
}

/* ------------------------------------------------------------------ colours */

void load_default_colors(void)
{
}

color color_black(void)  { return 0xFF000000; }
color color_white(void)  { return 0xFFFFFFFF; }
color color_grey(void)   { return 0xFF808080; }
color color_yellow(void) { return 0xFFFFFF00; }
color color_red(void)    { return 0xFFFF0000; }
color color_green(void)  { return 0xFF30E030; }
color color_blue(void)   { return 0xFF6C8CFF; }

/* ------------------------------------------------------------------ images */

static bitmap add_bitmap(const char *name, int id)
{
    struct _bitmap_data *b = &bitmaps[bitmap_count++];
    strncpy(b->name, name, sizeof(b->name) - 1);
    b->id = id;
    b->width = js_image_width(id);
    b->height = js_image_height(id);
    b->solid = malloc((size_t)b->width * b->height);
    js_image_mask(id, b->solid);
    return b;
}

bitmap load_bitmap_named(const char *name, const char *filename)
{
    int id = js_image_id(base_name(filename));

    if (id < 0 || bitmap_count >= MAX_RESOURCES)
    {
        emscripten_log(EM_LOG_WARN, "SwinGame: could not load bitmap %s (%s)", name, filename);
        return NULL;
    }
    return add_bitmap(name, id);
}

/* A new bitmap, turned clockwise around its middle and resized. This one
   stays the size of the original times scale, so its corners can get cut off. */
bitmap rotate_scale_bitmap(bitmap src, float degRot, float scale)
{
    if (!src || bitmap_count >= MAX_RESOURCES) return NULL;
    return add_bitmap("", js_rotate_image(src->id, degRot, scale));
}

bitmap bitmap_named(const char *name)
{
    int i;
    for (i = 0; i < bitmap_count; i++)
    {
        if (strcasecmp(bitmaps[i].name, name) == 0) return &bitmaps[i];
    }
    return NULL;
}

int32_t bitmap_width(bitmap bmp)
{
    return bmp ? bmp->width : 0;
}

int32_t bitmap_height(bitmap bmp)
{
    return bmp ? bmp->height : 0;
}

void draw_bitmap(bitmap src, float x, float y)
{
    if (src) js_draw_image(src->id, x, y);
}

void draw_bitmap_named(const char *name, float x, float y)
{
    draw_bitmap(bitmap_named(name), x, y);
}

void fill_rectangle(color clr, float xPos, float yPos, int32_t width, int32_t height)
{
    js_fill_rect(clr, xPos, yPos, width, height);
}

/* ------------------------------------------------------------------ physics */

/* Pixel-perfect, like SwinGame: the bitmaps' rectangles must overlap, and
   somewhere in the overlap both bitmaps must have a non-transparent pixel. */
bool bitmap_collision(bitmap bmp1, int32_t x1, int32_t y1, bitmap bmp2, int32_t x2, int32_t y2)
{
    int left, right, top, bottom, x, y;

    if (!bmp1 || !bmp2) return false;
    left = x1 > x2 ? x1 : x2;
    top = y1 > y2 ? y1 : y2;
    right = (x1 + bmp1->width < x2 + bmp2->width) ? x1 + bmp1->width : x2 + bmp2->width;
    bottom = (y1 + bmp1->height < y2 + bmp2->height) ? y1 + bmp1->height : y2 + bmp2->height;
    if (left >= right || top >= bottom) return false;

    for (y = top; y < bottom; y++)
    {
        const unsigned char *row1 = bmp1->solid + (size_t)(y - y1) * bmp1->width - x1;
        const unsigned char *row2 = bmp2->solid + (size_t)(y - y2) * bmp2->width - x2;
        for (x = left; x < right; x++)
        {
            if (row1[x] && row2[x]) return true;
        }
    }
    return false;
}

/* ------------------------------------------------------------------ text */

font load_font(const char *fontName, int32_t size)
{
    /* SwinGame loads a new copy of the font on every call; the browser keeps
       one per file and size, so hand back the same handle each time. */
    int id = js_load_font(base_name(fontName), size);
    if (id < 0 || id >= MAX_RESOURCES) return NULL;
    fonts[id].id = id;
    return &fonts[id];
}

void draw_text(const char *theText, color textColor, font theFont, float x, float y)
{
    if (theFont) js_draw_text(theFont->id, theText, textColor, x, y);
}

/* ------------------------------------------------------------------ input */

void process_events(void)
{
    screen_w = js_process_events();   /* the screen gets wider in full screen: see SG.fitScreen */
}

bool window_close_requested(void)
{
    return false;   /* a browser tab just gets closed */
}

bool key_down(key_code key)
{
    return js_key_down((int)key) != 0;
}

bool mouse_clicked(mouse_button button)
{
    return js_mouse_clicked((int)button) != 0;
}

bool mouse_down(mouse_button button)
{
    return js_mouse_down((int)button) != 0;
}

float mouse_x(void)
{
    return js_mouse_x();
}

float mouse_y(void)
{
    return js_mouse_y();
}

void show_mouse(void)
{
    js_set_cursor(1);
}

void hide_mouse(void)
{
    js_set_cursor(0);
}

void start_reading_text(color textColor, int32_t maxLength, font theFont, int32_t x, int32_t y)
{
    js_start_reading(textColor, maxLength, theFont ? theFont->id : 0, x, y);
}

bool reading_text(void)
{
    return js_reading() != 0;
}

void text_read_as_ascii(char *result)
{
    /* SwinGame's C wrapper copies into the caller's string; the game passes
       a my_string, which holds 256 characters. */
    js_read_text(result, 256);
}

/* ------------------------------------------------------------------ audio */

sound_effect load_sound_effect_named(const char *name, const char *filename)
{
    struct _sound_effect_data *s;
    int id = js_sound_id(base_name(filename));

    if (id < 0 || sound_count >= MAX_RESOURCES)
    {
        emscripten_log(EM_LOG_WARN, "SwinGame: could not load sound effect %s (%s)", name, filename);
        return NULL;
    }
    s = &sounds[sound_count++];
    strncpy(s->name, name, sizeof(s->name) - 1);
    s->id = id;
    return s;
}

sound_effect sound_effect_named(const char *name)
{
    int i;
    for (i = 0; i < sound_count; i++)
    {
        if (strcasecmp(sounds[i].name, name) == 0) return &sounds[i];
    }
    return NULL;
}

void play_sound_effect_named(const char *name)
{
    sound_effect s = sound_effect_named(name);
    if (s) js_play_sound(s->id);
}

bool sound_effect_playing(sound_effect effect)
{
    return effect ? js_sound_playing(effect->id) != 0 : false;
}

/* ------------------------------------------------------------------ timers */

timer create_timer(void)
{
    return calloc(1, sizeof(struct _timer_data));
}

void start_timer(timer toStart)
{
    toStart->started = true;
    toStart->paused = false;
    toStart->start_ticks = get_ticks();
}

void reset_timer(timer tmr)
{
    tmr->paused_ticks = 0;
    tmr->start_ticks = get_ticks();
}

void pause_timer(timer toPause)
{
    if (toPause->started && !toPause->paused)
    {
        toPause->paused_ticks = get_ticks() - toPause->start_ticks;
        toPause->paused = true;
    }
}

void resume_timer(timer toUnpause)
{
    if (toUnpause->paused)
    {
        toUnpause->start_ticks = get_ticks() - toUnpause->paused_ticks;
        toUnpause->paused = false;
        toUnpause->paused_ticks = 0;
    }
}

uint32_t timer_ticks(timer toGet)
{
    if (!toGet->started) return 0;
    if (toGet->paused) return toGet->paused_ticks;
    return get_ticks() - toGet->start_ticks;
}

/* ------------------------------------------------------------------ utilities */

float rnd(void)
{
    return (float)js_random();
}

int32_t rnd_upto(int32_t ubound)
{
    if (ubound <= 0) return 0;
    return (int32_t)(js_random() * ubound);
}

void delay(uint32_t time)
{
    js_sleep((int)time);
}

/* ------------------------------------------------------------------ main */

/* build.sh compiles SpaceWars.c with -Dmain=spacewars_main, so the game's
   own main() runs from here. Emscripten doesn't notice when a main() that
   has been waiting on the browser finally returns, so this tells the page
   the player quit. */
int spacewars_main();

int main(void)
{
    int status = spacewars_main();
    js_game_finished(status);
    return status;
}

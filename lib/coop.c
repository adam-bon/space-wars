/* coop.c - passes the calls in coop.h on to web/coop.js. */
#include <emscripten.h>
#include "coop.h"

EM_JS(void, js_coop_open, (void), { Coop.open(); });
EM_JS(int, js_coop_start_pressed, (void), { return Coop.takeStart() ? 1 : 0; });
EM_JS(void, js_coop_playing, (int playing), { Coop.setPlaying(!!playing); });
EM_JS(int, js_coop_controls, (int32_t *to), {
    var c = Coop.readControls();
    if (!c) return 0;
    HEAP32.set([c.x, c.y, c.held ? 1 : 0, c.fire ? 1 : 0, c.bomb ? 1 : 0, c.frame], to >> 2);
    return 1;
});
EM_JS(void, js_coop_start_frame, (int frame), { Coop.startFrame(frame); });
EM_JS(void, js_coop_own_ship, (int own, int x, int y), { Coop.ownShip(!!own, x, y); });
EM_JS(void, js_coop_send_frame, (void), { Coop.sendFrame(); });
EM_JS(void, js_coop_mirror, (int on), { Coop.setMirror(!!on); });
EM_JS(void, js_coop_share_score, (const char *name, int score, int crowned), { Coop.shareScore(UTF8ToString(name), score, !!crowned); });

void coop_open_lobby(void) { js_coop_open(); }
bool coop_start_pressed(void) { return js_coop_start_pressed() != 0; }
void coop_playing(bool playing) { js_coop_playing(playing); }
bool coop_read_controls(controls *c) { return js_coop_controls((int32_t *)c) != 0; }
void coop_start_frame(int frame) { js_coop_start_frame(frame); }
void coop_own_ship(bool own, int x, int y) { js_coop_own_ship(own, x, y); }
void coop_send_frame(void) { js_coop_send_frame(); }
void coop_mirror(bool on) { js_coop_mirror(on); }
void coop_share_score(const char *name, int score, bool crowned) { js_coop_share_score(name, score, crowned); }

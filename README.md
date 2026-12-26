# Space Wars

A top-down space shooter I wrote in C for a uni assignment at Swinburne (COS60006) in 2017, using Swinburne's SwinGame library. It now runs in the browser.

**Play it:** https://adam-bon.github.io/space-wars/

Move with the mouse, click or press <kbd>Space</kbd> to fire, <kbd>Alt</kbd>+<kbd>Enter</kbd> for full screen, <kbd>Esc</kbd> to go back to the menu. Shooters fly in from the sides and fire at you, chargers dive down the screen, and stalkers home in on you. Pick up ammo and shields as they drift past. Grab a blinking bomb and you can set it off with a right click, <kbd>Ctrl</kbd> or <kbd>Cmd</kbd> (or the button on a touch screen), which fires a ring of shots in every direction. The wave goes up at 25 seconds, 1 minute and 2 minutes, and so do the points you earn for staying alive. From 5 minutes there's a new wave every minute, with more and faster aliens, until you die. There's a boss fight every 2 minutes: the eye, the worm, the two of them together, and then the queen. The first three each get you a power-up for the rest of the game, and after the last one the waves come twice as fast.

## Running it in a browser

SwinGame (built on SDL 1.2) has no WebAssembly version, so [`lib/`](lib) has a small stand-in for the 43 SwinGame functions the game calls. They have the same names and signatures, but run on the browser's canvas, input events and Web Audio. The 2017 game code is untouched, apart from what was added in 2026: the bomb pickup, the bosses and their power-ups, and the wider full screen. [Emscripten](https://emscripten.org)'s Asyncify lets its original blocking game loops run in a browser tab.

A few details carried over from the original:

- **Speed.** Everything in the game moves a fixed amount per frame, so frame timing decides how fast it plays. `refresh_screen_restrict_fps` copies the timing logic from the `SGSDK.dll` the game shipped with, and the game runs at the same 60 frames a second.
- **Collisions** are pixel-perfect, like SwinGame's.
- **Full screen** makes the game wider to match the shape of the screen, instead of adding black bars. In a window it's 800x600, as it always was.
- **High scores** start from an empty table and are saved in each player's browser.
- `alien_bullet.wav` is loaded but was never in the game's folder and is never played, in 2017 or now.

## Playing offline

The first visit saves the whole game (about 5 MB) on your device, and after that it runs with no connection. To give it its own icon, use the browser's **Install** or **Add to Home screen** option.

[`web/sw.js`](web/sw.js) is the service worker that does it. The build stamps it with a hash of every file, so when a new version goes up, the next visit downloads it in the background and the visit after that plays it.

## Test site

**Version 2.0** is at https://adam-bon.github.io/space-wars/2.0/. The enemies turn up one kind at a time: chargers, shooters at 25 seconds, stalkers at 1 minute, then thieves that roam the screen, race you to the pickups and keep whatever they get (after the first boss), and a splitter that breaks into three when it's shot, each of which turns to face you and goes (at 3 minutes). Bullets that bounce off the worm's head or the queen's armour turn red, and hurt you if they hit you. At 8 minutes the queen turns up, and she's the last boss: destroy her egg sacs, then her guns, then her heart. Killing her puts a crown beside your high score, and the game carries on until you die. It lives on the `space-wars-2.0` branch and is built with `./build.sh 2.0`. Add `?boss`, `?worm`, `?both`, `?queen`, `?thief` or `?splitter` to its address to start there.

### Co-op

**Co-op**, on the main menu, makes a link. Send it to someone, and when they've opened it you can start. Each of you plays on your own computer with your own bullets, bombs and shields, and you share one score, which goes on a separate high scores table (click the high scores to switch between them).

- You can shoot each other and fly into each other. A crash costs you a shield each, and whoever hasn't got one dies.
- When one of you dies, their wreck drifts around, bouncing off the edges. Until they're back, their share of the pickups stops and some of the rest are revives, so it doesn't get any easier on your own. Collect one and touch the wreck, and they're back in, with their power-ups but nothing else. If you're both down, it's over.
- There are more aliens and tougher bosses, and pickups for both of you. You each choose your own power-ups.
- If someone looks at another tab or the connection stalls, the game waits. If someone drops out, they can get back in with the same link.

The host's computer runs the whole game. It draws every frame twice, once for each player, and sends the second lot of drawing commands to the guest (about 20 KB a second), who sends back their mouse and buttons. So the two can't disagree about what's going on, and the game code hardly has to know there's a network. Two things hide the lag: the guest's own ship is drawn wherever their mouse is now, and whether something hit them is decided from the frame they were looking at when they moved there (`seen_by()` in `src/SpaceWars.c`).

It goes straight from one browser to the other over WebRTC. [PeerJS](https://peerjs.com) (MIT licence, in `web/vendor/`) and its free public server introduce them. The code is in [`web/coop.js`](web/coop.js).

New features get tried out at https://adam-bon.github.io/space-wars/test/ before they go into the live game. Add `?boss`, `?worm`, `?eye2`, `?worm2` or `?both` to the address to go straight to one of the boss fights. It has sliders for tuning, keeps its own high scores and isn't saved for offline play.

`./build.sh test` builds it into `docs/test/`. GitHub Pages only serves `main`, so a feature branch's test build gets committed to `main` too, without the rest of the branch.

## Layout

```
src/SpaceWars.c         the game
lib/                    the SwinGame stand-in for the browser, and co-op's functions
web/                    the page around the game and the browser half of the stand-in
Resources/              the game's images, font and sounds (name@2x.png = drawn at half size, for sharpness)
high_scores.dat         the empty high scores table each player starts with
docs/                   the built site that GitHub Pages serves (test/ is the test site)
```

## Building

With [Emscripten](https://emscripten.org/docs/getting_started/downloads.html) installed:

```sh
./build.sh                      # builds the live game into docs/
./build.sh test                 # builds the test site into docs/test/
python3 -m http.server -d docs  # then open http://localhost:8000
```

Or with Docker, using the Emscripten version it was tested with:

```sh
docker run --rm -v "$PWD":/src -w /src emscripten/emsdk:7.0.5 bash build.sh
```

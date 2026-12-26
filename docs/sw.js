// Service worker: keeps a copy of the whole game on the player's device, so it
// runs with no connection.
//
// Edit web/sw.js, not docs/sw.js: web/make_offline.py fills in VERSION and FILES
// and writes the docs copy. VERSION is a hash of every file in the site, so any
// change to the game makes a new worker, which downloads a complete fresh copy.

const VERSION = 'bc34070a54d6';
const FILES = [
  "./",
  "Resources/fonts/retro.ttf",
  "Resources/images/alienbullet.png",
  "Resources/images/ammo.png",
  "Resources/images/background@2x.png",
  "Resources/images/charger.png",
  "Resources/images/gameover@2x.png",
  "Resources/images/menu@2x.png",
  "Resources/images/player.png",
  "Resources/images/playerbullet.png",
  "Resources/images/shield.png",
  "Resources/images/shooter.png",
  "Resources/images/small_shield.png",
  "Resources/images/stalker.png",
  "Resources/manifest.json",
  "Resources/sounds/bullet.wav",
  "Resources/sounds/explosion.wav",
  "Resources/sounds/game_over.wav",
  "Resources/sounds/laser_recharge.wav",
  "Resources/sounds/shield_active.wav",
  "Resources/sounds/shield_impact.wav",
  "app.webmanifest",
  "high_scores.dat",
  "icons/icon-180.png",
  "icons/icon-192.png",
  "icons/icon-512.png",
  "index.html",
  "index.js",
  "index.wasm"
];

// Every site on adam-bon.github.io shares one cache storage, so only ever
// touch caches with this prefix.
const PREFIX = 'space-wars-';
const CACHE = PREFIX + VERSION;

// All or nothing: if any file fails, the install fails, and the browser tries
// again on a later visit. 'no-cache' checks each file with the server, because
// GitHub Pages lets browsers reuse old copies for ten minutes.
//
// skipWaiting puts a new version in charge as soon as it's saved. That can't
// disturb a game in progress: the page loads everything before Play appears,
// and only then registers this worker.
self.addEventListener('install', (event) => {
  event.waitUntil((async () => {
    const cache = await caches.open(CACHE);
    await cache.addAll(FILES.map((file) => new Request(file, { cache: 'no-cache' })));
    await self.skipWaiting();
  })());
});

self.addEventListener('activate', (event) => {
  event.waitUntil((async () => {
    for (const name of await caches.keys()) {
      if (name.startsWith(PREFIX) && name !== CACHE) await caches.delete(name);
    }
  })());
});

// Saved copy first, network for anything that isn't part of the game.
self.addEventListener('fetch', (event) => {
  if (event.request.method !== 'GET') return;
  event.respondWith((async () => {
    const cache = await caches.open(CACHE);
    const saved = await cache.match(event.request, { ignoreSearch: true });
    return saved || fetch(event.request);
  })());
});

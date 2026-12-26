// sg_runtime.js - browser side of the SwinGame stand-in (Emscripten --pre-js).
//
// Holds everything the C side (lib/swingame_web.c) reaches through EM_JS:
// the canvas, preloaded images/fonts/sounds, keyboard and mouse state, the
// text-entry box SwinGame draws for start_reading_text, and a game clock
// that stops while the tab is hidden.

var SG = {
  canvas: null,
  ctx: null,
  // The canvas has SCALE pixels per game pixel, so text and @2x images stay
  // sharp on high-DPI screens and in fullscreen. The game still works in
  // its own w x h units.
  SCALE: 2,
  w: 0,
  h: 0,
  images: [],          // id -> ImageBitmap/HTMLImageElement
  imageDensity: [],    // id -> pixels per game pixel: 2 for name@2x.png, else 1
  imageByFile: {},     // lower-case file name -> id
  fontFaces: {},       // lower-case file name -> CSS family
  fonts: [],           // id -> {family, size, ascent}
  sounds: [],          // id -> AudioBuffer
  soundByFile: {},     // lower-case file name -> id
  isHit: [],           // id -> is it one of the sounds of a boss being hit?
  lastHit: -1e9,
  playing: [],         // id -> number of instances playing
  audio: null,
  master: null,
  muted: false,

  // input
  queue: [],
  keys: new Set(),     // SDL 1.2 key codes currently down
  releaseNext: new Set(),
  clicked: new Set(),
  pressed: new Set(),  // mouse buttons (or a finger, as the left one) held down on the game
  mouse: { x: 0, y: 0 },
  mouseLocked: false,  // is the browser holding the real cursor still? See the mouse section
  pointer: { x: 0, y: 0 },   // where the mouse is, or would be
  cursorShown: true,
  running: false,      // has the player pressed Play?
  reading: null,       // {text, max, font, color, x, y} while reading text
  readText: '',

  // clock: milliseconds of visible time since start, as SwinGame's GetTicks
  t0: performance.now(),
  pausedBy: new Set(), // why it's stopped, if it is
  waiting: [],
  hiddenSince: null,
  hiddenTotal: 0,
  now: function () {
    var t = SG.hiddenSince !== null ? SG.hiddenSince : performance.now();
    return t - SG.t0 - SG.hiddenTotal;
  },

  lastFullscreenToggle: -1e9,
};

// ---------------------------------------------------------------- loading

SG.resourceUrl = function (folder, file) {
  return 'Resources/' + folder + '/' + file.toLowerCase() + '?v=' + SG.version;
};

SG.loadAll = async function (manifest, onProgress) {
  SG.version = manifest.version;
  SG.manifest = manifest;
  var jobs = [];
  var done = 0;
  var total = manifest.images.length + manifest.fonts.length + manifest.sounds.length;
  function tick() { done++; if (onProgress) onProgress(done, total); }

  SG.audio = new (window.AudioContext || window.webkitAudioContext)();
  SG.master = SG.audio.createGain();
  SG.master.connect(SG.audio.destination);

  manifest.images.forEach(function (f) {
    jobs.push(new Promise(function (resolve, reject) {
      var img = new Image();
      img.onload = function () {
        var m = /@(\d+)x\.\w+$/.exec(f);
        SG.imageByFile[f] = SG.images.length;
        SG.images.push(img);
        SG.imageDensity.push(m ? +m[1] : 1);
        tick(); resolve();
      };
      img.onerror = function () { reject(new Error('could not load image ' + f)); };
      img.src = SG.resourceUrl('images', f);
    }));
  });
  manifest.fonts.forEach(function (f) {
    jobs.push(fetch(SG.resourceUrl('fonts', f)).then(function (r) {
      if (!r.ok) throw new Error('could not load font ' + f);
      return r.arrayBuffer();
    }).then(function (buf) {
      var family = 'sg-' + f.replace(/\W/g, '-');
      var face = new FontFace(family, buf);
      return face.load().then(function (loaded) {
        document.fonts.add(loaded);
        SG.fontFaces[f] = family;
        tick();
      });
    }));
  });
  manifest.sounds.forEach(function (f) {
    jobs.push(fetch(SG.resourceUrl('sounds', f)).then(function (r) {
      if (!r.ok) throw new Error('could not load sound ' + f);
      return r.arrayBuffer();
    }).then(function (buf) {
      return new Promise(function (resolve, reject) {
        SG.audio.decodeAudioData(buf, resolve, reject);
      });
    }).then(function (audioBuf) {
      SG.soundByFile[f] = SG.sounds.length;
      SG.isHit[SG.sounds.length] = /^hit_/.test(f);
      SG.sounds.push(audioBuf);
      SG.playing.push(0);
      tick();
    }));
  });
  await Promise.all(jobs);
};

// ---------------------------------------------------------------- graphics

SG.openWindow = function (w, h, caption) {
  SG.canvas = document.getElementById('canvas');
  SG.ctx = SG.canvas.getContext('2d', { alpha: false });
  SG.windowWidth = w;
  SG.h = h;
  SG.setWidth(w);
  SG.fitScreen();
  if (caption) document.title = caption;
};

// The game's window is 4:3. In full screen, the game gets wider to match the
// shape of the screen, instead of having black bars down the sides. Its height
// stays the same, so everything stays the same size. The change waits for the
// start of a frame, in processEvents.
SG.fitScreen = function () {
  if (!SG.canvas) return;
  SG.wantedWidth = Coop.worldWidth() || SG.windowWidth;
  if (Coop.worldWidth()) return;   // two players have to have the same amount of room
  if (document.fullscreenElement) {
    var shape = Math.min(2.4, Math.max(SG.windowWidth / SG.h, window.innerWidth / window.innerHeight));
    SG.wantedWidth = 2 * Math.round(SG.h * shape / 2);
  }
};
window.addEventListener('resize', function () { SG.fitScreen(); });

SG.setWidth = function (w) {
  var wider = w - SG.w;
  SG.w = w;
  SG.canvas.width = w * SG.SCALE;
  SG.canvas.height = SG.h * SG.SCALE;
  SG.ctx.setTransform(SG.SCALE, 0, 0, SG.SCALE, 0, 0);
  SG.ctx.imageSmoothingQuality = 'high';
  document.getElementById('stage').style.setProperty('--shape', w / SG.h);
  SG.pointer.x += wider / 2;
  if (SG.reading) SG.reading.x += wider / 2;
};

SG.css = function (c) {
  // SwinGame colours are 0xAARRGGBB
  var a = ((c >>> 24) & 255) / 255, r = (c >>> 16) & 255, g = (c >>> 8) & 255, b = c & 255;
  return 'rgba(' + r + ',' + g + ',' + b + ',' + a + ')';
};

SG.clear = function (c) {
  var ctx = SG.ctx;
  ctx.fillStyle = SG.css(c);
  ctx.fillRect(0, 0, SG.w, SG.h);
};

SG.fillRect = function (c, x, y, w, h) {
  SG.ctx.fillStyle = SG.css(c);
  SG.ctx.fillRect(Math.round(x), Math.round(y), w, h);
};

// Makes a turned and resized copy of an image, and returns its id.
SG.rotateImage = function (id, degrees, scale) {
  var img = SG.images[id];
  var c = document.createElement('canvas');
  c.width = Math.round(img.width * scale);
  c.height = Math.round(img.height * scale);
  var cx = c.getContext('2d');
  cx.imageSmoothingQuality = 'high';
  cx.translate(c.width / 2, c.height / 2);
  cx.rotate(degrees * Math.PI / 180);
  cx.scale(scale, scale);
  cx.drawImage(img, -img.width / 2, -img.height / 2);
  SG.images.push(c);
  SG.imageDensity.push(SG.imageDensity[id]);
  return SG.images.length - 1;
};

// An image's size in game pixels.
SG.imageWidth = function (id) { return Math.round(SG.images[id].width / SG.imageDensity[id]); };
SG.imageHeight = function (id) { return Math.round(SG.images[id].height / SG.imageDensity[id]); };

SG.drawImage = function (id, x, y) {
  var img = SG.images[id];
  if (img) SG.ctx.drawImage(img, Math.round(x), Math.round(y), SG.imageWidth(id), SG.imageHeight(id));
};

// Writes the image's opacity mask (1 = solid pixel) into wasm memory.
SG.imageMask = function (id, ptr) {
  var img = SG.images[id];
  var w = SG.imageWidth(id), h = SG.imageHeight(id);
  var c = document.createElement('canvas');
  c.width = w; c.height = h;
  var cx = c.getContext('2d');
  cx.drawImage(img, 0, 0, w, h);
  var px = cx.getImageData(0, 0, w, h).data;
  for (var i = 0, n = w * h; i < n; i++) HEAPU8[ptr + i] = px[i * 4 + 3] !== 0 ? 1 : 0;
};

SG.loadFont = function (file, size) {
  var family = SG.fontFaces[file.toLowerCase()];
  if (!family) { console.warn('SwinGame: font not found: ' + file); family = 'monospace'; }
  for (var i = 0; i < SG.fonts.length; i++) {
    if (SG.fonts[i].family === family && SG.fonts[i].size === size) return i;
  }
  var css = size + 'px "' + family + '"';
  SG.ctx.font = css;
  var m = SG.ctx.measureText('Hgjy');
  var ascent = m.fontBoundingBoxAscent !== undefined ? m.fontBoundingBoxAscent : size * 0.8;
  SG.fonts.push({ family: family, size: size, css: css, ascent: ascent });
  return SG.fonts.length - 1;
};

// SDL_ttf draws a line of text with its top edge at y.
SG.drawText = function (fontId, text, c, x, y) {
  var f = SG.fonts[fontId];
  if (!f || !text) return;
  var ctx = SG.ctx;
  ctx.font = f.css;
  ctx.textBaseline = 'alphabetic';
  ctx.fillStyle = SG.css(c);
  ctx.fillText(text, Math.round(x), Math.round(y + f.ascent));
};

// SwinGame draws the text being typed just before the screen is shown.
SG.drawCollectedText = function () {
  var r = SG.reading;
  if (r && r.text) SG.drawText(r.font, r.text, r.color, r.x, r.y);
  if (SG.mouseLocked && SG.cursorShown) SG.drawCursor();
};

// The browser hides the real cursor while the mouse is locked, so the menus need their own.
SG.drawCursor = function () {
  var ctx = SG.ctx, x = SG.mouse.x, y = SG.mouse.y;
  ctx.beginPath();
  [[0, 0], [0, 17], [4, 13.4], [6.8, 19.6], [9.4, 18.4], [6.7, 12.4], [12, 12]].forEach(function (p) { ctx.lineTo(x + p[0], y + p[1]); });
  ctx.closePath();
  ctx.fillStyle = '#fff';
  ctx.strokeStyle = '#000';
  ctx.lineWidth = 1.2;
  ctx.fill();
  ctx.stroke();
};

SG.setCursor = function (visible) {
  SG.cursorShown = visible;
  if (SG.canvas) SG.canvas.style.cursor = visible ? 'default' : 'none';
};

SG.toggleFullScreen = function () {
  // key_down() stays true for every frame Alt+Enter is held, so ignore
  // repeats for half a second.
  var t = performance.now();
  if (t - SG.lastFullscreenToggle < 500) return;
  SG.lastFullscreenToggle = t;
  if (document.fullscreenElement) SG.leaveFullScreen();
  else SG.enterFullScreen();
};

// In full screen, a browser uses up the first press of Escape on leaving it,
// and the game never hears about it. Chrome and Edge will pass Escape on if
// asked, so it can go back to the menu without leaving full screen. (Holding it
// down still leaves.) In other browsers, one press does both.
SG.leavingFullScreen = false;
SG.enterFullScreen = function () {
  var stage = document.getElementById('stage');
  if (!stage.requestFullscreen) return;
  SG.lockMouse();   // first, because browsers only allow it straight after a click or key press, and full screen uses that up
  Promise.resolve(stage.requestFullscreen()).then(function () {
    if (navigator.keyboard && navigator.keyboard.lock) return navigator.keyboard.lock(['Escape']);
  }).catch(function () { /* the browser said no; carry on */ });
};
SG.leaveFullScreen = function () {
  if (!document.fullscreenElement) return;
  SG.leavingFullScreen = true;
  document.exitFullscreen();
};
SG.isTouch = function () { return matchMedia('(hover: none) and (pointer: coarse)').matches; };
document.addEventListener('fullscreenchange', function () {
  SG.fitScreen();
  if (document.fullscreenElement) return;
  SG.unlockMouse();
  // Phones leave full screen with a swipe, which shouldn't end the game.
  if (!SG.leavingFullScreen && !SG.isTouch()) SG.tapKey(27);
  SG.leavingFullScreen = false;
});

// ---------------------------------------------------------------- the mouse in full screen

// On a Mac, the Dock slides up over the game when the cursor touches the bottom
// of the screen. So in full screen the browser holds the real cursor still and
// only reports how far the mouse moves, and SG.pointer follows it. That also
// keeps the ship from getting stuck when the mouse leaves the picture.
SG.lockMouse = function () {
  var canvas = document.getElementById('canvas');
  if (!SG.running || SG.mouseLocked || SG.isTouch() || !canvas.requestPointerLock) return;
  Promise.resolve(canvas.requestPointerLock()).catch(function () { /* the next click tries again */ });
};
SG.unlockMouse = function () {
  if (!SG.mouseLocked) return;
  SG.unlocking = true;
  document.exitPointerLock();
};
document.addEventListener('pointerlockchange', function () {
  SG.mouseLocked = document.pointerLockElement !== null;
  if (SG.mouseLocked) return;
  if (SG.unlocking) { SG.unlocking = false; return; }
  // The browser let go of it. If the player has gone to another app, that's
  // all. Otherwise they pressed Escape, in a browser that uses the first press
  // for this, so pass it on to the game.
  setTimeout(function () {
    if (document.fullscreenElement && document.hasFocus() && !document.hidden && !SG.mouseLocked) SG.tapKey(27);
  }, 150);
});

// Where a mouse event is, in the game's pixels.
SG.locate = function (e) {
  if (SG.mouseLocked) {
    var scale = SG.h / SG.canvas.getBoundingClientRect().height;
    if (e.type === 'pointermove') {
      SG.pointer.x += e.movementX * scale;
      SG.pointer.y += e.movementY * scale;
    }
    SG.pointer.x = Math.min(SG.w, Math.max(0, SG.pointer.x));
    SG.pointer.y = Math.min(SG.h, Math.max(0, SG.pointer.y));
  } else {
    SG.pointer = SG.toCanvas(e.clientX, e.clientY);
  }
  return SG.pointer;
};

// ---------------------------------------------------------------- audio

SG.playSound = function (id) {
  var buf = SG.sounds[id];
  if (!buf || !SG.audio) return;
  var src = SG.audio.createBufferSource();
  src.buffer = buf;
  if (SG.isHit[id]) {
    // A bomb can land a dozen hits at once, which should sound like one good one.
    // Rapid fire lands six a second, so each is a slightly different pitch.
    var t = performance.now();
    if (t - SG.lastHit < 40) return;
    SG.lastHit = t;
    src.playbackRate.value = 0.93 + Math.random() * 0.14;
  }
  src.connect(SG.master);
  SG.playing[id]++;
  src.onended = function () { SG.playing[id]--; };
  src.start();
};

SG.setMuted = function (m) {
  SG.muted = m;
  if (SG.master) SG.master.gain.value = m ? 0 : 1;
};

// ---------------------------------------------------------------- input

SG.KEYS = {
  Enter: 13, NumpadEnter: 13, Escape: 27, Backspace: 8, Tab: 9, Space: 32, Delete: 127,
  ArrowUp: 273, ArrowDown: 274, ArrowRight: 275, ArrowLeft: 276,
  ShiftRight: 303, ShiftLeft: 304, ControlRight: 305, ControlLeft: 306,
  AltRight: 307, AltLeft: 308, MetaRight: 309, MetaLeft: 310,
};
SG.keyCode = function (e) {
  if (SG.KEYS[e.code] !== undefined) return SG.KEYS[e.code];
  var m = /^Key([A-Z])$/.exec(e.code);
  if (m) return m[1].toLowerCase().charCodeAt(0);
  m = /^Digit([0-9])$/.exec(e.code);
  if (m) return m[1].charCodeAt(0);
  return 0;
};

SG.toCanvas = function (clientX, clientY) {
  var r = SG.canvas.getBoundingClientRect();
  return {
    x: (clientX - r.left) * SG.w / r.width,
    y: (clientY - r.top) * SG.h / r.height,
  };
};

// Browsers number the mouse buttons from 0 and SwinGame from 1, both in the
// order left, middle, right.
SG.pushClick = function (button) {
  SG.queue.push({ t: 'click', button: button <= 2 ? button + 1 : 0 });
};

// Press and let go of a key, for on-screen buttons.
SG.tapKey = function (code) {
  SG.queue.push({ t: 'down', code: code, key: '' }, { t: 'up', code: code });
};

SG.attachInput = function () {
  // Which buttons are down now. A press only counts if it starts on the game.
  function pushButtons(e) {
    SG.queue.push({ t: 'buttons', held: e.buttons, start: e.target === SG.canvas });
  }
  window.addEventListener('keydown', function (e) {
    var code = SG.keyCode(e);
    // keep Alt from opening the browser's menu, and keys from scrolling the page
    if (code === 307 || code === 308 || code === 32 || (code >= 273 && code <= 276) || code === 8) e.preventDefault();
    SG.queue.push({ t: 'down', code: code, key: e.key });
  });
  window.addEventListener('keyup', function (e) {
    SG.queue.push({ t: 'up', code: SG.keyCode(e) });
  });
  window.addEventListener('blur', function () { SG.queue.push({ t: 'blur' }); });
  window.addEventListener('pointermove', function (e) {
    if (!SG.canvas) return;
    var p = SG.locate(e);
    SG.queue.push({ t: 'move', x: p.x, y: p.y });
    // While one mouse button is held, the browser reports another being let go
    // as a move, not a pointerup. Without this, a right click would get lost
    // whenever it overlapped a left click.
    if (e.button >= 0 && e.target === SG.canvas && !(e.buttons & [1, 4, 2][e.button])) SG.pushClick(e.button);
    if (e.button >= 0) pushButtons(e);
  });
  window.addEventListener('pointerdown', function (e) {
    if (!SG.canvas) return;
    if (e.pointerType === 'mouse' && document.fullscreenElement) SG.lockMouse();   // in case the browser said no before, or the player has come back from another app
    var p = SG.locate(e);
    SG.queue.push({ t: 'move', x: p.x, y: p.y });
    pushButtons(e);
  });
  window.addEventListener('pointercancel', pushButtons);
  window.addEventListener('pointerup', function (e) {
    pushButtons(e);
    if (!SG.canvas || e.target !== SG.canvas) return;
    var p = SG.locate(e);
    SG.queue.push({ t: 'move', x: p.x, y: p.y });
    SG.pushClick(e.button);
  });
  document.addEventListener('visibilitychange', function () { SG.pause('hidden', document.hidden); });
};

// SwinGame's ProcessEvents: apply everything that happened since last time.
SG.processEvents = function () {
  if (SG.wantedWidth !== SG.w) SG.setWidth(SG.wantedWidth);
  SG.clicked.clear();
  // a key pressed and released within one frame still counts as down for that frame
  SG.releaseNext.forEach(function (k) { SG.keys.delete(k); });
  SG.releaseNext.clear();
  var pressedNow = new Set();
  var q = SG.queue;
  SG.queue = [];
  for (var i = 0; i < q.length; i++) {
    var ev = q[i];
    if (ev.t === 'down') {
      SG.keys.add(ev.code);
      pressedNow.add(ev.code);
      SG.textKey(ev);
    } else if (ev.t === 'up') {
      if (pressedNow.has(ev.code)) SG.releaseNext.add(ev.code);
      else SG.keys.delete(ev.code);
      // Macs don't say when a key is let go while Command is down, so when
      // Command comes up, let go of everything that was already down.
      if (ev.code === 309 || ev.code === 310) {
        SG.keys.forEach(function (k) { if (!pressedNow.has(k)) SG.keys.delete(k); });
      }
    } else if (ev.t === 'blur') {
      SG.keys.clear();
      SG.pressed.clear();
    } else if (ev.t === 'buttons') {
      [1, 4, 2].forEach(function (bit, k) {
        if (!(ev.held & bit)) SG.pressed.delete(k + 1);
        else if (ev.start) SG.pressed.add(k + 1);
      });
    } else if (ev.t === 'move') {
      SG.mouse.x = ev.x; SG.mouse.y = ev.y;
    } else if (ev.t === 'click') {
      SG.clicked.add(ev.button);
    }
  }
};

// Text entry, as SwinGame's StartReadingText / ReadingText / TextReadAsASCII.
SG.startReading = function (c, max, font, x, y) {
  SG.reading = { text: '', max: max, font: font, color: c, x: x, y: y };
  SG.readText = '';
};
SG.textKey = function (ev) {
  var r = SG.reading;
  if (!r) return;
  if (ev.code === 13) { SG.readText = r.text; SG.reading = null; }
  else if (ev.code === 27) { SG.readText = ''; SG.reading = null; }
  else if (ev.code === 8) { r.text = r.text.slice(0, -1); SG.readText = r.text; }
  else if (ev.key === ' ' && !r.text) { /* someone still firing when they died, not a name */ }
  else if (ev.key && ev.key.length === 1 && ev.key >= ' ' && ev.key <= '~' && r.text.length < r.max) {
    r.text += ev.key; SG.readText = r.text;
  }
};

// ---------------------------------------------------------------- waiting

// Stops the game and its clock, for as long as there's any reason to.
SG.pause = function (why, on) {
  var was = SG.pausedBy.size > 0;
  if (on) SG.pausedBy.add(why); else SG.pausedBy.delete(why);
  if (!was && on) SG.hiddenSince = performance.now();
  if (was && SG.pausedBy.size === 0) {
    SG.hiddenTotal += performance.now() - SG.hiddenSince;
    SG.hiddenSince = null;
    SG.waiting.splice(0).forEach(function (go) { go(); });
  }
};

// Resolves after ms, but never while the game is paused. It's paused whenever
// the tab is hidden, and SG.now() leaves out that time.
SG.sleep = function (ms) {
  return new Promise(function (resolve) {
    setTimeout(function () {
      if (SG.pausedBy.size === 0) resolve();
      else SG.waiting.push(resolve);
    }, Math.max(0, ms));
  });
};
SG.nextFrame = function () {
  return new Promise(function (resolve) { requestAnimationFrame(function () { resolve(); }); });
};

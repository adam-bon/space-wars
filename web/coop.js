// coop.js - two players on two computers (Emscripten --pre-js, after sg_runtime.js).
//
// The host's computer runs the whole game. For every frame, the game is drawn a
// second time from the other player's point of view, and instead of going on the
// screen, those drawing commands get sent across. So the guest's computer only has
// to draw what it's told, and the two can never disagree about what's happening.
// The guest sends back its mouse and buttons.
//
// The guest's own ship is the exception: it gets drawn wherever the guest's mouse is
// now, so it never feels slow. And whether something hits it is decided by what was
// on the guest's screen at the time (see seen_by() in src/SpaceWars.c).
//
// PeerJS (web/vendor) connects the two browsers to each other. Its free public
// server is only used to introduce them; the game itself goes straight between them.

var Coop = {
  PREFIX: 'spacewars-coop-',
  role: null,            // 'host' or 'guest'
  code: null,            // the end of the link
  peer: null,
  link: null,            // for messages that have to arrive
  fast: null,            // for frames and controls, where a late one is no use
  connected: false,
  playing: false,        // is there a game of two going?
  startPressed: false,
  panelOpen: false,
  tries: 0,
  mate: { shape: 0, away: false, version: '' },
  heard: 0,              // when the other computer last said anything
  stuck: false,          // has it been too long?
  lag: 0,                // milliseconds there and back

  // the host's side
  controls: null,        // the latest from the guest
  used: { fires: 0, bombs: 0 },
  rec: null,             // the frame being recorded
  recipes: [],           // turned and resized pictures: [id, source id, degrees, scale]

  // the guest's side
  frame: null,           // the latest from the host
  frameNumber: 0,
  hostWidth: 0,
  pictures: {},          // the host's number for each turned picture -> id
  mine: { fires: 0, bombs: 0, held: false, keys: new Set() },
};

Coop.real = {};          // SG's own drawing functions
['clear', 'fillRect', 'drawImage', 'drawText', 'rotateImage', 'playSound', 'drawCollectedText', 'processEvents'].forEach(function (name) { Coop.real[name] = SG[name]; });

// ---------------------------------------------------------------- the panel

Coop.el = function (id) { return document.getElementById(id); };

// buttons: [text, function] pairs. link: an address to copy.
Coop.panel = function (title, text, buttons, link) {
  var box = Coop.el('coop'), row = Coop.el('coopbuttons');
  if (!Coop.panelOpen) {
    Coop.panelOpen = true;
    SG.running = false;
    SG.unlockMouse();      // the buttons need the real cursor
  }
  box.hidden = false;
  box.querySelector('.title').textContent = title;
  Coop.el('coopmsg').textContent = text;
  Coop.el('cooplink').hidden = !link;
  if (link) Coop.el('coopaddress').value = link;
  row.textContent = '';
  buttons.forEach(function (b, i) {
    var button = document.createElement('button');
    button.type = 'button';
    button.textContent = b[0];
    if (i > 0) button.className = 'quiet';
    button.onclick = b[1];
    row.appendChild(button);
    if (i === 0) button.focus();
  });
  Coop.escape = buttons.length ? buttons[buttons.length - 1][1] : null;   // Esc does the last one
};

Coop.closePanel = function () {
  if (!Coop.panelOpen) return;
  Coop.panelOpen = false;
  Coop.el('coop').hidden = true;
  SG.running = true;
  if (document.fullscreenElement) SG.lockMouse();
};

Coop.note = function (text, forMs) {
  clearTimeout(Coop.noteTimer);
  if (forMs) Coop.noteTimer = setTimeout(function () { Coop.note(''); }, forMs);
  Coop.el('note').textContent = text || '';
  Coop.el('note').hidden = !text;
};

window.addEventListener('keydown', function (e) {
  if (!Coop.panelOpen) return;
  if (e.key === 'Escape' && Coop.escape) { e.preventDefault(); Coop.escape(); }
  e.stopImmediatePropagation();
}, true);

// ---------------------------------------------------------------- connecting

Coop.version = function () { return BUILD + '.' + SG.version; };

Coop.loadPeerJS = function () {
  if (window.Peer) return Promise.resolve();
  return new Promise(function (resolve, reject) {
    var s = document.createElement('script');
    s.src = 'peerjs.min.js?v=' + BUILD;
    s.onload = resolve;
    s.onerror = function () { s.remove(); reject(new Error('peerjs')); };
    document.head.appendChild(s);
  });
};

Coop.newCode = function () {
  var letters = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789', n = new Uint32Array(6);   // no letters that look like numbers
  crypto.getRandomValues(n);
  return Array.from(n, function (v) { return letters[v % letters.length]; }).join('');
};

Coop.address = function () { return location.origin + location.pathname + '?join=' + Coop.code; };

// Co-op, from the main menu.
Coop.open = function () {
  Coop.role = 'host';
  if (Coop.connected) return Coop.ready();
  if (Coop.peer && Coop.peer.open) return Coop.showLink();
  Coop.panel('CO-OP', 'Making you a link\u2026', [['Cancel', Coop.closePanel]]);
  Coop.host();
};

Coop.host = function () {
  if (Coop.peer) Coop.peer.destroy();
  Coop.code = Coop.newCode();
  Coop.loadPeerJS().then(function () {
    var peer = Coop.peer = new Peer(Coop.PREFIX + Coop.code, window.COOP_SERVER || {});
    peer.on('open', function () { if (Coop.panelOpen && !Coop.connected) Coop.showLink(); });
    peer.on('connection', function (link) {
      link.on('open', function () {
        var who = link.metadata && link.metadata.who;
        // Someone else already has the seat, unless they've gone quiet. The same person coming back can always have it.
        if (Coop.link && Coop.link.open && Coop.link !== link && who !== Coop.link.metadata.who && (Coop.mate.away || performance.now() - Coop.heard < 3000)) {
          link.send({ t: 'full' });
          setTimeout(function () { link.close(); }, 500);
          return;
        }
        if (Coop.link && Coop.link !== link) Coop.dropped(Coop.link);
        Coop.attach(link);
      });
    });
    // Losing touch with the server doesn't matter once the players are connected, but a mate who drops out needs it to get back in.
    peer.on('disconnected', function () { setTimeout(function () { if (Coop.peer === peer && !peer.destroyed && peer.disconnected) peer.reconnect(); }, 2000); });
    peer.on('error', function (e) {
      if (peer !== Coop.peer || Coop.connected) return;
      if (e.type === 'unavailable-id') return Coop.host();
      Coop.failed('Couldn\u2019t make a link. Check your internet connection and try again.');
    });
  }).catch(function () { Coop.failed('Couldn\u2019t make a link. Check your internet connection and try again.'); });
};

Coop.failed = function (text) {
  if (!Coop.panelOpen) return;
  Coop.panel('CO-OP', text, [['Try again', Coop.role === 'guest' ? function () { Coop.tries = 0; Coop.join(Coop.code); } : Coop.open], ['Back to menu', Coop.leave]]);
};

Coop.showLink = function () {
  Coop.panel('CO-OP', 'Send this link to your mate, and keep this open. You can start once they\u2019re in.', [['Copy link', Coop.copyLink], ['Cancel', Coop.closePanel]], Coop.address());
};

Coop.copyLink = function () {
  var box = Coop.el('coopaddress'), button = this;
  function done(ok) { button.textContent = ok ? 'Copied' : 'Press Ctrl or Cmd + C'; setTimeout(function () { button.textContent = 'Copy link'; }, 2000); }
  box.focus(); box.select();
  if (navigator.clipboard) navigator.clipboard.writeText(box.value).then(function () { done(true); }, function () { done(document.execCommand('copy')); });
  else done(document.execCommand('copy'));
};

// Both of them are in: the host can start.
Coop.ready = function () {
  Coop.panel('YOUR MATE\u2019S HERE', 'You share one score, but watch out: you can shoot each other, and crash into each other. If your mate goes down, find a revive and touch their wreck.',
    [['Start', function () { Coop.startPressed = true; Coop.closePanel(); }], ['Not yet', Coop.closePanel]]);
};
Coop.takeStart = function () {
  var go = Coop.startPressed && Coop.connected;
  Coop.startPressed = false;
  return go;
};

// Which browser this is, so that the host knows when it's the same mate coming back.
Coop.me = function () {
  var who = Coop.who;
  try { who = who || localStorage.getItem('spacewars.me'); } catch (e) { /* no storage */ }
  if (!who) {
    who = Coop.newCode() + Coop.newCode();
    try { localStorage.setItem('spacewars.me', who); } catch (e) { /* no storage */ }
  }
  return (Coop.who = who);
};

// Opening the link.
Coop.join = function (code) {
  Coop.role = 'guest';
  Coop.code = code;
  Coop.panel('CO-OP', Coop.tries ? 'Lost the connection. Trying again\u2026' : 'Finding your mate\u2026', [['Back to menu', Coop.leave]]);
  if (Coop.peer) Coop.peer.destroy();
  clearTimeout(Coop.giveUp);
  Coop.giveUp = setTimeout(function () { if (!Coop.connected) Coop.retry('Couldn\u2019t get through to your mate\u2019s computer. Some work, school and mobile networks block this, so if it keeps happening, try home wifi.'); }, Coop.tries ? 8000 : 15000);
  Coop.loadPeerJS().then(function () {
    var peer = Coop.peer = new Peer(window.COOP_SERVER || {});
    peer.on('open', function () {
      if (peer !== Coop.peer) return;
      var link = peer.connect(Coop.PREFIX + code, { reliable: true, serialization: 'json', metadata: { who: Coop.me() } });
      link.on('open', function () { if (peer === Coop.peer) Coop.attach(link); });
    });
    peer.on('error', function (e) {
      if (peer !== Coop.peer || Coop.connected) return;
      Coop.retry(e.type === 'peer-unavailable' ? 'Couldn\u2019t find that game. Your mate needs to have Space Wars open, on the co-op screen. If they\u2019ve closed it, ask them for a new link.' : 'Couldn\u2019t connect. Check your internet connection.');
    });
  }).catch(function () { Coop.failed('Couldn\u2019t connect. Check your internet connection.'); });
};

Coop.retry = function (why) {
  clearTimeout(Coop.giveUp);
  if (Coop.role !== 'guest') return;
  if (Coop.tries > 0 && Coop.tries < 5) { Coop.tries++; setTimeout(function () { if (Coop.role === 'guest' && !Coop.connected) Coop.join(Coop.code); }, 2000); }
  else { Coop.tries = 0; Coop.failed(why); }
};

// The two computers can talk now. The second channel doesn't wait for anything that gets lost on the way.
Coop.attach = function (link) {
  Coop.link = link;
  Coop.heard = performance.now();
  Coop.controls = null;
  Coop.frame = null;
  Coop.pictures = {};
  var fast = Coop.fast = link.peerConnection.createDataChannel('fast', { negotiated: true, id: 77, ordered: false, maxRetransmits: 0 });
  fast.binaryType = 'arraybuffer';
  fast.onopen = function () { Coop.greet(link); };
  fast.onmessage = function (e) { if (link === Coop.link) Coop.hearFast(e.data); };
  link.on('data', function (m) { if (link === Coop.link && m && typeof m === 'object') Coop.hear(m); });
  link.on('close', function () { Coop.dropped(link); });
  link.on('error', function () { Coop.dropped(link); });
  link.peerConnection.addEventListener('connectionstatechange', function () { if (/failed|closed/.test(this.connectionState)) Coop.dropped(link); });
  if (fast.readyState === 'open') Coop.greet(link);
};
Coop.greet = function (link) { if (link === Coop.link) Coop.send({ t: 'hello', version: Coop.version(), shape: Coop.shape() }); };

Coop.send = function (m) { if (Coop.link && Coop.link.open) Coop.link.send(m); };

Coop.hear = function (m) {
  Coop.heard = performance.now();
  switch (m.t) {
    case 'hello':
      if (m.version !== Coop.version()) return Coop.mismatch();
      Coop.mate = { shape: +m.shape || 0, away: false };
      Coop.connected = true;
      Coop.tries = 0;
      clearTimeout(Coop.giveUp);
      Coop.note('');
      if (Coop.role === 'host') {
        Coop.send({ t: 'pictures', list: Coop.recipes.map(Coop.describe) });
        Coop.send({ t: 'state', playing: Coop.playing });
        if (document.hidden) Coop.send({ t: 'away', on: true });
        if (!Coop.playing) Coop.ready();
      }
      SG.fitScreen();
      break;
    case 'wrong': Coop.mismatch(); break;
    case 'full':
      Coop.link = null;
      Coop.tries = 0;
      Coop.failed('That game already has two players.');
      break;
    case 'state':
      if (Coop.role !== 'guest') break;
      Coop.setPlaying(!!m.playing);
      break;
    case 'pictures': m.list.forEach(Coop.addPicture); break;
    case 'sound': if (Coop.role === 'guest' && Object.prototype.hasOwnProperty.call(SG.soundByFile, m.file)) Coop.real.playSound(SG.soundByFile[m.file]); break;
    case 'shape': Coop.mate.shape = +m.shape || 0; SG.fitScreen(); break;
    case 'away': Coop.setMateAway(!!m.on); break;
    case 'score': if (Coop.role === 'guest') Coop.addScore(String(m.name), Math.floor(+m.score) || 0, !!m.crowned); break;
    case 'ping': Coop.send({ t: 'pong', at: m.at }); break;
    case 'pong': Coop.lag = performance.now() - m.at; break;
    case 'bye': Coop.dropped(Coop.link, true); break;
  }
};

Coop.mismatch = function () {
  if (Coop.link) { Coop.send({ t: 'wrong' }); }
  var link = Coop.link;
  Coop.link = null;
  Coop.connected = false;
  setTimeout(function () { if (link) link.close(); }, 500);
  Coop.panel('CO-OP', 'One of you has an older version of the game open. Both of you refresh the page, then make a new link.', [['Refresh', function () { location.href = location.pathname; }], ['Back to menu', Coop.leave]]);
};

Coop.dropped = function (link, onPurpose) {
  if (!link || link !== Coop.link) return;
  Coop.link = null;
  Coop.connected = false;
  Coop.mate.away = false;
  SG.pause('mate', false);
  SG.pause('connection', false);
  Coop.stuck = false;
  try { link.close(); } catch (e) { /* already closed */ }
  if (Coop.role === 'host') {
    Coop.controls = null;
    if (Coop.playing) Coop.note(onPurpose ? 'Your mate left. They can come back with the same link.' : 'Your mate has dropped out. They can come back with the same link.', 6000);
    else if (Coop.panelOpen) Coop.showLink();
  } else {
    Coop.setPlaying(false, true);
    if (onPurpose) return Coop.panel('CO-OP', 'Your mate has left the game.', [['Back to menu', Coop.leave]]);
    Coop.tries = 1;
    Coop.join(Coop.code);
  }
  SG.fitScreen();
};

// Back to playing alone.
Coop.leave = function () {
  clearTimeout(Coop.giveUp);
  Coop.send({ t: 'bye' });
  var peer = Coop.peer;
  Coop.link = null; Coop.peer = null; Coop.connected = false; Coop.startPressed = false; Coop.tries = 0;
  if (Coop.role === 'guest') {
    Coop.setPlaying(false, true);
    history.replaceState(null, '', location.pathname);     // so that a refresh doesn't join again
  }
  Coop.role = null;
  setTimeout(function () { if (peer) peer.destroy(); }, 300);
  Coop.note('');
  Coop.closePanel();
  SG.fitScreen();
};

setInterval(function () {
  if (!Coop.link) return;
  Coop.send({ t: 'ping', at: performance.now() });
  if (performance.now() - Coop.heard > (Coop.mate.away || document.hidden ? 90000 : 8000)) Coop.dropped(Coop.link);
}, 1000);

// If the connection stops for a moment, so does the game, so that nobody dies because of it.
setInterval(function () {
  var stuck = Coop.connected && Coop.playing && !Coop.mate.away && !document.hidden && performance.now() - Coop.heard > 1500;
  if (stuck === Coop.stuck) return;
  Coop.stuck = stuck;
  if (Coop.role === 'host') SG.pause('connection', stuck);
  if (stuck) Coop.note('Waiting for the connection\u2026');
  else if (Coop.connected) Coop.note('');
}, 250);
window.addEventListener('pagehide', function () { Coop.send({ t: 'bye' }); });

// If either of them looks at something else, the game waits, but not forever.
Coop.setMateAway = function (on) {
  Coop.mate.away = on;
  clearTimeout(Coop.waiting);
  if (!Coop.playing) return;
  Coop.note(on ? 'Paused while your mate looks at something else' : '');
  if (Coop.role !== 'host') return;
  SG.pause('mate', on);
  if (on) Coop.waiting = setTimeout(function () { SG.pause('mate', false); Coop.note(''); }, 30000);
};
document.addEventListener('visibilitychange', function () { if (Coop.connected) Coop.send({ t: 'away', on: document.hidden }); });

// ---------------------------------------------------------------- the size of the game

// Both players have to have the same amount of room, so the game is as wide as the
// narrower of their screens. In a window it can be any shape, so that doesn't count.
Coop.shape = function () { return document.fullscreenElement ? window.innerWidth / window.innerHeight : 0; };
Coop.worldWidth = function () {
  if (!Coop.playing) return 0;
  if (Coop.role === 'guest') return Coop.hostWidth;
  var shapes = [Coop.shape(), Coop.connected ? Coop.mate.shape : 0].filter(Boolean);
  var shape = Math.min(2.4, Math.max(1.6, shapes.length ? Math.min.apply(null, shapes) : 1.6));
  return 2 * Math.round(SG.h * shape / 2);
};
window.addEventListener('resize', function () { if (Coop.connected) Coop.send({ t: 'shape', shape: Coop.shape() }); });

Coop.setPlaying = function (on, quietly) {
  Coop.playing = on;
  Coop.el('stage').classList.toggle('two', on);
  if (Coop.role === 'host') {
    if (Coop.controls) Coop.used = { fires: Coop.controls.fires, bombs: Coop.controls.bombs };   // nothing pressed before now counts
    Coop.rec = null;
    Coop.send({ t: 'state', playing: on });
    SG.pause('mate', on && Coop.mate.away);
    if (!on) Coop.note('');
  } else if (!quietly) {
    Coop.frame = null;
    Coop.frameNumber = 0;
    Coop.note('');
    if (on) { Coop.closePanel(); SG.setCursor(false); }
    else { SG.setCursor(true); Coop.panel('YOU\u2019RE IN', 'Waiting for your mate to press Start\u2026', [['Leave', Coop.leave]]); }
  }
  SG.fitScreen();
};

// ---------------------------------------------------------------- the host: recording what the guest should see

// Pictures are numbered by where they come in the manifest, which is the same for both. Turned ones come after those.
Coop.pictureNumber = function (id) {
  if (!Coop.numbers) {
    Coop.numbers = {};
    SG.manifest.images.forEach(function (f, n) { Coop.numbers[SG.imageByFile[f]] = n; });
  }
  return Coop.numbers[id];
};
Coop.describe = function (r) { return [Coop.pictureNumber(r[0]), Coop.pictureNumber(r[1]), r[2], r[3]]; };

SG.rotateImage = function (id, degrees, scale) {
  var made = Coop.real.rotateImage.call(SG, id, degrees, scale);
  Coop.pictureNumber(id);
  Coop.numbers[made] = 1000 + Coop.recipes.length;
  Coop.recipes.push([made, id, degrees, scale]);
  if (Coop.role === 'host' && Coop.connected) Coop.send({ t: 'pictures', list: [Coop.describe([made, id, degrees, scale])] });
  return made;
};

// only: the guest's view, which doesn't go on this screen. Otherwise, both see the same thing.
Coop.startRecording = function (only, frame) {
  if (!Coop.buffer) { Coop.buffer = new ArrayBuffer(60000); Coop.view = new DataView(Coop.buffer); }
  Coop.view.setUint8(0, 1);
  Coop.view.setUint32(1, frame);
  Coop.view.setUint16(5, SG.w);
  Coop.rec = { only: only, n: 7, own: null };
};
Coop.finishRecording = function () {
  var rec = Coop.rec, fast = Coop.fast;
  Coop.rec = null;
  if (rec && Coop.connected && fast && fast.readyState === 'open' && fast.bufferedAmount < 100000) fast.send(new Uint8Array(Coop.buffer, 0, rec.n));
};
Coop.startFrame = function (frame) { Coop.startRecording(true, frame); };
Coop.sendFrame = Coop.finishRecording;
Coop.ownShip = function (own, x, y) { if (Coop.rec && Coop.rec.only) Coop.rec.own = own ? { x: x, y: y } : null; };
Coop.setMirror = function (on) { Coop.mirror = on; if (!on) Coop.rec = null; };

Coop.write = {
  clear: function (c) { var v = Coop.view, r = Coop.rec; v.setUint8(r.n, 1); v.setUint32(r.n + 1, c >>> 0); r.n += 5; },
  drawImage: function (id, x, y) {
    var v = Coop.view, r = Coop.rec, number = Coop.pictureNumber(id);
    if (number === undefined) return;
    v.setUint8(r.n, r.own ? 3 : 2);
    v.setUint16(r.n + 1, number);
    v.setInt16(r.n + 3, Math.round(x) - (r.own ? r.own.x : 0));
    v.setInt16(r.n + 5, Math.round(y) - (r.own ? r.own.y : 0));
    r.n += 7;
  },
  drawText: function (font, text, c, x, y) {
    var v = Coop.view, r = Coop.rec, length = Math.min(200, text ? text.length : 0);
    v.setUint8(r.n, 4);
    v.setUint8(r.n + 1, SG.fonts[font].size);
    v.setUint32(r.n + 2, c >>> 0);
    v.setInt16(r.n + 6, Math.round(x));
    v.setInt16(r.n + 8, Math.round(y));
    v.setUint8(r.n + 10, length);
    for (var i = 0; i < length; i++) v.setUint8(r.n + 11 + i, text.charCodeAt(i) & 255);
    r.n += 11 + length;
  },
  fillRect: function (c, x, y, w, h) {
    var v = Coop.view, r = Coop.rec;
    v.setUint8(r.n, 5);
    v.setUint32(r.n + 1, c >>> 0);
    [x, y, w, h].forEach(function (a, i) { v.setInt16(r.n + 5 + i * 2, Math.round(a)); });
    r.n += 13;
  },
};
Object.keys(Coop.write).forEach(function (name) {
  SG[name] = function () {
    if (Coop.mirroring()) return;       // the guest's own menu is still running underneath
    if (Coop.mirror && Coop.connected && name === 'clear') Coop.startRecording(false, 0);
    if (Coop.rec) {
      if (Coop.rec.n < 59000) Coop.write[name].apply(null, arguments);
      if (Coop.rec.only) return;
    }
    return Coop.real[name].apply(SG, arguments);
  };
});

SG.playSound = function (id) {
  if (Coop.role === 'host' && Coop.playing && Coop.connected) {
    if (!Coop.soundFiles) { Coop.soundFiles = {}; Object.keys(SG.soundByFile).forEach(function (f) { Coop.soundFiles[SG.soundByFile[f]] = f; }); }
    Coop.send({ t: 'sound', file: Coop.soundFiles[id] });
  }
  return Coop.real.playSound.call(SG, id);
};

// What the guest is doing, for coop_read_controls(). Presses arrive as running totals, so that one isn't lost if its message is.
Coop.readControls = function () {
  if (!Coop.connected) return null;
  var c = Coop.controls;
  if (!c) return { x: SG.w * 2 / 3, y: SG.h - 44, held: false, fire: false, bomb: false, frame: 0 };
  var fire = c.fires !== Coop.used.fires, bomb = c.bombs !== Coop.used.bombs;
  Coop.used = { fires: c.fires, bombs: c.bombs };
  return { x: c.x, y: c.y, held: c.held, fire: fire, bomb: bomb, frame: c.frame };
};

// ---------------------------------------------------------------- the guest: drawing it, and sending the controls

Coop.mirroring = function () { return Coop.role === 'guest' && Coop.connected && Coop.playing; };

Coop.addPicture = function (p) {
  var number = p[0], from = SG.imageByFile[SG.manifest.images[p[1]]];
  if (from === undefined || Coop.pictures[number] !== undefined) return;
  Coop.pictures[number] = Coop.real.rotateImage.call(SG, from, +p[2], +p[3]);
};

Coop.shipAt = function () {
  function between(low, v, high) { return v < low ? low : v > high ? high : v; }
  return { x: between(0, Math.round(SG.mouse.x) - 43, SG.w - 86), y: between(0, Math.round(SG.mouse.y) - 44, SG.h - 88) };   // half the size of the ship, as in control_ship()
};

Coop.hearFast = function (data) {
  if (!(data instanceof ArrayBuffer) || data.byteLength < 7) return;
  var v = new DataView(data), number = v.getUint32(1);
  Coop.heard = performance.now();
  if (Coop.role === 'guest' && v.getUint8(0) === 1) {
    if (number && number < Coop.frameNumber && Coop.frameNumber - number < 600) return;   // it got overtaken on the way
    Coop.frame = v;
    Coop.frameNumber = number;
    if (v.getUint16(5) !== Coop.hostWidth) { Coop.hostWidth = Math.min(1440, Math.max(800, v.getUint16(5))); SG.fitScreen(); }
  } else if (Coop.role === 'host' && v.getUint8(0) === 2 && data.byteLength >= 12) {
    var old = Coop.controls;
    if (old && number < old.frame && old.frame - number < 600) return;
    Coop.controls = { frame: number, x: v.getInt16(5), y: v.getInt16(7), held: v.getUint8(9) > 0, fires: v.getUint8(10), bombs: v.getUint8(11) };
    if (!old) Coop.used = { fires: Coop.controls.fires, bombs: Coop.controls.bombs };
  }
};

Coop.draw = function (v) {
  var i = 7, real = Coop.real, ship = Coop.shipAt(), id, own, text, length, k;
  while (i < v.byteLength) {
    switch (v.getUint8(i)) {
      case 1: real.clear.call(SG, v.getUint32(i + 1)); i += 5; break;
      case 2: case 3:
        own = v.getUint8(i) === 3;
        id = v.getUint16(i + 1);
        id = id >= 1000 ? Coop.pictures[id] : SG.imageByFile[SG.manifest.images[id]];
        if (id !== undefined) real.drawImage.call(SG, id, v.getInt16(i + 3) + (own ? ship.x : 0), v.getInt16(i + 5) + (own ? ship.y : 0));
        i += 7;
        break;
      case 4:
        length = v.getUint8(i + 10);
        text = '';
        for (k = 0; k < length; k++) text += String.fromCharCode(v.getUint8(i + 11 + k));
        real.drawText.call(SG, SG.loadFont('retro.ttf', v.getUint8(i + 1)), text, v.getUint32(i + 2), v.getInt16(i + 6), v.getInt16(i + 8));
        i += 11 + length;
        break;
      case 5: real.fillRect.call(SG, v.getUint32(i + 1), v.getInt16(i + 5), v.getInt16(i + 7), v.getInt16(i + 9), v.getInt16(i + 11)); i += 13; break;
      default: return;
    }
  }
};

// The game calls this at the end of every frame it draws.
SG.drawCollectedText = function () {
  if (Coop.mirroring()) {
    if (Coop.frame) { try { Coop.draw(Coop.frame); } catch (e) { /* a frame that got cut short */ } }
    return;
  }
  Coop.real.drawCollectedText.call(SG);
  if (Coop.rec && !Coop.rec.only) Coop.finishRecording();
};

// The game calls this at the start of every frame. While the guest's screen is showing the host's
// game, its own menu is still running underneath, so it mustn't hear about any keys or clicks.
SG.processEvents = function () {
  if (Coop.keys) { SG.keys = Coop.keys; Coop.keys = null; }
  if (Coop.panelOpen) { SG.queue = SG.queue.filter(function (ev) { return ev.t === 'move' || ev.t === 'up' || ev.t === 'blur'; }); }
  Coop.real.processEvents.call(SG);
  if (!Coop.mirroring()) return;

  var mine = Coop.mine, keys = SG.keys, ship = SG.mouse;
  function pressed(codes) { return codes.some(function (k) { return keys.has(k) && !mine.keys.has(k); }); }
  if (SG.clicked.has(1)) mine.fires++;
  if (pressed([32])) mine.fires++;
  if (SG.clicked.has(3)) mine.bombs++;
  if (pressed([305, 306, 309, 310])) mine.bombs++;
  if (pressed([13]) && (keys.has(307) || keys.has(308))) SG.toggleFullScreen();
  if (pressed([27])) {
    if (Coop.frameNumber === 0) Coop.setPlaying(false);    // on the high scores, it only means they've finished looking
    else Coop.leave();
    return;
  }
  mine.held = SG.pressed.has(1) || keys.has(32);
  mine.keys = new Set(keys);
  SG.clicked.clear();
  Coop.keys = keys;
  SG.keys = new Set();

  if (Coop.fast && Coop.fast.readyState === 'open' && Coop.fast.bufferedAmount < 20000) {
    var v = new DataView(new ArrayBuffer(12));
    v.setUint8(0, 2);
    v.setUint32(1, Coop.frameNumber);
    v.setInt16(5, Math.round(ship.x));
    v.setInt16(7, Math.round(ship.y));
    v.setUint8(9, mine.held ? 1 : 0);
    v.setUint8(10, mine.fires & 255);
    v.setUint8(11, mine.bombs & 255);
    Coop.fast.send(v.buffer);
  }
};

// ---------------------------------------------------------------- high scores

Coop.shareScore = function (name, score, crowned) { Coop.send({ t: 'score', name: name, score: score, crowned: crowned }); };

// The guest keeps the team's score too, in the same kind of file the game writes: a line for the name, then one for the score.
Coop.addScore = function (name, score, crowned) {
  name = name.replace(/[^ -~]/g, '').trim().slice(0, 25) || 'No name';
  var lines = FS.readFile('/coop_scores.dat', { encoding: 'utf8' }).split('\n'), list = [], i;
  for (i = 0; i + 1 < lines.length; i += 2) list.push([lines[i], lines[i + 1]]);
  for (i = 0; i < list.length && parseInt(list[i][1], 10) >= score; i++);
  list.splice(i, 0, [name, score + (crowned ? ' *' : '')]);
  FS.writeFile('/coop_scores.dat', list.slice(0, 10).map(function (s) { return s[0] + '\n' + s[1] + '\n'; }).join(''));
};

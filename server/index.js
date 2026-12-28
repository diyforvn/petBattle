'use strict';
// Linh Thú server: HTTP (web + /data) + WebSocket (board & viewer). Chạy: node index.js [port]
const http = require('http'), fs = require('fs'), path = require('path'), os = require('os');
const { WebSocketServer } = require('ws');
const D = require('./lib/data');
const rng = require('./lib/rng');
const { Battle } = require('./lib/battle');
const { validatePet } = require('./lib/pet');
const { makeBot } = require('./lib/bot');
const Matchmaker = require('./lib/matchmaker');
const rewards = require('./lib/rewards');
const store = require('./lib/store');

const PORT = +process.argv[2] || +process.env.PORT || 8080;
const WEB = path.join(__dirname, '..', 'web');
const DATA = path.join(__dirname, '..', 'data');
const MIME = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.json': 'application/json', '.png': 'image/png', '.css': 'text/css', '.svg': 'image/svg+xml' };
const V = 1;

const clients = new Set();        // mọi kết nối
const boards = new Map();         // device_id -> client
const battles = new Map();        // id -> battle ctx
let battleSeq = 1;

function send(c, o) { if (c.ws.readyState === 1) c.ws.send(JSON.stringify({ v: V, ...o })); }
function toViewers(o) { for (const c of clients) if (c.role === 'viewer') send(c, o); }
function lobby() {
  return {
    t: 'lobby',
    boards: [...boards.values()].map(b => ({ id: b.id, name: b.pet ? b.pet.name : '?', species: b.pet && b.pet.species, lvl: b.pet && b.pet.lvl, status: b.status })),
    battles: [...battles.values()].map(x => ({ id: x.id, mode: x.mode, turn: x.b.turn, sides: x.sides.map(s => s.label), info: x.b.info() })),
    queue: mm.size(), top: store.top(10),
  };
}
function sendActiveSnapshots(c) {
  for (const ctx of battles.values()) {
    send(c, {
      t: 'battle_start',
      battle: ctx.id,
      mode: ctx.mode,
      seed: ctx.seed,
      info: ctx.b.info(),
      sides: ctx.sides.map(s => ({ label: s.label, pet: s.pet })),
      turn: ctx.b.turn,
      log: ctx.b.log.slice(-40),
    });
  }
}

const pushLobby = () => toViewers(lobby());

// ---------- Battle orchestration ----------
function startBattle(sideA, sideB, mode) {
  const id = battleSeq++;
  const seed = (Math.random() * 4294967296) >>> 0;
  const b = new Battle(sideA.pet, sideB.pet, seed);
  const ctx = { id, mode, b, seed, sides: [sideA, sideB], timer: null };
  ctx.sides.forEach((s, i) => { s.side = i; s.label = s.label || (s.client ? s.client.id : 'BOT'); if (s.client) s.client.status = 'battle'; });
  battles.set(id, ctx);
  const info = b.info();
  const head = (i) => ({ t: 'match_found', battle: id, mode, side: i, seed, info, you: ctx.sides[i].pet, opp: ctx.sides[1 - i].pet, oppName: ctx.sides[1 - i].label });
  ctx.sides.forEach((s, i) => s.client && send(s.client, head(i)));
  toViewers({ t: 'battle_start', battle: id, mode, seed, info, sides: ctx.sides.map((s, i) => ({ label: s.label, pet: s.pet })) });
  requestTurn(ctx);
  pushLobby();
}
function requestTurn(ctx) {
  const b = ctx.b;
  ctx.sides.forEach((s, i) => {
    if (!s.client) { b.submit(i, b.autoPick(i)); }
    else send(s.client, { t: 'turn_request', battle: ctx.id, turn: b.turn + 1, timeout_ms: D.B.battle.turn_timeout_ms,
      pp: b.c[i].skills.map(k => k.pp), hp: b.c.map(c => c.hp), sp: b.c.map(c => c.sp) });
  });
  clearTimeout(ctx.timer);
  ctx.timer = setTimeout(() => {                                     // quá hạn => AI chọn thay (AFK)
    ctx.sides.forEach((s, i) => { if (b.needsAction(i)) b.submit(i, b.autoPick(i)); });
    maybeResolve(ctx);
  }, D.B.battle.turn_timeout_ms);
  maybeResolve(ctx);
}
function maybeResolve(ctx) {
  const b = ctx.b;
  if (!b.ready()) return;
  clearTimeout(ctx.timer);
  const ev = b.resolveTurn();
  const msg = { t: 'turn_result', battle: ctx.id, turn: b.turn, events: ev };
  ctx.sides.forEach(s => s.client && send(s.client, msg));
  toViewers(msg);
  if (b.over) return endBattle(ctx);
  setTimeout(() => requestTurn(ctx), ctx.pace || 1200);               // chờ board diễn animation
}
function endBattle(ctx) {
  const b = ctx.b, isBot = ctx.mode !== 'pvp';
  const res = ctx.sides.map((s, i) => {
    const won = b.winner === i;
    const rw = rewards.calc(b.c[i].lvl, b.c[1 - i].lvl, won, isBot || !ctx.sides[1 - i].client);
    return { won, ...rw };
  });
  if (ctx.mode === 'pvp') {
    const [a, c] = ctx.sides.map(s => store.get(s.client.id));
    a.name = ctx.sides[0].label; c.name = ctx.sides[1].label;
    const [na, nc] = rewards.elo(a.elo, c.elo, b.winner === 0);
    a.elo = na; c.elo = nc; (b.winner === 0 ? (a.w++, c.l++) : (c.w++, a.l++)); store.touch();
  }
  ctx.sides.forEach((s, i) => s.client && (s.client.status = 'idle', send(s.client, { t: 'battle_end', battle: ctx.id, winner: b.winner, turns: b.turn, reward: res[i] })));
  toViewers({ t: 'battle_end', battle: ctx.id, winner: b.winner, turns: b.turn, rewards: res });
  battles.delete(ctx.id);
  pushLobby();
}

const mm = new Matchmaker(
  (a, b) => { a.client.status = b.client.status = 'battle'; startBattle({ client: a.client, pet: a.pet, label: a.client.id }, { client: b.client, pet: b.pet, label: b.client.id }, 'pvp'); },
  (e) => startTrainingBot(e.client, e.pet, 'bot'),
);
function startTrainingBot(client, pet, mode, botOpts = {}) {
  const targetLvl = botOpts.lvl != null ? Math.max(1, Math.min(D.B.level_cap, +botOpts.lvl)) : pet.lvl;
  const bot = makeBot(targetLvl, (Math.random() * 4294967296) >>> 0, {
    exactLvl: botOpts.lvl != null || botOpts.species != null,
    species: botOpts.species || null,
    diff: botOpts.diff || 'normal',
  });
  startBattle({ client, pet, label: client.id }, { client: null, pet: bot, label: bot.name }, mode);
}
setInterval(() => mm.tick(), 1000).unref();

// ---------- Message handling ----------
function onMsg(c, m) {
  if (m.v !== V) return send(c, { t: 'error', code: 'bad_version', msg: `server nói v${V}` });
  switch (m.t) {
    case 'hello': {
      if (m.role === 'viewer') {
        c.role = 'viewer';
        send(c, { t: 'welcome', server_time: Math.floor(Date.now() / 1000), data_hash: D.hash });
        send(c, lobby());
        return sendActiveSnapshots(c);
      }
      if (typeof m.device_id !== 'string' || !/^[\w:-]{3,32}$/.test(m.device_id)) return send(c, { t: 'error', code: 'bad_id' });
      c.role = 'board'; c.id = m.device_id; c.status = 'idle'; c.dataOk = m.data_hash === D.hash;
      const old = boards.get(c.id); if (old && old !== c) old.ws.close(4000, 'replaced');
      boards.set(c.id, c);
      send(c, { t: 'welcome', server_time: Math.floor(Date.now() / 1000), data_hash: D.hash, data_ok: c.dataOk });
      if (m.pet) { const e = validatePet(m.pet); if (!e.length) c.pet = m.pet; else send(c, { t: 'error', code: 'bad_pet', detail: e }); }
      return pushLobby();
    }
    case 'sync': {
      if (c.role !== 'board') return;
      const e = validatePet(m.pet);
      if (e.length) return send(c, { t: 'error', code: 'bad_pet', detail: e });
      c.pet = m.pet; return pushLobby();
    }
    case 'queue': {
      if (c.role !== 'board' || c.status !== 'idle') return send(c, { t: 'error', code: 'busy' });
      if (!c.dataOk) return send(c, { t: 'error', code: 'data_mismatch', server: D.hash });
      const e = validatePet(m.pet || c.pet);
      if (e.length) return send(c, { t: 'error', code: 'bad_pet', detail: e });
      c.pet = m.pet || c.pet;
      if (m.mode === 'training') { c.status = 'battle'; startTrainingBot(c, c.pet, 'training'); }
      else if (m.mode === 'pvp') { c.status = 'queue'; mm.add(c, c.pet, !!m.allow_bot); send(c, { t: 'queued', size: mm.size() }); pushLobby(); }
      else send(c, { t: 'error', code: 'bad_mode' });
      return;
    }
    case 'cancel': { if (c.status === 'queue') { mm.remove(c); c.status = 'idle'; send(c, { t: 'cancelled' }); pushLobby(); } return; }
    case 'action': {
      const ctx = battles.get(m.battle); if (!ctx) return;
      const i = ctx.sides.findIndex(s => s.client === c); if (i < 0) return;
      if (!ctx.b.submit(i, m.slot)) return send(c, { t: 'error', code: 'bad_action' });
      return maybeResolve(ctx);
    }
    case 'demo': {                                                     // viewer yêu cầu trận bot-vs-bot (hỗ trợ chọn loài, level, độ khó)
      if (c.role !== 'viewer') return;
      const lvlA = Math.max(1, Math.min(D.B.level_cap, +(m.lvlA || m.lvl) || 25));
      const lvlB = Math.max(1, Math.min(D.B.level_cap, +(m.lvlB || m.lvl) || lvlA));
      const diff = ['easy', 'normal', 'pro'].includes(m.diff) ? m.diff : 'normal';
      const seed = (Math.random() * 4294967296) >>> 0;
      const a = makeBot(lvlA, seed, { exactLvl: true, species: m.speciesA || null, diff });
      const b = makeBot(lvlB, seed ^ 0x9e3779b9, { exactLvl: true, species: m.speciesB || null, diff });
      startBattle({ client: null, pet: a, label: a.name }, { client: null, pet: b, label: b.name }, 'demo'); return;
    }
    case 'pair': {                                                       // viewer ghép tay 2 board đang rảnh
      if (c.role !== 'viewer') return;
      const A = boards.get(m.a), Bd = boards.get(m.b);
      if (!A || !Bd || A === Bd || A.status !== 'idle' || Bd.status !== 'idle' || !A.pet || !Bd.pet || !A.dataOk || !Bd.dataOk) return send(c, { t: 'error', code: 'cannot_pair' });
      A.status = Bd.status = 'battle'; return startBattle({ client: A, pet: A.pet, label: A.id }, { client: Bd, pet: Bd.pet, label: Bd.id }, 'pvp');
    }
    case 'train': {                                                      // viewer cho 1 board đấu tập với bot (có thể chọn loài/level/độ khó bot)
      if (c.role !== 'viewer') return;
      const A = boards.get(m.id);
      if (!A || A.status !== 'idle' || !A.pet || !A.dataOk) return send(c, { t: 'error', code: 'cannot_train' });
      A.status = 'battle';
      return startTrainingBot(A, A.pet, 'training', {
        species: m.botSpecies || null,
        lvl: m.botLvl != null ? +m.botLvl : null,
        diff: ['easy', 'normal', 'pro'].includes(m.diff) ? m.diff : 'normal',
      });
    }
    case 'ping': return send(c, { t: 'pong', n: m.n });
    default: return send(c, { t: 'error', code: 'unknown_type', got: m.t });
  }
}

// ---------- HTTP + WS ----------
const WEB_ROOT = path.resolve(WEB) + path.sep;
const DATA_ROOT = path.resolve(DATA) + path.sep;

function lanIps() {
  const out = [];
  const nets = os.networkInterfaces();
  for (const list of Object.values(nets)) {
    for (const n of list || []) {
      if (n.family === 'IPv4' && !n.internal) out.push(n.address);
    }
  }
  return out;
}

const server = http.createServer((req, res) => {
  let url = '/';
  try { url = decodeURIComponent((req.url || '/').split('?')[0]); }
  catch (_) { res.writeHead(400); return res.end('Bad URL'); }

  if (url === '/api/health') {
    res.writeHead(200, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store' });
    return res.end(JSON.stringify({ ok: true, app: 'linhthu', hash: D.hash }));
  }
  if (url === '/favicon.ico') { res.writeHead(204); return res.end(); }

  let file;
  if (url.startsWith('/data/')) file = path.resolve(DATA, path.basename(url));
  else file = path.resolve(WEB, url === '/' ? 'index.html' : url.replace(/^\/+/, ''));

  const okWeb = file.toLowerCase().startsWith(WEB_ROOT.toLowerCase());
  const okData = file.toLowerCase().startsWith(DATA_ROOT.toLowerCase());
  if (!okWeb && !okData) { res.writeHead(403); return res.end('Forbidden'); }

  fs.readFile(file, (err, buf) => {
    if (err) { res.writeHead(404); return res.end('404 Not Found'); }
    res.writeHead(200, { 'Content-Type': MIME[path.extname(file).toLowerCase()] || 'application/octet-stream', 'Cache-Control': 'no-cache' });
    res.end(buf);
  });
});
const wss = new WebSocketServer({ server, path: '/ws', maxPayload: 16 * 1024 });
wss.on('connection', (ws) => {
  const c = { ws, role: null, id: null, status: 'idle', pet: null, alive: true };
  clients.add(c);
  ws.on('pong', () => { c.alive = true; });
  ws.on('message', (d) => { let m; try { m = JSON.parse(d); } catch (_) { return send(c, { t: 'error', code: 'bad_json' }); } try { onMsg(c, m); } catch (e) { console.error(e); send(c, { t: 'error', code: 'internal' }); } });
  ws.on('close', () => {
    clients.delete(c); mm.remove(c);
    if (c.role === 'board' && boards.get(c.id) === c) boards.delete(c.id);
    for (const ctx of battles.values()) ctx.sides.forEach((s, i) => { if (s.client === c) { s.client = null; } });   // mất kết nối => AI tiếp quản
    pushLobby();
  });
});
setInterval(() => { for (const c of clients) { if (!c.alive) { c.ws.terminate(); continue; } c.alive = false; try { c.ws.ping(); } catch (_) {} } }, 15000).unref();

if (require.main === module) {
  server.on('error', (err) => {
    if (err.code === 'EADDRINUSE') {
      console.error(`Cong ${PORT} dang duoc su dung. Neu server da chay san, hay mo http://localhost:${PORT}`);
      process.exit(2);
    }
    console.error('Loi khoi dong server:', err.message);
    process.exit(1);
  });
  server.listen(PORT, '0.0.0.0', () => {
    console.log('====================================================');
    console.log(`  LINH THU SERVER DANG CHAY  (data ${D.hash})`);
    console.log(`  Web (PC nay):   http://localhost:${PORT}`);
    for (const ip of lanIps()) {
      console.log(`  Web (LAN):      http://${ip}:${PORT}`);
      console.log(`  ESP32 WS URL:   ws://${ip}:${PORT}/ws`);
    }
    console.log('  Dong cua so nay de tat server.');
    console.log('====================================================');
  });
}
module.exports = { server, wss, D };

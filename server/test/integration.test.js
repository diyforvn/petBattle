'use strict';
const test = require('node:test'), assert = require('node:assert');
process.env.LT_STATE = require('os').tmpdir() + '/lt_lb_test.json';
const { server } = require('../index');
const { fakeBoard } = require('../../tools/fake_board');
const WebSocket = require('ws');
let port;
test.before(() => new Promise(r => server.listen(0, () => { port = server.address().port; r(); })));
test.after(() => { server.close(); setTimeout(() => process.exit(0), 100); });
const url = () => `ws://localhost:${port}/ws`;

test('training với bot: nhận match_found → turn_request → battle_end + thưởng', async () => {
  const r = await fakeBoard(url(), 'training', 'tb-1', 12, 1);
  assert.ok(r.end, JSON.stringify(r.error));
  assert.ok(['match_found', 'turn_request', 'turn_result', 'battle_end'].every(t => r.seen.includes(t)));
  assert.ok(r.end.reward.xp > 0 && r.end.reward.coins > 0);
});
test('PvP: hai board ghép cặp và đấu, một thắng một thua', async () => {
  const [a, b] = await Promise.all([fakeBoard(url(), 'pvp', 'pa-1', 30, 5), fakeBoard(url(), 'pvp', 'pb-2', 30, 14)]);
  assert.ok(a.end && b.end, 'cả hai phải kết thúc');
  assert.notStrictEqual(a.end.reward.won, b.end.reward.won);
});
test('sai data_hash bị từ chối ghép trận', async () => {
  const r = await fakeBoard(url(), 'training', 'bad-hash', 12, 1, { hash: 'deadbeef' });
  assert.strictEqual(r.error.code, 'data_mismatch');
});
test('viewer nhận lobby + sự kiện trận demo', async () => {
  const ws = new WebSocket(url()); const got = new Set();
  await new Promise((res, rej) => {
    ws.on('open', () => ws.send(JSON.stringify({ v: 1, t: 'hello', role: 'viewer' })));
    ws.on('message', d => { const m = JSON.parse(d); got.add(m.t); if (m.t === 'lobby' && got.size === 2) ws.send(JSON.stringify({ v: 1, t: 'demo', lvl: 25 })); if (m.t === 'battle_end') res(); });
    setTimeout(() => rej(new Error('timeout')), 40000);
  });
  ws.close(); assert.ok(['welcome', 'lobby', 'battle_start', 'turn_result', 'battle_end'].every(t => got.has(t)), [...got].join());
});
test('thú gian lận (tp quá cao) bị server chặn', async () => {
  const ws = new WebSocket(url());
  const err = await new Promise((res) => {
    ws.on('open', () => ws.send(JSON.stringify({ v: 1, t: 'hello', role: 'board', device_id: 'cheat-1', data_hash: require('../lib/data').hash,
      pet: { name: 'X', species: 3, lvl: 60, iv: [15,15,15,15,15,15], tp: [100,100,100,100,100,100], nature: 0, bond: 0, skills: [{ id: 1, m: 3 }] } })));
    ws.on('message', d => { const m = JSON.parse(d); if (m.t === 'error') res(m); });
  });
  ws.close(); assert.strictEqual(err.code, 'bad_pet');
});

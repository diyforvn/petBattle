'use strict';
// Giả lập board ESP32 để test tích hợp không cần phần cứng.
// Dùng: node tools/fake_board.js ws://localhost:8080/ws [pvp|training] [device_id] [lvl] [species]
const WebSocket = require('../server/node_modules/ws');
const D = require('../server/lib/data');
const { defaultSkills } = require('../server/lib/pet');
function fakeBoard(url, mode, id, lvl, species, opts = {}) {
  return new Promise((resolve, reject) => {
    const sp = D.speciesById.get(species);
    const pet = { name: sp.name, species, lvl, iv: [10, 11, 12, 13, 9, 8], tp: [20, 20, 20, 20, 20, 20], nature: 1, bond: 90, skills: defaultSkills(species, lvl, 1) };
    const ws = new WebSocket(url);
    const seen = [];
    ws.on('open', () => ws.send(JSON.stringify({ v: 1, t: 'hello', role: 'board', device_id: id, fw: 'fake', data_hash: opts.hash || D.hash, pet })));
    ws.on('message', (d) => {
      const m = JSON.parse(d); seen.push(m.t);
      if (m.t === 'welcome') ws.send(JSON.stringify({ v: 1, t: 'queue', mode, allow_bot: true }));
      else if (m.t === 'turn_request') ws.send(JSON.stringify({ v: 1, t: 'action', battle: m.battle, slot: m.pp.findIndex(p => p > 0) }));
      else if (m.t === 'battle_end') { ws.close(); resolve({ id, end: m, seen }); }
      else if (m.t === 'error') { ws.close(); resolve({ id, error: m, seen }); }
    });
    ws.on('error', reject);
    setTimeout(() => { ws.close(); reject(new Error('timeout ' + id)); }, 60000);
  });
}
module.exports = { fakeBoard };
if (require.main === module) {
  const [url = 'ws://localhost:8080/ws', mode = 'training', id = 'fake-' + process.pid, lvl = 20, sp = 1] = process.argv.slice(2);
  fakeBoard(url, mode, id, +lvl, +sp).then(r => console.log(JSON.stringify(r.end || r.error, null, 1)));
}

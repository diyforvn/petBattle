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
    let mySide = 0;
    ws.on('open', () => ws.send(JSON.stringify({ v: 1, t: 'hello', role: 'board', device_id: id, fw: 'fake', data_hash: opts.hash || D.hash, pet })));
    ws.on('message', (d) => {
      const m = JSON.parse(d); seen.push(m.t);
      if (m.t === 'welcome') ws.send(JSON.stringify({ v: 1, t: 'queue', mode, allow_bot: true }));
      else if (m.t === 'match_found') mySide = m.side || 0;
      else if (m.t === 'turn_request') {
        let slot = -2; // mặc định đánh thường tích Nộ (+30 SP)
        const mySp = Array.isArray(m.sp) ? m.sp[mySide] : 100;
        const canUse = m.pp.findIndex((p, idx) => {
          if (p <= 0) return false;
          const sid = pet.skills[idx] && pet.skills[idx].id;
          const sk = D.skillById.get(sid);
          const cost = (!sk || sk.cat === 'status' || sk.power <= 45) ? 25 : (sk.power <= 80 ? 45 : 70);
          return mySp >= cost;
        });
        if (canUse >= 0) slot = canUse;
        ws.send(JSON.stringify({ v: 1, t: 'action', battle: m.battle, slot }));
      }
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

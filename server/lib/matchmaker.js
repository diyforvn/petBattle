'use strict';
// Ghép cặp PvP theo level; sau bot_fallback_after_s thì cho đấu bot nếu board cho phép.
const D = require('./data');
const MM = D.B.matchmaking;

class Matchmaker {
  constructor(onPair, onBot) { this.q = []; this.onPair = onPair; this.onBot = onBot; }
  has(client) { return this.q.some(e => e.client === client); }
  add(client, pet, allowBot) { if (!this.has(client)) this.q.push({ client, pet, t: Date.now(), allowBot }); }
  remove(client) { this.q = this.q.filter(e => e.client !== client); }
  size() { return this.q.length; }
  tick(now = Date.now()) {
    const q = this.q;
    for (let i = 0; i < q.length; i++) {
      const a = q[i], wa = MM.level_window + (now - a.t > MM.widen_after_s * 1000 ? 20 : 0);
      for (let j = i + 1; j < q.length; j++) {
        const b = q[j], wb = MM.level_window + (now - b.t > MM.widen_after_s * 1000 ? 20 : 0);
        if (Math.abs(a.pet.lvl - b.pet.lvl) <= Math.max(wa, wb)) {
          this.q = q.filter(e => e !== a && e !== b);
          this.onPair(a, b);
          return this.tick(now);
        }
      }
    }
    for (const e of [...this.q]) {
      if (e.allowBot && now - e.t > MM.bot_fallback_after_s * 1000) { this.remove(e.client); this.onBot(e); }
    }
  }
}
module.exports = Matchmaker;

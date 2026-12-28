'use strict';
// Battle engine 1v1, xác định theo seed. Server là nguồn tính duy nhất; board chỉ hiển thị event.
const D = require('./data');
const rng = require('./rng');
const { calcStats } = require('./pet');
const B = D.B.battle;
const NEUTRAL = D.typeKey.indexOf('neutral');
const STRUGGLE = { tid: NEUTRAL, id: 0, key: 'struggle', name: 'Vùng Vẫy', type: 'neutral', cat: 'phys', power: 50, acc: 100, pp: 1, prio: 0, crit: 0,
  effects: [{ k: 'recoil', frac: 0.25 }] };
const BASIC_ATK = { tid: NEUTRAL, id: 0, key: 'basic_atk', name: 'Đánh Thường', type: 'neutral', cat: 'phys', power: 40, acc: 100, pp: 99, prio: 0, crit: 0,
  effects: [] };
function skillSpCost(sk) {
  if (!sk) return 25;
  if (sk.cat === 'status' || sk.power <= 45) return 25;
  if (sk.power <= 80) return 45;
  return 70;
}
function initSpForSpecies(speciesId) {
  const sp = D.speciesById.get(speciesId);
  if (!sp) return 30;
  if (sp.rarity === 'cuc_hiem') return 55;
  if (sp.rarity === 'hiem') return 40;
  return 30;
}

function stageMult(s) { return s >= 0 ? (2 + s) / 2 : 2 / (2 - s); }
function typeMult(atkType, defType) {
  if (atkType === NEUTRAL || defType === NEUTRAL) return 1;
  const c = D.chart[atkType][defType];          // chart lưu ngữ nghĩa 2 / 1 / 0.5; hệ số thật lấy từ balance
  return c > 1 ? B.type_super : c < 1 ? B.type_resist : 1;
}

function makeCombatant(pet, sideIdx) {
  const st = calcStats(pet);
  const sp = D.speciesById.get(pet.species);
  return {
    side: sideIdx, name: pet.name, species: pet.species, lvl: pet.lvl, type: sp.type, bond: pet.bond,
    max: st.hp, hp: st.hp, sp: initSpForSpecies(pet.species), maxSp: 100, st,
    stages: { atk: 0, def: 0, mag: 0, res: 0, spd: 0 },
    status: null, sleepLeft: 0,
    skills: pet.skills.map(s => { const k = D.skillById.get(s.id); return { ...k, tid: D.typeKey.indexOf(k.type), m: s.m, pp: k.pp }; }),
  };
}

class Battle {
  constructor(petA, petB, seed, opts = {}) {
    this.seed = seed >>> 0;
    this.rand = rng(this.seed);
    this.c = [makeCombatant(petA, 0), makeCombatant(petB, 1)];
    this.turn = 0;
    this.actions = [null, null];
    this.over = false;
    this.winner = -1;
    this.maxTurns = opts.maxTurns || B.max_turns;
    this.log = [];
  }

  info() { return this.c.map(c => ({ name: c.name, species: c.species, lvl: c.lvl, hp: c.hp, max: c.max, sp: c.sp, status: c.status })); }
  needsAction(side) { return !this.over && this.actions[side] === null; }
  ready() { return !this.over && this.actions[0] !== null && this.actions[1] !== null; }

  submit(side, slot) {
    const c = this.c[side];
    if (this.over || this.actions[side] !== null) return false;
    if (slot === -1 || slot === -2) { this.actions[side] = slot; return true; }          // -1 = vùng vẫy, -2 = đánh thường tích nộ
    if (!Number.isInteger(slot) || slot < 0 || slot >= c.skills.length) return false;
    if (c.skills[slot].pp <= 0) return false;
    if (c.sp < skillSpCost(c.skills[slot])) return false;
    this.actions[side] = slot;
    return true;
  }

  // AI chọn skill: dùng cho bot và khi người chơi AFK. Hàm thuần theo trạng thái (không dùng rand chung).
  autoPick(side) {
    const me = this.c[side], foe = this.c[1 - side];
    const r = rng(this.seed ^ (this.turn * 2654435761) ^ (side + 1));
    let best = -2, bestScore = 18 + (me.sp < 45 ? 16 : 0);
    me.skills.forEach((s, i) => {
      if (s.pp <= 0 || me.sp < skillSpCost(s)) return;
      let score = 0;
      if (s.cat === 'status') {
        const heal = s.effects.find(e => e.k === 'heal');
        const stg = s.effects.filter(e => e.k === 'stat' && e.target === 'self');
        if (heal && me.hp < me.max * 0.4) score = 60;
        else if (stg.length && this.turn <= 2) score = 22;
        else if (s.effects.some(e => e.k === 'status') && !foe.status) score = 25;
        else if (s.effects.some(e => e.k === 'stat' && e.target === 'foe') && this.turn <= 1) score = 14;
        else score = 1;
      } else {
        const sa = s.cat === 'phys' ? me.st.atk : me.st.mag, sd = s.cat === 'phys' ? foe.st.def : foe.st.res;
        const hits = s.effects.find(e => e.k === 'multi');
        const pow = s.power * (hits ? (hits.min + hits.max) / 2 : 1);
        score = pow * (sa / sd) * typeMult(s.tid, foe.type) * (s.tid === me.type && s.tid !== NEUTRAL ? B.stab : 1) * (s.acc / 100) * (1 + 0.08 * s.m);
        const dmgFrac = score / foe.hp;                                  // xấp xỉ
        if (dmgFrac > 0.9) score *= 1.3;                                 // có thể kết liễu
      }
      score *= 0.9 + 0.2 * r();
      if (score > bestScore) { bestScore = score; best = i; }
    });
    return best;                                                         // -1 = vùng vẫy
  }

  effSpd(c) {
    let v = c.st.spd * stageMult(c.stages.spd);
    if (c.status === 'paralysis') v *= B.paralysis_spd_mult;
    return v;
  }

  // Giải quyết 1 lượt, trả về mảng event.
  resolveTurn() {
    if (!this.ready()) throw new Error('chưa đủ hành động');
    this.turn++;
    const ev = [{ e: 'turn', n: this.turn }];
    const moves = [0, 1].map(side => {
      const slot = this.actions[side];
      const sk = slot === -2 ? BASIC_ATK : slot === -1 ? STRUGGLE : this.c[side].skills[slot];
      return { side, slot, sk };
    });
    this.actions = [null, null];
    moves.sort((a, b) => (b.sk.prio - a.sk.prio) || (this.effSpd(this.c[b.side]) - this.effSpd(this.c[a.side])) ||
      (this.rand() < 0.5 ? -1 : 1));
    for (const m of moves) {
      if (this.over) break;
      const me = this.c[m.side];
      if (me.hp <= 0) continue;
      if (me.status === 'sleep') {
        if (me.sleepLeft > 0) { me.sleepLeft--; ev.push({ e: 'skip', side: m.side, why: 'sleep' }); continue; }
        me.status = null; ev.push({ e: 'wake', side: m.side });
      }
      if (me.status === 'paralysis' && this.rand() < B.paralysis_skip) { ev.push({ e: 'skip', side: m.side, why: 'paralysis' }); continue; }
      this.useSkill(m.side, m.sk, m.slot, ev);
      this.checkFaint(ev);
    }
    if (!this.over) {
      for (const side of [0, 1]) {                                       // sát thương theo thời gian
        const c = this.c[side];
        if (c.status === 'burn' && c.hp > 0) {
          const d = Math.max(1, Math.floor(c.max * B.burn_dot)); c.hp = Math.max(0, c.hp - d);
          ev.push({ e: 'dot', side, why: 'burn', amt: d, hp: c.hp });
        }
      }
      this.checkFaint(ev);
    }
    if (!this.over && this.turn >= this.maxTurns) {                      // hết lượt: ai còn nhiều % HP hơn thắng
      const f = this.c.map(c => c.hp / c.max);
      this.finish(f[0] === f[1] ? (this.rand() < 0.5 ? 0 : 1) : (f[0] > f[1] ? 0 : 1), ev, 'timeout');
    }
    this.log.push(...ev);
    return ev;
  }

  checkFaint(ev) {
    if (this.over) return;
    for (const side of [0, 1]) {
      if (this.c[side].hp <= 0) {
        ev.push({ e: 'faint', side });
        this.finish(1 - side, ev, 'ko');
        return;
      }
    }
  }
  finish(winner, ev, reason) {
    this.over = true; this.winner = winner;
    ev.push({ e: 'end', winner, turns: this.turn, reason });
  }

  gainSp(side, amt, ev) {
    const c = this.c[side];
    const nw = Math.max(0, Math.min(c.maxSp || 100, c.sp + amt));
    if (nw === c.sp) return;
    c.sp = nw;
    ev.push({ e: 'sp', side, sp: nw });
  }

  useSkill(side, sk, slot, ev) {
    const me = this.c[side], foe = this.c[1 - side];
    if (slot >= 0) {
      me.skills[slot].pp--;
      this.gainSp(side, -skillSpCost(sk), ev);
    }
    ev.push({ e: 'use', side, skill: sk.id, ...(slot === -2 ? { basic: true } : {}) });
    if (sk.acc < 100 && this.rand() * 100 >= sk.acc) { ev.push({ e: 'miss', side }); return; }

    let dealt = 0;
    if (sk.cat !== 'status') {
      const multi = sk.effects.find(e => e.k === 'multi');
      const hits = multi ? this.rand.int(multi.min, multi.max) : 1;
      for (let h = 0; h < hits && foe.hp > 0; h++) dealt += this.strike(side, sk, slot, ev);
    }
    if (slot === -2) { this.gainSp(side, 30, ev); return; }
    if (foe.hp <= 0 && sk.cat !== 'status') { this.applyDrainRecoil(me, side, sk, dealt, ev); return; }

    for (const f of sk.effects) {
      if (f.k === 'stat') {
        if (f.chance < 100 && this.rand() * 100 >= f.chance) continue;
        if (sk.cat !== 'status' && dealt === 0) continue;
        this.changeStage(f.target === 'self' ? side : 1 - side, f.stat, f.stages, ev);
      } else if (f.k === 'status') {
        if (sk.cat !== 'status' && dealt === 0) continue;
        if (f.chance < 100 && this.rand() * 100 >= f.chance) continue;
        if (foe.status) { if (sk.cat === 'status') ev.push({ e: 'nofx', side: 1 - side }); continue; }
        foe.status = f.status;
        if (f.status === 'sleep') foe.sleepLeft = this.rand.int(B.sleep_turns[0], B.sleep_turns[1]);
        ev.push({ e: 'status', side: 1 - side, status: f.status });
      } else if (f.k === 'heal') {
        const amt = Math.min(me.max - me.hp, Math.floor(me.max * f.frac));
        me.hp += amt; ev.push({ e: 'heal', side, amt, hp: me.hp });
      }
    }
    this.applyDrainRecoil(me, side, sk, dealt, ev);
  }

  applyDrainRecoil(me, side, sk, dealt, ev) {
    if (dealt <= 0) return;
    for (const f of sk.effects) {
      if (f.k === 'recoil') {
        const amt = Math.max(1, Math.floor(dealt * f.frac)); me.hp = Math.max(0, me.hp - amt);
        ev.push({ e: 'recoil', side, amt, hp: me.hp });
      } else if (f.k === 'drain') {
        const amt = Math.min(me.max - me.hp, Math.max(1, Math.floor(dealt * f.frac)));
        if (amt > 0) { me.hp += amt; ev.push({ e: 'heal', side, amt, hp: me.hp }); }
      }
    }
  }

  changeStage(side, stat, n, ev) {
    const c = this.c[side], max = B.stage_max;
    const now = Math.max(-max, Math.min(max, c.stages[stat] + n));
    if (now === c.stages[stat]) { ev.push({ e: 'nofx', side }); return; }
    c.stages[stat] = now; ev.push({ e: 'stat', side, stat, n, now });
  }

  strike(side, sk, slot, ev) {
    const me = this.c[side], foe = this.c[1 - side];
    const phys = sk.cat === 'phys';
    let A = (phys ? me.st.atk : me.st.mag) * stageMult(me.stages[phys ? 'atk' : 'mag']);
    const Df = (phys ? foe.st.def : foe.st.res) * stageMult(foe.stages[phys ? 'def' : 'res']);
    if (phys && me.status === 'burn') A *= B.burn_atk_mult;
    const mastery = 1 + D.B.training.mastery_power_bonus * (sk.m || 0);
    const power = sk.power * mastery;
    let d = Math.floor(Math.floor((Math.floor(2 * me.lvl / 5) + 2) * power * A / Math.max(1, Df)) / B.damage_divisor) + 2;
    const tm = typeMult(sk.tid, foe.type);
    const stab = sk.tid !== NEUTRAL && sk.tid === me.type ? B.stab : 1;
    const critP = B.crit_base + (sk.crit ? B.crit_boost : 0) + (me.bond / 255) * B.bond_crit_bonus;
    const crit = this.rand() < critP;
    d = Math.floor(d * stab * tm * (B.rand_range[0] + this.rand() * (B.rand_range[1] - B.rand_range[0])) * (crit ? B.crit_mult : 1));
    d = Math.max(tm === 0 ? 0 : 1, d);
    d = Math.min(d, foe.hp);
    foe.hp -= d;
    ev.push({ e: 'hit', side: 1 - side, dmg: d, hp: foe.hp, max: foe.max, eff: tm, crit });
    if (foe.hp > 0) this.gainSp(1 - side, 10, ev);
    return d;
  }
}

// Chạy trọn trận bằng AI cả hai bên (dùng cho demo, sim cân bằng, test).
function simulate(petA, petB, seed) {
  const b = new Battle(petA, petB, seed);
  while (!b.over) { b.submit(0, b.autoPick(0)); b.submit(1, b.autoPick(1)); b.resolveTurn(); }
  return b;
}

module.exports = { Battle, simulate, typeMult, STRUGGLE };

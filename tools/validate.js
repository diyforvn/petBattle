'use strict';
// Kiểm duyệt chéo giữa các đội: dữ liệu ⇄ schema ⇄ server ⇄ web ⇄ tài liệu giao thức ⇄ asset ⇄ firmware.
const fs = require('fs'), path = require('path');
const ROOT = path.join(__dirname, '..');
const rd = p => fs.readFileSync(path.join(ROOT, p), 'utf8');
const J = p => JSON.parse(rd(p));
let fail = 0, ok = 0;
const check = (team, name, cond, detail = '') => { if (cond) { ok++; } else { fail++; console.log(`❌ [${team}] ${name}${detail ? ' — ' + detail : ''}`); } };

const types = J('data/types.json'), skills = J('data/skills.json').skills, spec = J('data/species.json'), items = J('data/items.json').items;
const bal = J('data/balance.json'), schema = J('schema/pet.schema.json');
const sp = spec.species;

// --- Đội A (thiết kế) ---
check('A', 'id loài liên tục 1..N', sp.every((s, i) => s.id === i + 1));
check('A', 'id skill liên tục', skills.every((s, i) => s.id === i + 1));
const lineCount = new Set(sp.map(s => s.line)).size;
check('A', 'dòng thú & số loài hợp lệ (30 dòng, 84 loài)', sp.length >= 18 && lineCount >= 6 && sp.every(s => s.stage >= 1 && s.stage <= bal.stage_levels.length));
const lineType = {}; types.types.forEach(t => lineType[t.key] = t.id);
const maxStage = bal.stage_levels.length;
for (const s of sp) {
  check('A', `${s.name}: type trong phạm vi`, s.type >= 0 && s.type < 6);
  if (s.stage < maxStage) {
    const n = sp.find(x => x.id === s.evolves_to);
    check('A', `${s.name}: tiến hóa hợp lệ`, n && n.line === s.line && n.stage === s.stage + 1 && s.evolve_lvl === spec.stage_levels[s.stage]);
  } else {
    check('A', `${s.name}: dạng cuối không tiến hóa`, s.evolves_to === 0);
  }
}
const ALLOWED_EFF = new Set(['stat', 'status', 'heal', 'recoil', 'drain', 'multi']), STATS = new Set(['atk', 'def', 'mag', 'res', 'spd']);
const typeKeys = new Set(types.types.map(t => t.key));
for (const k of skills) {
  check('A', `skill ${k.key}: hệ hợp lệ`, typeKeys.has(k.type));
  check('A', `skill ${k.key}: cat hợp lệ`, ['phys', 'magic', 'status'].includes(k.cat));
  check('A', `skill ${k.key}: status ⇔ power 0`, (k.cat === 'status') === (k.power === 0));
  for (const e of k.effects) {
    check('A', `skill ${k.key}: effect ${e.k}`, ALLOWED_EFF.has(e.k));
    if (e.k === 'stat') check('A', `skill ${k.key}: stat hợp lệ`, STATS.has(e.stat) && ['self', 'foe'].includes(e.target) && e.stages !== 0);
    if (e.k === 'status') check('A', `skill ${k.key}: trạng thái hợp lệ`, ['burn', 'paralysis', 'sleep'].includes(e.status));
  }
}
const byId = new Map(skills.map(s => [s.id, s]));
for (const [line, v] of Object.entries(spec.lines)) {
  const ls = v.learnset;
  check('A', `${line}: learnset tăng dần theo level`, ls.every((x, i) => i === 0 || x[0] >= ls[i - 1][0]));
  check('A', `${line}: skill tồn tại`, ls.every(([, id]) => byId.has(id)));
  const own = ls.map(([, id]) => byId.get(id)).filter(s => s.type !== 'neutral');
  check('A', `${line}: có skill hệ riêng hợp lệ`, own.length >= 3 && own.every(s => typeKeys.has(s.type)));
  check('A', `${line}: có skill đặc trưng Lv${spec.stage_levels[2]}`, ls.some(([lv]) => lv === spec.stage_levels[2]));
  check('A', `${line}: ≥1 skill tấn công ở Lv1`, ls.some(([lv, id]) => lv === 1 && byId.get(id).cat !== 'status'));
}
check('A', 'balance.stage_levels = species.stage_levels', JSON.stringify(bal.stage_levels) === JSON.stringify(spec.stage_levels));
check('A', 'items: stat vitamin hợp lệ', items.filter(i => i.kind === 'vitamin').every(i => spec.stats.includes(i.stat)));
check('A', 'natures: up/down hợp lệ', bal.natures.every(n => (n.up === null && n.down === null) || (spec.stats.includes(n.up) && spec.stats.includes(n.down))));

// --- Đội 0 (hợp đồng: schema ⇄ dữ liệu) ---
const BP = schema.$defs.BattlePet.properties;
check('0', 'schema: species max = số loài', BP.species.maximum === sp.length);
check('0', 'schema: lvl max = level_cap', BP.lvl.maximum === bal.level_cap);
check('0', 'schema: nature max = số nature-1', BP.nature.maximum === bal.natures.length - 1);
check('0', 'schema: bond max = bond_max', BP.bond.maximum === bal.care.bond_max);
check('0', 'schema: egg_type max = 5 (6 hệ)', schema.$defs.PetSave.properties.egg_type.maximum === 5);
check('0', 'schema: thứ tự stat6 khớp species.stats', schema.$defs.stat6.description.includes(spec.stats.join(', ')));
check('0', 'schema: need max = needs.max', schema.$defs.need.maximum === bal.needs.max);
check('0', 'sleep schedule hợp lệ', bal.sleep.night_start_hour > bal.sleep.night_end_hour && bal.sleep.nap_start_hour < bal.sleep.nap_end_hour);

// --- Đội D/E (server ⇄ giao thức ⇄ web) ---
const proto = rd('docs/protocol.md'), srv = rd('server/index.js'), eng = rd('server/lib/battle.js'), web = rd('web/index.html');
const inDoc = k => proto.includes('`' + k + '`') || proto.includes('`' + k + '\\') || new RegExp('`' + k + '[`:\\\\ ,]').test(proto);
const srvIn = [...srv.matchAll(/case '(\w+)':/g)].map(m => m[1]);
const srvOut = [...srv.matchAll(/t: '(\w+)'/g)].map(m => m[1]);
for (const t of new Set([...srvIn, ...srvOut])) check('D↔0', `message "${t}" có trong protocol.md`, inDoc(t));
const errs = [...srv.matchAll(/code: '(\w+)'/g)].map(m => m[1]);
for (const c of new Set(errs)) check('D↔0', `mã lỗi "${c}" có trong protocol.md`, proto.includes('`' + c + '`'));
const evs = [...eng.matchAll(/[{,]\s*e: '(\w+)'/g)].map(m => m[1]);
for (const e of new Set(evs)) { check('D↔0', `event "${e}" có trong protocol.md`, inDoc(e)); check('E↔D', `web xử lý event "${e}"`, web.includes(`case '${e}'`)); }
for (const t of new Set(srvOut.filter(t => ['welcome', 'lobby', 'battle_start', 'turn_result', 'battle_end', 'error'].includes(t)))) check('E↔D', `web xử lý message "${t}"`, web.includes(`'${t}'`));
check('E↔D', 'web gửi đúng các lệnh viewer', ['demo', 'pair', 'train', 'hello'].every(t => web.includes(`t: '${t}'`) && srvIn.includes(t)));

// --- Đội F/G (asset ⇄ dữ liệu) ---
const atlas = fs.existsSync(path.join(ROOT, 'web/assets/atlas.json')) ? J('web/assets/atlas.json') : null;
check('F↔A', 'có atlas.json', !!atlas);
if (atlas) {
  check('F↔A', 'atlas có hàng cho mọi species id', sp.every(s => atlas.rows[String(s.id)] !== undefined));
  check('F↔A', 'atlas có trứng cho 6 hệ', [0, 1, 2, 3, 4, 5].every(i => atlas.eggs[String(i)] !== undefined));
  for (const s of sp) for (const p of atlas.poses) check('F↔A', `sprite ${s.art}_${p}`, fs.existsSync(path.join(ROOT, `art/out/sprites/${s.art}_${p}.png`)));
  for (const need of ['idle0', 'idle1', 'attack', 'hurt', 'sleep', 'win', 'happy', 'sad', 'eat', 'blink']) check('F↔E', `pose "${need}"`, atlas.poses.includes(need));
}
for (const f of ['dawn', 'day', 'dusk', 'evening', 'night', 'arena']) check('F↔C', `nền ${f}.png`, fs.existsSync(path.join(ROOT, `web/assets/${f}.png`)));

// --- Đội B/C (firmware ⇄ dữ liệu) ---
const genPath = fs.existsSync(path.join(ROOT, 'components/pet_core/include/game_data_gen.h'))
  ? 'components/pet_core/include/game_data_gen.h'
  : 'firmware/components/pet_core/include/game_data_gen.h';
if (fs.existsSync(path.join(ROOT, genPath))) {
  const gen = rd(genPath);
  const D = require('../server/lib/data');
  check('B↔D', 'hash dữ liệu trong firmware = hash server', gen.includes(`"${D.hash}"`), 'chạy lại: node tools/gen_headers.js');
  check('B↔A', 'số loài/skill trong header khớp', gen.includes(`kSpeciesCount = ${sp.length}`) && gen.includes(`kSkillCount = ${skills.length}`));
  check('B↔A', 'số dòng thú trong header khớp', gen.includes(`kLineCount = ${lineCount}`));
}
console.log(`\nKiểm duyệt chéo: ${ok} đạt, ${fail} lỗi`);
process.exit(fail ? 1 : 0);

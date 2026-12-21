'use strict';
// Nạp dữ liệu game từ /data (nguồn sự thật duy nhất). Tạo chỉ mục tra cứu.
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const DIR = process.env.LT_DATA || path.join(__dirname, '..', '..', 'data');
const FILES = ['types', 'skills', 'species', 'items', 'balance'];

function load() {
  const raw = {}, h = crypto.createHash('sha1');
  for (const f of FILES) {
    const txt = fs.readFileSync(path.join(DIR, f + '.json'), 'utf8');
    raw[f] = JSON.parse(txt);
    h.update(JSON.stringify(raw[f]));          // hash theo nội dung đã parse => bất biến với khoảng trắng
  }
  const D = {
    types: raw.types.types, chart: raw.types.chart,
    skills: raw.skills.skills, species: raw.species.species,
    lines: raw.species.lines, stats: raw.species.stats,
    items: raw.items.items, B: raw.balance,
    hash: h.digest('hex').slice(0, 8), raw,
  };
  D.skillById = new Map(D.skills.map(s => [s.id, s]));
  D.speciesById = new Map(D.species.map(s => [s.id, s]));
  D.itemByKey = new Map(D.items.map(s => [s.key, s]));
  D.typeKey = D.types.map(t => t.key);
  return D;
}
module.exports = load();
module.exports.reload = load;

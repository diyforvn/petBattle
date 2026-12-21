'use strict';
// Lưu bảng xếp hạng đơn giản vào file JSON (đủ cho LAN nội bộ).
const fs = require('fs'), path = require('path');
const FILE = process.env.LT_STATE || path.join(__dirname, '..', 'state', 'leaderboard.json');
let db = {};
try { db = JSON.parse(fs.readFileSync(FILE, 'utf8')); } catch (_) { db = {}; }
let dirty = false;
function save() { if (!dirty) return; dirty = false; try { fs.mkdirSync(path.dirname(FILE), { recursive: true }); fs.writeFileSync(FILE, JSON.stringify(db)); } catch (e) { console.error('store:', e.message); } }
setInterval(save, 5000).unref();
module.exports = {
  get(id) { return db[id] || (db[id] = { name: id, elo: 1000, w: 0, l: 0 }); },
  touch() { dirty = true; },
  top(n = 10) { return Object.entries(db).map(([id, v]) => ({ id, ...v })).sort((a, b) => b.elo - a.elo).slice(0, n); },
  flush: save,
};

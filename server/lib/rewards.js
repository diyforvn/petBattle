'use strict';
const D = require('./data');
const { sessionXp } = require('./pet');
const R = D.B.rewards, X = D.B.xp;

// Phần thưởng do server tính; board áp dụng nhưng chỉ khi trong biên hợp lệ.
function calc(myLvl, oppLvl, won, isBot) {
  const diff = Math.max(X.level_diff_clamp[0], Math.min(X.level_diff_clamp[1], (oppLvl + 5) / (myLvl + 5)));
  let xp = sessionXp(myLvl) * (won ? X.battle_win_ratio : X.battle_lose_ratio) * diff * (isBot ? X.bot_ratio : 1);
  let coins = isBot ? (won ? R.bot_win_coins_base + R.bot_win_coins_per_opp_lvl * oppLvl : R.bot_lose_coins)
                    : (won ? R.pvp_win_coins_base + R.pvp_win_coins_per_opp_lvl * oppLvl : R.pvp_lose_coins);
  return { xp: Math.floor(xp), coins };
}
function elo(ra, rb, aWon, k = 24) {
  const ea = 1 / (1 + Math.pow(10, (rb - ra) / 400));
  return [Math.round(ra + k * ((aWon ? 1 : 0) - ea)), Math.round(rb + k * ((aWon ? 0 : 1) - (1 - ea)))];
}
module.exports = { calc, elo };

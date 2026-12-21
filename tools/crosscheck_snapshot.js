'use strict';
// B↔D: snapshot JSON do firmware C++ sinh ra phải qua validatePet của server, và chỉ số tính ở 2 bên phải khớp.
const { execSync } = require('child_process'), path = require('path');
const P = require('../server/lib/pet');
const dir = path.join(__dirname, '..', 'firmware', 'components', 'pet_core');
execSync(`g++ -std=c++17 -I${dir}/include ${dir}/test/dump_pets.cc ${dir}/pet_core.cc -o /tmp/dump_pets -lm`, { stdio: 'inherit' });
const lines = execSync('/tmp/dump_pets').toString().trim().split('\n');
let bad = 0;
for (const ln of lines) {
  const [js, st] = ln.split('|'); const pet = JSON.parse(js), want = st.split(' ').map(Number);
  const errs = P.validatePet(pet); const got = Object.values(P.calcStats(pet));
  if (errs.length || got.join() !== want.join()) { bad++; console.log('❌', js, errs, 'JS', got.join(), 'C++', want.join()); }
}
console.log(`Snapshot C++ → server: ${lines.length - bad}/${lines.length} hợp lệ, chỉ số khớp`);
process.exit(bad ? 1 : 0);

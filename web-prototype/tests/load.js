// 讓 Node 載入瀏覽器用的 classic script（共用同一個全域範圍）
const fs = require('fs'), vm = require('vm'), path = require('path');
module.exports = function (files, extra = {}) {
  const ctx = vm.createContext(Object.assign({ console, performance, Math, setTimeout, clearTimeout, navigator: { hardwareConcurrency: 4 } }, extra));
  for (const f of files) vm.runInContext(fs.readFileSync(path.join(__dirname, '..', f), 'utf8'), ctx, { filename: f });
  return ctx;
};

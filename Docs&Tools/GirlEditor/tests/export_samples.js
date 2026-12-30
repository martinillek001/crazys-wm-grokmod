// node "Docs&Tools/GirlEditor/tests/export_samples.js" folder [girls] [types]
// Writes generated girls, and what the editor says they are like in the game, for src/game/GirlEditorTests.cpp.
const fs = require('fs'), path = require('path');
const {GE} = require('./load.js');
const G = GE.G, [folder, girls = 12, types = 4] = process.argv.slice(2);
const expected = [];
for (const [kind, count, file] of [['unique', +girls, 'generated.girlsx'], ['random', +types, 'generated.rgirlsx']]) {
    let parts = GE.emptyFile(kind, 0);
    const names = [];
    for (let i = 0; names.length < count; ++i) {
        // the steps have no common divisor with the lists, so every combination comes up in the end
        const p = Object.assign(G.defaults(), {kind, count: 1, seed: 'sample' + i, focus: G.FOCUS[i % G.FOCUS.length].id, power: G.POWER[i % 3].id, origin: G.ORIGIN[i * 5 % G.ORIGIN.length].id,
            status: GE.STATUS[i % 5].id, place: ['', 'Arena', 'Catacomb', 'YourDaughter'][i % 4]});
        const src = G.write(p, G.generate(p, names)[0]), v = GE.view(src, kind, 0);
        names.push(v.name);
        parts = GE.insertGirl(parts, {id: GE.newId(), src});
        if (kind === 'unique') for (const n of Object.keys(v.result)) expected.push([v.name, n, v.result[n]].join('|'));
    }
    fs.writeFileSync(path.join(folder, file), GE.fileText(parts));
}
fs.writeFileSync(path.join(folder, 'generated.expected.txt'), expected.join('\n') + '\n');

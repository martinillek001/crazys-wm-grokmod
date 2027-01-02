// node "Docs&Tools/GirlEditor/tests/test_core.js"
// Reading and writing of all girl files of the game, the checks and the generator.
const fs = require('fs'), path = require('path'), assert = require('assert');
const {GE, root} = require('./load.js');
const G = GE.G, D = GE.D;
let count = 0;
const test = (name, f) => { f(); ++count; console.log('ok   ' + name); };
const errors = (src, kind, version = 0) => GE.check(src, kind, version).filter(i => i.level === 'error');
const walk = dir => fs.readdirSync(dir, {withFileTypes: true}).flatMap(e => e.isDirectory() ? walk(path.join(dir, e.name)) : [path.join(dir, e.name)]);
const kindOf = f => /\.rgirlsx$/.test(f) ? 'random' : 'unique';
const files = [...walk(path.join(root, 'Resources/Characters')), ...walk(path.join(root, 'src/game/test_data/girls'))].filter(f => /\.r?girlsx$/.test(f));
const read = f => { const bytes = new Uint8Array(fs.readFileSync(f)), d = GE.decode(bytes); return Object.assign({bytes, encoding: d.encoding}, GE.parseFile(d.text, kindOf(f))); };

test('all ' + files.length + ' girl files of the repository come out byte for byte', () => {
    assert(files.length > 26);
    let girls = 0;
    for (const f of files) {
        const p = read(f);
        girls += GE.girlsOf(p.parts).length;
        assert(GE.sameBytes(p.bytes, GE.encode(GE.fileText(p.parts), p.encoding)), f);
    }
    assert(girls > 100);
});
test('a change of one girl leaves every other letter alone, and undoing it by hand gives the same file', () => {
    for (const f of files) {
        const p = read(f), all = GE.girlsOf(p.parts), text = GE.fileText(p.parts);
        all.forEach(g => {
            const name = GE.view(g.src, p.kind, p.version).name;
            const changed = GE.setAttr(GE.setAttr(g.src, 'Name', name + ' & "Co" <x>'), 'New', 'a\nb');
            assert.strictEqual(GE.attr(changed, 'Name'), name + ' & "Co" <x>');
            assert.strictEqual(GE.attr(changed, 'New'), 'a\nb');
            assert.strictEqual(GE.setAttr(GE.setAttr(changed, 'New', null), 'Name', name).replace(/&apos;/g, "'"), g.src.replace(/&apos;/g, "'"));
            const more = GE.addChild(g.src, 'Trait', {Name: 'Cute', Percent: 5}), v = GE.view(more, p.kind, p.version);
            const added = v.traits.filter(t => t.name === 'Cute').pop();
            assert.strictEqual(GE.view(GE.removeChild(more, added.index), p.kind, p.version).traits.length, v.traits.length - 1);
            const whole = GE.fileText(p.parts.map(x => x.id === g.id ? {id: g.id, src: changed} : x));
            const at = text.indexOf(g.src);
            assert(whole.startsWith(text.slice(0, at)) && whole.endsWith(text.slice(at + g.src.length)));
        });
        if (all.length) {
            const removed = GE.removeGirl(p.parts, all[0].id);
            assert.strictEqual(GE.girlsOf(GE.parseFile(GE.fileText(removed), p.kind).parts).length, all.length - 1);
            const more = GE.insertGirl(p.parts, {id: GE.newId(), src: p.kind === 'unique' ? GE.newUnique('New Girl') : GE.newRandom('New Type')});
            const again = GE.parseFile(GE.fileText(more), p.kind);
            assert.strictEqual(GE.girlsOf(again.parts).length, all.length + 1);
            if (text.includes('\r\n')) assert(!/[^\r]\n/.test(GE.fileText(more)), 'line ends of ' + f);
        }
    }
});
test('odd files: no girls, bytes that are not UTF-8, comments, single quotes, errors', () => {
    const empty = GE.parseFile('<Girls/>', 'unique');
    assert.strictEqual(GE.girlsOf(GE.parseFile(GE.fileText(GE.insertGirl(empty.parts, {id: 1, src: GE.newUnique('A B')})), 'unique').parts).length, 1);
    const latin = Uint8Array.from(Buffer.from('<Girls><Girl Name="Zo\xeb" Health="100"/></Girls>', 'latin1')), d = GE.decode(latin);
    assert.strictEqual(d.encoding, 'bytes');
    assert(GE.sameBytes(GE.encode(d.text, d.encoding), latin));
    assert(Buffer.from(GE.encode('é"Ž', 'bytes')).toString('latin1').endsWith('"&#381;'));
    const odd = "<?xml version='1.0'?><!-- <Girl> --><Girls><!-- a --><Girl Name='It&apos;s' Desc='x > y'><Foo a='1'>text<!-- b --></Foo></Girl></Girls>";
    const g = GE.girlsOf(GE.parseFile(odd, 'unique').parts)[0];
    assert.strictEqual(GE.view(g.src, 'unique', 0).name, "It's");
    assert(GE.setAttr(g.src, 'Age', 20).includes("<Foo a='1'>text<!-- b --></Foo>"));
    assert.strictEqual(GE.attr(GE.setAttr(g.src, 'Desc', "it's"), 'Desc'), "it's");
    for (const bad of ['<Girls><Girl></Girls>', '<Girls><Girl A="1" A="2"/></Girls>', '<Girls', '', '<Girls><Girl Name=x/></Girls>']) assert.throws(() => GE.parseFile(bad, 'unique'));
    assert.throws(() => GE.parseFile('<Girls Version="2"/>', 'random'));
    assert.throws(() => GE.decode(Uint8Array.from([0xFF, 0xFE, 60, 0])));
});
test('the files of the game have no errors', () => {
    for (const f of files.filter(x => x.includes('Characters'))) { const p = read(f); for (const g of GE.girlsOf(p.parts)) assert.deepStrictEqual(errors(g.src, p.kind, p.version).map(i => i.text), [], f); }
});
test('new girls of both kinds are complete and without a finding', () => {
    assert.deepStrictEqual(GE.check(GE.newUnique('Anna Black'), 'unique', 0), []);
    assert.deepStrictEqual(GE.check(GE.newRandom('Some Type'), 'random', 0), []);
    assert.deepStrictEqual(GE.check(GE.toVersion1(GE.newRandom('Some Type')), 'random', 1), []);
});
test('what would break a girl is an error, and its repair repairs it', () => {
    const u = GE.newUnique('Anna Black'), r = GE.newRandom('Some Type');
    const cases = [[GE.setAttr(u, 'Age', 17), 'unique'], [GE.setAttr(u, 'Health', null), 'unique'], [GE.setAttr(u, 'Health', 0), 'unique'], [GE.setAttr(GE.setAttr(u, 'Status', 'Arena'), 'Slave', 'Yes'), 'unique'],
        [GE.addChild(u, 'Trait', {Name: 'Lolita'}), 'unique'], [GE.addChild(u, 'Trait', {}), 'unique'], [GE.setRange(r, 0, 'Age', [16, 20]), 'random'], [GE.setRange(r, 0, 'Age', [18, 0]), 'random'],
        [GE.setRange(r, 0, 'Beauty', [60, 40]), 'random'], [GE.setRange(r, 0, 'Gold', [60, 40]), 'random'], [GE.addChild(r, 'Trait', {Name: 'lolita', Percent: 5}), 'random']];
    for (const [src, kind] of cases) {
        const list = errors(src, kind);
        assert.strictEqual(list.length, 1, src);
        assert.deepStrictEqual(errors(list[0].fix.apply(src), kind), []);
    }
    for (const name of ['', 'a/b', 'CON', 'x.', ' x', 'a?']) assert.strictEqual(errors(GE.setAttr(u, 'Name', name), 'unique').length, 1, name);
});
test('an age above 30 is a warning, and one click lowers the upper end only', () => {
    const u = GE.newUnique('Anna Black'), r = GE.newRandom('Some Type'), fixed = (src, kind, version) => {
        const list = GE.check(src, kind, version);
        assert.deepStrictEqual(list.map(i => [i.level, i.field]), [['warn', 'Age']], src);
        const out = list[0].fix.apply(src);
        assert.deepStrictEqual(GE.check(out, kind, version), []);
        return GE.view(out, kind, version);
    };
    assert.deepStrictEqual(GE.check(GE.setAttr(u, 'Age', 30), 'unique', 0), []);
    for (const age of [31, 100, 150]) assert.strictEqual(fixed(GE.setAttr(u, 'Age', age), 'unique', 0).values.Age, 30);
    assert.deepStrictEqual(GE.check(GE.setRange(r, 0, 'Age', [18, 30]), 'random', 0), []);
    assert.deepStrictEqual(fixed(GE.setRange(r, 0, 'Age', [22, 35]), 'random', 0).ranges.Age, [22, 30]);
    assert.deepStrictEqual(fixed(GE.setRange(r, 0, 'Age', [40, 130]), 'random', 0).ranges.Age, [30, 30]);
    assert.deepStrictEqual(fixed(GE.setRange(GE.toVersion1(r), 1, 'Age', [22, 35]), 'random', 1).ranges.Age, [22, 30]);
});
test('nobody is saved under 18', () => {
    assert.strictEqual(GE.attr(GE.adult(GE.setAttr(GE.newUnique('A B'), 'Age', 3), 'unique', 0), 'Age'), '18');
    assert.deepStrictEqual(GE.view(GE.adult(GE.setRange(GE.newRandom('A'), 0, 'Age', [12, 17]), 'random', 0), 'random', 0).ranges.Age, [18, 18]);
    assert.strictEqual(GE.lowest('Age'), 18);
});
test('of traits that exclude each other the earlier one counts, and the effects are added within the limits', () => {
    let u = GE.setAttr(GE.newUnique('A B'), 'Beauty', 90);
    for (const n of ['Tough', 'Fragile', 'Great Figure', 'fast orgasms', 'Dependant']) u = GE.addChild(u, 'Trait', {Name: n});
    const v = GE.view(u, 'unique', 0);
    assert.deepStrictEqual(v.active.map(t => t.name), ['Tough', 'Great Figure', 'Fast Orgasms', 'Dependent']);
    assert.strictEqual(v.blocked[0].by.name, 'Tough');
    assert.strictEqual(v.result.Beauty, 100);
    assert.strictEqual(GE.view(GE.setAttr(GE.addChild(u, 'Trait', {Name: 'Virgin'}), 'Virgin', 'No'), 'unique', 0).active.some(t => t.name === 'Virgin'), false);
});
test('a girl becomes a type and back', () => {
    for (const f of files.filter(x => x.includes('Arena Stars'))) for (const g of GE.girlsOf(read(f).parts)) {
        const type = GE.toRandom(g.src, 10, 70), v = GE.view(type, 'random', 0);
        assert.deepStrictEqual(errors(type, 'random'), []);
        assert(v.places.includes('Arena'));
        const back = GE.toUnique(type, 0, GE.rng('x' + v.name), new Set());
        assert.deepStrictEqual(errors(back, 'unique'), []);
        assert.strictEqual(GE.view(back, 'unique', 0).status, 'Arena');
        const one = GE.view(type, 'random', 0);
        for (const n of Object.keys(one.ranges)) { const x = GE.view(back, 'unique', 0).values[n]; assert(x >= one.ranges[n][0] && x <= one.ranges[n][1], n); }
    }
});
test('the folders of the girls come from config.xml', () => {
    const config = fs.readFileSync(path.join(root, 'config.xml'), 'utf8'), of = v => GE.characterFolders('<Config><Entry Key="folders.items" Value="x"/><Entry Key="folders.characters" Value="' + v + '"/></Config>');
    assert.deepStrictEqual(GE.characterFolders(config), ['./Resources/Characters']);
    assert.deepStrictEqual(of('D:\\Girls &amp; more;;.\\Mine;'), ['D:\\Girls & more', '.\\Mine']);
    for (const none of [of(''), GE.characterFolders('<Config/>'), GE.characterFolders('<Config><Entry')]) assert.deepStrictEqual(none, []);
    const go = (p, home) => { const x = GE.insideGame(p, home); return x && x.join('/'); };
    assert.strictEqual(go('./Resources/Characters'), 'Resources/Characters');
    assert.strictEqual(go('.\\Resources\\..\\Mine\\'), 'Mine');
    assert.strictEqual(go('.'), '');
    for (const p of ['../Girls', 'D:\\Girls', '/girls', '\\\\server\\girls']) assert.strictEqual(go(p), null, p);
    assert.strictEqual(go('c:\\games\\vc\\Mine', 'C:/Games/VC'), 'Mine');
    assert.strictEqual(go('..\\VC\\Mine', 'C:/Games/VC'), 'Mine');
    for (const p of ['C:\\Games\\VC2', 'C:\\Games', '..\\Girls', 'D:\\Games\\VC']) assert.strictEqual(go(p, 'C:/Games/VC'), null, p);
    assert.strictEqual(go('/home/a/vc/Mine', '/home/a/vc'), 'Mine');
    assert.strictEqual(go('/home/A/vc/Mine', '/home/a/vc'), null);
});
test('the name of a famous woman of the game is not free', () => {
    const wrong = (name, star) => GE.check(GE.newUnique(name), 'unique', 0, {star}).filter(x => x.text.includes('patří slavné')).length;
    assert.deepStrictEqual([wrong('Xena'), wrong('epona'), wrong('Xena', true), wrong('Xena Black')], [1, 1, 0, 0]);
});
test('triggers and weights', () => {
    let u = GE.setTrigger(GE.newUnique('A B'), -1, {Name: 'girl:meet:town', Script: 'MeetTownDefault.lua', Function: 'x'});
    u = GE.setTrigger(u, -1, {Name: 'e2', Script: 's.lua', Function: 'f'});
    u = GE.setTrigger(u, 0, {Function: 'y'});
    assert.deepStrictEqual(GE.view(u, 'unique', 0).triggers.map(t => t.fn), ['y', 'f']);
    assert.strictEqual(GE.view(GE.setTrigger(u, 0, null), 'unique', 0).triggers.length, 1);
    const r = GE.setWeight(GE.toVersion1(GE.newRandom('T')), 'Slave Market', 9), w = GE.view(r, 'random', 1).weights;
    assert.strictEqual(w['Slave Market'], 9);
    assert.strictEqual(w.Meeting, 1);
    assert.strictEqual(w.Arena, 0);
});
test('every name the generator uses exists', () => {
    const lists = [...G.FOCUS.flatMap(f => [...f.core, ...f.extra]), ...G.ORIGIN.flatMap(o => o.traits), ...G.NATURE, ...G.LOOKS, ...G.PAST, ...Object.keys(G.MIN_AGE), ...Object.keys(G.MAX_AGE),
        ...G.CONTRADICT.flat(2), ...G.GROWN_UP.flat(), ...Object.keys(G.TRAIT_TEXT), ...G.NEVER.filter(n => n !== 'Lolita')];
    for (const n of lists) assert(GE.trait(n) && GE.trait(n).name === n, n);
    for (const n of [...G.FOCUS.flatMap(f => [...f.core, ...f.extra]), ...G.NATURE, ...G.LOOKS, ...G.PAST]) assert(G.allowed(GE.trait(n)) && GE.trait(n).file !== 'Defects', n);
    for (const f of G.FOCUS) { for (const n of Object.keys(f.stats)) assert(D.isStat[n], n); for (const n of Object.keys(f.skills)) assert(D.skillNames.includes(n), n); }
});

// ------------------------------------------------------------------------------------------------- the generator
const made = {unique: [], random: []};
test('girls of every profession, power and origin keep the rules', () => {
    const existing = files.filter(f => f.includes('Characters')).flatMap(f => { const p = read(f); return GE.girlsOf(p.parts).map(g => GE.view(g.src, p.kind, p.version).name); });
    const taken = new Set(existing.map(n => n.toLowerCase())), descs = new Set();
    for (const kind of ['unique', 'random']) for (const focus of G.FOCUS) for (const power of G.POWER) for (const origin of [...G.ORIGIN, {id: 'random'}]) {
        const p = Object.assign(G.defaults(), {kind, focus: focus.id, power: power.id, origin: origin.id, count: kind === 'unique' ? 3 : 2, seed: focus.id + power.id + origin.id});
        const names = new Set();
        const batch = G.generate(p, taken);
        assert.strictEqual(new Set(batch.map(g => g.desc)).size, batch.length);
        for (const g of batch) {
            const src = G.write(p, g), v = GE.view(src, kind, 0), all = v.traits.map(t => GE.trait(t.name)), what = kind + ' ' + p.seed + '\n' + src;
            assert.deepStrictEqual(GE.check(src, kind, 0).filter(i => i.level !== 'info' && !(kind === 'random')), [], what);
            assert.deepStrictEqual(errors(src, kind), [], what);
            assert(!taken.has(g.name.toLowerCase()) && !names.has(g.name.toLowerCase()), what);
            names.add(g.name.toLowerCase());
            assert(all.every(t => t && G.allowed(t) && t.file !== 'Defects'), what);
            all.forEach((a, i) => all.slice(i + 1).forEach(b => { assert(!G.contradict(a.name, b.name), a.name + ' ' + b.name + ' ' + what); if (kind === 'unique') assert(!GE.conflict(a, b), what); }));
            const sentences = g.desc.split(/(?<=\.) /).length;
            assert(sentences >= 1 && sentences <= 3 && !/[{}]|undefined/.test(g.desc) && !/\b(girl|child|kid|teen|young)\b/i.test(g.desc), g.desc);
            if (kind === 'unique') {
                assert(all.length >= 4 && all.length <= 8, all.length + what);
                assert(v.values.Age >= 19 && v.values.Age <= 30);
                assert(v.values.Health === 100 && v.values.Happiness === 100 && ['Tiredness', 'Fame', 'Level', 'AskPrice', 'Experience', 'PCFear', 'PCLove'].every(n => v.values[n] === 0));
                const cap = G.SKILL_CAP[G.POWER.indexOf(power)];
                for (const n of D.skillNames) assert(v.result[n] <= cap, n + v.result[n] + what);
                assert(GE.fighting(v.result) < D.girls.weakestStar, what);
            } else {
                assert(all.length >= 10 && all.length <= 20, all.length + what);
                assert.deepStrictEqual(v.ranges.Age, [19, 30]);
            }
            made[kind].push({src, focus: focus.id, power: power.id});
        }
    }
    console.log('     ' + made.unique.length + ' unique girls, ' + made.random.length + ' types');
});
test('rolled types are rarely stronger than the weakest star, and stay within their ranges', () => {
    let strong = 0, all = 0;
    const rng = GE.rng('t');
    for (const m of made.random) { const v = GE.view(m.src, 'random', 0); for (let i = 0; i < 20; ++i) { const g = GE.roll(v, rng); ++all; if (GE.fighting(g.result) >= D.girls.weakestStar) ++strong; assert(g.values.Age >= 18); } }
    console.log('     ' + strong + ' of ' + all);
    assert(strong / all < 0.01);
});
test('the powers differ, and each profession is good at its own work', () => {
    for (const f of G.FOCUS) {
        const main = Object.keys(f.skills).filter(n => f.skills[n] === (Object.values(f.skills).includes(1) ? 1 : 2));
        const mean = power => { const l = made.unique.filter(m => m.focus === f.id && m.power === power).map(m => { const r = GE.view(m.src, 'unique', 0).result; return main.reduce((a, n) => a + r[n], 0) / main.length; }); return l.reduce((a, b) => a + b, 0) / l.length; };
        const m = G.POWER.map(p => mean(p.id));
        assert(m[0] + 8 < m[1] && m[1] + 5 < m[2], f.id + ' ' + m);
    }
});
test('a new girl may be generated in part only, and the rest is as in an empty one', () => {
    const all = ['stats', 'skills', 'traits', 'desc'];
    for (const kind of ['unique', 'random']) for (let seed = 0; seed < 40; ++seed) for (const only of [[], ...all.map(x => [x]), all]) {
        const p = Object.assign(G.defaults(), {kind, count: 1, seed: String(seed), focus: 'mage', origin: only.includes('traits') ? 'random' : 'human'});
        const src = G.partly(p, G.generate(p)[0], 'Anna Black', Object.fromEntries(all.map(x => [x, only.includes(x)])));
        const v = GE.view(src, kind, 0), blank = GE.view(kind === 'unique' ? GE.newUnique('Anna Black') : GE.newRandom('Anna Black'), kind, 0);
        const values = x => names => JSON.stringify(names.filter(n => n !== 'Age').map(n => kind === 'unique' ? x.values[n] : x.ranges[n]));
        const what = kind + seed + only;
        assert.strictEqual(v.name, 'Anna Black');
        assert.strictEqual(values(v)(D.statNames) === values(blank)(D.statNames), !only.includes('stats'), what);
        assert.strictEqual(values(v)(D.skillNames) === values(blank)(D.skillNames), !only.includes('skills'), what);
        assert.strictEqual(v.traits.length > 0, only.includes('traits'), what);
        assert.strictEqual(v.desc.length > 20, only.includes('desc'), what);
        assert((kind === 'unique' ? v.values.Age : v.ranges.Age[0]) >= 18, what);
        assert.deepStrictEqual(GE.check(src, kind, 0).filter(x => x.level === 'error'), [], what);
    }
});
test('what the game takes since it was repaired needs no repair here', () => {
    for (const name of ['Eva Janáčková', 'Анна']) for (const kind of ['unique', 'random'])
        assert.deepStrictEqual(GE.check(kind === 'unique' ? GE.newUnique(name) : GE.newRandom(name), kind, 0), [], name);
    // a type that does not say whether she is human is one
    const unsaid = GE.setAttr(GE.newRandom('A'), 'Human', null);
    assert.strictEqual(GE.view(unsaid, 'random', 0).human, true);
    assert.deepStrictEqual(GE.check(unsaid, 'random', 0).map(x => [x.level, x.field]), [['info', 'Human']]);
    assert.strictEqual(GE.view(GE.setAttr(unsaid, 'Human', 'No'), 'random', 0).human, false);
    // Dependant counts in both formats
    const type = GE.addChild(GE.newRandom('A'), 'Trait', {Name: 'Dependant', Percent: 100});
    for (const [src, version] of [[type, 0], [GE.addChild(GE.toVersion1(GE.newRandom('A')), 'Trait', {Name: 'Dependant', Percent: 100}), 1]])
        assert([1, 2, 3, 4, 5].some(seed => GE.roll(GE.view(src, 'random', version), GE.rng(String(seed)), false).traits.some(t => t.name === 'Dependent')), 'version ' + version);
    // an item that had several variants
    for (const item of ['Cold  Turkey ', 'Cold Turkey', 'Mistletoe.'])
        assert.deepStrictEqual(GE.check(GE.addChild(GE.newUnique('A'), 'Item', {Name: item}), 'unique', 0), [], item);
    assert.strictEqual(GE.check(GE.addChild(GE.newUnique('A'), 'Item', {Name: 'Cold Goose'}), 'unique', 0).length, 1);
    // a broken event costs only the event
    const event = GE.addChild(GE.toVersion1(GE.newRandom('A')), 'Trigger', {Name: 'girl:meet', Script: 'x.txt', Function: 'F'});
    assert.deepStrictEqual(GE.check(event, 'random', 1).map(x => x.level), ['warn']);
});
test('every language has every text, with the same gaps to fill', () => {
    const fs = require('fs'), path = require('path'), keys = new Set();
    for (const f of ['core', 'files', 'generator_data', 'generator', 'ui']) {
        const code = fs.readFileSync(path.join(__dirname, '../src', f + '.js'), 'utf8').replace(/^\s*\/\/.*$/gm, ''), text = x => Function('return ' + x)();
        for (const m of code.matchAll(/(?:GE\.t\(|GE\.key\(|\bcs: )('(?:[^'\\]|\\.)*')/g)) keys.add(text(m[1]).trim());
        for (const m of code.matchAll(/GE\.number\([^']*('[^']*'), ('[^']*'), ('[^']*')\)/g)) keys.add(m.slice(1).map(text).join('|'));
    }
    assert(keys.size > 400);
    const gaps = t => (t.match(/\{\d\}/g) || []).sort().join('');
    assert.deepStrictEqual(Object.keys(D.texts).sort(), GE.LANGUAGES.map(l => l[0]).sort());
    for (const [id] of GE.LANGUAGES) {
        const texts = D.texts[id];
        for (const part of ['stats', 'skills', 'files', 'spawn', 'traits']) assert.deepStrictEqual(Object.keys(D.texts.cs[part]).filter(k => !texts[part][k]), [], id + ' ' + part);
        assert.deepStrictEqual(D.traits.filter(t => !texts.traits[t.name]).map(t => t.name), [], id);
        if (id === 'cs') continue;
        assert.deepStrictEqual([...keys].filter(k => !texts.ui[k] || gaps(k) !== gaps(texts.ui[k])), [], id);
        assert.deepStrictEqual(Object.keys(texts.ui).filter(k => !keys.has(k)), [], id + ' has texts nobody uses');
    }
    try {
        const say = id => { GE.lang = id; return [GE.t('Věk {0} je nad {1}.', 35, 30), ...[1, 3, 5].map(n => GE.number(n, 'soubor', 'soubory', 'souborů')), GE.STATUS[1].label, GE.t(' a v dalších')]; };
        assert.deepStrictEqual(say('cs'), ['Věk 35 je nad 30.', '1 soubor', '3 soubory', '5 souborů', 'Aréna', ' a v dalších']);
        assert.deepStrictEqual(say('en'), ['Age 35 is above 30.', '1 file', '3 files', '5 files', 'Arena', ' and others']);
        assert.deepStrictEqual(say('ru').slice(1, 4), ['1 файл', '3 файла', '5 файлов']);
    } finally { GE.lang = 'cs'; }
});
test('the same seed gives the same girls, and locked parts stay', () => {
    const p = Object.assign(G.defaults(), {origin: 'random', count: 10, seed: 'same'});
    const a = G.generate(p), b = G.generate(p);
    assert.deepStrictEqual(a, b);
    assert.notDeepStrictEqual(a, G.generate(Object.assign({}, p, {seed: 'other'})));
    for (const part of G.PARTS) {
        a[3].locked = G.PARTS.map(x => x.id).filter(x => x !== part.id);
        const c = G.again(p, a, 3), key = part.id;
        for (const other of ['name', 'stats', 'skills', 'traits', 'desc'].filter(x => x !== key)) assert.deepStrictEqual(c[other], a[3][other], other);
        assert.notDeepStrictEqual(c[key], a[3][key], key);
    }
    a[3].locked = ['desc'];
    for (let i = 0; i < 30; ++i) { a[3] = G.again(p, a, 3); assert(a[3].uses.every(n => a[3].traits.some(t => t.name === n))); }
});
test('wishes are kept, impossible ones are refused', () => {
    const p = Object.assign(G.defaults(), {must: ['One Eye', 'Tough'], mustNot: ['Strong', 'Tall'], count: 50, focus: 'fighter', seed: 'w'});
    for (const g of G.generate(p)) { const n = g.traits.map(t => t.name); assert(n.includes('One Eye') && n.includes('Tough') && !n.includes('Strong') && !n.includes('Tall')); }
    const bad = c => assert(G.problem(Object.assign(G.defaults(), c)), JSON.stringify(c));
    bad({must: ['Tough', 'Fragile']}); bad({must: ['AIDS']}); bad({must: ['Your Daughter']}); bad({must: ['Elf']}); bad({ageMin: 17}); bad({ageMin: 30, ageMax: 20}); bad({count: 51}); bad({must: ['Short', 'Small Boobs']});
    bad({must: ['Tall'], mustNot: ['Tall']}); bad({origin: 'elf', mustNot: ['Elf']}); bad({must: ['Old']});
    for (const kind of ['unique', 'random']) for (const g of G.generate(Object.assign(G.defaults(), {kind, origin: 'random', must: ['Skeleton'], count: 9}))) assert(g.traits.some(t => t.name === 'Skeleton'));
    const old = Object.assign(G.defaults(), {ageMin: 60, ageMax: 100, origin: 'random', count: 50});
    for (const g of G.generate(old)) assert(g.stats.Age >= 60);
});
console.log(count + ' tests passed');

// node "Docs&Tools/PromptBuilder/tests/test_core.js"
// How prompts are put together, converted, checked, saved and imported.
const assert = require('assert'), fs = require('fs'), path = require('path');
const vm = require('vm'), C = require('../src/core.js');
const here = path.join(__dirname, '..'), data = path.join(here, '../../Resources/Data');
const page = fs.readFileSync(path.join(here, 'PromptBuilder.html'), 'utf8'), GROUPS = JSON.parse(/const GROUPS = (.*);\n/.exec(page)[1]);
const eq = assert.deepStrictEqual, test = (name, fn) => { fn(); console.log('ok   ' + name); };
const part = (kind, pos, more) => ({id: kind + pos, name: kind, kind, pos, neg: '', on: true, ...more});
const text = (what, target = 'comfy') => { const c = C.compose(what); return [C.write(c.pos, target), C.write(c.neg, target)]; };
const common = {start: 'best quality, solo', end: 'digital painting', neg: 'bad hands, text'};
const girl = {name: 'A', parts: [part('Vlasy', 'red hair'), part('Výchozí oblečení', 'steel armor', {neg: 'cloth'}), part('Spouštěcí slovo LoRA', 'vca'), part('Jiné', 'unused', {on: false})]};

test('the order, empty parts, commas and spaces', () => {
    eq(text({common, girl, variant: {name: 'v', pos: ' running ,, ,\n fast,', neg: 'car'}}), ['best quality, solo, vca, red hair, steel armor, running, fast, digital painting', 'bad hands, text, cloth, car']);
    eq(text({common: {}, girl: null, variant: {name: 'v', pos: '', neg: ''}}), ['', '']);
    eq(text({common, girl, variant: {pos: 'x'}, order: ['scene', 'end', 'start']})[0], 'x, digital painting, best quality, solo');
});
test('nothing but what is in the fields', () => {
    eq(text({common: {start: '', end: '', neg: ''}, girl: {name: 'A', parts: [part('Vlasy', 'red hair')]}, variant: {pos: 'reading', neg: ''}}), ['red hair, reading', '']);
});
test('own clothes and left out expressions', () => {
    eq(text({common, girl, variant: {pos: 'cooking, apron', outfit: true, omit: 'SOLO, text, hair'}}), ['best quality, vca, red hair, cooking, apron, digital painting', 'bad hands']);
});
test('repeated expressions: once, at the first place, the weight wins', () => {
    eq(text({common, girl, variant: {pos: 'Red Hair, (solo:1.3), Digital  painting'}})[0], 'best quality, (solo:1.3), vca, red hair, steel armor, running'.replace(', running', '') + ', Digital painting');
});
test('brackets keep an expression together', () => {
    eq(C.splitPrompt('(red hair, long hair:1.2), a (b, c), {x, y|z}, d'), ['(red hair, long hair:1.2)', 'a (b, c)', '{x, y|z}', 'd']);
    eq(C.splitPrompt('(open, one, two'), ['(open', 'one', 'two']);
});
test('weights for every program', () => {
    const cases = [
        ['(red hair:1.2)', '(red hair:1.2)', '(red hair)1.2', 'red hair'],
        ['(a, (b c:1.3):0.9)', '(a, (b c:1.3):0.9)', '(a, (b c)1.3)0.9', 'a, b c'],
        ['a (big:1.4) hat', 'a (big:1.4) hat', 'a (big)1.4 hat', 'a big hat'],
        ['((x))', '((x:1.1):1.1)', '((x)1.1)1.1', 'x'],
        ['ivy (soul calibur)', 'ivy \\(soul calibur\\)', 'ivy \\(soul calibur\\)', 'ivy (soul calibur)'],
        ['ivy \\(soul calibur\\)', 'ivy \\(soul calibur\\)', 'ivy \\(soul calibur\\)', 'ivy (soul calibur)'],
        ['(ivy \\(soul calibur\\):1.1)', '(ivy \\(soul calibur\\):1.1)', '(ivy \\(soul calibur\\))1.1', 'ivy (soul calibur)'],
        ['smile :)', 'smile :\\)', 'smile :\\)', 'smile :)'],
        ['{red|blue} hat', '{red|blue} hat', '{red|blue} hat', '{red|blue} hat']];
    for (const [from, colon, after, none] of cases) {
        for (const [target, want] of [['comfy', colon], ['easy', colon], ['invoke', after], ['easyold', after], ['plain', none]]) eq(C.convert(from, target), want, from + ' ' + target);
        eq(C.convert(C.convert(from, 'comfy'), 'comfy'), colon);
    }
});
test('the same in the positive and the negative', () => eq(C.compose({common: {neg: 'hat, (red shoes, gloves:1.2)'}, girl: null, variant: {pos: '(Hat:1.1), gloves, coat'}}).both, ['hat', 'gloves']));
test('everyone is an adult', () => {
    for (const bad of ['child', 'a cute Teen', 'young_girl', 'young girl', 'loli', '17 years old', 'sixteen-year-old', '(schoolgirl:1.2)', 'aged 15', 'age: 9', '16yo', 'kids', 'školačka', '15 let', 'high school student', 'under-age'.replace('-', '')]) assert(C.findYoung(bad), bad);
    for (const good of ['adult woman', '1girl', '25 years old', 'woman in her early 30s', '118 years old', 'youngest queen', 'childhood home'.replace('childhood', 'country'), 'canteen', 'kidney beans', 'adult students', 'thirty years old', '180 cm tall', 'eighteen years old', 'vintage 12 candles', 'fifteen candles', '']) eq(C.findYoung(good), '', good);
    const c = C.compose({common, girl: {name: 'A', parts: [part('Obličej', 'teen face')]}, variant: {pos: 'x', neg: 'child'}});
    eq(C.checkAdult(c.pos).map(y => [y.word, y.source.id]), [['teen', 'Obličejteen face']]);
    assert.strictEqual(C.checkAdult(C.compose({girl: null, variant: {pos: 'young, girl'}}).pos).length, 1);
    for (const g of GROUPS) for (const t of g.types) for (const v of t.variants) eq(C.findYoung(v.pos), '', t.id);
});
test('a result changed by hand becomes a variant', () => {
    const what = {common, girl, variant: {name: 'v', pos: 'running', neg: 'car'}}, c = C.compose(what);
    const v = C.variantFromEdit('best quality, vca, (red hair:1.2), steel armor, running, rain, digital painting', 'bad hands, cloth, car, sun', c);
    eq(v, {pos: '(red hair:1.2), running, rain', neg: 'car, sun', omit: 'solo, text'});
    eq(text({...what, variant: v}), ['best quality, vca, (red hair:1.2), steel armor, running, rain, digital painting', 'bad hands, cloth, car, sun']);
});
test('every type of the game once, with a file name the game takes for it', () => {
    const read = f => fs.readFileSync(path.join(data, f), 'utf8').replace(/<!--[\s\S]*?-->/g, '');
    const names = [...read('ImageTypes.xml').matchAll(/<Type Name="(\w+)"/g)].map(m => m[1]), ours = GROUPS.flatMap(g => g.types);
    eq(ours.map(t => t.id).sort(), [...names].sort());
    const patterns = [...read('ImageFiles.xml').matchAll(/<FileType>([\s\S]*?)<\/FileType>/g)].flatMap(m => [...m[1].matchAll(/<Pattern>(.*?)<\/Pattern>/g)].map(p => [new RegExp('^(preg)?(' + p[1] + ')$', 'i'), /<Type>(.*?)<\/Type>/.exec(m[1])[1]]));
    for (const t of ours) for (const file of [t.file, ...(t.files || [])]) for (const preg of [false, true]) {
        const name = C.fileName(file, 1, preg), hits = patterns.filter(p => p[0].test(name)).map(p => p[1]);
        assert(hits.includes(t.id), name);
        // "rape.*" takes rapebeast1.png and "les.*" takes les691.png as well: that is how the game reads them
        if (!['rapebeast', 'les69'].includes(file)) eq([...new Set(hits)], [t.id], name);
    }
    eq(ours.find(t => t.id === 'profile').serves.length, 45);
    assert(ours.every(t => t.variants.length === 0 || t.variants.length === 3));
});
test('first data, saving and reading, unknown fields and broken files', () => {
    const d = C.firstData(GROUPS);
    d.later = {x: 1}; d.girls[0].hobby = 'chess';
    eq(C.readSaved(JSON.stringify(d), GROUPS).data, d);
    eq(d.types.combat.variants.length, 3); eq(d.types.nude.variants.map(v => v.pos), ['']);
    for (const bad of ['', '{', 'null', '[]', '{}', '{"format":1}']) eq(C.readSaved(bad, GROUPS), {error: 'broken'}, bad);
    eq(C.readSaved('{"format":3,"types":{}}', GROUPS), {error: 'newer'});
    const odd = C.readSaved('{"format":1,"types":{"combat":7},"girls":[3,{"name":5,"parts":"x"}],"order":["end","nonsense"],"ui":{"target":"toString"}}', GROUPS).data;
    eq([odd.girls.length, odd.girls[0].name, odd.ui.target], [1, '5', 'comfy']); eq([...odd.order].sort(), [...C.DEFAULT_ORDER].sort());
    d.girls = []; d.types.combat.variants.length = 1;
    const again = C.readSaved(JSON.stringify(d), GROUPS).data;
    eq([again.girls.length, again.types.combat.variants.length], [0, 1], 'what was deleted does not come back');
});
test('export and import', () => {
    const a = C.firstData(GROUPS), b = C.firstData(GROUPS);
    eq(C.planImport(JSON.stringify(C.exportData(a, 'all')), b), {girls: [], own: [], variants: [], common: [], negative: [], unknown: 0});
    a.girls[0].parts[0].pos = 'woman in her 40s';
    a.types.combat.variants[0].pos = 'boxing';
    a.own.push({id: 'own-1', cs: 'Můj', file: 'profile'}); a.types['own-1'] = {variants: [{id: 'q', name: 'V', pos: 'x', neg: ''}]};
    const girlFile = JSON.stringify(C.exportData(a, 'girl', a.girls[0].id)), plan = C.planImport(girlFile, b);
    eq([plan.girls.length, plan.girls[0].clash, plan.variants.length], [1, true, 0]);
    C.applyImport(b, plan); eq(b.girls.map(g => g.name), ['Xena (ukázka)', 'Xena (ukázka) (2)']);
    const b2 = C.firstData(GROUPS), id = b2.girls[0].id, p2 = C.planImport(girlFile, b2);
    C.applyImport(b2, p2, {[p2.girls[0].girl.id]: 'replace'}); eq([b2.girls.length, b2.girls[0].id, b2.girls[0].parts[0].pos], [1, id, 'woman in her 40s']);
    C.applyImport(b, C.planImport(JSON.stringify(C.exportData(a, 'type', 'combat')), b));
    eq(b.types.combat.variants.map(v => v.name), ['Základní', 'Obrana se štítem', 'Výpad kopím', 'Základní (2)']);
    C.applyImport(b, C.planImport(JSON.stringify(C.exportData(a, 'all')), b)); eq(b.types['own-1'].variants[0].pos, 'x');
    assert(C.planImport('{}', b).error && C.planImport('x', b).error);
});
test('a file for each girl, and the first version of the data', () => {
    // as the first version saved it: girls and negative prompts inside
    const old = {format: 1, common: [{id: 'c1', name: 'A', start: 's', end: 'e', neg: 'bad'}, {id: 'c2', name: 'B', start: '', end: '', neg: 'worse'}], girls: [{id: 'g2', name: 'Jana', parts: []}, {id: 'g1', name: 'Eva', parts: [{id: 'p', name: 'Vlasy', kind: 'Vlasy', pos: 'red', neg: '', on: true}]}], types: {}, ui: {common: 'c2', girl: 'g1'}};
    const first = C.assemble([{name: 'prompty.json', text: JSON.stringify(old), version: 'v'}], GROUPS);
    eq(first.data.girls.map(g => g.name), ['Jana', 'Eva']); eq(first.disk.girls.size, 0);
    eq(first.data.negative.map(n => [n.name, n.neg]), [['A', 'bad'], ['B', 'worse']]);
    eq(first.data.negative.find(n => n.id === first.data.ui.negative).neg, 'worse', 'the choice stays');
    assert(!('neg' in first.data.common[0]));
    const files = [{name: 'prompty.json', text: C.mainText(first.data), version: 'v'}, ...first.data.girls.map(g => ({name: 'divky/' + g.name + '.json', text: C.girlText(g), version: g.id}))];
    assert(!('girls' in JSON.parse(files[0].text)));
    const second = C.assemble(files, GROUPS);
    eq(second.data, first.data); eq(second.disk.girls.get('g1'), {file: 'Eva.json', text: files[2].text, version: 'g1', name: 'Eva'});
    // half way through the change the girls are in both places
    eq(C.assemble([files[2], {name: 'prompty.json', text: JSON.stringify(old), version: 'v'}], GROUPS).data.girls.map(g => g.name), ['Jana', 'Eva']);
    // a copied file is another girl, a broken one is only named, without prompty.json the girls are still there
    const odd = C.assemble([...files, {...files[2], name: 'divky/Eva kopie.json'}, {name: 'divky/x.json', text: '{', version: ''}], GROUPS);
    eq([odd.data.girls.length, new Set(odd.data.girls.map(g => g.id)).size, odd.broken], [3, 3, ['x.json']]);
    eq(C.assemble(files.slice(1), GROUPS).data.girls.length, 2);
    eq(C.assemble([], GROUPS).data, null); eq(C.assemble([{name: 'prompty.json', text: '{'}], GROUPS), {error: 'broken'});
});
test('names of the files of girls', () => {
    for (const [name, want] of [['Růžena Žlutá', 'Růžena Žlutá.json'], ['A/B: "C"?', 'A_B_ _C__.json'], ['con', '_con.json'], ['Eva', 'Eva (2).json'], ['..', 'divka.json'], ['x. ', 'x.json']]) eq(C.girlFile(name, ['eva.json']), want);
});
test('changes in two windows', () => {
    const base = C.firstData(GROUPS), copy = () => JSON.parse(JSON.stringify(base)), a = copy(), b = copy();
    a.girls[0].name = 'A'; b.types.combat.variants[0].pos = 'b'; b.girls.push(C.emptyGirl('New'));
    const m = C.merge(base, a, b, true);
    eq([m.clash, m.data.girls.map(g => g.name), m.data.types.combat.variants[0].pos], [[], ['A', 'New'], 'b']);
    b.girls[0].name = 'B';
    eq([C.merge(base, a, b, true).data.girls[0].name, C.merge(base, a, b, false).data.girls[0].name, C.merge(base, a, b, true).clash], ['A', 'B', ['A']]);
    b.girls.shift(); eq(C.merge(base, copy(), b, true).data.girls.map(g => g.name), ['New'], 'deleted there'); eq(C.merge(base, a, b, true).clash, ['A']);
});
test('a girl after another one', () => {
    const from = C.firstData(GROUPS).girls[0]; from.lora = 'x.safetensors';
    const made = C.girlFrom(from, 'Nová', [from.parts[3].id], false);
    eq(made.parts.map(p => [p.name, p.kind]), from.parts.map(p => [p.name, p.kind]));
    eq(made.parts.filter(p => p.pos).map(p => p.pos), [from.parts[3].pos]); eq(made.lora, '');
    assert(!made.parts.some(p => from.parts.some(o => o.id === p.id)) && made.id !== from.id);
});

// The rules: how a prompt is put together. Nothing here touches the page, so the tests run it in Node.
const FORMAT = 2;        // 1 had the girls and the negative prompts inside of prompty.json and of the common sets
const KINDS = ['Obličej', 'Vlasy', 'Postava', 'Znamení', 'Výchozí oblečení', 'Spouštěcí slovo LoRA', 'Jiné'];
const OUTFIT = 'Výchozí oblečení', TRIGGER = 'Spouštěcí slovo LoRA', ONE_ONLY = ['Vlasy', OUTFIT];
const TARGETS = {
    comfy: {name: 'ComfyUI', weights: 'colon'},
    invoke: {name: 'InvokeAI', weights: 'after'},
    easy: {name: 'Easy Diffusion (novější, verze 4)', weights: 'colon'},
    easyold: {name: 'Easy Diffusion (starší)', weights: 'after'},
    plain: {name: 'Bez vah (FLUX a podobné)', weights: 'none'},
};
const STEPS = {start: 'Společný začátek', trigger: 'Spouštěcí slovo LoRA', girl: 'Části dívky', outfit: 'Výchozí oblečení', scene: 'Text varianty typu', preg: 'Těhotná', end: 'Společný konec'};
const DEFAULT_ORDER = Object.keys(STEPS);
let counter = 0;
const newId = () => Date.now().toString(36) + (counter++).toString(36) + Math.random().toString(36).slice(2, 6);

// ---- text to expressions. A comma or a new line ends one, but not inside of brackets.
function splitPrompt(text) {
    const out = [];
    let depth = 0, one = '';
    for (let i = 0; i < text.length; i++) {
        const c = text[i];
        if (c === '\\' && i + 1 < text.length) { one += c + text[++i]; continue; }
        if ('([{'.includes(c)) depth++;
        else if (')]}'.includes(c)) depth = Math.max(0, depth - 1);
        if ((c === ',' && !depth) || c === '\n' && !depth) { out.push(one); one = ''; } else one += c === '\n' ? ' ' : c;
    }
    // a bracket nobody closed must not swallow the rest
    if (depth && one.includes(',') && !balanced(one)) out.push(...one.split(/,/)); else out.push(one);
    return out.map(t => t.replace(/\s+/g, ' ').trim()).filter(Boolean);
}
function balanced(text) {
    let depth = 0;
    for (let i = 0; i < text.length; i++) {
        if (text[i] === '\\') { i++; continue; }
        if (text[i] === '(') depth++;
        if (text[i] === ')' && --depth < 0) return false;
    }
    return !depth;
}
function closing(text, from) {      // where the bracket opened at `from` closes, or -1
    let depth = 0;
    for (let i = from; i < text.length; i++) {
        if (text[i] === '\\') { i++; continue; }
        if (text[i] === '(') depth++;
        if (text[i] === ')' && !--depth) return i;
    }
    return -1;
}
// A piece is a text or {weight, inner}. "(a:1.2)" is a weight anywhere, "(a)" only when it is the whole expression:
// "ivy (soul calibur)" is a name with a bracket in it.
function parseWeights(text) {
    const out = [];
    let plain = '';
    const flush = () => { if (plain) out.push(plain); plain = ''; };
    for (let i = 0; i < text.length; i++) {
        const c = text[i];
        if (c === '\\' && i + 1 < text.length) { plain += c + text[++i]; continue; }
        if (c === '(') {
            const end = closing(text, i);
            if (end > 0) {
                const inside = text.slice(i + 1, end), m = /^([\s\S]*[^\\\s:])\s*:\s*(\d*\.?\d+)\s*$/.exec(inside);
                if (m || (i === 0 && end === text.length - 1 && inside.trim())) {
                    flush();
                    out.push({weight: m ? Number(m[2]) : 1.1, inner: splitPrompt(m ? m[1] : inside).map(parseWeights)});
                    i = end;
                    continue;
                }
            }
        }
        plain += c === '(' || c === ')' ? '\\' + c : c;
    }
    flush();
    return out;
}
const round = n => String(Math.round(n * 100) / 100);
function writePieces(pieces, how) {
    return pieces.map(p => {
        if (typeof p === 'string') return how === 'none' ? p.replace(/\\([()])/g, '$1') : p;
        const inner = p.inner.map(one => writePieces(one, how)).join(', ');
        return how === 'none' ? inner : how === 'after' ? '(' + inner + ')' + round(p.weight) : '(' + inner + ':' + round(p.weight) + ')';
    }).join('');
}
const convert = (expression, target) => writePieces(parseWeights(expression), TARGETS[target].weights);
// the same expression whatever its letters and weight
const keyOf = expression => writePieces(parseWeights(expression), 'none').toLowerCase().replace(/\s+/g, ' ').trim();
const isWeighted = expression => parseWeights(expression).some(p => typeof p !== 'string');
// single expressions, also those inside of brackets
const members = expression => splitPrompt(keyOf(expression));

function join(sources, omit) {
    const out = [], at = new Map(), gone = new Set(splitPrompt(omit || '').map(keyOf));
    for (const source of sources) for (const text of splitPrompt(source.text || '')) {
        const key = keyOf(text);
        if (!key || gone.has(key)) continue;
        if (at.has(key)) {
            const old = out[at.get(key)];
            if (!isWeighted(old.text) && isWeighted(text)) old.text = text;
            continue;
        }
        at.set(key, out.length);
        out.push({text, key, source});
    }
    return out;
}

// ---- the whole prompt. Only what is written in some field gets into it.
function compose({common = {}, girl, variant = {}, order = DEFAULT_ORDER, preg = ''}) {
    const parts = ((girl && girl.parts) || []).filter(p => p.on), from = (p, field) => ({text: p[field], kind: 'girl', id: p.id, field, label: girl.name + ': ' + p.name});
    const own = {start: [{text: common.start, kind: 'common', field: 'start', label: 'Společný začátek'}],
        end: [{text: common.end, kind: 'common', field: 'end', label: 'Společný konec'}],
        trigger: parts.filter(p => p.kind === TRIGGER).map(p => from(p, 'pos')),
        girl: parts.filter(p => p.kind !== TRIGGER && p.kind !== OUTFIT).map(p => from(p, 'pos')),
        outfit: variant.outfit ? [] : parts.filter(p => p.kind === OUTFIT).map(p => from(p, 'pos')),
        scene: [{text: variant.pos, kind: 'type', field: 'pos', label: 'Varianta: ' + variant.name}],
        preg: [{text: preg, kind: 'common', field: 'preg', label: 'Těhotná'}]};
    const positive = order.flatMap(step => own[step] || []);
    const negative = [{text: common.neg, kind: 'common', field: 'neg', label: 'Společný negativní'},
        ...parts.filter(p => !(variant.outfit && p.kind === OUTFIT)).map(p => from(p, 'neg')),
        {text: variant.neg, kind: 'type', field: 'neg', label: 'Varianta: ' + variant.name}];
    const pos = join(positive, variant.omit), neg = join(negative, variant.omit), bad = new Set(neg.flatMap(t => members(t.text)));
    return {pos, neg, both: [...new Set(pos.flatMap(t => members(t.text)).filter(k => bad.has(k)))]};
}
const write = (tokens, target) => tokens.map(t => convert(t.text, target)).join(', ');

// ---- everyone is an adult. This looks at the positive text and adds nothing to it.
const YOUNG = ['child', 'children', 'childlike', 'kid', 'kids', 'teen', 'teens', 'teenage', 'teenaged', 'teenager', 'teenagers', 'preteen', 'preteens', 'pre-teen', 'tween', 'adolescent', 'adolescents', 'juvenile', 'loli', 'lolis', 'lolita', 'lolicon', 'shota', 'shotacon', 'toddler', 'toddlers', 'underage', 'underaged', 'schoolgirl', 'schoolgirls', 'schoolboy', 'schoolchild', 'school girl', 'school girls', 'young girl', 'young girls', 'little girl', 'little girls', 'elementary school', 'middle school', 'junior high', 'high school', 'high schooler', 'dítě', 'děti', 'dětská', 'školačka', 'školačky', 'holčička', 'holčičky', 'nezletilá', 'náctiletá'];
const SMALL = ['one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve', 'thirteen', 'fourteen', 'fifteen', 'sixteen', 'seventeen'];
const EDGE = ['(?<![\\p{L}\\p{N}])', '(?![\\p{L}\\p{N}])'];
const YOUNG_RE = new RegExp(EDGE[0] + '(?:' + [...YOUNG].sort((a, b) => b.length - a.length).map(w => w.replace(/[ -]/g, '[ -]?')).join('|') + ')' + EDGE[1], 'iu');
const NUMBER = '(\\d{1,3}|' + SMALL.join('|') + ')';
const AGE_RES = [NUMBER + '[ -]*(?:years?|yrs?)[ -]*(?:old|of age)', NUMBER + ' ?(?:yo|y/o|y\\.o\\.?|let)', '(?:age|aged|age of|age is|věk)[ :=]*' + NUMBER].map(r => new RegExp(EDGE[0] + r + EDGE[1], 'giu'));
function findYoung(text) {      // the words that describe a child, or ''
    const plain = keyOf(String(text || '').replace(/,/g, ' , ')).replace(/_/g, ' ').replace(/ , /g, ', ');
    const word = YOUNG_RE.exec(plain);
    if (word) return word[0];
    for (const re of AGE_RES) for (const m of plain.matchAll(re)) {
        const age = /^\d/.test(m[1]) ? Number(m[1]) : SMALL.indexOf(m[1].toLowerCase()) + 1;
        if (age < 18) return m[0];
    }
    return '';
}
/// Where the finished positive prompt describes a child: [{word, source}]
function checkAdult(tokens) {
    const out = [];
    for (const t of tokens) { const word = findYoung(t.text); if (word) out.push({word, source: t.source}); }
    if (!out.length) { const word = findYoung(tokens.map(t => t.text).join(', ')) || findYoung(tokens.map(t => t.text).join(' ')); if (word) out.push({word, source: null}); }
    return out;
}

/// A result changed by hand becomes a variant: what is not from elsewhere is its text, what is missing is left out.
function variantFromEdit(text, negText, composed) {
    const read = t => new Map(splitPrompt(t).map(x => [keyOf(x), x]));
    const take = (map, tokens) => {
        const others = new Map(tokens.filter(t => t.source.kind !== 'type').map(t => [t.key, t.text]));
        return {own: [...map].filter(([k, x]) => !others.has(k) || isWeighted(x) && others.get(k) !== x).map(([, x]) => x).join(', '),
            lost: [...others].filter(([k]) => !map.has(k)).map(([, x]) => x)};
    };
    const p = take(read(text), composed.pos), n = take(read(negText), composed.neg);
    return {pos: p.own, neg: n.own, omit: [...new Set([...p.lost, ...n.lost])].join(', ')};
}

const fileName = (base, number, preg) => (preg ? 'preg' : '') + base + number + '.png';

// ---- the saved data
const str = v => typeof v === 'string' ? v : v == null ? '' : String(v);
const list = v => Array.isArray(v) ? v.filter(x => x && typeof x === 'object' && !Array.isArray(x)) : [];
const obj = v => v && typeof v === 'object' && !Array.isArray(v) ? v : {};
const makeVariant = v => ({...v, id: str(v.id) || newId(), name: str(v.name) || 'Varianta', pos: str(v.pos), neg: str(v.neg), note: str(v.note), omit: str(v.omit), outfit: !!v.outfit, size: str(v.size)});
const makePart = p => ({...p, id: str(p.id) || newId(), name: str(p.name) || str(p.kind) || 'Část', kind: KINDS.includes(p.kind) ? p.kind : 'Jiné', pos: str(p.pos), neg: str(p.neg), on: p.on !== false});
const makeGirl = g => ({...g, id: str(g.id) || newId(), name: str(g.name) || 'Bez jména', lora: str(g.lora), loraWeight: str(g.loraWeight), parts: list(g.parts).map(makePart)});
const makeCommon = c => ({...c, id: str(c.id) || newId(), name: str(c.name) || 'Sada', start: str(c.start), end: str(c.end)});
const makeNegative = n => ({...n, id: str(n.id) || newId(), name: str(n.name) || 'Sada', neg: str(n.neg)});
const emptyGirl = name => makeGirl({name, parts: KINDS.map(kind => ({name: kind, kind}))});
const SIZE = '832 × 1216';
const firstVariants = type => (type.variants && type.variants.length ? type.variants : [{name: 'Základní'}]).map(v => makeVariant({size: SIZE, ...v}));
const SAMPLE = {name: 'Xena (ukázka)', parts: [
    {name: 'Věk', kind: 'Postava', pos: 'woman in her early 30s'},
    {name: 'Obličej', kind: 'Obličej', pos: 'long face with a strong square jaw, broad chin, high prominent cheekbones, straight medium-width nose, full lips with a firm set, thick straight dark eyebrows, slightly hooded eyes, intense gaze, piercing ice-blue eyes'},
    {name: 'Vlasy', kind: 'Vlasy', pos: 'long straight black hair past the shoulders, blunt bangs'},
    {name: 'Postava', kind: 'Postava', pos: 'sun-tanned skin, about 180 cm tall, athletic mesomorph build, broad shoulders, toned muscular arms, medium-large firm bust, defined waist, flat strong abdomen, moderate hips, long muscular legs'},
    {name: 'Jizva', kind: 'Znamení', pos: 'thin old scar on the left forearm'},
    {name: 'Bronzová zbroj', kind: OUTFIT, pos: 'wearing dark brown leather battle dress with knee-length leather strips, bronze breastplate with swirl ornaments, bronze shoulder guards, bronze armbands, tall leather boots, colour palette of dark brown, black, aged bronze'},
    {name: 'Spouštěcí slovo', kind: TRIGGER, pos: 'vcxena', on: false}]};
const COMMON = {name: 'Kreslený styl SDXL', start: 'masterpiece, best quality, very aesthetic, 1girl, solo, adult woman',
    end: 'fantasy game illustration, digital painting, clean line art, soft painterly shading, detailed face'};
const NEGATIVE = {name: 'Kreslený styl SDXL', neg: 'worst quality, low quality, bad anatomy, bad hands, extra fingers, missing fingers, extra limbs, deformed, text, logo, watermark, signature, photo, photorealistic, 3d render, multiple views, child, teen'};

/// Makes sound data out of whatever was in the file. Fields it does not know stay.
function normalize(data, groups) {
    const d = {...obj(data)};
    d.format = FORMAT;
    const hadNegative = Array.isArray(d.negative);
    d.negative = list(d.negative).map(makeNegative);
    d.ui = {...obj(d.ui)};
    d.common = list(d.common).map(c => {
        if (typeof c.neg !== 'string') return makeCommon(c);
        // format 1: the negative prompt was a part of the common set
        const {neg, ...rest} = c, common = makeCommon(rest);
        let own = d.negative.find(n => n.neg === neg);
        if (!own) d.negative.push(own = makeNegative({name: common.name, neg}));
        if (!d.ui.negative && (!d.ui.common || d.ui.common === common.id)) d.ui.negative = own.id;
        return common;
    });
    if (!d.common.length) d.common = [makeCommon(COMMON)];
    if (!d.negative.length) d.negative = [makeNegative(hadNegative ? {name: 'Prázdná'} : NEGATIVE)];
    d.girls = list(d.girls).map(makeGirl);
    d.preg = typeof d.preg === 'string' ? d.preg : 'pregnant';
    d.order = [...new Set((Array.isArray(d.order) ? d.order : []).filter(s => typeof s === 'string' && Object.hasOwn(STEPS, s)))];
    for (const step of DEFAULT_ORDER) if (!d.order.includes(step)) d.order.splice(step === 'end' ? d.order.length : Math.min(DEFAULT_ORDER.indexOf(step), d.order.length), 0, step);
    d.own = list(d.own).map(t => ({...t, id: str(t.id) || 'own-' + newId(), cs: str(t.cs) || str(t.file) || 'Vlastní typ', file: str(t.file) || 'profile'}));
    const old = obj(d.types), all = [...groups.flatMap(g => g.types), ...d.own];
    d.types = {...old};
    for (const type of all) {
        const t = Object.hasOwn(old, type.id) ? obj(old[type.id]) : null;
        const variants = t ? list(t.variants).map(makeVariant) : firstVariants(type);
        d.types[type.id] = {...t, variants: variants.length ? variants : firstVariants({}), fav: !!(t && t.fav)};
    }
    for (const k of ['sel', 'closed', 'number', 'file']) d.ui[k] = {...obj(d.ui[k])};
    if (!Object.hasOwn(TARGETS, d.ui.target)) d.ui.target = 'comfy';
    return d;
}
function firstData(groups) {
    const d = normalize({girls: [SAMPLE]}, groups);
    d.ui.girl = d.girls[0].id;
    d.ui.type = 'profile';
    for (const g of groups) if (g.closed) d.ui.closed[g.name] = true;
    return d;
}
/// Reads the text of a saved file: {data} or {error: 'broken' | 'newer'}
function readSaved(text, groups) {
    let raw;
    try { raw = JSON.parse(text.replace(/^\uFEFF/, '')); } catch { return {error: 'broken'}; }
    if (!raw || typeof raw !== 'object' || Array.isArray(raw) || !(Number(raw.format) >= 1) || !raw.types) return {error: 'broken'};
    if (raw.format > FORMAT) return {error: 'newer'};
    return {data: normalize(raw, groups)};
}

// ---- the files: prompty.json has everything but the girls, and each girl has a file of her own in the folder "divky"
const MARK = 'velvet-crown-prompty', MAIN = 'prompty.json', GIRLS = 'divky/';
const write1 = v => JSON.stringify(v, null, 1);
const girlText = g => write1({kind: MARK, format: FORMAT, what: 'girl', girls: [g]});
const mainText = d => write1({...d, girls: undefined, girlOrder: d.girls.map(g => g.id)});
/// A name of a file that Windows takes and that is not in `taken` (names in small letters, without the folder).
function girlFile(name, taken) {
    let base = name.normalize('NFC').replace(/[\\/:*?"<>|\u0000-\u001f]/g, '_').slice(0, 80).replace(/[. ]+$/, '').trim() || 'divka';
    if (/^(con|prn|aux|nul|com\d|lpt\d)(\.|$)/i.test(base)) base = '_' + base;
    for (let i = 1; ; i++) { const file = base + (i > 1 ? ' (' + i + ')' : '') + '.json'; if (!taken.includes(file.toLowerCase())) return file; }
}
/// The girls in one file, or null if it is not such a file.
function readGirls(text) {
    let raw;
    try { raw = JSON.parse(text.replace(/^\uFEFF/, '')); } catch { return null; }
    if (!raw || typeof raw !== 'object' || raw.kind !== MARK || !(raw.format <= FORMAT)) return null;
    const girls = list(raw.girls).map(makeGirl);
    return girls.length ? girls : null;
}
/// Puts the files together. `files` is [{name, text, version}]. Gives {data, disk, broken} or {error}.
/// `disk` remembers what is saved: disk.main {text, version} and disk.girls: id to {file, text, version, name}.
function assemble(files, groups) {
    const main = files.find(f => f.name === MAIN), disk = {main: null, girls: new Map()}, broken = [], girls = [];
    let read = {data: null};
    if (main) { read = readSaved(main.text, groups); if (read.error) return read; disk.main = {text: main.text, version: main.version}; }
    for (const f of files.filter(f => f.name.startsWith(GIRLS)).sort((a, b) => a.name.localeCompare(b.name))) {
        const found = readGirls(f.text);
        if (!found) { broken.push(f.name.slice(GIRLS.length)); continue; }
        found.forEach((g, i) => {
            if (girls.some(o => o.id === g.id)) g.id = newId();       // a file that somebody copied
            girls.push(g);
            if (!i) disk.girls.set(g.id, {file: f.name.slice(GIRLS.length), text: f.text, version: f.version, name: g.name});
        });
    }
    if (!main && !girls.length) return {data: null, disk, broken};
    const data = read.data || normalize({}, groups);
    // girls of format 1 move into files with the first save
    for (const g of data.girls) if (!girls.some(o => o.id === g.id)) girls.push(g);
    const order = Array.isArray(data.girlOrder) ? data.girlOrder : data.girls.map(g => g.id), at = g => { const i = order.indexOf(g.id); return i < 0 ? order.length : i; };
    data.girls = girls.sort((a, b) => at(a) - at(b));
    delete data.girlOrder;
    return {data, disk, broken};
}
/// Joins the changes of two windows. A part is one girl, or all the rest. Gives {data, clash}: with `mine`, a part changed
/// in both stays as it is here, otherwise as it is there.
function merge(base, here, there, mine) {
    const rest = d => JSON.stringify({...d, girls: undefined, ui: undefined}), clash = [];
    const choose = (b, h, t, name) => { if (h === t || t === b) return true; if (h === b) return false; clash.push(name); return mine; };
    const data = choose(rest(base), rest(here), rest(there), 'Varianty a společné nastavení') ? {...here} : {...there, ui: here.ui};
    const find = (d, id) => d.girls.find(g => g.id === id), text = g => g ? JSON.stringify(g) : '', girls = [];
    for (const id of new Set([...here.girls, ...there.girls].map(g => g.id))) {
        const h = find(here, id), t = find(there, id), one = choose(text(find(base, id)), text(h), text(t), (h || t).name) ? h : t;
        if (one) girls.push(one);
    }
    return {data: {...data, girls}, clash};
}
/// A new girl after another one: the same parts, with the texts of those in `keep`.
function girlFrom(source, name, keep, lora) {
    return makeGirl({name, lora: lora ? source.lora : '', loraWeight: lora ? source.loraWeight : '',
        parts: source.parts.map(p => ({...p, id: '', pos: keep.includes(p.id) ? p.pos : '', neg: keep.includes(p.id) ? p.neg : ''}))});
}

// ---- export and import
function exportData(data, what, id) {
    const head = {kind: MARK, format: FORMAT, what};
    if (what === 'girl') return {...head, girls: data.girls.filter(g => g.id === id)};
    if (what === 'type') return {...head, own: data.own.filter(t => t.id === id), types: {[id]: {variants: data.types[id].variants}}};
    const {girls, common, negative, own, types} = data;
    return {...head, girls, common, negative, own, types};
}
const sameText = (a, b, fields) => fields.every(f => (a[f] || '') === (b[f] || ''));
const V_FIELDS = ['name', 'pos', 'neg', 'note', 'omit', 'outfit', 'size'];
/// What a file would add: {girls: [{girl, clash}], variants: [{type, variant}], common, own} or {error}
function planImport(text, data) {
    let raw;
    try { raw = JSON.parse(text.replace(/^\uFEFF/, '')); } catch { return {error: 'Tohle není soubor ze skladače promptů.'}; }
    if (!raw || typeof raw !== 'object' || (raw.kind !== MARK && !(raw.format && raw.types))) return {error: 'Tohle není soubor ze skladače promptů.'};
    if (raw.format > FORMAT) return {error: 'Soubor je z novější verze skladače.'};
    const plain = g => JSON.stringify([g.name, g.lora, g.loraWeight, g.parts.map(p => [p.name, p.kind, p.pos, p.neg, p.on])]);
    const girls = list(raw.girls).map(makeGirl).filter(g => !data.girls.some(o => plain(o) === plain(g))).map(girl => ({girl, clash: data.girls.some(o => o.name === girl.name)}));
    const own = list(raw.own).filter(t => typeof t.id === 'string' && !Object.hasOwn(data.types, t.id)).map(t => ({id: t.id, cs: str(t.cs) || 'Vlastní typ', file: str(t.file) || 'profile'}));
    const variants = [];
    let unknown = 0;
    for (const [type, t] of Object.entries(obj(raw.types))) {
        const known = Object.hasOwn(data.types, type);
        if (!known && !own.some(o => o.id === type)) { unknown++; continue; }
        for (const variant of list(obj(t).variants).map(makeVariant)) {
            if (known && data.types[type].variants.some(v => sameText(v, variant, V_FIELDS)) || !variant.pos && !variant.neg && !variant.note && !variant.omit) continue;
            variants.push({type, variant});
        }
    }
    const common = list(raw.common).map(({neg, ...c}) => makeCommon(c)).filter(c => !data.common.some(o => sameText(o, c, ['name', 'start', 'end'])));
    const negative = [...list(raw.negative), ...list(raw.common).filter(c => str(c.neg))].map(n => makeNegative({name: n.name, neg: n.neg})).filter(n => !data.negative.some(o => sameText(o, n, ['name', 'neg'])));
    return {girls, own, variants, common, negative, unknown};
}
function freeName(name, taken) {
    if (!taken.includes(name)) return name;
    for (let i = 2; ; i++) if (!taken.includes(name + ' (' + i + ')')) return name + ' (' + i + ')';
}
/// `clash` says for each girl with a known name: copy, replace or skip.
function applyImport(data, plan, clash = {}) {
    for (const {girl, clash: same} of plan.girls) {
        const what = same ? clash[girl.id] || 'copy' : 'copy', fresh = {...girl, id: newId(), parts: girl.parts.map(p => ({...p, id: newId()}))};
        if (what === 'skip') continue;
        const at = data.girls.findIndex(g => g.name === girl.name);
        if (what === 'replace' && at >= 0) data.girls[at] = {...fresh, id: data.girls[at].id};
        else data.girls.push({...fresh, name: freeName(girl.name, data.girls.map(g => g.name))});
    }
    for (const t of plan.own) { data.own.push({...t}); data.types[t.id] = {variants: [], fav: false}; }
    for (const {type, variant} of plan.variants) {
        const there = data.types[type].variants;
        there.push({...variant, id: newId(), name: freeName(variant.name, there.map(v => v.name))});
    }
    for (const t of plan.own) if (!data.types[t.id].variants.length) data.types[t.id].variants = firstVariants({});
    for (const c of plan.common) data.common.push({...c, id: newId(), name: freeName(c.name, data.common.map(o => o.name))});
    for (const n of plan.negative) data.negative.push({...n, id: newId(), name: freeName(n.name, data.negative.map(o => o.name))});
}

if (typeof module !== 'undefined') module.exports = {splitPrompt, convert, keyOf, members, compose, write, findYoung, checkAdult, variantFromEdit, fileName, normalize, firstData, readSaved, exportData, planImport, applyImport, emptyGirl, girlFrom, girlFile, girlText, mainText, readGirls, assemble, merge, TARGETS, DEFAULT_ORDER, KINDS, FORMAT};

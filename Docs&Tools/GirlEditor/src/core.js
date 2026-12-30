// The rules of the girl files, as the game reads them (sGirl::LoadFromTemplate, cRandomGirl.cpp, cTraitsCollection.cpp).
// Nothing here touches the page, so the tests run this file in Node, too.
//
// A file is kept as its own text. A girl is the piece of that text from "<Girl" to "</Girl>", and every change replaces
// only the few letters it is about. That is why everything else in the file stays the same to the byte.
(function (root) {
'use strict';
const GE = root.GE = root.GE || {};

// ------------------------------------------------------------------------------------------------- languages
// The Czech text is the key, the other languages are in src/texts_<language>.json. tests/test_core.js finds what is missing there.
GE.LANGUAGES = [['cs', 'Čeština'], ['en', 'English'], ['de', 'Deutsch'], ['es', 'Español'], ['fr', 'Français'], ['ru', 'Русский'], ['zh', '中文']];
GE.lang = 'cs';
/// Names of stats, skills, traits and so on in the current language: GE.texts().stats
GE.texts = () => GE.D.texts[GE.lang];
const translated = key => {
    if (GE.lang === 'cs' || !GE.D) return key;
    return GE.texts().ui[key] || GE.D.texts.en.ui[key] || key;
};
/// GE.t('Věk {0} je nad {1}.', 35, 30): the text in the current language. Spaces around the key stay.
GE.t = function (key, ...args) {
    const core = key.trim(), at = key.indexOf(core);
    return key.slice(0, at) + translated(core).replace(/\{(\d)\}/g, (all, i) => args[i]) + key.slice(at + core.length);
};
/// GE.number(3, 'soubor', 'soubory', 'souborů'): the other languages have their forms under 'soubor|soubory|souborů'
GE.number = function (n, one, few, many) {
    if (GE.lang === 'cs') return n + ' ' + (n === 1 ? one : n >= 2 && n <= 4 ? few : many);
    const forms = translated([one, few, many].join('|')).split('|'), form = new Intl.PluralRules(GE.lang).select(n);
    return n + ' ' + forms[Math.min(forms.length - 1, form === 'one' ? 0 : form === 'few' ? 1 : 2)];
};
/// Marks a text that GE.t gets later, when it is shown
GE.key = text => text;
/// Gives every item with a text cs a label in the current language
const labels = list => { for (const item of list) Object.defineProperty(item, 'label', {get: () => GE.t(item.cs)}); return list; };
GE.labels = labels;

// ------------------------------------------------------------------------------------------------- bytes and text
GE.decode = function (bytes) {
    if ((bytes[0] === 0xFF && bytes[1] === 0xFE) || (bytes[0] === 0xFE && bytes[1] === 0xFF))
        throw new Error(GE.t('Soubor je uložený v kódování UTF-16, které hra nepřečte. Ulož ho v Poznámkovém bloku jako UTF-8.'));
    try {
        return {text: new TextDecoder('utf-8', {fatal: true, ignoreBOM: true}).decode(bytes), encoding: 'utf-8'};
    } catch (e) {
        let text = '';
        for (let i = 0; i < bytes.length; i += 8192) text += String.fromCharCode.apply(null, bytes.subarray(i, i + 8192));
        return {text, encoding: 'bytes'};       // one letter for one byte, so that it can be written back as it was
    }
};
GE.encode = function (text, encoding) {
    if (encoding !== 'bytes') return new TextEncoder().encode(text);
    const safe = Array.from(text, c => c.codePointAt(0) > 0xFF ? '&#' + c.codePointAt(0) + ';' : c).join('');
    return Uint8Array.from(safe, c => c.charCodeAt(0));
};
GE.sameBytes = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);

// ------------------------------------------------------------------------------------------------- XML with positions
const ENTITIES = {amp: '&', lt: '<', gt: '>', quot: '"', apos: "'"};
GE.unescape = text => text.replace(/\r\n?/g, '\n').replace(/&(?:#x([0-9a-fA-F]+)|#(\d+)|(amp|lt|gt|quot|apos));/g, (all, hex, dec, name) => {
    if (name) return ENTITIES[name];
    const code = hex ? parseInt(hex, 16) : parseInt(dec, 10);
    return code > 0 && code <= 0x10FFFF ? String.fromCodePoint(code) : all;
});
GE.escape = text => String(text).replace(/\r\n?/g, '\n').replace(/[\u0000-\u0008\u000b\u000c\u000e-\u001f]/g, '')
    .replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;').replace(/'/g, '&apos;')
    .replace(/\n/g, '&#10;').replace(/\t/g, '&#9;');

const NAME = /[A-Za-z_:\u0080-\uffff][\w:.\-\u0080-\uffff]*/y;
const SPACE = /[ \t\r\n]*/y;

/// Reads the text into {children}. Every element knows where it, its attributes and its content are.
GE.parseXml = function (text) {
    let pos = text.charCodeAt(0) === 0xFEFF ? 1 : 0;
    const fail = (message, at = pos) => {
        throw new Error(GE.t('{0} (řádek {1})', message, text.slice(0, at).split('\n').length));
    };
    const match = re => { re.lastIndex = pos; const m = re.exec(text); if (m) pos = re.lastIndex; return m ? m[0] : ''; };
    const skipTo = (end, what) => {
        const at = text.indexOf(end, pos);
        if (at < 0) fail(GE.t('{0} nemá konec', what));
        pos = at + end.length;
    };
    const top = {name: '', children: [], attrs: []};
    const open = [top];
    while (pos < text.length) {
        const parent = open[open.length - 1];
        const start = pos;
        if (text[pos] !== '<') {
            const next = text.indexOf('<', pos);
            pos = next < 0 ? text.length : next;
            if (parent === top && text.slice(start, pos).trim()) fail(GE.t('Text mimo značky'), start);
            continue;
        }
        if (text.startsWith('<!--', pos)) { skipTo('-->', GE.t('Komentář')); continue; }
        if (text.startsWith('<![CDATA[', pos)) { skipTo(']]>', GE.t('Blok CDATA')); continue; }
        if (text.startsWith('<?', pos)) { skipTo('?>', GE.t('Hlavička XML')); continue; }
        if (text.startsWith('<!', pos)) { skipTo('>', GE.t('Značka <!')); continue; }
        if (text.startsWith('</', pos)) {
            pos += 2;
            const name = match(NAME);
            match(SPACE);
            if (text[pos] !== '>') fail(GE.t('Uzavírací značka nemá konec'));
            ++pos;
            if (open.length < 2 || parent.name !== name) fail(GE.t('Značka </{0}> nepatří k žádné otevřené', name), start);
            parent.closeStart = start;
            parent.end = pos;
            open.pop();
            continue;
        }
        ++pos;
        const el = {name: match(NAME), start, attrs: [], children: [], parent};
        if (!el.name) fail(GE.t('Za znakem < chybí název značky'), start);
        el.nameEnd = pos;
        for (;;) {
            const before = pos;
            match(SPACE);
            if (text[pos] === '>') { el.tail = before; el.openEnd = ++pos; open.push(el); break; }
            if (text.startsWith('/>', pos)) { el.tail = before; pos += 2; el.openEnd = el.end = pos; el.empty = true; break; }
            const at = pos, name = match(NAME);
            if (!name) fail(pos >= text.length ? GE.t('Značka <{0}> nemá konec', el.name) : GE.t('Nečitelný atribut ve značce <{0}>', el.name));
            if (el.attrs.some(a => a.name === name)) fail(GE.t('Značka <{0}> má atribut {1} dvakrát', el.name, name), at);
            match(SPACE);
            if (text[pos] !== '=') fail(GE.t('Za atributem {0} chybí rovnítko', name));
            ++pos;
            match(SPACE);
            const quote = text[pos];
            if (quote !== '"' && quote !== "'") fail(GE.t('Hodnota atributu {0} není v uvozovkách', name));
            const from = ++pos, to = text.indexOf(quote, pos);
            if (to < 0) fail(GE.t('Hodnota atributu {0} nemá konec', name), at);
            pos = to + 1;
            el.attrs.push({name, value: GE.unescape(text.slice(from, to)), before, nameStart: at, from, to, end: pos});
        }
        parent.children.push(el);
    }
    if (open.length > 1) fail(GE.t('Značka <{0}> není uzavřená', open[open.length - 1].name), open[open.length - 1].start);
    return top;
};

// ------------------------------------------------------------------------------------------------- one girl as text
const parsed = new Map();
/// The element of a girl. The text of a girl never changes, so the result can be kept.
GE.el = function (src) {
    let el = parsed.get(src);
    if (!el) {
        el = GE.parseXml(src).children[0];
        if (parsed.size > 4000) parsed.clear();
        parsed.set(src, el);
    }
    return el;
};
const attrOf = (el, name) => el.attrs.find(a => a.name === name);
GE.valueOf = (el, name) => { const a = attrOf(el, name); return a ? a.value : null; };
GE.attr = (src, name) => GE.valueOf(GE.el(src), name);
const splice = (src, from, to, text) => src.slice(0, from) + text + src.slice(to);
const eolOf = src => src.includes('\r\n') ? '\r\n' : '\n';

function setOn(src, el, name, value) {
    const attr = attrOf(el, name);
    if (value === null || value === undefined) return attr ? splice(src, attr.before, attr.end, '') : src;
    value = String(value);
    if (attr) return attr.value === value ? src : splice(src, attr.from, attr.to, GE.escape(value));
    const last = el.attrs[el.attrs.length - 1];
    const space = last ? src.slice(last.before, last.nameStart) || ' ' : ' ';
    const at = last ? last.end : el.nameEnd;
    return splice(src, at, at, space + name + '="' + GE.escape(value) + '"');
}
GE.setAttr = (src, name, value) => setOn(src, GE.el(src), name, value);
/// Changes attributes of the child with this number.
GE.setChild = function (src, index, values) {
    for (const name of Object.keys(values)) src = setOn(src, GE.el(src).children[index], name, values[name]);
    return src;
};
GE.addChild = function (src, tag, values) {
    let el = GE.el(src);
    if (el.empty) {
        const at = src.lastIndexOf('/>');
        const lead = /[ \t]*$/.exec(src.slice(0, at))[0];
        src = src.slice(0, at - lead.length) + '>' + eolOf(src) + '\t</' + el.name + '>';
        el = GE.el(src);
    }
    const same = el.children.filter(c => c.name === tag).pop();
    const last = same || el.children[el.children.length - 1];
    const text = '<' + tag + Object.keys(values).map(k => ' ' + k + '="' + GE.escape(values[k]) + '"').join('') + ' />';
    if (last) {
        const space = /\s*$/.exec(src.slice(0, last.start))[0];
        return splice(src, last.end, last.end, (space || eolOf(src) + '\t\t') + text);
    }
    return splice(src, el.openEnd, el.openEnd, eolOf(src) + '\t\t' + text);
};
GE.removeChild = function (src, index) {
    const child = GE.el(src).children[index];
    const space = /\s*$/.exec(src.slice(0, child.start))[0];
    return splice(src, child.start - space.length, child.end, '');
};

// ------------------------------------------------------------------------------------------------- a file
let nextId = 1;
GE.newId = () => nextId++;
/// The folders of the girls that config.xml names, split like the game does it on Windows. Empty: it uses Resources/Characters.
GE.characterFolders = function (text) {
    let value = '';
    try {
        const top = GE.parseXml(text).children[0];
        for (const e of top.children) if (e.name === 'Entry' && GE.valueOf(e, 'Key') === 'folders.characters') value = GE.valueOf(e, 'Value') || '';
    } catch (e) { return []; }                                      // the game uses its defaults then, too
    return value.split(';').filter(Boolean);
};
/// The way from the folder of the game to `path` as a list of names, or null if it leads out of it.
/// home: where the folder of the game is on the disk, if that is known
GE.insideGame = function (path, home) {
    const parts = p => p.replace(/\\/g, '/').split('/').filter(x => x && x !== '.');
    const fromTop = /^([a-z]:|[\\/])/i.test(path), base = home ? parts(home) : ['?'];
    if (fromTop && !home) return null;
    const full = fromTop ? [] : base.slice();
    for (const x of parts(path)) { if (x !== '..') full.push(x); else full.pop(); }
    const same = (a, b) => a === b || /^[a-z]:/i.test(home || '') && b !== undefined && lower(a) === lower(b);
    return base.every((x, i) => same(x, full[i])) ? full.slice(base.length) : null;
};
/// {kind, version, parts}: a part is either plain text or a girl {id, src}
GE.parseFile = function (text, kind) {
    const top = GE.parseXml(text);
    const rootEl = top.children[0];
    if (!rootEl) throw new Error(GE.t('V souboru není žádná značka'));
    let version = 0;
    if (kind === 'random') {
        const v = GE.valueOf(rootEl, 'Version');
        version = v === null ? 0 : GE.int(v) || 0;
        if (version !== 0 && version !== 1) throw new Error(GE.t('Verzi {0} hra nezná', v));
    }
    const parts = [];
    let at = 0;
    for (const el of rootEl.children) {
        if (kind === 'unique' && el.name !== 'Girl') continue;
        parts.push(text.slice(at, el.start), {id: GE.newId(), src: text.slice(el.start, el.end)});
        at = el.end;
    }
    parts.push(text.slice(at));
    return {kind, version, parts};
};
GE.fileText = parts => parts.map(p => typeof p === 'string' ? p : p.src).join('');
GE.girlsOf = parts => parts.filter(p => typeof p !== 'string');
GE.emptyFile = (kind, version) => ['<?xml version="1.0" encoding="utf-8"?>\n<Girls' + (version ? ' Version="' + version + '"' : '') + '>\n</Girls>\n'];
GE.insertGirl = function (parts, girl, afterId) {
    parts = parts.slice();
    const eol = eolOf(GE.fileText(parts));
    const src = girl.src.replace(/\r\n|\n/g, eol);
    girl = {id: girl.id, src};
    const after = afterId ? parts.findIndex(p => p.id === afterId) : -1;
    if (after >= 0) { parts.splice(after + 1, 0, eol + '\t', girl); return parts; }
    const last = parts.length - 1;
    let tail = parts[last];
    let close = tail.lastIndexOf('</');
    if (close < 0) {                                    // <Girls />
        const at = tail.lastIndexOf('/>');
        const name = /<([\w:.\-]+)[^<]*$/.exec(tail.slice(0, at))[1];
        tail = tail.slice(0, at).replace(/\s+$/, '') + '>' + eol + '</' + name + '>' + tail.slice(at + 2);
        close = tail.lastIndexOf('</');
    }
    const space = /\s*$/.exec(tail.slice(0, close))[0];
    parts.splice(last, 1, tail.slice(0, close - space.length) + eol + '\t', girl, (space || eol) + tail.slice(close));
    return parts;
};
GE.removeGirl = function (parts, id) {
    parts = parts.slice();
    const at = parts.findIndex(p => p.id === id);
    parts.splice(at, 1);
    if (typeof parts[at - 1] === 'string') parts[at - 1] = parts[at - 1].replace(/\s+$/, '');
    // two pieces of text in a row are one
    if (typeof parts[at - 1] === 'string' && typeof parts[at] === 'string') parts.splice(at - 1, 2, parts[at - 1] + parts[at]);
    return parts;
};

// ------------------------------------------------------------------------------------------------- the data of the game
/// A number as tinyxml2 reads it: the digits at the start. Without them the value is not read at all.
GE.int = function (text) {
    if (text === null || text === undefined) return null;
    const m = /^\s*([+-]?\d+)/.exec(text);
    return m ? parseInt(m[1], 10) : null;
};
const lower = s => s.toLowerCase();
GE.MIN_AGE = 18;
GE.HIGH_AGE = 30;         // above it there is a warning, nothing more
GE.RETIRED = ['lolita'];
GE.MISSPELLED = {'Dependant': 'Dependent', 'Incorporial': 'Incorporeal'};
GE.OBSOLETE = ['House', 'PCHate', 'NPCLove'];
GE.STATUS = labels([
    {id: '', cs: 'Ve městě'},
    {id: 'Arena', cs: 'Aréna', old: 'Arena'}, {id: 'Catacombs', cs: 'Katakomby', old: 'Catacombs'},
    {id: 'Slave', cs: 'Trh s otroky', old: 'Slave'}, {id: 'Is Daughter', cs: 'Tvoje dcera', old: 'IsDaughter'}]);
GE.PLACES = labels([{id: 'Catacomb', cs: 'Katakomby', reason: 'Catacombs'}, {id: 'Arena', cs: 'Aréna', reason: 'Arena'},
    {id: 'YourDaughter', cs: 'Tvoje dcera', reason: 'PlayerDaughter'}]);

GE.setData = function (data) {
    const D = GE.D = data;
    D.statNames = D.stats.map(s => s.name);
    D.skillNames = D.skills.map(s => s.name);
    D.limits = {};
    D.isStat = {};
    for (const s of D.stats) { D.limits[s.name] = s; D.isStat[s.name] = true; }
    for (const s of D.skills) D.limits[s.name] = s;
    D.statLookup = {};
    for (const s of D.stats) { D.statLookup[lower(s.name)] = s.name; D.statLookup[lower(s.short)] = s.name; }
    D.skillLookup = {};
    for (const s of D.skills) D.skillLookup[lower(s.name)] = s.name;
    D.traitLookup = new Map(D.traits.map(t => [lower(t.name), t]));
    D.itemLookup = new Map(D.items.map(i => [i[0], i]));
    D.firstNames = D.first.split(' ');
    D.lastNames = D.last.split(' ');
    D.starNames = new Set(D.girls.starNames);
};
GE.trait = name => GE.D.traitLookup.get(lower(name || ''));
/// The trait the game takes for this name; undefined if it skips it
GE.traitAs = (name, dependantToo = true) =>
    name === 'Dependant' && !dependantToo ? undefined : GE.trait(GE.MISSPELLED[name] || name);
GE.excludes = (a, b) => a.ex.some(x => lower(x) === lower(b.name));
GE.conflict = (a, b) => GE.excludes(a, b) || GE.excludes(b, a);
GE.clamp = (name, value) => Math.min(GE.D.limits[name].max, Math.max(GE.D.limits[name].min, value));
GE.lowest = name => name === 'Age' ? GE.MIN_AGE : GE.D.limits[name].min;

/// The range a type gets for what its file does not say (the constructor of sRandomGirl)
GE.defaultRange = function (name) {
    if (!GE.D.isStat[name]) return [0, 30];
    if (name === 'Happiness' || name === 'Health') return [100, 100];
    if (['Tiredness', 'Fame', 'Level', 'Experience', 'PCFear', 'PCLove', 'AskPrice'].includes(name)) return [0, 0];
    if (name === 'Age') return [18, 25];                        // 17 to 25 in the code, and never below 18
    if (['Morality', 'Refinement', 'Dignity', 'Sanity'].includes(name)) return [-10, 10];
    if (name === 'Lactation') return [-20, 20];
    return [30, 60];
};

const yes = value => value === 'Yes' || value === '1';
const views = new Map();
/// What the game reads from the text of a girl
GE.view = function (src, kind, version) {
    const key = kind + version + src;
    let v = views.get(key);
    if (!v) {
        v = kind === 'unique' ? viewUnique(src) : viewRandom(src, version);
        if (views.size > 4000) views.clear();
        views.set(key, v);
    }
    return v;
};
function common(src) {
    const el = GE.el(src);
    const list = tag => el.children.map((c, index) => ({c, index})).filter(o => o.c.name === tag);
    return {el, list, name: GE.valueOf(el, 'Name'), desc: GE.valueOf(el, 'Desc')};
}
function viewUnique(src) {
    const {el, list, name, desc} = common(src);
    const v = {kind: 'unique', version: 0, name: name || '', hasName: name !== null, desc: desc || '', values: {}, missing: []};
    for (const s of GE.D.stats.concat(GE.D.skills)) {
        let value = GE.int(GE.valueOf(el, s.name));
        if (value === null && s.name === 'Experience') value = GE.int(GE.valueOf(el, 'Exp'));
        if (value === null) v.missing.push(s.name);
        v.values[s.name] = value === null ? 0 : value;
    }
    v.gold = GE.int(GE.valueOf(el, 'Gold')) || 0;
    v.accomm = GE.int(GE.valueOf(el, 'Accomm'));
    v.first = GE.valueOf(el, 'FirstName') || '';
    v.middle = GE.valueOf(el, 'MiddleName') || '';
    v.surname = GE.valueOf(el, 'Surname') || '';
    const words = v.name.split(/\s/);
    v.shown = v.first && v.surname ? [v.first, v.middle, v.surname].filter(Boolean).join(' ') : words.length === 2 || words.length === 3 ? words.join(' ') : v.name;
    v.statuses = GE.STATUS.filter(s => s.id && (GE.valueOf(el, 'Status') === s.id || yes(GE.valueOf(el, s.old)))).map(s => s.id);
    v.badStatus = GE.valueOf(el, 'Status') && !GE.STATUS.some(s => s.id === GE.valueOf(el, 'Status')) ? GE.valueOf(el, 'Status') : null;
    v.status = v.statuses[0] || '';
    v.traits = list('Trait').map(o => ({index: o.index, name: GE.valueOf(o.c, 'Name')}));
    v.items = list('Item').map(o => ({index: o.index, name: GE.valueOf(o.c, 'Name')}));
    v.daughters = list('Canonical_Daughters').map(o => ({index: o.index, name: GE.valueOf(o.c, 'Name')}));
    const virgin = GE.valueOf(el, 'Virgin');
    v.virginAttr = virgin === null ? '' : yes(virgin) ? 'Yes' : virgin === 'No' || virgin === '0' ? 'No' : '';
    v.triggers = [];
    list('Triggers').slice(0, 1).forEach(o => o.c.children.forEach((e, index) => {
        if (e.name === 'Event') v.triggers.push({index, event: GE.valueOf(e, 'Name'), script: GE.valueOf(e, 'Script'), fn: GE.valueOf(e, 'Function')});
    }));
    // the traits as the game settles them: earlier ones come before later ones
    let entries = v.traits.map(t => GE.traitAs(t.name)).filter(Boolean).map(trait => ({trait, inherent: true, active: true}));
    if (v.virginAttr === 'Yes') entries.push({trait: GE.trait('Virgin'), inherent: true, active: true});
    if (v.virginAttr === 'No') entries = entries.filter(e => e.trait.name !== 'Virgin');
    Object.assign(v, GE.settle(entries));
    v.result = GE.withTraits(v.values, v.active);
    const known = new Set([...GE.D.statNames, ...GE.D.skillNames, 'Name', 'Desc', 'Gold', 'Accomm', 'FirstName', 'MiddleName', 'Surname',
        'Virgin', 'Status', 'Exp', ...GE.STATUS.map(s => s.old).filter(Boolean)]);
    v.unknownAttrs = el.attrs.filter(a => !known.has(a.name)).map(a => ({name: a.name, value: a.value, obsolete: GE.OBSOLETE.includes(a.name)}));
    v.unknownTags = el.children.filter(c => !['Trait', 'Item', 'Canonical_Daughters', 'Triggers'].includes(c.name)).map(c => src.slice(c.start, c.end));
    return v;
}
function viewRandom(src, version) {
    const {el, list, name, desc} = common(src);
    const v = {kind: 'random', version, name: name || '', hasName: name !== null, desc: desc === null ? '-' : desc, ranges: {}, missing: [], dup: []};
    v.shown = v.name;
    for (const s of GE.D.stats.concat(GE.D.skills)) v.ranges[s.name] = GE.defaultRange(s.name).slice();
    const seen = new Set();
    v.where = {};
    v.unknownStats = [];
    for (const [tag, lookup] of [['Stat', GE.D.statLookup], ['Skill', GE.D.skillLookup]]) {
        for (const o of list(tag)) {
            const raw = GE.valueOf(o.c, 'Name') || '';
            const id = lookup[lower(raw)];
            if (!id) { v.unknownStats.push({name: raw, tag, obsolete: GE.OBSOLETE.includes(raw), min: GE.valueOf(o.c, 'Min'), max: GE.valueOf(o.c, 'Max')}); continue; }
            const min = GE.int(GE.valueOf(o.c, 'Min')), max = GE.int(GE.valueOf(o.c, 'Max'));
            if (min !== null) v.ranges[id][0] = min;
            if (max !== null) v.ranges[id][1] = max;
            if (seen.has(id)) v.dup.push(id);
            seen.add(id);
            v.where[id] = o.index;
        }
    }
    v.missing = GE.D.stats.concat(GE.D.skills).map(s => s.name).filter(n => !seen.has(n));
    v.gold = [0, 10];
    for (const o of list('Gold')) {
        const min = GE.int(GE.valueOf(o.c, 'Min')), max = GE.int(GE.valueOf(o.c, 'Max'));
        if (min !== null) v.gold[0] = min;
        if (max !== null) v.gold[1] = max;
        v.goldAt = o.index;
    }
    const percent = (el2, attr, fallback) => { const n = parseFloat(GE.valueOf(el2, attr)); return Number.isFinite(n) ? n : fallback; };
    v.traits = list('Trait').map(o => ({index: o.index, name: GE.valueOf(o.c, 'Name'), percent: percent(o.c, 'Percent', 100),
        inherent: version ? percent(o.c, 'Inherent', -1) : -1, dormant: version ? percent(o.c, 'Dormant', -1) : -1}));
    v.items = list('Item').map(o => ({index: o.index, name: GE.valueOf(o.c, 'Name'), percent: percent(o.c, 'Percent', 100)}));
    v.humanAttr = GE.valueOf(el, 'Human');
    v.human = version ? !v.traits.some(t => lower(t.name || '') === 'not human') : yes(v.humanAttr);
    v.weights = {};
    for (const reason of Object.keys(GE.D.texts.cs.spawn)) v.weights[reason] = 0;
    const special = GE.PLACES.map(p => p.reason);
    if (version) {
        v.spawns = list('Spawn').map(o => ({index: o.index, reason: Object.keys(v.weights).find(r => lower(r) === lower(GE.valueOf(o.c, 'Reason') || '')),
            raw: GE.valueOf(o.c, 'Reason'), weight: GE.int(GE.valueOf(o.c, 'Weight')) || 0}));
        for (const s of v.spawns) if (s.reason) v.weights[s.reason] = Math.max(0, s.weight);
        if (!v.spawns.length) for (const r of Object.keys(v.weights)) v.weights[r] = special.includes(r) ? 0 : 1;
        v.places = [];
        v.triggers = list('Trigger').map(o => ({index: o.index, event: GE.valueOf(o.c, 'Name'), script: GE.valueOf(o.c, 'Script'), fn: GE.valueOf(o.c, 'Function')}));
    } else {
        v.places = GE.PLACES.filter(p => yes(GE.valueOf(el, p.id))).map(p => p.id);
        for (const p of GE.PLACES) if (v.places.includes(p.id)) v.weights[p.reason] = 100;
        if (!v.places.length) for (const r of Object.keys(v.weights)) v.weights[r] = special.includes(r) ? 0 : 1;
        v.triggers = [];
    }
    const known = version ? ['Name', 'Desc'] : ['Name', 'Desc', 'Human', 'Catacomb', 'Arena', 'YourDaughter'];
    v.unknownAttrs = el.attrs.filter(a => !known.includes(a.name)).map(a => ({name: a.name, value: a.value}));
    const tags = ['Gold', 'Stat', 'Skill', 'Trait', 'Item'].concat(version ? ['Spawn', 'Trigger'] : []);
    v.unknownTags = el.children.filter(c => !tags.includes(c.name)).map(c => src.slice(c.start, c.end));
    return v;
}

/// Of traits that exclude each other the earlier one counts, permanent ones before inherent ones (settle_starting_traits).
GE.settle = function (entries) {
    const list = [];
    for (const e of entries) {
        const old = list.find(o => o.trait === e.trait && o.inherent === e.inherent);
        if (old) old.active = old.active || e.active; else list.push(Object.assign({}, e));
    }
    const active = [], blocked = [];
    for (const e of list.filter(o => !o.inherent).concat(list.filter(o => o.inherent))) {
        if (!e.active) continue;
        const by = active.find(a => GE.excludes(a, e.trait));
        if (by) blocked.push({trait: e.trait, by}); else if (!active.includes(e.trait)) active.push(e.trait);
    }
    return {active, blocked};
};
/// The values with the effects of the traits, within the limits
GE.withTraits = function (values, traits) {
    const result = {};
    for (const name of Object.keys(values)) {
        let sum = values[name];
        for (const t of traits) sum += effect(t, name);
        result[name] = GE.clamp(name, sum);
    }
    return result;
};
function effect(trait, name) {
    if (!trait.sum) {
        trait.sum = {};
        for (const key of Object.keys(trait.fx)) {
            const id = GE.D.statLookup[lower(key)] || GE.D.skillLookup[lower(key)];
            if (id) trait.sum[id] = (trait.sum[id] || 0) + trait.fx[key];
        }
    }
    return trait.sum[name] || 0;
}
GE.effects = trait => { effect(trait, ''); return trait.sum; };

// ------------------------------------------------------------------------------------------------- chance
/// The same seed gives the same numbers everywhere (cyrb128 and sfc32).
GE.rng = function (seed) {
    let h1 = 1779033703, h2 = 3144134277, h3 = 1013904242, h4 = 2773480762;
    for (const c of String(seed)) {
        const k = c.codePointAt(0);
        h1 = h2 ^ Math.imul(h1 ^ k, 597399067); h2 = h3 ^ Math.imul(h2 ^ k, 2869860233);
        h3 = h4 ^ Math.imul(h3 ^ k, 951274213); h4 = h1 ^ Math.imul(h4 ^ k, 2716044179);
    }
    const next = () => {
        h1 |= 0; h2 |= 0; h3 |= 0; h4 |= 0;
        const t = (h1 + h2 | 0) + h4 | 0;
        h4 = h4 + 1 | 0; h1 = h2 ^ h2 >>> 9; h2 = h3 + (h3 << 3) | 0; h3 = h3 << 21 | h3 >>> 11; h3 = h3 + t | 0;
        return (t >>> 0) / 4294967296;
    };
    for (let i = 0; i < 15; ++i) next();
    const r = {next, int: (a, b) => a + Math.floor(next() * (b - a + 1)), percent: p => next() * 100 < p, pick: list => list[Math.floor(next() * list.length)]};
    r.shuffle = list => { list = list.slice(); for (let i = list.length - 1; i > 0; --i) { const j = r.int(0, i); [list[i], list[j]] = [list[j], list[i]]; } return list; };
    return r;
};

/// One girl of the type, as cRandomGirls::create_from_template rolls her
GE.roll = function (view, rng, addictions = true) {
    const between = range => rng.int(Math.min(range[0], range[1]), Math.max(range[0], range[1]));
    const values = {};
    for (const name of Object.keys(view.ranges)) values[name] = GE.clamp(name, between(view.ranges[name]));
    values.Age = Math.max(GE.MIN_AGE, values.Age);
    const entries = [];
    if (!view.version && !view.human) entries.push({trait: GE.trait('Not Human'), inherent: false, active: true});
    for (const t of view.traits) {
        const trait = GE.traitAs(t.name, !view.version);
        if (!trait || !rng.percent(t.percent)) continue;
        const inherent = rng.percent(t.inherent < 0 ? trait.inh : t.inherent);
        entries.push({trait, inherent, active: !(inherent && rng.percent(t.dormant < 0 ? trait.dor : t.dormant))});
    }
    let traits = GE.settle(entries).active;
    const gain = name => { const t = GE.trait(name); traits = traits.filter(o => !GE.excludes(t, o) && o !== t).concat(t); };
    if (addictions) {
        if (rng.percent(5)) gain('Former Addict');
        else for (const [name, chance] of [['Smoker', 5], ['Alcoholic', 4], ['Fairy Dust Addict', 2], ['Shroud Addict', 1], ['Viras Blood Addict', 0.5]])
            if (rng.percent(chance)) gain(name);
    }
    const first = rng.pick(GE.D.firstNames), last = rng.percent(90) ? rng.pick(GE.D.lastNames) : '';
    return {first, last, name: first + (last ? ' ' + last : ''), gold: between(view.gold), values, traits,
        items: view.items.filter(i => GE.D.itemLookup.has(i.name) && rng.percent(i.percent)).map(i => i.name), result: GE.withTraits(values, traits)};
};

// ------------------------------------------------------------------------------------------------- writing a girl
const SHOWN_FIRST = ['Age', 'Level', 'Experience', 'Health', 'Happiness', 'Tiredness'];
GE.ORDER = null;
const order = () => GE.ORDER || (GE.ORDER = SHOWN_FIRST.concat(GE.D.statNames.filter(n => !SHOWN_FIRST.includes(n)), GE.D.skillNames));
/// {name, first, middle, surname, desc, status, virgin, gold, values, traits: [name], items: [name]}
GE.writeUnique = function (g) {
    const attrs = [['Name', g.name], ['FirstName', g.first], ['MiddleName', g.middle], ['Surname', g.surname], ['Desc', g.desc || '-'],
        ['Status', g.status], ['Virgin', g.virgin], ['Gold', g.gold || 0]].filter(a => a[1] !== undefined && a[1] !== '' && a[1] !== null);
    for (const name of order()) attrs.push([name, g.values[name]]);
    const child = (tag, name) => '\n\t\t<' + tag + ' Name="' + GE.escape(name) + '" />';
    return '<Girl' + attrs.map(a => '\n\t\t' + a[0] + '="' + GE.escape(a[1]) + '"').join('') + '>' +
        (g.traits || []).map(t => child('Trait', t)).join('') + (g.items || []).map(t => child('Item', t)).join('') + '\n\t</Girl>';
};
/// {name, desc, human, places: [], gold: [min, max], ranges, traits: [{name, percent}], items: [{name, percent}]}
GE.writeRandom = function (g) {
    const flag = on => on ? 'Yes' : 'No';
    const has = p => (g.places || []).includes(p);
    const range = (tag, name, r) => '\n\t\t<' + tag + (name ? ' Name="' + name + '"' : '') + ' Min="' + r[0] + '" Max="' + r[1] + '" />';
    const chance = (tag, t) => '\n\t\t<' + tag + ' Name="' + GE.escape(t.name) + '" Percent="' + t.percent + '" />';
    return '<Girl\n\t\tName="' + GE.escape(g.name) + '"\n\t\tDesc="' + GE.escape(g.desc || '-') + '"\n\t\tHuman="' + flag(g.human) + '"\n\t\tCatacomb="' +
        flag(has('Catacomb')) + '"\n\t\tArena="' + flag(has('Arena')) + '"\n\t\tYourDaughter="' + flag(has('YourDaughter')) + '">' +
        range('Gold', '', g.gold) + GE.D.statNames.map(n => range('Stat', n, g.ranges[n])).join('') +
        GE.D.skillNames.map(n => range('Skill', n, g.ranges[n])).join('') + (g.traits || []).map(t => chance('Trait', t)).join('') +
        (g.items || []).map(t => chance('Item', t)).join('') + '\n\t</Girl>';
};
GE.plainValues = function () {
    const values = {};
    for (const s of GE.D.stats) values[s.name] = s.min < 0 ? 0 : 40;
    for (const s of GE.D.skills) values[s.name] = 0;
    return Object.assign(values, {Age: 21, Health: 100, Happiness: 100, Tiredness: 0, Fame: 0, Level: 0, AskPrice: 0, Experience: 0, Lust: 0, Mana: 20});
};
GE.newUnique = name => GE.writeUnique({name, values: GE.plainValues(), traits: []});
GE.newRandom = function (name) {
    const ranges = {};
    for (const n of GE.D.statNames.concat(GE.D.skillNames)) ranges[n] = GE.defaultRange(n);
    return GE.writeRandom({name, human: true, gold: [0, 10], ranges, traits: []});
};

/// The same type for a file of version 1
GE.toVersion1 = function (src) {
    const v = GE.view(src, 'random', 0);
    for (const name of ['Human', 'Catacomb', 'Arena', 'YourDaughter']) src = GE.setAttr(src, name, null);
    if (!v.human && !v.traits.some(t => lower(t.name || '') === 'not human')) src = GE.addChild(src, 'Trait', {Name: 'Not Human', Percent: 100, Inherent: 0, Dormant: 0});
    for (const t of GE.view(src, 'random', 0).traits) if (t.name === 'Dependant') src = GE.setChild(src, t.index, {Name: 'Dependent'});
    for (const r of Object.keys(v.weights)) src = GE.addChild(src, 'Spawn', {Reason: r, Weight: v.weights[r]});
    return src;
};

/// A unique girl as a type: her values with a spread, her traits with a chance
GE.toRandom = function (src, spread, percent) {
    const v = GE.view(src, 'unique', 0), ranges = {};
    const fixed = ['Health', 'Happiness', 'Tiredness', 'Fame', 'Level', 'AskPrice', 'Experience', 'PCFear', 'PCLove'];
    for (const n of Object.keys(v.values)) {
        const d = fixed.includes(n) ? 0 : spread, x = GE.clamp(n, v.values[n]);
        ranges[n] = [Math.max(GE.lowest(n), x - d), Math.max(GE.lowest(n), GE.clamp(n, x + d))];
    }
    if (ranges.Health[1] <= 0) ranges.Health = [100, 100];
    const notHuman = v.active.some(t => t.name === 'Not Human');
    const place = {Arena: 'Arena', Catacombs: 'Catacomb', 'Is Daughter': 'YourDaughter'}[v.status];
    return GE.writeRandom({name: v.name, desc: v.desc, human: !notHuman, places: place ? [place] : [], gold: [v.gold, v.gold], ranges,
        traits: v.active.filter(t => t.name !== 'Not Human').map(t => ({name: t.name, percent: t.file === 'Species' ? 100 : percent})),
        items: v.items.filter(i => i.name).map(i => ({name: i.name, percent}))});
};
/// One girl of the type as a unique girl
GE.toUnique = function (src, version, rng, taken) {
    const v = GE.view(src, 'random', version);
    let g;
    for (let i = 0; i < 200; ++i) {
        g = GE.roll(v, rng, false);
        if (!g.last) { g.last = rng.pick(GE.D.lastNames); g.name = g.first + ' ' + g.last; }
        if (!taken.has(lower(g.name))) break;
    }
    const status = {Arena: 'Arena', Catacomb: 'Catacombs', YourDaughter: 'Is Daughter'}[v.places[0]] || '';
    return GE.writeUnique({name: g.name, first: g.first, surname: g.last, desc: v.desc, status, gold: g.gold, values: g.values, traits: g.traits.map(t => t.name), items: g.items});
};

// ------------------------------------------------------------------------------------------------- changes
GE.setValue = function (src, name, value) {
    if (name === 'Experience' && GE.attr(src, 'Experience') === null && GE.attr(src, 'Exp') !== null) return GE.setAttr(src, 'Exp', value);
    return GE.setAttr(src, name, value);
};
GE.setRange = function (src, version, name, range) {
    const v = GE.view(src, 'random', version);
    if (name === 'Gold') return v.goldAt === undefined ? GE.addChild(src, 'Gold', {Min: range[0], Max: range[1]}) : GE.setChild(src, v.goldAt, {Min: range[0], Max: range[1]});
    if (v.where[name] !== undefined) return GE.setChild(src, v.where[name], {Min: range[0], Max: range[1]});
    return GE.addChild(src, GE.D.isStat[name] ? 'Stat' : 'Skill', {Name: name, Min: range[0], Max: range[1]});
};
GE.setStatus = function (src, status) {
    for (const s of GE.STATUS) if (s.old) src = GE.setAttr(src, s.old, null);
    return GE.setAttr(src, 'Status', status || null);
};
GE.setPlace = function (src, id, on) { return GE.setAttr(src, id, on ? 'Yes' : 'No'); };
GE.setWeight = function (src, reason, weight) {
    const v = GE.view(src, 'random', 1);
    if (!v.spawns.length) for (const r of Object.keys(v.weights)) src = GE.addChild(src, 'Spawn', {Reason: r, Weight: v.weights[r]});
    const all = GE.view(src, 'random', 1).spawns.filter(s => s.reason === reason);
    return all.length ? GE.setChild(src, all[all.length - 1].index, {Weight: weight}) : GE.addChild(src, 'Spawn', {Reason: reason, Weight: weight});
};
GE.setTrigger = function (src, index, values) {     // of a unique girl; index -1 adds one, values null removes it
    const at = GE.el(src).children.findIndex(c => c.name === 'Triggers');
    if (at < 0) {
        src = GE.addChild(src, 'Triggers', {});
        return GE.setTrigger(src, index, values);
    }
    const box = GE.el(src).children[at];
    let inner = src.slice(box.start, box.end);
    if (index < 0) inner = GE.addChild(inner, 'Event', values);
    else inner = values ? GE.setChild(inner, index, values) : GE.removeChild(inner, index);
    return splice(src, box.start, box.end, inner);
};
GE.rename = function (src, kind, name) {
    src = GE.setAttr(src, 'Name', name);
    if (kind === 'unique' && (GE.attr(src, 'FirstName') || GE.attr(src, 'Surname'))) {
        const words = name.trim().split(/\s+/);
        src = GE.setAttr(src, 'FirstName', words[0]);
        src = GE.setAttr(src, 'Surname', words.length > 1 ? words[words.length - 1] : null);
        src = GE.setAttr(src, 'MiddleName', words.length > 2 ? words.slice(1, -1).join(' ') : null);
    }
    return src;
};
GE.freeName = function (name, taken) {
    if (!taken.has(lower(name))) return name;
    for (let i = 2; ; ++i) if (!taken.has(lower(name + ' ' + i))) return name + ' ' + i;
};

// ------------------------------------------------------------------------------------------------- checks
GE.nameProblem = function (name, isFile = false) {
    const what = isFile ? GE.t('Název souboru') : GE.t('Toto jméno');
    if (!name.trim()) return isFile ? GE.t('Název souboru chybí.') : GE.t('Jméno chybí.');
    const bad = /[<>:"\/\\|?*\u0000-\u001f]/.exec(name);
    if (bad) return GE.t('{0} obsahuje znak {1}, který Windows v názvu složky nedovolí.', what, bad[0] < ' ' ? GE.t('nového řádku') : bad[0]);
    if (/^[ ]|[ .]$/.test(name)) return GE.t('{0} nesmí začínat mezerou ani končit mezerou nebo tečkou. Windows takovou složku nevytvoří.', what);
    if (/^(con|prn|aux|nul|com\d|lpt\d)(\.|$)/i.test(name)) return GE.t('{0} {1} si vyhrazují Windows, taková složka nejde vytvořit.', what, name);
    return null;
};
/// The name in English letters, or null if that can not be done
GE.plainName = function (name) {
    const other = {ß: 'ss', æ: 'ae', Æ: 'Ae', œ: 'oe', Œ: 'Oe', ø: 'o', Ø: 'O', ł: 'l', Ł: 'L', đ: 'd', Đ: 'D', ı: 'i', '’': "'"};
    const plain = name.normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/[^\x20-\x7e]/g, c => other[c] || c);
    return /[^\x20-\x7e]/.test(plain) || GE.nameProblem(plain) ? null : plain;
};
/// The girl is shown under the same name as in the view v, although her Name is another one now
GE.keepShownName = function (src, v) {
    const words = v.name.split(/\s+/).filter(Boolean);
    if ((v.first && v.surname) || words.length < 2 || words.length > 3) return src;     // the parts are there, or one word can only be the Name
    src = GE.setAttr(src, 'FirstName', words[0]);
    if (words.length === 3) src = GE.setAttr(src, 'MiddleName', words[1]);
    return GE.setAttr(src, 'Surname', words[words.length - 1]);
};
/// [{level: 'error' | 'warn' | 'info', tab, field, text, fix: {label, apply(src)}}]
/// context: {names: Map of the names in use, alone: she is the only one in her file, so the image folder has the name of the file}
GE.check = function (src, kind, version, context = {}) {
    const v = GE.view(src, kind, version), out = [];
    const add = (level, tab, field, text, label, apply) => out.push({level, tab, field, text, fix: apply ? {label, apply} : null});
    const bad = GE.nameProblem(v.name);
    if (bad) add('error', 'base', 'Name', bad);
    else if (!context.alone && /[^\x20-\x7e]/.test(v.name)) {
        // the game opens folders by the narrow functions of Windows, so it does not find one with such letters; on the screen they are fine
        const plain = GE.plainName(v.name), text = GE.t('V souboru jich je víc, takže se složka s obrázky jmenuje podle tohoto jména, a hra ve Windows ji s jinými než anglickými písmeny nenajde.');
        if (!plain) add('warn', 'base', 'Name', text);
        else {
            const apply = s => GE.keepShownName(GE.setAttr(s, 'Name', plain), v), keeps = kind === 'unique' && GE.view(apply(src), kind, version).shown === v.shown;
            add('warn', 'base', 'Name', text + (keeps ? ' ' + GE.t('Po opravě se ve hře dál ukáže {0}, jen složka se bude jmenovat {1}.', v.shown, plain) : ''), GE.t('Změnit na {0}', plain), kind === 'unique' ? apply : s => GE.setAttr(s, 'Name', plain));
        }
    }
    if (!context.alone && context.names && context.names.get(lower(v.name)) > 1) add('warn', 'base', 'Name', GE.t('Jméno {0} už má jiná dívka. Obě by sdílely složku s obrázky.', v.name));
    const named = tag => (tag === 'Trait' ? v.traits : v.items);
    if (kind === 'unique') {
        if (!v.missing.includes('Age') && v.values.Age < GE.MIN_AGE)
            add('error', 'stats', 'Age', GE.t('Věk {0} je pod 18. Všechny dívky jsou dospělé.', v.values.Age), GE.t('Zvednout na 18'), s => GE.setAttr(s, 'Age', GE.MIN_AGE));
        if (v.values.Age > GE.HIGH_AGE) add('warn', 'stats', 'Age', GE.t('Věk {0} je nad {1}.', v.values.Age, GE.HIGH_AGE), GE.t('Snížit na {0}', GE.HIGH_AGE), s => GE.setAttr(s, 'Age', GE.HIGH_AGE));
        if (v.missing.includes('Age')) add('warn', 'stats', 'Age', GE.t('Věk chybí, hra dosadí 18.'), GE.t('Doplnit 18'), s => GE.setAttr(s, 'Age', GE.MIN_AGE));
        if (v.values.Health <= 0) add('error', 'stats', 'Health', GE.t('{0}, dívka se načte mrtvá.', v.missing.includes('Health') ? GE.t('Zdraví chybí') : GE.t('Zdraví je 0')), GE.t('Nastavit 100'), s => GE.setAttr(s, 'Health', 100));
        const rest = v.missing.filter(n => GE.D.isStat[n] && n !== 'Age' && n !== 'Health');
        if (rest.length) add('info', 'stats', rest[0], GE.t('V souboru chybí {0}. Hra za ně dosadí 0.', rest.join(', ')), GE.t('Zapsat nuly'), s => rest.reduce((x, n) => GE.setValue(x, n, 0), s));
        if (v.statuses.length > 1) add('error', 'base', 'Status', GE.t('Dívka má víc stavů najednou ({0}). Hra ji pak nikde neukáže.', v.statuses.join(', ')), GE.t('Nechat jen {0}', v.status), s => GE.setStatus(s, v.status));
        if (v.badStatus) add('warn', 'base', 'Status', GE.t('Stav {0} hra nezná a dívka se objeví ve městě.', v.badStatus), GE.t('Odebrat stav'), s => GE.setStatus(s, v.status));
        for (const n of Object.keys(v.values)) {
            const raw = GE.attr(src, n), l = GE.D.limits[n];
            if (raw !== null && !/^\s*[+-]?\d+\s*$/.test(raw)) add('warn', GE.D.isStat[n] ? 'stats' : 'skills', n, GE.t('{0} má hodnotu „{1}“, hra přečte {2}.', n, raw, v.values[n]), GE.t('Zapsat {0}', v.values[n]), s => GE.setAttr(s, n, v.values[n]));
            if ((v.values[n] < l.min || v.values[n] > l.max) && n !== 'Age')
                add('warn', GE.D.isStat[n] ? 'stats' : 'skills', n, GE.t('{0} {1} je mimo limit {2} až {3}.', n, v.values[n], l.min, l.max), GE.t('Upravit na {0}', GE.clamp(n, v.values[n])), s => GE.setValue(s, n, GE.clamp(n, v.values[n])));
        }
        if (!!v.first !== !!v.surname) add('warn', 'base', 'FirstName', GE.t('Křestní jméno a příjmení platí jen společně. Hra teď použije {0}.', v.shown));
        for (const o of v.traits) if (o.name === null) add('error', 'traits', null, GE.t('Jedna vlastnost nemá název a hra kvůli ní celou dívku nenačte.'), GE.t('Odebrat ji'), s => GE.removeChild(s, o.index));
        for (const o of v.items) if (o.name === null) add('error', 'items', null, GE.t('Jeden předmět nemá název a hra kvůli němu celou dívku nenačte.'), GE.t('Odebrat ho'), s => GE.removeChild(s, o.index));
        for (const o of v.daughters) if (o.name === null) add('error', 'more', null, GE.t('Jedna dcera (Canonical_Daughters) nemá jméno a hra kvůli ní celou dívku nenačte.'), GE.t('Odebrat ji'), s => GE.removeChild(s, o.index));
        for (const t of v.triggers) {
            if (t.event === null || t.script === null || t.fn === null) add('warn', 'more', null, GE.t('Události chybí název, skript nebo funkce. Hra ji přeskočí.'));
            else if (!t.event || !t.fn) add('error', 'more', null, GE.t('Událost má prázdný název nebo funkci a hra by kvůli ní dívku nenačetla. Doplň je, nebo událost odeber.'));
            else if (!/.\.lua$/.test(t.script)) add('error', 'more', null, GE.t('Událost {0} odkazuje na skript {1}. Hra čte jen soubory .lua a dívku by nenačetla.', t.event, t.script));
        }
        for (const b of v.blocked) add('warn', 'traits', b.trait.name, GE.t('{0} se vylučuje s {1}. Platit bude jen {2}.', b.trait.name, b.by.name, b.by.name), GE.t('Odebrat {0}', b.trait.name), s => GE.removeTraits(s, kind, version, b.trait.name));
    } else {
        for (const n of Object.keys(v.ranges).concat('Gold')) {
            const [a, b] = n === 'Gold' ? v.gold : v.ranges[n];
            const tab = n === 'Gold' ? 'base' : GE.D.isStat[n] ? 'stats' : 'skills', cs = n === 'Gold' ? GE.t('Peníze') : n;
            const set = r => s => GE.setRange(s, version, n, r);
            if (n === 'Age' && (a < GE.MIN_AGE || b < GE.MIN_AGE)) {
                add('error', tab, n, GE.t('Věk {0} až {1} sahá pod 18. Všechny dívky jsou dospělé.', a, b), GE.t('Zvednout na 18'), set([a, b].map(x => Math.max(x, GE.MIN_AGE)).sort((x, y) => x - y)));
                continue;
            }
            if (a > b) { add('error', tab, n, GE.t('{0}: Min {1} je větší než Max {2}. Hra by je prohodila, starší sestavení losovalo 0 až 100.', cs, a, b), GE.t('Prohodit'), set([b, a])); continue; }
            if (n === 'Gold') continue;
            if (n === 'Age' && b > GE.HIGH_AGE) {
                add('warn', tab, n, GE.t('Věk {0} až {1} sahá nad {2}.', a, b, GE.HIGH_AGE), GE.t('Snížit na {0}', GE.HIGH_AGE), set([Math.min(a, GE.HIGH_AGE), GE.HIGH_AGE]));
                continue;
            }
            const l = GE.D.limits[n];
            if (a < l.min || b > l.max) add('warn', tab, n, GE.t('{0} {1} až {2} přesahuje limit {3} až {4}.', n, a, b, l.min, l.max), GE.t('Oříznout'), set([GE.clamp(n, a), GE.clamp(n, b)]));
        }
        if (v.ranges.Health[0] <= 0) add(v.ranges.Health[1] <= 0 ? 'error' : 'warn', 'stats', 'Health', GE.t('Zdraví může vyjít 0 a taková dívka by byla mrtvá.'), GE.t('Nastavit 100'), s => GE.setRange(s, version, 'Health', [100, 100]));
        const rest = v.missing.filter(n => GE.D.isStat[n]);
        if (v.missing.length) add('info', rest.length ? 'stats' : 'skills', v.missing[0], GE.t('V souboru chybí {0} hodnot ({1}{2}). Hra použije výchozí rozsahy.', v.missing.length, v.missing.slice(0, 4).join(', '), v.missing.length > 4 ? '…' : ''), GE.t('Zapsat výchozí'),
            s => v.missing.reduce((x, n) => GE.setRange(x, version, n, v.ranges[n]), s));
        for (const n of new Set(v.dup)) add('warn', GE.D.isStat[n] ? 'stats' : 'skills', n, GE.t('{0} je v souboru dvakrát, platí poslední.', n));
        for (const u of v.unknownStats) if (!u.obsolete || version) add('warn', 'more', null, GE.t('{0}{1} hra nezná a přeskočí ji.', u.tag === 'Stat' ? GE.t('Statistiku ') : GE.t('Dovednost '), u.name || GE.t('bez názvu')));
        if (!version && v.humanAttr === null) add('info', 'base', 'Human', GE.t('Není uvedeno, zda je člověk. Hra ji proto bere jako Not Human.'), GE.t('Je člověk'), s => GE.setAttr(s, 'Human', 'Yes'));
        if (GE.el(src).name !== 'Girl') add('warn', 'more', null, GE.t('Značka <{0}> není <Girl>, hra ji přesto načte jako typ.', GE.el(src).name));
        if (version) {
            for (const a of ['Human', 'Catacomb', 'Arena', 'YourDaughter']) if (GE.attr(src, a) !== null) add('warn', 'more', null, GE.t('Atribut {0} hra v souboru verze 1 nečte.', a), GE.t('Odebrat'), s => GE.setAttr(s, a, null));
            for (const s of v.spawns) if (!s.reason) add('warn', 'base', null, GE.t('Místo výskytu {0} hra nezná.', s.raw || GE.t('bez názvu')), GE.t('Odebrat'), x => GE.removeChild(x, s.index));
            if (Object.values(v.weights).every(w => w === 0)) add('warn', 'base', null, GE.t('Všechny váhy jsou 0, typ se nikde neobjeví.'));
            for (const t of v.triggers) if (!t.event || !t.fn || !/.\.lua$/.test(t.script || '')) add('error', 'more', null, GE.t('Událost musí mít název, skript .lua i funkci, jinak losování dívky selže.'), GE.t('Odebrat ji'), x => GE.removeChild(x, t.index));
        }
        for (const t of v.traits.concat(v.items)) if (t.percent < 0 || t.percent > 100) add('warn', v.traits.includes(t) ? 'traits' : 'items', t.name, GE.t('{0} má pravděpodobnost {1} %.', t.name, t.percent), GE.t('Upravit'), s => GE.setChild(s, t.index, {Percent: Math.min(100, Math.max(0, t.percent))}));
        for (const tag of ['Trait', 'Item']) for (const o of named(tag)) if (o.name === null) add('warn', tag === 'Trait' ? 'traits' : 'items', null, GE.t('Jedna položka nemá název a hra ji přeskočí.'), GE.t('Odebrat ji'), s => GE.removeChild(s, o.index));
        const list = v.traits.map(t => GE.traitAs(t.name, !version)).filter(Boolean), pairs = [];
        list.forEach((a, i) => list.slice(i + 1).forEach(b => { if (a !== b && GE.conflict(a, b)) pairs.push(a.name + ' a ' + b.name); }));
        if (pairs.length) add('info', 'traits', null, GE.t('Vzájemně se vylučují: {0}{1}. Když vyjdou obě, platí jen jedna.', pairs.slice(0, 5).join(', '), pairs.length > 5 ? GE.t(' a dalších {0} dvojic', pairs.length - 5) : ''));
    }
    const seen = new Set();
    for (const t of v.traits) {
        if (t.name === null) continue;
        const key = lower(t.name), better = GE.MISSPELLED[t.name];
        if (GE.RETIRED.includes(key)) add('error', 'traits', t.name, GE.t('Vlastnost Lolita byla ze hry odstraněna a do souboru nepatří.'), GE.t('Odebrat'), s => GE.removeTraits(s, kind, version, t.name));
        else if (better) add('warn', 'traits', t.name, GE.t('{0} je překlep, správně je {1}.', t.name, better), GE.t('Opravit'), s => GE.setChild(s, t.index, {Name: better}));
        else if (!GE.trait(t.name)) add('warn', 'traits', t.name, GE.t('Vlastnost {0} hra nezná a přeskočí ji.', t.name || GE.t('bez názvu')), GE.t('Odebrat'), s => GE.removeTraits(s, kind, version, t.name));
        else if (seen.has(key)) add('warn', 'traits', t.name, GE.t('{0} je v seznamu dvakrát.', t.name), GE.t('Odebrat druhou'), s => GE.removeChild(s, t.index));
        seen.add(key);
    }
    for (const i of v.items) if (i.name !== null && !GE.D.itemLookup.has(i.name)) add('warn', 'items', i.name, GE.t('Předmět {0} hra nezná a přeskočí ho.', i.name || GE.t('bez názvu')), GE.t('Odebrat'), s => GE.removeChild(s, i.index));
    const rank = {error: 0, warn: 1, info: 2};
    return out.sort((a, b) => rank[a.level] - rank[b.level]);
};
GE.removeTraits = function (src, kind, version, name) {
    for (;;) {
        const found = GE.view(src, kind, version).traits.find(t => t.name !== null && lower(t.name) === lower(name));
        if (!found) return src;
        src = GE.removeChild(src, found.index);
    }
};
/// No girl leaves the editor younger than 18.
GE.adult = function (src, kind, version) {
    const v = GE.view(src, kind, version);
    if (kind === 'unique') return GE.attr(src, 'Age') !== null && v.values.Age < GE.MIN_AGE ? GE.setAttr(src, 'Age', GE.MIN_AGE) : src;
    if (v.where.Age === undefined || Math.min(...v.ranges.Age) >= GE.MIN_AGE) return src;
    return GE.setRange(src, version, 'Age', v.ranges.Age.map(x => Math.max(x, GE.MIN_AGE)));
};
/// How good she would be in the arena in the style that suits her best (gladiators::skills)
GE.fighting = function (r) {
    const styles = [['Combat', 'Agility', 'Confidence'], ['Combat', 'Strength', 'Spirit'], ['Combat', 'Agility', 'Intelligence'], ['Magic', 'Spirit', 'Confidence'],
        ['Magic', 'Intelligence', 'Spirit'], ['Magic', 'Intelligence', 'Confidence'], ['Magic', 'Charisma', 'Intelligence']];
    return Math.max(...styles.map(s => 0.35 * r[s[0]] + 0.25 * r[s[1]] + 0.2 * r[s[2]] + 0.2 * r.Constitution));
};
})(typeof globalThis !== 'undefined' ? globalThis : this);

// The page. The state is a list of files that is never changed in place, so undo is the list as it was before.
(function (root) {
'use strict';
if (typeof document === 'undefined' || !document.getElementById('data')) return;
const GE = root.GE, G = GE.G, F = GE.F;
GE.setData(JSON.parse(document.getElementById('data').textContent));
const D = GE.D, lower = s => s.toLowerCase();

/// An element. Texts are always set as text, never as HTML.
function h(tag, props, ...kids) {
    const el = document.createElement(tag);
    for (const [k, v] of Object.entries(props || {})) {
        if (v === null || v === undefined || v === false) continue;
        if (k.startsWith('on')) el.addEventListener(k.slice(2), v);
        else if (k === 'class') el.className = v;
        else if (k === 'style') el.style.cssText = v;
        else if (k in el && k !== 'list' && !k.startsWith('aria')) el[k] = v;
        else el.setAttribute(k, v === true ? '' : v);
    }
    for (const kid of kids.flat(3)) if (kid !== null && kid !== undefined && kid !== false) el.append(kid);
    return el;
}
const $ = id => document.getElementById(id);
const girlsWord = n => GE.number(n, 'dívka', 'dívky', 'dívek');
const ITEM_KINDS = {Food: GE.key('jednorázové'), Misc: GE.key('různé'), Dress: GE.key('šaty'), Ring: GE.key('prsten'), Weapon: GE.key('zbraň'), Armband: GE.key('náramek'), Necklace: GE.key('náhrdelník'), Underwear: GE.key('prádlo'), Shoes: GE.key('boty'), 'Small Weapon': GE.key('malá zbraň'), Hat: GE.key('klobouk'), Armor: GE.key('zbroj'), Helmet: GE.key('helma'), Shield: GE.key('štít'), Glasses: GE.key('brýle'), Swimsuit: GE.key('plavky'), 'Combat Shoes': GE.key('bojové boty')};
const itemKind = kind => ITEM_KINDS[kind] ? GE.t(ITEM_KINDS[kind]) : kind;

// ------------------------------------------------------------------------------------------------- state
const S = root.GE.S = {files: [], past: [], future: [], saved: new Map(), dir: null, sel: null, view: 'edit', tab: 'base',
    find: '', fKind: '', fFile: '', fStatus: '', fTrait: '', fBad: false, params: G.defaults(), made: [], madeWith: null, skip: new Set(), sample: 1};
let mergeKey = null, mergeTime = 0;

const textOf = new WeakMap();
const fileText = file => { let t = textOf.get(file.parts); if (t === undefined) textOf.set(file.parts, t = GE.fileText(file.parts)); return t; };
const isDirty = file => !file.error && fileText(file) !== S.saved.get(file.id);
const dirtyFiles = () => S.files.filter(isDirty);
const original = new Map();         // id of a file -> the texts of its girls on the disk
const isChanged = (file, girl) => !(original.get(file.id) || new Set()).has(girl.src);
function remember(file) { S.saved.set(file.id, fileText(file)); original.set(file.id, new Set(GE.girlsOf(file.parts).map(g => g.src))); }

function* everyGirl() { for (const file of S.files) for (const girl of GE.girlsOf(file.parts)) yield {file, girl}; }
function find(id) { for (const o of everyGirl()) if (o.girl.id === id) return o; return null; }
const viewOf = o => GE.view(o.girl.src, o.file.kind, o.file.version);
function names() { const m = new Map(); for (const o of everyGirl()) { const n = lower(viewOf(o).name); m.set(n, (m.get(n) || 0) + 1); } return m; }
const isAlone = file => GE.girlsOf(file.parts).length === 1;
/// Where the game looks for the images, see girl_image_folder in cRandomGirl.cpp
const folderText = (v, o) => isAlone(o.file) ? GE.t('Obrázky hra hledá vedle souboru ve složce se stejným názvem: {0}. Bez ní ukáže výchozí obrázky.', o.file.name.replace(/\.r?girlsx$/i, '')) :
    GE.t('V souboru jich je víc, proto má každá vlastní složku s obrázky podle jména: {0}. Leží vedle souboru a bez ní hra ukáže výchozí obrázky.', v.name);
const checks = new Map();
let nameCount = new Map();
function issuesOf(o) {
    const twice = nameCount.get(lower(viewOf(o).name)) > 1, alone = isAlone(o.file), star = F.isStar(o.file), key = o.file.kind + o.file.version + twice + alone + star + o.girl.src;
    let list = checks.get(key);
    if (!list) {
        if (checks.size > 4000) checks.clear();
        checks.set(key, list = GE.check(o.girl.src, o.file.kind, o.file.version, {names: nameCount, alone, star}));
    }
    return list;
}
/// Every change goes through here. Changes with the same key within a moment are one step back.
function commit(files, key) {
    const now = Date.now();
    if (!(key && key === mergeKey && now - mergeTime < 1500)) { S.past.push({files: S.files, sel: S.sel}); if (S.past.length > 300) S.past.shift(); }
    mergeKey = key || null;
    mergeTime = now;
    S.future = [];
    S.files = files;
    nameCount = names();
}
const withFile = (id, change) => S.files.map(f => f.id === id ? Object.assign({}, f, change(f)) : f);
function changeGirl(id, apply, key) {
    const o = find(id);
    if (!o) return;
    const src = apply(o.girl.src);
    if (src === o.girl.src) return;
    commit(withFile(o.file.id, f => ({parts: f.parts.map(p => p.id === id ? {id, src} : p)})), key && id + key);
}
function step(from, to) {
    if (!from.length) return;
    to.push({files: S.files, sel: S.sel});
    const s = from.pop();
    S.files = s.files;
    S.sel = find(s.sel) ? s.sel : find(S.sel) ? S.sel : null;
    mergeKey = null;
    nameCount = names();
    render();
}
const undo = () => step(S.past, S.future), redo = () => step(S.future, S.past);

let toastTimer = 0;
function toast(text) {
    $('toast').textContent = text;
    $('toast').classList.add('show');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => $('toast').classList.remove('show'), Math.max(3500, text.length * 65));
}
/// A dialog; the answer is the value of the button, null for Zrušit or Esc. check() may keep it open.
function ask(title, body, buttons, check) {
    return new Promise(done => {
        const problem = h('p', {class: 'error', role: 'alert'});
        let answer = null;
        const box = h('dialog', {'aria-label': title, onclose: () => { box.remove(); done(answer); }},
            h('form', {method: 'dialog', onsubmit: e => {
                e.preventDefault();
                const value = e.submitter ? e.submitter.value : buttons[0][0];
                const wrong = value && check ? check(value) : null;
                if (wrong) { problem.textContent = wrong; return; }
                answer = value || null;
                box.close();
            }}, h('h2', null, title), body, problem,
            h('div', {class: 'row foot'},
                h('button', {type: 'button', onclick: () => box.close()}, buttons.length ? GE.t('Zrušit') : GE.t('Zavřít')),
                buttons.map(([value, label], i) => h('button', {value, class: i === 0 ? 'main' : ''}, label)))));
        document.body.append(box);
        box.showModal();
        // Enter in a field means the main button
        box.addEventListener('keydown', e => { if (e.key === 'Enter' && e.target.tagName === 'INPUT') { e.preventDefault(); box.querySelector('button.main').click(); } });
    });
}
const failed = e => { if (e && e.name === 'AbortError') return; console.error(e); toast(GE.t('Nepovedlo se: {0}', e && e.message || e)); };
const guard = f => (...a) => Promise.resolve().then(() => f(...a)).catch(failed);

// ------------------------------------------------------------------------------------------------- opening and saving
const canLeave = async () => !dirtyFiles().length || await ask(GE.t('Zahodit neuložené změny?'),
    h('p', null, GE.t('Neuložené jsou tyto soubory: {0}.', dirtyFiles().map(f => f.name).join(', '))), [['yes', GE.t('Zahodit a otevřít jiné')]]) === 'yes';
function take(files, replace, note = '') {
    if (!files.length) { toast(GE.t('Nebyl nalezen žádný soubor .girlsx ani .rgirlsx.{0}', note)); return; }
    const broken = files.filter(f => f.error);
    files.filter(f => !f.error).forEach(remember);
    S.files = replace ? files : S.files.concat(files);
    S.past = []; S.future = [];
    if (replace) { S.fFile = ''; S.sel = null; }
    nameCount = names();
    const first = files.find(f => GE.girlsOf(f.parts).length);
    if (!S.sel && first) S.sel = GE.girlsOf(first.parts)[0].id;
    S.view = 'edit';
    render();
    if (broken.length) ask(GE.t('Některé soubory nejdou přečíst'), h('div', {class: 'col'}, broken.map(f => h('p', null, h('b', null, f.path), ': ' + f.error))), []);
    else toast(GE.t('Otevřeno: {0}, {1}.{2}', GE.number(files.length, 'soubor', 'soubory', 'souborů'), girlsWord(files.reduce((n, f) => n + GE.girlsOf(f.parts).length, 0)), note));
}
const openFolder = guard(async () => {
    if (!await canLeave()) return;
    await readFolder(await root.showDirectoryPicker({id: 'characters', mode: 'readwrite'}));
});
/// Reads the girls of the game in this folder. others: folders outside of it that were picked before.
/// alone: nobody has clicked, so no questions; returns false if one would be needed
async function readFolder(picked, others = {}, alone = false) {
    toast(GE.t('Hledám soubory dívek…'));
    const found = await F.folders(picked, others), use = [], keep = {};
    for (const f of found.list) {
        if (f.outside && !(f.handle && await F.allowed(f.handle))) {
            if (alone) return false;
            f.handle = await outsideFolder(f);
            if (!f.handle) continue;
        }
        if (f.outside) keep[f.path] = f.handle;
        use.push(f);
    }
    if (!use.length) { toast(GE.t('Bez složky z config.xml není co načíst.')); return true; }
    const files = await F.readFolders(use.map(f => f.handle), n => toast(GE.t('Hledám soubory dívek… {0}', n)), use.filter(f => f.arena).map(f => f.handle));
    if (alone && S.files.length) return true;
    if (files.length || found.config) { S.dir = (use.find(f => !f.arena) || {handle: null}).handle; if (picked !== F.game) F.keepFolder({dir: picked, others: keep}); }
    const standard = p => /^(\.[\\/])?resources[\\/]characters[\\/]?$/i.test(p);
    const named = use.filter(f => !f.arena);
    take(files, true, (found.named && !named.every(f => standard(f.path)) ? GE.t(' Podle config.xml: {0}.', named.map(f => f.path).join(', ')) : '') +
        (found.missing.length ? GE.t(' Složka {0} z config.xml neexistuje.', found.missing.join(', ')) : ''));
    return true;
}
/// A folder outside of the game: the browser needs a permission of its own for it, and the first time somebody has to pick it
async function outsideFolder(f) {
    if (f.handle) {
        try { if (await f.handle.requestPermission({mode: 'readwrite'}) === 'granted') return f.handle; } catch (e) { console.warn(e); }      // too long since the click
        const again = await ask(GE.t('Dívky jsou mimo složku hry'), h('p', null, GE.t('Podle config.xml je hra čte ze složky {0}. Prohlížeč se zeptá, jestli do ní smí.', f.path)), [['yes', GE.t('Povolit')]]);
        return again && await f.handle.requestPermission({mode: 'readwrite'}) === 'granted' ? f.handle : null;
    }
    const last = f.path.split(/[\\/]/).filter(x => x && !/^(\.+|[a-z]:)$/i.test(x)).pop();
    for (let wrong = ''; ;) {
        if (!await ask(GE.t('Dívky jsou mimo složku hry'), h('div', {class: 'col'}, h('p', null, GE.t('Podle config.xml je hra čte ze složky {0}. Prohlížeč ji nesmí otevřít sám, proto ji jednou vyber.', f.path)),
            wrong ? h('p', {class: 'error'}, wrong) : null), [['yes', GE.t('Vybrat složku')]])) return null;
        try {
            const dir = await root.showDirectoryPicker({id: 'outside', mode: 'readwrite'});
            if (!last || lower(dir.name) === lower(last)) return dir;
            wrong = GE.t('Vybraná složka se jmenuje {0}, ale hra čte {1}.', dir.name, last);
        } catch (e) { if (e.name !== 'AbortError') throw e; }
    }
}
/// The folder from the last time: read at once if the browser allows it, otherwise after one click on the first screen
let kept = null;
const lost = e => { kept = null; F.forgetFolder(); render(); toast(GE.t('Složku z minula už nejde přečíst, vyber ji znovu.')); console.warn(e); };
const openKept = guard(async () => {
    if (await kept.dir.requestPermission({mode: 'readwrite'}) !== 'granted') { toast(GE.t('Bez povolení prohlížeče editor složku nepřečte.')); return; }
    try { await readFolder(kept.dir, kept.others); } catch (e) { lost(e); }
});
const readGame = guard(async () => { if (await canLeave()) await readFolder(F.game); });
const start = guard(async () => {
    if (F.game) { await readFolder(F.game); return; }
    const last = F.canOpen() ? await F.keptFolder() : null;
    if (!last || S.files.length) return;
    kept = last;
    try { if (last.allowed && await readFolder(kept.dir, kept.others, true)) return; } catch (e) { lost(e); return; }
    $('toast').classList.remove('show');
    render();
});
const openFiles = guard(async () => {
    if (!F.canOpen()) { $('upload').click(); return; }
    const handles = await root.showOpenFilePicker({id: 'characters', multiple: true,
        types: [{description: GE.t('Soubory dívek'), accept: {'application/x-girls': ['.girlsx', '.rgirlsx']}}]});
    const fresh = [];
    for (const handle of handles) {
        let open = false;
        for (const f of S.files) { const d = F.disk.get(f.id); if (d && d.handle && await d.handle.isSameEntry(handle)) open = true; }
        if (!open) fresh.push(handle);
    }
    if (!fresh.length) { toast(GE.t('Soubor už je otevřený.')); return; }
    take(await F.openHandles(fresh), false);
});
$('upload').addEventListener('change', guard(async e => {
    const files = await F.openUploads(e.target.files);
    e.target.value = '';
    const open = files.filter(f => S.files.some(o => lower(o.name) === lower(f.name)));
    const fresh = files.filter(f => !open.includes(f));
    if (!fresh.length && open.length) { toast(GE.t('Soubor {0} už je otevřený.', open[0].name)); return; }
    take(fresh, false);
}));

/// Saves all files, or only the one with this id
const save = guard(async only => {
    const wanted = () => dirtyFiles().filter(f => !Number.isInteger(only) || f.id === only);
    if (!wanted().length) { toast(GE.t('Není co ukládat.')); return; }
    // nobody is saved younger than 18
    let raised = 0;
    const grown = S.files.map(f => {
        if (!wanted().includes(f)) return f;
        const parts = f.parts.map(p => { if (typeof p === 'string') return p; const src = GE.adult(p.src, f.kind, f.version); if (src !== p.src) ++raised; return src === p.src ? p : {id: p.id, src}; });
        return Object.assign({}, f, {parts});
    });
    if (raised) commit(grown);
    const blocked = [], ready = [];
    for (const file of wanted()) {
        const wrong = [];
        for (const girl of GE.girlsOf(file.parts)) {
            if (!isChanged(file, girl)) continue;       // what was wrong on the disk already does not stop the others
            for (const i of issuesOf({file, girl})) if (i.level === 'error') wrong.push({file, girl, issue: i});
        }
        if (wrong.length) blocked.push(...wrong); else ready.push(file);
    }
    const done = [], backups = [], down = [], problems = [];
    for (const file of ready) {
        let result = null, force = false;
        while (!result) {
            try { result = await F.save(file, S.dir, force); } catch (e) {
                if (!e.changed) { problems.push(file.name + ': ' + e.message); break; }
                if (await ask(GE.t('Soubor se mezitím změnil'), h('p', null, GE.t('{0} změnil jiný program od chvíle, kdy byl tady otevřen. Přepsáním se jeho změny ztratí, zůstanou jen v záloze.', file.name)), [['yes', GE.t('Přepsat')]]) !== 'yes') break;
                force = true;
            }
        }
        if (!result) continue;
        remember(S.files.find(f => f.id === file.id));
        (result.how === 'saved' ? done : down).push(file.name);
        if (result.backup) backups.push(result.backup);
    }
    render();
    if (blocked.length || problems.length) {
        await ask(GE.t('Něco se neuložilo'), h('div', {class: 'col'}, problems.map(p => h('p', {class: 'error'}, p)),
            blocked.slice(0, 12).map(b => h('div', {class: 'entry'}, h('span', {class: 'grow'}, h('b', null, GE.view(b.girl.src, b.file.kind, b.file.version).name || GE.t('(beze jména)')), ' (' + b.file.name + '): ' + b.issue.text),
                h('button', {type: 'button', class: 'small', onclick: e => { S.sel = b.girl.id; S.view = 'edit'; S.tab = b.issue.tab; e.target.closest('dialog').close(); render(); }}, GE.t('Ukázat')))),
            blocked.length > 12 ? h('p', null, GE.t('A dalších {0}.', blocked.length - 12)) : null, done.length ? h('p', null, GE.t('Uloženo: {0}', done.join(', '))) : null), []);
        return;
    }
    toast([done.length ? GE.t('Uloženo: {0}.', done.join(', ')) : '', down.length ? GE.t('Staženo: {0}{1}', down.join(', '), F.game ? GE.t('. Spouštěč editoru už neběží, soubor přesuň do složky {0} a editor spusť znovu.', S.dir.path) : GE.t('. Přesuň do složky Resources/Characters.')) : '',
        backups.length ? GE.t('Původní verze je v záloze {0}{1}.', backups[0], backups.length > 1 ? GE.t(' a v dalších') : '') : '', raised ? GE.t('Věk pod 18 byl zvednut na 18 ({0}).', girlsWord(raised)) : ''].filter(Boolean).join(' '));
});
root.addEventListener('beforeunload', e => { if (dirtyFiles().length) { e.preventDefault(); e.returnValue = ''; } });
document.addEventListener('keydown', e => {
    if (!(e.ctrlKey || e.metaKey) || document.querySelector('dialog[open]')) return;
    const key = lower(e.key);
    if (key === 's') { e.preventDefault(); if (document.activeElement) document.activeElement.blur(); save(); }
    else if (key === 'z' && !e.shiftKey) { e.preventDefault(); undo(); }
    else if (key === 'y' || (key === 'z' && e.shiftKey)) { e.preventDefault(); redo(); }
});

// ------------------------------------------------------------------------------------------------- where a girl goes
const extension = kind => kind === 'unique' ? '.girlsx' : '.rgirlsx';
function freeFile(base, kind) {
    for (let i = 1; ; ++i) { const n = base + (i > 1 ? ' ' + i : '') + extension(kind); if (!S.files.some(f => lower(f.name) === lower(n))) return n; }
}
/// The choice of a file for new girls: {el, value() -> {id} or {name, version}, problem()}
function filePicker(kind, version, except) {
    const start = lower(freeFile(kind === 'unique' ? GE.t('Moje divky') : GE.t('Moje typy'), kind));
    const files = S.files.filter(f => f.kind === kind && !f.error && !F.isStar(f) && f.id !== except && (version === undefined || f.version === version));
    const select = h('select', {class: 'grow', onchange: show}, h('option', {value: ''}, GE.t('Nový soubor')), files.map(f => h('option', {value: f.id}, f.path)));
    const name = h('input', {class: 'grow', value: start[0].toUpperCase() + start.slice(1).replace(/\.r?girlsx$/, ''), 'aria-label': GE.t('Název nového souboru')});
    const newer = h('input', {type: 'checkbox'});
    const nameRow = h('div', {class: 'row'}, name, h('span', {class: 'dim'}, extension(kind)));
    const newerRow = kind === 'random' && version === undefined ? h('label', {class: 'check note'}, newer, h('span', null, GE.t('Vlastní váha pro každé místo výskytu (formát verze 1). Potřebuje hru s opravou z konce prosince 2026, ve starší se typ skoro neobjeví.'))) : null;
    const note = h('p', {class: 'note'});
    function show() {
        nameRow.style.display = select.value ? 'none' : '';
        if (newerRow) newerRow.style.display = select.value ? 'none' : '';
        note.textContent = kind === 'random' ? GE.t('Změny typů platí i v rozehrané hře, ale jen pro nově vylosované dívky.') :
            select.value ? GE.t('Rozehraná hra už tento soubor nejspíš načetla, takže v ní se dívka neobjeví. Uvidíš ji v nové hře.') :
                GE.t('Nový soubor s novým názvem načte i rozehraná hra. Hra si totiž pamatuje názvy souborů, které už četla.');
    }
    show();
    const full = () => name.value.trim().replace(/\.r?girlsx$/i, '') + extension(kind);
    return {el: h('div', {class: 'col'}, select, nameRow, newerRow, note), value: () => select.value ? {id: +select.value} : {name: full(), version: version === undefined ? (newer.checked ? 1 : 0) : version},
        problem: () => {
            if (select.value) return null;
            const bad = GE.nameProblem(full().replace(/\.r?girlsx$/, ''), true);
            if (bad) return bad;
            return S.files.some(f => lower(f.name) === lower(full())) ? GE.t('Soubor {0} už je otevřený. Hra rozlišuje soubory jen podle názvu, zvol jiný.', full()) : null;
        }};
}
/// Puts the texts into the file, returns the new list of files and the ids of the girls
function place(files, target, kind, sources, fromVersion = 0) {
    let id = target.id;
    if (!id) {
        const file = {id: GE.newId(), name: target.name, path: target.name, kind, version: target.version, parts: GE.emptyFile(kind, target.version), encoding: 'utf-8', error: null};
        S.saved.set(file.id, null);
        files = files.concat(file);
        id = file.id;
    }
    const ids = [];
    files = files.map(f => {
        if (f.id !== id) return f;
        let parts = f.parts;
        for (let src of sources) {
            if (kind === 'random' && f.version === 1 && fromVersion === 0) src = GE.toVersion1(src);
            const girl = {id: GE.newId(), src};
            ids.push(girl.id);
            parts = GE.insertGirl(parts, girl);
        }
        return Object.assign({}, f, {parts});
    });
    return {files, ids};
}
const newGirl = guard(async () => {
    let kind = 'unique', filled = false, picker, made = null, givenName = '';
    const p = Object.assign(G.defaults(), {count: 1, seed: String(Math.floor(Math.random() * 1e6))}), parts = {stats: true, skills: true, traits: true, desc: true};
    const name = h('input', {class: 'grow', value: ''});
    const body = h('div'), holder = h('div'), label = h('label'), options = h('div', {class: 'col'}), preview = h('div', {class: 'box col', style: 'gap:7px', 'aria-live': 'polite'}), wrong = h('p', {class: 'error'});
    const params = () => Object.assign({}, p, {kind}, parts.traits ? null : {origin: 'human'});      // the other origins are made of traits
    /// the name follows the dice until somebody types another one
    const suggest = () => { if (!name.value.trim() || name.value === givenName) name.value = givenName = made ? made.name : ''; };
    const draw = () => {
        const problem = filled ? G.problem(params()) : null;
        made = filled && !problem ? G.generate(params(), nameCount.keys())[0] : null;
        wrong.textContent = problem || '';
        if (!problem) suggest();
        show();
    };
    const show = () => {
        options.style.display = filled ? '' : 'none';
        preview.style.display = made ? '' : 'none';
        body.className = made ? 'beside' : '';
        if (!made) return;
        const v = GE.view(G.partly(params(), made, made.name, parts), kind, 0);
        preview.replaceChildren(h('div', {class: 'row'}, h('h3', {class: 'grow'}, GE.t('Náhled')), h('button', {type: 'button', class: 'small', onclick: () => { p.seed = String(Math.floor(Math.random() * 1e6)); draw(); }}, GE.t('Vylosovat jinou'))),
            h('p', {class: 'note'}, GE.t('{0} · {1} · věk {2}', G.FOCUS.find(f => f.id === made.focus).label, G.ORIGIN.find(o => o.id === made.origin).label, made.age.join('–'))),
            parts.desc ? h('p', null, v.desc) : null, v.traits.length ? h('div', {class: 'chips'}, v.traits.map(t => h('span', {class: 'chip', title: traitText(GE.trait(t.name))}, t.name + (kind === 'random' ? ' ' + t.percent + ' %' : '')))) : null);
    };
    const refresh = () => { picker = filePicker(kind); holder.replaceChildren(picker.el); label.textContent = kind === 'unique' ? GE.t('Jméno') : GE.t('Název typu'); name.placeholder = kind === 'unique' ? GE.t('třeba Anna Black') : GE.t('třeba Harbour Guard'); draw(); };
    const radio = (group, on, set, text, note) => h('label', {class: 'check'}, h('input', {type: 'radio', name: group, checked: on, onchange: set}), h('span', null, h('b', null, text), h('span', {class: 'dim'}, ' ', note)));
    const select = (text, key, list) => h('label', {class: 'f'}, h('span', null, text), h('select', {onchange: e => { p[key] = e.target.value; draw(); }}, list.map(x => h('option', {value: x.id, selected: p[key] === x.id}, x.label))));
    const age = (text, key) => h('input', {type: 'number', min: 18, max: 100, value: p[key], 'aria-label': text, style: 'width:76px', onchange: e => { p[key] = Math.min(100, Math.max(18, Math.round(+e.target.value) || 18)); e.target.value = p[key]; draw(); }});
    options.append(h('div', {class: 'three'}, select(GE.t('Zaměření'), 'focus', [{id: 'random', label: GE.t('Náhodné')}].concat(G.FOCUS)), select(GE.t('Síla'), 'power', G.POWER), select(GE.t('Původ'), 'origin', [{id: 'random', label: GE.t('Náhodný (z větší části lidé)')}].concat(G.ORIGIN))),
        h('div', {class: 'row'}, h('span', null, GE.t('Věk')), age(GE.t('Věk od'), 'ageMin'), GE.t('až'), age(GE.t('Věk do'), 'ageMax')),
        h('div', {class: 'row', style: 'gap:6px 16px'}, h('span', {class: 'dim'}, GE.t('Vygenerovat:')), G.PARTS.filter(x => x.id !== 'name').map(x => h('label', {class: 'check'}, h('input', {type: 'checkbox', checked: true, onchange: e => { parts[x.id] = e.target.checked; if (x.id === 'traits') options.querySelectorAll('select')[2].disabled = !parts.traits; draw(); }}), x.label))), wrong);
    const fill = on => () => { filled = on; if (!on && name.value === givenName) name.value = givenName = ''; draw(); };
    refresh();
    body.append(h('div', {class: 'col'}, h('h3', null, GE.t('Koho chceš vytvořit?')),
        radio('kind', true, () => { kind = 'unique'; refresh(); }, GE.t('Unikátní dívka'), GE.t('jedna konkrétní postava')), radio('kind', false, () => { kind = 'random'; refresh(); }, GE.t('Generický typ'), GE.t('šablona, ze které hra losuje různé dívky')),
        h('h3', null, GE.t('Jak ji vyplnit?')),
        radio('fill', true, fill(false), GE.t('Prázdná'), GE.t('vše si nastavíš v editoru')), radio('fill', false, fill(true), GE.t('Náhodně vygenerovat'), GE.t('v editoru pak upravíš, co chceš')), options,
        h('div', {class: 'fields'}, label, name, h('label', {class: 'top'}, GE.t('Soubor')), holder)), preview);
    const answer = await ask(GE.t('Nová dívka'), body, [['ok', GE.t('Vytvořit')]],
        () => (filled && G.problem(params())) || GE.nameProblem(name.value.trim()) || (nameCount.has(lower(name.value.trim())) ? GE.t('Toto jméno už někdo má.') : picker.problem()));
    if (!answer) return;
    const text = name.value.trim();
    add(kind, [made ? G.partly(params(), made, text, parts) : kind === 'unique' ? GE.newUnique(text) : GE.newRandom(text)], picker.value(), 0);
});
function add(kind, sources, target, fromVersion) {
    const {files, ids} = place(S.files, target, kind, sources, fromVersion);
    commit(files);
    S.sel = ids[0];
    S.view = 'edit';
    S.tab = 'base';
    clearFilters();
    render();
    const row = document.querySelector('.girl.on');
    if (row) row.scrollIntoView({block: 'nearest'});
}
const duplicate = o => {
    const name = GE.freeName(viewOf(o).name, nameCount), src = GE.rename(o.girl.src, o.file.kind, name), id = GE.newId();
    if (F.isStar(o.file)) { copyStar(src, name, o.file.path.split('/').slice(-2, -1)[0] || F.STARS); return; }
    commit(withFile(o.file.id, f => ({parts: GE.insertGirl(f.parts, {id, src}, o.girl.id)})));
    S.sel = id;
    render();
};
const copyStar = guard(async (src, name, folder) => {
    const picker = filePicker('unique');
    if (await ask(GE.t('Kopie hvězdy arény'), h('div', {class: 'col'}, h('p', null, GE.t('Složka {0} je jen pro slavné bojovnice a závodnice. Kopie „{1}“ proto půjde do jiného souboru.', folder, name)), picker.el), [['ok', GE.t('Zkopírovat')]], picker.problem))
        add('unique', [src], picker.value(), 0);
});
const remove = guard(async o => {
    if (await ask(GE.t('Smazat {0}?', viewOf(o).name || GE.t('dívku')), h('p', null, GE.t('Zmizí ze souboru {0}. Do uložení jde smazání vrátit tlačítkem Zpět.', o.file.name)), [['yes', GE.t('Smazat')]]) !== 'yes') return;
    const all = GE.girlsOf(o.file.parts), at = all.findIndex(g => g.id === o.girl.id), next = all[at + 1] || all[at - 1];
    commit(withFile(o.file.id, f => ({parts: GE.removeGirl(f.parts, o.girl.id)})));
    S.sel = next ? next.id : null;
    render();
});
const move = guard(async o => {
    const picker = filePicker(o.file.kind, o.file.version, o.file.id);
    if (!await ask(GE.t('Přesunout do jiného souboru'), h('div', {class: 'col'}, picker.el, h('p', {class: 'note'}, GE.t('Obrázky zůstanou, kde jsou. Složka s nimi musí ležet vedle souboru a jmenovat se stejně jako soubor. Když je v něm víc dívek, jmenuje se podle dívky.'))), [['ok', GE.t('Přesunout')]], picker.problem)) return;
    const without = withFile(o.file.id, f => ({parts: GE.removeGirl(f.parts, o.girl.id)}));
    const {files, ids} = place(without, picker.value(), o.file.kind, [o.girl.src], o.file.version);
    commit(files);
    S.sel = ids[0];
    render();
});
const convert = guard(async o => {
    const v = viewOf(o);
    if (o.file.kind === 'unique') {
        const spread = h('input', {type: 'number', min: 0, max: 50, value: 10}), chance = h('input', {type: 'number', min: 1, max: 100, value: 70}), picker = filePicker('random');
        const name = h('input', {value: GE.freeName(v.name, nameCount)});
        const ok = await ask(GE.t('Udělat z dívky generický typ'), h('div', {class: 'fields'}, h('label', null, GE.t('Název typu')), name, h('label', null, GE.t('Odchylka hodnot ±')), spread, h('label', null, GE.t('Vlastnosti s %')), chance, h('label', {class: 'top'}, GE.t('Soubor')), picker.el),
            [['ok', GE.t('Převést')]], () => GE.nameProblem(name.value.trim()) || (nameCount.has(lower(name.value.trim())) ? GE.t('Tento název už existuje.') : null) || (spread.value < 0 || spread.value > 50 ? GE.t('Odchylka může být 0 až 50.') : chance.value < 1 || chance.value > 100 ? GE.t('Pravděpodobnost může být 1 až 100.') : picker.problem()));
        if (ok) add('random', [GE.setAttr(GE.toRandom(o.girl.src, Math.round(+spread.value), Math.round(+chance.value)), 'Name', name.value.trim())], picker.value(), 0);
    } else {
        const picker = filePicker('unique'), seed = Date.now();
        const ok = await ask(GE.t('Vylosovat z typu konkrétní dívku'), h('div', {class: 'fields'}, h('label', {class: 'top'}, GE.t('Soubor')), picker.el), [['ok', GE.t('Vylosovat')]], picker.problem);
        if (ok) add('unique', [GE.toUnique(o.girl.src, o.file.version, GE.rng('unique' + seed), nameCount)], picker.value(), 0);
    }
});

// ------------------------------------------------------------------------------------------------- the language
function setLanguage(id) {
    GE.lang = id;
    document.documentElement.lang = id;
    checks.clear();
}
/// The launcher uses another port each time, and what a page stores belongs to its port. A cookie does not, but a page from the disk has none.
function keepLanguage() {
    try { if (F.game) document.cookie = 'language=' + GE.lang + '; path=/; max-age=31536000; samesite=strict'; else localStorage.setItem('girlEditorLanguage', GE.lang); } catch (e) { console.warn(e); }
}
function keptLanguage() {
    let kept = null;
    try { kept = F.game ? (/(?:^|; )language=(\w+)/.exec(document.cookie) || [])[1] : localStorage.getItem('girlEditorLanguage'); } catch (e) { console.warn(e); }
    const known = id => GE.LANGUAGES.some(l => l[0] === id);
    return known(kept) ? kept : (navigator.languages || []).map(l => l.slice(0, 2).toLowerCase()).find(known) || 'en';
}

// ------------------------------------------------------------------------------------------------- the frame
let live = [];                  // what has to be updated when the girl changes: functions of her view
function render() {
    live = [];
    renderTop();
    if (S.view === 'gen') { $('main').replaceChildren(generatorView()); return; }
    if (!S.files.length) { $('main').replaceChildren(emptyView()); return; }
    const old = $('rows'), scroll = old ? old.scrollTop : 0, edit = $('edit'), editScroll = edit && edit.dataset.of === S.sel + S.tab ? edit.scrollTop : 0;
    $('main').replaceChildren(listView(), editView());
    $('rows').scrollTop = scroll;
    $('edit').scrollTop = editScroll;
}
/// After a change of a value: the fields stay, so that the focus does
function refresh() {
    renderTop();
    renderRows();
    const o = find(S.sel);
    if (o) for (const f of live) f(viewOf(o), o);
}
function renderTop() {
    const dirty = dirtyFiles();
    $('top').replaceChildren(h('h1', null, GE.t('Editor dívek')),
        h('div', {class: 'views'}, [['edit', GE.t('Dívky')], ['gen', GE.t('Generátor')]].map(([id, text]) => h('button', {class: S.view === id ? 'on' : '', 'aria-pressed': String(S.view === id), onclick: () => { S.view = id; render(); }}, text))),
        F.game ? h('button', {onclick: readGame}, GE.t('Načíst znovu')) : F.canOpen() ? h('button', {onclick: openFolder}, GE.t('Otevřít složku')) : null, h('button', {onclick: openFiles}, GE.t('Otevřít soubory')), h('button', {class: 'new', onclick: newGirl}, GE.t('Nová dívka')),
        h('span', {class: 'grow'}), h('select', {class: 'language', 'aria-label': 'Jazyk / Language', title: 'Jazyk / Language', onchange: e => { setLanguage(e.target.value); keepLanguage(); render(); }},
            GE.LANGUAGES.map(([id, text]) => h('option', {value: id, lang: id, selected: GE.lang === id}, text))),
        h('span', {class: dirty.length ? 'warn' : 'dim', id: 'dirty', title: dirty.map(f => f.path).join('\n')}, dirty.length ? GE.t('Neuloženo: {0}', GE.number(dirty.length, 'soubor', 'soubory', 'souborů')) : S.files.length ? GE.t('Vše uloženo') : ''),
        h('button', {onclick: undo, disabled: !S.past.length, title: 'Ctrl+Z'}, GE.t('Zpět')), h('button', {onclick: redo, disabled: !S.future.length, title: 'Ctrl+Y'}, GE.t('Znovu')),
        h('button', {class: 'main', onclick: save, disabled: !dirty.length, title: dirty.map(f => f.path).join('\n') || 'Ctrl+S'}, F.canSave() ? GE.t('Uložit') : GE.t('Stáhnout změněné')));
    document.title = GE.t('{0}Velvet Crown: editor dívek', dirty.length ? '• ' : '');
}
function emptyView() {
    return h('div', {class: 'empty'}, h('h2', null, GE.t('Uprav dívky ze hry, nebo si vytvoř nové')),
        F.game ? h('p', null, GE.t('Editor čte dívky ze hry v {0}.', F.game.path)) : kept ? h('p', null, GE.t('Editor si pamatuje složku hry. Prohlížeč se jen zeptá, jestli do ní smí.')) : F.canOpen() ? h('p', null, GE.t('Otevři složku hry, ve které je config.xml. Podle něj editor najde složku s dívkami, i když je jinde. Prohlížeč se zeptá na povolení, protože editor bude soubory v ní měnit.')) :
            h('p', null, GE.t('Tenhle prohlížeč neumí ukládat přímo do složky. Soubory tu otevřeš a upravené si stáhneš. V Chromu nebo Edgi se ukládají rovnou.')),
        kept ? h('div', {class: 'row'}, h('button', {class: 'main', onclick: openKept}, GE.t('Načíst dívky ze hry')), h('span', {class: 'note'}, GE.t('Složka z minula: {0}', kept.dir.name))) : null,
        F.game ? null : h('p', {class: 'note'}, GE.t('Nechceš složku vybírat? Nahraj do složky hry i soubory GirlEditor.cmd a GirlEditor.ps1 a editor spouštěj souborem GirlEditor.cmd.')),
        h('div', {class: 'row'}, F.game ? h('button', {class: 'main', onclick: readGame}, GE.t('Načíst dívky ze hry')) : F.canOpen() ? h('button', {class: kept ? '' : 'main', onclick: openFolder}, kept ? GE.t('Otevřít jinou složku') : GE.t('Otevřít složku')) : null, h('button', {onclick: openFiles, class: F.canOpen() ? '' : 'main'}, GE.t('Otevřít soubory')),
            h('button', {onclick: newGirl}, GE.t('Nová dívka')), h('button', {onclick: () => { S.view = 'gen'; render(); }}, GE.t('Vygenerovat nové dívky'))),
        h('p', {class: 'note'}, GE.t('Před prvním přepsáním souboru vznikne vedle něj záloha s koncovkou .zaloha. Nic se neposílá na internet.')));
}

// ------------------------------------------------------------------------------------------------- the list
function clearFilters() { S.find = S.fKind = S.fFile = S.fStatus = S.fTrait = ''; S.fBad = false; }
const placeText = v => v.kind === 'unique' ? GE.STATUS.find(s => s.id === v.status).label : v.version ? GE.t('vlastní místa') : v.places.length ? v.places.map(p => GE.PLACES.find(x => x.id === p).label).join(', ') : GE.t('všude');
function shown(o) {
    const v = viewOf(o);
    if (S.fKind && o.file.kind !== S.fKind) return false;
    if (S.fFile && String(o.file.id) !== S.fFile) return false;
    if (S.fStatus) {
        const want = S.fStatus === 'town' ? '' : S.fStatus;
        const reason = {Arena: 'Arena', Catacombs: 'Catacombs', 'Is Daughter': 'PlayerDaughter', Slave: 'Slave Market', '': 'Meeting'}[want];
        if (v.kind === 'unique' ? v.status !== want : !(v.weights[reason] > 0)) return false;
    }
    if (S.fTrait && !v.traits.some(t => t.name && lower(t.name).includes(lower(S.fTrait)))) return false;
    if (S.fBad && !issuesOf(o).some(i => i.level !== 'info')) return false;
    return !S.find || lower(v.name + ' ' + v.shown + ' ' + v.desc).includes(lower(S.find));
}
function listView() {
    const pick = (key, label, options) => h('select', {'aria-label': label, onchange: e => { S[key] = e.target.value; renderRows(); }}, options.map(([value, text]) => h('option', {value, selected: S[key] === value}, text)));
    const box = h('aside', {id: 'list'}, h('div', {id: 'filters'},
        h('input', {class: 'wide', type: 'search', placeholder: GE.t('Hledat jméno nebo popis'), 'aria-label': GE.t('Hledat'), value: S.find, oninput: e => { S.find = e.target.value; renderRows(); }}),
        pick('fKind', GE.t('Druh'), [['', GE.t('Všechny druhy')], ['unique', GE.t('Unikátní')], ['random', GE.t('Generické typy')]]),
        pick('fStatus', GE.t('Místo'), [['', GE.t('Všechna místa')], ['town', GE.t('Město')], ['Arena', GE.t('Aréna')], ['Catacombs', GE.t('Katakomby')], ['Slave', GE.t('Trh s otroky')], ['Is Daughter', GE.t('Tvoje dcera')]]),
        h('div', {class: 'wide', style: 'display:grid'}, pick('fFile', GE.t('Soubor'), [['', GE.t('Všechny soubory ({0})', S.files.length)]].concat(S.files.map(f => [String(f.id), f.path + (f.error ? GE.t(' (nejde přečíst)') : '')])))),
        h('input', {type: 'search', placeholder: GE.t('Vlastnost'), 'aria-label': GE.t('Vlastnost'), list: 'alltraits', value: S.fTrait, oninput: e => { S.fTrait = e.target.value; renderRows(); }}),
        h('label', {class: 'check'}, h('input', {type: 'checkbox', checked: S.fBad, onchange: e => { S.fBad = e.target.checked; renderRows(); }}), GE.t('Jen s nálezem')),
        h('datalist', {id: 'alltraits'}, D.traits.map(t => h('option', {value: t.name}))), h('span', {class: 'note wide', id: 'count'})), h('div', {id: 'rows'}));
    renderRows(box);
    return box;
}
function renderRows(box = document) {
    const rows = box.querySelector('#rows');
    if (!rows) return;
    const all = Array.from(everyGirl()), list = all.filter(shown), scroll = rows.scrollTop;
    box.querySelector('#count').textContent = list.length === all.length ? girlsWord(all.length) : GE.t('{0} z {1}', list.length, girlsWord(all.length));
    rows.replaceChildren(...list.map(o => {
        const v = viewOf(o), issues = issuesOf(o), errors = issues.filter(i => i.level === 'error').length, warns = issues.filter(i => i.level === 'warn').length;
        return h('button', {class: 'girl' + (o.girl.id === S.sel ? ' on' : ''), 'aria-current': o.girl.id === S.sel ? 'true' : null, onclick: () => { S.sel = o.girl.id; render(); }},
            h('b', null, (isDirty(o.file) && isChanged(o.file, o.girl) ? '• ' : '') + (v.name || GE.t('(beze jména)'))),
            errors ? h('span', {class: 'mark error'}, GE.number(errors, 'chyba', 'chyby', 'chyb')) : warns ? h('span', {class: 'mark warn'}, GE.number(warns, 'varování', 'varování', 'varování')) : h('span'),
            h('span', {class: 'dim'}, (v.kind === 'unique' ? GE.t('Unikátní') : GE.t('Typ')) + ' · ' + placeText(v) + ' · ' + o.file.name));
    }), list.length ? '' : h('p', {class: 'note', style: 'padding:10px'}, GE.t('Filtru nic neodpovídá.')));
    rows.scrollTop = scroll;
}

// ------------------------------------------------------------------------------------------------- the editor
const TABS = [['base', GE.key('Základ')], ['stats', GE.key('Statistiky')], ['skills', GE.key('Dovednosti')], ['traits', GE.key('Vlastnosti')], ['items', GE.key('Předměty')], ['more', GE.key('Pokročilé')], ['try', GE.key('Zkušební losování')]];
function editView() {
    const o = find(S.sel), box = h('section', {id: 'edit'});
    box.dataset.of = S.sel + S.tab;
    if (!o) { box.append(h('p', {class: 'dim'}, GE.t('Vyber dívku ze seznamu vlevo.'))); return box; }
    const star = F.isStar(o.file), v = viewOf(o);
    if (S.tab === 'try' && v.kind === 'unique') S.tab = 'base';
    const title = h('h2'), sub = h('p', {class: 'dim'}), issues = h('div');
    live.push((w, x) => {
        title.textContent = w.name || GE.t('(beze jména)');
        sub.textContent = GE.t('{0} v souboru {1}', w.kind === 'unique' ? GE.t('Unikátní dívka') : GE.t('Generický typ{0}', w.version ? GE.t(' (formát verze 1)') : ''), x.file.path);
        issues.replaceChildren(issuesView(x));
    });
    const panel = h('div', {role: 'tabpanel'});
    const inner = h('div', {class: 'inner'}, h('div', {class: 'row'}, h('div', {class: 'grow'}, title, sub),
        h('button', {onclick: () => duplicate(find(S.sel))}, GE.t('Duplikovat')), h('button', {onclick: () => convert(find(S.sel))}, v.kind === 'unique' ? GE.t('Udělat z ní typ') : GE.t('Vylosovat dívku')),
        star ? null : h('button', {onclick: () => move(find(S.sel))}, GE.t('Přesunout')), star ? null : h('button', {onclick: () => remove(find(S.sel))}, GE.t('Smazat'))),
        star ? h('p', {class: 'note'}, GE.t('Hvězda zlaté ligy. Hra ji hledá podle jména a souboru, proto nejde přejmenovat, přesunout ani smazat. Sílu v zápase jí určuje liga, ne tento soubor.')) : null,
        v.version ? h('p', {class: 'warn'}, GE.t('Soubor je ve formátu verze 1. Uloží se zase tak, ale sestavení hry před opravou z konce prosince 2026 v něm neumí číst místa výskytu.')) : null,
        issues, h('div', {class: 'tabs', role: 'tablist'}, TABS.filter(t => t[0] !== 'try' || v.kind === 'random').map(([id, text]) => h('button', {role: 'tab', 'aria-selected': String(S.tab === id), onclick: () => { S.tab = id; render(); }}, GE.t(text)))), panel);
    panel.append({base: baseTab, stats: () => valuesTab(statGroups()), skills: () => valuesTab(skillGroups()), traits: traitsTab, items: itemsTab, more: moreTab, try: tryTab}[S.tab](v, o));
    box.append(inner);
    for (const f of live) f(v, o);
    return box;
}
let allIssues = false;
function issuesView(o) {
    const list = issuesOf(o);
    if (!list.length) return h('p', {class: 'ok note'}, GE.t('Bez chyb, hra ji načte.'));
    const cut = allIssues || list.length < 5 ? list : list.slice(0, 3), label = {error: GE.t('Chyba'), warn: GE.t('Varování'), info: GE.t('Poznámka')};
    const repair = i => { if (document.activeElement) document.activeElement.blur(); changeGirl(o.girl.id, i.fix.apply); render(); };
    // leaving a field draws this list again; without preventDefault the button would be gone before the click is complete
    return h('div', {class: 'issues', onmousedown: e => { if (e.target.tagName === 'BUTTON') e.preventDefault(); }}, cut.map(i => h('div', null, h('b', {class: i.level, style: 'width:78px;flex:none'}, label[i.level]), h('span', {class: 'grow'}, i.text),
        i.fix ? h('button', {class: 'small', onclick: () => repair(i)}, i.fix.label) : null,
        i.fix ? h('button', {class: 'small', title: GE.t('{0} a hned uložit soubor {1} i s jeho ostatními změnami', i.fix.label, o.file.name), onclick: () => { repair(i); save(o.file.id); }}, F.canSave() ? GE.t('Opravit a uložit') : GE.t('Opravit a stáhnout')) : null,
        i.tab !== S.tab ? h('button', {class: 'small', onclick: () => { S.tab = i.tab; render(); }}, GE.t('Ukázat')) : null)),
    list.length > cut.length || allIssues && list.length >= 5 ? h('div', null, h('button', {class: 'link', onclick: () => { allIssues = !allIssues; render(); }}, allIssues ? GE.t('Ukázat jen první') : GE.t('Ukázat všech {0}', list.length))) : null);
}
let fieldId = 0;
/// A text field or area bound to the girl
function field(label, get, set, props = {}) {
    const id = 'f' + (++fieldId);
    const input = h(props.area ? 'textarea' : 'input', Object.assign({id, oninput: e => { changeGirl(S.sel, s => set(s, e.target.value), id); refresh(); }}, props.area ? {rows: 5} : {type: 'text'}, props.input));
    live.push((v, o) => { const value = String(get(v, o)); if (document.activeElement !== input && input.value !== value || input.value === '' && value) input.value = value; });
    return [h('label', {htmlFor: id, class: props.area ? 'top' : ''}, label), props.note ? h('div', null, input, h('p', {class: 'note'}, props.note)) : input];
}
/// A whole number: writes while one types if it fits, and settles when one leaves the field
function numberInput(label, min, max, get, set, key) {
    const input = h('input', {type: 'number', min, max, step: 1, 'aria-label': label,
        oninput: () => { const n = Number(input.value); if (input.value !== '' && Number.isInteger(n) && n >= min && n <= max) { changeGirl(S.sel, s => set(s, n), key); refresh(); } },
        onchange: () => {
            const n = Math.round(Number(input.value));
            if (input.value !== '' && Number.isFinite(n)) changeGirl(S.sel, s => set(s, Math.min(max, Math.max(min, n))), key);
            input.blur();
            refresh();
            const o = find(S.sel);
            if (o) input.value = get(viewOf(o));
        }});
    live.push(v => { const value = String(get(v)); if (document.activeElement !== input && input.value !== value) input.value = value; });
    return input;
}
function choice(label, options, get, set) {
    const name = 'r' + (++fieldId);
    const inputs = options.map(([value, text]) => { const input = h('input', {type: 'radio', name, value, onchange: () => { changeGirl(S.sel, s => set(s, value)); refresh(); }}); return h('label', {class: 'check'}, input, text); });
    live.push(v => { const value = get(v); for (const l of inputs) l.firstChild.checked = l.firstChild.value === value; });
    return [h('span', null, label), h('div', {class: 'row', style: 'gap:6px 18px', role: 'radiogroup', 'aria-label': label}, inputs)];
}
const ACCOMM = ['Bare Bones', 'Very Poor', 'Poor', 'Adequate', 'Comfortable', 'Nice', 'Good', 'Great', 'Wonderful', 'High Class'];
function baseTab(v, o) {
    const star = F.isStar(o.file), box = h('div', {class: 'fields'}), folderNote = h('p', {class: 'note'});
    live.push((x, of) => { folderNote.textContent = folderText(x, of); });
    if (v.kind === 'unique') {
        const part = (name, label) => {
            const input = field(label, x => ({FirstName: x.first, MiddleName: x.middle, Surname: x.surname})[name], (s, t) => GE.setAttr(s, name, t || null), {input: {placeholder: label}})[1];
            input.setAttribute('aria-label', label);
            return input;
        };
        const shownName = h('p', {class: 'note'});
        live.push(x => { shownName.textContent = GE.t('Ve hře se ukáže jako {0}.', x.shown || '…'); });
        box.append(...field(GE.t('Jméno'), x => x.name, (s, t) => GE.setAttr(s, 'Name', t), {input: {readOnly: star}}), h('span'), folderNote,
            h('span', {style: 'align-self:start;padding-top:6px'}, GE.t('Části jména')), h('div', {class: 'col', style: 'gap:4px'}, h('div', {class: 'three'}, part('FirstName', GE.t('Křestní')), part('MiddleName', GE.t('Prostřední')), part('Surname', GE.t('Příjmení'))), shownName),
            ...field(GE.t('Popis (anglicky)'), x => x.desc, (s, t) => GE.setAttr(s, 'Desc', t), {area: true}),
            ...(star ? [] : choice(GE.t('Kde ji potkáš'), GE.STATUS.map(s => [s.id, s.label]), x => x.status, GE.setStatus)),
            ...choice(GE.t('Panna'), [['', GE.t('Podle vlastnosti Virgin')], ['Yes', GE.t('Ano')], ['No', GE.t('Ne')]], x => x.virginAttr, (s, t) => GE.setAttr(s, 'Virgin', t || null)),
            h('label', null, GE.t('Peníze')), h('div', null, numberInput(GE.t('Peníze'), 0, 1000000, x => x.gold, (s, n) => GE.setAttr(s, 'Gold', n), 'gold')));
        const accomm = h('select', {'aria-label': GE.t('Ubytování'), onchange: e => { changeGirl(S.sel, s => GE.setAttr(s, 'Accomm', e.target.value || null)); refresh(); }}, h('option', {value: ''}, GE.t('Podle nastavení hry')), ACCOMM.map((n, i) => h('option', {value: String(i)}, i + ': ' + n)));
        live.push(x => { accomm.value = x.accomm === null ? '' : String(x.accomm); });
        box.append(h('label', null, GE.t('Ubytování')), h('div', null, accomm));
        return box;
    }
    box.append(...field(GE.t('Název typu'), x => x.name, (s, t) => GE.setAttr(s, 'Name', t), {note: GE.t('Jméno každé dívky vylosuje hra.')}), h('span'), folderNote,
        ...field(GE.t('Popis (anglicky)'), x => x.desc, (s, t) => GE.setAttr(s, 'Desc', t), {area: true}),
        h('span', null, GE.t('Peníze')), h('div', {class: 'row'}, numberInput(GE.t('Peníze Min'), 0, 1000000, x => x.gold[0], (s, n) => { const g = GE.view(s, 'random', o.file.version).gold; return GE.setRange(s, o.file.version, 'Gold', [n, Math.max(n, g[1])]); }, 'gold0'), GE.t('až'),
            numberInput(GE.t('Peníze Max'), 0, 1000000, x => x.gold[1], (s, n) => { const g = GE.view(s, 'random', o.file.version).gold; return GE.setRange(s, o.file.version, 'Gold', [Math.min(n, g[0]), n]); }, 'gold1')));
    if (v.version) {
        box.append(h('span', {style: 'align-self:start;padding-top:6px'}, GE.t('Kde se objeví')), h('div', {class: 'col', style: 'gap:6px'}, h('p', {class: 'note'}, GE.t('Váha 0 znamená nikdy. Běžný typ má všude 1, váha 5 ho tedy losuje pětkrát častěji.')),
            Object.keys(GE.texts().spawn).map(r => h('label', {class: 'row'}, h('span', {style: 'width:200px'}, GE.texts().spawn[r]), numberInput(GE.texts().spawn[r], 0, 100000, x => x.weights[r], (s, n) => GE.setWeight(s, r, n), 'w' + r)))));
        return box;
    }
    box.append(...choice(GE.t('Je člověk'), [['Yes', GE.t('Ano')], ['No', GE.t('Ne, dostane vlastnost Not Human')]], x => x.human ? 'Yes' : 'No', (s, t) => GE.setAttr(s, 'Human', t)));
    const spots = GE.PLACES.map(p => { const input = h('input', {type: 'checkbox', onchange: e => { changeGirl(S.sel, s => GE.setPlace(s, p.id, e.target.checked)); refresh(); }}); live.push(x => { input.checked = x.places.includes(p.id); }); return h('label', {class: 'check'}, input, p.label); });
    const where = h('p', {class: 'note'});
    live.push(x => { where.textContent = x.places.length ? GE.t('Losuje se jen na zaškrtnutých místech.') : GE.t('Objevuje se všude kromě těchto tří míst.'); });
    box.append(h('span', {style: 'align-self:start'}, GE.t('Jen na místech')), h('div', null, h('div', {class: 'row', style: 'gap:6px 18px'}, spots), where));
    return box;
}

// ----- values
const STAT_GROUPS = [[GE.key('Stav'), ['Age', 'Health', 'Happiness', 'Tiredness', 'Level', 'Experience', 'Fame', 'AskPrice']],
    [GE.key('Tělo'), ['Constitution', 'Strength', 'Agility', 'Beauty', 'Lactation']], [GE.key('Mysl'), ['Charisma', 'Intelligence', 'Confidence', 'Mana', 'Sanity']],
    [GE.key('Povaha'), ['Spirit', 'Obedience', 'Morality', 'Refinement', 'Dignity', 'Libido', 'Lust']], [GE.key('Vztah k hráči'), ['PCFear', 'PCLove']]];
const SKILL_GROUPS = [[GE.key('Práce'), ['Service', 'Cooking', 'Brewing', 'Crafting', 'Farming', 'AnimalHandling', 'Herbalism', 'Medicine', 'Performance']], [GE.key('Boj a magie'), ['Combat', 'Magic']], [GE.key('Sex'), G.SEX_SKILLS]];
const rest = (groups, names) => { const left = names.filter(n => !groups.some(g => g[1].includes(n))); return left.length ? groups.concat([[GE.key('Ostatní'), left]]) : groups; };
const statGroups = () => rest(STAT_GROUPS, D.statNames), skillGroups = () => rest(SKILL_GROUPS, D.skillNames);
const meaning = name => GE.texts().stats[name] || GE.texts().skills[name] || '';
function valuesTab(groups) {
    const o = find(S.sel), unique = o.file.kind === 'unique';
    return h('div', {class: 'col'}, h('p', {class: 'note'}, unique ? GE.t('Za šipkou je hodnota ve hře i s účinkem vlastností. Najeď na ni myší a uvidíš, co ji mění.') : GE.t('Hra každé dívce vylosuje číslo mezi Min a Max. Vlastnosti se pak přičtou navíc.')),
        h('div', {class: 'values'}, groups.map(([title, names]) => [h('h3', null, GE.t(title)), names.map(n => unique ? valueRow(n) : rangeRow(n, o.file.version))])));
}
const nameCell = n => h('div', {class: 'name'}, n, h('small', null, meaning(n)));
function valueRow(name) {
    const l = D.limits[name], low = GE.lowest(name), set = (s, n) => GE.setValue(s, name, n);
    const slider = h('input', {type: 'range', min: low, max: l.max, 'aria-label': GE.t('{0}, posuvník', name), oninput: () => { changeGirl(S.sel, s => set(s, +slider.value), name); refresh(); }});
    const result = h('span', {class: 'result'}), row = h('div', {class: 'value'}, nameCell(name), slider, numberInput(name, low, l.max, v => v.values[name], set, name), result);
    live.push((v, o) => {
        slider.value = v.values[name];
        const end = v.result[name], plain = GE.clamp(name, v.values[name]);
        result.textContent = end === v.values[name] ? '' : '→ ' + end;
        result.className = 'result ' + (end > plain ? 'up' : end < plain ? 'down' : '');
        result.title = v.active.filter(t => GE.effects(t)[name]).map(t => t.name + ' ' + (GE.effects(t)[name] > 0 ? '+' : '') + GE.effects(t)[name]).join('\n') || '';
        mark(row, name, o);
    });
    return row;
}
const mark = (row, name, o) => row.classList.toggle('bad', issuesOf(o).some(i => i.field === name && i.level === 'error'));
function rangeRow(name, version) {
    const l = D.limits[name], low = GE.lowest(name);
    const now = s => GE.view(s, 'random', version).ranges[name];
    // one end pushes the other, so that Min never gets above Max
    const setMin = (s, n) => GE.setRange(s, version, name, [n, Math.max(n, now(s)[1])]), setMax = (s, n) => GE.setRange(s, version, name, [Math.min(n, now(s)[0]), n]);
    const slide = (which, set) => { const el = h('input', {type: 'range', min: low, max: l.max, 'aria-label': GE.t('{0} {1}, posuvník', name, which), oninput: () => { changeGirl(S.sel, s => set(s, +el.value), name + which); refresh(); }}); return el; };
    const a = slide('Min', setMin), b = slide('Max', setMax), bar = h('i');
    const row = h('div', {class: 'value range'}, nameCell(name), h('div', {class: 'dual'}, bar, a, b), h('div', {class: 'pair'}, numberInput(name + ' Min', low, l.max, v => v.ranges[name][0], setMin, name + 'Min'), numberInput(name + ' Max', low, l.max, v => v.ranges[name][1], setMax, name + 'Max')));
    live.push((v, o) => {
        const [x, y] = v.ranges[name], part = n => Math.min(100, Math.max(0, (n - low) / (l.max - low) * 100));
        a.value = x; b.value = y;
        a.style.zIndex = part(x) > 50 ? 2 : 1;          // so that both ends can be taken when they meet at one side
        b.style.zIndex = part(x) > 50 ? 1 : 2;
        bar.style.left = part(Math.min(x, y)) + '%';
        bar.style.width = part(Math.max(x, y)) - part(Math.min(x, y)) + '%';
        mark(row, name, o);
    });
    return row;
}

// ----- traits
const effectText = t => Object.entries(GE.effects(t)).map(([n, x]) => n + ' ' + (x > 0 ? '+' : '') + x).join(', ');
const traitText = t => GE.texts().traits[t.name] || t.desc;
const FILE_ORDER = ['Mental', 'Social', 'Skills', 'Figure', 'Physical', 'Jobs', 'Magic', 'Species', 'Sexual', 'TattoosPiercings', 'Defects', 'Addiction', 'Diseases', 'Other'];
let traitFind = '', itemFind = '';
function traitsTab(v, o) {
    const random = v.kind === 'random', version = o.file.version, chosen = h('div'), offer = h('div', {class: 'scroll'}), heading = h('h3');
    let signature = null;
    live.push((w, x) => {
        const sig = JSON.stringify(w.traits.map(t => [t.index, t.name])) + (random ? '' : w.virginAttr);
        if (sig === signature) return;
        signature = sig;
        heading.textContent = random ? GE.t('Možné vlastnosti ({0})', w.traits.length) : GE.t('Její vlastnosti ({0})', w.traits.length);
        const list = w.traits.map(t => GE.traitAs(t.name));
        chosen.replaceChildren(...w.traits.map((t, i) => {
            const trait = list[i], against = trait ? list.filter((p, j) => p && j !== i && p !== trait && GE.conflict(p, trait)).map(p => p.name) : [];
            const blocked = !random && trait && w.blocked.find(b => b.trait === trait);
            return h('div', {class: 'entry'}, h('div', {class: 'grow', title: trait ? trait.desc : ''}, t.name === null ? GE.t('(bez názvu)') : t.name, h('small', null, trait ? [traitText(trait), effectText(trait)].filter(Boolean).join(' · ') : GE.t('Hra tuto vlastnost nezná')),
                blocked ? h('small', {class: 'warn'}, GE.t('Neúčinkuje, přebíjí ji {0}', blocked.by.name)) : against.length ? h('small', {class: random ? '' : 'warn'}, GE.t('Vylučuje se s: {0}', against.join(', '))) : null),
            random ? [percentInput(t.index, 'traits', t.name || ''), '%'] : null,
            h('button', {class: 'small', 'aria-label': GE.t('Odebrat {0}', t.name), onclick: () => { changeGirl(S.sel, s => GE.removeChild(s, t.index)); refresh(); }}, GE.t('Odebrat')));
        }), w.traits.length ? '' : h('p', {class: 'note'}, GE.t('Zatím žádné. Vyber je vpravo.')));
        fill();
    });
    function fill() {
        const w = viewOf(find(S.sel)), mine = w.traits.map(t => GE.traitAs(t.name)).filter(Boolean), words = lower(traitFind).split(/\s+/).filter(Boolean);
        const hits = D.traits.filter(t => !GE.RETIRED.includes(lower(t.name)) && !mine.includes(t) && words.every(x => lower(t.name + ' ' + traitText(t) + ' ' + t.desc).includes(x)));
        const files = FILE_ORDER.concat(D.traits.map(t => t.file)).filter((f, i, all) => all.indexOf(f) === i);
        offer.replaceChildren(...files.flatMap(f => {
            const group = hits.filter(t => t.file === f);
            return group.length ? [h('h3', null, GE.texts().files[f] || f), ...group.map(t => {
                const against = mine.filter(p => GE.conflict(p, t)).map(p => p.name);
                return h('div', {class: 'entry'}, h('div', {class: 'grow', title: t.desc}, t.name, h('small', null, [traitText(t), effectText(t)].filter(Boolean).join(' · ')),
                    against.length ? h('small', {class: 'warn'}, GE.t('Vylučuje se s: {0}', against.join(', '))) : null),
                h('button', {class: 'small', 'aria-label': GE.t('Přidat {0}', t.name), onclick: () => {
                    changeGirl(S.sel, s => GE.addChild(s, 'Trait', random ? {Name: t.name, Percent: 50} : {Name: t.name}));
                    refresh();
                }}, GE.t('Přidat')));
            })] : [];
        }), hits.length ? '' : h('p', {class: 'note'}, GE.t('Nic takového hra nemá.')));
    }
    return h('div', {class: 'split'}, h('div', {class: 'box'}, heading, chosen), h('div', {class: 'box col'}, h('input', {type: 'search', placeholder: GE.t('Hledat vlastnost česky i anglicky'), 'aria-label': GE.t('Hledat vlastnost'), value: traitFind, oninput: e => { traitFind = e.target.value; fill(); }}), offer));
}
function percentInput(index, list, name) {
    const input = numberInput(GE.t('Pravděpodobnost {0}', name), 0, 100, v => { const t = v[list].find(x => x.index === index); return t ? t.percent : ''; }, (s, n) => GE.setChild(s, index, {Percent: n}), list + index);
    input.classList.add('pct');
    const o = find(S.sel), t = o && viewOf(o)[list].find(x => x.index === index);
    input.value = t ? t.percent : '';
    return input;
}

// ----- items
function itemsTab(v) {
    const random = v.kind === 'random', chosen = h('div'), offer = h('div', {class: 'scroll'}), heading = h('h3');
    let signature = null;
    live.push(w => {
        const sig = JSON.stringify(w.items.map(t => [t.index, t.name]));
        if (sig === signature) return;
        signature = sig;
        heading.textContent = random ? GE.t('Možné předměty ({0})', w.items.length) : GE.t('Její předměty ({0})', w.items.length);
        chosen.replaceChildren(...w.items.map(t => {
            const item = GE.item(t.name);
            return h('div', {class: 'entry'}, h('div', {class: 'grow'}, t.name === null ? GE.t('(bez názvu)') : t.name, h('small', null, item ? itemKind(item[1]) + ' · ' + item[2] : GE.t('Hra tento předmět nezná'))),
                random ? [percentInput(t.index, 'items', t.name || ''), '%'] : null, h('button', {class: 'small', 'aria-label': GE.t('Odebrat {0}', t.name), onclick: () => { changeGirl(S.sel, s => GE.removeChild(s, t.index)); refresh(); }}, GE.t('Odebrat')));
        }), w.items.length ? '' : h('p', {class: 'note'}, GE.t('Zatím žádné. Oblečení a zbraně si dívka rovnou nasadí.')));
    });
    function fill() {
        const words = lower(itemFind).split(/\s+/).filter(Boolean);
        const hits = D.items.filter(i => words.every(x => lower(i[0] + ' ' + i[1] + ' ' + itemKind(i[1]) + ' ' + i[2]).includes(x)));
        offer.replaceChildren(h('p', {class: 'note'}, hits.length > 80 ? GE.t('Prvních 80 z {0}, upřesni hledání.', hits.length) : GE.t('{0} nalezeno', hits.length)), ...hits.slice(0, 80).map(i => h('div', {class: 'entry'}, h('div', {class: 'grow'}, i[0], h('small', null, itemKind(i[1]) + ' · ' + i[2])),
            h('button', {class: 'small', 'aria-label': GE.t('Přidat {0}', i[0]), onclick: () => { changeGirl(S.sel, s => GE.addChild(s, 'Item', random ? {Name: i[0], Percent: 50} : {Name: i[0]})); refresh(); }}, GE.t('Přidat')))));
    }
    fill();
    return h('div', {class: 'split'}, h('div', {class: 'box'}, heading, chosen), h('div', {class: 'box col'}, h('input', {type: 'search', placeholder: GE.t('Hledat předmět, třeba zbraň nebo Combat'), 'aria-label': GE.t('Hledat předmět'), value: itemFind, oninput: e => { itemFind = e.target.value; fill(); }}), offer));
}

// ----- the rest of the file
function moreTab(v, o) {
    const box = h('div', {class: 'col', style: 'gap:18px;max-width:1000px'}), redo2 = f => { changeGirl(S.sel, f); render(); };
    const edit = (label, value, set) => h('input', {class: 'grow', value: value || '', placeholder: label, 'aria-label': label, onchange: e => { const text = e.target.value; changeGirl(S.sel, s => set(s, text)); refresh(); }});
    const bin = f => h('button', {class: 'small', onclick: () => redo2(f)}, GE.t('Odebrat'));
    if (v.kind === 'unique') {
        box.append(h('div', {class: 'col'}, h('h3', null, GE.t('Pevně dané dcery')), h('p', {class: 'note'}, GE.t('Jména dívek, které hra použije, když se jí narodí dcera (Canonical_Daughters).')),
            v.daughters.map(d => h('div', {class: 'row'}, edit(GE.t('Jméno dcery'), d.name, (s, t) => GE.setChild(s, d.index, {Name: t})), bin(s => GE.removeChild(s, d.index)))),
            h('div', null, h('button', {onclick: () => redo2(s => GE.addChild(s, 'Canonical_Daughters', {Name: ''}))}, GE.t('Přidat dceru')))));
    }
    if (v.kind === 'unique' || v.version) {
        const set = (t, name) => (s, text) => v.kind === 'unique' ? GE.setTrigger(s, t.index, {[name]: text}) : GE.setChild(s, t.index, {[name]: text});
        box.append(h('div', {class: 'col'}, h('h3', null, GE.t('Vlastní události')), h('p', {class: 'note'}, GE.t('Skript .lua ze složky Resources/Scripts a jeho funkce. Když neexistují, hra událost přeskočí.')),
            v.triggers.map(t => h('div', {class: 'row'}, edit(GE.t('Událost'), t.event, set(t, 'Name')), edit(GE.t('Skript'), t.script, set(t, 'Script')), edit(GE.t('Funkce'), t.fn, set(t, 'Function')),
                bin(s => v.kind === 'unique' ? GE.setTrigger(s, t.index, null) : GE.removeChild(s, t.index)))),
            h('div', null, h('button', {onclick: () => redo2(s => v.kind === 'unique' ? GE.setTrigger(s, -1, {Name: 'girl:meet:town', Script: 'MeetTownDefault.lua', Function: 'MeetTown'}) : GE.addChild(s, 'Trigger', {Name: '', Script: '', Function: ''}))}, GE.t('Přidat událost')))));
    }
    if (v.version && v.traits.length) box.append(h('div', {class: 'col'}, h('h3', null, GE.t('Vrozené a spící vlastnosti')), h('p', {class: 'note'}, GE.t('Procenta, že je vlastnost vrozená (dědí se) a že vrozená spí (neúčinkuje). Prázdné pole nechá rozhodnout hru.')),
        v.traits.map(t => h('div', {class: 'row'}, h('span', {style: 'width:220px'}, t.name || ''), [['Inherent', GE.t('Vrozená %'), t.inherent], ['Dormant', GE.t('Spící %'), t.dormant]].map(([a, label, value]) =>
            h('input', {type: 'number', min: 0, max: 100, placeholder: label, 'aria-label': label + ' ' + t.name, value: value < 0 ? '' : value, onchange: e => { const n = e.target.value; changeGirl(S.sel, s => GE.setChild(s, t.index, {[a]: n === '' ? null : Math.min(100, Math.max(0, Math.round(+n)))})); refresh(); }}))))));
    if (v.unknownAttrs.length || v.unknownTags.length || (v.unknownStats || []).length)
        box.append(h('div', {class: 'col'}, h('h3', null, GE.t('Co hra nečte')), h('p', {class: 'note'}, GE.t('Zůstane v souboru tak, jak je.')),
            h('div', {class: 'chips'}, v.unknownAttrs.map(a => h('span', {class: 'chip'}, a.name + '="' + a.value + '"' + (a.obsolete ? GE.t(' (zastaralé)') : ''))), (v.unknownStats || []).map(u => h('span', {class: 'chip'}, GE.t('{0} {1} až {2}{3}', u.name, u.min, u.max, u.obsolete ? GE.t(' (zastaralé)') : '')))),
            v.unknownTags.map(t => h('pre', null, t))));
    const source = h('pre', {tabIndex: 0});
    live.push((w, x) => { source.textContent = x.girl.src; });
    box.append(h('details', null, h('summary', null, GE.t('Zápis v souboru')), source));
    return box;
}

// ----- ten girls of the type
function tryTab(v, o) {
    const table = h('div', {class: 'col', style: 'gap:18px'});
    const draw = w => {
        const rng = GE.rng('try' + S.sample), girls = Array.from({length: 10}, () => GE.roll(w, rng));
        const cols = ['Beauty', 'Charisma', 'Intelligence', 'Constitution', 'Agility', 'Combat', 'Magic', 'Service'];
        const count = new Map(), total = 2000, dice = GE.rng('often' + S.sample);
        for (let i = 0; i < total; ++i) for (const t of GE.roll(w, dice).traits) count.set(t.name, (count.get(t.name) || 0) + 1);
        const wish = new Map(w.traits.map(t => [GE.traitAs(t.name), t.percent]).filter(e => e[0]).map(e => [e[0].name, e[1]]));
        for (const n of wish.keys()) if (!count.has(n)) count.set(n, 0);
        table.replaceChildren(h('div', {style: 'overflow-x:auto'}, h('table', null, h('thead', null, h('tr', null, h('th', null, GE.t('Jméno')), h('th', {class: 'num'}, GE.t('Věk')), cols.map(c => h('th', {class: 'num', title: meaning(c)}, c)), h('th', null, GE.t('Účinné vlastnosti')))),
            h('tbody', null, girls.map(g => h('tr', null, h('td', null, g.name), h('td', {class: 'num'}, g.result.Age), cols.map(c => h('td', {class: 'num'}, g.result[c])), h('td', null, g.traits.map(t => t.name).join(', ') + (g.items.length ? ' · ' + g.items.join(', ') : ''))))))),
        h('div', null, h('h3', null, GE.t('Jak často vlastnost opravdu účinkuje')), h('p', {class: 'note'}, GE.t('Z {0} losování. Méně než zadaná procenta vychází, když ji přebije jiná vlastnost nebo když zůstane vrozená, ale spící. Závislosti přidává hra sama.', total)),
            h('table', {style: 'max-width:760px'}, h('tbody', null, Array.from(count).sort((a, b) => b[1] - a[1]).map(([n, c]) => h('tr', null, h('td', {style: 'width:200px'}, n), h('td', {class: 'num', style: 'width:70px'}, (c / total * 100).toFixed(c && c < total / 100 ? 1 : 0).replace('.', ',') + ' %'),
                h('td', {class: 'dim', style: 'width:120px'}, wish.has(n) ? GE.t('zadáno {0} %', wish.get(n)) : GE.t('přidává hra')), h('td', {style: 'vertical-align:middle'}, h('span', {class: 'bar', style: 'width:' + c / total * 100 + '%'}))))))));
    };
    live.push(draw);
    return h('div', {class: 'col'}, h('div', null, h('button', {onclick: () => { ++S.sample; refresh(); }}, GE.t('Losovat znovu'))), table);
}

// ------------------------------------------------------------------------------------------------- the generator
function traitPicker(label, key) {
    const p = S.params, chips = h('div', {class: 'chips'});
    const fill = () => chips.replaceChildren(...p[key].map(n => h('button', {type: 'button', class: 'chip', title: GE.t('Odebrat'), 'aria-label': GE.t('Odebrat {0}', n), onclick: () => { p[key] = p[key].filter(x => x !== n); fill(); }}, n + ' ✕')));
    const input = h('input', {placeholder: GE.t('Napiš název vlastnosti'), list: 'gentraits', 'aria-label': label, onchange: () => {
        const t = GE.trait(input.value.trim());
        if (!t) { if (input.value.trim()) toast(GE.t('Vlastnost {0} hra nezná.', input.value)); return; }
        if (!G.allowed(t)) { toast(GE.t('{0} generátor nepoužívá. Přidáš ji ručně v editoru.', t.name)); return; }
        if (!p[key].includes(t.name)) p[key] = p[key].concat(t.name);
        input.value = '';
        fill();
    }});
    fill();
    return h('div', {class: 'col', style: 'gap:4px'}, h('span', {class: 'note'}, label), input, chips);
}
function generatorView() {
    const p = S.params;
    const select = (label, key, options) => h('label', {class: 'f'}, h('span', null, label), h('select', {onchange: e => { p[key] = e.target.value; }}, options.map(([value, text]) => h('option', {value, selected: String(p[key]) === value}, text))));
    const num = (label, key, min, max) => h('input', {type: 'number', min, max, value: p[key], 'aria-label': label, style: 'width:100%', onchange: e => { p[key] = Math.min(max, Math.max(min, Math.round(+e.target.value) || min)); e.target.value = p[key]; }});
    const seg = (label, key, options) => h('div', {class: 'seg', role: 'group', 'aria-label': label}, options.map(([value, text]) => h('button', {type: 'button', class: p[key] === value ? 'on' : '', 'aria-pressed': String(p[key] === value), onclick: () => { p[key] = value; render(); }}, text)));
    const unique = p.kind === 'unique';
    const seed = h('input', {class: 'grow', value: p.seed, 'aria-label': GE.t('Semínko'), onchange: e => { p.seed = e.target.value.trim() || '1'; }});
    const ages = h('div', {style: 'display:grid;grid-template-columns:1fr auto 1fr;gap:8px;align-items:center'}, num(GE.t('Věk od'), 'ageMin', 18, 100), GE.t('až'), num(GE.t('Věk do'), 'ageMax', 18, 100)), high = h('div', {class: 'row', role: 'status'}, h('span', {class: 'warn grow'}, GE.t('Věk sahá nad {0}.', GE.HIGH_AGE)), h('button', {type: 'button', class: 'small', onclick: () => {
        p.ageMax = GE.HIGH_AGE; p.ageMin = Math.min(p.ageMin, GE.HIGH_AGE);
        [p.ageMin, p.ageMax].forEach((x, i) => { ages.querySelectorAll('input')[i].value = x; });
        checkAge();
    }}, GE.t('Snížit na {0}', GE.HIGH_AGE)));
    const checkAge = () => { high.style.display = p.ageMax > GE.HIGH_AGE ? '' : 'none'; };
    ages.addEventListener('change', checkAge);
    checkAge();
    const form = h('div', {id: 'form'}, seg(GE.t('Druh'), 'kind', [['unique', GE.t('Unikátní dívky')], ['random', GE.t('Generické typy')]]),
        h('label', {class: 'f'}, h('span', null, GE.t('Počet (1 až 50)')), num(GE.t('Počet'), 'count', 1, 50)),
        select(GE.t('Zaměření'), 'focus', G.FOCUS.map(f => [f.id, f.label]).concat([['random', GE.t('Náhodné')]])),
        select(GE.t('Síla'), 'power', G.POWER.map(x => [x.id, x.label])), select(GE.t('Původ'), 'origin', G.ORIGIN.map(o => [o.id, o.label]).concat([['random', GE.t('Náhodný (z větší části lidé)')]])),
        unique ? select(GE.t('Kde ji potkáš'), 'status', GE.STATUS.map(s => [s.id, s.label])) : select(GE.t('Kde se typ objeví'), 'place', [['', GE.t('Všude ve městě')]].concat(GE.PLACES.map(x => [x.id, GE.t('Jen {0}', ({Catacomb: GE.t('v katakombách'), Arena: GE.t('v aréně'), YourDaughter: GE.t('jako tvoje dcera')})[x.id])]))),
        h('div', {class: 'col', style: 'gap:3px'}, h('span', {class: 'note'}, GE.t('Věk (nejméně 18)')), ages, high),
        unique ? null : select(GE.t('Rozdíly mezi dívkami'), 'width', [['10', GE.t('Malé (rozsah 10)')], ['20', GE.t('Střední (rozsah 20)')], ['36', GE.t('Velké (rozsah 36)')]]),
        traitPicker(GE.t('Musí mít'), 'must'), traitPicker(GE.t('Nesmí mít'), 'mustNot'),
        h('label', {class: 'f'}, h('span', null, GE.t('Semínko: stejné dá stejný výsledek')), h('div', {class: 'row', style: 'flex-wrap:nowrap'}, seed, h('button', {type: 'button', onclick: () => { p.seed = String(Math.floor(Math.random() * 1e6)); seed.value = p.seed; }}, GE.t('Jiné')))),
        h('button', {class: 'main', onclick: () => run()}, GE.t('Vygenerovat')),
        h('datalist', {id: 'gentraits'}, D.traits.filter(G.allowed).map(t => h('option', {value: t.name}, traitText(t)))));
    const results = h('div', {id: 'results'});
    fillResults(results);
    return h('div', {id: 'gen'}, form, results);
}
function run() {
    const p = JSON.parse(JSON.stringify(S.params));
    p.width = +p.width;
    const problem = G.problem(p);
    if (problem) { toast(problem); return; }
    S.made = G.generate(p, nameCount.keys());
    S.madeWith = p;
    S.skip = new Set();
    render();
}
function fillResults(box) {
    const p = S.madeWith;
    if (!S.made.length) {
        box.append(h('div', {class: 'empty'}, h('h2', null, GE.t('Zatím tu nikdo není')), h('p', null, GE.t('Nastav vlevo, koho chceš, a zmáčkni Vygenerovat. Stačí i výchozí nastavení.')),
            h('p', {class: 'note'}, GE.t('Hodnoty vycházejí z dívek, které už ve hře jsou. Do souboru se nic nezapíše, dokud výsledek nepřidáš a neuložíš.'))));
        return;
    }
    const chosen = () => S.made.filter(g => !S.skip.has(g.index));
    box.append(h('div', {class: 'row'}, h('h2', {class: 'grow'}, p.kind === 'unique' ? GE.t('Vygenerované dívky') : GE.t('Vygenerované typy')),
        h('button', {onclick: () => { S.made.forEach((g, i) => { if (!S.skip.has(g.index)) S.made[i] = G.again(p, S.made, i, nameCount.keys()); }); render(); }}, GE.t('Přegenerovat vybrané')),
        h('button', {class: 'main', disabled: !chosen().length, onclick: guard(async () => {
            const picker = filePicker(p.kind), clash = chosen().filter(g => nameCount.has(lower(g.name)));
            if (clash.length) { toast(GE.t('Jméno {0} už v otevřených souborech je. Přegeneruj ho.', clash[0].name)); return; }
            if (!await ask(GE.t('Přidat vybrané ({0})', chosen().length), h('div', {class: 'col'}, picker.el, h('p', {class: 'note'}, GE.t('Na disk se zapíšou až tlačítkem {0}.', F.canSave() ? GE.t('Uložit') : GE.t('Stáhnout změněné')))), [['ok', GE.t('Přidat')]], picker.problem)) return;
            const list = chosen().map(g => G.write(p, g));
            S.made = S.made.filter(g => S.skip.has(g.index));
            add(p.kind, list, picker.value(), 0);
            toast(GE.t('Přidáno: {0}. Zkontroluj a ulož.', list.length));
        })}, GE.t('Přidat vybrané ({0})', chosen().length))),
    h('p', {class: 'note'}, GE.t('Zamkni, co se ti líbí, a zbytek nech vygenerovat znovu.')), h('div', {class: 'cards'}, S.made.map((g, i) => card(p, g, i))));
}
function card(p, g, i) {
    const src = G.write(p, g), v = GE.view(src, p.kind, 0), focus = G.FOCUS.find(f => f.id === g.focus), origin = G.ORIGIN.find(o => o.id === g.origin);
    const value = n => p.kind === 'unique' ? v.result[n] : v.ranges[n].join('–');
    const strong = Object.keys(focus.skills).filter(n => focus.skills[n] > 0).slice(0, 4), stats = Object.keys(focus.stats).filter(n => focus.stats[n] > 0).slice(0, 4);
    const line = list => list.map(n => h('span', {title: meaning(n)}, n, h('b', null, value(n))));
    return h('article', {class: 'card'}, h('div', {class: 'row', style: 'flex-wrap:nowrap'}, h('input', {type: 'checkbox', checked: !S.skip.has(g.index), 'aria-label': GE.t('Přidat {0}', g.name), onchange: e => { if (e.target.checked) S.skip.delete(g.index); else S.skip.add(g.index); render(); }}),
        h('h3', {class: 'grow'}, g.name), h('button', {class: 'small', onclick: () => { S.made[i] = G.again(p, S.made, i, nameCount.keys()); render(); }}, GE.t('Přegenerovat'))),
    h('p', {class: 'note'}, GE.t('{0} · {1} · věk {2}', focus.label, origin.label, g.age.join(GE.t(' až ')))), h('p', null, g.desc),
    h('div', {class: 'nums'}, line(stats), line(strong)),
    h('div', {class: 'chips'}, g.traits.map(t => h('span', {class: 'chip', title: traitText(GE.trait(t.name))}, t.name + (p.kind === 'random' ? ' ' + t.percent + ' %' : '')))),
    h('div', {class: 'locks'}, h('span', {class: 'dim'}, GE.t('Zamknout:')), G.PARTS.map(part => h('label', null, h('input', {type: 'checkbox', checked: g.locked.includes(part.id), onchange: e => { g.locked = e.target.checked ? g.locked.concat(part.id) : g.locked.filter(x => x !== part.id); }}), part.label))));
}
setLanguage(keptLanguage());
render();
start();
})(typeof globalThis !== 'undefined' ? globalThis : this);

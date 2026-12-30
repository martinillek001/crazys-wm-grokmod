// The page. The state is a list of files that is never changed in place, so undo is the list as it was before.
(function (root) {
'use strict';
if (typeof document === 'undefined' || !document.getElementById('data')) return;
const GE = root.GE, G = GE.G, F = GE.F;
GE.setData(JSON.parse(document.getElementById('data').textContent));
const D = GE.D, CS = D.cs, lower = s => s.toLowerCase();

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
const number = (n, one, few, many) => n + ' ' + (n === 1 ? one : n >= 2 && n <= 4 ? few : many);
const girlsWord = n => number(n, 'dívka', 'dívky', 'dívek');
const itemsCs = {Food: 'jednorázové', Misc: 'různé', Dress: 'šaty', Ring: 'prsten', Weapon: 'zbraň', Armband: 'náramek', Necklace: 'náhrdelník', Underwear: 'prádlo', Shoes: 'boty', 'Small Weapon': 'malá zbraň', Hat: 'klobouk', Armor: 'zbroj', Helmet: 'helma', Shield: 'štít', Glasses: 'brýle', Swimsuit: 'plavky', 'Combat Shoes': 'bojové boty'};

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
const checks = new Map();
let nameCount = new Map();
function issuesOf(o) {
    const twice = nameCount.get(lower(viewOf(o).name)) > 1, key = o.file.kind + o.file.version + twice + o.girl.src;
    let list = checks.get(key);
    if (!list) {
        if (checks.size > 4000) checks.clear();
        checks.set(key, list = GE.check(o.girl.src, o.file.kind, o.file.version, {names: nameCount}));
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
            h('div', {class: 'row', style: 'justify-content:flex-end'},
                h('button', {type: 'button', onclick: () => box.close()}, buttons.length ? 'Zrušit' : 'Zavřít'),
                buttons.map(([value, label], i) => h('button', {value, class: i === 0 ? 'main' : ''}, label)))));
        document.body.append(box);
        box.showModal();
        // Enter in a field means the main button
        box.addEventListener('keydown', e => { if (e.key === 'Enter' && e.target.tagName === 'INPUT') { e.preventDefault(); box.querySelector('button.main').click(); } });
    });
}
const failed = e => { if (e && e.name === 'AbortError') return; console.error(e); toast('Nepovedlo se: ' + (e && e.message || e)); };
const guard = f => (...a) => Promise.resolve().then(() => f(...a)).catch(failed);

// ------------------------------------------------------------------------------------------------- opening and saving
const canLeave = async () => !dirtyFiles().length || await ask('Zahodit neuložené změny?',
    h('p', null, 'Neuložené jsou tyto soubory: ' + dirtyFiles().map(f => f.name).join(', ') + '.'), [['yes', 'Zahodit a otevřít jiné']]) === 'yes';
function take(files, replace, note = '') {
    if (!files.length) { toast('Nebyl nalezen žádný soubor .girlsx ani .rgirlsx.' + note); return; }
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
    if (broken.length) ask('Některé soubory nejdou přečíst', h('div', {class: 'col'}, broken.map(f => h('p', null, h('b', null, f.path), ': ' + f.error))), []);
    else toast('Otevřeno: ' + number(files.length, 'soubor', 'soubory', 'souborů') + ', ' + girlsWord(files.reduce((n, f) => n + GE.girlsOf(f.parts).length, 0)) + '.' + note);
}
const openFolder = guard(async () => {
    if (!await canLeave()) return;
    await readFolder(await root.showDirectoryPicker({id: 'characters', mode: 'readwrite'}));
});
/// Reads the girls of the game in this folder. others: folders outside of it that were picked before.
/// alone: nobody has clicked, so no questions; returns false if one would be needed
async function readFolder(picked, others = {}, alone = false) {
    toast('Hledám soubory dívek…');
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
    if (!use.length) { toast('Bez složky z config.xml není co načíst.'); return true; }
    const files = await F.readFolders(use.map(f => f.handle), n => toast('Hledám soubory dívek… ' + n));
    if (alone && S.files.length) return true;
    if (files.length || found.config) { S.dir = use[0].handle; if (picked !== F.game) F.keepFolder({dir: picked, others: keep}); }
    const standard = p => /^(\.[\\/])?resources[\\/]characters[\\/]?$/i.test(p);
    take(files, true, (found.named && !use.every(f => standard(f.path)) ? ' Podle config.xml: ' + use.map(f => f.path).join(', ') + '.' : '') +
        (found.missing.length ? ' Složka ' + found.missing.join(', ') + ' z config.xml neexistuje.' : ''));
    return true;
}
/// A folder outside of the game: the browser needs a permission of its own for it, and the first time somebody has to pick it
async function outsideFolder(f) {
    if (f.handle) {
        try { if (await f.handle.requestPermission({mode: 'readwrite'}) === 'granted') return f.handle; } catch (e) { console.warn(e); }      // too long since the click
        const again = await ask('Dívky jsou mimo složku hry', h('p', null, 'Podle config.xml je hra čte ze složky ' + f.path + '. Prohlížeč se zeptá, jestli do ní smí.'), [['yes', 'Povolit']]);
        return again && await f.handle.requestPermission({mode: 'readwrite'}) === 'granted' ? f.handle : null;
    }
    const last = f.path.split(/[\\/]/).filter(x => x && !/^(\.+|[a-z]:)$/i.test(x)).pop();
    for (let wrong = ''; ;) {
        if (!await ask('Dívky jsou mimo složku hry', h('div', {class: 'col'}, h('p', null, 'Podle config.xml je hra čte ze složky ' + f.path + '. Prohlížeč ji nesmí otevřít sám, proto ji jednou vyber.'),
            wrong ? h('p', {class: 'error'}, wrong) : null), [['yes', 'Vybrat složku']])) return null;
        try {
            const dir = await root.showDirectoryPicker({id: 'outside', mode: 'readwrite'});
            if (!last || lower(dir.name) === lower(last)) return dir;
            wrong = 'Vybraná složka se jmenuje ' + dir.name + ', ale hra čte ' + last + '.';
        } catch (e) { if (e.name !== 'AbortError') throw e; }
    }
}
/// The folder from the last time: read at once if the browser allows it, otherwise after one click on the first screen
let kept = null;
const lost = e => { kept = null; F.forgetFolder(); render(); toast('Složku z minula už nejde přečíst, vyber ji znovu.'); console.warn(e); };
const openKept = guard(async () => {
    if (await kept.dir.requestPermission({mode: 'readwrite'}) !== 'granted') { toast('Bez povolení prohlížeče editor složku nepřečte.'); return; }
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
        types: [{description: 'Soubory dívek', accept: {'application/x-girls': ['.girlsx', '.rgirlsx']}}]});
    const fresh = [];
    for (const handle of handles) {
        let open = false;
        for (const f of S.files) { const d = F.disk.get(f.id); if (d && d.handle && await d.handle.isSameEntry(handle)) open = true; }
        if (!open) fresh.push(handle);
    }
    if (!fresh.length) { toast('Soubor už je otevřený.'); return; }
    take(await F.openHandles(fresh), false);
});
$('upload').addEventListener('change', guard(async e => {
    const files = await F.openUploads(e.target.files);
    e.target.value = '';
    const open = files.filter(f => S.files.some(o => lower(o.name) === lower(f.name)));
    const fresh = files.filter(f => !open.includes(f));
    if (!fresh.length && open.length) { toast('Soubor ' + open[0].name + ' už je otevřený.'); return; }
    take(fresh, false);
}));

/// Saves all files, or only the one with this id
const save = guard(async only => {
    const wanted = () => dirtyFiles().filter(f => !Number.isInteger(only) || f.id === only);
    if (!wanted().length) { toast('Není co ukládat.'); return; }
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
                if (await ask('Soubor se mezitím změnil', h('p', null, file.name + ' změnil jiný program od chvíle, kdy byl tady otevřen. Přepsáním se jeho změny ztratí, zůstanou jen v záloze.'), [['yes', 'Přepsat']]) !== 'yes') break;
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
        await ask('Něco se neuložilo', h('div', {class: 'col'}, problems.map(p => h('p', {class: 'error'}, p)),
            blocked.slice(0, 12).map(b => h('div', {class: 'entry'}, h('span', {class: 'grow'}, h('b', null, GE.view(b.girl.src, b.file.kind, b.file.version).name || '(beze jména)'), ' (' + b.file.name + '): ' + b.issue.text),
                h('button', {type: 'button', class: 'small', onclick: e => { S.sel = b.girl.id; S.view = 'edit'; S.tab = b.issue.tab; e.target.closest('dialog').close(); render(); }}, 'Ukázat'))),
            blocked.length > 12 ? h('p', null, 'A dalších ' + (blocked.length - 12) + '.') : null, done.length ? h('p', null, 'Uloženo: ' + done.join(', ')) : null), []);
        return;
    }
    toast([done.length ? 'Uloženo: ' + done.join(', ') + '.' : '', down.length ? 'Staženo: ' + down.join(', ') + (F.game ? '. Spouštěč editoru už neběží, soubor přesuň do složky ' + S.dir.path + ' a editor spusť znovu.' : '. Přesuň do složky Resources/Characters.') : '',
        backups.length ? 'Původní verze je v záloze ' + backups[0] + (backups.length > 1 ? ' a v dalších' : '') + '.' : '', raised ? 'Věk pod 18 byl zvednut na 18 (' + girlsWord(raised) + ').' : ''].filter(Boolean).join(' '));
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
    const start = lower(freeFile(kind === 'unique' ? 'Moje divky' : 'Moje typy', kind));
    const files = S.files.filter(f => f.kind === kind && !f.error && !F.isStar(f) && f.id !== except && (version === undefined || f.version === version));
    const select = h('select', {class: 'grow', onchange: show}, h('option', {value: ''}, 'Nový soubor'), files.map(f => h('option', {value: f.id}, f.path)));
    const name = h('input', {class: 'grow', value: start[0].toUpperCase() + start.slice(1).replace(/\.r?girlsx$/, ''), 'aria-label': 'Název nového souboru'});
    const newer = h('input', {type: 'checkbox'});
    const nameRow = h('div', {class: 'row'}, name, h('span', {class: 'dim'}, extension(kind)));
    const newerRow = kind === 'random' && version === undefined ? h('label', {class: 'check note'}, newer, h('span', null, 'Vlastní váha pro každé místo výskytu (formát verze 1). Potřebuje hru s opravou z konce prosince 2026, ve starší se typ skoro neobjeví.')) : null;
    const note = h('p', {class: 'note'});
    function show() {
        nameRow.style.display = select.value ? 'none' : '';
        if (newerRow) newerRow.style.display = select.value ? 'none' : '';
        note.textContent = kind === 'random' ? 'Změny typů platí i v rozehrané hře, ale jen pro nově vylosované dívky.' :
            select.value ? 'Rozehraná hra už tento soubor nejspíš načetla, takže v ní se dívka neobjeví. Uvidíš ji v nové hře.' :
                'Nový soubor s novým názvem načte i rozehraná hra. Hra si totiž pamatuje názvy souborů, které už četla.';
    }
    show();
    const full = () => name.value.trim().replace(/\.r?girlsx$/i, '') + extension(kind);
    return {el: h('div', {class: 'col'}, select, nameRow, newerRow, note), value: () => select.value ? {id: +select.value} : {name: full(), version: version === undefined ? (newer.checked ? 1 : 0) : version},
        problem: () => {
            if (select.value) return null;
            const bad = GE.nameProblem(full().replace(/\.r?girlsx$/, ''));
            if (bad) return bad.replace('Jméno', 'Název souboru').replace(' Hra podle něj hledá složku s obrázky.', '');
            return S.files.some(f => lower(f.name) === lower(full())) ? 'Soubor ' + full() + ' už je otevřený. Hra rozlišuje soubory jen podle názvu, zvol jiný.' : null;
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
    let kind = 'unique', picker;
    const name = h('input', {class: 'grow', value: ''});
    const holder = h('div'), label = h('label');
    const refresh = () => { picker = filePicker(kind); holder.replaceChildren(picker.el); label.textContent = kind === 'unique' ? 'Jméno' : 'Název typu'; name.placeholder = kind === 'unique' ? 'třeba Anna Black' : 'třeba Harbour Guard'; };
    const radio = (value, text, note) => h('label', {class: 'check'}, h('input', {type: 'radio', name: 'kind', checked: kind === value, onchange: () => { kind = value; refresh(); }}), h('span', null, h('b', null, text), h('span', {class: 'dim'}, ' ' + note)));
    refresh();
    const answer = await ask('Nová dívka', h('div', {class: 'col'}, radio('unique', 'Unikátní dívka', 'jedna konkrétní postava'), radio('random', 'Generický typ', 'šablona, ze které hra losuje různé dívky'),
        h('div', {class: 'fields'}, label, name, h('label', {class: 'top'}, 'Soubor'), holder)), [['ok', 'Vytvořit']],
        () => GE.nameProblem(name.value.trim()) || (nameCount.has(lower(name.value.trim())) ? 'Toto jméno už někdo má.' : picker.problem()));
    if (!answer) return;
    const src = kind === 'unique' ? GE.newUnique(name.value.trim()) : GE.newRandom(name.value.trim());
    add(kind, [src], picker.value(), 0);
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
    if (F.isStar(o.file)) { copyStar(src, name); return; }
    commit(withFile(o.file.id, f => ({parts: GE.insertGirl(f.parts, {id, src}, o.girl.id)})));
    S.sel = id;
    render();
};
const copyStar = guard(async (src, name) => {
    const picker = filePicker('unique');
    if (await ask('Kopie hvězdy arény', h('div', {class: 'col'}, h('p', null, 'Složka ' + F.STARS + ' je jen pro 24 hvězd ligy. Kopie „' + name + '“ proto půjde do jiného souboru.'), picker.el), [['ok', 'Zkopírovat']], picker.problem))
        add('unique', [src], picker.value(), 0);
});
const remove = guard(async o => {
    if (await ask('Smazat ' + (viewOf(o).name || 'dívku') + '?', h('p', null, 'Zmizí ze souboru ' + o.file.name + '. Do uložení jde smazání vrátit tlačítkem Zpět.'), [['yes', 'Smazat']]) !== 'yes') return;
    const all = GE.girlsOf(o.file.parts), at = all.findIndex(g => g.id === o.girl.id), next = all[at + 1] || all[at - 1];
    commit(withFile(o.file.id, f => ({parts: GE.removeGirl(f.parts, o.girl.id)})));
    S.sel = next ? next.id : null;
    render();
});
const move = guard(async o => {
    const picker = filePicker(o.file.kind, o.file.version, o.file.id);
    if (!await ask('Přesunout do jiného souboru', h('div', {class: 'col'}, picker.el, h('p', {class: 'note'}, 'Obrázky zůstanou, kde jsou. Hra je hledá ve složce se jménem dívky vedle souboru, takže při přesunu do jiné složky přesuň i je.')), [['ok', 'Přesunout']], picker.problem)) return;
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
        const ok = await ask('Udělat z dívky generický typ', h('div', {class: 'fields'}, h('label', null, 'Název typu'), name, h('label', null, 'Odchylka hodnot ±'), spread, h('label', null, 'Vlastnosti s %'), chance, h('label', {class: 'top'}, 'Soubor'), picker.el),
            [['ok', 'Převést']], () => GE.nameProblem(name.value.trim()) || (nameCount.has(lower(name.value.trim())) ? 'Tento název už existuje.' : null) || (spread.value < 0 || spread.value > 50 ? 'Odchylka může být 0 až 50.' : chance.value < 1 || chance.value > 100 ? 'Pravděpodobnost může být 1 až 100.' : picker.problem()));
        if (ok) add('random', [GE.setAttr(GE.toRandom(o.girl.src, Math.round(+spread.value), Math.round(+chance.value)), 'Name', name.value.trim())], picker.value(), 0);
    } else {
        const picker = filePicker('unique'), seed = Date.now();
        const ok = await ask('Vylosovat z typu konkrétní dívku', h('div', {class: 'fields'}, h('label', {class: 'top'}, 'Soubor'), picker.el), [['ok', 'Vylosovat']], picker.problem);
        if (ok) add('unique', [GE.toUnique(o.girl.src, o.file.version, GE.rng('unique' + seed), nameCount)], picker.value(), 0);
    }
});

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
    $('top').replaceChildren(h('h1', null, 'Editor dívek'),
        h('div', {class: 'views'}, [['edit', 'Dívky'], ['gen', 'Generátor']].map(([id, text]) => h('button', {class: S.view === id ? 'on' : '', 'aria-pressed': String(S.view === id), onclick: () => { S.view = id; render(); }}, text))),
        F.game ? h('button', {onclick: readGame}, 'Načíst znovu') : F.canOpen() ? h('button', {onclick: openFolder}, 'Otevřít složku') : null, h('button', {onclick: openFiles}, 'Otevřít soubory'), h('button', {onclick: newGirl}, 'Nová dívka'),
        h('span', {class: 'grow'}), h('span', {class: dirty.length ? 'warn' : 'dim', id: 'dirty'}, dirty.length ? 'Neuloženo: ' + number(dirty.length, 'soubor', 'soubory', 'souborů') : S.files.length ? 'Vše uloženo' : ''),
        h('button', {onclick: undo, disabled: !S.past.length, title: 'Ctrl+Z'}, 'Zpět'), h('button', {onclick: redo, disabled: !S.future.length, title: 'Ctrl+Y'}, 'Znovu'),
        h('button', {class: 'main', onclick: save, disabled: !dirty.length, title: dirty.map(f => f.path).join('\n') || 'Ctrl+S'}, F.canSave() ? 'Uložit' : 'Stáhnout změněné'));
    document.title = (dirty.length ? '• ' : '') + 'Velvet Crown: editor dívek';
}
function emptyView() {
    return h('div', {class: 'empty'}, h('h2', null, 'Uprav dívky ze hry, nebo si vytvoř nové'),
        F.game ? h('p', null, 'Editor čte dívky ze hry v ' + F.game.path + '.') : kept ? h('p', null, 'Editor si pamatuje složku hry. Prohlížeč se jen zeptá, jestli do ní smí.') : F.canOpen() ? h('p', null, 'Otevři složku hry, ve které je config.xml. Podle něj editor najde složku s dívkami, i když je jinde. Prohlížeč se zeptá na povolení, protože editor bude soubory v ní měnit.') :
            h('p', null, 'Tenhle prohlížeč neumí ukládat přímo do složky. Soubory tu otevřeš a upravené si stáhneš. V Chromu nebo Edgi se ukládají rovnou.'),
        kept ? h('div', {class: 'row'}, h('button', {class: 'main', onclick: openKept}, 'Načíst dívky ze hry'), h('span', {class: 'note'}, 'Složka z minula: ' + kept.dir.name)) : null,
        F.game ? null : h('p', {class: 'note'}, 'Nechceš složku vybírat? Nahraj do složky hry i soubory Editor divek.cmd a GirlEditor.ps1 a editor spouštěj souborem Editor divek.cmd.'),
        h('div', {class: 'row'}, F.game ? h('button', {class: 'main', onclick: readGame}, 'Načíst dívky ze hry') : F.canOpen() ? h('button', {class: kept ? '' : 'main', onclick: openFolder}, kept ? 'Otevřít jinou složku' : 'Otevřít složku') : null, h('button', {onclick: openFiles, class: F.canOpen() ? '' : 'main'}, 'Otevřít soubory'),
            h('button', {onclick: () => { S.view = 'gen'; render(); }}, 'Vygenerovat nové dívky')),
        h('p', {class: 'note'}, 'Před prvním přepsáním souboru vznikne vedle něj záloha s koncovkou .zaloha. Nic se neposílá na internet.'));
}

// ------------------------------------------------------------------------------------------------- the list
function clearFilters() { S.find = S.fKind = S.fFile = S.fStatus = S.fTrait = ''; S.fBad = false; }
const placeText = v => v.kind === 'unique' ? GE.STATUS.find(s => s.id === v.status).cs : v.version ? 'vlastní místa' : v.places.length ? v.places.map(p => GE.PLACES.find(x => x.id === p).cs).join(', ') : 'všude';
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
        h('input', {class: 'wide', type: 'search', placeholder: 'Hledat jméno nebo popis', 'aria-label': 'Hledat', value: S.find, oninput: e => { S.find = e.target.value; renderRows(); }}),
        pick('fKind', 'Druh', [['', 'Všechny druhy'], ['unique', 'Unikátní'], ['random', 'Generické typy']]),
        pick('fStatus', 'Místo', [['', 'Všechna místa'], ['town', 'Město'], ['Arena', 'Aréna'], ['Catacombs', 'Katakomby'], ['Slave', 'Trh s otroky'], ['Is Daughter', 'Tvoje dcera']]),
        h('div', {class: 'wide', style: 'display:grid'}, pick('fFile', 'Soubor', [['', 'Všechny soubory (' + S.files.length + ')']].concat(S.files.map(f => [String(f.id), f.path + (f.error ? ' (nejde přečíst)' : '')])))),
        h('input', {type: 'search', placeholder: 'Vlastnost', 'aria-label': 'Vlastnost', list: 'alltraits', value: S.fTrait, oninput: e => { S.fTrait = e.target.value; renderRows(); }}),
        h('label', {class: 'check'}, h('input', {type: 'checkbox', checked: S.fBad, onchange: e => { S.fBad = e.target.checked; renderRows(); }}), 'Jen s nálezem'),
        h('datalist', {id: 'alltraits'}, D.traits.map(t => h('option', {value: t.name}))), h('span', {class: 'note wide', id: 'count'})), h('div', {id: 'rows'}));
    renderRows(box);
    return box;
}
function renderRows(box = document) {
    const rows = box.querySelector('#rows');
    if (!rows) return;
    const all = Array.from(everyGirl()), list = all.filter(shown), scroll = rows.scrollTop;
    box.querySelector('#count').textContent = list.length === all.length ? girlsWord(all.length) : list.length + ' z ' + girlsWord(all.length);
    rows.replaceChildren(...list.map(o => {
        const v = viewOf(o), issues = issuesOf(o), errors = issues.filter(i => i.level === 'error').length, warns = issues.filter(i => i.level === 'warn').length;
        return h('button', {class: 'girl' + (o.girl.id === S.sel ? ' on' : ''), 'aria-current': o.girl.id === S.sel ? 'true' : null, onclick: () => { S.sel = o.girl.id; render(); }},
            h('b', null, (isDirty(o.file) && isChanged(o.file, o.girl) ? '• ' : '') + (v.name || '(beze jména)')),
            errors ? h('span', {class: 'mark error'}, number(errors, 'chyba', 'chyby', 'chyb')) : warns ? h('span', {class: 'mark warn'}, number(warns, 'varování', 'varování', 'varování')) : h('span'),
            h('span', {class: 'dim'}, (v.kind === 'unique' ? 'Unikátní' : 'Typ') + ' · ' + placeText(v) + ' · ' + o.file.name));
    }), list.length ? '' : h('p', {class: 'note', style: 'padding:10px'}, 'Filtru nic neodpovídá.'));
    rows.scrollTop = scroll;
}

// ------------------------------------------------------------------------------------------------- the editor
const TABS = [['base', 'Základ'], ['stats', 'Statistiky'], ['skills', 'Dovednosti'], ['traits', 'Vlastnosti'], ['items', 'Předměty'], ['more', 'Pokročilé'], ['try', 'Zkušební losování']];
function editView() {
    const o = find(S.sel), box = h('section', {id: 'edit'});
    box.dataset.of = S.sel + S.tab;
    if (!o) { box.append(h('p', {class: 'dim'}, 'Vyber dívku ze seznamu vlevo.')); return box; }
    const star = F.isStar(o.file), v = viewOf(o);
    if (S.tab === 'try' && v.kind === 'unique') S.tab = 'base';
    const title = h('h2'), sub = h('p', {class: 'dim'}), issues = h('div');
    live.push((w, x) => {
        title.textContent = w.name || '(beze jména)';
        sub.textContent = (w.kind === 'unique' ? 'Unikátní dívka' : 'Generický typ' + (w.version ? ' (formát verze 1)' : '')) + ' v souboru ' + x.file.path;
        issues.replaceChildren(issuesView(x));
    });
    const panel = h('div', {role: 'tabpanel'});
    const inner = h('div', {class: 'inner'}, h('div', {class: 'row'}, h('div', {class: 'grow'}, title, sub),
        h('button', {onclick: () => duplicate(find(S.sel))}, 'Duplikovat'), h('button', {onclick: () => convert(find(S.sel))}, v.kind === 'unique' ? 'Udělat z ní typ' : 'Vylosovat dívku'),
        star ? null : h('button', {onclick: () => move(find(S.sel))}, 'Přesunout'), star ? null : h('button', {onclick: () => remove(find(S.sel))}, 'Smazat')),
        star ? h('p', {class: 'note'}, 'Hvězda zlaté ligy. Hra ji hledá podle jména a souboru, proto nejde přejmenovat, přesunout ani smazat. Sílu v zápase jí určuje liga, ne tento soubor.') : null,
        v.version ? h('p', {class: 'warn'}, 'Soubor je ve formátu verze 1. Uloží se zase tak, ale sestavení hry před opravou z konce prosince 2026 v něm neumí číst místa výskytu.') : null,
        issues, h('div', {class: 'tabs', role: 'tablist'}, TABS.filter(t => t[0] !== 'try' || v.kind === 'random').map(([id, text]) => h('button', {role: 'tab', 'aria-selected': String(S.tab === id), onclick: () => { S.tab = id; render(); }}, text))), panel);
    panel.append({base: baseTab, stats: () => valuesTab(statGroups()), skills: () => valuesTab(skillGroups()), traits: traitsTab, items: itemsTab, more: moreTab, try: tryTab}[S.tab](v, o));
    box.append(inner);
    for (const f of live) f(v, o);
    return box;
}
let allIssues = false;
function issuesView(o) {
    const list = issuesOf(o);
    if (!list.length) return h('p', {class: 'ok note'}, 'Bez chyb, hra ji načte.');
    const cut = allIssues || list.length < 5 ? list : list.slice(0, 3), label = {error: 'Chyba', warn: 'Varování', info: 'Poznámka'};
    const repair = i => { if (document.activeElement) document.activeElement.blur(); changeGirl(o.girl.id, i.fix.apply); render(); };
    // leaving a field draws this list again; without preventDefault the button would be gone before the click is complete
    return h('div', {class: 'issues', onmousedown: e => { if (e.target.tagName === 'BUTTON') e.preventDefault(); }}, cut.map(i => h('div', null, h('b', {class: i.level, style: 'width:78px;flex:none'}, label[i.level]), h('span', {class: 'grow'}, i.text),
        i.fix ? h('button', {class: 'small', onclick: () => repair(i)}, i.fix.label) : null,
        i.fix ? h('button', {class: 'small', title: i.fix.label + ' a hned uložit soubor ' + o.file.name + ' i s jeho ostatními změnami', onclick: () => { repair(i); save(o.file.id); }}, F.canSave() ? 'Opravit a uložit' : 'Opravit a stáhnout') : null,
        i.tab !== S.tab ? h('button', {class: 'small', onclick: () => { S.tab = i.tab; render(); }}, 'Ukázat') : null)),
    list.length > cut.length || allIssues && list.length >= 5 ? h('div', null, h('button', {class: 'link', onclick: () => { allIssues = !allIssues; render(); }}, allIssues ? 'Ukázat jen první' : 'Ukázat všech ' + list.length)) : null);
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
    const star = F.isStar(o.file), box = h('div', {class: 'fields'});
    if (v.kind === 'unique') {
        const part = (name, label) => {
            const input = field(label, x => ({FirstName: x.first, MiddleName: x.middle, Surname: x.surname})[name], (s, t) => GE.setAttr(s, name, t || null), {input: {placeholder: label}})[1];
            input.setAttribute('aria-label', label);
            return input;
        };
        const shownName = h('p', {class: 'note'});
        live.push(x => { shownName.textContent = 'Ve hře se ukáže jako ' + (x.shown || '…') + '.'; });
        box.append(...field('Jméno', x => x.name, (s, t) => GE.setAttr(s, 'Name', t), {input: {readOnly: star}, note: 'Stejně se musí jmenovat složka s jejími obrázky vedle souboru. Bez ní hra ukáže výchozí obrázky.'}),
            h('span', {style: 'align-self:start;padding-top:6px'}, 'Části jména'), h('div', {class: 'col', style: 'gap:4px'}, h('div', {class: 'three'}, part('FirstName', 'Křestní'), part('MiddleName', 'Prostřední'), part('Surname', 'Příjmení')), shownName),
            ...field('Popis (anglicky)', x => x.desc, (s, t) => GE.setAttr(s, 'Desc', t), {area: true}),
            ...(star ? [] : choice('Kde ji potkáš', GE.STATUS.map(s => [s.id, s.cs]), x => x.status, GE.setStatus)),
            ...choice('Panna', [['', 'Podle vlastnosti Virgin'], ['Yes', 'Ano'], ['No', 'Ne']], x => x.virginAttr, (s, t) => GE.setAttr(s, 'Virgin', t || null)),
            h('label', null, 'Peníze'), h('div', null, numberInput('Peníze', 0, 1000000, x => x.gold, (s, n) => GE.setAttr(s, 'Gold', n), 'gold')));
        const accomm = h('select', {'aria-label': 'Ubytování', onchange: e => { changeGirl(S.sel, s => GE.setAttr(s, 'Accomm', e.target.value || null)); refresh(); }}, h('option', {value: ''}, 'Podle nastavení hry'), ACCOMM.map((n, i) => h('option', {value: String(i)}, i + ': ' + n)));
        live.push(x => { accomm.value = x.accomm === null ? '' : String(x.accomm); });
        box.append(h('label', null, 'Ubytování'), h('div', null, accomm));
        return box;
    }
    box.append(...field('Název typu', x => x.name, (s, t) => GE.setAttr(s, 'Name', t), {note: 'Stejně se musí jmenovat složka s obrázky vedle souboru. Jméno každé dívky vylosuje hra.'}),
        ...field('Popis (anglicky)', x => x.desc, (s, t) => GE.setAttr(s, 'Desc', t), {area: true}),
        h('span', null, 'Peníze'), h('div', {class: 'row'}, numberInput('Peníze Min', 0, 1000000, x => x.gold[0], (s, n) => { const g = GE.view(s, 'random', o.file.version).gold; return GE.setRange(s, o.file.version, 'Gold', [n, Math.max(n, g[1])]); }, 'gold0'), 'až',
            numberInput('Peníze Max', 0, 1000000, x => x.gold[1], (s, n) => { const g = GE.view(s, 'random', o.file.version).gold; return GE.setRange(s, o.file.version, 'Gold', [Math.min(n, g[0]), n]); }, 'gold1')));
    if (v.version) {
        box.append(h('span', {style: 'align-self:start;padding-top:6px'}, 'Kde se objeví'), h('div', {class: 'col', style: 'gap:6px'}, h('p', {class: 'note'}, 'Váha 0 znamená nikdy. Běžný typ má všude 1, váha 5 ho tedy losuje pětkrát častěji.'),
            Object.keys(CS.spawn).map(r => h('label', {class: 'row'}, h('span', {style: 'width:200px'}, CS.spawn[r]), numberInput(CS.spawn[r], 0, 100000, x => x.weights[r], (s, n) => GE.setWeight(s, r, n), 'w' + r)))));
        return box;
    }
    box.append(...choice('Je člověk', [['Yes', 'Ano'], ['No', 'Ne, dostane vlastnost Not Human']], x => x.human ? 'Yes' : 'No', (s, t) => GE.setAttr(s, 'Human', t)));
    const spots = GE.PLACES.map(p => { const input = h('input', {type: 'checkbox', onchange: e => { changeGirl(S.sel, s => GE.setPlace(s, p.id, e.target.checked)); refresh(); }}); live.push(x => { input.checked = x.places.includes(p.id); }); return h('label', {class: 'check'}, input, p.cs); });
    const where = h('p', {class: 'note'});
    live.push(x => { where.textContent = x.places.length ? 'Losuje se jen na zaškrtnutých místech.' : 'Objevuje se všude kromě těchto tří míst.'; });
    box.append(h('span', {style: 'align-self:start'}, 'Jen na místech'), h('div', null, h('div', {class: 'row', style: 'gap:6px 18px'}, spots), where));
    return box;
}

// ----- values
const STAT_GROUPS = [['Stav', ['Age', 'Health', 'Happiness', 'Tiredness', 'Level', 'Experience', 'Fame', 'AskPrice']],
    ['Tělo', ['Constitution', 'Strength', 'Agility', 'Beauty', 'Lactation']], ['Mysl', ['Charisma', 'Intelligence', 'Confidence', 'Mana', 'Sanity']],
    ['Povaha', ['Spirit', 'Obedience', 'Morality', 'Refinement', 'Dignity', 'Libido', 'Lust']], ['Vztah k hráči', ['PCFear', 'PCLove']]];
const SKILL_GROUPS = [['Práce', ['Service', 'Cooking', 'Brewing', 'Crafting', 'Farming', 'AnimalHandling', 'Herbalism', 'Medicine', 'Performance']], ['Boj a magie', ['Combat', 'Magic']], ['Sex', G.SEX_SKILLS]];
const rest = (groups, names) => { const left = names.filter(n => !groups.some(g => g[1].includes(n))); return left.length ? groups.concat([['Ostatní', left]]) : groups; };
const statGroups = () => rest(STAT_GROUPS, D.statNames), skillGroups = () => rest(SKILL_GROUPS, D.skillNames);
const csOf = name => CS.stats[name] || CS.skills[name] || '';
function valuesTab(groups) {
    const o = find(S.sel), unique = o.file.kind === 'unique';
    return h('div', {class: 'col'}, h('p', {class: 'note'}, unique ? 'Za šipkou je hodnota ve hře i s účinkem vlastností. Najeď na ni myší a uvidíš, co ji mění.' : 'Hra každé dívce vylosuje číslo mezi Min a Max. Vlastnosti se pak přičtou navíc.'),
        h('div', {class: 'values'}, groups.map(([title, names]) => [h('h3', null, title), names.map(n => unique ? valueRow(n) : rangeRow(n, o.file.version))])));
}
const nameCell = n => h('div', {class: 'name'}, n, h('small', null, csOf(n)));
function valueRow(name) {
    const l = D.limits[name], low = GE.lowest(name), set = (s, n) => GE.setValue(s, name, n);
    const slider = h('input', {type: 'range', min: low, max: l.max, 'aria-label': name + ', posuvník', oninput: () => { changeGirl(S.sel, s => set(s, +slider.value), name); refresh(); }});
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
    const slide = (which, set) => { const el = h('input', {type: 'range', min: low, max: l.max, 'aria-label': name + ' ' + which + ', posuvník', oninput: () => { changeGirl(S.sel, s => set(s, +el.value), name + which); refresh(); }}); return el; };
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
const traitCs = t => CS.traits[t.name] || t.desc;
const FILE_ORDER = ['Mental', 'Social', 'Skills', 'Figure', 'Physical', 'Jobs', 'Magic', 'Species', 'Sexual', 'TattoosPiercings', 'Defects', 'Addiction', 'Diseases', 'Other'];
let traitFind = '', itemFind = '';
function traitsTab(v, o) {
    const random = v.kind === 'random', version = o.file.version, chosen = h('div'), offer = h('div', {class: 'scroll'}), heading = h('h3');
    let signature = null;
    live.push((w, x) => {
        const sig = JSON.stringify(w.traits.map(t => [t.index, t.name])) + (random ? '' : w.virginAttr);
        if (sig === signature) return;
        signature = sig;
        heading.textContent = random ? 'Možné vlastnosti (' + w.traits.length + ')' : 'Její vlastnosti (' + w.traits.length + ')';
        const list = w.traits.map(t => GE.traitAs(t.name, !version));
        chosen.replaceChildren(...w.traits.map((t, i) => {
            const trait = list[i], against = trait ? list.filter((p, j) => p && j !== i && p !== trait && GE.conflict(p, trait)).map(p => p.name) : [];
            const blocked = !random && trait && w.blocked.find(b => b.trait === trait);
            return h('div', {class: 'entry'}, h('div', {class: 'grow', title: trait ? trait.desc : ''}, t.name === null ? '(bez názvu)' : t.name, h('small', null, trait ? [traitCs(trait), effectText(trait)].filter(Boolean).join(' · ') : 'Hra tuto vlastnost nezná'),
                blocked ? h('small', {class: 'warn'}, 'Neúčinkuje, přebíjí ji ' + blocked.by.name) : against.length ? h('small', {class: random ? '' : 'warn'}, 'Vylučuje se s: ' + against.join(', ')) : null),
            random ? [percentInput(t.index, 'traits', t.name || ''), '%'] : null,
            h('button', {class: 'small', 'aria-label': 'Odebrat ' + t.name, onclick: () => { changeGirl(S.sel, s => GE.removeChild(s, t.index)); refresh(); }}, 'Odebrat'));
        }), w.traits.length ? '' : h('p', {class: 'note'}, 'Zatím žádné. Vyber je vpravo.'));
        fill();
    });
    function fill() {
        const w = viewOf(find(S.sel)), mine = w.traits.map(t => GE.traitAs(t.name, !version)).filter(Boolean), words = lower(traitFind).split(/\s+/).filter(Boolean);
        const hits = D.traits.filter(t => !GE.RETIRED.includes(lower(t.name)) && !mine.includes(t) && words.every(x => lower(t.name + ' ' + traitCs(t) + ' ' + t.desc).includes(x)));
        const files = FILE_ORDER.concat(D.traits.map(t => t.file)).filter((f, i, all) => all.indexOf(f) === i);
        offer.replaceChildren(...files.flatMap(f => {
            const group = hits.filter(t => t.file === f);
            return group.length ? [h('h3', null, CS.files[f] || f), ...group.map(t => {
                const against = mine.filter(p => GE.conflict(p, t)).map(p => p.name);
                return h('div', {class: 'entry'}, h('div', {class: 'grow', title: t.desc}, t.name, h('small', null, [traitCs(t), effectText(t)].filter(Boolean).join(' · ')),
                    against.length ? h('small', {class: 'warn'}, 'Vylučuje se s: ' + against.join(', ')) : null),
                h('button', {class: 'small', 'aria-label': 'Přidat ' + t.name, onclick: () => {
                    changeGirl(S.sel, s => GE.addChild(s, 'Trait', random ? {Name: t.name, Percent: 50} : {Name: t.name}));
                    refresh();
                }}, 'Přidat'));
            })] : [];
        }), hits.length ? '' : h('p', {class: 'note'}, 'Nic takového hra nemá.'));
    }
    return h('div', {class: 'split'}, h('div', {class: 'box'}, heading, chosen), h('div', {class: 'box col'}, h('input', {type: 'search', placeholder: 'Hledat vlastnost česky i anglicky', 'aria-label': 'Hledat vlastnost', value: traitFind, oninput: e => { traitFind = e.target.value; fill(); }}), offer));
}
function percentInput(index, list, name) {
    const input = numberInput('Pravděpodobnost ' + name, 0, 100, v => { const t = v[list].find(x => x.index === index); return t ? t.percent : ''; }, (s, n) => GE.setChild(s, index, {Percent: n}), list + index);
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
        heading.textContent = (random ? 'Možné předměty (' : 'Její předměty (') + w.items.length + ')';
        chosen.replaceChildren(...w.items.map(t => {
            const item = D.itemLookup.get(t.name);
            return h('div', {class: 'entry'}, h('div', {class: 'grow'}, t.name === null ? '(bez názvu)' : t.name, h('small', null, item ? (itemsCs[item[1]] || item[1]) + ' · ' + item[2] : 'Hra tento předmět nezná')),
                random ? [percentInput(t.index, 'items', t.name || ''), '%'] : null, h('button', {class: 'small', 'aria-label': 'Odebrat ' + t.name, onclick: () => { changeGirl(S.sel, s => GE.removeChild(s, t.index)); refresh(); }}, 'Odebrat'));
        }), w.items.length ? '' : h('p', {class: 'note'}, 'Zatím žádné. Oblečení a zbraně si dívka rovnou nasadí.'));
    });
    function fill() {
        const words = lower(itemFind).split(/\s+/).filter(Boolean);
        const hits = D.items.filter(i => words.every(x => lower(i[0] + ' ' + i[1] + ' ' + (itemsCs[i[1]] || '') + ' ' + i[2]).includes(x)));
        offer.replaceChildren(h('p', {class: 'note'}, hits.length > 80 ? 'Prvních 80 z ' + hits.length + ', upřesni hledání.' : hits.length + ' nalezeno'), ...hits.slice(0, 80).map(i => h('div', {class: 'entry'}, h('div', {class: 'grow'}, i[0], h('small', null, (itemsCs[i[1]] || i[1]) + ' · ' + i[2])),
            h('button', {class: 'small', 'aria-label': 'Přidat ' + i[0], onclick: () => { changeGirl(S.sel, s => GE.addChild(s, 'Item', random ? {Name: i[0], Percent: 50} : {Name: i[0]})); refresh(); }}, 'Přidat'))));
    }
    fill();
    return h('div', {class: 'split'}, h('div', {class: 'box'}, heading, chosen), h('div', {class: 'box col'}, h('input', {type: 'search', placeholder: 'Hledat předmět, třeba zbraň nebo Combat', 'aria-label': 'Hledat předmět', value: itemFind, oninput: e => { itemFind = e.target.value; fill(); }}), offer));
}

// ----- the rest of the file
function moreTab(v, o) {
    const box = h('div', {class: 'col', style: 'gap:18px;max-width:1000px'}), redo2 = f => { changeGirl(S.sel, f); render(); };
    const edit = (label, value, set) => h('input', {class: 'grow', value: value || '', placeholder: label, 'aria-label': label, onchange: e => { const text = e.target.value; changeGirl(S.sel, s => set(s, text)); refresh(); }});
    const bin = f => h('button', {class: 'small', onclick: () => redo2(f)}, 'Odebrat');
    if (v.kind === 'unique') {
        box.append(h('div', {class: 'col'}, h('h3', null, 'Pevně dané dcery'), h('p', {class: 'note'}, 'Jména dívek, které hra použije, když se jí narodí dcera (Canonical_Daughters).'),
            v.daughters.map(d => h('div', {class: 'row'}, edit('Jméno dcery', d.name, (s, t) => GE.setChild(s, d.index, {Name: t})), bin(s => GE.removeChild(s, d.index)))),
            h('div', null, h('button', {onclick: () => redo2(s => GE.addChild(s, 'Canonical_Daughters', {Name: ''}))}, 'Přidat dceru'))));
    }
    if (v.kind === 'unique' || v.version) {
        const set = (t, name) => (s, text) => v.kind === 'unique' ? GE.setTrigger(s, t.index, {[name]: text}) : GE.setChild(s, t.index, {[name]: text});
        box.append(h('div', {class: 'col'}, h('h3', null, 'Vlastní události'), h('p', {class: 'note'}, 'Skript .lua ze složky Resources/Scripts a jeho funkce. Když neexistují, hra dívku nenačte.'),
            v.triggers.map(t => h('div', {class: 'row'}, edit('Událost', t.event, set(t, 'Name')), edit('Skript', t.script, set(t, 'Script')), edit('Funkce', t.fn, set(t, 'Function')),
                bin(s => v.kind === 'unique' ? GE.setTrigger(s, t.index, null) : GE.removeChild(s, t.index)))),
            h('div', null, h('button', {onclick: () => redo2(s => v.kind === 'unique' ? GE.setTrigger(s, -1, {Name: 'girl:meet:town', Script: 'MeetTownDefault.lua', Function: 'MeetTown'}) : GE.addChild(s, 'Trigger', {Name: '', Script: '', Function: ''}))}, 'Přidat událost'))));
    }
    if (v.version && v.traits.length) box.append(h('div', {class: 'col'}, h('h3', null, 'Vrozené a spící vlastnosti'), h('p', {class: 'note'}, 'Procenta, že je vlastnost vrozená (dědí se) a že vrozená spí (neúčinkuje). Prázdné pole nechá rozhodnout hru.'),
        v.traits.map(t => h('div', {class: 'row'}, h('span', {style: 'width:220px'}, t.name || ''), [['Inherent', 'Vrozená %', t.inherent], ['Dormant', 'Spící %', t.dormant]].map(([a, label, value]) =>
            h('input', {type: 'number', min: 0, max: 100, placeholder: label, 'aria-label': label + ' ' + t.name, value: value < 0 ? '' : value, onchange: e => { const n = e.target.value; changeGirl(S.sel, s => GE.setChild(s, t.index, {[a]: n === '' ? null : Math.min(100, Math.max(0, Math.round(+n)))})); refresh(); }}))))));
    if (v.unknownAttrs.length || v.unknownTags.length || (v.unknownStats || []).length)
        box.append(h('div', {class: 'col'}, h('h3', null, 'Co hra nečte'), h('p', {class: 'note'}, 'Zůstane v souboru tak, jak je.'),
            h('div', {class: 'chips'}, v.unknownAttrs.map(a => h('span', {class: 'chip'}, a.name + '="' + a.value + '"' + (a.obsolete ? ' (zastaralé)' : ''))), (v.unknownStats || []).map(u => h('span', {class: 'chip'}, u.name + ' ' + u.min + ' až ' + u.max + (u.obsolete ? ' (zastaralé)' : '')))),
            v.unknownTags.map(t => h('pre', null, t))));
    const source = h('pre', {tabIndex: 0});
    live.push((w, x) => { source.textContent = x.girl.src; });
    box.append(h('details', null, h('summary', null, 'Zápis v souboru'), source));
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
        const wish = new Map(w.traits.map(t => [GE.traitAs(t.name, !w.version), t.percent]).filter(e => e[0]).map(e => [e[0].name, e[1]]));
        for (const n of wish.keys()) if (!count.has(n)) count.set(n, 0);
        table.replaceChildren(h('div', {style: 'overflow-x:auto'}, h('table', null, h('thead', null, h('tr', null, h('th', null, 'Jméno'), h('th', {class: 'num'}, 'Věk'), cols.map(c => h('th', {class: 'num', title: csOf(c)}, c)), h('th', null, 'Účinné vlastnosti'))),
            h('tbody', null, girls.map(g => h('tr', null, h('td', null, g.name), h('td', {class: 'num'}, g.result.Age), cols.map(c => h('td', {class: 'num'}, g.result[c])), h('td', null, g.traits.map(t => t.name).join(', ') + (g.items.length ? ' · ' + g.items.join(', ') : ''))))))),
        h('div', null, h('h3', null, 'Jak často vlastnost opravdu účinkuje'), h('p', {class: 'note'}, 'Z ' + total + ' losování. Méně než zadaná procenta vychází, když ji přebije jiná vlastnost nebo když zůstane vrozená, ale spící. Závislosti přidává hra sama.'),
            h('table', {style: 'max-width:760px'}, h('tbody', null, Array.from(count).sort((a, b) => b[1] - a[1]).map(([n, c]) => h('tr', null, h('td', {style: 'width:200px'}, n), h('td', {class: 'num', style: 'width:70px'}, (c / total * 100).toFixed(c && c < total / 100 ? 1 : 0).replace('.', ',') + ' %'),
                h('td', {class: 'dim', style: 'width:120px'}, wish.has(n) ? 'zadáno ' + wish.get(n) + ' %' : 'přidává hra'), h('td', {style: 'vertical-align:middle'}, h('span', {class: 'bar', style: 'width:' + c / total * 100 + '%'}))))))));
    };
    live.push(draw);
    return h('div', {class: 'col'}, h('div', null, h('button', {onclick: () => { ++S.sample; refresh(); }}, 'Losovat znovu')), table);
}

// ------------------------------------------------------------------------------------------------- the generator
function traitPicker(label, key) {
    const p = S.params, chips = h('div', {class: 'chips'});
    const fill = () => chips.replaceChildren(...p[key].map(n => h('button', {type: 'button', class: 'chip', title: 'Odebrat', 'aria-label': 'Odebrat ' + n, onclick: () => { p[key] = p[key].filter(x => x !== n); fill(); }}, n + ' ✕')));
    const input = h('input', {placeholder: 'Napiš název vlastnosti', list: 'gentraits', 'aria-label': label, onchange: () => {
        const t = GE.trait(input.value.trim());
        if (!t) { if (input.value.trim()) toast('Vlastnost ' + input.value + ' hra nezná.'); return; }
        if (!G.allowed(t)) { toast(t.name + ' generátor nepoužívá. Přidáš ji ručně v editoru.'); return; }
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
    const seed = h('input', {class: 'grow', value: p.seed, 'aria-label': 'Semínko', onchange: e => { p.seed = e.target.value.trim() || '1'; }});
    const ages = h('div', {style: 'display:grid;grid-template-columns:1fr auto 1fr;gap:8px;align-items:center'}, num('Věk od', 'ageMin', 18, 100), 'až', num('Věk do', 'ageMax', 18, 100)), high = h('div', {class: 'row', role: 'status'}, h('span', {class: 'warn grow'}, 'Věk sahá nad ' + GE.HIGH_AGE + '.'), h('button', {type: 'button', class: 'small', onclick: () => {
        p.ageMax = GE.HIGH_AGE; p.ageMin = Math.min(p.ageMin, GE.HIGH_AGE);
        [p.ageMin, p.ageMax].forEach((x, i) => { ages.querySelectorAll('input')[i].value = x; });
        checkAge();
    }}, 'Snížit na ' + GE.HIGH_AGE));
    const checkAge = () => { high.style.display = p.ageMax > GE.HIGH_AGE ? '' : 'none'; };
    ages.addEventListener('change', checkAge);
    checkAge();
    const form = h('div', {id: 'form'}, seg('Druh', 'kind', [['unique', 'Unikátní dívky'], ['random', 'Generické typy']]),
        h('label', {class: 'f'}, h('span', null, 'Počet (1 až 50)'), num('Počet', 'count', 1, 50)),
        select('Zaměření', 'focus', G.FOCUS.map(f => [f.id, f.cs]).concat([['random', 'Náhodné']])),
        select('Síla', 'power', G.POWER.map(x => [x.id, x.cs])), select('Původ', 'origin', G.ORIGIN.map(o => [o.id, o.cs]).concat([['random', 'Náhodný (z větší části lidé)']])),
        unique ? select('Kde ji potkáš', 'status', GE.STATUS.map(s => [s.id, s.cs])) : select('Kde se typ objeví', 'place', [['', 'Všude ve městě']].concat(GE.PLACES.map(x => [x.id, 'Jen ' + ({Catacomb: 'v katakombách', Arena: 'v aréně', YourDaughter: 'jako tvoje dcera'})[x.id]]))),
        h('div', {class: 'col', style: 'gap:3px'}, h('span', {class: 'note'}, 'Věk (nejméně 18)'), ages, high),
        unique ? null : select('Rozdíly mezi dívkami', 'width', [['10', 'Malé (rozsah 10)'], ['20', 'Střední (rozsah 20)'], ['36', 'Velké (rozsah 36)']]),
        traitPicker('Musí mít', 'must'), traitPicker('Nesmí mít', 'mustNot'),
        h('label', {class: 'f'}, h('span', null, 'Semínko: stejné dá stejný výsledek'), h('div', {class: 'row', style: 'flex-wrap:nowrap'}, seed, h('button', {type: 'button', onclick: () => { p.seed = String(Math.floor(Math.random() * 1e6)); seed.value = p.seed; }}, 'Jiné'))),
        h('button', {class: 'main', onclick: () => run()}, 'Vygenerovat'),
        h('datalist', {id: 'gentraits'}, D.traits.filter(G.allowed).map(t => h('option', {value: t.name}, traitCs(t)))));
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
        box.append(h('div', {class: 'empty'}, h('h2', null, 'Zatím tu nikdo není'), h('p', null, 'Nastav vlevo, koho chceš, a zmáčkni Vygenerovat. Stačí i výchozí nastavení.'),
            h('p', {class: 'note'}, 'Hodnoty vycházejí z dívek, které už ve hře jsou. Do souboru se nic nezapíše, dokud výsledek nepřidáš a neuložíš.')));
        return;
    }
    const chosen = () => S.made.filter(g => !S.skip.has(g.index));
    box.append(h('div', {class: 'row'}, h('h2', {class: 'grow'}, p.kind === 'unique' ? 'Vygenerované dívky' : 'Vygenerované typy'),
        h('button', {onclick: () => { S.made.forEach((g, i) => { if (!S.skip.has(g.index)) S.made[i] = G.again(p, S.made, i, nameCount.keys()); }); render(); }}, 'Přegenerovat vybrané'),
        h('button', {class: 'main', disabled: !chosen().length, onclick: guard(async () => {
            const picker = filePicker(p.kind), clash = chosen().filter(g => nameCount.has(lower(g.name)));
            if (clash.length) { toast('Jméno ' + clash[0].name + ' už v otevřených souborech je. Přegeneruj ho.'); return; }
            if (!await ask('Přidat vybrané (' + chosen().length + ')', h('div', {class: 'col'}, picker.el, h('p', {class: 'note'}, 'Na disk se zapíšou až tlačítkem ' + (F.canSave() ? 'Uložit' : 'Stáhnout změněné') + '.')), [['ok', 'Přidat']], picker.problem)) return;
            const list = chosen().map(g => G.write(p, g));
            S.made = S.made.filter(g => S.skip.has(g.index));
            add(p.kind, list, picker.value(), 0);
            toast('Přidáno: ' + list.length + '. Zkontroluj a ulož.');
        })}, 'Přidat vybrané (' + chosen().length + ')')),
    h('p', {class: 'note'}, 'Zamkni, co se ti líbí, a zbytek nech vygenerovat znovu.'), h('div', {class: 'cards'}, S.made.map((g, i) => card(p, g, i))));
}
function card(p, g, i) {
    const src = G.write(p, g), v = GE.view(src, p.kind, 0), focus = G.FOCUS.find(f => f.id === g.focus), origin = G.ORIGIN.find(o => o.id === g.origin);
    const value = n => p.kind === 'unique' ? v.result[n] : v.ranges[n].join('–');
    const strong = Object.keys(focus.skills).filter(n => focus.skills[n] > 0).slice(0, 4), stats = Object.keys(focus.stats).filter(n => focus.stats[n] > 0).slice(0, 4);
    const line = list => list.map(n => h('span', {title: csOf(n)}, n, h('b', null, value(n))));
    return h('article', {class: 'card'}, h('div', {class: 'row', style: 'flex-wrap:nowrap'}, h('input', {type: 'checkbox', checked: !S.skip.has(g.index), 'aria-label': 'Přidat ' + g.name, onchange: e => { if (e.target.checked) S.skip.delete(g.index); else S.skip.add(g.index); render(); }}),
        h('h3', {class: 'grow'}, g.name), h('button', {class: 'small', onclick: () => { S.made[i] = G.again(p, S.made, i, nameCount.keys()); render(); }}, 'Přegenerovat')),
    h('p', {class: 'note'}, focus.cs + ' · ' + origin.cs + ' · věk ' + g.age.join(' až ')), h('p', null, g.desc),
    h('div', {class: 'nums'}, line(stats), line(strong)),
    h('div', {class: 'chips'}, g.traits.map(t => h('span', {class: 'chip', title: traitCs(GE.trait(t.name))}, t.name + (p.kind === 'random' ? ' ' + t.percent + ' %' : '')))),
    h('div', {class: 'locks'}, h('span', {class: 'dim'}, 'Zamknout:'), G.PARTS.map(part => h('label', null, h('input', {type: 'checkbox', checked: g.locked.includes(part.id), onchange: e => { g.locked = e.target.checked ? g.locked.concat(part.id) : g.locked.filter(x => x !== part.id); }}), part.cs))));
}
render();
start();
})(typeof globalThis !== 'undefined' ? globalThis : this);

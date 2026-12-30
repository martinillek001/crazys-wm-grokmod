// The page itself. Texts of the user get into it only as text, never as HTML.
const $ = id => document.getElementById(id);
function h(tag, props = {}, ...children) {
    const el = document.createElement(tag);
    for (const [k, v] of Object.entries(props || {})) {
        if (v === undefined || v === null) continue;
        if (k.startsWith('on')) el.addEventListener(k.slice(2), v);
        else if (k in el && k !== 'list' && !k.startsWith('aria')) el[k] = v;
        else el.setAttribute(k, v);
    }
    for (const c of children.flat()) if (c !== null && c !== undefined && c !== false) el.append(c);
    return el;
}
const store = makeStore();
let data, edit = null, search = '', paused = false, saved = '', timer = 0, saving = null, dirty = false;
let disk = {main: null, girls: new Map()}, base = null, broken = [];       // what is saved, as files and as data
const past = [], future = [];
let lastKey = '', lastTime = 0;

const allTypes = () => [...GROUPS.flatMap(g => g.types), ...data.own];
const type = () => allTypes().find(t => t.id === data.ui.type) || allTypes()[0];
const variants = (t = type()) => data.types[t.id].variants;
const variant = () => variants().find(v => v.id === data.ui.sel[type().id]) || variants()[0];
const girl = () => data.girls.find(g => g.id === data.ui.girl) || data.girls[0] || null;
const common = () => data.common.find(c => c.id === data.ui.common) || data.common[0];
const negative = () => data.negative.find(n => n.id === data.ui.negative) || data.negative[0];
const typeFile = (t = type()) => { const f = data.ui.file[t.id]; return f && [t.file, ...(t.files || [])].includes(f) ? f : t.file; };
const typeNumber = () => Math.max(1, Number(data.ui.number[type().id]) || 1);
const filled = v => !!(v.pos || v.neg);
const nameOf = id => (allTypes().find(t => t.id === id) || {cs: id}).cs;

// ---- changes, undo and saving
const docOf = d => JSON.stringify({...d, ui: undefined});
/// A change of the data that can be undone. Typing into one field (the same `key`) is one step.
function change(fn, key = '') {
    const now = Date.now();
    if (!key || key !== lastKey || now - lastTime > 1500) { past.push(docOf(data)); if (past.length > 100) past.shift(); }
    future.length = 0;
    lastKey = key; lastTime = now;
    fn();
    touch();
}
/// A change of what is selected: saved, but not a step of undo.
function touch() {
    dirty = true;
    clearTimeout(timer);
    timer = setTimeout(save, 350);
    showStatus();
}
function step(from, to) {
    if (!from.length) return;
    to.push(docOf(data));
    data = normalize({...JSON.parse(from.pop()), ui: data.ui}, GROUPS);
    lastKey = ''; edit = null;
    touch();
    render();
}
const undo = () => step(past, future), redo = () => step(future, past);

function showStatus(error) {
    const s = $('status');
    if (!s) return;
    s.className = error ? 'bad' : '';
    s.textContent = error ? 'Neuloženo: ' + error : paused ? 'Ukládání čeká' : dirty || saving ? 'Ukládám…' : saved ? 'Uloženo ' + saved + (store.file ? '' : ' (jen v tomto prohlížeči)') : '';
    if ($('undo')) { $('undo').disabled = !past.length; $('redo').disabled = !future.length; }
}
const CLASH = 'clash';
async function save() {
    clearTimeout(timer);
    if (paused) return;
    if (saving) { await saving; if (!dirty) return; }
    saving = (async () => {
        dirty = false;
        showStatus();
        let error = '';
        try { await writeFiles(JSON.parse(JSON.stringify(data))); saved = new Date().toLocaleTimeString('cs-CZ', {hour: '2-digit', minute: '2-digit'}); }
        catch (e) {
            dirty = true;
            try { if (e !== CLASH) throw e; await together(); } catch (x) { error = x.message; clearTimeout(timer); timer = setTimeout(save, 5000); }
        }
        saving = null;
        showStatus(error);
    })();
    return saving;
}
/// Writes what differs from the disk: the girls first, so that nothing is lost if it ends half way.
async function writeFiles(now) {
    const sure = answer => { if (answer.conflict) throw CLASH; return answer.version; };
    const taken = () => [...broken, ...[...disk.girls.values()].map(d => d.file)].map(f => f.toLowerCase());
    // the girls without a file go first: a file may still have held them
    for (const g of [...now.girls].sort((a, b) => disk.girls.has(a.id) - disk.girls.has(b.id))) {
        const text = girlText(g), d = disk.girls.get(g.id);
        if (!d) { const file = girlFile(g.name, taken()); disk.girls.set(g.id, {file, text, name: g.name, version: sure(await store.write(GIRLS + file, text, 'none'))}); continue; }
        if (d.text !== text) { d.version = sure(await store.write(GIRLS + d.file, text, d.version)); d.text = text; }
        if (d.name !== g.name && document.activeElement !== $('girlname')) {         // not while the name is being typed
            const file = girlFile(g.name, taken().filter(f => f !== d.file.toLowerCase()));
            if (file !== d.file) { sure(await store.rename(GIRLS + d.file, GIRLS + file, d.version)); d.file = file; showFile(); }
            d.name = g.name;
        }
    }
    for (const [id, d] of [...disk.girls]) if (!now.girls.some(g => g.id === id)) { sure(await store.remove(GIRLS + d.file, d.version)); disk.girls.delete(id); }
    const text = mainText(now);
    if (!disk.main || disk.main.text !== text) disk.main = {text, version: sure(await store.write(MAIN, text, disk.main ? disk.main.version : 'none'))};
    base = now;
    showFile();
}
async function readFiles(copy = '') {
    const names = await store.list(copy), files = await Promise.all(names.map(f => store.read((copy ? 'zalohy/' + copy + '/' : '') + f.name)));
    return files.map((f, i) => f && {...f, name: names[i].name}).filter(Boolean);
}
/// The files changed elsewhere: in another window, or somebody put a girl into the folder. Joins both, and asks only
/// about what was changed here and there.
async function together() {
    const found = assemble(await readFiles(), GROUPS);
    if (!found.data) throw new Error('soubor prompty.json je poškozený nebo chybí, spusť skladač znovu');
    const before = docOf(data), old = base || data;
    const take = joined => {
        data = joined; disk = found.disk; broken = found.broken; base = found.data; paused = false; edit = null;
        if (docOf(data) !== before) { render(); toast('Načteno, co se změnilo v souborech.'); }
        touch();
    };
    const mine = merge(old, data, found.data, true);
    if (!mine.clash.length) { take(mine.data); return; }
    paused = true;
    dialog('Data se mezitím změnila jinde', [h('p', {}, 'Skladač je nejspíš otevřený dvakrát a upravilo se v něm totéž:'), h('ul', {}, mine.clash.map(c => h('li', {}, c))), h('p', {}, 'Která verze má platit? Ostatní změny zůstanou.')], [
        ['Načíst tu novější', () => { past.push(before); take(merge(old, data, found.data, false).data); toast('Načteno. Svou verzi vrátíš tlačítkem Zpět.'); }],
        ['Uložit tuhle', () => { store.snapshot().catch(() => {}).then(() => take(merge(old, data, found.data, true).data)); }, 'main']], false);
}
/// Coming back to the page: are there new or changed files?
addEventListener('focus', async () => {
    if (!data || !base || dirty || saving || paused || document.querySelector('dialog[open]')) return;
    try {
        const known = new Map([...disk.girls.values()].map(d => [GIRLS + d.file, d.version])), now = await store.list();
        if (disk.main) known.set(MAIN, disk.main.version);
        const other = now.filter(f => !broken.includes(f.name.slice(GIRLS.length)));
        if (dirty || saving || other.length === known.size && other.every(f => known.get(f.name) === f.version)) return;
        await together();
    } catch { /* the next save says what is wrong */ }
});
addEventListener('beforeunload', e => { if (dirty || saving) { save(); e.preventDefault(); } });
document.addEventListener('visibilitychange', () => { if (document.hidden && dirty) save(); });

// ---- small helpers of the page
let toastTimer = 0;
function toast(text) { $('toast').textContent = text; $('toast').classList.add('show'); clearTimeout(toastTimer); toastTimer = setTimeout(() => $('toast').classList.remove('show'), 2600); }
/// buttons: [text, action, class]; an action that returns false keeps the dialog open
function dialog(title, body, buttons = [], closable = true) {
    const d = h('dialog', {'aria-label': title}), form = h('form', {method: 'dialog', onsubmit: e => e.preventDefault()}, h('h2', {}, title), body);
    const foot = h('div', {className: 'foot'});
    if (closable) foot.append(h('button', {type: 'button', onclick: () => d.close()}, buttons.length ? 'Zrušit' : 'Zavřít'));
    for (const [text, action, cls] of buttons) foot.append(h('button', {type: 'button', className: cls || '', onclick: () => { if (action() !== false) d.close(); }}, text));
    form.append(foot);
    d.append(form);
    d.addEventListener('cancel', e => { if (!closable) e.preventDefault(); });
    d.addEventListener('close', () => d.remove());
    document.body.append(d);
    d.showModal();
    form.querySelectorAll('textarea').forEach(fit);
    return d;
}
const confirmDelete = (what, action, needed = true) => needed ? dialog('Smazat?', [h('p', {}, what + ' Vrátit to jde tlačítkem Zpět.')], [['Smazat', action, 'main']]) : action();
function fit(t) { t.style.height = 'auto'; t.style.height = Math.min(t.scrollHeight + 2, 260) + 'px'; }
/// A labelled text field of `object[key]` which saves as one types.
function field(label, object, key, {rows = 0, hint, after, id, placeholder} = {}) {
    const el = h(rows ? 'textarea' : 'input', {value: object[key] || '', placeholder: placeholder || '', id, spellcheck: false, ...(rows ? {rows} : {type: 'text'}),
        oninput: () => { change(() => { object[key] = el.value; }, (object.id || '') + key); if (rows) fit(el); (after || afterTyping)(); }});
    return h('label', {className: 'field grow'}, h('span', {}, label), el, hint && h('span', {className: 'hint'}, hint));
}
function afterTyping() { renderResult(); renderCounts(); }
function moveTo(array, from, to) { const [x] = array.splice(from, 1); array.splice(to, 0, x); }
/// Lets an element be dragged among its siblings; with the keyboard, the arrows on `handle` do the same.
let dragged = null;
function sortable(el, handle, array, index, kind) {
    const go = to => { if (to < 0 || to >= array.length || to === index) return; change(() => moveTo(array, index, to)); render(); const again = document.querySelector(`[data-sort="${kind}-${to}"]`); if (again) again.focus(); };
    handle.dataset.sort = kind + '-' + index;
    handle.draggable = true;
    handle.addEventListener('dragstart', e => { dragged = {array, index}; e.dataTransfer.effectAllowed = 'move'; e.dataTransfer.setData('text/plain', el.textContent.slice(0, 40)); });
    handle.addEventListener('dragend', () => { dragged = null; });
    handle.addEventListener('keydown', e => { const by = {ArrowUp: -1, ArrowLeft: -1, ArrowDown: 1, ArrowRight: 1}[e.key]; if (by && (kind !== 'variant' || e.altKey)) { e.preventDefault(); e.stopPropagation(); go(index + by); } });
    el.addEventListener('dragover', e => { if (dragged && dragged.array === array) { e.preventDefault(); el.classList.add('drop'); } });
    el.addEventListener('dragleave', () => el.classList.remove('drop'));
    el.addEventListener('drop', e => { el.classList.remove('drop'); if (!dragged || dragged.array !== array) return; e.preventDefault(); const from = dragged.index; dragged = null; if (from !== index) { change(() => moveTo(array, from, index)); render(); } });
}

// ---- the top
function renderTop() {
    const g = girl();
    $('top').replaceChildren(
        h('h1', {}, 'Skladač promptů'),
        h('label', {}, 'Dívka', h('select', {id: 'girlselect', onchange: e => { data.ui.girl = e.target.value; edit = null; touch(); render(); }}, data.girls.length ? data.girls.map(x => h('option', {value: x.id, selected: x === g}, x.name)) : h('option', {}, 'žádná'))),
        h('button', {onclick: addGirl}, 'Nová dívka'),
        h('label', {}, 'Program', h('select', {id: 'target', onchange: e => { data.ui.target = e.target.value; touch(); renderResult(); }}, Object.entries(TARGETS).map(([k, t]) => h('option', {value: k, selected: k === data.ui.target}, t.name)))),
        h('button', {onclick: () => settings()}, 'Společné nastavení'),
        h('button', {onclick: files}, 'Export, import' + (store.file ? ', zálohy' : '')),
        h('button', {id: 'undo', className: 'icon', title: 'Zpět (Ctrl+Z)', 'aria-label': 'Zpět', onclick: undo}, '↶'),
        h('button', {id: 'redo', className: 'icon', title: 'Znovu (Ctrl+Y)', 'aria-label': 'Znovu', onclick: redo}, '↷'),
        h('div', {id: 'status', role: 'status'}));
    showStatus();
}
function addGirl() {
    const input = h('input', {type: 'text', id: 'newgirl'}), place = h('div', {});
    const from = h('select', {id: 'template', onchange: () => showParts()}, h('option', {value: ''}, 'Prázdná'), data.girls.map(g => h('option', {value: g.id}, g.name)));
    const source = () => data.girls.find(g => g.id === from.value);
    const showParts = () => {
        const g = source();
        place.replaceChildren(...(g ? [h('span', {className: 'cap'}, 'Převzít text částí (ostatní vzniknou prázdné)'), h('div', {className: 'picks'}, g.parts.map(p => h('label', {className: 'check'}, h('input', {type: 'checkbox', value: p.id, checked: p.kind !== TRIGGER}), p.name + (p.pos || p.neg ? '' : ' (prázdná)'))),
            (g.lora || g.loraWeight) && h('label', {className: 'check'}, h('input', {type: 'checkbox', id: 'takelora'}), 'Soubor a síla LoRA'))] : [h('p', {className: 'hint'}, 'Dostane prázdné části pro obličej, vlasy, postavu a další, které jen vyplníš.')]));
    };
    showParts();
    const d = dialog('Nová dívka', [h('label', {className: 'field'}, h('span', {}, 'Jméno'), input), h('label', {className: 'field'}, h('span', {}, 'Šablona'), from), place], [['Vytvořit', () => {
        const g = source(), name = freeName(input.value.trim() || 'Nová dívka', data.girls.map(x => x.name));
        const made = g ? girlFrom(g, name, [...place.querySelectorAll('.picks input[value]:checked')].map(x => x.value), !!($('takelora') && $('takelora').checked)) : emptyGirl(name);
        change(() => data.girls.push(made));
        data.ui.girl = made.id; edit = null;
        render();
    }, 'main']]);
    input.focus();
    input.addEventListener('keydown', e => { if (e.key === 'Enter') d.querySelector('button.main').click(); });
}

// ---- types on the left
const plainText = s => s.normalize('NFD').replace(/\p{M}/gu, '').toLowerCase();
function renderTypes(keep) {
    const nav = $('types'), top = nav.scrollTop, words = plainText(search.trim());
    const matches = t => !words || plainText([t.cs, t.id, t.file, ...(t.files || [])].join(' ')).includes(words);
    const row = (t, where) => h('button', {className: 'type', 'data-type': t.id, 'data-where': where, 'aria-current': String(t.id === type().id), onclick: () => pick(t.id)},
        h('span', {className: 'name'}, t.cs, h('small', {}, t.id === t.file ? t.id : t.id + ' · ' + t.file)), h('span', {className: 'count'}));
    const groups = [{name: '★ Oblíbené', id: 'fav', types: allTypes().filter(t => data.types[t.id].fav)}, ...GROUPS, {name: 'Vlastní typy', types: data.own}];
    const out = [];
    for (const g of groups) {
        const show = g.types.filter(matches), closed = !words && data.ui.closed[g.name];
        if (!show.length) continue;
        out.push(h('button', {className: 'group', 'aria-expanded': String(!closed), onclick: () => { data.ui.closed[g.name] = !data.ui.closed[g.name]; touch(); renderTypes(); }}, (closed ? '▸ ' : '▾ ') + g.name + ' (' + show.length + ')'));
        if (!closed) out.push(...show.map(t => row(t, g.id || 'list')));
    }
    if (!out.length) out.push(h('p', {className: 'hint'}, 'Nic takového tu není.'));
    if (!keep) nav.replaceChildren(h('div', {className: 'find'}, h('input', {type: 'search', id: 'search', placeholder: 'Hledat typ…', 'aria-label': 'Hledat typ', value: search, oninput: e => { search = e.target.value; renderTypes(true); }})), h('div', {id: 'typelist'}), h('button', {onclick: ownType, style: 'margin-top:12px'}, 'Přidat vlastní typ'));
    $('typelist').replaceChildren(...out);
    nav.scrollTop = top;
    renderCounts();
}
function renderCounts() {
    for (const b of document.querySelectorAll('.type[data-type]')) {
        const n = variants({id: b.dataset.type}).filter(filled).length, c = b.querySelector('.count');
        c.textContent = n;
        c.className = 'count' + (n ? '' : ' none');
        c.title = n ? 'Vyplněných variant: ' + n : 'Zatím bez textu';
    }
}
function pick(id) { data.ui.type = id; edit = null; touch(); renderWork(); renderResult(); for (const b of document.querySelectorAll('.type[data-type]')) b.setAttribute('aria-current', String(b.dataset.type === id)); $('work').scrollTop = 0; }
function ownType() {
    const cs = h('input', {type: 'text'}), file = h('input', {type: 'text', placeholder: 'například profile'}), bad = h('p', {className: 'bad'});
    dialog('Vlastní typ', [h('label', {className: 'field'}, h('span', {}, 'Název'), cs), h('label', {className: 'field'}, h('span', {}, 'Začátek názvu souboru'), file), h('p', {className: 'hint'}, 'Hra použije jen názvy, které zná. Jiný název se hodí pro obrázky mimo hru.'), bad], [['Přidat', () => {
        const f = file.value.trim();
        if (!cs.value.trim() || !/^[\w -]+$/.test(f)) { bad.textContent = 'Vyplň název a název souboru z písmen bez diakritiky a číslic.'; return false; }
        const made = {id: 'own-' + newId(), cs: cs.value.trim(), file: f};
        change(() => { data.own.push(made); data.types[made.id] = {variants: firstVariants({}), fav: false}; });
        data.ui.type = made.id; edit = null;
        render();
    }, 'main']]);
    cs.focus();
}

// ---- the middle: variants of the type and parts of the girl
function renderWork() { renderVariant(); renderGirl(); $('work').querySelectorAll('textarea').forEach(fit); }
function renderVariant() {
    const t = type(), own = data.own.includes(t), all = variants(), v = variant(), entry = data.types[t.id];
    const names = ids => ids.slice(0, 5).map(nameOf).join(', ') + (ids.length > 5 ? ' a dalších ' + (ids.length - 5) : '');
    const select = id => { data.ui.sel[t.id] = id; edit = null; };
    const tabs = all.map((x, i) => {
        const b = h('button', {'aria-pressed': String(x === v), title: 'Přetažením nebo Alt+šipkou změníš pořadí', onclick: () => { select(x.id); touch(); renderWork(); renderResult(); }}, x.name);
        sortable(b, b, all, i, 'variant');
        return b;
    });
    $('variant').replaceChildren(h('div', {className: 'box type'},
        h('div', {className: 'row'}, h('h2', {}, t.cs), h('code', {}, t.id.startsWith('own-') ? t.file : t.id), h('span', {className: 'grow'}),
            h('button', {className: 'icon', 'aria-pressed': String(entry.fav), title: 'Oblíbené typy jsou i nahoře v seznamu', onclick: () => { change(() => { entry.fav = !entry.fav; }); renderTypes(); renderVariant(); }}, entry.fav ? '★ Oblíbený' : '☆ Oblíbený'),
            own && h('button', {onclick: () => confirmDelete('Typ „' + t.cs + '“ zmizí i se svými variantami.', () => { change(() => { data.own.splice(data.own.indexOf(t), 1); delete data.types[t.id]; }); data.ui.type = 'profile'; render(); })}, 'Smazat typ')),
        !own && h('p', {className: 'hint'}, t.missing.length ? 'Když chybí, hra použije: ' + names(t.missing) + '. Když chybí i ty, výchozí obrázky hry.' : 'Když chybí, hra použije výchozí obrázky.', h('br'), t.serves.length ? 'Sám zastoupí: ' + names(t.serves) + '.' : 'Jiný typ nezastoupí.'),
        h('div', {className: 'tabs', role: 'group', 'aria-label': 'Varianty'}, tabs, h('button', {onclick: () => { const made = makeVariant({name: freeName('Varianta ' + (all.length + 1), all.map(x => x.name)), size: v.size}); change(() => all.push(made)); select(made.id); render(); $('vpos').focus(); }}, '+ Nová varianta')),
        field('Co je na obrázku (pozitivní, anglicky)', v, 'pos', {rows: 2, id: 'vpos', placeholder: 'full body, reading a book in a garden, wearing a long coat'}),
        field('Co na něm nemá být (negativní)', v, 'neg', {rows: 1, id: 'vneg'}),
        h('label', {className: 'check'}, h('input', {type: 'checkbox', id: 'voutfit', checked: v.outfit, onchange: e => { change(() => { v.outfit = e.target.checked; }); renderResult(); }}), 'Má vlastní oblečení (výchozí oblečení dívky se vynechá)'),
        h('div', {className: 'row end'}, field('Název varianty', v, 'name', {after: () => { const b = document.querySelector('.tabs [aria-pressed=true]'); if (b) b.textContent = v.name; renderResult(); }}),
            h('button', {onclick: () => { const made = {...v, id: newId(), name: freeName(v.name, all.map(x => x.name))}; change(() => all.splice(all.indexOf(v) + 1, 0, made)); select(made.id); render(); }}, 'Duplikovat'),
            h('button', {onclick: () => confirmDelete('Varianta „' + v.name + '“ zmizí.', () => { change(() => { all.splice(all.indexOf(v), 1); if (!all.length) all.push(...firstVariants({})); }); edit = null; render(); }, filled(v) || !!v.note)}, 'Smazat')),
        h('details', {id: 'more', open: !!(v.omit || v.note)}, h('summary', {}, 'Vynechat výrazy, rozměr, poznámka'), h('div', {style: 'display:flex;flex-direction:column;gap:9px;margin-top:6px'},
            field('Vynechat z výsledku', v, 'omit', {id: 'vomit', placeholder: 'solo', hint: 'Výrazy oddělené čárkou, které sem nemají přijít od dívky ani ze společného nastavení.'}),
            h('div', {className: 'row end'},
                (() => { const f = field('Rozměr', v, 'size'); f.querySelector('input').setAttribute('list', 'sizes'); return f; })(), h('datalist', {id: 'sizes'}, ['832 × 1216', '1216 × 832', '1024 × 1024', '896 × 1152'].map(s => h('option', {value: s}))),
                field('Poznámka pro tebe', v, 'note', {}))))));
}
function renderGirl() {
    const g = girl();
    if (!g) { $('girl').replaceChildren(h('div', {className: 'box girl'}, h('h2', {}, 'Žádná dívka'), h('p', {}, 'Přidej dívku a popiš její vzhled. Použije se u všech jejích obrázků.'), h('div', {}, h('button', {className: 'main', onclick: addGirl}, 'Nová dívka')))); return; }
    const alone = p => { if (p.on && ONE_ONLY.includes(p.kind)) for (const o of g.parts) if (o !== p && o.kind === p.kind) o.on = false; };
    const cards = g.parts.map((p, i) => {
        const handle = h('span', {className: 'handle', role: 'button', tabIndex: 0, title: 'Přetáhni, nebo použij šipky', 'aria-label': 'Přesunout část ' + p.name}, '⠿');
        const card = h('div', {className: 'part' + (p.on ? '' : ' off'), 'data-part': p.id},
            h('div', {className: 'head'}, handle,
                h('input', {type: 'checkbox', checked: p.on, 'aria-label': 'Používat část ' + p.name, title: 'Používat', onchange: e => { change(() => { p.on = e.target.checked; alone(p); }); renderGirl(); $('girl').querySelectorAll('textarea').forEach(fit); renderResult(); }}),
                h('input', {type: 'text', value: p.name, 'aria-label': 'Název části', oninput: e => { change(() => { p.name = e.target.value; }, p.id + 'name'); renderResult(); }}),
                h('select', {'aria-label': 'Druh', onchange: e => { change(() => { p.kind = e.target.value; alone(p); }); renderGirl(); $('girl').querySelectorAll('textarea').forEach(fit); renderResult(); }}, KINDS.map(k => h('option', {selected: k === p.kind}, k))),
                h('button', {className: 'icon', 'aria-label': 'Smazat část ' + p.name, title: 'Smazat', onclick: () => confirmDelete('Část „' + p.name + '“ zmizí.', () => { change(() => g.parts.splice(g.parts.indexOf(p), 1)); render(); }, !!(p.pos || p.neg))}, '✕')),
            h('textarea', {rows: 1, value: p.pos, spellcheck: false, 'aria-label': p.name + ', pozitivní', 'data-field': 'pos', placeholder: PLACE[p.kind], oninput: e => { change(() => { p.pos = e.target.value; }, p.id + 'pos'); fit(e.target); renderResult(); }}),
            h('details', {open: !!p.neg}, h('summary', {}, 'Negativní'), h('textarea', {rows: 1, value: p.neg, spellcheck: false, 'aria-label': p.name + ', negativní', 'data-field': 'neg', oninput: e => { change(() => { p.neg = e.target.value; }, p.id + 'neg'); fit(e.target); renderResult(); }})));
        sortable(card, handle, g.parts, i, 'part');
        return card;
    });
    $('girl').replaceChildren(h('div', {className: 'box girl'},
        h('div', {className: 'row end'}, field('Dívka', g, 'name', {id: 'girlname', after: () => { const o = $('girlselect').selectedOptions[0]; if (o) o.textContent = g.name; renderResult(); }}), field('Soubor LoRA', g, 'lora', {placeholder: 'nepovinné'}),
            h('div', {style: 'width:80px'}, field('Síla LoRA', g, 'loraWeight', {placeholder: '0.8'})),
            h('button', {onclick: () => { const made = makeGirl({...JSON.parse(JSON.stringify(g)), id: '', name: freeName(g.name, data.girls.map(x => x.name)), parts: g.parts.map(p => ({...p, id: ''}))}); change(() => data.girls.splice(data.girls.indexOf(g) + 1, 0, made)); data.ui.girl = made.id; edit = null; render(); }}, 'Duplikovat'),
            h('button', {onclick: () => confirmDelete('Dívka „' + g.name + '“ zmizí i se svými částmi.', () => { change(() => data.girls.splice(data.girls.indexOf(g), 1)); edit = null; render(); })}, 'Smazat dívku')),
        h('p', {className: 'hint', id: 'girlfile'}),
        h('p', {className: 'hint'}, 'Popiš vlastní kreslenou postavu, ne skutečného člověka. Zaškrtnuté části se použijí. Vlasy a oblečení platí vždy jen jedny.'),
        cards, h('div', {}, h('button', {onclick: () => { change(() => g.parts.push(makePart({name: 'Nová část', kind: 'Jiné'}))); render(); [...$('girl').querySelectorAll('.part')].pop().querySelector('textarea').focus(); }}, '+ Přidat část'))));
    $('girlname').addEventListener('blur', () => { if (disk.girls.has(g.id) && disk.girls.get(g.id).name !== g.name) touch(); });
    showFile();
}
function showFile() { const g = girl(), d = g && disk.girls.get(g.id); if ($('girlfile')) $('girlfile').textContent = d && store.file ? 'Uloženo v souboru ' + GIRLS + d.file : ''; }
const PLACE = {'Obličej': 'oval face, green eyes, freckles', 'Vlasy': 'long wavy red hair', 'Postava': 'tall, athletic build, tanned skin', 'Znamení': 'small scar on the left cheek', 'Výchozí oblečení': 'wearing a dark green traveling cloak, leather boots', 'Spouštěcí slovo LoRA': 'slovo, na které je LoRA naučená', 'Jiné': ''};

// ---- the result on the right
const composed = () => compose({common: {...common(), neg: negative().neg}, girl: girl(), variant: variant(), order: data.order, preg: data.ui.preg ? data.preg : ''});
function finished() {
    const c = composed(), target = data.ui.target;
    if (!edit) return {c, pos: write(c.pos, target), neg: write(c.neg, target), young: checkAdult(c.pos)};
    const asTokens = text => splitPrompt(text).map(t => ({text: t, source: null}));
    return {c, pos: write(asTokens(edit.pos), target), neg: write(asTokens(edit.neg), target), young: checkAdult(asTokens(edit.pos))};
}
function goTo(source) {
    if (!source) return;
    if (source.kind === 'common') { settings(); const el = $('c-' + source.field); if (el) el.focus(); return; }
    const el = source.kind === 'type' ? $(source.field === 'neg' ? 'vneg' : 'vpos') : document.querySelector(`[data-part="${source.id}"] [data-field="${source.field}"]`);
    if (!el) return;
    if (el.closest('details')) el.closest('details').open = true;
    el.scrollIntoView({block: 'center'});
    el.focus();
    const box = el.closest('.part') || el;
    box.classList.remove('flash'); void box.offsetWidth; box.classList.add('flash');
}
function renderResult() {
    const f = finished(), target = data.ui.target, g = girl(), v = variant(), file = fileName(typeFile(), typeNumber(), data.ui.preg), t = type();
    const show = (tokens, id) => h('div', {className: 'out', id, tabIndex: 0, role: 'group', 'aria-label': id === 'outpos' ? 'Pozitivní prompt' : 'Negativní prompt'}, tokens.length ? tokens.flatMap((x, i) => [i ? ', ' : '', h('span', {className: 'k-' + x.source.kind, title: x.source.label + ' (kliknutím upravíš)', onclick: () => goTo(x.source)}, convert(x.text, target))]) : h('em', {className: 'hint'}, 'prázdný'));
    const area = (key, label) => h('textarea', {id: 'edit' + key, rows: key === 'pos' ? 9 : 5, value: edit[key], spellcheck: false, 'aria-label': label, oninput: e => { edit[key] = e.target.value; renderNotes(finished()); }});
    const scroll = ['outpos', 'outneg'].map(id => $(id) ? $(id).scrollTop : 0);
    $('result').replaceChildren(
        h('div', {className: 'row'}, h('h2', {className: 'grow'}, 'Výsledek'), h('span', {className: 'legend row'}, h('span', {className: 'k-girl'}, 'dívka'), h('span', {className: 'k-type'}, 'typ'), h('span', {className: 'k-common'}, 'společné'))),
        h('div', {className: 'sets'}, [['common', 'Společné nastavení', common()], ['negative', 'Společný negativní', negative()]].map(([key, label, now]) => h('label', {className: 'field'}, h('span', {}, label), h('select', {id: 'pick-' + key, onchange: e => { data.ui[key] = e.target.value; edit = null; touch(); renderResult(); }}, data[key].map(x => h('option', {value: x.id, selected: x === now}, x.name)))))),
        h('div', {id: 'notes', style: 'display:contents'}),
        edit ? area('pos', 'Pozitivní prompt, ruční úprava') : show(f.c.pos, 'outpos'),
        h('button', {className: 'main', id: 'copypos', title: 'Ctrl+Enter', onclick: () => copy('pos')}, 'Kopírovat pozitivní'),
        edit ? area('neg', 'Negativní prompt, ruční úprava') : show(f.c.neg, 'outneg'),
        h('button', {className: 'main', id: 'copyneg', title: 'Ctrl+Shift+Enter', onclick: () => copy('neg')}, 'Kopírovat negativní'),
        edit ? h('div', {className: 'row'}, h('button', {onclick: () => { edit = null; renderResult(); }}, 'Zahodit ruční úpravu'), h('button', {onclick: saveEdit}, 'Uložit jako novou variantu'))
            : h('div', {}, h('button', {onclick: () => { edit = {pos: f.c.pos.map(x => x.text).join(', '), neg: f.c.neg.map(x => x.text).join(', ')}; renderResult(); $('editpos').focus(); }}, 'Upravit ručně')),
        h('div', {className: 'box', style: 'margin:0'},
            h('div', {className: 'row'}, h('span', {}, 'Soubor'), h('code', {id: 'filename'}, file), h('span', {className: 'grow'}),
                h('button', {className: 'icon', 'aria-label': 'Nižší číslo', disabled: typeNumber() < 2, onclick: () => { data.ui.number[t.id] = typeNumber() - 1; touch(); renderResult(); }}, '−'), h('button', {className: 'icon', 'aria-label': 'Vyšší číslo', onclick: () => { data.ui.number[t.id] = typeNumber() + 1; touch(); renderResult(); }}, '+')),
            t.files && h('label', {className: 'row'}, 'Druh souboru', h('select', {id: 'filekind', className: 'grow', style: 'width:auto', onchange: e => { data.ui.file[t.id] = e.target.value; touch(); renderResult(); }}, [t.file, ...t.files].map(x => h('option', {selected: x === typeFile()}, x)))),
            h('div', {className: 'row'}, h('button', {id: 'copyfile', onclick: () => put(file, 'Název souboru zkopírován.')}, 'Kopírovat název souboru'), h('label', {className: 'check'}, h('input', {type: 'checkbox', id: 'preg', checked: !!data.ui.preg, onchange: e => { data.ui.preg = e.target.checked; edit = null; touch(); renderResult(); }}), 'Těhotná')),
            v.size && h('div', {}, 'Rozměr: ' + v.size),
            g && g.lora && h('div', {id: 'lora'}, 'V programu nastav LoRA: ' + g.lora + (g.loraWeight ? ', síla ' + g.loraWeight : '')),
            h('p', {className: 'hint'}, 'Obrázek patří do složky vedle souboru dívky, která se jmenuje stejně jako ten soubor. Když je v ní images.xml, hra se řídí jím.')));
    if ($('outpos')) $('outpos').scrollTop = scroll[0];
    if ($('outneg')) $('outneg').scrollTop = scroll[1];
    renderNotes(f);
}
function renderNotes(f) {
    const v = variant(), out = [];
    for (const y of f.young) out.push(h('div', {className: 'note stop', role: 'alert'}, '„' + y.word + '“ popisuje dítě nebo dospívající' + (y.source ? ' (' + y.source.label + ')' : '') + '. Postavy jsou dospělé, dokud to neopravíš, pozitivní prompt nejde zkopírovat. ', y.source && h('button', {onclick: () => goTo(y.source)}, 'Ukázat')));
    if (edit) out.push(h('div', {className: 'note'}, 'Ruční úprava je jednorázová. Při změně dívky nebo typu zmizí, pokud ji neuložíš jako variantu.'));
    else {
        if (!v.pos.trim()) out.push(h('div', {className: 'note'}, 'Tahle varianta je prázdná, výsledek je jen z dívky a společného nastavení.'));
        if (f.c.both.length) out.push(h('div', {className: 'note'}, 'V pozitivním i negativním je zároveň: ' + f.c.both.join(', ')));
    }
    if (data.ui.target === 'plain') out.push(h('div', {className: 'note'}, 'Některé modely, třeba FLUX, negativní prompt nepoužívají.'));
    $('notes').replaceChildren(...out);
    $('copypos').disabled = !!f.young.length;
}
async function put(text, done, from) {
    try { await navigator.clipboard.writeText(text); toast(done); return; } catch { /* the old way */ }
    const t = h('textarea', {value: text, readOnly: true, style: 'position:fixed;top:0;left:0;opacity:0'});
    document.body.append(t); t.select();
    let ok = false;
    try { ok = document.execCommand('copy'); } catch { /* neither */ }
    t.remove();
    if (ok) { toast(done); return; }
    const shown = h('textarea', {value: text, readOnly: true, rows: 8});
    dialog('Schránka nefunguje', [h('p', {}, 'Text je označený, zkopíruj ho klávesami Ctrl+C.'), shown]);
    shown.focus(); shown.select();
}
function copy(which) {
    const f = finished();
    if (which === 'pos' && f.young.length) { toast('Nejdřív oprav výraz „' + f.young[0].word + '“.'); return; }
    return put(f[which], which === 'pos' ? 'Pozitivní prompt zkopírován.' : 'Negativní prompt zkopírován.');
}
function saveEdit() {
    const v = variant(), all = variants(), diff = variantFromEdit(edit.pos, edit.neg, composed());
    const made = makeVariant({name: freeName(v.name, all.map(x => x.name)), size: v.size, outfit: v.outfit, ...diff, omit: [v.omit, diff.omit].filter(Boolean).join(', ')});
    change(() => all.splice(all.indexOf(v) + 1, 0, made));
    data.ui.sel[type().id] = made.id; edit = null;
    render();
    toast('Uloženo jako „' + made.name + '“.');
}

// ---- common settings, export, import and backups
function settings(orderOpen = false) {
    const c = common(), old = document.querySelector('dialog.settings'), after = () => renderResult();
    const again = (open = false) => { render(); settings(open === true); };
    if (old) old.close();
    const steps = h('ol', {style: 'margin:0;padding-left:22px'}, data.order.map((s, i) => h('li', {}, STEPS[s] + ' ', h('button', {type: 'button', className: 'icon', 'aria-label': STEPS[s] + ' výš', disabled: !i, onclick: () => { change(() => moveTo(data.order, i, i - 1)); again(true); }}, '↑'), ' ', h('button', {type: 'button', className: 'icon', 'aria-label': STEPS[s] + ' níž', disabled: i === data.order.length - 1, onclick: () => { change(() => moveTo(data.order, i, i + 1)); again(true); }}, '↓'))));
    // the common texts and the negative prompts are two lists, each with its own choice
    const sets = (key, title, now, fresh, fields) => h('fieldset', {id: 'set-' + key}, h('legend', {}, title),
        h('div', {className: 'row end'}, h('label', {className: 'field grow'}, h('span', {}, 'Použít'), h('select', {id: 'set-pick-' + key, onchange: e => { data.ui[key] = e.target.value; edit = null; touch(); again(); }}, data[key].map(x => h('option', {value: x.id, selected: x === now}, x.name)))),
            [['Nová', fresh], ['Duplikovat', now]].map(([text, like]) => h('button', {type: 'button', onclick: () => { const made = {...like, id: newId(), name: freeName(like.name, data[key].map(x => x.name))}; change(() => data[key].push(made)); data.ui[key] = made.id; edit = null; again(); const el = $('set-name-' + key); el.focus(); el.select(); }}, text)),
            h('button', {type: 'button', disabled: data[key].length < 2, onclick: () => confirmDelete('„' + now.name + '“ zmizí.', () => { change(() => data[key].splice(data[key].indexOf(now), 1)); edit = null; again(); })}, 'Smazat')),
        field('Název', now, 'name', {id: 'set-name-' + key, after: () => { $('set-pick-' + key).selectedOptions[0].textContent = now.name; renderResult(); }}), fields);
    const n = negative(), d = dialog('Společné nastavení', [
        h('p', {className: 'hint'}, 'Přidá se ke každému obrázku. Všechno jde upravit i smazat, nástroj sám nic navíc nepřidává.'),
        sets('common', 'Kvalita a styl', c, makeCommon({name: 'Nové nastavení'}), [field('Začátek', c, 'start', {rows: 2, after, id: 'c-start'}), field('Konec', c, 'end', {rows: 2, after, id: 'c-end'})]),
        sets('negative', 'Negativní prompt', n, makeNegative({name: 'Nový negativní'}), [field('Text', n, 'neg', {rows: 3, after, id: 'c-neg'})]),
        field('Text pro zaškrtnuté „Těhotná“', data, 'preg', {after, id: 'c-preg'}),
        h('details', {open: orderOpen}, h('summary', {}, 'Pořadí částí v pozitivním promptu'), steps, h('button', {type: 'button', onclick: () => { change(() => { data.order = [...DEFAULT_ORDER]; }); again(true); }}, 'Výchozí pořadí'))]);
    d.classList.add('settings');
}
function download(name, value) {
    const a = h('a', {href: URL.createObjectURL(new Blob([JSON.stringify(value, null, 1)], {type: 'application/json'})), download: name.replace(/[\\/:*?"<>|]/g, '_') + '.json'});
    document.body.append(a); a.click(); a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 10000);
}
async function files() {
    const g = girl(), t = type(), input = h('input', {type: 'file', id: 'importfile', accept: '.json,application/json', onchange: async () => { if (input.files[0]) { const text = await input.files[0].text(); d.close(); importText(text); } }});
    const place = h('div', {});
    const d = dialog('Export, import a zálohy', [
        h('h3', {}, 'Export do souboru'), h('div', {className: 'row'}, h('button', {type: 'button', onclick: () => download('prompty-vse', exportData(data, 'all'))}, 'Všechno'), g && h('button', {type: 'button', onclick: () => download('divka-' + g.name, exportData(data, 'girl', g.id))}, 'Dívka ' + g.name), h('button', {type: 'button', onclick: () => download('typ-' + t.file, exportData(data, 'type', t.id))}, 'Typ ' + t.cs)),
        h('h3', {}, 'Import ze souboru'), h('p', {className: 'hint'}, 'Nejdřív uvidíš, co se přidá.'), input, place]);
    if (!store.file) { place.append(h('p', {className: 'note'}, 'Data jsou jen v tomto prohlížeči. Do souboru se ukládají, když skladač spustíš přes PromptBuilder.cmd.')); return; }
    const names = await store.copies().catch(() => []);
    place.append(h('h3', {}, 'Zálohy'), h('p', {className: 'hint'}, 'Každý den se před první úpravou uloží předchozí stav, a taky před smazáním dívky. Zůstává posledních 10 od každého.'), names.length ? h('div', {className: 'row'}, h('select', {id: 'backup', className: 'grow', style: 'width:auto'}, names.map(n => h('option', {value: n}, niceBackup(n)))), h('button', {type: 'button', onclick: async () => {
        const read = await readCopy($('backup').value);
        if (!read) { toast('Tahle záloha nejde přečíst.'); return; }
        d.close();
        change(() => { data = {...read, ui: data.ui}; }); edit = null;
        render();
        toast('Záloha je obnovená. Předchozí stav vrátíš tlačítkem Zpět.');
    }}, 'Obnovit')) : h('p', {}, 'Zatím žádná.'));
}
/// The data in a copy, or null. The first version kept them in one file.
async function readCopy(name) {
    try {
        const files = name.endsWith('.json') ? [{...await store.read('zalohy/' + name), name: MAIN}] : await readFiles(name);
        return assemble(files, GROUPS).data || null;
    } catch { return null; }
}
function niceBackup(name) { const m = /(\d{4})-(\d\d)-(\d\d)(?:-(\d\d)(\d\d))?/.exec(name); return m ? Number(m[3]) + '. ' + Number(m[2]) + '. ' + m[1] + (m[4] ? ' v ' + m[4] + ':' + m[5] + ', před smazáním nebo přepsáním' : ', stav před první úpravou') : name; }
function importText(text) {
    const plan = planImport(text, data);
    if (plan.error) { dialog('Import se nepovedl', [h('p', {}, plan.error)]); return; }
    const {girls, variants: vs, common: cs, negative: ns, own, unknown} = plan;
    if (!girls.length && !vs.length && !cs.length && !ns.length && !own.length) { dialog('Import', [h('p', {}, 'V souboru není nic, co by tu ještě nebylo.' + (unknown ? ' Neznámých typů: ' + unknown + '.' : ''))]); return; }
    const clash = {}, body = [];
    if (girls.length) body.push(h('h3', {}, 'Dívky: ' + girls.length), h('ul', {}, girls.map(({girl: g, clash: same}) => h('li', {}, g.name + ' ', same && h('select', {style: 'width:auto', 'aria-label': 'Co s dívkou ' + g.name, onchange: e => { clash[g.id] = e.target.value; }}, h('option', {value: 'copy'}, 'už tu je: přidat jako další'), h('option', {value: 'replace'}, 'už tu je: nahradit'), h('option', {value: 'skip'}, 'už tu je: vynechat'))))));
    if (vs.length) { const by = {}; for (const v of vs) (by[v.type] = by[v.type] || []).push(v.variant.name); body.push(h('h3', {}, 'Varianty: ' + vs.length), h('ul', {}, Object.entries(by).map(([k, n]) => h('li', {}, (own.find(o => o.id === k) || {cs: nameOf(k)}).cs + ': ' + n.join(', '))))); }
    if (own.length) body.push(h('p', {}, 'Vlastní typy: ' + own.map(o => o.cs).join(', ')));
    if (cs.length) body.push(h('p', {}, 'Společné nastavení: ' + cs.map(c => c.name).join(', ')));
    if (ns.length) body.push(h('p', {}, 'Negativní prompty: ' + ns.map(c => c.name).join(', ')));
    if (unknown) body.push(h('p', {className: 'note'}, 'Typy, které tahle verze nezná, se vynechají: ' + unknown));
    dialog('Co se přidá', body, [['Přidat', () => { change(() => applyImport(data, plan, clash)); edit = null; render(); toast('Přidáno.'); }, 'main']]);
}

// ---- keys, and the start
function render() { renderTop(); renderTypes(); renderWork(); renderResult(); }
document.addEventListener('keydown', e => {
    if (!data) return;
    const ctrl = e.ctrlKey || e.metaKey, key = e.key.toLowerCase(), modal = document.querySelector('dialog[open]');
    if (ctrl && e.key === 'Enter' && !modal) { e.preventDefault(); copy(e.shiftKey ? 'neg' : 'pos'); }
    else if (ctrl && !e.altKey && (key === 'z' || key === 'y') && !(e.target.id || '').startsWith('edit') && e.target.id !== 'search') {
        if (modal) return;
        e.preventDefault();
        (key === 'y' || e.shiftKey ? redo : undo)();
    } else if (ctrl && key === 's') { e.preventDefault(); save(); }
    else if ((e.key === 'ArrowDown' || e.key === 'ArrowUp') && (e.target.id === 'search' || e.target.classList.contains('type'))) {
        e.preventDefault();
        const rows = [...document.querySelectorAll('.type[data-type]')], at = e.target.id === 'search' ? -1 : rows.indexOf(e.target), next = rows[at + (e.key === 'ArrowDown' ? 1 : -1)];
        if (next) { next.focus(); pick(next.dataset.type); } else if (at === 0) $('search').focus();
    }
});
function begin(found) { data = found.data; disk = found.disk; broken = found.broken; base = found.disk.main ? JSON.parse(JSON.stringify(data)) : null; render();
    if (broken.length) dialog('Některé dívky nejdou přečíst', [h('p', {}, 'Tyhle soubory skladač nechal, jak jsou, a dívky z nich neukáže:'), h('ul', {}, broken.map(f => h('li', {}, GIRLS + f))), h('p', {}, 'Starší verzi najdeš ve složce zalohy.')]); }
async function start() {
    let files, found;
    try { files = await readFiles(); found = assemble(files, GROUPS); } catch (e) { document.body.replaceChildren(h('p', {style: 'padding:30px'}, 'Data nejde načíst: ' + e.message)); return; }
    if (found.data) {
        begin(found);
        // girls that are not in files of their own yet (format 1), or a copied file
        if (!disk.main || data.girls.some(g => !disk.girls.has(g.id) || disk.girls.get(g.id).text !== girlText(g)) || disk.main.text !== mainText(data)) touch();
        return;
    }
    if (found.error === 'newer') { document.body.replaceChildren(h('p', {style: 'padding:30px'}, 'Tvoje prompty uložila novější verze skladače. Použij ji, tahle by je mohla poškodit, a proto je neotevře.')); return; }
    if (!found.error) { begin({...found, data: firstData(GROUPS)}); touch(); return; }
    // prompty.json is broken: it is put aside, never overwritten. The girls have their own files and stay.
    let good = null;
    for (const name of await store.copies().catch(() => [])) { const d = await readCopy(name); if (d) { good = {name, data: d}; break; } }
    const girls = assemble(files.filter(f => f.name !== MAIN), GROUPS);
    const use = async d => {
        try { await store.aside(); } catch (e) { dialog('Nejde to', [h('p', {}, 'Poškozený soubor nejde přejmenovat: ' + e.message)]); return; }
        const here = girls.data ? girls.data.girls : [];
        begin({...girls, data: {...d, girls: here.length ? here : d.girls}});
        touch();
    };
    dialog('Uložené prompty nejdou přečíst', [h('p', {}, store.file ? 'Soubor prompty.json je poškozený. Zůstane vedle nástroje pod názvem prompty-poskozene. Dívky mají vlastní soubory a zůstanou.' : 'Data v prohlížeči jsou poškozená. Zůstanou v něm stranou.'), h('p', {}, good ? 'Poslední dobrá záloha: ' + niceBackup(good.name) + '.' : 'Žádná dobrá záloha tu není.')], [
        ['Začít znovu', () => { use(firstData(GROUPS)); }, good ? '' : 'main'], good && ['Obnovit zálohu', () => { use(good.data); }, 'main']].filter(Boolean), false);
}
start();

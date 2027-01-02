// Opening and saving. In Chrome and Edge the editor works with the files themselves; elsewhere they are uploaded and
// downloaded. Nothing ever leaves the computer.
(function (root) {
'use strict';
const GE = root.GE, F = GE.F = {};
F.disk = new Map();         // id of an open file -> {handle, dir, bytes, backedUp}: what is on the disk
F.STARS = 'Arena Stars';

F.canOpen = () => typeof root.showOpenFilePicker === 'function' && typeof root.showDirectoryPicker === 'function';
/// Can files be written where they are? Otherwise the changed ones are downloaded.
F.canSave = () => !!F.game || F.canOpen();
F.kindOf = name => /\.rgirlsx$/i.test(name) ? 'random' : /\.girlsx$/i.test(name) ? 'unique' : null;
F.isStar = file => file.kind === 'unique' && (file.star || file.path.split('/').slice(-2, -1)[0] === F.STARS ||
    (!file.path.includes('/') && GE.D.starNames.has(file.name.replace(/\.girlsx$/i, ''))));

/// A file of the editor from the bytes on the disk. One that can not be read has an error and no girls.
F.read = function (name, path, bytes, handle, dir) {
    const file = {id: GE.newId(), name, path, kind: F.kindOf(name), version: 0, parts: [], saved: '', encoding: 'utf-8', error: null};
    try {
        const {text, encoding} = GE.decode(bytes);
        const p = GE.parseFile(text, file.kind);
        Object.assign(file, {version: p.version, parts: p.parts, saved: text, encoding});
    } catch (e) { file.error = e.message; }
    F.disk.set(file.id, {handle: handle || null, dir: dir || null, bytes, backedUp: false});
    return file;
};
const bytesOf = async f => new Uint8Array(await f.arrayBuffer());

// ----- the game when "GirlEditor.cmd" has opened this page: GirlEditor.ps1 reads and writes the files. Its folders and files
// look like those of the browser, so everything else works the same.
const call = async (what, path, body) => {
    let answer;
    try { answer = await fetch(location.origin + location.pathname + what, {method: 'POST', headers: {'X-Path': encodeURIComponent(path)}, body}); }
    catch (e) { throw new Error(GE.t('Spouštěč editoru už neběží. Spusť znovu GirlEditor.cmd.')); }
    if (answer.status === 404) throw new DOMException(path, 'NotFoundError');
    if (!answer.ok) throw new Error(GE.t('Soubor {0} nejde přečíst ani zapsat: {1}', path, await answer.text()));
    return answer;
};
/// Windows does not tell capitals from small letters in a path.
const plain = path => (path.includes('\\') ? path.toLowerCase() : path).replace(/[\\/]+$/, '');
class GameEntry {
    constructor(kind, path) { this.kind = kind; this.path = path; this.name = path.split(/[\\/]/).filter(Boolean).pop() || path; }
    async isSameEntry(other) { return plain(this.path) === plain(other.path); }
    async queryPermission() { return 'granted'; }
    async requestPermission() { return 'granted'; }
}
class GameFile extends GameEntry {
    constructor(path) { super('file', path); }
    async getFile() { const bytes = await (await call('read', this.path)).arrayBuffer(); return {arrayBuffer: async () => bytes}; }
    async createWritable() { let all = null; return {write: async bytes => { all = bytes; }, abort: async () => {}, close: async () => { await call('write', this.path, all); }}; }
}
class GameDir extends GameEntry {
    constructor(path) { super('directory', path); }
    static async at(path) { return new GameDir((await (await call('list', path)).json()).path); }
    child(name) { return this.path.replace(/[\\/]$/, '') + (this.path.includes('\\') ? '\\' : '/') + name; }
    async resolve(other) { const a = plain(this.path), b = plain(other.path); return b === a || /^[\\/]/.test(b.slice(a.length)) && b.startsWith(a) ? [] : null; }
    async getDirectoryHandle(name) { return GameDir.at(this.child(name)); }
    async getFileHandle(name, options) {
        const file = new GameFile(this.child(name));
        if (!options || !options.create) await call('read', file.path);
        return file;
    }
    async *entries() {
        const {dirs, files} = await (await call('list', this.path)).json();
        for (const name of dirs) yield [name, new GameDir(this.child(name))];
        for (const name of files) yield [name, new GameFile(this.child(name))];
    }
}
const told = typeof document === 'undefined' ? null : document.querySelector('meta[name="girl-editor-game"]');
F.game = told ? new GameDir(told.content) : null;
if (F.game) {
    // the server ends when the page is gone, and hears from a page that is still there
    root.setInterval(() => call('ping', '').catch(() => {}), 20000);
    root.addEventListener('pagehide', () => navigator.sendBeacon(location.origin + location.pathname + 'bye'));
    root.addEventListener('pageshow', e => { if (e.persisted) call('ping', '').catch(() => {}); });
}

async function childDir(dir, name) { try { return await dir.getDirectoryHandle(name); } catch (e) { return null; } }
async function below(dir, names) { for (const name of names) dir = dir && await childDir(dir, name); return dir; }
/// Whoever picks the folder of the game or Resources gets Characters.
const usual = async dir => await below(dir, ['Resources', 'Characters']) || await below(dir, ['Characters']) || dir;
/// Where the picked folder is on the disk. The browser does not tell, but this page knows its own place, and may be in that folder.
async function homeOf(dir) {
    if (dir === F.game) return dir.path;
    if (location.protocol !== 'file:' || location.host) return null;
    const parts = decodeURIComponent(location.pathname).split('/').filter(Boolean), page = parts.pop();
    for (let i = parts.length - 1; i >= 0; --i) {
        if (parts[i] !== dir.name) continue;
        const d = await below(dir, parts.slice(i + 1));
        if (d && await exists(d, page)) return (/^[a-z]:$/i.test(parts[0]) ? '' : '/') + parts.slice(0, i + 1).join('/');
    }
    return null;
}
/// The folders the game reads its girls from, as its config.xml says: {list: [{path, handle, outside, arena}], missing: [path], named}
/// arena: the famous fighters and racers are there, and the town never reads it.
/// others: folders outside of the game that were picked before, by their path. One that was not has no handle.
F.folders = async function (dir, others) {
    let config = null;
    try { config = await dir.getFileHandle('config.xml'); } catch (e) { if (e.name !== 'NotFoundError') throw e; }
    const text = config ? GE.decode(await bytesOf(await config.getFile())).text : '', paths = GE.characterFolders(text), arenas = GE.arenaFolders(text);
    const list = [], missing = [], home = paths.length || arenas.length ? await homeOf(dir) : null;
    const find = async path => {
        const inside = GE.insideGame(path, home);
        const outside = !inside && dir !== F.game;                      // with the launcher every folder of config.xml can be read
        const handle = inside ? await below(dir, inside) : outside ? others[path] || null : await GameDir.at(path).catch(e => { if (e.name === 'NotFoundError') return null; throw e; });
        return {path, handle, outside, arena: false};
    };
    for (const path of paths) {
        const f = await find(path);
        if (!f.outside && !f.handle) missing.push(path);
        else list.push(f);
    }
    const named = list.length > 0;
    if (!named) list.push({path: 'Resources/Characters', handle: await usual(dir), outside: false, arena: false});
    const arena = [];
    for (const path of arenas.length ? arenas : config ? [GE.ARENA] : []) {
        const f = await find(path);
        if (!f.outside && !f.handle) { if (arenas.length) missing.push(path); continue; }
        f.arena = true;
        arena.push(f);
    }
    list.push(...arena);
    return {list, missing, named, config: !!config};
};
/// All girl files of these folders. arenas: those of them with the famous fighters and racers
F.readFolders = async function (dirs, progress, arenas = []) {
    const files = [], seen = [], isOneOf = async (d, all) => { for (const one of all) if (await one.isSameEntry(d)) return true; return false; };
    // usually the folder of the stars is in that of the girls and is read with it
    const isInside = async d => { for (const other of dirs) if (other !== d && !await isOneOf(d, [other]) && await other.resolve(d)) return true; return false; };
    const roots = [];
    for (const d of dirs) if (!arenas.includes(d) || !await isInside(d)) roots.push(d);
    dirs = roots;
    const walk = async (d, path) => {
        const inner = [], star = await isOneOf(d, arenas);
        for await (const [name, handle] of d.entries()) {
            if (handle.kind === 'directory') { if (!name.startsWith('.')) inner.push([name, handle]); continue; }
            if (!F.kindOf(name)) continue;
            const file = F.read(name, path + name, await bytesOf(await handle.getFile()), handle, d);
            file.star = star;
            files.push(file);
            if (progress) progress(files.length);
        }
        for (const [name, handle] of inner) if (!await isOneOf(handle, dirs)) await walk(handle, path + name + '/');
    };
    for (const d of dirs) {
        if (await isOneOf(d, seen)) continue;
        seen.push(d);
        const alike = seen.filter(s => s.name === d.name).length;
        await walk(d, dirs.length > 1 ? d.name + (alike > 1 ? ' (' + alike + ')' : '') + '/' : '');
    }
    // the game does not read a usual file of a star if there is one in the folder of config.xml
    const own = new Set(files.filter(f => f.star).map(f => f.name.toLowerCase()));
    return files.filter(f => f.star || !(F.isStar(f) && own.has(f.name.toLowerCase()))).sort((a, b) => a.path.localeCompare(b.path));
};
F.openHandles = async handles => Promise.all(handles.map(async h => F.read(h.name, h.name, await bytesOf(await h.getFile()), h, null)));
F.openUploads = async list => Promise.all(Array.from(list).filter(f => F.kindOf(f.name)).map(async f => F.read(f.name, f.name, await bytesOf(f), null, null)));

// The browser keeps the folder for the next time, but not always the permission to read it. All pages from the disk share
// one store, so the folder is kept for the place of this page: a copy in another game does not open the wrong girls.
const place = () => location.href.split(/[?#]/)[0];
const store = (mode, act) => new Promise((resolve, reject) => {
    const open = indexedDB.open('velvet-crown-girl-editor', 2);
    open.onupgradeneeded = () => { if (open.result.objectStoreNames.contains('folders')) open.result.deleteObjectStore('folders'); open.result.createObjectStore('folders'); };
    open.onerror = () => reject(open.error);
    open.onsuccess = () => {
        const t = open.result.transaction('folders', mode), request = act(t.objectStore('folders'));
        t.oncomplete = () => { open.result.close(); resolve(request.result); };
        t.onerror = t.onabort = () => { open.result.close(); reject(t.error); };
    };
});
/// kept: {dir, others}, the folder of the game and those outside of it by their path in config.xml
F.keepFolder = kept => store('readwrite', s => s.put(kept, place())).catch(e => console.warn('The folder is not remembered: ' + e));
F.allowed = async dir => await dir.queryPermission({mode: 'readwrite'}) === 'granted';
F.forgetFolder = () => store('readwrite', s => s.delete(place())).catch(() => {});
/// {dir, others, allowed}, or null
F.keptFolder = async function () {
    try {
        const kept = await store('readonly', s => s.get(place()));
        return kept ? Object.assign(kept, {allowed: await F.allowed(kept.dir)}) : null;
    } catch (e) { return null; }
};

F.download = function (name, bytes) {
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([bytes], {type: 'application/octet-stream'}));
    a.download = name;
    document.body.append(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 60000);
};
const stamp = () => { const d = new Date(), two = n => String(n).padStart(2, '0'); return d.getFullYear() + two(d.getMonth() + 1) + two(d.getDate()) + '-' + two(d.getHours()) + two(d.getMinutes()) + two(d.getSeconds()); };
/// The game reads *.girlsx and *.rgirlsx only, so a name that ends in something else is safe beside them.
F.backupName = name => name + '.' + stamp() + '.zaloha';

async function put(handle, bytes) {
    const w = await handle.createWritable();
    try { await w.write(bytes); } catch (e) { await w.abort().catch(() => {}); throw e; }
    await w.close();
    const back = await bytesOf(await handle.getFile());
    if (!GE.sameBytes(back, bytes)) throw new Error(GE.t('Po zápisu je v souboru něco jiného, než se ukládalo.'));
}
async function exists(dir, name) { try { await dir.getFileHandle(name); return true; } catch (e) { if (e.name === 'NotFoundError') return false; throw e; } }

/// Writes the file. dir: where a new one goes. Returns what happened: {how: 'saved' | 'downloaded', backup}
/// Throws {changed: true} if somebody else changed the file meanwhile, unless force is set.
F.save = async function (file, dir, force) {
    const disk = F.disk.get(file.id) || {handle: null, dir: null, bytes: null, backedUp: false};
    F.disk.set(file.id, disk);
    const bytes = GE.encode(GE.fileText(file.parts), file.encoding);
    let backup = null;
    // without the launcher the work of the user can still be saved as a download
    if (F.game && !await call('ping', '').then(() => true, () => false)) { F.download(file.name, bytes); disk.bytes = bytes; return {how: 'downloaded', backup}; }
    if (!disk.handle && dir && !disk.bytes) {                       // a new file in the open folder
        if (await exists(dir, file.name)) throw new Error(GE.t('Soubor {0} už ve složce je. Zvol jiný název.', file.name));
        const handle = await dir.getFileHandle(file.name, {create: true});
        await put(handle, bytes);
        Object.assign(disk, {handle, dir, backedUp: true});
    } else if (disk.handle) {
        const now = await bytesOf(await disk.handle.getFile());
        if (!force && !GE.sameBytes(now, disk.bytes)) throw Object.assign(new Error(GE.t('Soubor {0} mezitím změnil jiný program.', file.name)), {changed: true});
        if (disk.handle.requestPermission && await disk.handle.requestPermission({mode: 'readwrite'}) !== 'granted') throw new Error(GE.t('Prohlížeč nedostal povolení k zápisu.'));
        if (!disk.backedUp || force) {
            backup = F.backupName(file.name);
            if (disk.dir) await put(await disk.dir.getFileHandle(backup, {create: true}), now);
            else F.download(backup, now);                           // a single file does not tell its folder
            disk.backedUp = true;
        }
        await put(disk.handle, bytes);
    } else {
        F.download(file.name, bytes);
        disk.bytes = bytes;
        return {how: 'downloaded', backup};
    }
    disk.bytes = bytes;
    return {how: 'saved', backup};
};
})(typeof globalThis !== 'undefined' ? globalThis : this);

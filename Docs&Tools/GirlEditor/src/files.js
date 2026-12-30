// Opening and saving. In Chrome and Edge the editor works with the files themselves; elsewhere they are uploaded and
// downloaded. Nothing ever leaves the computer.
(function (root) {
'use strict';
const GE = root.GE, F = GE.F = {};
F.disk = new Map();         // id of an open file -> {handle, dir, bytes, backedUp}: what is on the disk
F.STARS = 'Arena Stars';

F.canOpen = () => typeof root.showOpenFilePicker === 'function' && typeof root.showDirectoryPicker === 'function';
F.kindOf = name => /\.rgirlsx$/i.test(name) ? 'random' : /\.girlsx$/i.test(name) ? 'unique' : null;
F.isStar = file => file.kind === 'unique' && (file.path.split('/').slice(-2, -1)[0] === F.STARS ||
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

async function childDir(dir, name) { try { return await dir.getDirectoryHandle(name); } catch (e) { return null; } }
/// All girl files of a folder. Whoever picks the folder of the game or Resources gets Characters.
F.openFolder = async function (dir, progress) {
    for (const step of [['Resources', 'Characters'], ['Characters']]) {
        let d = dir;
        for (const name of step) d = d && await childDir(d, name);
        if (d) { dir = d; break; }
    }
    const files = [];
    const walk = async (d, path) => {
        const dirs = [];
        for await (const [name, handle] of d.entries()) {
            if (handle.kind === 'directory') { if (!name.startsWith('.')) dirs.push([name, handle]); continue; }
            if (!F.kindOf(name)) continue;
            files.push(F.read(name, path + name, await bytesOf(await handle.getFile()), handle, d));
            if (progress) progress(files.length);
        }
        for (const [name, handle] of dirs) await walk(handle, path + name + '/');
    };
    await walk(dir, '');
    files.sort((a, b) => a.path.localeCompare(b.path));
    return {dir, files};
};
F.openHandles = async handles => Promise.all(handles.map(async h => F.read(h.name, h.name, await bytesOf(await h.getFile()), h, null)));
F.openUploads = async list => Promise.all(Array.from(list).filter(f => F.kindOf(f.name)).map(async f => F.read(f.name, f.name, await bytesOf(f), null, null)));

// The browser keeps the folder for the next time, but not always the permission to read it. All pages from the disk share
// one store, so the folder is kept for the place of this page: a copy in another game does not open the wrong girls.
const place = () => location.href.split(/[?#]/)[0];
const store = (mode, act) => new Promise((resolve, reject) => {
    const open = indexedDB.open('velvet-crown-girl-editor', 1);
    open.onupgradeneeded = () => open.result.createObjectStore('folders');
    open.onerror = () => reject(open.error);
    open.onsuccess = () => {
        const t = open.result.transaction('folders', mode), request = act(t.objectStore('folders'));
        t.oncomplete = () => { open.result.close(); resolve(request.result); };
        t.onerror = t.onabort = () => { open.result.close(); reject(t.error); };
    };
});
F.keepFolder = dir => store('readwrite', s => s.put(dir, place())).catch(e => console.warn('The folder is not remembered: ' + e));
F.forgetFolder = () => store('readwrite', s => s.delete(place())).catch(() => {});
/// {dir, allowed}, or null
F.keptFolder = async function () {
    try {
        const dir = await store('readonly', s => s.get(place()));
        return dir ? {dir, allowed: await dir.queryPermission({mode: 'readwrite'}) === 'granted'} : null;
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
    if (!GE.sameBytes(back, bytes)) throw new Error('Po zápisu je v souboru něco jiného, než se ukládalo.');
}
async function exists(dir, name) { try { await dir.getFileHandle(name); return true; } catch (e) { if (e.name === 'NotFoundError') return false; throw e; } }

/// Writes the file. dir: where a new one goes. Returns what happened: {how: 'saved' | 'downloaded', backup}
/// Throws {changed: true} if somebody else changed the file meanwhile, unless force is set.
F.save = async function (file, dir, force) {
    const disk = F.disk.get(file.id) || {handle: null, dir: null, bytes: null, backedUp: false};
    F.disk.set(file.id, disk);
    const bytes = GE.encode(GE.fileText(file.parts), file.encoding);
    let backup = null;
    if (!disk.handle && dir && !disk.bytes) {                       // a new file in the open folder
        if (await exists(dir, file.name)) throw new Error('Soubor ' + file.name + ' už ve složce je. Zvol jiný název.');
        const handle = await dir.getFileHandle(file.name, {create: true});
        await put(handle, bytes);
        Object.assign(disk, {handle, dir, backedUp: true});
    } else if (disk.handle) {
        const now = await bytesOf(await disk.handle.getFile());
        if (!force && !GE.sameBytes(now, disk.bytes)) throw Object.assign(new Error('Soubor ' + file.name + ' mezitím změnil jiný program.'), {changed: true});
        if (disk.handle.requestPermission && await disk.handle.requestPermission({mode: 'readwrite'}) !== 'granted') throw new Error('Prohlížeč nedostal povolení k zápisu.');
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

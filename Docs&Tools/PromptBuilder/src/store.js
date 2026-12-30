// Where the files are kept. Started by PromptBuilder.cmd, the page talks to its little server, which keeps them beside
// the tool. Opened by itself, it can only use the memory of the browser, under the same names.
// The names are prompty.json, divky/<girl>.json, and the same behind zalohy/<copy>/ for reading only.
// A write says which version it replaces ('none' for a new file) and gives {version} or {conflict: true}.
function makeStore() {
    if (document.querySelector('meta[name="prompt-builder-server"]')) {
        const ask = async (what, headers = {}, body = '') => {
            let answer;
            for (const k of ['X-Name', 'X-To']) if (k in headers) headers[k] = encodeURIComponent(headers[k]);
            try { answer = await fetch(what, {method: 'POST', body, headers, cache: 'no-store'}); } catch { throw new Error('okno spouštěče je zavřené, spusť PromptBuilder.cmd znovu'); }
            if (!answer.ok && answer.status !== 404 && answer.status !== 409) throw new Error(await answer.text() || 'chyba ' + answer.status);
            return answer;
        };
        const result = a => a.status === 200 ? {version: a.headers.get('X-Version')} : {conflict: true};
        addEventListener('pagehide', () => navigator.sendBeacon('bye'));
        addEventListener('pageshow', () => ask('ping').catch(() => {}));
        return {
            file: true,
            async list(copy = '') { return (await (await ask('list', {'X-Name': copy})).json()).files; },     // [{name, version}]
            async read(name) { const a = await ask('read', {'X-Name': name}); return a.status === 404 ? null : {name, text: await a.text(), version: a.headers.get('X-Version')}; },
            async write(name, text, base) { return result(await ask('write', {'X-Name': name, 'X-Base': base}, text)); },
            async rename(name, to, base) { return result(await ask('rename', {'X-Name': name, 'X-To': to, 'X-Base': base})); },
            async remove(name, base) { return result(await ask('remove', {'X-Name': name, 'X-Base': base})); },
            async snapshot() { await ask('snapshot'); },
            async copies() { return (await (await ask('copies')).json()).names; },
            async aside() { await ask('aside'); },
        };
    }
    const TOP = 'velvet-crown-prompty', key = name => name === 'prompty.json' ? TOP : TOP + '/' + name, get = name => localStorage.getItem(key(name));
    const fits = (name, base) => (get(name) ?? 'none') === base;
    return {
        file: false,
        async list() { return Object.keys(localStorage).filter(k => k === TOP || k.startsWith(TOP + '/')).map(k => ({name: k === TOP ? 'prompty.json' : k.slice(TOP.length + 1), version: localStorage.getItem(k)})); },
        async read(name) { const text = get(name); return text === null ? null : {name, text, version: text}; },
        async write(name, text, base) { if (!fits(name, base)) return {conflict: true}; localStorage.setItem(key(name), text); return {version: text}; },
        async rename(name, to, base) { if (!fits(name, base) || get(to) !== null) return {conflict: true}; localStorage.setItem(key(to), base); localStorage.removeItem(key(name)); return {version: base}; },
        async remove(name, base) { if (!fits(name, base)) return {conflict: true}; localStorage.removeItem(key(name)); return {version: ''}; },
        async snapshot() { },
        async copies() { return []; },
        async aside() { localStorage.setItem(TOP + '-poskozene', get('prompty.json') || ''); localStorage.removeItem(TOP); },
    };
}

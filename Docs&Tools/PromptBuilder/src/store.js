// Where the data are kept. Started by PromptBuilder.cmd, the page talks to its little server, which keeps prompty.json
// beside the tool. Opened by itself, it can only use the memory of the browser.
// load() gives {text, version} or null, save() gives {version}, {conflict: true} or throws.
function makeStore() {
    if (document.querySelector('meta[name="prompt-builder-server"]')) {
        const ask = async (what, headers = {}, body = '') => {
            let answer;
            try { answer = await fetch(what, {method: 'POST', body, headers, cache: 'no-store'}); } catch { throw new Error('okno spouštěče je zavřené, spusť PromptBuilder.cmd znovu'); }
            if (!answer.ok && answer.status !== 404 && answer.status !== 409) throw new Error(await answer.text() || 'chyba ' + answer.status);
            return answer;
        };
        addEventListener('pagehide', () => navigator.sendBeacon('bye'));
        addEventListener('pageshow', () => ask('ping').catch(() => {}));
        return {
            file: true,
            async load() { const a = await ask('load'); return a.status === 404 ? null : {text: await a.text(), version: a.headers.get('X-Version')}; },
            async save(text, version, force) {
                const a = await ask('save', {'X-Base': version || 'none', 'X-Force': force ? '1' : '0'}, text);
                return a.status === 409 ? {conflict: true} : {version: a.headers.get('X-Version')};
            },
            async backups() { return (await ask('backups')).json(); },
            async backup(name) { const a = await ask('backup', {'X-Name': name}); return a.status === 404 ? null : a.text(); },
            async aside() { await ask('aside'); },
        };
    }
    const KEY = 'velvet-crown-prompty', read = () => localStorage.getItem(KEY);
    return {
        file: false,
        async load() { const text = read(); return text === null ? null : {text, version: text}; },
        async save(text, version, force) {
            if (!force && (read() ?? '') !== (version ?? '')) return {conflict: true};
            localStorage.setItem(KEY, text);
            return {version: text};
        },
        async backups() { return []; },
        async backup() { return null; },
        async aside() { localStorage.setItem(KEY + '-poskozene', read() || ''); localStorage.removeItem(KEY); },
    };
}

// node "Docs&Tools/PromptBuilder/tests/test_launcher.js" pwsh [arguments of pwsh]
// Starts PromptBuilder.ps1 in a folder of its own and works with real files on the disk. Needs Playwright and PowerShell.
const fs = require('fs'), path = require('path'), os = require('os'), assert = require('assert'), {spawn} = require('child_process');
const {chromium} = require('playwright');
const here = path.join(__dirname, '..'), [shell, ...first] = process.argv.slice(2), eq = assert.deepStrictEqual;
if (!shell) { console.error('Say how to start PowerShell, for example: node test_launcher.js pwsh'); process.exit(2); }
const ok = name => console.log('ok   ' + name), wait = ms => new Promise(r => setTimeout(r, ms));
const until = async (what, test, ms = 15000) => { for (const end = Date.now() + ms; Date.now() < end;) { if (await test()) return; await wait(100); } throw new Error('not in time: ' + what); };

(async () => {
    const top = fs.mkdtempSync(path.join(os.tmpdir(), 'prompt-builder-')), tool = path.join(top, 'Hra & Čarování', 'Skládač'), json = path.join(tool, 'prompty.json'), copies = path.join(tool, 'zalohy');
    fs.mkdirSync(tool, {recursive: true});
    for (const f of ['PromptBuilder.html', 'PromptBuilder.ps1']) fs.copyFileSync(path.join(here, f), path.join(tool, f));
    const running = [], start = () => new Promise((done, fail) => {
        const p = spawn(shell, [...first, '-NoProfile', '-File', path.join(tool, 'PromptBuilder.ps1'), '-NoBrowser', '-Linger', '2']);
        running.push(p);
        p.stdout.on('data', d => { const m = /http:\S+/.exec(d); if (m) done({p, url: m[0]}); });
        p.stderr.on('data', d => console.error(String(d)));
        p.on('exit', code => { p.over = true; fail(new Error('ended with ' + code)); });
    });
    const browser = await chromium.launch(), problems = [], read = () => JSON.parse(fs.readFileSync(json, 'utf8')), girls = path.join(tool, 'divky'), girlFiles = () => fs.existsSync(girls) ? fs.readdirSync(girls).sort() : [];
    const open = async url => { const page = await (await browser.newContext({viewport: {width: 1366, height: 768}, locale: 'cs-CZ'})).newPage(); page.setDefaultTimeout(10000); page.on('pageerror', e => problems.push(e.stack)); await page.goto(url); return page; };
    const saved = page => page.waitForFunction(() => /^Uloženo \d/.test((document.getElementById('status') || {}).textContent)), button = (page, name) => page.getByRole('button', {name, exact: true});
    try {
        let {p, url} = await start(), page = await open(url);
        await saved(page);
        eq(girlFiles(), ['Xena (ukázka).json']); assert(!('girls' in read()));
        await page.locator('#girlname').fill('Růžena Žlutá'); await page.locator('#girlname').blur();
        await until('the name of the file', () => girlFiles().join() === 'Růžena Žlutá.json');
        eq(JSON.parse(fs.readFileSync(path.join(girls, 'Růžena Žlutá.json'), 'utf8')).girls[0].name, 'Růžena Žlutá');
        await saved(page);
        assert(!fs.existsSync(json + '.tmp'));
        eq(fs.readdirSync(copies).length, 1);
        if (process.env.PICTURE) await page.screenshot({path: process.env.PICTURE});
        ok('it saves beside the tool by itself, each girl in her file, and keeps the state before the first change of the day');

        await page.close();
        await until('the launcher ends after the page', () => p.over);
        ({p, url} = await start()); page = await open(url);
        eq(await page.locator('#girlselect option:checked').innerText(), 'Růžena Žlutá');
        ok('the next start goes on, and the launcher ends with the page');

        const other = await start(), second = await open(other.url);
        await page.locator('#vpos').fill('one'); await until('one', () => read().types.profile.variants[0].pos === 'one'); await saved(page);
        await second.locator('#vpos').fill('two');
        await second.getByText('Data se mezitím změnila jinde').waitFor();
        eq(read().types.profile.variants[0].pos, 'one');
        await button(second, 'Uložit tuhle').click();
        await until('two', () => read().types.profile.variants[0].pos === 'two');
        eq(fs.readdirSync(copies).map(f => JSON.parse(fs.readFileSync(path.join(copies, f, 'prompty.json'), 'utf8')).types.profile.variants[0].pos).includes('one'), true);
        await second.close();
        ok('two launchers at once: a question, and a copy of what was replaced');

        // files put into the folder by hand appear when one comes back to the page
        const other2 = JSON.parse(fs.readFileSync(path.join(girls, 'Růžena Žlutá.json'), 'utf8'));
        other2.girls[0].id = 'x1'; other2.girls[0].name = 'Darovaná';
        fs.writeFileSync(path.join(girls, 'dar.json'), JSON.stringify(other2)); fs.writeFileSync(path.join(girls, 'rozbitá.json'), '{');
        await page.evaluate(() => dispatchEvent(new Event('focus')));
        await page.locator('#girlselect option', {hasText: 'Darovaná'}).waitFor({state: 'attached'}); await saved(page);
        await page.locator('#girlselect').selectOption({label: 'Darovaná'});
        await button(page, 'Smazat dívku').click(); await page.locator('dialog').getByRole('button', {name: 'Smazat', exact: true}).click();
        await until('the file is gone', () => !girlFiles().includes('dar.json'));
        assert(fs.readdirSync(copies).some(f => fs.existsSync(path.join(copies, f, 'divky', 'dar.json'))), 'a copy before deleting');
        await button(page, 'Zpět').click();
        await until('she is back', () => girlFiles().includes('Darovaná.json'));
        eq(fs.readFileSync(path.join(girls, 'rozbitá.json'), 'utf8'), '{');
        fs.unlinkSync(path.join(girls, 'rozbitá.json'));
        await saved(page);
        ok('a file from elsewhere, deleting with a copy, undo, and a broken file left alone');

        const post = (what, headers = {}, body = 'x', base = url) => fetch(base + what, {method: 'POST', body, headers}).then(r => r.status);
        eq(await post('load', {}, '', url.replace(/[^/]+\/$/, 'wrong/')), 404);
        eq(await post('write', {'X-Name': 'prompty.json', 'X-Base': 'none'}, '{}'), 409);
        for (const name of ['../prompty.json', 'divky/../PromptBuilder.html', 'divky/../../x.json', 'divky/a\\b.json', 'PromptBuilder.html', 'zalohy/../prompty.json', 'zalohy/2026-01-01/../x.json', '/etc/passwd', ''])
            for (const what of ['read', 'write', 'rename', 'remove']) eq(await post(what, {'X-Name': encodeURIComponent(name), 'X-Base': 'none', 'X-To': 'divky%2Fa.json'}, '{}'), 403, what + name);
        eq(await post('write', {'X-Name': 'zalohy%2F' + fs.readdirSync(copies)[0] + '%2Fprompty.json', 'X-Base': 'none'}, '{}'), 403);
        eq(await post('list', {'X-Name': '..'}), 403);
        ok('nothing but its own files, and nobody without the secret');

        // a write that ended half way leaves the good file alone
        fs.writeFileSync(json + '.tmp', '{"format":1,"gir');
        await page.reload(); await page.locator('#vpos').waitFor();
        eq(await page.locator('#vpos').inputValue(), 'two');
        await page.locator('#vpos').fill('three'); await until('three', () => read().types.profile.variants[0].pos === 'three'); await saved(page);
        ok('an interrupted write does no harm');

        // fifteen old copies, one of them a single file as the first version made it
        for (let i = 10; i < 24; i++) fs.cpSync(path.join(copies, fs.readdirSync(copies)[0]), path.join(copies, `2020-01-${i}`), {recursive: true});
        fs.writeFileSync(path.join(copies, 'prompty-2020-01-24.json'), JSON.stringify({format: 1, types: {}, girls: [{id: 'old', name: 'Stará', parts: []}]}));
        const isDaily = f => /^(prompty-)?\d{4}-\d\d-\d\d(\.json)?$/.test(f), today = fs.readdirSync(copies).filter(f => isDaily(f) && !f.includes('2020'))[0];
        fs.rmSync(path.join(copies, today), {recursive: true});
        await page.locator('#vpos').fill('four'); await until('four', () => read().types.profile.variants[0].pos === 'four'); await saved(page);
        eq(fs.readdirSync(copies).filter(isDaily).length, 10);
        await button(page, 'Export, import, zálohy').click();
        await page.locator('#backup').selectOption(today);
        await button(page, 'Obnovit').click();
        await page.getByText('Záloha je obnovená.', {exact: false}).waitFor();
        eq(await page.locator('#vpos').inputValue(), 'three');
        await until('the copy is back', () => read().types.profile.variants[0].pos === 'three'); await saved(page);
        await button(page, 'Zpět').click();
        eq(await page.locator('#vpos').inputValue(), 'four'); await saved(page);
        await button(page, 'Export, import, zálohy').click();
        await page.locator('#backup').selectOption('prompty-2020-01-24.json');
        await button(page, 'Obnovit').click();
        await until('the girl of the old copy', () => girlFiles().join() === 'Stará.json');
        await button(page, 'Zpět').click();
        await until('and back', () => girlFiles().length === 2 && !girlFiles().includes('Stará.json')); await saved(page);
        ok('ten copies stay, one can be brought back and that undone');

        await until('all is written', () => read().types.profile.variants[0].pos === 'four');
        fs.writeFileSync(json, '{"format":1,"girls":[');
        await page.reload();
        await page.getByText('Uložené prompty nejdou přečíst').waitFor();
        eq(fs.readFileSync(json, 'utf8'), '{"format":1,"girls":[');
        await button(page, 'Obnovit zálohu').click();
        await until('the good copy', () => { try { return !!read().types && girlFiles().length === 2; } catch { return false; } });
        const aside = fs.readdirSync(tool).filter(f => f.startsWith('prompty-poskozene'));
        eq(aside.map(f => fs.readFileSync(path.join(tool, f), 'utf8')), ['{"format":1,"girls":[']);
        ok('a broken file is put aside and the last good copy offered');
        await saved(page); await page.close();
        await until('the launcher ends', () => p.over);

        // what the first version of the tool saved
        fs.rmSync(girls, {recursive: true});
        fs.writeFileSync(json, fs.readFileSync(path.join(__dirname, 'format1.json')));
        ({p, url} = await start()); page = await open(url);
        await until('girls in files', () => girlFiles().join() === 'Jana.json,Xena (ukázka).json' && !('girls' in read())); await saved(page);
        eq(await page.locator('#girlselect option').allInnerTexts(), ['Xena (ukázka)', 'Jana']);
        assert((await page.locator('#outpos').innerText()).includes('green eyes, boxing')); eq(await page.locator('#outneg').innerText(), 'my negative');
        ok('data of the first version are taken over');
        await page.close();
        eq(problems, []);
    } finally { await browser.close(); for (const p of running) if (!p.over) p.kill(); fs.rmSync(top, {recursive: true, force: true}); }
})().catch(e => { console.error(e); process.exit(1); });

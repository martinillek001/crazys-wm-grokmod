// node "Docs&Tools/GirlEditor/tests/test_launcher.js" pwsh [arguments of pwsh]
// Starts GirlEditor.ps1 in a copy of a small game and works with real files on the disk. Needs Playwright and PowerShell.
const fs = require('fs'), path = require('path'), os = require('os'), assert = require('assert'), {spawn} = require('child_process');
const {chromium} = require('playwright');
const here = path.join(__dirname, '..'), repo = path.join(here, '..', '..'), chars = path.join(repo, 'Resources', 'Characters');
const [shell, ...first] = process.argv.slice(2);
if (!shell) { console.error('Say how to start PowerShell, for example: node test_launcher.js pwsh'); process.exit(2); }
const ok = name => console.log('ok   ' + name);
const until = async (what, test, ms = 15000) => { for (const end = Date.now() + ms; Date.now() < end;) { if (await test()) return; await new Promise(r => setTimeout(r, 100)); } throw new Error('not in time: ' + what); };

(async () => {
    const top = fs.mkdtempSync(path.join(os.tmpdir(), 'girl-editor-')), game = path.join(top, 'Hra & Čarování'), tool = path.join(game, 'Docs&Tools', 'GirlEditor'), far = path.join(top, 'Venku');
    for (const d of [tool, path.join(game, 'Moje', 'sub'), far, path.join(game, 'Resources', 'Characters', 'Arena Stars')]) fs.mkdirSync(d, {recursive: true});
    for (const f of ['GirlEditor.html', 'GirlEditor.ps1']) fs.copyFileSync(path.join(here, f), path.join(tool, f));
    fs.writeFileSync(path.join(game, 'config.xml'), '<?xml version="1.0"?>\n<Config><Entry Key="folders.characters" Value=".\\Moje;..\\Venku;.\\Nic"/></Config>');
    fs.copyFileSync(path.join(chars, 'arena.girlsx'), path.join(game, 'Moje', 'arena.girlsx'));
    fs.copyFileSync(path.join(chars, 'randoms.rgirlsx'), path.join(game, 'Moje', 'sub', 'Žluté typy.rgirlsx'));
    fs.copyFileSync(path.join(chars, 'digimon.girlsx'), path.join(far, 'digimon.girlsx'));
    fs.copyFileSync(path.join(chars, 'Arena Stars', 'Xena.girlsx'), path.join(game, 'Resources', 'Characters', 'Arena Stars', 'Xena.girlsx'));
    fs.writeFileSync(path.join(game, 'other.txt'), 'x');
    const start = () => new Promise((done, fail) => {
        const p = spawn(shell, [...first, '-NoProfile', '-File', path.join(tool, 'GirlEditor.ps1'), '-NoBrowser', '-Linger', '3']);
        p.stdout.on('data', d => { const m = /http:\S+/.exec(d); if (m) done({p, url: m[0]}); });
        p.stderr.on('data', d => console.error(String(d)));
        p.on('exit', code => { p.over = true; fail(new Error('ended with ' + code)); });
    });
    let {p, url} = await start();
    const browser = await chromium.launch(), problems = [];
    try {
        const context = await browser.newContext({acceptDownloads: true, viewport: {width: 1366, height: 768}, locale: 'cs-CZ'}), page = await context.newPage();
        page.setDefaultTimeout(10000);
        page.on('pageerror', e => problems.push(e.stack));
        await page.addInitScript(() => { delete window.showDirectoryPicker; delete window.showOpenFilePicker; });      // like Firefox
        await page.goto(url);
        await page.locator('.girl').first().waitFor();
        assert.deepStrictEqual((await page.getByLabel('Soubor', {exact: true}).locator('option').allInnerTexts()).slice(1).sort(), ['Arena Stars/Xena.girlsx', 'Moje/arena.girlsx', 'Moje/sub/Žluté typy.rgirlsx', 'Venku/digimon.girlsx']);
        await page.getByText('Složka .\\Nic z config.xml neexistuje.').waitFor();
        if (process.env.PICTURE) await page.screenshot({path: process.env.PICTURE});
        ok('the girls of the game are there without a question');

        await page.getByLabel('Hledat', {exact: true}).fill('LadyDevimon');
        await page.locator('.girl').first().click();
        await page.getByLabel('Popis (anglicky)').fill('A lady.');
        await page.keyboard.press('Control+s');
        await page.getByText('Uloženo: digimon.girlsx').waitFor();
        const old = fs.readFileSync(path.join(chars, 'digimon.girlsx'), 'utf8');
        assert.strictEqual(fs.readFileSync(path.join(far, 'digimon.girlsx'), 'utf8'), old.replace('Desc="-"', 'Desc="A lady."'));
        const copy = fs.readdirSync(far).filter(f => f.endsWith('.zaloha'));
        assert.strictEqual(copy.length, 1);
        assert.strictEqual(fs.readFileSync(path.join(far, copy[0]), 'utf8'), old);
        await page.getByRole('button', {name: 'Nová dívka', exact: true}).click();
        await page.locator('dialog .fields input').first().fill('Anna Black');
        await page.getByLabel('Název nového souboru').fill('Nové dívky');
        await page.getByRole('button', {name: 'Vytvořit', exact: true}).click();
        await page.locator('#dirty', {hasText: 'Neuloženo'}).waitFor();
        await page.keyboard.press('Control+s');
        await page.getByText('Uloženo: Nové dívky.girlsx').waitFor();
        assert(fs.readFileSync(path.join(game, 'Moje', 'Nové dívky.girlsx'), 'utf8').includes('Name="Anna Black"'));
        ok('saving, the copy of the old file and a new file');

        const ask = (what, way, base = url) => fetch(base + what, {method: 'POST', body: 'x', headers: {'X-Path': encodeURIComponent(way)}}).then(r => r.status);
        assert.strictEqual(await ask('read', path.join(game, 'other.txt')), 403);
        assert.strictEqual(await ask('write', path.join(game, 'config.xml')), 403);
        for (const way of [top, '/etc', '../Venku2']) assert.strictEqual(await ask('list', way), 403, way);
        assert.strictEqual(await ask('write', path.join(top, 'new.girlsx')), 403);
        assert.strictEqual(await ask('list', '.', url.replace(/[^/]+\/$/, 'wrong/')), 404);
        ok('nothing but girl files, and nobody without the secret');

        await page.reload();
        await page.locator('.girl').first().waitFor();
        await new Promise(r => setTimeout(r, 4000));
        assert(!p.over, 'a reload does not end it');
        await page.getByLabel('Jazyk / Language').selectOption('en');
        await page.goto('about:blank');
        await until('the end after the page is closed', () => p.over);
        ok('it ends by itself after the page is closed');

        ({p, url} = await start());
        await page.goto(url);
        await page.getByRole('button', {name: 'New girl', exact: true}).first().waitFor();       // kept although the port is another one
        await page.getByLabel('Jazyk / Language').selectOption('cs');
        await page.locator('.girl').first().click();
        await page.getByLabel('Popis (anglicky)').fill('Lost?');
        p.kill();
        await until('the end', () => p.over);
        const [download] = await Promise.all([page.waitForEvent('download'), page.keyboard.press('Control+s')]);
        assert(fs.readFileSync(await download.path(), 'utf8').includes('Lost?'));
        ok('without the launcher the changes can still be downloaded');
        assert.deepStrictEqual(problems, []);
        console.log('all fine');
    } finally { await browser.close(); if (!p.over) p.kill(); fs.rmSync(top, {recursive: true, force: true}); }
})().catch(e => { console.error(e); process.exit(1); });

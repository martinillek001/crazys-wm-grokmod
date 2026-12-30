// node "Docs&Tools/PromptBuilder/tests/test_page.js" [folder for pictures]
// Walks through the built page in Chromium, opened without the launcher. Needs Playwright.
const fs = require('fs'), path = require('path'), http = require('http'), assert = require('assert');
const {chromium} = require('playwright');
const html = fs.readFileSync(path.join(__dirname, '../PromptBuilder.html')), shots = process.argv[2], eq = assert.strictEqual;

(async () => {
    const server = http.createServer((q, r) => { r.setHeader('Content-Type', 'text/html'); r.end(html); }).listen(0), url = 'http://localhost:' + server.address().port;
    const browser = await chromium.launch(), context = await browser.newContext({viewport: {width: 1366, height: 768}, deviceScaleFactor: shots ? 2 : 1, locale: 'cs-CZ', acceptDownloads: true, permissions: ['clipboard-read', 'clipboard-write']});
    const page = await context.newPage(), problems = [], watch = p => { p.on('pageerror', e => problems.push(e.stack)); p.on('console', m => { if (m.type() === 'error') problems.push(m.text()); }); p.setDefaultTimeout(8000); };
    watch(page);
    const ok = t => console.log('ok   ' + t), button = (name, in_ = page) => in_.getByRole('button', {name, exact: true}), clip = () => page.evaluate(() => navigator.clipboard.readText());
    const type = id => page.locator(`.type[data-type="${id}"]`).first(), pos = () => page.locator('#outpos').innerText(), girlFiles = () => page.evaluate(() => Object.keys(localStorage).filter(k => k.includes('/divky/')).map(k => k.split('/divky/')[1]).sort());
    const isSaved = (p = page) => p.waitForFunction(() => /^Uloženo/.test((document.getElementById('status') || {}).textContent));
    const look = async name => {        // nothing may be wider than its place, at both sizes and in both colours
        for (const [w, h] of [[1366, 768], [1920, 1080]]) for (const colorScheme of ['light', 'dark']) {
            await page.setViewportSize({width: w, height: h}); await page.emulateMedia({colorScheme});
            const wide = await page.evaluate(() => [document.documentElement, ...document.querySelectorAll('header,main,nav,section,aside,.box,.part,.out,dialog,button')].filter(e => e.scrollWidth > e.clientWidth + 1).map(e => e.tagName + '#' + e.id + '.' + e.className + ' ' + e.textContent.slice(0, 30)));
            assert.deepStrictEqual(wide, [], name + ' ' + w);
            if (shots) await page.screenshot({path: path.join(shots, `${name}-${w}-${colorScheme}.png`)});
        }
        await page.setViewportSize({width: 1366, height: 768}); await page.emulateMedia({colorScheme: 'light'});
    };
    try {
        await page.goto(url);
        await page.locator('#outpos').waitFor();
        assert((await pos()).startsWith('masterpiece, best quality, very aesthetic, 1girl, solo, adult woman, woman in her early 30s, long face') && (await pos()).includes('bronze breastplate') && (await pos()).includes('upper body portrait'));
        eq(await page.locator('#filename').innerText(), 'profile1.png');
        await look('uvod');
        ok('the first start shows a finished result');

        await page.locator('#search').fill('vareni');
        await type('cook').click();
        assert((await pos()).includes('stirring a big pot') && !(await pos()).includes('bronze breastplate'), 'own clothes');
        await page.locator('#search').fill('');
        await page.keyboard.press('ArrowDown');
        eq(await page.locator('.type:focus').getAttribute('data-type'), 'profile');
        await page.keyboard.press('ArrowDown'); await page.keyboard.press('ArrowDown');
        eq(await page.locator('#variant h2').innerText(), 'Boj');
        ok('search without accents, arrows, own clothes');

        await button('Nová dívka').click();
        await page.locator('#newgirl').fill('Jana <b>Žlutá</b>');
        await page.locator('#newgirl').press('Enter');
        await page.getByLabel('Obličej, pozitivní').fill('round face, (green eyes:1.2)');
        await page.getByLabel('Vlasy, pozitivní').fill('curly blonde hair');
        await page.getByLabel('Výchozí oblečení, pozitivní').fill('blue coat');
        assert((await pos()).includes('adult woman, round face, (green eyes:1.2), curly blonde hair, full body'));
        await button('+ Přidat část').click();
        const parts = page.locator('.part');
        await parts.last().getByLabel('Název části').fill('Druhý účes');
        await parts.last().getByLabel('Druh', {exact: true}).selectOption('Vlasy');
        eq(await page.getByLabel('Používat část Vlasy').isChecked(), false);
        await page.getByLabel('Druhý účes, pozitivní').fill('short black bob');
        assert(!(await pos()).includes('blonde') && (await pos()).includes('short black bob'));
        ok('a new girl, two hairstyles exclude each other');

        const nameAt = i => parts.nth(i).getByLabel('Název části').inputValue(), last = await parts.count() - 1;
        await parts.nth(last).locator('.handle').dragTo(parts.nth(last - 1));
        eq(await nameAt(last - 1), 'Druhý účes');
        for (let i = last - 1; i > 0; i--) await parts.nth(i).locator('.handle').press('ArrowUp');
        eq(await nameAt(0), 'Druhý účes');
        await parts.first().locator('.handle').press('ArrowDown');
        eq(await nameAt(1), 'Druhý účes');
        await button('Zpět').click();
        eq(await nameAt(0), 'Druhý účes');
        ok('the order by mouse, by keyboard, and undo');

        await button('+ Nová varianta').click();
        await page.locator('#vpos').fill('boxing, wooden ring');
        await page.locator('#vneg').fill('sword');
        await page.locator('#more summary').click();
        await page.locator('#vomit').fill('solo');
        await button('Kopírovat pozitivní').click();
        await page.getByText('Pozitivní prompt zkopírován.').waitFor();
        eq(await clip(), await pos());
        assert((await clip()).includes('boxing, wooden ring') && !/\bsolo\b/.test(await clip()) && (await clip()).includes('blue coat'));
        await page.keyboard.press('Control+Shift+Enter');
        await page.getByText('Negativní prompt zkopírován.').waitFor();
        assert((await clip()).endsWith('child, teen, sword'));
        await page.locator('#target').selectOption('invoke');
        await page.keyboard.press('Control+Enter');
        await page.waitForFunction(async () => (await navigator.clipboard.readText()).includes('(green eyes)1.2'));
        await page.locator('#target').selectOption('plain');
        await page.getByText('FLUX, negativní prompt nepoužívají', {exact: false}).waitFor();
        await page.locator('#target').selectOption('comfy');
        await button('Vyšší číslo').click(); await page.locator('#preg').check();
        await button('Kopírovat název souboru').click();
        await page.waitForFunction(async () => await navigator.clipboard.readText() === 'pregcombat2.png');
        assert((await pos()).includes('pregnant'));
        await page.locator('#preg').uncheck();
        ok('a variant, copying, programs and the name of the file');

        await page.locator('#vpos').fill('boxing, teen fighter');
        assert(await button('Kopírovat pozitivní').isDisabled());
        await page.keyboard.press('Control+Enter');
        await page.getByText('Nejdřív oprav výraz „teen“.').waitFor();
        await page.locator('#vpos').fill('boxing');
        assert(!await button('Kopírovat pozitivní').isDisabled());
        ok('text about a teenager is not copied');

        await button('Upravit ručně').click();
        await page.locator('#editpos').fill((await page.locator('#editpos').inputValue()).replace('boxing', 'boxing, heavy rain').replace('masterpiece, ', ''));
        await button('Uložit jako novou variantu').click();
        assert((await page.locator('#vpos').inputValue()) === 'boxing, heavy rain' && (await page.locator('#vomit').inputValue()) === 'solo, masterpiece');
        ok('a change by hand becomes a variant');

        await page.locator('#outpos .k-common').first().click();
        const sets = page.locator('dialog.settings');
        await sets.locator('#c-start').fill(''); await sets.locator('#c-end').fill(''); await sets.locator('#c-neg').fill('');
        await look('nastaveni');
        await button('Zavřít', sets).click();
        eq(await pos(), 'short black bob, round face, (green eyes:1.2), blue coat, boxing, heavy rain');
        eq(await page.locator('#outneg').innerText(), 'sword');
        ok('with the common texts gone, nothing else is added');

        await button('☆ Oblíbený').click();
        eq(await page.locator('.type[data-type="combat"]').count(), 2);
        await type('nude').click();
        await page.getByText('Tahle varianta je prázdná', {exact: false}).waitFor();
        await type('combat').click();
        await isSaved();
        const before = await pos();
        await page.reload();
        await page.locator('#outpos').waitFor();
        eq(await pos(), before);
        eq(await page.locator('#girlselect option:checked').innerText(), 'Jana <b>Žlutá</b>');
        ok('the next start goes on where the last one ended');

        assert.deepStrictEqual(await girlFiles(), ['Jana _b_Žlutá__b_.json', 'Xena (ukázka).json']);
        await page.locator('#girlname').fill('Jana'); await page.locator('#girlname').blur();
        await page.waitForFunction(() => localStorage.getItem('velvet-crown-prompty/divky/Jana.json'));
        assert.deepStrictEqual(await girlFiles(), ['Jana.json', 'Xena (ukázka).json']);
        ok('each girl has a file with her name');

        await button('Nová dívka').click();
        await page.locator('#newgirl').fill('Dcera');
        await page.locator('#template').selectOption({label: 'Xena (ukázka)'});
        await page.getByRole('checkbox', {name: 'Obličej', exact: true}).last().uncheck();
        await look('sablona');
        await button('Vytvořit').click();
        eq(await page.getByLabel('Obličej, pozitivní').inputValue(), '');
        assert((await page.getByLabel('Bronzová zbroj, pozitivní').inputValue()).startsWith('wearing dark brown leather'));
        eq(await page.locator('.part').count(), 7);
        await page.locator('#girlselect').selectOption({label: 'Jana'});
        ok('a new girl after another one');

        await button('Společné nastavení').click();
        await button('Nová', page.locator('#set-negative')).click();
        await page.locator('#set-name-negative').fill('Tmavé scény'); await page.locator('#c-neg').fill('overexposed');
        await button('Nová', page.locator('#set-common')).click();
        await page.locator('#set-name-common').fill('Olej'); await page.locator('#c-start').fill('oil painting');
        await look('sady');
        await button('Zavřít').click();
        assert((await pos()).startsWith('oil painting, ')); eq(await page.locator('#outneg').innerText(), 'overexposed, sword');
        await page.locator('#pick-negative').selectOption({label: 'Kreslený styl SDXL'});
        assert((await pos()).startsWith('oil painting, ')); eq(await page.locator('#outneg').innerText(), 'sword');
        await page.locator('#pick-common').selectOption({label: 'Kreslený styl SDXL'});
        ok('common texts and negative prompts are chosen apart');
        await isSaved();

        const second = await context.newPage(); watch(second);
        await second.goto(url); await second.locator('#vpos').waitFor();
        await second.locator('#target').selectOption('invoke'); await isSaved(second);       // only a selection: no question
        await page.locator('#vpos').fill('one'); await isSaved();
        await second.locator('#vpos').fill('two');
        await second.getByText('Data se mezitím změnila jinde').waitFor();
        await button('Načíst tu novější', second).click();
        eq(await second.locator('#vpos').inputValue(), 'one');
        await button('Zpět', second).click();
        eq(await second.locator('#vpos').inputValue(), 'two');
        await isSaved(second); await second.close();
        ok('two windows do not overwrite each other');

        await page.reload(); await page.locator('#outpos').waitFor();
        await button('Export, import').click();
        const [file] = await Promise.all([page.waitForEvent('download'), button('Dívka Jana').click()]);
        const exported = fs.readFileSync(await file.path());
        await button('Zavřít').click();
        await button('Smazat dívku').click(); await button('Smazat', page.locator('dialog')).click();
        eq(await page.locator('#girlselect option').count(), 2);
        await button('Export, import').click();
        await page.locator('#importfile').setInputFiles({name: 'x.json', mimeType: 'application/json', buffer: exported});
        await page.getByText('Dívky: 1').waitFor();
        await button('Přidat').click();
        eq(await page.locator('#girlselect option').count(), 3);
        ok('export, delete and import of a girl');

        await isSaved();
        await page.evaluate(() => localStorage.setItem('velvet-crown-prompty', '{"format":1,'));
        await page.reload();
        await page.getByText('Uložené prompty nejdou přečíst').waitFor();
        eq(await page.evaluate(() => localStorage.getItem('velvet-crown-prompty')), '{"format":1,');
        await button('Začít znovu').click();
        await isSaved();
        eq(await page.evaluate(() => localStorage.getItem('velvet-crown-prompty-poskozene')), '{"format":1,');
        eq(await page.locator('#girlselect option').count(), 3);
        ok('broken data are put aside, the girls stay');

        await page.evaluate(() => { navigator.clipboard.writeText = () => Promise.reject(new Error('no')); document.execCommand = () => false; });
        await button('Kopírovat pozitivní').click();
        await page.getByText('Schránka nefunguje').waitFor();
        eq(await page.evaluate(() => getSelection().toString() || document.activeElement.value.slice(document.activeElement.selectionStart, document.activeElement.selectionEnd)), await pos());
        ok('without a clipboard the text is marked');
        assert.deepStrictEqual(problems, []);
    } catch (e) { if (shots) await page.screenshot({path: path.join(shots, 'chyba.png')}); console.error(problems.join('\n')); throw e; }
    finally { await browser.close(); server.close(); }
})().catch(e => { console.error(e); process.exit(1); });

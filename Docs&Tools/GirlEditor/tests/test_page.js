// node "Docs&Tools/GirlEditor/tests/test_page.js" [folder for pictures]
// Walks through the built page in Chromium. Needs Playwright. The folder on the disk is played by the private file
// system of the browser, which has the same handles as a folder one picks.
const fs = require('fs'), path = require('path'), http = require('http'), assert = require('assert');
const {chromium} = require('playwright');
const here = path.join(__dirname, '..'), chars = path.join(here, '../../Resources/Characters'), shots = process.argv[2];
const html = fs.readFileSync(path.join(here, 'GirlEditor.html'));
const files = {'randoms.rgirlsx': 0, 'arena.girlsx': 0, 'digimon.girlsx': 0, 'China Dress.rgirlsx': 0, 'Arena Stars/Xena.girlsx': 0, 'Arena Stars/Diana.girlsx': 0};
for (const f of Object.keys(files)) files[f] = fs.readFileSync(path.join(chars, f)).toString('base64');

(async () => {
    const server = http.createServer((q, r) => { r.setHeader('Content-Type', 'text/html'); r.end(html); }).listen(0);
    const url = 'http://localhost:' + server.address().port;
    const browser = await chromium.launch();
    const context = await browser.newContext({viewport: {width: 1366, height: 768}, acceptDownloads: true, deviceScaleFactor: shots ? 2 : 1, locale: 'cs-CZ'});
    const page = await context.newPage(), problems = [];
    page.on('pageerror', e => problems.push(e.stack));
    page.on('console', m => { if (m.type() === 'error' && !/favicon/.test(m.text())) problems.push(m.text()); });
    let step = 0;
    const ok = t => console.log('ok   ' + ++step + ' ' + t);
    const shot = async name => { if (shots) await page.screenshot({path: path.join(shots, name + '.png')}); };
    const both = async name => {        // nothing may be wider than the window at both sizes
        for (const [w, h] of [[1366, 768], [1920, 1080]]) {
            await page.setViewportSize({width: w, height: h});
            const wide = await page.evaluate(() => [document.documentElement, ...document.querySelectorAll('#edit,#results,#form,#list,#top,.card .nums span')].filter(e => e.scrollWidth > e.clientWidth + 1).map(e => e.id + e.scrollWidth + '>' + e.clientWidth));
            assert.deepStrictEqual(wide, [], name + ' ' + w);
            await page.evaluate(() => document.getElementById('toast').classList.remove('show'));
            await page.waitForTimeout(200);
            await shot(name + '-' + w);
        }
        await page.setViewportSize({width: 1366, height: 768});
    };
    const disk = name => page.evaluate(async name => {
        let d = await navigator.storage.getDirectory();
        const parts = ('game/Resources/Characters/' + name).split('/'), leaf = parts.pop();
        for (const p of parts) d = await d.getDirectoryHandle(p);
        if (!leaf) { const all = []; for await (const [n] of d.entries()) all.push(n); return all.sort(); }
        return new TextDecoder('utf-8', {ignoreBOM: true}).decode(await (await (await d.getFileHandle(leaf)).getFile()).arrayBuffer());
    }, name);
    const button = (name, in_ = page) => in_.getByRole('button', {name, exact: true});

    page.setDefaultTimeout(10000);
    await page.goto(url);
    await both('prazdny');
    await page.evaluate(async files => {
        const top = await (await navigator.storage.getDirectory()).getDirectoryHandle('game', {create: true});
        for (const [name, data] of Object.entries(files)) {
            let d = top;
            const parts = ('Resources/Characters/' + name).split('/'), leaf = parts.pop();
            for (const p of parts) d = await d.getDirectoryHandle(p, {create: true});
            const w = await (await d.getFileHandle(leaf, {create: true})).createWritable();
            await w.write(Uint8Array.from(atob(data), c => c.charCodeAt(0)));
            await w.close();
        }
        window.showDirectoryPicker = async () => top;
    }, files);
    await button('Otevřít složku').first().click();
    await page.locator('.girl').first().waitFor();
    assert.strictEqual(await page.locator('.girl').count(), 72 + 1 + 2 + 2 + 2);
    assert(await button('Uložit').isDisabled());
    ok('the folder of the game opens, its characters are found');

    await page.getByLabel('Hledat', {exact: true}).fill('cheetara');
    await page.locator('.girl').first().click();
    await page.getByRole('tab', {name: 'Statistiky'}).click();
    await page.getByLabel('Beauty', {exact: true}).fill('55');
    await page.getByRole('tab', {name: 'Vlastnosti'}).click();
    await page.getByLabel('Hledat vlastnost').fill('křehká');
    await button('Přidat Fragile').click();
    await page.getByText('Fragile se vylučuje s Tough').first().waitFor();
    await button('Zpět').click();
    assert.strictEqual(await page.getByText('Fragile se vylučuje s Tough').count(), 0);
    await button('Znovu').click();
    await page.getByText('Fragile se vylučuje s Tough').first().waitFor();
    await page.keyboard.press('Control+z');
    await button('Uložit').click();
    await page.getByText('Uloženo: arena.girlsx').waitFor();
    const before = Buffer.from(files['arena.girlsx'], 'base64').toString(), at = before.indexOf('Beauty="80"');
    assert.strictEqual(await disk('arena.girlsx'), before.slice(0, at) + 'Beauty="55"' + before.slice(at + 11));
    const backup = (await disk('')).filter(n => n.startsWith('arena.girlsx.'));
    assert.strictEqual(backup.length, 1);
    assert(/^arena\.girlsx\.\d{8}-\d{6}\.zaloha$/.test(backup[0]));
    assert.strictEqual(await disk(backup[0]), before);
    ok('a change, undo and redo, saving changes three letters only and keeps the old file');

    await page.getByRole('tab', {name: 'Statistiky'}).click();
    for (const age of ['17', '3', '-5']) { await page.getByLabel('Age', {exact: true}).fill(age); await page.keyboard.press('Tab'); assert.strictEqual(await page.getByLabel('Age', {exact: true}).inputValue(), '18'); }
    await page.getByLabel('Age, posuvník').evaluate(e => { e.value = 0; e.dispatchEvent(new Event('input')); });
    assert.strictEqual(await page.getByLabel('Age', {exact: true}).inputValue(), '18');
    ok('the age does not go under 18');
    for (const tab of ['Základ', 'Statistiky', 'Dovednosti', 'Vlastnosti', 'Předměty', 'Pokročilé']) { await page.getByRole('tab', {name: tab}).click(); await both('unikatni-' + tab); }

    // somebody else changes the file
    await page.evaluate(async () => { let d = await navigator.storage.getDirectory(); for (const p of ['game', 'Resources', 'Characters']) d = await d.getDirectoryHandle(p); const w = await (await d.getFileHandle('arena.girlsx')).createWritable(); await w.write('<Girls></Girls>'); await w.close(); });
    await button('Uložit').click();
    await page.getByText('Soubor se mezitím změnil').waitFor();
    await button('Zrušit').click();
    assert.strictEqual(await disk('arena.girlsx'), '<Girls></Girls>');
    await button('Uložit').click();
    await button('Přepsat').click();
    await page.getByText('Uloženo: arena.girlsx').waitFor();
    assert((await disk('arena.girlsx')).includes('Age="18"'));
    ok('a file that changed meanwhile is only overwritten after a question');

    // a new unique girl; her name can not break the page
    await button('Nová dívka').click();
    await page.locator('dialog .fields input').first().fill('Anna/Black');
    await button('Vytvořit').click();
    await page.getByText('který Windows v názvu složky nedovolí').waitFor();
    await page.locator('dialog .fields input').first().fill('Anna Black');
    await page.getByLabel('Název nového souboru').fill('arena');
    await button('Vytvořit').click();
    await page.getByText('Soubor arena.girlsx už je otevřený').waitFor();
    await page.getByLabel('Název nového souboru').fill('Anna');
    await button('Vytvořit').click();
    await page.getByText('ve složce se stejným názvem: Anna.').waitFor();
    await page.getByLabel('Jméno', {exact: true}).fill('Anna Černá');
    assert.strictEqual(await page.getByText('nenajde').count(), 0);
    await button('Duplikovat').click();
    await page.getByText('vlastní složku s obrázky podle jména: Anna Černá 2.').waitFor();
    assert.strictEqual(await page.getByText('nenajde').count(), 0);
    await button('Zpět').click();
    await button('Zpět').click();
    assert.strictEqual(await page.getByLabel('Jméno', {exact: true}).inputValue(), 'Anna Black');
    await page.getByLabel('Popis (anglicky)').fill('<img src=x onerror=alert(1)> & "quotes"\nsecond line');
    await button('Uložit').click();
    await page.getByText('Uloženo: Anna.girlsx').waitFor();
    assert((await disk('Anna.girlsx')).includes('Desc="&lt;img src=x onerror=alert(1)&gt; &amp; &quot;quotes&quot;&#10;second line"'));
    await page.getByLabel('Jméno', {exact: true}).fill('CON');
    await button('Uložit').click();
    await page.getByText('Něco se neuložilo').waitFor();
    await button('Zavřít').click();
    assert((await disk('Anna.girlsx')).includes('Name="Anna Black"'));
    await button('Zpět').click();
    ok('a new unique girl, and an error stops the saving');

    // types
    await button('Nová dívka').click();
    await page.getByLabel(/Generický typ/).check();
    await page.locator('dialog .fields input').first().fill('Test Type');
    await button('Vytvořit').click();
    await page.getByRole('tab', {name: 'Statistiky'}).click();
    await page.getByLabel('Beauty Min', {exact: true}).fill('80');
    await page.keyboard.press('Tab');
    assert.strictEqual(await page.getByLabel('Beauty Max', {exact: true}).inputValue(), '80');
    ok('a new type, and Min pushes Max');
    await page.getByLabel('Hledat', {exact: true}).fill('Draenei');
    await page.locator('.girl').first().click();
    for (const tab of ['Základ', 'Statistiky', 'Vlastnosti', 'Zkušební losování']) { await page.getByRole('tab', {name: tab}).click(); await both('typ-' + tab); }
    await button('Vylosovat dívku').click();
    await button('Vylosovat').click();
    await page.getByText('Unikátní dívka v souboru').waitFor();
    await button('Udělat z ní typ').click();
    await both('prevod');
    await button('Převést').click();
    await page.getByText('Generický typ v souboru').waitFor();
    await button('Duplikovat').click();
    await button('Přesunout').click();
    await page.locator('dialog').getByRole('button', {name: 'Přesunout'}).click();
    await button('Smazat').click();
    await page.locator('dialog').getByRole('button', {name: 'Smazat'}).click();
    ok('rolling, converting, copying, moving and deleting');

    // a new girl from the dice, of both kinds and in part only
    const dialog = page.locator('dialog'), field = dialog.locator('.fields input').first(), preview = dialog.locator('.box');
    await button('Nová dívka').click();
    assert.strictEqual(await preview.isVisible(), false);
    await shot('nova-prazdna');
    await dialog.getByLabel(/Náhodně vygenerovat/).check();
    const rolled = await field.inputValue();
    assert(/^\S+ \S+/.test(rolled), rolled);
    await button('Vylosovat jinou').click();
    assert.notStrictEqual(await field.inputValue(), rolled);
    await dialog.getByLabel('Věk od').fill('12');
    await dialog.getByLabel('Věk od').press('Tab');
    assert.strictEqual(await dialog.getByLabel('Věk od').inputValue(), '18');
    await dialog.getByLabel('Zaměření').selectOption('mage');
    await dialog.getByText(/Mágyně · Člověk · věk/).waitFor();
    await field.fill('Zora Dark');
    await button('Vylosovat jinou').click();
    assert.strictEqual(await field.inputValue(), 'Zora Dark', 'a typed name stays');
    const wanted = await preview.locator('.chip').allInnerTexts(), told = await preview.locator('p').nth(1).innerText();
    await shot('nova-unikatni');
    await button('Vytvořit').click();
    await page.getByText('Unikátní dívka v souboru').waitFor();
    assert.strictEqual(await page.getByLabel('Jméno', {exact: true}).inputValue(), 'Zora Dark');
    assert.strictEqual(await page.getByLabel('Popis (anglicky)').inputValue(), told);
    await page.getByRole('tab', {name: 'Vlastnosti'}).click();
    await page.getByText('Její vlastnosti (' + wanted.length + ')').waitFor();
    await button('Nová dívka').click();
    await dialog.getByLabel(/Generický typ/).check();
    await dialog.getByLabel(/Náhodně vygenerovat/).check();
    await dialog.getByLabel('vlastnosti').uncheck();
    assert.strictEqual(await dialog.getByLabel('Původ').isDisabled(), true);
    assert.strictEqual(await preview.locator('.chip').count(), 0);
    await dialog.getByLabel('vlastnosti').check();
    await dialog.getByLabel('Původ').selectOption('elf');
    await shot('nova-typ');
    const create = await button('Vytvořit').boundingBox();
    assert(create.y + create.height <= 768 * 0.95, 'the button of the dialog is in sight');
    const box = await dialog.boundingBox();
    assert(box.y >= 0 && box.y + box.height <= 768);
    await button('Vytvořit').click();
    await page.getByText('Generický typ v souboru').waitFor();
    ok('a new girl or a type from the dice, with a preview');

    // the newer format
    await button('Nová dívka').click();
    await page.getByLabel(/Generický typ/).check();
    await page.locator('dialog .fields input').first().fill('Weighted Type');
    await page.getByLabel(/Vlastní váha/).check();
    await button('Vytvořit').click();
    await page.getByLabel('Trh s otroky', {exact: true}).last().fill('7');
    await page.getByRole('tab', {name: 'Pokročilé'}).click();
    await page.getByText('Zápis v souboru').click();
    await page.getByText('Reason="Slave Market" Weight="7"').waitFor();
    ok('a type with its own weights');

    // the languages: nothing is lost, nothing is too wide, and no Czech is left
    const language = page.getByLabel('Jazyk / Language'), unsavedText = await page.locator('#dirty').innerText(), count = await page.locator('.girl').count();
    const czech = /[ěščřžýůďťňĚŠČŘŽÝŮĎŤŇ]|souboru|Nechat/;
    for (const id of ['en', 'de', 'es', 'fr', 'ru', 'zh', 'cs']) {
        await language.selectOption(id);
        assert.strictEqual(await page.evaluate(() => document.documentElement.lang), id);
        assert.strictEqual(await page.locator('.girl').count(), count);
        const see = async what => {
            await both('jazyk-' + id + '-' + what);
            if (id !== 'cs') {
                const left = await page.evaluate(() => { const o = []; const walk = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT); while (walk.nextNode()) { const e = walk.currentNode.parentElement; if (!e.closest('script,style,.language,.girl,#toast')) o.push(walk.currentNode.data); } for (const e of document.querySelectorAll('[title],[placeholder],[aria-label]')) if (!e.closest('.girl') && !e.matches('.language')) o.push(e.title, e.placeholder || '', e.getAttribute('aria-label') || ''); return o; });
                assert.deepStrictEqual(left.filter(t => czech.test(t.replace(/ñ/g, ''))), [], id + ' ' + what);
            }
        };
        const tabs = page.getByRole('tab');
        for (let i = 0; i < await tabs.count(); ++i) { await tabs.nth(i).click(); await see(String(i)); }
        await page.locator('.views button').nth(1).click();
        if (!await page.locator('.card').count()) await page.locator('#form button.main').click();
        await see('generator');
        assert(await page.evaluate(() => { const d = document.getElementById('dirty'); return d.scrollWidth <= d.clientWidth + 1 && document.getElementById('top').offsetHeight < 62; }), id + ': the top bar does not fit');
        const go = await page.locator('#form button.main').boundingBox();
        assert(go.y + go.height <= 768, id + ': the main button of the generator is below the edge');
        await page.locator('.views button').nth(0).click();
        await page.locator('button.new').click();
        await dialog.locator('input[name=fill]').nth(1).check();
        await see('nova');
        await dialog.locator('form>.row button').first().click();
        await dialog.waitFor({state: 'detached'});
    }
    assert.strictEqual(await page.locator('#dirty').innerText(), unsavedText);
    const german = await context.newPage();
    await german.goto(url);
    await german.getByLabel('Jazyk / Language').selectOption('de');
    await german.reload();
    await button('Neues Mädchen', german).first().waitFor();
    await german.getByLabel('Jazyk / Language').selectOption('cs');
    await german.close();
    for (const [locale, title] of [['es-MX', 'Editor de chicas'], ['ja-JP', 'Girl editor']]) {
        const visitor = await browser.newContext({locale}), theirs = await visitor.newPage();
        await theirs.goto(url);
        assert.strictEqual(await theirs.locator('h1').innerText(), title);
        await visitor.close();
    }
    ok('seven languages, the choice is kept, and the first one is that of the browser');

    // a star
    await page.getByLabel('Hledat', {exact: true}).fill('Xena');
    await page.locator('.girl').first().click();
    await page.getByRole('tab', {name: 'Základ'}).click();
    assert.strictEqual(await button('Smazat').count(), 0);
    assert.strictEqual(await page.getByLabel('Jméno', {exact: true}).getAttribute('readonly'), '');
    ok('a star of the arena keeps her name and place');

    // above 30: a warning, and one click that repairs and saves that file only
    await page.getByLabel('Hledat', {exact: true}).fill('LadyDevimon');
    await page.locator('.girl').first().click();
    await page.getByRole('tab', {name: 'Statistiky'}).click();
    await page.getByLabel('Age', {exact: true}).fill('44');
    await page.getByText('Věk 44 je nad 30.').waitFor();
    await both('vek');
    await button('Snížit na 30').click();              // straight from the field
    assert.strictEqual(await page.getByLabel('Age', {exact: true}).inputValue(), '30');
    await page.getByLabel('Age', {exact: true}).fill('44');
    const unsaved = await page.locator('#dirty').innerText(), row = page.locator('.issues>div', {hasText: 'Věk 44 je nad 30.'});
    assert.strictEqual(await button('Snížit na 30', row).count(), 1);
    await button('Opravit a uložit', row).click();
    await page.getByText('Uloženo: digimon.girlsx').waitFor();
    assert.strictEqual(await page.getByLabel('Age', {exact: true}).inputValue(), '30');
    assert(/Name="LadyDevimon"[^>]*Age="30"|Age="30"[^>]*Name="LadyDevimon"/.test(await disk('digimon.girlsx')));
    assert.notStrictEqual(unsaved, 'Vše uloženo');
    assert(/^Neuloženo/.test(await page.locator('#dirty').innerText()), 'the other files are left alone');
    ok('an age above 30 is lowered and saved with one click');

    // the generator
    await button('Generátor').click();
    await both('generator-prazdny');
    const go = await button('Vygenerovat').boundingBox();
    assert(go.y + go.height <= 768, 'the main button of the generator is below the edge of a small screen');
    assert.strictEqual(await page.getByText('Věk sahá nad 30.').isVisible(), false);
    await page.getByLabel('Věk od').fill('33');
    await page.getByLabel('Věk do').fill('40');
    await page.getByLabel('Věk do').press('Tab');
    await page.getByText('Věk sahá nad 30.').waitFor();
    await both('generator-vek');
    await page.getByLabel('Věk do').fill('45');       // and straight from the field again
    await button('Snížit na 30').click();
    assert.deepStrictEqual([await page.getByLabel('Věk od').inputValue(), await page.getByLabel('Věk do').inputValue()], ['30', '30']);
    assert.strictEqual(await page.getByText('Věk sahá nad 30.').isVisible(), false);
    await page.getByLabel('Věk od').fill('19');
    await button('Vygenerovat').click();
    assert.strictEqual(await page.locator('.card').count(), 5);
    const first = await page.locator('.card').first().innerText();
    await button('Vygenerovat').click();
    assert.strictEqual(await page.locator('.card').first().innerText(), first);
    const name = await page.locator('.card h3').first().innerText();
    await page.locator('.card').first().getByLabel('jméno').check();
    await button('Přegenerovat', page.locator('.card').first()).click();
    assert.strictEqual(await page.locator('.card h3').first().innerText(), name);
    assert.notStrictEqual(await page.locator('.card').first().innerText(), first);
    await both('generator-unikatni');
    await page.getByLabel('Musí mít').fill('Tough');
    await page.getByLabel('Musí mít').press('Enter');
    await page.getByLabel('Nesmí mít').fill('Fragile');
    await page.getByLabel('Nesmí mít').press('Tab');
    await page.getByLabel('Počet', {exact: true}).fill('50');
    await page.getByLabel('Počet', {exact: true}).press('Tab');
    await button('Vygenerovat').click();
    assert.strictEqual(await page.locator('.card').count(), 50);
    assert.strictEqual(await page.locator('.card .chip', {hasText: /^Tough$/}).count(), 50);
    await page.locator('.card input').first().uncheck();
    await button('Přidat vybrané (49)').click();
    await button('Přidat').click();
    await button('Generátor').click();
    assert.strictEqual(await page.locator('.card').count(), 1);
    await button('Generické typy').click();
    await page.getByLabel('Původ').selectOption('random');
    await page.getByLabel('Rozdíly mezi dívkami').selectOption('36');
    await page.getByLabel('Počet', {exact: true}).fill('8');
    await page.getByLabel('Počet', {exact: true}).press('Tab');
    await button('Vygenerovat').click();
    await both('generator-typy');
    await button('Přidat vybrané (8)').click();
    await button('Přidat').click();
    await button('Uložit').click();
    await page.locator('#dirty', {hasText: 'Vše uloženo'}).waitFor({timeout: 8000}).catch(async () => { throw new Error('not saved: ' + await page.locator('body').innerText()); });
    const list = await disk('');
    assert(list.includes('Moje divky.girlsx') && list.includes('Moje typy.rgirlsx'), list.join());
    ok('a batch of 50, wishes, locks, types, and all of it is saved');

    // the next time: at once if the browser still allows it, otherwise one click; never for a copy in another place
    await page.reload();
    await page.locator('.girl').first().waitFor();
    assert((await page.locator('.girl').count()) > 79);
    const again = await context.newPage();
    again.setDefaultTimeout(10000);
    again.on('pageerror', e => problems.push(e.stack));
    await again.addInitScript(() => {
        let state = 'prompt';
        FileSystemHandle.prototype.queryPermission = async () => state;
        FileSystemHandle.prototype.requestPermission = async () => state = window.answer;
    });
    await again.goto(url);
    await button('Načíst dívky ze hry', again).waitFor();
    if (shots) await again.screenshot({path: path.join(shots, 'znovu.png')});
    await again.evaluate(() => { window.answer = 'denied'; });
    await button('Načíst dívky ze hry', again).click();
    await again.getByText('Bez povolení prohlížeče').waitFor();
    assert.strictEqual(await again.locator('.girl').count(), 0);
    await again.evaluate(() => { window.answer = 'granted'; });
    await button('Načíst dívky ze hry', again).click();
    await again.locator('.girl').first().waitFor();
    await again.goto(url + '/copy.html');
    await button('Otevřít složku', again).first().waitFor();
    await again.waitForTimeout(300);
    assert.strictEqual(await button('Načíst dívky ze hry', again).count(), 0);
    await page.evaluate(async () => (await navigator.storage.getDirectory()).removeEntry('game', {recursive: true}));
    await page.reload();
    await page.getByText('Složku z minula už nejde přečíst').waitFor();
    await button('Otevřít složku').first().waitFor();
    ok('the folder is opened by itself the next time');

    // config.xml may name another folder, or several, also outside of the game
    const far = await context.newPage();
    far.setDefaultTimeout(10000);
    far.on('pageerror', e => problems.push(e.stack));
    await far.goto(url + '/far');
    await far.evaluate(async files => {
        const top = await navigator.storage.getDirectory(), make = async (way, text) => {
            const parts = way.split('/'), leaf = parts.pop();
            let d = top;
            for (const p of parts) d = await d.getDirectoryHandle(p, {create: true});
            const w = await (await d.getFileHandle(leaf, {create: true})).createWritable();
            await w.write(text);
            await w.close();
        };
        const bytes = name => Uint8Array.from(atob(files[name]), c => c.charCodeAt(0));
        await make('g2/config.xml', '<Config><Entry Key="folders.characters" Value=".\\\\Moje;D:\\\\Jinde\\\\Extra;.\\\\Nic"/></Config>'.replace(/\\\\/g, '\\'));
        await make('g2/Resources/Characters/arena.girlsx', bytes('arena.girlsx'));
        await make('g2/Moje/digimon.girlsx', bytes('digimon.girlsx'));
        await make('Extra/sub/dress.rgirlsx', bytes('China Dress.rgirlsx'));
        const g2 = await top.getDirectoryHandle('g2'), turn = [g2, g2, await top.getDirectoryHandle('Extra')];
        window.showDirectoryPicker = async () => turn.shift();
    }, files);
    await button('Otevřít složku', far).first().click();
    await far.getByText('je hra čte ze složky D:\\Jinde\\Extra').waitFor();
    if (shots) await far.screenshot({path: path.join(shots, 'mimo.png')});
    await button('Vybrat složku', far).click();
    await far.getByText('Vybraná složka se jmenuje g2, ale hra čte Extra.').waitFor();
    await button('Vybrat složku', far).click();
    await far.locator('.girl').first().waitFor();
    await far.getByText('Podle config.xml: .\\Moje, D:\\Jinde\\Extra. Složka .\\Nic z config.xml neexistuje.').waitFor();
    assert.deepStrictEqual((await far.getByLabel('Soubor', {exact: true}).locator('option').allInnerTexts()).slice(1), ['Extra/sub/dress.rgirlsx', 'Moje/digimon.girlsx']);
    await far.reload();
    await far.locator('.girl').first().waitFor();
    assert.strictEqual(await far.getByLabel('Soubor', {exact: true}).locator('option').count(), 3);
    ok('the girls come from the folders that config.xml names');

    // the famous fighters and racers always come from the folder of the game
    const arena = await context.newPage(), listed = async () => (await arena.getByLabel('Soubor', {exact: true}).locator('option').allInnerTexts()).slice(1);
    arena.setDefaultTimeout(10000);
    arena.on('pageerror', e => problems.push(e.stack));
    await arena.goto(url + '/arena');
    await arena.evaluate(async files => {
        const top = await navigator.storage.getDirectory();
        window.make = async (way, text) => {
            const parts = way.split('/'), leaf = parts.pop();
            let d = top;
            for (const p of parts) d = await d.getDirectoryHandle(p, {create: true});
            const w = await (await d.getFileHandle(leaf, {create: true})).createWritable();
            await w.write(text);
            await w.close();
        };
        window.config = girls => make('g3/config.xml', '<Config><Entry Key="folders.characters" Value="' + girls + '"/><Entry Key="folders.arena" Value="./Hvezdy"/></Config>');
        const bytes = name => Uint8Array.from(atob(files[name]), c => c.charCodeAt(0));
        for (const name of ['arena.girlsx', 'Arena Stars/Xena.girlsx', 'Arena Stars/Diana.girlsx']) await make('g3/Resources/Characters/' + name, bytes(name));
        await make('g3/Hvezdy/Xena.girlsx', bytes('Arena Stars/Xena.girlsx'));
        await make('g3/Moje/Xena.girlsx', bytes('Arena Stars/Xena.girlsx'));
        await make('g3/Moje/digimon.girlsx', bytes('digimon.girlsx'));
        const g3 = await top.getDirectoryHandle('g3');
        window.showDirectoryPicker = async () => g3;
    }, files);
    const read = async (girls, ...expected) => {
        await arena.evaluate(g => window.config(g), girls);
        await button('Otevřít složku', arena).first().click();
        await arena.waitForFunction(want => JSON.stringify([...document.querySelectorAll('select[aria-label="Soubor"] option')].slice(1).map(o => o.textContent)) === want, JSON.stringify(expected)).catch(async () => assert.deepStrictEqual(await listed(), expected));
    };
    await read('./Resources/Characters', 'Arena Stars/Diana.girlsx', 'Arena Stars/Xena.girlsx', 'arena.girlsx');        // once, and not those in folders.arena
    await read('./Moje', 'Arena Stars/Diana.girlsx', 'Arena Stars/Xena.girlsx', 'Moje/digimon.girlsx', 'Moje/Xena.girlsx');
    await arena.getByLabel('Hledat', {exact: true}).fill('Xena');
    const herName = arena.getByLabel('Jméno', {exact: true}), clash = arena.getByText('Jméno Xena patří slavné bojovnici');
    await arena.getByLabel('Soubor', {exact: true}).selectOption({label: 'Arena Stars/Xena.girlsx'});
    await arena.locator('.girl').first().click();
    assert(!await herName.isEditable());
    assert.strictEqual(await clash.count(), 0);
    await button('Duplikovat', arena).click();
    await arena.getByText('Složka Arena Stars je jen pro slavné bojovnice a závodnice.').waitFor();
    await arena.keyboard.press('Escape');
    await arena.getByLabel('Soubor', {exact: true}).selectOption({label: 'Moje/Xena.girlsx'});
    await arena.locator('.girl').first().click();
    await clash.first().waitFor();
    await arena.getByLabel('Hledat', {exact: true}).fill('');
    await herName.fill('Zoe');
    await clash.first().waitFor({state: 'detached'});
    await arena.keyboard.press('Control+s');
    await arena.getByText('Uloženo: Xena.girlsx').waitFor();
    const renamed = await arena.evaluate(async () => {
        const g3 = await (await navigator.storage.getDirectory()).getDirectoryHandle('g3'), all = [];
        for (const way of [['Moje'], ['Resources', 'Characters', 'Arena Stars']]) { let d = g3; for (const p of way) d = await d.getDirectoryHandle(p); all.push((await (await (await d.getFileHandle('Xena.girlsx')).getFile()).text()).includes('Name="Zoe"')); }
        return all;
    });
    assert.deepStrictEqual(renamed, [true, false]);
    ok('the famous fighters and racers come from the folder of the game, and their names are taken');

    // other browsers: upload and download, from the disk and without internet
    const other = await context.newPage();
    other.on('pageerror', e => problems.push(e.stack));
    await other.addInitScript(() => { delete window.showDirectoryPicker; delete window.showOpenFilePicker; });
    await context.setOffline(true);
    await other.goto('file://' + path.join(here, 'GirlEditor.html').split('/').map(encodeURIComponent).join('/'));
    await other.locator('#upload').setInputFiles([path.join(chars, 'digimon.girlsx'), path.join(chars, 'randoms.rgirlsx')]);
    await other.getByLabel('Hledat', {exact: true}).fill('LadyDevimon');
    await other.locator('.girl').first().click();
    await other.getByLabel('Popis (anglicky)').fill('A lady.');
    const [download] = await Promise.all([other.waitForEvent('download'), other.getByRole('button', {name: 'Stáhnout změněné'}).click()]);
    assert.strictEqual(download.suggestedFilename(), 'digimon.girlsx');
    const old = fs.readFileSync(path.join(chars, 'digimon.girlsx'), 'utf8');
    assert.strictEqual(fs.readFileSync(await download.path(), 'utf8'), old.replace('Desc="-"', 'Desc="A lady."'));
    await other.getByRole('tab', {name: 'Statistiky'}).click();
    await other.getByLabel('Age', {exact: true}).fill('40');
    const [second] = await Promise.all([other.waitForEvent('download'), other.locator('.issues>div', {hasText: 'je nad 30'}).getByRole('button', {name: 'Opravit a stáhnout'}).click()]);
    assert(fs.readFileSync(await second.path(), 'utf8').includes('Age="30"'));
    ok('without access to files they are uploaded and downloaded');
    const third = await context.newPage();
    await third.goto('file://' + path.join(here, 'GirlEditor.html').split('/').map(encodeURIComponent).join('/'));
    assert.strictEqual(await third.evaluate(() => typeof showDirectoryPicker), 'function');
    ok('a page from the disk may ask for a folder');

    assert.deepStrictEqual(problems, []);
    await browser.close();
    server.close();
    console.log('all fine');
})().catch(e => { console.error(e); process.exit(1); });

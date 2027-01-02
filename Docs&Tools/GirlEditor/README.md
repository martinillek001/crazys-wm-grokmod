# Editor a generátor dívek

`GirlEditor.html` upravuje a vytváří soubory dívek pro Velvet Crown. Nic se neinstaluje a nic se neposílá na internet.

* `.girlsx` jsou unikátní dívky. Každá je ve hře jen jednou a má pevné hodnoty.
* `.rgirlsx` jsou generické typy. Hra z typu losuje další a další dívky, každou trochu jinou.

Jazyk se přepíná nahoře: čeština, angličtina, němčina, španělština, francouzština, ruština a čínština. Editor si ho pamatuje a napoprvé vezme jazyk prohlížeče. Názvy statistik a vlastností a popisy dívek zůstávají anglicky, protože tak je používá hra.

## Nejjednodušší spuštění (Windows)

Nech `GirlEditor.cmd`, `GirlEditor.ps1` a `GirlEditor.html` pohromadě kdekoli ve složce hry a spusť **GirlEditor.cmd**. Editor sám najde hru, přečte její `config.xml` a otevře dívky. Nic nevybíráš a funguje to v každém prohlížeči.

* Otevře se i malé černé okno. Nech ho běžet, čte a zapisuje za editor soubory. Po zavření editoru se do dvou minut zavře samo.
* Přístup má jen k souborům dívek v téhle hře a ve složkách z `config.xml`, a jen z tohoto počítače.
* Windows se u staženého souboru můžou napoprvé zeptat, jestli ho chceš spustit.

## Bez spouštěče

1. Otevři `GirlEditor.html` v Chrome nebo Edge.
2. Zmáčkni **Otevřít složku** a vyber složku hry, tedy tu, kde je `config.xml`. Editor si v něm najde, odkud hra čte dívky, takže najde i vlastní složku. Prohlížeč se zeptá, jestli smí soubory měnit. Příště už složku hledat nemusíš, stačí **Načíst dívky ze hry** a povolit přístup.
3. Vlevo vyber dívku, vpravo ji uprav a zmáčkni **Uložit** (Ctrl+S). Krok vrátíš tlačítkem **Zpět** (Ctrl+Z) a zopakuješ tlačítkem **Znovu** (Ctrl+Y).

Úplně bez dotazu to nejde. Stránce otevřené z disku prohlížeč nedovolí číst soubory, ani když leží vedle nich, a povolení po zavření zapomene. Složku si editor pamatuje podle toho, kde sám leží, takže po přesunutí ji vyber znovu.

Když `config.xml` ukazuje na složku mimo hru, třeba `D:\Divky`, editor ti řekne kterou a jednou ji vybereš. Víc složek oddělených středníkem otevře najednou, nové soubory ukládá do první z nich.

Slavné bojovnice a závodnice ligy čte hra i editor vždy ze složky hry `Resources/Characters/Arena Stars`, i když máš dívky jinde. Mají tam pevné jméno a nové dívky se do ní neukládají. Když stejné jméno dostane tvoje dívka, hra ji vynechá a upozorní na to. Editor ji označí varováním, stačí ji přejmenovat.

Jiné prohlížeče složku otevřít neumí. Tam použij **Otevřít soubory** a hotové si stáhni tlačítkem **Stáhnout změněné**. Stažené soubory pak zkopíruj do hry.

## Zálohy a chyby

* Než editor soubor poprvé přepíše, uloží vedle něj původní verzi, třeba `arena.girlsx.20261230-102151.zaloha`. Chceš-li ji zpátky, smaž nový soubor a záloze odmaž konec názvu od data dál.
* Mění se jen to, co upravíš. Zbytek souboru zůstane bajt po bajtu stejný, i s poznámkami.
* **Chyba** uložení zastaví, **varování** a **poznámka** ne. U většiny nálezů je tlačítko, které je opraví nebo ukáže.
* **Opravit a uložit** provede navrženou opravu a hned uloží soubor té dívky, i s jeho ostatními změnami. Ostatní soubory nechá být.
* Všem je aspoň 18 let a vypnout to nejde. Nad 30 let editor jen varuje a na kliknutí sníží horní hranici na 30. Stejně varuje i generátor.

## Nová dívka a generátor

* **Nová dívka** založí unikátní dívku nebo generický typ. Buď prázdnou, nebo náhodně vygenerovanou: zvolíš zaměření, sílu, původ a věk a zaškrtneš, co se má vygenerovat (statistiky, dovednosti, vlastnosti, popis). Náhled ukáže výsledek a **Vylosovat jinou** zkusí další. Kopii uděláš tlačítkem **Duplikovat**. Z unikátní dívky jde udělat typ a z typu vylosovat unikátní dívku.
* **Generátor** vytvoří 1 až 50 dívek nebo typů podle zaměření, síly, původu a věku. Co se ti líbí, zamkni a zbytek nech přegenerovat. Stejné semínko a stejné nastavení dají stejný výsledek.
* Do souboru se nic nezapíše, dokud výsledek nepřidáš a neuložíš.
* **Zkušební losování** u typu ukáže deset dívek, jaké by z něj mohly ve hře vyjít.

## Kdy se změna ve hře projeví

* Obrázky patří do složky vedle souboru, která se jmenuje stejně jako soubor: k `EvaJanackova.girlsx` složka `EvaJanackova`. Bez ní hra ukáže výchozí.
* Když je v souboru dívek nebo typů víc, má každá složku podle svého jména. Která ji nemá, vezme si složku se jménem souboru.
* Starší balíčky fungují dál: když složka podle souboru není a složka podle jména dívky ano, hra použije tu.
* Platí to od úpravy hry z konce prosince 2026. Starší hra hledá obrázky vždy podle jména dívky.
* Unikátní dívky si uložená hra pamatuje. Úpravy se jistě projeví až v nové hře. Nový soubor s novým názvem načte i rozehraná hra, protože si pamatuje názvy souborů, které už četla. Proto soubory s dívkami nepřejmenovávej.
* Změny typů platí i v rozehrané hře, ale jen pro nově vylosované dívky.
* Vlastní váha pro každé místo výskytu (formát verze 1) potřebuje hru s opravou z konce prosince 2026. Bez zaškrtnutí vznikne běžný formát, který čte i starší hra.

## Pro toho, kdo mění hru

`GirlEditor.html` se sestavuje z `src/` a z dat hry. Po změně vlastností, předmětů, jmen nebo dívek ho sestav znovu:

```
python3 build.py            sestaví GirlEditor.html
python3 build.py --check    jen řekne, jestli je aktuální
node tests/test_core.js     čtení, zápis, pravidla a generátor
node tests/test_launcher.js pwsh   spouštěč se soubory na disku (potřebuje i PowerShell)
node tests/test_page.js     průchod v prohlížeči (potřebuje Playwright)
```

Texty editoru jsou v kódu česky a překlady v `src/texts_<jazyk>.json`, kde je český text klíčem. Když v některém jazyce něco chybí, `test_core.js` to vypíše.

Že vygenerované soubory přečte i hra, hlídá `src/game/GirlEditorTests.cpp`. Jeho vzorky obnoví `node tests/export_samples.js ../../src/game/test_data/girl_editor`.

# Skladač promptů

`PromptBuilder` skládá prompty pro obrázky dívek do ComfyUI, InvokeAI a Easy Diffusion. Spojí, **co se na obrázku děje**, s tím, **jak dívka vypadá**. Obrázky sám negeneruje, nic neposílá na internet a nic se neinstaluje.

## Spuštění

Nech `PromptBuilder.cmd`, `PromptBuilder.ps1` a `PromptBuilder.html` pohromadě ve složce, kam jde zapisovat, a spusť **PromptBuilder.cmd**. Otevře se prohlížeč a malé černé okno, které ukládá soubory. Po zavření skladače se do dvou minut zavře samo. Windows se u staženého souboru můžou napoprvé zeptat, jestli ho chceš spustit.

Funguje i samotný `PromptBuilder.html`, data pak ale zůstávají jen v prohlížeči.

## Jak na to

1. Nahoře vyber dívku, nebo zmáčkni **Nová dívka** a vyplň části: obličej, vlasy, postavu, oblečení. Použijí se zaškrtnuté. Jako šablonu můžeš vzít jinou dívku a vybrat, které její texty se převezmou.
2. Vlevo vyber typ obrázku. První skupinu vygeneruj u každé dívky nejdřív, protože zastoupí i jiné typy. Číslo u typu říká, kolik má vyplněných variant.
3. Vpravo zmáčkni **Kopírovat pozitivní** (Ctrl+Enter) a **Kopírovat negativní** (Ctrl+Shift+Enter). Kliknutím na výraz ve výsledku skočíš tam, odkud přišel.
4. Hotový obrázek ulož pod názvem, který je vpravo dole, do složky vedle souboru dívky se stejným názvem.

* **Má vlastní oblečení** u varianty vynechá výchozí oblečení dívky, třeba zbroj při vaření.
* **Vynechat výrazy** odstraní u jedné varianty, co by přišlo odjinud, například `solo` u scény s klientem.
* **Společné nastavení** je kvalita a styl pro všechny obrázky a zvlášť společný negativní prompt. Od obojího můžeš mít libovolně mnoho a vpravo nad výsledkem mezi nimi přepínáš. Všechno jde upravit i smazat a skladač do promptu sám nic nepřidává.
* **Upravit ručně** změní výsledek jednou. Jde uložit jako nová varianta.
* Váhy piš jako `(výraz:1.2)`. Pro InvokeAI a starší Easy Diffusion se převedou na `(výraz)1.2`, pro modely bez vah zmizí. Celý výraz v závorkách `(výraz)` má váhu 1.1. Závorky uvnitř, třeba `ivy (soul calibur)`, zůstanou závorkami.
* Soubor LoRA a jeho sílu nastav v programu, skladač je jen připomene. Do promptu patří spouštěcí slovo.
* Typy s nulou jsou bez textu, doplň si ho.
* Postavy jsou dospělé. Text, který popisuje dítě nebo dospívající, skladač označí a nezkopíruje.

## Kde jsou data

Ukládají se samy vedle skladače:

* `divky` má pro každou dívku jeden soubor s jejím jménem. Když dívku přejmenuješ, přejmenuje se i soubor. Soubor od někoho jiného stačí do složky zkopírovat, skladač ho po návratu do okna načte. Kopie souboru se bere jako další dívka.
* `prompty.json` má varianty typů, společná nastavení a negativní prompty.
* `zalohy` má posledních 10 dní, vždy stav před první úpravou dne, a 10 stavů před smazáním dívky nebo přepsáním. Obnovíš je v **Export, import, zálohy**.

Při nové verzi skladače přepiš jen jeho soubory a tyhle tři nech být. Data ze starší verze se při prvním spuštění sama převedou. Starší skladač je pak už neotevře.

## Pro toho, kdo mění hru

`PromptBuilder.html` se sestavuje z `src/` a z `ImageTypes.xml` a `ImageFiles.xml` hry. České názvy, pořadí a začáteční texty jsou v `src/types.json`.

```
python3 build.py            sestaví PromptBuilder.html
python3 build.py --check    jen řekne, jestli je aktuální
node tests/test_core.js     skládání, váhy, kontrola textu, import
node tests/test_page.js     průchod v prohlížeči (potřebuje Playwright)
node tests/test_launcher.js pwsh   ukládání na disk (potřebuje i PowerShell)
```

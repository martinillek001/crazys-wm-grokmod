// Makes new girls. Everything depends on the seed and the settings only, and each part of a girl (name, stats, skills,
// traits, description) has its own numbers, so that one part can be made again while the others stay.
(function (root) {
'use strict';
const GE = root.GE, G = GE.G;
const lower = s => s.toLowerCase();

G.defaults = () => ({kind: 'unique', count: 5, focus: 'random', power: 'skilled', origin: 'human', status: '', place: '', ageMin: 19, ageMax: 30,
    must: [], mustNot: [], width: 20, seed: '1'});
G.PARTS = GE.labels([{id: 'name', cs: 'jméno'}, {id: 'stats', cs: 'statistiky'}, {id: 'skills', cs: 'dovednosti'}, {id: 'traits', cs: 'vlastnosti'}, {id: 'desc', cs: 'popis'}]);
[G.POWER, G.FOCUS, G.ORIGIN].forEach(GE.labels);
G.SEX_SKILLS = ['Anal', 'BDSM', 'NormalSex', 'Beastiality', 'Group', 'Lesbian', 'Strip', 'OralSex', 'TittySex', 'Handjob', 'Footjob'];

// ------------------------------------------------------------------------------------------------- what the girls of the game are like
let measured = null;
function measure() {
    if (measured) return measured;
    const types = GE.D.girls.types, stars = GE.D.girls.stars;
    const pool = names => names.reduce((all, n) => all.concat(types[n] || []), []).sort((a, b) => a - b);
    const body = pool(['Constitution', 'Agility']), work = pool(['Combat', 'Magic', 'Service']), sex = pool(['NormalSex', 'Anal', 'Group', 'Strip']);
    const list = {};
    for (const n of GE.D.statNames) list[n] = types[n] && new Set(types[n]).size > 1 ? types[n] : GE.D.limits[n].min < 0 ? stars[n] || [0] : body;
    for (const n of GE.D.skillNames) list[n] = G.SEX_SKILLS.includes(n) ? types[n] || sex : work;
    return measured = {list, stars, star: n => at(stars[n] && stars[n].some(x => x > 0) ? stars[n] : list[n], 0.5), limit: GE.D.girls.weakestStar - 2};
}
/// The value below which this part of the list lies
function at(list, q) {
    const x = Math.min(1, Math.max(0, q)) * (list.length - 1), i = Math.floor(x);
    return list[i] + (x - i) * ((list[i + 1] === undefined ? list[i] : list[i + 1]) - list[i]);
}
G.quantile = (name, q) => at(measure().list[name], q);
// how far up among the girls of the game she is: [beginner, skilled, exceptional]
const HEIGHT = {stat: {1: [0.5, 0.8, 0.97], 2: [0.35, 0.6, 0.8], 0: [0.25, 0.4, 0.55], '-1': [0.05, 0.12, 0.2]},
    skill: {1: [0.35, 0.8, 0.97], 2: [0.12, 0.45, 0.7], 0: [0.04, 0.14, 0.3], '-1': [0, 0.04, 0.1]}};
G.SKILL_CAP = [40, 70, 90];             // with her traits
const FIXED = {Happiness: 100, Health: 100, Tiredness: 0, Fame: 0, Level: 0, AskPrice: 0, Experience: 0, PCFear: 0, PCLove: 0, Lactation: 0};
G.FIXED = FIXED;

// ------------------------------------------------------------------------------------------------- which traits go together
let pairs = null;
function contradictions() {
    if (pairs) return pairs;
    pairs = new Set();
    const put = (a, b) => { if (a !== b) { pairs.add(lower(a) + '|' + lower(b)); pairs.add(lower(b) + '|' + lower(a)); } };
    for (const [left, right] of G.CONTRADICT.concat([G.GROWN_UP])) for (const a of left) for (const b of right) put(a, b);
    return pairs;
}
G.contradict = (a, b) => contradictions().has(lower(a) + '|' + lower(b));
G.allowed = trait => !G.NEVER_FILES.includes(trait.file) && !G.NEVER.includes(trait.name);
const isSpecies = name => { const t = GE.trait(name); return !!t && t.file === 'Species' && !['Not Human', 'Futanari', 'Egg Layer', 'Half-Construct', 'Playful Tail', 'Prehensile Tail', 'Wings', 'Incorporeal', 'Solar Powered', 'Battery Operated'].includes(name); };

/// What is wrong with the settings, in Czech; null if nothing is
G.problem = function (p) {
    const must = p.must.map(GE.trait);
    if (!(p.count >= 1 && p.count <= 50)) return GE.t('Počet musí být 1 až 50.');
    if (!(p.ageMin >= GE.MIN_AGE && p.ageMax >= p.ageMin && p.ageMax <= 100)) return GE.t('Věk musí být v rozsahu 18 až 100 a první číslo nesmí být větší než druhé.');
    for (const t of must) if (!t || !G.allowed(t)) return GE.t('Vlastnost {0} generátor nepoužívá. Přidej ji potom ručně v editoru.', t ? t.name : '');
    for (const t of must) if (p.mustNot.some(n => lower(n) === lower(t.name))) return GE.t('{0} nemůže být zároveň povinná i zakázaná.', t.name);
    if (must.length > (p.kind === 'unique' ? 6 : 15)) return GE.t('Povinných vlastností je moc, vejde se jich nejvýš {0}.', p.kind === 'unique' ? 6 : 15);
    for (let i = 0; i < must.length; ++i) for (let j = 0; j < i; ++j) {
        if (GE.conflict(must[i], must[j])) return GE.t('{0} a {1} se ve hře vylučují.', must[j].name, must[i].name);
        if (G.contradict(must[i].name, must[j].name)) return GE.t('{0} a {1} si odporují.', must[j].name, must[i].name);
    }
    const origin = G.ORIGIN.find(o => o.id === p.origin);
    if (origin) {
        const species = must.find(t => isSpecies(t.name) && !origin.traits.includes(t.name));
        if (species) return GE.t('Vlastnost {0} nesedí k původu {1}. Vyber jiný původ, nebo náhodný.', species.name, origin.label);
        for (const o of origin.traits.map(GE.trait)) {
            if (p.mustNot.some(n => lower(n) === lower(o.name))) return GE.t('{0} patří k původu {1}, proto nejde zakázat.', o.name, origin.label);
            const other = must.find(t => t !== o && (GE.conflict(t, o) || G.contradict(t.name, o.name)));
            if (other) return GE.t('{0} nesedí k původu {1}.', other.name, origin.label);
        }
    }
    for (const t of must) {
        if (G.MIN_AGE[t.name] > p.ageMax) return GE.t('{0} potřebuje věk aspoň {1}.', t.name, G.MIN_AGE[t.name]);
        if (G.MAX_AGE[t.name] < p.ageMin) return GE.t('{0} se hodí nejvýš do věku {1}.', t.name, G.MAX_AGE[t.name]);
    }
    return null;
};

function plan(p, girl) {
    const rng = GE.rng([p.seed, girl.index, 'plan'].join('/'));
    const focus = p.focus === 'random' ? rng.pick(G.FOCUS) : G.FOCUS.find(f => f.id === p.focus);
    let origin = G.ORIGIN.find(o => o.id === p.origin);
    if (!origin) {
        const wanted = p.must.map(GE.trait).filter(t => isSpecies(t.name)).map(t => t.name);
        const fits = G.ORIGIN.filter(o => o.traits.every(n => !p.mustNot.some(m => lower(m) === lower(n)) &&
            p.must.every(m => lower(m) === lower(n) || (!GE.conflict(GE.trait(m), GE.trait(n)) && !G.contradict(m, n)))));
        const same = fits.filter(o => o.traits.some(n => wanted.includes(n)));
        // species without an origin of their own, such as Skeleton, come with a human start
        if (wanted.length) origin = same[0] || G.ORIGIN[0];
        else origin = rng.percent(G.HUMAN_SHARE) ? G.ORIGIN[0] : rng.pick(fits.slice(1).length ? fits.slice(1) : fits);
    }
    const low = Math.max(p.ageMin, ...p.must.map(n => G.MIN_AGE[GE.trait(n).name] || 0)), high = Math.min(p.ageMax, ...p.must.map(n => G.MAX_AGE[GE.trait(n).name] || 100));
    girl.focus = focus.id;
    girl.origin = origin.id;
    girl.age = p.kind === 'unique' ? [rng.int(Math.min(low, high), Math.max(low, high))] : [p.ageMin, p.ageMax];
}
const focusOf = girl => G.FOCUS.find(f => f.id === girl.focus);
const originOf = girl => G.ORIGIN.find(o => o.id === girl.origin);
const powerOf = p => G.POWER.findIndex(x => x.id === p.power);
const roll = (p, girl, part) => GE.rng([p.seed, girl.index, part, girl.tries[part]].join('/'));

// ------------------------------------------------------------------------------------------------- the parts
function makeTraits(p, girl, keep) {
    const rng = roll(p, girl, 'traits'), focus = focusOf(girl), origin = originOf(girl), type = p.kind === 'random';
    const ageLow = girl.age[0], ageHigh = girl.age[girl.age.length - 1];
    const chosen = [];
    const fits = name => {
        const t = GE.trait(name);
        if (!G.allowed(t) || chosen.some(c => c.name === t.name) || p.mustNot.some(n => lower(n) === lower(name))) return false;
        if (G.MIN_AGE[name] > ageLow || G.MAX_AGE[name] < ageHigh) return false;
        if (name === 'Weak Magic' || name === 'Muggle') return false;
        // a trait must not deny what she is good or bad at
        if (focus.stats.Strength === -1 && ['Muscular', 'Strong', 'Tough', 'Brawler', 'Gladiatrix'].includes(name)) return false;
        if (focus.stats.Confidence === 1 && ['Shy', 'Nervous', 'Meek', 'Dependent'].includes(name)) return false;
        if (focus.stats.Intelligence > 0 && name === 'Slow Learner') return false;
        if (girl.focus === 'courtesan' && ['Virgin', 'Chaste'].includes(name)) return false;
        if (p.power === 'beginner' && ['Powerful Magic', 'Idol', 'Heroine'].includes(name)) return false;
        return chosen.every(c => !G.contradict(c.name, t.name) && (!GE.conflict(GE.trait(c.name), t) || (type && c.looks && G.LOOKS.includes(name) && c.percent + 25 <= 60)));
    };
    const add = (name, percent) => chosen.push({name: GE.trait(name).name, percent, looks: G.LOOKS.includes(name)});
    for (const n of origin.traits) add(n, 100);
    for (const n of p.must.concat(keep)) if (!chosen.some(c => lower(c.name) === lower(n))) add(n, 100);
    if (!type && origin.nh && chosen.length < 7) add('Not Human', 100);
    const take = (list, count, percent) => {
        for (const n of rng.shuffle(list)) {
            if (count <= 0) return;
            if (fits(n)) { add(n, percent()); --count; }
        }
    };
    const five = (a, b) => () => rng.int(a / 5, b / 5) * 5;
    if (type) {
        const goal = rng.int(12, 18);
        take(focus.core, 3, five(65, 90));
        take(focus.extra, 4, five(30, 60));
        take(G.LOOKS, 4, five(15, 35));
        take(G.NATURE, 3, five(10, 30));
        take(G.PAST, 2, five(5, 20));
        take(focus.core.concat(focus.extra, G.LOOKS, G.NATURE), goal - chosen.length, five(5, 25));
    } else {
        const goal = Math.max(rng.int(4, 8), Math.min(8, chosen.length + 2)), left = () => goal - chosen.length;
        take(focus.core, Math.min(left(), p.power === 'exceptional' ? 2 : 1), () => 100);
        take(G.LOOKS, Math.min(left(), 1), () => 100);
        take(focus.extra, Math.min(left(), 1), () => 100);
        take(G.NATURE, Math.min(left(), 1), () => 100);
        take(rng.percent(50) ? G.PAST : G.LOOKS, Math.min(left(), 1), () => 100);
        take(focus.core.concat(focus.extra), left(), () => 100);
        take(G.LOOKS.concat(G.NATURE), left(), () => 100);
    }
    girl.traits = chosen.map(c => ({name: c.name, percent: c.percent}));
}
function makeValues(p, girl, part) {
    const rng = roll(p, girl, part), focus = focusOf(girl), power = powerOf(p), m = measure(), isStats = part === 'stats';
    const has = name => girl.traits.some(t => t.name === name && t.percent >= 50);
    const target = isStats ? girl.stats = {} : girl.skills = {};
    for (const name of isStats ? GE.D.statNames : GE.D.skillNames) {
        const role = focus[part][name] || 0;
        let q = HEIGHT[isStats ? 'stat' : 'skill'][role][power] + (rng.next() - 0.5) * 0.2;
        let value = G.quantile(name, q);
        // the best girls of the game live in the arena: an exceptional one is on the way to them
        if (role === 1 && power === 2 && !G.SEX_SKILLS.includes(name)) value = (value + Math.max(value, m.star(name))) / 2;
        if (GE.D.limits[name].min < 0) value = role ? value : value * 0.5;         // the stars are strong characters
        if (!isStats && role < 1 && !(G.SEX_SKILLS.includes(name) && role > 0)) value *= 0.8;
        if (G.SEX_SKILLS.includes(name) && focus.id !== 'courtesan') value = has('Virgin') || has('Chaste') ? 0 : value * 0.6;
        if (name === 'Beastiality') value = 0;
        if (name === 'Mana' && has('Strong Magic')) value -= 10;
        target[name] = GE.clamp(name, Math.round(value));
    }
    if (isStats) { Object.assign(target, FIXED); target.Lust = 0; target.Age = girl.age[0]; }
}
/// Traits come on top of the values, so both together may be too much for her power. Then the values give way.
function restrain(p, girl, locked) {
    const power = powerOf(p), m = measure(), type = p.kind === 'random';
    const sure = girl.traits.filter(t => t.percent >= (type ? 25 : 1)).map(t => GE.trait(t.name));
    const half = type ? Math.round(p.width / 2) : 0;
    const upper = () => {
        const all = Object.assign({}, girl.stats, girl.skills);
        for (const n of Object.keys(all)) if (!(n in FIXED) && n !== 'Age') all[n] = GE.clamp(n, all[n] + half);
        // of traits that exclude each other only one counts
        const active = GE.settle(sure.map(trait => ({trait, inherent: true, active: true}))).active;
        const sum = {};
        for (const n of Object.keys(all)) {
            const gains = active.map(t => GE.effects(t)[n] || 0).filter(x => !type || x > 0);
            sum[n] = all[n] + gains.reduce((a, b) => a + b, 0);      // not within the limits yet: what is too much has to go
        }
        return sum;
    };
    const within = sum => { for (const n of Object.keys(sum)) sum[n] = GE.clamp(n, sum[n]); return sum; };
    if (!locked.has('skills')) {
        const sum = upper();
        for (const n of GE.D.skillNames) if (sum[n] > G.SKILL_CAP[power]) girl.skills[n] = Math.max(0, girl.skills[n] - (sum[n] - G.SKILL_CAP[power]));
    }
    for (let i = 0; i < 60 && GE.fighting(within(upper())) > m.limit; ++i) {
        if (!locked.has('stats')) for (const n of ['Strength', 'Agility', 'Constitution', 'Confidence', 'Spirit', 'Intelligence', 'Charisma']) girl.stats[n] = Math.max(0, girl.stats[n] - 1);
        if (!locked.has('skills')) for (const n of ['Combat', 'Magic']) girl.skills[n] = Math.max(0, girl.skills[n] - 1);
    }
    // Iron Will, Broken Will and the like move some stats by more than half of the scale; she still is alive and awake
    if (!locked.has('stats')) for (const n of ['Constitution', 'Confidence', 'Beauty', 'Charisma', 'Agility', 'Intelligence']) {
        const minus = sure.reduce((a, t) => a + Math.min(0, GE.effects(t)[n] || 0), 0);
        girl.stats[n] = Math.max(girl.stats[n], Math.min(100, 5 - minus));
    }
}
const article = word => (/^[aeiou]/i.test(word) ? 'an ' : 'a ') + word;
const capital = text => text[0].toUpperCase() + text.slice(1);
function makeDesc(p, girl, used) {
    const focus = focusOf(girl), origin = originOf(girl);
    const sure = girl.traits.filter(t => t.percent >= 90 && G.TRAIT_TEXT[t.name]).map(t => t.name);
    for (let attempt = 0; attempt < 80; ++attempt) {
        const rng = GE.rng([p.seed, girl.index, 'desc', girl.tries.desc, attempt].join('/'));
        const who = rng.pick(origin.who), role = rng.pick(focus.roles);
        const open = rng.pick(G.OPEN).replace('{A who}', capital(article(who))).replace('{who}', who).replace('{from}', rng.pick(origin.from)).replace('{role}', role);
        const parts = [open, rng.pick(focus.text[p.power])];
        girl.uses = [];
        if (sure.length && rng.percent(85)) {
            const name = rng.pick(sure);
            parts.push(rng.pick(G.TRAIT_TEXT[name]));
            girl.uses = [name];
        }
        girl.desc = parts.join(' ');
        // no two girls of a batch share a start, and none of them the whole text
        if (!used.has(role + open.length) && !used.has(girl.desc) || attempt > 60 && !used.has(girl.desc)) { girl.descKeys = [role + open.length, girl.desc]; return; }
    }
}
function makeName(p, girl, taken) {
    const focus = focusOf(girl), origin = originOf(girl);
    for (let attempt = 0; ; ++attempt) {
        const rng = GE.rng([p.seed, girl.index, 'name', girl.tries.name, attempt].join('/'));
        if (p.kind === 'unique') {
            girl.first = rng.pick(GE.D.firstNames);
            girl.surname = rng.pick(GE.D.lastNames);
            girl.name = girl.first + ' ' + girl.surname;
        } else {
            girl.name = [rng.pick(origin.type), rng.pick(focus.adjs), rng.pick(focus.nouns)].filter(Boolean).join(' ');
            if (attempt > 40) girl.name += ' ' + (attempt - 39);
        }
        if (!taken.has(lower(girl.name)) && !GE.nameProblem(girl.name) && (p.kind !== 'unique' || girl.first !== girl.surname)) return;
    }
}

/// Makes the parts of the girl that are not locked. taken: lower case names that exist, used: keys of descriptions
function make(p, girl, locked, taken, used) {
    const free = part => !locked.has(part);
    if (free('traits')) makeTraits(p, girl, locked.has('desc') ? girl.uses.filter(n => !p.mustNot.includes(n)) : []);
    if (free('stats')) makeValues(p, girl, 'stats');
    if (free('skills')) makeValues(p, girl, 'skills');
    if (free('stats') || free('skills')) restrain(p, girl, locked);
    if (free('desc')) makeDesc(p, girl, used);
    if (free('name')) makeName(p, girl, taken);
    return girl;
}
/// A batch. names: the names in the files that are open
G.generate = function (p, names = []) {
    const problem = G.problem(p);
    if (problem) throw new Error(problem);
    const taken = new Set(Array.from(names, lower)), used = new Set(), girls = [];
    for (let index = 0; index < p.count; ++index) {
        const girl = {index, tries: {name: 0, stats: 0, skills: 0, traits: 0, desc: 0}, locked: []};
        plan(p, girl);
        make(p, girl, new Set(), taken, used);
        taken.add(lower(girl.name));
        girl.descKeys.forEach(k => used.add(k));
        girls.push(girl);
    }
    return girls;
};
/// Makes one girl of the batch again, except for what is locked in girl.locked
G.again = function (p, girls, index, names = []) {
    const old = girls[index], locked = new Set(old.locked);
    const taken = new Set(Array.from(names, lower).concat(girls.map(g => lower(g.name))));
    const used = new Set([].concat(...girls.map(g => g.descKeys)));
    const girl = Object.assign({}, old, {tries: Object.assign({}, old.tries), stats: Object.assign({}, old.stats), skills: Object.assign({}, old.skills)});
    for (const part of G.PARTS) if (!locked.has(part.id)) ++girl.tries[part.id];
    return make(p, girl, locked, taken, used);
};
/// The text of a generated girl for a file
/// A new girl of this name. Only the chosen parts are generated, the others are as in an empty one.
/// parts: {stats, skills, traits, desc}
G.partly = function (p, made, name, parts) {
    const girl = Object.assign({}, made);
    if (name !== girl.name) Object.assign(girl, {name, first: '', surname: ''});
    if (!parts.traits) { girl.traits = []; makeDesc(p, girl, new Set()); }
    if (!parts.desc) girl.desc = '';
    let src = G.write(p, girl);
    const blank = GE.plainValues();
    for (const [part, names] of [['stats', GE.D.statNames], ['skills', GE.D.skillNames]]) {
        if (parts[part]) continue;
        for (const n of names) if (n !== 'Age') src = p.kind === 'unique' ? GE.setValue(src, n, blank[n]) : GE.setRange(src, 0, n, GE.defaultRange(n));
    }
    return src;
};
G.write = function (p, girl) {
    if (p.kind === 'unique')
        return GE.writeUnique({name: girl.name, first: girl.first, surname: girl.surname, desc: girl.desc, status: p.status, gold: 0,
            values: Object.assign({}, girl.stats, girl.skills), traits: girl.traits.map(t => t.name)});
    const half = Math.round(p.width / 2), ranges = {}, all = Object.assign({}, girl.stats, girl.skills);
    for (const n of Object.keys(all)) {
        const still = n in FIXED || n === 'Lust' || n === 'Beastiality' || (G.SEX_SKILLS.includes(n) && all[n] === 0);
        ranges[n] = still ? [all[n], all[n]] : [GE.clamp(n, all[n] - half), GE.clamp(n, all[n] + half)];
    }
    ranges.Age = girl.age.slice();
    return GE.writeRandom({name: girl.name, desc: girl.desc, human: !originOf(girl).nh, places: p.place ? [p.place] : [], gold: [0, 10], ranges, traits: girl.traits});
};
})(typeof globalThis !== 'undefined' ? globalThis : this);

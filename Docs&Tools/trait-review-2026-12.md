# Trait review (December 2026)

Every trait in `Resources/Data/Traits` and every trait bonus or malus in the jobs (`Resources/Data/Jobs/*.xml` and `Traits/JobModifiers.xml`) was checked. The rules used:

1. **Looks vs charm.** Body traits change Beauty; personality traits change Charisma.
2. **Size.** One trait should not move a stat by half its range unless that is the whole point of the trait.
3. **Names keep their promise.** A trait whose name says what it does (Fat, Clumsy, Deaf, ...) must do it.
4. **No dead entries.** Effects the game ignores (AskPrice, Tiredness on traits) and duplicate entries are removed.
5. **Impossible is a rule, not a number.** A job a girl's body makes impossible is forbidden (`ForbiddenTrait`), instead of -100 to -1000 performance.
6. **No double counting.** A trait that already raises the stats a job uses gets a smaller (or no) extra job bonus: new bonus = old bonus minus what the trait already adds through the stats, rounded to 5. Profession traits keep at least +15 in their own job. All job bonuses are capped at +30 (Incorporeal as security: +50).

## Trait definitions

| Trait | Modifier | Before | After | Why |
| --- | --- | --- | --- | --- |
| Big Boobs | `stat:Charisma` | 2 | - | body trait: looks only (Beauty), not charm |
| Busty Boobs | `stat:Charisma` | 2 | - | body trait: looks only (Beauty), not charm |
| Giant Juggs | `stat:Charisma` | 2 | - | body trait: looks only (Beauty), not charm |
| Flat Chest | `stat:Charisma` | 5 | - | body trait: small breasts do not make her more charming |
| Petite Breasts | `stat:Charisma` | 5 | - | body trait: small breasts do not make her more charming |
| Small Boobs | `stat:Charisma` | 5 | - | body trait: small breasts do not make her more charming |
| Great Arse | `stat:Charisma` | 5 | - | body trait: looks only |
| Phat Booty | `stat:Charisma` | 5 | - | body trait: looks only |
| Tight Butt | `stat:Charisma` | 5 | - | body trait: looks only |
| Deluxe Derriere | `stat:Charisma` | 5 | - | body trait: looks only |
| Flat Ass | `stat:Charisma` | -5 | - | body trait: looks only |
| Great Figure | `stat:Charisma` | 10 | - | body trait: looks only |
| Hourglass Figure | `stat:Charisma` | 5 | - | body trait: looks only |
| Hourglass Figure | `stat:Beauty` | 10 | 15 | keeps its total, all in looks |
| Beauty Mark | `stat:Charisma` | 5 | - | looks only |
| Exotic | `stat:Charisma` | 5 | - | looks only |
| Bruises | `stat:Charisma` | -5 | - | looks only |
| Tattooed | `stat:Charisma` | -10 | - | a tattoo changes how she looks, not how she talks |
| Small Tattoos | `stat:Charisma` | -5 | - | a tattoo changes how she looks, not how she talks |
| Heavily Tattooed | `stat:Charisma` | -15 | - | a tattoo changes how she looks, not how she talks |
| Old | `stat:Charisma` | -15 | - | age shows in looks, an old woman can still be charming |
| Middle Aged | `stat:Charisma` | -5 | - | age shows in looks |
| No Arms | `stat:Charisma` | -30 | -10 | a missing limb mostly hurts looks; a smaller hit to confidence in company |
| No Legs | `stat:Charisma` | -40 | -10 | a missing limb mostly hurts looks; a smaller hit to confidence in company |
| No Hands | `stat:Charisma` | -10 | -5 | a missing limb mostly hurts looks; a smaller hit to confidence in company |
| No Feet | `stat:Charisma` | -10 | -5 | a missing limb mostly hurts looks; a smaller hit to confidence in company |
| One Arm | `stat:Charisma` | -15 | -5 | a missing limb mostly hurts looks; a smaller hit to confidence in company |
| One Leg | `stat:Charisma` | -15 | -5 | a missing limb mostly hurts looks; a smaller hit to confidence in company |
| One Hand | `stat:Charisma` | -10 | -5 | a missing limb mostly hurts looks; a smaller hit to confidence in company |
| One Foot | `stat:Charisma` | -10 | -5 | a missing limb mostly hurts looks; a smaller hit to confidence in company |
| No Legs | `stat:Beauty` | -40 | -30 | was -40, in line with No Arms |
| Charismatic | `stat:Charisma` | 50 | 30 | was +50: half the scale from one trait, and it also gets job bonuses |
| Charismatic | `stat:Beauty` | 10 | - | charm, not looks |
| Charming | `stat:Charisma` | 30 | 20 | was +30 |
| Charming | `stat:Beauty` | 15 | - | "non-sexual appeal": charm, not looks |
| Exhibitionist | `stat:Charisma` | 10 | - | showing her body is not charm; she keeps +20 Confidence and the Strip/Performance bonuses |
| Chaste | `stat:Charisma` | -5 | - | no link between chastity and charm |
| Slut | `stat:Charisma` | -10 | - | was -10 Charisma; replaced by Refinement -10 (her manners, not her charm) |
| Slut | `stat:Refinement` | - | -10 | see above |
| Queen | `stat:Beauty` | 20 | 10 | was +20: royalty is grooming and poise, mostly charm |
| Queen | `stat:Charisma` | 20 | 15 | was +20 |
| Lolita | `stat:Beauty` | 20 | 15 | was +20 |
| Manly | `stat:Beauty` | - | -10 | description says (-looks) but it had no looks effect |
| Singer | `stat:Charisma` | - | 5 | a singer wins people over |
| Singer | `stat:Confidence` | 30 | 10 | was +30 |
| Fleet of Foot | `stat:Agility` | 50 | 30 | was +50, more than Agile (+20) by too much |
| Masochist | `stat:Constitution` | 50 | 20 | was +50: liking pain does not make her that much tougher |
| Pessimist | `stat:Spirit` | -60 | -25 | was -60, worse than Dependent (-30) |
| Retarded | `stat:Confidence` | -60 | -20 | was -60 |
| Tone Deaf | `stat:Confidence` | -30 | - | "she thinks she can sing": she is not unconfident |
| Shape Shifter | `skill:Performance` | 30 | 15 | was +30, on top of +20 Charisma and +20 Beauty |
| Zombie | `stat:AskPrice` | -1000 | - | no effect: traits do not change AskPrice (it is recalculated) |
| Skeleton | `stat:AskPrice` | -1000 | - | no effect: traits do not change AskPrice (it is recalculated) |
| Clumsy | `stat:Agility` | - | -10 | clumsy, but had no Agility effect |
| Fat | `stat:Agility` | - | -15 | had no effect at all |
| Fat | `stat:Constitution` | - | 10 |  |
| Fat | `stat:Beauty` | - | -5 |  |
| Deaf | `skill-cap:Performance` | - | -15 | had no effect: music and listening |
| Deaf | `skill:Service` | - | -5 |  |
| Missing Finger | `skill:Handjob` | - | -5 | had no effect |
| Missing Finger | `skill-cap:Crafting` | - | -5 |  |
| Missing Fingers | `skill:Handjob` | - | -15 | had no effect |
| Missing Fingers | `skill-cap:Crafting` | - | -15 |  |
| Missing Fingers | `skill:Combat` | - | -5 |  |
| Missing Toe | `stat:Agility` | - | -3 | had no effect |
| Missing Toes | `stat:Agility` | - | -8 | had no effect |
| Missing Toes | `skill:Footjob` | - | -10 |  |
| Missing Nipple | `stat:Beauty` | - | -5 | had no effect |
| Missing Nipple | `skill:TittySex` | - | -5 |  |
| Clipped Tendons | `stat:Agility` | - | -30 | tendons cut so she cannot run: Agility, not only Combat |
| Sharp-Eyed | `skill:Combat` | - | 5 | only had bonuses in 3 jobs |
| Sharp-Eyed | `skill:Crafting` | - | 5 |  |
| Flight | `stat:Agility` | - | 10 | had no effect |
| Prehensile Tail | `skill:Handjob` | - | 5 | "a third hand", had no effect |
| Prehensile Tail | `skill:Crafting` | - | 5 |  |
| Idiot Savant | `stat:Charisma` | - | -10 | "personality is lacking" |
| Idiot Savant | `skill-cap:Crafting` | - | 10 | "her skills are extraordinary", but it only lowered Intelligence |
| Idiot Savant | `skill-cap:Performance` | - | 10 | "her skills are extraordinary", but it only lowered Intelligence |
| Idiot Savant | `skill-cap:Herbalism` | - | 10 | "her skills are extraordinary", but it only lowered Intelligence |
| Idiot Savant | `skill-cap:Brewing` | - | 10 | "her skills are extraordinary", but it only lowered Intelligence |
| Idiot Savant | `skill-cap:Cooking` | - | 10 | "her skills are extraordinary", but it only lowered Intelligence |
| No Clit | `enjoy:Fucking` | -20 and -10 | -20 | listed twice |
| Clumsy | `enjoy:Crafting` | -10 twice | -10 | listed twice |
| Shy | `enjoy:Social` | -20 and -15 | -20 | listed twice |
| Slut | `enjoy:Fucking` | 10 twice | 10 | listed twice |
| Zombie | `stat:Tiredness` | -100 | - | had no effect: traits cannot change Tiredness; the "never tired" rule is in the code |
| Skeleton | `stat:Tiredness` | -100 | - | had no effect: traits cannot change Tiredness; the "never tired" rule is in the code |
| Battery Operated | `stat:Tiredness` | -1000 | - | had no effect: traits cannot change Tiredness; the "never tired" rule is in the code |

Descriptions were written for Clipped Tendons and Middle Aged (they were "???"), and updated for Charismatic, Charming and Idiot Savant.

## Jobs that can no longer be assigned

| Job | Forbidden trait |
| --- | --- |
| BarCook | No Arms |
| BarMaid | No Arms |
| BarPiano | No Arms |
| BarPiano | No Hands |
| BarSinger | Mute |
| BarWaitress | No Arms |
| BarWaitress | No Legs |
| Brewer | No Arms |
| BrothelStripper | No Arms |
| BrothelStripper | No Legs |
| Butcher | No Arms |
| ClinicDoctor | No Arms |
| ClinicDoctor | No Legs |
| ClinicDoctor | Retarded |
| ClinicDoctor | Zombie |
| ClinicNurse | No Arms |
| ClinicNurse | No Legs |
| ClinicNurse | Zombie |
| Dealer | No Arms |
| Dealer | No Hands |
| Entertainer | No Arms |
| Entertainer | No Legs |
| FarmCatacombRancher | No Arms |
| FarmCatacombRancher | No Legs |
| FarmMilker | No Arms |
| FarmMilker | No Legs |
| FarmRancher | No Arms |
| FarmRancher | No Legs |
| FarmShepherd | No Arms |
| FarmShepherd | No Legs |
| Farmer | No Arms |
| Farmer | No Legs |
| FilmHand | No Hands |
| HouseCook | No Arms |
| Masseuse | No Arms |
| Mistress | Retarded |
| PeepShow | No Arms |
| PeepShow | No Legs |
| StripBarMaid | No Arms |
| StripStripper | No Arms |
| StripStripper | No Legs |
| StripWaitress | No Arms |
| StripWaitress | No Legs |
| XXXEntertainer | No Arms |
| XXXEntertainer | No Legs |

Kept as a malus but made smaller: Tone Deaf in BarSinger (-75), Broken Will in Mistress (-60), Mind Fucked in Mistress (-60), One Arm in BarPiano (-50).

## Job bonuses of traits

`via stats` is roughly how much performance the trait already adds in that job through its stat and skill modifiers.

| Job or shared block | Trait | Before | After | via stats / reason |
| --- | --- | --- | --- | --- |
| Baker | Chef | 30 | 20 | 10 |
| BarCook | Chef | 30 | 20 | 10 |
| BarPiano | Idol | 10 | removed | 10 |
| BarPiano | Singer | 10 | removed | 18 |
| BarSinger | Charismatic | 15 | 5 | 10 |
| BarSinger | Elegant | 5 | removed | 10 |
| BarSinger | Idol | 10 | removed | 10 |
| BarSinger | Singer | 50 | 30 | 22 |
| BarWaitress | Charismatic | 15 | 5 | 10 |
| BarWaitress | Fleet of Foot | 5 | removed | 10 |
| BarWaitress | Waitress | 40 | 25 | 15 |
| Brewer | Mixologist | 50 | 30 | 10 |
| ClinicDoctor | Doctor | 50 | 25 | 23 |
| ClinicDoctor | Nerd | 30 | 15 | 13 |
| ClinicNurse | Charismatic | 20 | 10 | 12 |
| ClinicNurse | Charming | 15 | 5 | 8 |
| ClinicNurse | Doctor | 40 | 20 | 18 |
| ClinicNurse | Nerd | 15 | 5 | 10 |
| FarmBeastCapture | Hunter | 40 | 30 | 9 |
| FarmMarketer | Charismatic | 15 | removed | 15 |
| FarmMarketer | Charming | 15 | 5 | 10 |
| Farmer | Farmer | 30 | 15 | 27 |
| FilmAction | Charismatic | 30 | 15 | 17 |
| FilmAction | Fleet of Foot | 30 | 20 | 9 |
| FilmAction | Iron Will | 10 | removed | 9 |
| FilmAction | Muscular | 35 | 30 | 3 |
| FilmAction | Strong | 35 | 30 | 3 |
| FilmBeast | Idol | 25 | 15 | 9 |
| FilmBeast | Iron Will | 40 | 30 | 0 |
| FilmBeast | Masochist | 35 | 30 | 0 |
| FilmBondage | Pierced Clit | 40 | 30 | 0 |
| FilmBondage | Pierced Nipples | 40 | 30 | 0 |
| FilmBondage | Princess | 30 | 20 | 10 |
| FilmBondage | Queen | 30 | 20 | 12 |
| FilmBuk | Angel | 50 | 30 | 0 |
| FilmBuk | Cum Addict | 50 | 30 | 0 |
| FilmBuk | Goddess | 60 | 30 | 0 |
| FilmBuk | Idol | 25 | 15 | 8 |
| FilmBuk | Iron Will | 40 | 30 | 0 |
| FilmBuk | Mind Fucked | 35 | 30 | 0 |
| FilmBuk | Princess | 40 | 30 | 12 |
| FilmBuk | Queen | 50 | 30 | 14 |
| FilmComedy | Cute | 20 | 10 | 8 |
| FilmComedy | Elegant | 10 | removed | 12 |
| FilmComedy | Lolita | 10 | removed | 12 |
| FilmFaceFuck | Cum Addict | 40 | 30 | 2 |
| FilmFaceFuck | Deep Throat | 80 | 30 | 8 |
| FilmFaceFuck | Masochist | 50 | 30 | 0 |
| FilmFaceFuck | Mind Fucked | 60 | 30 | 0 |
| FilmFaceFuck | No Gag Reflex | 50 | 30 | 2 |
| FilmFaceFuck | Sexy Air | 10 | removed | 8 |
| FilmHorror | Elegant | 10 | removed | 11 |
| FilmHorror | Idol | 15 | 5 | 9 |
| FilmJOI | Cute | 20 | 10 | 9 |
| FilmJOI | Sexy Air | 25 | 15 | 9 |
| FilmMusic | Angel | 40 | 30 | 0 |
| FilmMusic | Cute | 15 | 5 | 8 |
| FilmMusic | Elegant | 10 | removed | 12 |
| FilmMusic | Lolita | 10 | removed | 12 |
| FilmMusic | Singer | 50 | 30 | 17 |
| FilmOral | Deep Throat | 60 | 30 | 8 |
| FilmOral | Dick-Sucking Lips | 35 | 30 | 5 |
| FilmOral | No Gag Reflex | 40 | 30 | 2 |
| FilmOral | Sexy Air | 10 | removed | 8 |
| FilmPublicBDSM | Masochist | 30 | 20 | 10 |
| FilmPublicBDSM | Mind Fucked | 50 | 30 | 0 |
| FilmPublicBDSM | Pierced Clit | 40 | 30 | 0 |
| FilmPublicBDSM | Pierced Nipples | 40 | 30 | 0 |
| FilmTease | Charismatic | 25 | 15 | 9 |
| FilmTease | Exhibitionist | 30 | 20 | 12 |
| FilmTease | Lolita | 10 | removed | 11 |
| HouseCook | Chef | 30 | 20 | 10 |
| Mistress | Charismatic | 10 | removed | 12 |
| Mistress | Giant | 5 | removed | 8 |
| Mistress | Princess | 5 | removed | 12 |
| Mistress | Queen | 5 | removed | 14 |
| Promoter | Charismatic | 10 | removed | 27 |
| Promoter | Charming | 10 | removed | 18 |
| Promoter | Elegant | 5 | removed | 11 |
| Promoter | Natural Pheromones | 10 | removed | 9 |
| Promoter | Priestess | 10 | removed | 9 |
| Promoter | Princess | 5 | removed | 13 |
| Promoter | Queen | 10 | removed | 18 |
| Promoter | Shape Shifter | 20 | removed | 26 |
| Promoter | Singer | 10 | removed | 10 |
| StripBarMaid | Charismatic | 5 | removed | 17 |
| StripBarMaid | Great Figure | 5 | removed | 11 |
| StripBarMaid | Sexy Air | 5 | removed | 9 |
| work.actress | Actress | 40 | 30 | 7 |
| work.actress | Charismatic | 30 | 20 | 20 |
| work.actress | Charming | 10 | removed | 13 |
| work.actress | Exhibitionist | 5 | removed | 12 |
| work.actress | Fake Orgasm Expert | 2 | removed | 13 |
| work.actress | Great Figure | 10 | removed | 11 |
| work.actress | Princess | 10 | removed | 13 |
| work.actress | Queen | 10 | removed | 17 |
| work.actress | Shape Shifter | 10 | removed | 30 |
| work.actress | Singer | 3 | removed | 17 |
| work.advertising | Charismatic | 10 | removed | 13 |
| work.advertising | Charming | 10 | removed | 9 |
| work.advertising | Exhibitionist | 15 | 5 | 8 |
| work.advertising | Idol | 20 | 10 | 12 |
| work.advertising | Porn Star | 20 | 15 | 10 |
| work.advertising | Princess | 5 | removed | 11 |
| work.advertising | Queen | 10 | removed | 15 |
| work.advertising | Shape Shifter | 20 | 5 | 16 |
| work.advertising | Singer | 10 | removed | 10 |
| work.barmaid | Charismatic | 15 | 5 | 10 |
| work.barmaid | Charming | 15 | 5 | 11 |
| work.barmaid | Cute | 5 | removed | 9 |
| work.barmaid | Sexy Air | 5 | removed | 9 |
| work.beastcare | Farmer | 30 | 20 | 11 |
| work.beastcare | Powerful Magic | 35 | 30 | 4 |
| work.cleaning | Fleet of Foot | 2 | removed | 10 |
| work.cleaning | Handyman | 5 | removed | 10 |
| work.cleaning | Maid | 20 | 10 | 10 |
| work.communityservice | Charismatic | 20 | 5 | 15 |
| work.communityservice | Charming | 15 | 5 | 10 |
| work.customerservice | Charismatic | 20 | 5 | 16 |
| work.customerservice | Charming | 10 | removed | 11 |
| work.customerservice | Cool Person | 5 | removed | 8 |
| work.halldealer | Agile | 10 | removed | 10 |
| work.hallentertainer | Charismatic | 15 | removed | 17 |
| work.hallentertainer | Charming | 15 | 5 | 11 |
| work.hallentertainer | Exhibitionist | 5 | removed | 13 |
| work.hallentertainer | Singer | 10 | removed | 19 |
| work.hallxxx | Exhibitionist | 10 | removed | 10 |
| work.hallxxx | Great Figure | 10 | removed | 10 |
| work.masseuse | Charismatic | 15 | 5 | 10 |
| work.peepshow | Charismatic | 15 | 5 | 12 |
| work.peepshow | Charming | 10 | removed | 8 |
| work.peepshow | Cute | 5 | removed | 8 |
| work.peepshow | Great Figure | 5 | removed | 16 |
| work.peepshow | Sexy Air | 10 | removed | 10 |
| work.pornstar | Charming | 5 | removed | 8 |
| work.pornstar | Fake Orgasm Expert | 10 | removed | 11 |
| work.pornstar | Great Figure | 15 | 5 | 13 |
| work.pornstar | Porn Star | 40 | 30 | 7 |
| work.pornstar | Sexy Air | 10 | removed | 8 |
| work.pornstar | Shape Shifter | 5 | removed | 30 |
| work.sleazywaitress | Charismatic | 10 | removed | 17 |
| work.sleazywaitress | Charming | 15 | 5 | 11 |
| work.sleazywaitress | Cute | 5 | removed | 9 |
| work.sleazywaitress | Great Figure | 5 | removed | 11 |
| work.sleazywaitress | Sexy Air | 10 | removed | 9 |
| work.stripper | Charismatic | 10 | removed | 9 |
| work.stripper | Great Figure | 5 | removed | 17 |
| work.stripper | Long Legs | 10 | removed | 9 |
| work.stripper | Sexy Air | 10 | removed | 10 |
| Baker | Psychic | 10 | removed | reading minds does not help with this work |
| BarCook | Psychic | 10 | removed | reading minds does not help with this work |
| Brewer | Psychic | 10 | removed | reading minds does not help with this work |
| Butcher | Psychic | 10 | removed | reading minds does not help with this work |
| FarmCatacombRancher | Psychic | 10 | removed | reading minds does not help with this work |
| FarmMilker | Psychic | 10 | removed | reading minds does not help with this work |
| FarmRancher | Psychic | 10 | removed | reading minds does not help with this work |
| FarmShepherd | Psychic | 10 | removed | reading minds does not help with this work |
| Farmer | Psychic | 10 | removed | reading minds does not help with this work |
| Gardener | Psychic | 10 | removed | reading minds does not help with this work |
| HouseCook | Psychic | 10 | removed | reading minds does not help with this work |
| work.cleaning | Psychic | 2 | removed | reading minds does not help with cleaning |
| ClinicDoctor | Psychic | 20 | 10 | kept smaller |
| FilmBondage | Mind Fucked | 25 | 15 | a broken or defiant mind is not a performance; capped at 15 |
| FilmBondage | Broken Will | 20 | 15 | a broken or defiant mind is not a performance; capped at 15 |
| FilmBuk | Mind Fucked | 30 | 15 | a broken or defiant mind is not a performance; capped at 15 |
| FilmBuk | Broken Will | 30 | 15 | a broken or defiant mind is not a performance; capped at 15 |
| FilmBuk | Dependent | 25 | 15 | a broken or defiant mind is not a performance; capped at 15 |
| FilmFaceFuck | Mind Fucked | 30 | 15 | a broken or defiant mind is not a performance; capped at 15 |
| FilmOral | Mind Fucked | 25 | 15 | a broken or defiant mind is not a performance; capped at 15 |
| FilmPublicBDSM | Mind Fucked | 30 | 15 | a broken or defiant mind is not a performance; capped at 15 |
| FilmPublicBDSM | Broken Will | 20 | 15 | a broken or defiant mind is not a performance; capped at 15 |
| FilmBuk | Iron Will | 30 | 15 | a broken or defiant mind is not a performance; capped at 15 |
| FilmBeast | Iron Will | 30 | 15 | a broken or defiant mind is not a performance; capped at 15 |

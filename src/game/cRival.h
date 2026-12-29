/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders 
 * who meet on http://pinkpetal.org     // old site: http://pinkpetal .co.cc
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#ifndef __CRIVAL_H
#define __CRIVAL_H

#include <string>
#include "Constants.h"
#include "cNameList.h"
#include "cEvents.h"
#include "Establishment.h"
#include "Districts.h"
#include "RivalDiplomacy.h"
#include "HouseBets.h"
#include "character/cGirlPool.h"
#include <array>
#include <cstdint>
#include <vector>
#include <memory>
#include <functional>

namespace tinyxml2 {
    class XMLElement;
}
class sGirl;
class cBuilding;

/// Stage 3a: what the player is to a rival. Stage 3c: a war ends in a truce, and a rival in trouble may become the
/// player's tributary (see RivalDiplomacy.h).
enum class ERivalRelation {
    NEUTRAL,
    WAR,
    TRUCE,          ///< for TRUCE_WEEKS weeks neither side attacks the other
    TRIBUTARY,      ///< pays the player a share of its income, and neither side attacks the other
    ALLIED          ///< fights the player's enemy with him, and neither side attacks the other
};

/*!
 * \brief A rival: a brothel on the map and what its owner has to defend it.
 * \details Stage 3a: a rival has exactly one brothel, on a lot of the brothel street, and whoever takes the brothel
 * beats the rival: by force once the rival has no gangs left, or by buying it while the rival is in trouble (see
 * Takeover.h). The rest (gangs, gold, girls, businesses) is the rival's strength. Stage 5b: its girls are real girls
 * (RivalGirls.h); they earn its income and the player gets them with the house.
 */
class cRival
{
public:
    bool is_defeated() const;
    bool at_war() const { return m_Relation == ERivalRelation::WAR; }
    /// Stage 3c: under a truce or a tributary: neither side attacks the other.
    bool at_peace_by_word() const {
        return m_Relation == ERivalRelation::TRUCE || m_Relation == ERivalRelation::TRIBUTARY ||
               m_Relation == ERivalRelation::ALLIED;
    }
    /// Stage 3c: the district of the rival's brothel.
    districts::EDistrict home() const { return districts::home_of(m_Lot); }
    bool is(diplomacy::ECharacter character) const { return m_Character == character; }
    /// How many girls the rival's brothel holds: one a room.
    int max_girls() const { return m_Rooms; }
    /// Stage 5b: how many girls it has.
    int num_girls() const { return static_cast<int>(m_Girls.num()); }
    /// The rival's weekly costs: gangs (more at war), the rooms of its girls and bribes (without the tax).
    int weekly_upkeep() const;
    /// Stage 3a: a rival with less gold than this many weeks of upkeep is in trouble, and sells its brothel.
    static constexpr int TROUBLE_WEEKS = 4;
    /// Stage 3a: below this gold the rival is in trouble: TROUBLE_WEEKS weeks of its upkeep in peace. The war wages
    /// do not count, so that a war bleeds the rival week by week rather than putting it in trouble at once.
    int trouble_line() const;
    /// Stage 5b: the same with a house of this class (the rooms of its girls cost more in a better one).
    int trouble_line_as(establishment::EClass c) const;
    /// What a gang of the rival costs a week, and at war (the war wage).
    static constexpr int GANG_WAGE = 90;
    static constexpr int WAR_WAGE = 135;
    /// It hires no more gangs than this.
    static constexpr int MAX_GANGS = 8;
    /// Stage 6c: at war, the rival hires a gang only if its gold pays the war wages of all its gangs, the new one
    /// included, for this many weeks; for a gang of its garrison (takeover::GARRISON) TROUBLE_WEEKS are enough. Before,
    /// a dive hired up to 8 gangs at war and went broke within 15 weeks. The length of a war is steep in it: with 12
    /// the weakest rival falls in week 37 (16 runs); while tuning, with 10 it fell in week 26 and with 16 in week 49.
    static constexpr int WAR_BUDGET_WEEKS = 12;
    /// Whether the rival can hire one more gang now: it has the wage, and at war the budget above.
    bool can_hire_gang() const;

    // variables
    std::string m_Name;
    std::string m_BrothelName;          ///< stage 3a: the name of the brothel, shown on the map
    std::string m_Lot;                  ///< stage 3a: the lot of the brothel on the map, e.g. "brothel_3"
    establishment::EClass m_Class = establishment::EClass::DIVE;
    int m_Rooms = 25;
    int m_Power = 0;                    ///< how strong the rival's fighters are (`J` added); see cRivalManager::Update
    int m_NumGangs = 3;
    cGirlPool m_Girls;                  ///< stage 5b: its girls (RivalGirls.h); they were only a number before
    int m_GirlsToCreate = 0;            ///< stage 5b: an older save had this many; they are made after loading
    int m_Gold = 5000;
    districts::Counts m_Businesses{};   ///< stage 3c: the businesses the rival extorts, by district
    /// All the businesses the rival extorts.
    int businesses() const { return districts::total(m_Businesses); }
    int m_BribeRate = 0;
    int m_Influence = 0;    // based on the bribe rate this is the percentage of influence you have
    ERivalRelation m_Relation = ERivalRelation::NEUTRAL;
    // stage 3c: diplomacy
    diplomacy::ECharacter m_Character = diplomacy::ECharacter::VENGEFUL;
    diplomacy::cAttitude m_Attitude;
    int m_TruceWeeks = 0;               ///< the weeks of the truce left
    int m_WarStartGangs = 0;            ///< the gangs the rival had when the war began
    bool m_OffersTruce = false;         ///< at war: the rival is losing and offers a truce
    int m_GiftWeek = -1;                ///< the week of the player's last gift
    int m_LastIncome = 0;               ///< what the rival earned last week (for the tribute)
    std::string m_AllyAgainst;          ///< allied: the name of the rival it fights with the player
    // stage 5a: the stance of the week, and the player's blows it is decided by (see diplomacy::EStance)
    diplomacy::EStance m_Stance = diplomacy::EStance::EXPANSION;
    int m_LastHitWeek = -1;             ///< the week of the player's last blow; -1 if he never hit it
    int m_HitDistrict = -1;             ///< where it was: a districts::EDistrict, or -1 for nowhere in particular
    std::string m_HitReason;            ///< what it was: "your sabotage", ...
    int m_GangsBeforeHits = 0;          ///< the gangs it had when the player began to hit it; 0 once it forgot
    // stage 5c: girls change hands (Poaching.h)
    bool m_HitGirls = false;            ///< the player's last blow took one of its girls: its revenge takes his slaves
    // the study of 25 December: the player courts one of its free girls (poaching::COURT_WEEKS)
    std::uint64_t m_CourtGirl = 0;      ///< the girl he courts; 0 if none
    int m_CourtWeeks = 0;               ///< the weeks of the courtship that are over
    int m_CourtAsks = 0;                ///< the gold she asked for when he began: she comes for it
    int m_CourtPaid = 0;                ///< what she has of it
    int m_CourtShare = 0;               ///< the share of her earnings he promised to take, in %
    bool m_CourtAnswered = false;       ///< the rival left her more of her earnings to keep her
    std::string m_CourtTarget;          ///< the building of his she would come to
    int m_SoldWeek = -1;                ///< the week it last sold the player a girl (poaching::SALE_PAUSE_WEEKS)
    std::uint64_t m_PoachGirl = 0;      ///< the player's girl it made an offer to; she decides at the end of next week
    int m_PoachWeek = -1;               ///< the week of its last offer to a girl of the player
    int m_PoachHouse = 0;               ///< what the player took of that girl's earnings when the offer came
    std::vector<std::uint64_t> m_LostGirls; ///< girls the player took from it; a cautious rival offers to buy them back
    std::vector<std::uint64_t> m_TakenGirls;///< those of them his gangs took by force (poaching::KEPT_CAPTIVE)
    std::vector<int> m_RaidWeeks;           ///< the weeks of his gangs' break-ins of the last poaching::ALARM_WEEKS
    /// The girls it bought back from the player. It asks for a girl once: taken again, she is not asked back (before,
    /// he could take the same girl and sell her back over and over).
    std::vector<std::uint64_t> m_BoughtBack;
    int m_BuybackWeek = -1;                 ///< the week of its last offer to buy one back
    // stage 5d: the church's standing with the rival, in tenths of a point (Church.h), and its last gift to the temple
    int m_ChurchTenths = 0;
    int m_ChurchGiftWeek = -1;              ///< the week of its last gift to the temple
    houses::sBet m_Bet;                     ///< stage 8 of the arena: its bet with the player on a fight (HouseBets.h)
    /// stage 3a: the rival has less gold than trouble_line() (and stays so until it has twice that); it hires and buys
    /// nothing and sells its brothel
    bool m_InTrouble = false;
};

class cRivalManager
{
public:
    cRivalManager();
    ~cRivalManager()
    {
    }

    /// The rivals' week. Stage 3c: what they take from the player comes out of `player`, the player's businesses by
    /// district.
    void Update(districts::Counts& player);
    cRival* GetRandomRival(std::function<bool(const cRival&)> predicate={});
    cRival* GetRandomRivalWithGangs();
    cRival* GetRandomRivalWithBusinesses();
    /// The rival the player's sabotage goes after: the one at war with the player, otherwise the one with the most girls.
    cRival* GetRandomRivalToSabotage();
    auto&   GetRivals() { return m_Rivals; }
    cRival* GetRival(int number);
    tinyxml2::XMLElement& SaveRivalsXML(tinyxml2::XMLElement& elRoot);
    bool LoadRivalsXML(const tinyxml2::XMLElement* pRivalManager);
    /// Stage 3a: a rival with a brothel of this class on this lot. The businesses are taken from the free ones.
    cRival& CreateRival(establishment::EClass c, const std::string& lot, int gold, int gangs, int girls, int businesses);
    /// Stage 3a: the rivals of a new game: two dives, a townhouse and a noble salon. Stage 6b: each on the lot of its
    /// class (starting_lot), if the lot is free.
    void CreateStartingRivals();
    void RemoveRival(cRival* rival);
    /// A new rival on a free lot of the brothel street; false if there is none.
    bool CreateRandomRival();
    void check_rivals();        // `J` moved from cBrothel
    void peace_breaks_out();    // `J` moved from cBrothel
    /// Stage 5d: the news of the week in which the last rival falls.
    static std::string victory_text();

    /// Stage 3a: the lots of the brothel street that neither the player nor a rival takes.
    std::vector<std::string> free_lots() const;
    /// Stage 3a: the rival whose brothel stands on this lot.
    cRival* rival_on(const std::string& lot) const;
    /// Stage 3a: the rival at war with the player, if any.
    cRival* enemy() const;
    /// Stage 3a: war with this rival: the player's gangs go after it, and its gangs after the player. Stage 3c: one war
    /// at a time (see why_not_war); a war on a rival under a truce or a tributary breaks the player's word.
    void declare_war(cRival& rival);
    /// Why the player cannot declare war on the rival now; empty if he can.
    std::string why_not_war(const cRival& rival) const;
    /// Ends every war without a truce: for the tests and the cheats.
    void make_peace();

    // --- stage 3c: diplomacy (RivalDiplomacy.h) ---
    /// The player's extortion took businesses of the rival in the district.
    void player_took(cRival& rival, districts::EDistrict district);
    /// The player's sabotage hit the rival; `at_home` if it destroyed businesses in the rival's home district.
    void player_sabotaged(cRival& rival, bool at_home);
    /// What the rival asks to end the war: four weeks of its war wages, by its character.
    int ransom(const cRival& rival) const;
    /// The player pays the ransom: a truce.
    std::string why_not_ransom(const cRival& rival) const;
    void pay_ransom(cRival& rival);
    /// The player accepts the truce that the losing rival offers, with a third of its businesses.
    std::string why_not_accept_truce(const cRival& rival) const;
    /// Returns the businesses the player gets.
    int accept_truce(cRival& rival);
    /// A truce that costs nobody anything: his envoy asked for it, or you invited him to dinner (Audience.h, Feasts.h).
    void truce(cRival& rival) { start_truce(rival); }
    /// A gift of GIFT_GOLD gold: the attitude rises.
    std::string why_not_gift(const cRival& rival) const;
    void send_gift(cRival& rival);
    /// A rival in trouble becomes the player's tributary.
    std::string why_not_tributary(const cRival& rival) const;
    void take_as_tributary(cRival& rival);
    /// A favourable rival joins the player against his enemy for a war chest (WAR_CHEST_WEEKS of its war wages).
    int war_chest(const cRival& ally) const;
    std::string why_not_alliance(const cRival& ally) const;
    void make_alliance(cRival& ally);
    /// The rivals of a new game: the class of the brothel of each of the four (a dive, a townhouse, a salon, a dive).
    /// Stage 6b: the class of its lot.
    static establishment::EClass starting_class(int index);
    /// Stage 6b: the lot of each of the four, in its own district: the Harbour, the Market, Upper Town, Lower Town.
    static std::string starting_lot(int index);
    /// Stage 6b: what the new game screen calls its house: "Harbour Dive", "Townhouse", "Noble Salon",
    /// "Lower Town Dive".
    static std::string starting_house(int index);
    /// The rivals of a new game: the characters the player picked for the four (nullptr for chance).
    void starting_character(int index, const diplomacy::ECharacter* character);
    const diplomacy::ECharacter* starting_character(int index) const;
    /// The difficulty of the picks: see diplomacy::difficulty.
    diplomacy::EDifficulty starting_difficulty() const;
    /// Whether no rival deals with the player because he broke his word, and for how many more weeks.
    int no_deals_weeks() const;
    /// Whether the player's gangs leave the rival alone: under a truce or a tributary.
    static bool spared(const cRival& rival) { return rival.at_peace_by_word(); }

    // --- stage 5a: the stance of the week (diplomacy::EStance) ---
    /// The stance that the rival takes in this week, by the player's blows, its gangs and its character.
    static diplomacy::EStance choose_stance(const cRival& rival, int week);
    /// How many of the rival's gangs go for the player this week: in revenge 1, at war 2 (at most all it has).
    static int revenge_gangs(const cRival& rival);
    /// Stage 6c: the districts where the rival's enemies live, marked 1 (Martin, 22 December: a rival goes for its home
    /// first, then for the districts of those it is hostile with). The player's, the districts of his brothels, if the
    /// rival is at war with him, out for revenge on him or hostile to him; for the player's ally the home of the rival
    /// it fights with him, and for that rival the ally's home.
    districts::Counts enemy_districts(const cRival& rival) const;
    /// What the rival takes revenge for: "the war", "your sabotage", ...
    static std::string revenge_reason(const cRival& rival);
    /// Whether the rival leaves the player alone: the first weeks (stage 2c), unless he is at war or the rival takes
    /// revenge for his blows.
    bool player_safe_from(const cRival& rival) const {
        return player_safe() && rival.m_Stance != diplomacy::EStance::REVENGE;
    }
    // --- stage 5b: the rivals' girls (RivalGirls.h) ---
    /// The rival takes the girl into its house; until the end of its week it may hold more than its rooms.
    void give_girl(cRival& rival, std::shared_ptr<sGirl> girl);
    /// Up to `count` random girls leave the rival (they ran, were scared off, ...); a unique girl goes back to the
    /// town. Returns how many left.
    int lose_girls(cRival& rival, int count);
    /// Its weakest girl leaves.
    void lose_weakest(cRival& rival);
    /// Sells its weakest slave at the slave market: the rival gets her sale price, the player can buy her. With
    /// `only_if_needed`, only if its gold is below its reserve. Returns the price, or -1 if it sold none.
    int sell_weakest(cRival& rival, bool only_if_needed);
    /// All its girls leave it (it is gone); a unique girl goes back to the town.
    void release_girls(cRival& rival);
    /// `count` new random girls, as good as the class of the house asks for; SLAVE_PERCENT of them slaves. Without a
    /// game they are made when there is one (m_GirlsToCreate, after_load).
    void add_new_girls(cRival& rival, int count);
    /// What the rival could bid for a girl at an auction without getting into trouble; 0 if it does not buy now or its
    /// house is full.
    int can_spend_on(const cRival& rival, const sGirl& girl) const;
    /// A girl leaves the slave market unsold. The rival with whom she earns the most buys her at the market price, if
    /// she pays it back in PAYBACK_WEEKS, it keeps its reserve and it has a room (or a slave who earns a quarter less,
    /// whom it sells: she goes to `sold`, for the market). Returns the rival, or nullptr if none buys her (then `girl`
    /// is left as it was).
    /// The town prison sells the same way, at `percent` of the market price (Prison.h); `where` is for the news.
    cRival* buy_from_market(std::shared_ptr<sGirl>& girl, std::vector<std::shared_ptr<sGirl>>& sold, int percent = 100,
                            const std::string& where = "at the slave market");

    // --- stage 5c: girls change hands (Poaching.h) ---
    /// Why the player cannot buy the rival's slave for `target` now; empty if he can.
    std::string why_not_buy_girl(const cRival& rival, sGirl& girl, const cBuilding* target) const;
    /// The player buys the slave at poaching::sale_price; she moves to `target`. Returns the message for the player.
    std::string buy_girl(cRival& rival, sGirl& girl, cBuilding& target);
    /// A bet of the houses (HouseBets.h) is over: the slave of the rival is the player's now, or his is the rival's.
    void win_girl(cRival& rival, sGirl& girl, cBuilding& target);
    void lose_girl(cRival& rival, sGirl& girl);
    // --- the study of 25 December: the player courts a free girl (before: one offer, and the dice) ---
    /// The girl of the rival whom the player courts, or nullptr; and the weeks until she decides.
    sGirl* courted(const cRival& rival) const;
    int court_weeks_left(const cRival& rival) const;
    /// Why the player cannot begin to court the rival's free girl, to work in `target`; empty if he can.
    std::string why_not_court(const cRival& rival, const sGirl& girl, const cBuilding* target) const;
    /// The gold she asks to come to the player at the end of a courtship, with the share of her earnings that he
    /// takes of a free girl now: her happiness by then and the rival's answer for the pride of its house are
    /// counted in. Of the girl he courts: what she asked when he began, which holds to the end.
    int court_asks(const cRival& rival, sGirl& girl) const;
    /// The player begins to court her: he gives her what she asks in poaching::COURT_WEEKS weekly gifts from the end
    /// of this week, and promises her the share of her earnings that he takes of a free girl now. One girl of a
    /// rival at a time. Returns the message.
    std::string court(cRival& rival, sGirl& girl, cBuilding& target);
    /// He gives her up: his gifts are lost, and after the first week the rival holds it against him.
    std::string give_up_courting(cRival& rival);
    /// The state of a courtship, or what she asks, for the screen of the rival's girls.
    std::string court_text(const cRival& rival, sGirl& girl) const;
    /// The player's gang breaks into the rival's house (MISS_CAPTURE_RIVAL_GIRL): the house is on its guard for
    /// poaching::ALARM_WEEKS, whether the gang wins or not. Call it after counting the guards of this break-in.
    void break_in(cRival& rival);
    /// The player's gang took the girl from the rival (MISS_CAPTURE_RIVAL_GIRL): a blow it avenges.
    std::shared_ptr<sGirl> girl_captured(cRival& rival, sGirl& girl);
    /// The player got the rival's girl out of the town prison (Prison.h) and keeps her: a blow it avenges, like a girl
    /// he lured away. `by_force` if the guard and the judge did it for him. She must not be with the rival any more.
    void lost_in_prison(cRival& rival, const sGirl& girl, int points, const std::string& reason, bool by_force);
    /// Stage 5a: the player hit the rival (in a district, or -1): it may take revenge.
    void player_hit(cRival& rival, int district, const std::string& reason);
    /// The rival with this name, or nullptr.
    cRival* rival_named(const std::string& name) const;
    /// News for the rivals' report of the week that is being processed; it comes before their week.
    void add_news(std::string text) { m_MarketNews.push_back(std::move(text)); }
    /// Whether the rival bought this girl back from the player before: it will not ask for her a second time.
    bool bought_back(const cRival& rival, const sGirl& girl) const;
    /// Whether a cautious rival waits for the player's answer to its offer to buy back a girl.
    bool buyback_pending() const { return m_BuybackGirl != 0; }
    /// The offer, for the dialog.
    std::string buyback_text() const;
    /// The player's answer: she goes back for the gold, or not. Returns what happened.
    std::string buyback_answer(bool sell);

    /// How much the rival's gangs want the player, against 2 for another rival: 0 if they leave him alone.
    int player_weight(const cRival& rival) const;
    /// The same for a player with this many gangs, without the protection of the first weeks.
    static int player_weight(const cRival& rival, int player_gangs);
    /// The player's businesses that the rival's gangs can reach: in the districts where both hold some, at war and
    /// for a vengeful rival from hostile on all of them.
    districts::Counts reachable(const cRival& rival, const districts::Counts& player) const;
    /// Stage 3a: after loading a converted save, the new rivals move into the free lots.
    void after_load();

    int GetNumBusinesses();
    int GetNumRivals()                { return m_Rivals.size(); }
    int GetNumRivalGangs();
    bool NameExists(const std::string& name);
    /// Whether the rivals leave the player alone: the first weeks (stage 2c), unless the player is at war.
    bool player_safe() const          { return m_PlayerSafe && enemy() == nullptr; }
    cRival* get_influential_rival();
    std::string rivals_plunder_pc_gold(cRival* rival);

    const cEvents& GetEvents() const { return m_Events; }
    void AddMessage(std::string message, EEventType event_type = EEventType::EVENT_RIVAL);
private:
    std::vector<std::unique_ptr<cRival>> m_Rivals;
    bool m_PlayerSafe;
    int m_FirstGangWeek = -1;   ///< stage 2c: the week of the player's first gang, for the rivals' protection
    bool m_NewRivals = false;   ///< stage 3a: a converted save wants new rivals (see after_load)
    int m_NoDealsUntil = -1;    ///< stage 3c: the player broke his word; no rival deals with him until this week
    /// stage 3c: the characters the player picked for the rivals of a new game; -1 for chance
    std::array<int, diplomacy::STARTING_RIVALS> m_StartCharacters{-1, -1, -1, -1};
    std::string m_BrokenWith;   ///< ... to this rival
    /// stage 5b: what the rivals bought and sold at the slave market; it comes before their week, which reports it
    std::vector<std::string> m_MarketNews;

    /// Stage 3c: whom a rival's gang goes for: a rival's index, or m_Rivals.size() for the player.
    int pick_target(const cRival& rival) const;
    /// Stage 3c: the rival's week of diplomacy: the truce, the tribute, a losing war and the attitude.
    void diplomacy_week(cRival& rival);
    void start_truce(cRival& rival);
    /// Stage 3c: the ally's week: its gangs against the enemy, and the end of the alliance.
    void ally_week(cRival& ally);
    /// Stage 3c: the alliances against this rival end (a truce with it).
    void end_alliances_against(const cRival& enemy);
    /// Stage 5a: the rival's stance of this week, and a message when it changes.
    void stance_week(cRival& rival);
    /// Stage 5c: the girl leaves the rival for the player; it remembers her (m_LostGirls).
    std::shared_ptr<sGirl> lose_to_player(cRival& rival, sGirl& girl, bool remember);
    /// It remembers that the player has her, unless it paid for her once already.
    void remember_lost(cRival& rival, const sGirl& girl);
    /// Stage 5c: the rival's offer to the player's best unhappy free girl, and her answer a week later.
    void poach_week(cRival& rival);
    /// The week of the player's courtship of one of its girls: his gift, the rival's answer, and at the end her
    /// decision.
    void court_week(cRival& rival);
    /// Stage 5c: a cautious rival offers to buy back a girl it lost to the player.
    void buyback_week(cRival& rival);
    /// Stage 5c: a gang of the rival out for revenge for its girls comes for one of the player's slaves; false if he
    /// has none. `revenge_for` starts the message.
    bool take_player_slave(cRival& rival, const std::string& revenge_for);
    /// Stage 5c: the buyback that waits for the player's answer
    std::string m_BuybackRival;
    std::uint64_t m_BuybackGirl = 0;
    int m_BuybackPrice = 0;
    cDoubleNameList names;

    cEvents m_Events;

    std::string new_brothel_name() const;
};

#endif

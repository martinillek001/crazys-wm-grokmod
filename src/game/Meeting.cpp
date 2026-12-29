/*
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

#include "Meeting.h"

#include <tinyxml2.h>
#include "CLog.h"
#include "IGame.h"
#include "cGirls.h"
#include "events.h"
#include "League.h"
#include "scripting.h"
#include "xml/util.h"
#include "character/sGirl.h"

namespace meeting {

cStranger::cStranger(std::shared_ptr<sGirl> girl) : m_Girl(std::move(girl)) {
    if (!m_Girl->IsUnique()) return;
    m_Before = std::make_shared<tinyxml2::XMLDocument>();
    auto* root = m_Before->NewElement("Before");
    m_Before->InsertEndChild(root);
    m_Girl->SaveGirlXML(*root);
}

void cStranger::goes_away() const {
    if (!m_Before) return;      // there are many more like her
    auto same = std::make_shared<sGirl>(false);
    if (!same->LoadGirlXML(m_Before->RootElement()->FirstChildElement("Girl"))) same = m_Girl;
    for (STATS feeling : {STAT_PCLOVE, STAT_PCFEAR}) same->set_stat(feeling, m_Girl->get_base_stat(feeling));
    g_LogFile.info("girls", same->FullName(), " stays in town");
    g_Game->girl_pool().GiveGirl(std::move(same));
}

void run(const std::shared_ptr<sGirl>& girl, const std::string& event) {
    const cStranger stranger(girl);
    // she is in the pool during the talk, too: whoever hires her takes her out of it, and if the script breaks off, she
    // is not lost
    g_Game->girl_pool().GiveGirl(girl);
    auto script = girl->TriggerEvent(event);
    if (!script) return;
    const bool tryouts = event == events::GIRL_MEET_ARENA;
    script->SetDoneCallback([stranger, tryouts](const scripting::sScriptValue&) {
        if (!g_Game || !g_Game->girl_pool().TakeGirl(&stranger.girl())) return;
        stranger.goes_away();
        // she wanted to fight, so she tries it on her own
        if (tryouts) g_Game->league().add_candidate(stranger.girl());
    });
}

}

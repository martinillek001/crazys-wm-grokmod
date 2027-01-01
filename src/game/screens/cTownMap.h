/*
 * Copyright 2026, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
 * who meet on http://pinkpetal.org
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

#ifndef WM_CTOWNMAP_H
#define WM_CTOWNMAP_H

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "interface/KeyPress.h"
#include <SDL3/SDL_rect.h>
#include "interface/cFont.h"
#include "interface/cSurface.h"
#include "interface/sColor.h"

struct sTooltipContent;
class cTownLife;
struct sTownWeather;

// ---------------------------------------------------------------------------------------------------------------------
//  The layout of the map: where the buildings stand (Resources/Themes/<theme>/TownMap/town_map.xml)
// ---------------------------------------------------------------------------------------------------------------------

/// What kind of place a lot is: a brothel slot, another building that can be bought, the player's house, or a place
/// of the town that only opens a screen. Stage 3c: or a district, which has no building; stage 6b: its outline is
/// the polygon, a click anywhere in it that is not on a building opens its card, and its name stands at (x, y).
enum class ETownLotKind { BROTHEL, OWNABLE, HOME, SERVICE, DISTRICT };

/// One look of a building that has several: a brothel looks like its class. Its images are sprite_<lot>_<look>.png and
/// the auras aura_owned_<lot>_<look>.png and aura_free_<lot>_<look>.png.
struct sTownLook {
    float anchor_x = 0;
    float anchor_y = 0;
    float height = 0;
};

/// A building on the map, or a district. Coordinates are map pixels at zoom 1.
struct sTownLot {
    std::string name;               ///< e.g. "golden_rose", "brothel_2", "bank"
    ETownLotKind kind = ETownLotKind::SERVICE;
    float x = 0;                    ///< the centre of the plot, where the sprite's anchor goes
    float y = 0;
    float sort_y = 0;               ///< lots are drawn from the smallest sort_y up
    float anchor_x = 0;             ///< the point of the sprite that sits on (x, y)
    float anchor_y = 0;
    float height = 0;               ///< how far the building rises above (x, y)
    bool aura = false;              ///< whether there are ownership auras for it
    std::vector<SDL_FPoint> polygon;    ///< the corners of the plot; of a district, its outline
    std::vector<sTownLook> looks;   ///< empty for a building with one look; the anchor and height are then of the shown one
};

/// Stage 6b: a house or a tree that stands in front of a lot, so that it cannot be part of the background. It is drawn
/// among the buildings by sort_y, never clickable, never highlighted.
struct sTownDecor {
    std::string sprite;             ///< decor_<sprite>.png
    float x = 0;                    ///< where the sprite's anchor goes
    float y = 0;
    float anchor_x = 0;             ///< in the sprite, before the scale
    float anchor_y = 0;
    float scale = 1;
    float sort_y = 0;
};

struct sTownMapLayout {
    int width = 0;
    int height = 0;
    int tile_size = 1024;
    int rows = 0;                   ///< the tiles at zoom 1
    int cols = 0;
    int half_rows = 0;              ///< stage 6b: the tiles of the half size picture
    int half_cols = 0;
    std::vector<sTownLot> lots;     ///< in drawing order; the districts among them
    std::vector<sTownDecor> decor;  ///< in drawing order

    /// The index of the lot with this name, or -1.
    int index_of(const std::string& name) const;
    /// The box around all buildings, roofs included.
    SDL_FRect town_box() const;
};

/// Reads the layout from an XML file. Throws std::runtime_error if it cannot.
sTownMapLayout load_town_map_layout(const std::string& file);

bool point_in_polygon(const std::vector<SDL_FPoint>& polygon, float x, float y);
/// Whether a map point is on the lot: on its plot, or on the building that stands on it.
bool lot_contains(const sTownLot& lot, float x, float y);

// ---------------------------------------------------------------------------------------------------------------------
//  The camera
// ---------------------------------------------------------------------------------------------------------------------

/*!
 * \brief Which part of the map is shown, and how large.
 * \details The zoom is the number of screen pixels per map pixel. The camera shows nothing beyond the edge of the map,
 * except at the smallest zoom, which shows the whole map (stage 6b) and centres it in the viewport. A zoom can be
 * animated: Update moves it towards the target, keeping the map point under the mouse in place.
 */
class cTownCamera {
public:
    static constexpr float ZOOM_STEP = 1.25f;
    static constexpr std::uint32_t ZOOM_TIME = 180;     ///< milliseconds for a smooth zoom

    void SetViewport(const SDL_Rect& viewport);
    void SetWorld(float width, float height);
    /// The largest zoom, and the smallest one beside the zoom at which the whole map fits the viewport.
    void SetZoomLimits(float min_zoom, float max_zoom);

    const SDL_Rect& viewport() const { return m_Viewport; }
    float zoom() const { return m_Zoom; }
    /// Where an animated zoom ends.
    float target_zoom() const { return m_Animating ? m_ToZoom : m_Zoom; }
    float min_zoom() const;
    float max_zoom() const { return m_MaxZoom; }
    /// The map point at the top left of the viewport.
    float left() const { return m_Left; }
    float top() const { return m_Top; }

    SDL_FPoint ToScreen(float x, float y) const;
    SDL_FPoint ToMap(float x, float y) const;

    /// Moves the map by (dx, dy) screen pixels, the way it follows the mouse when it is dragged.
    void PanBy(float dx, float dy);
    void CenterOn(float x, float y);
    /// The largest zoom (within the limits) that shows the whole box, centred on it.
    void Fit(const SDL_FRect& box);
    /// Zooms to `zoom` (within the limits); the map point under the screen point (sx, sy) stays there. Animated if
    /// `duration` is not 0.
    void ZoomAt(float zoom, float sx, float sy, std::uint32_t now, std::uint32_t duration = 0);
    /// Zooms in (steps > 0) or out by ZOOM_STEP per step from the current target.
    void Step(int steps, float sx, float sy, std::uint32_t now, std::uint32_t duration = ZOOM_TIME);
    /// Moves an animated zoom on. Returns true while it is running.
    bool Update(std::uint32_t now);
    bool animating() const { return m_Animating; }

private:
    void clamp();
    void set_zoom_keeping(float zoom, float sx, float sy, float mx, float my);

    SDL_Rect m_Viewport{0, 0, 0, 0};
    float m_WorldW = 1;
    float m_WorldH = 1;
    float m_MinZoom = 0.5f;
    float m_MaxZoom = 1.0f;
    float m_Zoom = 1.0f;
    float m_Left = 0;
    float m_Top = 0;

    bool m_Animating = false;
    float m_FromZoom = 1;
    float m_ToZoom = 1;
    float m_AnchorSX = 0;
    float m_AnchorSY = 0;
    float m_AnchorMX = 0;
    float m_AnchorMY = 0;
    std::uint32_t m_Start = 0;
    std::uint32_t m_Duration = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
//  What the map shows about each lot. The town screen fills it in from the game; the map only shows it.
// ---------------------------------------------------------------------------------------------------------------------

enum class ETownLotState {
    HIDDEN,         ///< e.g. a brothel slot that only appears once the previous brothel is bought
    OWNED,          ///< the player's building (or house)
    FOR_SALE,       ///< can be bought now
    LOCKED,         ///< for sale, but the player lacks the gold or the businesses
    SERVICE,        ///< a place of the town, such as the bank
    RIVAL           ///< stage 3a: the brothel of a rival (one in trouble is FOR_SALE or LOCKED)
};

/// Status badges above a building, most severe first.
enum class ETownBadge { CRITICAL, LOSS, FILTH, SECURITY_LOW, WALK };

/// The kit image of a badge, e.g. "badge_critical".
const char* town_badge_image(ETownBadge badge);
/// What a badge means, for the card.
const char* town_badge_text(ETownBadge badge);

struct sTownFact {
    std::string label;
    std::string value;
    sColor color{0xF2, 0xEC, 0xE4};
};

struct sTownLotAction {
    int id = 0;                     ///< passed back to the screen
    std::string label;
    std::string key;                ///< the key that does it while the card is open, e.g. "Enter" or "2"
    SDL_Keycode keycode = SDLK_UNKNOWN;
    bool enabled = true;
    bool careful = false;           ///< Enter alone does not do it (a war)
};

/// What the map can show over the player's buildings instead of only their names (key V). Stage 6b: or who holds each
/// district, as a tint of the district.
enum class ETownOverlay { NAMES, PROFIT, FILTH, SECURITY, GIRLS, DISTRICTS };
constexpr int TOWN_OVERLAY_COUNT = 6;

/// Stage 6b: one colour of the key of the Districts overlay, e.g. gold for "You".
struct sTownKeyEntry {
    sColor color;
    std::string label;
};

/// The numbers of one of the player's buildings, for the overlays.
struct sTownLotStats {
    bool known = false;             ///< false for buildings that are not the player's
    long profit = 0;                ///< last week
    int filth = 0;
    bool filth_high = false;
    int security = 0;
    bool security_low = false;
    int girls = 0;
    int rooms = 0;
};

struct sTownLotInfo {
    ETownLotState state = ETownLotState::HIDDEN;
    std::string icon;               ///< kit icon, e.g. "b-brothel"
    int look = 0;                   ///< which of the lot's looks to show: the class of a brothel
    std::string medallion;          ///< the middle part of the medallion images, e.g. "brothel"
    std::string title;              ///< the name on the plate and the card
    std::string type;               ///< e.g. "Brothel"
    std::string status;             ///< e.g. "Your active building", "For sale"
    std::string description;
    std::vector<sTownFact> facts;
    /// stage 5b: a short list under the facts, one line each (the name left, the value right), e.g. a rival's best
    /// girls; with its title
    std::string list_title;
    std::vector<sTownFact> list;
    /// A short text with a title, e.g. "What it gives the others".
    struct sNote { std::string title, text; };
    std::vector<sNote> notes;
    std::string price;              ///< for sale: the price, e.g. "10,000"
    std::string lock_text;          ///< locked: the short reason on the map, e.g. "Needs 18 more businesses"; stage 3c,
                                    ///< a district: who holds it, under its name
    std::string requirement;        ///< locked: the whole reason, for the card
    std::string need;               ///< yours: what the building lacks, in one sentence
    std::vector<sTownLotAction> actions;    ///< the first one is done by Enter and a double click
    std::vector<ETownBadge> badges;
    bool active = false;            ///< the building that the other screens show
    bool marked = false;            ///< stage 3c: a district where the player's gangs extort (a brass flag)
    sColor tint{0x8A, 0x84, 0x94};  ///< stage 6b: a district's colour in the Districts overlay: who holds it
    sTownLotStats stats;
    int order = 0;                  ///< Tab goes through the player's buildings from the smallest order up
};

// ---------------------------------------------------------------------------------------------------------------------
//  The map itself
// ---------------------------------------------------------------------------------------------------------------------

/*!
 * \brief The town as an illustrated map: the buildings, who owns them, and a card with the details of the one that
 * was clicked.
 * \details The map is drawn and handles the mouse and keys itself, below the screen's widgets. The card is drawn
 * above them. All game actions go back to the screen through the action callback, which does what the old building
 * buttons did.
 */
class cTownMap {
public:
    using info_fn = std::function<sTownLotInfo(const sTownLot& lot)>;
    using action_fn = std::function<void(const sTownLot& lot, int action)>;
    using key_fn = std::function<std::vector<sTownKeyEntry>()>;

    /// Below this zoom, buildings get a round medallion instead of a name plate.
    static constexpr float MEDALLION_ZOOM = 0.45f;
    /// From this zoom on, the background tiles at zoom 1 are used instead of the half size picture.
    static constexpr float TILE_ZOOM = 0.55f;
    /// Stage 6b: from this zoom on (up to TILE_ZOOM), the tiles of the half size picture; below it the quarter size.
    static constexpr float HALF_ZOOM = 0.3f;
    /// Stage 6b: the most background tiles kept loaded (more only while more are in view), and the most loaded in a
    /// frame: a 1024 px JPEG tile takes 10 to 20 ms to decode, so one keeps a frame near 60 a second (measured: two
    /// made the slowest frame of a pan 22 ms). The tiles around the view are loaded ahead, and the quarter size
    /// picture shows under one not loaded yet.
    static constexpr int TILE_CACHE = 24;
    static constexpr int TILE_LOADS_PER_FRAME = 1;
    /// Stage 6b: how strongly the Districts overlay tints a district (0-255).
    static constexpr int DISTRICT_TINT_ALPHA = 100;
    /// A press only becomes a drag after the mouse has moved this far (kit pixels).
    static constexpr int DRAG_START = 6;
    static constexpr std::uint32_t DOUBLE_CLICK = 400;
    /// Panning with the keys, in screen pixels per second.
    static constexpr float KEY_PAN_SPEED = 900;

    /// `layout_file` is town_map.xml; the images are next to it.
    explicit cTownMap(std::string layout_file);
    ~cTownMap();

    bool IsLoaded() const { return m_Loaded; }
    const sTownMapLayout& layout() const { return m_Layout; }
    cTownCamera& camera() { return m_Camera; }
    const cTownCamera& camera() const { return m_Camera; }

    void SetCallbacks(info_fn info, action_fn action);
    /// Stage 6b: where Refresh gets the key of the Districts overlay.
    void SetKeyCallback(key_fn key) { m_KeyFn = std::move(key); }
    /// Sets the part of the screen that the map fills. The first time, the camera shows the whole town.
    void SetViewport(const SDL_Rect& viewport);
    /// Asks the screen again what to show for each lot, e.g. after a building was bought.
    void Refresh();
    const sTownLotInfo& info(int lot) const { return m_Infos.at(lot); }

    /// Draws the map into its viewport.
    void Draw(std::uint32_t now);
    /// Draws the card of the selected building. Call it after the widgets of the screen.
    void DrawCard();

    // input; each returns true if the map used it
    bool MouseDown(int x, int y, std::uint32_t now);
    bool MouseUp(int x, int y, std::uint32_t now);
    void MouseMove(int x, int y);
    bool Wheel(int x, int y, bool down, std::uint32_t now);
    bool Key(const sKeyPress& key, std::uint32_t now);
    /// Pans while arrow or WASD keys are held: `dx` and `dy` are -1, 0 or 1.
    void PanHeld(float dx, float dy, float seconds, bool fast);
    /// Whether the card or the map should get the click at (x, y) before the widgets of the screen.
    bool CardContains(int x, int y) const;

    void Select(int lot);
    void CloseCard();
    bool IsCardOpen() const { return m_Selected >= 0; }
    int Selected() const { return m_Selected; }
    int Hovered() const { return m_Hovered; }
    bool IsDragging() const { return m_Dragging; }
    bool IsPressed() const { return m_Pressed; }
    /// For the mouse over a widget of the screen: no building is under it.
    void ClearHover() { m_Hovered = -1; m_HoveredOverlay = -1; }
    /// The key to the colours at the bottom of the map, with the checkbox for the names.
    const SDL_Rect& LegendRect() const { return m_LegendRect; }
    /// Whether the names of the buildings are written next to their icons and medallions. The checkbox in the bar at the
    /// bottom changes it, and then calls the callback, which keeps the choice.
    bool ShowNames() const { return m_ShowNames; }
    void SetShowNames(bool show) { m_ShowNames = show; }
    /// Whether the town lives: day and night, water, smoke and the weather (see cTownLife.h). Off at first.
    void SetLiving(bool living);
    bool IsLiving() const { return m_Life != nullptr; }
    /// The weather follows the date in the game; the time of the day runs on its own.
    void SetDate(int year, int month, int day);
    /// Keeps the light and the weather as they are given; for tests and pictures.
    void FixWeather(const sTownWeather& weather);
    const cTownLife* Life() const { return m_Life.get(); }
    void SetNamesCallback(std::function<void(bool)> changed) { m_NamesFn = std::move(changed); }
    /// The checkbox with its label (for tests).
    const SDL_Rect& NamesRect() const { return m_NamesRect; }
    /// Stage 6b: the key of the Districts overlay: the player, each rival and nobody, with their colours.
    void SetDistrictKey(std::vector<sTownKeyEntry> key) { m_DistrictKey = std::move(key); }
    const std::vector<sTownKeyEntry>& DistrictKey() const { return m_DistrictKey; }
    /// Stage 6b: the background tiles loaded now (zoom 1 and half size); for tests.
    int LoadedTiles() const;
    /// Whether the tile of zoom 1 (half = false) or of the half size picture is loaded; for tests.
    bool TileLoaded(bool half, int row, int col) const;
    /// Shows the lot in the middle of the map.
    void CenterOnLot(int lot);
    /// Opens the card of the player's next (or previous) building and moves the map to it. The first time, that is
    /// the active building. Returns false if the player has no building on the map.
    bool SelectNextOwned(bool backwards = false);

    /// What is shown over the player's buildings.
    ETownOverlay Overlay() const { return m_Overlay; }
    void SetOverlay(ETownOverlay overlay) { m_Overlay = overlay; }
    /// The next overlay (key V), or back to the names (Shift+V).
    void CycleOverlay();
    /// The bar that chooses the overlay, and one of its choices (for tests).
    const SDL_Rect& OverlayBarRect() const { return m_OverlayBar; }
    SDL_Rect OverlayChoiceRect(ETownOverlay overlay) const;
    /// The lot at a screen point; the one in front if several overlap. -1 for none.
    int LotAt(int x, int y) const;
    /// Where the lot's building is on the screen (its sprite).
    SDL_Rect LotScreenRect(int lot) const;
    /// The card on the screen, and its buttons (for tests).
    SDL_Rect CardRect() const;
    SDL_Rect ActionRect(int index) const;
    SDL_Rect CloseRect() const;
    /// The tooltip for the building under the mouse.
    bool TooltipAt(int x, int y, const void*& key, sTooltipContent& content) const;

private:
    struct sImages;
    struct sPiece {
        cSurface surface;
        int x;
        int y;
    };

    void load();
    void layout_card();
    void run_action(int index);
    cSurface& text(const std::string& text, cFont& font, const sColor& color);
    /// Sets the life up once the pictures of the map are there.
    void start_life();
    void draw_background(std::uint32_t now);
    /// Stage 6b: the background tiles of one level (zoom 1 or half size) that are in view.
    void tiles_in_view(bool half, int& r0, int& c0, int& r1, int& c1) const;
    /// Loads some of the tiles in view that are not loaded yet and drops the ones out of view longest; whether every
    /// tile in view is loaded.
    bool load_tiles(bool half);
    void draw_decor(const sTownDecor& decor);
    /// Stage 6b: the districts in the Districts overlay, and the outline of the one under the mouse or selected.
    void draw_district_tints();
    void draw_district_outline(int index, const sColor& color, int alpha);
    void draw_lot(int index, std::uint32_t now);
    void draw_label(int index);
    /// The name of a building for its label: the kind of building while it is for sale. Cut at max_width layout pixels.
    cSurface& name_text(const sTownLotInfo& info, cFont& font, const sColor& color, int max_width);
    /// The name under the medallion of a building, while the map is zoomed out.
    void draw_medallion_name(int index);
    /// Stage 3c: the label of a district on the ground: its name, and who holds it.
    void draw_district_label(int index);
    void draw_legend();
    void draw_overlay_bar();
    /// The number of the current overlay under a building's name; `top` is where the name ends.
    void draw_overlay_value(int index, int cx, int top);
    /// The overlay choice at a screen point, or -1.
    int overlay_at(int x, int y) const;
    void draw_badges(const std::vector<ETownBadge>& badges, int cx, int bottom);
    SDL_Rect sprite_rect(const sTownLot& lot) const;
    cSurface load_image(const std::string& file, bool transparent);
    /// Loads the sprite, its hit mask and the auras of a lot; the suffix names one of its looks.
    void load_lot_images(int index, const std::string& suffix);
    /// Shows one of the looks of a lot; its images are loaded only when it changes.
    void set_look(int index, int look);

    std::string m_LayoutFile;
    std::string m_Directory;
    bool m_Loaded = false;
    bool m_Placed = false;      ///< whether the camera was set up for the first time
    sTownMapLayout m_Layout;
    cTownCamera m_Camera;
    std::unique_ptr<sImages> m_Images;
    std::unique_ptr<cTownLife> m_Life;      ///< empty while the town does not live
    std::array<int, 3> m_Date{0, 0, 0};
    std::uint32_t m_Morning = 0;            ///< when the first day began; 0 before
    std::unique_ptr<sTownWeather> m_FixedWeather;
    std::vector<int> m_Looks;       ///< per lot: the look whose images are loaded, -1 for none yet
    std::vector<sTownLotInfo> m_Infos;
    info_fn m_InfoFn;
    action_fn m_ActionFn;
    key_fn m_KeyFn;

    int m_Hovered = -1;
    int m_Selected = -1;
    int m_MouseX = -1;
    int m_MouseY = -1;

    // mouse buttons
    bool m_Pressed = false;
    bool m_Dragging = false;
    int m_PressX = 0;
    int m_PressY = 0;
    int m_LastX = 0;
    int m_LastY = 0;
    int m_PressedAction = -1;
    bool m_PressedClose = false;
    int m_LastClickLot = -1;
    std::uint32_t m_LastClickTime = 0;

    std::vector<SDL_Rect> m_LabelRects;     ///< where the name plates were drawn, per lot
    SDL_Rect m_LegendRect{0, 0, 0, 0};
    SDL_Rect m_NamesRect{0, 0, 0, 0};
    bool m_ShowNames = true;
    bool m_PressedNames = false;
    std::function<void(bool)> m_NamesFn;
    std::vector<sTownKeyEntry> m_DistrictKey;
    int m_TileLoads = 0;                    ///< tiles loaded in this frame
    bool m_FirstFrame = true;               ///< the first frame loads every tile in view at once

    // the overlay bar at the top left
    ETownOverlay m_Overlay = ETownOverlay::NAMES;
    SDL_Rect m_OverlayBar{0, 0, 0, 0};
    std::array<SDL_Rect, TOWN_OVERLAY_COUNT> m_OverlayRects{};
    int m_HoveredOverlay = -1;
    int m_PressedOverlay = -1;

    // the card; its position follows the building, only its size is kept here
    SDL_Rect m_CardRect{0, 0, 0, 0};
    std::vector<sPiece> m_CardPieces;
    std::vector<SDL_Rect> m_ActionRects;    ///< relative to the card
    std::vector<sPiece> m_ActionLabels;
    std::vector<sPiece> m_ActionKeys;
    std::vector<SDL_Rect> m_FactRects;
    std::vector<ETownBadge> m_CardBadges;
    std::vector<SDL_Point> m_CardBadgeAt;
    int m_HoveredAction = -1;
    bool m_HoveredClose = false;

    // text that is drawn every frame
    std::map<std::string, cSurface> m_TextCache;
    std::unique_ptr<cFont> m_PlateFont;
    std::unique_ptr<cFont> m_PriceFont;
    std::unique_ptr<cFont> m_SmallFont;
    std::unique_ptr<cFont> m_TitleFont;
    std::unique_ptr<cFont> m_SubtitleFont;
    std::unique_ptr<cFont> m_BodyFont;
    std::unique_ptr<cFont> m_ValueFont;
    std::unique_ptr<cFont> m_ButtonFont;
};

#endif //WM_CTOWNMAP_H

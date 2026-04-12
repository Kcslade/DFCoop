#include "ui_state.hpp"
#include "Core.h"
#include "modules/Screen.h"
#include "modules/Gui.h"
#include "modules/Buildings.h"
#include "modules/Units.h"
#include "modules/Translation.h"
#include "modules/Job.h"
#include "df/viewscreen.h"
#include "DataIdentity.h"
#include "df/viewscreen_titlest.h"
#include "df/viewscreen_dwarfmodest.h"
#include "df/plotinfost.h"
#include "df/global_objects.h"
#include "df/building.h"
#include "df/building_actual.h"
#include "df/buildingitemst.h"
#include "df/building_type.h"
#include "df/unit.h"
#include "df/item.h"
#include "df/job.h"
#include "df/world.h"
#include "df/squad.h"
#include "df/squad_position.h"
#include "df/historical_entity.h"

using namespace DFHack;

// Phase 3 step 8d: Map sidebar mode enum to human-readable name
static const char* sidebar_mode_name(int mode) {
    switch (mode) {
        case 0:  return "Default";
        case 1:  return "Designations";
        case 2:  return "BuildingPlacement";
        case 3:  return "QueryBuilding";
        case 4:  return "Orders";
        case 5:  return "BuildingItems";
        case 6:  return "Look";
        case 7:  return "UnitList";
        case 8:  return "UnitPref";
        case 9:  return "JobList";
        case 10: return "Squads";
        case 11: return "Stockpiles";
        case 12: return "Burrows";
        case 13: return "Hauling";
        case 14: return "ViewBuilding";
        case 15: return "Zones";
        case 16: return "ViewUnits";
        case 17: return "Nobles";
        case 18: return "Announcements";
        case 19: return "Reports";
        default: return "Unknown";
    }
}

// Phase 5: Extract context-specific sidebar content based on current mode
static Json::Value extract_sidebar_content(int mode_val) {
    Json::Value content;
    
    int32_t cx = -1, cy = -1, cz = -1;
    Gui::getCursorCoords(cx, cy, cz);

    switch (mode_val) {
        case 0: { // Default — show basic fortress info
            if (df::global::world) {
                content["year"] = *df::global::cur_year;
                content["season"] = (*df::global::cur_year_tick / 33600) % 4; // 0=spring,1=summer,2=autumn,3=winter
                // Count citizens
                int citizen_count = 0;
                for (auto* unit : df::global::world->units.active) {
                    if (unit && Units::isCitizen(unit, true) && !unit->flags1.bits.inactive) citizen_count++;
                }
                content["population"] = citizen_count;
            }
            break;
        }
        case 1: { // Designations — show current designation sub-mode info
            content["info"] = "Designations active";
            break;
        }
        case 2: { // BuildingPlacement
            content["info"] = "Building placement active";
            break;
        }
        case 3: { // QueryBuilding - show building info at cursor
            if (cx < 0) break;
            df::building* bld = Buildings::findAtTile(df::coord(cx, cy, cz));
            if (!bld) break;
            content["building_name"] = Buildings::getName(bld);
            content["building_type"] = (int)bld->getType();
            content["building_subtype"] = bld->getSubtype();
            content["constructed"] = (bool)bld->flags.bits.exists;
            // List jobs assigned to this building
            Json::Value jobs = Json::arrayValue;
            for (auto* job : bld->jobs) {
                if (!job) continue;
                Json::Value j;
                j["id"] = job->id;
                j["type"] = (int)job->job_type;
                j["repeat"] = (bool)job->flags.bits.repeat;
                j["suspended"] = (bool)job->flags.bits.suspend;
                jobs.append(j);
            }
            content["jobs"] = jobs;
            break;
        }
        case 4: { // Orders
            content["info"] = "Standing orders";
            break;
        }
        case 5: { // BuildingItems — items stored in building
            if (cx < 0) break;
            df::building* bld = Buildings::findAtTile(df::coord(cx, cy, cz));
            if (!bld) break;
            content["building_name"] = Buildings::getName(bld);
            Json::Value items = Json::arrayValue;
            auto* bld_actual = virtual_cast<df::building_actual>(bld);
            if (!bld_actual) break;
            for (auto* ci : bld_actual->contained_items) {
                if (!ci || !ci->item) continue;
                Json::Value it;
                it["id"] = ci->item->id;
                std::string name;
                ci->item->getItemDescription(&name, 0);
                it["name"] = name;
                it["type"] = (int)ci->item->getType();
                items.append(it);
                if (items.size() > 50) break;
            }
            content["items"] = items;
            break;
        }
        case 6: { // Look - show info at cursor
            if (cx < 0) break;
            // Units at cursor
            Json::Value units = Json::arrayValue;
            for (auto* unit : df::global::world->units.active) {
                if (!unit) continue;
                if (unit->pos.x == cx && unit->pos.y == cy && unit->pos.z == cz) {
                    Json::Value u;
                    u["id"] = unit->id;
                    u["name"] = Translation::translateName(Units::getVisibleName(unit), false);
                    u["profession"] = (int)unit->profession;
                    units.append(u);
                }
            }
            content["units"] = units;
            // Building at cursor
            df::building* bld = Buildings::findAtTile(df::coord(cx, cy, cz));
            if (bld) {
                content["building_name"] = Buildings::getName(bld);
                content["building_type"] = (int)bld->getType();
            }
            break;
        }
        case 7: { // UnitList - list visible citizens
            Json::Value units = Json::arrayValue;
            int count = 0;
            for (auto* unit : df::global::world->units.active) {
                if (!unit || !Units::isCitizen(unit, true)) continue;
                if (count++ > 100) break;
                Json::Value u;
                u["id"] = unit->id;
                u["name"] = Translation::translateName(Units::getVisibleName(unit), false);
                u["profession"] = (int)unit->profession;
                units.append(u);
            }
            content["units"] = units;
            break;
        }
        case 8: { // UnitPref — viewing a specific unit
            if (cx < 0) break;
            for (auto* unit : df::global::world->units.active) {
                if (!unit) continue;
                if (unit->pos.x == cx && unit->pos.y == cy && unit->pos.z == cz) {
                    content["unit_name"] = Translation::translateName(Units::getVisibleName(unit), false);
                    content["unit_id"] = unit->id;
                    content["profession"] = (int)unit->profession;
                    break;
                }
            }
            break;
        }
        case 9: { // JobList - active jobs
            Json::Value jobs = Json::arrayValue;
            int count = 0;
            for (auto link = df::global::world->jobs.list.next; link; link = link->next) {
                if (!link->item) continue;
                if (count++ > 100) break;
                Json::Value j;
                j["id"] = link->item->id;
                j["type"] = (int)link->item->job_type;
                j["suspended"] = (bool)link->item->flags.bits.suspend;
                j["x"] = link->item->pos.x;
                j["y"] = link->item->pos.y;
                j["z"] = link->item->pos.z;
                jobs.append(j);
            }
            content["jobs"] = jobs;
            break;
        }
        case 10: { // Squads
            Json::Value squads = Json::arrayValue;
            if (df::global::world) {
                for (auto* squad : df::global::world->squads.all) {
                    if (!squad) continue;
                    Json::Value s;
                    s["id"] = squad->id;
                    s["name"] = Translation::translateName(&squad->name, false);
                    s["member_count"] = (int)squad->positions.size();
                    squads.append(s);
                    if (squads.size() > 30) break;
                }
            }
            content["squads"] = squads;
            break;
        }
        case 11: { // Stockpiles
            content["info"] = "Stockpile management";
            break;
        }
        case 12: { // Burrows
            content["info"] = "Burrow management";
            break;
        }
        case 13: { // Hauling
            content["info"] = "Hauling routes";
            break;
        }
        case 14: { // ViewBuilding
            if (cx < 0) break;
            df::building* bld = Buildings::findAtTile(df::coord(cx, cy, cz));
            if (!bld) break;
            content["building_name"] = Buildings::getName(bld);
            content["building_type"] = (int)bld->getType();
            content["constructed"] = (bool)bld->flags.bits.exists;
            break;
        }
        case 15: { // Zones
            content["info"] = "Activity zone management";
            break;
        }
        case 16: { // ViewUnits
            if (cx < 0) break;
            for (auto* unit : df::global::world->units.active) {
                if (!unit) continue;
                if (unit->pos.x == cx && unit->pos.y == cy && unit->pos.z == cz) {
                    content["unit_name"] = Translation::translateName(Units::getVisibleName(unit), false);
                    content["unit_id"] = unit->id;
                    content["profession"] = (int)unit->profession;
                    break;
                }
            }
            break;
        }
        case 17: { // Nobles
            content["info"] = "Noble/administrator positions";
            break;
        }
        case 18: { // Announcements
            content["info"] = "Announcement log";
            break;
        }
        case 19: { // Reports
            content["info"] = "Combat/event reports";
            break;
        }
        default:
            break;
    }
    
    return content;
}

Json::Value encode_ui_state_for(PlayerContext& context) {
    Json::Value update;
    update["type"] = "ui_state";

    // Get the top viewscreen
    df::viewscreen* screen = Core::getInstance().getTopViewscreen();
    if (!screen) {
        update["screen"] = "unknown";
        return update;
    }

    // Get screen class name
    std::string screen_name = "unknown";
    if (const virtual_identity* id = virtual_identity::get(screen)) {
        screen_name = id->getName();
    }
    update["screen"] = screen_name;

    int mode_val = -1;

    // Specific screen handling
    if (strict_virtual_cast<df::viewscreen_titlest>(screen)) {
        update["in_menu"] = true;
    } else if (strict_virtual_cast<df::viewscreen_dwarfmodest>(screen)) {
        update["in_game"] = true;
        // Read the sidebar mode from global plotinfo
        if (df::global::plotinfo) {
             mode_val = (int)df::global::plotinfo->main.mode;
             update["mode"] = mode_val;
             update["mode_name"] = sidebar_mode_name(mode_val);
        }
    }

    // Phase 3: Report cursor activity (is the DF cursor visible?)
    int32_t cx = -1, cy = -1, cz = -1;
    Gui::getCursorCoords(cx, cy, cz);
    update["cursor_active"] = (cx >= 0);

    // Detect text-entry mode by checking focus strings for known text-input patterns
    bool text_entry = false;
    {
        std::vector<std::string> focus = Gui::getFocusStrings(screen);
        for (const auto& f : focus) {
            // Known text entry focus patterns in DF
            if (f.find("/Name") != std::string::npos ||
                f.find("/Search") != std::string::npos ||
                f.find("/filter") != std::string::npos ||
                f.find("layer_noblelist/Appoint") != std::string::npos ||
                f.find("textviewer") != std::string::npos ||
                f.find("layer_stockpile/Prefix") != std::string::npos ||
                f.find("option") != std::string::npos) {
                text_entry = true;
                break;
            }
        }
    }
    update["text_entry"] = text_entry;

    // Phase 5: Extract sidebar content based on current mode
    if (mode_val >= 0) {
        Json::Value sidebar = extract_sidebar_content(mode_val);
        if (!sidebar.empty()) {
            update["sidebar"] = sidebar;
        }
    }

    context.ui_dirty = false;
    return update;
}

#include "events.hpp"
#include "df/report.h"
#include "df/world.h"
#include "df/unit.h"
#include "df/item.h"
#include "df/items_other_id.h"
#include "modules/Units.h"
#include "modules/Translation.h"
#include <vector>
#include <string>
#include "json/json.h"

using namespace DFHack;

// Encode only new announcements (global, not spatial)
Json::Value encode_new_announcements(int& last_event_id) {
    Json::Value events = Json::arrayValue;
    
    auto& reports = df::global::world->status.reports;
    for (size_t i = 0; i < reports.size(); ++i) {
        df::report* r = reports[i];
        if (r->id > last_event_id) {
            Json::Value evt;
            evt["type"] = "announcement";
            evt["id"] = (int)r->id;
            evt["text"] = r->text;
            evt["color"] = (int)r->color;
            evt["year"] = (int)r->year;
            evt["time"] = (int)r->time;
            events.append(evt);
            last_event_id = r->id;
        }
    }
    
    return events;
}

// Per-player viewport-filtered entity encoding
Json::Value encode_viewport_entities(int view_x, int view_y, int view_z, int width, int height) {
    Json::Value events = Json::arrayValue;

    // Units visible in viewport (same Z ±1 for ramps)
    Json::Value unit_list = Json::arrayValue;
    for (auto* unit : df::global::world->units.active) {
        if (!unit) continue;
        if (unit->pos.z < view_z - 1 || unit->pos.z > view_z + 1) continue;
        if (unit->pos.x < view_x || unit->pos.x >= view_x + width) continue;
        if (unit->pos.y < view_y || unit->pos.y >= view_y + height) continue;
        
        Json::Value u;
        u["id"] = unit->id;
        u["x"] = unit->pos.x;
        u["y"] = unit->pos.y;
        u["z"] = unit->pos.z;
        u["race"] = unit->race;
        u["civ"] = unit->civ_id;
        u["name"] = Translation::translateName(Units::getVisibleName(unit), false);
        unit_list.append(u);
    }
    if (unit_list.size() > 0) {
        Json::Value evt;
        evt["type"] = "units";
        evt["data"] = unit_list;
        events.append(evt);
    }

    // Items on ground in viewport
    Json::Value item_list = Json::arrayValue;
    auto& items = df::global::world->items.other[df::enums::items_other_id::IN_PLAY];
    int count = 0;
    for (auto* item : items) {
        if (!item) continue;
        if (item->pos.z != view_z) continue;
        if (item->pos.x < view_x || item->pos.x >= view_x + width) continue;
        if (item->pos.y < view_y || item->pos.y >= view_y + height) continue;
        if (count++ > 200) break; // Per-viewport cap (much smaller than global 500)
        
        Json::Value i;
        i["id"] = item->id;
        i["x"] = item->pos.x;
        i["y"] = item->pos.y;
        i["z"] = item->pos.z;
        i["type"] = (int)item->getType();
        i["mat_type"] = item->getMaterial();
        i["mat_index"] = item->getMaterialIndex();
        item_list.append(i);
    }
    
    if (item_list.size() > 0) {
        Json::Value evt;
        evt["type"] = "items";
        evt["data"] = item_list;
        events.append(evt);
    }
    
    return events;
}

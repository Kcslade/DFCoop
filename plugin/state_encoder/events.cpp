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

Json::Value encode_new_events(int& last_event_id) {
    Json::Value events = Json::arrayValue;
    
    // 1. Announcements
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

    // 2. Units (Snapshot of active units)
    Json::Value unit_list = Json::arrayValue;
    for (auto* unit : df::global::world->units.active) {
        if (!unit) continue;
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

    // 3. Items (Snapshot of items in play)
    // We limit this to avoid sending thousands of items every frame.
    // Ideally, we should only send items that have changed or are in view.
    // For now, we send a subset or rely on the client to request updates?
    // Let's send items that are "on the ground" (IN_PLAY).
    Json::Value item_list = Json::arrayValue;
    auto& items = df::global::world->items.other[df::enums::items_other_id::IN_PLAY];
    int count = 0;
    for (auto* item : items) {
        if (!item) continue;
        // Simple throttle: only first 500 items? Or maybe we should implement spatial partitioning later.
        if (count++ > 500) break; 
        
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

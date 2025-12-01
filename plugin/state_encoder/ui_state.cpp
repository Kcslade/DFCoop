#include "ui_state.hpp"
#include "Core.h"
#include "modules/Screen.h"
#include "df/viewscreen.h"
#include "DataIdentity.h"
#include "df/viewscreen_titlest.h"
#include "df/viewscreen_dwarfmodest.h"
#include "df/plotinfost.h"
#include "df/global_objects.h"

using namespace DFHack;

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

    // Specific screen handling
    if (strict_virtual_cast<df::viewscreen_titlest>(screen)) {
        update["in_menu"] = true;
    } else if (strict_virtual_cast<df::viewscreen_dwarfmodest>(screen)) {
        update["in_game"] = true;
        // Read the sidebar mode from global plotinfo
        if (df::global::plotinfo) {
             update["mode"] = (int)df::global::plotinfo->main.mode;
        }
    }

    // For now, we just report the global screen.
    // In a full implementation, we would check if the player is in a virtual menu
    // stored in context.active_menu and report that instead if applicable.
    
    update["menu"] = context.active_menu; // Use the player's virtual menu state
    update["cursor"] = context.menu_cursor;
    
    Json::Value options(Json::arrayValue);
    for (const auto& opt : context.menu_options) {
        options.append(opt);
    }
    update["options"] = options;

    // Check for changes to set dirty flag (simplified logic)
    // In a real implementation, we would compare against the last sent state.
    // For now, we always send if the context says it's dirty, then clear it.
    if (context.ui_dirty) {
        context.ui_dirty = false;
        return update;
    }
    return Json::Value::null;
}

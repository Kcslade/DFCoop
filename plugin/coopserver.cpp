#pragma warning(disable: 4251 4068 4267)
#include "Core.h"
#include "Debug.h"
#include "PluginManager.h"
#include "modules/World.h"
#include "modules/Persistence.h"
#include "modules/Job.h"
#include "modules/Items.h"
#include "modules/Buildings.h"
#include "modules/Units.h"
#include "modules/Translation.h"

#include "df/world.h"
#include "df/viewscreen.h"
#include "modules/Gui.h"
#include "modules/Screen.h"
#include "modules/Maps.h"
#include "df/map_block.h"
#include "df/tile_dig_designation.h"
#include "df/tile_traffic.h"
#include "df/tile_designation.h"
#include "df/tiletype.h"
#include "df/tiletype_shape.h"
#include "df/building.h"
#include "df/building_type.h"
#include "df/construction_type.h"
#include "df/workshop_type.h"
#include "df/furnace_type.h"
#include "df/trap_type.h"
#include "df/job_item.h"
#include "df/item_type.h"
#include "df/job_item_flags1.h"
#include "df/unit.h"
#include "df/item.h"
#include "df/item_flags.h"
#include "df/squad.h"
#include "df/squad_position.h"
#include "df/historical_entity.h"
#include "df/squad_order.h"
#include "df/squad_order_type.h"
#include "df/squad_schedule_order.h"

#include "df/report.h"
#include "df/general_ref_building_holderst.h"

#include "ws_server.hpp"
#include "player_context.hpp"
#include "state_encoder/tiles.hpp"
#include "state_encoder/ui_state.hpp"
#include "state_encoder/events.hpp"

#include "df/interface_key.h"
#include "df/global_objects.h"

#include <string>
#include <vector>

using std::string;
using std::vector;

using namespace DFHack;

DFHACK_PLUGIN("coopserver");
DFHACK_PLUGIN_IS_ENABLED(is_enabled);

REQUIRE_GLOBAL(world);
REQUIRE_GLOBAL(ui);

namespace DFHack {
    DBG_DECLARE(coopserver, status, DebugCategory::LINFO);
    DBG_DECLARE(coopserver, control, DebugCategory::LINFO);
    DBG_DECLARE(coopserver, cycle, DebugCategory::LINFO);
    // After processing commands, stream new reports/announcements
    for (auto& kv : players) {
        stream_reports_and_announcements(kv.second);
    }
}

static WSServer server;
std::unordered_map<int, PlayerContext> players;
// Track last sent report/announcement for each player
std::unordered_map<int, int32_t> last_report_sent;
std::unordered_map<int, int32_t> last_announcement_sent;

void stream_reports_and_announcements(PlayerContext& player) {
    int player_id = player.id;
    int32_t report_start = last_report_sent[player_id];
    int32_t report_end = (int32_t)world->status.reports.size();
    if (report_start < report_end) {
        Json::Value report_json;
        for (int32_t i = report_start; i < report_end; ++i) {
            df::report* rep = world->status.reports[i];
            if (!rep) continue;
            Json::Value obj;
            obj["id"] = rep->id;
            obj["type"] = rep->type;
            obj["text"] = rep->text;
            // obj["unit_id"] = rep->unit_id; // Removed: df::report does not have unit_id
            obj["year"] = rep->year;
            obj["time"] = rep->time;
            report_json.append(obj);
        }
        if (!report_json.empty()) {
            Json::Value msg;
            msg["type"] = "combat_reports";
            msg["reports"] = report_json;
            Json::FastWriter writer;
            server.send(player_id, writer.write(msg));
        }
        last_report_sent[player_id] = report_end;
    }

    int32_t ann_start = last_announcement_sent[player_id];
    int32_t ann_end = (int32_t)world->status.announcements.size();
    if (ann_start < ann_end) {
        Json::Value ann_json;
        for (int32_t i = ann_start; i < ann_end; ++i) {
            df::report* ann = world->status.announcements[i];
            if (!ann) continue;
            Json::Value obj;
            obj["id"] = ann->id;
            obj["type"] = ann->type;
            obj["text"] = ann->text;
            obj["year"] = ann->year;
            obj["time"] = ann->time;
            ann_json.append(obj);
        }
        if (!ann_json.empty()) {
            Json::Value msg;
            msg["type"] = "announcements";
            msg["announcements"] = ann_json;
            Json::FastWriter writer;
            server.send(player_id, writer.write(msg));
        }
        last_announcement_sent[player_id] = ann_end;
    }
}

// Simulation State for Arbitration
struct SimulationState {
    bool paused;
    std::unordered_map<int, bool> player_pause_requests; // Track who wants to pause
};
static SimulationState sim_state = { true, {} };

// Command Queue for Synchronization
struct QueuedCommand {
    int player_id;
    Json::Value payload;
};
std::queue<QueuedCommand> command_queue;
std::mutex command_queue_mutex;

PlayerContext& get_or_create_player(int id) {
    if (players.find(id) == players.end()) {
        PlayerContext pc;
        pc.id = id;
        // Initialize with some defaults, maybe current center of map
        // For now, 0,0,0 is fine as it will be updated
        players[id] = pc;
        DEBUG(status, Core::getInstance().getConsole()).print("Created context for player %d\n", id);
    }
    return players[id];
}

void remove_player(int id) {
    players.erase(id);
    last_report_sent.erase(id);
    last_announcement_sent.erase(id);
    DEBUG(status, Core::getInstance().getConsole()).print("Removed context for player %d\n", id);
}

// Forward declarations
void start_websocket_server();
void init_player_contexts();
void broadcast_delta_updates();
void load_persistence(color_ostream &out);
void handle_incoming_message(int client_id, const std::string& msg);
void process_command_queue();


// Placeholder for WebSocket server start
void start_websocket_server() {
    DEBUG(status, Core::getInstance().getConsole()).print("Starting WebSocket server on port 5000\n");
    
    server.on_connect = [](WSServer::ClientID id) {
        DEBUG(status, Core::getInstance().getConsole()).print("Client connected: %d\n", id);
        get_or_create_player(id);
    };

    server.on_disconnect = [](WSServer::ClientID id) {
        DEBUG(status, Core::getInstance().getConsole()).print("Client disconnected: %d\n", id);
        remove_player(id);
    };

    server.on_message = [](WSServer::ClientID id, const std::string& msg) {
        handle_incoming_message(id, msg);
    };

    server.start(5000);
}

static std::map<std::string, df::interface_key> key_map = {
    // Cursor Movement
    {"CURSOR_UP", df::interface_key::CURSOR_UP},
    {"CURSOR_DOWN", df::interface_key::CURSOR_DOWN},
    {"CURSOR_LEFT", df::interface_key::CURSOR_LEFT},
    {"CURSOR_RIGHT", df::interface_key::CURSOR_RIGHT},
    {"CURSOR_UP_Z", df::interface_key::CURSOR_UP_Z},
    {"CURSOR_DOWN_Z", df::interface_key::CURSOR_DOWN_Z},
    {"CURSOR_UP_FAST", df::interface_key::CURSOR_UP_FAST},
    {"CURSOR_DOWN_FAST", df::interface_key::CURSOR_DOWN_FAST},
    {"CURSOR_LEFT_FAST", df::interface_key::CURSOR_LEFT_FAST},
    {"CURSOR_RIGHT_FAST", df::interface_key::CURSOR_RIGHT_FAST},
    {"CURSOR_UP_Z_FAST", df::interface_key::CURSOR_UP_Z_FAST},
    {"CURSOR_DOWN_Z_FAST", df::interface_key::CURSOR_DOWN_Z_FAST},

    // Selection / Navigation
    {"SELECT", df::interface_key::SELECT},
    {"SEC_SELECT", df::interface_key::SEC_SELECT},
    {"DESELECT", df::interface_key::DESELECT},
    {"LEAVESCREEN", df::interface_key::LEAVESCREEN},
    {"OPTIONS", df::interface_key::OPTIONS},
    {"CHANGETAB", df::interface_key::CHANGETAB},
    {"SEC_CHANGETAB", df::interface_key::SEC_CHANGETAB},
    {"STANDARDSCROLL_UP", df::interface_key::STANDARDSCROLL_UP},
    {"STANDARDSCROLL_DOWN", df::interface_key::STANDARDSCROLL_DOWN},
    {"STANDARDSCROLL_PAGEUP", df::interface_key::STANDARDSCROLL_PAGEUP},
    {"STANDARDSCROLL_PAGEDOWN", df::interface_key::STANDARDSCROLL_PAGEDOWN},

    // Main Menu Hotkeys
    {"D_DESIGNATE", df::interface_key::DESIGNATE_DIG}, // 'd'
    {"D_LOOK", df::interface_key::A_LOOK}, // 'k'
    {"D_BUILDJOB", df::interface_key::HOTKEY_BUILDING_WORKSHOP}, // 'b'
    {"D_STATUS", df::interface_key::OPTIONS}, // 'z'
    {"D_UNITS", df::interface_key::D_UNITLIST}, // 'u'
    {"D_JOBS", df::interface_key::D_JOBLIST}, // 'j'
    {"D_SQUADS", df::interface_key::D_SQUADS}, // 's'
    // {"D_CIVLIST", df::interface_key::D_CIVLIST}, // 'c' - Commented out due to potential undefined member
    {"D_STOCKPILES", df::interface_key::D_STOCKPILES}, // 'p'
    {"D_ZONES", df::interface_key::D_CIVZONE}, // 'i'
    {"D_ANNOUNCEMENTS", df::interface_key::A_ANNOUNCEMENTS}, // 'a'
    {"D_REPORTS", df::interface_key::A_LOG}, // 'r'
    {"D_ORDERS", df::interface_key::D_ORDERS}, // 'o'
    {"D_NOBLES", df::interface_key::D_NOBLES}, // 'n'
    // {"D_MILITARY", df::interface_key::D_MILITARY}, // 'm' - Commented out due to potential undefined member
    // {"D_ROOMS", df::interface_key::D_ROOMS}, // 'R' - Commented out due to potential undefined member
    {"D_BURROWS", df::interface_key::D_BURROWS}, // 'w'
    {"D_HAULING", df::interface_key::D_HAULING}, // 'h'
    {"D_HOTKEYS", df::interface_key::D_HOT_KEYS}, // 'H'
    
    // Building Hotkeys (for navigating build menu)
    {"HOTKEY_BUILDING_ARMORSTAND", df::interface_key::HOTKEY_BUILDING_ARMORSTAND},
    {"HOTKEY_BUILDING_BED", df::interface_key::HOTKEY_BUILDING_BED},
    {"HOTKEY_BUILDING_CHAIR", df::interface_key::HOTKEY_BUILDING_CHAIR},
    {"HOTKEY_BUILDING_COFFIN", df::interface_key::HOTKEY_BUILDING_COFFIN},
    {"HOTKEY_BUILDING_DOOR", df::interface_key::HOTKEY_BUILDING_DOOR},
    {"HOTKEY_BUILDING_FLOODGATE", df::interface_key::HOTKEY_BUILDING_FLOODGATE},
    {"HOTKEY_BUILDING_HATCH", df::interface_key::HOTKEY_BUILDING_HATCH},
    {"HOTKEY_BUILDING_GRATE_WALL", df::interface_key::HOTKEY_BUILDING_GRATE_WALL},
    {"HOTKEY_BUILDING_GRATE_FLOOR", df::interface_key::HOTKEY_BUILDING_GRATE_FLOOR},
    {"HOTKEY_BUILDING_BARS_VERTICAL", df::interface_key::HOTKEY_BUILDING_BARS_VERTICAL},
    {"HOTKEY_BUILDING_BARS_FLOOR", df::interface_key::HOTKEY_BUILDING_BARS_FLOOR},
    {"HOTKEY_BUILDING_CABINET", df::interface_key::HOTKEY_BUILDING_CABINET},
    {"HOTKEY_BUILDING_BOX", df::interface_key::HOTKEY_BUILDING_BOX},
    {"HOTKEY_BUILDING_KENNEL", df::interface_key::HOTKEY_BUILDING_KENNEL},
    {"HOTKEY_BUILDING_FARMPLOT", df::interface_key::HOTKEY_BUILDING_FARMPLOT},
    {"HOTKEY_BUILDING_WEAPONRACK", df::interface_key::HOTKEY_BUILDING_WEAPONRACK},
    {"HOTKEY_BUILDING_STATUE", df::interface_key::HOTKEY_BUILDING_STATUE},
    {"HOTKEY_BUILDING_TABLE", df::interface_key::HOTKEY_BUILDING_TABLE},
    {"HOTKEY_BUILDING_ROAD_DIRT", df::interface_key::HOTKEY_BUILDING_ROAD_DIRT},
    {"HOTKEY_BUILDING_ROAD_PAVED", df::interface_key::HOTKEY_BUILDING_ROAD_PAVED},
    {"HOTKEY_BUILDING_BRIDGE", df::interface_key::HOTKEY_BUILDING_BRIDGE},
    {"HOTKEY_BUILDING_WELL", df::interface_key::HOTKEY_BUILDING_WELL},
    {"HOTKEY_BUILDING_WINDOW_GLASS", df::interface_key::HOTKEY_BUILDING_WINDOW_GLASS},
    {"HOTKEY_BUILDING_WINDOW_GEM", df::interface_key::HOTKEY_BUILDING_WINDOW_GEM},
    {"HOTKEY_BUILDING_ANIMALTRAP", df::interface_key::HOTKEY_BUILDING_ANIMALTRAP},
    {"HOTKEY_BUILDING_CHAIN", df::interface_key::HOTKEY_BUILDING_CHAIN},
    {"HOTKEY_BUILDING_CAGE", df::interface_key::HOTKEY_BUILDING_CAGE},
    {"HOTKEY_BUILDING_TRADEDEPOT", df::interface_key::HOTKEY_BUILDING_TRADEDEPOT},
    {"HOTKEY_BUILDING_TRAP", df::interface_key::HOTKEY_BUILDING_TRAP},
    {"HOTKEY_BUILDING_MACHINE", df::interface_key::HOTKEY_BUILDING_MACHINE},
    {"HOTKEY_BUILDING_INSTRUMENT", df::interface_key::HOTKEY_BUILDING_INSTRUMENT},
    {"HOTKEY_BUILDING_SUPPORT", df::interface_key::HOTKEY_BUILDING_SUPPORT},
    {"HOTKEY_BUILDING_ARCHERYTARGET", df::interface_key::HOTKEY_BUILDING_ARCHERYTARGET},
    {"HOTKEY_BUILDING_TRACTION_BENCH", df::interface_key::HOTKEY_BUILDING_TRACTION_BENCH},
    {"HOTKEY_BUILDING_SLAB", df::interface_key::HOTKEY_BUILDING_SLAB},
    {"HOTKEY_BUILDING_NEST_BOX", df::interface_key::HOTKEY_BUILDING_NEST_BOX},
    {"HOTKEY_BUILDING_BOOKCASE", df::interface_key::HOTKEY_BUILDING_BOOKCASE},
    {"HOTKEY_BUILDING_HIVE", df::interface_key::HOTKEY_BUILDING_HIVE},
    {"HOTKEY_BUILDING_DISPLAY_FURNITURE", df::interface_key::HOTKEY_BUILDING_DISPLAY_FURNITURE},
    {"HOTKEY_BUILDING_OFFERING_PLACE", df::interface_key::HOTKEY_BUILDING_OFFERING_PLACE},
    {"HOTKEY_BUILDING_FURNITURE", df::interface_key::HOTKEY_BUILDING_FURNITURE},
    {"HOTKEY_BUILDING_PORTALS", df::interface_key::HOTKEY_BUILDING_PORTALS},
    {"HOTKEY_BUILDING_CAGES_CHAINS", df::interface_key::HOTKEY_BUILDING_CAGES_CHAINS},
    {"HOTKEY_BUILDING_MILITARY", df::interface_key::HOTKEY_BUILDING_MILITARY},
    {"HOTKEY_BUILDING_MACHINE_SCREW_PUMP", df::interface_key::HOTKEY_BUILDING_MACHINE_SCREW_PUMP},
    {"HOTKEY_BUILDING_MACHINE_WATER_WHEEL", df::interface_key::HOTKEY_BUILDING_MACHINE_WATER_WHEEL},
    {"HOTKEY_BUILDING_MACHINE_WINDMILL", df::interface_key::HOTKEY_BUILDING_MACHINE_WINDMILL},
    {"HOTKEY_BUILDING_MACHINE_GEAR_ASSEMBLY", df::interface_key::HOTKEY_BUILDING_MACHINE_GEAR_ASSEMBLY},
    {"HOTKEY_BUILDING_MACHINE_AXLE_VERTICAL", df::interface_key::HOTKEY_BUILDING_MACHINE_AXLE_VERTICAL},
    {"HOTKEY_BUILDING_MACHINE_AXLE_HORIZONTAL", df::interface_key::HOTKEY_BUILDING_MACHINE_AXLE_HORIZONTAL},
    {"HOTKEY_BUILDING_MACHINE_ROLLERS", df::interface_key::HOTKEY_BUILDING_MACHINE_ROLLERS},
    {"HOTKEY_BUILDING_SIEGEENGINE_BALLISTA", df::interface_key::HOTKEY_BUILDING_SIEGEENGINE_BALLISTA},
    {"HOTKEY_BUILDING_SIEGEENGINE_CATAPULT", df::interface_key::HOTKEY_BUILDING_SIEGEENGINE_CATAPULT},
    {"HOTKEY_BUILDING_TRAP_STONE", df::interface_key::HOTKEY_BUILDING_TRAP_STONE},
    {"HOTKEY_BUILDING_TRAP_WEAPON", df::interface_key::HOTKEY_BUILDING_TRAP_WEAPON},
    {"HOTKEY_BUILDING_TRAP_LEVER", df::interface_key::HOTKEY_BUILDING_TRAP_LEVER},
    {"HOTKEY_BUILDING_TRAP_TRIGGER", df::interface_key::HOTKEY_BUILDING_TRAP_TRIGGER},
    {"HOTKEY_BUILDING_TRAP_CAGE", df::interface_key::HOTKEY_BUILDING_TRAP_CAGE},
    {"HOTKEY_BUILDING_TRAP_SPIKE", df::interface_key::HOTKEY_BUILDING_TRAP_SPIKE},
    {"HOTKEY_BUILDING_CONSTRUCTION", df::interface_key::HOTKEY_BUILDING_CONSTRUCTION},
    {"HOTKEY_BUILDING_CONSTRUCTION_WALL", df::interface_key::HOTKEY_BUILDING_CONSTRUCTION_WALL},
    {"HOTKEY_BUILDING_CONSTRUCTION_FLOOR", df::interface_key::HOTKEY_BUILDING_CONSTRUCTION_FLOOR},
    {"HOTKEY_BUILDING_CONSTRUCTION_RAMP", df::interface_key::HOTKEY_BUILDING_CONSTRUCTION_RAMP},
    {"HOTKEY_BUILDING_CONSTRUCTION_STAIR_UPDOWN", df::interface_key::HOTKEY_BUILDING_CONSTRUCTION_STAIR_UPDOWN},
    {"HOTKEY_BUILDING_CONSTRUCTION_FORTIFICATION", df::interface_key::HOTKEY_BUILDING_CONSTRUCTION_FORTIFICATION},
    {"HOTKEY_BUILDING_CONSTRUCTION_TRACK", df::interface_key::HOTKEY_BUILDING_CONSTRUCTION_TRACK},
    {"HOTKEY_BUILDING_CONSTRUCTION_TRACK_STOP", df::interface_key::HOTKEY_BUILDING_CONSTRUCTION_TRACK_STOP},
    {"HOTKEY_BUILDING_WORKSHOP", df::interface_key::HOTKEY_BUILDING_WORKSHOP},
    {"HOTKEY_BUILDING_WORKSHOPS_CLOTHING_LEATHER", df::interface_key::HOTKEY_BUILDING_WORKSHOPS_CLOTHING_LEATHER},
    {"HOTKEY_BUILDING_FARMING", df::interface_key::HOTKEY_BUILDING_FARMING},
    {"HOTKEY_BUILDING_FURNACE", df::interface_key::HOTKEY_BUILDING_FURNACE},
    {"HOTKEY_BUILDING_WORKSHOP_LEATHER", df::interface_key::HOTKEY_BUILDING_WORKSHOP_LEATHER},
    {"HOTKEY_BUILDING_WORKSHOP_QUERN", df::interface_key::HOTKEY_BUILDING_WORKSHOP_QUERN},
    {"HOTKEY_BUILDING_WORKSHOP_MILLSTONE", df::interface_key::HOTKEY_BUILDING_WORKSHOP_MILLSTONE},
    {"HOTKEY_BUILDING_WORKSHOP_LOOM", df::interface_key::HOTKEY_BUILDING_WORKSHOP_LOOM},
    {"HOTKEY_BUILDING_WORKSHOP_CLOTHES", df::interface_key::HOTKEY_BUILDING_WORKSHOP_CLOTHES},
    {"HOTKEY_BUILDING_WORKSHOP_BOWYER", df::interface_key::HOTKEY_BUILDING_WORKSHOP_BOWYER},
    {"HOTKEY_BUILDING_WORKSHOP_CARPENTER", df::interface_key::HOTKEY_BUILDING_WORKSHOP_CARPENTER},
    {"HOTKEY_BUILDING_WORKSHOP_METALSMITH", df::interface_key::HOTKEY_BUILDING_WORKSHOP_METALSMITH},
    {"HOTKEY_BUILDING_WORKSHOP_LAVAMILL", df::interface_key::HOTKEY_BUILDING_WORKSHOP_LAVAMILL},
    {"HOTKEY_BUILDING_WORKSHOP_JEWELER", df::interface_key::HOTKEY_BUILDING_WORKSHOP_JEWELER},
    {"HOTKEY_BUILDING_WORKSHOP_MASON", df::interface_key::HOTKEY_BUILDING_WORKSHOP_MASON},
    {"HOTKEY_BUILDING_WORKSHOP_BUTCHER", df::interface_key::HOTKEY_BUILDING_WORKSHOP_BUTCHER},
    {"HOTKEY_BUILDING_WORKSHOP_TANNER", df::interface_key::HOTKEY_BUILDING_WORKSHOP_TANNER},
    {"HOTKEY_BUILDING_WORKSHOP_DYER", df::interface_key::HOTKEY_BUILDING_WORKSHOP_DYER},
    {"HOTKEY_BUILDING_WORKSHOP_CRAFTSMAN", df::interface_key::HOTKEY_BUILDING_WORKSHOP_CRAFTSMAN},
    {"HOTKEY_BUILDING_WORKSHOP_SIEGE", df::interface_key::HOTKEY_BUILDING_WORKSHOP_SIEGE},
    {"HOTKEY_BUILDING_WORKSHOP_MECHANIC", df::interface_key::HOTKEY_BUILDING_WORKSHOP_MECHANIC},
    {"HOTKEY_BUILDING_WORKSHOP_STILL", df::interface_key::HOTKEY_BUILDING_WORKSHOP_STILL},
    {"HOTKEY_BUILDING_WORKSHOP_FARMER", df::interface_key::HOTKEY_BUILDING_WORKSHOP_FARMER},
    {"HOTKEY_BUILDING_WORKSHOP_KITCHEN", df::interface_key::HOTKEY_BUILDING_WORKSHOP_KITCHEN},
    {"HOTKEY_BUILDING_WORKSHOP_FISHERY", df::interface_key::HOTKEY_BUILDING_WORKSHOP_FISHERY},
    {"HOTKEY_BUILDING_WORKSHOP_ASHERY", df::interface_key::HOTKEY_BUILDING_WORKSHOP_ASHERY},

    // Legacy / Alias
    {"A_MOVE_N", df::interface_key::CURSOR_UP},
    {"A_MOVE_S", df::interface_key::CURSOR_DOWN},
    {"A_MOVE_W", df::interface_key::CURSOR_LEFT},
    {"A_MOVE_E", df::interface_key::CURSOR_RIGHT},
    {"CHAN_DIG", df::interface_key::DESIGNATE_DIG}
};

void handle_incoming_message(int client_id, const std::string& msg) {
    DEBUG(status, Core::getInstance().getConsole()).print("Msg from %d: %s\n", client_id, msg.c_str());

    Json::Value root;
    Json::Reader reader;
    if (!reader.parse(msg, root)) {
        DEBUG(status, Core::getInstance().getConsole()).print("Invalid JSON from %d\n", client_id);
        return;
    }

    PlayerContext& player = get_or_create_player(client_id);
    std::string type = root.get("type", "").asString();

    if (type == "chat") {
        // Echo back for now
        server.broadcast(root);
    }
    else if (type == "cursor") {
        int x = root.get("x", -1).asInt();
        int y = root.get("y", -1).asInt();
        int z = root.get("z", -1).asInt();
        
        if (x != -1) player.cursor_x = x;
        if (y != -1) player.cursor_y = y;
        if (z != -1) player.cursor_z = z;

        // Update view to follow cursor (simple centering)
        // Assuming 80x25 viewport
        player.view_x = std::max(0, player.cursor_x - 40);
        player.view_y = std::max(0, player.cursor_y - 12);
        player.view_z = player.cursor_z;
        
        player.viewport_dirty = true;

        // Sync to real game cursor
        Gui::setCursorCoords(player.cursor_x, player.cursor_y, player.cursor_z);
    }
    else if (type == "designate" || type == "input") {
        std::lock_guard<std::mutex> lock(command_queue_mutex);
        command_queue.push({client_id, root});
    }
    else if (type == "pause_toggle") {
        player.wants_pause = !player.wants_pause;
        // Broadcast status
        Json::Value status;
        status["type"] = "pause_status";
        status["paused"] = player.wants_pause;
        status["player_id"] = client_id;
        server.broadcast(status);
    }
}

// Helper to get tile info
Json::Value get_tile_info_json(int x, int y, int z) {
    Json::Value ret;
    ret["x"] = x;
    ret["y"] = y;
    ret["z"] = z;

    df::map_block* block = Maps::getTileBlock(x, y, z);
    if (!block) return ret;

    int lx = x & 15;
    int ly = y & 15;

    // Tile Type
    ret["tile_type"] = (int)block->tiletype[lx][ly];
    ret["designation"] = (int)block->designation[lx][ly].whole;

    // Items
    Json::Value items_json(Json::arrayValue);
    for (int32_t item_id : block->items) {
        df::item* item = df::item::find(item_id);
        if (item && item->pos.x == x && item->pos.y == y && item->pos.z == z) {
            Json::Value item_json;
            item_json["id"] = item->id;
            std::string name = "";
            item->getItemDescription(&name, 0);
            item_json["name"] = name;
            item_json["flags"] = (int)item->flags.whole;
            item_json["type"] = (int)item->getType();
            items_json.append(item_json);
        }
    }
    ret["items"] = items_json;

    // Units
    Json::Value units_json(Json::arrayValue);
    for (auto unit : df::global::world->units.active) {
        if (unit->pos.x == x && unit->pos.y == y && unit->pos.z == z) {
            Json::Value unit_json;
            unit_json["id"] = unit->id;
            unit_json["name"] = Translation::translateName(Units::getVisibleName(unit), false);
            units_json.append(unit_json);
        }
    }
    ret["units"] = units_json;

    // Building
    df::building* bld = Buildings::findAtTile(df::coord(x, y, z));
    if (bld) {
        Json::Value bld_json;
        bld_json["id"] = bld->id;
        bld_json["type"] = (int)bld->getType();
        bld_json["subtype"] = bld->getSubtype();
        bld_json["name"] = Buildings::getName(bld);
        ret["building"] = bld_json;
    }

    return ret;
}

// Helper to find a job by ID
df::job* find_job(int id) {
    for (auto link = world->jobs.list.next; link; link = link->next) {
        if (link->item && link->item->id == id) {
            return link->item;
        }
    }
    return nullptr;
}

void process_command_queue() {
    std::lock_guard<std::mutex> lock(command_queue_mutex);
    while (!command_queue.empty()) {
        QueuedCommand cmd = command_queue.front();
        command_queue.pop();
        
        PlayerContext& player = get_or_create_player(cmd.player_id);
        std::string type = cmd.payload.get("type", "").asString();

        if (type == "designate") {
            int start_x = cmd.payload.get("x", -1).asInt();
            int start_y = cmd.payload.get("y", -1).asInt();
            int z = cmd.payload.get("z", -1).asInt();
            int width = cmd.payload.get("width", 1).asInt();
            int height = cmd.payload.get("height", 1).asInt();
            std::string mode = cmd.payload.get("mode", "mine").asString();

            if (start_x != -1 && start_y != -1 && z != -1) {
                int end_x = start_x + width;
                int end_y = start_y + height;

                // Iterate over blocks to minimize Maps::getTileBlock calls and handle items efficiently
                for (int bx = (start_x >> 4); bx <= ((end_x - 1) >> 4); ++bx) {
                    for (int by = (start_y >> 4); by <= ((end_y - 1) >> 4); ++by) {
                        df::map_block* block = Maps::getTileBlock(bx * 16, by * 16, z);
                        if (!block) continue;

                        // 1. Process Tiles
                        for (int lx = 0; lx < 16; ++lx) {
                            for (int ly = 0; ly < 16; ++ly) {
                                int gx = (bx << 4) + lx;
                                int gy = (by << 4) + ly;

                                if (gx >= start_x && gx < end_x && gy >= start_y && gy < end_y) {
                                    // Digging / Removal
                                    if (mode == "mine") {
                                        block->designation[lx][ly].bits.dig = df::enums::tile_dig_designation::Default;
                                    } else if (mode == "channel") {
                                        block->designation[lx][ly].bits.dig = df::enums::tile_dig_designation::Channel;
                                    } else if (mode == "up_stair") {
                                        block->designation[lx][ly].bits.dig = df::enums::tile_dig_designation::UpStair;
                                    } else if (mode == "down_stair") {
                                        block->designation[lx][ly].bits.dig = df::enums::tile_dig_designation::DownStair;
                                    } else if (mode == "up_down_stair") {
                                        block->designation[lx][ly].bits.dig = df::enums::tile_dig_designation::UpDownStair;
                                    } else if (mode == "ramp") {
                                        block->designation[lx][ly].bits.dig = df::enums::tile_dig_designation::Ramp;
                                    } else if (mode == "remove") {
                                        block->designation[lx][ly].bits.dig = df::enums::tile_dig_designation::No;
                                    } else if (mode == "remove_ramp" || mode == "remove_stairs") {
                                        // Use correct enum for removal if available, or just dig
                                        // In DFHack, removing construction is often handled by setting dig to Default (dig out)
                                        // But if we want to remove just the ramp/stair but keep the floor?
                                        // Usually 'd' -> 'n' (Remove Construction)
                                        // Let's assume Default is correct for now as it clears the shape.
                                        block->designation[lx][ly].bits.dig = df::enums::tile_dig_designation::Default;
                                    } 
                                    // Smoothing / Engraving
                                    else if (mode == "smooth") {
                                        block->designation[lx][ly].bits.smooth = 1;
                                    } else if (mode == "engrave") {
                                        block->designation[lx][ly].bits.smooth = 2;
                                    } 
                                    // Jobs (Chop, Gather, Fortify, Track)
                                    else if (mode == "chop" || mode == "gather" || mode == "fortification" || mode == "track") {
                                        df::job_type jtype = df::job_type::NONE;
                                        if (mode == "chop") jtype = df::job_type::FellTree;
                                        else if (mode == "gather") jtype = df::job_type::GatherPlants;
                                        else if (mode == "fortification") jtype = df::job_type::CarveFortification;
                                        else if (mode == "track") jtype = df::job_type::CarveTrack;

                                        if (jtype != df::job_type::NONE) {
                                            // Basic check to avoid duplicate jobs could be added here
                                            // Use modern allocation
                                            df::job* job = new df::job();
                                            if (job) {
                                                job->job_type = jtype;
                                                job->pos = df::coord(gx, gy, z);
                                                Job::linkIntoWorld(job);
                                            }
                                        }
                                    }
                                    // Traffic
                                    else if (mode == "traffic_high") {
                                        block->designation[lx][ly].bits.traffic = df::enums::tile_traffic::High;
                                    } else if (mode == "traffic_normal") {
                                        block->designation[lx][ly].bits.traffic = df::enums::tile_traffic::Normal;
                                    } else if (mode == "traffic_low") {
                                        block->designation[lx][ly].bits.traffic = df::enums::tile_traffic::Low;
                                    } else if (mode == "traffic_restricted") {
                                        block->designation[lx][ly].bits.traffic = df::enums::tile_traffic::Restricted;
                                    }
                                }
                            }
                        }

                        // 2. Process Items (Mass Flags)
                        if (mode == "dump" || mode == "forbid" || mode == "melt" || mode == "hide" ||
                            mode == "undump" || mode == "unforbid" || mode == "unmelt" || mode == "unhide") {
                            
                            for (int32_t item_id : block->items) {
                                df::item* item = df::item::find(item_id);
                                if (!item) continue;
                                
                                if (item->pos.x >= start_x && item->pos.x < end_x &&
                                    item->pos.y >= start_y && item->pos.y < end_y &&
                                    item->pos.z == z) {
                                    
                                    if (mode == "dump") item->flags.bits.dump = 1;
                                    else if (mode == "undump") item->flags.bits.dump = 0;
                                    else if (mode == "forbid") item->flags.bits.forbid = 1;
                                    else if (mode == "unforbid") item->flags.bits.forbid = 0;
                                    else if (mode == "melt") item->flags.bits.melt = 1;
                                    else if (mode == "unmelt") item->flags.bits.melt = 0;
                                    else if (mode == "hide") item->flags.bits.hidden = 1;
                                    else if (mode == "unhide") item->flags.bits.hidden = 0;
                                }
                            }
                        }
                    }
                }
                
                // Trigger job checks if we added jobs
                if (mode == "chop" || mode == "gather" || mode == "fortification" || mode == "track") {
                    Job::checkDesignationsNow();
                }
                
                player.viewport_dirty = true;
            }
        }
        else if (type == "input") {
            Json::Value keys = cmd.payload["keys"];
            std::set<df::interface_key> input_keys;
            
            if (keys.isArray()) {
                for (const auto& k : keys) {
                    std::string key_name = k.asString();
                    if (key_map.count(key_name)) {
                        input_keys.insert(key_map[key_name]);
                    }
                }
            }
            
            if (!input_keys.empty()) {
                df::viewscreen* cur = Gui::getCurViewscreen();
                if (cur) {
                    cur->feed(&input_keys);
                }
                player.ui_dirty = true;
                player.viewport_dirty = true;
            }
        }
        else if (type == "build") {
            int x = cmd.payload.get("x", -1).asInt();
            int y = cmd.payload.get("y", -1).asInt();
            int z = cmd.payload.get("z", -1).asInt();
            std::string bld_type = cmd.payload.get("building_type", "").asString();
            std::string bld_subtype = cmd.payload.get("building_subtype", "").asString();
            int width = cmd.payload.get("width", -1).asInt();
            int height = cmd.payload.get("height", -1).asInt();
            int direction = cmd.payload.get("direction", 0).asInt();

            if (x != -1 && y != -1 && z != -1 && !bld_type.empty()) {
                create_building(player, df::coord(x, y, z), bld_type, bld_subtype, width, height, direction);
            }
        }
        else if (type == "look") {
            int x = cmd.payload.get("x", -1).asInt();
            int y = cmd.payload.get("y", -1).asInt();
            int z = cmd.payload.get("z", -1).asInt();

            if (x != -1 && y != -1 && z != -1) {
                Json::Value tile_info = get_tile_info_json(x, y, z);
                tile_info["type"] = "look_result";
                // Send back to client immediately or queue it?
                // The current architecture seems to be one-way mostly (client -> server -> state update).
                // But we can send a specific message back.
                // We need access to the server to send.
                // 'server' is a static global.
                Json::FastWriter writer;
                server.send(player.id, writer.write(tile_info));
            }
        }
        else if (type == "modify_item") {
            int item_id = cmd.payload.get("id", -1).asInt();
            std::string action = cmd.payload.get("action", "").asString();
            bool value = cmd.payload.get("value", true).asBool();

            df::item* item = df::item::find(item_id);
            if (item) {
                if (action == "dump") item->flags.bits.dump = value;
                else if (action == "forbid") item->flags.bits.forbid = value;
                else if (action == "melt") item->flags.bits.melt = value;
                else if (action == "hide") item->flags.bits.hidden = value;
                player.viewport_dirty = true;
            }
        }
        else if (type == "job_cancel" || type == "job_suspend" || type == "job_resume") {
            int job_id = cmd.payload.get("id", -1).asInt();
            df::job* job = find_job(job_id);
            if (job) {
                if (type == "job_cancel") {
                    Job::removeJob(job);
                } else if (type == "job_suspend") {
                    job->flags.bits.suspend = true;
                } else if (type == "job_resume") {
                    job->flags.bits.suspend = false;
                }
                player.viewport_dirty = true;
            }
        }
        else if (type == "workshop_add_task" || type == "workshop_remove_task" || type == "workshop_set_repeat") {
            int bld_id = cmd.payload.get("building_id", -1).asInt();
            int job_id = cmd.payload.get("job_id", -1).asInt();
            std::string job_type_str = cmd.payload.get("job_type", "").asString();
            bool repeat = cmd.payload.get("repeat", false).asBool();
            df::building* bld = df::building::find(bld_id);
            if (bld) {
                if (type == "workshop_add_task" && !job_type_str.empty()) {
                    try {
                        df::job_type jtype = (df::job_type)std::stoi(job_type_str); // expects numeric string
                        // Use modern job allocation
                        df::job* job = new df::job(); // Or df::allocate<df::job>() if available, but new is standard for DFHack structs usually
                        if (job) {
                            job->job_type = jtype;
                            job->pos = df::coord(bld->centerx, bld->centery, bld->z);
                            job->flags.bits.repeat = repeat;
                            
                            // Link job
                            Job::linkIntoWorld(job);
                            
                            // Add to building
                            bld->jobs.push_back(job);
                            auto ref = df::allocate<df::general_ref_building_holderst>();
                            ref->building_id = bld->id;
                            job->general_refs.push_back(ref);
                        }
                    } catch (...) {
                        DEBUG(status, Core::getInstance().getConsole()).print("Invalid job type string: %s\n", job_type_str.c_str());
                    }
                } else if (type == "workshop_remove_task" && job_id != -1) {
                    for (auto it = bld->jobs.begin(); it != bld->jobs.end(); ++it) {
                        if ((*it)->id == job_id) {
                            Job::removeJob(*it);
                            bld->jobs.erase(it);
                            break;
                        }
                    }
                } else if (type == "workshop_set_repeat" && job_id != -1) {
                    for (auto job : bld->jobs) {
                        if (job->id == job_id) {
                            job->flags.bits.repeat = repeat;
                            break;
                        }
                    }
                }
                player.viewport_dirty = true;
            }
        }
        // TODO: Implement "query" command for inspecting tiles
    }
        // Noble assignment
        else if (type == "assign_noble") {
            int unit_id = cmd.payload.get("unit_id", -1).asInt();
            int position_id = cmd.payload.get("position_id", -1).asInt();
            if (unit_id != -1 && position_id != -1) {
                df::unit* unit = df::unit::find(unit_id);
                if (unit) {
                    // Find the position and assign
                    for (auto pos : world->positions.own) {
                        if (pos->id == position_id) {
                            pos->assigned = unit_id;
                            player.viewport_dirty = true;
                            break;
                        }
                    }
                }
            }
        }
        // Labor toggles
        else if (type == "toggle_labor") {
            int unit_id = cmd.payload.get("unit_id", -1).asInt();
            int labor_id = cmd.payload.get("labor_id", -1).asInt();
            bool enable = cmd.payload.get("enable", true).asBool();
            if (unit_id != -1 && labor_id != -1) {
                df::unit* unit = df::unit::find(unit_id);
                if (unit && unit->status.labors.size() > labor_id) {
                    unit->status.labors[labor_id] = enable;
                    player.viewport_dirty = true;
                }
            }
        }
        // Read dwarf skills
        else if (type == "read_skills") {
            int unit_id = cmd.payload.get("unit_id", -1).asInt();
            if (unit_id != -1) {
                df::unit* unit = df::unit::find(unit_id);
                if (unit) {
                    Json::Value skills_json;
                    for (auto skill : unit->status.current_soul->skills) {
                        Json::Value skill_obj;
                        skill_obj["id"] = skill->id;
                        skill_obj["rating"] = skill->rating;
                        skill_obj["experience"] = skill->experience;
                        skills_json.append(skill_obj);
                    }
                    Json::FastWriter writer;
                    server.send(player.id, writer.write(skills_json));
                }
            }
        }
        // Set dwarf room assignments
        else if (type == "assign_room") {
            int unit_id = cmd.payload.get("unit_id", -1).asInt();
            int room_id = cmd.payload.get("room_id", -1).asInt();
            if (unit_id != -1 && room_id != -1) {
                df::unit* unit = df::unit::find(unit_id);
                df::building* room = df::building::find(room_id);
                if (unit && room) {
                    // Clear previous owner if any
                    if (room->owner) {
                        auto& owned = room->owner->owned_buildings;
                        owned.erase(std::remove(owned.begin(), owned.end(), room), owned.end());
                        room->owner = nullptr;
                        room->owner_id = -1;
                    }
                    
                    // Assign new owner
                    room->owner = unit;
                    room->owner_id = unit->id;
                    unit->owned_buildings.push_back(room);
                    
                    player.viewport_dirty = true;
                }
            }
        }
        // Military UI actions
        else if (type == "create_squad") {
            int assignment_id = cmd.payload.get("assignment_id", -1).asInt();
            // assignment_id is often used in the UI to track which uniform/setup to use, 
            // but for a basic "Create Squad" we just need to make one.
            
            if (df::global::ui && df::global::ui->main.fortress_entity) {
                df::historical_entity* entity = df::historical_entity::find(df::global::ui->main.fortress_entity->id);
                if (entity) {
                    df::squad* squad = new df::squad();
                    
                    // Generate ID (simple max+1 strategy to avoid dependency on unknown globals)
                    int next_id = 0;
                    for (auto s : df::global::world->squads.all) {
                        if (s->id >= next_id) next_id = s->id + 1;
                    }
                    squad->id = next_id;
                    
                    squad->entity_id = entity->id;
                    
                    // Initialize positions (standard 10 for a squad)
                    for (int i = 0; i < 10; ++i) {
                        df::squad_position* pos = new df::squad_position();
                        pos->occupant = -1;
                        squad->positions.push_back(pos);
                    }
                    
                    // Add to world and entity
                    df::global::world->squads.all.push_back(squad);
                    entity->squads.push_back(squad->id);
                    
                    // Set default name (optional, DF often generates one)
                    // squad->name.first_name = "The Squad"; 
                    
                    player.viewport_dirty = true;
                }
            }
        }
        else if (type == "assign_dwarf_to_squad") {
            int unit_id = cmd.payload.get("unit_id", -1).asInt();
            int squad_id = cmd.payload.get("squad_id", -1).asInt();
            int squad_pos = cmd.payload.get("squad_pos", -1).asInt();
            if (unit_id != -1 && squad_id != -1) {
                df::squad* squad = df::squad::find(squad_id);
                if (squad && squad_pos >= 0 && squad_pos < (int)squad->positions.size()) {
                    squad->positions[squad_pos]->occupant = unit_id;
                    player.viewport_dirty = true;
                }
            }
        }
        else if (type == "set_squad_alert") {
            int squad_id = cmd.payload.get("squad_id", -1).asInt();
            int alert_id = cmd.payload.get("alert_id", -1).asInt();
            if (squad_id != -1 && alert_id != -1) {
                df::squad* squad = df::squad::find(squad_id);
                if (squad) {
                    squad->cur_alert = alert_id;
                    player.viewport_dirty = true;
                }
            }
        }
        else if (type == "assign_schedule_order") {
            int squad_id = cmd.payload.get("squad_id", -1).asInt();
            int alert_id = cmd.payload.get("alert_id", -1).asInt();
            int month = cmd.payload.get("month", -1).asInt();
            int order_id = cmd.payload.get("order_id", -1).asInt();
            if (squad_id != -1 && alert_id != -1 && month != -1 && order_id != -1) {
                df::squad* squad = df::squad::find(squad_id);
                if (squad && squad->schedule.size() > alert_id && squad->schedule[alert_id]->orders.size() > month) {
                    squad->schedule[alert_id]->orders[month] = order_id;
                    player.viewport_dirty = true;
                }
            }
        }
        else if (type == "assign_uniform") {
            int squad_id = cmd.payload.get("squad_id", -1).asInt();
            int uniform_id = cmd.payload.get("uniform_id", -1).asInt();
            int pos = cmd.payload.get("pos", -1).asInt();
            if (squad_id != -1 && uniform_id != -1 && pos != -1) {
                df::squad* squad = df::squad::find(squad_id);
                if (squad && squad->uniforms.size() > pos) {
                    squad->uniforms[pos] = uniform_id;
                    player.viewport_dirty = true;
                }
            }
        }
        else if (type == "assign_equipment_item") {
            int squad_id = cmd.payload.get("squad_id", -1).asInt();
            int pos = cmd.payload.get("pos", -1).asInt();
            int item_id = cmd.payload.get("item_id", -1).asInt();
            if (squad_id != -1 && pos != -1 && item_id != -1) {
                df::squad* squad = df::squad::find(squad_id);
                if (squad && squad->equipment.size() > pos) {
                    squad->equipment[pos]->item_id = item_id;
                    player.viewport_dirty = true;
                }
            }
        }
        else if (type == "squad_kill_order") {
            int squad_id = cmd.payload.get("squad_id", -1).asInt();
            int target_unit_id = cmd.payload.get("target_unit_id", -1).asInt();
            if (squad_id != -1 && target_unit_id != -1) {
                df::squad* squad = df::squad::find(squad_id);
                df::unit* target = df::unit::find(target_unit_id);
                if (squad && target) {
                    // Issue kill order: add to squad's orders
                    auto order = new df::squad_order();
                    order->order_type = df::squad_order_type::KillTarget;
                    order->target_unit_id = target_unit_id;
                    squad->orders.push_back(order);
                    player.viewport_dirty = true;
                }
            }
        }
        else if (type == "squad_move_order") {
            int squad_id = cmd.payload.get("squad_id", -1).asInt();
            int x = cmd.payload.get("x", -1).asInt();
            int y = cmd.payload.get("y", -1).asInt();
            int z = cmd.payload.get("z", -1).asInt();
            if (squad_id != -1 && x != -1 && y != -1 && z != -1) {
                df::squad* squad = df::squad::find(squad_id);
                if (squad) {
                    auto order = new df::squad_order();
                    order->order_type = df::squad_order_type::Move;
                    order->pos = df::coord(x, y, z);
                    squad->orders.push_back(order);
                    player.viewport_dirty = true;
                }
            }
        }
    }
}

// Helper to create default filters for buildings
std::vector<df::job_item*> create_building_filters(df::building_type type, int subtype) {
    std::vector<df::job_item*> filters;
    df::job_item* filter = new df::job_item();
    filter->quantity = 1;
    
    // Basic defaults - can be expanded
    if (type == df::building_type::Construction) {
        filter->item_type = df::item_type::BLOCKS; // Default to blocks for now
    } else if (type == df::building_type::Bed) {
        filter->item_type = df::item_type::BED;
    } else if (type == df::building_type::Chair) {
        filter->item_type = df::item_type::CHAIR;
    } else if (type == df::building_type::Table) {
        filter->item_type = df::item_type::TABLE;
    } else if (type == df::building_type::Coffin) {
        filter->item_type = df::item_type::COFFIN;
    } else if (type == df::building_type::Door) {
        filter->item_type = df::item_type::DOOR;
    } else if (type == df::building_type::Box) {
        filter->item_type = df::item_type::BOX;
    } else if (type == df::building_type::Cabinet) {
        filter->item_type = df::item_type::CABINET;
    } else if (type == df::building_type::Statue) {
        filter->item_type = df::item_type::STATUE;
    } else if (type == df::building_type::Weaponrack) {
        filter->item_type = df::item_type::WEAPONRACK;
    } else if (type == df::building_type::Armorstand) {
        filter->item_type = df::item_type::ARMORSTAND;
    } else if (type == df::building_type::Workshop) {
        if (subtype == df::workshop_type::MetalsmithsForge || subtype == df::workshop_type::MagmaForge) {
             filter->item_type = df::item_type::ANVIL;
        } else if (subtype == df::workshop_type::Ashery) {
             filter->item_type = df::item_type::BLOCKS;
             // Ashery also needs a bucket and barrel, but usually the first item is the construction material.
             // We'll stick to blocks for the primary material.
        } else if (subtype == df::workshop_type::SoapMakers) {
             filter->item_type = df::item_type::BUCKET; // Soap maker needs bucket + building material
             // This is complex. For now, we assume the user has blocks.
             filter->item_type = df::item_type::BLOCKS;
        } else {
             filter->item_type = df::item_type::BLOCKS;
        }
    } else if (type == df::building_type::Furnace) {
        filter->item_type = df::item_type::BLOCKS; // Most furnaces use blocks/stone
    } else if (type == df::building_type::Trap) {
        if (subtype == df::trap_type::Lever) {
            filter->item_type = df::item_type::TRAPCOMP; // Mechanisms
            filter->mat_type = 0; // Any material
        } else if (subtype == df::trap_type::CageTrap) {
            filter->item_type = df::item_type::CAGE;
        } else {
            filter->item_type = df::item_type::TRAPCOMP; // Mechanisms for most traps
        }
    } else if (type == df::building_type::SiegeEngine) {
        filter->item_type = df::item_type::WOOD; // Logs? No, usually parts.
        // Siege engines are built from wood logs usually.
        filter->item_type = df::item_type::WOOD;
    } else {
        // Default fallback
        filter->item_type = df::item_type::NONE; // Let DF decide or fail gracefully
    }

    filters.push_back(filter);
    return filters;
}

void create_building(PlayerContext& player, df::coord pos, std::string type_str, std::string subtype_str, int width, int height, int direction) {
    df::building_type type = df::building_type::NONE;
    int subtype = -1;
    int custom = -1;

    // Map strings to types
    if (type_str == "wall") { type = df::building_type::Construction; subtype = df::construction_type::Wall; }
    else if (type_str == "floor") { type = df::building_type::Construction; subtype = df::construction_type::Floor; }
    else if (type_str == "ramp") { type = df::building_type::Construction; subtype = df::construction_type::Ramp; }
    else if (type_str == "up_stair") { type = df::building_type::Construction; subtype = df::construction_type::UpStair; }
    else if (type_str == "down_stair") { type = df::building_type::Construction; subtype = df::construction_type::DownStair; }
    else if (type_str == "up_down_stair") { type = df::building_type::Construction; subtype = df::construction_type::UpDownStair; }
    else if (type_str == "fortification") { type = df::building_type::Construction; subtype = df::construction_type::Fortification; }
    else if (type_str == "bed") type = df::building_type::Bed;
    else if (type_str == "chair") type = df::building_type::Chair;
    else if (type_str == "table") type = df::building_type::Table;
    else if (type_str == "coffin") type = df::building_type::Coffin;
    else if (type_str == "door") type = df::building_type::Door;
    else if (type_str == "box") type = df::building_type::Box;
    else if (type_str == "cabinet") type = df::building_type::Cabinet;
    else if (type_str == "statue") type = df::building_type::Statue;
    else if (type_str == "weaponrack") type = df::building_type::Weaponrack;
    else if (type_str == "armorstand") type = df::building_type::Armorstand;
    else if (type_str == "workshop") {
        type = df::building_type::Workshop;
        if (subtype_str == "Masons") subtype = df::workshop_type::Masons;
        else if (subtype_str == "Carpenters") subtype = df::workshop_type::Carpenters;
        else if (subtype_str == "Farmers") subtype = df::workshop_type::Farmers;
        else if (subtype_str == "Craftsdwarfs") subtype = df::workshop_type::Craftsdwarfs;
        else if (subtype_str == "Jewelers") subtype = df::workshop_type::Jewelers;
        else if (subtype_str == "MetalsmithsForge") subtype = df::workshop_type::MetalsmithsForge;
        else if (subtype_str == "MagmaForge") subtype = df::workshop_type::MagmaForge;
        else if (subtype_str == "Bowyers") subtype = df::workshop_type::Bowyers;
        else if (subtype_str == "Mechanics") subtype = df::workshop_type::Mechanics;
        else if (subtype_str == "Siege") subtype = df::workshop_type::Siege;
        else if (subtype_str == "Butchers") subtype = df::workshop_type::Butchers;
        else if (subtype_str == "Leatherworks") subtype = df::workshop_type::Leatherworks;
        else if (subtype_str == "Tanners") subtype = df::workshop_type::Tanners;
        else if (subtype_str == "Clothiers") subtype = df::workshop_type::Clothiers;
        else if (subtype_str == "Fishery") subtype = df::workshop_type::Fishery;
        else if (subtype_str == "Still") subtype = df::workshop_type::Still;
        else if (subtype_str == "Loom") subtype = df::workshop_type::Loom;
        else if (subtype_str == "Quern") subtype = df::workshop_type::Quern;
        else if (subtype_str == "Kennels") subtype = df::workshop_type::Kennels;
        else if (subtype_str == "Kitchen") subtype = df::workshop_type::Kitchen;
        else if (subtype_str == "Ashery") subtype = df::workshop_type::Ashery;
        else if (subtype_str == "Dyers") subtype = df::workshop_type::Dyers; // Corrected enum
        else if (subtype_str == "Millstone") subtype = df::workshop_type::Millstone;
        else if (!subtype_str.empty()) {
             try { subtype = std::stoi(subtype_str); } catch(...) { subtype = -1; }
        }
    }
    else if (type_str == "furnace") {
        type = df::building_type::Furnace;
        if (subtype_str == "WoodFurnace") subtype = df::furnace_type::WoodFurnace;
        else if (subtype_str == "Smelter") subtype = df::furnace_type::Smelter;
        else if (subtype_str == "GlassFurnace") subtype = df::furnace_type::GlassFurnace;
        else if (subtype_str == "Kiln") subtype = df::furnace_type::Kiln;
        else if (subtype_str == "MagmaSmelter") subtype = df::furnace_type::MagmaSmelter;
        else if (subtype_str == "MagmaGlassFurnace") subtype = df::furnace_type::MagmaGlassFurnace; // Corrected enum
        else if (subtype_str == "MagmaKiln") subtype = df::furnace_type::MagmaKiln;
        else if (!subtype_str.empty()) {
             try { subtype = std::stoi(subtype_str); } catch(...) { subtype = -1; }
        }
    }
    else if (type_str == "trap") {
        type = df::building_type::Trap;
        if (subtype_str == "Lever") subtype = df::trap_type::Lever;
        else if (subtype_str == "PressurePlate") subtype = df::trap_type::PressurePlate;
        else if (subtype_str == "CageTrap") subtype = df::trap_type::CageTrap;
        else if (subtype_str == "StoneFallTrap") subtype = df::trap_type::StoneFallTrap;
        else if (subtype_str == "WeaponTrap") subtype = df::trap_type::WeaponTrap;
        else if (subtype_str == "TrackStop") subtype = df::trap_type::TrackStop;
        else if (!subtype_str.empty()) {
             try { subtype = std::stoi(subtype_str); } catch(...) { subtype = -1; }
        }
    }
    else if (type_str == "gear_assembly") type = df::building_type::GearAssembly;
    else if (type_str == "axle_horizontal") type = df::building_type::AxleHorizontal;
    else if (type_str == "axle_vertical") type = df::building_type::AxleVertical;
    else if (type_str == "water_wheel") type = df::building_type::WaterWheel;
    else if (type_str == "windmill") type = df::building_type::Windmill;
    else if (type_str == "screw_pump") type = df::building_type::ScrewPump;
    else if (type_str == "bridge") type = df::building_type::Bridge;
    else if (type_str == "well") type = df::building_type::Well;
    else if (type_str == "siege_engine") type = df::building_type::SiegeEngine;
    else if (type_str == "road_dirt") type = df::building_type::RoadDirt;
    else if (type_str == "road_paved") type = df::building_type::RoadPaved;
    else if (type_str == "shop") type = df::building_type::Shop;
    else if (type_str == "trade_depot") type = df::building_type::TradeDepot;
    else if (type_str == "farm_plot") type = df::building_type::FarmPlot;
    
    if (type != df::building_type::NONE) {
        // Check occupancy first
        df::map_block* block = Maps::getTileBlock(pos.x, pos.y, pos.z);
        if (block) {
            int lx = pos.x & 15;
            int ly = pos.y & 15;
            if (block->designation[lx][ly].bits.flow_size > 0) {
                // Magma/Water check could be here
            }
            // Basic occupancy check (very simplified)
            if (block->occupancy[lx][ly].bits.building > 0) {
                 DEBUG(status, Core::getInstance().getConsole()).print("Tile occupied at (%d, %d, %d)\n", pos.x, pos.y, pos.z);
                 return;
            }
        }

        df::building* bld = Buildings::allocInstance(pos, type, subtype, custom);
        if (bld) {
            // Set size if provided, otherwise use default
            if (width > 0 && height > 0) {
                // Some buildings have fixed size, setSize handles validation
                df::coord2d size(width, height);
                Buildings::setSize(bld, size, direction);
            } else {
                // Try to get correct size
                df::coord2d size, center;
                if (Buildings::getCorrectSize(size, center, type, subtype, custom, direction)) {
                    Buildings::setSize(bld, size, direction);
                }
            }

            std::vector<df::job_item*> filters = create_building_filters(type, subtype);
            if (Buildings::constructWithFilters(bld, filters)) {
                // Success
                player.viewport_dirty = true;
            } else {
                // Failed to construct
                // Clean up filters? constructWithFilters claims them if successful, but if failed?
                // Docs say "Filter objects are claimed and possibly destroyed in any case."
                // So we don't need to delete them manually.
                DEBUG(status, Core::getInstance().getConsole()).print("Failed to construct building at (%d, %d, %d)\n", pos.x, pos.y, pos.z);
                // If failed, we should probably dealloc the building?
                // Buildings::deallocInstance(bld); // If this exists? Or just delete bld?
                // Usually constructWithFilters handles cleanup on failure or leaves it in a state where we can delete.
                delete bld;
            }
        }
    }
}


// Placeholder for Player Context initialization
void init_player_contexts() {
    players.clear();
    DEBUG(status, Core::getInstance().getConsole()).print("Player contexts initialized.\n");
}

static int global_last_event_id = 0;

// Placeholder for broadcasting updates
void broadcast_delta_updates() {
    // Encode state for each player
    for (auto& pair : players) {
        PlayerContext& player = pair.second;
        
        // 1. Tiles
        bool game_running = df::global::pause_state && !(*df::global::pause_state);
        
        if (player.viewport_dirty || game_running || player.last_tiles.empty()) {
            std::vector<int> current_tiles = encode_tiles_for(player.view_x + 40, player.view_y + 12, player.view_z, 80, 25);
            
            if (current_tiles != player.last_tiles) {
                if (player.last_tiles.empty() || player.viewport_dirty) {
                    // Full update
                    Json::Value tile_array = Json::arrayValue;
                    for (int val : current_tiles) {
                        tile_array.append(val);
                    }
                    Json::Value update_msg;
                    update_msg["type"] = "map_update";
                    update_msg["tiles"] = tile_array;
                    server.send(player.id, update_msg);
                } else {
                    // Diff update
                    Json::Value diff = Json::arrayValue;
                    int num_tiles = current_tiles.size() / 4;
                    for (int i = 0; i < num_tiles; ++i) {
                        int base = i * 4;
                        if (current_tiles[base] != player.last_tiles[base] ||
                            current_tiles[base+1] != player.last_tiles[base+1] ||
                            current_tiles[base+2] != player.last_tiles[base+2] ||
                            current_tiles[base+3] != player.last_tiles[base+3]) {
                            
                            diff.append(i);
                            diff.append(current_tiles[base]);
                            diff.append(current_tiles[base+1]);
                            diff.append(current_tiles[base+2]);
                            diff.append(current_tiles[base+3]);
                        }
                    }
                    
                    if (diff.size() > 0) {
                        Json::Value update_msg;
                        update_msg["type"] = "map_diff";
                        update_msg["changes"] = diff;
                        server.send(player.id, update_msg);
                    }
                }
                player.last_tiles = current_tiles;
            }
            player.viewport_dirty = false;
        }

        // 2. UI State
        if (player.ui_dirty) {
            Json::Value ui_update = encode_ui_state_for(player);
            if (!ui_update.isNull()) {
                server.send(player.id, ui_update);
            }
            player.ui_dirty = false;
        }
    }

    // 3. Global Events (broadcast to all)
    Json::Value events = encode_new_events(global_last_event_id);
    if (events.isArray() && events.size() > 0) {
        Json::Value event_msg;
        event_msg["type"] = "events";
        event_msg["data"] = events;
        server.broadcast(event_msg);
    }
}


static command_result do_command(color_ostream &out, std::vector<string> &parameters) {
    if (parameters.empty()) {
        out.print("Co-op Server is %s\n", is_enabled ? "active" : "inactive");
    }
    return CR_OK;
}

DFhackCExport command_result plugin_init(color_ostream &out, std::vector<PluginCommand> &commands) {
    commands.push_back(PluginCommand(
        "coopserver",
        "DF Co-Op Server Control",
        do_command));
    return CR_OK;
}

DFhackCExport command_result plugin_shutdown(color_ostream &out) {
    DEBUG(status, out).print("shutting down %s\n", plugin_name);
    server.stop();
    return CR_OK;
}

DFhackCExport command_result plugin_enable(color_ostream &out, bool enable) {
    if (enable != is_enabled) {
        is_enabled = enable;
        DEBUG(status, out).print("%s plugin\n", enable ? "enabled" : "disabled");
        
        if (enable) {
            start_websocket_server();
            init_player_contexts();
        } else {
            server.stop();
            players.clear();
            DEBUG(status, out).print("WebSocket server stopped and players cleared\n");
        }
    }
    return CR_OK;
}

DFhackCExport command_result plugin_onstatechange(color_ostream &out, state_change_event event) {
    switch (event) {
        case SC_WORLD_LOADED:
            load_persistence(out);
            break;
        case SC_WORLD_UNLOADED:
            // Cleanup
            break;
        default:
            break;
    }
    return CR_OK;
}

static bool host_wants_pause = false;
static bool last_enforced_pause_state = false;
static int frame_counter = 0;

DFhackCExport command_result plugin_onupdate(color_ostream &out) {
    if (!is_enabled)
        return CR_OK;

    server.process_events();
    process_command_queue();

    // Pause Arbitration
    if (df::global::pause_state) {
        bool current_real_pause = *df::global::pause_state;
        
        // Detect host manual toggle (spacebar)
        // If the state changed and it wasn't us who changed it last frame
        if (current_real_pause != last_enforced_pause_state) {
            host_wants_pause = current_real_pause;
        }

        bool any_client_pause = false;
        for (const auto& pair : players) {
            if (pair.second.wants_pause) {
                any_client_pause = true;
                break;
            }
        }

        bool should_pause = host_wants_pause || any_client_pause;
        
        if (current_real_pause != should_pause) {
            *df::global::pause_state = should_pause;
        }
        last_enforced_pause_state = should_pause;
    }

    // Throttle updates to ~10Hz (assuming 60FPS game loop)
    if (++frame_counter >= 6) {
        frame_counter = 0;
        broadcast_delta_updates();
    }
    
    return CR_OK;
}

// RPC exposure placeholder (will be replaced with WebSocket)
// Based on rpc_example.cpp pattern
/*
DFhackCExport RPCService *plugin_rpcconnect(color_ostream &out) {
    // RPCService *svc = new RPCService();
    // svc->addFunction("SomeFunction", SomeFunction);
    // return svc;
    return nullptr;
}
*/

// Persistent data loading placeholder
// Based on persistent_per_save_example.cpp pattern
static const string CONFIG_KEY = string(plugin_name) + "/config";
static PersistentDataItem config;

void load_persistence(color_ostream &out) {
    // Use Persistence module correctly
    config = World::GetPersistentData(CONFIG_KEY);
    if (!config.isValid()) {
        DEBUG(status, out).print("No persistent data found, creating new.\n");
        bool is_new = true;
        config = World::GetPersistentData(CONFIG_KEY, &is_new);
    }
}

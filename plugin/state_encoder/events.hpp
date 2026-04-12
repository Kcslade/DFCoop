#pragma once
#include "json/json.h"

// Original global event encoder (announcements only — always global)
Json::Value encode_new_announcements(int& last_event_id);

// Per-player viewport-filtered unit and item snapshots
Json::Value encode_viewport_entities(int view_x, int view_y, int view_z, int width, int height);

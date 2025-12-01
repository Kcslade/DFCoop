#pragma once

#include <string>
#include <functional>
#include <vector>
#include <queue>
#include <mutex>
#include <thread>
#include <map>
#include <memory>

#include "json/json.h"

class WSServer {
public:
    using ClientID = int;

    WSServer();
    ~WSServer();

    // Start the server on the specified port (non-blocking)
    void start(int port);

    // Stop the server
    void stop();

    // Broadcast a JSON message to all connected clients
    void broadcast(const Json::Value& message);

    // Send a JSON message to a specific client
    void send(ClientID id, const Json::Value& message);

    // Callbacks (set these before starting)
    std::function<void(ClientID)> on_connect;
    std::function<void(ClientID)> on_disconnect;
    std::function<void(ClientID, const std::string&)> on_message;

    // Process the event queue (call this from the main DF thread, e.g., in plugin_onupdate)
    void process_events();

private:
    struct Event {
        enum Type { CONNECT, DISCONNECT, MESSAGE } type;
        ClientID client_id;
        std::string payload;
    };

    std::queue<Event> event_queue;
    std::mutex queue_mutex;

    void enqueue_event(Event e);

    // Internal implementation details (PIMPL to hide networking headers)
    class Impl;
    std::unique_ptr<Impl> impl;
};

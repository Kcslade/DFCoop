#include "ws_server.hpp"
#include "Core.h"
#include "Debug.h"

#include <iostream>
#include <thread>
#include <atomic>
#include <vector>
#include <string>
#include <sstream>
#include <algorithm>
#include <cstring>
#include <map>
#include <mutex>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <arpa/inet.h>
#define SOCKET int
#define INVALID_SOCKET -1
#define SOCKET_ERROR -1
#define closesocket close
#endif

namespace {

// --- SHA1 Implementation ---
struct SHA1Context {
    uint32_t state[5];
    uint32_t count[2];
    unsigned char buffer[64];
};

void SHA1Transform(uint32_t state[5], const unsigned char buffer[64]) {
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
    uint32_t block[16];
    for (int i = 0; i < 16; i++) {
        block[i] = (buffer[i * 4] << 24) | (buffer[i * 4 + 1] << 16) | (buffer[i * 4 + 2] << 8) | buffer[i * 4 + 3];
    }
    auto rol = [](uint32_t value, int bits) { return (value << bits) | (value >> (32 - bits)); };
    auto blk = [&](int i) {
        block[i & 15] = rol(block[(i + 13) & 15] ^ block[(i + 8) & 15] ^ block[(i + 2) & 15] ^ block[i & 15], 1);
        return block[i & 15];
    };
    auto R0 = [&](uint32_t v, uint32_t &w, uint32_t x, uint32_t y, uint32_t &z, int i) {
        z += ((w & (x ^ y)) ^ y) + block[i] + 0x5A827999 + rol(v, 5); w = rol(w, 30);
    };
    auto R1 = [&](uint32_t v, uint32_t &w, uint32_t x, uint32_t y, uint32_t &z, int i) {
        z += ((w & (x ^ y)) ^ y) + blk(i) + 0x5A827999 + rol(v, 5); w = rol(w, 30);
    };
    auto R2 = [&](uint32_t v, uint32_t &w, uint32_t x, uint32_t y, uint32_t &z, int i) {
        z += (w ^ x ^ y) + blk(i) + 0x6ED9EBA1 + rol(v, 5); w = rol(w, 30);
    };
    auto R3 = [&](uint32_t v, uint32_t &w, uint32_t x, uint32_t y, uint32_t &z, int i) {
        z += (((w | x) & y) | (w & x)) + blk(i) + 0x8F1BBCDC + rol(v, 5); w = rol(w, 30);
    };
    auto R4 = [&](uint32_t v, uint32_t &w, uint32_t x, uint32_t y, uint32_t &z, int i) {
        z += (w ^ x ^ y) + blk(i) + 0xCA62C1D6 + rol(v, 5); w = rol(w, 30);
    };

    R0(a, b, c, d, e, 0); R0(e, a, b, c, d, 1); R0(d, e, a, b, c, 2); R0(c, d, e, a, b, 3);
    R0(b, c, d, e, a, 4); R0(a, b, c, d, e, 5); R0(e, a, b, c, d, 6); R0(d, e, a, b, c, 7);
    R0(c, d, e, a, b, 8); R0(b, c, d, e, a, 9); R0(a, b, c, d, e, 10); R0(e, a, b, c, d, 11);
    R0(d, e, a, b, c, 12); R0(c, d, e, a, b, 13); R0(b, c, d, e, a, 14); R0(a, b, c, d, e, 15);
    R1(e, a, b, c, d, 16); R1(d, e, a, b, c, 17); R1(c, d, e, a, b, 18); R1(b, c, d, e, a, 19);
    R2(a, b, c, d, e, 20); R2(e, a, b, c, d, 21); R2(d, e, a, b, c, 22); R2(c, d, e, a, b, 23);
    R2(b, c, d, e, a, 24); R2(a, b, c, d, e, 25); R2(e, a, b, c, d, 26); R2(d, e, a, b, c, 27);
    R2(c, d, e, a, b, 28); R2(b, c, d, e, a, 29); R2(a, b, c, d, e, 30); R2(e, a, b, c, d, 31);
    R2(d, e, a, b, c, 32); R2(c, d, e, a, b, 33); R2(b, c, d, e, a, 34); R2(a, b, c, d, e, 35);
    R2(e, a, b, c, d, 36); R2(d, e, a, b, c, 37); R2(c, d, e, a, b, 38); R2(b, c, d, e, a, 39);
    R3(a, b, c, d, e, 40); R3(e, a, b, c, d, 41); R3(d, e, a, b, c, 42); R3(c, d, e, a, b, 43);
    R3(b, c, d, e, a, 44); R3(a, b, c, d, e, 45); R3(e, a, b, c, d, 46); R3(d, e, a, b, c, 47);
    R3(c, d, e, a, b, 48); R3(b, c, d, e, a, 49); R3(a, b, c, d, e, 50); R3(e, a, b, c, d, 51);
    R3(d, e, a, b, c, 52); R3(c, d, e, a, b, 53); R3(b, c, d, e, a, 54); R3(a, b, c, d, e, 55);
    R3(e, a, b, c, d, 56); R3(d, e, a, b, c, 57); R3(c, d, e, a, b, 58); R3(b, c, d, e, a, 59);
    R4(a, b, c, d, e, 60); R4(e, a, b, c, d, 61); R4(d, e, a, b, c, 62); R4(c, d, e, a, b, 63);
    R4(b, c, d, e, a, 64); R4(a, b, c, d, e, 65); R4(e, a, b, c, d, 66); R4(d, e, a, b, c, 67);
    R4(c, d, e, a, b, 68); R4(b, c, d, e, a, 69); R4(a, b, c, d, e, 70); R4(e, a, b, c, d, 71);
    R4(d, e, a, b, c, 72); R4(c, d, e, a, b, 73); R4(b, c, d, e, a, 74); R4(a, b, c, d, e, 75);
    R4(e, a, b, c, d, 76); R4(d, e, a, b, c, 77); R4(c, d, e, a, b, 78); R4(b, c, d, e, a, 79);

    state[0] += a; state[1] += b; state[2] += c; state[3] += d; state[4] += e;
}

void SHA1Init(SHA1Context* context) {
    context->state[0] = 0x67452301; context->state[1] = 0xEFCDAB89;
    context->state[2] = 0x98BADCFE; context->state[3] = 0x10325476;
    context->state[4] = 0xC3D2E1F0;
    context->count[0] = context->count[1] = 0;
}

void SHA1Update(SHA1Context* context, const unsigned char* data, uint32_t len) {
    uint32_t i, j;
    j = (context->count[0] >> 3) & 63;
    if ((context->count[0] += len << 3) < (len << 3)) context->count[1]++;
    context->count[1] += (len >> 29);
    if ((j + len) > 63) {
        memcpy(&context->buffer[j], data, (i = 64 - j));
        SHA1Transform(context->state, context->buffer);
        for (; i + 63 < len; i += 64) SHA1Transform(context->state, &data[i]);
        j = 0;
    } else i = 0;
    memcpy(&context->buffer[j], &data[i], len - i);
}

void SHA1Final(unsigned char digest[20], SHA1Context* context) {
    unsigned char finalcount[8];
    for (int i = 0; i < 8; i++) finalcount[i] = (unsigned char)((context->count[(i >= 4 ? 0 : 1)] >> ((3 - (i & 3)) * 8)) & 255);
    unsigned char c = 0200;
    SHA1Update(context, &c, 1);
    while ((context->count[0] & 504) != 448) { c = 0000; SHA1Update(context, &c, 1); }
    SHA1Update(context, finalcount, 8);
    for (int i = 0; i < 20; i++) {
        digest[i] = (unsigned char)((context->state[i >> 2] >> ((3 - (i & 3)) * 8)) & 255);
    }
}

// --- Base64 Implementation ---
static const std::string base64_chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64_encode(unsigned char const* bytes_to_encode, unsigned int in_len) {
    std::string ret;
    int i = 0, j = 0;
    unsigned char char_array_3[3], char_array_4[4];

    while (in_len--) {
        char_array_3[i++] = *(bytes_to_encode++);
        if (i == 3) {
            char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
            char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
            char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
            char_array_4[3] = char_array_3[2] & 0x3f;
            for (i = 0; (i < 4); i++) ret += base64_chars[char_array_4[i]];
            i = 0;
        }
    }
    if (i) {
        for (j = i; j < 3; j++) char_array_3[j] = '\0';
        char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
        char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
        char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
        char_array_4[3] = char_array_3[2] & 0x3f;
        for (j = 0; (j < i + 1); j++) ret += base64_chars[char_array_4[j]];
        while (i++ < 3) ret += '=';
    }
    return ret;
}

} // namespace

class WSServer::Impl {
public:
    static constexpr int MAX_CLIENTS = 16; // Connection limit

    Impl(WSServer* parent) : parent(parent), running(false), next_client_id(1) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }

    ~Impl() {
        stop();
#ifdef _WIN32
        WSACleanup();
#endif
    }

    void start(int port) {
        if (running) return;
        running = true;
        server_thread = std::thread(&Impl::run, this, port);
    }

    void stop() {
        running = false;
        if (listen_socket != INVALID_SOCKET) {
            closesocket(listen_socket);
            listen_socket = INVALID_SOCKET;
        }
        if (server_thread.joinable()) {
            server_thread.join();
        }
        
        // Close all client sockets to unblock recv in detached threads
        {
            std::lock_guard<std::mutex> lock(clients_mutex);
            for (auto& pair : clients) {
                closesocket(pair.second.socket);
            }
            clients.clear();
        }

        // Wait for detached threads to finish (they check running flag and closed sockets)
        auto start_time = std::chrono::steady_clock::now();
        while (active_client_threads > 0) {
            if (std::chrono::steady_clock::now() - start_time > std::chrono::seconds(5)) break;
            std::this_thread::yield();
        }
    }

    void broadcast(const Json::Value& message) {
        Json::FastWriter writer;
        std::string msg = writer.write(message);
        std::lock_guard<std::mutex> lock(clients_mutex);
        for (auto& pair : clients) {
            send_frame(pair.second.socket, msg);
        }
    }

    void send(ClientID id, const Json::Value& message) {
        Json::FastWriter writer;
        std::string msg = writer.write(message);
        std::lock_guard<std::mutex> lock(clients_mutex);
        auto it = clients.find(id);
        if (it != clients.end()) {
            send_frame(it->second.socket, msg);
        }
    }

private:
    WSServer* parent;
    std::atomic<bool> running;
    std::thread server_thread;
    SOCKET listen_socket = INVALID_SOCKET;
    std::atomic<int> next_client_id;
    std::atomic<int> active_client_threads{0};

    struct Client {
        SOCKET socket;
    };
    std::map<ClientID, Client> clients;
    std::mutex clients_mutex;

    void run(int port) {
        listen_socket = socket(AF_INET, SOCK_STREAM, 0);
        if (listen_socket == INVALID_SOCKET) return;

        // Allow port reuse on restart
        int opt = 1;
        setsockopt(listen_socket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

        sockaddr_in server_addr;
        server_addr.sin_family = AF_INET;
        server_addr.sin_addr.s_addr = INADDR_ANY;
        server_addr.sin_port = htons(port);

        if (bind(listen_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
            closesocket(listen_socket);
            return;
        }

        if (listen(listen_socket, 5) == SOCKET_ERROR) {
            closesocket(listen_socket);
            return;
        }

        while (running) {
            SOCKET client_socket = accept(listen_socket, NULL, NULL);
            if (client_socket == INVALID_SOCKET) {
                if (running) continue; // Error or closed
                else break;
            }

            ClientID id = next_client_id++;
            
            // Connection limit check
            {
                std::lock_guard<std::mutex> lock(clients_mutex);
                if ((int)clients.size() >= MAX_CLIENTS) {
                    closesocket(client_socket);
                    continue;
                }
                clients[id] = { client_socket };
            }

            // Set socket options for robustness
            {
#ifdef _WIN32
                // Send timeout: 5 seconds (prevents blocking on slow clients)
                DWORD send_timeout = 5000;
                setsockopt(client_socket, SOL_SOCKET, SO_SNDTIMEO, (const char*)&send_timeout, sizeof(send_timeout));
                // Receive timeout: 60 seconds (detect dead connections)
                DWORD recv_timeout = 60000;
                setsockopt(client_socket, SOL_SOCKET, SO_RCVTIMEO, (const char*)&recv_timeout, sizeof(recv_timeout));
#else
                struct timeval send_tv = {5, 0};
                setsockopt(client_socket, SOL_SOCKET, SO_SNDTIMEO, &send_tv, sizeof(send_tv));
                struct timeval recv_tv = {60, 0};
                setsockopt(client_socket, SOL_SOCKET, SO_RCVTIMEO, &recv_tv, sizeof(recv_tv));
#endif
                // TCP keepalive to detect dead connections behind NAT/port-forward
                int keepalive = 1;
                setsockopt(client_socket, SOL_SOCKET, SO_KEEPALIVE, (const char*)&keepalive, sizeof(keepalive));
            }

            // Detached thread — lifecycle managed via running flag and socket closure
            std::thread(&Impl::handle_client, this, id, client_socket).detach();
        }
    }

    void handle_client(ClientID id, SOCKET sock) {
        active_client_threads++;

        if (!handshake(sock)) {
            closesocket(sock);
            {
                std::lock_guard<std::mutex> lock(clients_mutex);
                clients.erase(id);
            }
            active_client_threads--;
            return;
        }

        parent->enqueue_event({WSServer::Event::CONNECT, id, ""});

        while (running) {
            std::string msg;
            if (!recv_frame(sock, msg)) break;
            if (!running) break;
            parent->enqueue_event({WSServer::Event::MESSAGE, id, msg});
        }

        if (running) {
            parent->enqueue_event({WSServer::Event::DISCONNECT, id, ""});
        }
        
        closesocket(sock);
        
        {
            std::lock_guard<std::mutex> lock(clients_mutex);
            clients.erase(id);
        }
        active_client_threads--;
    }

    bool handshake(SOCKET socket) {
        char buffer[4096];
        int bytes = recv(socket, buffer, sizeof(buffer) - 1, 0);
        if (bytes <= 0) return false;
        buffer[bytes] = 0;

        std::string request(buffer);
        
        // Validate this is a WebSocket upgrade request (basic HTTP request smuggling protection)
        if (request.find("GET ") != 0 || request.find("Upgrade: websocket") == std::string::npos) {
            return false;
        }

        std::string key_header = "Sec-WebSocket-Key: ";
        size_t pos = request.find(key_header);
        if (pos == std::string::npos) return false;

        pos += key_header.length();
        size_t end = request.find("\r\n", pos);
        if (end == std::string::npos) return false;

        std::string key = request.substr(pos, end - pos);
        std::string magic = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
        std::string accept_key = key + magic;

        SHA1Context sha1;
        unsigned char hash[20];
        SHA1Init(&sha1);
        SHA1Update(&sha1, (const unsigned char*)accept_key.c_str(), (uint32_t)accept_key.length());
        SHA1Final(hash, &sha1);

        std::string encoded = base64_encode(hash, 20);

        std::string response = "HTTP/1.1 101 Switching Protocols\r\n"
                               "Upgrade: websocket\r\n"
                               "Connection: Upgrade\r\n"
                               "Sec-WebSocket-Accept: " + encoded + "\r\n\r\n";

        ::send(socket, response.c_str(), (int)response.length(), 0);
        return true;
    }

    bool recv_frame(SOCKET socket, std::string& out_msg) {
        unsigned char header[2];
        if (recv(socket, (char*)header, 2, 0) <= 0) return false;

        bool fin = (header[0] & 0x80) != 0;
        int opcode = header[0] & 0x0F;
        bool masked = (header[1] & 0x80) != 0;
        uint64_t payload_len = header[1] & 0x7F;

        if (opcode == 8) { // Close frame — send close frame back
            unsigned char close_frame[2] = {0x88, 0x00};
            ::send(socket, (const char*)close_frame, 2, 0);
            return false;
        }

        // Ping frame — respond with pong
        if (opcode == 9) {
            // Read and echo payload as pong
            uint64_t ping_len = payload_len;
            if (ping_len == 126) {
                unsigned char lb[2];
                if (recv(socket, (char*)lb, 2, 0) <= 0) return false;
                ping_len = (lb[0] << 8) | lb[1];
            }
            unsigned char pmask[4] = {0};
            if (masked) { if (recv(socket, (char*)pmask, 4, 0) <= 0) return false; }
            std::vector<char> ping_data(ping_len);
            if (ping_len > 0) {
                size_t tr = 0;
                while (tr < ping_len) {
                    int r = recv(socket, ping_data.data() + tr, (int)(ping_len - tr), 0);
                    if (r <= 0) return false;
                    tr += r;
                }
                if (masked) { for (size_t i = 0; i < ping_len; i++) ping_data[i] ^= pmask[i % 4]; }
            }
            // Send pong (opcode 0x0A)
            unsigned char pong_header[2] = {0x8A, (unsigned char)(ping_len & 0x7F)};
            ::send(socket, (const char*)pong_header, 2, 0);
            if (ping_len > 0) ::send(socket, ping_data.data(), (int)ping_len, 0);
            out_msg.clear();
            return true; // Continue receiving
        }

        // Pong frame — ignore (response to our ping, if any)
        if (opcode == 0x0A) {
            // Consume payload and continue
            if (masked) {
                unsigned char dummy_mask[4];
                recv(socket, (char*)dummy_mask, 4, 0);
            }
            if (payload_len > 0 && payload_len < 126) {
                std::vector<char> discard(payload_len);
                recv(socket, discard.data(), (int)payload_len, 0);
            }
            out_msg.clear();
            return true;
        }

        if (payload_len == 126) {
            unsigned char len_bytes[2];
            if (recv(socket, (char*)len_bytes, 2, 0) <= 0) return false;
            payload_len = (len_bytes[0] << 8) | len_bytes[1];
        } else if (payload_len == 127) {
            unsigned char len_bytes[8];
            if (recv(socket, (char*)len_bytes, 8, 0) <= 0) return false;
            // Ignoring high 32 bits for simplicity
            payload_len = (uint64_t(len_bytes[4]) << 24) | (uint64_t(len_bytes[5]) << 16) | (uint64_t(len_bytes[6]) << 8) | len_bytes[7];
        }

        // Security: reject messages larger than 1MB to prevent memory exhaustion
        if (payload_len > 1048576) return false;

        unsigned char mask[4];
        if (masked) {
            if (recv(socket, (char*)mask, 4, 0) <= 0) return false;
        }

        std::vector<char> buffer(payload_len);
        if (payload_len > 0) {
            size_t total_read = 0;
            while (total_read < payload_len) {
                int r = recv(socket, buffer.data() + total_read, (int)(payload_len - total_read), 0);
                if (r <= 0) return false;
                total_read += r;
            }
        }

        if (masked) {
            for (size_t i = 0; i < payload_len; i++) {
                buffer[i] ^= mask[i % 4];
            }
        }

        out_msg.assign(buffer.begin(), buffer.end());
        return true;
    }

    void send_frame(SOCKET socket, const std::string& msg) {
        std::vector<unsigned char> frame;
        frame.push_back(0x81); // FIN + Text frame

        if (msg.length() < 126) {
            frame.push_back((unsigned char)msg.length());
        } else if (msg.length() <= 65535) {
            frame.push_back(126);
            frame.push_back((msg.length() >> 8) & 0xFF);
            frame.push_back(msg.length() & 0xFF);
        } else {
            frame.push_back(127);
            // 64-bit length (only using lower 32 bits)
            for (int i = 0; i < 4; i++) frame.push_back(0);
            frame.push_back((msg.length() >> 24) & 0xFF);
            frame.push_back((msg.length() >> 16) & 0xFF);
            frame.push_back((msg.length() >> 8) & 0xFF);
            frame.push_back(msg.length() & 0xFF);
        }

        frame.insert(frame.end(), msg.begin(), msg.end());
        ::send(socket, (const char*)frame.data(), (int)frame.size(), 0);
    }
};

WSServer::WSServer() : impl(std::make_unique<Impl>(this)) {}
WSServer::~WSServer() { stop(); }

void WSServer::start(int port) { impl->start(port); }
void WSServer::stop() { impl->stop(); }
void WSServer::broadcast(const Json::Value& message) { impl->broadcast(message); }
void WSServer::send(ClientID id, const Json::Value& message) { impl->send(id, message); }

void WSServer::enqueue_event(Event e) {
    std::lock_guard<std::mutex> lock(queue_mutex);
    event_queue.push(e);
}

void WSServer::process_events() {
    std::lock_guard<std::mutex> lock(queue_mutex);
    while (!event_queue.empty()) {
        Event e = event_queue.front();
        event_queue.pop();

        switch (e.type) {
            case Event::CONNECT:
                if (on_connect) on_connect(e.client_id);
                break;
            case Event::DISCONNECT:
                if (on_disconnect) on_disconnect(e.client_id);
                break;
            case Event::MESSAGE:
                if (on_message) on_message(e.client_id, e.payload);
                break;
        }
    }
}

//
// Created by clair on 5/21/2026.
//

#ifndef NETWORK_H
#define NETWORK_H
#include "poker_types.hpp"

#include <deque>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <iostream>
#include <string>
#include <vector>


class Client {
public:
    // Open a TCP connection to the poker server.
	bool init(const int port, const char* servaddr);

    // True when this client still has an open socket to the server.
    bool is_connected() const;

    // Send one newline-terminated protocol command, for example:
    // GET_STATE, BROADCAST_STATE, or EVENT bet:25
    bool send_line(const std::string& line) const;

    // Read one newline-terminated response from the server.
    bool recv_line(std::string& line) const;

    // Poll for one full newline-terminated response without exposing
    // socket details to higher-level modules.
    bool poll_line(std::string& line, int timeout_ms = 0) const;
	void stop();

private:
    // Connected socket for this client instance.
    int sockfd = -1;
    int uid = -1;
    mutable std::string read_buffer_;

    bool extract_buffered_line(std::string& line) const;
};

struct ServerEvent {
    int client_fd = -1;

    // Event type exposed to the game layer. Current values include:
    // client_connected, client_disconnected, state_requested,
    // broadcast_requested, event, and message.
    std::string type;

    // Extra event data. For EVENT commands this contains the payload after
    // "EVENT ", so game logic can parse it into a poker action.
    std::string payload;
};

class Server {
public:
	Server();
	explicit Server(int max_players);

    // Start listening on the given port.
	bool init(const int port);
	void stop();

    // Run the blocking network loop. Use this in a standalone server process.
	bool accept_mode(int timeout_ms = 250);

    // Run one select() cycle. Use this when your game engine or API loop
    // should stay in control and networking should only do one tick.
    bool poll_once(int timeout_ms = 0);

    // Replace the cached state that clients receive from GET_STATE and
    // BROADCAST_STATE. Call this whenever game logic changes the table state.
    void update_game_state(const GameState& state);

    // Send the latest cached state to one client.
    bool send_game_state_to_client(int clientfd);

    // Send an arbitrary line to one specific client.
    bool send_line_to(int clientfd, const std::string& msg);

    // Send the latest cached state to every connected client.
    // Useful after a move resolves or when an API endpoint wants clients
    // to refresh their view of the table.
    bool broadcast_game_state();

    // Like broadcast_game_state() but hides each client's opponents' hole cards.
    // seat_fds[s] is the fd of the human at seat s (-1 if none); max_seats is MAX_PLAYERS.
    bool broadcast_game_state_personalized(const int* seat_fds, int max_seats);

    // Drain all queued network events since the last call. Game logic should
    // consume these and translate them into join, action, or session updates.
    std::vector<ServerEvent> drain_events();

    // Helpers for higher-level code that needs to inspect active connections.
    std::vector<int> client_fds() const;
    size_t client_count() const;

    // Forcibly close a client connection by fd (used for kick).
    void disconnect_client(int clientfd);

private:
    struct ClientConnection {
        int sockfd = -1;
        sockaddr_in addr{};

        // Accumulates partial inbound bytes until a full newline-terminated
        // command is available to parse.
        std::string read_buffer;
    };

    bool running_ = false;
    int sockfd = -1;
    int max_players;
    std::vector<ClientConnection> clients_;
    std::deque<ServerEvent> events_;
    GameState game_state_{};
    bool has_game_state_ = false;

    void accept_new_client();
    bool read_from_client(ClientConnection& client);
    bool handle_command(ClientConnection& client, const std::string& line);
    void record_event(int clientfd, const std::string& type, const std::string& payload);
    std::string serialize_game_state() const;
    std::string serialize_game_state_for(int viewer_seat) const;
};


#endif //NETWORK_H

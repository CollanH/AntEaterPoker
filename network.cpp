//
// Created by clair on 5/21/2026.
//

#include "network.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <netdb.h>
#include <sstream>

namespace {
constexpr size_t kMaxNameLen = sizeof(Player{}.name);
constexpr size_t kReadBufferSize = 1024;
// caps how much unterminated data we'll buffer per client before giving up;
// prevents a client that never sends '\n' from growing read_buffer without bound
constexpr size_t kMaxLineBufferSize = 8192;

// Retry short writes until the full payload is pushed or the socket fails.
bool send_all(const int sockfd, const std::string& payload) {
    const char* data = payload.c_str();
    size_t total_sent = 0;
    const size_t payload_size = payload.size();

    while (total_sent < payload_size) {
        const ssize_t sent = send(sockfd,
                                  data + total_sent,
                                  payload_size - total_sent,
                                  0);

        if (sent <= 0) {
            return false;
        }

        total_sent += static_cast<size_t>(sent);
    }

    return true;
}

// The protocol uses a few fixed prefixes, so a small helper keeps parsing tidy.
bool starts_with(const std::string& value, const std::string& prefix) {
    return value.size() >= prefix.size()
           && value.compare(0, prefix.size(), prefix) == 0;
}

// Normalizes CRLF and LF line endings into the same command representation.
std::string trim_line(std::string line) {
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
        line.pop_back();
    }

    return line;
}

// Escapes text before embedding it into the serialized JSON response.
std::string escape_json(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());

    for (const char ch : value) {
        switch (ch) {
            case '\\':
                escaped += "\\\\";
                break;
            case '"':
                escaped += "\\\"";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped.push_back(ch);
                break;
        }
    }

    return escaped;
}

// Convert enum values into the wire-format strings used by STATE responses.
std::string suit_to_string(const int suit) {
    switch (suit) {
        case SPADES:
            return "SPADES";
        case CLUBS:
            return "CLUBS";
        case HEARTS:
            return "HEARTS";
        case DIAMONDS:
            return "DIAMONDS";
        case ANTEATER:
            return "ANTEATER";
        default:
            return "UNKNOWN";
    }
}

// Convert enum values into the wire-format strings used by STATE responses.
std::string phase_to_string(const Phase phase) {
    switch (phase) {
        case PREFLOP:
            return "PREFLOP";
        case FLOP:
            return "FLOP";
        case TURN:
            return "TURN";
        case RIVER:
            return "RIVER";
        case SHOWDOWN:
            return "SHOWDOWN";
        default:
            return "UNKNOWN";
    }
}

//---ADDED BY YANI-------
std::string game_mode_to_string(const GameMode mode){
    switch (mode){
        case TEXASHOLDEM: return "TEXASHOLDEM";
        case ANTEATER_MODE: return "ANTEATER_MODE";
        case OMAHA: return "OMAHA";
        case SEVENSTUD: return "SEVENSTUD";
        default: return "UNKNOWN";
    }
}

// Safely reads fixed-size C strings from poker_types.hpp without requiring
// the buffer to be explicitly null-terminated.
size_t bounded_strlen(const char* value, const size_t max_len) {
    size_t len = 0;
    while (len < max_len && value[len] != '\0') {
        ++len;
    }

    return len;
}
} // namespace

bool Client::init(const int port, const char* servaddr) {
    char portstr[16];
    struct addrinfo hints{};
    struct addrinfo *res = nullptr;
    int err;

    snprintf(portstr, sizeof(portstr), "%d", port);
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    err = getaddrinfo(servaddr, portstr, &hints, &res);
    if (err != 0 || res == nullptr)
    {
        std::cerr << "bad server address: " << servaddr << "\n";
        return false;
    }

    sockfd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (sockfd < 0)
    {
        std::cerr << "socket failed\n";
        freeaddrinfo(res);
        return false;
    }

    if (connect(sockfd, res->ai_addr, res->ai_addrlen) < 0)
    {
        std::cerr << "connect failed: " << errno << "\n";
        close(sockfd);
        sockfd = -1;
        freeaddrinfo(res);
        return false;
    }

    freeaddrinfo(res);
    read_buffer_.clear();
    return true;
}

bool Client::is_connected() const {
    return sockfd >= 0;
}

bool Client::extract_buffered_line(std::string& line) const {
    const size_t newline_pos = read_buffer_.find('\n');
    if (newline_pos == std::string::npos) {
        return false;
    }

    line = trim_line(read_buffer_.substr(0, newline_pos));
    read_buffer_.erase(0, newline_pos + 1);
    return true;
}

// The client protocol is line-based, so every outbound command gets '\n'.
bool Client::send_line(const std::string& line) const {
    if (sockfd < 0) {
        return false;
    }

    return send_all(sockfd, line + "\n");
}

// Reads one full protocol line. This is intentionally simple for example use;
// the server side is where partial-read buffering lives.
bool Client::recv_line(std::string& line) const {
    line.clear();

    if (extract_buffered_line(line)) {
        return true;
    }

    if (sockfd < 0) {
        return false;
    }

    while (true) {
        char buffer[kReadBufferSize];
        const ssize_t received = recv(sockfd, buffer, sizeof(buffer), 0);
        if (received <= 0) {
            return false;
        }

        read_buffer_.append(buffer, static_cast<size_t>(received));
        if (extract_buffered_line(line)) {
            return true;
        }
    }
}

bool Client::poll_line(std::string& line, const int timeout_ms) const {
    line.clear();

    if (extract_buffered_line(line)) {
        return true;
    }

    if (sockfd < 0) {
        return false;
    }

    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(sockfd, &readfds);

    timeval timeout{};
    timeout.tv_sec = timeout_ms / 1000;
    timeout.tv_usec = (timeout_ms % 1000) * 1000;

    const int ready = select(sockfd + 1,
                             &readfds,
                             nullptr,
                             nullptr,
                             &timeout);

    if (ready <= 0) {
        return false;
    }

    char buffer[kReadBufferSize];
    const ssize_t received = recv(sockfd, buffer, sizeof(buffer), 0);
    if (received <= 0) {
        return false;
    }

    read_buffer_.append(buffer, static_cast<size_t>(received));
    return extract_buffered_line(line);
}

// Close the client socket and invalidate the handle locally.
void Client::stop() {
	if (sockfd >= 0) {
		shutdown(sockfd, SHUT_RDWR);
		close(sockfd);
		sockfd = -1;
	}
    read_buffer_.clear();
}

Server::Server() : Server(5) {}

Server::Server(const int max_players) : max_players(max_players) {}

bool Server::init(const int port) {
	sockfd = socket(AF_INET, SOCK_STREAM, 0);

	if (sockfd < 0) {
		std::cerr << "socket failed\n";
		return false;
	}

	int opt = 1;

    // SO_REUSEADDR makes quick restarts less painful during development.
	setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	sockaddr_in addr{};
	addr.sin_family = AF_INET;
	addr.sin_port = htons(port);
	addr.sin_addr.s_addr = INADDR_ANY;

	if (bind(sockfd,
			 reinterpret_cast<sockaddr*>(&addr),
			 sizeof(addr)) < 0) {
		std::cerr << "bind failed: " << errno << "\n";
		stop();
		return false;
	}

	if (listen(sockfd, max_players) < 0) {
		std::cerr << "listen failed: " << errno << "\n";
		stop();
		return false;
	}

	running_ = true;
	return true;
}

void Server::stop() {
    running_ = false;

    for (const ClientConnection& client : clients_) {
        if (client.sockfd >= 0) {
            shutdown(client.sockfd, SHUT_RDWR);
            close(client.sockfd);
        }
    }
    clients_.clear();

	if (sockfd >= 0) {
		shutdown(sockfd, SHUT_RDWR);
		close(sockfd);
		sockfd = -1;
	}
}

bool Server::accept_mode(const int timeout_ms) {
    if (sockfd < 0) {
        return false;
    }

    while (running_) {
        if (!poll_once(timeout_ms)) {
            return !running_;
        }
    }

    return true;
}

bool Server::poll_once(const int timeout_ms) {
    if (!running_ || sockfd < 0) {
        return false;
    }

    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(sockfd, &readfds);

    // select() needs the full set of descriptors we want to observe this tick:
    // the listening socket for new clients and every active client socket for
    // inbound commands.
    int maxfd = sockfd;
    for (const ClientConnection& client : clients_) {
        if (client.sockfd >= 0) {
            FD_SET(client.sockfd, &readfds);
            maxfd = std::max(maxfd, client.sockfd);
        }
    }

    timeval timeout{};
    timeout.tv_sec = timeout_ms / 1000;
    timeout.tv_usec = (timeout_ms % 1000) * 1000;

    const int ready = select(maxfd + 1,
                             &readfds,
                             nullptr,
                             nullptr,
                             &timeout);

    if (ready < 0) {
        if (errno == EINTR) {
            return true;
        }

        std::cerr << "select failed: " << errno << "\n";
        return false;
    }

    if (ready == 0) {
        return true;
    }

    if (FD_ISSET(sockfd, &readfds)) {
        accept_new_client();
    }

    // We collect disconnects first so we do not erase from clients_ while
    // iterating over it.
    std::vector<int> disconnected_fds;
    for (ClientConnection& client : clients_) {
        if (client.sockfd >= 0 && FD_ISSET(client.sockfd, &readfds)) {
            if (!read_from_client(client)) {
                disconnected_fds.push_back(client.sockfd);
            }
        }
    }

    for (const int clientfd : disconnected_fds) {
        disconnect_client(clientfd);
    }

    return true;
}

void Server::update_game_state(const GameState& state) {
    game_state_ = state;
    has_game_state_ = true;
}

bool Server::send_line_to(const int clientfd, const std::string& msg) {
    return send_all(clientfd, msg + "\n");
}

bool Server::send_game_state_to_client(const int clientfd) {
    if (!has_game_state_) {
        return send_all(clientfd, "STATE {}\n");
    }

    return send_all(clientfd, "STATE " + serialize_game_state() + "\n");
}

bool Server::broadcast_game_state() {
    std::vector<int> disconnected_fds;
    bool sent_any = false;

    // Broadcast is best-effort: failed sends are treated as disconnects so
    // the next tick does not keep targeting dead sockets.
    for (const ClientConnection& client : clients_) {
        if (client.sockfd < 0) {
            continue;
        }

        if (!send_game_state_to_client(client.sockfd)) {
            disconnected_fds.push_back(client.sockfd);
            continue;
        }

        sent_any = true;
    }

    for (const int clientfd : disconnected_fds) {
        disconnect_client(clientfd);
    }

    return sent_any;
}

std::vector<ServerEvent> Server::drain_events() {
    // The queue is intentionally simple: networking records what happened,
    // then the game/API layer drains and interprets those events.
    std::vector<ServerEvent> drained(events_.begin(), events_.end());
    events_.clear();
    return drained;
}

std::vector<int> Server::client_fds() const {
    std::vector<int> fds;
    fds.reserve(clients_.size());

    for (const ClientConnection& client : clients_) {
        if (client.sockfd >= 0) {
            fds.push_back(client.sockfd);
        }
    }

    return fds;
}

size_t Server::client_count() const {
    return client_fds().size();
}

void Server::accept_new_client() {
    sockaddr_in client_addr{};
    socklen_t client_len = sizeof(client_addr);

    const int clientfd = accept(sockfd,
                                reinterpret_cast<sockaddr*>(&client_addr),
                                &client_len);

    if (clientfd < 0) {
        std::cerr << "accept failed: " << errno << "\n";
        return;
    }

    if (client_count() >= static_cast<size_t>(max_players)) {
        send_all(clientfd, "ERROR server_full\n");
        shutdown(clientfd, SHUT_RDWR);
        close(clientfd);
        return;
    }

    // The accepted socket becomes this client's dedicated channel for future
    // reads and writes. The listening socket stays open to accept more clients.
    clients_.push_back(ClientConnection{clientfd, client_addr, ""});
    record_event(clientfd, "client_connected", inet_ntoa(client_addr.sin_addr));
    send_all(clientfd, "WELCOME\n");
}

bool Server::read_from_client(ClientConnection& client) {
    char buffer[kReadBufferSize];
    const ssize_t received = recv(client.sockfd, buffer, sizeof(buffer), 0);

    if (received <= 0) {
        return false;
    }

    client.read_buffer.append(buffer, static_cast<size_t>(received));

    // A single recv() can contain part of a command, one full command, or
    // several commands. Buffering lets us peel off complete lines safely.
    size_t newline_pos = client.read_buffer.find('\n');
    while (newline_pos != std::string::npos) {
        std::string line = client.read_buffer.substr(0, newline_pos);
        client.read_buffer.erase(0, newline_pos + 1);

        if (!handle_command(client, trim_line(line))) {
            return false;
        }

        newline_pos = client.read_buffer.find('\n');
    }

    // a client withholding '\n' forever would otherwise grow read_buffer unbounded
    if (client.read_buffer.size() > kMaxLineBufferSize) {
        return false;
    }

    return true;
}

bool Server::handle_command(ClientConnection& client, const std::string& line) {
    if (line.empty()) {
        return true;
    }

    if (line == "PING") {
        return send_all(client.sockfd, "PONG\n");
    }

    if (line == "GET_STATE") {
        record_event(client.sockfd, "state_requested", "");
        return send_game_state_to_client(client.sockfd);
    }

    if (line == "BROADCAST_STATE") {
        // The request itself is also surfaced as an event so higher-level code
        // can audit or restrict who is allowed to trigger broadcasts later.
        record_event(client.sockfd, "broadcast_requested", "");
        broadcast_game_state();
        return true;
    }

    if (starts_with(line, "EVENT ")) {
        record_event(client.sockfd, "event", line.substr(6));
        return send_all(client.sockfd, "ACK\n");
    }

    record_event(client.sockfd, "message", line);
    return send_all(client.sockfd, "ACK\n");
}

// records an event
void Server::record_event(const int clientfd,
                          const std::string& type,
                          const std::string& payload) {
    events_.push_back(ServerEvent{clientfd, type, payload});
}

// disconnects a client

void Server::disconnect_client(const int clientfd) {
    const auto it = std::find_if(clients_.begin(),
                                 clients_.end(),
                                 [clientfd](const ClientConnection& client) {
                                     return client.sockfd == clientfd;
                                 });

    if (it == clients_.end()) {
        return;
    }

    record_event(clientfd, "client_disconnected", "");
    shutdown(it->sockfd, SHUT_RDWR);
    close(it->sockfd);
    clients_.erase(it);
}


// Shared helper: serializes game state, showing hole cards only for viewer_seat.
// Pass viewer_seat = -1 to include all cards (used for server-side display).
static std::string serialize_state_impl(const GameState& gs, int viewer_seat)
{
    std::ostringstream json;

    json << "{";
    json << "\"pot\":" << gs.pot << ",";
    json << "\"phase\":\"" << phase_to_string(gs.phase) << "\",";
    json << "\"gameMode\":\"" << game_mode_to_string(gs.game_mode) << "\",";
    json << "\"numPlayers\":" << gs.num_players << ",";
    json << "\"currentSeat\":" << gs.current_seat << ",";
    json << "\"dealerSeat\":" << gs.dealer_seat << ",";
    json << "\"smallBlindSeat\":" << gs.small_blind_seat << ",";
    json << "\"bigBlindSeat\":" << gs.big_blind_seat << ",";
    json << "\"community\":[";

    for (int i = 0; i < 5; ++i) {
        if (i > 0) json << ",";
        json << "{";
        json << "\"rank\":" << gs.community[i].rank << ",";
        json << "\"suit\":\"" << suit_to_string(gs.community[i].suit) << "\"";
        json << "}";
    }

    json << "],";
    json << "\"players\":[";

    bool first_player = true;
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        const Player& player = gs.players[i];
        if (!player.connected) continue;
        if (!first_player) json << ",";
        first_player = false;

        const size_t name_len = bounded_strlen(player.name, kMaxNameLen);
        const std::string player_name(player.name, name_len);
        const bool show_cards = (viewer_seat < 0 || i == viewer_seat || gs.phase == SHOWDOWN);

        json << "{";
        json << "\"seat\":" << player.seat << ",";
        json << "\"name\":\"" << escape_json(player_name) << "\",";
        json << "\"points\":" << player.points << ",";
        json << "\"connected\":" << player.connected << ",";
        json << "\"folded\":" << player.folded << ",";
        // always send true handSize so opponents render face-down card placeholders;
        // rank/suit fields are omitted for opponents so their values stay hidden
        json << "\"handSize\":" << player.hand_size;
        if (show_cards) {
        // send all cards for own seat, server view, or showdown
        for (int j = 0; j < player.hand_size && j < 7; ++j) {
            json << ",\"h" << j << "r\":" << player.hand[j].rank;
            json << ",\"h" << j << "s\":\"" << suit_to_string(player.hand[j].suit) << "\"";
        }
    } else if (gs.game_mode == SEVENSTUD) {
        // for SEVENSTUD opponents, send face-up street cards (indices 2-5) only
        // indices 0, 1, 6 are hole cards and stay hidden
        for (int j = 2; j < player.hand_size && j < 6; ++j) {
            json << ",\"h" << j << "r\":" << player.hand[j].rank;
            json << ",\"h" << j << "s\":\"" << suit_to_string(player.hand[j].suit) << "\"";
        }
    }
        json << "}";
    }

    json << "]";
    json << "}";

    return json.str();
}

// game state to json payload (all cards visible — for server GUI / legacy use)
std::string Server::serialize_game_state() const {
    return serialize_state_impl(game_state_, -1);
}

// game state json with opponent cards hidden
std::string Server::serialize_game_state_for(int viewer_seat) const {
    return serialize_state_impl(game_state_, viewer_seat);
}

// broadcast personalized state — each client sees only their own hole cards
bool Server::broadcast_game_state_personalized(const int* seat_fds, int max_seats)
{
    std::vector<int> disconnected_fds;
    bool sent_any = false;

    for (const ClientConnection& client : clients_) {
        if (client.sockfd < 0) continue;

        int viewer_seat = -1;
        for (int s = 0; s < max_seats; s++) {
            if (seat_fds[s] == client.sockfd) { viewer_seat = s; break; }
        }

        const std::string msg = "STATE " + serialize_game_state_for(viewer_seat) + "\n";
        if (!send_all(client.sockfd, msg)) {
            disconnected_fds.push_back(client.sockfd);
            continue;
        }
        sent_any = true;
    }

    for (const int fd : disconnected_fds)
        disconnect_client(fd);

    return sent_any;
}

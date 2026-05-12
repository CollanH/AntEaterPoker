#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <map>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

#ifdef _WIN32
using Socket = SOCKET;
const Socket kInvalidSocket = INVALID_SOCKET;
#else
using Socket = int;
const Socket kInvalidSocket = -1;
#endif

const int kStartingChips = 200;
const int kAnte = 10;
const int kDefaultPort = 4242;
const int kMaxPlayers = 6;

struct SocketRuntime {
    SocketRuntime() {
#ifdef _WIN32
        WSADATA data;
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            throw std::runtime_error("Failed to initialize Winsock.");
        }
#endif
    }

    ~SocketRuntime() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
};

void closeSocket(Socket socketHandle) {
    if (socketHandle == kInvalidSocket) {
        return;
    }
#ifdef _WIN32
    closesocket(socketHandle);
#else
    close(socketHandle);
#endif
}

std::string trim(const std::string& value) {
    std::size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start])) != 0) {
        ++start;
    }

    std::size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
        --end;
    }

    return value.substr(start, end - start);
}

std::string toLower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

bool sendAll(Socket socketHandle, const std::string& payload) {
    const char* data = payload.c_str();
    std::size_t totalSent = 0;

    while (totalSent < payload.size()) {
        const int chunkSize = static_cast<int>(payload.size() - totalSent);
        const int sent = send(socketHandle, data + totalSent, chunkSize, 0);
        if (sent <= 0) {
            return false;
        }
        totalSent += static_cast<std::size_t>(sent);
    }

    return true;
}

bool sendLine(Socket socketHandle, const std::string& line) {
    return sendAll(socketHandle, line + "\n");
}

bool recvLine(Socket socketHandle, std::string& line) {
    line.clear();
    char ch = '\0';

    while (true) {
        const int received = recv(socketHandle, &ch, 1, 0);
        if (received <= 0) {
            return false;
        }

        if (ch == '\n') {
            return true;
        }

        if (ch != '\r') {
            line.push_back(ch);
        }
    }
}

void sendInfo(Socket socketHandle, const std::string& message) {
    std::istringstream stream(message);
    std::string line;
    bool sentAny = false;

    while (std::getline(stream, line)) {
        sendLine(socketHandle, "MSG " + line);
        sentAny = true;
    }

    if (!sentAny) {
        sendLine(socketHandle, "MSG");
    }
}

void sendPrompt(Socket socketHandle, const std::string& prompt) {
    sendLine(socketHandle, "PROMPT " + prompt);
}

std::string rankSymbol(int rank) {
    if (rank >= 2 && rank <= 10) {
        return std::to_string(rank);
    }

    switch (rank) {
        case 11:
            return "J";
        case 12:
            return "Q";
        case 13:
            return "K";
        case 14:
            return "A";
        default:
            return "?";
    }
}

std::string rankName(int rank) {
    switch (rank) {
        case 2:
            return "Two";
        case 3:
            return "Three";
        case 4:
            return "Four";
        case 5:
            return "Five";
        case 6:
            return "Six";
        case 7:
            return "Seven";
        case 8:
            return "Eight";
        case 9:
            return "Nine";
        case 10:
            return "Ten";
        case 11:
            return "Jack";
        case 12:
            return "Queen";
        case 13:
            return "King";
        case 14:
            return "Ace";
        default:
            return "Unknown";
    }
}

std::string pluralRankName(int rank) {
    switch (rank) {
        case 2:
            return "Twos";
        case 3:
            return "Threes";
        case 4:
            return "Fours";
        case 5:
            return "Fives";
        case 6:
            return "Sixes";
        case 7:
            return "Sevens";
        case 8:
            return "Eights";
        case 9:
            return "Nines";
        case 10:
            return "Tens";
        case 11:
            return "Jacks";
        case 12:
            return "Queens";
        case 13:
            return "Kings";
        case 14:
            return "Aces";
        default:
            return "Unknowns";
    }
}

struct Card {
    int rank = 0;
    char suit = '?';
};

std::string cardToString(const Card& card) {
    return rankSymbol(card.rank) + std::string(1, card.suit);
}

std::string handToString(const std::vector<Card>& hand) {
    std::ostringstream output;
    for (std::size_t index = 0; index < hand.size(); ++index) {
        if (index > 0) {
            output << ' ';
        }
        output << cardToString(hand[index]);
    }
    return output.str();
}

std::vector<Card> buildDeck() {
    std::vector<Card> deck;
    const std::array<char, 4> suits = {'H', 'D', 'C', 'S'};

    for (char suit : suits) {
        for (int rank = 2; rank <= 14; ++rank) {
            deck.push_back(Card{rank, suit});
        }
    }

    return deck;
}

struct HandRank {
    int category = 0;
    std::vector<int> tieBreakers;
    std::string description;
};

bool operator<(const HandRank& left, const HandRank& right) {
    if (left.category != right.category) {
        return left.category < right.category;
    }
    return left.tieBreakers < right.tieBreakers;
}

HandRank evaluateHand(const std::vector<Card>& hand) {
    std::map<int, int> counts;
    std::vector<int> ranks;
    ranks.reserve(hand.size());

    for (const Card& card : hand) {
        ++counts[card.rank];
        ranks.push_back(card.rank);
    }

    std::sort(ranks.begin(), ranks.end(), std::greater<int>());

    const bool flush = std::all_of(hand.begin(), hand.end(), [&](const Card& card) {
        return card.suit == hand.front().suit;
    });

    std::vector<int> uniqueRanks = ranks;
    uniqueRanks.erase(std::unique(uniqueRanks.begin(), uniqueRanks.end()), uniqueRanks.end());

    bool straight = false;
    int straightHigh = 0;
    if (uniqueRanks.size() == 5) {
        std::vector<int> ascending = uniqueRanks;
        std::sort(ascending.begin(), ascending.end());

        bool consecutive = true;
        for (std::size_t index = 1; index < ascending.size(); ++index) {
            if (ascending[index] != ascending[index - 1] + 1) {
                consecutive = false;
                break;
            }
        }

        if (consecutive) {
            straight = true;
            straightHigh = ascending.back();
        } else if (ascending == std::vector<int>({2, 3, 4, 5, 14})) {
            straight = true;
            straightHigh = 5;
        }
    }

    std::vector<std::pair<int, int> > groups;
    for (const std::pair<const int, int>& item : counts) {
        groups.push_back(std::make_pair(item.second, item.first));
    }

    std::sort(groups.begin(), groups.end(), [](const std::pair<int, int>& left, const std::pair<int, int>& right) {
        if (left.first != right.first) {
            return left.first > right.first;
        }
        return left.second > right.second;
    });

    HandRank result;

    if (straight && flush) {
        result.category = 8;
        result.tieBreakers.push_back(straightHigh);
        result.description = "Straight flush, " + rankName(straightHigh) + " high";
        return result;
    }

    if (groups[0].first == 4) {
        const int quadRank = groups[0].second;
        const int kicker = groups[1].second;
        result.category = 7;
        result.tieBreakers = {quadRank, kicker};
        result.description = "Four of a kind, " + pluralRankName(quadRank);
        return result;
    }

    if (groups[0].first == 3 && groups[1].first == 2) {
        result.category = 6;
        result.tieBreakers = {groups[0].second, groups[1].second};
        result.description = "Full house, " + pluralRankName(groups[0].second) + " over " + pluralRankName(groups[1].second);
        return result;
    }

    if (flush) {
        result.category = 5;
        result.tieBreakers = ranks;
        result.description = "Flush, " + rankName(ranks.front()) + " high";
        return result;
    }

    if (straight) {
        result.category = 4;
        result.tieBreakers = {straightHigh};
        result.description = "Straight, " + rankName(straightHigh) + " high";
        return result;
    }

    if (groups[0].first == 3) {
        std::vector<int> kickers;
        for (int rank : ranks) {
            if (rank != groups[0].second) {
                kickers.push_back(rank);
            }
        }

        result.category = 3;
        result.tieBreakers = {groups[0].second, kickers[0], kickers[1]};
        result.description = "Three of a kind, " + pluralRankName(groups[0].second);
        return result;
    }

    if (groups[0].first == 2 && groups[1].first == 2) {
        const int highPair = std::max(groups[0].second, groups[1].second);
        const int lowPair = std::min(groups[0].second, groups[1].second);
        int kicker = 0;
        for (int rank : ranks) {
            if (rank != highPair && rank != lowPair) {
                kicker = rank;
                break;
            }
        }

        result.category = 2;
        result.tieBreakers = {highPair, lowPair, kicker};
        result.description = "Two pair, " + pluralRankName(highPair) + " and " + pluralRankName(lowPair);
        return result;
    }

    if (groups[0].first == 2) {
        std::vector<int> kickers;
        for (int rank : ranks) {
            if (rank != groups[0].second) {
                kickers.push_back(rank);
            }
        }

        result.category = 1;
        result.tieBreakers = {groups[0].second, kickers[0], kickers[1], kickers[2]};
        result.description = "Pair of " + pluralRankName(groups[0].second);
        return result;
    }

    result.category = 0;
    result.tieBreakers = ranks;
    result.description = "High card, " + rankName(ranks.front());
    return result;
}

struct Player {
    std::string name;
    bool local = false;
    bool connected = true;
    Socket socketHandle = kInvalidSocket;
    int chips = kStartingChips;
    int roundContribution = 0;
    bool folded = false;
    std::vector<Card> hand;
};

class PokerGame {
public:
    explicit PokerGame(std::vector<Player> players)
        : players_(std::move(players)),
          randomEngine_(static_cast<unsigned int>(std::chrono::system_clock::now().time_since_epoch().count())) {}

    void run() {
        announce("LAN Poker is starting.");
        announce("Rules for this build: 5-card draw style showdown, " + std::to_string(kAnte) +
                 " chip ante, one betting round, no side pots or card redraw.");

        while (true) {
            const std::vector<int> entrants = roundEntrants();
            if (entrants.size() < 2) {
                break;
            }

            playRound(entrants);

            if (!hostWantsAnotherRound()) {
                announce("The host ended the session.");
                break;
            }
        }

        announce("Game over.");
        announce("Final bankrolls: " + bankrollSummary());
    }

private:
    std::vector<Player> players_;
    std::mt19937 randomEngine_;
    int dealerIndex_ = 0;
    int roundNumber_ = 1;

    void announce(const std::string& message) {
        std::cout << message << std::endl;
        for (Player& player : players_) {
            if (!player.local && player.connected) {
                sendInfo(player.socketHandle, message);
            }
        }
    }

    bool askRemote(Player& player, const std::string& prompt, std::string& response) {
        sendPrompt(player.socketHandle, prompt);
        if (!recvLine(player.socketHandle, response)) {
            player.connected = false;
            return false;
        }
        response = trim(response);
        return true;
    }

    std::string askPlayer(Player& player, const std::string& prompt) {
        if (player.local) {
            std::cout << prompt << std::endl;
            std::string response;
            std::getline(std::cin, response);
            return trim(response);
        }

        std::string response;
        if (!askRemote(player, prompt, response)) {
            announce(player.name + " disconnected.");
            return "fold";
        }
        return response;
    }

    void tellPlayer(Player& player, const std::string& message) {
        if (player.local) {
            std::cout << message << std::endl;
            return;
        }

        if (player.connected) {
            sendInfo(player.socketHandle, message);
        }
    }

    std::vector<int> roundEntrants() {
        std::vector<int> entrants;

        for (std::size_t index = 0; index < players_.size(); ++index) {
            Player& player = players_[index];
            if (!player.local && !player.connected) {
                continue;
            }
            if (player.chips >= kAnte) {
                entrants.push_back(static_cast<int>(index));
            }
        }

        return entrants;
    }

    std::string bankrollSummary() const {
        std::ostringstream output;
        bool first = true;
        for (const Player& player : players_) {
            if (!first) {
                output << " | ";
            }
            first = false;
            output << player.name << ": " << player.chips;
            if (!player.local && !player.connected) {
                output << " (disconnected)";
            }
        }
        return output.str();
    }

    std::string playerList(const std::vector<int>& entrants) const {
        std::ostringstream output;
        for (std::size_t index = 0; index < entrants.size(); ++index) {
            if (index > 0) {
                output << ", ";
            }
            output << players_[entrants[index]].name;
        }
        return output.str();
    }

    int nextEntrantIndex(const std::vector<bool>& inRound, int currentIndex) const {
        for (std::size_t step = 1; step <= players_.size(); ++step) {
            const int candidate = static_cast<int>((currentIndex + static_cast<int>(step)) % players_.size());
            if (inRound[candidate] && !players_[candidate].folded) {
                return candidate;
            }
        }
        return -1;
    }

    int livePlayerCount(const std::vector<bool>& inRound) const {
        int count = 0;
        for (std::size_t index = 0; index < players_.size(); ++index) {
            if (inRound[index] && !players_[index].folded) {
                ++count;
            }
        }
        return count;
    }

    bool anyNeedsAction(const std::vector<bool>& inRound, const std::vector<bool>& needsAction) const {
        for (std::size_t index = 0; index < players_.size(); ++index) {
            if (inRound[index] && !players_[index].folded && needsAction[index]) {
                return true;
            }
        }
        return false;
    }

    void playRound(const std::vector<int>& entrants) {
        std::vector<Card> deck = buildDeck();
        std::shuffle(deck.begin(), deck.end(), randomEngine_);

        for (Player& player : players_) {
            player.hand.clear();
            player.roundContribution = 0;
            player.folded = true;
        }

        std::vector<bool> inRound(players_.size(), false);
        int pot = 0;

        announce("");
        announce("Round " + std::to_string(roundNumber_) + " begins.");
        announce("Players in this round: " + playerList(entrants));

        for (int index : entrants) {
            Player& player = players_[index];
            player.folded = false;
            player.chips -= kAnte;
            pot += kAnte;
            inRound[index] = true;
        }

        announce("Antes collected. Pot is " + std::to_string(pot) + " chips.");

        for (int cardNumber = 0; cardNumber < 5; ++cardNumber) {
            for (int index : entrants) {
                players_[index].hand.push_back(deck.back());
                deck.pop_back();
            }
        }

        for (int index : entrants) {
            tellPlayer(players_[index], "Your hand: " + handToString(players_[index].hand));
        }

        runBettingRound(inRound, entrants, pot);

        if (livePlayerCount(inRound) == 1) {
            for (int index : entrants) {
                if (!players_[index].folded) {
                    players_[index].chips += pot;
                    announce(players_[index].name + " wins the pot uncontested and takes " + std::to_string(pot) + " chips.");
                    finishRound();
                    return;
                }
            }
        }

        resolveShowdown(inRound, entrants, pot);
        finishRound();
    }

    void runBettingRound(const std::vector<bool>& inRound, const std::vector<int>& entrants, int& pot) {
        if (entrants.size() < 2) {
            return;
        }

        int currentBet = 0;
        std::vector<bool> needsAction(players_.size(), false);
        for (int index : entrants) {
            needsAction[index] = true;
        }

        const int startIndex = nextEntrantIndex(inRound, dealerIndex_);
        int currentIndex = startIndex;

        announce("Betting round begins.");

        while (currentIndex != -1 && livePlayerCount(inRound) > 1 && anyNeedsAction(inRound, needsAction)) {
            Player& player = players_[currentIndex];

            if (!needsAction[currentIndex] || player.folded) {
                currentIndex = nextEntrantIndex(inRound, currentIndex);
                continue;
            }

            const int owed = currentBet - player.roundContribution;
            tellPlayer(player, "Pot: " + std::to_string(pot) +
                               " | Chips: " + std::to_string(player.chips) +
                               " | Current bet: " + std::to_string(currentBet) +
                               " | Your contribution: " + std::to_string(player.roundContribution));
            tellPlayer(player, "Your hand: " + handToString(player.hand));

            std::string prompt;
            if (owed <= 0) {
                prompt = "Enter: check, bet <amount>, or fold";
            } else if (owed <= player.chips) {
                prompt = "To call: " + std::to_string(owed) + ". Enter: call, raise <amount>, or fold";
            } else {
                prompt = "You need " + std::to_string(owed) + " chips to call but only have " +
                         std::to_string(player.chips) + ". Enter: fold";
            }

            const std::string input = toLower(askPlayer(player, prompt));
            std::istringstream parser(input);
            std::string action;
            parser >> action;

            if (action == "fold") {
                player.folded = true;
                needsAction[currentIndex] = false;
                announce(player.name + " folds.");
            } else if (owed <= 0 && action == "check") {
                needsAction[currentIndex] = false;
                announce(player.name + " checks.");
            } else if (owed <= 0 && action == "bet") {
                int amount = 0;
                if (!(parser >> amount) || amount <= 0 || amount > player.chips) {
                    tellPlayer(player, "Invalid bet. Try again.");
                    continue;
                }

                player.chips -= amount;
                player.roundContribution += amount;
                pot += amount;
                currentBet = player.roundContribution;
                for (int index : entrants) {
                    if (index != currentIndex && !players_[index].folded) {
                        needsAction[index] = true;
                    }
                }
                needsAction[currentIndex] = false;
                announce(player.name + " bets " + std::to_string(amount) + " chips.");
            } else if (owed > 0 && owed <= player.chips && action == "call") {
                player.chips -= owed;
                player.roundContribution += owed;
                pot += owed;
                needsAction[currentIndex] = false;
                announce(player.name + " calls " + std::to_string(owed) + " chips.");
            } else if (owed > 0 && owed <= player.chips && action == "raise") {
                int raiseAmount = 0;
                if (!(parser >> raiseAmount) || raiseAmount <= 0 || owed + raiseAmount > player.chips) {
                    tellPlayer(player, "Invalid raise. Try again.");
                    continue;
                }

                const int totalPutIn = owed + raiseAmount;
                player.chips -= totalPutIn;
                player.roundContribution += totalPutIn;
                pot += totalPutIn;
                currentBet = player.roundContribution;
                for (int index : entrants) {
                    if (index != currentIndex && !players_[index].folded) {
                        needsAction[index] = true;
                    }
                }
                needsAction[currentIndex] = false;
                announce(player.name + " raises by " + std::to_string(raiseAmount) +
                         " chips to " + std::to_string(currentBet) + ".");
            } else {
                tellPlayer(player, "Invalid action. Try again.");
                continue;
            }

            currentIndex = nextEntrantIndex(inRound, currentIndex);
        }
    }

    void resolveShowdown(const std::vector<bool>& inRound, const std::vector<int>& entrants, int pot) {
        HandRank bestRank;
        bool hasBest = false;
        std::vector<int> winners;

        announce("Showdown:");

        for (int index : entrants) {
            Player& player = players_[index];
            if (!inRound[index] || player.folded) {
                continue;
            }

            const HandRank rank = evaluateHand(player.hand);
            announce(player.name + ": " + handToString(player.hand) + " -> " + rank.description);

            if (!hasBest || bestRank < rank) {
                bestRank = rank;
                winners.clear();
                winners.push_back(index);
                hasBest = true;
            } else if (!(rank < bestRank) && !(bestRank < rank)) {
                winners.push_back(index);
            }
        }

        const int share = pot / static_cast<int>(winners.size());
        int remainder = pot % static_cast<int>(winners.size());

        for (int winner : winners) {
            players_[winner].chips += share;
            if (remainder > 0) {
                players_[winner].chips += 1;
                --remainder;
            }
        }

        if (winners.size() == 1) {
            announce(players_[winners.front()].name + " wins " + std::to_string(pot) + " chips with " + bestRank.description + ".");
            return;
        }

        std::ostringstream output;
        for (std::size_t index = 0; index < winners.size(); ++index) {
            if (index > 0) {
                output << ", ";
            }
            output << players_[winners[index]].name;
        }

        announce("Split pot between " + output.str() + " with " + bestRank.description + ".");
    }

    void finishRound() {
        announce("Bankrolls: " + bankrollSummary());
        dealerIndex_ = (dealerIndex_ + 1) % static_cast<int>(players_.size());
        ++roundNumber_;
    }

    bool hostWantsAnotherRound() {
        Player& host = players_.front();
        const std::string answer = toLower(askPlayer(host, "Press Enter for the next round, or type quit to end the game."));
        return answer != "quit" && answer != "exit";
    }
};

int parsePort(const std::string& value) {
    try {
        const int port = std::stoi(value);
        if (port < 1024 || port > 65535) {
            throw std::runtime_error("Port must be between 1024 and 65535.");
        }
        return port;
    } catch (const std::exception&) {
        throw std::runtime_error("Invalid port: " + value);
    }
}

int askNumber(const std::string& prompt, int minValue, int maxValue) {
    while (true) {
        std::cout << prompt << std::endl;
        std::string input;
        std::getline(std::cin, input);
        input = trim(input);

        try {
            const int value = std::stoi(input);
            if (value >= minValue && value <= maxValue) {
                return value;
            }
        } catch (const std::exception&) {
        }

        std::cout << "Enter a number between " << minValue << " and " << maxValue << '.' << std::endl;
    }
}

std::string askText(const std::string& prompt, const std::string& fallback = "") {
    while (true) {
        std::cout << prompt << std::endl;
        std::string input;
        std::getline(std::cin, input);
        input = trim(input);

        if (!input.empty()) {
            return input;
        }

        if (!fallback.empty()) {
            return fallback;
        }

        std::cout << "Please enter a value." << std::endl;
    }
}

std::string uniqueName(const std::vector<Player>& players, std::string desiredName) {
    if (desiredName.empty()) {
        desiredName = "Player";
    }

    std::string candidate = desiredName;
    int suffix = 2;

    auto exists = [&](const std::string& name) {
        for (const Player& player : players) {
            if (toLower(player.name) == toLower(name)) {
                return true;
            }
        }
        return false;
    };

    while (exists(candidate)) {
        candidate = desiredName + " " + std::to_string(suffix);
        ++suffix;
    }

    return candidate;
}

Socket createServerSocket(int port) {
    const Socket serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == kInvalidSocket) {
        throw std::runtime_error("Failed to create server socket.");
    }

    int reuseAddress = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR,
#ifdef _WIN32
               reinterpret_cast<const char*>(&reuseAddress),
#else
               &reuseAddress,
#endif
               sizeof(reuseAddress));

    sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(static_cast<unsigned short>(port));

    if (bind(serverSocket, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        closeSocket(serverSocket);
        throw std::runtime_error("Failed to bind server socket.");
    }

    if (listen(serverSocket, kMaxPlayers) < 0) {
        closeSocket(serverSocket);
        throw std::runtime_error("Failed to listen on server socket.");
    }

    return serverSocket;
}

Socket connectToServer(const std::string& host, int port) {
    addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    addrinfo* results = nullptr;
    const std::string portString = std::to_string(port);
    if (getaddrinfo(host.c_str(), portString.c_str(), &hints, &results) != 0) {
        throw std::runtime_error("Could not resolve host: " + host);
    }

    Socket socketHandle = kInvalidSocket;
    for (addrinfo* result = results; result != nullptr; result = result->ai_next) {
        socketHandle = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
        if (socketHandle == kInvalidSocket) {
            continue;
        }

        if (connect(socketHandle, result->ai_addr, static_cast<int>(result->ai_addrlen)) == 0) {
            freeaddrinfo(results);
            return socketHandle;
        }

        closeSocket(socketHandle);
        socketHandle = kInvalidSocket;
    }

    freeaddrinfo(results);
    throw std::runtime_error("Could not connect to " + host + ":" + std::to_string(port));
}

void runHost(int port) {
    std::vector<Player> players;
    const std::string hostName = uniqueName(players, askText("Enter the host player name:", "Host"));
    players.push_back(Player{hostName, true, true, kInvalidSocket, kStartingChips, 0, false, {}});

    const int totalPlayers = askNumber("How many total players (including the host)?", 2, kMaxPlayers);
    Socket serverSocket = createServerSocket(port);

    std::cout << "Hosting on port " << port << '.' << std::endl;
    std::cout << "Other players should run: poker join <your-lan-ip> " << port << std::endl;
    std::cout << "Waiting for " << (totalPlayers - 1) << " remote player(s)..." << std::endl;

    while (static_cast<int>(players.size()) < totalPlayers) {
        sockaddr_in clientAddress;
#ifdef _WIN32
        int clientSize = sizeof(clientAddress);
#else
        socklen_t clientSize = sizeof(clientAddress);
#endif

        const Socket clientSocket = accept(serverSocket, reinterpret_cast<sockaddr*>(&clientAddress), &clientSize);
        if (clientSocket == kInvalidSocket) {
            continue;
        }

        sendInfo(clientSocket, "Connected to LAN Poker.");
        sendInfo(clientSocket, "Starting stack: " + std::to_string(kStartingChips) + " chips.");
        sendPrompt(clientSocket, "Enter your player name:");

        std::string remoteName;
        if (!recvLine(clientSocket, remoteName)) {
            closeSocket(clientSocket);
            continue;
        }

        remoteName = uniqueName(players, trim(remoteName));
        players.push_back(Player{remoteName, false, true, clientSocket, kStartingChips, 0, false, {}});

        const int connectedCount = static_cast<int>(players.size()) - 1;
        const int remaining = totalPlayers - static_cast<int>(players.size());
        std::cout << remoteName << " joined. " << connectedCount << " remote player(s) connected." << std::endl;

        sendInfo(clientSocket, "Welcome, " + remoteName + ".");
        sendInfo(clientSocket, "Waiting for " + std::to_string(remaining) + " more player(s) before the game starts.");
    }

    for (std::size_t index = 1; index < players.size(); ++index) {
        sendInfo(players[index].socketHandle, "All players are here. The game is starting now.");
    }

    closeSocket(serverSocket);
    PokerGame game(players);
    game.run();

    for (std::size_t index = 1; index < players.size(); ++index) {
        closeSocket(players[index].socketHandle);
    }
}

void runClient(const std::string& host, int port) {
    const Socket clientSocket = connectToServer(host, port);
    std::cout << "Connected to " << host << ":" << port << std::endl;

    while (true) {
        std::string line;
        if (!recvLine(clientSocket, line)) {
            break;
        }

        if (startsWith(line, "PROMPT ")) {
            std::cout << line.substr(7) << std::endl;
            std::string response;
            std::getline(std::cin, response);
            if (!sendLine(clientSocket, trim(response))) {
                break;
            }
        } else if (startsWith(line, "MSG ")) {
            std::cout << line.substr(4) << std::endl;
        } else if (line == "MSG") {
            std::cout << std::endl;
        } else {
            std::cout << line << std::endl;
        }
    }

    closeSocket(clientSocket);
    std::cout << "Disconnected from server." << std::endl;
}

void printUsage(const char* executableName) {
    std::cout << "Usage:\n"
              << "  " << executableName << " host [port]\n"
              << "  " << executableName << " join <host> [port]\n\n"
              << "Example:\n"
              << "  " << executableName << " host 4242\n"
              << "  " << executableName << " join 192.168.1.25 4242\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        SocketRuntime runtime;

        if (argc < 2) {
            printUsage(argv[0]);
            return 0;
        }

        const std::string mode = toLower(argv[1]);

        if (mode == "host") {
            const int port = argc >= 3 ? parsePort(argv[2]) : kDefaultPort;
            runHost(port);
            return 0;
        }

        if (mode == "join") {
            if (argc < 3) {
                printUsage(argv[0]);
                return 1;
            }

            const std::string host = argv[2];
            const int port = argc >= 4 ? parsePort(argv[3]) : kDefaultPort;
            runClient(host, port);
            return 0;
        }

        printUsage(argv[0]);
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << std::endl;
        return 1;
    }
}

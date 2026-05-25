#include "network.hpp"
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

static std::atomic<bool> gServerStop(false);

static void serverThread(int port)
{
    Server srv(1);
    GameState gs;

    memset(&gs, 0, sizeof(gs));
    gs.phase = PREFLOP;

    if (!srv.init(port))
    {
        fprintf(stderr, "comm-test: server failed to bind port %d\n", port);
        return;
    }

    srv.update_game_state(gs);

    while (!gServerStop.load())
    {
        srv.poll_once(50);
    }

    srv.stop();
}

int main(void)
{
    int       port;
    int       passed;
    std::thread t;
    Client    cl;
    std::string line;

    port   = 10170;
    passed = 0;

    gServerStop.store(false);
    t = std::thread(serverThread, port);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));

    if (!cl.init(port, "127.0.0.1"))
    {
        fprintf(stderr, "FAIL: could not connect to server on port %d\n", port);
        gServerStop.store(true);
        t.join();
        return 1;
    }
    printf("PASS: client connected to server\n");
    passed++;

    if (!cl.recv_line(line) || line != "WELCOME")
    {
        fprintf(stderr, "FAIL: expected WELCOME, got \"%s\"\n", line.c_str());
        cl.stop();
        gServerStop.store(true);
        t.join();
        return 1;
    }
    printf("PASS: received WELCOME from server\n");
    passed++;

    if (!cl.send_line("PING") || !cl.recv_line(line) || line != "PONG")
    {
        fprintf(stderr, "FAIL: PING/PONG — got \"%s\"\n", line.c_str());
        cl.stop();
        gServerStop.store(true);
        t.join();
        return 1;
    }
    printf("PASS: PING/PONG handshake\n");
    passed++;

    if (!cl.send_line("GET_STATE") || !cl.recv_line(line) ||
        line.substr(0, 5) != "STATE")
    {
        fprintf(stderr, "FAIL: GET_STATE — got \"%s\"\n", line.c_str());
        cl.stop();
        gServerStop.store(true);
        t.join();
        return 1;
    }
    printf("PASS: GET_STATE received STATE response\n");
    passed++;

    if (!cl.send_line("EVENT bet:25") || !cl.recv_line(line) || line != "ACK")
    {
        fprintf(stderr, "FAIL: EVENT — got \"%s\"\n", line.c_str());
        cl.stop();
        gServerStop.store(true);
        t.join();
        return 1;
    }
    printf("PASS: EVENT command acknowledged\n");
    passed++;

    cl.stop();
    gServerStop.store(true);
    t.join();

    printf("\nAll %d communication tests passed.\n", passed);
    return 0;
}

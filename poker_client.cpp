#include "network.hpp"
#include "gui_client.hpp"
#include <cstdlib>

int main(int argc, char **argv)
{
    const char *host;
    int port;
    Client cl;

    host = (argc > 1) ? argv[1] : "127.0.0.1";
    port = (argc > 2) ? atoi(argv[2]) : 10170;

    cl.init(port, host);

    guiClientInit(argc, argv, &cl);

    cl.stop();
    return 0;
}

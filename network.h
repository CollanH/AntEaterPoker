//
// Created by clair on 5/21/2026.
//

#ifndef NETWORK_H
#define NETWORK_H
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#define SA struct sockaddr

class Client {
public:
    int sockfd = -1;
    int uid = -1;
    bool init(int port);



};

#endif //NETWORK_H

// Raw POSIX TCP client: getaddrinfo -> socket -> connect -> send/recv.
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

int main() {
    const char* h = std::getenv("SERVER_HOST");
    const char* p = std::getenv("SERVER_PORT");
    const std::string host = h ? h : "localhost";
    const std::string port = p ? p : "8080";

    // Resolve the hostname (Docker's DNS turns "ws-server" into a container IP).
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &res) != 0) {
        std::cerr << "[client] cannot resolve " << host << std::endl;
        return 1;
    }

    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (connect(fd, res->ai_addr, res->ai_addrlen) < 0) {  // TCP handshake happens here
        perror("[client] connect");
        return 1;
    }
    freeaddrinfo(res);
    std::cout << "[client] connected" << std::endl;

    for (const std::string msg : {"hello", "sockets", "in c++"}) {
        std::cout << "[client] sending: " << msg << std::endl;
        send(fd, msg.data(), msg.size(), 0);

        char buf[1024];
        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        if (n <= 0) break;
        std::cout << "[client] received: " << std::string(buf, n) << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }

    close(fd);
    std::cout << "[client] closed" << std::endl;
}

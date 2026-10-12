// Hand-written HTTP client: opens a connection per request, sends a GET, prints the raw response.
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdlib>
#include <iostream>
#include <string>

static void get(const std::string& host, const std::string& port, const std::string& path) {
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &res) != 0) {
        std::cerr << "[client] cannot resolve " << host << std::endl;
        return;
    }
    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (connect(fd, res->ai_addr, res->ai_addrlen) < 0) { perror("[client] connect"); freeaddrinfo(res); return; }
    freeaddrinfo(res);

    std::string req = "GET " + path + " HTTP/1.1\r\nHost: " + host + "\r\nConnection: close\r\n\r\n";
    std::cout << "[client] >>> GET " << path << std::endl;
    send(fd, req.data(), req.size(), 0);

    // The server closes the connection after responding, so read until recv() returns 0.
    std::string response;
    char buf[1024];
    ssize_t n;
    while ((n = recv(fd, buf, sizeof(buf), 0)) > 0) response.append(buf, n);
    std::cout << "[client] <<<\n" << response << std::endl;
    close(fd);
}

int main() {
    const char* h = std::getenv("SERVER_HOST");
    const char* p = std::getenv("SERVER_PORT");
    const std::string host = h ? h : "localhost";
    const std::string port = p ? p : "8080";
    for (const char* path : {"/", "/hello", "/missing"}) get(host, port, path);
}

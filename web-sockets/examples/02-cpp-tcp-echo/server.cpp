// Raw POSIX TCP echo server: socket -> bind -> listen -> accept -> recv/send.
// Handles one client at a time (blocking), which is enough to show the API.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdlib>
#include <cstring>
#include <iostream>

int main() {
    const char* env = std::getenv("PORT");
    const int port = env ? std::atoi(env) : 8080;

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);  // IPv4, TCP
    if (server_fd < 0) { perror("socket"); return 1; }

    int yes = 1;  // allow quick restart without "address already in use"
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;  // all interfaces
    addr.sin_port = htons(port);        // host -> network byte order

    if (bind(server_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(server_fd, 10) < 0) { perror("listen"); return 1; }
    std::cout << "[server] listening on 0.0.0.0:" << port << std::endl;

    while (true) {
        // accept() returns a NEW fd dedicated to this client; server_fd keeps listening.
        int client_fd = accept(server_fd, nullptr, nullptr);
        if (client_fd < 0) { perror("accept"); continue; }
        std::cout << "[server] client connected" << std::endl;

        char buf[1024];
        ssize_t n;
        // TCP is a byte stream: recv returns whatever bytes have arrived, not "one message".
        while ((n = recv(client_fd, buf, sizeof(buf), 0)) > 0) {
            std::cout << "[server] received: " << std::string(buf, n) << std::endl;
            send(client_fd, buf, n, 0);  // echo the bytes back
        }
        // n == 0 means the peer closed the connection; n < 0 is an error.
        std::cout << "[server] client disconnected" << std::endl;
        close(client_fd);
    }
}

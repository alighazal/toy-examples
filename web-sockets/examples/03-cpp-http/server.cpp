// Basic blocking HTTP/1.1 server on raw POSIX sockets.
// Same skeleton as the TCP echo server; only the bytes on the wire differ.
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <iostream>
#include <sstream>
#include <string>

int main() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(8080);
    if (bind(server_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(server_fd, 10) < 0) { perror("listen"); return 1; }
    std::cout << "[server] listening on 0.0.0.0:8080" << std::endl;

    while (true) {
        int client_fd = accept(server_fd, nullptr, nullptr);
        if (client_fd < 0) { perror("accept"); continue; }

        // 1. Read until the end of the headers ("\r\n\r\n"). One recv() may return only part of it.
        std::string req;
        char buf[1024];
        while (req.find("\r\n\r\n") == std::string::npos) {
            ssize_t n = recv(client_fd, buf, sizeof(buf), 0);
            if (n <= 0) break;
            req.append(buf, n);
        }

        // 2. Parse the request line: "GET /hello HTTP/1.1"
        std::istringstream line(req);
        std::string method, path, version;
        line >> method >> path >> version;
        std::cout << "[server] " << method << " " << path << std::endl;

        // 3. Build the response: status line, headers, blank line, body.
        std::string status = "200 OK", body;
        if (path == "/")            body = "Hello from C++!\n";
        else if (path == "/hello")  body = "Hello again\n";
        else { status = "404 Not Found"; body = "not found\n"; }

        std::string res =
            "HTTP/1.1 " + status + "\r\n"
            "Content-Type: text/plain\r\n"
            "Content-Length: " + std::to_string(body.size()) + "\r\n"
            "Connection: close\r\n"
            "\r\n" + body;

        send(client_fd, res.data(), res.size(), 0);
        close(client_fd);  // Connection: close -> one request per connection
    }
}

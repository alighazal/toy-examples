// HTTP + WebSocket server on raw POSIX sockets (RFC 6455), no external libraries.
// Plain requests get an HTTP response; requests with "Upgrade: websocket" are switched
// to the WebSocket protocol on the same socket. Blocking and single-threaded: a
// WebSocket client occupies the server until it disconnects.
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <csignal>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>

// ---------- SHA-1 and base64 (needed for the handshake) ----------

static std::string sha1(const std::string& data) {
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    std::string msg = data;
    uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    msg += static_cast<char>(0x80);
    while (msg.size() % 64 != 56) msg += '\0';
    for (int i = 7; i >= 0; --i) msg += static_cast<char>(bits >> (i * 8));

    auto rol = [](uint32_t v, int n) { return (v << n) | (v >> (32 - n)); };
    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i)
            w[i] = (uint8_t(msg[off + i * 4]) << 24) | (uint8_t(msg[off + i * 4 + 1]) << 16) |
                   (uint8_t(msg[off + i * 4 + 2]) << 8) | uint8_t(msg[off + i * 4 + 3]);
        for (int i = 16; i < 80; ++i) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            uint32_t f, k;
            if (i < 20)      { f = (b & c) | (~b & d);          k = 0x5A827999; }
            else if (i < 40) { f = b ^ c ^ d;                   k = 0x6ED9EBA1; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
            else             { f = b ^ c ^ d;                   k = 0xCA62C1D6; }
            uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol(b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }
    std::string out;
    for (uint32_t v : h)
        for (int i = 3; i >= 0; --i) out += static_cast<char>(v >> (i * 8));
    return out;
}

static std::string base64(const std::string& in) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3) {
        uint32_t v = (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8) | uint8_t(in[i + 2]);
        out += t[v >> 18]; out += t[(v >> 12) & 63]; out += t[(v >> 6) & 63]; out += t[v & 63];
    }
    if (i + 1 == in.size()) {
        uint32_t v = uint8_t(in[i]) << 16;
        out += t[v >> 18]; out += t[(v >> 12) & 63]; out += "==";
    } else if (i + 2 == in.size()) {
        uint32_t v = (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8);
        out += t[v >> 18]; out += t[(v >> 12) & 63]; out += t[(v >> 6) & 63]; out += '=';
    }
    return out;
}

// ---------- socket helpers ----------

// recv() may return fewer bytes than asked (TCP is a stream), so loop until we have n.
static bool recv_exact(int fd, void* buf, size_t n) {
    auto* p = static_cast<char*>(buf);
    while (n > 0) {
        ssize_t r = recv(fd, p, n, 0);
        if (r <= 0) return false;
        p += r; n -= r;
    }
    return true;
}

static void send_all(int fd, const std::string& s) {
    size_t sent = 0;
    while (sent < s.size()) {
        ssize_t r = send(fd, s.data() + sent, s.size() - sent, 0);
        if (r <= 0) return;
        sent += r;
    }
}

// ---------- WebSocket frames ----------
//  byte 0: FIN(1) RSV(3) opcode(4)      byte 1: MASK(1) payload length(7)
//  [extended length: 2 bytes if len==126, 8 bytes if len==127] [mask key: 4 bytes] payload

enum Opcode : uint8_t { TEXT = 0x1, CLOSE = 0x8, PING = 0x9, PONG = 0xA };

static void send_frame(int fd, uint8_t opcode, const std::string& payload) {
    std::string f;
    f += static_cast<char>(0x80 | opcode);  // FIN=1: whole message in one frame
    if (payload.size() < 126) {
        f += static_cast<char>(payload.size());
    } else if (payload.size() <= 0xFFFF) {
        f += static_cast<char>(126);
        f += static_cast<char>(payload.size() >> 8);
        f += static_cast<char>(payload.size() & 0xFF);
    } else {
        f += static_cast<char>(127);
        for (int i = 7; i >= 0; --i) f += static_cast<char>(uint64_t(payload.size()) >> (i * 8));
    }
    f += payload;  // server -> client frames are NOT masked
    send_all(fd, f);
}

static bool read_frame(int fd, uint8_t& opcode, std::string& payload) {
    uint8_t hdr[2];
    if (!recv_exact(fd, hdr, 2)) return false;
    opcode = hdr[0] & 0x0F;
    bool masked = hdr[1] & 0x80;
    uint64_t len = hdr[1] & 0x7F;
    if (len == 126) {
        uint8_t e[2];
        if (!recv_exact(fd, e, 2)) return false;
        len = (e[0] << 8) | e[1];
    } else if (len == 127) {
        uint8_t e[8];
        if (!recv_exact(fd, e, 8)) return false;
        len = 0;
        for (int i = 0; i < 8; ++i) len = (len << 8) | e[i];
    }
    if (len > (1u << 20)) return false;  // refuse payloads over 1 MiB
    uint8_t mask[4] = {0, 0, 0, 0};
    if (masked && !recv_exact(fd, mask, 4)) return false;  // client -> server frames are always masked
    payload.resize(len);
    if (len && !recv_exact(fd, payload.data(), len)) return false;
    if (masked)
        for (uint64_t i = 0; i < len; ++i) payload[i] ^= mask[i % 4];
    return true;
}

static void websocket_session(int fd) {
    send_frame(fd, TEXT, "welcome! (pushed by the server)");  // servers can speak first
    uint8_t opcode;
    std::string payload;
    while (read_frame(fd, opcode, payload)) {
        if (opcode == TEXT) {
            std::cout << "[server] ws received: " << payload.substr(0, 40)
                      << (payload.size() > 40 ? "... (" + std::to_string(payload.size()) + " bytes)" : "") << std::endl;
            send_frame(fd, TEXT, "echo: " + payload);
        } else if (opcode == PING) {
            send_frame(fd, PONG, payload);  // must echo the ping payload
        } else if (opcode == CLOSE) {
            send_frame(fd, CLOSE, payload);  // echo the status code back
            break;
        }  // fragmented messages (continuation frames) are not supported in this toy
    }
    std::cout << "[server] ws client disconnected" << std::endl;
}

// ---------- HTTP ----------

static std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

static void handle_connection(int fd) {
    std::string req;
    char buf[1024];
    while (req.find("\r\n\r\n") == std::string::npos) {
        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        if (n <= 0) return;
        req.append(buf, n);
    }

    std::istringstream line(req);
    std::string method, path, version;
    line >> method >> path >> version;
    std::cout << "[server] " << method << " " << path << std::endl;

    // WebSocket upgrade: reply 101 with Sec-WebSocket-Accept = base64(sha1(key + GUID)).
    std::string lreq = lower(req);
    size_t k = lreq.find("sec-websocket-key:");
    if (lreq.find("upgrade: websocket") != std::string::npos && k != std::string::npos) {
        size_t start = k + std::string("sec-websocket-key:").size();
        size_t end = req.find("\r\n", start);
        std::string key = req.substr(start, end - start);
        key.erase(0, key.find_first_not_of(' '));
        key.erase(key.find_last_not_of(' ') + 1);

        std::string accept = base64(sha1(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"));
        send_all(fd,
                 "HTTP/1.1 101 Switching Protocols\r\n"
                 "Upgrade: websocket\r\n"
                 "Connection: Upgrade\r\n"
                 "Sec-WebSocket-Accept: " + accept + "\r\n\r\n");
        std::cout << "[server] upgraded to websocket" << std::endl;
        websocket_session(fd);
        return;
    }

    std::string status = "200 OK", body;
    if (path == "/")           body = "Hello from C++! (this server also speaks WebSocket)\n";
    else if (path == "/hello") body = "Hello again\n";
    else { status = "404 Not Found"; body = "not found\n"; }
    send_all(fd,
             "HTTP/1.1 " + status + "\r\n"
             "Content-Type: text/plain\r\n"
             "Content-Length: " + std::to_string(body.size()) + "\r\n"
             "Connection: close\r\n\r\n" + body);
}

int main() {
    signal(SIGPIPE, SIG_IGN);  // writing to a closed socket should return an error, not kill us

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(8080);
    if (bind(server_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(server_fd, 10) < 0) { perror("listen"); return 1; }
    std::cout << "[server] listening on 0.0.0.0:8080 (http + ws)" << std::endl;

    while (true) {
        int client_fd = accept(server_fd, nullptr, nullptr);
        if (client_fd < 0) { perror("accept"); continue; }
        handle_connection(client_fd);
        close(client_fd);
    }
}

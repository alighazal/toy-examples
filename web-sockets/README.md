# Web sockets & sockets: toy examples

Run any example with `./run.sh <name>` (needs Docker). `./run.sh` alone lists them.

| Example | What it shows |
|---|---|
| `01-echo` | WebSocket echo server + client in Node (`ws` library) |
| `02-cpp-tcp-echo` | Raw POSIX TCP echo server + client in C++ |
| `03-cpp-http` | Blocking HTTP/1.1 server + hand-written client in C++ |
| `04-cpp-websocket` | C++ server speaking HTTP **and** WebSocket (hand-written RFC 6455), tested with a Node `ws` client |

## Adding an example

Create `examples/<name>/` with either
- `server.js` + `client.js` (uses the shared Node `Dockerfile`), or
- its own `Dockerfile`.

Contract: the image takes `server` or `client` as its single argument. The server listens on 8080; the
client reads `SERVER_URL`, `SERVER_HOST`, `SERVER_PORT` (all set by `run.sh`).

## Docker networking

`run.sh` creates a user-defined bridge network (`websockets-net`) and attaches both containers.
- User-defined bridges have built-in DNS, so the client reaches the server as `ws-server`.
- No `-p` port publishing is needed for container-to-container traffic. Add `-p 8080:8080` to the server's
  `docker run` if you want to reach it from the host (e.g. from a browser).
- Servers must bind `0.0.0.0`, not `127.0.0.1`, or other containers can't connect.

## WebSockets in one minute

HTTP is request/response: the client always speaks first. WebSockets keep one TCP connection open and let
both sides send messages at any time.
1. Client sends a normal HTTP `GET` with `Upgrade: websocket` and a `Sec-WebSocket-Key`.
2. Server replies `101 Switching Protocols` with `Sec-WebSocket-Accept`
   (base64 of SHA-1 of key + a fixed GUID).
3. The same socket now carries WebSocket frames instead of HTTP.
4. Either side closes with a close frame.

URLs: `ws://` (plain) and `wss://` (TLS).

## Sockets in C++

C++ has no standard socket library; it uses the OS API (POSIX/BSD sockets, Winsock on Windows). A socket is a
file descriptor for one end of a connection; the kernel implements TCP.

Server: `socket()` -> `bind()` -> `listen()` -> `accept()` -> `recv()`/`send()` -> `close()`
Client: `socket()` -> `connect()` -> `send()`/`recv()` -> `close()`

Gotchas:
- `accept()` returns a **new** fd per client; the listening fd keeps listening.
- TCP is a **byte stream**: one `send` can arrive as several `recv`s and vice versa. You must frame messages
  (length prefix, delimiter, or a protocol like HTTP).
- Calls block by default. To serve many clients: thread per client, or `poll`/`epoll`/`kqueue` event loops
  (what Node's libuv does), usually with non-blocking sockets.
- Convert ports with `htons()`; every call returns -1 on error (details in `errno`).
- UDP uses `SOCK_DGRAM` with `sendto`/`recvfrom`: no connection, no delivery guarantee.
- A WebSocket server in C++ is this plus the HTTP upgrade and frame parsing; in practice use Boost.Beast,
  websocketpp or uWebSockets.

## A basic blocking HTTP server (`03-cpp-http`)

It is the TCP echo skeleton with a different protocol:
1. `recv()` in a loop until the headers end (`\r\n\r\n`), since one `recv` may return a partial request.
2. Parse the request line `GET /hello HTTP/1.1`.
3. `send()` a response: `HTTP/1.1 200 OK`, headers (`Content-Length`, `Connection: close`), blank line, body.
4. `close()` the connection (one request per connection).

Limitations: single-threaded, so one slow client stalls everyone; no request bodies (POST), no keep-alive, no
header parsing, minimal error handling. Try it from the host with `curl -i localhost:8080/hello` after
publishing the port.

## HTTP + WebSocket in one C++ server (`04-cpp-websocket`)

Same port, same accept loop. After reading the request headers, the server checks for `Upgrade: websocket`:
- **No**: answer with normal HTTP, as in `03`.
- **Yes**: reply `101 Switching Protocols` with `Sec-WebSocket-Accept = base64(sha1(key + GUID))`
  (SHA-1 and base64 are implemented in the file, no OpenSSL), then switch to reading frames on the same socket.

Frame layout: `FIN|opcode` byte, `MASK|len` byte, optional 2/8-byte extended length (len 126/127),
4-byte mask key, payload.
- Client -> server frames are always **masked** (XOR with the key); server -> client frames never are.
- Opcodes handled: text (echoed), ping (answered with pong), close (status code echoed back).
- The server pushes a `welcome!` message right after the upgrade, which plain HTTP cannot do.

The client is Node's `ws` library, so the hand-written server is checked against an independent implementation.
The image is therefore Node + a compiled C++ binary (see its `Dockerfile`).

Not supported: fragmented messages, binary frames, multiple simultaneous clients (a WebSocket client occupies
the single blocking thread), TLS.

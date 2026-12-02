# C++ WebSocket server (built from source) + Node client using the real `ws` library,
# so the hand-written server is tested against an independent implementation.
FROM alpine:3.20 AS build
RUN apk add --no-cache g++
WORKDIR /src
COPY examples/04-cpp-websocket/server.cpp ./
RUN g++ -std=c++17 -O2 -Wall -o server server.cpp

FROM node:22-alpine
RUN apk add --no-cache libstdc++
WORKDIR /app
COPY package.json ./
RUN npm install --omit=dev
COPY --from=build /src/server /app/server
COPY examples/04-cpp-websocket/client.js /app/client.js
ENTRYPOINT ["sh", "-c", "if [ \"$0\" = server ]; then exec /app/server; else exec node /app/client.js; fi"]

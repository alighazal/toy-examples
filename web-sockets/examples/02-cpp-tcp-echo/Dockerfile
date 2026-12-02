FROM alpine:3.20 AS build
RUN apk add --no-cache g++
WORKDIR /src
COPY examples/02-cpp-tcp-echo/server.cpp examples/02-cpp-tcp-echo/client.cpp ./
RUN g++ -std=c++17 -O2 -Wall -o server server.cpp && g++ -std=c++17 -O2 -Wall -o client client.cpp

FROM alpine:3.20
RUN apk add --no-cache libstdc++
COPY --from=build /src/server /src/client /app/
ENTRYPOINT ["sh", "-c", "exec /app/$0"]

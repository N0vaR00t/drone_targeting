FROM gcc:13 AS build
WORKDIR /src
COPY core/ core/
COPY adapter/ adapter/
COPY net/provided/net_codec.h net/provided/net_tcp.h net/provided/
RUN g++ -std=c++17 -Wall -Wextra -O2 -static-libstdc++ -static-libgcc \
    -Icore -Iadapter -Inet/provided \
    core/library.cpp adapter/protocol.cpp adapter/main.cpp \
    -o /core_adapter

FROM debian:bookworm-slim
COPY --from=build /core_adapter /usr/local/bin/core_adapter
ENTRYPOINT ["/usr/local/bin/core_adapter"]

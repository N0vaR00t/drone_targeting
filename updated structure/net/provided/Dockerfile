# Один образ на всі три надані вузли: у docker-compose.yml вони
# відрізняються лише командою запуску.
#
# Контекст збірки — тека hw10-network-adapter/ (у проєкті — net/).

FROM gcc:13 AS build
WORKDIR /src
COPY provided/ ./provided/
# -static-libstdc++: у кінцевому образі немає тієї версії libstdc++, з якою
# зібрано в образі gcc:13.
ARG FLAGS="-std=c++17 -Wall -Wextra -O2 -static-libstdc++ -static-libgcc"
RUN g++ $FLAGS provided/server/main.cpp -o /out-server \
 && g++ $FLAGS provided/proxy/main.cpp  -o /out-proxy \
 && g++ $FLAGS provided/client/main.cpp -o /out-client

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
        iproute2 netcat-openbsd \
    && rm -rf /var/lib/apt/lists/*
COPY --from=build /out-server /usr/local/bin/server
COPY --from=build /out-proxy  /usr/local/bin/proxy
COPY --from=build /out-client /usr/local/bin/client
COPY missions/ /missions/
COPY expected/ /expected/
CMD ["server", "--port", "7000", "--missions", "/missions"]

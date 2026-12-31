# Duas imagens. A última é a padrão:
#   docker build --target twitch -t adventure-twitch .   o jogo no chat da Twitch, com o HUD
#   docker build -t adventure .                          só o jogo no terminal

FROM alpine:3.23 AS build-twitch
RUN apk --no-cache add build-base cmake linux-headers openssl-dev
WORKDIR /src
COPY . ./
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
      -DADVENT_BUILD_HOST=ON -DADVENT_BUILD_HUD=ON -DADVENT_BUILD_TWITCH=ON \
  && cmake --build build -j "$(nproc)" \
  && cmake --install build --strip --prefix /inst

FROM alpine:3.23 AS twitch
RUN apk --no-cache add ca-certificates libssl3 libstdc++ \
  && adduser -D -u 1000 jogo && install -d -o jogo /dados
COPY --from=build-twitch /inst /usr/local
USER jogo
# As partidas e o login. Quem ler esta pasta pode falar pela conta.
ENV XDG_DATA_HOME=/dados XDG_CONFIG_HOME=/dados
VOLUME /dados
WORKDIR /dados
EXPOSE 9134
# De fora, publique só para o próprio computador: -p 127.0.0.1:9134:9134
ENTRYPOINT ["advent-twitch", "--hud", "--escutar", "0.0.0.0"]

FROM alpine:3.23 AS build-terminal
RUN apk --no-cache add build-base cmake
WORKDIR /src
COPY . ./
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DADVENT_STATIC=ON \
  && cmake --build build -j "$(nproc)" \
  && cmake --install build --strip --prefix /inst

FROM scratch AS terminal
COPY --from=build-terminal /inst/bin/advent /advent
ENV HOME=/root
WORKDIR /root
ENTRYPOINT ["/advent"]

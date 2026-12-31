FROM alpine:latest
RUN apk --no-cache add --virtual .build-dependencies \
  alpine-sdk cmake git

WORKDIR /root
COPY . ./
RUN git clean -fdx
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
  -DCMAKE_INSTALL_PREFIX=/ -DCMAKE_EXE_LINKER_FLAGS=-static
RUN cmake --build build
RUN cmake --install build --strip

FROM scratch
COPY --from=0 /bin/advent /advent

ENV WORKSPACE="/root"
ENV HOME="${WORKSPACE}"
WORKDIR "${WORKSPACE}"
ENTRYPOINT ["/advent"]

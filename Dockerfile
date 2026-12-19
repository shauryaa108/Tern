# build stage 
FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends build-essential cmake \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt .
COPY src ./src
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DTERN_BUILD_TESTS=OFF \
    && cmake --build build -j --target tern

# runtime stage
FROM ubuntu:24.04
RUN useradd --system --uid 10001 --no-create-home tern
COPY --from=build /src/build/tern /usr/local/bin/tern
COPY www /www
USER tern
EXPOSE 8080
ENTRYPOINT ["tern", "--root", "/www", "--port", "8080"]

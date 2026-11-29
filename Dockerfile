# QueueDesk web server for Render (or any Docker host).
# Build stage: compile the core, run the existing tests, build the HTTP server.
FROM ubuntu:24.04 AS build
RUN apt-get update \
 && apt-get install -y --no-install-recommends g++ cmake make \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt ./
COPY src ./src
COPY tests ./tests
COPY server ./server
COPY frontend ./frontend
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DQUEUEDESK_BUILD_WEB=ON \
 && cmake --build build --parallel \
 && ctest --test-dir build --output-on-failure --no-tests=error

# Runtime stage: only the server binary and the static frontend, run as a non-root user.
FROM ubuntu:24.04
RUN useradd --system --no-create-home queuedesk
WORKDIR /app
COPY --from=build /src/build/server/queuedesk_web /app/queuedesk_web
COPY --from=build /src/frontend /app/frontend
ENV QUEUEDESK_FRONTEND_DIR=/app/frontend \
    QUEUEDESK_MODE=deploy \
    PORT=10000
USER queuedesk
EXPOSE 10000
CMD ["/app/queuedesk_web"]

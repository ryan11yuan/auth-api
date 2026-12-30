# ---- Build stage: compile and run the test suite ----
FROM debian:bookworm-slim AS build
RUN apt-get update \
 && apt-get install -y --no-install-recommends gcc g++ make cmake ca-certificates libssl-dev \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt openapi.json ./
COPY src ./src
COPY tests ./tests
# The tests use a fake auth provider, so no Supabase project is needed here.
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
 && cmake --build build -j "$(nproc)" \
 && ctest --test-dir build --output-on-failure

# ---- Runtime stage: just the server, OpenSSL and the CA certificates ----
FROM debian:bookworm-slim
RUN apt-get update \
 && apt-get install -y --no-install-recommends libssl3 ca-certificates \
 && rm -rf /var/lib/apt/lists/* \
 && useradd --system --no-create-home authapi
COPY --from=build /src/build/auth_api /usr/local/bin/auth_api
USER authapi
# SUPABASE_URL and SUPABASE_KEY are given at run time: --env-file .env
ENV HOST=0.0.0.0 PORT=3000
EXPOSE 3000
CMD ["auth_api"]

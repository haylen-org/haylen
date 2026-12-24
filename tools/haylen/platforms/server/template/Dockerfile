# The container image of the dedicated server, which the tooling builds from the installed Release build of the server. The server writes its data in the volume `/data`, its log as JSON lines and answers its health checks on port 8081.
FROM debian:stable-slim

# The certificates of the authorities that the server checks HTTPS and WSS addresses against, which the slim image lacks.
RUN apt-get update && apt-get install --yes --no-install-recommends ca-certificates && rm -rf /var/lib/apt/lists/*
RUN useradd --system --no-create-home --home-dir /data server && mkdir /data && chown server /data
COPY --chown=root:root server/ /opt/server/

ENV HAYLEN_SERVER_DATA=/data HAYLEN_SERVER_LOG_FORMAT=jsonLines HAYLEN_SERVER_HEALTH_PORT=8081
VOLUME /data
EXPOSE 8081
USER server
WORKDIR /data
ENTRYPOINT ["/opt/server/{{EXECUTABLE}}"]

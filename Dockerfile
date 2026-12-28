FROM gcc:14-bookworm

WORKDIR /app

COPY record_store.h record_store.cpp web_server.cpp ./
COPY web ./web

RUN g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic \
    web_server.cpp record_store.cpp -o lost_found_server

ENV HOST=0.0.0.0
ENV DATA_FILE=/var/data/lost_found_data.txt

EXPOSE 8080

CMD ["./lost_found_server"]

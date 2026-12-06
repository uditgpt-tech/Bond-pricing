FROM gcc:13.3.0-bookworm

WORKDIR /app

COPY Makefile .
COPY src/ ./src/
COPY tests/ ./tests/
COPY data/ ./data/

RUN make build

CMD ["make", "run"]

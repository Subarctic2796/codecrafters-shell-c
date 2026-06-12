CC = gcc
CFLAGS = -Wall -Wextra -Wswitch-enum -g

SRC = src
SRCS = $(wildcard $(SRC)/*.c)

OBJ = obj
OBJS = $(patsubst $(SRC)/%.c, $(OBJ)/%.o, $(SRCS))

LIBS = -lreadline

BIN = shell

.PHONY: all build clean run release

all: build

release: CFLAGS = -Wall -Wextra -Wswitch-enum -Werror -O2 -DNDEBUG
release: clean
release: build

build: $(OBJS) $(SRC)/*.h
	$(CC) $(CFLAGS) -o $(BIN) $(OBJS) $(LIBS)

$(OBJ)/%.o: $(SRC)/%.c $(SRC)/*.h | $(OBJ)
	$(CC) $(CFLAGS) $(LIBS) -c $< -o $@

$(OBJ):
	[[ -d obj ]] || mkdir obj

clean:
	$(RM) -r $(BIN) ./$(OBJ)

run: build
	@HISTFILE=histfile ./$(BIN)

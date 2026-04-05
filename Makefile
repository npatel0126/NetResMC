CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -std=c11
TARGET  = netmc

SRCS = main.c graph.c packet.c queue.c routing.c simulation.c events.c stats.c utils.c
OBJS = $(SRCS:.c=.o)

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

run: all
	./$(TARGET) -n 20 -l 35 -t 200 -r 5 -o results.csv

clean:
	rm -f $(OBJS) $(TARGET) results.csv

# dependencies (keep these in sync if headers change)
main.o:       main.c simulation.h graph.h stats.h
graph.o:      graph.c graph.h queue.h packet.h
packet.o:     packet.c packet.h
queue.o:      queue.c queue.h packet.h graph.h
routing.o:    routing.c routing.h graph.h packet.h
simulation.o: simulation.c simulation.h graph.h packet.h queue.h routing.h events.h stats.h utils.h
events.o:     events.c events.h graph.h stats.h utils.h queue.h packet.h
stats.o:      stats.c stats.h
utils.o:      utils.c utils.h

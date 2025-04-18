CC = gcc
CFLAGS = -g -Wall
COMPILE_ONLY = -c $(CFLAGS)

SRC_DIR = Source
DATA_DIR = Data_Structs

MANAGER_OBJS = fss_manager.o List.o Queue.o
CONSOLE_OBJS = fss_console.o

MANAGER_EXEC = fss_manager
CONSOLE_EXEC = fss_console
WORKER_EXEC = worker


all: $(MANAGER_EXEC) $(CONSOLE_EXEC) $(WORKER_EXEC)


$(MANAGER_EXEC): $(MANAGER_OBJS)
	$(CC) $(CFLAGS) $(MANAGER_OBJS) -o $(MANAGER_EXEC)

$(CONSOLE_EXEC): $(CONSOLE_OBJS)
	$(CC) $(CFLAGS) $(CONSOLE_OBJS) -o $(CONSOLE_EXEC)

$(WORKER_EXEC): $(SRC_DIR)/fss_worker.c
	$(CC) $(CFLAGS) $(SRC_DIR)/fss_worker.c -o $(WORKER_EXEC)

fss_manager.o: $(SRC_DIR)/fss_manager.c
	$(CC) $(COMPILE_ONLY) $(SRC_DIR)/fss_manager.c -o fss_manager.o

fss_console.o: $(SRC_DIR)/fss_console.c
	$(CC) $(COMPILE_ONLY) $(SRC_DIR)/fss_console.c -o fss_console.o

List.o: $(DATA_DIR)/List.c
	$(CC) $(COMPILE_ONLY) $(DATA_DIR)/List.c -o List.o

Queue.o: $(DATA_DIR)/Queue.c
	$(CC) $(COMPILE_ONLY) $(DATA_DIR)/Queue.c -o Queue.o

# Clean
clean:
	rm -f *.o $(MANAGER_EXEC) $(CONSOLE_EXEC) $(WORKER_EXEC) fss_out fss_in logfile.txt consolelogfile.txt

# Run (manager in background, console in foreground)
run: all
	./$(MANAGER_EXEC) -l logfile.txt -c Source/config.txt -n 15 &
	./$(CONSOLE_EXEC) -l consolelogfile.txt

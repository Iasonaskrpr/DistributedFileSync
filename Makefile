CC = gcc
CFLAGS = -g -Wall
COMPILE_ONLY = -c $(CFLAGS)

SRC_DIR = Source
DATA_DIR = Data_Structs

MANAGER_OBJS = ObjectFiles/fss_manager.o ObjectFiles/List.o ObjectFiles/Queue.o
CONSOLE_OBJS = ObjectFiles/fss_console.o

MANAGER_EXEC = fss_manager
CONSOLE_EXEC = fss_console
WORKER_EXEC = worker

# Main target
all: ObjectFiles LogFiles backup $(MANAGER_EXEC) $(CONSOLE_EXEC) $(WORKER_EXEC)

ObjectFiles:
	mkdir -p ObjectFiles
LogFiles:
	mkdir -p LogFiles
backup:
	mkdir -p backup
# Rule to create the manager executable
$(MANAGER_EXEC): $(MANAGER_OBJS)
	$(CC) $(CFLAGS) $(MANAGER_OBJS) -o $(MANAGER_EXEC)

# Rule to create the console executable
$(CONSOLE_EXEC): $(CONSOLE_OBJS)
	$(CC) $(CFLAGS) $(CONSOLE_OBJS) -o $(CONSOLE_EXEC)

# Rule to create the worker executable
$(WORKER_EXEC): $(SRC_DIR)/fss_worker.c
	$(CC) $(CFLAGS) $(SRC_DIR)/fss_worker.c -o $(WORKER_EXEC)

# Rule to create object file for fss_manager
ObjectFiles/fss_manager.o: $(SRC_DIR)/fss_manager.c
	$(CC) $(COMPILE_ONLY) $(SRC_DIR)/fss_manager.c -o ObjectFiles/fss_manager.o

# Rule to create object file for fss_console
ObjectFiles/fss_console.o: $(SRC_DIR)/fss_console.c
	$(CC) $(COMPILE_ONLY) $(SRC_DIR)/fss_console.c -o ObjectFiles/fss_console.o

# Rule to create object file for List
ObjectFiles/List.o: $(DATA_DIR)/List.c
	$(CC) $(COMPILE_ONLY) $(DATA_DIR)/List.c -o ObjectFiles/List.o

# Rule to create object file for Queue
ObjectFiles/Queue.o: $(DATA_DIR)/Queue.c
	$(CC) $(COMPILE_ONLY) $(DATA_DIR)/Queue.c -o ObjectFiles/Queue.o

# Clean target
clean:
	rm -f ObjectFiles/*.o $(MANAGER_EXEC) $(CONSOLE_EXEC) $(WORKER_EXEC) fss_out fss_in
	rmdir ObjectFiles

# Run (manager in background, console in foreground)
run: all
	./$(MANAGER_EXEC) -l LogFiles/logfile.txt -c ConfigFiles/config.txt -n 15 &
	./$(CONSOLE_EXEC) -l LogFiles/consolelogfile.txt

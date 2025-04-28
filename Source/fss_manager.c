#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/select.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/inotify.h>
#include <time.h>
#include <ctype.h>
#include <sys/signalfd.h>
#include <sys/wait.h>
#include <errno.h>
#include "../Data_Structs/List.h"
#include "../Data_Structs/Queue.h"

#define BUF_SIZE 4096
#define dir_length 256
#define EVENT_BUF_LEN (1024 * (sizeof(struct inotify_event) + 16))
//Some needed global variables
char source[dir_length+1],target[dir_length+1]; //Source and target directory buffers
int worker_limit = -1;
char filename[dir_length];
char mode[10];
info* watch_info;
queue* wait_queue = NULL;
int active_workers = 0; //Keep track of active workers
list* info_list; //List that stores information about watches
int** pipes;
//A safe write function
int safe_write(int fd,const void* buffer,int length){
    int total_written = 0;
    const char *buf = buffer;
    int written;
    while (total_written < length) {
        written = write(fd, buf + total_written, length - total_written);
        if (written < 0) {
            perror("write failed");
            return -1;
        }
        total_written += written;
    }
    return total_written;
}
//Read exec report and return information
void read_exec_report(const char* report, char* op, char* stat, int* copied, int* skipped, char* filename, char* source, char* target, char* errors, int* err) {
    const char* ptr = report;
    char line[256];
    char file[64], error[128];
    errors[0] = '\0';
    filename[0] = '\0';
    *copied = *skipped = 0;

    while (*ptr) {
        int i = 0;
        while (*ptr && *ptr != '\n') {  // Read entire line
            line[i] = *ptr++;
            i++;
        }
        if (*ptr == '\n') ptr++;
        line[i] = '\0';

        if (!strncmp(line, "OPERATION:", 10)) {
            sscanf(line, "OPERATION: %s", op);
        } 
        else if (!strncmp(line, "STATUS:", 7)) {
            sscanf(line, "STATUS: %s", stat);
        } 
        else if (!strncmp(line, "DETAILS:", 8)) {
            const char *details = line + 8;
            while (*details == ' ') 
                details++;
            if (isdigit(*details)) {
                sscanf(details, "%d files copied, %d skipped", copied, skipped);
            } 
            else {
                // If details contain general error messages (e.g., "Can't open Source directory")
                sscanf(details, "%[^\n]", filename);
            }
        }
        else if (!strncmp(line, "SOURCE:", 7)) {
            sscanf(line, "SOURCE: %s", source);
        } 
        else if (!strncmp(line, "TARGET:", 7)) {
            sscanf(line, "TARGET: %s", target);
        }
        else if (!strncmp(line, "ERRORS:", 7)) {
            // Process error messages from the ERRORS line
            const char* err_msg = line + 7;
            while (*err_msg == ' ') 
                err_msg++;
            sscanf(err_msg, "%[^\n]", errors);  // Capture the error message (e.g., "No such file or directory")
            *err += 1;
        }
        else if (!strncmp(line, "- File", 6)) {
            if (sscanf(line, "- File %[^:]: %[^\n]", file, error) == 2) {
                strcat(errors, "File: ");
                strcat(errors, file);
                strcat(errors, " - ");
                strcat(errors, error);
                strcat(errors, " ");
                *err += 1;
            }
        }
    }
}
//Execute a worker and open pipe and store it in the appropriate index
void exec_worker(){
    int i;
    pid_t worker;
    pop(&wait_queue,source,target,filename,mode);
    for(i=0;i<worker_limit;i++){//Find index for a pipe we connect 
        
        if(pipes[i][0] == -1){
            break;
        }
    }
    if(pipe(pipes[i]) < 0){
        perror("Couldn't open pipe");
        exit(1);
    }
    
    if((worker = fork()) == 0){
        close(pipes[i][0]); //Close read end for child
        dup2(pipes[i][1],STDOUT_FILENO); //Duplicate pipe write end to stdout so we can write to pipe after exec
        close(pipes[i][1]);
        execl("./worker","worker",source,target,filename,mode,NULL);
        perror("Couldn't execute worker");
        exit(1);
    }
    else{
        close(pipes[i][1]);//Close write end for parent
        search(info_list,source,-1,NULL,&watch_info);
        activate_sync(&watch_info,worker,i);
    }
    active_workers++;
}
//Read command and make dure it is correct
int read_console_command(char* msgbuf, char* command, char* source, char* target) {
    int parsed = sscanf(msgbuf, "%s %s %s", command, source, target);
    if (parsed < 1) return 0;

    if (strcmp(command, "shutdown") == 0) {
        return 1;
    }
    if (strcmp(command, "add") == 0) {
        return (parsed == 3); 
    }
    if (strcmp(command, "cancel") == 0 || strcmp(command, "status") == 0 || strcmp(command, "sync") == 0) {
        return (parsed >= 2); 
    }

    return 0; 
}

//Reads a single line from the config file and keeps track of index
void read_config_line(char* source,char* target,char* config,int* i){
    int ind=0;
    while(config[*i] != ' '){
        source[ind] = config[*i];
        ind++;
        (*i)++;
    }
    source[ind] = '\0';
    (*i)++;
    ind = 0;
    while(config[*i] != '\n'&& config[*i] != '\0'){
        target[ind] = config[*i];
        ind++;
        (*i)++;
    }
    target[ind] = '\0';
    (*i)++;
}

int main(int argc, char* argv[]){
    char* fss_in = "fss_in";
    char* fss_out = "fss_out";
    int waiting =0;
    char command[20];
    int fd_log;
    char buf[BUF_SIZE+1];
    int i = 0;
    fd_set read_fds;
    struct inotify_event *event;
    sigset_t mask;
    int status_child;
    int pipe_index = -1;
    int fd_in, fd_out, fd_config, fd_inot; //Initializing file descriptors
    int config_index = 0; //We need this to keep track of config file line
    char *logfile = NULL; //Used to store logfile
    char *configfile = NULL; //Used to store configfile
    char config_buf[BUF_SIZE]; //Will be used to read config file
    char time_str[20]; //Used to store time
    char operation[20];
    char status[20];
    char errors[dir_length];
    pid_t id;
    int cop,skp;
    int error = 0;
    int config_length; //Used to keep track of configuration file length
    char inotify_buffer[EVENT_BUF_LEN];
    int max_fd;
    int actvt;
    int event_index;
    time_t now;
    struct tm* t;
    char log_message[BUF_SIZE];
    char pipe_buffer[257];
    int shutdown = 0;
    int wd;
    int msglen; //Length of message specified before message sent
    int fd_signal;
    //Initialize all variables files and data structs we need
    list_init(&info_list);
    sigemptyset(&mask);
    sigaddset(&mask, SIGCHLD);
    if (sigprocmask(SIG_BLOCK, &mask, NULL) == -1) {
        perror("sigprocmask");
        exit(EXIT_FAILURE);
    }
    for(int i = 1; i<argc;i+=2){
        if(!strcmp(argv[i],"-l")){
            logfile = argv[i+1];
        }
        else if(!strcmp(argv[i],"-c")){
            configfile = argv[i+1];
        }
        else if(!strcmp(argv[i],"-n")){
            worker_limit = atoi(argv[i+1]);
        }
        else{
            fprintf(stderr, "Correct use: %s -l <logfile> -c <configfile> -n <worker_limit>\n", argv[0]);
            exit(EXIT_FAILURE);
        }
    }
    //If no log file or config file was given exit
    if (logfile == NULL || configfile == NULL) {
        fprintf(stderr, "Insuffiecient parameters\n");
        exit(EXIT_FAILURE);
    }
    //It is not required to have a specified number default is five
    else if(worker_limit == -1){
        worker_limit = 5;
    }
    //Initialize pipes array used to keep track of all open pipes
    pipes = malloc(worker_limit*sizeof(int*));
    for(i=0;i<worker_limit;i++){
        pipes[i] = malloc(2*sizeof(int));
        pipes[i][0] = -1;
        pipes[i][1] = -1;
    }
    //Unlink in case they exist from previous run
    unlink(fss_in);
    unlink(fss_out);
    if((fd_log = open(logfile,O_RDWR|O_CREAT|O_TRUNC,0644)) < 0){
        perror("Couldn't open log file");
        exit(1);
    }
    if(mkfifo(fss_in,0666) == -1){
        perror("Can't make in pipe");
        exit(1);
    }
    if(mkfifo(fss_out,0666) == -1){
        perror("Can't make out pipe");
        exit(1);
    }
    if((fd_in=open(fss_in,O_RDWR|O_NONBLOCK)) < 0){
        perror("Can't open in pipe");
        exit(1);
    }
    if((fd_out=open(fss_out,O_RDWR)) < 0){
        perror("Can't open out pipe");
        exit(1);
    }
    if((fd_inot = inotify_init1(IN_NONBLOCK)) == -1){
        perror("Can't initialize inotify");
        exit(1);
    }
    if((fd_config = open(configfile,O_RDONLY))<0){
        perror("Can't open config file");
        exit(1);
    }
    if((config_length = read(fd_config,config_buf,BUF_SIZE)) < 0){
        perror("Can't read config file");
        exit(1);
    }
    if((fd_signal = signalfd(-1, &mask, 0)) == -1){
        perror("signalfd");
        exit(EXIT_FAILURE);
    }
    //Read every line, add a watch and synchronize directory with target
    while(config_index < config_length){
        read_config_line(source,target,config_buf,&config_index);
        wd = inotify_add_watch(fd_inot,source,IN_CREATE|IN_DELETE|IN_MODIFY);
        if(wd == -1){
            now = time(NULL);
            t = localtime(&now);
            strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
            snprintf(log_message,sizeof(log_message),"[%s] Failed to monitor %s: %s\n",time_str,source,strerror(errno));
            msglen = strlen(log_message);
            printf("%s",log_message);
            continue;
        }
        push(&wait_queue,source,target,"ALL","FULL");
        waiting++;
        now = time(NULL);
        t = localtime(&now);
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
        create_info(&watch_info,source,target,time_str,wd,1,-1);
        insert(info_list,watch_info);
        snprintf(log_message, sizeof(log_message), "[%s] Added directory: %s -> %s\n", time_str, source, target);
        msglen = strlen(log_message);
        safe_write(fd_log,log_message,msglen);
        printf("%s",log_message);
        snprintf(log_message, sizeof(log_message), "Monitoring started for %s\n", source);
        safe_write(fd_log,log_message,strlen(log_message));
        printf("%s",log_message);
        fflush(stdout);
        if(active_workers < worker_limit){
            exec_worker();    
            waiting--;
            }
        }
    //While shutdown command isnt given monitor for any change in a file, any message from fss in pipe or any SIGCHLD signal
    while(!shutdown){
        FD_ZERO(&read_fds);
        FD_SET(fd_inot, &read_fds);  // Add inotify FD to read set
        FD_SET(fd_in, &read_fds);     // Add pipe FD to read set
        FD_SET(fd_signal,&read_fds); //Use signalfd instead of self pipe
        max_fd = fd_inot;
        if (fd_in > max_fd) max_fd = fd_in;
        if (fd_signal > max_fd) max_fd = fd_signal;
        actvt = select(max_fd+1, &read_fds, NULL,NULL,NULL);
        if(actvt < 0){
            if (errno == EINTR) continue;
            perror("Error in select");
            exit(1);
        }
        //If inotify event is sent do call worker with right parameters to sync
        if (FD_ISSET(fd_inot, &read_fds)) {
            int length = read(fd_inot, inotify_buffer, EVENT_BUF_LEN);
            if(length<0 && errno != EAGAIN){
                perror("inotify read failed");
                exit(1);
            }
            event_index = 0;
            while(event_index<length){ //We read all events that occured
                event = (struct inotify_event *) &inotify_buffer[event_index];
                if(event->len > 0 && event->name[0] != '\0'){
                    if (event->mask & IN_MODIFY)
                        strcpy(mode,"MODIFIED");
                    else if (event->mask & IN_DELETE)
                        strcpy(mode,"DELETED");
                    else if(event->mask & IN_CREATE)
                        strcpy(mode,"ADDED");
                    search(info_list,NULL,event->wd,NULL,&watch_info);
                    if(strcmp(IsSyncing(watch_info),"Active")){ //Only sync if directory isnt already syncing
                        push(&wait_queue,GetSource(watch_info),GetTarget(watch_info),event->name,mode);
                        waiting++;
                        if(active_workers<worker_limit){
                            exec_worker();
                            waiting--;
                        }
                    }
                }
                event_index += sizeof(struct inotify_event) + event->len;
            }
        }
        //If command was given from console process it and do the appropriate action
        if (FD_ISSET(fd_in, &read_fds)) {
            while(read(fd_in,&msglen,sizeof(int))>0){
                read(fd_in,pipe_buffer,msglen);
                if (msglen < sizeof(pipe_buffer))
                    pipe_buffer[msglen] = '\0'; 
                else
                    pipe_buffer[sizeof(pipe_buffer)-1] = '\0'; 
                if(read_console_command(pipe_buffer,command,source,target) == 0){
                    strcpy(pipe_buffer,"Invalid Command\n");
                    msglen = strlen(pipe_buffer);
                    safe_write(fd_out,&msglen,sizeof(int));
                    safe_write(fd_out,pipe_buffer,msglen);
                    continue;
                }
                now = time(NULL);
                t = localtime(&now);
                strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
                if(!strncmp(command,"shutdown",8)){
                    shutdown = 1;
                    break;
                }
                //Monitor source file and exec worker to sychronize
                if(!strcmp(command, "add")){
                    if(search(info_list,source,-1,target,&watch_info) == 1 && IsActive(watch_info) == 1){
                        snprintf(log_message, sizeof(log_message), "[%s] Already monitored: %s\n", time_str, source);
                        msglen = strlen(log_message)+1;
                        safe_write(fd_out,&msglen,sizeof(int));
                        safe_write(fd_out,log_message,msglen);
                    }
                    else{
                        wd = inotify_add_watch(fd_inot,source,IN_CREATE|IN_DELETE|IN_MODIFY);
                        if(wd == -1){
                            snprintf(log_message,sizeof(log_message),"[%s] Failed to monitor %s: %s\n",time_str,source,strerror(errno));
                            msglen = strlen(log_message)+1;
                            safe_write(fd_out,&msglen,sizeof(int));
                            safe_write(fd_out,log_message,msglen);
                            continue;
                        }
                        push(&wait_queue,source,target,"ALL","FULL");
                        waiting++;
                        now = time(NULL);
                        t = localtime(&now);
                        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
                        create_info(&watch_info,source,target,time_str,wd,1,-1);
                        insert(info_list,watch_info);
                        snprintf(log_message, sizeof(log_message), "[%s] Added directory: %s -> %s\n", time_str, source, target);
                        msglen = strlen(log_message);
                        safe_write(fd_out,&(msglen),sizeof(int));
                        safe_write(fd_out,log_message,msglen);
                        safe_write(fd_log,log_message,msglen);
                        printf("%s",log_message);
                        snprintf(log_message, sizeof(log_message), "Monitoring started for %s\n", source);
                        safe_write(fd_log,log_message,strlen(log_message));
                        printf("%s",log_message);
                        fflush(stdout);
                        if(active_workers < worker_limit){
                            exec_worker();    
                            waiting--;
                            }
                    }
                }
                //Remove watch but keep info in case it is activated again
                else if(!strcmp(command,"cancel")){
                    if(search(info_list,source,-1,NULL,&watch_info) == 0 && IsActive(watch_info)){
                        snprintf(log_message, sizeof(log_message), "[%s] Directory not monitored: %s\n", time_str, source);
                        msglen = strlen(log_message)+1;
                        safe_write(fd_out,&msglen,sizeof(int));
                        safe_write(fd_out,log_message,msglen);
                    }
                    else{
                        if (inotify_rm_watch(fd_inot, GetWD(watch_info)) == -1) {
                            perror("inotify_rm_watch failed");
                            continue;
                        }
                        DeactivateWatch(&watch_info);
                        snprintf(log_message, sizeof(log_message), "[%s] Monitoring stopped for: %s\n", time_str, source);
                        msglen = strlen(log_message)+1;
                        safe_write(fd_out,&msglen,sizeof(int));
                        safe_write(fd_out,log_message,msglen);
                        safe_write(fd_log,log_message,msglen-1);
                        }
                }
                //Print status with info from list
                else if(!strcmp(command,"status")){
                    if(search(info_list,source,-1,NULL,&watch_info) == 0){
                        snprintf(log_message, sizeof(log_message), "[%s] Directory not monitored: %s\n", time_str, source);
                        msglen = strlen(log_message)+1;
                        safe_write(fd_out,&msglen,sizeof(int));
                        safe_write(fd_out,log_message,msglen);
                        continue;
                    }
                    snprintf(log_message, sizeof(log_message), "[%s] Status requested for: %s\n", time_str, source);
                    safe_write(fd_log,log_message,strlen(log_message));
                    printf("%s",log_message);
                    if(IsActive(watch_info) == 1)
                        snprintf(log_message, sizeof(log_message), "Directory: %s\nTarget: %s\nLast Sync: %s\nErrors: %d\nStatus:%s\n",source,GetTarget(watch_info),GetSyncTime(watch_info),GetErrorCount(watch_info),"Active");
                    else
                        snprintf(log_message, sizeof(log_message), "Directory: %s\nTarget: %s\nLast Sync: %s\nErrors: %d\nStatus:%s\n",source,GetTarget(watch_info),GetSyncTime(watch_info),GetErrorCount(watch_info),"Inactive");    
                    msglen = strlen(log_message)+1;
                    safe_write(fd_out,&msglen,sizeof(int));
                    safe_write(fd_out,log_message,msglen);
                }
                //Sync source directory with target, if source file monitoring is inactive add watch and synchronize
                else if(!strcmp(command,"sync")){
                    if(search(info_list,source,-1,NULL,&watch_info) == 0){
                        snprintf(log_message, sizeof(log_message), "[%s] Directory not monitored: %s\n", time_str, source);
                        msglen = strlen(log_message)+1;
                        safe_write(fd_out,&msglen,sizeof(int));
                        safe_write(fd_out,log_message,msglen);
                    }
                    else{
                        if(!strcmp(IsSyncing(watch_info),"Active")){
                            snprintf(log_message, sizeof(log_message), "[%s] Sync already in progress: %s\n", time_str, source);
                            msglen = strlen(log_message)+1;
                            safe_write(fd_out,&msglen,sizeof(int));
                            safe_write(fd_out,log_message,msglen);
                        }
                        else{
                            if(!IsActive(watch_info)){
                                wd = inotify_add_watch(fd_inot,source,IN_CREATE|IN_DELETE|IN_MODIFY);
                                if(wd == -1){
                                    snprintf(log_message,sizeof(log_message),"[%s] Failed to activate sync %s: %s\n",time_str,source,strerror(errno));
                                    msglen = strlen(log_message)+1;
                                    safe_write(fd_out,&msglen,sizeof(int));
                                    safe_write(fd_out,log_message,msglen);
                                    continue;
                                }
                                else{
                                    ActivateWatch(&watch_info,wd);
                                }    
                            }
                            snprintf(log_message, sizeof(log_message), "[%s] Syncing directory: %s -> %s\n", time_str, source,GetTarget(watch_info));
                            safe_write(fd_log,log_message,strlen(log_message));
                            msglen = strlen(log_message)+1;
                            safe_write(fd_out,&msglen,sizeof(int));
                            safe_write(fd_out,log_message,msglen);
                            push(&wait_queue,source,GetTarget(watch_info),"ALL","FULL");
                            waiting++;
                            if(active_workers < worker_limit){
                                exec_worker();
                                waiting--;
                            }
                        }
                    }
                }
            }
        }
        if(FD_ISSET(fd_signal,&read_fds)){ //Handle children exiting here
            struct signalfd_siginfo siginfo;
            ssize_t s = read(fd_signal, &siginfo, sizeof(siginfo)); //Read signal info if not select will always see it as ready for read 
            if (s != sizeof(siginfo)) 
                perror("read signalfd");
            else{
                while ((id = waitpid(-1,&status_child,WNOHANG) )> 0) { // If a child has exited
                    if (WIFEXITED(status_child)) {
                        deactivate_by_pid(info_list,id,&pipe_index);
                        if (pipe_index < 0) break;
                        ssize_t n;
                        size_t total = 0;
                        while ((n = read(pipes[pipe_index][0], buf + total, BUF_SIZE - total)) > 0) {
                            total += n;
                            if (total >= BUF_SIZE) break;
                        } 
                        close(pipes[pipe_index][0]);
                        pipes[pipe_index][1] = -1;
                        pipes[pipe_index][0] = -1;
                        active_workers--;
                        buf[total] = '\0';
                        read_exec_report(buf,operation,status,&cop,&skp,filename,source,target,errors,&error);
                        now = time(NULL);
                        t = localtime(&now);
                        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
                        //If these are 0 means we have a file synchronization
                        if(cop == 0&& skp == 0){
                            if(error == 0)
                                snprintf(log_message, sizeof(log_message), "[%s] [%s] [%s] [%d] [%s] [%s] [%s]\n", time_str, source, target,id,operation,status,filename);
                            else
                                snprintf(log_message, sizeof(log_message), "[%s] [%s] [%s] [%d] [%s] [%s] [%s]\n", time_str, source, target,id,operation,status,errors);
                        }
                        //If they arent 0 means  we have a full synchronization
                        else{
                            if(skp == 0){
                                snprintf(log_message, sizeof(log_message), "[%s] [%s] [%s] [%d] [%s] [%s] [%d files copied]\n", time_str, source, target,id,operation,status,cop);
                            }
                            else{
                                snprintf(log_message, sizeof(log_message), "[%s] [%s] [%s] [%d] [%s] [%s] [%d files copied, %d skipped]\n", time_str, source, target,id,operation,status,cop,skp);
                            }
                            printf("[%s] Sync completed %s -> %s Errors:%d\n",time_str,source,target,error);
                            fflush(stdout);
                        }
                        UpdateErrors(info_list,source,error);
                        error = 0;
                        safe_write(fd_log,log_message,strlen(log_message));
                        if(waiting>0){
                            exec_worker();
                            waiting--;
                        }
                    }
                }
            }
            if(id == -1 && errno != ECHILD){
                perror("Child exited abruptly");
                exit(EXIT_FAILURE);
            }
        }
    }

    //Shutdown command was given add pipe communication for console
    now = time(NULL);
    t = localtime(&now);
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
    printf("[%s] Shutting down manager...\n", time_str);
    if(active_workers>0||waiting>0){
        printf("[%s] Waiting for all active workers to finish.\n", time_str);
        if(waiting>0)
            printf("[%s] Processing remaining queued tasks.\n", time_str);
        while(active_workers>0||waiting>0) //Wait until all workers and queued tasks are done until the wait for signal
            if (WIFEXITED(status_child)) {
                deactivate_by_pid(info_list,id,&pipe_index);
                if (pipe_index < 0) break;
                ssize_t n;
                size_t total = 0;
                while ((n = read(pipes[pipe_index][0], buf + total, BUF_SIZE - total)) > 0) {
                    total += n;
                    if (total >= BUF_SIZE) break;
                } 
                close(pipes[pipe_index][0]);
                pipes[pipe_index][1] = -1;
                pipes[pipe_index][0] = -1;
                active_workers--;
                buf[total] = '\0';
                read_exec_report(buf,operation,status,&cop,&skp,filename,source,target,errors,&error);
                now = time(NULL);
                t = localtime(&now);
                strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
                if(cop == 0&& skp == 0){
                    if(error == 0)
                        snprintf(log_message, sizeof(log_message), "[%s] [%s] [%s] [%d] [%s] [%s] [%s]\n", time_str, source, target,id,operation,status,filename);
                    else
                        snprintf(log_message, sizeof(log_message), "[%s] [%s] [%s] [%d] [%s] [%s] [%s]\n", time_str, source, target,id,operation,status,errors);
                }
                else{
                    if(skp == 0){
                        snprintf(log_message, sizeof(log_message), "[%s] [%s] [%s] [%d] [%s] [%s] [%d files copied]\n", time_str, source, target,id,operation,status,cop);
                    }
                    else{
                        snprintf(log_message, sizeof(log_message), "[%s] [%s] [%s] [%d] [%s] [%s] [%d files copied, %d skipped]\n", time_str, source, target,id,operation,status,cop,skp);
                    }
                    printf("[%s] Sync completed %s -> %s Errors:%d\n",time_str,source,target,error);
                    fflush(stdout);
                }
                UpdateErrors(info_list,source,error);
                error = 0;
                safe_write(fd_log,log_message,strlen(log_message));
                if(waiting>0){
                    exec_worker();
                    waiting--;
                }
            }
            if(active_workers>0)
                pause();
    }
    //Make sure we have no data leaks and we shut down everything properly
    destroy_list(info_list);
    destroy(wait_queue);
    for(i=0;i<worker_limit;i++){
        free(pipes[i]);
    }
    free(pipes);
    now = time(NULL);
    t = localtime(&now);
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
    snprintf(log_message,sizeof(log_message),"[%s] Manager shutdown complete exiting now.\n", time_str);
    msglen = strlen(log_message);
    fflush(stdout);
    safe_write(fd_out,&msglen,sizeof(int));
    safe_write(fd_out,log_message,msglen);
    safe_write(fd_log,log_message,msglen); 
    fsync(fd_out);    
    fsync(fd_log);
    sleep(1);        
    close(fd_out);        
    close(fd_log); 
    unlink(fss_out);
    unlink(fss_in);
    exit(0);
}
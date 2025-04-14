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
#include <sys/wait.h>
#include <errno.h>
#include "List.h"
#include "Queue.h"

#define BUF_SIZE 4096
#define dir_length 256
#define EVENT_BUF_LEN (1024 * (sizeof(struct inotify_event) + 16))

char* fss_in = "fss_in";
char* fss_out = "fss_out";
int active_workers = 0; //Keep track of active workers
list* info_list; //List that stores information about watches
int **pipes;
pid_t* active_pid; //Array of active children pids

void childaction(){ 
    int status;
    int pipe_index;
    char buf[BUF_SIZE+1];
    pid_t id = waitpid(0,&status,WNOHANG);
    if (id > 0) { // If a child has exited
        if (WIFEXITED(status)) {
            // Child exited normally
            deactivate_by_pid(info_list,id,&pipe_index);
            read(pipes[pipe_index][0],buf,BUF_SIZE+1);//Read exec report
            //Need to do something with exec report
            close(pipes[pipe_index][0]);
            pipes[pipe_index][1] = -1;
            pipes[pipe_index][0] = -1;
            active_workers--;
             
        } else {
            // Child did not exit normally (e.g., exited by signal)
            perror("Child exited abnormally");
            exit(1); 
        }
    }
}
int read_console_command(char msgbuf[], char command[], char source[], char target[]) {
    int parsed = sscanf(msgbuf, "%s %s %s", command, source, target);
    if (parsed < 1) {
        command[0] = '\0';  
        source[0] = '\0';
        target[0] = '\0';
        return 0;
    }
    if (parsed < 2) source[0] = '\0';
    if (parsed < 3) target[0] = '\0';
    if (!strcmp(command, "shutdown")) {
        return 1;
    }
    if (!strcmp(command, "add") && parsed < 3) {
        return 0;
    }
    return 1;
}

//Reads a single line from the config file and keeps track of index
void read_config_line(char source[],char target[],char config[],int *i){
    int ind=0;
    while(config[*i] != ' '){
        source[ind] = config[*i];
        ind++;
        (*i)++;
    }
    source[ind] = '\0';
    (*i)++;
    ind = 0;
    while(config[*i] != '\n'){
        target[ind] = config[*i];
        ind++;
        (*i)++;
    }
    target[ind] = '\0';
    (*i)++;
}

int main(int argc, char* argv[]){
    static struct sigaction act;
    char filename[dir_length];
    char mode[10];
    char command[20];
    pid_t worker;
    int i;
    fd_set read_fds;
    struct inotify_event *event;
    act.sa_handler = childaction;
    sigemptyset(&(act.sa_mask));
    sigaddset(&(act.sa_mask),SIGCHLD);
    sigaction(SIGCHLD,&act,NULL);
    int fd_in, fd_out, fd_config, fd_inot,fd_log; //Initializing file descriptors
    int config_index = 0; //We need this to keep track of config file line
    char *logfile = NULL; //Used to store logfile
    char *configfile = NULL; //Used to store configfile
    int worker_limit = -1; //Used to store limit for workers
    char config_buf[BUF_SIZE]; //Will be used to read config file
    char time_str[20]; //Used to store time
    int config_length; //Used to keep track of configuration file length
    char source[dir_length+1],target[dir_length+1]; //Source and target directory buffers
    char inotify_buffer[EVENT_BUF_LEN];
    int max_fd;
    int actvt;
    int event_index;
    time_t now;
    struct tm* t;
    char log_message[60];
    char pipe_buffer[257];
    int shutdown = 0;
    int wd;
    info* watch_info;
    queue* wait_queue = NULL;
    int waiting = 0;
    int msglen; //Length of message specified before message sent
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
    pipes = malloc(worker_limit*sizeof(int));
    active_pid = malloc(worker_limit*sizeof(pid_t));
    for(i=0;i<worker_limit;i++){
        pipes[i] = malloc(2*sizeof(int));
        pipes[i][0] = -1;
        pipes[i][1] = -1;
    }
    //Unlink in case they exist from previous run
    unlink(fss_in);
    unlink(fss_out);
    if((fd_log = open(logfile,O_RDWR|O_CREAT,0644)) < 0){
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
    if((fd_in=open(fss_in,O_RDWR)) < 0){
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
    while(config_index < config_length){
        read_config_line(source,target,config_buf,&config_index);
        wd = inotify_add_watch(fd_inot,source,IN_CREATE|IN_DELETE|IN_MODIFY);
        push(&wait_queue,source,target,"ALL","FULL");
        waiting++;
        now = time(NULL);
        t = localtime(&now);
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
        create_info(&watch_info,source,target,time_str,wd,1,-1);
        insert(info_list,watch_info);
        snprintf(log_message, sizeof(log_message), "[%s] Added directory: %s -> %s\n", time_str, source, target);
        write(fd_log,log_message,sizeof(log_message));
        printf("%s",log_message);
        snprintf(log_message, sizeof(log_message), "Monitoring started for %s\n", source);
        write(fd_log,log_message,sizeof(log_message));
        printf("%s",log_message);
        fflush(stdout);
        if(active_workers < worker_limit){
            pop(&wait_queue,source,target,NULL,NULL);
            waiting--;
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
                execl("./fss_worker","./fss_worker",source,target,"ALL","FULL",NULL);//Add parameters
                perror("Couldn't execute worker");
                exit(1);
            }
            else{
                close(pipes[i][1]);//Close write end for parent
                search(info_list,source,-1,&watch_info);
                activate_sync(&watch_info,worker,i);
                active_pid[i] = worker;
            }
            active_workers++;
        }
    }
    //Execute any commands left in the queue
    while(waiting>0){
        if(active_workers < worker_limit){
            pop(&wait_queue,source,target,NULL,NULL);
            waiting--;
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
                execl("./fss_worker","./fss_worker",source,target,"ALL","FULL",NULL);//Add parameters
                perror("Couldn't execute worker");
                exit(1);
            }
            else{
                close(pipes[i][1]);//Close write end for parent
                search(info_list,source,-1,&watch_info);
                activate_sync(&watch_info,worker,i);
                active_pid[i] = worker;
            }
            active_workers++;
        }
        else{
            pause(); //Wait for SIGCHLD to continue if othe signal is received will go back to pausing
        }
    }
    
    while(!shutdown){
        //Handle waiting commands before reading new ones
        while(waiting>0){
            if(active_workers<worker_limit){
                pop(&wait_queue,source,target,filename,mode);
                waiting--;
                active_workers++;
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
                    execl("./fss_worker","./fss_worker",source,target,filename,mode,NULL);
                    perror("Couldn't execute worker");
                    exit(1);
                }
                else{
                    close(pipes[i][1]);//Close write end for parent
                    search(info_list,source,-1,&watch_info);
                    activate_sync(&watch_info,worker,i);
                    active_pid[i] = worker;
                }
            }
            else{
                pause();
            }
        }
        FD_ZERO(&read_fds);
        FD_SET(fd_inot, &read_fds);  // Add inotify FD to read set
        FD_SET(fd_in, &read_fds);     // Add pipe FD to read set
        max_fd = (fd_inot > fd_in) ? fd_inot : fd_in;
        actvt = select(max_fd+1, &read_fds, NULL,NULL,NULL);
        if(actvt < 0){
            perror("Error in select");
            exit(1);
        }
        if (FD_ISSET(fd_inot, &read_fds)) {
            int length = read(fd_inot, inotify_buffer, EVENT_BUF_LEN);
            if(length<0 && errno != EAGAIN){
                perror("inotify read failed");
                exit(1);
            }
            event_index = 0;
            while(event_index<length){ //We read all events that occured
                event = (struct inotify_event *) &inotify_buffer[event_index];
                if (event->mask & IN_MODIFY)
                    strcpy(mode,"MODIFIED");
                else if (event->mask & IN_DELETE)
                    strcpy(mode,"DELETED");
                else if(event->mask & IN_CREATE)
                    strcpy(mode,"ADDED");
                search(info_list,NULL,event->wd,&watch_info);
                if(active_workers<worker_limit){
                    active_workers++;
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
                        execl("./fss_worker","./fss_worker",GetSource(watch_info),GetTarget(watch_info),event->name,mode,NULL);
                        perror("Couldn't execute worker");
                        exit(1);
                    }
                    else{
                        close(pipes[i][1]);//Close write end for parent
                        search(info_list,source,-1,&watch_info);
                        activate_sync(&watch_info,worker,i);
                        active_pid[i] = worker;
                    }
                }
                else{
                    push(&wait_queue,GetSource(watch_info),GetTarget(watch_info),event->name,mode);
                    waiting++;
                }
                event_index += sizeof(struct inotify_event) + event->len;
            }
        }
        if (FD_ISSET(fd_in, &read_fds)) {
            while(read(fd_in,&msglen,sizeof(int))>0){
                read(fd_in,pipe_buffer,msglen);
                if(read_console_command(pipe_buffer,command,source,target) == 0){
                    strcpy(pipe_buffer,"Invalid");
                    msglen = strlen(pipe_buffer)+1;
                    write(fd_out,msglen,sizeof(int));
                    write(fd_out,pipe_buffer,msglen);
                }
                if(!strcmp(command,"shutdown")){
                    shutdown = 1;
                }
                //Add support for other commands
            }
            

        }
    }


    //Shutdown command was given
    now = time(NULL);
    t = localtime(&now);
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
    printf("[%s] Shutting down manager...\n", time_str);
    if(active_workers>0||waiting>0){
        printf("[%s] Waiting for all active workers to finish.\n", time_str);
        if(waiting>0)
            printf("[%s] Processing remaining queued tasks.\n", time_str);
        while(waiting>0){
            if(active_workers < worker_limit){
                pop(&wait_queue,source,target,filename,mode);
                waiting--;
                active_workers++;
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
                    execl("./fss_worker","./fss_worker",source,target,filename,mode,NULL);
                    perror("Couldn't execute worker");
                    exit(1);
                }
                else{
                    close(pipes[i][1]);//Close write end for parent
                    search(info_list,source,-1,&watch_info);
                    activate_sync(&watch_info,worker,i);
                    active_pid[i] = worker;
                }
            }
            else{
                pause(); //Wait for SIGCHLD to continue if othe signal is received will go back to pausing
            }
        }
    }
    unlink(fss_in);
    unlink(fss_out);
    destroy_list(info_list);
    destroy(wait_queue);
    for(i=0;i<worker_limit;i++){
        free(pipes[i]);
    }
    free(pipes);
    free(active_pid);
    now = time(NULL);
    t = localtime(&now);
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
    printf("[%s] Manager shutdown complete exiting now.\n", time_str);
    fflush(stdout);
    exit(0);
}
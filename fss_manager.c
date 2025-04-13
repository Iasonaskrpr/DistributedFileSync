#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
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

char* fss_in = "fss_in";
char* fss_out = "fss_out";
int active_workers = 0; //Keep track of active workers
list* info_list; //List that stores information about watches

void childaction(){ //Add communication through pipe
    int status;
    pid_t id = waitpid(0,status,WNOHANG);
    if (id > 0) { // If a child has exited
        if (WIFEXITED(status)) {
            // Child exited normally
            deactivate_by_pid(info_list,id);
            active_workers--;
             
        } else {
            // Child did not exit normally (e.g., exited by signal)
            perror("Child exited abnormally");
            exit(1); 
        }
    }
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
    act.sa_handler = childaction;
    sigemptyset(&(act.sa_mask));
    sigaddset(&(act.sa_mask),SIGCHLD);
    sigaction(SIGCHLD,act,NULL);
    int fd_in, fd_out, fd_config, fd_inot,fd_log; //Initializing file descriptors
    int config_index; //We need this to keep track of config file line
    char *logfile = NULL; //Used to store logfile
    char *configfile = NULL; //Used to store configfile
    int worker_limit = -1; //Used to store limit for workers
    char config_buf[BUF_SIZE]; //Will be used to read config file
    char time_str[20]; //Used to store time
    int config_length; //Used to keep track of configuration file length
    char source[dir_length+1],target[dir_length+1]; //Source and target directory buffers
    time_t now;
    struct tm* t;
    char log_message[600];
    int wd;
    info* watch_info;
    queue* wait_queue = NULL;
    int waiting = 0;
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
        push(&wait_queue,source,target,wd);
        waiting++;
        now = time(NULL);
        t = localtime(&now);
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
        create_info(&watch_info,source,target,time_str,wd,1);
        insert(info_list,watch_info);
        snprintf(log_message, sizeof(log_message), "[%s] Added directory: %s -> %s\n", time_str, source, target);
        write(fd_log,log_message,sizeof(log_message)+1);
        printf("%s",log_message);
        snprintf(log_message, sizeof(log_message), "Monitoring started for %s\n", source);
        write(fd_log,log_message,sizeof(log_message)+1);
        printf("%s",log_message);
        fflush(stdout);
        if(worker_limit<active_workers){
            pop(&wait_queue,source,target,&wd);
            waiting--;
            if(fork() == 0){
                execl("./fss_worker","./fss_worker",source,target,"None","FULL",NULL);//Add parameters
                perror("Couldn't execute worker");
                exit(1);
            }
            active_workers++;
        }
    }
    //Execute any commands left in the queue
    while(waiting>0){
        if(worker_limit<active_workers){
            pop(&wait_queue,source,target,&wd);
            waiting--;
            if(fork() == 0){
                execl("./fss_worker","./fss_worker",source,target,"None","FULL",NULL);//Add parameters
                perror("Couldn't execute worker");
                exit(1);
            }
            active_workers++;
        }
        else{
            pause(); //Wait for SIGCHLD to continue if othe signal is received will go back to pausing
        }
    }
    //Need to add fss_console functionality now
}
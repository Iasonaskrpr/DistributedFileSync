#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <string.h>
#include <errno.h>


int main(int argc,char* argv[]){
    char* fss_in = "../fss_in";
    char* fss_out = "../fss_out";
    char logfile[50];
    int fd_log,fd_in,fd_out;
    int msglen;
    char command[512];
    char response[128];
    char log_message[600];
    struct tm* t;
    time_t now; 
    int size;
    char time_str[20];

    if (argc == 3 && !strcmp(argv[1], "-l")) {
        strcpy(logfile, argv[2]);
    } 
    else {
        fprintf(stderr, "Correct use: %s -l <logfile>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    if((fd_log = open(logfile,O_WRONLY|O_CREAT|O_TRUNC,0644))<0){
        perror("Couldn't open logfile");
        exit(EXIT_FAILURE);
    }
    
    if((fd_in=open(fss_in,O_RDWR)) < 0){
        perror("open failed");
        exit(EXIT_FAILURE);
    }
    if((fd_out=open(fss_out,O_RDWR)) < 0){
        perror("open failed");
        exit(EXIT_FAILURE);
        
    }
    printf("Going in\n");
    fflush(stdout);
    while(1){
        if((size = read(STDIN_FILENO,command,sizeof(command))) <= 0){
            perror("Error reading command");
        } 
        msglen = strlen(command) + 1;     
        write(fd_in, &msglen, sizeof(msglen));
        write(fd_in, command, msglen);
        now = time(NULL);
        t = localtime(&now);
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
        snprintf(log_message,sizeof(log_message),"[%s] Command %s",time_str,command);
        write(fd_log,log_message,strlen(log_message));
        
        if(!strcmp(command,"shutdown")){
            break;
        }
        read(fd_out,&size,sizeof(int));
        read(fd_out,response,size);
        printf("%s",response);
    }
    read(fd_out,&size,sizeof(int));
    read(fd_out,response,size);
    printf("%s",response);
    close(fd_in);
    close(fd_out);
    close(fd_log);
}
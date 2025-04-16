#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <string.h>

char* fss_in = "fss_in";
char* fss_out = "fss_out";

int main(int argc,char* argv[]){
    char logfile[50];
    int fd_log,fd_in,fd_out;
    char command[512];
    char response[128];
    char log_message[600];
    int size;
    char command_type[20];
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
    if((fd_log = open(logfile,O_WRONLY|O_CREAT|O_TRUNC))<0){
        perror("Couldn't open logfile");
        exit(EXIT_FAILURE);
    }
    if((fd_in=open(fss_in,O_RDWR)) < 0){
        perror("Can't open in pipe");
        exit(1);
    }
    if((fd_out=open(fss_out,O_RDWR)) < 0){
        perror("Can't open out pipe");
        exit(1);
    }
    while(1){
        if((size = read(STDIN_FILENO,command,sizeof(command))) <= 0){
            perror("Error reading command");
        }
        command[size] = '\0';
        size++;
        write(fd_in,&size,sizeof(int));
        write(fd_in,command,size);
        now = time(NULL);
        t = localtime(&now);
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
        snprintf(log_message,sizeof(log_message),"[%s] Command %s",time_str,command);
        write(fd_log,log_message,sizeof(command));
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
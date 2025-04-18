#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <string.h>
#include <errno.h>


int main(int argc,char* argv[]){
    char* fss_in = "fss_in";
    char* fss_out = "fss_out";
    char logfile[50];
    int fd_log,fd_in,fd_out;
    int msglen;
    char command[512];
    char response[128];
    char log_message[600];
    struct tm* t;
    time_t now; 
    int r;
    int bytes_read;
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
    
    while((fd_in=open(fss_in,O_RDWR)) < 0){
        perror("open failed");
        sleep(1);
    }
    while((fd_out=open(fss_out,O_RDWR)) < 0){
        perror("open failed");
        sleep(1);
        
    }
    printf("Going in\n");
    fflush(stdout);
    while(1){
        if((size = read(STDIN_FILENO,command,sizeof(command))) <= 0){
            perror("Error reading command");
            continue;
        } 
        command[size] = '\0';
        msglen = size + 1;     
        if (write(fd_in, &msglen, sizeof(msglen)) != sizeof(msglen) ||
            write(fd_in, command, msglen) != msglen) {
            perror("write to fss_in");
            break;
        }
        now = time(NULL);
        t = localtime(&now);
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
        snprintf(log_message,sizeof(log_message),"[%s] Command %s",time_str,command);
        write(fd_log,log_message,strlen(log_message));
        
        if(!strncmp(command,"shutdown", 8)){
            break;
        }
        if (read(fd_out, &msglen, sizeof(int)) != sizeof(int)) {
            perror("Failed to read message size");
            exit(1);
        }
        bytes_read = 0;
        while (bytes_read < msglen) {
            r = read(fd_out, response + bytes_read,msglen - bytes_read);
            if (r <= 0) {
                perror("Failed to read full message");
                exit(1);
            }
            bytes_read += r;
        }
        if (bytes_read < sizeof(response)) {
            response[bytes_read] = '\0';
        } else {
            response[sizeof(response) - 1] = '\0'; 
        }
        printf("%s", response);
        fflush(stdout);
    }
    bytes_read = 0;
    read(fd_out,&size,sizeof(int));
    while((r = read(fd_out,response+bytes_read,size-bytes_read)) > 0){
        bytes_read += r;
    }
    if (bytes_read < sizeof(response)) {
        response[bytes_read] = '\0';
    } else {
        response[sizeof(response) - 1] = '\0'; 
    }
    printf("%s",response);
    close(fd_in);
    close(fd_out);
    close(fd_log);
}
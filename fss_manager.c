#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <stdlib.h>
#include <string.h>
#include<sys/stat.h>

char* fss_in = "fss_in";
char* fss_out = "fss_out";

int main(int argc, char* argv[]){
    char *logfile = NULL;
    char *configfile = NULL;
    int worker_limit = -1;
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
    if (logfile == NULL || configfile == NULL) {
        fprintf(stderr, "Insuffiecient parameters\n");
        exit(EXIT_FAILURE);
    }
    else if(worker_limit == -1){
        worker_limit = 5;
    }
    
}
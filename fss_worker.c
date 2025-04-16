#include <stdio.h>
#include <fcntl.h>
#include <sys/types.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>

int copyfile(const char* source,const char* target){
    int fd_source,fd_target,bytes;
    char buf[2048];
    if((fd_source = open(source,O_RDONLY)) < 0){
        return 1;
    }
    if((fd_target = open(target,O_WRONLY| O_CREAT| O_TRUNC,0644)) < 0){
        close(fd_source);
        return 1;
    }
    while((bytes = read(fd_source,buf,sizeof(buf))) > 0){
        if(write(fd_target,buf,bytes) != bytes){
            close(fd_source);
            remove(target);
            close(fd_target);
            return 1;
        }
    }
    if (bytes == -1){
        close(fd_source);
        remove(target);
        close(fd_target);
        return 1;
    } 
        
    close(fd_source);
    close(fd_target);
    return 0;

}
int main(int argc,char* argv[]){
    if(argc != 5){
        perror("Invalid Arguements can't start child");
        exit(EXIT_FAILURE);
    }
    DIR* source_dir;
    int copied = 0;
    int skipped = 0;
    struct stat st;
    struct dirent* source_info;
    char source[256];
    char target[256];
    char src_path[1024], target_path[1024];
    char filename[256];
    char mode[20];
    strcpy(source,argv[1]);
    strcpy(target,argv[2]);
    strcpy(filename,argv[3]);
    strcpy(mode,argv[4]);
    if(!strcmp(filename,"ALL")&& !strcmp(mode,"FULL")){ //Create target directory and copy all files to it
        //NEED TO CATCH ERRORS AND RETURN THEM HERE
        if((source_dir = opendir(source)) == NULL){
            perror("Couldn't open source directory");
            exit(EXIT_FAILURE);
        }
        if(stat(target,&st) == -1){ //Check if target directory exists if not create it
            if(mkdir(target,0755) != 0){
                perror("Couldn't open target directory");
                exit(EXIT_FAILURE);
            }
        }
        while((source_info = readdir(source_dir)) != NULL){
            if (strcmp(source_info->d_name, ".") == 0 || strcmp(source_info->d_name, "..") == 0)
                continue;
            snprintf(src_path, sizeof(src_path), "%s/%s", source, source_info->d_name);
            snprintf(target_path, sizeof(target_path), "%s/%s", target, source_info->d_name);
            
            if(copyfile(src_path,target_path) == 1) skipped ++; 
            else copied++;

        }
        //Generate exec report
    }
    else if(!strcmp(mode,"ADDED") ){
        if((source_dir = opendir(source)) == NULL){
            perror("Couldn't open source directory");
            exit(EXIT_FAILURE);
        }
        
        snprintf(src_path, sizeof(src_path), "%s/%s", source, filename);
        snprintf(target_path, sizeof(target_path), "%s/%s", target, filename);

        if(stat(src_path,&st) == -1 || copyfile(src_path,target_path) == 1) skipped ++; 
        else copied++;
        //EXEC REPORT
    }
    else if(!strcmp(mode,"MODIFIED")){
        if((source_dir = opendir(source)) == NULL){
            perror("Couldn't open source directory");
            exit(EXIT_FAILURE);
        }
        
        snprintf(src_path, sizeof(src_path), "%s/%s", source, filename);
        snprintf(target_path, sizeof(target_path), "%s/%s", target, filename);

        if(stat(src_path,&st) == -1 || copyfile(src_path,target_path) == 1) skipped ++; 
        else copied++;
        //EXEC REPORT
    }
    else if(!strcmp(mode,"DELETED")){
        int fd_target;
        snprintf(target_path, sizeof(target_path), "%s/%s", target, filename);
        if(stat(target_path,&st) == 0){
            if(remove(target_path) != 0){
                skipped++;
            }
            else{
                copied++;
            }
        }
        //Generate exec report
    }
}
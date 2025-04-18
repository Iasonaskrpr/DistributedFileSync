#include <stdio.h>
#include <fcntl.h>
#include <sys/types.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>
#include <unistd.h>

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
    char errors[2048] = "";
    char filename[256];
    char report[4096];
    char temp_line[256];
    char mode[20];
    strcpy(source,argv[1]);
    strcpy(target,argv[2]);
    strcpy(filename,argv[3]);
    strcpy(mode,argv[4]);
    if(!strcmp(filename,"ALL")&& !strcmp(mode,"FULL")){ //Create target directory and copy all files to it
        if((source_dir = opendir(source)) == NULL){
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:FULL\nSTATUS:ERROR\nSOURCE:%s\nTARGET:%s\nDETAILS:Can't open Source directory\nERRORS:%s\nEXEC_REPORT_END\n",source,target,strerror(errno));
            write(STDOUT_FILENO,report,strlen(report)+1);
            fflush(stdout);
            exit(EXIT_SUCCESS);
        }
        if(stat(target,&st) == -1){ //Check if target directory exists if not create it
            if(mkdir(target,0755) != 0){
                snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:FULL\nSTATUS:ERROR\nSOURCE:%s\nTARGET:%s\nDETAILS:Can't open Target directory\nERRORS:%s\nEXEC_REPORT_END\n",source,target,strerror(errno));
                write(STDOUT_FILENO,report,strlen(report)+1);
                fflush(stdout);
                exit(EXIT_SUCCESS);
            }
        }
        while((source_info = readdir(source_dir)) != NULL){
            if (strcmp(source_info->d_name, ".") == 0 || strcmp(source_info->d_name, "..") == 0)
                continue;
            snprintf(src_path, sizeof(src_path), "%s/%s", source, source_info->d_name);
            snprintf(target_path, sizeof(target_path), "%s/%s", target, source_info->d_name);
            
            if(copyfile(src_path,target_path) == 1) {
                skipped ++;
                snprintf(temp_line, sizeof(temp_line), "- File %s: %s\n", source_info->d_name, strerror(errno));
                strcat(errors,temp_line);
            }
            else copied++;

        }
        if(skipped == 0)
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:FULL\nSTATUS:SUCCESS\nSOURCE:%s\nTARGET:%s\nDETAILS:%d files copied\nEXEC_REPORT_END\n",source,target,copied);
        else if(copied == 0)
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:FULL\nSTATUS:ERROR\nSOURCE:%s\nTARGET:%s\nDETAILS:%d files skipped\nERRORS:%s\nEXEC_REPORT_END\n",source,target,skipped,errors);
        else
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:FULL\nSTATUS:PARTIAL\nSOURCE:%s\nTARGET:%s\nDETAILS:%d files copied,%d files skipped\nERRORS:%s\nEXEC_REPORT_END\n",source,target,copied,skipped,errors);
    }
    else if(!strcmp(mode,"ADDED") ){
        if((source_dir = opendir(source)) == NULL){
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:ADDED\nSTATUS:ERROR\nSOURCE:%s\nTARGET:%s\nDETAILS:Can't open Source directory\nERRORS:%s\nEXEC_REPORT_END\n",source,target,strerror(errno));
            write(STDOUT_FILENO,report,strlen(report)+1);
            fflush(stdout);
            exit(EXIT_SUCCESS);
        }
        
        snprintf(src_path, sizeof(src_path), "%s/%s", source, filename);
        snprintf(target_path, sizeof(target_path), "%s/%s", target, filename);

        if(stat(src_path,&st) == -1 || copyfile(src_path,target_path) == 1) skipped ++; 
        else copied++;
        if(skipped)
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:ADDED\nSTATUS:ERROR\nSOURCE:%s\nTARGET:%s\nDETAILS:Couldn't add file to target\nERRORS:\n-File: %s-%s\nEXEC_REPORT_END\n",source,target,filename,strerror(errno));
        else
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:ADDED\nSTATUS:SUCCESS\nSOURCE:%s\nTARGET:%s\nDETAILS:File:%s\nEXEC_REPORT_END\n",source,target,filename);
    }
    else if(!strcmp(mode,"MODIFIED")){
        if((source_dir = opendir(source)) == NULL){
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:MODIFIED\nSTATUS:ERROR\nSOURCE:%s\nTARGET:%s\nDETAILS:Can't open Source directory\nERRORS:%s\nEXEC_REPORT_END\n",source,target,strerror(errno));
            write(STDOUT_FILENO,report,strlen(report)+1);
            fflush(stdout);
            exit(EXIT_SUCCESS);
        }
        
        snprintf(src_path, sizeof(src_path), "%s/%s", source, filename);
        snprintf(target_path, sizeof(target_path), "%s/%s", target, filename);

        if(stat(src_path,&st) == -1 || copyfile(src_path,target_path) == 1) skipped ++; 
        else copied++;
        if(skipped)
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:MODIFIED\nSTATUS:ERROR\nSOURCE:%s\nTARGET:%s\nDETAILS:Couldn't add file to target\nERRORS:\n-File%s-%s\nEXEC_REPORT_END\n",source,target,filename,strerror(errno));
        else
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:MODIFIED\nSTATUS:SUCCESS\nSOURCE:%s\nTARGET:%s\nDETAILS:File:%s\nEXEC_REPORT_END\n",source,target,filename);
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
        else
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:DELETED\nSTATUS:ERROR\nSOURCE:%s\nTARGET:%s\nDETAILS:Couldn't find file\nERRORS:\n-File:%s-%s\nEXEC_REPORT_END\n",source,target,filename,strerror(errno));
        if(skipped)
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:DELETED\nSTATUS:ERROR\nSOURCE:%s\nTARGET:%s\nDETAILS:Couldn't remove file\nERRORS:\n-File:%s-%s\nEXEC_REPORT_END\n",source,target,filename,strerror(errno));
        else
            snprintf(report,sizeof(report),"EXEC_REPORT_START\nOPERATION:DELETED\nSTATUS:SUCCESS\nSOURCE:%s\nTARGET:%s\nDETAILS:File:%s\nEXEC_REPORT_END\n",source,target,filename);
    }
    write(STDOUT_FILENO,report,strlen(report)+1);
    fflush(stdout);
    exit(EXIT_SUCCESS);
}
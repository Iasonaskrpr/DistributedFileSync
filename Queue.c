#include <stdlib.h>
#include <string.h>
#include "Queue.h"
struct data{
    char* source;
    char* target;
    char* filename;
    char* mode;
};

struct queue{
    data info;
    queue* next;
};
void push(queue** q, const char* source,const char* target,const char* filename,const char* mode){
    if(*q == NULL){
        *q = malloc(sizeof(queue));
        (*q)->info.source = malloc(strlen(source)+1);
        (*q)->info.target = malloc(strlen(target)+1);
        (*q)->info.filename = malloc(strlen(filename)+1);
        (*q)->info.mode = malloc(strlen(mode)+1);
        (*q)->next = NULL;
        strcpy((*q)->info.source,source);
        strcpy((*q)->info.target,target);
        strcpy((*q)->info.filename,filename);
        strcpy((*q)->info.mode,mode);
    }
    else{
        queue* cur = *q;
        while(cur->next != NULL){
            cur=cur->next; 
        }
        queue* new = malloc(sizeof(queue));
        new->info.source = malloc(strlen(source)+1);
        new->info.target = malloc(strlen(target)+1);
        new->info.filename = malloc(strlen(filename)+1);
        new->info.mode = malloc(strlen(mode)+1);
        cur->next = new;
        new->next = NULL;
        strcpy(new->info.source,source);
        strcpy(new->info.target,target);
        strcpy(new->info.filename,filename);
        strcpy(new->info.mode,mode);
    }
}
void pop(queue** q, char* source,char* target, char* filename, char* mode ) {
    if (*q == NULL) return;
    queue* temp = *q;
    strcpy(source, temp->info.source);
    strcpy(target,temp->info.target);
    strcpy(filename, temp->info.filename);
    strcpy(mode,temp->info.mode);
    *q = temp->next;
    free(temp->info.source);
    free(temp->info.target);
    free(temp->info.filename);
    free(temp->info.mode);
    free(temp);
}
void destroy(queue* q){
    queue* temp;
    while(q!=NULL){
        temp = q;
        q = q->next;
        free(temp->info.source);
        free(temp->info.target);
        free(temp->info.filename);
        free(temp->info.mode);
        free(temp);
    }
}

#include <stdlib.h>
#include <string.h>
#include "Queue.h"
struct data{
    char* source;
    char* target;
    int wd;
};

struct queue{
    data info;
    queue* next;
};
void push(queue** q, const char* source,const char* target,int wd){
    if(*q == NULL){
        *q = malloc(sizeof(queue));
        (*q)->info.source = malloc(strlen(source)+1);
        (*q)->info.target = malloc(strlen(target)+1);
        (*q)->next = NULL;
        strcpy((*q)->info.source,source);
        strcpy((*q)->info.target,target);
        (*q)->info.wd = wd; 
    }
    else{
        queue* cur = *q;
        while(cur->next != NULL){
            cur=cur->next; 
        }
        queue* new = malloc(sizeof(queue));
        new->info.source = malloc(strlen(source)+1);
        new->info.target = malloc(strlen(target)+1);
        cur->next = new;
        new->next = NULL;
        strcpy(new->info.source,source);
        strcpy(new->info.target,target);
        new->info.wd = wd;
    }
}
void pop(queue** q, char* source,char* target, int* wd) {
    if (*q == NULL) return;
    queue* temp = *q;
    strcpy(source, temp->info.source);
    strcpy(target,temp->info.target);
    *wd = temp->info.wd;
    *q = temp->next;
    free(temp->info.source);
    free(temp->info.target);
    free(temp);
}
void destroy(queue* q){
    queue* temp;
    while(q!=NULL){
        temp = q;
        q = q->next;
        free(temp->info.source);
        free(temp);
    }
}

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "List.h"
typedef struct node list;
struct sync_info_mem_store{
    char* source_dir;
    char* target_dir;
    int status;
    char* last_sync_time;
    int error_count;
    int wd;
};
struct node{
    info* data;
    list* next;
    list* previous;
};
void create_info(info** data,char* source_dir,char* target_dir,char* last_sync_time,int wd,int status){
    (*data)->source_dir = malloc(257);
    (*data)->target_dir = malloc(257);
    (*data)->last_sync_time = malloc(30);
    (*data)->wd = wd;
    strcpy((*data)->source_dir, source_dir);
    strcpy((*data)->last_sync_time, last_sync_time);
    (*data)->status = status;
    strcpy((*data)->target_dir, target_dir);
    (*data)->error_count = 0;
}
void delete_info(info* data){
    free(data->source_dir);
    free(data->target_dir);
    free(data->last_sync_time);
    free(data);
}
void list_init(list** head){
    *head = malloc(sizeof(list));
    (*head)->data = NULL;
    (*head)->next =NULL;
    (*head)->previous = NULL;
}
void insert(list* head,info* data){
    if (head->data == NULL){
       head->data = data;
       return;
    }
    list* cur = head;
    list* in;
    list_init(&in);
    in->previous = cur;
    in->data = data;
    cur->next = in;
}
int delete(list* head,const char* name,int wd){
    list* cur = head;
    while(cur!= NULL){
        if(cur->data != NULL&&(!strcmp(cur->data->source_dir,name)||wd == cur->data->wd)){
            if(cur->next!=NULL){
                cur->next->previous = cur->previous;
            }
            if(cur->previous!=NULL){
                cur->previous->next = cur->next;
            }
            
            free(cur);
            return 1;
        }
        cur = cur->next;
    }
    return 0;
}
int search(list* head,const char* name,int wd,info** status){ //Search either by name or watch descriptor
    list* cur = head;
    while(cur!= NULL){
        if(cur->data != NULL && !strcmp(cur->data->source_dir,name)){
            *status = cur->data;
            return 1;
        }
        if (wd >= 0 && cur->data->wd == wd) {
            *status = cur->data;
            return 1;
        }
        cur = cur->next;
    }
    return 0;
}
void destroy_list(list* head){
    list* cur = head;
    list* temp;
    while (cur != NULL){
        temp = cur;
        cur = cur->next;
        delete_info(temp->data);
        free(temp);
    }
}
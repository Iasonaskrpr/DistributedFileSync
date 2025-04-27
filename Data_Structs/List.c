#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <time.h>
#include "List.h"
typedef struct node list;
struct sync_info_mem_store{
    char* source_dir;
    char* target_dir;
    int status;
    char* last_sync_time;
    int error_count;
    int active_sync;
    int wd;
    pid_t child_syncing;
    int pipe_index;
};
struct node{
    info* data;
    list* next;
    list* previous;
};
void create_info(info** data,char* source_dir,char* target_dir,char* last_sync_time,int wd,int status,int child_syncing){
    *data = malloc(sizeof(info));
    (*data)->source_dir = malloc(257);
    (*data)->target_dir = malloc(257);
    (*data)->last_sync_time = malloc(30);
    (*data)->wd = wd;
    strcpy((*data)->source_dir, source_dir);
    strcpy((*data)->last_sync_time, last_sync_time);
    (*data)->status = status;
    strcpy((*data)->target_dir, target_dir);
    (*data)->error_count = 0;
    (*data)->active_sync = 0;
    (*data)->pipe_index = -1;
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
    list* in;
    list* cur = head;
    list_init(&in);
    while (cur->next) cur = cur->next;
    cur->next = in;
    in->previous = cur;
    in->data = data;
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
            delete_info(cur->data);
            free(cur);
            return 1;
        }
        cur = cur->next;
    }
    return 0;
}
void activate_sync(info** data,pid_t sync,int pipe_index){
    (*data)->active_sync = 1; 
    (*data)->child_syncing = sync;
    (*data)->pipe_index = pipe_index;
}
int search(list* head,const char* name,int wd,const char* target,info** status){ //Search either by name or watch descriptor
    list* cur = head;
    while(cur!= NULL){
        if(cur->data != NULL && ((name!=NULL && !strcmp(cur->data->source_dir,name))||(target!=NULL && !strcmp(cur->data->target_dir,target)))){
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
void deactivate_by_pid(list* head,pid_t id,int* pipe_index){ //Deactivate sync and find pipe index if watch has been removed before syncing began nothing happens
    list* cur = head;
    while(cur!= NULL){
        if(cur->data != NULL && cur->data->child_syncing == id){
            cur->data->child_syncing = -1;
            cur->data->active_sync = 0;
            *pipe_index = cur->data->pipe_index;
            cur->data->pipe_index = -1;
            UpdateSyncTime(&(cur->data));
            return;
        }
        cur = cur->next;
    }
    return;
}
char* GetSource(info* data){
    return data->source_dir;
}
char* GetTarget(info* data){
    return data->target_dir;
}
int GetWD(info* data){
    return data->wd;
}
char* GetSyncTime(info* data){
    return data->last_sync_time;
}
char* IsSyncing(info* data){
    if(data->active_sync)
        return "Active";
    else
        return "Inactive";
}
int WhoIsSyncing(info* data){
    return data->child_syncing;
}
int GetErrorCount(info* data){
    return data->error_count;
}
void UpdateSyncTime(info** data){
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    char time_str[20];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
    strcpy((*data)->last_sync_time,time_str);
}
void DeactivateWatch(info** data){
    (*data)->status = 0;
}
void ActivateWatch(info** data,int wd){
    (*data) ->status = 1;
    (*data)->wd = wd;
}
int IsActive(info* data){
    return data->status;
}
void UpdateErrors(list* head,const char* source,int err){
    list* cur = head;
    while(cur!= NULL){
        if(cur->data != NULL && !strcmp(cur->data->source_dir,source)){
            cur->data->error_count = err;
            return;
        }
        cur = cur->next;
    }
    return;
}

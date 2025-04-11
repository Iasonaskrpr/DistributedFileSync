#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct node list;
typedef struct info{
    char* source_dir;
    char* target_dir;
    int status;
    char* last_sync_time;
    int error_count;
    int active;
}info;
struct node{
    info* data;
    list* next;
    list* previous;
};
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
int delete(list* head,char* name){
    list* cur = head;
    while(cur!= NULL){
        if(cur->data != NULL&&!strcmp(cur->data,name)){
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
int search(list* head,char* name,info** status){
    list* cur = head;
    while(cur!= NULL){
        if(cur->data != NULL && !strcmp(cur->data,name)){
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
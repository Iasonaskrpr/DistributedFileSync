typedef struct node list;
typedef struct sync_info_mem_store info;
void create_info(info** ,char* ,char* ,char* ,int ,int );
void delete_info(info*);
void list_init(list**);
void insert(list*,info* );
int delete(list* ,const char*,int);
int search(list*,const char* ,int ,info** );
void destroy_list(list*);
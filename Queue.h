typedef struct queue queue;
typedef struct data data;
void push(queue**,const char*,const char*,int);
void pop(queue** , char* ,char*, int*);
void destroy(queue* );

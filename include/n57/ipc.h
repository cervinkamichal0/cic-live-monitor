#ifndef N57_IPC_H
#define N57_IPC_H
#include "core.h"
#define N57_SESSION_MAX 80u /* leaves room for /super in sockaddr_un and 96-byte paths */
uint32_t n57_now(void);
void n57_sleep(unsigned ms);
int n57_ipc_open(const char *path);
void n57_ipc_close(int fd,const char *path);
int n57_ipc_send(int fd,const char *path,const char *text);
int n57_ipc_recv(int fd,char *out,unsigned cap);
int n57_spawn(const char *path,...); /* argv[0]=path, remaining args end with NULL */
#endif

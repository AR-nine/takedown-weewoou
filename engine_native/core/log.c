#include "engine.h"
#include <whb/sdcard.h>
#include <stdarg.h>
#include <coreinit/mutex.h>
#include <coreinit/time.h>
#ifdef NATIVE_LAN
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
static int fd=-1;
static struct sockaddr_in pc;
#endif
static OSMutex lock;
static FILE *logfile;
static unsigned seq;
void begin_log(void){
    OSInitMutex(&lock);
    const char *root=WHBGetSdCardMountPath();
    if(root){
        char path[384];
        snprintf(path,sizeof path,"%s/takedown-native.log",root);
        logfile=fopen(path,"w");
        if(logfile)setvbuf(logfile,NULL,_IONBF,0);
    }
#ifdef NATIVE_LAN
    fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    pc.sin_family=AF_INET;pc.sin_port=htons(44052);
    pc.sin_addr.s_addr=htonl(0x0a0a0a33);
#endif
}
void xr_telemetry_note(const char *fmt,...){
    char line[768];
    OSLockMutex(&lock);
    int n=snprintf(line,sizeof line,"XR1 %u ",++seq);
    va_list args;va_start(args,fmt);
    vsnprintf(line+n,sizeof line-n-1,fmt,args);va_end(args);
    strcat(line,"\n");
    if(logfile)fputs(line,logfile);
#ifdef NATIVE_LAN
    if(fd>=0)sendto(fd,line,strlen(line),MSG_DONTWAIT,(void*)&pc,sizeof pc);
#endif
    OSUnlockMutex(&lock);
}
void end_log(void){
    if(logfile)fclose(logfile);
    logfile=NULL;
#ifdef NATIVE_LAN
    if(fd>=0)close(fd);
    fd=-1;
#endif
}

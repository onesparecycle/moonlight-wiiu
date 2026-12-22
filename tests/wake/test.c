#include "wake.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
static unsigned char sent[102];
static int sends, fail_send, fail_socket, fail_option;
int mock_socket(int domain, int type, int protocol) { assert(domain==AF_INET && type==SOCK_DGRAM && protocol==0); return fail_socket ? -1 : 42; }
int mock_setsockopt(int fd, int level, int opt, const void *value, socklen_t len) { assert(fd==42 && level==SOL_SOCKET && opt==SO_BROADCAST && *(int *)value==1 && len==sizeof(int)); return fail_option ? -1 : 0; }
ssize_t mock_sendto(int fd, const void *buf, size_t len, int flags, const struct sockaddr *addr, socklen_t addrlen) {
    const struct sockaddr_in *dest=(const struct sockaddr_in *)addr;
    assert(fd==42 && len==102 && flags==0 && addrlen==sizeof(*dest) && dest->sin_family==AF_INET && dest->sin_addr.s_addr==htonl(INADDR_BROADCAST) && dest->sin_port==htons(9));
    ++sends; memcpy(sent,buf,len); return fail_send ? -1 : (ssize_t)len;
}
int mock_close(int fd) { assert(fd==42); return 0; }
int main(void) {
    assert(wake_send("pc.local")==WAKE_UNKNOWN);
    assert(!wake_remember("pc.local","00:00:00:00:00:00"));
    assert(!wake_remember("pc.local","01:00:00:00:00:01"));
    assert(!wake_remember("pc.local","aa:bb:cc:dd:ee"));
    assert(!wake_remember("bad\nname","02:12:34:56:78:9a"));
    assert(wake_remember("pc.local","02:12:34:56:78:9a"));
    struct stat st; assert(!stat("runtime/wake-hosts.bin",&st) && (st.st_mode&0777)==0600);
    assert(wake_send("PC.local")==WAKE_UNKNOWN && sends==0);
    fail_socket=1; assert(wake_send("pc.local")==WAKE_SEND_FAILED && sends==0); fail_socket=0;
    fail_option=1; assert(wake_send("pc.local")==WAKE_SEND_FAILED && sends==0); fail_option=0;
    assert(wake_send("pc.local")==WAKE_SENT && sends==1);
    const unsigned char mac[]={2,18,52,86,120,154};
    for (int i=0;i<6;i++) assert(sent[i]==255);
    for (int i=0;i<16;i++) assert(!memcmp(sent+6+i*6,mac,6));
    fail_send=1; assert(wake_send("pc.local")==WAKE_SEND_FAILED);
    assert(wake_remember("pc.local","02-01-02-03-04-05"));
    fail_send=0; assert(wake_send("pc.local")==WAKE_SENT && sent[7]==1);
    FILE *f=fopen("runtime/wake-hosts.bin","wb"); assert(f); fputs("bad",f); fclose(f);
    assert(wake_send("pc.local")==WAKE_UNKNOWN);
    assert(!wake_remember("x","ff:ff:ff:ff:ff:ff"));
    puts("Wake tests OK");
}

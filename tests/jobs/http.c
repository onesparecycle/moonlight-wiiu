// Local integration test: production jobs and HTTP, with only platform APIs mocked.
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <curl/curl.h>
#include "jobs.h"
#include "http.h"
#include "errors.h"

// Declared here so the test can be prepared before the API is integrated.
bool job_begin_rollback(void);
void job_end_rollback(void);

static pthread_t owner;
static atomic_int pair_seen, unpair_seen, status_seen, other_seen;
static atomic_bool release_pair, stop_server, b_sent, want_exit;
static struct fake { pthread_t t; int (*fn)(void *); void *arg; } fake;
static void *launch(void *unused) { (void)unused; fake.fn(fake.arg); return NULL; }
static struct fake *create(int (*fn)(void *), void *arg) {
    fake.fn=fn; fake.arg=arg;
    assert(!pthread_create(&fake.t, NULL, launch, NULL)); return &fake;
}
static void join(struct fake *f) { assert(!pthread_join(f->t,NULL)); }
#define SDL_Thread struct fake
#define SDL_CreateThreadWithStackSize(fn,name,size,p) create(fn,p)
#define SDL_WaitThread(f,p) join(f)
#define SDL_Delay(ms) usleep((ms)*1000)
#define VPAD_BUTTON_B 2
static void LiInterruptConnection(void) { abort(); }
static int wiiu_proc_running(void) { assert(pthread_equal(owner,pthread_self())); return !atomic_load(&want_exit); }
static uint32_t wiiu_input_buttons_triggered(void) {
    assert(pthread_equal(owner,pthread_self()));
    return atomic_load(&pair_seen) && !atomic_exchange(&b_sent,true) ? VPAD_BUTTON_B : 0;
}
#define TEST_JOBS
#include "jobs.c"

static void *server(void *arg) {
    int listener=*(int *)arg;
    while (!atomic_load(&stop_server)) {
        fd_set readfds; FD_ZERO(&readfds); FD_SET(listener,&readfds);
        struct timeval tv={.tv_usec=100000};
        int ready=select(listener+1,&readfds,NULL,NULL,&tv);
        assert(ready>=0);
        if (!ready) continue;
        int client=accept(listener,NULL,NULL); assert(client>=0);
        struct timeval timeout={.tv_sec=2};
        assert(!setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout));
        char request[4096]={0}; size_t used=0;
        while (!strstr(request,"\r\n\r\n") && used<sizeof(request)-1) {
            ssize_t n=recv(client,request+used,sizeof(request)-1-used,0);
            if (n<=0) break;
            used+=(size_t)n; request[used]=0;
        }
        if (!strncmp(request,"GET /pair ",10)) {
            atomic_fetch_add(&pair_seen,1);
            // Deliberately keep this response pending until the client cancels.
            while (!atomic_load(&release_pair) && !atomic_load(&stop_server)) usleep(1000);
        } else {
            if (!strncmp(request,"GET /unpair ",12)) atomic_fetch_add(&unpair_seen,1);
            else if (!strncmp(request,"GET /status ",12)) atomic_fetch_add(&status_seen,1);
            else atomic_fetch_add(&other_seen,1);
            static const char response[]="HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nOK";
            (void)send(client,response,sizeof(response)-1,0);
        }
        close(client);
    }
    return NULL;
}
static void url(char *out, size_t n, unsigned port, const char *path) {
    snprintf(out,n,"http://127.0.0.1:%u%s",port,path);
}
static int until_cancelled(void *p) { (void)p; while (!job_cancelled()) usleep(1000); return 0; }
static double seconds(void) {
    struct timespec t; assert(!clock_gettime(CLOCK_MONOTONIC,&t));
    return t.tv_sec+t.tv_nsec/1000000000.0;
}
int main(void) {
    signal(SIGPIPE,SIG_IGN); owner=pthread_self();
    int listener=socket(AF_INET,SOCK_STREAM,0); assert(listener>=0);
    struct sockaddr_in local={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    assert(!bind(listener,(struct sockaddr *)&local,sizeof local));
    assert(!listen(listener,4));
    socklen_t len=sizeof local; assert(!getsockname(listener,(struct sockaddr *)&local,&len));
    unsigned port=ntohs(local.sin_port); assert(port);
    pthread_t thread; assert(!pthread_create(&thread,NULL,server,&listener));
    assert(curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK);
    HTTP *http=http_create("."); assert(http);
    HTTP_DATA *data=http_data_alloc(); assert(data);
    http_set_timeout(http,2);
    char address[128];

    url(address,sizeof address,port,"/pair");
    assert(http_request(http,address,data)!=GS_OK);
    assert(atomic_load(&pair_seen)==1 && job_cancelled() && atomic_load(&b_sent));
    atomic_store(&release_pair,true);
    url(address,sizeof address,port,"/status");
    assert(http_request(http,address,data)!=GS_OK && job_cancelled());
    assert(!atomic_load(&status_seen) && !atomic_load(&unpair_seen));

    assert(job_begin_rollback());
    assert(!job_cancelled());
    url(address,sizeof address,port,"/unpair");
    double start=seconds();
    assert(http_request(http,address,data)==GS_OK && seconds()-start<3.0);
    assert(atomic_load(&unpair_seen)==1 && !strcmp(data->memory,"OK"));
    job_end_rollback(); assert(job_cancelled());
    url(address,sizeof address,port,"/status");
    assert(http_request(http,address,data)!=GS_OK && !atomic_load(&status_seen));
    job_reset(); assert(!job_cancelled());
    assert(http_request(http,address,data)==GS_OK && atomic_load(&status_seen)==1);
    assert(atomic_load(&pair_seen)==1 && atomic_load(&unpair_seen)==1 && !atomic_load(&other_seen));

    atomic_store(&want_exit,true);
    assert(job_run(until_cancelled,NULL,false)==0 && job_exiting() && job_cancelled());
    assert(!job_begin_rollback() && job_cancelled());
    http_data_free(data); http_destroy(http); curl_global_cleanup();
    atomic_store(&stop_server,true); assert(!pthread_join(thread,NULL)); close(listener);
    puts("Local HTTP cancellation and rollback passed");
}

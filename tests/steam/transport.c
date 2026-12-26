#define _POSIX_C_SOURCE 200809L
#include "bridge.h"
#include "pb.h"
#include "session.h"
#include "slcrypto.h"
#include "util.h"
#include <arpa/inet.h>
#include <assert.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

enum { PT_CONNECTED=2, PT_UNRELIABLE=3, PT_RELIABLE=5, PT_DISCONNECT=9 };
static const uint8_t key[16] = {0x10,0x21,0x32,0x43,0x54,0x65,0x76,0x87,0x98,0xa9,0xba,0xcb,0xdc,0xed,0xfe,0x0f};
typedef struct { int fd; struct sockaddr_in peer; socklen_t plen; uint8_t client; int got_client, got_auth, got_config, got_disconnect; } Host;
static uint8_t seq;
static int video_starts, audio_starts;
static sl_callbacks bridge_cb;
static void die(const char *s) { perror(s); _exit(2); }
static int recv_pkt(Host *h, uint8_t *b, size_t cap, int ms) {
 struct pollfd p={h->fd,POLLIN,0}; if (poll(&p,1,ms)<=0) return 0;
 ssize_t n=recvfrom(h->fd,b,cap,0,(struct sockaddr*)&h->peer,&h->plen); if(n<0) die("recvfrom"); return (int)n;
}
static void send_raw(Host *h, uint8_t type, uint8_t channel, uint16_t pid, const uint8_t *d, size_t n) {
 uint8_t b[2048]; assert(n<sizeof(b)-17); b[0]=type|0x80; b[1]=0; b[2]=42; b[3]=h->client; b[4]=channel; put_le16(b+5,0); put_le16(b+7,pid); put_le32(b+9,0x1234); if(n)memcpy(b+13,d,n); put_le32(b+13+n,crc32c(b,13+n)); assert(sendto(h->fd,b,17+n,0,(void*)&h->peer,h->plen)==(ssize_t)(17+n));
}
static void control(Host *h, int type, const pbw *m, int plain) {
 uint8_t b[1500]; b[0]=(uint8_t)type; size_t n; if(plain){if(m->len)memcpy(b+1,m->buf,m->len);n=m->len;}else n=sl_encrypt_control(key,sizeof(key),seq++,m->buf,m->len,b+1); assert(plain||n>0); send_raw(h,PT_RELIABLE,1,(uint16_t)seq,b,1+n);
}
static int callbacks_video(void *x,int codec,int w,int h){(void)x; assert(codec==SL_CODEC_H264&&w==854&&h==480); video_starts++;return 0;}
static void video_start(void*x,int c,int w,int h){callbacks_video(x,c,w,h);bridge_cb.video_start(x,c,w,h);}
static void video_frame(void*x,const uint8_t*d,size_t n,bool k){assert(k&&n>=5&&d[4]==0x65);bridge_cb.video_frame(x,d,n,k);}
static void audio_start(void*x,int c,int r,int n){assert(c==SL_CODEC_OPUS&&r==48000&&n==2);audio_starts++;bridge_cb.audio_start(x,c,r,n);}
static void audio_frame(void*x,const uint8_t*d,size_t n){assert(n==4&&d[0]==0xf8);bridge_cb.audio_frame(x,d,n);}
static void *host_thread(void *arg) {
 Host *h=arg; uint8_t b[2048]; int n;
 for (;;) { n=recv_pkt(h,b,sizeof(b),3000); assert(n>0); if((b[0]&127)==1){h->client=b[2];uint8_t q[4]={0};send_raw(h,PT_CONNECTED,0,0,q,0);break;} }
 // ClientHandshake then plain ServerHandshake
 for (;;) {n=recv_pkt(h,b,sizeof(b),3000);assert(n>0);if((b[0]&127)==PT_RELIABLE&&b[13]==6){h->got_client=1;break;}}
 pbw m;pbw_init(&m); control(h,7,&m,1);pbw_free(&m);
 for (;;) {n=recv_pkt(h,b,sizeof(b),3000);assert(n>0);if((b[0]&127)==PT_RELIABLE&&b[13]==1){h->got_auth=1;break;}}
 pbw_init(&m);pb_uint(&m,1,0);control(h,2,&m,1);pbw_free(&m);
 // Offer supported H.264 and Opus codecs, without HID.
 pbw_init(&m);pb_bool(&m,1,true);pb_uint(&m,2,SL_CODEC_OPUS);pb_uint(&m,3,SL_CODEC_H264);control(h,3,&m,0);pbw_free(&m);
 // Complete client config with an empty server config.
 pbw_init(&m);control(h,4,&m,0);pbw_free(&m);
 // Audio and video start control messages.
 pbw_init(&m);pb_uint(&m,2,4);pb_uint(&m,3,SL_CODEC_OPUS);pb_uint(&m,5,48000);pb_uint(&m,6,2);control(h,50,&m,0);pbw_free(&m);
 pbw_init(&m);pb_uint(&m,1,3);pb_uint(&m,2,SL_CODEC_H264);pb_uint(&m,4,854);pb_uint(&m,5,480);pb_uint(&m,6,4);control(h,52,&m,0);pbw_free(&m);
 // Allow the client to apply the start messages before media arrives.
 usleep(100000);
 // DATA_PACKET audio and one complete H.264 keyframe. Header/frame ids are synthetic.
 uint8_t a[17]={1};memcpy(a+13,(uint8_t[]){0xf8,1,2,3},4);send_raw(h,PT_UNRELIABLE,4,1,a,sizeof(a));
 uint8_t v[25]={1};put_le16(v+1,7);put_le16(v+13,0);v[15]=0x19;memcpy(v+20,(uint8_t[]){0,0,0,1,0x65},5);send_raw(h,PT_UNRELIABLE,3,1,v,sizeof(v));
 for (;;) { n=recv_pkt(h,b,sizeof(b),1000); if(n&&((b[0]&127)==PT_DISCONNECT)){h->got_disconnect=1;break;} }
 return NULL;
}
int main(void) {
 Host h={0};h.fd=socket(AF_INET,SOCK_DGRAM,0);assert(h.fd>=0);h.peer.sin_family=AF_INET;h.peer.sin_addr.s_addr=htonl(INADDR_LOOPBACK);h.peer.sin_port=0;assert(bind(h.fd,(void*)&h.peer,sizeof(h.peer))==0);h.plen=sizeof(h.peer);assert(getsockname(h.fd,(void*)&h.peer,&h.plen)==0);
 pthread_t t;assert(pthread_create(&t,NULL,host_thread,&h)==0);
 uint8_t vs[256],as[64];SteamBridge bridge;assert(bridge_init(&bridge,vs,sizeof(vs),as,sizeof(as)));sl_callbacks cb=bridge_callbacks(&bridge);bridge_cb=cb;cb.video_start=video_start;cb.video_frame=video_frame;cb.audio_start=audio_start;cb.audio_frame=audio_frame;
 sl_config cfg={0};cfg.width=854;cfg.height=480;cfg.fps=60;cfg.bitrate_kbps=3500;cfg.no_input=true;
 sl_session*s=session_start(&cfg,"127.0.0.1",ntohs(h.peer.sin_port),key,sizeof(key),&cb);assert(s);
 for(int i=0;i<500&&session_phase(s)!=SL_PHASE_STREAMING;i++) { usleep(10000); }
 assert(session_phase(s)==SL_PHASE_STREAMING);
 const BridgePacket*p=NULL;
 for(int i=0;i<300&&!(p=bridge_peek(&bridge.audio));i++) { usleep(10000); }
 assert(p&&p->len==4&&p->data[0]==0xf8);bridge_release(&bridge.audio);
 p=NULL;
 for(int i=0;i<300&&!(p=bridge_peek(&bridge.video));i++) { usleep(10000); }
 assert(p&&p->colorspace==4&&p->generation==1&&p->keyframe&&p->width==854&&p->height==480&&p->len>=5);bridge_release(&bridge.video);
 assert(audio_starts==1&&video_starts==1&&h.got_client&&h.got_auth);
 session_stop(s);pthread_join(t,NULL);close(h.fd);puts("PASS localhost Steam session handshake, encrypted negotiation, media callbacks, bridge delivery, shutdown");return 0;
}

/* ASMB8 HTML5 KVM 1.0. Frame handling and HID based on the tested 0.7 core. */
#include <stddef.h>
#include "picohttpparser.h"
#include <wslay/wslay.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <string.h>
#include <strings.h>
#include <signal.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/resource.h>
#include <errno.h>

static int WEB=-1, BMC=-1;
static volatile sig_atomic_t ending;
enum { CHUNK=16384, MAXFRAME=8388608};
typedef uint8_t u8;
typedef uint32_t u32;
typedef int64_t ms;
static struct {

 char user[129],token[130],ip[65],cookie[257];

} boot;
static struct {
 wslay_event_context_ptr ws;
 int dead,ready,notice,mouse,held,buttons,x,y,pending,quota;
 u32 view,epoch,ticket,serial[2],next,total;
 ms pulse,frame_time,video_time,stuck;
} s;
static u32 le16(const u8 *p){return p[0]|((u32)p[1]<<8);}
static u32 le32(const u8 *p){return le16(p)|(le16(p+2)<<16);}
static void wr16(u8*p,u32 n){p[0]=(u8)n;p[1]=(u8)(n>>8);}
static void wr32(u8*p,u32 n){wr16(p,n);wr16(p+2,n>>16);}
static void wipe(void *p,size_t n){volatile u8 *q=p;while(n--)*q++=0;}
static ms now(void){
 struct timespec t;
 if(clock_gettime(CLOCK_MONOTONIC,&t))_exit(2);
 return (ms)t.tv_sec*1000+t.tv_nsec/1000000;
}
static int again(void){return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR;}
static int nonblock(int fd){int f=fcntl(fd,F_GETFL);return f<0?-1:fcntl(fd,F_SETFL,f|O_NONBLOCK);}
/* Stock libcrypto API for RFC 6455 Sec-WebSocket-Accept only. */
extern unsigned char *SHA1(const unsigned char *,size_t,unsigned char *);
extern int EVP_EncodeBlock(unsigned char *,const unsigned char *,int);
extern int EVP_DecodeBlock(unsigned char *,const unsigned char *,int);
static int transfer(int fd,int writing,void *buf,size_t n,ms until){
 u8 *p=buf;
 while(n){
  ms left=until-now(); if(left<=0)return -1;
  ssize_t k=writing?write(fd,p,n):read(fd,p,n);
  if(k>0){p+=k;n-=(size_t)k;continue;}
  if(!k||!again())return -1;
  struct pollfd f[2]={{fd,writing?POLLOUT:POLLIN,0},{WEB,0,0}};
  int rc=poll(f,writing?1:2,(int)left);
  if(rc<0&&errno==EINTR)continue;
  if(rc<=0||f[1].revents||(!writing&&ending))return -1;
 }
 return 0;
}
#include "board.h"
static void busy_reply(int idx);
static int packet(int op,const void *b,size_t len){
 u8 p[332]={0}; if(len>324)return -1;
 wr16(p,op);wr32(p+2,(u32)len+(op==18?8:0));
 if(len)memcpy(p+8,b,len);
 int e=transfer(BMC,1,p,len+8,now()+600);wipe(p,sizeof p);if(e)s.dead=1;
 return e;
}
static ssize_t incoming(wslay_event_context_ptr c,u8*b,size_t n,int flags,void *arg){
 (void)flags;(void)arg;
 if(--s.quota<0){wslay_event_set_error(c,WSLAY_ERR_WOULDBLOCK);return -1;}
 ssize_t r=read(WEB,b,n);
 if(r>0)return r;
 wslay_event_set_error(c,r<0&&again()?WSLAY_ERR_WOULDBLOCK:WSLAY_ERR_CALLBACK_FAILURE);
 return -1;
}
static ssize_t outgoing(wslay_event_context_ptr c,const u8*b,size_t n,int flags,void *arg){
 (void)flags;(void)arg;
 ssize_t r=write(WEB,b,n);
 if(r>0)return r;
 wslay_event_set_error(c,r<0&&again()?WSLAY_ERR_WOULDBLOCK:WSLAY_ERR_CALLBACK_FAILURE);
 return -1;
}
static int enqueue(const u8 *b,size_t n){
 struct wslay_event_msg m={WSLAY_BINARY_FRAME,b,n};
 if(wslay_event_get_queued_msg_count(s.ws)>=64||wslay_event_get_queued_msg_length(s.ws)+n>65536||
    wslay_event_queue_msg(s.ws,&m)){s.dead=1;return -1;}
 return 0;
}
static void report(int check){
 u8 b[22]={'i'};wr32(b+1,s.view);b[5]=(u8)s.mouse;b[6]=(u8)s.notice;
 b[7]=10;b[8]=(u8)check;
 wr32(b+10,login.reviews);wr16(b+14,login.role_ms);
 wr16(b+18,login.group_ms);enqueue(b,sizeof b);
}
static void info(void){report(0);}
static void hid(int mouse,const u8*r,int n){
 u8 p[41]={0};memcpy(p,"IUSB    ",8);p[8]=1;p[10]=32;p[12]=(u8)(n+1);
 p[17]=48+mouse;p[18]=mouse?32:16;p[19]=128;p[20]=2;p[21]=mouse;
 wr32(p+24,s.serial[mouse]++);
 u8 sum=0;for(int i=0;i<32;i++)sum+=p[i];p[11]=(u8)(0-sum);
 p[32]=(u8)n;memcpy(p+33,r,n);packet(1,p,33+n);wipe(p,sizeof p);
}
static void pointer(int btn,int x,int y,int wheel){
 u8 r[6]={(u8)btn};s.buttons=btn;
 if(s.mouse==2){s.x=x;s.y=y;wr16(r+1,x);wr16(r+3,y);r[5]=(u8)wheel;hid(1,r,6);}
 else{r[1]=(u8)x;r[2]=(u8)y;r[3]=(u8)wheel;hid(1,r,4);}
}
static void release(void){
 s.ticket=0;
 if(s.held){u8 zero[8]={0};hid(0,zero,8);s.held=0;}
 if(s.buttons)pointer(0,s.mouse==2?s.x:0,s.mouse==2?s.y:0,0);
}
static int action(const u8*b){
 u32 view=le32(b+3),ticket=le32(b+7);const u8 *p=b+11;
 if(s.ticket&&now()-s.pulse>=3500)release();
 if(!s.ready||s.notice||s.view!=view||s.dead)return 1;
 if(b[0]==1){
  if(ticket||s.ticket)return 1;
  s.ticket=++s.epoch;s.pulse=now();return 0;
 }
 if(!ticket||ticket!=s.ticket)return 1;
 switch(b[0]){
 case 2: release();return 0;
 case 3: break;
 case 4:{
  u8 r[8]={p[0],0};int held=p[0]!=0;
  if(p[0]&0x88)return 2;
  for(int i=1;i<=6;i++){
   if(!p[i])continue;
   if(p[i]<4||p[i]>103||p[i]==102||memchr(p+1,p[i],i-1))return 2;
   r[i+1]=p[i];held=1;
  }
  s.held=held;hid(0,r,8);break;
 }
 case 5:{
  int x=(int16_t)le16(p+1),y=(int16_t)le16(p+3),w=(int8_t)p[5];
  if(p[0]>7||w< -1||w>1||p[6])return 2;
  if(s.mouse==2){if(x<0||y<0)return 2;}
  else if(s.mouse!=1||x< -127||x>127||y< -127||y>127)return 2;
  pointer(p[0],x,y,w);break;
 }
 default:return 2;
 }
 s.pulse=now();return s.dead?3:0;
}
static void message(wslay_event_context_ptr c,const struct wslay_event_on_msg_recv_arg *m,void *arg){
 (void)c;(void)arg;
 if(m->opcode==WSLAY_CONNECTION_CLOSE){s.dead=1;return;}
 if(m->opcode==WSLAY_PING||m->opcode==WSLAY_PONG)return;
 if(m->opcode!=WSLAY_BINARY_FRAME||s.dead){s.dead=1;return;}
 const u8*b=m->msg;
 if(login.phase!=2){
  if(login.phase||m->msg_length<3||m->msg_length>258||b[0]!='L'||b[1]!=1||!clean((const char*)b+2,m->msg_length-2)){s.dead=1;return;}
  memcpy(login.csrf,b+2,m->msg_length-2);login.phase=1;return;
 }
 if(m->msg_length==1&&*b=='F'&&s.pending){s.pending=0;s.ready=1;return;}
 if(m->msg_length!=18){s.dead=1;return;}
 u8 a[8]={'a',b[1],b[2],0};a[3]=(u8)action(b);
 if(a[3]==2)release();
 if(!a[3]&&b[0]==1)wr32(a+4,s.ticket);
 enqueue(a,sizeof a);
}
static void update(int op,int status,int first){
 if(op==10&&first>=0&&first!=s.mouse){release();s.mouse=first;}
 else if(op==14||op==15){release();s.notice=4;}
 else if(op==32&&status!=4&&status!=6){release();s.notice=5;}
 else return;
 if(s.ready){s.view++;info();}
}
static int authorize(void){
 u8 h[8],buf[4096],auth[324]={0};ms end=now()+10000;
 for(int i=0;i<65;i++){
  if(transfer(BMC,0,h,8,end))return i?24:21;
  int op=le16(h);u32 n=le32(h+2);
  if(n>sizeof buf||transfer(BMC,0,buf,n,end))return 24;
  if(!i){
   if(op!=23)return 21;
   memcpy(auth+1,boot.token,strlen(boot.token));memcpy(auth+130,boot.ip,strlen(boot.ip));
   memcpy(auth+195,boot.user,strlen(boot.user));
   int fail=packet(21,boot.cookie,strlen(boot.cookie))||packet(18,auth,sizeof auth)||packet(6,NULL,0);
   wipe(auth,sizeof auth);wipe(&boot,sizeof boot);if(fail)return 23;
   continue;
  }
  if(op==8)return 25;
  if(op==19){
   if(!n||buf[0]!=1)return 26;
   return packet(5,NULL,0)?28:0;
  }
  update(op,le16(h+6),n?buf[0]:-1);
 }
 return 27;
}
/* Never retain a whole image. Prefix, sequence and body can arrive in
 * different reads. Stop polling BMC while a completed image awaits paint. */
static struct {
 u8 h[10],buf[CHUNK+1];
 int prefix,op,first,status;
 u32 left;
} rx;
static int step(void){
 if(rx.prefix<8||(rx.op==25&&rx.prefix<10)){
  int want=rx.prefix<8?8:10;
  ssize_t n=read(BMC,rx.h+rx.prefix,want-rx.prefix);
  if(n<=0)return n<0&&again()?0:31;
  rx.prefix+=(int)n;if(rx.prefix<want)return 0;
  if(want==8){
   rx.op=le16(rx.h);rx.left=le32(rx.h+2);rx.status=le16(rx.h+6);rx.first=-1;
   if(rx.left>MAXFRAME+2)return 34;
   if(rx.op==25)return rx.left<3?33:0;
   if(rx.left>65536)return 33;
   if(rx.left)return 0;
  }else{
   rx.left-=2;
   if((le16(rx.h+8)&32767)!=s.next++||rx.left>MAXFRAME-s.total)return 34;
   return 0;
  }
 }
 if(rx.left){
  ssize_t n=read(BMC,rx.buf+1,rx.left>CHUNK?CHUNK:rx.left);
  if(n<=0)return n<0&&again()?0:31;
  if(rx.first<0)rx.first=rx.buf[1];
  rx.left-=(u32)n;
  if(rx.op==25){
   if(s.total<=53&&s.total+n>53&&rx.buf[1+53-s.total])return 36;
   s.total+=(u32)n;
   int final=!rx.left&&(le16(rx.h+8)&32768);
   if(final){
    if(s.total<86)return 35;
    if(!s.ready)info();
    s.next=s.total=0;s.pending=1;s.frame_time=now();s.video_time=now()+75000;
   }
   rx.buf[0]=final?'V':'v';
   if(enqueue(rx.buf,(size_t)n+1))return 37;
  }
  if(rx.left)return 0;
 }
 rx.prefix=0;
 switch(rx.op){
 case 8:return 32;
 case 9:{
  release();s.view++;s.ready=0;s.next=s.total=0;s.video_time=now()+120000;
  const u8 blank='b';enqueue(&blank,1);break;
 }
 default:update(rx.op,rx.status,rx.first);
 }
 return 0;
}
static int session(void){
 int e=authorize();if(e)return e;
 const u8 started='s';enqueue(&started,1);s.video_time=now()+120000;
 while(!s.dead&&!ending){
  ms t=now();
  if(t>=login.review){
   ms until=t+1500;
   int rc=role(until);
   if(!rc)rc=config(until);
   wipe(doc,sizeof doc);
   if(rc)return rc;
   if(now()>=until){diag.fail=R_TIMEOUT;return 43;}
   login.reviews++;login.group_ms=(int)(now()-login.phase_start);
   if(s.ready)report(1);
   login.review=t+CHECK_EVERY;t=now();
  }
  if(s.ticket&&t-s.pulse>=3500){
   release();const u8 reset='r';enqueue(&reset,1);
  }
  if(t>=s.video_time)return s.ready?31:30;
  if(s.pending&&t-s.frame_time>7500)return 37;
  if(wslay_event_want_write(s.ws)&&wslay_event_send(s.ws))return 0;
  int busy=wslay_event_want_write(s.ws);
  if(!busy)s.stuck=0;
  else if(!s.stuck)s.stuck=t;
  else if(t-s.stuck>4000)return 37;
  refresh_lans(t);
  if(slot_of(session_ip)<0)return 0;
  struct pollfd f[2+NPORTS]={{WEB,POLLIN|(busy?POLLOUT:0),0},{BMC,(!busy&&!s.pending)?POLLIN:0,0}};
  prepare_poll(f+2);
  int rc=poll(f,2+NPORTS,80);if(rc<0&&errno==EINTR)continue;
  if(rc<0||ending)return 0;
  for(int j=0;j<NPORTS;j++)if(f[2+j].revents&POLLIN)busy_reply(j);
  if((f[0].revents&POLLIN)){
   s.quota=4;
   if(wslay_event_recv(s.ws)||!wslay_event_want_read(s.ws))return 0;
  }
  if(s.dead||(f[0].revents&(POLLERR|POLLHUP|POLLNVAL)))return 0;
  if(f[1].revents&POLLIN){if((e=step()))return e;}
  else if(f[1].revents&(POLLERR|POLLHUP|POLLNVAL))return 31;
 }
 return 0;
}
#include "service.h"

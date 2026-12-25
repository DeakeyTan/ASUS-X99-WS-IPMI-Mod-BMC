/* Fixed IPv4 loopback, one read-only request per connection. Retain wire enum values. */
enum rpc_step {R_OPEN=1,R_SEND=3,R_FIRST,R_HEADER,R_BODY,R_PARSE,R_HAPI};
enum rpc_fail {R_IO=1,R_TIMEOUT,R_STATUS=4,R_FORMAT,R_EOF,R_REJECT};
static struct {
 ms begin;
 int op,step,fail,status,first,bytes,review;
} diag;

static void rpc_begin(int op){
 memset(&diag,0,sizeof diag);
 diag.begin=now();diag.step=R_OPEN;diag.op=op;diag.review=(login.phase==2);
}
/* Only bounded counters and enums. No request, response or account material. */
static int error_detail(u8 *b,int e){
 b[0]='e';b[1]=(u8)e;
 if((e!=41&&e!=43&&e!=46)||!diag.op)return 2;
 ms t=now()-diag.begin;
 b[2]=10;b[3]=(u8)diag.op;b[4]=(u8)diag.step;b[5]=(u8)diag.fail;
 b[6]=0;b[7]=(u8)diag.review;
 wr16(b+8,diag.status);wr16(b+10,t>65534?65534:(u32)t);
 wr16(b+12,diag.bytes);wr16(b+14,diag.bytes?diag.first:65535);
 return 16;
}
static int rpc_read(int fd,char *buf,size_t cap,ms end){
 while(now()<end&&!ending){
  if(waitfd(fd,POLLIN,end))return -1;
  int n=read(fd,buf,cap);
  if(n<0&&again())continue;
  return n;
 }
 return -1;
}

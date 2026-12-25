/* Board-side adapter. Only the stock on-device Web and KVM services are reachable.
   No credentials are logged or accepted in a URL. */
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <grp.h>
#include <stdlib.h>
#include <ctype.h>
#include "address.h"
#ifdef H5_FIXTURE
#define HTTP_PORT 18080
#define VIDEO_PORT 17589
#else
#define HTTP_PORT 80
#define VIDEO_PORT 7578
#endif
#if defined(H5_FIXTURE) && defined(H5_QUICK)
#define CHECK_EVERY 1500
#else
#define CHECK_EVERY 60000
#endif
#define SUBPROTO "asmb8.v1"
static struct {
 char cookie[257],csrf[257],ident[129];int phase;
 ms review,phase_start;
 u32 reviews;
 int role_ms,group_ms;
} login;

static void stop(int sig){(void)sig;ending=1;}
static int clean(const char *s,size_t n){
 if(!n)return 0;
 for(size_t i=0;i<n;i++)if((unsigned char)s[i]<33||(unsigned char)s[i]>126||strchr(";,\"\\",s[i]))return 0;
 return 1;
}
static int nameeq(const struct phr_header *h,const char*name){
 return h->name&&h->name_len==strlen(name)&&!strncasecmp(h->name,name,h->name_len);
}
static int header(const struct phr_header*h,int n,const char *name,char*value,size_t lim){
 int found=0;value[0]=0;
 for(int i=0;i<n;i++){
  if(!h[i].name)return -1;
  if(!nameeq(h+i,name))continue;
  if(found||!h[i].value_len||h[i].value_len>=lim||memchr(h[i].value,0,h[i].value_len))return -1;
  memcpy(value,h[i].value,h[i].value_len);value[h[i].value_len]=0;found=1;
 }
 return found;
}
static int waitfd(int fd,short mask,ms until){
 for(;;){
  ms left=until-now();if(left<=0||ending)return -1;
  struct pollfd p={fd,mask,0};int rc=poll(&p,1,(int)left);
  if(rc<0&&errno==EINTR)continue;
  return rc>0&&(p.revents&(mask|POLLHUP))?0:-1;
 }
}
static int local(int port,ms end){
 int fd=socket(AF_INET,SOCK_STREAM,0);
 struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(port),.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
 if(fd<0)return -1;
 int err=0;socklen_t n=sizeof err;
 if(nonblock(fd)||(connect(fd,(void*)&a,sizeof a)&&
   (errno!=EINPROGRESS||waitfd(fd,POLLOUT,end)||getsockopt(fd,SOL_SOCKET,SO_ERROR,&err,&n)||err))){
  close(fd);return -1;
 }
 int yes=1;setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof yes);return fd;
}
static int get_cookie(char *line){
 char *state=NULL,*v=strtok_r(line,";",&state);
 while(v){
  while(*v==' '||*v=='\t')v++;
  if(!strncmp(v,"SessionCookie=",14)){
   v+=14;size_t len=strlen(v);
   if(login.cookie[0]||len>256||!clean(v,len))return -1;
   memcpy(login.cookie,v,len+1);
  }
  v=strtok_r(NULL,";",&state);
 }
 return login.cookie[0]?0:-1;
}
static int upgrade(void){
 char buf[8192],tmp[4096],key[32],answer[64],out[300];size_t off=0;
 struct phr_header h[48];size_t ml,pl,count;int minor,r=-2;const char *method,*path;
 ms end=now()+3500;
 do{
  if(off>=sizeof buf||(waitfd(WEB,POLLIN,end)))return -1;
  ssize_t n=read(WEB,buf+off,sizeof buf-off);
  if(n<0&&again())continue;
  if(n<=0)return -1;
  count=48;
  r=phr_parse_request(buf,off+n,&method,&ml,&path,&pl,&minor,h,&count,off);
  off+=n;
 }while(r==-2);
 if(r!=(int)off||minor!=1||ml!=3||memcmp(method,"GET",3)||pl!=4||memcmp(path,"/kvm",4))return -1;
 #define EXPECT(field,want) if(header(h,count,field,tmp,sizeof tmp)!=1||strcmp(tmp,want))return -1
 EXPECT("Host",ws_authority);EXPECT("Origin",web_origin);
 EXPECT("Sec-WebSocket-Protocol",SUBPROTO);EXPECT("Sec-WebSocket-Version","13");
 #undef EXPECT
 if(header(h,count,"Upgrade",tmp,sizeof tmp)!=1||strcasecmp(tmp,"websocket")||
    header(h,count,"Connection",tmp,sizeof tmp)!=1)return -1;
 int up=0;char *state=NULL;
 for(char *v=strtok_r(tmp," ,\t",&state);v;v=strtok_r(NULL," ,\t",&state))if(!strcasecmp(v,"upgrade"))up=1;
 if(!up||header(h,count,"Transfer-Encoding",tmp,sizeof tmp)||header(h,count,"Content-Length",tmp,sizeof tmp)||
    header(h,count,"Cookie",tmp,sizeof tmp)!=1||get_cookie(tmp)||
    header(h,count,"Sec-WebSocket-Key",key,sizeof key)!=1||strlen(key)!=24)return -1;
 unsigned char raw[32],digest[20],normalized[32];
 if(key[22]!='='||key[23]!='='||EVP_DecodeBlock(raw,(const unsigned char*)key,24)!=18||
    EVP_EncodeBlock(normalized,raw,16)!=24||memcmp(normalized,key,24))return -1;
 snprintf(tmp,sizeof tmp,"%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11",key);
 if(!SHA1((unsigned char*)tmp,60,digest)||EVP_EncodeBlock((unsigned char*)answer,digest,20)!=28)return -1;
 answer[28]=0;
 int len=snprintf(out,sizeof out,"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\nSec-WebSocket-Protocol: " SUBPROTO "\r\n\r\n",answer);
 wipe(tmp,sizeof tmp);wipe(buf,sizeof buf);
 return len<=0||len>=(int)sizeof out?-1:transfer(WEB,1,out,len,end);
}
/* Only send GET requests for fixed, read-only endpoints. No redirects.
   All response bodies are capped and discarded after use. */
static char doc[32769];
#include "local_web.h"
static int rpc(const char *path,ms end,int op){
 rpc_begin(op);
 char req[1100],v[48],*tail;
 int err=-1,head=-2,status,minor;size_t off=0,expected=0,used=0;int has=0,chunk=0;
 struct phr_header h[40];size_t count,ml;const char *msg;
 int fd=-1;
 int n=snprintf(req,sizeof req,"GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nAccept: */*\r\nAccept-Encoding: identity\r\nReferer: %s/\r\nCookie: SessionCookie=%s\r\nCSRFTOKEN: %s\r\n\r\n",path,web_ip,web_origin,login.cookie,login.csrf);
 if(n<=0||n>=(int)sizeof req||now()>=end)goto done;
 fd=local(HTTP_PORT,end);if(fd<0)goto done;
 diag.step=R_SEND;
 if(transfer(fd,1,req,n,end))goto done;
 while(off<sizeof doc-1){
  diag.step=off==0?R_FIRST:head==-2?R_HEADER:R_BODY;
  diag.fail=0;
  int k=rpc_read(fd,doc+off,sizeof doc-1-off,end);
  if(k<0)goto done;
  if(!k){if(head>0&&!has&&!chunk)break;diag.fail=R_EOF;goto done;}
  if(!off)diag.first=(int)(now()-diag.begin);
  off+=(size_t)k;
  diag.bytes=(int)off;
  diag.step=R_PARSE;diag.fail=R_FORMAT;
  if(head==-2){
   count=40;head=phr_parse_response(doc,off,&minor,&status,&msg,&ml,h,&count,0);
   if(head==-2)continue;
   if(head<=0)goto done;
   diag.status=status;
   if(status!=200){diag.fail=R_STATUS;goto done;}
   if(header(h,count,"Content-Encoding",v,sizeof v)!=0)goto done;
   has=header(h,count,"Content-Length",v,sizeof v);if(has<0)goto done;
   if(has){
    if(!v[0]||strspn(v,"0123456789")!=strlen(v))goto done;
    expected=strtoul(v,&tail,10);if(*tail||expected>sizeof doc-1-(size_t)head)goto done;
   }
   chunk=header(h,count,"Transfer-Encoding",v,sizeof v);
   if(chunk<0||(chunk&&(has||strcasecmp(v,"chunked"))))goto done;
  }
  if(has&&off>=(size_t)head+expected){if(off!=(size_t)head+expected)goto done;break;}
  if(chunk&&off>=5&&!memcmp(doc+off-5,"0\r\n\r\n",5))break;
 }
 diag.step=R_PARSE;diag.fail=R_FORMAT;
 if(head<=0||off<=(size_t)head||off>=sizeof doc-1)goto done;
 used=off-(size_t)head;
 if(chunk){
  struct phr_chunked_decoder cd={0};cd.consume_trailer=1;
  if(phr_decode_chunked(&cd,doc+head,&used)!=0)goto done;
 }
 if(!used||memchr(doc+head,0,used)||now()>=end)goto done;
 memmove(doc,doc+head,used);doc[used]=0;err=0;diag.step=R_HAPI;diag.fail=R_REJECT;
done:
 if(err&&now()>=end&&!diag.fail)diag.fail=R_TIMEOUT;
 if(err&&!diag.fail)diag.fail=R_IO;
 if(fd>=0)close(fd);
 wipe(req,sizeof req);return err;
}
/* Read scalar fields from WebVAR output without executing the response. */
static int field(const char *key,char*out,size_t cap){
 size_t n=strlen(key);const char*p=doc;int found=0;out[0]=0;
 while((p=strstr(p,key))){
  const char *q=p+n;int quoted=p!=doc&&(p[-1]=='\''||p[-1]=='"');
  if(quoted&&*q==p[-1])q++;
  else if(p!=doc&&!strchr(" \t\r\n,{",p[-1])){p+=n;continue;}
  p+=n;q+=strspn(q," \t\n\r");if(*q!=':')continue;
  ++q;q+=strspn(q," \t\n\r");
  const char *end;
  if(*q=='\''||*q=='"'){char quote=*q++;end=strchr(q,quote);}
  else end=q+strcspn(q," \r\n\t,};]");
  if(found||!end||end<=q||end-q>=(ptrdiff_t)cap)return -1;
  memcpy(out,q,end-q);out[end-q]=0;found=1;
 }
 return found;
}
static int number(const char*key){
 char value[32],*end;int k=field(key,value,sizeof value);
 if(!k||(!strcmp(value,"null")&&k==1))return -1;
 if(k!=1||!isdigit((unsigned char)value[0]))return -2;
 unsigned long v=strtoul(value,&end,!strncmp(value,"0x",2)?16:10);
 return *end||v>0x7fffffff?-2:(int)v;
}
static int role(ms end){
 char user[129];
 login.phase_start=now();
 if(rpc("/rpc/getrole.asp",end,1)||number("HAPI_STATUS")!=0)return 41;
 login.role_ms=(int)(now()-login.phase_start);
 int priv=number("CURPRIV"),ex=number("EXTENDED_PRIV");
 if(priv<=0||priv>4||ex< -1||(ex<0?priv!=4:!(ex&1))||field("CURUSERNAME",user,sizeof user)!=1||
  strpbrk(user,"\r\n\\")||(login.ident[0]&&strcmp(login.ident,user)))return 42;
 memcpy(login.ident,user,strlen(user)+1);
 return 0;
}
static int config(ms end){
 if(rpc("/rpc/getadvisercfg.asp",end,2)||number("HAPI_STATUS")!=0)return 43;
 if(number("V_STR_KVM_STATUS")!=1||number("V_STR_SINGLEPORT_STATUS")!=0)return 44;
 if(number("V_STR_SECURE_CHANNEL")!=0||number("V_STR_KVM_PORT")!=7578)return 45;
 return 0;
}
static int argument(const char*fieldname,char*out,size_t capacity){
 char prev[42]={0};const char*p=doc;int seen=0;out[0]=0;
 while((p=strstr(p,"<argument>"))){
  p+=10;const char *end=strstr(p,"</argument>");if(!end)return -1;
  p+=strspn(p," \r\n\t");const char *t=end;while(t>p&&isspace((unsigned char)t[-1]))t--;
  size_t n=(size_t)(t-p);
  if(!strcasecmp(prev,fieldname)){
   if(seen||!n||n>=capacity||memchr(p,'<',n)||memchr(p,'&',n))return -1;
   memcpy(out,p,n);out[n]=0;seen=1;
  }
  prev[0]=0;if(n&&n<sizeof prev&&*p=='-'){memcpy(prev,p,n);prev[n]=0;}
  p=end+11;
 }
 return seen;
}
static int admission(void){
 ms end=now()+9000;
 int e=role(end);if(e)return e;
 if((e=config(end)))return e;
 int mouse=number("V_STR_MOUSE_MODE");
 if(mouse!=1&&mouse!=2&&mouse!=3&&!rpc("/rpc/getmousemode.asp",end,3)&&number("HAPI_STATUS")==0)mouse=number("MOUSE_MODE");
 s.mouse=mouse==1||mouse==2?mouse:0;
 if(rpc(jnlp_path,end,4))return 46;
 char port[12],secure[12],single[12];
 if(argument("-kvmport",port,sizeof port)!=1||strcmp(port,"7578")||
    argument("-kvmsecure",secure,sizeof secure)!=1||(strcmp(secure,"0")&&strcasecmp(secure,"false")))return 45;
 if(argument("-singleportenabled",single,sizeof single)<0||(single[0]&&strcmp(single,"0")&&strcasecmp(single,"false")))return 44;
 if(argument("-kvmtoken",boot.token,sizeof boot.token)!=1||!clean(boot.token,strlen(boot.token))||
    argument("-webcookie",boot.cookie,sizeof boot.cookie)!=1||!clean(boot.cookie,strlen(boot.cookie)))return 47;
 login.group_ms=(int)(now()-login.phase_start);
 memcpy(boot.user,login.ident,strlen(login.ident)+1);
 BMC=local(VIDEO_PORT,now()+3000);if(BMC<0)return 48;
 struct sockaddr_in a;socklen_t alen=sizeof a;
 if(getsockname(BMC,(void*)&a,&alen)||!inet_ntop(AF_INET,&a.sin_addr,boot.ip,sizeof boot.ip))return 49;
 if(strcmp(boot.ip,"127.0.0.1"))return 49;
 wipe(doc,sizeof doc);login.review=now()+CHECK_EVERY;
 return 0;
}

/* One I/O loop, one console. Bind each listener to a concrete BMC LAN IPv4.
   Video stays on loopback. No hostname from the request
   participates in address selection. */
#include <sys/ioctl.h>
#include <net/if.h>
#define LAN_MAX 4
#define NPORTS LAN_MAX
#define H5_PORT 17578
static struct in_addr addresses[LAN_MAX],session_ip;
static int sockets[NPORTS];
static char web_ip[INET_ADDRSTRLEN],ws_authority[32],web_origin[32],jnlp_path[96];
static ms next_scan;
#ifndef H5_FIXTURE
static int eligible(const char *name,struct in_addr ip){
 u32 a=ntohl(ip.s_addr);
 return (!strncmp(name,"eth",3)||!strncmp(name,"bond",4)||!strncmp(name,"vlan",4))&&
        (a>>24)!=0&&(a>>24)!=127&&(a>>24)<224;
}
#endif
static int scan_lans(struct in_addr *dest){
#ifdef H5_FIXTURE
 /* Lab may simulate lease replacement only within 127/8. */
 const char *file=getenv("H5_LAB_IP");
 if(file){
  FILE *fp=fopen(file,"r");if(!fp)return 0;
  int n=0;char buf[32];
  while(n<LAN_MAX&&fscanf(fp,"%31s",buf)==1&&inet_pton(AF_INET,buf,dest+n)==1&&
    (ntohl(dest[n].s_addr)>>24)==127)n++;
  fclose(fp);return n;
 }
 dest[0].s_addr=htonl(INADDR_LOOPBACK);return 1;
#else
 struct ifreq buf[24];
 struct ifconf cfg={.ifc_len=sizeof buf,.ifc_req=buf};
 int fd=socket(AF_INET,SOCK_DGRAM,0);if(fd<0)return -1;
 if(ioctl(fd,SIOCGIFCONF,&cfg)<0||cfg.ifc_len<0||cfg.ifc_len>(int)sizeof buf){close(fd);return -1;}
 int n=0;
 for(int i=0;i<cfg.ifc_len/(int)sizeof *buf&&n<LAN_MAX;i++){
  struct sockaddr_in sa;memcpy(&sa,&buf[i].ifr_addr,sizeof sa);
  if(sa.sin_family!=AF_INET||!eligible(buf[i].ifr_name,sa.sin_addr))continue;
  if(ioctl(fd,SIOCGIFFLAGS,&buf[i])<0||
     (buf[i].ifr_flags&(IFF_UP|IFF_LOOPBACK|IFF_RUNNING))!=(IFF_UP|IFF_RUNNING))continue;
  int seen=0;
  for(int j=0;j<n;j++)if(dest[j].s_addr==sa.sin_addr.s_addr)seen=1;
  if(!seen)dest[n++]=sa.sin_addr;
 }
 close(fd);return n;
#endif
}
static int listen_ip(struct in_addr ip,int port){
 if(!ip.s_addr)return -1;
 int fd=socket(AF_INET,SOCK_STREAM,0),yes=1;if(fd<0)return -1;
 struct sockaddr_in addr={.sin_family=AF_INET,.sin_port=htons(port),.sin_addr=ip};
 setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
 if(nonblock(fd)||bind(fd,(void*)&addr,sizeof addr)||listen(fd,4)){close(fd);return -1;}
 return fd;
}
static void unlisten(int i){
 if(sockets[i]>=0)close(sockets[i]);
 sockets[i]=-1;
 addresses[i].s_addr=0;
}
static int slot_of(struct in_addr ip){
 for(int i=0;i<LAN_MAX;i++)if(ip.s_addr==addresses[i].s_addr)return i;
 return -1;
}
static void refresh_lans(ms t){
 if(t<next_scan)return;
 next_scan=t+5000;
 struct in_addr found[LAN_MAX];int count=scan_lans(found);
 if(count<0)return;
 for(int i=0;i<LAN_MAX;i++)if(addresses[i].s_addr){
  int keep=0;
  for(int j=0;j<count;j++)if(found[j].s_addr==addresses[i].s_addr)keep=1;
  if(!keep)unlisten(i);
 }
 for(int j=0;j<count;j++){
  int i=slot_of(found[j]);
  if(i<0)i=slot_of((struct in_addr){0});
  if(i<0)continue;
  addresses[i]=found[j];
  if(sockets[i]<0)sockets[i]=listen_ip(found[j],H5_PORT);
 }
}
static void prepare_poll(struct pollfd *p){
 for(int j=0;j<NPORTS;j++)p[j]=(struct pollfd){sockets[j],POLLIN,0};
}
static int identity(int idx){
 struct sockaddr_in a;socklen_t len=sizeof a;
 if(getsockname(WEB,(void*)&a,&len)||len!=sizeof a||a.sin_family!=AF_INET||
    a.sin_addr.s_addr!=addresses[idx].s_addr||!a.sin_addr.s_addr||
    ntohs(a.sin_port)!=H5_PORT||!inet_ntop(AF_INET,&a.sin_addr,web_ip,sizeof web_ip))return -1;
 session_ip=a.sin_addr;
 snprintf(ws_authority,sizeof ws_authority,"%s:%d",web_ip,H5_PORT);
 snprintf(web_origin,sizeof web_origin,"http://%s",web_ip);
 snprintf(jnlp_path,sizeof jnlp_path,"/Java/jviewer.jnlp?EXTRNIP=%s&JNLPSTR=JViewer",web_ip);
 return 0;
}

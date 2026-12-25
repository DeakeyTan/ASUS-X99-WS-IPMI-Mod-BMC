/* One constrained service, one session. The stock Web, IPMI and video
   services own all authentication, account settings, power and logging. */
static void busy_reply(int idx){
 int fd=accept(sockets[idx],NULL,NULL);if(fd<0)return;
 static const char msg[]="HTTP/1.1 503 Service Unavailable\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
 if(!nonblock(fd))(void)write(fd,msg,sizeof msg-1);
 close(fd);
}
static int handshake(void){
 ms end=now()+3500;
 while(!s.dead&&login.phase!=1){
  if(waitfd(WEB,POLLIN,end))return 40;
  s.quota=3;
  if(wslay_event_recv(s.ws)||!wslay_event_want_read(s.ws))return 40;
 }
 if(s.dead||login.phase!=1)return 40;
 int e=admission();wipe(doc,sizeof doc);if(e)return e;
 login.phase=2;
 return session();
}
static void client(void){
 int yes=1;setsockopt(WEB,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof yes);
 if(nonblock(WEB)||upgrade())return;
 struct wslay_event_callbacks cb={.recv_callback=incoming,.send_callback=outgoing,.on_msg_recv_callback=message};
 if(wslay_event_context_server_init(&s.ws,&cb,NULL))return;
 wslay_event_config_set_max_recv_msg_length(s.ws,258);
 s.view=1;
 int e=handshake();release();
 if(e){u8 msg[16];int n=error_detail(msg,e);enqueue(msg,(size_t)n);}
 if(!wslay_event_get_close_sent(s.ws)){
  wslay_event_send(s.ws);
  wslay_event_queue_close(s.ws,e?1011:1000,NULL,0);
  wslay_event_send(s.ws);
 }
 wslay_event_context_free(s.ws);
}
int main(void){
 struct rlimit r={0,0};setrlimit(RLIMIT_CORE,&r);
 signal(SIGCHLD,SIG_DFL);signal(SIGPIPE,SIG_IGN);signal(SIGTERM,stop);signal(SIGINT,stop);signal(SIGHUP,stop);
 if(geteuid()==0&&(setgroups(0,NULL)||setgid(65534)||setuid(65534)))return 2;
 if(geteuid()==0)return 2;
 for(int i=0;i<NPORTS;i++)sockets[i]=-1;
 while(!ending){
  refresh_lans(now());
  struct pollfd p[NPORTS];prepare_poll(p);
  if(poll(p,NPORTS,1000)<=0)continue;
  int j=0;while(j<NPORTS&&!(p[j].revents&POLLIN))j++;
  if(j==NPORTS)continue;
  WEB=accept(sockets[j],NULL,NULL);if(WEB<0)continue;
  if(!identity(j))client();
  if(BMC>=0){close(BMC);BMC=-1;}
  close(WEB);WEB=-1;
  wipe(&diag,sizeof diag);wipe(&s,sizeof s);wipe(&rx,sizeof rx);wipe(&boot,sizeof boot);wipe(&login,sizeof login);wipe(doc,sizeof doc);
 }
 for(int i=0;i<LAN_MAX;i++)unlisten(i);
 return 0;
}

// RC13. Keep the server session on navigation. No polling or saved credentials.
var rcSession13 = (function () {
 'use strict';
 let bound=null, busy=false, closing=false, note='', channel=null;
 const cookie=()=>fnCookie.read('SessionCookie')||'';
 const same=s=>!!s && cookie()===s;
 function resetUser(){
   user.CSRFtoken='';user.name='';user.pno=CONSTANTS.NOACCESS;
   user.privilege='';delete user.extendedpriv;settings={};gMultiLAN=false;
   gConsoleOpen=false;delete window.__asmb8KvmIntent;
 }
 function clean(){
   clearCookies();
   for(const key of ['SessionCookie','BMC_IP_ADDR','lastNav','lastPage','lItem','lastHiLit'])fnCookie.erase(key);
 }
 function signIn(message){
   resetUser();bound=null;busy=false;closing=false;note=message||'';
   const el=headerFrame.document.getElementById('userDetails');if(el)el.textContent='';
   if(window.helpOpen)try{closeHelp()}catch(_){}
   mainFrame.location.replace('/page/login.html');
 }
 function localEnd(s,message){
   if(gFlashMode)return;
   if(cookie()&&!same(s)){resetUser();bound=null;location.replace('/index.html');return}
   clean();
   signIn(message);
 }
 function active(){
   bound=cookie()||null;
   if(bound)fnCookie.erase('SessionExpired');
 }
 function checkTab(){
   if(bound&&!same(bound)&&!gFlashMode&&!closing){
     resetUser();bound=null;
     location.replace('/index.html');
   }
 }
 try{
   channel=new BroadcastChannel('asmb12-web-logout');
   channel.onmessage=checkTab;
 }catch(_){}
 window.addEventListener('focus',checkTab);
 document.addEventListener('visibilitychange',()=>{if(!document.hidden)checkTab()});
 window.addEventListener('pageshow',e=>{
   if(e.persisted&&!gFlashMode){resetUser();location.reload()}
 });
 // GET is required by the vendor WebSession API. Never reuse a cached success.
 async function sessionRPC(action){
   const abort=new AbortController(),timer=setTimeout(()=>abort.abort(),9000);
   try{
     const res=await fetch('/rpc/WEBSES/'+action+'.asp',{method:'GET',redirect:'error',mode:'same-origin',
       credentials:'same-origin',keepalive:action==='logout',cache:'no-store',signal:abort.signal});
     if(res.status!==200)throw Error('http');
     const body=await res.text();
     if(!body||body.length>32768||/<\s*(html|!doctype|form|script)\b/i.test(body))throw Error('format');
     const matches=Array.from(body.matchAll(/\bHAPI_STATUS\b["']?\s*:\s*["']?(-?\d+)["']?\s*(?=[,}])/g));
     if(matches.length!==1)throw Error('format');
     return Number(matches[0][1]);
   }finally{clearTimeout(timer)}
 }
 // Keep the vendor's typed response decoding for CSRF and role records.
 function read(url,extract){
   return new Promise((resolve,reject)=>{
     const timer=setTimeout(()=>reject(Error('timeout')),9000);
     xmit.get({url:url,status:'',onrcv:function(arg){
       clearTimeout(timer);
       try{
         if(arg.status!==200||arg.HAPI_STATUS!==0)throw Error('invalid');
         resolve(extract());
       }catch(e){reject(e)}
     }});
   });
 }
 async function resume(s){
   const status=await sessionRPC('validate');
   if(!same(s))throw Error('changed');
   if(status!==0)return localEnd(s,'Session expired. Sign in again.');
   const token=await read('/rpc/WEBSES/getcsrftoken.asp',
     ()=>WEBVAR_JSONVAR_WEB_CSRFTOKEN.WEBVAR_STRUCTNAME_WEB_CSRFTOKEN[0].CSRFToken);
   if(!same(s)||typeof token!=='string'||!token.trim()||/[\r\n]/.test(token))throw Error('token');
   user.CSRFtoken=token;
   const role=await read('/rpc/getrole.asp',()=>WEBVAR_JSONVAR_GET_ROLE.WEBVAR_STRUCTNAME_GET_ROLE[0]);
   const p=Number(role.CURPRIV),name=role.CURUSERNAME;
   if(!same(s)||![2,3,4].includes(p)||!name||typeof name!=='string'||fnCookie.read('Username')!==name)
     throw Error('role');
   // Only data from the login form. Never evaluate a cookie as JavaScript.
   const data=String(fnCookie.read('settings')||'').replace(/'([^'\\]*)'/g,(_,v)=>JSON.stringify(v))
     .replace(/([{,])\s*(eth|ethstr|lan|enable|ethstrings|features)\s*:/g,'$1"$2":');
   const cfg=JSON.parse(data);
   if(!cfg||typeof cfg.features!=='string'||!cfg.features||!Array.isArray(cfg.lan))throw Error('settings');
   const until=Date.now()+6000;
   while(typeof headerFrame.onlogin!=='function'){
     if(Date.now()>until)throw Error('header');
     await new Promise(r=>setTimeout(r,50));
   }
   if(!same(s)||gFlashMode)throw Error('changed');
   settings=cfg;gMultiLAN=cfg.lan.length>1;
   user.pno=p;user.name=name;user.privilege=CONSTANTS.privilege[p];
   if(role.EXTENDED_PRIV!=null){
     const ex=Number(role.EXTENDED_PRIV);
     if(!Number.isInteger(ex))throw Error('role');
     user.extendedpriv=ex;fnCookie.create('Extendedpriv',ex);
   }else{delete user.extendedpriv;fnCookie.erase('Extendedpriv')}
   fnCookie.create('PNO',p);active();mainFrame.location.replace('/page/main.html');
 }
 function start(){
   headerFrame.location.replace('/page/header.html');
   const s=cookie(),expired=String(fnCookie.read('SessionExpired'))==='true';
   if(!s||expired||location.protocol!=='http:'){
     if(expired)clean();
     signIn(expired?'Session expired. Sign in again.':'');return;
   }
   resume(s).catch(()=>{if(!gFlashMode)localEnd(s,'Could not restore this session. Sign in again.')});
 }
 async function logout(){
   if(busy||closing||gFlashMode)return;
   const s=bound||cookie();
   if(!same(s)){checkTab();return}
   busy=true;
   try{
     let opened=true;
     try{
       const info=await read('/rpc/getactiveconsolestatus.asp',()=>WEBVAR_JSONVAR_CONSOLE_STATUS.WEBVAR_STRUCTNAME_CONSOLE_STATUS[0]);
       opened=Number(info.ConsoleStatus)!==0;
     }catch(_){}
     if(gFlashMode||!same(s))return;
     if((opened||gSSLCert)&&!confirm('Signing out may disconnect active consoles. Continue?'))return;
     if(gFlashMode||!same(s))return;
     closing=true;
     // Drop local console access immediately. Explicit logout is never retried.
     user.CSRFtoken='';user.pno=CONSTANTS.NOACCESS;delete user.extendedpriv;
     let message='Signed out locally. Server logout was not confirmed. Check Web sessions or wait for the configured timeout.';
     try{if(await sessionRPC('logout')===0)message=''}catch(_){}
     if(!gFlashMode){
       localEnd(s,message);
       try{channel?.postMessage('signed-out')}catch(_){}
     }
   }finally{busy=false}
 }
 return {start,active,logout,notice:function(){const m=note;note='';return m}};
})();
function getActiveConsoleStatus(){return rcSession13.logout()}
function logoutWeb(){return rcSession13.logout()}
